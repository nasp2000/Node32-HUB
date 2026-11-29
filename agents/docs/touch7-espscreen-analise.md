# S3_Touch7 (TouchMeteo-7) × Tessera (`homeassistant_espscreen`) — can we adapt it?

Round 1 — **analysis only**. No firmware code, no build, no flash, no OTA, no version bump.

- Target read: `https://github.com/MaxGramser/homeassistant_espscreen` @ `b9c6a49`
  (release 0.4.110 / firmware 0.69.0), cloned to `/tmp/opencode/homeassistant_espscreen`.
- Our side: `Node32-HUB` @ `9aed094c`, pack `S3_TOUCH7` (`chatgpt/packs/pack_s3_touch7.h`).
- Visual target given by the owner: `SHARE/Tarefas/anexos/T41_20261126_213211_e17b.png`
  (Tessera tiles: media 2×2, clock 2×1, weather 2×1, heating 1×1, curtains 1×1,
  temperature graph, lamp with slider — icon chip, name, big value, controls).

**Answer in one line:** yes, the *layout model* and most of the *performance
discipline* can be brought into our pack by re-implementing them in LVGL 9.6 on
our stack; no, we cannot and must not port their code (AGPL-3.0) or their
platform (ESPHome + Home Assistant add-on), and a few of their wins come from
ESP-IDF build options that the Arduino core does not expose.

---

## 1. Why this board comparison is legitimate

They support **our exact board**: `packages/boards/waveshare-esp32s3-7.yaml`,
"ESP32-S3-Touch-LCD-7 (800 x 480), EXPERIMENTAL", `docs/WAVESHARE7.md` — 800×480
RGB, GT911, CH422G expander, 8 MB octal PSRAM, 8/16 MB flash. Same LVGL major
(9.6 today), same chip, same glass.

So most of their measured rules (`12 %` draw buffer, bounce lines, PCLK, cache
lines, ISR IRAM-safety) were found on **our hardware**, not inferred from a P4.

The two `lcdultrapro.com` links are about the **7B (1024×600, CH32V003
expander)** — *not* our board (800×480, CH422G). They are useful only for the
chip-level truth both boards share: flash and PSRAM share one bus, and an RGB
panel that reads PSRAM can stall when flash is written. Their 7B pixel-clock and
bounce figures (30 MHz too much with Wi-Fi; 26 MHz + 20 lines smooth, 80 KB
internal RAM; 24 MHz + 25 lines under load) are **not** transferable as numbers.

---

## 2. The two systems side by side

| | Tessera (waveshare7) | Ours (S3_TOUCH7) |
|---|---|---|
| UI runtime | ESPHome + LVGL 9.6 (`packages/core.yaml`) | hand-written LVGL 9.6 (`touch7_display.cpp`, 1844 lines) |
| Screen model | pages of a 4×4 cell grid, tiles with spans, sections | 4 fixed tabs, absolute pixel coordinates |
| Layout source | JSON document from the add-on (flat memory model) | compiled C++ in `buildUi()` |
| LVGL draw buffer | 12 % of the screen → **96 KB in internal RAM**, partial refresh | **two full-screen FBs in PSRAM** (768,000 B each), `LV_DISPLAY_RENDER_MODE_FULL` |
| RGB panel FB | 1 PSRAM FB, 10-line bounce refilled by ISR | 2 PSRAM FBs, 10-line bounce, PCLK 16 MHz |
| Panel restart | driver restarts only on a missed refill; `CONFIG_LCD_RGB_RESTART_IN_VSYNC` explicitly **refused** | Arduino S3 default `=y`, plus a manual `switchFrameBufferTo()` per frame |
| ISR bookkeeping | `CONFIG_LCD_RGB_ISR_IRAM_SAFE=y` | Arduino default **not set** |
| PSRAM/flash contention | ESP-IDF `execute_from_psram: true` ("the flash keeps its cache while it is written") | `Touch7PanelHold`/`Touch7FlashGuard` (del+rebuild the panel around flash ops) |
| Flash writes from UI | rare, accepted | forbidden while streaming, by design (T7-29/34) |
| Tile budget | 128 tiles / 24 pages, priced per tile in **internal RAM** (light = 160 B + extras in PSRAM), 40 KB reserve | fixed: 4 peer tiles (450 KiB PSRAM), icon 50 KiB, snapshot 256 KiB, LVGL heap 48 KiB internal |
| Pictures | sent at the card's size, never scaled at draw time; S3 = 1 live tile, 6 pictures/s | 640×480 JPEG → decimated to 320×180, then `lv_image_set_scale(224)` again at draw |
| Governor | `pressure.h`: glass > voice > doorbell > live tiles > camera > sensing > background | ad-hoc: `s_renderActive`, flash hold, 40 ms pump |
| Modules/tiers | by flash size (`lite`/`full`), one `#define` per module | by pack `#define` (repo feature flags) |
| Tests | host LVGL renders + pure models in C++/TS (`tests/`, `web/tests/`) | `test_touch7_geo`, `test_touch7_logic`, `test_touch7.js` (no UI render test) |
| Licence | **AGPL-3.0** | MIT |

---

## 3. What can be replicated (and why it would pay)

### 3.1 Layout and organisation — the largest, safest win

Their model, stripped of Home Assistant, is four ideas:

1. **A cell grid, not coordinates.** `GRID_COLS`/`GRID_ROWS` are board facts
   (`runtime_model.h:47-62`); `place_page()` only says *which cell* a card takes
   and `set_cell()` turns it into pixels. A tile's size is a span of cells
   (`single/wide/tall/square/full`), never a pixel count.
2. **Card anatomy.** One visual grammar for every card (see the owner's
   screenshot): rounded card, icon in a tinted circle, small grey name, big
   value, controls at the foot. Their metrics are density-scaled, not hand-typed
   (`packages/looks/standard.yaml`): radius 22, padding 12, icon circle 54,
   margin 16, gaps 12 at 170 dpi, scaled by `DISPLAY_DPI/170`. At our 133 dpi
   that is **radius ≈ 17, pad ≈ 9, icon ≈ 42, margin/gap ≈ 13/9**, type scale
   ≈ 21/14/13 px. Today our buttons are 108×44 at hardcoded x/y with 6 px
   shadows; the pack has no shared spacing at all.
3. **Sections.** A titled block that groups cards on the same cells
   (`docs/PAGES.md` "Sections"): soft panel one shade off the page, title + icon
   + summary, cards inside sharing the header's height. This is exactly what the
   AGORA screenshot does with "Living room" / "Heating" / "Curtains".
4. **A page bar instead of 4 heavy buttons.** Theirs: page title + entity chips
   in a top bar, chevrons + dots at the foot, swipe between pages. Ours: a 64 px
   band with four 188×56 buttons (`touch7_display.cpp:1608-1620`).

Replicable **without** their protocol: our content is fixed (now, forecast,
peers, config), so instead of their `placeUnits()` auto-layout we need one pure
header — `touch7_grid.h` — with `place(col,row,span_x,span_y) -> {x,y,w,h}` and
`fit_text()`, unit-tested natively the way `touch7_geo.h` already is. No dynamic
documents, no editor, no catalogue.

Why it pays beyond looks: every future card/state is a row in a table, not 10
new magic numbers, and the `/ecra` mirror keeps working because it copies the
frame buffer, not a DOM.

### 3.2 Performance — three concrete rules, one big switch

**(a) Partial redraw instead of full-screen redraw.** This is the single biggest
difference and it needs **no new memory**: our two PSRAM FBs already exist, and
LVGL 9 supports `LV_DISPLAY_RENDER_MODE_DIRECT` with two buffers (it renders only
the invalidated areas and copies them into the other buffer). Today we are in
`RENDER_MODE_FULL` (`touch7_display.cpp:737-739`), which means *every* label
change redraws 768,000 pixels, then our flush `msync`s them and waits for VSYNC.
Their same board draws into a 96 KB partial buffer and only touches the changed
area. Their own rule of thumb for a change that only repaints what moved:
77 ms → 2–11 ms (`docs/CARD_PARTS.md`).

**(b) Touch a widget only when its value changed.** `CARD_PARTS.md`: bind the
parts that show a value and paint them through helpers that compare first. We
already learned this the hard way in T7-25 and guard the clock and the
temperature (`touch7_display.cpp:861-940`, `1705-1740`), but `setWeatherNow()`,
`setForecast()`, `setPeerStatus()`, `showStatus()` and `showToast()` still call
`lv_label_set_text()` unconditionally every weather poll / peer poll — with
FULL refresh each of those is a full-screen redraw.

**(c) Never scale a picture at draw time.** Their app sends a tile's picture at
the card's size and turned as the glass is ("no engine scales or turns for a
tile"). Ours decimates the peer JPEG to 320×180 and *then* asks LVGL for
`lv_image_set_scale(224)` — 87.5 % of a 320×180 buffer, resampled on every
redraw, inside a tile that is 384×182. Making the decode land exactly on the
tile rectangle removes the resample entirely.

**(d) A governor, not a pile of flags.** `pressure.h` is ~100 lines of pure logic
and one table: what gives up first, one step per sign of trouble (panel ran dry,
slow loop), and a finger always steps the background down. Our equivalents are
booleans (`s_flashHold`, `s_renderActive`, `s_pumpMs`). A minimal version —
"skip peer fetch/decode while a render is in flight or a finger is down; halve
peer cadence after two slow cycles" — fits in one header and is unit-testable.

### 3.3 DRAM and the memory budget — replicate the *policy*, not the numbers

Their scarce resource is internal RAM, and they turned it into a product feature
(`docs/TILE_MEMORY.md`): every tile type has a price in bytes, the screen reports
its "room" (free internal RAM minus a 40 KB reserve, smallest of five samples),
the editor shows it as a bar, and the screen refuses a layout below `LOW_WATER`
instead of dying. Measured on their bench: 128 tiles of a heavy mix = 48 KB
counted vs 43 KB really taken.

On our board internal RAM is *also* the constraint (build: 36.4 % static,
119/327 KB; runtime in T7 history: ~149 KB free internal / ~5.6 MB PSRAM), while
PSRAM is 8 MB and not scarce at all. So what is worth copying is the **habit**,
not the table:

- one place that says what the screen keeps per feature (FBs, peer tiles,
  snapshot slot, icon, LVGL heap) and what is free after boot;
- a reserve and a low-water guard (stop allocating a peer tile / a fullscreen
  snapshot instead of failing the allocation);
- expose the numbers (a `/api/touch7-stat` field or a monitor line) so a layout
  decision is measured, not guessed.

What is **not** worth copying: their per-tile pricing engine, the layout budget
bar and the 24-page kept-pages exchange — we have four fixed views, and their
machinery exists because Home Assistant can send any layout at any time.

### 3.4 Code organisation and testing

Their UI is split by card (`components/smart_display/card_*.h`, `module_*.h`),
the look is a data file, colours are one role table (`theme.h`), and layout logic
is a pure model with tests. Ours is one 1844-line file mixing driver bring-up,
flash quiescing, panel rebuild, UI construction, events and timers.

Replicable at low risk, and it matches this repo's own screen rules
(`chatgpt/src/screen/*` are header-only precisely to avoid new build units):

- `touch7_ui_*.h` (header-only, `static inline`) per view: agora / forecast /
  peers / config / saver;
- `touch7_grid.h` — pure placement + text fitting, native tests;
- theme roles in one table (we already have `TOUCH7_THEMES`, but the six themes
  are applied by re-walking ~40 objects in `applyTheme()`; role→paint is the same
  idea with less code);
- a host render: `~/lvgl-sim` already exists on this Pi (HISTORICO 19-09 (18)) —
  it can produce 800×480 PNGs of the layout before anything is flashed.

---

## 4. What cannot be replicated (and why)

### 4.1 The licence is a hard stop for reuse

Tessera is **AGPL-3.0** (`LICENSE`, "GNU AFFERO GENERAL PUBLIC LICENSE Version 3").
Our firmware is MIT and is sold as a binary. Copying their code, their headers'
comments or their docs into `chatgpt/` would force the whole combined work under
AGPL (and the network clause would reach the web UI). **Nothing is copied.**
What this document does — read behaviour, measure, re-implement — is the only
route, and the writes to `chatgpt/` must be original, in our style, with our own
tests.

### 4.2 The platform is not a library

Their UI is *driven* by Home Assistant: the add-on sends a JSON document
(pages/tiles/cards), a `hello` negotiates capabilities, ESPHome owns the display,
Wi-Fi, API and OTA. Replacing our stack with theirs would mean throwing away
`ConfigManager`, the unified web layer, Modbus/RS232/email, the pack system and
every other board — for a weather screen. Out of scope, and against the repo's
architecture.

### 4.3 Half of their robustness is ESP-IDF build options we cannot set

Measured in the Arduino S3 package this repo builds with
(`framework-arduinoespressif32-libs/esp32s3/sdkconfig`, platform 53.03.13-1):

| Option | Tessera (ESP-IDF) | Our Arduino S3 | Consequence |
|---|---|---|---|
| `CONFIG_SPIRAM_XIP_FROM_PSRAM` | y (`execute_from_psram: true`) | **not set** | their flash writes do not need the panel stopped; ours do (the 7B article says the same: "in Arduino you can't change that option … pause LVGL rendering around large writes") |
| `CONFIG_LCD_RGB_ISR_IRAM_SAFE` | y (their 2026-09-20 IWDT: spinlock landed in PSRAM, ISR spun 800 ms) | **not set** | a real, unresolved risk on our side |
| `CONFIG_LCD_RGB_RESTART_IN_VSYNC` | explicitly *not* set (forcing it gave white/red/blue/green frames) | **=y** | restart code runs from flash every VBlank — the exact thing our `Touch7PanelHold` exists to dodge |
| `CONFIG_ESP32S3_DATA_CACHE_LINE_64B` | y ("leaves the panel more PSRAM") | **not set** | PSRAM bursts are shorter than they could be |
| `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP` | left off ("broke the picture") | **=y** | Wi-Fi buffers may land in PSRAM, competing with the panel |

So their *robustness* story cannot be imported; only their *choices* can be
used as hypotheses for a bench experiment (see round 4). Note the important
corollary: our panel-suspend machinery is not stupidity — it is the Arduino-side
workaround for exactly the problem their IDF flags remove.

### 4.4 Their tile catalogue, editor, auto-layout, live video, P4 paths

- Catalogue/prices/auto-layout/`placeUnits` are a product for arbitrary Home
  Assistant homes; we have four fixed views.
- Live tiles: their S3 limits are 1 live tile, 6 pictures/s, 128 KB, one stream
  (`picture_engine.h`), and each live tile costs ~11 KB internal RAM for
  Wi-Fi/lwIP. Our peers are HTTP snapshots; making them live would buy motion at
  the cost of the rest of the pack.
- P4 hardware JPEG/PPA, DSI glass, 24 pages kept whole, generated subset fonts:
  not applicable or not worth it here (flash is at 59.6 %).

---

## 5. Findings on our pack (evidence)

| # | Finding | Evidence |
|---|---|---|
| F1 | Every redraw is a full-screen render: `RENDER_MODE_FULL` over two 768,000 B FBs, then `msync` of the whole area + FB switch + VSYNC wait. | `touch7_display.cpp:737-739`, `:106-155` |
| F2 | The 1 s job already had to be hand-throttled (T7-25) because touching a label means a full redraw; five other setters still write unconditionally. | `:861`, `:909-946`, `:804` |
| F3 | Peer tiles resample at draw time: 320×180 buffer shown at `scale 224` inside a 384×182 tile. | `:1477`, `touch7_peers.cpp:105-145` |
| F4 | Layout is absolute pixels; the tab band alone is 4×188×56 buttons at y=418. No grid, no spacing token, no density rule. | `:1608-1620` |
| F5 | PSRAM held by the UI: 2 FBs 1,500 KiB + 4 peer tiles 450 KiB + snapshot 256 KiB + icon 50 KiB ≈ **2.2 MiB**, of which only the FBs are unavoidable. | `:1430`, `:1466`, `touch7_peers.cpp:16` |
| F6 | The panel runs with `RESTART_IN_VSYNC=y` and without `ISR_IRAM_SAFE`, at 16 MHz with a 10-line bounce — every flash op must stop the panel. | Arduino `sdkconfig`; `patch_touch7_bounce.py:1-30` |
| F7 | Some user-visible strings are hardcoded PT in C++ ("Tema", "Brilho", "Fechar", "Reiniciar", "Rede e sistema"), bypassing `activeLang`. | `:1498-1604` |
| F8 | `refreshAgora()` prints "Min/Max" as `temp-1 / temp+1` — a derived placeholder, not a real daily min/max. | `:1720` |
| F9 | The layout code cannot be tested on a host: UI build, driver bring-up and flash quiescing share one file; only geo/logic are covered. | `tests/native/test_touch7_*` |
| F10 | A host LVGL simulator already exists on this machine, so a rendered-layout test is feasible without flashing. | HISTORICO 19-09 (18), `~/lvgl-sim` |

---

## 6. Proposed rounds (nothing starts without a new order)

| Round | Scope | Deliverable | Acceptance | Risk |
|---|---|---|---|---|
| **R0** | This analysis | this document | committed, CI green | none |
| **R1** | Performance, no visual change: `FULL` → `DIRECT` on the same two FBs; dirty guards on the five unconditional setters; peer image decoded to the tile rectangle (drop `set_scale`); counters (`flush ms`, px drawn, internal/PSRAM free) logged once a minute | patch to `touch7_display.cpp` + `touch7_peers.cpp`, native/web tests unchanged+added, `HISTORICO` entry | on HW: same picture, no new tearing, `render flushes` and time-per-change drop; rollback = one-line mode revert | LOW–MEDIUM (render mode is one line; the guards are local) |
| **R2** | Layout model on the host: `touch7_grid.h` (cells, spans, margins/gaps scaled by 133 dpi) + card anatomy + section header; render the three candidate layouts (A: tabs kept, grid inside; B: pages + top bar + dots + swipe, like the screenshot; C: hero dashboard) as 800×480 PNGs in `~/lvgl-sim` | header + native tests + PNGs + a short choice memo | owner picks A/B/C; native `test_touch7_grid` green | none (no firmware touched) |
| **R3** | Integrate the chosen layout: build the views from the grid table, split `touch7_display.cpp` into `touch7_ui_*.h`, move the hardcoded PT strings to `activeLang` (and fix F8 with real min/max, or remove it) | code + `PAGES/touch7.md` + desktop/mobile screenshots if a web page changes | native + jsdom green; owner sees it on the bench; `/ecra` mirror still exact | MEDIUM (large diff, no protocol change) |
| **R4** | Bench experiment, owner-driven: does removing `RESTART_IN_VSYNC` / adding ISR IRAM-safety / 20-line bounce / 64-byte cache lines (needs a framework-level change or an IDF build) let the panel stream during flash writes? | measurement note + decision | decision documented; safest config kept | HIGH (build platform), needs hardware and the owner's hand |

Deliberately **not** proposed: porting Tessera code, adopting ESPHome/HA, a tile
catalogue, live video, auto-layout from an editor, or changing the web layer.

### Decisions needed from the owner

1. Which layout direction (A/B/C in R2) — or "keep the four tabs, only fix the
   spacing".
2. Keep anti-tearing as it is (2 FBs, DIRECT) or accept a single FB for the
   smaller memory footprint.
3. Keep all six themes, or reduce to three roles (light/medium/dark) with one
   accent.
4. Is R4 (platform-level RGB experiment) wanted at all, given it needs a custom
   framework build outside the current Arduino package?

---

## 7. Sources

Tessera @ `b9c6a49`: `LICENSE`; `docs/WAVESHARE7.md`; `docs/ARCHITECTURE.md`;
`docs/PLATFORM_PLAN.md` (2, 3.2, 4); `docs/TILE_MEMORY.md`; `docs/AUTO_LAYOUT.md`;
`docs/PAGES.md` ("Sections"); `docs/CARD_PARTS.md`; `docs/THEME.md`;
`docs/MODULES.md`; `packages/boards/waveshare-esp32s3-7.yaml`;
`packages/hardware/esp32s3-rgb.yaml`; `packages/looks/standard.yaml`;
`packages/core.yaml` (LVGL block); `components/smart_display/glass_rgb.cpp`;
`components/smart_display/pressure.h`; `components/smart_display/picture_engine.h`;
`catalogue/_tile.yaml`, `catalogue/light.yaml`.

Ours @ `9aed094c`: `chatgpt/src/touch7_display.{h,cpp}`, `touch7_peers.cpp`,
`lv_conf.h`; `chatgpt/platformio.ini` (`[env:s3_touch7]`);
`chatgpt/scripts/patch_touch7_bounce.py`; `PAGES/touch7.md`;
`PAGES/BACKLOG.md` (T7-HW5, T7-38..41); `HISTORIC/TouchMeteo-7/HISTORICO.md`;
`tests/native/test_touch7_*`; Arduino S3 `sdkconfig`
(`framework-arduinoespressif32-libs/esp32s3`, platform 53.03.13-1).

External: `lcdultrapro.com/boards/waveshare-7b-1024x600` (board facts, not ours);
`lcdultrapro.com/blog/waveshare-esp32-s3-touch-lcd-7b-troubleshooting`
(PCLK/bounce empirical figures for the 7B; flash-vs-PSRAM and
`CONFIG_SPIRAM_XIP_FROM_PSRAM` — corroborates §4.3, board-specific numbers
excluded).
