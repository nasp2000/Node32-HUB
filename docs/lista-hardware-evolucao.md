# Lista de hardware para a evolução do Node32-HUB

> **Ronda 1 — inventário do que existe hoje. Ronda 2 — candidatos com evidência.**
> Datas: 2026-11-29 (ronda 1) e 2026-11-29 (consulta de preços da ronda 2).
>
> **Ronda 1:** leitura de firmware/packs/docs do repositório, sem pesquisa externa,
> código, build, teste, OTA ou binários.
> **Ronda 2:** pesquisa nas cinco fontes pedidas (Olimex, Waveshare, Mauser,
> AliExpress, Temu), com link, preço e data de consulta; shortlist, três pilotos e
> lista de compras por fornecedor nas §3–§6. Preços sem câmbio e sem portes; `?`
> onde não há evidência. Nada foi comprado ou testado.

**Índice**

1. [Estado actual — inventário](#1-estado-actual--inventário)
   - [1.1 Placas-alvo e ambientes de build](#11-placas-alvo-e-ambientes-de-build)
   - [1.2 Packs](#12-packs)
   - [1.3 Ecrãs](#13-ecrãs)
   - [1.4 Sensores](#14-sensores)
   - [1.5 Câmaras](#15-câmaras)
   - [1.6 Comunicações e periféricos](#16-comunicações-e-periféricos)
   - [1.7 Armazenamento e gestão](#17-armazenamento-e-gestão)
   - [1.8 Lacunas do estado actual](#18-lacunas-do-estado-actual)
   - [1.9 Inconsistências encontradas no inventário](#19-inconsistências-encontradas-no-inventário)
2. [Estrutura e critérios para candidatos](#2-estrutura-e-critérios-para-candidatos)
   - [2.1 Princípios de evolução](#21-princípios-de-evolução)
   - [2.2 Categorias de candidatos](#22-categorias-de-candidatos)
   - [2.3 Portas de entrada (eliminatórias)](#23-portas-de-entrada-eliminatórias)
   - [2.4 Pontuação por critérios](#24-pontuação-por-critérios)
   - [2.5 Escala de esforço de integração](#25-escala-de-esforço-de-integração)
   - [2.6 Esquema da tabela de candidatos (ronda 2)](#26-esquema-da-tabela-de-candidatos-ronda-2)
   - [2.7 Método, fontes e pesquisa](#27-método-fontes-e-pesquisa)
   - [2.8 Armadilhas que qualquer candidato tem de respeitar](#28-armadilhas-que-qualquer-candidato-tem-de-respeitar)
   - [2.9 Critério de decisão e saída da ronda 2](#29-critério-de-decisão-e-saída-da-ronda-2)
3. [Candidatos — ronda 2 (consulta 2026-11-29)](#3-candidatos--ronda-2-consulta-2026-11-29)
4. [Shortlist](#4-shortlist-15-itens-por-score)
5. [Os três pilotos](#5-os-três-pilotos)
6. [Lista de compras por fornecedor](#6-lista-de-compras-por-fornecedor)
7. [Evidência, riscos e limites](#7-evidência-riscos-e-limites-desta-ronda)

---

## 1. Estado actual — inventário

### 1.1 Placas-alvo e ambientes de build

O firmware é **ESP32-only** (Arduino-ESP32 sobre ESP-IDF, via pioarduino). Há cinco
perfis de placa em cinco ambientes PlatformIO (um deles, `n16r8`, serve duas placas
fisicamente diferentes):

| # | Placa | Ambiente | SoC | Flash / PSRAM | Rede | USB | Armazenamento | Packs que a usam |
|---|-------|----------|-----|---------------|------|-----|---------------|------------------|
| 1 | **ESP32-S3 DevKitC-1 (N16R8)** — placa de referência | `n16r8` | ESP32-S3, Xtensa LX7 dual-core 240 MHz | 16 MB / 8 MB OPI | Wi-Fi 2,4 GHz (W5500 por SPI é opcional) | USB-Serial-JTAG nativo + ponte CH340 na UART0 | microSD SDMMC 1-bit (quando a placa tem slot) + LittleFS 6 MB | Rambox32, Node32-RS232, HomeE32, Harmonica Box, GcodeSender-S3 |
| 2 | **Placa ESP32-S3 CAM (DVP)** — S3 com conector de câmara, slot SD e 8 MB PSRAM | `n16r8` + `TARGET_BOARD_S3_CAM=1` | ESP32-S3 | 16 MB (perfil de build) / 8 MB | Wi-Fi 2,4 GHz | CDC nativo; RS232 em GPIO43/44 | microSD SDMMC 1-bit (CLK 39 / CMD 38 / D0 40) + LittleFS 6 MB | Cam-M |
| 3 | **Waveshare ESP32-S3-POE-ETH-8DI-8DO** | `waveshare_8di8do` | ESP32-S3 | 16 MB / 8 MB | W5500 por SPI + **PoE** + Wi-Fi | CDC nativo | microSD SDMMC 1-bit + LittleFS 6 MB | Node32-OEE |
| 4 | **Waveshare ESP32-S3-Touch-LCD-7** | `s3_touch7` | ESP32-S3 | 16 MB / 8 MB | Wi-Fi 2,4 GHz | CDC nativo | microSD (SPI) + LittleFS 6 MB | TouchMeteo-7 |
| 5 | **Waveshare ESP32-P4-Module-DEV-KIT** | `esp32p4` e `esp32p4cam` | ESP32-P4, RISC-V dual-core 400 MHz | 16 MB / **32 MB** | Ethernet RMII (PHY IP101GRI) + Wi-Fi via **ESP32-C6 por SDIO** | OTG20 HS em modo host (hub CH334F, 4 portas) ou device | SDMMC4 + LittleFS 6 MB | GcodeSender-P4, Node32-USB-Server, Cam-P4 |

Notas de plataforma:

- **Toolchain:** pioarduino 55.03.35 (Arduino-ESP32 3.3.5 / IDF 5.5.1) em todos os
  ambientes, com duas excepções deliberadas: `esp32p4cam` em 55.03.312 (ESP_Video +
  MIPI, sem rollback possível) e `s3_touch7` fixo em 53.03.13-1 (o painel exige o
  driver I²C legacy; subir parte o boot por conflito de driver).
- **Partições iguais em todas as placas S3/P4 de 16 MB:** app0 5 MB + app1 5 MB (OTA
  duplo) + LittleFS 6 MB + NVS 20 KB + coredump 64 KB.
- **P4 não tem rádio nativo:** Wi-Fi/BT vêm do C6 por SDIO; GPIO14–19 estão
  reservados a esse barramento.
- O ambiente `n16r8` compila duas placas fisicamente diferentes (DevKitC-1 e S3 CAM),
  distinguidas por `TARGET_BOARD_S3_CAM`.
- `PINOUT.html` na raiz é a fonte única de pinagem; `chatgpt/src/board_pins.h` é o
  mapa por placa e `chatgpt/user_config.h` o selector de placa/pack.

### 1.2 Packs

`PACK_NONE` = configuração manual. Os restantes 11 IDs estão implementados em
`chatgpt/packs/`; o ID 9 não é usado.

| Pack | ID | Placa | Função | Principais features ligadas | Ecrã |
|------|----|-------|--------|-----------------------------|------|
| **Rambox32** | 1 | N16R8 | Terminal de columbofilia (Unikon) | Wi-Fi, RS232 + XON/XOFF, Unikon, Bricon, SMTP + Google Email, OTA, ficheiros | OLED |
| **Cam-M** | 2 | S3 CAM | Vigilância por câmara | Wi-Fi, câmara MJPEG/snapshot, gravação AVI, dashcam, timelapse, movimento, SD, FTP, OTA | — |
| **Node32-RS232** | 3 | N16R8 | Comunicação série + instrumentação | Wi-Fi, RS232, scheduler, TDK-Lambda SCPI + CSV, gráficos, FTP, SMTP | OLED |
| **HomeE32** | 4 | N16R8 | Sensores ambientais | Wi-Fi, SD, AHT20+BMP280, MQ135, gráficos, SMTP, scheduler | OLED |
| **Harmonica Box** | 5 | N16R8 | Rádio internet / leitor MP3 | Wi-Fi, SD, DAC I²S UDA1334A, AAC/MP3/FLAC/OGG/Opus/WAV, página de rádio | — |
| **GcodeSender-P4** | 6 | P4 | Envio de G-code para GRBL | USB Host HS + hub, GRBL, SD + PSRAM (12 MB), WebSocket, logs de debug | — |
| **Node32-USB-Server** | 7 | P4 | Partilha de USB pela rede | USB Host, servidor USB/IP (TCP 3240), Dual File Manager | — |
| **GcodeSender-S3** | 8 | qualquer S3 | Envio de G-code (variante S3) | USB Host no boot, GRBL, SD + PSRAM (4 MB), WebSocket | — |
| **Node32-OEE** | 10 | Waveshare 8DI8DO | OEE / contagem industrial | Ethernet W5500 + PoE + Wi-Fi, 8 entradas ópticas, 8 relés, SD, FTP, SMTP, turnos, alertas de inactividade, daily reboot | — |
| **Cam-P4** | 11 | P4 | Câmara MIPI/UVC | Ethernet RMII + Wi-Fi C6, OV5647 MIPI, webcam USB-UVC, H.264, SD, FTP, Modbus TCP master, contagem por visão | — |
| **TouchMeteo-7** | 12 | Touch-LCD-7 | Painel meteorológico táctil | Wi-Fi, ecrã RGB 7" com LVGL, SD, LittleFS, scheduler, peers, falas WAV | 7" touch |

### 1.3 Ecrãs

| Ecrã | Resolução | Interface | Stack | `SCREEN_TYPE` | Packs | Notas |
|------|-----------|-----------|-------|---------------|-------|-------|
| **SSD1306 0,96"** | 128×64 mono | I²C (0x3C) | Adafruit_SSD1306 2.5.17 + GFX 1.13.0 | 1 (default) | Rambox32, RS232, HomeE32 | 3 linhas, texto tamanho 2 (~10 caracteres), scroll; VCC interno |
| **SSD1309 2,42"** | 128×64 mono | I²C (0x3C) | Adafruit_SSD1306, `EXTERNALVCC` | 2 | nenhum pack | 6 linhas, sem scroll; linhas de estado a tamanho 1 (~21 caracteres) |
| **ST7262 7"** | 800×480 RGB565 | RGB + touch GT911 via CH422G | ESP32_Display_Panel 1.0.4 + LVGL 9.6.0 | 3 | TouchMeteo-7 | Framebuffer 768 KB em PSRAM; motor `Touch7Display` |
| **MIPI-DSI / HDMI** | — | — | — | — | — | **Não implementado.** Bloqueado por falta de painel e de pack P4 com DSI; plano registado em `display_profiles.h` e `docs/esp32-p4-repos-analise.md` §P11 |

Regra do firmware: um painel novo = um perfil em
`chatgpt/src/screen/display_profiles.h` (+ `view_*.h` e uma linha em
`view_selector.h` se o layout mudar). O núcleo `ScreenManager` não muda.

### 1.4 Sensores

| Sensor | Mede | Bus | Implementação | Pack que usa hoje | Notas / conflitos |
|--------|------|-----|---------------|-------------------|-------------------|
| **AHT20 + BMP280** | Temperatura, humidade, pressão | I²C | `sensors/sensor_aht20_bmp280.*` | HomeE32 | Endereços 0x38 / 0x76–0x77 |
| **BH1750** | Luminosidade (lux) | I²C (0x23) | `sensors/sensor_bh1750.*` | nenhum | Removido do TouchMeteo-7 em 17-09-2026; módulo continua compilável |
| **MQ135** | Qualidade do ar (analógico) | ADC | `sensors/sensor_mq135.*` | HomeE32 | Partilha o pino ADC com o sensor de som; AOUT a 5 V precisa de divisor |
| **Sensor de som (MAX4466)** | Nível sonoro | ADC | `sensors/sensor_sound.*` | nenhum | Mesmo pino ADC que o MQ135 — mutuamente exclusivos |
| **HX711** | Célula de carga / peso | 2 fios (bit-bang) | `sensors/sensor_hx711.*` | nenhum | GPIO19/20; **exclusivo com MAX31865** |
| **INA226** | Tensão, corrente, potência | I²C (0x40) | `sensors/sensor_ina226.*` | nenhum | Removido do TouchMeteo-7 em 17-09-2026 |
| **MAX31865** | PT100/PT1000 | SPI (CS dedicado) | `sensors/sensor_max31865.*` | nenhum | Partilha MOSI/MISO/CLK com o W5500; **exclusivo com HX711** |
| **Proximidade 8 canais** | Presença / contagem | 8 DI ópticas | `sensors/proximity_manager.*` + `proximity_shift_config.*` | Node32-OEE | Só na Waveshare 8DI8DO (GPIO4–11); turnos e OEE |
| **DS3231** | Relógio (RTC) | I²C (0x68) | `rtc_ds3231.*` | Node32-OEE (onboard); módulo externo no Touch7 | Fonte de tempo quando não há NTP; o NTP reescreve o RTC |
| **TCA9554** | Expansor de I/O | I²C (0x20) | `tca9554_do.*` | Node32-OEE | Comanda os 8 relés da placa |
| **Buzzer** | Aviso sonoro | GPIO | `buzzer.*` | nenhum (onboard na Waveshare, desligado no pack) | GPIO46 na Waveshare (strapping pin — só após boot) |

### 1.5 Câmaras

| Interface | Sensores suportados | Resolução máxima | Onde | Notas |
|-----------|---------------------|------------------|------|-------|
| **DVP (S3)** | OV7725, OV2640, OV3660, OV5640, OV7670, NT99141, GC2145, GC032A, GC0308, BF3005, BF20A6, SC101IOT, SC030IOT, SC031GS, MEGA_CCM, HM1055, HM0360 (17 PIDs) | 5 MP (OV5640 / MEGA_CCM) | Cam-M | Mapa PID→nome→framesize em `camera_sensor_map.h`; sem lâmpada PWM |
| **MIPI CSI-2 (P4)** | **OV5647** (driver vendorizado em `chatgpt/sensor_ov5647/`) | 5 MP (classe) | Cam-P4 | Modos 800×640, 800×800, 800×1280, 1280×720, 1280×960, 1920×1080 |
| **USB-UVC (P4)** | Qualquer webcam MJPEG | Negociada por descritor | Cam-P4 | Fonte alternativa ao MIPI; passa pelo hub CH334F (porta 0) |

### 1.6 Comunicações e periféricos

| Interface / função | Hardware necessário | Estado no firmware | Packs que usam |
|--------------------|---------------------|--------------------|----------------|
| **Wi-Fi 2,4 GHz** | rádio nativo (S3) ou C6 (P4) | Módulo estável + servidor web | todos os packs com rede |
| **Ethernet W5500 (SPI)** | módulo W5500 externo ou onboard | `ethernet_*` + rotas unificadas | Node32-OEE (onboard) |
| **Ethernet RMII** | PHY IP101GRI (P4) | `ETH.h` / MAC interno | GcodeSender-P4, Node32-USB-Server, Cam-P4 (default da placa P4) |
| **PoE** | placa/transformador PoE | Sem código próprio (alimentação) | Node32-OEE |
| **RS232** | MAX3232 3,3 V externo | UART + XON/XOFF + gráficos | Rambox32, Node32-RS232 |
| **DB25 / Centronics (LPT)** | placa externa com Arduino Nano (ponte) | Emissor paralelo + reboot do Nano | nenhum pack liga a flag hoje |
| **Sniffer dual-RX** | 2× MAX3232 | Escuta passiva em UART2; desliga RS232/DB25 | nenhum pack liga a flag hoje |
| **RS485 / Modbus RTU** | transceiver RS485 | Master RTU (UART1) | implementado; nenhum pack liga RTU |
| **Modbus TCP** | rede | Master TCP | Cam-P4 |
| **Modbus Slave** | rede/RTU | Escravo com registos (inclui versão) | implementado; desligado nos packs |
| **CAN / TWAI** | transceiver SN65HVD230 ou MCP2551 | TWAI 2.0B | implementado; desligado nos packs |
| **USB Host** | OTG S3 / OTG20 HS no P4 | CDC-ACM (CH340, CP210x, CH343…), hub | P4-CNC, P4-USB-Server, S3-CNC, Cam-P4 (UVC) |
| **USB/IP** | rede + USB Host | Servidor TCP 3240 | Node32-USB-Server |
| **GRBL** | controladora GRBL por USB CDC | Envio de G-code, streaming SD/PSRAM | GcodeSender-P4, GcodeSender-S3 |
| **DAC I²S UDA1334A** | módulo DAC + amplificador | Saída I²S 16-bit; MUTE por GPIO | Harmonica Box |
| **FTP cliente** | rede | Upload de gravações/logs | Cam-M, Cam-P4, Node32-OEE, Node32-RS232 |
| **SMTP / Google Apps Script** | rede | Email + anexos | Rambox32, Node32-RS232, HomeE32, Node32-OEE |
| **NTP / mDNS / OTA / Telnet / WebSocket** | rede | Módulos core (Telnet e WebSocket desligados por omissão) | conforme pack |
| **Terminais de equipamento** | RS232 | Unikon, Bricon, IPG Laser, TDK-Lambda SCPI | Rambox32, RS232, (IPG desligado) |
| **Página web + `/m` móvel** | — | Uma página documentada por rota em `PAGES/`; versão móvel por pack | todos |

### 1.7 Armazenamento e gestão

| Item | Detalhe |
|------|---------|
| **LittleFS** | 6 MB (5,98 MB) em todas as builds de 16 MB: configs, logs, histórico, templates, WAV |
| **microSD** | SDMMC 1-bit nas S3 (25 MHz); SDMMC4 na P4; SPI no Touch-LCD-7 |
| **PSRAM VFS** | 5 MB na S3 / 16 MB na P4; volátil, partilhado com logs/email |
| **OTA** | Dois slots de app de 5 MB; OTA por Wi-Fi e Ethernet |
| **Recuperação** | WDT, detecção de brownout, coredump 64 KB, `crash_logs` |
| **Gestão de config** | NVS só para boot/secrets; restante em LittleFS com escrita atómica |
| **Energia** | Nenhuma placa actual tem gestão de bateria, UPS ou PMIC própria; alimentação por USB/5 V ou PoE (8DI8DO) |

### 1.8 Lacunas do estado actual

O que o hardware de hoje **não** cobre (é isto que a ronda 2 vai atacar):

1. **Ecrã grande fora de um único pack.** O RGB 7" só existe no TouchMeteo-7; os
   packs industriais (OEE, CNC, câmara) não têm ecrã nenhum.
2. **Nenhum painel MIPI-DSI/HDMI** — o P4 tem o controlador, mas não há painel nem
   pack que o use.
3. **Uma só placa industrial.** A Waveshare 8DI8DO é a única com entradas ópticas,
   relés, PoE e RTC; não tem OLED nem RS485/CAN isolados, e não tem formato DIN.
4. **Sem isolamento galvânico** em RS232/RS485/CAN — as 8 DI e os 8 relés já isolam
   por opto/relé, mas os barramentos de campo não.
5. **Sem front-end analógico industrial** (4–20 mA, 0–10 V); o ADC útil é escasso
   (na 8DI8DO só GPIO1/2/3 são ADC, e um deles está reservado ao MQ135).
6. **Qualidade do ar limitada ao MQ135** — sem CO₂ (NDIR), partículas (PM2.5/PM10),
   COV ou temperatura/humidade de precisão.
7. **Sem energia autónoma** — nem bateria, nem solar, nem medição de consumo por
   canal.
8. **Sem conectividade celular/LoRa onboard** — há documentos de suporte
   (`docs/lora_4g.md`) mas nenhum módulo no firmware.
9. **Áudio Bluetooth impossível no S3** (só BLE; A2DP é exclusivo do ESP32 clássico)
   — hoje resolvido por amplificador externo com BT, não pelo HUB.
10. **P4 sem Wi-Fi nativo** — depende sempre do C6; e só a porta 0 do hub USB é
    utilizável (as outras não estão ligadas a nenhum controlador).
11. **GPIO apertado na N16R8** — RS232, SD, Modbus e CAN disputam os mesmos pinos;
    HX711 e MAX31865 são exclusivos; MQ135 e som partilham ADC.
12. **Um único modelo de ecrã pequeno em produção** (SSD1306); o SSD1309 2,42" está
    suportado mas nenhum pack o escolhe.

### 1.9 Inconsistências encontradas no inventário

Registadas para correcção futura (não foram tocadas nesta ronda — é só documentação):

| Onde | O que diz | O que o código faz |
|------|-----------|--------------------|
| `PINOUT.html` | Tem uma secção **PACK_PSRAM** ("Generic PSRAM-optimised") | `pack_selector.h` não tem `PACK_PSRAM` nem existe `packs/pack_psram.h`; o ID nunca é aceite |
| `packs/pack_cam_p4.h` (cabeçalho) | "Sensor: **PY260** via MIPI CSI-2" | O backend usa **OV5647** (`camera_p4_backend.*`, driver vendorizado); `camera_manager.h` ainda cita PY260 num comentário |
| `packs/pack_environment.h` (cabeçalho) | Lista **RS232** nas features ON | O corpo do pack faz `#undef ENABLE_RS232` → `0` |
| `packs/pack_selector.h` | IDs 1–8, 10–12 | O ID **9** não é usado (buraco na numeração) |
| `packs/pack_cam_p4.h` | "CAM_PIN_LAMP=-1 … lamp-auto no-op" | Coerente com `board_pins.h`, mas convém confirmar que nenhuma página mostra o slider |

---

## 2. Estrutura e critérios para candidatos

### 2.1 Princípios de evolução

1. **Não mudar de stack nesta fase.** Tudo o que entrar tem de correr em
   Arduino-ESP32/pioarduino com o toolchain actual. Um SoC novo (ESP32-C5, C6 como
   MCU principal, ESP32-H2, outro fabricante) é um projecto à parte, não uma linha
   na lista de compras.
2. **Preferir substituir a acrescentar.** Uma placa que corra um pack existente com
   melhor hardware vale mais do que uma placa que exige um pack novo.
3. **Cada euro de hardware tem de caber no firmware:** 16 MB flash, OTA duplo de
   5 MB, LittleFS 6 MB e PSRAM ≥8 MB são requisitos, não sugestões.
4. **Zero RAM quando desligado.** Um periférico novo só entra com flag `ENABLE_*`,
   guarda `#if`, e caminho de compilação que não arraste bibliotecas para os outros
   packs.
5. **Documentação pública primeiro.** Pinout, schematic e datasheet antes da compra;
   sem isso o custo de integração é imprevisível.
6. **Licenças limpas.** Nada de bibliotecas non-commercial (o caso ReadyMail 0.4.1+);
   LGPL só com fonte + objectos relinkáveis no bundle de compliance.
7. **A lista é uma lista de engenharia, não um catálogo.** Cada candidato tem de
   dizer qual lacuna da §1.8 resolve e quanto firmware custa.

### 2.2 Categorias de candidatos

| Categoria | Pergunta que resolve | Exemplos de semente (a verificar na ronda 2) |
|-----------|----------------------|----------------------------------------------|
| **A. Placas S3 “drop-in”** | Substituir a N16R8/S3 CAM por uma S3 com mais GPIO, PSRAM ou Ethernet, mantendo os packs | Olimex ESP32-S3-DevKit-Lipo, Waveshare ESP32-S3-ETH, placas S3 16 MB/8 MB com pinos livres |
| **B. Gateways industriais S3** | Ter 24 V, DIN, isolamento, RS485/CAN e PoE numa só placa | Placas S3 em calha DIN com RS485 isolado (Waveshare, Olimex, gateways OEM) — modelos a confirmar; o ESP32-POE-ISO/ESP32-EVB da Olimex são ESP32 clássico (categoria H) |
| **C. Placas P4** | Mais USB, MIPI-DSI, Ethernet dupla, CPU para visão | Olimex ESP32-P4-PC (já estudada como referência de software), kits P4 com painel MIPI |
| **D. Ecrãs** | Ecrã maior/legível sem depender de um único pack | OLED 128×128, TFT SPI 2,4–3,5" (ST7789/ILI9341), RGB 7–10", MIPI-DSI para P4, e-paper |
| **E. Sensores** | CO₂, PM2.5, temperatura de precisão, 4–20 mA, distância, presença | SHT45/SHT31, BME688, SCD41, PMS5003, MAX31856, ADS1115, VL53L1X, LD2410, contadores de energia Modbus |
| **F. Interfaces e transceivers** | Ligar o HUB a equipamento industrial real | RS485 isolado (ADM2483/MAX13487), CAN isolado (ISO1050), placas de relés/opto, PoE splitter, PSU DIN 24 V→5 V |
| **G. Áudio** | Rádio com mais potência ou Bluetooth nas mesmas colunas | MAX98357A, TPA3116+BT, BM83/CSR8635 (já analisados em `docs/future.md`) |
| **H. Legado mas popular** | Compatibilidade, substituição barata, bancada de teste | ESP32-WROOM-32 DevKit v1 (A2DP), ESP32-POE-ISO/ESP32-EVB (clássico), ESP32-WROVER, Arduino Nano, W5500, MAX3232, SSD1306, DHT22 |

As sementes são **termos de pesquisa**, não modelos validados. Nenhuma linha desta
tabela significa que o produto existe, está em stock ou tem a especificação indicada.

### 2.3 Portas de entrada (eliminatórias)

Um candidato que falhe **qualquer** porta não entra na pontuação:

| Porta | Critério | Como verificar |
|-------|----------|----------------|
| **G1 — Stack** | ESP32-S3, ESP32-P4 (ou C6 como co-processador). ESP32 clássico só para uma função legacy justificada (ex.: A2DP) | Ficha do fabricante + `platformio.ini` |
| **G2 — Memória** | ≥16 MB flash e ≥8 MB PSRAM (S3); ≥16 MB flash e ≥32 MB PSRAM (P4) | Ficha + fotografia da serigrafia |
| **G3 — Documentação e stock** | Pinout + schematic + datasheet públicos; stock em ≥2 fontes independentes | Wiki do fabricante, Mauser, AliExpress, Olimex |
| **G4 — Licença** | Sem biblioteca non-commercial obrigatória; LGPL relinkável; sem blob fechado no caminho crítico | `SBOM.md`, `THIRD_PARTY_NOTICES`, repositório do fabricante |
| **G5 — Eléctrico** | 3,3 V de I/O (ou level shifting incluído); alimentação documentada; sem pinos em conflito com strapping/USB | Schematic + `board_pins.h` |

### 2.4 Pontuação por critérios

Cada candidato que passe as portas é pontuado de **0 a 3** em seis eixos. A nota
final é a média ponderada (0–3).

| Eixo | Peso | 3 (melhor) | 1 (fraco) | Como avaliar |
|------|------|------------|-----------|--------------|
| **E1. Ajuste ao firmware** | 25% | Corre um pack existente sem mudar código além de pinos | Exige pack novo | Comparar com `packs/` e `board_pins.h` |
| **E2. Interfaces úteis** | 20% | Traz 3+ interfaces que faltam (Ethernet, RS485, CAN, USB, SD, câmara) | Só GPIO | Tabela da §1.6 |
| **E3. Robustez industrial** | 15% | 24 V, isolamento, DIN, −20…+70 °C, watchdog/PMIC | Placa de desenvolvimento nua | Datasheet, certificados |
| **E4. Ecrã / UX** | 10% | Usa um perfil existente ou abre um caminho claro (DSI) | Ecrã exótico sem driver | §1.3 |
| **E5. Disponibilidade e preço** | 15% | Stock UE, <100 €, ciclo de vida ≥5 anos | Só AliExpress/Temu, sem histórico | Loja + data da verificação |
| **E6. Esforço de integração** | 15% | S (pin map) | XL (SoC/toolchain novo) | §2.5 |

Regras de desempate, por ordem: (1) resolve mais lacunas da §1.8; (2) menor esforço;
(3) stock na UE; (4) preço.

### 2.5 Escala de esforço de integração

| Nível | O que implica | Ficheiros / trabalho típico | Prazo indicativo |
|-------|---------------|-----------------------------|------------------|
| **S** | Placa nova que reutiliza tudo | `board_pins.h`, STEP 1/2 do `user_config.h`, entrada em `platformio.ini`, `PINOUT.html`, testes de pinos | 1–2 dias |
| **M** | Placa nova + um periférico ou ecrã novo | S + `display_profiles.h`/`view_*.h` **ou** `sensors/sensor_x.*` + config + página + gráfico | 3–7 dias |
| **L** | Barramento/módulo novo ou pack novo | S/M + módulo core (ex.: 4–20 mA, LoRa, 4G), rotas, página, testes nativos/web, `PAGES/`, SBOM | 2–4 semanas |
| **XL** | SoC, toolchain ou stack de display nova | Novo ambiente, kernel/IDF, drivers, certificação — **fora do âmbito desta lista** | meses |

### 2.6 Esquema da tabela de candidatos (ronda 2)

As tabelas preenchidas estão na §3, uma por categoria (A–H), com estas colunas.
Campos sem evidência ficam `?` — nunca se inventa um preço ou uma especificação.

| Campo | Conteúdo | Obrigatório |
|-------|----------|-------------|
| `ID` | A1, A2, B1… (categoria + número) | sim |
| `Candidato` | Nome comercial exacto + variante (ex.: "ESP32-S3-DevKit-Lipo rev. C") | sim |
| `Fonte` | Loja + link + data da verificação | sim |
| `Preço` | € com IVA, portes à parte, quantidade mínima | sim |
| `SoC` | Modelo, núcleos, frequência, rádio | sim |
| `Flash / PSRAM` | MB | sim |
| `Rede` | Wi-Fi / Ethernet / PoE / celular | sim |
| `USB` | Device / Host / portas | sim |
| `IO` | UART, I²C, SPI, ADC, GPIO livres, DI/DO, RS485, CAN | sim |
| `Ecrã` | Interface + resolução (ou "—") | sim |
| `Energia` | 5 V / 24 V / PoE / bateria | sim |
| `Dimensões / fixação` | mm, DIN, furos | sim |
| `Stock` | UE / China, prazo | sim |
| `Portas G1–G5` | OK / falha (qual) | sim |
| `Notas E1–E6` | 0–3 por eixo + justificação numa linha | sim |
| `Score` | Média ponderada (0–3) | sim |
| `Esforço` | S / M / L / XL | sim |
| `Veredicto` | **piloto** / **shortlist** / **observar** / **rejeitar** | sim |

### 2.7 Método, fontes e pesquisa

**Ronda 2 — varrimento por fonte (uma passagem por fonte, sem catálogo exaustivo):**

| Fonte | O que recolher | Porque |
|-------|----------------|--------|
| **Olimex** | Placas S3/P4, PoE, LiPo, documentação e schematic abertos | Hardware aberto, bons para integração e para o P4 |
| **Waveshare** | Wiki + pinout das placas já usadas e das variantes (ETH, Touch, P4, DSI) | Já há três placas no projecto; continuidade de fornecedor |
| **Mauser.pt** | Gateways industriais, PSU DIN, transceivers, sensores, stock UE | Compra rápida, IVA e garantia na UE |
| **AliExpress** | Módulos e sensores baratos, com reviews e fotos | Prototipagem e sensores de baixo custo |
| **Temu** | Só acessórios não críticos (cabos, caixas, adaptadores) | Preço, mas sem rastreabilidade industrial — **nunca** para IO de máquina |

**Regras de recolha:**

1. Máximo **3 candidatos por categoria** (evita catálogo); E e H vão até 4 porque
   cobrem subfamílias distintas (ar/analógico/presença; placa/conector/consumível).
2. Guardar link, preço e data; uma captura de ecrã por candidato quando o preço for
   volátil.
3. Confirmar sempre na fotografia: modelo do módulo, serigrafia de pinos, versão de
   flash/PSRAM e tensão de entrada.
4. Para cada candidato, dizer **qual lacuna da §1.8 fecha** e **que pack passa a
   usá-lo**.
5. Verificar licenças de todas as bibliotecas que o candidato obrigue a trazer.
6. Nada de compras nesta fase: a saída é uma lista + shortlist + 3 pilotos.

**Formato de entrega da ronda 2 (executado na §3–§6):**

- Tabelas A–H preenchidas (com `?` onde não há evidência).
- Shortlist de 10–15 itens, ordenada por score.
- 3 pilotos recomendados com justificação e custo total.
- Lista de compras por fornecedor (quantidades e alternativas).
- Email com a lista: fica para a Joana no fecho da tarefa (não nesta ronda).

### 2.8 Armadilhas que qualquer candidato tem de respeitar

São factos já pagos em bancada neste repositório; a ronda 2 não os pode redescobrir:

| Armadilha | Consequência | Regra |
|-----------|--------------|-------|
| **S3 GPIO20 tem um glitch de ~170 ms no arranque** | Corrompe o PHY USB com OTG ligado | 10 kΩ GPIO20→GND; **nunca** eFuse `DIS_USB_SERIAL_JTAG` |
| **P4: só a porta 0 do hub USB funciona** | Portas 1–3 não enumeram em nenhum controlador | Não propor placas que dependam das outras portas |
| **P4: Wi-Fi/BT só pelo C6 (SDIO)** | GPIO14–19 ficam reservados | Contar os GPIO livres antes de escolher periféricos |
| **P4: USB Host desliga o Serial CDC** | Debug só por UART0/Telnet | Prever UART0 exposta na placa |
| **Touch-LCD-7 preso a 53.03.13-1** | Subir a plataforma parte o boot (conflito I²C) | Não incluir esta placa em bumps de plataforma |
| **W5500 partilha SPI com MAX31865** | CS dedicado, mas mesmo bus | Não activar os dois em simultâneo sem revisão |
| **HX711 e MAX31865 partilham GPIO19/20** | Um desliga o outro | Escolher um por build |
| **MQ135 e som partilham o ADC** | Leitura cruzada | Escolher um por build |
| **8DI8DO: GPIO4–11 são DI ópticas, não ADC** | Só GPIO1/2/3 mede analógico | Sensores analógicos novos precisam de ADC externo |
| **S3 não tem A2DP** | Bluetooth áudio não toca no HUB | Áudio BT fica no amplificador, não no ESP32 |
| **OTA duplo de 5 MB** | Feature nova pode não caber | Medir `check_image_size.py` antes de prometer |
| **`lib_deps` com `^`/`~`** | Actualização silenciosa muda licença | Fixar versão exacta + SBOM/notices |
| **Bibliotecas novas** | Obrigam a fonte + objectos relinkáveis (LGPL) | `package_third_party.py` por arquitectura |
| **Placa nova** | `PINOUT.html` e `PAGES/` passam a mentir | Actualizar no mesmo commit |

### 2.9 Critério de decisão e saída da ronda 2

Um candidato é **piloto** quando:

- passa as cinco portas G1–G5;
- tem score ≥ **2,4 / 3**;
- esforço ≤ **L**;
- resolve pelo menos uma lacuna da §1.8;
- tem stock verificável (UE preferida) e preço dentro do orçamento definido pelo Nuno.

**Exceção (máximo um piloto):** um candidato que seja a **única** forma na lista de
fechar uma lacuna prioritária pode entrar com score ≥ **1,8**, desde que passe as
portas e o esforço seja ≤ L. A exceção é declarada no piloto (aplicada ao SCD41).

Um candidato é **shortlist** com score ≥ 2,0 e esforço ≤ L. Abaixo disso fica
**observar** (documentado, sem compra) ou **rejeitar** (com a razão numa linha).

No máximo **dois candidatos por categoria** passam a piloto, e no máximo **três
pilotos no total**. A ronda 2 termina com a lista preenchida, os três pilotos
escolhidos e o email preparado para a Joana enviar; a compra, a bancada e o firmware
são rondas seguintes.

---

## 3. Candidatos — ronda 2 (consulta 2026-11-29)

24 candidatos recolhidos nas cinco fontes pedidas. **Todos os preços foram lidos na
data indicada**; não há conversão de câmbio (USD e EUR ficam na moeda da loja) e os
portes não estão incluídos. `?` = não confirmado. As notas E1–E6 usam a escala e os
pesos da §2.4; o score é a média ponderada (0–3).

### 3.1 A — Placas S3 “drop-in”

| ID | Candidato | Fonte (link) | Preço | Flash / PSRAM | Interfaces | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|---------------|------------|-------|-------|---------|-----------|
| A1 | Waveshare **ESP32-S3-ETH** (só placa) | [Waveshare](https://www.waveshare.com/esp32-s3-eth.htm) | US$ 16,99 | 16 MB / 8 MB | W5500 10/100, TF, câmara DVP, USB-C, PoE opcional | 3/3/1/2/2/3 | **2,45** | S | shortlist |
| A2 | Waveshare **ESP32-S3-POE-ETH** (com módulo PoE) | [Mauser](https://mauser.pt/095-8391/waveshare-esp32-s3-poe-eth-placa-de-desenvolvimento-esp32-s3-com-ethernet-poe-wi-fi-e-ble) | €20,76 (promo; normal €23,10; **stock 10**) | 16 MB / 8 MB | W5500 + PoE IEEE 802.3af, TF, câmara, USB-C | 3/3/1/2/3/3 | **2,60** | S | shortlist — compra imediata |
| A3 | Olimex **ESP32-S3-DevKit-Lipo** | [Olimex](https://www.olimex.com/Products/IoT/ESP32-S3/ESP32-S3-DevKit-Lipo/open-source-hardware) | €7,95 | **8 MB** / 8 MB | 2× USB-C, LiPo + carregador, UEXT, OSHW | — | — | S | **rejeitar (G2)** — flash 8 MB não comporta OTA duplo 5 MB + LittleFS 6 MB |

**Leitura:** A2 é a via mais rápida e sem importação para dar Ethernet + PoE aos
packs S3 que hoje só têm Wi-Fi (Rambox32, RS232, HomeE32): stock na UE e montagem
imediata. A1 é a alternativa Waveshare directa, mais barata em USD mas com
portes/IVA. A3 falha a porta de memória apesar do preço e da qualidade OSHW.

### 3.2 B — Gateways industriais S3

| ID | Candidato | Fonte (link) | Preço | Flash / PSRAM | Interfaces | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|---------------|------------|-------|-------|---------|-----------|
| B1 | Waveshare **ESP32-S3-POE-ETH-8DI-8DO** (já usada no Node32-OEE) | [Waveshare](https://www.waveshare.com/esp32-s3-poe-eth-8di-8do.htm) | US$ 41,99 (openelab DE €41,95) | 16 MB / 8 MB | W5500 + PoE, 8 DI ópticas, 8 DO relé, RS485, CAN, TF, DS3231 | 3/3/3/1/2/3 | **2,65** | S | manter (referência) |

**Leitura:** nas fontes consultadas **não apareceu nenhum gateway S3 com entrada
24 V, calha DIN e isolamento em RS485/CAN** que seja melhor do que a 8DI8DO. A lacuna
§1.8-3 (uma só placa industrial, sem DIN nem barramentos isolados) mantém-se aberta;
a resposta prática é a F1/F2 (transceiver isolado) em vez de uma placa nova.

### 3.3 C — Placas P4

| ID | Candidato | Fonte (link) | Preço | Flash / PSRAM | Interfaces | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|---------------|------------|-------|-------|---------|-----------|
| C1 | Waveshare **ESP32-P4-WIFI6-DEV-KIT** (base) | [Waveshare](https://www.waveshare.com/esp32-p4-wifi6-dev-kit.htm) | US$ 18,99 | 16 MB / 32 MB | MIPI-CSI, **MIPI-DSI**, ETH 100M, USB HS Type-A, C6, TF, PoE header | 3/3/1/3/2/2 | **2,40** | M | shortlist |
| C2 | Waveshare **ESP32-P4-WIFI6-DEV-KIT-B** (com DSI 7") | [Waveshare](https://www.waveshare.com/esp32-p4-wifi6-dev-kit.htm) | US$ 74,99* | 16 MB / 32 MB | C1 + ecrã DSI 7" 720×1280, GT9271 | 3/3/1/3/2/2 | **2,40** | L | **piloto** |
| C3 | Olimex **ESP32-P4-PC** | [Olimex](https://www.olimex.com/Products/IoT/ESP32-P4/ESP32-P4-PC/open-source-hardware) | €24,95 | 16 MB / 32 MB (a confirmar) | HDMI + LCD, 4× USB host, ETH, MIPI-CSI, SD, LiPo UPS, PoE opcional, áudio | 2/3/2/2/3/2 | **2,35** | M | shortlist |

\* A página Waveshare mostra o intervalo US$ 18,99–74,99 e não expõe o preço por
variante no HTML; o topo do intervalo corresponde ao KIT-B/C. Confirmar no carrinho
antes de comprar. Alternativa: C1 (18,99) + D1 (49,99) = 68,98, sem o cabo/kit.

**Leitura:** C2 é a única via na lista que fecha a lacuna MIPI-DSI (§1.8-2) e ainda
traz Wi-Fi 6/BT 5 por C6, Ethernet e USB HS. C3 é mais barata e tem HDMI/4 USB/LiPo,
mas não tem rádio onboard e o HDMI exige uma stack nova; fica como alternativa wired.

### 3.4 D — Ecrãs

| ID | Candidato | Fonte (link) | Preço | Resolução / interface | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|-----------------------|-------|-------|---------|-----------|
| D1 | Waveshare **7-DSI-TOUCH-A** | [Waveshare](https://www.waveshare.com/7-dsi-touch-a.htm) | US$ 49,99 | 720×1280, MIPI 2-lane, GT9271, 10 pontos | 2/1/1/3/2/2 | **1,75** | M | observar (só faz sentido com P4) |
| D2 | Waveshare **2,4" LCD SPI** (ILI9341) | [AliExpress](https://www.aliexpress.com/item/1005009014044858.html) | US$ 13,35 | 240×320, SPI, 65k cores | 3/1/1/2/3/2 | **2,05** | M | shortlist |
| D3 | Waveshare **ESP32-S3-Touch-LCD-4** | [Mauser](https://mauser.pt/095-8398/waveshare-28154-placa-de-desenvolvimento-esp32-s3-com-ecra-tatil-4-wi-fi-ble-5-can-rs485-e-i2c) | €37,60 (**sem stock**; Waveshare US$ 25,99–32,99) | 480×480 RGB touch, CAN, RS485, TF, LiPo | 2/2/1/2/1/2 | **1,70** | M | observar (sem stock) |

**Leitura:** D2 é o upgrade mais barato para um pack que hoje não tem ecrã (CNC,
câmara, OEE), mas exige um perfil novo em `display_profiles.h` e um `view_*.h`. D3
seria um HMI completo (ecrã + CAN + RS485) se houvesse stock; D1 só entra junto com
C1/C2.

### 3.5 E — Sensores

| ID | Candidato | Fonte (link) | Preço | Mede / bus | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|------------|-------|-------|---------|-----------|
| E1 | Sensirion **SCD41** (módulo) | [Mauser](https://mauser.pt/095-8555/scd41-modulo-sensor-medicao-dioxido-carbono-co2) | €31,98 (promo; normal €37,48; **stock 18**) | CO₂ 0–40 000 ppm + T + HR, I²C | 3/2/1/1/3/2 | **2,15** | M | **piloto** (exceção §2.9) |
| E2 | Plantower **PMS5003** | [AliExpress](https://www.aliexpress.com/item/1005002073309250.html) | US$ 13,14 | PM1.0/2.5/10, UART | 2/2/1/1/2/2 | **1,75** | M | observar |
| E3 | **ADS1115** (16-bit, 4 canais) | [AliExpress](https://www.aliexpress.com/item/1005012498259780.html) | US$ 1,09 | 4× ADC 16-bit, I²C | 3/2/1/1/3/2 | **2,15** | M | shortlist |
| E4 | Hi-Link **LD2410C** (mmWave) | [AliExpress](https://www.aliexpress.com/item/1005005875428616.html) | US$ 4,35 | Presença/movimento 24 GHz, UART | 2/2/1/1/3/2 | **1,90** | M | observar |

**Leitura:** E1 fecha a lacuna de CO₂/qualidade do ar (§1.8-6) com um sensor
calibrado e stock na UE; é o único candidato de sensor que passa o corte de piloto
(ver exceção §2.9). E3 é a ponte para 4–20 mA/0–10 V (§1.8-5) por €1. E2/E4 ficam
para uma segunda vaga.

### 3.6 F — Interfaces e transceivers

| ID | Candidato | Fonte (link) | Preço | Interface | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|-----------|-------|-------|---------|-----------|
| F1 | Módulo **TTL↔RS485 isolado** (3,3/5 V, 2 Mbps, auto-direcção) | [AliExpress](https://www.aliexpress.com/item/1005005715296281.html) | US$ 3,99 | RS485 isolado, UART | 3/2/2/1/3/3 | **2,45** | S | **piloto** |
| F2 | Waveshare **TTL↔RS485 isolado, caixa DIN** | [AliExpress](https://www.aliexpress.com/item/1005010074050852.html) | US$ 21,80 | RS485 isolado, calha DIN | 2/2/3/1/2/2 | **2,05** | S | shortlist |
| F3 | **Fonte DIN 5 V 2,4 A 12 W** (tipo Mean Well HDR-15-5) | [Mauser](https://mauser.pt/fontes-de-alimentacao/calha-din) | €21,01 | Alimentação 85–265 VAC → 5 VDC | 3/0/3/1/2/3 | **2,05** | S | shortlist |

**Leitura:** F1 é o candidato com melhor relação valor/esforço de toda a lista:
€4, nenhum driver novo (o Modbus RTU já existe) e fecha o isolamento do barramento
RS485 (§1.8-4). F2 é a versão de quadro eléctrico. F3 resolve a alimentação de
bancada/quadro. **Não foi encontrado** um módulo CAN isolado com evidência de preço
nesta passagem — fica `?` para a próxima.

### 3.7 G — Áudio

| ID | Candidato | Fonte (link) | Preço | Interface | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|-----------|-------|-------|---------|-----------|
| G1 | **MAX98357A** (amp I²S 3 W) | [AliExpress](https://www.aliexpress.com/item/1005008274847319.html) | US$ 1,03 | I²S, 3 W | 3/1/1/1/3/3 | **2,10** | S | shortlist |
| G2 | **TPA3116 + Bluetooth 5.0** (2×50 W) | [AliExpress](https://www.aliexpress.com/item/1005013192665194.html) | €17,69 | Analógico + BT | 2/1/1/1/2/3 | **1,70** | S | observar |

**Leitura:** G1 testa o pipeline I²S sem o UDA1334A e sem amplificador externo; G2
resolve o Bluetooth nas mesmas colunas (o S3 não tem A2DP), mas é um acessório de
bancada, não firmware.

### 3.8 H — Legado mas popular

| ID | Candidato | Fonte (link) | Preço | Para quê | E1–E6 | Score | Esforço | Veredicto |
|----|-----------|--------------|-------|----------|-------|-------|---------|-----------|
| H1 | **ESP32-WROOM-32 DevKit v1** | [AliExpress](https://www.aliexpress.com/w/wholesale-esp32-devkit-v1.html) | US$ 0,99 | A2DP (áudio BT) / bancada | 1/1/1/1/3/2 | **1,45** | M | observar (só A2DP) |
| H2 | **W5500** (módulo SPI) | [AliExpress](https://www.aliexpress.com/w/wholesale-w5500-ethernet-module.html) | US$ 4,29 | Ethernet SPI | 3/2/1/1/3/3 | **2,30** | S | shortlist |
| H3 | **MAX3232** (RS232↔TTL) | [AliExpress](https://www.aliexpress.com/item/1005006342208537.html) | US$ 1,19 | RS232 | 3/2/1/1/3/3 | **2,30** | S | shortlist |
| H4 | **DHT22** (pack 2) | [Temu](https://www.temu.com/-digital-temperature-and-humidity-sensor--sensors-module-with-cable-for-electronic-practice-diy-replace-sht11-sht15-pack-of-2pcs-g-607053007390943.html) | US$ 6,35 | T/HR de bancada | 2/1/1/1/3/2 | **1,70** | M | observar |

**Leitura:** H2/H3 são consumíveis de bancada que o projecto já usa (W5500 e MAX3232);
comprar 2–4 unidades evita ficar bloqueado num teste. H1 só se se quiser A2DP; H4 é
inferior ao AHT20 já suportado.

---

## 4. Shortlist (15 itens, por score)

Inclui a B1 como **referência** (já é a placa do Node32-OEE, não é compra) e 14
compráveis. A coluna “porquê” liga cada item à lacuna da §1.8.

| # | ID | Item | Score | Preço | Porquê (lacuna) |
|---|----|------|-------|-------|------------------|
| 1 | B1 | 8DI8DO (referência) | 2,65 | US$ 41,99 | Benchmark industrial — mantém-se |
| 2 | A2 | ESP32-S3-POE-ETH (Mauser) | 2,60 | €20,76 | Ethernet+PoE nos packs S3 (1, 12) |
| 3 | A1 | ESP32-S3-ETH (Waveshare) | 2,45 | US$ 16,99 | Alternativa a A2 (1, 12) |
| 4 | F1 | RS485 isolado | 2,45 | US$ 3,99 | Isolamento RS485 (4) |
| 5 | C1 | P4-WIFI6 kit base | 2,40 | US$ 18,99 | P4 + DSI (2, 10) |
| 6 | C2 | P4-WIFI6 kit-B (7") | 2,40 | US$ 74,99* | Ecrã MIPI-DSI (2) |
| 7 | C3 | Olimex P4-PC | 2,35 | €24,95 | P4 wired/HDMI/LiPo (2, 7, 10) |
| 8 | H2 | W5500 | 2,30 | US$ 4,29 | Ethernet barata (1) |
| 9 | H3 | MAX3232 | 2,30 | US$ 1,19 | RS232 de bancada (4) |
| 10 | E1 | SCD41 | 2,15 | €31,98 | CO₂/qualidade do ar (6) |
| 11 | E3 | ADS1115 | 2,15 | US$ 1,09 | ADC para 4–20 mA (5) |
| 12 | G1 | MAX98357A | 2,10 | US$ 1,03 | Áudio I²S simples (9) |
| 13 | D2 | LCD 2,4" SPI | 2,05 | US$ 13,35 | Ecrã nos packs sem OLED (1, 12) |
| 14 | F2 | RS485 isolado DIN | 2,05 | US$ 21,80 | Quadro eléctrico (4) |
| 15 | F3 | Fonte DIN 5 V | 2,05 | €21,01 | Alimentação de quadro (7) |

## 5. Os três pilotos

| Piloto | O que compra | Lacuna | Sucesso = | Custo | Esforço |
|--------|--------------|--------|-----------|-------|---------|
| **1. Placa + ecrã** | C2 — ESP32-P4-WIFI6-DEV-KIT-B | MIPI-DSI + P4 (§1.8-2, 10) | Arranca, mostra UI 720×1280, touch GT9271 responde, sem conflito I²C | US$ 74,99* | L |
| **2. Interface** | F1 — TTL↔RS485 isolado | RS485 isolado (§1.8-4) | 1 000 leituras Modbus RTU sem erro a 9 600 e 115 200 bps | US$ 3,99 | S |
| **3. Sensor** | E1 — SCD41 | CO₂/ar (§1.8-6) | Leituras estáveis + gráfico + alerta, a coexistir com AHT20/INA226 | €31,98 | M |

\* Preço a confirmar na variante (ver §3.3). Piloto 3 usa a exceção da §2.9: é o único
candidato que fecha a lacuna de CO₂ e tem score 2,15 (≥1,8). Os três pilotos cobrem
placa, ecrã, interface e sensor, e cabem em ≈ €105 + portes (US$ 78,98 + €31,98).

## 6. Lista de compras por fornecedor

Preços unitários da consulta de 2026-11-29, sem portes. Quantidades já incluem
reposição de bancada quando o item é consumível.

### Waveshare (USD)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| ESP32-P4-WIFI6-DEV-KIT-B | 1 | 74,99 | **74,99** |

Alternativa se o KIT-B não estiver disponível: KIT base (18,99) + 7-DSI-TOUCH-A
(49,99) = 68,98.

### Mauser (EUR, IVA incluído)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| SCD41 (piloto) | 1 | 31,98 (promo) | 31,98 |
| ESP32-S3-POE-ETH (A2) | 1 | 20,76 (promo) | 20,76 |
| Fonte DIN 5 V 2,4 A 12 W (F3) | 1 | 21,01 | 21,01 |
| **Total** | | | **73,75** |

O SCD41 volta a €37,48 depois de 29-11-2026; a A2 volta a €23,10.

### AliExpress (USD)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| TTL↔RS485 isolado (F1) | 2 | 3,99 | 7,98 |
| ADS1115 (E3) | 2 | 1,09 | 2,18 |
| MAX98357A (G1) | 1 | 1,03 | 1,03 |
| W5500 (H2) | 2 | 4,29 | 8,58 |
| MAX3232 (H3) | 4 | 1,19 | 4,76 |
| **Total** | | | **24,53** |

### Temu (USD, opcional)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| DHT22, pack de 2 (H4) | 1 | 6,35 | 6,35 |

### Totais

- **Pilotos (1 unidade de cada):** US$ 78,98 + €31,98 (sem portes).
- **Lista completa:** US$ 99,52 + €73,75 (+ US$ 6,35 opcionais).
- Conversão cambial não aplicada; portes e IVA de importação ficam por confirmar.

## 7. Evidência, riscos e limites desta ronda

1. **Data e volatilidade.** Todos os preços foram lidos a 2026-11-29. As promoções
   Mauser (Black Friday) são válidas de 27 a 29-11-2026; os preços AliExpress variam
   com conta/cupão e os da Waveshare são em USD, sem IVA nem portes.
2. **Stock.** Mauser: SCD41 18 unidades, ESP32-S3-POE-ETH 10; o Touch-LCD-4 está
   esgotado. Waveshare não mostra stock por variante no HTML.
3. **Preço da variante.** O KIT-B aparece como topo do intervalo US$ 18,99–74,99; a
   confirmação tem de ser feita no carrinho. Fica marcado com `*`.
4. **Lacuna B em aberto.** Não foi encontrado gateway S3 24 V/DIN com isolamento;
   a compra recomendada é o transceiver isolado (F1/F2), não uma placa nova.
5. **CAN isolado** não foi cotado (`?`); fica para a próxima passagem, tal como
   CO₂ NDIR alternativo ao SCD41 e medidores de energia Modbus.
6. **Temu** foi usado só para um consumível não crítico (DHT22); não há candidato
   industrial escolhido aí.
7. **Nada foi comprado, aberto ou testado** nesta ronda; os pilotos são uma proposta
   fundamentada, não um resultado de bancada.

---

### Referências internas

- `chatgpt/packs/pack_*.h` — features por pack e locks de placa.
- `chatgpt/src/board_pins.h` — pinagem por placa.
- `chatgpt/src/screen/display_profiles.h` — perfis de ecrã e regra de expansão.
- `chatgpt/src/sensors/` — sensores implementados.
- `chatgpt/src/camera_sensor_map.h` — sensores de câmara e resoluções máximas.
- `chatgpt/platformio.ini` — ambientes, plataformas e `lib_deps`.
- `PINOUT.html` — pinagem consolidada (fonte única de hardware).
- `docs/shopping_list_aliexpress.md` e `docs/shopping_list_aliexpress_shortlist.md` — listas antigas de módulos e protecções.
- `docs/lora_4g.md` — conectividade celular/LoRa (hardware ainda não integrado).
- `docs/future.md` — áudio Bluetooth e UDA1334A.
- `docs/esp32-p4-repos-analise.md` — P4, Olimex e plano MIPI-DSI (P11).
- `docs/usb-host-hub-p4.md` — limites do hub USB no P4.
- `SBOM.md` / `THIRD_PARTY_NOTICES` — licenças e versões.
