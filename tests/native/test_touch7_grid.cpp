// test_touch7_grid.cpp — TouchMeteo-7 layout model tests (host doctest).
// Covers touch7_grid.h: density scaling, the page grid and spans, the card
// anatomy of each kind (small / normal / hero) and the section header/body.
// Compiles the PRODUCTION header: no Arduino, LVGL or heap.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "../../chatgpt/src/touch7_grid.h"

namespace {

// The pack's glass: 800x480 at 133 dpi.
const Touch7Look kLook = touch7Look();

}  // namespace

TEST_CASE("density: a size drawn at 170 dpi lands on the 133 dpi glass") {
    CHECK(touch7Dp(16) == 13);
    CHECK(touch7Dp(12) == 9);
    CHECK(touch7Dp(22) == 17);
    CHECK(touch7Dp(54) == 42);
    // Never more pixels than at the design density, and never zero.
    for (uint16_t v = 1; v <= 200; v++) {
        REQUIRE(touch7Dp(v) <= v);
        REQUIRE(touch7Dp(v) >= 1);
    }
    CHECK(touch7Dp(1) == 1);
}

TEST_CASE("look tokens are the scaled values the mockups and R3 share") {
    CHECK(kLook.margin == 13);
    CHECK(kLook.gap == 9);
    CHECK(kLook.radius == 17);
    CHECK(kLook.pad == 9);
    CHECK(kLook.icon == 42);
    CHECK(kLook.section_h == 32);
}

TEST_CASE("page grid: four columns by three rows inside the bars") {
    // Layout A's content area: 800 - 2*13 wide, 480 - 32 (status) - 64 (tabs).
    const Touch7Grid g = touch7Grid(kLook.margin, 32, 800 - 2 * kLook.margin, 384 - 2 * kLook.margin,
                                    4, 3, kLook.gap);
    CHECK(touch7CellW(g) == 186);   // (774 - 3*9) / 4
    CHECK(touch7CellH(g) == (384 - 26 - 18) / 3);

    const Touch7Rect c00 = touch7Cell(g, 0, 0, 1, 1);
    CHECK(c00.x == kLook.margin);
    CHECK(c00.y == 32);
    CHECK(c00.w == touch7CellW(g));
    CHECK(c00.h == touch7CellH(g));

    // A one-cell step is the cell plus one gap.
    const Touch7Rect c10 = touch7Cell(g, 1, 0, 1, 1);
    CHECK(c10.x == c00.x + c00.w + kLook.gap);

    // The last cell still ends inside the grid (integer division leaves a
    // couple of pixels at the right edge, by design).
    const Touch7Rect cLast = touch7Cell(g, 3, 2, 1, 1);
    CHECK(touch7Right(cLast) <= g.x + g.w);
    CHECK(touch7Bottom(cLast) <= g.y + g.h);
}

TEST_CASE("spans take the gaps with them, and are clamped to the grid") {
    const Touch7Grid g = touch7Grid(0, 0, 800, 480, 4, 4, 9);
    const uint16_t cw = touch7CellW(g), ch = touch7CellH(g);

    const Touch7Rect hero = touch7Cell(g, 0, 0, 2, 2);
    CHECK(hero.w == 2 * cw + 9);
    CHECK(hero.h == 2 * ch + 9);

    const Touch7Rect wide = touch7Cell(g, 2, 3, 2, 1);
    CHECK(wide.x == 2 * (cw + 9));
    CHECK(wide.w == 2 * cw + 9);

    // A span that runs past the edge is clamped, not wrapped.
    const Touch7Rect clamp = touch7Cell(g, 3, 3, 5, 5);
    CHECK(clamp.w == cw);
    CHECK(clamp.h == ch);
    CHECK(touch7Right(clamp) <= 800);

    // Off-grid cells are empty.
    CHECK(touch7Empty(touch7Cell(g, 4, 0, 1, 1)));
    CHECK(touch7Empty(touch7Cell(g, 0, 4, 1, 1)));
    // A degenerate grid is empty, not a division by zero.
    CHECK(touch7Empty(touch7Cell(touch7Grid(0, 0, 0, 0, 4, 4, 9), 0, 0, 1, 1)));
}

TEST_CASE("card: a small one-cell card carries icon, title, value and keys") {
    const Touch7Rect cell = touch7Cell(touch7Grid(13, 32, 774, 358, 4, 3, 9), 0, 0, 1, 1);
    const Touch7Card c = touch7Card(cell, TOUCH7_CARD_SMALL, true, false);
    REQUIRE(c.fits);
    CHECK(c.kind == TOUCH7_CARD_SMALL);
    // Inline glyph, 16 px, no chip.
    CHECK(c.icon.w == 16);
    CHECK(c.icon.h == 16);
    CHECK(c.title.x == c.icon.x + c.icon.w + 4);
    // The keys are pinned to the foot, inside the padding.
    CHECK(touch7Bottom(c.control) == touch7Bottom(cell) - 6);
    CHECK(c.control.h == 26);
    // Value sits under the icon row and above the keys.
    CHECK(c.value.y >= touch7Bottom(c.icon));
    CHECK(touch7Bottom(c.value) <= c.control.y);
    // No extra line on a small card.
    CHECK(touch7Empty(c.extra));
    // Every part stays inside the card.
    CHECK(touch7Contains(cell, c.icon));
    CHECK(touch7Contains(cell, c.title));
    CHECK(touch7Contains(cell, c.value));
    CHECK(touch7Contains(cell, c.control));
}

TEST_CASE("card: a two-cell card uses the chip and a second line") {
    const Touch7Rect cell = touch7Cell(touch7Grid(13, 46, 774, 380, 4, 3, 9), 0, 0, 2, 2);
    const Touch7Card c = touch7Card(cell, TOUCH7_CARD_NORMAL, true, false);
    REQUIRE(c.fits);
    CHECK(c.icon.w == 42);   // the chip
    CHECK(c.icon.h == 42);
    CHECK(!touch7Empty(c.extra));
    CHECK(c.extra.y > c.value.y);
    CHECK(touch7Bottom(c.extra) <= c.control.y);
    CHECK(touch7Bottom(c.control) == touch7Bottom(cell) - 9);
    CHECK(touch7Contains(cell, c.extra));
}

TEST_CASE("card: the hero leads with the picture, the words beside it") {
    const Touch7Card c = touch7Card(touch7Rect(13, 46, 774, 211), TOUCH7_CARD_HERO, false, true);
    REQUIRE(c.fits);
    CHECK(touch7Empty(c.icon));      // no chip: the picture is the card's own art
    CHECK(!touch7Empty(c.art));
    CHECK(c.art.w == c.art.h);       // square
    CHECK(c.art.w == 100);           // the weather asset at 1:1 (touch7Dp(128))
    CHECK(c.title.x == touch7Right(c.art) + 8);
    CHECK(c.title.h == 20);
    CHECK(c.value.x == touch7Right(c.art) + 8);
    CHECK(c.value.h > 100);          // the big number takes the middle
    CHECK(touch7Empty(c.control));
    CHECK(touch7Contains(c.card, c.art));
    CHECK(touch7Contains(c.card, c.value));
    CHECK(touch7Contains(c.card, c.extra));

    // A hero too narrow for both keeps the picture inside the card.
    const Touch7Card narrow = touch7Card(touch7Rect(0, 0, 60, 200), TOUCH7_CARD_HERO, false, true);
    CHECK(narrow.art.w <= 30);       // clamped to half the card
    CHECK(touch7Contains(narrow.card, narrow.art));
}

TEST_CASE("card: a hero without art keeps the whole width for the words") {
    const Touch7Card c = touch7Card(touch7Rect(300, 46, 360, 140), TOUCH7_CARD_HERO, false, false);
    REQUIRE(c.fits);
    CHECK(touch7Empty(c.art));
    CHECK(c.value.x == c.card.x + 12);
    CHECK(c.value.w == c.card.w - 24);
}

TEST_CASE("card: only a hero has art") {
    const Touch7Card n = touch7Card(touch7Rect(13, 46, 381, 235), TOUCH7_CARD_NORMAL, false, false);
    REQUIRE(n.fits);
    CHECK(touch7Empty(n.art));
}

TEST_CASE("card: a card too short reports that it does not fit") {
    // 186x60 cannot hold a chip, a value and a key strip.
    const Touch7Card c = touch7Card(touch7Rect(0, 0, 186, 60), TOUCH7_CARD_NORMAL, true, false);
    CHECK(!c.fits);
    // Whatever it did lay out still stays inside the card.
    CHECK(touch7Contains(c.card, c.icon));
    CHECK(touch7Contains(c.card, c.title));
    CHECK(touch7Contains(c.card, c.value));
    CHECK(touch7Contains(c.card, c.control));

    // No room at all is not a crash.
    const Touch7Card none = touch7Card(touch7Rect(0, 0, 0, 0), TOUCH7_CARD_NORMAL, true, false);
    CHECK(!none.fits);
    CHECK(touch7Empty(none.value));
}

TEST_CASE("section: header with icon, title and summary over a body") {
    const Touch7Section s = touch7Section(touch7Rect(13, 46, 774, 241), kLook);
    REQUIRE(s.fits);
    CHECK(touch7Contains(s.panel, s.header));
    CHECK(touch7Contains(s.panel, s.body));
    CHECK(s.body.y >= touch7Bottom(s.header));
    CHECK(!touch7Empty(s.summary));      // wide enough for a summary
    CHECK(touch7Right(s.summary) <= touch7Right(s.header));
    CHECK(touch7Right(s.title) <= s.summary.x);
    // The header icon is square and inside the header band.
    CHECK(s.icon.w == s.icon.h);
    CHECK(touch7Contains(s.header, s.icon));
}

TEST_CASE("section: a narrow block drops the summary, a tiny one still fits inside") {
    const Touch7Section narrow = touch7Section(touch7Rect(0, 0, 200, 120), kLook);
    CHECK(narrow.fits);
    CHECK(touch7Empty(narrow.summary));
    CHECK(!touch7Empty(narrow.title));

    const Touch7Section tiny = touch7Section(touch7Rect(0, 0, 100, 40), kLook);
    CHECK(!tiny.fits);                   // no usable body
    CHECK(touch7Contains(tiny.panel, tiny.header));
    CHECK(touch7Contains(tiny.panel, tiny.body));  // even when empty
    CHECK(touch7Contains(tiny.header, tiny.icon));
}

TEST_CASE("layouts: A and B keep the card size, C gains a row") {
    const Touch7LayoutSpec a = touch7LayoutSpec(TOUCH7_LAYOUT_A);
    CHECK(a.top_h == 32);
    CHECK(a.bar_y == 416);
    CHECK(a.bar_h == 64);
    CHECK(a.grid.cols == 4);
    CHECK(a.grid.rows == 3);
    CHECK(touch7CellW(a.grid) == 186);
    CHECK(touch7CellH(a.grid) == 113);
    CHECK(a.peer_w == 280);
    CHECK(a.peer_h == 157);

    const Touch7LayoutSpec b = touch7LayoutSpec(TOUCH7_LAYOUT_B);
    CHECK(b.top_h == 46);
    CHECK(b.bar_y == 440);
    CHECK(b.bar_h == 40);
    CHECK(b.grid.rows == 3);
    CHECK(touch7CellW(b.grid) == 186);
    CHECK(touch7CellH(b.grid) == 121);   // the page bars cost 8 px, no more
    CHECK(b.peer_w == 280);
    CHECK(b.peer_h == 157);

    const Touch7LayoutSpec c = touch7LayoutSpec(TOUCH7_LAYOUT_C);
    CHECK(c.top_h == 28);
    CHECK(c.bar_h == 0);                 // no page bar
    CHECK(c.grid.rows == 4);
    CHECK(touch7CellH(c.grid) == 100);
    CHECK(c.peer_w == 170);
    CHECK(c.peer_h == 120);

    // Every layout's grid stays inside the glass, above its bar.
    for (uint8_t id = 0; id < TOUCH7_LAYOUT_COUNT; id++) {
        const Touch7LayoutSpec s = touch7LayoutSpec(id);
        CHECK(s.grid.y >= s.top_h);
        const Touch7Rect last = touch7Cell(s.grid, s.grid.cols - 1, s.grid.rows - 1, 1, 1);
        CHECK(touch7Bottom(last) <= 480);
        if (s.bar_h) CHECK(touch7Bottom(last) <= s.bar_y);
    }
}

TEST_CASE("layout switch cycles A, B, C and survives a bad value") {
    CHECK(touch7NextLayout(TOUCH7_LAYOUT_A) == TOUCH7_LAYOUT_B);
    CHECK(touch7NextLayout(TOUCH7_LAYOUT_B) == TOUCH7_LAYOUT_C);
    CHECK(touch7NextLayout(TOUCH7_LAYOUT_C) == TOUCH7_LAYOUT_A);
    CHECK(touch7NextLayout(200) == TOUCH7_LAYOUT_DEFAULT);   // never out of range
    CHECK(touch7LayoutSpec(200).id == TOUCH7_LAYOUT_DEFAULT);
    CHECK(touch7LayoutValid(TOUCH7_LAYOUT_C));
    CHECK(!touch7LayoutValid(TOUCH7_LAYOUT_COUNT));
}

TEST_CASE("the default arrangement is B, the one R2 recommended") {
    CHECK(TOUCH7_LAYOUT_DEFAULT == TOUCH7_LAYOUT_B);
    const Touch7LayoutSpec d = touch7LayoutSpec(TOUCH7_LAYOUT_DEFAULT);
    CHECK(d.id == TOUCH7_LAYOUT_B);
    CHECK(d.top_h == 46);
    CHECK(d.bar_h == 40);
    CHECK(d.grid.rows == 3);
    // A fresh device boots into the pages, not into the tabs.
    CHECK(touch7LayoutSpec(255).id == TOUCH7_LAYOUT_B);
}

TEST_CASE("swipe: a quick horizontal drag in a bar, nothing else") {
    const Touch7LayoutSpec b = touch7LayoutSpec(TOUCH7_LAYOUT_B);

    // Left in the top bar = next page, right = previous.
    CHECK(touch7Swipe(600, 20, 400, 24, 300, b) == 1);
    CHECK(touch7Swipe(200, 20, 400, 16, 300, b) == -1);
    // The page bar works the same way.
    CHECK(touch7Swipe(600, 455, 420, 458, 250, b) == 1);

    // A drag on a card (not a bar) never turns the page.
    CHECK(touch7Swipe(600, 200, 400, 204, 300, b) == 0);
    // A tap, a vertical drag, a slow drag and a short drag are not swipes.
    CHECK(touch7Swipe(400, 455, 420, 455, 200, b) == 0);
    CHECK(touch7Swipe(400, 455, 404, 380, 200, b) == 0);
    CHECK(touch7Swipe(600, 455, 400, 455, 1200, b) == 0);
    CHECK(touch7Swipe(400, 455, 440, 455, 200, b) == 0);

    // In C there is no page bar, but the strip still takes the gesture.
    const Touch7LayoutSpec c = touch7LayoutSpec(TOUCH7_LAYOUT_C);
    CHECK(touch7Swipe(600, 10, 460, 12, 300, c) == 1);
    CHECK(touch7Swipe(600, 455, 460, 456, 300, c) == 0);   // nothing at the foot
}

TEST_CASE("peer slots: C shows two cameras, A and B show four") {
    CHECK(touch7PeerTilesInLayout(TOUCH7_LAYOUT_A) == 4);
    CHECK(touch7PeerTilesInLayout(TOUCH7_LAYOUT_B) == 4);
    CHECK(touch7PeerTilesInLayout(TOUCH7_LAYOUT_C) == 2);
    // An unknown id behaves like the default (four slots), never like zero.
    CHECK(touch7PeerTilesInLayout(200) == 4);
}
