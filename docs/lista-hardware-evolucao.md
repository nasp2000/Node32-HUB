# Lista de hardware para a evolução do Node32-HUB

> **Ronda 1 — inventário do que existe hoje + estrutura da lista de candidatos.**
> Data: 2026-11-29. Âmbito: hardware suportado pelo firmware actual (placas-alvo,
> packs, ecrãs, sensores e periféricos) e definição dos critérios com que a ronda 2
> vai escolher o que comprar/testar.
>
> **Regras desta ronda:** só leitura de firmware/packs/docs do repositório e este
> documento. Sem pesquisa externa exaustiva, sem código, sem build, sem teste local,
> sem OTA, sem binários. Preços e especificações de candidatos ficam **por verificar**
> na ronda 2 — nada neste documento é uma recomendação de compra.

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

Uma tabela por categoria (A–H), com estas colunas. Campos sem evidência ficam
`?` — nunca se inventa um preço ou uma especificação.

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

1. Máximo **3 candidatos por categoria** (evita catálogo).
2. Guardar link, preço e data; uma captura de ecrã por candidato quando o preço for
   volátil.
3. Confirmar sempre na fotografia: modelo do módulo, serigrafia de pinos, versão de
   flash/PSRAM e tensão de entrada.
4. Para cada candidato, dizer **qual lacuna da §1.8 fecha** e **que pack passa a
   usá-lo**.
5. Verificar licenças de todas as bibliotecas que o candidato obrigue a trazer.
6. Nada de compras nesta fase: a saída é uma lista + shortlist + 3 pilotos.

**Formato de entrega da ronda 2:**

- Tabelas A–H preenchidas (com `?` onde não há evidência).
- Shortlist de 10–15 itens, ordenada por score.
- 3 pilotos recomendados (placa, ecrã, sensor) com justificação e custo total.
- Lista de compras por fornecedor (quantidades e alternativas).
- Email com a lista (envio pela Joana, formato curto: uma tabela + 3 recomendações).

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

Um candidato é **shortlist** com score ≥ 2,0 e esforço ≤ L. Abaixo disso fica
**observar** (documentado, sem compra) ou **rejeitar** (com a razão numa linha).

No máximo **dois candidatos por categoria** passam a piloto, e no máximo **três
pilotos no total**. A ronda 2 termina com a lista preenchida, os três pilotos
escolhidos e o email enviado; a compra, a bancada e o firmware são rondas seguintes.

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
