# ESP32-P4 — análise de dois repositórios externos

Data: 2026-11-28. Âmbito: **leitura e análise apenas** — nada implementado, nenhum
build, nenhum OTA, nenhum bump de versão. O objectivo é responder à pergunta: há
optimizações ou ideias aproveitáveis para o suporte ESP32-P4 do Node32-HUB?

Repositórios lidos (clones rasos, efémeros, fora do repo):

| Repo | Commit lido | Data | Tamanho |
|---|---|---|---|
| https://github.com/OLIMEX/ESP32-P4-PC | `e0c1712a` | 2026-10-09 | 169 MB (inclui KiCad/Gerbers) |
| https://github.com/jthwho/bmds | `ef05be9f` | 2026-11-21 | 84 MB |

## 0. Resposta curta

**Sim, há material útil — mas quase nada é código para copiar.** O valor está em
medições e armadilhas do *mesmo silício* que usamos (P4, 32 MB PSRAM HEX a 200 MHz,
IP101 RMII, MIPI CSI, 2D-DMA/PPA/JPEG/H.264), não em APIs: o BMDS corre em ESP-IDF
6.1 nativo e o nosso firmware em Arduino 3.3.5/3.3.12 (IDF 5.5.x).

Três fontes de valor, por ordem:

1. **`bmds/docs/platforms/esp32p4.md`** — 1395 linhas de medições datadas sobre o P4,
   com o que falhou, como foi descoberto e onde é usado. É o documento mais valioso
   dos dois repos e o único que não existe equivalente público.
2. **`bmds/docs/HARDWARE.md`** — factos da placa Olimex e do chip; várias armadilhas
   de periféricos (USB, Ethernet, SD) que se aplicam ao nosso DEV-KIT.
3. **Os exemplos Arduino/IDF da Olimex** — um exemplo Arduino *funcional* de
   MIPI-DSI + LVGL no P4, e um self-test de placa com PASS/WARN/FAIL.

Top 3 por ganho/esforço (detalhe no §5): **timeout no PPA da visão** (evita um
travamento silencioso permanente), **robustez do RX Ethernet** (a armadilha do DFF
do EMAC, que produz "Ethernet morre até reboot") e **orçamento de imagem no build**
(hoje a app P4 está a 3,46 MB de 5 MB e nada falha o build se crescer).

## 1. Repo A — OLIMEX/ESP32-P4-PC

### 1.1 O que é

Repositório de **hardware + software de exemplo** da placa ESP32-P4-PC da Olimex:
P4 com 4 portas USB-A atrás de um hub FE1.1s, HDMI via bridge LT8912B, MIPI CSI,
MIPI DSI, Ethernet com PoE passivo, LiPo e áudio ES8311. Não é um firmware: são
exemplos de referência e ficheiros de produção.

```
HARDWARE/ESP32-P4-PC-Rev.B|Rev.C   KiCad, BOM, Gerbers, PDF do esquema
DOCUMENTS/                         manual do utilizador (PDF/ODT), fotos
SOFTWARE/Arduino/
  ESP32-P4-PC-MIPI-LCD-Arduino/    DSI + LVGL (o mais interessante p/ nós)
  ESP32-P4-PC-blink-serial-demo/
  ESP32-P4-PC-and-USB-LTE4G-EU/    modem USB (exemplo de host USB)
SOFTWARE/ESP-IDF/
  p4_board_demo/                   demo + hardware check (IDF 5.5.5)
  p4_production_test/              teste de produção + sdkconfig "bom"
```

### 1.2 Pontos relevantes para nós

**a) Exemplo Arduino de MIPI-DSI + LVGL** (`SOFTWARE/Arduino/ESP32-P4-PC-MIPI-LCD-Arduino/`)

- Arduino core **3.3.8**, `ESP32_Display_Panel` **1.0.4**, `ESP32_IO_Expander` 1.1.1,
  `esp-lib-utils` 0.3.0, **LVGL 8.4.0** (explicitamente *não* LVGL 9).
- Painel ST7701 480×640, **framebuffer RGB888 = 921 600 B em PSRAM** — sem PSRAM o
  arranque pára com `lcd.dsi: no memory for frame buffer`. Uma lane DSI a
  **500 Mbps** e DPI a **16 MHz**.
- O caminho é RGB888: o LVGL desenha RGB565 e o port local (`lvgl_v8_port.cpp`)
  converte **cada área suja** para RGB888 antes de copiar para o framebuffer. É
  CPU a converter pixéis — num pack futuro com painel, a conversão devia ir por
  PPA/2D-DMA (ver §2.3 e §5, P11).
- Duas revisões do painel: V1 tem expander PCA9536 em 0x41 (reset/backlight), V2 não.
  Seleccionável por `OLIMEX_MIPI_LCD_VERSION` em `esp_panel_board_custom_conf.h`.
- `arduino-esp32-boards.local.txt` desliga DTR/RTS do monitor série do Arduino IDE:
  no Windows, fechar o Serial Monitor reiniciava a placa. Truque de bancada, não de
  firmware.
- Aviso de variante de chip: "Before v3.00" para silício rev 1.3 — o mesmo cuidado
  que já temos no `platformio.ini`.

**b) Demo/self-test ESP-IDF** (`p4_board_demo/`, IDF **v5.5.5** — a mesma geração
do nosso core P4):

- HDMI 1280×720@60 RGB888 com **DPI a 80 MHz** via LT8912B; SD nativo **4-bit a
  20 MHz** (o antigo 400 kHz só serve para init); host USB com pen FAT32; loopback
  ES8311 (mic→auscultador); IP101 + DHCP + ping; resumo final **PASS/WARN/FAIL/SKIP**
  com o botão BOOT como única entrada. Um binário merged pronto em `binary/`.
- O `lan_test` tem **defaults de Kconfig errados** (MDC 41, MDIO 40, reset −1); os
  valores correctos para esta placa estão no `sdkconfig` committed (MDC 31, MDIO 52,
  reset 51) — que são exactamente os nossos `ETH_RMII_MDC_PIN=31`,
  `ETH_RMII_MDIO_PIN=52`, `ETH_RMII_PHY_RESET_PIN=51`. Confirma que o nosso mapa
  RMII/IP101 está certo e que os exemplos do vendor não são fonte de verdade.
- O exemplo de flash do README usa `--flash_mode dio --flash_freq 40m` apesar de a
  placa ter flash QIO a 80 MHz: o binário de demonstração é conservador, não um
  limite.

**c) `p4_production_test/`** — o mesmo tipo de teste com um `sdkconfig` marcado como
"known-good" e uma cópia do BSP `esp32_p4_function_ev_board`. Útil como referência
de configuração de P4 rev < 3, não como código.

**d) `HARDWARE/`** — esquema KiCad Rev B/C, BOM, Gerbers e PDF. Se algum dia
desenharmos uma carrier P4, é a referência pública mais próxima do nosso DEV-KIT
(mesmo PHY IP101, mesmo hub FE1.1s na variante PC, mesmo tipo de mux de alimentação).

### 1.3 O que é transferível

| Conceito | Para onde |
|---|---|
| Stack Arduino 3.3.x + `esp_panel` + LVGL 8.4 a funcionar em DSI no P4 | Só se um pack P4 ganhar painel MIPI-DSI/HDMI; hoje nenhum tem |
| Framebuffer RGB888 em PSRAM (921 600 B) e conversão por área suja | Dimensionar PSRAM antes de prometer um painel; converter com acelerador, não CPU |
| Timings DSI (1 lane 500 Mbps, DPI 16 MHz) e init ST7701 | Ponto de partida para um painel futuro, nunca copiar sem o datasheet do painel |
| Self-test PASS/WARN/FAIL/SKIP com botão físico | Forma útil para um `/api/selftest` dos packs P4 (§5, P10) |
| Defaults de exemplo do vendor podem estar errados | Regra já nossa; confirma-se outra vez |

### 1.4 O que não se aplica

- **Nada do hardware Olimex específico**: LT8912B, hub FE1.1s, ES8311 (e o seu
  mono invertido), PoE, LiPo/charger, UEXT/EXT1, LED no GPIO2, cristal de 32,768 kHz
  nos GPIO0/1. O nosso board é o **ESP32-P4-Module-DEV-KIT**.
- O exemplo LVGL é para um painel de 480×640 que não temos; a nossa camada de ecrã é
  header-only por perfil e não usa LVGL.
- `esp_panel`/`esp32_io_expander`/`lvgl` não estão nas nossas `lib_deps`: adoptar
  implicaria SBOM/THIRD_PARTY_NOTICES e validação de licenças (Apache-2.0/MIT), o
  que só faz sentido com hardware e pack definidos.
- O `boards.local.txt` é uma correcção do Arduino IDE no Windows; nós não usamos o
  IDE nem scripts que abram a porta série.

## 2. Repo B — jthwho/bmds

### 2.1 O que é

**BMDS ("Bare Metal Do Stuff")**: um sistema operativo completo para a placa Olimex
ESP32-P4-PC — kernel FreeRTOS via ESP-IDF, VFS (FAT/exFAT/littlefs/ROM/tmpfs),
shell BusyBox, sistema de janelas + toolkit, loader de programas ELF, rede
(DHCP/DNS/mDNS/NTP/SSH/SFTP), pacotes assinados, updater com firmware de recovery,
áudio/síntese/MIDI, jogos e Doom. C++20, 43 componentes, ESP-IDF **v6.1**
(commit `827cc622`, GCC 16.1), silício **rev 1.3** (pré-v3), HDMI 1280×720, 32 MB
PSRAM, 16 MB flash, sem rádio.

Não é um produto nosso nem concorrente: é uma fonte de **medições de baixo nível**.

### 2.2 Arquitectura e tooling que valem a pena conhecer

- **Componentes independentes** com um `bmds_board` que isola a placa — o mesmo
  princípio dos nossos packs (`pack_*.h`) e perfis de display.
- **Partições** (16 MB): `ota_0` 4 MB, `ota_1` **1,375 MB = firmware de recovery**,
  `otadata`, `/flash` littlefs 512 K para configuração persistente, `/rom` 10 MB
  mapeado em place. O recovery é o que nós não temos: um update interrompido tem
  uma segunda app que o termina.
- **Updates assinados** (`tools/mkupdate`, `tools/bmds-update`), com chave de
  desenvolvimento e modo de aceitação de chaves; o nosso OTA já assina RSA-2048 +
  SHA-256 (`sign_firmware.py` / `ota_security.cpp`) — falta-nos só o recovery.
- **Tooling de diagnóstico**: `bmds-prof` (perfil por amostragem), `bmds-panic`
  (converte o panic guardado no log em backtrace com o ELF desse build), `elfcheck`,
  `gen-iochip.py` (gera tabelas de pinos a partir dos headers do IDF), e o
  `check_sizes` referido no `esp32p4.md` (orçamento do bootloader). O padrão "o build
  falha se não couber" é directamente aplicável (§5, P3).
- **Build reprodutível**: `-fdebug-prefix-map` por componente, normalização de
  caminhos, comparação byte a byte entre worktrees. Interessante, não urgente.
- **`sdkconfig.defaults`** documenta o que o P4 pré-v3 precisa
  (`CONFIG_ESP32P4_SELECTS_REV_LESS_V3`, PSRAM a 200 MHz, main task 6144, linha L2 de
  128 B, QIO). Serve para comparar com o que o nosso core já traz (§4).

### 2.3 O documento que interessa: `docs/platforms/esp32p4.md`

1395 linhas, organizadas por tema, cada entrada com o que é verdade, como foi
descoberto e onde é usado. Resumo do que toca no **nosso** firmware (o resto está
em §2.5). Referências `§` são as secções do próprio documento.

**Caches, DMA e PSRAM (§3, §4)**

- Antes de um DMA ler memória escrita pela CPU: *write-back* da cache. Antes de um
  DMA escrever: garantir que não há linha suja por cima e invalidar depois. Um
  buffer recém-alocado pode conter linhas sujas de outro dono — foi assim que o
  encoder JPEG deles corrompia imagens ao acaso.
- `esp_cache_msync()` custa **4–5 µs por chamada** (e ~7 µs por invalidação de
  PSRAM, independentemente do tamanho: a cache é varrida, não o intervalo). Cada
  operação corre com interrupções desligadas. Conclusão: **agrupar** sincronizações,
  nunca uma por página/linha.
- Linhas: **L1 = 64 B, L2 = 128 B** (quando `CONFIG_CACHE_L2_CACHE_LINE_128B=y`).
  No nosso core a linha L2 é de 64 B (ver §4) — alinhar a 64 e nunca assumir 128.
- CPU a ler PSRAM: **~70–84 MB/s**; cópia CPU PSRAM→PSRAM ~28 MB/s por sentido.
  Acesso em ordem de coluna estraga a cache: rodar uma imagem custa **1525 ms
  percorrendo linha a linha vs 277 ms em tiles de 32×32**. Regra: percorrer por
  linhas/tiles, nunca por coluna.
- As duas cores partilham **uma só L1 de dados**: trabalho *memory-bound* não
  escala com duas cores; só o aritmético escala.
- Fragmentação de PSRAM: depois de uma falha grande, 30 MB livres mas **nenhum bloco
  acima de 13 MB até reboot**. Buffers grandes tomam-se cedo, no arranque — que é o
  que já fazemos com a slot de 1080p.

**Aceleradores (§4)**

- **JPEG**: só *baseline*; escreve a imagem com cada lado arredondado ao MCU (8 ou
  16); buffers de saída alinhados à linha de cache **em endereço e tamanho**; pedir
  um formato que o codec produza (BGR24/RGB24/RGB565) para descodificar directamente
  no buffer da aplicação — qualquer outro formato duplica a memória.
- **PPA**: factores de escala em **16 avos** (não há tamanhos exactos); o scaler
  interpola (bilinear) e é lento (~30–34 Mpixel/s a ampliar, 14,8 a 1×); não há
  *nearest neighbour*; entrada YUV *full-range* recusa 4:2:2 nesta revisão e **nunca
  termina** em 4:2:0 — e em modo *blocking* a chamada **espera para sempre**. Usar
  modo não-bloqueante com callback e timeout (ver §5, P1).
- **2D-DMA**: 3 canais TX e 2 RX nesta revisão; ~**150 µs de overhead por job**
  (fila, canais, callbacks, syncs) — juntar muitas peças num só job; um job preso
  não pode ser retirado da fila e bloqueia os seguintes até restart; descritores TX e
  RX podem ter formas diferentes (repetir linhas sem copiar); cópias para buffers de
  display exigem x/larguras em colunas de 4 pixéis.
- **H.264**: o `HARDWARE.md` lista o encoder H.264 entre os aceleradores, mas o
  documento de pitfall não o mede. A nossa utilização (`esp_h264` com
  `aligned_calloc(16)`) segue o requisito da biblioteca; não trocar para 64 B sem
  confirmar o requisito do `esp_h264`.

**Ethernet MAC / IP101 (§4a')** — relevante porque **o nosso board P4 tem IP101 RMII**

- Uma FIFO de recepção de **256 B** e outra de transmissão de ~256 B: *store-and-
  forward* tem de ficar **desligado**; com ele ligado, a inserção de checksum no TX
  só está correcta até frames de ~264 B e o descritor não reporta erro (segmentos
  TCP chegavam com checksum mau).
- **O DMA do EMAC não consegue transmitir a partir de PSRAM**: frames lidos de
  PSRAM sofrem *underflow* (TDES0 bit 1) em todos os frames maiores que a FIFO.
  Buffers de TX (e tudo o que seja enviado in place) têm de estar em RAM interna.
- **DFF (disable flush)**: com o *flush* ligado — a escolha do ESP-IDF — uma fila de
  recepção que fique vazia sob flood pode **encravar o caminho de RX para sempre**;
  o registo de debug fica em 0x340 e tudo depois conta como overflow. Um stall de
  5 ms da task de RX num flood bastou. Com DFF ligado, 20 stalls de 3–50 ms não
  encravaram. O nosso código só recupera de *link down* / perda de IP; um RX
  encravado com link *up* e IP válido não é detectado (§5, P2).
- Um IRQ de RX **por frame** esfomeia a task em rajadas de frames pequenos (64 B à
  velocidade da linha = um a cada 6,7 µs): mascarar RX desde o primeiro até a fila
  estar drenada.
- Descritores de 64 B, lidos/escritos pela **vista não-cacheada** (`+0x40000000`);
  só 8 filtros de endereço além do da estação; sem AV/queues extra; PPS do 1588 não
  chega a um pino antes da rev 3.
- O PHY não tem linha de interrupção: o link é lido por polling (~1 Hz) — é o que já
  fazemos. O PHY mantém o link durante um reset do ESP; depois do link voltar, o
  switch pode não encaminhar durante 13–22 s (spanning tree) — **não confundir com
  avaria nossa**.

**USB (§4d, `HARDWARE.md`)**

- Dois PHYs full-speed: USB-Serial/JTAG no PHY 0 (GPIO24/25, USB-C) e o controlador
  OTG no PHY 1 (GPIO26/27). O swap de PHY (`LP_SYS.usb_ctrl`) **sobrevive a
  `esp_restart()` e a panics** — quem o fizer tem de o limpar no arranque.
- **A biblioteca de host USB do ESP-IDF não implementa *split transactions***: um
  dispositivo low-speed atrás de um hub high-speed falha a primeira transferência.
  O TinyUSB (que o BMDS usa) implementa. O nosso UVC usa isoc — que o USB 2.0 nunca
  divide — e o nosso próprio código já recusa isoc full-speed atrás de hub; a regra
  "FS atrás de hub não conta" é mais geral do que só isoc.
- **FIFO do USB-Serial/JTAG**: TX e RX partilham um registo. No P4, o
  `usb_serial_jtag_ll_write_txfifo()` do IDF faz *read-modify-write*, pelo que **cada
  byte transmitido com input pendente destrói um byte de RX**. O BMDS escreve a FIFO
  directamente. Vale a pena verificar se o nosso core (HWCDC) usa este caminho (§5,
  P7).
- Abrir a porta série com DTR/RTS a passar por baixo (pyserial com defaults errados)
  dá `rst:0x17 (CHIP_USB_UART_RESET)`; um reset com DTR alto deixa o chip **no loader
  ROM**, sem consola. O botão RESET re-enumera o `ttyACM`; um reset por RTS não.

**Flash, OTA e pilha (§5)**

- **Um erase de sector mantém a cache desligada 45 ms em típico, 400 ms no pior
  caso**; o IDF só cede entre sectores. Qualquer coisa que tenha de responder nesse
  intervalo (áudio, captura, UART) perde eventos, a menos que o ISR esteja em IRAM e
  só toque RAM interna.
- Interrupções podem esperar **até ~600 µs** (410 µs em sistema calmo). Uma FIFO de
  UART de 128 B não cobre isso acima de ~1 Mbaud; acima disso, UHCI/DMA.
- **Tudo o que escreve flash ou desliga caches precisa de pilha em RAM interna**:
  `esp_ota_set_boot_partition()`, `esp_partition_erase/write/read()` fazem assert se
  a task tiver a pilha em PSRAM (`esp_task_stack_is_sane_cache_disabled`).
- A stack da main task é **3584 B por omissão** e um arranque real do BMDS usou
  3360–3952 B (FatFs cria ficheiros e lê directórios) — subiram para 6144. A nossa
  main task está a 4096 (§4) e o nosso `loopTask` a 16384, o que é folgado, mas o
  caminho de arranque do IDF (antes do `setup()`) continua a ser o de 4096.
- *Flash auto-suspend* provoca *faults* de leitura nesta placa; fica desligado (default).
- Bootloader limitado a 24 KB com a tabela de partições em 0x8000 — a nossa tabela
  está em 0x8000 como a deles, e o IDF verifica o tamanho do bootloader no build.
- QIO: o IDF escreve `dio` no header da imagem mesmo com QIO e o bootloader muda para
  quad no arranque (o nosso core já tem `CONFIG_ESPTOOLPY_FLASHMODE_QIO=y` com
  `FLASHMODE="dio"` — exactamente o mesmo comportamento).

**FreeRTOS/CLIC e compilador (§4c, §5a, §7)**

- Nesta revisão, mascarar interrupções não é trocar um CSR: o *threshold* do CLIC é
  um registo mapeado em memória, e uma secção crítica do IDF custa **~283 ciclos**
  (a do BMDS 178; até ~1000 ciclos no caminho completo). Atómicos com ordem
  sequencial custam ~25 ciclos cada.
- Uma task fica **presa à core onde usa FPU/PIE pela primeira vez** (save lazy).
  Não é problema nosso hoje, mas explica variância de benchmarks.
- Sem FPU de dupla precisão: `double`, `sinf/cosf/powf` e constantes sem sufixo são
  software. Só relevante em caminhos quentes (DSP, geometria) — a nossa visão não
  faz math por pixel.
- `-O2` nos loops internos (as nossas TUs já compilam `-O2`); `esp_timer_get_time()`
  faz uma **divisão de 64 bits em software (~794 ns)** e `esp_random()` custa
  **~56 µs por palavra** (pede as frequências à clock tree em secção crítica).
  `millis()`/`micros()` do Arduino passam por `esp_timer_get_time()` (§5, P6).
- PIE (SIMD do P4): só x8–x15/x24–x31 como endereços; acessos de 128 bits
  desalinhados **perdem os 4 bits baixos** sem config (`esp.movx.w.cfg` = 3, uma vez
  no boot, nunca à volta de um kernel); `vadd/vsub` saturam; **sem float**; nunca
  num ISR; buffers de 128 bits só em L2/PSRAM — **não** em LP RAM nem TCM, e
  `MALLOC_CAP_INTERNAL` pode devolver LP RAM (kernel 20× mais lento e lixo). O
  *hardware loop* (`esp.lp.setup`) **não é seguro em rev < 3**: usar loops com
  branch.
- Um `std::atomic` fora de linha chamado de um ISR em IRAM dá *cache error* durante
  escrita de flash: em IRAM usar os builtins. Um panic numa task de pilha pequena
  pode pendurar o handler (sem saída, reset pelo watchdog).

### 2.4 O que é transferível

| Conceito/medição | Aplicação concreta em nós |
|---|---|
| PPA bloqueante pode esperar para sempre | §5 P1 — timeout no hook de visão |
| Encravamento do RX do EMAC por DFF + FIFO 256 B | §5 P2 — watchdog de RX + investigar DFF |
| Fila de TX do EMAC não pode ser PSRAM; SF off; checksum só em frames pequenos | Regras para qualquer envio directo futuro; não ligar SF |
| Erase de 45 ms com cache desligada; APIs de flash exigem pilha interna | §5 P5 — não gravar LittleFS durante gravação/streaming; OTA só com a câmara parada |
| PSRAM: 70–84 MB/s, tiles em vez de colunas, fragmentação, buffers grandes cedo | §5 P4 — orçamento e padrão de acesso |
| Alinhamento/agrupamento de `esp_cache_msync` e linhas de 64 B no nosso core | §5 P4 |
| `esp_timer_get_time` ~0,8 µs; `esp_random` ~56 µs | §5 P6 |
| JPEG baseline, lados arredondados ao MCU, formatos nativos | Se algum dia descodificarmos JPEG no P4 (hoje não descodificamos: capturamos/gravamos MJPEG e H.264) |
| 2D-DMA: ~150 µs/job, juntar peças, 4 pixéis de alinhamento | Se acelerarmos crop/scale/overlay |
| USB host sem splits; FIFO do USB-Serial/JTAG | §5 P7/P8 |
| Self-test PASS/WARN/FAIL; orçamento de imagem; recovery partition | §5 P10/P3/P12 |
| Medir antes de optimizar; documentar a medição junto da decisão | Metodologia: já temos `HISTORIC/` e docs por pack |

### 2.5 O que não se aplica

- **Todo o BMDS enquanto sistema**: kernel de processos, syscalls/ABI, loader ELF,
  sistema de janelas/GUI, shell, VFS, pacotes, SSH/SFTP, áudio/síntese/MIDI,
  apresentador, jogos, Doom, fala. Não temos (nem queremos) um SO.
- **Protecção U-mode/PMP/PMA, stack guard, vectores CLIC, MMU windows para páginas
  de programas** — §5a: é trabalho de kernel, irrelevante para um firmware Arduino.
- **Específico do ESP-IDF 6.1**: mbedTLS 4.1/PSA, split `esp_hal_*`, acquire/release
  de fontes de clock, `esp_sys_event`, renomes do DW-GDMA/PARLIO, bug de fallback
  `ota_1` do bootloader v6.1-dev-1, PARLIO/caches. O nosso stack é IDF 5.5.
- **Caminhos de silício v3** (400 MHz, GRAY8 no PPA, PPS no pino, `mintthresh`):
  só interessam se o chip for v3; confirmar a revisão (banner/esptool) antes de
  planear para ela.
- **Hardware Olimex**: LT8912B/HDMI, hub FE1.1s, ES8311, PoE, LiPo, UHS-I/brownout
  do cartão, LDO4 do cartão SD, GPIO35 com três funções, cristal nos GPIO0/1.
- **Itens que só se mudam reconstruindo o core Arduino** (as nossas libs são
  pré-compiladas com o `sdkconfig` do core): linha L2 de 128 B, ISR de UART em IRAM,
  `MBEDTLS_HAVE_TIME_DATE`, `SPIRAM_ALLOW_NOINIT`, stack da main task, auto-suspend,
  modo QIO. Ficam como "verificar/aceitar", não como tarefa de código.
- **O exemplo DSI da Olimex como código**: outro painel, outra placa, e traria
  `esp_panel`+LVGL para o SBOM sem hardware que o justifique.

## 3. O que já está certo no nosso firmware (não "corrigir")

Comparado com as armadilhas acima, estes pontos já estão do lado bom — não mexer sem
evidência:

- **CNC P4 usa só USB Host** (sem UART): não está exposto à perda de bytes de UART
  durante escritas de flash.
- **Gravação em SD em blocos de 16 KB** (`CAM_AVI_IOBUF_SIZE 16384`): o BMDS mediu
  que peças não alinhadas (16 000 B) custam +26% por causa das escritas parciais.
- **Buffers de frame da câmara em PSRAM com `MALLOC_CAP_SPIRAM`**, dois buffers V4L2
  e `VIDIOC_S_DQBUF_TIMEOUT` quando o core o suporta — evita o bloqueio eterno do
  `DQBUF` descrito pelo BMDS.
- **Saída H.264 alocada com `esp_h264_aligned_calloc(16, …)`** e fallback para SW:
  segue o requisito da biblioteca; o BMDS não mede `esp_h264`.
- **`ARDUINO_LOOP_STACK_SIZE=16384`** e `-O2` nas nossas TUs.
- **OTA assinado** (RSA-2048 + SHA-256, `sign_firmware.py` + `ota_security.cpp`) com
  `esp_ota_mark_app_valid_cancel_rollback()`; slots de 5 MB + coredump 64 KB.
- **Ring de telemetria em PSRAM** com escrita em ficheiro por cadência — o padrão
  certo para não escrever flash a cada amostra.
- **Mapa RMII/IP101** igual ao que o BMDS confirma como correcto (MDC 31, MDIO 52,
  reset 51, PHY 1).

## 4. O que o nosso core P4 realmente configura

Do `sdkconfig` que acompanha o core Arduino P4 instalado
(`~/.platformio/packages/framework-arduinoespressif32-libs/esp32p4/sdkconfig`;
o build P4 usa a variante `esp32p4_es`, com os mesmos valores), para as propostas
assentarem em factos e não em suposições:

| Opção | Valor no nosso core | Implicação |
|---|---|---|
| `CONFIG_CACHE_L2_CACHE_SIZE` | `0x20000` (128 KB) | — |
| `CONFIG_CACHE_L2_CACHE_LINE_128B` | **`is not set` → 64 B** | alinhar a 64; o ganho de 128 B do BMDS não está disponível sem rebuild do core |
| `CONFIG_SPIRAM` / `SPEED_200M` / `MODE_HEX` | y / y / y | igual ao BMDS; 32 MB a 200 MHz |
| `CONFIG_ESPTOOLPY_FLASHMODE_QIO` / `FLASHFREQ_80M` | y / y (header diz `dio`) | mesmo comportamento QIO-com-header-dio |
| `CONFIG_FREERTOS_HZ` | 1000 | igual |
| `CONFIG_ESP_MAIN_TASK_STACK_SIZE` | 4096 | abaixo dos 6144 do BMDS; o nosso `loopTask` é 16 KB |
| `CONFIG_COMPILER_OPTIMIZATION_SIZE` | y | `-Os` no core; as nossas TUs passam a `-O2` |
| `CONFIG_UART_ISR_IN_IRAM` | **`is not set`** | UART pode perder bytes durante escrita de flash |
| `CONFIG_MBEDTLS_HAVE_TIME_DATE` | **`is not set`** | certificados expirados passam (só relevante se um pack P4 ligar SMTP/TLS; CAM_P4 tem SMTP off) |
| `CONFIG_SPI_FLASH_AUTO_SUSPEND` | **`is not set`** | já coincide com o que o BMDS recomenda |

Imagem actual do `esp32p4cam`: **3 630 528 B (3,46 MiB) em 5 MiB** → 1,54 MiB livres,
30,8%. É este o número que justifica o P3.

## 5. Propostas ordenadas por ganho/esforço

Nada disto está implementado — **excepto P1–P10 (2026-11-29)**; P11 está
**bloqueado por hardware** (plano no §5) e P12 está **parcial** (prefix-map feito;
recovery e builds bit-idênticos bloqueados, ver §5). Ordem = ganho por unidade de
esforço; "S/M/L" é esforço de engenharia, não prazo.

| # | Proposta | Ganho | Esforço | Risco |
|---|---|---|---|---|
| P1 | Timeout no PPA da visão | Elimina travamento silencioso permanente do hook | S | Baixo |
| P2 | Robustez do RX Ethernet (DFF + watchdog) | Remove a classe "Ethernet morta até reboot" | M | Médio (registo) |
| P3 | Orçamento de imagem no build | Impede um release que não cabe/OTA | S | Nenhum |
| P4 | Disciplina de PSRAM (alinhamento, tiles, blocos cedo) | Throughput e menos stalls na câmara | M | Baixo |
| P5 | Flash vs tempo real (gravação/OTA) | Sem frames perdidos; OTA sem asserts | M | Baixo |
| P6 | Cache de `millis()`/`micros()` nos caminhos P4 | Alguns % de CPU no loop e no pump | S | Muito baixo |
| P7 | Verificar FIFO do USB-Serial/JTAG | Consola de comandos fiável | S→M | Baixo |
| P8 | Regra "FS atrás de hub" documentada | Evita beco sem saída num pack futuro | S | Nenhum |
| P9 | PIE/SIMD para kernels de visão | **Não aplicável agora** (sem kernel CPU-bound; ver §5) | — | — |
| P10 | `/api/selftest` PASS/WARN/FAIL/SKIP nos packs P4 | **Implementado** (System → Summary + API) | M | Baixo |
| P11 | Painel DSI/HDMI num pack P4 | **Bloqueado por hardware** (sem painel; plano §5) | L | Alto |
| P12 | Tooling: recovery partition, build reprodutível | **Parcial**: prefix-map feito; recovery e bit-idêntico bloqueados | M/L | Médio |

### P1 — Timeout no PPA da visão (S) — implementado (2026-11-28)

`camera_p4_vision.cpp:106` usa `PPA_TRANS_MODE_BLOCKING`. O BMDS documenta que, numa
situação em que o PPA não completa (entrada YUV *full-range* 4:2:0), o modo
bloqueante **espera para sempre**. No nosso caso o efeito não é crash: a task
`p4vision` (core 1, 4 KB) fica pendurada, os contadores congelam, `infer fps` vai a
zero e o resto do firmware continua — o pior tipo de falha, silenciosa.

Proposta: passar a `PPA_TRANS_MODE_NON_BLOCKING` com callback + semáforo e timeout
(100–250 ms), contar timeouts e, após N consecutivos, marcar `s_ppaOk=false` e
registar **uma** mensagem (com `bypassDedup`) no monitor. Validar com o burst de
dataset e com stream a 1080p.

**Implementação.** `camera_p4_vision.cpp`: SRM não-bloqueante com semáforo binário
dado no callback de conclusão (ISR do dma2d RX-EOF), espera limitada a **250 ms** e
**3 falhas consecutivas** (timeout ou `ESP_FAIL`, que com uma única slot pendente
significa que o job anterior ainda a segura) → `s_ppaOk=false` e um único WARN com
`bypassDedup`. A task deixa de desenqueuear um frame 1080p por segundo quando o PPA
está morto, e o pill de preprocess cai a 0 em vez de mostrar fps antigo. A decisão
`cameraVisionPpaShouldDisable()` ficou no header puro com teste nativo. Falta a
validação em bancada (burst + stream 1080p) — este ambiente não tem hardware.

### P2 — Robustez do RX Ethernet (M) — implementado (2026-11-28)

Três factos do BMDS aplicáveis ao nosso IP101: (a) com *flush* ligado (DFF=0,
escolha do IDF) uma fila de RX vazia sob flood encrava o receptor para sempre;
(b) a FIFO tem 256 B, pelo que *store-and-forward* e checksum offload em frames
grandes não são opção; (c) um IRQ por frame esfomeia a task em rajadas pequenas.

O nosso `ethernet.cpp` recupera de *link down* e de perda de IP, mas não de "link up,
IP válido, zero RX". Proposta em duas partes:

1. **Confirmar** o valor de DFF no IDF 5.5 que o nosso core usa (ler o registo depois
   do `ETH.begin()`, ou o `emac_hal.c` dessa versão) e, se estiver em *flush*,
   experimentar DFF=1 numa build de bancada com um flood controlado. É um *poke* de
   registo sensível à versão: guardar por target P4 e por versão de IDF, com
   comentário e teste.
2. **Independente do DFF**: contador de pacotes RX + watchdog — se o link está *up*,
   há IP, há um cliente à espera e o contador não mexe há N segundos, forçar
   reinit do EMAC (o caminho já existe) e registar no monitor. Isto transforma um
   encravamento permanente num blip recuperável.

Validar com flood UDP/HTTP pequeno (`iperf`/`ab`) e com a página aberta; medir
antes/depois. Não mexer no mapa de pinos.

**Implementação.** Confirmado no IDF **5.5.5**: `components/hal/emac_hal.c`
(`emac_hal_init_dma_default`) chama `emac_ll_flush_recv_frame_enable(..., true)`,
que escreve `dis_flush_recv_frames = !enable` → **DFF=0 (flush ligado)**. Em
`ethernet.cpp`, depois do `ETH.begin()`:

- **DFF**: `EMAC_DMA.dmaoperation_mode.dis_flush_recv_frames = 1`, guardado por
  target P4 **e** `ESP_IDF_VERSION` 5.5.x (`ETH_DFF_FIX`) e pela existência de
  `soc/emac_dma_struct.h`; o valor antes/depois vai para o boot log e um WARN se
  não pegar. Não aplica noutra versão de IDF sem re-confirmar o `emac_hal.c`.
- **Contador RX/TX**: o IDF 5.5 não expõe `esp_eth` stats e este MAC não tem
  contadores RMON, por isso os frames são contados nos hooks `netif->input` /
  `netif->linkoutput` do netif `ETH_DEF` (instalados/re-instalados depois de cada
  `ETH.begin()`). É o primeiro ponto depois do driver — exactamente o caminho que
  encrava.
- **Watchdog**: decisão em `ethernet_rx_watchdog.h` (pura, testada nativamente):
  dispara quando já houve RX desde o (re)init, o RX está parado ≥ **60 s**, houve
  TX nos últimos **30 s** (alguém à espera de resposta) e uma sessão web esteve
  activa nos últimos **90 s** (`activeHtmlSessions`). Um link ocioso, sem cliente
  nem TX, nunca dispara. Ao disparar: WARN com os contadores e reinit imediato
  pelo mesmo caminho do retry (`ethernetForceReinitNow`).

Limite honesto: um encravamento que apanhe o link **ocioso** e em que o pedido
seguinte do browser nunca chega não é observável passivamente (o RX morreu e o
nosso lado não tem a quem responder); fica para o próximo TX que espere ACK. A
validação de bancada (flood UDP/HTTP com a página aberta, antes/depois) continua
pendente — este ambiente não tem hardware.

### P3 — Orçamento de imagem no build (S) — implementado (2026-11-28)

O BMDS tem um `check_sizes` que falha o build quando o bootloader passa dos 24 KB
(segundo o próprio `esp32p4.md`). Nós temos uma app de 3,46 MB numa partição de 5 MB
e nenhum gate. Proposta: um passo `pre`/`post` (ou extensão do
`validate_version.py`/`rename_firmware.py`) que leia o `firmware.bin` do env e falhe
acima de, por exemplo, 4,7 MiB (aviso a 4,5 MiB), imprimindo o valor num relatório
por env. É barato, não toca em runtime e evita descobrir o problema num OTA.

**Implementação.** `chatgpt/scripts/check_image_size.py`, registado como
`post:scripts/check_image_size.py` nas três listas de `extra_scripts`
(base, S3 Touch7 e P4). Lê o `firmware.bin` do env, o slot `app` de
`partitions.csv` (o menor, 5 MiB) e imprime uma linha por env:

```
[image] OK esp32p4cam: 3.46 MiB / 4.70 MiB limit (69.2% slot 5.00 MiB) | warn > 4.50 | fail > 4.70
```

O limite efectivo é `min(4,7 MiB, slot)` e o aviso também é limitado ao slot, para
uma partição mais pequena não ter um aviso acima do próprio tecto. Falha o build
(`RuntimeError` no post action) acima do limite; aviso não falha. A política é pura
(`evaluate`) e tem testes pytest em `tests/test_image_size_gate.py` (limites
exclusivos 4,5/4,7, slot mais pequeno, slot entre os dois, `partitions.csv` real).

### P4 — Disciplina de PSRAM (M) — implementado (2026-11-28)

Números do BMDS que devem virar regras escritas no código:

- CPU lê PSRAM a 70–84 MB/s; cópia PSRAM→PSRAM ~28 MB/s por sentido. Desenhar para
  **menos bytes**, não para instruções mais rápidas.
- Percorrer por **linhas ou tiles de 32×32**; nunca por coluna (1525 → 277 ms).
- Buffers tocados por DMA/JPEG alinhados e dimensionados à **linha de 64 B** do nosso
  core (não 128), e sincronizados em blocos, não por linha (4–5 µs por chamada).
- Buffers grandes (slot 1080p, 2 buffers UVC, modelo) **no arranque**; registar
  `largest free block` no log de boot para detectar fragmentação (30 MB livres sem
  bloco > 13 MB é possível).
- Fontes de *fill*/overlay em RAM interna, não em PSRAM (2D-DMA lê PSRAM bem mais
  devagar).

Isto é sobretudo revisão + comentários + um ou dois asserts de alinhamento, não um
refactor.

**Implementação.** As regras ficaram num header puro, `psram_rules.h`: linha L2 de
**64 B** (o `CONFIG_CACHE_L2_CACHE_LINE_128B` está desligado no nosso core),
`psramAlignUp()`/`psramBufferOk()`, o iterador de **tiles 32×32** (`psramTileAt`,
com as bordas clampadas) e a política de bloco grande (`psramLargestBlockFits`,
com o tamanho de um frame 1080p UYVY = 4 147 200 B). Teste nativo:
`test_psram_rules.cpp` (alinhamento, cobertura exacta dos tiles em 1920×1080,
333×177, 65×33 e 1×1, bordas e índices fora do fim).

Aplicação no código:

- `psram_alloc.h` (`psramAllocAligned`, fallback para RAM interna) substitui
  `ps_malloc`/`aligned_alloc(64)` nos buffers que um DMA/aceleraador toca:
  staging UYVY e saída 320×320 da visão, staging do burst, slot MJPEG UVC de
  1 MB e buffer de 16 KB das escritas AVI no SD.
- O slot UVC deixou de ser alocado **dentro do callback** do driver (com o mutex
  tomado) e passa a ser tomado no `cameraP4Begin()` — cedo, antes do stream.
- `cameraP4Begin()` regista uma vez `[CAM-P4/PSRAM] total/free/largest` e avisa
  (WARN) se o maior bloco livre não chegar para um frame 1080p UYVY; é o sinal de
  fragmentação que antes só aparecia como falha de captura.
- Revisão dos passes CPU: os caminhos de pixéis do P4 são hardware (ISP, PPA,
  JPEG, H.264) ou cópias sequenciais `memcpy` (frame UVC, staging, SD). Não há
  nenhum passe por colunas para reordenar; o iterador de tiles fica codificado e
  testado para kernels futuros. Fontes de *fill*/overlay também não existem hoje
  (nada a mudar para RAM interna).

Falta validar em bancada: 1080p contínuo + visão + gravação, e ler o
`[CAM-P4/PSRAM]` num aparelho já carregado para confirmar a fragmentação. Este
ambiente não tem hardware.

### P5 — Flash vs tempo real (M) — implementado (2026-11-28)

- Um erase de sector desliga a cache **45 ms** (400 ms no pior caso): nenhuma
  gravação LittleFS (config, telemetria, log em ficheiro) deve cair a meio de uma
  gravação de vídeo ou de um stream. Proposta: adiar `markDirtyAndScheduleSave()` e
  flushes de telemetria enquanto `cameraIsRecording()`/stream activo, e drenar nos
  limites de segmento.
- OTA: garantir que corre numa task com **pilha em RAM interna** (hoje o handler web
  corre na task do AsyncTCP, que é interna — verificar se algum caminho P4 usa
  `xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM)`), e recusar OTA com a câmara a
  gravar.
- `esp_partition_*`/`esp_ota_*` a partir de PSRAM fazem assert — documentar junto da
  função, para não se repetir.

**Implementação.** A regra ficou em `flash_media_gate.h` (`flashWriteDeferred`,
puro e testado: media activo adia, forçado não adia):

- `ConfigManager::loop()` não grava config enquanto `cameraRecordActive()` ou
  `cameraStreamIsActive()`: a alteração fica *dirty* e é drenada no primeiro loop
  depois do fim do segmento/stream. O contador de desgaste (`storNoteCfgSave`) só
  é consumido quando a escrita acontece.
- O *unload* do fallback de telemetria para LittleFS (`flash_fallback_store.h`)
  também espera: os dados continuam bufferizados em PSRAM (limite
  `FLASH_FB_BUF_CAP`) e são escritos no primeiro flush após a câmara parar. Flushes
  forçados (reboot/OTA) não passam pelo gate.
- OTA: o handler recusa com **409** enquanto `cameraRecordActive()` (o stream de
  AVI/SD seria destruído e todos os utilizadores de PSRAM parariam). Continua
  permitido com a câmara só a fazer stream (leitura).
- Pilha interna: não há nenhum `xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM)` no
  caminho P4/câmara; o OTA corre na task do AsyncTCP (pilha interna) e ficou
  comentado junto do `Update.begin()` que `esp_ota_*`/`esp_partition_*` fazem
  assert se a task tiver a pilha em PSRAM
  (`esp_task_stack_is_sane_cache_disabled`).

### P6 — `millis()`/`micros()` no P4 (S) — implementado (2026-11-29)

`esp_timer_get_time()` faz uma divisão de 64 bits em software (~794 ns no BMDS;
`millis()`/`micros()` do Arduino passam por lá). Em loops que chamam `millis()`
dezenas de vezes por iteração isto é CPU mensurável. Proposta: ler uma vez por
iteração do `loop()`/pump e passar o valor; medir com o contador de ciclos antes e
depois. Não é para aplicar cegamente a todo o código — só aos caminhos quentes P4.

**Implementação.** `p4_clock.h`: `p4ClockElapsed`/`p4ClockDue` (subtracção de 32
bits, segura no rollover; teste nativo `test_p4_clock`) e
`p4ClockBenchUsX10PerCall()`, que mede o custo real de um `millis()` com o
contador de ciclos (`esp_cpu_get_cycle_count()`), disponível com
`-DP4_CLOCK_BENCH=1` (imprime uma linha `[CLOCK] P4 millis() ~ X.Y us/call` uma
vez no arranque).

- **Pump GRBL** (`grblSenderUpdate`, o caminho quente do P4 CNC): uma leitura no
  topo (`upNowMs`) serve o intervalo de poll, o timeout de cancel, o stall de
  inflight e o cálculo de CPM — eram 4 chamadas por passagem. As chamadas mais
  abaixo continuam frescas porque a passagem pode bloquear em SD/ficheiro (está
  comentado no código).
- **Pump da câmara** (`cameraLoop`): já lia `nowMs` uma vez por passagem; ficou
  anotado. Os polls de captura (`cameraP4Capture`) precisam de tempo fresco a cada
  iteração — não se cacheiam.
- O `loop()` principal tem 65 chamadas a `millis()`, mas a maioria é código RS232,
  compilado fora nos packs P4; os handlers P4 já guardam `_now` localmente.

Medição em hardware (antes/depois, com `-DP4_CLOCK_BENCH=1`) fica para a bancada:
este ambiente não tem placa. A conta para dimensionar: chamadas removidas por
segundo × µs/chamada medidos.

### P7–P12 — resumo

- **P7 (S→M) — verificado (2026-11-29)** — o RMW existe, mas não no nosso caminho.
  O header instalado do core (`framework-arduinoespressif32-libs/esp32p4_es/
  include/hal/esp32p4/include/hal/usb_serial_jtag_ll.h:142`) escreve a FIFO com
  `HAL_FORCE_MODIFY_U32_REG_FIELD`. No P4 os dois envs têm
  `ARDUINO_USB_CDC_ON_BOOT=0` (e `ARDUINO_USB_MODE=0`, host), pelo que o `Serial`
  do Arduino é **UART0** (FIFO/ISR própria) e o USB-Serial/JTAG só serve
  ROM/esptool + consola secundária do IDF (ESP_LOG/pânico, só saída). Comandos:
  UART0 (`loop_impl.h`), Telnet e web. Regra codificada em `console_transport.h`
  (`consoleAllowsCommands`, teste nativo) e guarda de compilação no
  `chatgpt.ino` (`#error` se P4 com CDC_ON_BOOT=1; `static_assert` do transporte).
  Se algum dia for preciso input no USB-C: escrita directa à FIFO (como o BMDS)
  ou mudar de IDF, e medir em bancada sob flood de log — não usar o LL actual.
- **P8 (S) — verificado (2026-11-29)** — regra escrita em
  `docs/usb-host-hub-p4.md` e referida em `PAGES/usb_server.md`. O IDF 5.5 que
  usamos tem `CONFIG_USB_HOST_HUBS_SUPPORTED=y` e `HUB_MULTI_LEVEL=y`, mas a
  documentação oficial do driver de hubs diz: **"No Transaction Translator layer
  (No FS/LS Devices support when a Hub is attached to HS Host)"** — sem TT não há
  *split transactions*, pelo que FS/LS atrás de hub HS não funciona. Isoc FS
  atrás de hub é impossível por especificação (o TT só trata
  control/bulk/interrupt); o nosso `camera_p4_usb_isoc.h` já recusa esse caso.
  Hoje não há hub em nenhum pack/placa nossa (root port directa). Se um pack P4
  ganhar hub com FS/LS: avaliar TinyUSB host (DWC2 faz splits) em vez de forçar
  o IDF, num item próprio com regressão de todos os dispositivos.
- **P9 (M/L) — não aplicável por agora (2026-11-29)**. Percorrido o caminho quente
  da visão: não existe hoje nenhum kernel de pixéis em CPU para vectorizar.

  - **Vision hook** (`camera_p4_vision.cpp`): por passagem (1 Hz) copia o frame
    UYVY para staging (≈4,15 MB/1080p, `memcpy` sequencial), faz **PPA SRM**
    (crop+scale 320×320, hardware) e deixa o modelo para a próxima tarefa. Zero
    processamento de pixéis em CPU.
  - **Captura/stream** (`camera_p4_backend.cpp`): ISP/CSI → PPA/JPEG codec em
    hardware; o caminho UVC MJPEG é um `memcpy` do frame para o slot.
  - **Gravação** (`camera_record.cpp`): escrita em SD de blocos de 16 KB (I/O-bound).
  - **H.264** (`camera_p4_h264_enc.cpp`): o único passe CPU sobre pixéis é o
    `cameraH264PackUyvy()` (UYVY → O_UYY_E_VYY/YUYV, 2 B/px lidos + 1,5 B/px
    escritos = ≈7,3 MB/frame a 1080p). A 6 fps são ≈44 MB/s — dentro dos tectos
    medidos (CPU lê PSRAM a 70–84 MB/s; cópia ≈28 MB/s por sentido), logo é
    **memory-bound**, não compute-bound. PIE reduz instruções, não bytes; o ganho
    esperado é nulo e a prioridade certa seria PPA/2D-DMA, não SIMD. Além disso
    não é um kernel de visão (corre só durante gravação H.264).

  O repack escalar acima já é uma função pura com teste byte a byte
  (`tests/native/test_camera_p4_h264.cpp`: bloco 2×2 → `[U Y0 Y1 V Y2 Y3]`,
  stride `aw*3`, swap YUYV, sem overrun) — é a referência para uma futura
  variante PIE.

  Reabrir P9 **só com números de bancada** que mostrem um kernel CPU-bound (ex.:
  pré/pós-processamento do modelo `.espdl`: normalização, argmax/NMS; ou o repack
  H.264 se subir de fps e o profiling o apontar como gargalo). Nesse caso, a
  disciplina do §4c: CFG=3 uma vez no boot (nunca à volta do kernel), buffers
  internos com `MALLOC_CAP_DMA` (nunca `INTERNAL` a seco — pode devolver LP RAM),
  sem float, nunca em ISR, gémeo escalar + teste byte a byte, e **hardware loop
  proibido em rev < 3**. PPA/2D-DMA primeiro.

  Medição em hardware (ciclos por frame no repack/staging) fica pendente — este
  ambiente não tem placa; o orçamento acima usa os tamanhos do código e os tectos
  medidos pelo BMDS.
- **P10 (M) — implementado (2026-11-29)**. `GET /api/selftest` corre cinco checagens
  não destrutivas e devolve `overall` + `checks[]` com PASS/WARN/FAIL/SKIP
  (`selftest_result.h`, testado nativamente; FAIL > WARN > PASS > SKIP, e SKIP nunca
  baixa o resultado):

  - **PSRAM**: aloca 1 MiB, escreve/verifica um padrão de 32 bits, liberta.
  - **SD**: escreve 16 KiB em `/SELFTEST.TMP`, relê, compara e apaga (sob o mutex
    de SD); sem cartão → SKIP, ocupado → WARN.
  - **CSI**: um frame JPEG descartável via `cameraP4Capture()` (1,5 s); com stream
    ou gravação activos → SKIP, para nunca perturbar vídeo.
  - **USB**: conta CDC (`usbHostGetDevice`) + UVC (`cameraP4UsbPresent`); nada
    ligado → SKIP (não é avaria).
  - **Ping**: dois ICMP ao gateway da interface activa (`esp_ping`); sem resposta
    → WARN (ICMP é frequentemente filtrado), sem IP → SKIP.

  No telemóvel, o ecrã System → Summary ganhou o botão **Self-test** e uma linha
  `overall · PSRAM PASS · SD PASS · CSI SKIP · USB PASS · PING PASS`
  (`common_system_summary.png` actualizado; `PAGES/selftest.md` documenta o
  endpoint, os limites e os efeitos). Fora do P4 a rota responde
  `supported:false`. Tudo é limitado no tempo (~5 s no pior caso) e não persiste
  nada. O `audit_device.py` continua a ser o teste de rede a partir de fora.
- **P11 (L) — BLOQUEADO por hardware (2026-11-29)**. Nenhum pack/placa P4 nosso
  tem painel MIPI-DSI (nem bridge HDMI); o exemplo Olimex é para um painel
  (ST7701 480×640) e uma placa (ESP32-P4-PC com LT8912B) que não temos. Sem o
  painel físico não se validam init, timings nem sinal, e um driver escrito às
  cegas seria código morto. **Não foi adicionado scaffold/flag sem consumidor**;
  ficou só o plano e um aviso em `screen/display_profiles.h`.

  O que a referência dá (OLIMEX/ESP32-P4-PC @e0c1712a, exemplo Arduino
  `ESP32-P4-PC-MIPI-LCD-Arduino`):

  - ST7701 **480×640**, caminho **RGB888**, framebuffer de **921 600 B em PSRAM**
    (PSRAM obrigatória: sem ela o arranque pára em `lcd.dsi: no memory for frame
    buffer`).
  - **1 lane DSI a 500 Mbps**, DPI a **16 MHz**. Naquela placa DSI e HDMI
    partilham as lanes, sem mux: usa-se um ou outro.
  - Arduino core **3.3.8** + `ESP32_Display_Panel` **1.0.4** + LVGL **8.4** (não 9).
    O LVGL desenha RGB565 e o port local converte **cada área suja** para RGB888 na
    CPU antes de copiar para o framebuffer — é exactamente o que o P11 quer evitar.
  - Duas revisões do painel: V1 tem expander PCA9536 (0x41) para reset/backlight;
    V2 não. A selecção é um `#define` no board config do esp_panel.

  Plano para quando houver painel + pack (não executar sem os dois):

  1. **Perfil** em `screen/display_profiles.h` (geometria, lanes, lane rate, DPI,
     reset/backlight, sequência de init do painel) + `view_*.h`/renderer gráfico.
     A camada actual (`ScreenManager` + views) é texto/cartões e não desenha pixéis.
  2. **Driver** `esp_lcd_mipi_dsi` (IDF 5.5) + init do painel; framebuffer em PSRAM.
     RGB565 ocupa metade (460 800 B a 480×640) mas obriga a conversão na saída;
     RGB888 evita-a e ocupa 921 600 B (a 800×480 sobe para 1 152 000 B; a 1280×720,
     2 764 800 B — orçamentar com o resto da PSRAM do pack).
  3. **Conversão por área suja com PPA SRM ou 2D-DMA**, nunca CPU (o exemplo Olimex
     converte na CPU). 2D-DMA: juntar peças num job (≈150 µs de overhead por job) e
     respeitar x/larguras em colunas de 4 pixéis; PPA: factores em 16 avos e
     bilinear (bom para fotos, mau para pixel art).
  4. **DSI**: margem de **lane rate ≥ 20%** sobre os pixéis; `vid_hline_time` é a
     linha inteira em lane byte clocks (arredondar o total, dar a diferença ao front
     porch); a referência da PLL do PHY em rev 1.x faz múltiplos de 40/20 Mbps.
  5. **Validar em bancada**: underruns, tearing, sinal; lembrar que DSI e HDMI são
     mutuamente exclusivos quando partilham lanes.
  6. **SBOM/licenças** se entrar `esp_panel`/LVGL: `ESP32_Display_Panel`
     (Apache-2.0), `ESP32_IO_Expander` (Apache-2.0), `esp-lib-utils` (Apache-2.0),
     LVGL 8.4 (MIT) — versões pinadas, `SBOM.md`/`THIRD_PARTY_NOTICES` e
     `validate_third_party.py --strict`, como qualquer dependência nova.
  7. **Não** copiar timings do Olimex para outro painel nem adicionar um
     `SCREEN_TYPE`/flag sem pack e painel: init e timings são do painel.

  Desbloqueia com: painel + carrier/board com DSI (ou HDMI) e um pack que o use.
- **P12 (M/L) — parcial (2026-11-29)**. **Build reprodutível**: implementado o
  `-ffile-prefix-map` (`scripts/reproducible_flags.py`, carregado em todas as
  envs), que troca o prefixo da árvore de build por `/node32-hub` no debug info e
  em `__FILE__`. Isto é um pré-requisito, não builds bit-idênticos: o firmware
  ainda embute `__DATE__`/`__TIME__` (`FIRMWARE_BUILD_DATETIME`, mostrado na UI e
  nos headers de ficheiro). Provar reprodutibilidade exige fixar
  `SOURCE_DATE_EPOCH`, tratar esses carimbos e comparar dois builds em árvores
  diferentes num job de CI próprio — fica **bloqueado nessa parte**, documentado.

  **Recovery partition (1–1,5 MB) — bloqueada, não implementada.** O OTA actual já
  é seguro contra um upload interrompido: é A/B (`app0`/`app1`), a imagem é
  assinada/verificada e o `otadata` só muda no fim — um corte deixa a app antiga a
  arrancar. O rollback do IDF está ligado
  (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`) e a app marca-se válida no boot
  (`otaMarkBootValid()`), cobrindo o caso "a nova app não arranca". Uma recovery
  como a do BMDS é uma **terceira app** (1–1,5 MB) + política de boot (contador de
  crashes/otadata), um firmware de recovery próprio e validação em hardware; muda
  `partitions.csv` (não vai por OTA, obriga a flash completo) e rouba ~1,5 MB ao
  LittleFS. Sem esse firmware e sem hardware seria espaço reservado morto — por
  isso a tabela de partições não foi tocada. Desbloqueia com: decisão de produto
  (recovery vs só rollback A/B), firmware de recovery, alteração de partições num
  flash completo e teste de corte de energia.

## 6. Limites desta análise

- **Não houve execução em hardware nem build**: todos os números são dos repos, não
  medidos por nós. Os do BMDS são de P4 rev 1.3 + IDF 6.1 + placa Olimex; os nossos
  packs correm IDF 5.5 e um board diferente. O que é do silício (PSRAM, caches,
  aceleradores, EMAC, USB, flash) transporta-se; o que é de driver/versão tem de ser
  confirmado na nossa versão.
- O BMDS é um SO com objectivos diferentes: medidas de latência de áudio, GUI e
  jogos não têm contrapartida no nosso firmware e foram deliberadamente ignoradas.
- A Olimex é hardware que não temos; os exemplos servem de referência, não de código.
- Pontos marcados "verificar" (DFF, FIFO USB, `esp_h264` alinhamento) exigem bancada
  antes de qualquer alteração — e nenhuma alteração deve ser feita sem ordem nova.

## 7. Referências

- `OLIMEX/ESP32-P4-PC@e0c1712a`
  - `SOFTWARE/Arduino/ESP32-P4-PC-MIPI-LCD-Arduino/README.md` (DSI/LVGL, PSRAM,
    1 lane 500 Mbps, 16 MHz DPI, V1/V2)
  - `SOFTWARE/ESP-IDF/p4_board_demo/README.md` (IDF 5.5.5, 720p60, 80 MHz DPI,
    SD 4-bit 20 MHz, self-test PASS/WARN/FAIL)
  - `SOFTWARE/ESP-IDF/p4_board_demo/components/lan_test/Kconfig` (defaults errados)
  - `HARDWARE/ESP32-P4-PC-Rev.C/` (esquema/BOM)
- `jthwho/bmds@ef05be9f`
  - `docs/platforms/esp32p4.md` §1 (PIE), §2 (hardware loop), §3 (caches/DMA/PSRAM),
    §4 (aceleradores), §4a' (EMAC), §4c (FreeRTOS), §4d (USB PHYs), §5 (IDF, flash,
    OTA), §5a (PMP/stack guard), §7 (compilador), §8 (medir)
  - `docs/HARDWARE.md` (placa, pinos, gotchas: USB hub/splits, USB-Serial/JTAG FIFO,
    LDO4, PHY sem IRQ)
  - `sdkconfig.defaults`, `partitions.csv`, `docs/BUILDING.md` (tooling, recovery)
- Nosso: `chatgpt/platformio.ini` (envs P4), `src/board_pins.h` (RMII/IP101),
  `src/ethernet.cpp`, `src/camera_p4_backend.cpp`, `src/camera_p4_vision.cpp`,
  `src/camera_p4_h264_enc.cpp`, `src/camera_record.cpp`, `partitions.csv`,
  `docs/visao_p4_cam.md`, `docs/Hardware P4/` (datasheet + TRM).
