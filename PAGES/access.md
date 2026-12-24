# Access — `/access`

> One-stop reference for the **Access / user sessions page**: purpose, layout, tabs,
> every button/input, client logic, API endpoints, persistence and the firmware-side
> session/authorisation engine. Written for both humans and AI agents.

> Screenshot: `desktop/access.png` (1440 × 981, live Waveshare 8DI8DO board — Users tab with
> the Administrator/Viewer panels; captured with the harness `--anon` (session IPs masked)
> and `--reload` — on a cold browser the tab labels stay as raw i18n keys, `BACKLOG.md`
> ACC-8. Index and proof in `desktop/README.md`).

---

## 1. Objective

Manage web **access control**: how many browsers can connect simultaneously, session
lifetimes (inactivity + absolute timeouts), admin (password-protected) login, a read-only
**viewer** account, local-processing-page exemption and home-page monitor visibility. All
settings take effect **without reboot** (read at request time).

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /access` |
| Feature flag | `ENABLE_PAGE_ACCESS` (`config_defaults.h:304`, default `1`) — gates the page route on **both transports** (WiFi not registered, Ethernet 404), the home button and the self-test manifest, exactly like `/sdcard` with `ENABLE_PAGE_SDCARD`; the APIs below stay registered in every build (ACC-4) |
| WiFi server | `web_routes_access.cpp:47` — streams via `streamAccessPageToPrint()` |
| Ethernet (W5500) | `ethernet_bootstrap_routes.h:214` → `streamSharedAccessPage` (`web_shared_pages.cpp:156`) |
| API (GET) | `GET /api/access-config` (`registerApiRoute`; Ethernet mirror `ethernet_bootstrap_handlers.h:515`) |
| API (POST) | `POST /api/access-config` — manual route with `HeavyApiRequestGuard` (3 s) on WiFi (`web_routes_access.cpp:26`); Ethernet `ethernet_bootstrap_routes.h:733` |
| Extra APIs | `GET /api/session-history`, `POST /api/access-kick-all` (registered; **no UI** on this page — see ACC-1) |
| Auth | Basic auth (`ensureBasicAuth`) + HTML clients only (`allowHtmlClient`) — the page itself is subject to the session limits it configures |
| Caching | `ETag` = `FIRMWARE_BUILD`, `Cache-Control: private, max-age=15, must-revalidate` |

Renderer order: shell → `ACCESS_TABS_CSS` → `PAGE_ACCESS` (HTML + inline JS) →
`/config-manager.js` → `/auto.js`.

---

## 3. Layout

```
main.page.access > div.wrap
 ├ [🏠 Home]                          ← always first child of .wrap (project rule)
 ├ H1 "🔒 Access"
 ├ #accTabBar                          ← pill tab bar (built client-side)
 └ form#access-form
    ├ TAB "Web Sessions" (panel data-tab='tabAccessSessions')
    │   ├ input  #web_max_sessions        (number 1–5)
    │   ├ input  #web_idle_timeout_min   (number, 1–120 min)
    │   ├ input  #web_abs_timeout_min    (number, 5–240 min)
    │   └ #acc_sessions_box  (ACC-1)
    │       ├ #acc_sessions_list   ← /api/session-history rows (newest first, IP · type · when, capped 20)
    │       ├ #acc_sessions_refresh  (type=button)
    │       ├ #acc_kick_all          (type=button, red — terminate every session)
    │       └ #acc_sessions_msg      (result line, role=status aria-live=polite)
    ├ TAB "Local Processing Pages" (data-tab='tabAccessCharts')
    │   └ checkbox #charts_exempt  + hidden charts_exempt_present=1
    ├ TAB "Monitoring" (data-tab='tabAccessMonitor')
    │   └ checkbox #serial_monitor_enabled + hidden serial_monitor_enabled_present=1
    ├ TAB "Users" (data-tab='tabAccessUsers', data-tab-default='1')   ← default tab
    │   ├ Administrator section
    │   │   ├ checkbox #auth_enabled  + hidden auth_enabled_present=1
    │   │   ├ input #web_username
    │   │   ├ input #web_password_new
    │   │   ├ input #web_password_confirm
    │   │   └ #pwd-match-msg  (error line, hidden by default)
    │   └ Viewer section
    │       ├ checkbox #viewer_enabled  + hidden viewer_enabled_present=1
    │       ├ #viewer_fields  (hidden until #viewer_enabled is checked — ACC-6)
    │       │   → input #viewer_username, #viewer_password
    │       └ routes hint: /, /status, /sensor-charts, /monitor, /files (read-only)
    └ [💾 Save]  (submit button)
```

Tabs are injected by `accInitTabs()` — a `<button class='acc-tab-btn'>` per panel with a
`data-tab` attribute; labels come from `_t(key, key)`. Panels toggle via
`.acc-panel.active`.

---

## 4. Inputs

| Input | ID / name | Type / range | Notes |
|---|---|---|---|
| Max simultaneous clients | `web_max_sessions` | number, 1–5 | server validates 1–5; counts **distinct client IPs** (not tabs/pages) with a 15 s TTL; a new IP when full gets HTTP 429; multiple tabs from the same PC count as **one** client |
| Inactivity timeout | `web_idle_timeout_min` | number, 1–120 | default 10; same limit as the API (`access_limits.h`) |
| Absolute timeout | `web_abs_timeout_min` | number, 5–240 | default 20; same limit as the API (`access_limits.h`) |
| Local pages never expire | `charts_exempt` | checkbox | skips timeout kick on `/sensor-charts`/monitor/camera; still counts toward session limit |
| Show Serial Monitor button | `serial_monitor_enabled` | checkbox | shows the 📺 Serial Monitor button in the home Monitoring section |
| Require login | `auth_enabled` | checkbox | master HTTP Basic auth switch (off = open, no login) |
| Admin username | `web_username` | text | only applied when non-empty and changed |
| Admin new password | `web_password_new` | password | empty = keep current; must match confirm |
| Confirm password | `web_password_confirm` | password | client-side match check |
| Enable viewer | `viewer_enabled` | checkbox | enables read-only viewer account |
| Viewer username | `viewer_username` | text | default `viewer`; inside `#viewer_fields`, collapsed until `viewer_enabled` is checked (ACC-6) |
| Viewer password | `viewer_password` | password | empty = keep current; same collapsed container |

Checkboxes are protected by hidden `*_present` fields so the server can distinguish
"untouched" from "false": `charts_exempt_present`, `serial_monitor_enabled_present`,
`auth_enabled_present`, `viewer_enabled_present` (all `value=1`).

---

## 5. Buttons

| Button | Behaviour |
|---|---|
| 🏠 Home | link `/` — first child of `.wrap` |
| 💾 Save (submit) | validates password match → `disableBtn` + loading overlay → `POST /api/access-config` → `customAlert` + `showSavedCard()` |
| 🔄 Refresh sessions (`#acc_sessions_refresh`, `type=button`) | `accLoadSessions()` → `GET /api/session-history`, re-renders the list |
| ⛔ Terminate all sessions (`#acc_kick_all`, `type=button`) | `customConfirm` → `POST /api/access-kick-all` → result in `#acc_sessions_msg` + `customAlert`, then the list reloads |

Tab buttons (`#accTabBar` children) switch panels; no server round-trip. Both session
buttons are `type='button'` so they never submit `#access-form`.

---

## 6. Client-side logic (inline JS in `page_access_asset.h`)

- **`accInitTabs()`** — builds the pill bar from `.acc-panel[data-tab]`; if fewer than 2
  panels → no bar. Default active = the panel with `data-tab-default='1'` (Users).
- **`accLoadSessions()`** (on window load, after a Refresh, and after a kick) —
  `GET /api/session-history` → `accSessionRows(events, 20)`: rows sorted by `ts` descending,
  `ip` HTML-escaped, label from `type` (`connect`/`kick`/`expired`), `when` as sent; empty →
  "No sessions recorded", failure → "Could not load the session history". Older events are
  summarised ("older events: N").
- **`accKickAll()`** — `customConfirm(...)` first; on accept `disableBtn` → `POST
  /api/access-kick-all` → message in `#acc_sessions_msg` (+ `customAlert` ✓/✗) → list reload →
  `enableBtn`.
- **`loadAccessConfig()`** (on window load) — sets password placeholders (`(unchanged)` /
  `Repeat password`), then `GET /api/access-config` and fills `web_max_sessions` (3),
  `web_idle_timeout_min` (10), `web_abs_timeout_min` (20), `charts_exempt`,
  `serial_monitor_enabled`, `web_username`, `auth_enabled`, `viewer_enabled`,
  `viewer_username` (viewer password is never returned/set — kept blank on purpose).
- **`accApplyViewerVisibility()`** (on window load, on the `#viewer_enabled` change event
  and after each config load) — sets `#viewer_fields.hidden = !#viewer_enabled.checked`, so
  the viewer identity inputs stay collapsed until the account is enabled. Hiding never
  disables the inputs: their posted values keep the existing keep-current rules.
- **Submit handler** (`form#access-form`):
  1. `preventDefault`; read `web_password_new` vs `web_password_confirm`; if new password
     non-empty and mismatch → show `#pwd-match-msg`, abort;
  2. `disableBtn` + `showLoading()`;
  3. `new FormData(this)` → `URLSearchParams` → `POST /api/access-config`
     (`application/x-www-form-urlencoded`);
  4. `d.success` → `customAlert('✓ ' + message)` + `showSavedCard()`; else
     `customAlert('✗ Error: ' + message)`; network error → `customAlert` with err.message;
  5. `finally` → `hideLoading()` + `enableBtn(btn)`.
- Uses `_t(key, fallback)` (auto.js `window._t`), `customAlert`, no arrow functions —
  project rules honoured. Server responds with `d.success` (matches the `d.success` rule).

---

## 7. Server API

Handlers in `handlers_unified/config_handler.cpp`.

### `GET /api/access-config` (`:525`)

```json
{
  "web": {
    "max_sessions": 3, "idle_timeout_min": 10, "abs_timeout_min": 20,
    "username": "", "auth_enabled": false,
    "viewer_enabled": false, "viewer_username": "viewer"
  },
  "charts_exempt": false,
  "serial_monitor_enabled": false
}
```

Passwords are **never** returned.

### `POST /api/access-config` (`:547`)

Reads urlencoded form fields (WiFi route reconstructs body from POST params). Absent keys
mean "leave the current value alone" (partial POSTs stay legal). The three numeric fields are
validated **as a group, before anything is written**: a key that is present but empty,
non-numeric or out of its range fails the whole request with `400` and an explicit payload
instead of being skipped while the rest is saved (ACC-2). Parsing is strict — `"12abc"`,
`"1.5"`, `"--3"` and `"3 3"` are rejected, not truncated; surrounding blanks and a leading
`+` are tolerated.

| Field | Range | Setter |
|---|---|---|
| `web_max_sessions` | 1–5 | `setWebMaxSessions` |
| `web_idle_timeout_min` | 1–120 | `setWebIdleTimeoutMin` |
| `web_abs_timeout_min` | 5–240 | `setWebAbsTimeoutMin` |
| `web_username` | non-empty & changed | `setWebUsername` |
| `auth_enabled` (guarded by `auth_enabled_present`) | truthy | `setWebAuthEnabled` |
| `web_password_new` | non-empty (empty = keep current) | `setWebPassword` |
| `viewer_enabled` (guarded by `viewer_enabled_present`) | truthy | `setWebViewerEnabled` |
| `viewer_username` | non-empty & changed | `setWebViewerUsername` |
| `viewer_password` | non-empty (empty = keep current) | `setWebViewerPassword` |
| `charts_exempt` (guarded by `charts_exempt_present`) | truthy | `setChartsExemptSessions` |
| `serial_monitor_enabled` (guarded by `serial_monitor_enabled_present`) | truthy | `setSerialMonitorEnabled` |

> Passwords: the page renders "keep the current password" as an **empty input** whose
> placeholder is the localised `(unchanged)` hint. A placeholder is never submitted, so
> the request carries an empty value and the handler keeps the stored password; any
> non-empty value is applied. The old comparison against the PT strings
> `(não alterado)`/`(nao alterado)` was dead (the English client never sends them) and was
> removed in ACC-3 — the rule is now the single `passwordFieldIsNew()` helper.

Responses: no changes → 200 `{"success":true,"message":"No changes detected"}`; saved →
200 `{"success":true,"message":"Access settings saved"}`; unusable numeric field → 400
`{"success":false,"field":"web_max_sessions","min":1,"max":5,"error":"out_of_range","message":"Invalid value for web_max_sessions: is out of range (1-5)."}`
(`error` is `empty`, `not_a_number` or `out_of_range`; nothing is written); LittleFS failure
→ 500 `{"success":false,"message":"Save error"}`. The page's submit handler already routes
`d.success === false` to `customAlert('✗ Error: ' + d.message)`, so the field and its range
reach the user without extra client code.

### `GET /api/session-history` (`:614`)

`buildSessionHistoryJson()` (`webpage_state.cpp:76`) — ring buffer (`SESSION_HIST_MAX`)
of events `{ts, ip, type: connect|kick|expired, when}`. Registered but **not surfaced**
by any page UI (see ACC-1).

### `POST /api/access-kick-all` (`:622`)

`webclientForceReset()` + `sendVirtualMessage("Web sessions force-reset via /api/access-kick-all", INFO)`
→ 200 `{"success":true,"message":"All sessions terminated"}`. Registered but **no UI button**
calls it (see ACC-1).

---

## 8. Persistence

`configManager.saveSection("access")` → **`/config/access.json`** (8 KB budget). Content is
built from two sources (`ConfigManager.cpp:680-699`):

```json
{
  "web": {
    "enabled": true, "username": "", "password": "********", "auth_enabled": false,
    "single_client_only": false, "max_sessions": 3, "idle_timeout_min": 10,
    "abs_timeout_min": 20, "viewer_enabled": false, "viewer_username": "viewer",
    "viewer_password": "********"
  },
  "system": { "charts_page_enabled": true, "charts_exempt_sessions": false,
              "serial_monitor_enabled": false }
}
```

- Only keys in `isKnownWebAccessKey()` (`ConfigManager.cpp:10`) are persisted — junk/bloat
  is filtered on load and save, keeping the file small.
- **Passwords are stored masked (`********`)** in the JSON file; the real values live in the
  in-memory config and are applied at runtime.
- In-memory getters read `config["web"][...]` with defaults (3 / 10 / 20 / `""` / false /
  `viewer`); `charts_exempt_sessions` and `serial_monitor_enabled` live under
  `config["system"]`. Setter paths in `ConfigManager.h:1386-1394` + `:910-925`.

---

## 9. Runtime engine (session / authorisation enforcement)

All enforcement reads config at request time → changes apply immediately.

- **`cfgMaxSessions()` / `cfgIdleMs()` / `cfgAbsMs()`** (`webpage_state.cpp:217-219`) —
  wrappers over `getWebMaxSessions()`, `getWebIdleTimeoutMin()`, `getWebAbsTimeoutMin()`.
- **`allowHtmlClient()`** (`:236`) — two modes:
  - *Multi-client* (default): unique-**IP** tracker (`multiTrack`, 8 slots, 15 s TTL);
    unknown client when at `max_sessions` → HTTP **429** "Too many viewers"; an already-seen
    IP is always admitted regardless of tab count (so opening N tabs on one PC never trips
    the limit); first contact records a `connect` history event; activity timestamped each request.
  - *Single-client* (`single_client_only`): idle/absolute expiry → HTTP **503** with
    "Session expired… Please reload"; second client → **429**; `onDisconnect` resets state.
  - Viewer restriction: if the request authenticates with the **viewer** account, only
    `/`, `/status`, `/sensor-charts`, `/monitor`, `/files` are allowed (else 403).
  - `charts_exempt` short-circuits the idle/absolute expiry checks (local pages never kick).
- **`webclientCleanup()`** (`:340`) — periodic (every 5 s): prunes stale multi-client tracker
  and expires single-client sessions, recording an `expired` history event. The 30 s
  multi-client reset is decided by `webTrackerIsStale()` (`web_session_tracker.h`, native-tested)
  and needs **real** silence: a `webLocalPageHeartbeat()` (any API poll from a live page) counts
  as activity and refreshes the stamp (`webTrackerTouch()`). Before 2026-11-12 only a new HTML
  page load moved that stamp, so a browser sitting on one live page (camera, `/m` step 3,
  status polling) was wiped every 30 s and `active_html_sessions` kept dropping to 0.
- **`webclientForceReset()`** (`:377`) — records `kick-all` event, clears all session state.
- **`ensureBasicAuth()`** (`:390`) — master switch `auth_enabled`; if off → open. No
  credentials configured → open (lockout guard). Otherwise authenticates admin **or** viewer.
- **`allowHtmlClient`** viewer check mirrors `isViewerRequest()` (`:222`) — compares the
  request credentials against `viewer_username`/`viewer_password` only when viewer is enabled
  and has a password.
- **`serial_monitor_enabled`** gates the Serial Monitor button on the home page
  (`home_page_renderer.h`); **`charts_exempt`** also used by charts/dashboard/GRBL/files
  handlers (`sensor_handler.cpp:56,242`, `files_page_handler.cpp:52`,
  `proximity_dashboard_renderer.cpp:15`, `grbl_controller_page_renderer.cpp:14`).

---

## 10. i18n keys

**Firmware-side i18n (also added):** the API messages above are no longer hardcoded Portuguese in the handler — they now come from the firmware pack (`LangStrings`, `L(activeLang->…)`) and follow `system_language`. Page `<title>` and tab labels follow the same rule.

`accessPageTitle`, `accessTipHome`, `accessSessionsTitle/Desc`, `accessMaxClientsLbl/Hint`,
`accessTipMaxClients`, `accessIdleTimeoutLbl/Hint`, `accessTipIdleTimeout`,
`accessAbsTimeoutLbl/Hint`, `accessTipAbsTimeout`, `accessLocalPagesTitle/Desc`,
`accessTipLocalPages`, `accessLocalPagesNeverExpireLbl/Hint`, `accessMonitorTitle/Desc`,
`accessTipMonitorBtn`, `accessMonitorBtnLbl/Hint`, `accessUsersTitle/Desc`,
`accessAdminTitle/Desc`, `accessAuthEnableLbl/Hint`, `accessTipAuthEnable`,
`accessUsernameLbl`, `accessTipAdminUser`, `accessNewPasswordLbl`, `accessTipAdminPwd`,
`accessConfirmPasswordLbl`, `accessPwdMismatch`, `accessPwdNoChangePlaceholder`,
`accessPwdRepeatPlaceholder`, `accessViewerTitle/Desc`, `accessViewerEnableLbl`,
`accessTipViewerEnable`, `accessViewerUsernameLbl`, `accessTipViewerUser`,
`accessViewerPasswordLbl`, `accessTipViewerPwd`, `accessViewerRoutesHint`,
`accessErrorPrefix`, `accessUnknown`, `btnSave`, `accessTipSave`.
Tab labels use the tab keys themselves (`tabAccessSessions`, `tabAccessCharts`,
`tabAccessMonitor`, `tabAccessUsers`) as `_t` lookups.

---

## 11. Review findings & improvement ideas

| # | Finding | Severity | Suggested fix |
|---|---|---|---|
| 1 | **Kick-all and session-history have no UI.** `POST /api/access-kick-all` and `GET /api/session-history` are registered and documented in `/api-reference`, but the access page has no "terminate all sessions" button and no session list — admins can't use them from the UI. | Medium | Add a "Terminate all sessions" button (Sessions tab) and optionally a small history list fed by `/api/session-history`. |
| 2 | Invalid/absent values were silently ignored (`getInt` returned `-1` for absent, non-numeric and out-of-range alike). **Fixed (ACC-2):** the three numeric fields are parsed strictly and validated before any write; a present-but-unusable value returns 400 with `field`, `min`, `max`, `error` and a readable `message`, and nothing is saved. Absent keys still leave the current value. Pure parser/payload in `config_int_field.h`; tests: `test_config_int_field` (10 cases / 93 assertions). | Low | fixed |
| 3 | Dead PT password sentinel (`"(não alterado)"`/`"(nao alterado)"`) compared against an English client whose hint `(unchanged)` is only a placeholder. **Fixed (ACC-3):** the sentinel comparison is gone from both password fields; the rule is the single `passwordFieldIsNew()` helper — empty (or absent) = keep the stored password, any non-empty value = new password. Tests: `test_password_field_input` (5 cases / 21 assertions, incl. the old dead check) + a web case proving an untouched submit posts empty values and no sentinel. | Low | fixed |
| 4 | Page + APIs were registered unconditionally. **Fixed (ACC-4):** the `/access` page now follows the `/sdcard` scheme — `#if ENABLE_PAGE_ACCESS==1` around the WiFi registration, the same guard in the Ethernet branch (404 when off) and around the home button; the APIs stay registered in every build. Test: `test_access_page_gate` (5 cases / 33 assertions, source-contract on all three guards + API parity). | Low | fixed |
| 5 | UI ranges were narrower than the API (`idle` select 5–60 vs server 1–120; `abs` select 15–120 vs server 5–240). **Fixed (ACC-5):** widened the UI to the API — both timeouts are now free number inputs bounded 1–120 / 5–240, so every accepted value is selectable and a script-stored value (e.g. idle 90) renders instead of blanking a select. One table (`chatgpt/src/access_limits.h`) feeds the handler and is compared with the markup by `test_access_limits` (4 cases / 41 assertions), so the two cannot drift again. | Low | fixed |
| 6 | Viewer section was fully visible even when `viewer_enabled` was off. **Fixed (ACC-6):** `#viewer_fields` starts `hidden` in the markup and `accApplyViewerVisibility()` mirrors the checkbox (`hidden = !checked`) on page load, on the change event and after each GET so a config with the viewer enabled reveals the fields. Hiding does not disable them, so the empty-password/keep-current rules are untouched. Tests: `test_access_page_markup` (2 new cases / 14 assertions) and `test_access.js` (6 new assertions: hidden when off, reveal on check, collapse on uncheck, loaded config with it on reveals). | Info | fixed |
| 7 | **"Maximum simultaneous clients" limits distinct client IPs, not open tabs/pages** (owner decision: keep it this way). The page hint says "new browsers receive HTTP 429", which can read as a per-tab limit. Confirmed working: `allowHtmlClient()` multi-client path counts `multiTrack` unique IPs (8 slots, 15 s TTL) and returns 429 for a *new* IP when full; an already-tracked IP is admitted regardless of how many tabs it opens. Single-client mode adds a second cap (429 for any other IP) plus idle/absolute expiry (503). | Info | Documented here; no code change (owner chose per-IP). Optionally reword `accessMaxClientsHint` (EN+PT) to say "unique devices (IP)". |
| 8 | Session list + terminate-all had no UI although `/api/session-history` and `/api/access-kick-all` were registered and documented. **Fixed (ACC-1):** the Web Sessions tab shows the history (newest first, escaped, capped 20, empty/failure states), a Refresh button and a confirmed Terminate all sessions action; both are `type='button'`. Tests: `test_access_page_markup` + `test_access_sessions.js`. | Medium | fixed |

---

## 12. Source map

| Concern | File |
|---|---|
| Renderer + tabs CSS | `chatgpt/src/webpages/renderers/access_page_renderer.{h,cpp}` |
| Page HTML/JS (PROGMEM) | `chatgpt/src/webpages/assets/page_access_asset.h` |
| Routes (WiFi + Ethernet) | `chatgpt/src/webpages/routes/web_routes_access.cpp` (page gated by `ENABLE_PAGE_ACCESS`), `ethernet_bootstrap_routes.h:218` |
| HTTP handlers | `chatgpt/src/webpages/handlers_unified/config_handler.cpp` (`handleAccessConfigGet/Post`, `handleSessionHistoryGet`, `handleAccessKickAllPost`) |
| Numeric POST validation | `chatgpt/src/config_int_field.h` (`configIntParse`, `configIntErrorJson`) |
| Password fields | `chatgpt/src/password_field_input.h` (`passwordFieldIsNew`) |
| Numeric field limits | `chatgpt/src/access_limits.h` (`kAccessIntFields`; page + API) |
| Ethernet API mirrors | `chatgpt/src/ethernet_bootstrap_handlers.h:515-541`, `ethernet_bootstrap_routes.h:733` |
| Config storage | `chatgpt/src/ConfigManager.{h,cpp}` (`web` + `system` sections; `access.json` stem) |
| Session engine | `chatgpt/src/webpages/webpage_state.cpp` (session history, `webclientForceReset`, `allowHtmlClient`) |
| Auth | `ensureBasicAuth`/`isViewerRequest` in `webpage_state.cpp:222,390` |
| Self-test manifest | `test_manifest_handler.cpp:265`, `selftest_handler.cpp:134` |
## 2026-12-24 — Monitor tab → Home Page; API Reference toggle

- Tab `tabAccessMonitor` renamed in UI: EN **Home Page**, PT **Página Inicial**; heading **🏠 Home Page Buttons** / **🏠 Botões da Página Inicial**. It now toggles two home-page buttons.
- New checkbox `#api_reference_enabled` + hidden `api_reference_enabled_present`, stored as `system.api_reference_enabled` (default **false**; API Reference button hidden on home by default, page route `/api-reference` still works). Same load/save path as `serial_monitor_enabled` (`/api/access-config`, `access.json` + `system.json` sync, home ETag includes the flag).
- i18n keys: `accessApiRefBtnLbl`, `accessApiRefBtnHint`, `accessTipApiRefBtn`.
