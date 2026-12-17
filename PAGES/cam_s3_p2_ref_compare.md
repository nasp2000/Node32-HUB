# CAM-S3 (Cam-M) — comparação com ESP32-CAM_MJPEG2SD (s60sc) e caminho para >=10 fps

Data: 2026-12-17. Base: PR #19 fundido em `main` (`a6c0f70`, merge squash de `6fcfb956`), CI 19/19 verde no PR. Sem OTA/flash nem alteração da board `.10` nesta iteração (sem ordem explícita). Referência analisada localmente: `/tmp/esp32cam_ref` (clone de `https://github.com/s60sc/ESP32-CAM_MJPEG2SD`, README + `src/streamServer.cpp`, `src/mjpeg2sd.cpp`, `src/setupAssist.cpp`, `src/appGlobals.h`).

Evidência local medida (antes deste merge): `agents/cam_s3_p2_triage.md` e `agents/cam_s3_p2_ota_result.md` (P2 item3, `.10`, `SVGA/q10/fps10/fpsAuto=false/xclk10`, v1.123 build 16:19:41 WET).

## (a) Diferenças medidas / de hardware

| Aspecto | Referência s60sc (ESP32-CAM_MJPEG2SD) | Node32-HUB Cam-M (S3, pack `s3cam`/CAM) | Efeito prático |
|---|---|---|---|
| MCU / placa | ESP32 e ESP32S3 (recomenda S3: Freenove/XIAO Sense/ESP32-S3-Cam). README: "ESP32S3 ... runs the app about double the speed of the ESP32 mainly due to much faster PSRAM". | ESP32-S3 Cam-M (`TARGET_BOARD_S3_CAM`), OV2640, PSRAM presente. | O S3 ajuda na captura/buffer, mas no nosso caso o gargalo medido foi Wi-Fi/TCP, não RAM/CPU pura. |
| Sensor / XCLK | OV2640/OV3660/OV5640 (+outros). `appGlobals.h`: `xclkMhz = 20` por defeito (nota README: 24 MHz no S3 pode subir taxas, pode exigir menor qualidade JPEG). | OV2640. `camera_resolution.h`: XCLK default **10 MHz** (`CAM_XCLK_DEFAULT_MHZ`), valores aceites 10/16/20; `cameraXclkFallback()` tenta 20→16→10 no init (PR #17). `.10` activo a **10 MHz** (`xclkActive10`). | 10 MHz limitou a captura medida a ~8 fps em SVGA (118–122 ms/frame, p95 160 ms, `agents/cam_s3_p2_triage.md`). O default conservador evita instabilidade, mas reduz o tecto. |
| Buffers de frame | `CAMERA_FB_COUNT 4` (`appGlobals.h`), PSRAM; captura via `esp_camera_fb_get()`/`esp_camera_fb_return()`. | S3: contagem calculada (`cameraFbCount`, tipicamente 4 a <=SVGA com PSRAM); refcount/mailbox/ring para publicação (P4 tem ring PSRAM). `s_activeFbCount` exposto em estado. | Ambos usam vários fb em PSRAM; a nossa contagem já é adequada. Não foi observado `fbNull` na medição P2. |
| Taxas máximas declaradas (referência) | README (OV2640, 20 MHz): SVGA 25 fps (max sensor) / 20 fps gravado; VGA 25/20; QVGA 50/40; QQVGA 50/45. S3 pode chegar a 60/30 com 24 MHz. | Medido na `.10` (XCLK10, SVGA q10, 1 viewer): captura ~7,7–8,2 fps; entrega limpa 3,45 fps (52,6 KB/s, ~15,6 KB/frame); janelas com stall 0–0,83 fps. | A referência confirma que o sensor/driver consegue muito mais que 3,45 fps; o nosso tecto observado é explicado por XCLK10+resolução grande + bytes no Wi-Fi. |
| Rede / transporte | HTTP chunked MJPEG (`STREAM_CONTENT_TYPE multipart/x-mixed-replace`), browser/NVR; RTSP opcional. Sem medição de KB/s no README. | HTTP chunked MJPEG via `AsyncWebServer` (`/cam/stream`, `web_routes_camera.cpp`), 1 viewer útil (cap 2). Vazão útil medida ~53–64 KB/s quando flui; stalls TX/ACK observados (5/7 janelas) — problema de rádio/AP, não de payload. | A rede Wi-Fi do `.10` é o limite real de caudal; qualquer frame grande satura ~60 KB/s. |

## (b) Diferenças de arquitectura de streaming

### Referência (`src/streamServer.cpp` + `src/mjpeg2sd.cpp`)
- **Captura/publicação orientada a eventos:** `processFrame()` retém o `camera_fb_t` (`retainCapturedFrame`), publica por consumidor com `publishStreamFrame(taskNum, fb)` e acorda com `xSemaphoreGive(frameSemaphore[taskNum])`. Sem polling activo por frame.
- **Consumo por tarefa/cliente:** `showStream()` corre por stream, espera `xSemaphoreTake(frameSemaphore[taskNum], pdMS_TO_TICKS(MAX_FRAME_WAIT))` (1200 ms), obtém frame zero-copy com `getStreamFrame()` e liberta com `releaseStreamFrame()` (refcount → `esp_camera_fb_return` quando a última referência cai). Detecta cliente morto (`recv` MSG_PEEK) e aborta após timeouts consecutivos.
- **Escrita TCP:** constrói `hdrBuf` com boundary+header JPEG num só `snprintf` (`JPEG_BOUNDARY JPEG_TYPE`) e envia `httpd_resp_sendstr_chunk(req, hdrBuf)` + `httpd_resp_send_chunk(req, jpgBuf, jpgLen)` — 2 writes por frame (header combinado + payload). Playback faz o mesmo.
- **Separação de tarefas:** stream web, playback/download, áudio e legendas em tarefas/consumidores distintos (`MAX_STREAMS` 4, `sustainTask`), sem bloquear o resto.
- **Controlo de ritmo:** ritmo vem da captura/FPS configurado e da disponibilidade real de frame (semáforo); não há reenvio do mesmo frame para "manter ACK clock" — se não há frame, espera.

### Node32-HUB (`web_routes_camera.cpp` + `camera_manager.cpp` + `camera_stream_wire.h`)
- **Pump + publicação em mailbox/ring:** a captura corre em task de pump (`ensureCameraPumpTask`), aplica `camPumpPeriodMs(effectiveFps)`, publica frames para mailboxes/ring (`CAM_STREAM_SLOTS`, refcount S3 / ring P4) e sinaliza semáforo; contadores de diagnóstico (`pubOk/pubDrop/pinOk/pinEmpty/resend`).
- **Consumo por callback chunked (polling cooperativo):** `fillMjpegBuffer()` é chamado pelo AsyncWebServer/AsyncTCP. Tenta `cameraStreamFramePin()`; se não há frame novo e não há frame retido, espera `CAM_FILLER_WAIT_MS` (30 ms) no semáforo. Se já tem frame retido mas não há novo, reenvia o último frame quando `camFillerResend()` o autoriza (keepalive/ACK clock) e marca `cameraDiagResendInc()`.
- **Escrita TCP:** PR #17 juntou `header+JPEG+CRLF` num único fragmento contíguo (`CamMjpegWire`, 1 chunk lógico por frame quando cabe no buffer de resposta; antes eram fases separadas). Bom alinhamento com a referência.
- **Política de viewers:** `CAM_MAX_MJPEG_CLIENTS=2` com admissão/zombie eviction; na prática 1 viewer recomendado. O reenvio de frame repetido mantém o contador de fps honesto (`cameraStreamFrameSent()` só em frame novo) mas gera tráfego extra quando o produtor pára.
- **Limitações observadas:** o callback depende do scheduler do AsyncTCP/core 0; em `.10` houve stalls de bytes/TX (janela sem bytes novos) com contadores de app saudáveis (`pubDrop/resend/fbNull=0`) — compatível com stall de rádio/TCP, não com deadlock da app.

## (c) O que o PR #19 já adoptou da referência (e o que ficou diferente)

Adoptado / já alinhado:
- **Header+payload contíguos por frame** (PR #17, mantido): `CamMjpegWire` envia header+JPEG+CRLF como parte contígua, reduzindo writes pequenos — mesma direcção do `hdrBuf` combinado da referência.
- **Perfil explícito de alto fps (PR #19):** `stream_profile=high_fps` (QQVGA 160×120, q14, 15 fps, XCLK16, default preservado). Aproxima a configuração das entradas de alto fps da tabela da referência (QQVGA/VGA + XCLK alto + JPEG compacto) em vez de forçar SVGA pesado.
- **XCLK configurável com fallback seguro:** 10/16/20 com `cameraXclkFallback()` 20→16→10 (PR #17) — cobre o risco de subir XCLK.
- **Múltiplos buffers / desacoplamento captura-entrega:** pump dedicado + frame semáforo + pin/unpin refcount (S3 mailbox) / ring (P4) + `fb_count` calculado; conceito equivalente ao refcount da referência, embora com implementação diferente.
- **Limite de viewers e diagnóstico:** cap/zombie eviction e contadores `pub/pin/resend/fbNull` para distinguir falta de frame vs falta de consumo.

Não adoptado (diferenças relevantes):
- **Modelo event-driven por cliente:** referência usa tarefa por stream que bloqueia no semáforo de frame; nós usamos callback chunked que pode cair em `TRY_AGAIN`/resend. Isto é mais sensível a stalls do AsyncTCP e a interacções de keepalive.
- **XCLK default agressivo (20/24 MHz):** referência assume 20 MHz; nós mantemos 10 MHz por defeito por estabilidade (correcto como default), deixando 16/20 como opt-in.
- **FPS por modo/tabela simples orientada a throughput:** referência expõe tabela clara por resolução; nós temos auto-fps + perfil high_fps, mas o default real da `.10` continuava SVGA/q10/10fps.
- **Tarefa de stream dedicada com detecção de socket morto por recv peek:** nós dependemos mais de timeouts/zombie eviction do lado servidor.

## (d) Causa provável do tecto ~3,45 fps e o que falta para >=10 fps

### Causa provável (com números)
1. **Caudal Wi-Fi/TCP (causa dominante na medição limpa):** SVGA q10 => ~15,6 KB/frame. Vazão medida 52,6 KB/s (janela limpa) / 53–64 KB/s em janelas com bytes. Tecto aritmético: 52,6/15,6 ≈ **3,37 fps** (medido 3,45 fps). Isto bate exactamente no observado.
2. **Tecto de captura na configuração antiga:** XCLK10 + SVGA deu ~118–122 ms/frame (p95 160 ms) => **~8,2 fps máx.** Portanto SVGA/q10/fps10/xclk10 nunca podia atingir 10 fps, mesmo sem rede.
3. **Stalls de rádio/TX (causa dominante nas janelas más):** 5/7 janelas com 0–0,83 fps e longos períodos sem bytes; `pubOk` subia e `pubDrop/resend/fbNull=0`. Não é falta de frame nem queda do processo — é transporte Wi-Fi/AP.
4. **Overhead de envio não é o principal:** header+JPEG+CRLF já agregado (1 part); decode browser 13,5 ms. O resend keepalive existe, mas não explica o tecto quando há frame novo; explica apenas tráfego extra em períodos sem frame.

Conclusão: o ~3,45 fps era sobretudo **bytes por frame / KB/s de Wi-Fi** (e tecto de captura a 8 fps em SVGA/XCLK10). A referência atinge fps altos porque usa resoluções pequenas (QQVGA/QVGA), XCLK alto e frames compactos; nas mesmas condições de bytes grandes, também ficaria limitada pela rede.

### O que falta para >=10 fps (ordem priorizada de experiências, sem OTA nesta iteração)

1. **(já pronto no código, medir primeiro) Activar `high_fps` na `.10`**: `POST /api/camera/config` `stream_profile=1` + Stop/Start. Esperado ~1,2–2,5 KB/frame, 1 chunk/frame, 15 fps alvo => **~10–15 fps** com 53–64 KB/s. Mede 2×60 s e compara com 207 frames/60 s.
2. **Se ficar abaixo de 10 fps mas sem stalls:** confirmar `xclkActive=16` e `framesize=1/quality=14/fpsEffective>=15`; baixar qualidade para q20–q30 ou manter QQVGA e subir fps alvo só se o contador de captura acompanhar. Medir bytes/frame reais.
3. **Se houver stalls TX/ACK (bytes param):** tratar como problema de rádio, não de JPEG. Experiências: aproximar AP/board, fixar canal limpo, desligar power-save Wi-Fi do cliente/AP de teste, repetir com 1 viewer apenas; medir RSSI/bytes por janela. (Não muda firmware.)
4. **Se o XCLK16 não aplicar/for instável:** confirmar log `[CAM] Fallback applied`; aceitar 10 MHz só se fps medido ainda >=10 em QQVGA (pode chegar com frames pequenos); só tentar XCLK20 com validação de estabilidade (fallback existe).
5. **Optimização de firmware (só se 1–4 não bastarem):** reduzir resends quando há frame novo/ajustar pacing ao jitter real (já há base), ou migrar o stream MJPEG para modelo de tarefa por cliente acordada por semáforo (como a referência) para eliminar dependência do poll `TRY_AGAIN`; manter writes contíguos.
6. **Não recomendado como primeiro passo:** subir para SVGA/VGA e esperar >=10 fps no Wi-Fi actual — a matemática de 53–64 KB/s não fecha com ~15 KB/frame.

### Validação HW (requer ordem explícita do Nuno)
- Antes: registar GET `/api/camera/config`/status (default preservado).
- Aplicar perfil high_fps + Start; confirmar `framesize=1, quality=14, fps=15, xclk=16, xclkActive=16`.
- Medir 2×60 s: frames, fps, bytes/frame, KB/s, `pubDrop/resend/fbNull/pinEmpty`, stalls.
- Repor config original da `.10` no fim se necessário.

## Ficheiros relevantes
- Referência: `/tmp/esp32cam_ref/README.md`, `src/streamServer.cpp`, `src/mjpeg2sd.cpp`, `src/appGlobals.h`.
- Node32: `chatgpt/src/webpages/routes/web_routes_camera.cpp`, `chatgpt/src/camera_manager.cpp`, `chatgpt/src/camera_stream_wire.h`, `chatgpt/src/camera_stream_policy.h`, `chatgpt/src/camera_stream_profile.h`, `chatgpt/src/camera_resolution.h`, `PAGES/camera.md`, `agents/cam_s3_p2_triage.md`, `agents/cam_s3_p2_ota_result.md`, `agents/cam_s3_p2_fps_report.md`.
