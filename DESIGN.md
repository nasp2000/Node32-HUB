# Design

<!-- impeccable:design-schema 1 -->

## World

**Service manual, not storefront.** The site is a field document for hardware, set
dark by default (a bench screen at night, a laptop next to the machine): ink ground
with a drafting dot grid, light typography, hairline rules instead of boxes.
Data (board, bus, version) is set in monospace because it *is* measurement; prose is
never set in mono. Depth comes from rules and spacing, never from shadows.

## Colour

| Token | Value | Use |
|---|---|---|
| `--paper` | `#101514` | page ground |
| `--paper-2` | `#19201d` | inline code, download block, plates |
| `--ink` | `#eef1ec` | body, headings, primary button ground |
| `--ink-2` | `#bac4be` | secondary text, spec line |
| `--ink-3` | `#93a09a` | labels, captions (5.9:1 on ground) |
| `--rule` | `#2c3530` | section rules |
| `--rule-soft` | `#232b26` | row hairlines |
| `--frame` | `#3d4a44` | plate and control borders |
| `--accent` | `#3fb4c4` | links, numbers, focus, hover |
| `--accent-2` | `#7ad6e1` | link text, hover fill |
| `--accent-ink` | `#06181c` | text on an accent ground (7.5:1) |
| `--on-ink` | `#101514` | text on the light ink ground (15:1) |
| `--ok` | `#62c08d` | "released" state |

One accent, one state colour. No gradients on text, no glass, no coloured halos.
Turquoise replaced the earlier orange: the accent is the one saturated colour on the
page and it carries links, focus rings, list numbers and the current tab.

## Type

- Sans: system UI stack, 17px/1.6 body, measure 65–75ch (68ch in the prose column).
- Mono: system mono for data, labels in small caps tracking, never for prose.
- Headings: 650–680 weight, letter-spacing −0.02…−0.035em, `text-wrap: balance`.
- Scale, explicit at every breakpoint (no `clamp()`: the detector cannot read it):
  h1 3rem → 2.55rem (≤940) → 2.05rem (≤620); section h2 1.5rem; sub-section h3
  1.15rem; body 17px, table body 15.2px; captions 12.5px; functional labels ≥ 11.5px.
- Section headings are headings, not eyebrows: no kicker above a title.

## Layout

- Sheet: max 1180px, 28px gutters, masthead rule 2px ink.
- Index: 292px sticky rail (how to choose + family facts) beside a ruled list of packs.
- Pack page: prose column + 320px aside (download block, spec table).
- Packs are ruled rows, never cards; no nested containers.
- Spacing scale: 4 · 8 · 12 · 18 · 26 · 38 · 56 · 84 px (`--s1`…`--s8`); more space
  above a heading than below it.
- Breakpoints: 940px stacks the columns (aside first on pack pages), 620px stacks the
  row actions and the masthead nav onto two short rows.
- Every pack page reads in the same order: What it does → Install → Hardware.
  Every reference opens with Hardware and pinout → Bill of materials → Pinout →
  Assembly, in order.

## Motion

One authored entrance: rows settle 6px over 0.5s with a 50ms stagger, disabled under
`prefers-reduced-motion`. Buttons transition background over 0.18s. Nothing else moves.

## States

Hover (accent underline or accent fill), `:active` one step brighter, focus-visible 2px
accent-2 outline offset 3px, disabled as `aria-disabled` with a muted border, selection
accent/`--accent-ink`, caret accent, scrollbars and `::marker` themed from the palette.
Errors name the problem and the recovery (the search index failure says to reload, then
where to go).

## Print

`site/assets/print.css`, loaded with `media="print"`: white paper, no nav, no aside
download block, no anchors on screenshots, every dark plate mapped to a light one.

## Voice

State the job and the constraint. No superlatives, no "powerful", no exclamation marks.
One clause, one idea; a colon carries the explanation instead of a dash.

## Assets

`site/assets/img/` — one screen per pack, captured from the real UI; animated GIF where
the thing itself moves (camera stream). English UI, no personal data in frame.

## Review

The Impeccable detector runs over the built tree (`_site`, every page) and is clean.
Two notes for the next pass:

- It evaluates `media="print"` rules as if they were screen rules. That is why
  `print.css` maps **both** the background and the text of every dark component: a pair
  that is correct in print is also correct when the two media are merged.
- It reports `clamp()` sizes as 3× their value, so the type scale is written as explicit
  sizes per breakpoint. Keep it that way.
- `/pinout.html` carries ASCII wiring diagrams in `<pre class="diagram">`. They are
  drawings: their 120-character lines stay, scroll horizontally on a phone, and the
  line-length rule does not apply to them.
