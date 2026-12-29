# Email — `/email`

> Reference for the **E-mail (SMTP) configuration page**: direct-SMTP settings, test-send
> button and the persistence/security model. Written for both humans and AI agents.

> Screenshot: `desktop/email.png` (1440 × 1530, live Waveshare 8DI8DO board — Information,
> Direct SMTP Configuration and Email Test; captured with the harness **`--anon`**, so the
> SMTP username/password and the destination/subject are placeholders (`operator`,
> `operator@example.com`, `(saved)`) and no credential appears in clear). Index and proof in
> `desktop/README.md`).

---

## 1. Objective

Configure the **direct SMTP client** used by all notification/report e-mails (recipients,
daily reports, alerts), plus a one-click **test send** that runs in a background task.
Google-Apps-Script transport has its own page; this one covers only Direct SMTP (as its
info banner states).

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /email` |
| Feature flag | `ENABLE_SMTP==1 \|\| ENABLE_GOOGLE_EMAIL==1` |
| WiFi server | `web_routes_config.cpp:75` → `streamEmailPageToPrint()` (`email_page_renderer.cpp:6`) |
| Ethernet (W5500) | `ethernet_bootstrap_routes.h:307` → `streamSharedEmailPage` (`web_shared_pages.cpp:128`) |
| Auth / caching | `ensureBasicAuth` + `allowHtmlClient`; `ETag` = `FIRMWARE_BUILD`, `Cache-Control: private, max-age=15, must-revalidate` |
| Renderer shell | `streamPageShellStart` + fragment + `/config-manager.js` + auto.js footer |

---

## 3. Layout

```
main.page > div.wrap
├ nav.actions.nav-inicio: 🏠 Home link (/)
├ H1 "✉️ E-mail"                       [emailPageTitle]
├ ℹ️ Information card (blue border)
│  └ "This page configures only Direct SMTP and allows sending a test." [emailSmtpInfo]
└ form#send-config-form  action=/api/config  hidden input _html=1
   ├ 📡 Card "Configuração SMTP Direto" [emailSmtpTitle] (green border)
   │  ├ Servidor SMTP [emailSmtpServerLbl] + hint → input#smtp_server placeholder smtp.gmail.com
   │  ├ Porta [emailSmtpPortLbl]      + hint → input#smtp_port type=number placeholder 465
   │  ├ Utilizador [emailSmtpUserLbl] + hint → input#smtp_user
   │  ├ Email Destino [emailSmtpDestLbl] title="Sender email address" → input#email_destination
   │  ├ Senha/Password [emailSmtpPassLbl] + hint → input#smtp_pass type=password
   │  ├ ☑ TLS Inseguro permitido [emailTlsInsecureLbl] → input#smtp_tls_insecure checkbox **checked by default**
   │  └ 💾 Save (submit, form attr)
   └ 🚀 Card "Testar Envio" [emailTestTitle] (purple border)
      └ button #btn-test-email onclick=testEmail() "Enviar Email de Teste" [emailTestBtn]
```

---

## 4. Inputs

| Input | ID / name | Type | Notes |
|---|---|---|---|
| Server | `smtp_server` | text | pre-filled from `d.smtp.server`; factory default `smtp.gmail.com` |
| Port | `smtp_port` | number | factory default `465`; no min/max client-side (see findings) |
| Username | `smtp_user` | text | from `d.smtp.username`; **empty by default** (account is site-specific) |
| Destination | `email_destination` | text | from `d.email.destination` |
| Password | `smtp_pass` | password | never pre-filled; server masks as `********`, POST of the mask is skipped server-side |
| TLS insecure | `smtp_tls_insecure` | checkbox | checked = allow self-signed certs; JS explicitly sends `'1'/'0'` because unchecked checkboxes don't serialize |

---

## 5. Buttons

| Button | ID / handler | Behaviour |
|---|---|---|
| 🏠 Home | link `/` | first child of `.wrap` |
| 💾 Save | submit of `#send-config-form` | JS handler below |
| Enviar Email de Teste | `#btn-test-email` → `testEmail()` | `POST /api/email-test`, alerts `⚡ Teste iniciado...` style message |

---

## 6. Client-side logic

Inline `<script>` (auto.js supplies `customAlert`, `showLoading`, etc.; `_t()` from shell):

- `et(k, fb)` — i18n helper with fallback.
- `loadEmailConfig()` — `GET /api/config?section=email`; fills fields; TLS checkbox =
  `smtp.tls_insecure !== false` (**defaults to true** when key absent).
- `testEmail()` — `POST /api/email-test` (no body); success → `customAlert(d.message)`;
  failure → `d.message` or generic error.
- No recipients list is loaded here (the legacy editor and its `#recipients-table`
  were removed from `/config-manager.js` — EMAIL-8): `auto.js` `loadRecipientsConfig()` returns before
  any request when the page has no `#recipients-table`, so builds without the
  Recipients page never call the absent `/api/recipients` (crawl 2026-11-11: it 404'd
  and retried every 2 s).
- Form submit: `FormData` → sets `section=email`, forces explicit
  `smtp_tls_insecure = '1'/'0'`, converts to `URLSearchParams`, `POST /api/config`;
  on `d.success` → saved alert + `showSavedCard()`, else error alert.

---

## 7. Server API

| Endpoint | Method | Handler | Purpose / shape |
|---|---|---|---|
| `/api/config?section=email` | GET | `config_handler.cpp:143` | `{smtp:{server,port,username,password:"********",tls_insecure}, email:{destination,…}}` |
| `/api/config` | POST | `config_handler.cpp:206` | accepts `smtp_*` + `email_destination`; skips masked password; saves stem `smtp_email` |
| `/api/email-test` | POST | `email_handler.cpp:20` (`handleEmailTestPost`) | state machine: 409 while `receiving_data`; **429 throttle 10 s** with remaining seconds; 400 `config_incomplete` (+ reason via `emailTransportUnavailableReason()`); else starts async test → 200; compile-disabled build → 503 |
| `/api/email-reset` | POST | `email_handler.cpp` (`handleEmailResetPost`, SMTP builds only) | manual release of a stuck EMAILDAY send → 200 (reports whether anything was stuck) |

All `/api/email-test` JSON `message` strings come from `LangStrings` (`apiEmailTest*`) and follow `system_language` (EMAIL-2 fixed).

### Test flow (server side)

`handleEmailTestPost` → `startEmailTestAsync(...)` (`runtime_email.cpp:798`) spawns a
background task that builds subject/body from `L(emailTestSubject)`/`L(emailTestBody)`
(info table) and sends via the configured transport; result appears only in serial log /
status page — the web UI never learns the outcome.

---

## 8. Persistence

| Data | Where |
|---|---|
| Full `smtp_email` section JSON (incl. destination, tls_insecure) | LittleFS `/config/smtp_email.json` (stem `SMTP_EMAIL`) |
| SMTP password real value | **NVS** namespace `esp32_config`, key `cfg_smtp_pwd` (`NVS_KEY_SMTP_PWD`, `ConfigManager.h:134`) — disk copy stores the literal mask `"********"` |
| Load path | NVS password merged over file section at boot (`ConfigManager.cpp:1444,1463`) |

---

## 9. Runtime engine

- **Body rendering (`smtpBodyHasAsciiTable` → `smtpWrapHtmlPre`)** — a body that contains a table is sent as `text/html` inside a `<pre style="font-family:Consolas,'Courier New',monospace;white-space:pre">` block; everything else stays `text/plain`. Tables are recognised two ways: boxed (`| … |`, `+---`) and **space-padded** — two consecutive lines with runs of 2+ spaces at the same byte offsets (within the first 48 lines, lines ≥ 12 chars). That second rule is what keeps the EMAILDAY reports (Modbus, TDK, Amada, IPG) aligned: their columns are padded with spaces and a proportional-font client would otherwise drift every column. Bodies over 40 000 chars skip the HTML path (size guard).
- Transport selection: Direct SMTP when `ENABLE_SMTP=1`; availability check
  `isEmailConfiguredAndWifiConnected()` gates queued mail.
- `smtp_tls_insecure=true` permits skipping certificate verification (needed for some
  self-hosted servers; default ON).
- Outgoing mail is produced by recipients/reports/alerts modules and drained by the
  background sender; this page only seeds credentials + destination defaults.
- **EMAILDAY stuck-send fallback**: `emailDayStartMs` marks send start;
  `emailDayWatchdogTick()` (main loop) and auto-recovery in `startEmailDayAsync()`
  release sends wedged past 10 min via `emailDayForceCleanup()` (clears flag/handle +
  idempotent freeze/priority/snapshot cleanup, never kills a live task);
  `POST /api/email-reset` does the same on demand.
- **Failure diagnosis (`err=`)**: every SMTP transport failure records a short
  single-line reason (`smtpErrorSet()` in `smtp_core_impl.h`: stage + server reply,
  e.g. `auth 535 5.7.8`, `connect`, `rcpt 550 5.1.1`, `stream sd-mutex`) via
  `smtpLastErrorText()`; the `EMAIL_PIPELINE_FAIL` call sites persist it as `err=`
  (`email_event_fields.h`, byte-identical legacy format when empty). GAS failures
  pass no `err` (no transport reply exists). Diagnosing a dead card after a reboot
  no longer depends on the volatile serial monitor.
- **`files=` is the real count** (2026-12-01): the day-email senders record how many
  files the folder resolved (`emailDayLastAttachmentCount()`, written by
  `enviarEmailComAnexosSD` and `googleEmailSendEmailDay`) and the `emailday-queue`
  event persists it. It used to be a hardcoded `1`, which made "empty folder" and
  "transport failed" look identical after a reboot.
- **The day sender is not SD-only** (2026-12-01): `enviarEmailComAnexosSD` compiles
  with `ENABLE_SMTP=1`; only its SD listing branch is `#if ENABLE_SDCARD==1`. A build
  without SD used to link a stub that returned `false`, so every EMAILDAY/LOGDAY on a
  LittleFS-only pack failed in under a second without opening SMTP.
- **WiFi is never re-enabled by the sender** (2026-12-09): with
  `wifi.runtime_disabled=1` the boot has no transport until the Ethernet gets its IP.
  `EMAIL_CHECK_TRANSPORT` used to "recover" WiFi with `WiFi.mode()` + `WiFi.begin()`;
  on the P4 that reaches the hosted (C6) RPC with no slave and asserts (CRASH_PANIC
  code=4, 2 s into the boot). The legacy reconnect machine (`manageWiFiConnection`)
  was removed; recovery now only queues `hybridRequestStaConnect()` through the single
  hybrid manager and returns immediately when WiFi is disabled, so the email waits
  for the Ethernet IP instead.
- **Recipient normalization**: `emailNormalizeRecipientList()`
  (`chatgpt/src/email_recipients.h`, unit-tested) trims, drops empties/junk, strips
  `<>` and dedupes case-insensitively (first spelling wins, rejoin with `,`). Applied
  once at the transport entry (`smtpSendEmail*`, so RCPT TO + `To:` match) and at the
  `emailday-batch` envelope build — the extras list may repeat the primary
  destination, which previously produced `to=a@x.com, a@x.com,b@y.com` in the
  persisted event plus a duplicate RCPT TO.

---

## 10. i18n keys

**Firmware-side i18n (also added):** the API messages above are no longer hardcoded Portuguese in the handler — they now come from the firmware pack (`LangStrings`, `L(activeLang->…)`) and follow `system_language`. Page `<title>` and tab labels follow the same rule.

`emailPageTitle`, `emailSmtpInfo`, `emailSmtpTitle`, `emailSmtpDesc`,
`emailSmtpServerLbl`, `emailTipServer`, `emailSmtpPortLbl`, `emailTipPort`,
`emailSmtpUserLbl`, `emailTipUser`, `emailDestinationLbl`, `emailTipDestination`,
`emailSmtpPassLbl`, `emailTipPass`, `emailTlsInsecureLbl`, `emailTipTls`,
`btnSave`, `btnHome`, `emailTestBtn`, `emailTipTest`, `emailTestStarted`,
`emailTestError`, `alertSaved`, `alertSaveError`.
All `data-i18n` keys verified present in both `lang_en_ui.h` and `lang_pt_ui.h`.

---

## 11. Review findings & improvement ideas

| # | Finding | Pri | Suggestion |
|---|---|---|---|
| 1 | Entire HTML fallback body was **Portuguese** (`Servidor SMTP`, `Porta`, `Senha`, `Email Destino`, `TLS Inseguro`, `Teste de Email`, `Password do email`, …) — violated the EN-fallback rule for raw PROGMEM text. **Fixed:** all fallbacks are English now (`SMTP Server`, `Port`, `Password`, `Destination e-mail`, `Insecure TLS`, `E-mail test`, …); the runtime `_t()`/`data-i18n` layer still localizes them. Fixture `tests/web/pages/email.html` in sync. | Medium | **fixed** |
| 2 | `/api/email-test` hardcoded PT server-side (`⏱️ Aguarde N segundos…`, 503 `Transporte desativado…`). **Fixed:** both go through `LangStrings` (`apiEmailTestWait` with a `{n}` placeholder, `apiEmailTestTransportOff`), like the other messages in that handler. | Medium | **fixed** |
| 3 | Inline JS fallbacks PT too (`Teste iniciado com sucesso!`). **Fixed:** English fallbacks throughout the page (`Test started successfully!`, `✅ Configuration saved!`, `❌ Error: `). | Low | **fixed** |
| 4 | `smtp_tls_insecure` defaults to **checked** (insecure allowed) when unset. | Info | Document; consider default-off with explicit opt-in hint. |
| 5 | Port field: no min/max client-side; server accepts any int (`v.toInt()`) — `0`/`99999` stored silently and mail just fails later. | Low | Clamp 1–65535 both sides. |
| 6 | **Space-padded report tables went out as `text/plain`.** The `<pre>` HTML path only detected `|`/`+---` tables, so the EMAILDAY bodies (Modbus/TDK/Amada/IPG) — aligned with spaces — were laid out in a proportional font and every column drifted. **Fixed 2026-12-11:** the detector also matches aligned space gutters on consecutive lines (≥ 12-char lines, first 48). Same change fixed the Amada, IPG and TDK hour-table headers (one column off) and the Modbus 2-hour header. | High | **fixed** |
| 6 | `email_destination` tooltip says *"Sender email address"* but the field is the default **recipient**/destination — label/key naming mismatch (`emailTipSender`). | Low | Fix wording. |
| 7 | Test result is fire-and-forget: UI reports "started", outcome only visible in logs/status. | Info | Optional: expose last test result in `/api/config?section=email`. |

---

## 12. Source map

| Concern | File |
|---|---|
| HTML/JS asset (PROGMEM fragment) | `chatgpt/src/webpages/assets/page_email_asset.cpp` |
| Renderer | `chatgpt/src/webpages/renderers/email_page_renderer.cpp` |
| WiFi page route | `chatgpt/src/webpages/routes/web_routes_config.cpp:75` |
| Ethernet mirror | `chatgpt/src/ethernet_bootstrap_routes.h:307`, `web_shared_pages.cpp:128` |
| `/api/email-test` handler | `chatgpt/src/webpages/handlers_unified/email_handler.cpp:20` |
| Async test task | `chatgpt/src/runtime_email.cpp:798` (`startEmailTestAsync`) |
| Config GET/POST (section=email) | `config_handler.cpp:143,206` |
| Persistence | `ConfigManager.cpp` stem `SMTP_EMAIL`; NVS `cfg_smtp_pwd` (`ConfigManager.h:134`) |

## Universal `EMAILDAY` (2026-11-28)

`SENSORDAY` and `SHIFTDAY` were removed; **EMAILDAY is the only day-report command**
(`LOGDAY` stays separate on purpose — it sends the device log, not data). One command now
gathers the whole day:

- **Data folder** `/<sys>/`: every file directly under it whose name contains the date
  (e.g. `TDK_28-11-2026.csv`, `PROXIMITY_28-11-2026.csv`) **and** one level of date-matching
  subfolders (`RS232_…`, `DATA_…`, …). SD first, then PSRAM, then the LittleFS mirror — the
  same path and the same rule on every tier.
- **One handler, one resolver** (2026-12-01): `EMAILDAY`/`LOGDAY` are handled only by the
  command registry (`command_executor.cpp`), which honours `EMAILDAY DD-MM-YYYY`; the
  duplicate branch in `process_line_impl.h` (which ignored the date and asked the volatile
  PSRAM folder) is gone. The LittleFS tree is the SD tree under `/data`
  (`storage_paths.h`), so one resolver (`email_day_sources.h`) maps a day request to
  `/data/<sys>` (every source of that day, incl. TDK/IPG/OEE), `/data/logs/log_<date>` and
  `/data/sensor_history/<date>`. A no-SD pack with data only under `/<sys>/` used to resolve
  zero files and send nothing.
- **One subject standard** (2026-12-01): every automatic day email is
  `<sys> - <Tag> - DD-MM-YYYY` — the same shape as the OEE shift report
  (`<sys> - ShiftEnd - DD-MM-YYYY`). EMAILDAY used to send `- <sys> - EmailDay` (no date,
  stray leading dash) and LOGDAY `- <sys> - LogDay <date>`.
- **The mirror is always merged** (2026-12-01): the day email lists the hot tier *and* every
  LittleFS root (`flashFbCollectEmailFiles(..., includeBulk=true)`), de-duplicated by name.
  Before, one volatile file was enough to skip the mirror, so a board whose structured day
  CSV lived on LittleFS emailed only the raw capture.
- **Sensor history** (`/sensor_history/YYYY-MM-DD/`): when the pack compiles the sensor stack,
  the command queues that folder and the watchdog sends it right after the first message, with
  the same subject, body and recipients (the old SENSORDAY content). On PSRAM-only units the
  combined day folder already holds the data, so nothing extra is queued.
- **Recipients**: the EMAILDAY extras (`emailday_extra_emails`). A legacy
  `sensorday_extra_emails` value is merged into it once at boot and the old key is dropped; the
  automatic shift-end sensor report also uses this list now.
- **No fallback command**: a stored `SENSORDAY`/`SHIFTDAY` slot is not retried by the day-report
  journal (only EMAILDAY/LOGDAY are recognised).
- **Automatic shift-end report** (OEE/proximity packs): keeps its own per-shift trigger and its
  own recipient list (the `shiftday-emails` field on the `/proximity` Shifts tab, because that
  pack has no `/recipients` page); the send goes to that list **plus** the EMAILDAY extras.

## EMAILDAY + USB pen (2026-12-23)
- **Daily only:** EMAILDAY never attaches raw `SNIFFER_*.csv` files (SMTP and Google filters reject `_sniffer_`/`sniffer_`). Only daily CSVs (e.g. `MODBUS_DD-MM-YYYY.csv`) ride the email.
- **USB-first CSV sink:** when a USB pen is mounted, the daily CSV lives on USB while report builders/EMAILDAY list SD. `_emailDayAppendSources()` flushes the sniffer buffer and stages the day's non-raw USB CSVs to SD before building the report/listing attachments, so EMAILDAY works with the pen plugged in.

## Outbound egress with static Ethernet + WiFi (2026-12-27)
- `emailTransportGetTlsTransportKind()` prefers **WiFi** when connected (`networkPreferEgress`), Ethernet only as fallback (same behavior as `email_transport.h`); before creating/configuring the client, `emailTransportSelectEgressRoute()` sets lwIP's default netif to `WIFI_STA_DEF` (or `ETH_DEF` fallback) so a static Ethernet netif cannot steal DNS/TCP outbound traffic and cause `SMTP: connect failed`.
- Connect failure log now includes `server:port via <transport>` to distinguish future DNS/route/TLS issues.

## Email de teste ao arranque (30 min) — 2026-12-28

- Secção "E-mail test" ganhou a caixa `email_boot_test_30` (guardada na config em `email.boot_test_30`, default `false`).
- Marcada: o firmware envia **um e-mail de teste 30 min após cada boot/power-up** (`emailBootTestTick` no loop), com o IP da placa no corpo — útil sem ecrã. Se marcares com a placa já ligada há mais de 30 min, sai no tick seguinte. Sem configuração de e-mail válida (ou sem Wi-Fi) desiste — não fica a tentar.
