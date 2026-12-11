#pragma once

// touch7_grid.h — the TouchMeteo-7 screen as cells, cards and sections.
// Pure geometry: no Arduino, no LVGL, no allocation. Unit-tested on the host by
// tests/native/test_touch7_grid.cpp, and drawn by the mockups in ~/lvgl-sim.
//
// Why a grid: the pack's UI used absolute pixel positions (108x44 buttons at
// hand-written x/y, 384x182 tiles), so every new card meant new magic numbers
// and nothing could be checked without flashing. Here a page is a rectangle of
// cells; a card asks for a span of them, and the card's own anatomy (icon chip,
// title, value, extra line, control strip) is laid out from the same tokens.
// Round R2 of agents/docs/touch7-espscreen-analise.md; the firmware keeps its
// current layout until the owner picks one of the three candidates.

#include <stdint.h>

// --- density -----------------------------------------------------------------
// Sizes are designed at 170 dpi (the same reference the standard look uses for
// a 4-inch screen) and scaled to the 7-inch panel: 933 px over 7 inches, 133 dpi.
#define TOUCH7_DESIGN_DPI 170
#define TOUCH7_PANEL_DPI 133

// Scale a size drawn at TOUCH7_DESIGN_DPI to this glass, never giving it more
// pixels than it had at the design density.
static inline uint16_t touch7Dp(uint16_t px170) {
    uint32_t v = ((uint32_t)px170 * TOUCH7_PANEL_DPI + TOUCH7_DESIGN_DPI / 2) / TOUCH7_DESIGN_DPI;
    if (v > px170) v = px170;
    return (uint16_t)v;
}

// --- rectangles --------------------------------------------------------------
struct Touch7Rect {
    int16_t x, y, w, h;
};

static inline Touch7Rect touch7Rect(int16_t x, int16_t y, int16_t w, int16_t h) {
    Touch7Rect r;
    r.x = x;
    r.y = y;
    r.w = (w > 0) ? w : 0;
    r.h = (h > 0) ? h : 0;
    return r;
}

static inline bool touch7Empty(const Touch7Rect& r) { return r.w <= 0 || r.h <= 0; }
static inline int16_t touch7Right(const Touch7Rect& r) { return (int16_t)(r.x + r.w); }
static inline int16_t touch7Bottom(const Touch7Rect& r) { return (int16_t)(r.y + r.h); }

static inline bool touch7Contains(const Touch7Rect& outer, const Touch7Rect& inner) {
    if (touch7Empty(inner)) return true;  // an unused part is always "inside"
    return inner.x >= outer.x && inner.y >= outer.y &&
           touch7Right(inner) <= touch7Right(outer) && touch7Bottom(inner) <= touch7Bottom(outer);
}

// --- tokens ------------------------------------------------------------------
// One table for spacing, so a card and a section cannot drift apart. Heights
// are text/control bands; the view maps them to the fonts the firmware mounts
// (Montserrat 12/16/20/48 on this pack, see the R2 note).
struct Touch7Look {
    uint16_t margin;      // page edge to the first cell
    uint16_t gap;         // between cells, and between a card's bands
    uint16_t radius;      // card corner
    uint16_t pad;         // card padding
    uint16_t icon;        // icon chip side on a normal card
    uint16_t section_h;   // section header band
};

static inline Touch7Look touch7Look() {
    Touch7Look l;
    l.margin = touch7Dp(16);   // 16 -> 13
    l.gap = touch7Dp(12);      // 12 -> 9
    l.radius = touch7Dp(22);   // 22 -> 17
    l.pad = touch7Dp(12);      // 12 -> 9
    l.icon = touch7Dp(54);     // 54 -> 42
    l.section_h = 32;          // chip 22 + 2*5, one line of the 16 px title
    return l;
}

// --- the page grid -----------------------------------------------------------
struct Touch7Grid {
    int16_t x, y;
    uint16_t w, h;
    uint8_t cols, rows;
    uint16_t gap;
};

static inline Touch7Grid touch7Grid(int16_t x, int16_t y, uint16_t w, uint16_t h,
                                    uint8_t cols, uint8_t rows, uint16_t gap) {
    Touch7Grid g;
    g.x = x;
    g.y = y;
    g.w = w;
    g.h = h;
    g.cols = (cols > 0) ? cols : 1;
    g.rows = (rows > 0) ? rows : 1;
    g.gap = gap;
    return g;
}

static inline uint16_t touch7CellW(const Touch7Grid& g) {
    const uint32_t gaps = (uint32_t)(g.cols - 1) * g.gap;
    if (g.w <= gaps) return 0;
    return (uint16_t)((g.w - gaps) / g.cols);
}

static inline uint16_t touch7CellH(const Touch7Grid& g) {
    const uint32_t gaps = (uint32_t)(g.rows - 1) * g.gap;
    if (g.h <= gaps) return 0;
    return (uint16_t)((g.h - gaps) / g.rows);
}

// The rectangle of a span of cells. Out-of-grid cells give an empty rectangle;
// a span that runs past the last column/row is clamped to what exists.
static inline Touch7Rect touch7Cell(const Touch7Grid& g, uint8_t col, uint8_t row,
                                    uint8_t span_x, uint8_t span_y) {
    if (col >= g.cols || row >= g.rows) return touch7Rect(0, 0, 0, 0);
    if (span_x == 0) span_x = 1;
    if (span_y == 0) span_y = 1;
    if ((uint16_t)col + span_x > g.cols) span_x = (uint8_t)(g.cols - col);
    if ((uint16_t)row + span_y > g.rows) span_y = (uint8_t)(g.rows - row);
    const uint16_t cw = touch7CellW(g), ch = touch7CellH(g);
    if (!cw || !ch) return touch7Rect(0, 0, 0, 0);
    const int16_t x = (int16_t)(g.x + col * (cw + g.gap));
    const int16_t y = (int16_t)(g.y + row * (ch + g.gap));
    const int16_t w = (int16_t)(span_x * cw + (span_x - 1) * g.gap);
    const int16_t h = (int16_t)(span_y * ch + (span_y - 1) * g.gap);
    return touch7Rect(x, y, w, h);
}

// --- card anatomy -------------------------------------------------------------
// A card is built once and only its parts are repainted, so the parts are
// rectangles the view can keep: icon chip, title (beside the chip), value,
// an optional second line and an optional control strip pinned to the foot.
// The metrics are per kind (below); the page look only decides the grid, so a
// card is independent of where it stands and can be moved between pages.
enum Touch7CardKind : uint8_t {
    TOUCH7_CARD_SMALL = 0,  // one cell: inline icon, one value, optional keys
    TOUCH7_CARD_NORMAL,     // two cells or more: chip, title, value, extra, keys
    TOUCH7_CARD_HERO        // the picture leads: no chip, big value
};

struct Touch7CardMetrics {
    uint16_t pad, icon, gap, title_h, value_h, extra_h, control_h;
};

static inline Touch7CardMetrics touch7CardMetrics(uint8_t kind) {
    Touch7CardMetrics m;
    if (kind == TOUCH7_CARD_SMALL) {
        m.pad = 6;
        m.icon = 16;      // inline, no chip behind it
        m.gap = 4;
        m.title_h = 16;
        m.value_h = 20;
        m.extra_h = 0;
        m.control_h = 26;
    } else if (kind == TOUCH7_CARD_HERO) {
        m.pad = 12;
        m.icon = 0;       // the weather picture is the card's own art
        m.gap = 8;
        m.title_h = 20;
        m.value_h = 48;
        m.extra_h = 18;
        m.control_h = 0;
    } else {
        m.pad = 9;
        m.icon = 42;
        m.gap = 6;
        m.title_h = 16;
        m.value_h = 28;
        m.extra_h = 14;
        m.control_h = 30;
    }
    return m;
}

struct Touch7Card {
    Touch7Rect card;     // the whole cell span
    Touch7Rect art;      // a hero's picture, square at the card's left; empty otherwise
    Touch7Rect icon;     // chip (normal) or inline glyph (small); empty for a hero
    Touch7Rect title;    // beside the icon/art, centred on it by the view
    Touch7Rect value;    // the big number, takes what the other bands leave
    Touch7Rect extra;    // second line (condition, place); may be empty
    Touch7Rect control;  // keys or a slider, pinned to the foot; may be empty
    uint8_t kind;
    bool fits;           // every band got room; false when the card is too short
};

// Lay a card out inside `r`. `with_control` reserves the foot strip; `with_art`
// gives a hero the 100 px picture at its left (a big clock or a sentence does
// not want one). The extra line is dropped first when room runs out, then the
// chip becomes an inline glyph. Nothing ever leaves the card.
static inline Touch7Card touch7Card(const Touch7Rect& r, uint8_t kind, bool with_control,
                                    bool with_art) {
    Touch7Card c;
    c.card = r;
    c.art = c.icon = c.title = c.value = c.extra = c.control = touch7Rect(0, 0, 0, 0);
    c.kind = kind;
    c.fits = false;
    if (touch7Empty(r)) return c;

    const Touch7CardMetrics m = touch7CardMetrics(kind);
    const int x = r.x + m.pad;
    const int w = r.w - 2 * m.pad;
    int top = r.y + m.pad;
    int bottom = touch7Bottom(r) - m.pad;
    if (w <= 0 || bottom <= top) return c;

    if (with_control && m.control_h > 0 && bottom - top >= (int)m.control_h + 12) {
        c.control = touch7Rect((int16_t)x, (int16_t)(bottom - m.control_h), (int16_t)w, m.control_h);
        bottom -= (int)m.control_h + 4;
    }

    // A hero leads with a picture (the 100x100 weather asset at 1:1): the
    // square takes the card's left and the words stand beside it.
    if (kind == TOUCH7_CARD_HERO && with_art) {
        int side = touch7Dp(128);  // 100 px
        if (side > bottom - top) side = bottom - top;
        if (side > w / 2) side = w / 2;
        if (side > 0) c.art = touch7Rect((int16_t)x, (int16_t)top, (int16_t)side, (int16_t)side);
    }
    // The icon row: a chip when there is room for chip + value, else a glyph
    // (the small card never has the room for a chip).
    const bool chip = kind != TOUCH7_CARD_SMALL && m.icon > 0 &&
                      bottom - top >= (int)(m.icon + m.gap + m.value_h);
    const int row_h = chip ? (int)m.icon : (m.icon > 0 ? 16 : (int)m.title_h);
    if (chip) c.icon = touch7Rect((int16_t)x, (int16_t)top, m.icon, m.icon);
    else if (m.icon > 0) c.icon = touch7Rect((int16_t)x, (int16_t)top, 16, 16);
    // The words start after the art, else after the icon.
    const int left = touch7Empty(c.art) ? x : touch7Right(c.art) + m.gap;
    if (x + w - left <= 0) return c;
    const int tx = left + (touch7Empty(c.art) && !touch7Empty(c.icon) ? row_h + m.gap : 0);
    c.title = touch7Rect((int16_t)tx, (int16_t)top, (int16_t)(x + w - tx), (int16_t)row_h);

    int vy = top + row_h + m.gap;
    int rest = bottom - vy;
    if (rest < 8) return c;  // no room for a value: the caller must pick a better kind/size
    const int extra_h = (m.extra_h > 0 && rest >= (int)(m.value_h + m.extra_h + 4)) ? (int)m.extra_h : 0;
    const int value_h = rest - (extra_h ? extra_h + 4 : 0);
    if (value_h < 8) return c;
    const int col_w = x + w - left;
    c.value = touch7Rect((int16_t)left, (int16_t)vy, (int16_t)col_w, (int16_t)value_h);
    if (extra_h)
        c.extra = touch7Rect((int16_t)left, (int16_t)(vy + value_h + 4), (int16_t)col_w, (int16_t)extra_h);
    c.fits = true;
    return c;
}

// --- a section -----------------------------------------------------------------
// A titled block that groups cards on the page grid (the screenshot's "Living
// room" band): a soft panel, one header line with an icon, the title and an
// optional summary at the right end, and the body the cards stand in.
struct Touch7Section {
    Touch7Rect panel;
    Touch7Rect icon;
    Touch7Rect title;
    Touch7Rect summary;
    Touch7Rect header;
    Touch7Rect body;
    bool fits;
};

static inline Touch7Section touch7Section(const Touch7Rect& r, const Touch7Look& l) {
    Touch7Section s;
    s.panel = r;
    s.icon = s.title = s.summary = s.header = s.body = touch7Rect(0, 0, 0, 0);
    s.fits = false;
    if (touch7Empty(r)) return s;

    const int inner_x = r.x + l.pad;
    const int inner_w = r.w - 2 * l.pad;
    const int inner_y = r.y + l.pad;
    const int inner_bottom = touch7Bottom(r) - l.pad;
    if (inner_w <= 0 || inner_bottom - inner_y < 8) return s;

    int header_h = l.section_h;
    if (inner_bottom - inner_y - header_h < (int)l.pad) header_h = (inner_bottom - inner_y) / 2;
    s.header = touch7Rect((int16_t)inner_x, (int16_t)inner_y, (int16_t)inner_w, (int16_t)header_h);
    // The icon and the title live in the header; the summary at its right end.
    // A header squeezed by a small section shrinks its icon rather than
    // letting it hang outside the panel.
    int icon_side = touch7Dp(28);
    if (icon_side > header_h) icon_side = header_h;
    s.icon = touch7Rect((int16_t)inner_x, (int16_t)(inner_y + (header_h - icon_side) / 2), icon_side, icon_side);
    s.title = touch7Rect((int16_t)(inner_x + icon_side + 6), (int16_t)inner_y,
                         (int16_t)(inner_w - icon_side - 6), (int16_t)header_h);
    // A summary only when the header still holds a line of small text.
    if (inner_w > 220) {
        const int sw = 96;
        s.summary = touch7Rect((int16_t)(inner_x + inner_w - sw), (int16_t)inner_y, sw, (int16_t)header_h);
        const int title_w = (int)(s.summary.x - 6) - s.title.x;
        s.title = touch7Rect(s.title.x, s.title.y, (int16_t)title_w, s.title.h);
    }
    const int body_y = inner_y + header_h + 6;
    s.body = touch7Rect((int16_t)inner_x, (int16_t)body_y, (int16_t)inner_w,
                        (int16_t)(inner_bottom - body_y));
    // A body shorter than a small card (16 px) is no body at all.
    s.fits = s.body.h >= 16;
    return s;
}

// --- the three layouts ---------------------------------------------------------
// The pack draws its UI in one of three arrangements (R2 mockups, R3 firmware):
//   A  the four tabs stay; the status bar is the one it always had
//   B  four pages; a top bar with the page name, a page bar with chevrons + dots
//   C  one dashboard: a slim strip, the hero and the clock, cameras, forecast
// Each keeps its own top bar and bar band, so the cards' grid differs by a few
// pixels only. `touch7Swipe()` is the one gesture rule: a horizontal swipe that
// starts in a bar (where no card lives) turns the page, or the layout.
#define TOUCH7_LAYOUT_A 0
#define TOUCH7_LAYOUT_B 1
#define TOUCH7_LAYOUT_C 2
#define TOUCH7_LAYOUT_COUNT 3
// R2's recommendation, and what a fresh or invalid config falls back to.
#define TOUCH7_LAYOUT_DEFAULT TOUCH7_LAYOUT_B

struct Touch7LayoutSpec {
    uint8_t id;
    Touch7Grid grid;     // the cells cards stand on (screen coordinates)
    uint16_t top_h;      // status bar (A) / top bar (B) / strip (C)
    uint16_t bar_y;      // tab bar (A) / page bar (B); 0 when the layout has none
    uint16_t bar_h;
    uint16_t peer_w, peer_h;  // a peer picture, decoded 1:1 (no draw-time scale)
};

static inline bool touch7LayoutValid(uint8_t id) { return id < TOUCH7_LAYOUT_COUNT; }

static inline Touch7LayoutSpec touch7LayoutSpec(uint8_t id) {
    if (!touch7LayoutValid(id)) id = TOUCH7_LAYOUT_DEFAULT;
    Touch7LayoutSpec s;
    s.id = id;
    s.bar_y = 0;
    s.bar_h = 0;
    if (id == TOUCH7_LAYOUT_B) {
        // 46 px top bar, 40 px page bar; the cards keep the same size as A.
        s.grid = touch7Grid(13, 58, 774, 382, 4, 3, 9);
        s.top_h = 46;
        s.bar_y = 440;
        s.bar_h = 40;
        s.peer_w = 280;
        s.peer_h = 157;
    } else if (id == TOUCH7_LAYOUT_C) {
        // 28 px strip, no page bar: four rows of cards down to the glass edge.
        s.grid = touch7Grid(13, 40, 774, 427, 4, 4, 9);
        s.top_h = 28;
        // Two cameras side by side in a 2x2 card, decoded at their own size.
        s.peer_w = 170;
        s.peer_h = 120;
    } else {
        // 32 px status bar, the pack's 64 px tab band at the foot.
        s.grid = touch7Grid(13, 45, 774, 358, 4, 3, 9);
        s.top_h = 32;
        s.bar_y = 416;
        s.bar_h = 64;
        s.peer_w = 280;
        s.peer_h = 157;
    }
    return s;
}

// Peers an arrangement can show: C has two camera slots, A and B four. The
// peers module polls and buffers only these slots (a hidden tile costs PSRAM).
constexpr uint8_t touch7PeerTilesInLayout(uint8_t id) {
    return (id == TOUCH7_LAYOUT_C) ? 2 : 4;
}

// The layout the switch gesture goes to (A -> B -> C -> A); an unknown id
// lands on the default rather than on an arbitrary neighbour.
static inline uint8_t touch7NextLayout(uint8_t id) {
    if (!touch7LayoutValid(id)) return TOUCH7_LAYOUT_DEFAULT;
    return (uint8_t)((id + 1) % TOUCH7_LAYOUT_COUNT);
}

// A horizontal swipe that starts in a bar and ends 60 px or more away within
// 0.9 s: -1 previous, +1 next, 0 not a swipe. Cards, sliders and keys never
// live in the bars, so this cannot steal a tap or a drag.
static inline int8_t touch7Swipe(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                                 uint32_t dt_ms, const Touch7LayoutSpec& s) {
    if (dt_ms > 900) return 0;
    int dx = (int)x1 - (int)x0;
    int dy = (int)y1 - (int)y0;
    const int adx = (dx < 0) ? -dx : dx;
    const int ady = (dy < 0) ? -dy : dy;
    if (adx < 60 || ady > 40 || adx < ady * 2) return 0;
    const bool in_top = y0 >= 0 && y0 < (int)s.top_h;
    const bool in_bar = s.bar_h != 0 && y0 >= (int)s.bar_y && y0 < (int)(s.bar_y + s.bar_h);
    if (!in_top && !in_bar) return 0;
    return (dx < 0) ? 1 : -1;
}
