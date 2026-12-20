# Node32-IR — `/ir` (IR Climate) + `/ir-config` (IR learning)

- **`/ir` — IR Climate (só A/C):** sala, perfis base/temperatura, programação semanal,
  calendário interativo (férias, exceções, feriados nacionais pelo país do Wi-Fi,
  municipais, temporários), override manual e seleção de perfil guardado. Config
  próprio do módulo A/C.
- **`/ir-config` — página própria da Home (`homeIrConfig`), configuração genérica de remotos IR:** comandos IR aprendidos
  (nome do perfil, aprender/parar, enviar, apagar) e perfis remotos guardados
  (`/api/ir/remotes`). Todas as páginas IR (A/C, TV, etc.) consomem esta configuração
  e os perfis/modelos guardados.

Página dedicada do pack **Node32-IR** (ESP32-S3 N16R8, `PACK_IR = 14`): comando de
A/C por infravermelho (Haier e Beko, codificação MIT própria), perfis,
aprendizagem raw, programação e controlo de temperatura.

- Página: `chatgpt/src/webpages/assets/page_ir_asset.h` → `/ir` (abas Sala,
  Programação, Perfis, A/C & IR, Calendário).
- Renderer/rota: `webpages/routes/web_routes_ir.cpp`,
  `webpages/renderers/ir_page_renderer.cpp`.
- API (`webpages/handlers_unified/ir_handler.cpp`, respostas JSON < 4 KB):
  - `GET /api/ir/status`, `GET/POST /api/ir/config` (validação atómica antes de gravar)
  - `POST /api/ir/ac/send`
  - `POST /api/ir/learn/start|stop|save` (catálogo raw máx. 16 comandos)
  - `GET /api/ir/schedule/next` (próximas transições, 14 dias; `{ok,enabled,now,current,next[]}`)
- Persistência: `/config/ir.json` (escrita atómica tmp+rename via
  `IrConfigStore`, `ir_config.cpp`): perfis Haier/Beko, comandos aprendidos e
  calendário (`schedule`). Configs antigas sem `schedule` carregam defaults.
- Módulos puros (host-testáveis): `ir_tx.h`/`ir_rx.h` (NEC, NEC-ext, Samsung, Sony SIRC, RC5, RC6 mode 0 + raw), `ir_ac_profiles.*`,
  `ir_learning.*`, `ir_schedule.*` (semanal, exceções, férias, temporária, feriados PT
  fixos+móveis, DST Europe/Lisbon), `ir_control.*` (histerese, min_on/min_off,
  override manual), `ir_runner.*` (transições do calendário -> decisão de envio),
  `ir_log.*` (CSV + agregação EMAILDAY).

## Integração (F7)

- **CSV diário**: `/{sys}/{sys}_IR_DD-MM-YYYY.csv` no sink partilhado
  (`modbusCsvAppendRowsForDay`, fonte `IR`), com cabeçalho
  `timestamp,temp_c,humidity_pct,pressure_hpa,profile,ac,mode,target_c,action,ok`.
  Uma linha por ação manual/erro (`irLogPublish` no handler de envio) e amostra
  periódica de sensor (`irRuntimeTick` no loop, `IR_LOG_INTERVAL_S` default 300 s).
- **RX buffer / alertas**: cada linha publicada é injectada via
  `injectDataToRXBuffer(..., "IR")` com prefixo `[IR]` (`temp`, `humidity`,
  `pressure`, `profile`, `ac`, `mode`, `target`, `action`, `ok`), ficando visível
  na Receção de Dados e disponível para as regras de destinatários/alertas.
- **EMAILDAY**: `ir_report.h` lê o CSV do dia (SD ou LittleFS) e acrescenta a
  secção `Registos: (IR DD-MM-YYYY)` com min/max/média de T/H/P, horas de A/C
  estimadas e perfil mais usado; ligado em `command_executor.cpp`
  (`_emailDayAppendSources`) sob `#if ENABLE_IR_CLIMATE==1`.
- **Testes**: nativos `test_ir`, `test_ir_ac`, `test_ir_schedule`,
  `test_ir_control`, `test_ir_log`, `test_ir_routes_contract`; web
  `tests/web/test_ir.js`; i18n `tests/web/audit_i18n.py` (`ir`).

- **Execução da programação**: `irRuntimeTick` (loop) consulta `IrRunner::step`
  a cada `IR_SCHEDULE_POLL_S` (default 30 s). Ações cool/heat/auto passam pelo
  controlador `IrControl::decide` (histerese 0,5 °C, `min_on`/`min_off` 180 s,
  falha de sensor → OFF); ações dry/fan/off enviam diretamente. Cada envio é
  registado como linha `schedule` (ou `off`/`error`) no CSV/RX e atualiza o
  estado em RAM. `POST /api/ir/config` aceita/valida `schedule` (incluindo
  `municipalHolidays`) e recarrega a config no runtime.
- `GET /api/ir/config` devolve (documento PSRAM 8192, sem truncatura; 500 `config too large` se exceder) também o objeto `schedule` (semanal, exceções,
  férias, temporária, feriados municipais; schema numérico igual a
  `/config/ir.json`).

## Notas

- Sem fonte exterior por desenho: tendências/controlo usam apenas o sensor ambiente da build (AHT20/BMP280); não há comparação interior/exterior.
- Validação de hardware (RMT TX GPIO4 38 kHz, RX/learn GPIO5, AHT20/BMP280,
  NTP/DS3231 para o calendário) depende de build/flash do firmware.
- Perfis base de temperatura (5), sobreposição manual (30/60/120 min) e
  arranque adaptativo (`adaptiveMaxMin` 0–60 min) estão implementados na API,
  runtime e UI; o controlo base usa o perfil ativo quando o calendário está
  inativo, e o bloco ativo do calendário tem prioridade enquanto decorre.


## SmartIR (Home Assistant) — `/ir-config`

- Catálogo online: `GET /api/ir/smartir/catalog?type=climate|fan|light&offset=&limit=` lê a lista de códigos do GitHub (`smartHomeHub/SmartIR`); o `/ir-config` tem tabs (Learning / SmartIR / Saved profiles), selector de código, importação, botão **Test IR** por perfil importado e Save no fundo.
- Importação por URL de um JSON `climate` do SmartIR (`POST /api/ir/smartir/import {url,name?}`), sem cópia manual;
  o ficheiro original fica em `/config/ir_smartir/<nome>.json` e o índice em `/config/ir_smartir/index.json`
  (máx. 8 perfis), separado de `/config/ir.json`.
- API: `GET /api/ir/smartir`, `POST /api/ir/smartir/import`, `POST /api/ir/smartir/delete`,
  `POST /api/ir/smartir/send {name,mode,fan,temp}`.
- O `/ir` (IR Climate) lista os perfis SmartIR em **SmartIR model/profile** e envia o comando
  correspondente (Base64 Broadlink → timings µs → `IrTx::sendRaw`), com aliases `fan`→`fan_only`,
  `med`→`mid`.
- ESPHome não é importável (protocolos em C++); o parser SmartIR está em `ir_smartir.*` com testes nativos.
- O pack Node32-IR **não tem ecrã OLED** (`ENABLE_LCD_SCREEN=0`); o PINOUT não lista ecrã.

### Actualizações UI `/ir` + `/ir-config`
- **Home:** botão próprio `⚙️ IR Configuration` (`homeIrConfig`, compilado com `ENABLE_PAGE_IR==1`); `/ir` e `/ir-config` deixam de ter links cruzados entre si.
- **Perfis (`/ir`):** um só selector `irBrandConfig` — escolhe configuração incorporada (Haier/Beko) ou perfil guardado (`saved:<i>` de `/api/ir/remotes`); os flags `haier_enabled`/`bekko_enabled` são derivados da escolha. Título da Sala sem emoji.
- **Calendário:** corrigido o `</div>` em falta do painel Perfis (o painel Calendário estava aninhado e ficava invisível); `tab-calendar` volta a renderizar a grelha e eventos.
- **Learning genérico:** `irLearnBtn` é texto livre (32 chars, ASCII imprimível sem aspas/barra) — “O que o botão faz” (ex.: `Volume up`), válido para qualquer página IR; `IrLearning::add` valida com `validButton`.
- **Save por tab (comum):** Learning tem o seu `💾 Save` (`irLearnSave` → `/api/ir/learn/save`) e Saved profiles tem `💾 Save` (`irRemSave` → `/api/ir/remotes`); SmartIR não tem Save porque o **Import** grava logo o perfil descarregado (código + nome).
- **SmartIR catálogo:** o browser lê a listagem directamente de `api.github.com/repos/smartHomeHub/SmartIR/contents/codes/<tipo>?ref=master` (CORS); se falhar, o endpoint firmware `/api/ir/smartir/catalog` é fallback em streaming com `DeserializationOption::Filter` (só `name`, doc PSRAM 32768, HTTP/1.0 identity) em vez do doc 8192 que falhava. A página mostra erro de catálogo/“escolha um código” em vez de “Save error”.
- **Calendário visível:** dias com fundo `#111c33` e texto branco (`#f8fafc`), botões sem aspeto nativo; ícones dos inputs `date`/`time`/`datetime-local` invertidos para branco (`::-webkit-calendar-picker-indicator`).
- **SmartIR nomes antes de importar:** o browser lê `docs/<TIPO>.md` do GitHub (CORS, tabelas por marca) e preenche o select com `código — marca · modelos`; campo **Search device** filtra por marca/modelo; preview mostra código, fabricante e modelos. Tipos: `climate`, `fan`, `light`, `media_player` (TV/multimédia); fallback firmware numérico. Import aceita até 2 MB (`kIrSmartIrMaxJson`, ex. 1090.json ~1,1 MB) e comando plano `power` cai para `on` em perfis `media_player`;
- **IrConfig fora da stack AsyncTCP:** `IrConfigStore::IrConfig` tem ~18 KB e a stack AsyncTCP é 14 KB; os handlers `/api/ir/*` usam `IrCfgHolder` (PSRAM `ps_malloc`/heap) e `fromJson()` faz parse directamente em `out` em vez de cópia local. Sem isto `/api/ir/status`/`/api/ir/config` estouravam a stack (leituras `--` e reboot PANIC no `/ir`).
