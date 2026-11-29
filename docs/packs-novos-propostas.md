# Packs novos — o que o Node32-HUB ainda não consegue fazer

> **Ronda 3 da evolução de hardware.** Data: 2026-11-29.
> Âmbito: **só documentação**. Levanta as funcionalidades que o firmware actual não
> consegue entregar, mapeia o hardware recente que as destrava (S3/S31, LoRa, ecrãs,
> sensores e actuadores) e propõe **12 packs novos concretos**, cada um com hardware,
> esforço, risco e prova de aceitação.
>
> Complementa `docs/lista-hardware-evolucao.md` (inventário + candidatos de placa) e
> não o substitui nem altera. Preços lidos a 2026-11-29 nas fontes indicadas, sem
> câmbio e sem portes; `?` = não confirmado. Sem código, build, OTA, tag, release ou
> bump nesta ronda.

**Índice**

1. [Sumário executivo](#1-sumário-executivo)
2. [O que hoje é impossível](#2-o-que-hoje-é-impossível)
3. [Critérios para um pack novo](#3-critérios-para-um-pack-novo)
4. [Os 12 packs propostos](#4-os-12-packs-propostos)
   - [P1 — LoRa Sensor Bridge](#p1--lora-sensor-bridge)
   - [P2 — Air Quality](#p2--air-quality)
   - [P3 — Process Analog (4–20 mA)](#p3--process-analog-420-ma)
   - [P4 — Remote IO (Modbus RTU)](#p4--remote-io-modbus-rtu)
   - [P5 — Energy Metering](#p5--energy-metering)
   - [P6 — Thermal Monitor](#p6--thermal-monitor)
   - [P7 — Access Control](#p7--access-control)
   - [P8 — Solar/Battery Node](#p8--solarbattery-node)
   - [P9 — AMOLED HMI](#p9--amoled-hmi)
   - [P10 — E-paper Signage](#p10--e-paper-signage)
   - [P11 — CAN Machine Monitor](#p11--can-machine-monitor)
   - [P12 — S31 Next-Gen](#p12--s31-next-gen)
5. [Prioridade e sequência](#5-prioridade-e-sequência)
6. [Lista de compras da primeira vaga](#6-lista-de-compras-da-primeira-vaga)
7. [Evidência, riscos e limites](#7-evidência-riscos-e-limites)

---

## 1. Sumário executivo

O Node32-HUB já cobre bem **rede, série, IO local, câmara, armazenamento, email e
web**. O que falta não é “mais uma placa igual”: são **capacidades físicas** que o
hardware actual não tem — rádio de longo alcance, baixo consumo, imagem térmica,
gases, analógico industrial, IO remoto, medição de energia, RFID, CAN, ecrãs
modernos e a nova geração S31.

| Pack | Desbloqueia | Hardware-chave | Custo HW | Esforço | Vaga |
|------|-------------|----------------|----------|---------|------|
| **P1 LoRa Sensor Bridge** | Rede de sensores a km, sem Wi-Fi | SX1262 868 MHz + antena | US$ 10,48 | L | **1** |
| **P2 Air Quality** | CO₂ fotoacústico + PM2.5/PM10 | SCD41 + PMS5003 | €31,98 + US$ 13,14 | M | **1** |
| **P3 Process Analog** | 4–20 mA / 0–10 V industrial | Receptor 4–20 mA + ADS1115 | US$ 2,94 | M | 2 |
| **P4 Remote IO** | 8+8 IO remoto por RS485 | Modbus RTU IO 8CH + RS485 isolado | US$ 27,98 | M | **1** |
| **P5 Energy Metering** | kWh, potência, custo por máquina | Contador Modbus DIN | €30,12 + US$ 3,99 | M | 2 |
| **P6 Thermal Monitor** | Imagem térmica 32×24, hotspots | MLX90640 | US$ 35,11 | L | 2 |
| **P7 Access Control** | Cartões NFC, utilizadores, relé | PN532 | US$ 3,30 | L | **1** |
| **P8 Solar/Battery Node** | Autonomia com painel + bateria | MAX17048 + CN3791 | US$ 6,98 | L | **1** |
| **P9 AMOLED HMI** | Ecrã redondo 466×466 táctil | Waveshare AMOLED 1.75 | US$ 29,99–39,99 | L | 3 |
| **P10 E-paper Signage** | Painel 7,5" persistente e baixo consumo | e-Paper HAT 800×480 | US$ 56,99 | M/L | 2 |
| **P11 CAN Machine Monitor** | Dados de máquina/veículo por CAN | Transceiver CAN | ~US$ 2 (`?`) | M | 3 |
| **P12 S31 Next-Gen** | Wi-Fi 6, Thread/Zigbee, BT Classic, 1 GbE | ESP32-S31-WROOM-1 | US$ 6,20–15 | **XL** | Estratégica |

**Recomendação:** executar a **vaga 1** (P1, P2, P4, P7, P8) primeiro — custa
≈ **US$ 74 + €32** em hardware, fecha cinco lacunas e não exige placa nova. P9/P10
atacam os ecrãs; P12 só depois de o toolchain Arduino/IDF para S31 estar estável.

---

## 2. O que hoje é impossível

“Impossível” aqui significa: **não há hardware no HUB actual ou não há pack/módulo no
firmware** que o faça, mesmo com configuração manual. A coluna “porquê” separa as duas
causas, porque metade resolve-se só com firmware.

| # | Hoje não conseguimos | Porquê | Pack que resolve | Prioridade |
|---|----------------------|--------|------------------|------------|
| 1 | Ligar sensores a **1–5 km sem Wi-Fi/rede** (campo, silo, estufa, armazém) | Não há rádio sub-GHz nem stack LoRa | P1 | **Alta** |
| 2 | Medir **CO₂ real (óptico/fotoacústico)** e **PM2.5/PM10** | Só existe MQ135 analógico (qualidade do ar relativa) | P2 | **Alta** |
| 3 | Ler **4–20 mA / 0–10 V** de transmissores industriais | Sem receptor de corrente; ADC escasso e 3,3 V | P3 | Média |
| 4 | Expandir **IO por RS485** para além da placa local | Modbus RTU master existe, mas nenhum pack o usa para IO | P4 | **Alta** |
| 5 | Medir **energia (kWh) por máquina/circuito** | Sem contador Modbus, sem página de energia | P5 | Média |
| 6 | Ver **temperatura em imagem térmica** e hotspots | Sem matriz IR | P6 | Média |
| 7 | **Controlo de acesso** por cartão NFC/RFID | Sem leitor, sem base de utilizadores | P7 | **Alta** |
| 8 | Operar **a bateria/solar** com gestão de carga | Sem carregador, sem fuel gauge, sem deep sleep | P8 | **Alta** |
| 9 | Ecrã **redondo/AMOLED** de alta resolução | Só SSD1306/SSD1309 e o RGB 7" do Touch7 | P9 | Baixa/Média |
| 10 | Painel **e-paper** de baixo consumo/persistente | Sem backend SPI nem política de refresh | P10 | Média |
| 11 | Ler **CAN** de máquinas/veículos | TWAI existe mas nenhum pack/página o usa | P11 | Média |
| 12 | **Wi-Fi 6, Thread/Zigbee/Matter, BT Classic (A2DP), 1 GbE** | S3 não tem 802.15.4 nem BT Classic; P4 não tem rádio | P12 | Estratégica |
| 13 | **Pesar** com célula de carga e fazer lotes | HX711 implementado, mas sem pack/página | P13 (firmware) | Baixa |
| 14 | **Sequências de actuadores** (servos/válvulas) | Só 8 relés; sem PWM/servo/stepper | P14 (firmware) | Baixa |

Fora do âmbito desta ronda: **4G/LTE, GPS e satélite** já têm análise de hardware em
`docs/lora_4g.md`; não são duplicados aqui. O mesmo para áudio Bluetooth, tratado em
`docs/future.md`.

---

## 3. Critérios para um pack novo

Um pack novo só entra se cumprir todos:

1. **Corre num alvo existente** (S3 N16R8, S3 CAM, 8DI8DO, Touch-LCD-7, P4). O S31
   (P12) é a única excepção e só entra depois de o ambiente/toolchain existir; não se
   muda de toolchain para abrir um pack normal.
2. **Cabe no firmware:** 16 MB flash, OTA duplo 5 MB, LittleFS 6 MB, PSRAM ≥8 MB.
3. **Zero RAM quando desligado:** flag `ENABLE_*`, guarda `#if`, sem bibliotecas
   arrastadas para os outros packs.
4. **Reutiliza o que existe:** `ConfigManager`, logging, scheduler, email, web
   unificada, `/m`, gráficos, Modbus, SD/PSRAM. Um pack novo não reescreve o core.
5. **Prova mensurável:** cada pack tem um teste de aceitação com número (alcance,
   erro, latência, autonomia), não uma demo de bancada.
6. **Licença e rádio limpas:** bibliotecas pinadas, LGPL relinkável, CE/RED para
   rádio, duty cycle EU respeitado.
7. **Documentação no mesmo commit:** `PAGES/<pack>.md`, `PAGES/WEB_PAGES_REFERENCE.md`,
   `PINOUT.html`, históricos e SBOM.

Escala de esforço igual à da ronda 1: **S** 1–2 dias, **M** 3–7 dias, **L** 2–4
semanas, **XL** meses.

---

## 4. Os 12 packs propostos

### P1 — LoRa Sensor Bridge

**O que desbloqueia.** Sensores remotos a 1–5 km, sem Wi-Fi nem cabos: nível de silo,
humidade de solo, portões, contadores de pulsos, temperatura de armazém. O HUB passa a
ser **gateway LoRa** para os packs existentes (as leituras entram nos gráficos, alertas
e email que já existem).

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Waveshare **Core1262-868M** (SX1262, SPI, TCXO) | [Waveshare](https://www.waveshare.com/core1262-868m.htm) | US$ 7,99 | 850–930 MHz, 22 dBm, 3,3 V; precisa de antena |
| Antena 868 MHz SMA, pack 5 | [Temu](https://www.temu.com/wireless-antenna-5020003573302-s.html) | US$ 2,49 | 5 unidades; suficiente para HUB + 2 nós |
| Alternativa: Olimex **MOD-LORA868-EANT** | [DigiKey](https://www.digikey.com/en/products/detail/olimex-ltd/MOD-LORA868-EANT/21662072) | US$ 16,65 | Módulo Olimex com antena; mais caro |

**Firmware.** Novo módulo `lora_core` (SPI SX1262: reset/busy/IRQ, SF7–SF12, CRC,
CAD), formato de frame `node_id | seq | tipo | payload | CRC16`, registo de nós em
config, página `/lora` (último pacote, RSSI, SNR, bateria), alerta por pacotes em
falta, exportação CSV para SD. Reutiliza scheduler, email, gráficos e `/m`.

**Esforço/risco.** **L**. Riscos: duty cycle EU (1 % em 868,0–868,6 MHz; 10 % em
868,7–869,2), antena mal sintonizada, colisões sem CSMA, pinos SPI livres na N16R8
(auditar em `PINOUT.html` antes de soldar).

**Como provar.** Dois nós a 1 km com linha de vista, SF9/125 kHz, 1 pacote/60 s
durante 24 h: **PER < 1 %**, RSSI/SNR registados, página e alerta a funcionar. Teste
de duty cycle: nenhum canal acima do limite legal.

---

### P2 — Air Quality

**O que desbloqueia.** Medição real de **CO₂ fotoacústico (PASens)** e **partículas
PM1/2.5/10**, com índice de qualidade do ar, gráficos, limites e email. Hoje o HomeE32
só tem MQ135 (analógico, sem valor absoluto).

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Sensirion **SCD41** | [Mauser](https://mauser.pt/095-8555/scd41-modulo-sensor-medicao-dioxido-carbono-co2) | €31,98 (promo; normal €37,48; stock 18) | 0–40 000 ppm, ±(40 ppm + 5 %), T/HR, I²C |
| Plantower **PMS5003** | [AliExpress](https://www.aliexpress.com/item/1005002073309250.html) | US$ 13,14 | PM1/2.5/10, UART 9600 |
| AHT20/BMP280 | já suportado | — | Referência de T/HR/pressão |

**Firmware.** `sensor_scd41` (I²C, single-shot/periodic, calibração FRC) e
`sensor_pms5003` (UART, checksum, média móvel), índice IAQ, página `/air`, gráficos
horários/diários, limites por patamar, alerta email e registo SD. Pack **AirQ** para
N16R8/8DI8DO.

**Esforço/risco.** **M**. Riscos: burn-in do SCD41 (48 h em ar fresco), PMS5003
precisa de 5 V e fluxo de ar, UART extra na N16R8 (pinos livres a confirmar).

**Como provar.** CO₂ de 400 → 2 000 ppm (respiração ou gás de referência), PM2.5 com
incenso: leituras dentro da tolerância do datasheet, gráfico de 24 h, alerta no
patamar, email recebido.

---

### P3 — Process Analog (4–20 mA)

**O que desbloqueia.** Ler transmissores industriais de **4–20 mA** e sinais
**0–10 V** (pressão, nível, caudal, pH, células de carga com transmissor), com escala
engenharia, alarmes de ruptura de laço e totalizadores. Hoje o HUB só tem ADC 3,3 V e
pinos analógicos escassos.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Receptor **4–20 mA → I²C** | [AliExpress](https://www.aliexpress.com/item/1005002828472054.html) | US$ 1,85 | 3–5 V, 4 canais, calibração por software |
| **ADS1115** 16-bit 4 canais | [AliExpress](https://www.aliexpress.com/item/1005012498259780.html) | US$ 1,09 | Para 0–10 V com divisor / sensores de tensão |

**Firmware.** `sensor_analog` com 4 canais, escala linear/quadrática, unidade, ponto
decimal, histerese, alarme de laço aberto (<3,6 mA) e de sobrecorrente (>21 mA), totalizador e
gráficos; mapa para registos Modbus Slave. Pack **Process**.

**Esforço/risco.** **M**. Riscos: ruído e terra comum, isolamento (para 4–20 mA
verdadeiramente industrial usar receptor isolado), calibração de fábrica.

**Como provar.** Calibrador de laço em 4/8/12/16/20 mA: erro < 0,5 % do fundo de
escala; laço aberto gera alarme em < 2 s; 24 h sem deriva > 0,2 %.

---

### P4 — Remote IO (Modbus RTU)

**O que desbloqueia.** Expandir o HUB com **8 DI + 8 DO remotos** por RS485, a 1,2 km
de cabo, e replicar para 2–8 módulos. Hoje a 8DI8DO só tem o IO da própria placa e o
master Modbus RTU não é usado por nenhum pack.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Waveshare **Modbus RTU IO 8CH** | [Waveshare](https://www.waveshare.com/modbus-rtu-io-8ch.htm) | US$ 23,99 | 8 DI + 8 DO isolados, 7–36 V, RS485 |
| Módulo **TTL↔RS485 isolado** | [AliExpress](https://www.aliexpress.com/item/1005005715296281.html) | US$ 3,99 | 3,3/5 V, 2 Mbps, auto-direcção |
| Alternativa local: Olimex **MOD-IO** | [Olimex](https://www.olimex.com/Products/Modules/IO/MOD-IO/open-source-hardware) | €17,95 | 4 relés + 4 DI ópticas + 4 analógicas, I²C (não Modbus; muda o driver) |

**Firmware.** Pack **RemoteIO** sobre o master Modbus RTU existente: tabela de
escravos (ID, função, offsets), polling configurável, mapa DI/DO → página `/remote-io`,
escrita de coils, alarme de escravo offline, espelho em Modbus TCP Slave. Reutiliza
`modbus_*` e o scheduler.

**Esforço/risco.** **M**. Riscos: endereçamento e terminação RS485, latência com muitos
escravos, conflito com RS232 (UART1/UART2 — validar por placa).

**Como provar.** 3 escravos a 9 600 e 115 200 bps: 1 h de polling sem erro, DI→web
< 200 ms, comando de relé < 200 ms, alarme de offline < 3 ciclos.

---

### P5 — Energy Metering

**O que desbloqueia.** Medir **kWh, kW, V, A, PF** por máquina/circuito com contador
Modbus DIN, dashboards de consumo, custo por turno e alerta de consumo anómalo — a
base que falta ao OEE para energia.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Orno **OR-WE-525** (1P, 100 A, RS485) | [Mauser](https://mauser.pt/302-3594/orno-or-we-525-medidor-digital-de-consumo-de-energia-monofasico-100a-c-rs485-para-calha-din) | €30,12 (promo; normal €35,35; **sem stock**) | Modbus-RTU, classe B, MID, DIN 1 módulo |
| Alternativa: Eastron **SDM120** | AliExpress | ~US$ 30–55 (`?`) | 1P, DIN, Modbus |
| RS485 isolado | [AliExpress](https://www.aliexpress.com/item/1005005715296281.html) | US$ 3,99 | Igual ao P4 |

**Firmware.** Pack **Energy**: polling Modbus (kWh import/export, potência, tensão,
corrente, PF), totalizadores diários/mensais, tarifa e custo, página `/energy`,
CSV/gráficos, alerta de consumo fora de banda e de energia reversa. Reutiliza
`chart_history`, SD e email.

**Esforço/risco.** **M**. Riscos: mapa de registos varia por modelo (perfil por
contador), contador sem stock, instalação eléctrica exige técnico.

**Como provar.** 24 h com carga conhecida: kWh do HUB vs display do contador, erro
< 1 %; três tarifas e custo corretos; CSV e alerta.

---

### P6 — Thermal Monitor

**O que desbloqueia.** Câmara térmica **32×24** para manutenção preditiva: hotspot em
quadros eléctricos, rolamentos, fornos, moldes; imagem falsa-cor, máximo/mínimo,
alarme por zona e registo histórico. Hoje não há imagem térmica nenhuma.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| **MLX90640** 32×24 IR array | [AliExpress](https://www.aliexpress.com/item/1005012680261089.html) | US$ 35,11 | I²C, 55°/110° FOV, 32×24 |

**Firmware.** `sensor_mlx90640` (I²C 400 kHz–1 MHz, EEPROM de calibração, interpolação
bilinear), página `/thermal` com paleta, máximo/mínimo/centro, zonas rectangulares,
alarme de ΔT e tendência. Gera PNG/JPEG em PSRAM (o `camera_*` já tem pipeline de
imagem). Pack **Thermal**.

**Esforço/risco.** **L**. Riscos: I²C a 1 MHz exige pull-ups e cabos curtos; calibração
por unidade; custo de CPU para interpolar 768 px; precisão ±1–2 °C (confirmar módulo).

**Como provar.** Corpo de referência a 40/60/80 °C: erro ≤ ±2 °C, hotspot detectado em
< 2 s, imagem servida no browser, alarme e CSV.

---

### P7 — Access Control

**O que desbloqueia.** Leitor **NFC/RFID 13,56 MHz** com base de utilizadores, janelas
horárias, anti-passback, registo de acessos e abertura de relé. Hoje o HUB não lê
cartões nem gere utilizadores; a 8DI8DO tem os relés, mas não a identidade.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| **PN532** NFC/RFID (I²C/SPI/HSU) | [AliExpress](https://www.aliexpress.com/item/1005013106930403.html) | US$ 3,30 | 13,56 MHz, cartões MIFARE |
| Relé | 8DI8DO (onboard) ou módulo 5 V | — | Já existe no pack OEE |

**Firmware.** `nfc_pn532` (I²C), tabela de utilizadores/cartões (UID + nome + validade
+ horário), log em SD/LittleFS, página `/access`, email de intrusão, relé com pulso,
modo “porta aberta demasiado tempo”. Pack **Access** na 8DI8DO.

**Esforço/risco.** **L**. Riscos: UID MIFARE clonável (para produção usar setor
autenticado), colisão de cartões, cabos I²C longos, RGPD (guardar só UID/hash).

**Como provar.** 100 leituras < 500 ms; cartão autorizado abre relé; desconhecido nega
e envia email; log de 30 dias; configuração sobrevive a reboot.

---

### P8 — Solar/Battery Node

**O que desbloqueia.** Nó autónomo a bateria/solar: HUB ou sensor remoto que dorme,
acorda, mede e publica (Wi-Fi/LoRa), com estado de carga, contagem de energia e alerta
de bateria fraca. Hoje não há carregador, fuel gauge nem política de deep sleep.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| **MAX17048** fuel gauge | [AliExpress](https://www.aliexpress.com/item/1005008779169238.html) | US$ 5,24 | I²C, SoC LiPo, alerta |
| **CN3791** MPPT 1 célula | [AliExpress](https://www.aliexpress.com/item/1005012771224686.html) | US$ 1,74 | Painel 6/9/12 V → 4,2 V |
| INA226 | já suportado | — | Corrente/tensão do painel |
| Célula 18650 + painel 6 V | local | ~€10–15 | Consumível |

**Firmware.** `power_manager` (deep sleep com timer/GPIO, leitura de SoC, contagem de
ciclos, brownout), pack **SolarNode** com ciclo “dorme 10 min → mede → publica →
dorme”, buffer de leituras em RTC/PSRAM, alerta de bateria e relatório diário.

**Esforço/risco.** **L**. Riscos: consumo do HUB (Wi-Fi pico), protecção da célula,
medição de corrente em sleep, perda de dados sem RTC, tempo de recarga no inverno.

**Como provar.** 7 dias com 1 leitura/10 min e painel de 6 V: autonomia ≥ 7 dias,
SoC com erro < 5 %, corrente de sleep < 1 mA (medida), recuperação após corte total.

---

### P9 — AMOLED HMI

**O que desbloqueia.** Ecrã **redondo AMOLED 466×466** com touch, alto contraste e
700 cd/m², para HMI de bancada/máquina: estado, sensores, relés, gráficos. Hoje o único
ecrã grande é o RGB 7" do TouchMeteo-7; não há AMOLED nem ecrã redondo.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Waveshare **ESP32-S3-Touch-AMOLED-1.75** | [Waveshare](https://www.waveshare.com/esp32-s3-touch-amoled-1.75.htm) | US$ 29,99–39,99 | 466×466, CO5300 QSPI, CST9217, ES8311, AXP2101, 32 MB flash/8 MB PSRAM |
| Alternativa: Mauser 33691 | [Mauser](https://mauser.pt/095-9590/waveshare-33691-kit-desenvolvimento-esp32-s3-com-ecra-amoled-1-75) | €45,30 (**indisponível**) | Mesma placa com caixa CNC e bateria |

**Firmware.** Novo perfil em `display_profiles.h` (CO5300 QSPI, 466×466, touch
CST9217), backend LVGL 9.6 (já usado no Touch7), pack **HMI Mini** com 4–6 ecrãs
(estado, sensores, relés, rede), brilho, sleep/wake e toque. Reutiliza `screen_cards`,
`view_selector` e o core do `ScreenManager`.

**Esforço/risco.** **L**. Riscos: driver QSPI/AMOLED novo, framebuffer 466×466×2 =
435 KB em PSRAM, touch por I²C, conflito de pinos, supply AXP2101.

**Como provar.** UI a ≥ 30 fps, toque < 100 ms, 24 h sem leak (heap/PSRAM estáveis),
sleep/wake por toque, troca de ecrãs sem artefactos.

---

### P10 — E-paper Signage

**O que desbloqueia.** Painel **7,5" 800×480** que mantém a imagem sem energia, para
placas de máquina, portas, KPI de turno e etiquetas. Hoje não há backend e-paper nem
política de refresh; o OLED não serve para relva/sol.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Waveshare **7.5" e-Paper HAT** (800×480, SPI) | [Waveshare](https://www.waveshare.com/7.5inch-e-paper-hat.htm) | US$ 56,99 | Preto/branco, SPI, ~3–5 s refresh |

**Firmware.** Backend `epaper_display` (SPI, framebuffer 1-bit ~47 KiB, refresh completo
e parcial), perfil de ecrã, pack **Signage** com template (título, 4 KPI, QR, hora),
refresh por scheduler, deep sleep entre actualizações. Reutiliza `ScreenManager` e
`screen_cards` para os dados.

**Esforço/risco.** **M/L**. Riscos: refresh lento e ghosting, ciclos limitados,
alimentação 3,3 V e nível de sinal, sem touch.

**Como provar.** Refresh < 6 s, imagem legível a 2 m, 100 ciclos sem ghosting
significativo, 30 dias com 1 update/hora numa 18650.

---

### P11 — CAN Machine Monitor

**O que desbloqueia.** Ler **CAN 2.0B** de máquinas, veículos e inversores: RPM,
temperatura, estado, códigos de erro; filtros, periódicos e alertas. O TWAI existe no
firmware, mas nenhum pack o usa.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| Transceiver **TJA1050 / SN65HVD230** | AliExpress | ~US$ 2 (`?`) | 3,3 V, CAN_H/CAN_L |
| Cabo OBD-II / DB9 | local | ~€5 | Conforme a máquina |

**Firmware.** Pack **CAN Monitor**: bitrate, modo normal/listen-only, filtros de ID,
buffer circular, perfis de decode (OBD-II PID básico, J1939 PGN), página `/can` com
frames vivas, sniffer, log CSV e alerta de bus-off. Reutiliza `can_core`/`can_runtime`.

**Esforço/risco.** **M**. Riscos: mapa de IDs específico de cada máquina, transceiver
errado (5 V vs 3,3 V), terminação 120 Ω, isolamento.

**Como provar.** 500 kbps: 1 000 frames/s durante 10 min sem perda; decode de RPM e
temperatura num simulador OBD; alerta de bus-off em < 1 s.

---

### P12 — S31 Next-Gen

**O que desbloqueia.** Um salto de plataforma: **Wi-Fi 6**, **Bluetooth 5.4 Classic
(BR/EDR) + LE Audio**, **IEEE 802.15.4 (Thread/Zigbee/Matter)**, **Ethernet 1 GbE**,
RISC-V dual-core 320 MHz, 60 GPIO no chip (54 no módulo), DVP camera, LCD paralelo, 14
canais de touch, PPA e JPEG. Resolve de uma vez o A2DP que o S3 não tem, o
Matter/Thread que o P4 não tem e a rede gigabit que nenhum tem.

**Hardware.**

| Item | Fonte | Preço | Notas |
|------|-------|-------|-------|
| **ESP32-S31-WROOM-1** (N16R8V) | [AliExpress](https://www.aliexpress.com/item/1005012707160597.html) | US$ 6,20 | 16 MB flash/8 MB PSRAM, -40…85 °C (confirmar variante no anúncio) |
| **ESP32-S31-Function-CoreBoard-1** | [DigiKey](https://www.digikey.com/en/products/detail/espressif-systems/esp32-s31-function-coreboard-1/29821760) | US$ 8–15 | Placa com RJ45, USB-A host, USB-C, breakout |

**Firmware.** Novo ambiente `esp32s31` (IDF/Arduino a confirmar), HAL de pinos,
perfil de placa, stack Matter/Thread (ESP-Matter), BT Classic/A2DP, Wi-Fi 6, Ethernet
1 GbE, display paralelo. Reutiliza os módulos de rede/web/config; o resto é port.

**Esforço/risco.** **XL**. Riscos: suporte Arduino-ESP32 para S31 ainda a confirmar;
toolchain e libs novas; certificação; pinagem nova; o S31 não é P4 (sem MIPI-DSI/CSI);
não entra antes de IDF/Arduino estáveis e de haver placa de bancada.

**Como provar.** Build+flash, associação Wi-Fi 6, `iperf` ≥ 600 Mbps no GbE, pairing
Matter com `chip-tool`, A2DP a um altifalante, LCD paralelo a 30 fps.

---

## 5. Prioridade e sequência

**Vaga 1 — agora (fecha 5 lacunas, ≈ US$ 74 + €32):**

| Ordem | Pack | Porquê primeiro | Dependência |
|-------|------|------------------|-------------|
| 1 | **P1 LoRa** | Maior alcance novo por €10; nenhuma placa nova | Antena + duty cycle |
| 2 | **P2 Air Quality** | Sensor calibrado, stock UE, pack novo visível | Burn-in SCD41 |
| 3 | **P4 Remote IO** | Usa Modbus que já existe; IO industrial | RS485 isolado |
| 4 | **P7 Access** | Reutiliza relés da 8DI8DO | PN532 I²C |
| 5 | **P8 Solar** | Abre o caso “sem tomada”; hardware barato | Deep sleep |

**Vaga 2 — depois:** P3 (analógico), P5 (energia), P6 (térmica), P10 (e-paper).
**Vaga 3:** P9 (AMOLED) e P11 (CAN) — maior esforço de driver/decode.
**Estratégica:** P12 (S31), só com placa e toolchain na mão.

**Ganhos de firmware (pouco ou nenhum hardware novo):**
- **P13 Scale/Batch** — o HX711 já existe; falta pack, tara, calibração e lotes (M).
- **P14 Actuator** — relés da 8DI8DO + Olimex MOD-IO2 (€5,95) e, para servos,
  PCA9685 (~US$ 3, `?`); sequências, interlock e rampas (M).

---

## 6. Lista de compras da primeira vaga

Preços de 2026-11-29, sem portes. Só o necessário para provar P1, P2, P4, P7 e P8;
a célula 18650 e o painel solar ficam para compra local.

### Waveshare (USD)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| Core1262-868M (SX1262) | 2 | 7,99 | 15,98 |
| Modbus RTU IO 8CH | 1 | 23,99 | 23,99 |
| **Total** | | | **39,97** |

### Temu (USD)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| Antena 868 MHz SMA, pack 5 | 1 | 2,49 | **2,49** |

### Mauser (EUR, IVA incluído)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| SCD41 (P2) | 1 | 31,98 (promo) | **31,98** |

### AliExpress (USD)

| Item | Qtd | Unit. | Subtotal |
|------|-----|-------|----------|
| PMS5003 (P2) | 1 | 13,14 | 13,14 |
| TTL↔RS485 isolado (P4) | 2 | 3,99 | 7,98 |
| PN532 (P7) | 1 | 3,30 | 3,30 |
| MAX17048 (P8) | 1 | 5,24 | 5,24 |
| CN3791 (P8) | 1 | 1,74 | 1,74 |
| **Total** | | | **31,40** |

**Totais:** US$ 73,86 + €31,98, sem portes. Para levar também P3 e P6, acrescentar
US$ 1,85 + 1,09 (P3) e US$ 35,11 (P6).

---

## 7. Evidência, riscos e limites

1. **Preços e stock** lidos a 2026-11-29; promoções Mauser válidas até 29-11-2026
   (SCD41 volta a €37,48; OR-WE-525 a €35,35). Waveshare em USD, AliExpress/Temu
   variam com conta/cupão; portes e IVA de importação não incluídos.
2. **S31** é hardware real e em produção desde julho de 2026 (Wi-Fi 6, BT 5.4
   Classic+LE, 802.15.4, GbE, 60 GPIO), mas o **suporte Arduino-ESP32** para S31 não
   foi confirmado nesta consulta; P12 é estratégico, não vaga 1.
3. **LoRa** exige cumprir o duty cycle e a certificação EU; o teste de 24 h tem de
   medir também o tempo de emissão, não só o PER.
4. **CAN** ficou com preço `?` (o módulo TJA1050 é barato, mas não foi cotado numa das
   cinco fontes nesta passagem); o pack pode começar em listen-only.
5. **Ecrãs** P9/P10 exigem drivers novos e mais um perfil em `display_profiles.h`;
   o esforço está subestimado se o fornecedor não publicar init/timings.
6. **Nada foi comprado, aberto ou testado.** As provas de aceitação são critérios de
   engenharia, não resultados de bancada.
7. **Não se mexeu** em `docs/lista-hardware-evolucao.md`, no firmware, em Wi-Fi/email,
   nem se fez build, OTA, tag ou release.

---

### Referências internas

- `docs/lista-hardware-evolucao.md` — inventário e candidatos de placa (rondas 1–2).
- `docs/lora_4g.md` — 4G/LoRa/satélite (não duplicado aqui).
- `docs/future.md` — Bluetooth/A2DP e UDA1334A.
- `docs/esp32-p4-repos-analise.md` — P4, Olimex e MIPI-DSI.
- `chatgpt/src/display_profiles.h` — perfis de ecrã e regra de expansão.
- `chatgpt/src/sensors/` — sensores existentes (AHT20, MQ135, HX711, INA226, MAX31865).
- `chatgpt/src/modbus_master*`, `modbus_slave.cpp` — base para P4/P5.
- `chatgpt/src/can_core.*` — base para P11.
- `PAGES/WEB_PAGES_REFERENCE.md` — regra de página/rota/flag para cada pack novo.
- `PINOUT.html` — fonte única de pinagem; atualizar em cada pack.
