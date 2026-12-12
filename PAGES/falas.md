# Falas (local phrases) — `/falas`

> One-stop reference for the **TouchMeteo-7 announcement page**: purpose, layout,
> every button/input, client logic, API endpoints, persistence and the firmware
> audio engine. Written for both humans and AI agents.

> Screenshot: `desktop/falas.png` (1440 × 1191, **smoke capture** — `PACK_S3_TOUCH7` only and
> that board is offline). Rendered from the shipped fragment with `/api/falas` seeded with six
> real `.wav` entries (76–154 KB) and `/api/touch7-config` with two enabled peers
> (`CAM-P4`, `CAM-M1`) — the state the page reaches on a board with phrases loaded: six rows with
> their Ouvir/Delete buttons, the peers JSON pretty-printed. The 2026-12-12 pass fixed **T7-38**
> (nothing defined `$`, and the page also tested a `success` field neither API sends), **T7-39**
> (the inline `/files` link at 1.36:1) and put the page in the shared `.page` shell.
> `impeccable detect` (rendered page, core.css inlined) reports **0 findings**. Index and proof
> in `desktop/README.md` §3.12.

---

## 1. Objective

Manage the WAV announcements played by the TouchMeteo-7 speaker (`/falas/*.wav` in
LittleFS): list them, play one, delete one — and edit the **peers** JSON (the remote
CAM nodes the screen polls) in one textarea. Uploads are not part of this page: new
files go through `/files` into `/falas`.

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /falas` |
| Feature flag | none of its own — the asset and its handlers are compiled only while `SELECTED_PACK == PACK_S3_TOUCH7` (`page_falas_asset.h:4`, `touch7_handler.cpp:5`) |
| WiFi server | `routes/web_routes_touch7.cpp:72` — `registerPageGet`, chunked stream of `PAGE_FALAS` |
| Renderer order | shell → `PAGE_FALAS` → `/config-manager.js` → auto.js footer (`renderers/falas_page_renderer.cpp:12-24`) |
| Home link | `renderers/home_page_renderer.h:241` — `🔊 Falas locais + Peers` |
| APIs (shared WiFi+Ethernet) | `GET /api/falas`, `POST /api/falas-play`, `POST /api/falas-delete` (`web_routes_touch7.cpp:107-109`); plus `GET /api/touch7-config`, `POST /api/touch7-peer-refresh` (`:98`, `:106`) |
| API (POST with body) | `POST /api/touch7-config` — body-accumulating `server.on` (`web_routes_touch7.cpp:111-117`) |
| Auth | `ensureBasicAuth` + `allowHtmlClient` on the page (`:73-74`); every API is registered through the shared registry, which enforces Basic auth |
| Session | not exempt — a static page, never kicked by time while the tab is open |
| Caching | `ETag` = `FIRMWARE_BUILD`, `Cache-Control: private, max-age=15, must-revalidate` (`:86-87`) |

---

## 3. Layout

```
div.page.falas > div.wrap
 ├ <style> (.falas-actions row, .falas-status, .section-box, .section-title, .falas-hint)
 ├ div.actions.nav-inicio > a.btn[href='/'] "Inicio"   ← first child of .wrap
 ├ H1 "🔊 Falas locais"                                 (data-i18n 'touch7Falas')
 ├ p intro: /falas, 16-bit PCM mono 16 kHz, link to /files
 ├ div.section-box "Ficheiros"
 │   ├ div.falas-actions  ← [Refresh list] + span#falasStatus ("A carregar...")
 │   └ table#falasTable > tbody#falasBody   (File · Tamanho · [Ouvir] · [Delete])
 └ div.section-box "Peers (viewer 2+2)"
     ├ p.falas-hint ("Configure os nodes remotos…")
     ├ textarea#peersJson (rows 10, full-width)
     └ div.falas-actions  ← [Load config] [Save] [Testar agora]
```

The page defines its own section boxes (`.section-box` / `.section-title`, the same
construction as `/ipg-laser`) because `core.css` has no `.card` rule — the old
`class="card"` matched nothing and the two blocks were bare text on the page
background. Buttons are a compact row here; `core.css` otherwise stretches every
button into a full-width pill.

---

## 4. Inputs

| Input | ID | Type | Notes |
|---|---|---|---|
| Peers JSON | `peersJson` | textarea | the whole `/api/touch7-config` document; 10 rows; saved verbatim (`POST /api/touch7-config`), so unknown fields survive, and `pass_set` is read-only by the API (never a password) |

No other inputs: the phrase list is generated from the GET response.

---

## 5. Buttons

| Button | Behaviour |
|---|---|
| Inicio | link `/` |
| Refresh list | `falasLoad()` → `GET /api/falas`, rebuilds `#falasBody` |
| Ouvir (per row) | `falasPlay(name)` → `POST /api/falas-play?file=<name>`; `customAlert('Playing <name>')` or `Failed: <msg>` |
| Delete (per row) | `customConfirm('Delete <name>?')` → `POST /api/falas-delete?file=<name>` → `Deleted.` + reload (the PSRAM slot is freed server-side) |
| Load config | `peersLoad()` → `GET /api/touch7-config` → pretty-printed JSON into `#peersJson` |
| Save | `peersSave()` → `POST /api/touch7-config` with the textarea body; `Saved.` / `Failed to save.` |
| Testar agora | `peersTest()` → `POST /api/touch7-peer-refresh` (all peers); `Updating peers...` / `Failed.` |

---

## 6. Client-side logic (inline JS, `page_falas_asset.h:42-106`)

- **`$(id)`** (`:45`) — `document.getElementById` under the page's own name. **T7-38:**
  the runtime block used to be guarded by `typeof $ !== 'undefined'` and nothing in the
  page, the shell (`streamPageShellStart`), `/config-manager.js` or `/auto.js` defined
  `$`, so no handler was bound and `falasLoad()` never ran. The guard is now
  `$('bFalasRef')` and the helper is defined at the top of the same script.
  **Second half of T7-38:** the loaders tested `d.success`, which neither
  `falasListJson()` nor `Touch7ConfigManager::toJson()` sends — with `$` fixed the
  list would still have read `Sem ficheiros.` and the textarea stayed empty. They now
  test the document shape (`d.files`, `d.peers`); the POST handlers keep `d.success`
  because those routes do answer with it.
- **`falasLoad()`** (`:47`) — clears the tbody, writes `Sem ficheiros.` on an empty or
  failed answer, otherwise `<n> ficheiro(s).` plus one row per file. Values go in through
  `textContent` (no HTML injection from a filename).
- **`falasPlay()` / `falasDel()`** (`:66`, `:71`) — one POST each, result through
  `falasShow()` → `customAlert`; a refused play shows the API's reason (`Failed: <msg>`),
  a successful delete shows `Deleted.` and reloads the list.
- **`peersLoad()` / `peersSave()` / `peersTest()`** (`:76-90`) — the config JSON is
  edited as one opaque blob; the page never parses or rewrites a field.
- **Bootstrap** (`:91-97`) — binds the four buttons and runs `falasLoad()` once; every
  control exists above the script, so no DOMContentLoaded wrapper is needed.

---

## 7. Server API

### `GET /api/falas` (`handlers_unified/touch7_handler.cpp:323`)

`falasListJson()` (`:289`) walks LittleFS `/falas` and returns
`{"files":[{"name","size"}]}` for `.wav`/`.WAV` only. It never emits `success`, which is
why the page reads `d.files` (the old `!d.success` test made every answer look empty).
`Touch7FlashGuard` is held around the directory read.

### `POST /api/falas-play?file=<name>` (`:330`)

`falasSafePath()` (`:307`) is the trust boundary: `file=` is required, the name is
trimmed, must be 1–64 chars, must not contain `..` or `/`, and must end in `.wav`/`.WAV`;
the path is always rebuilt as `/falas/<name>`. Then: 400 invalid, 404 missing,
**409 `nao carregada (WAV PCM, max 12 frases / 1 MB)`** when `touch7AudioEnsureLoaded()`
cannot make a PSRAM slot (T7-46), 503 `audio ocupado` when another phrase is still playing,
`{"success":true}`.

### `POST /api/falas-delete?file=<name>` (`:349`)

Same validation. Stops playback first (`touch7AudioStop()`), then `LittleFS.remove`:
404 `apiNotDeleted` on failure, otherwise
`{"success":true}`; the handler then calls `touch7AudioForget()` to free that
phrase's PSRAM slot, so a later re-upload of the same name loads the new audio.

### `GET /api/touch7-config` (`:45`) / `POST /api/touch7-config` (`:50`)

Full config document (`Touch7ConfigManager::toJson()`, `/config/touch7.json`), peers
included with `pass_set` instead of a password. The POST happens under `Touch7PanelHold`
(flash hold) and applies theme + clock + layout immediately; the arrangement itself is
rebuilt on the next LVGL tick.

### `POST /api/touch7-peer-refresh[?idx=N]` (`:66`)

`idx=` refreshes one peer, no `idx` refreshes all four slots; always
`{"success":true}`. On the loop it only queues the job — the HTTP fetch runs on the
`t7peer` worker (`touch7_peers.cpp`).

---

## 8. Persistence

| Item | Where |
|---|---|
| Phrases | LittleFS `/falas/<name>.wav`, uploaded through `/files` |
| Peers / screen settings | `/config/touch7.json` via `Touch7ConfigManager` (defaults in `initDefaults()`, backfilled by `ensureAllFieldsExist()`, atomic `.tmp` → rename) |
| PCM slots | PSRAM, preloaded at boot by `touch7AudioBegin()` and filled lazily by `touch7AudioEnsureLoaded()`; 12 files / 1 MB cap across both |

Nothing on this page is stored in NVS.

---

## 9. Runtime engine

- **Listing** reads the LittleFS directory on demand; there is no cache.
- **Playback** (`touch7_audio.cpp`) streams from a PSRAM slot, never from flash inside
  the task: a WAV read at runtime would race the RGB DMA on shared SPI1 (T7-HW1 fix
  package). One phrase at a time; a second request answers `503` while the task runs.
  Flash writes pause the task, then it re-anchors its timing.
- **T7-46 (lazy load):** playback still reads PSRAM, never flash at play time, but a
  phrase with no slot (uploaded after boot, over the boot cap) is now loaded on first
  `Ouvir` by `touch7AudioEnsureLoaded()` — the play handler already holds
  `Touch7FlashGuard`, so the one-time LittleFS read runs with the panel down, then the
  slot plays normally. Re-uploading a name with different audio is detected by PCM
  length and reloaded the same way. Delete frees the slot, so nothing lingers until a
  reboot. Caps stay global: 12 phrases / 1 MB of PCM across boot and lazy slots;
  beyond that `Ouvir` answers 409 instead of lying.
- **Peer test** only queues a refresh; the display updates when the worker's snapshot is
  drained on the loop.

---

## 10. i18n keys

Existing, used by this page: `btnHome`, `touch7Falas`, `touch7Peers`, `touch7Test`
(visible text) and the tooltips `falasTipRefresh`, `falasTipPeersLoad`,
`falasTipPeersSave`, `falasTipPeersTest`. Everything else is hardcoded Portuguese
(`Ficheiros`, `Ouvir`, `Delete`, the hint, the JS statuses and `customAlert` messages),
so a PT board is fully PT but an EN board keeps those strings — same gap as `/ecra`
(T7-41), no new keys added here.

---

## 11. Review findings & improvement ideas

| ID | Finding | Status |
|---|---|---|
| T7-38 | The page never worked: `$` did not exist, so `typeof $ !== 'undefined'` was false, no handler was bound and the first `falasLoad()` never ran (empty list, empty textarea, status stuck on `A carregar...`). Fixed: `function $(id)` at the top of the script and a plain `$('bFalasRef')` guard. The loaders also tested a `success` field neither API sends, so the list would still have read `Sem ficheiros.` and the textarea stayed empty; they now test `d.files` / `d.peers`. jsdom asserts all four handlers, the startup request, a real payload (2 rows, wired buttons) and an empty one. | fixed |
| T7-39 | The inline `/files` link kept the browser default `#0000EE` on `#0b3069` (**1.36:1**). Fixed in the shared layer: `core.css` themes bare anchors `#9fd0ff` (**7.89:1**), underlined, `.btn` and inline-styled links keep their own colour. jsdom checks both computed colours. | fixed |
| — | The page opened neither `.page` nor `.section-box`: `class="card"` matched no rule (`.card` only exists in `page_home_asset.cpp`), so both blocks were unstyled text and the page did not sit in the 1000 px shell. Fixed with the house shell and two section boxes. | fixed |
| T7-46 | Phrases added after boot cannot play (no PSRAM slot) and a re-uploaded name keeps the old audio until reboot. **Fixed:** `touch7AudioEnsureLoaded()` lazily reads the file under the handler's `Touch7FlashGuard` and plays it from a new PSRAM slot; a same-name re-upload with a different PCM length reloads; delete calls `touch7AudioForget()` and frees the slot. Only the 12-file/1 MB cap or a non-PCM WAV still refuses (409, honest). | fixed |
| T7-41 | No translatable UI: only the H1, the peers title and four tooltips have keys; the rest is hardcoded PT/EN mix. | open (backlog) |
| — | The row buttons `Ouvir`/`Delete` keep `core.css`'s pill sizing inside a table cell; they fit, but a compact variant would read better once the table has many rows. | cosmetics, not scheduled |

---

## 12. Source map

| Path | Role |
|---|---|
| `chatgpt/src/webpages/assets/page_falas_asset.h` | the whole page (markup, `<style>`, inline JS, `__test__` hooks) |
| `chatgpt/src/webpages/renderers/falas_page_renderer.cpp` | shell + config-manager + auto.js order |
| `chatgpt/src/webpages/routes/web_routes_touch7.cpp:72-117` | page route + API registration |
| `chatgpt/src/webpages/handlers_unified/touch7_handler.cpp:289-366` | falas list/play/delete + config + peer refresh |
| `chatgpt/src/touch7_config.cpp` | `/config/touch7.json` (defaults, backfill, atomic save) |
| `chatgpt/src/touch7_audio.cpp` | boot preload, lazy slot load/free, PWM playback task |
| `chatgpt/src/webpages/core_css.h` | shared anchor colour (T7-39), table and button base |
| `tests/web/test_touch7.js` + `tests/web/pages/falas_asset.html` | jsdom wiring/contrast/layout-JSON suites (19 cases) |
| `tests/web/build_desktop_shots.py` (`FALAS_SEED`) | offline harness + seeded API |
| `PAGES/desktop/falas.png` | 1440 × 940 smoke capture |
