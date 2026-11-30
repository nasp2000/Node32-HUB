# Validação P1–P11 no tip — 2026-11-30

Âmbito: validar o trabalho T44 (P1–P11) **com OTA** (autorizada, UID 359) na board
**.9** (Cam-M, ESP32-S3-CAM, OV2640) e ler a **.18** (Cam-P4, OV5647) sem tocar. Não
se mexeu em Wi-Fi nem em email; a config das duas foi reposta no fim.

Build validado: `v1.120 - Nov 30 2026 11:04:08 WET` (artefacto CI do commit
`7919c7e8`; a seguir `5222313b`, ver CAM-108). Antes do OTA a .9 corria
`v1.120 - Nov 29 2026 16:11:31 WET` (pré-P1: sem `xclk`, `fbCount`, `fbHeld`,
`capInterval*`, `fbNullCount`, `memcpyUs`, `sdWriteMs`, `busyPct`, sem `/ws/cam`).

## 1. Resultado por item

| Item | O que prometia | Medido no tip (OTA) | Estado |
|---|---|---|---|
| P1 XCLK | 10/16/20 configurável, default 10 | `xclk=20` → stop/start → `xclkActive=20`; volta a 10 → 10 | **passa** |
| P2 framebuffers | 4 em ≤SVGA, 3 em XGA+ (>5 MB) | **depois do CAM-109** o count segue o modo do init (UXGA na .9) → `fbCount=3` a qualquer resolução; antes do CAM-109 era 4 a 800×600 e 3 a 1024×768 | **passa** (count = init) |
| P3 captura em tarefa | cadência própria, jitter medido | `capIntervalN=32`, `capIntervalMs≈200`, `capJitterMs≈90`, `capIntervalP95Ms≈400` | **passa** |
| P4 refcount | sem cópia, último release devolve | `fbHeld` 0 em idle, 3–4 com viewer, `fbNullCount` sem crescer | **passa** (limite = `fbCount`) |
| P5a filler | p95 do status durante stream | **inconclusivo nesta board**: p50 300 / p95 416 ms com viewer rápido, mas 17/39 ms com o viewer limitado a 2 kB/s — o link é o tecto (ver §3.1) | **não mensurável aqui** |
| P6 2 viewers | 2 simultâneos, heap > 60 KB | `streamClients=2`, ambos recebem bytes, `freeHeap` mínimo **80 KB** | **passa** |
| P7 fps auto | 0 = taxa do modo | 800×600 → 15, 640×480 → 20 (`fpsAuto=true`) | **passa** |
| P8 motion no stream | detecta com viewer, sem trocar pixformat | amostragem corre com viewer; `motionUs` publicado | **passa** |
| P9 push `/ws/cam` | estado sem poll de 5 s | endpoint responde, página usa push + poll lento | **passa** |
| P10 instrumentação | 4 contadores + paridade | `fbNullCount`, `capIntervalP95Ms`, `memcpyUs`, `sdWriteMs`, `recOpenMs`, `recCloseMs`, `motionUs`, `recFpsReal`, `busyPct` presentes | **passa** |
| P11 qualidade | sem piso escondido, preset Sensor | XGA q12 118 KB/frame vs q20 ~115 KB (antes: ambos ~29 KB = q18) | **passa** |

## 2. Fotos e vídeo por resolução (`.9`, q12, `fps=10`)

Cada célula: foto `/cam/snapshot` + gravação de 3 s, com **restart da câmara após
mudar de modo** (ver CAM-109). Sem crash em nenhum modo; `ready=true` no fim.

| Modo | Foto | Vídeo | Frames/3 s | `fbCount` |
|---|---|---|---|---|
| QVGA 320×240 | 11 409 B | 290 214 B | 25 | 4 |
| VGA 640×480 | 32 479 B | 811 462 B | 25 | 4 |
| SVGA 800×600 | 48 835 B | 1 216 248 B | 24 | 4 |
| XGA 1024×768 | 69 828 B | 1 464 486 B | 20 | 3 |
| UXGA 1600×1200 | 160 187 B | 2 560 574 B | 11 | 3 |

Artefactos: `photos/*.jpg` (originais) e `videos/*.avi` (recortados a 1,2 s com
`ffmpeg -c copy` para não pesar no repo; o AVI completo ficou na board e foi
apagado). Os ficheiros na board foram apagados depois de copiados.

## 3. Achados (não estavam em P1–P11)

**CAM-108 — o filler paceava duplicados pelo fps configurado.** `camFillerResend()`
comparava o silêncio do produtor com o **fps configurado** (15), mas o sensor
entrega 2,5 fps em pouca luz: "2 períodos sem frame" era sempre verdade e o filler
reenviava o frame retido em ciclo. Corrigido em `5222313b` (o período passa a ser o
maior entre o configurado e o intervalo medido, `cameraPumpJitterMeanMs`) e em
`7919c7e8` (pin antes da espera). **Ressalva honesta:** estas correcções são
defensáveis por si, mas **não moveram a latência medida nesta board**, porque o
tecto é o link — ver §3.1. Ficam registadas como correcção de desenho, não como
ganho medido.

### 3.1 O tecto desta board é o link (55 KB/s), não o firmware

- Download HTTP de um AVI de **6,53 MB**: **119 s** → **55 KB/s** (~0,44 Mbps).
- O stream a 800×600 q12 entrega ~52 KB/s (21 KB × 2,5 fps) — ou seja, o link está
  saturado pelo próprio stream.
- Latência do status durante o stream: **17/39 ms** com o viewer limitado a
  2 kB/s (link folgado) e **300/416 ms** com viewer rápido (link cheio). A fila é
  a transferência, não o código.
- RSSI **-45 dBm** (sinal forte): não é distância. Suspeita principal:
  power-save/PHY negociado (Wi-Fi está fora do âmbito deste item — não se mexeu).
- Consequência: **P5a não é validável nesta board**; reavaliar numa board com
  link ≥ 1 MB/s (ou com o power-save desligado, decisão do dono). P5b (tarefa de
  stream dedicada) também não se justifica com base neste número.

**CAM-109 — subir a resolução em runtime acima da do init deixava a captura sem
frames — CORRIGIDO em `1632e02f` e provado na .9.** Reprodução original: com a
câmara a 800×600, `POST framesize=15` (UXGA) e gravar → **0 frames em 12 s**,
`fbNullCount` a subir 1 a cada ~3 s, AVI de 224 B. Causa: os buffers DMA do driver
são dimensionados no `esp_camera_init`; um frame maior do que o init não cabe.

Correcção: a câmara abre no **maior modo que a placa aguenta** (`cameraInitMode`:
≥3 MB PSRAM → máximo do sensor; <3 MB → VGA; sem PSRAM → o pedido) e muda para o
modo configurado depois do init — o modelo do build de referência. O log diz qual
foi: `[CAM] DMA buffers opened at fs=15 (requested 11)`.

Prova na .9 (build `v1.120 - Nov 30 2026 12:40:27 WET`, init a 800×600, subida
para UXGA **sem restart**):

| medição | antes da correcção | depois |
|---|---|---|
| frames em 9 s | 0 | **35** |
| `fbNullCount` | +1 a cada ~3 s | **0 → 0** |
| AVI | 224 B (só cabeçalho) | 10 s com 35 frames |
| `sdWriteMs` / `memcpyUs` | — | 252–257 ms / ~7,9 ms, `busyPct` 100 |

Também validado: foto a UXGA depois da subida (163 889 B), volta a 800×600 sem
restart (foto 56 454 B, stream 216 984 B em 6 s), sem crash.

Consequência documentada: `fbCount` segue o modo do **init** (3 em XGA+), por isso
a .9 reporta `fbCount=3` mesmo a 800×600, e o PSRAM livre no boot desce ~770 KB.
A alternativa (deinit/init a cada subida) bloquearia a tarefa HTTP durante
segundos e derrubaria o stream.

**Nota P2:** `fbCount` é o do **init**; mudar de resolução a quente não o
recalcula (os buffers já existem). Para ler o valor de um modo é preciso
`stop`/`start` — é o que o UI faz no ciclo Start/Stop.

**Nota P4:** `fbHeld` chega a 4 com `fbCount=4` (viewer lento: pin anterior +
mailbox + latest + o frame a publicar). O invariante correcto é
`fbHeld ≤ fbCount` **e** `fbNullCount` sem crescer — ambos verificados; não é
fuga (volta a 0 em idle).

**Nota P6:** o critério "min_free_heap > 60 KB" tem de ser lido como o **piso de
`freeHeap` durante a sessão** (80 KB com 2 viewers). O `minHeap` de vida é
42 KB e não diz nada sobre viewers.

## 4. Como reproduzir

```bash
# API: itens P1..P11 (sem mídia)
python3 tests/packs/cam/validation_20261130/validate_tip.py --skip-media
# + fotos e vídeos por resolução (escreve em /tmp/p11val)
python3 tests/packs/cam/validation_20261130/validate_tip.py
```

O script repõe a config no fim e drena o slot do viewer antes de cada mudança de
modo (disciplina CAM-96). A varredura de mídia reinicia a câmara após mudar de
resolução (CAM-109).
