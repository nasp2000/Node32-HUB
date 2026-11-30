# ESP32-CAM_MJPEG2SD vs pack Cam-M — porque é que eles fazem mais fps

Data: 2026-11-29. Âmbito: **análise apenas** — nenhum ficheiro de firmware foi
alterado, nenhum build, nenhum OTA, nenhum bump de versão. Todas as referências
do nosso lado são ao HEAD `c14093c3`; do lado deles, ao clone raso do commit
`18f6e84b` (v10.10.3, 2026-11-22).

Repositório lido (clone efémero, fora do repo):

| Repo | Commit | Versão | Tamanho | Stack |
|---|---|---|---|---|
| https://github.com/s60sc/ESP32-CAM_MJPEG2SD | `18f6e84b` | 10.10.3 | 13 MB, 18 483 linhas C++ | Arduino/IDF, `esp_http_server` + `esp_camera` |

Nosso lado: pack **Cam-M** (`PACK_CAM`, ESP32-S3-CAM), `chatgpt/src/camera_*`,
`web_routes_camera.cpp`, `ESPAsyncWebServer 3.12.1` + `AsyncTCP 3.5.0`.

## 0. Resposta curta

**Não é uma otimização — é o relógio do sensor e a topologia de tarefas.**
Quatro decisões explicam praticamente toda a diferença:

1. **XCLK 20 MHz** (eles) contra **10 MHz** (nós, `camera_manager.cpp:441`). O
   DVP entrega pixels ao dobro da taxa; a tabela deles (README, OV2640 a 20 MHz:
   VGA 20 fps, SVGA 20) contra a nossa medição (CAM-40, a 10 MHz: VGA ~13, HD ~8)
   é exactamente o factor ~1.5–2 que se espera.
2. **4 framebuffers** (`CAMERA_FB_COUNT 4`) com `CAMERA_GRAB_LATEST` e captura
   numa **tarefa própria a prio 6 com `vTaskDelayUntil`** — contra 1–3 fbs e a
   captura dentro do `loop()` Arduino (`loop_impl.h:82`), onde muda de ritmo com
   tudo o resto que o loop faz.
3. **Entrega sem cópia**: o `camera_fb_t` é retido por refcount e enviado
   directamente para o socket. Nós copiamos o JPEG inteiro para o ring
   (`camera_manager.cpp:904`) e o filler do `ESPAsyncWebServer` volta a copiá-lo
   para o buffer de envio.
4. **Cada stream tem a sua tarefa HTTP** (handler assíncrono + `sustainTask`), com
   envio bloqueante. O nosso stream é bombeado **de dentro da tarefa AsyncTCP**,
   a mesma que serve todas as páginas, com espera de 250 ms no semáforo
   (`web_routes_camera.cpp:66`) e reenvio de frames duplicados para manter o ACK
   clock vivo.

Consequência visível: eles servem **2+ consumidores MJPEG em simultâneo** (web +
NVR, mais RTSP opcional); nós limitamos a **1** (`CAM_MAX_MJPEG_CLIENTS 1`,
CAM-91) e devolvemos 503 ao segundo.

O resto do documento separa o que é medição do que é estimativa, e numera o que
fazer para igualar — e onde já estamos à frente (escrita em SD, H.264, robustez).

## 1. Como eles funcionam

### 1.1 Tarefas

`ESP32-CAM_MJPEG2SD.ino:22-27` — o `loop()` Arduino **apaga-se** (`vTaskDelete(NULL)`,
liberta 8 KB). Tudo corre em tarefas dedicadas:

| Tarefa | Prio | Papel |
|---|---|---|
| `captureTask` | 6 | `esp_camera_fb_get()` → publica → grava → detecção de movimento, `vTaskDelayUntil` (`mjpeg2sd.cpp:707`) |
| `sustainTask[0..3]` | 5 | um por stream: web/playback/download, vídeo NVR, áudio, legendas (`streamServer.cpp:365`) |
| `httpServer` | 5 | `esp_http_server`, só pedidos curtos; os longos são passados às sustain tasks via `httpd_req_async_handler_begin` |
| resto | 1–5 | log, SD, playback, email, MQTT |

`max_open_sockets = HTTP_CLIENTS (3) + MAX_STREAMS (4)` (`webServer.cpp:731`/`754`).

### 1.2 Câmara

`mjpeg2sd.cpp:1156-1230`:

- `xclkMhz = 20` por omissão; acima de 20 MHz o LEDC é reconfigurado à força
  (`changeXCLK`, `mjpeg2sd.cpp:1097`) — 24 MHz no S3 dá +50–60 % nos modos
  pequenos, à custa de qualidade JPEG (README).
- `fb_count = CAMERA_FB_COUNT = 4`, `fb_location = PSRAM`, `grab_mode =
  CAMERA_GRAB_LATEST`, `jpeg_quality = 12`.
- Init **no maior framesize que a PSRAM suporta** (SVGA em 2 MB, UXGA em 4 MB,
  QSXGA em 8 MB) e só depois `set_framesize()` para o valor configurado
  (`initCam`, `mjpeg2sd.cpp:1136`; `prepCam`, `mjpeg2sd.cpp:1243`). Mudar de
  resolução a quente nunca re-aloca buffers nem re-inicializa o driver.
- Tabela `frameData[]` (`appGlobals.h:548`) dá o fps por omissão de cada tamanho
  (QVGA 40, VGA 20, SVGA 20, XGA/HD/UXGA 5).

### 1.3 Entrega de frames (zero cópia)

`mjpeg2sd.cpp:86-210`. Um `camera_fb_t` capturado é:

1. registado em `capturedFrameRefs[]` com `references = 1` (`retainCapturedFrame`);
2. publicado no **mailbox de um slot por consumidor** (`publishStreamFrame`) —
   só se o slot estiver vazio (`streamFrameActive[i] && owner == nullptr`), o que
   dá backpressure natural: consumidor atrasado perde frames, o produtor nunca
   pára;
3. libertado com `releaseCapturedFrame`; o último a sair devolve o fb ao driver.

O consumidor (`getStreamFrame`) faz `httpd_resp_send_chunk(req, fb->buf, fb->len)`
directamente do buffer da câmara (`streamServer.cpp:212-238`) — **uma** cópia
(para os pbufs do lwIP), contra as **duas** nossas.

### 1.4 Servidor MJPEG

`streamServer.cpp:118-253`. Cabeçalhos anti-cache, `Connection: keep-alive`,
`Access-Control-Allow-Origin: *`. O ciclo espera `frameSemaphore[task]` com
`MAX_FRAME_WAIT` (1200 ms), escreve boundary+cabeçalho e o JPEG, e conta fps
reais no fim. Se o envio falhar → fecha. Ao fim de 10 timeouts seguidos
(~12 s) aborta, e em cada timeout faz `recv(MSG_PEEK|MSG_DONTWAIT)` para
distinguir "cliente morto" de "sem frames".

Capacidade: `MAX_STREAMS 4`; `numStreams` cresce conforme os transportes ligados
(web, NVR HTTP, RTSP vídeo/áudio/legendas). Duas streams MJPEG simultâneas são o
caso normal, não a excepção.

### 1.5 Movimento

`motionDetect.cpp`. Decodifica **o mesmo JPEG** que já vai para o stream, com
`jpg2rgb(..., scale)` a reduzi-lo para um thumb (o `scaleFactor` da `frameData`
por tamanho). Custo publicado no README: **80 ms a VGA**, 120 ms a SVGA,
180 ms a XGA. Não há troca de pixformat, logo **a detecção corre durante o
stream** e a gravação usa o mesmo frame.

### 1.6 Gravação AVI

`saveFrame` (`mjpeg2sd.cpp:338`) escreve no `aviFile` **dentro** do
`processFrame`: buffer `iSDbuffer` de 16 KB em DRAM (`appGlobals.h:90`,
`RAMSIZE 8 KB × 2`), alinhado ao sector SD, índice montado em RAM e cabeçalho
reescrito no fecho (`closeAvi`). Simples e rápido — mas acoplado: cartão lento
trava a captura (eles próprios documentam 3× de diferença entre cartões).

## 2. Como nós funcionamos (Cam-M, S3)

### 2.1 Câmara

`camera_manager.cpp:414-520`:

- `hw.xclk_freq_hz = 10000000` (comentário: workaround de congelamento S3
  correlacionado com DMA da câmara + Wi-Fi STA; 80/10 MHz é divisor inteiro).
- `computeFbCount` (`:165-177`): ≥XGA → 2 (se PSRAM livre > 4 MB) senão 1;
  ≥VGA → 3; abaixo → 3–4.
- `CAMERA_GRAB_LATEST`, JPEG em PSRAM, qualidade por omissão **20**
  (`camera_config.h`), com piso escondido de 18 em XGA+ (`:201-205`).
- Init numa única passagem com fallback VGA (`:487-510`), serializado por
  spinlock (`s_camMux`) para o auto-start e o botão Start não colidirem.
- fps: `recommendedMaxFps` (`:179-184`) — ≥XGA 10, SVGA 15, VGA 20, resto 25 —
  mas o valor por omissão é **12** e o limite é pedido, não medido pelo sensor.

### 2.2 Captura

`cameraLoop()` é chamado do `loop()` Arduino (`loop_impl.h:82`), depois de
`checkAndSwitchStorageMode()`, `emailFlashServe()`, `asyncScheduler.update()`,
`buzzerLoop()`, `cameraMaybeAutoStart()`. Dentro dele:

- gate de cadência `1000/fps` (`camera_manager.cpp:803-805`) — sem recuperação
  do tempo perdido;
- `cameraCaptureFrame()` → `esp_camera_fb_get()`;
- **`memcpy` do JPEG inteiro para um slot do ring** (`:904`);
- `esp_camera_fb_return(fb)`;
- `xSemaphoreGive(s_frameSema)`.

O ring (`camera_stream_slots.h`) tem `CAM_STREAM_SLOTS 3`, com slots de
`w*h/5` bytes (mínimo 192 KB, tecto 2 MB) num único `ps_malloc`
(`camera_manager.cpp:716-726`): a 2592×1944 são ~1 MB por slot, 3 MB no total —
PSRAM gasta que os 4 fbs deles não gastam.

### 2.3 Servidor MJPEG

`web_routes_camera.cpp:46-111`. `fillMjpegBuffer` é chamado pela tarefa
AsyncTCP (via `_onAck`/`_onPoll`, `WebRequest.cpp:240-262`), com um máximo por
chamada de `min(2*MSS, tcp_sndbuf)` (`WebResponses.cpp:443-460`). Máquina de
estados: cabeçalho → corpo → `\r\n`. Sem frame novo, espera **250 ms** no
semáforo e reenvia o último frame (para o ACK clock não morrer — CAM-36).

Admissão: `CAM_MAX_MJPEG_CLIENTS 1` → 503 "Stream busy" ao segundo viewer;
evicção de zombies (nenhum byte em 20 s) e `setAckTimeout(30000)` por cliente
(CAM-67). Nota: `CONFIG_ASYNC_TCP_MAX_ACK_TIME=1000` está definido globalmente
no `platformio.ini` (o default da lib é 5000) — o override por cliente é o que
nos salva nos stalls de Wi-Fi.

### 2.4 Movimento

`camera_motion.cpp:205-236`: muda o sensor para `PIXFORMAT_GRAYSCALE` a 96×96,
descarta um frame, apanha outro, faz downsample e restaura JPEG + framesize.
Duas `fb_get` extra e uma reconfiguração de sensor por amostra — por isso o
`cameraLoop` **pausa a amostragem enquanto há stream**.

### 2.5 Gravação

`camera_record.cpp` + `camera_psram_ring.h`: o frame é empurrado para um ring em
PSRAM (2 MB no S3, 12 MB no P4) e uma tarefa de escrita drena para o cartão, com
flush adaptativo. Um cartão lento atrasa o dreno, não a captura.

## 3. Comparação, dimensão a dimensão

| Dimensão | Nós (Cam-M S3) | MJPEG2SD | Efeito |
|---|---|---|---|
| XCLK | 10 MHz fixo | 20 MHz omissão; LEDC reconfigurado >20 MHz | **~2× no pixel clock** — o factor dominante |
| fbs | 1–3 conforme framesize | 4, dimensionados no maior modo | fb_get nunca bloqueia; cadência lisa |
| Init / mudança de modo | init no framesize pedido | init no máximo + `set_framesize` a quente | sem realocação, sem re-init |
| Cadência de captura | dentro do `loop()` Arduino | tarefa prio 6, `vTaskDelayUntil` | jitter do loop não entra no fps |
| Cópia por frame | captura→ring + ring→socket | fb→socket (refcount) | 1 cópia completa a menos |
| Tarefa do stream | tarefa AsyncTCP partilhada | 1 tarefa por stream | páginas não competem com o vídeo |
| Frame duplicado para manter ACK | sim, por desenho | não | banda e CPU desperdiçadas quando o produtor atrasa |
| Viewers | 1 (503 ao 2.º) | 2+ (web + NVR + RTSP) | paridade funcional em falta |
| fps por omissão | 12 (clamp por tabela) | fps do sensor por framesize (VGA 20) | 40–60 % do potencial não pedido |
| Qualidade JPEG | 20, piso 18 em XGA+ | 12 | frames maiores deles, ainda assim mais rápidos |
| Movimento | troca de pixformat, pausa no stream | decodifica o mesmo JPEG | nós: sem detecção enquanto há viewer |
| Estado da UI | poll 5 s (`PollMs=5000`) | push por WebSocket | um consumidor HTTP a menos durante stream |
| Gravação SD | ring PSRAM, dreno assíncrono | escrita síncrona no capture task | **nós melhor** com cartão lento |
| H.264 | sim (P4, MIPI) | não | **nós melhor** |
| Playback | MJPEG de AVI | MJPEG de AVI + WAV/SRT | paridade suficiente |
| Robustez de init | spinlock + cadeia de fallback + stop/start disciplinado | retry cego com power-cycle | **nós melhor** |
| Cliente morto | evicção 20 s + ACK 30 s | peek no socket + 10 timeouts | equivalente |

### 3.1 O que é medição e o que é estimativa

Medido (nós): CAM-40 em OV3660+S3, q15/fps10, XCLK 10 MHz — VGA ~13, HD ~8,
UXGA ~6–7, QXGA ~5 fps. Medido (eles): README, OV2640 a 20 MHz — VGA 20,
SVGA 20, XGA/HD 5, UXGA 5; S3 ≈ 2× o ESP32; 24 MHz +50–60 % nos modos pequenos;
OV5640 FHD 6.

Estimativa (marcada como tal): subir o XCLK de 10→20 MHz leva o VGA de ~13 para
~20 (razão 10/20 no pixel clock, com o tecto do sensor — 25 fps a VGA no OV2640 —
a ficar perto); HD/UXGA ganham menos porque já são limitados pelo encoder e pela
PSRAM. Os 4 fbs e a tarefa dedicada valem ~10–20 % de fps *entregue* e sobretudo
cauda de latência, não o dobro.

## 4. Propostas numeradas

Ordenadas por ganho/esforço. Cada uma diz o que mexer, o risco e como provar.
**Nada disto foi implementado** — são propostas para decisão.

### P1 — XCLK configurável (10 / 16 / 20 MHz), default medido · ~1 h · ganho maior

**Estado: implementado na fonte (2026-11-29, commit do item T44-P1).** É
API-only de propósito: `POST /api/camera/config xclk=16|20` persiste e o valor
entra no próximo Start (`/api/camera/status` → `xclk`/`xclkActive`/`xclkAvail`);
o controlo na página vai no mesmo item que a primeira OTA, porque mexer no
layout obriga a refrescar `PAGES/desktop/camera.png` e essa imagem só se captura
de um build a correr na board. O default continua **10 MHz** até haver soak —
o freeze S3 é o risco e a decisão de subir o default exige medição, não um
commit.

- **Onde**: `camera_config.h` (campo `xclk_mhz`), `camera_manager.cpp:441`,
  `/api/camera/config`, `PAGES/camera.md`, `PINOUT.html` não muda (não é GPIO).
- **Como**: `hw.xclk_freq_hz = clamp(cfg.xclk_mhz, 10, 20) * 1e6`; default 10 até
  haver matriz de soak; expor no UI como "Sensor clock" (Auto/10/16/20).
- **Porque é o primeiro**: é a única alavanca que ataca o limite físico. A nossa
  própria doc já reconhece que 10 MHz "roughly halves the delivered frame rate".
- **Risco**: o congelamento S3 que motivou o 10 MHz. Mitigação: valor por
  omissão inalterado; só se aplica quando escolhido; registar `reset_reason` e
  `min_free_heap` por sessão; reverter = mudar o default.
- **Prova**: 60 min por modo (1080p + VGA), viewer único, Wi-Fi STA activo,
  `streamFrames` do `/api/camera/status` em janelas de 60 s, heap/PSRAM no fim;
  qualquer panic/freeze elimina o modo do UI.

### P2 — 4 framebuffers (3 em XGA+) com verificação de PSRAM · ~1 h · ganho médio

**Estado: implementado na fonte (2026-11-29, item T44-P2).** `computeFbCount()`
passou a delegar em `cameraFbCount()` (`camera_resolution.h`, pura e testada):
sem PSRAM → 1; ≤ SVGA → 4; XGA+ → 3 só com PSRAM **> 5 MB** livres, senão 2
(limite estrito). O status ganhou `fbCount` (buffers abertos), `fbNull`
(`fb_get()==NULL` ao longo da vida) e `psramFree` — o par que torna a mudança
mensurável. O antes/depois de fps só existe depois de uma OTA: o baseline de
referência no .9 é **6,3 fps a VGA/q12/fps20** (P1), com `fbCount` a ler 2–3 no
build antigo.

- **Onde**: `computeFbCount` (`camera_manager.cpp:165`).
- **Como**: ≤SVGA → 4; XGA+ → 3 se `ESP.getFreePsram() > 5 MB`, senão 2;
  manter 1 no modo DRAM.
- **Porque**: com `GRAB_LATEST` e 1 fb o `fb_get` bloqueia; com 4 o driver enche
  a fila e o consumidor apanha sempre o mais recente. É a razão pela qual eles
  aguentam 2 consumidores sem stutter.
- **Risco**: PSRAM. Cada fb a UXGA são ~384 KB; 3 = 1.15 MB. O ring já come 3×
  `w*h/5` — ver P4 para libertar esse espaço.
- **Prova**: contador de `fb_get == NULL` (não existe hoje; adicionar ao status)
  e fps entregue antes/depois.

### P3 — Tarefa de captura dedicada · ~½ dia · ganho médio, cauda grande

**Estado: implementado na fonte (2026-11-29, item T44-P3).** `cameraPumpTick()`
(captura + publish + feed do gravador) saiu de `cameraLoop()` e corre em
`cameraPumpTask` — prio 6, core 1, 8 KB, `vTaskDelayUntil`, período relido do
fps a cada passagem. `cameraLoop()` (chamado de `loop_impl.h:82`) ficou só com
os ticks não-críticos; o gate `CamPumpDemand` mantém as duas metades de acordo.
Rede de segurança contra o pior caso de uma tarefa prio-6: passagem que excede
o período faz `vTaskDelay(1)` em vez de spin (TG1WDT), e falha de criação volta
ao pump dentro do loop. O jitter passou a ser medido no dispositivo
(`capIntervalMs`/`capJitterMs`/`capIntervalN`, janela de 32 intervalos amostrada
na captura) — antes só existia medição externa, que inclui a rede. O
antes/depois depende de OTA.

- **Onde**: `camera_manager.cpp` (`cameraLoop` → `cameraPumpTask`), `loop_impl.h:82`
  passa a apenas acordar ticks não-críticos (`cameraRecordTick`, motion).
- **Como**: `xTaskCreatePinnedToCore(..., prio 6, core 1)` com `vTaskDelayUntil`
  e período recalculado quando o fps muda; o publish no ring mantém-se.
- **Porque**: hoje qualquer trabalho do loop (troca de storage, RPC de flash,
  NTP, SD) atrasa a captura e o fps paga. Eles puseram a captura acima do
  servidor HTTP exactamente por isto.
- **Risco**: concorrência com `cameraStop()`/`cameraBegin()` (o spinlock
  `s_camMux` já existe) e com o gravador (o hand-off por
  `cameraLoopPumpFeedMs()` já está isolado em `camera_stream_policy.h`).
- **Prova**: desvio-padrão do intervalo entre frames (hoje não medido — passa a
  ser) e fps com o loop sob carga (FTP a correr + monitor a fazer poll).

### P4 — Refcount de `camera_fb_t` e fim do `memcpy` para o ring · 1–2 dias · ganho médio, memória grande

**Estado: implementado na fonte (2026-11-29, item T44-P4) — S3 apenas.** O
buffer do driver é retido numa tabela `{frame, refs}` (`CamFbRefTable` em
`camera_stream_slots.h`), o mailbox do viewer recebe o frame só quando está
vazio, cada leitor faz pin e o último release devolve o buffer
(`esp_camera_fb_return`). O ring de 3 slots já não é alocado no S3 (~3 × w*h/5
de PSRAM libertados) e `cameraStreamStop()` liberta tudo. **No P4 fica o modelo
antigo (ring + cópia)**: o slot de captura do ESPVideo é de ocupação única e
retê-lo por viewer obrigaria a um `ps_malloc` por frame — o churn que o CAM-52
removeu. O hook de release está preparado para o P4 mais tarde
(`cameraFbHeldNow()` devolve 0 lá). Prova em HW (fbHeld, psramFree, fps) exige
OTA.

- **Onde**: `camera_manager.cpp` (publish/pin/unpin), `camera_stream_slots.h`
  passa a descrever mailboxes, `web_routes_camera.cpp` (pin → ponteiro do fb).
- **Como**: replicar o modelo deles — tabela `{fb, refs}` protegida por mux,
  publish só se o slot do consumidor estiver vazio, `esp_camera_fb_return` no
  último release. Requer `fb_count ≥ consumidores + 1` (liga a P2).
- **Porque**: tira uma cópia completa por frame (PSRAM read+write) e liberta os
  3×`w*h/5` do ring, que passam a financiar os fbs extra. A 1080p são ~500 KB de
  tráfego PSRAM por frame que desaparecem.
- **Risco**: lifetime (double-return é panic). O backend P4 devolve shims
  próprios (`p4CapSlotReleaseFrame`) — o hook tem de cobrir os dois caminhos, ou
  fica S3-only numa primeira fase.
- **Prova**: `psram` livre antes/depois, fps entregue, e um soak de 30 min com
  reconexões do viewer (o caso que mais exercita release).

### P5 — Tirar o stream da tarefa AsyncTCP · 1 dia (fase 5a: ~1 h)

**Estado: 5a implementada (T44-P5a, `408a04e9`); 5b NÃO implementada — decisão
tomada com números (T44-P5b).**

A espera do filler desceu de 250 ms para **30 ms** e o reenvio do frame retido é
decidido por `camFillerResend()`: forçado a ≥ 2 períodos sem publicação (produtor
parado), e fora disso no máximo um keepalive por período com tecto de 250 ms
(abaixo do `tcp_poll` de 500 ms do AsyncTCP; a regra literal deixaria o stream a
1-2 fps quando o produtor publica devagar).

**Decisão sobre 5b (2026-11-29, bench .9, build anterior ao P5a).** O banco de
ensaios varreu 5/10/20 fps configurados com 30 amostras de `/api/camera/status`
a 25 Hz cada (`tests/packs/cam/bench_stream_latency.py`):

| cenário | p50 | p95 |
|---|---|---|
| controlo (sem viewer) | 16,6 ms | 32,2 ms |
| stream, 5 fps configurados | 280,2 ms | 332,5 ms |
| stream, 10 fps | 285,4 ms | 322,4 ms |
| stream, 20 fps | 274,1 ms | 317,4 ms |

O p50 é o **mesmo nos três** (~275 ms) e o sensor só entrega **2,4-2,7 fps**
nesta luz (800x600 q10): o filler esgota os 250 ms de espera *sempre*, porque o
frame só chega a cada ~400 ms. Ou seja, **o custo é a espera, não o trabalho por
frame** — e a espera é exactamente o que o P5a corta. O custo não-espera fica
limitado pela diferença p50→p95 (~40 ms) e pelo controlo (16 ms).

Projecção para o P5a (30 ms de tecto): p50 ≈ 30 + ~25 = **~55 ms**, p95 ≈
**~70 ms** → **2-3× o controlo**, não uma ordem de grandeza. Critério
pré-registado para depois da OTA: se o p95 durante stream ficar **≥ 10× o
controlo** (ou ≥ 200 ms), reabrir 5b; até ~5×, 5a basta. 5b (rota com socket
próprio numa tarefa dedicada) fica por fazer até essa medição — não se constrói
uma segunda pilha HTTP para um ganho que a projecção diz ser de dezenas de ms.

**Achado do bench:** com o sensor como gargalo (pouca luz), mudar `fps` na UI
não altera a taxa real (2,4-2,7 fps nos três casos) — o que muda é só o período
que o filler usa para decidir reenvios.

- **5a (barato)**: baixar a espera de 250 ms para ~30 ms e só reenviar duplicado
  quando o produtor estiver comprovadamente parado (≥2 períodos de frame). O
  bloqueio da tarefa AsyncTCP é hoje o pior efeito colateral do stream: uma
  página que peça `/api/camera/status` espera pelo filler.
- **5b (estrutural)**: rota `/cam/stream` numa tarefa própria com socket lwIP
  bloqueante (o modelo `esp_http_server` deles), mantendo a `AsyncWebServer`
  para tudo o resto. É o que dá envio bloqueante com backpressure real e liberta
  a tarefa partilhada.
- **Risco**: 5b duplica o servidor HTTP (porta 80 partilhada exige cuidado) —
  avaliar `httpd_start` em paralelo vs socket raw numa porta própria.
- **Prova**: latência de `/api/camera/status` durante stream (p95) antes/depois;
  é o número que hoje não temos e que explica "a página fica lenta com o vídeo".

### P6 — Segundo viewer admitido · depende de P2+P4 · ~½ dia

**Estado: implementado na fonte (2026-11-29, item T44-P6).** `CAM_MAX_MJPEG_CLIENTS`
= 2. O que o P4 tornou possível foi mais do que "subir a constante": no caminho
refcount havia **um** mailbox, por isso dois viewers competiam pelo mesmo frame e
o segundo ficava congelado no primeiro — cada viewer passou a ter mailbox próprio
(`s_mailboxSlot[CAM_MAX_MJPEG_CLIENTS]`), e o pump enche só os vazios (um frame
pode ter N referências). O orçamento de buffers passou a
`camFbKeepLatest(fbCount, viewers)` = `fb_count ≥ viewers + 2`: a ≤SVGA (4 fbs)
cabem os 2 viewers com cache de foto; a XGA+ (3 fbs) o cache cede, e um snapshot
a streamar pode responder 503 nesse caso. O anel do P4 continua writer + 2 pinned
+ 1 slack. A medição (2 viewers 10 min, `minFreeHeap` > 60 KB, ambos > 5 fps a
800×640) exige OTA; se falhar, o valor volta a 1 e este parágrafo diz porquê.

- Subir `CAM_MAX_MJPEG_CLIENTS` para 2 e medir. Eles servem web + NVR; nós
  recusamos. A política já está isolada em `camera_stream_policy.h` (rollback =
  voltar a 1) e o ring de 3 slots já suporta writer + 2 pinned + 1 slack.
- **Prova**: 2 viewers 10 min, `min_free_heap` > 60 KB, ambos com fps > 5 a
  800×640; se falhar, o valor volta a 1 e o documento diz porquê.

### P7 — fps "auto" e default por framesize · ~1 h · ganho imediato de percepção

**Estado: implementado na fonte (2026-11-29, item T44-P7).** `fps = 0` passou a
significar "a taxa do sensor para o modo" (`cameraAutoFpsForPixels()`: QVGA 25,
VGA 20, SVGA 15, XGA 10, UXGA+ 8), resolvida por `cameraFpsForMode()` e **ainda
clampada** pelo tecto medido — a tabela nunca excede o clamp, só pode ser baixada.
O default de fábrica mudou de 12 para 0, por isso um VGA arranca a 20 como o build
de referência. Todos os consumidores de um número (pump, AVI, dashcam, H.264,
filler) usam `cameraEffectiveFps()`, e `s_config.fps` guarda o 0 para que mudar de
modo volte a resolver. UI: slider 0–30 com `Auto (N)` e a mesma opção no select da
`/m`. A prova a VGA (POST `fps=0` → status `fps=20`) exige OTA.

- `fps = 0` → usar a taxa do sensor para o modo (tabela nossa, não a deles):
  QVGA 25, VGA 20, SVGA 15, XGA 10, UXGA 8, com o clamp a mandar. UI mostra
  "Auto (20)".
- **Porque**: o default 12 faz o produto parecer mais lento do que é; eles
  arrancam a 20 num VGA.

### P8 — Movimento a partir do JPEG, sem trocar pixformat · 1–2 dias · paridade funcional

**Estado: implementado na fonte (2026-11-29, item T44-P8).** O S3 descodifica o
JPEG que já está em memória (frame publicado com viewer, captura directa em idle)
com `jpg2rgb565` à escala mais pequena que ainda cobre os 40×30 (1/8: 800×600 →
100×75) e box-filter para o thumb — `camera_motion_jpeg.h`, puro e nativo. Sem
reconfigurar o sensor: o detector deixou de ser pausado com um viewer ligado
(`cameraLoop` já não regressa antes do tick de movimento). O caminho P4 (UYVY)
fica como estava. Prova em HW (detecção a disparar com viewer ligado sem queda de
fps) exige OTA. Nota do bench: o estímulo de config com viewer ligado ainda
wedga o pipeline (CAM-96) — não é deste item, mas condiciona qualquer teste que
mude a config a meio de um stream.

- **Onde**: `camera_motion.cpp` (`captureGrayscaleThumb` no S3).
- **Como**: descodificar o JPEG do stream em escala (o `esp_jpeg_image_scale` do
  IDF, ou o `esp_new_jpg` que eles usam como opção mais rápida) para o thumb,
  em vez de `set_pixformat(GRAYSCALE)` + 96×96 + 2 `fb_get`.
- **Porque**: hoje a detecção **não corre durante o stream** — um limite nosso
  que eles não têm, e que custa 2 frames e uma reconfiguração de sensor por
  amostra (visível como soluço no vídeo).
- **Custo**: ~80 ms por amostra a VGA (número deles); com amostragem 1/N frames
  (o `camera_motion.h` já tem cadência) é absorbível.
- **Prova**: detecção a disparar com viewer ligado, sem queda de fps; teste
  nativo para o downsample (já existe para UYVY).

### P9 — Estado por push (WebSocket) em vez de poll 5 s · ~½ dia

**Estado: implementado na fonte (2026-11-29, item T44-P9).** `ENABLE_ASYNC_WEBSOCKET`
ligado no `pack_cam.h` e `/ws/cam` (`ws_camera.h`) empurra o **mesmo JSON** do
`/api/camera/status` — um builder, dois transportes — no connect, em qualquer
mudança de ready/fps/recording/clients/auto-fps, e a 1 Hz enquanto `streamFrames`
mexe (o watchdog do stream precisa do contador). Desktop e `/m` consomem o push
com o poll como rede de segurança (30 s / ~20 s) e reconexão a 5 s. O endpoint
GRBL ficou condicionado a `ENABLE_GRBL` para a flag não arrastar o stack GRBL para
dentro deste pack. A prova (REC instantâneo e sem poll de 5 s) exige OTA.

- `PACK_CAM` tem `ASYNC_WEBSOCKET` desligado; ligar e emitir o que o `poll()`
  já lê (ready/fps/frames/rec/clients) só quando muda. Tira um consumidor HTTP
  do caminho durante o stream e torna o REC instantâneo.

### P10 — Instrumentação igual à deles (para provar paridade) · ~2 h

**Estado: implementado na fonte (2026-11-30, item T44-P10).** O status passou a
publicar o orçamento por etapa, com os nomes que o build de referência regista
(wTime/fTime/dTime/oTime/cTime + Busy% + fps real): `sdWriteMs` (wTime),
`memcpyUs` (fTime — a cópia do frame para o pacote do gravador; o stream é
zero-copy desde o P4), `motionUs` (dTime), `recOpenMs`/`recCloseMs`
(oTime/cTime), `recFpsReal` e `busyPct`, mais `fbNullCount` e `capIntervalP95Ms`
(a cauda da janela P3, que a média esconde). Tudo sai também no push `/ws/cam`
porque é o mesmo `cameraBuildStatusJson()`. A prova em HW exige OTA.

- Eles registam, por sessão: `wTimeTot` (SD), `fTimeTot` (buffer), `dTimeTot`
  (deteção), `oTime`/`cTime` (abrir/fechar), "Busy %" e fps real no nome do
  ficheiro. Nós temos `cameraLoopPumpFeedMs` e fps do stream, mas não o
  orçamento por etapa. Sem isto, "igualar" é opinião.
- Acrescentar ao `/api/camera/status`: `fbNullCount`, `capIntervalP95Ms`,
  `memcpyUs`, `sdWriteMs` — os mesmos números que eles publicam no README.

### P11 — Política de qualidade explícita · ~1 h

**Estado: implementado na fonte (2026-11-30, item T44-P11).** O piso escondido de
18 em XGA+ foi removido: o sensor passou a receber exactamente a qualidade pedida.
Preset **Sensor** (q12, mantém o tamanho actual, fps no tecto do slider) na
prateleira de presets (S3 e P4/USB); **Eco** continua o de menor custo (q24) e q20
é o valor por omissão. O custo deixou de ser invisível: a tabela abaixo é medida
no .9, uma execução por modo/qualidade, e o `busyPct`/`memcpyUs`/`sdWriteMs`
(P10) mostram-no ao vivo.

| Modo | q12 fps | q12 B/frame | q20 fps | q20 B/frame |
|---|---|---|---|---|
| QVGA 320×240 | 9,60 | 4 681 | 9,96 | 3 629 |
| VGA 640×480 | 6,48 | 15 069 | 5,99 | 11 741 |
| SVGA 800×600 | 3,20 | 21 463 | 4,55 | 19 342 |
| XGA 1024×768 | 2,37 | 29 256 | 2,65 | 28 487 |
| UXGA 1600×1200 | 0,96 | 72 875 | 0,96 | 72 479 |

Leitura: a diferença q12↔q20 é grande em VGA (+28 % de bytes) e **desaparece em
XGA/UXGA** — precisamente onde o piso forçava q18, ou seja o slider mentia acima
de ~1 MP. Os fps desta tabela são de pouca luz (uma execução): servem para
comparar bytes/frame, não para fixar tectos de fps.

- Remover o piso escondido de 18 em XGA+ e expor o custo: um preset "Sensor"
  (q12) para quando o fps é o objectivo, mantendo q20 como "Eco". Documentar
  bytes/frame medidos por modo, como a tabela deles.

### P12 — Não fazer (por agora)

- **`fb_count 4` em 2592×1944** sem P4 (PSRAM explode).
- **Captura sempre ligada** (eles correm `processFrame` mesmo sem consumidor):
  ganha arranque quente, perde consumo e calor num pack alimentado 24/7 — a
  nossa paragem (CAM-90 no P4) é uma decisão, não um esquecimento.
- **Escrita SD síncrona no caminho de captura**: é a fraqueza deles; o nosso
  ring é melhor e deve ficar.

## 5. Plano sugerido

| Fase | Itens | Esforço | O que se espera |
|---|---|---|---|
| 1 — relógio | P1, P2, P7, P10 | ~½ dia | VGA ~13 → ~20 fps com viewer único; números que provam |
| 2 — topologia | P3, P5a | ~1 dia | fps estável sob carga; página responsiva com vídeo |
| 3 — memória e concorrência | P4, P6 | 2–3 dias | 2 viewers, ring libertado, uma cópia a menos |
| 4 — paridade funcional | P8, P9, P11 | 1–2 dias | movimento durante stream, estado instantâneo |
| 5 — estrutural | P5b | 1 dia | servidor de stream isolado (só se 5a não bastar) |

Critério de "igualar ou passar": no mesmo board, mesma cena, mesmo modo e
qualidade, com o MJPEG2SD a correr como referência — nós temos de entregar
**≥ o fps deles a igual qualidade e ≥ o mesmo fps com 2 viewers**, com
`min_free_heap` estável e zero panics numa hora. Abaixo disso, "passar" é conversa.

## 6. Armadilhas do lado deles (para não copiar às cegas)

- `fb_count 4` com init no **maior** modo assume PSRAM folgada; em placas de 2 MB
  o máximo desce para SVGA e o produto muda de comportamento conforme o hardware.
- Escrita síncrona no capture task: um cartão lento baixa o fps do **stream**
  (eles próprios medem 3× entre cartões).
- `changeXCLK` mexe no LEDC por baixo do driver da câmara (stop + reconfig +
  200 ms de espera). Funciona, mas é frágil a mudanças do driver.
- Uma stream por tarefa com stack de 3–5 KB: 4 streams = 14 KB de stack só para
  servir vídeo. Nós não temos esse orçamento no S3 com o pack completo.
- O `sustainTask[0]` serve web/playback/download **em série**: um download longo
  bloqueia o botão "Start Stream" (eles contornam com o `HEAD` que mata a tarefa).

## 7. Onde já estamos à frente

- **Gravação com ring em PSRAM** (`camera_psram_ring.h`): cartão lento não trava
  a captura. É a maior fraqueza deles e a nossa maior vantagem estrutural.
- **H.264** (P4 MIPI, raw `.264` e H.264-in-AVI) — eles não têm.
- **Init disciplinado**: spinlock, cadeia de fallback, `cameraStop()` com espera
  limitada, self-heal de stall MIPI (CAM-62). O init deles é um retry cego com
  power-cycle.
- **Cliente morto**: evicção de zombies em 20 s + `setAckTimeout(30 s)` por
  cliente. Uma stream deles fica presa até o envio falhar.
- **Documentação e testes**: `PAGES/camera.md` com backlog CAM-nn, testes
  nativos das decisões puras (`camera_stream_slots`, `camera_stream_policy`,
  `camera_stream_fps`), API documentada. Nada disto existe do lado deles.

## 8. Nota de método

O clone foi feito em `/tmp` (raso, efémero), fora do repo, e não fica como
dependência. Não houve build nem execução de firmware de nenhum dos dois lados:
as comparações de fps usam as medições já publicadas (CAM-40 nosso, README
deles) e estão identificadas como tal; o resto é análise estática de código com
referência a ficheiro e linha.
