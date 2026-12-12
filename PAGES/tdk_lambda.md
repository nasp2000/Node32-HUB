# TDK-Lambda / Genesys — `/tdk-lambda`

> Console SCPI para fontes **TDK-Lambda Genesys (GEN/GENH)** e registo CSV da
> tensão/corrente. Módulo autónomo (não pertence a nenhum pack); a página só existe
> com `ENABLE_TDK_LAMBDA=1`. Referência técnica da fonte: `docs/Fonte/COMANDOS.md`.

> Screenshot: `desktop/tdk_lambda.png` — render do asset pelo harness
> (`build_desktop_shots.py tdk_lambda`), separador **Program** (o editor com mais controlos).

---

## 1. Objective

Enviar comandos SCPI para a fonte (`DVC?`, `MV?`, `MODE?`, `STT?`…), ver as respostas em
directo, e gravar uma linha temporal de tensão/corrente num **CSV diário** com o
standard de telemetria do repo (SD e, sem SD, LittleFS no mesmo caminho).

As respostas **não** são capturadas por uma UART própria: o byte entra no pipeline
RS232 normal (`bufferDados` → `/monitor`), e o módulo recebe uma **cópia**. Com o flag
ligado, o comando enviado também é ecoado no monitor (`TX> …`).

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /tdk-lambda` |
| Feature flag | `ENABLE_TDK_LAMBDA` (`chatgpt/user_config.h`, opt-in comentado; **desligado por omissão**, nenhum pack o liga) |
| Pack | **`pack_rs232`** (2026-11-26) — `ENABLE_TDK_LAMBDA 1`; sem SD nesse build, o CSV usa o espelho LittleFS. Off em todos os outros packs. **Módulo RS232 (2026-11-30):** a página só abre quando o TDK é o dono ativo do UART2; caso contrário serve um cartão "Module inactive" com **Activate**. O interruptor *module switch* da própria página é a mesma decisão (ligar ativa + aplica 9600 8N1/1.5 s; desligar liberta a porta). |
| Dependência | exige **`ENABLE_RS232=1`** no build (usa a fila `enqueueRS232Command` e a UART2); sem RS232 o POST `send` devolve `success:false` |
| WiFi page | `web_routes_tdk_lambda.cpp` → `registerPageGet("/tdk-lambda", …)`, chunked de 3 segmentos, `ETag: FIRMWARE_BUILD`, `Cache-Control: private, max-age=15` |
| Ethernet (W5500) | `ethernet_bootstrap_routes.h` → `streamSharedTdkLambdaPage(chunked)` → `streamTdkLambdaPageToPrint()` |
| APIs | `registerApiRoute()` (WiFi **e** Ethernet via `findApiRouteHandler`) |
| Auth | Basic auth na página e em todas as APIs |
| Never-kick | **A** (`streamNeverExpireFlag()` incondicional — página de processamento local) |
| Renderer order | shell → `streamNeverExpireFlag` → `PAGE_TDK_LAMBDA` (HTML+JS) → auto.js |

Endpoints (todos registados uma vez, servidos nas duas interfaces):

| Método | Path | Devolve |
|---|---|---|
| GET | `/api/tdk-lambda-available` | `{available,message}` (nunca 404 → a página detecta "desligado") |
| GET | `/api/tdk-lambda-status` | `status{…}` + `values{…}` |
| GET | `/api/tdk-lambda-commands` | catálogo (`cmd,group,usage,desc,reply,notes`) |
| GET | `/api/tdk-lambda-log` | últimas 32 linhas (`dir,ageMs,text`) |
| GET | `/api/tdk-lambda-config` | `{enabled,poll,poll_s,csv_every,csv,format,mode,cmd_v,cmd_i,cmd_state,map,scale_v,scale_i,off_v,off_i,rate_v,rate_i,auto_map,listen,allow_write}` |
| GET | `/api/tdk-lambda-config` extras | `addr`, `inject`, `limits{enabled,v_min,v_max,i_max}` |
| GET | `/api/tdk-lambda-samples?n=` | `{samples:[[age_s,volts,amps],…]}` — ring em RAM, ≤**240** pontos (`n` limitado a 240) |
| GET | `/api/tdk-lambda-csv` | ficheiro do dia (`text/csv`, até **1 MB**); descarrega o buffer primeiro, lê para **PSRAM** (nunca um `String` grande no heap) e, se cortar, corta em fim de linha e avisa no monitor |
| POST | `/api/tdk-lambda-send` | corpo `cmd=…` → `{success,message}` |
| POST | `/api/tdk-lambda-rs232-defaults` | aplica e grava a ligação documentada (9600 8N1, flow off, 1,5 s) na RS232 do pack e reinicia a porta (`409` num pack sem RS232) |
| POST | `/api/tdk-lambda-selftest` | arranca o **teste de linha** (`IDN? REV? SN? DVC? MODE?`, uma de cada vez) → `{success,running}`; `409` em modo escuta ou com um teste a correr |
| POST | `/api/tdk-lambda-clear` | limpa o log |
| POST | `/api/tdk-lambda-config` | `poll=0|1&poll_s=60..3600&csv_every=1..60&csv=0|1&format=sensor|table` |
| POST | `/api/tdk-lambda-csv-flush` | força a gravação das linhas em buffer (LittleFS) |
| GET | `/api/tdk-program` | `{success,exists,program}` — programa guardado (JSON canónico) ou `program:null` |
| POST | `/api/tdk-program` | corpo `{"program":{…}}` (ou o objecto só): valida contra a gama da fonte e os limites, grava em `tdklambda.json` (`program_json`) e substitui o programa em RAM. `400` com a razão exacta; recusa com um programa a correr |
| POST | `/api/tdk-program-start` | arranca o programa guardado; `409` com a razão (módulo desligado, modo escuta, escrita desligada, teste de linha a correr, programa a correr, sem programa, link nunca respondeu). Um poll pendente não bloqueia: o primeiro comando do programa espera pelo slot |
| POST | `/api/tdk-program-stop` | aborta já; envia `OUT 0` quando o programa tem "desligar no fim" |

---

## 3. Layout

```
div.page.tdk-lambda > div.wrap          ← the asset opens its own page/wrap
├ <style> (.section-box/.section-title + .tdk-tab-* + .tdk-* helpers)
├ div.actions.nav-inicio > a.btn[href='/'] "Home"
├ h1 "⚡ TDK-Lambda / Genesys" + p.tdk-note (ligações) + p.tdk-note "Hover any control…"
├ div#tdkTabBar .tdk-tab-bar            ← botões criados por JS a partir de TDK_TABS
│   Live | Program | Console | CSV | Setup | Commands   (último separador activo fica em localStorage)
├ div.tdk-panel[data-tab=live] data-tab-default
│   ├ div.section-box 1) Status   #tdkStatus badges + #tdkIdn/#tdkRev/#tdkSn + [Identify]
│   ├ div.section-box 2) Live     .tdk-grid com 8 .tdk-val (#vMeas #vSet #iMeas #iSet #tdkMode #tdkOut #tdkOvp #tdkLast)
│   └ div.section-box 3) Trend    #tdkWin + canvas#tdkChart + limites (#tdkLimOn #tdkLimVMin/Max/IMax #tdkAlert)
├ div.tdk-panel[data-tab=program]
│   └ div.section-box 4) Program
│       ├ topo: #pgTpl (modelos) · #pgName · #pgTick · #pgRepeat (stepper) · #pgOutOff
│       ├ tabela #pgBody: # / V / A / Rampa / Patamar / Até / Limiar / Durante / acções
│       │  (setas de passo por coluna: #pgStepV #pgStepI #pgStepT; cada valor é um stepper −/+ readonly)
│       ├ [➕ Adicionar passo] + #pgDur (duração mínima/total)
│       ├ limites: #pgLimV #pgLimI #pgLimP #pgLimW (steppers)
│       ├ [💾 Guardar programa] [▶ Armar e correr] [■ PARAR] + #pgMsg
│       ├ estado: #pgState #pgStepInfo #pgTime #pgTargets #pgEnergy + barra #pgBar
│       └ linha temporal #pgTimeline (um bloco por passo; o actual destacado)
├ div.tdk-panel[data-tab=console]
│   └ div.section-box 5) Console  #tdkListen #tdkAllowW #tdkGuardMsg + #tdkCmd + botões + pre#tdkLog
├ div.tdk-panel[data-tab=csv]
│   └ div.section-box 6) CSV log
│       ├ .tdk-grid 4 tiles   #csvBackend (SD/LittleFS) · #csvPath · #csvRows · #csvFormat
│       ├ #tdkCsvAuto         (auto/manual + map em uso)
│       ├ linha de controlo   [x] Automatic polling · #tdkPollSec · #tdkCsvEvery · [x] #tdkCsvOn · #tdkFmt · [Flush now]
│       ├ linha de download   #tdkCsvDay (últimos 5 dias) + [Download CSV]
│       ├ h4.tdk-subtitle "Since boot" + 5 quadros: #sessWh #sessCc #sessLim #sessOff #sessTrans
│       └ h4.tdk-subtitle "Last polls" + tabela #tdkPrevBody — as últimas **8** leituras
│         (hora, V, A) do mesmo buffer do gráfico; nenhum endpoint novo
├ div.tdk-panel[data-tab=profile]
│   └ div.section-box 7) Supply profile  presets + campos + #tdkInject #tdkAuto + [Save profile] [Save the detected]
└ div.tdk-panel[data-tab=commands]
    └ div.section-box 8) Commands
        ├ #tdkSearch (filtro) + linha de envio: #tdkCatSel (menu pendente com o catálogo),
        │  [Send] #tdkCatSendBtn, [Load] e #tdkCatSendMsg
        ├ #tdkCatSentLine  "TX> <comando>"  — o que saiu (actualiza no Send e no poll do log)
        ├ #tdkCatReplyLine "RX  <resposta>" — a última resposta da fonte, ao lado do comando
        └ .tdk-tbl 6 colunas (#tdkCat; **a linha inteira** carrega o comando → Console)

**Separadores** (mesma organização de `/access`): o conteúdo é dividido em seis painéis
`.tdk-panel[data-tab]`; `tdkInitTabs()` cria os botões, activa o painel por omissão
(`data-tab-default`) ou o último usado (`localStorage.tdk_tab`) e `tdkShowTab(key)` permite saltar
de fora (usado pela **linha** do catálogo, que carrega o comando e passa ao Console).

**Escrita com dupla confirmação**: "Allow writes" está **desligado por omissão**. Ao ligar aparece
um diálogo (`customConfirm`) que mostra o que vai poder ser escrito e os formatos; só no OK é gravado
— cancelar repõe a caixa e não grava. Com a escrita ligada aparece, por baixo, o painel **"Writable
examples"**: chips (`PV 600`, `PC 1.30`, `OUT 1/0`, `OVP 660`, `UVL 300`, `SAV`) que carregam o
comando na consola, e a tabela **Written as | What it changes | Limit / reply** (`PV <volts>`,
`PC <amps>`, `OUT 1|0`, `OVP <volts>` ≥105 % de PV, `UVL <volts>` ≤ PV, `RMT 0|1|2`, `SAV`/`RCL`,
`CLS`/`RST`). Formato: **mnemónica + espaço + valor, sem `?`** (com `?` é consulta); valores errados
voltam como `C0x/E0x` no registo. `TDK_READ_ONLY=1` continua disponível para um bloqueio total
(compilação).

**Envio pelo catálogo**: o menu pendente `#tdkCatSel` lista **só consultas** (terminadas em `?`); **Send** envia
directamente os que terminam em `?` (consultas) e, para um setpoint (`PV`, `PC`, `OUT`…), carrega a
forma com valor para a Consola em vez de disparar algo sem valor — a mensagem diz o que falta.
**Load** (ou clicar na linha) só preenche a consola. As duas linhas por baixo mostram **`TX> comando`**
e **`RX resposta`** (a última do log, actualizada a cada poll de 3 s), para não ser preciso saltar
para o separador Consola.

**Catálogo**: seis colunas (Command, Group, Usage, Description, Reply, Notes), `table-layout:fixed`
e `overflow-x:hidden` — **nunca há scroll horizontal**; em ecrãs <720 px escondem-se Group e Notes.
Não há botão por linha (o "use" foi removido): a **linha é a acção** (`cursor:pointer`, realce no
hover) e leva o comando para a consola.

**Separador CSV**: quatro quadros com o estado real do ficheiro (backend, caminho, linhas de hoje,
formato), a nota de perfil automático/manual e a tabela das últimas 8 leituras — tudo do
`/api/tdk-lambda-samples` que o gráfico já usa, por isso o custo em firmware é **zero** e o
separador deixou de ser uma caixa vazia. A linha de controlo (auto, intervalo, "row every",
write CSV, formato e Flush now) fica toda na **mesma linha**; o seletor **Day** e o
**Download CSV** ficam numa segunda linha alinhados entre si, para caber sem partir o resto.

**Sobreposições ao `core.css`** (necessárias nesta página): o core dá a **todos** os botões
`width:100%;max-width:420px;margin:6px auto`, o que transformava a barra de separadores num
2+2+1 e cada botão de acção numa pílula de largura total. A página corrige em `.tdk-tab-btn`
(`flex:1 1 0;width:auto`), `.tdk-row > .btn`/`button` (`width:auto;flex:0 0 auto`) e
`.tdk-tbl .btn` (`width:auto`, botão de célula). A tabela do catálogo usa `table-layout:fixed`
com larguras por coluna (a Description estava esmagada).

**Gráfico**: cada série escala ao **seu** min/max (±10 %) e marca os dois extremos — com eixo
desde 0 uma fonte de 600 V com 2 V de ripple era uma linha recta no topo. É **automático**: a
página pede `/api/tdk-lambda-samples` ao carregar e volta a pedir ao ritmo do poll (5…60 s,
`_tdkArmTrend`), sem clique nenhum; o buffer circular tem **240 amostras** (4 h a 1/min, 40 min a
10 s) e a janela é 60/120/240. Três faixas num só canvas — **V, I e P** (P = V×I calculado no
browser, para não crescer o payload), cada uma com a sua escala (min/max ±10 %).
**Custo**: o buffer são 2,9 KB de `.bss` (sem heap), o JSON é ≥ ~10 B/amostra e **nada é escrito
em ficheiro** pelo gráfico; uma aba do browser em segundo plano não faz fetch nenhum
(`document.hidden`, retoma no `visibilitychange`). O LittleFS continua a ser escrito **só** na
janela configurada do CSV (10/30/60 min) ou aos 96 KB. Em `/sensor-charts` o TDK só aparece em builds **com SD**: esse pipeline
(`appendRs232LivePoints`) está dentro de `#if ENABLE_SDCARD==1`, e a linha `TDK …` do inject é
que alimenta esse gráfico.

**Tooltips e descrições**: cada botão, input, select, quadro de valor, coluna da tabela e o
primeiro parágrafo de cada secção tem `title=…` com o texto em inglês e `data-i18n-title=`
(chaves `tdkTip*`/`tdkDesc*`, EN e PT); os dois campos de texto livre usam
`data-i18n-placeholder`. Os controlos dentro de um `<label>` herdam o `title` do label.
```

---

## 4. Inputs

| Input | ID | Notas |
|---|---|---|
| Módulo activo | `tdkEnabled` | liga/desliga o módulo **sem recompilar**: desligado não há poll, nem linhas de CSV, nem comandos (a porta RS232 continua a servir o resto do pack). A escolha é **gravada** (`tdklambda.enabled`) e sobrevive a um reboot |
| Comando | `tdkCmd` | livre; max 32 caracteres (o handler corta); desactivado em modo escuta ou com o módulo desligado |
| Modo escuta | `tdkListen` | **não transmite nada** (poll parado, `send` devolve 409, teste de linha recusado) — para quando o PLC é mestre. Um **valor solto** (`599.99`, resposta do PLC a `MV?`/`MC?`) não é atribuível a V ou I e é **ignorado** — não se inventa a grandeza. O contador sobe em `status.unattributed` (badge na página) e o monitor avisa no máximo 1×/min. Linhas multi-campo (`DVC?`) são lidas normalmente |
| Permitir escrita | `tdkAllowW` | **desligado por omissão**. Ligar pede uma **segunda confirmação** (diálogo com exemplos do que pode ser escrito: `PV 600`, `PC 1.30`, `OUT 1/0`, `OVP 660`, `UVL 300`, `SAV`…); cancelar desliga a caixa e não grava nada. Desligado, só passa a **allow-list de leitura** (`MV? MC? DVC? STT? STAT? FLT? MODE? OUT? IDN? …`); `PV/PC/OUT/OVP/RMT/SAV/G*` → 403. Aplica-se também ao **perfil de poll**: `cmd_v`/`cmd_i`/`cmd_state` que não terminem em `?` são recusados e o módulo volta a `DVC?`/`MC?`/`MODE?`, com aviso no monitor |
| Filtro do catálogo | `tdkSearch` | filtra por comando/grupo/descrição/notas |
| Polling | `tdkPoll` | checkbox; grava na hora (`POST /api/tdk-lambda-config`) |
| Intervalo | `tdkPollSec` | **60…3600 s** entre leituras (piso de 1 minuto: servidor, ConfigManager e input `min='60'`) |
| Linhas por leitura | `tdkCsvEvery` | 1…60: uma linha de CSV a cada N leituras. Com N>1 a linha leva **min/média/máx** e a energia da janela (`samples,v_min,v_max,i_min,i_max,wh`) |
| Gravar CSV | `tdkCsvOn` | checkbox |
| Preço kWh | `tdkPrice` | €/kWh (0 = custo desligado); `POST /api/tdk-lambda-config&kwh_price=…`; o custo é `wh/1000 × preço` |
| Formato CSV | `tdkFmt` | `table` (default, standard: colunas, igual ao CSV do OEE/sensores) ou `sensor` (chave, valor — legado) |
| Modo do perfil | `tdkMode2` | `dvc` (uma pergunta devolve N campos) ou `split` (V e I separadas) |
| Perguntas | `tdkCmdV` `tdkCmdI` `tdkCmdSt` | comandos a enviar no ciclo de poll |
| Mapa de campos | `tdkMap` | índices (0-based) de V medida, V set, I medida, I set, OVP, UVL na resposta |
| Escalas/offsets | `tdkSv` `tdkSi` `tdkOv` `tdkOi` | aplicados depois do mapa (mV/mA → V/A, calibração) |
| Gama da fonte | `tdkRateV` `tdkRateI` | tensão/corrente nominais (600 / 1,3 por omissão). Só servem para a auto-detecção validar a resposta — nunca limitam a leitura |
| Auto-detecção | `tdkAuto` | liga/desliga; **só corrige em runtime, nunca grava** o perfil |
| ➕ Gravar o detetado | botão | copia o mapa/escalas em uso para o perfil gravado (passa a manual fixo) |
| Programa: nome | `pgName` | único campo escrito; máx. 23 caracteres (o resto é sempre por setas) |
| Programa: modelo | `pgTpl` | carrega um dos 4 modelos (rampa, CC-CV, burn-in, ciclo) para o editor — não grava |
| Programa: passo das setas V/A/tempo | `pgStepV` `pgStepI` `pgStepT` | 0,1/1/10 V · 0,01/0,1/1 A · 1/5/30/60 s: o incremento aplicado pelos botões −/+ |
| Programa: passos | `pgv<i>` `pgi<i>` `pgr<i>` `pgh<i>` `pgu<i>` `pgs<i>` | V, A, rampa, patamar, limiar e janela da condição — todos `readonly` com botões −/+; limites do servidor iguais aos da UI (V≤Vmax, A≤Imax, rampa≤3600 s, patamar≤86400 s, janela≤3600 s) |
| Programa: condição | `pgun<i>` | `none` · `I below` · `V above` · `V below` · `I above`; limiar e janela ficam desactivados em `none` |
| Programa: repetir | `pgRepeat` | 1…20 (stepper) |
| Programa: cadência | `pgTick` | 1/2/5/10 s entre leituras durante o run (o poll normal fica suspenso) |
| Programa: limites | `pgLimV` `pgLimI` `pgLimP` `pgLimW` | V/A/W/Wh rígidos; validados contra a gama da fonte no cliente **e** no servidor |
| Programa: saída no fim | `pgOutOff` | ligado = `OUT 0` no fim e em qualquer aborto |

## 5. Buttons

| Botão | Acção |
|---|---|
| 🏠 Início | link `/` |
| ➤ Enviar | `POST /api/tdk-lambda-send` com `tdkCmd` |
| `DVC?` `STT?` `STAT?` `MODE?` | atalhos: preenchem e enviam |
| 🗑 Limpar registo | `POST /api/tdk-lambda-clear` |
| 💾 Gravar agora | `POST /api/tdk-lambda-csv-flush` |
| `usar` (na tabela) | copia o `usage` do catálogo para o input |
| 🔍 Identify | envia `IDN? REV? SN?` (um a um) e mostra a unidade |
| 📡 Testar a linha | `POST /api/tdk-lambda-selftest`: o módulo envia `IDN? REV? SN? DVC? MODE?` uma de cada vez e publica o veredicto (`ok` / `partial` / `no reply`) com a lista do que respondeu. Recusa em modo escuta (409) |
| 🔌 Aplicar defaults RS232 | pede confirmação e `POST /api/tdk-lambda-rs232-defaults`: grava **9600 8N1, sem flow control, timeout 1,5 s, sem inversão, porta activa** na secção RS232 (a mesma que `/rs232` edita), reinicia a UART e volta a ligar o módulo. Fica gravado |
| 💾 Gravar configuração | no fim da página (qualquer aba): envia **todas** as escolhas num único `POST /api/tdk-lambda-config` (`tdkAllBody()`: enabled, listen/allow-write, poll/intervalo, CSV/formato, perfil, gama, addr, inject, limites, auto-map) e grava a secção. Os controlos individuais também gravam ao mudar; o botão é idempotente e cobre um valor escrito sem sair do campo |
| ➕ Gravar o detetado | lê `mapUsed/scaleVUsed/scaleIUsed` do status e grava como perfil |
| Presets do perfil | `GENH600-1.3` (dvc + mapa 0..5), `MV?+MC?` (split), `DVC? em mV/mA` (escala 0,001) — preenchem e gravam |
| 💾 Gravar perfil | `POST /api/tdk-lambda-config` só com os campos do perfil |
| ➕ Adicionar passo | acrescenta um passo (máx. 12) com os valores do último |
| ↑ ↓ ⧉ ✕ (por passo) | subir, descer, duplicar, remover — só no editor, não grava |
| 💾 Guardar programa | valida (cliente + servidor) e grava `program_json`; `400` mostra a razão em `#pgMsg` |
| ▶ Armar e correr | `customConfirm` com nome, repetições, duração, limites e estado da saída; OK → grava e `POST /api/tdk-program-start`. `409` mostra a razão |
| ■ PARAR | `POST /api/tdk-program-stop` (sem confirmação: parar é sempre seguro); fica activo enquanto `state=running` |

---

## 6. Client logic

- `tdkStatus()` a cada **5 s**: `GET /api/tdk-lambda-status` → badges + 8 cartões de valores;
  durante o teste de linha corre também a cada **0,8 s** (até 40 leituras) só para acompanhar o veredicto.
  `values.valid=false` mostra `--` (nunca 0, para não parecer leitura real).
- `tdkLog()` a cada **3 s**: `GET /api/tdk-lambda-log` → `pre#tdkLog` (auto-scroll).
- **Programa**: `tdkProgInit()` lê a gama (`rate_v/rate_i`) e `/api/tdk-program`; sem programa
  guardado carrega o modelo "Ramp test" (não gravado). `tdkProgStatus(status.program)` corre no
  mesmo poll de 5 s: estado, passo/repetição, tempo, alvo, energia e barra. O gráfico Ao vivo
  sobrepõe os **alvos programados a tracejado** (V e I) usando `runAgeMs` do status e a idade de
  cada amostra; após um passo com condição a linha tracejada pode desviar (duração real maior) —
  as linhas do alvo actual no cartão de estado ficam sempre exactas. `_tdkProgTargetAt()` usa a
  duração mínima de cada passo.
- `tdkLoadCfg()` no arranque: preenche os três controlos de CSV/polling.
- `tdkLoadCatalog()` no arranque: catálogo uma vez; `tdkRenderCatalog()` filtra no cliente.
- Sem arrow functions; `d.success`; `fetch` com `cache:'no-store'`.

---


## 6b. Programa (V/I × tempo)

Um programa é uma lista de **passos** + **limites rígidos**. Cada passo tem V e A alvo, uma
**rampa** linear (a partir dos setpoints do passo anterior), um **patamar mínimo** e,
opcionalmente, uma **condição de fim** (I abaixo, V acima, V abaixo, I acima) que tem de se manter
durante N segundos — é isto que permite um CC-CV honesto em vez de "esperar 2 h".

```json
{"name":"Carga CC-CV","tick_ms":2000,"repeat":1,"out_off_end":true,
 "limits":{"vmax":15,"imax":1,"pmax":15,"whmax":20},
 "steps":[{"v":0,"i":0.5,"ramp":5,"hold":5,"until":0,"until_val":0,"stable":0},
          {"v":13.8,"i":0.5,"ramp":30,"hold":0,"until":1,"until_val":0.05,"stable":20},
          {"v":13.8,"i":0.05,"ramp":10,"hold":30,"until":0,"until_val":0,"stable":0}]}
```

**UI sem valores escritos**: todos os números são `readonly` e mudam só pelos botões −/+ (o
incremento vem dos selectores `pgStepV`/`pgStepI`/`pgStepT`, numa linha **Arrow step** acima da
tabela — não dentro dos cabeçalhos das colunas), com mínimo/máximo por campo; o nome é o único
campo de texto. O servidor **revalida tudo** (`tdk_program.h`): passos 1…12, V≤Vmax≤gama,
A≤Imax≤gama, P≤V×I, rampa≤3600 s, patamar≤86400 s, janela≤3600 s, repetição 1…20, tick 1…10 s.

**Execução (firmware, nunca no browser)**:

- `progTick()` corre em `tdkLambdaUpdate()`; enquanto o programa está activo o **poll de telemetria
  fica suspenso** (o programa lê à sua cadência `tick_ms`, 1…10 s) e as linhas de CSV continuam a
  sair dessas leituras.
- Ordem por ciclo: `OUT 1` → `PV <v>` (se o alvo mudou ≥0,1 V) → `PC <i>` (se mudou ≥0,01 A) →
  leitura (`DVC?` em perfil `dvc`; `MV?`/`MC?` alternados em `split`). Um comando de cada vez, com
  ≥350 ms entre eles e o slot `s_pending` livre; respeita o pipeline RS232 (baud, pacing, XON/XOFF).
- Rampa linear de V e I a partir dos setpoints anteriores; o passo termina em
  `rampa + patamar` e, com condição, só depois de a condição se manter `stable_s`.
- **Energia** integra V×I de cada leitura nova (dt limitado a 30 s para um loop parado não inventar
  Wh); **P** e **Wh** abortam o run ao passar os limites.
- **Confirmação de setpoint** (perfil `dvc`): se 4 leituras seguidas não mostrarem `vSet/iSet`
  perto do que foi escrito (2 % + 0,5 V / 5 % + 0,02 A), aborta "setpoint ignored" — a fonte não
  está a seguir (ex.: não está em Remote).
- **Abortos**: limite V/I/P/Wh, duas leituras sem resposta (>2 s cada, linha tomada por um PLC),
  escrita desligada a meio, modo escuta, módulo desligado, STOP do utilizador. Em todos envia
  `OUT 0` quando `out_off_end` está ligado; o motivo fica em `status.program.reason` e no monitor.
- **Nunca retoma após reboot**: o estado do run é RAM; só o programa guardado persiste.
- Fim normal: `state=done`, resumo no monitor (`done: x Wh, y s`). Repetição: recomeça no passo 1
  com os setpoints do último passo como origem da rampa.
- O cartão de estado mostra passo/repetição, tempo, alvo actual, energia e barra; a linha temporal
  destaca o passo actual. O gráfico Ao vivo desenha os **alvos a tracejado** por cima do medido.

**Segurança**: o arranque exige módulo ligado, `allow_write` ligado, fora de modo escuta, sem
teste de linha, linha livre, programa válido e valores já recebidos (se nunca respondeu, recusa).
A escrita é confirmada no servidor e **revalidada a cada tick** — desligar "Allow writes" a meio
aborta o run. O arranque pede confirmação (`customConfirm`) com nome, repetições, duração, limites
e estado da saída.

**Testes**: `tests/native/test_tdk_program.cpp` cobre validação, rampas (subida/descida/passo
zero), fim por tempo/condição, limites com ripple, energia e duração; a bancada corre programas
reais contra o simulador (`tests/packs/rs232/tdk_program_bench.sh`).

## 7. Server API — comportamento

- `status`: inclui `lastLine`, `lastCommand`, `csvPath`, `csvOnSd`, `csvRows`, `lastRxAgeMs`,
  `rateV`, `rateI`, `unattributed` e `selfTest{running,step,steps,ok,fail,result,detail}`.
  `values`: `vMeas,vSet,iMeas,iSet,ovp,uvl,mode,outOn,valid`; `program`:
  `state,name,step,steps,repeat,repeats,stepMs,runMs,runAgeMs,targetV,targetI,energyWh,totalMs,reason`.
- `selftest`: máquina de estados no módulo (uma pergunta por vez, só queries, 4 s por passo).
  `ok` exige a leitura múltipla (`DVC?`) **e** todas as perguntas; nada respondido = `no reply`.
  Corre fora do ciclo de poll (o poll fica suspenso enquanto o teste dura) e recusa em escuta.
- `send`: **recusa em modo escuta** (409) e recusa comandos fora da allow-list
  quando `allow_write` está off (403). O poll do perfil é a única via que não passa pelo `send`:
  por isso `tdkLambdaApplyProfile()` valida as três queries (têm de terminar em `?`) quando a
  escrita está desligada. Só depois enfileira no **pipeline RS232** (`enqueueRS232Command`) — respeita baud, XOFF/XON,
  template e pacing do RS232. Não abre UART própria.
- **`DVC?` é sempre a leitura múltipla**: em modo `dvc` o próprio `cmd_v` é `DVC?`, e a
  classificação da resposta passou a olhar para o comando conhecido antes do "lugar" do perfil
  (`tdkPendingForSend`). Antes, `DVC?` caía no lugar de tensão e a resposta de seis campos era
  lida como um único float: só `vMeas` mudava e a auto-detecção nunca via os seis campos (medição
  na bancada: resposta `swap` dava `vMeas=1.30`, resposta em mV/mA dava `vMeas=599940` com escala 1).
- **Sem resposta não trava**: um pedido sem resposta é libertado ao fim de `tdkReplyTimeoutMs()`
  (3…15 s, **contados desde o envio do pedido** — não desde o último poll, que com o polling
  desligado expirava o pedido manual antes da resposta) e o ciclo volta a tentar no intervalo seguinte
  (*"no reply (timeout) - retrying next interval"* no monitor).
- **Alertas de inatividade (`/alerts-config`)**: a página de alertas é passiva — não altera
  poll, CSV nem tendência. Cada resposta do TDK repõe o contador de inatividade (qualquer byte
  RS232 o faz) e o e-mail leva as últimas linhas do buffer, incluindo os `TX`/`RX` do TDK. Com o
  poll ligado e a fonte a responder o alerta **nunca dispara**; se a linha morrer, dispara ao fim
  do tempo configurado — um aviso de "ligação morta" de graça. O timeout tem de ser **maior** que
  o intervalo de poll (piso de 60 s): 5 min de alerta com poll de 30 min dispara entre leituras.
  Os **limites V/I do próprio módulo** (aba Live) são outra coisa: ficam no monitor e no badge,
  não enviam e-mail.
- **Baud**: o módulo usa a RS232 do pack (`baudrate`, frame e flow da página **RS232**), não uma
  porta própria. Na bancada o Node32 corre a **19200 8N1**; o simulador tem de estar no mesmo baud.
- **Auto-detecção** (`applyAutoMap`): corre na resposta múltipla do poll e também numa linha
  multi-campo não pedida (modo escuta). Nunca grava o perfil; o botão **➕ Gravar o detetado**
  é que o torna manual.
- `config`: `setTdkLambda()` persiste (config doc, `markDirtyAndScheduleSave`) e aplica em
  runtime (`tdkLambdaSetPoll/SetCsv`).
- `csv-flush`: força a escrita do buffer (útil antes de desligar); normalmente é a janela de 30 min ou a marca de água de 96 KB que grava.

## 8. Persistence

O programa do separador Program fica em `tdklambda.program_json` (JSON canónico, ~1 KB) dentro do mesmo ficheiro; é validado contra a gama da fonte ao gravar **e** ao arrancar.

| Dado | Onde |
|---|---|
| `enabled` | mesmo doc: **interruptor do módulo** (default `true`) — desligado não faz poll/CSV/SCPI após reboot |
| `poll`, `poll_s`, `csv`, `csv_format` | doc de config, secção `tdklambda` (defaults em `ensureAllFieldsExist`, leitura com fallback seguro) |
| **perfil da fonte** | mesma secção: `mode`, `cmd_v`, `cmd_i`, `cmd_state`, `map`, `scale_v`, `scale_i`, `off_v`, `off_i` — gravado por unidade e aplicado no boot (`tdkLambdaApplyProfile`) |
| Custo de energia | `kwh_price` (€/kWh, default `0` = off), `energy_day_wh` + `energy_day_key` + `energy_total_wh` na mesma secção; gravados **1x/dia** e **antes de OTA/reboot** (nunca a cada poll) |
| CSV | `/<sistema>/TDK_DD-MM-AAAA.csv` — **SD** quando `sdcardShouldUseSD()`, senão **LittleFS no mesmo caminho** (root dinâmico `/<sys>/` já coberto por `flash_fallback_cleanup.h`) |
| Log TX/RX | RAM (32 linhas); o histórico completo vive no pipeline RS232 (`/monitor`, `.chart`, CSV de texto) |

**Dois formatos** (`csv_format` na config, **default `table`** — o standard, igual ao CSV
diário do OEE e dos sensores). **Ambos começam com o timestamp completo (`AAAA-MM-DD HH:MM:SS`)**
e ambos têm **cabeçalho na primeira linha** de um ficheiro novo:

| Formato | Primeira linha | Linha de dados |
|---|---|---|
| `table` (**default**, standard) | `timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,v_min,v_max,i_min,i_max,wh` | `2026-11-28 10:00:00,599.99,600.00,0.500,1.300,300.00,660.0,0.0,CV,1,1,599.99,599.99,0.500,0.500,0.0833` |
| `sensor` (opt-in, legado) | `# timestamp, vout, vmin, vmax, iout, imin, imax, power, wh, n, vset, iset, ovp, uvl, mode, out` (a linha é chave/valor, como os sensores de temperatura — `SensorConfigManager::formatCSV`) | `2026-11-28 10:00:00, vout, 599.99, vmin, 599.90, vmax, 600.10, …, mode, CV, out, ON` |

**Um só CSV por módulo, com o sistema à frente** (2026-12-02): o ficheiro do dia
é `/<sys>/<sys>_TDK_<data>.csv` (ex.: `HomeE32/HomeE32_TDK_02-12-2026.csv`) e a
captura passiva do pipeline fica silenciosa enquanto o módulo escreve
(`rs232_capture_policy.h`) — nunca há dois ficheiros para a mesma fonte no mesmo
dia. Sem módulo, a captura usa `<sys>_<TAG>_<data>.csv`
(`rs232ModuleFileTag()`: AMADA/IPG/RAMBOX) ou `<sys>_RS232_<data>.csv` se a porta
não tiver dono. Regra completa em `ARCHITECTURE.md` §6.1 (2b).

Uma config antiga com `sensor` é migrada **uma vez** para `table` no arranque
(`ensureAllFieldsExist`, marcador `csv_fmt_v2`), porque `sensor` era o default do firmware e não
uma escolha do utilizador. O CSV diário do TDK é o que o EMAILDAY anexa (`/HomeE32/TDK_<data>.csv`).

- **Agregado semanal (UID368)**: uma vez por dia o CSV diário é reduzido a
  `/<sys>/<sys>_TDK_wk<NN>-<AAAA>.csv` (`date,v_avg,v_min,v_max,i_avg,i_min,i_max,p_avg,wh_day,cv_pct,cc_pct,off_pct,out_pct,samples`),
  com médias ponderadas pelas `samples`, min/max do dia, energia (primeira→última `wh`) e a
  percentagem de janelas em CV/CC/OFF/OUT. Mesmo motor dos outros módulos (`weekly_rollup`):
  1×/dia, catch-up de 7 dias, idempotente por data, nunca dentro da janela de reboot diário.
  O ficheiro é anexado ao EMAILDAY e o email leva também um bloco `Registos: (TDK DD-MM-AAAA)`
  com resumo + tabela de 2 em 2 horas (tensão/corrente/potência), antes do rodapé standard.

Trocar de formato a meio do dia **não mistura** os dois no mesmo ficheiro: o ficheiro do dia é
renomeado com o sufixo do formato que tinha (`TDK_28-11-2026_sensor.csv` / `…_table.csv`) e o novo
começa de zero com o seu cabeçalho. O `tdk_csv_report.py` ignora as linhas `#`
(`# BOOT`, `# DAILY_TOTAL`, `# FAULT`).

### 8.1 Custo de energia

`kwh_price` (€/kWh) é editável no Setup do `/tdk-lambda`. O custo é sempre
`wh / 1000 × kwh_price`; `0` desliga o cálculo e a UI mostra `--`.

- **Sessão**: `sessionWh` (desde o boot) × preço.
- **Hoje**: `energy_day_wh`, acumulado no dia local; no cambio de data é escrito
  **uma linha** `# DAILY_TOTAL AAAA-MM-DD wh=… kwh=… cost_eur=…` no CSV do novo
  dia (o cabeçalho é escrito antes, se o ficheiro for novo).
- **Total**: `energy_total_wh` desde a instalação; também atualizado no fim do dia
  e antes de OTA/reboot.
- **Escritas**: zero por poll. O contador (`energy_day_wh`, `energy_day_key`,
  `energy_total_wh`) vai para `tdklambda.json` **1x/dia** e **1x antes de
  OTA/reboot**, com `saveSection("tdklambda")` (tmp → validar → rename). A linha
  `# DAILY_TOTAL` segue o backend do CSV (SD ou espelho LittleFS).
- O `tdk_csv_report.py` ignora `#`; ferramentas que leiam o CSV podem somar os
  `wh` das linhas e/ou usar a linha `# DAILY_TOTAL`.

## 8b. Gráfico (decisão de desenho)

Desenhado **no browser** (canvas 2D), com os dados de `/api/tdk-lambda-samples`:

| Aspecto | Escolha | Custo |
|---|---|---|
| Anel de amostras | `s_ring[120]` (12 B cada) em **BSS**, não heap | 1,44 KB fixos, só com o flag ligado |
| Resposta | 60 pontos ≈ **1,2 KB** de JSON; `HttpResponse.body` faz uma cópia → ~2,5 KB transitórios, libertados no fim do pedido | zero PSRAM, zero parse de ficheiro |
| Desenho | canvas do browser, sem Chart.js nem libs | 0 B no dispositivo |
| Actualização | 30 s; **só redesenha** quando a assinatura (nº + última amostra) muda | evita repaint e pedidos inúteis |
| Alternativa rejeitada | servir o `.chart` com Chart.js (infra de sensores) | mais heap (parse do ficheiro) e duplicava o CSV que já escrevemos |

**E a página `/sensor-charts`?** Depende do build:

- **`pack_rs232` (sem SD)**: não mostra o TDK. O pipeline do gráfico RS232
  (`appendRs232LivePoints` → `logDataToSdcard`) está **dentro de `#if ENABLE_SDCARD==1`**;
  sem cartão não há pontos, e o separador RS232 fica vazio. O gráfico deste pack é o
  **canvas da própria página** (§8b), que não depende de SD.
- **Builds com SD** (ex.: Waveshare) e `ENABLE_TDK_LAMBDA=1`: as respostas `DVC?` entram
  no separador **RS232** como `rs232_col1..6` (V med, V set, I med, I set, OVP, UVL), com
  nomes genéricos — não há API para renomear colunas RS232.
- A linha de `inject` leva o prefixo **`TDK `** exactamente para o parser numérico do
  gráfico a ignorar (sem o prefixo, a data ISO seria lida como `2026,-11,-26,10,0,0` e
  criava uma linha de lixo no gráfico).

### 8.1 Esquema do CSV (v2)

Uma linha por janela de `csv_every` leituras (1 = cada leitura, comportamento antigo):

```
v2 (tabela):  timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out,samples,v_min,v_max,i_min,i_max,wh
v2 (sensor):  ts, vout, 600.22, vmin, ... , wh, 13.060, n, 6, vset, ... , mode, CV, out, ON
v1 (antigo):  timestamp,v_meas,v_set,i_meas,i_set,p_w,ovp,uvl,mode,out
```

- `v_meas`/`i_meas` são a **média** da janela; `p_w` = média × média;
- `v_min/v_max/i_min/i_max` apanham o pico **dentro** da janela (um único sample de 60 s esconde-o);
- `wh` = energia da janela (regra do rectângulo entre amostras);
- `samples` = quantas leituras entraram na linha (1 no esquema antigo).

Contadores de sessão (RAM, desde o arranque) no `/api/tdk-lambda-status` e nos quadros
"Since boot" da página: `sessionWh`, `sessionCcMs`, `sessionLimitMs`, `sessionOffMs`,
`cvccTransitions` (mudanças CV↔CC). `csvRowMs` = cadência nominal da linha (`poll × N`).

### 8.4 Download do CSV (janela de 5 dias)

O botão **Download CSV** (tab CSV) só oferece os **5 ficheiros mais recentes** (select *Day*;
um ficheiro por dia → caminha para trás a partir de hoje até 5 existentes, tecto de 30 dias,
com `exists()` baratos — a página não lista pastas nem lê conteúdo). O
`/api/tdk-lambda-status` expõe `csvDays` (esses ≤5, mais recente primeiro) e o endpoint
`/api/tdk-lambda-csv?date=DD-MM-YYYY` **valida a mesma lista no servidor** (fora dela →
400 “only the 5 most recent CSV files… use /files”). Todos os outros ficheiros ficam no
**SD** e vão-se pelo explorador de ficheiros (`/files`).

### 8.5 Endurance (ensaio de longa duração: 250/500/2000 h…)

Piloto de endurance configurável (owner 2026-12-06, alvo em horas — não é fixo em 2000):

- **Página** (tab CSV, bloco "Endurance run"): *Target h* + **Run name** (8–10 letras/dígitos,
  `-`/`_` permitidos) + **Start / Reset / Stop**. O início é um **timestamp de relógio**
  (`endurance_start_ts` persistido) — o progresso sobrevive a reboots; o firmware calcula horas
  decorridas e % do alvo. Target 0 = off. O nome fica bloqueado enquanto o ensaio corre e é
  persistido (`endurance_label`); Start/Reset recusam um nome cujo CSV já exista para a mesma data.
- **CSV do ensaio**: `/{sys}/endurance.<nome>.<DD-MM-AAAA>.csv` (data de início no nome; SD senão
  LittleFS). Só médias diárias, uma linha por dia:
  `date,hours,samples,v_avg,v_min,v_max,i_avg,i_min,i_max,p_avg,wh,cv_pct,cc_pct,off_pct,out_pct,i_cv_avg,v_set_avg,i_set_avg,poll_fail,boots,gaps,ot_ev,ovp_ev,so_ev,ac_ev,cost_eur`.
  `hours` é o tempo de ensaio dentro desse dia (arranque/Stop a meio contam só a parte do dia); as
  médias são pesadas pelos `samples` de cada janela. `i_cv_avg` é a corrente média **só em CV**
  (fuga do banco, sem misturar CC/off); `v_set_avg`/`i_set_avg` dizem se o setpoint mudou no dia;
  `poll_fail`/`boots`/`gaps` medem a cobertura (timeouts, reinícios do gravador, janelas em falta —
  uma janela conta como lacuna quando o intervalo entre linhas passa de 1,5× a janela configurada);
  `ot_ev`/`ovp_ev`/`so_ev`/`ac_ev` contam **eventos** de proteção; `cost_eur` usa o `kwh_price` do
  dia (`0` = preço desligado). Grava no fecho do dia
  (a mesma janela calma do rollup semanal) e uma linha parcial no Stop/alvo atingido — **1 a 2
  escritas por dia**, sem heap (acumulador fixo em BSS; lê o CSV diário linha a linha). Idempotente
  por data (catch-up de 7 dias); no alvo o ensaio fecha sozinho e o ficheiro fica guardado. O
  `endurance.*.csv` está **protegido da limpeza automática** (a data é o início; um ensaio longo
  pareceria antigo) — apaga-se à mão no explorador quando já não interessar.
- **Sonda de proteções** (1×/h, fora do ciclo de medida): `STAT?` e depois `FLT?`. Um bit novo no
  registo de falha escreve `# FAULT <ts> flt=XX stat=XX new=XX` no CSV do dia e uma linha `WARN` no
  monitor. O registo é *latched*: uma falha que persiste não gera uma linha por hora; a primeira
  sonda depois de um boot relata de novo o que estiver latched (o `# BOOT` marca o reinício). Um
  timeout da sonda **não** conta como `poll_fail` do link de medida. O email diário (EMAILDAY) leva a
  mesma contagem numa linha `Eventos   boots … OT … OVP … SO … AC …`.
- **Marcador de arranque**: cada boot escreve `# BOOT <ts> uptime_s=<n> target_h=<n>` no CSV do dia
  (uma linha por arranque: a análise de lacunas sabe quando o gravador reiniciou).
- **DAILY_TOTAL** enriquecido: `# DAILY_TOTAL <data> wh=… kwh=… cost_eur=… samples=<n> poll_fail=<n>`
  — quantas leituras entraram no dia e quantos timeouts houve (saúde do link durante o ensaio). A
  linha é escrita no ficheiro do **dia seguinte** (no rollover); o leitor do ensaio vai buscá-la ao
  ficheiro seguinte e confere a data dentro da linha antes de somar o `poll_fail` ao dia certo.
- **Retenção**: o CSV do ensaio é protegido da limpeza automática (uma linha/dia é a memória do
  ensaio). O CSV **bruto** segue a limpeza normal: para 2000 h de forma de onda é preciso **SD**;
  sem SD (só LittleFS) os ficheiros antigos desaparecem e fica o resumo diário — a linha do ensaio
  não se perde.
- **Leituras do ensaio** (fonte a alimentar um **banco de condensadores**, nunca um individual):
  *fuga* = `i_meas` em CV com carga estabilizada (soma das fugas do banco; um degrau indica anomalia,
  mas não é atribuível a um condensador sem instrumentação por ramo); *deriva de C do banco* = passo
  de carga a corrente constante no Programa existente → `C = I·Δt/ΔV` por semana; *regulação* =
  `v_set_avg` vs `v_avg` + min/max por janela; *energia* = Wh/DAILY_TOTAL; *cobertura* = `gaps` +
  `samples`/`poll_fail`/`boots` por dia; *falhas* = `ot_ev`/`ovp_ev`/`so_ev`/`ac_ev`.
- **API**: `/api/tdk-lambda-status` traz `enduranceTargetH`, `enduranceStartTs`, `enduranceElapsedH`,
  `endurancePct`, `daySamples`, `dayPollFails`; `/api/tdk-lambda-config` GET/POST
  `endurance_target_h` + `endurance_action` + `endurance_label` (`start`/`reset`/`stop`;
  start/reset exigem NTP sincronizado; reset/start com ficheiro existente devolvem erro).

### 8.2 Relatório do CSV

`tests/packs/rs232/tdk_csv_report.py` (só stdlib) lê o ficheiro do dia — v1, v2 ou sensor — e
devolve: energia (kWh), potência média/pico, R aparente (mín/média/máx), tempo em CC, tempo no
limite, tempo com saída desligada, standby, transições CV↔CC, deriva entre a primeira e a última
hora **com carga**, tabela hora a hora, as 5 maiores excursões dentro de uma linha, um gráfico SVG
e — para endurance — **lacunas de registo > 5 min** (tabela de/período/faltante; qualquer pausa
maior que 5× o passo nominal).

```bash
python3 tests/packs/rs232/tdk_csv_report.py TDK_27-11-2026.csv --out report.md --svg report.svg
python3 tests/packs/rs232/tdk_csv_report.py --selftest    # v1/v2/sensor + energia/CC/limite/SVG
```


### 8.3 EMAILDAY e alertas por destinatários

- **EMAILDAY** (`emailday` na consola/Telnet, ou agendado como comando) envia os ficheiros do dia
  da pasta `/<sistema>/`; o `TDK_DD-MM-YYYY.csv` está lá e é aceite (`.csv` + sufixo da data), com
  o **corpo e rodapé standard** dos outros emails. Antes do envio, `safeFlushBeforeCriticalCommand()`
  chama `tdkLambdaCsvFlushNow()` — sem isso o anexo sairia até 30 min atrasado (o buffer de 128 KB só
  escreve à janela/96 KB). Sem cartão SD o ficheiro está no LittleFS e o mesmo flush aplica-se.
- **FTP** (`ENABLE_FTP_CLIENT` ligado no `pack_rs232`): o cliente envia os ficheiros de
  `ftp_local_dir` filtrados por glob (`*.csv;*.log`…). Antes de transmitir um `TDK_*.csv` chama
  `tdkLambdaCsvFlushNow()` — só para esse ficheiro, nunca em cada ciclo — e o journal
  (`ftp_sent.log`) passa a registar o **tamanho realmente transmitido**, não o do scan (o flush
  anterior tornava o do scan obsoleto, o que reenviava o mesmo ficheiro no ciclo seguinte).
- **Destinatários / alertas**: os bytes da fonte entram no pipeline RS232 **sem serem consumidos**
  (cópia não destrutiva), por isso as respostas `DVC?` aparecem no `/monitor` como qualquer linha; e
  com `inject` ligado é injectada uma linha `TDK <ts>, vout, …, power, 784.49, mode, CV`. Os alertas
  de limites escrevem `[TDK] ALERT: <motivo> (<V> / <A>)` no monitor. Regras de destinatário
  recomendadas: palavra **`alert`** (alarme da fonte), **`TDK`** (qualquer leitura, com throttle) ou
  uma regra numérica sobre `power`/`vout` do inject.


## 9. Runtime engine

- `tdkLambdaBegin()` (setup): lê a config; o módulo não abre UART.
- `tdkLambdaOnRxByte()` em `loop_impl.h`: **cópia** de cada byte RS232; acumula até `CR` e
  despacha a linha pelo tipo de pergunta pendente (`DVC?` → 6 floats; `MODE?` → CV/CC/OFF;
  `OUT?` → ON/OFF). Em modo *listener* (PLC dono da linha) aceita linhas `DVC?` espontâneas.
- **Auto-detecção (primeira resposta)**: na 1.ª resposta com ≥4 números, `tdkSuggestMap()`
  testa as 8 disposições documentadas (V,V,I,I) × 4 escalas (1 / 0,1 / 0,01 / 0,001) contra
  os **ratings da unidade** (`rate_v` 600 / `rate_i` 1,3) e adopta a que encaixa; regista em
  `/monitor` (`[TDK] perfil ajustado automaticamente: …`). É **transitória**: nunca escreve
  na config, por isso o perfil gravado (modo manual) mantém-se e volta no próximo boot.
  Se a resposta for ambígua (0 V, pares empatados) **não mexe** — fica o perfil gravado.
  Botão "Gravar o detetado" promove a detecção a perfil manual.
- **OLED (cartões de linha 3)**: num build com `ENABLE_TDK_LAMBDA=1` a **terceira linha** ganha o
  cartão do PSU como **primeiro da rotação** — o primário leva **peso 2** (aparece 2 de cada N
  turnos), com ordem **determinística** de 6 s (era `random`). O 0.96" só tem 3 linhas, por isso a
  rotação é obrigatória para não se perder informação.

  Modelo dos cartões (`chatgpt/src/screen/screen_cards.h`): cada cartão tem **duas formas**
  (`text` completa, `compact` curta), `weight` (turnos por ciclo) e `stale` (leitura velha → prefixo
  `~`). Quem compõe os cartões de cada módulo é `screen/screen_cards_pack.h`; o `screen.cpp` só
  roda a lista, sem `#if` de packs no caminho de estado.

  A forma escolhida vem do **perfil do painel** (`activeDisplayProfile()`), não de `#if SCREEN_TYPE`:
  - **0.96" (SCREEN_TYPE 1)** — as linhas desenham a **texto tamanho 2 → 10 caracteres**; textos
    até 2× a largura são truncados com `~`, só os muito longos fazem marquee. O cartão do PSU usa a
    forma compacta: `600V 1.30A`, ou `listen` / `ALERT` / `C04` / `wait`;
  - **2.42" (SCREEN_TYPE 2)** — desenha a **tamanho 1 → 21 caracteres**: forma completa
    `TDK 600V 1.30A CV`, idem estados. Todas as linhas passam por `fitForPanel()` (largura do
    painel + `~` na truncagem, em vez do antigo `substring(0, 21)` silencioso) e levam o mesmo
    deslocamento anti-burn-in. **Corrigido**: o perfil do 2.42" declarava `OLED_TEXT_SIZE` (2), o
    que fazia o `fitForPanel` cortar todas as linhas a 10 caracteres; o campo passou a ser o
    tamanho real das linhas de estado (1);
  - **Cartão `! OFFLINE`** — quando não há Wi-Fi **nem** Ethernet (fora de modo AP) entra como
    **primeiro** cartão da rotação: sem rede o pack não faz o seu trabalho. É composto no core
    (estado de rede), não no pack. As vistas com layout próprio (HUD do Rambox, grelha fixa do
    Environment) **não imprimem a linha 3**: recebem este cartão (e o `! ALARM`) por
    `ScreenStatusContext::priorityLine` e mostram-no no lugar mais visível;
  - **`~` = dados velhos** — ambiente com leitura >5 min, TDK com resposta mais antiga que 3
    intervalos de poll e **Modbus** quando o ciclo de poll parou há mais de 3 intervalos
    (`ModbusDevice::lastPollMs`) levam o prefixo; um valor parado deixa de parecer vivo.
- `tdkLambdaUpdate()` (loop): ciclo `<cmd_v>` → `<cmd_i>` (só `split`) → `<cmd_state>` a cada intervalo configurado,
  e flush do CSV **no backend ativo** (SD ou LittleFS) na janela de `getSdcardFlushInterval()`
  (10/30/60 min) ou quando o buffer de 128 KB passa dos **96 KB**.
- **Com um programa activo** o poll normal não corre: `progTick()` faz `OUT 1` → `PV` → `PC` →
  leitura, um comando por vez (≥350 ms), à cadência `tick_ms`; o CSV recebe as leituras do programa.
  O timeout de `s_pending` continua a valer e duas leituras falhadas abortam o run.
- `TX> <cmd>` é ecoado para o monitor em `loop_impl.h` quando o envio tem sucesso.

### T48 impeccable (2026-11-30)

T48-8: the eight sections are `<h2 class='section-title'>` and the `tdk-sub`/`tdk-subtitle` headings are `<h3>` (outline h1->h2->h3; sizes pinned at 14 px). Verified 2026-12-01 in the shipped asset: the section titles are `<h2 class='section-title'>` and the detector reports 0 `skipped-heading` findings.

T48 residual (2026-12-01): the program-timeline ramp block was a 45° `repeating-linear-gradient` (decorative stripes, the last `repeating-stripes-gradient` finding). It is now a vertical three-stop gradient (`#16304d → #12233a → #0f172a`) with a 1 px top keyline, so the ramp still reads as a distinct block without the pattern.

## 10. i18n

Página: o texto de fallback é **inglês** (regra do repo) e todas as etiquetas/descrições usam
`data-i18n`/`data-i18n-title`/`data-i18n-placeholder` com chaves `tdkTip*`/`tdkDesc*`/`tdkTab*`
nos dois pacotes (`lang_en_ui.h` + `lang_pt_ui.h`, 3571 chaves, em sincronia — `validate_i18n.py`).
O catálogo e os literais SCPI ficam em inglês, como o manual.

Ecrã: os rótulos dos cartões (`Temp:`/`Hum:`/`P:`/`Sched:`/`dest:`/`tpl:`, `no mods`,
`! OFFLINE`) vêm de `languages/lang_screen.h` — um struct próprio PT/EN, **fora** das tabelas
posicionais de `lang_active.cpp` (onde um campo inserido no sítio errado desalinha tudo em
silêncio).

## 11. Review findings

| # | Finding | Pri | Suggestion |
|---|---|---|---|
| 0 | Página sem teste automático (o asset é um blob PROGMEM) | **Fixed** | `tests/native/test_tdk_lambda_page.cpp`: shell `.page/.wrap`, 7 secções, 5 tabs, tooltip em cada botão/input/select, ids do JS existem no markup, sem `alert()` nativo, sem `d.ok`; `tests/web/test_tdk_tabs.js` (jsdom): 5 botões criados, painel por omissão, último separador em `localStorage`, init idempotente, `tdkShowTab`/`tdkUse`, rótulos e tooltips traduzidos; `tests/web/test_tdk_preview.js` (jsdom): tabela das últimas 8 leituras (mais recente primeiro, 2/3 decimais, hora local, estado vazio, sem `tbody` não rebenta) |
| 1 | Sem screenshot em `PAGES/desktop/` (flag desligada em todos os packs) | **Fixed** | `PAGES/desktop/tdk_lambda.png` (1440 × 1238) — render do próprio asset pelo harness (`build_desktop_shots.py tdk_lambda` + `desktop_smoke_shot.js`, 7/7 verificações); a captura revelou e fechou 5 defeitos de layout (botões do core a 100%, gráfico escalado desde 0, `&middot;` literal, linha dos limites a partir em três, coluna Description colapsada) |
| 2 | Strings da página em **inglês** (regra do repo: HTML fallback EN); sem chaves `LangStrings` | Info | traduzir via i18n só se o pack exigir PT |
| 3 | `csvRows` em LittleFS conta linhas do último flush (não do ficheiro todo) | Info | ler o ficheiro ao abrir a página, se for preciso |
| 4 | Catálogo em inglês (nomes do manual) | Info | manter: são literais SCPI |
| 5 | Modo *listener* não distingue `DVC?` de outras linhas de 6 campos | Low | usar `STT?` como marcador quando o PLC o pedir |
| 6 | `fitForPanel()` usava `OLED_TEXT_SIZE` para todos os painéis → a vista 2.42" cortava a 10 caracteres | **Fixed** | cols do perfil (`activeDisplayProfile().textSize`); 2.42" = 1 → 21 caracteres |
| 7 | 15 construtores de cartões com `#if` de packs dentro do `screen.cpp` | **Fixed** | `screen_cards.h` (modelo) + `screen_cards_pack.h` (construtores); o core só roda |
| 9 | CSV mudou de esquema (v2: `samples`, `v_min…`, `wh`) | Info | o cabeçalho identifica a versão; leitores antigos que indexem colunas por posição devem usar o header |
| 8 | Cartões de proximidade/Modbus/CAN/USB/rádio sem marca de dados velhos | Low | **parcial**: ambiente, TDK e **Modbus** (`lastPollMs` > 3× intervalo → `~`); CAN/USB/rádio não têm timestamp no runtime — precisam de um `lastRxMs` antes de poderem marcar |
| 10 | **T48 — separador Program mal construído**: os 5 botões `−` (repeat + V/I/P/Energy) tinham o `>` do fecho de tag em falta (`title='…'&minus;</button>`), pelo que o `−` era comido como atributo e o botão ficava **vazio**; e as regras `!important` do `core.css` (pill `9999px`, `padding:8px 24px`, `min-height:40px`, `font-size:13px`) sobrepunham-se aos steppers de 26×28, empurrando cada botão para cima do campo de valor. Além disso a tabela do programa (9 colunas) herdava as larguras de 6 colunas de `.tdk-tbl` (13/10/17/28/16/16 = 100 %), pelo que **Threshold, For s e os botões de linha ficavam com 0 px** e o select *Until* saía da caixa | **Fixed** | fecho de tag corrigido nos 5 botões; bloco `.tdk-lambda button{…!important}` (pill/padding/min-height/radius/fonte) para o console voltar a mandar nos seus controlos; `table-layout:auto` + `width:max-content` na tabela do programa (scroll lateral em vez de sobreposição); botões de linha em grelha 2×2; selectores de passo movidos para a linha **Arrow step**; valores a 12 px em 44 px. Verificado a 1440 e 1024 px (`tests/web/build_desktop_shots.py tdk_lambda`) |
| 11 | **Endurance sem identificação nem histórico diário (pedido Nuno, 2026-12-08):** o bloco só tinha o alvo em horas; não havia forma de saber a que ensaio pertencia nem médias por dia. **Adicionado:** campo **Run name** (8–10 letras/dígitos, `-`/`_`; bloqueado durante o ensaio) ao lado do *Target h*; ficheiro `/{sys}/endurance.<nome>.<DD-MM-AAAA>.csv` (data de início no nome) com **uma linha por dia e só médias** (`date,hours,samples,v_avg,v_min,v_max,i_avg,i_min,i_max,p_avg,wh,cv_pct,cc_pct,off_pct,out_pct`); grava no fecho do dia + uma linha parcial no Stop/alvo (1–2 escritas/dia, acumulador fixo em BSS, sem heap); Start/Reset recusam nome repetido no mesmo dia; no alvo o ensaio fecha sozinho e o ficheiro fica guardado. | Feature | `tdk_endurance.{h,cpp}`, `tdk_lambda.cpp` (label persistida), `tdk_lambda_handler.cpp`, `page_tdk_lambda_asset.cpp`, `ConfigManager.h`; testes `test_tdk_endurance.cpp` + `test_tdk_endurance.js`. |
| 12 | **Endurance não distinguia fuga em CV de falha da fonte (pedido Nuno, 2026-12-12):** `i_avg` misturava CV/CC/off, não havia contagem de proteções nem cobertura (`poll_fail`/`boots`/lacunas) na linha diária. **Adicionado:** `i_cv_avg`, `v_set_avg`/`i_set_avg`, `poll_fail`, `boots`, `gaps`, `ot_ev`/`ovp_ev`/`so_ev`/`ac_ev` e `cost_eur` na linha diária; sonda `STAT?`/`FLT?` 1×/h com `# FAULT … new=` só em bits novos; `poll_fail` lido do `# DAILY_TOTAL` do ficheiro do dia seguinte (com conferência da data). **Limite:** sem SD o CSV bruto é limpo (fica o resumo diário, protegido). | Feature | `tdk_weekly.h`, `tdk_endurance.{h,cpp}`, `tdk_lambda_scpi.h`, `tdk_lambda.cpp`; testes `test_weekly_rollup.cpp`, `test_tdk_lambda_parser.cpp`, `test_tdk_endurance.cpp`. |

## 12. Source map

| Concern | File |
|---|---|
| Módulo (estado, poll, CSV) | `chatgpt/src/tdk_lambda.h`, `chatgpt/src/tdk_lambda.cpp` |
| Parsers (host-tested) | `chatgpt/src/tdk_lambda_scpi.h`, `tests/native/test_tdk_lambda_parser.cpp` |
| Programa: modelo + matemática (puro, host-tested) | `chatgpt/src/tdk_program.h`, `tests/native/test_tdk_program.cpp` |
| Programa: execução (rampas, abortos, energia) | `tdk_lambda.cpp` (`progTick`, `progFinish`, `tdkLambdaProgram*`) |
| Programa: bancada com o simulador | `tests/packs/rs232/tdk_program_bench.sh` |
| Catálogo de comandos | `tdk_lambda.cpp` (`kCatalog`) + `docs/Fonte/COMANDOS.md` §2 |
| Página (HTML+JS) | `chatgpt/src/webpages/assets/page_tdk_lambda_asset.{h,cpp}` |
| Renderer | `chatgpt/src/webpages/renderers/tdk_lambda_page_renderer.{h,cpp}` |
| Ecrã: modelo dos cartões | `chatgpt/src/screen/screen_cards.h` (+ `tests/native/test_screen_cards.cpp`) |
| Ecrã: construtores por módulo | `chatgpt/src/screen/screen_cards_pack.h` |
| Rotas WiFi + APIs | `chatgpt/src/webpages/routes/web_routes_tdk_lambda.{h,cpp}` |
| Handlers (WiFi+Ethernet) | `chatgpt/src/webpages/handlers_unified/tdk_lambda_handler.{h,cpp}` |
| Ethernet page | `ethernet_bootstrap_routes.h` (`/tdk-lambda`) + `web_shared_pages.{h,cpp}` |
| Hooks | `loop_impl.h` (RX copy + TX echo), `setup_impl.h` (`tdkLambdaBegin`) |
| Config | `ConfigManager.h` (`get/setTdkLambda*`, incl. `csv_every`), `ConfigManager.cpp` (defaults) |
| Análise do CSV | `tests/packs/rs232/tdk_csv_report.py` (relatório + SVG, `--selftest`) |
| Agregação diária (fold + marcadores) | `chatgpt/src/tdk_weekly.h` (+ `tests/native/test_weekly_rollup.cpp`) |

- **RAM**: os anéis (log do console 32 entradas + amostras 4 h) vivem em **PSRAM** (alocados no
  `tdkLambdaBegin()`, fallback interno) — o `.bss` do módulo é < 1 KB. O CSV do dia reserva os
  128 KB em PSRAM no primeiro write.
