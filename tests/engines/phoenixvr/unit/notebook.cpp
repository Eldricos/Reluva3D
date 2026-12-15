// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the notebook's entries, how they're written,
// and its pages, newest first.

#include "engines/phoenixvr/game/notebook.h"

#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

// A font of the game's cells, 8 x 14, from '!' to 255, each cell's top left pixel inked.
Font font() {
    Font f;
    f.cellWidth = 8;
    f.cellHeight = 14;
    const int cells = 255 - 33 + 1;
    f.picture = image::Image{4 * 8, (cells + 3) / 4 * 14, {}};
    f.picture.rgba.assign(size_t(f.picture.w) * size_t(f.picture.h) * 4, 0);
    for (int c = 0; c < cells; c++) {
        uint8_t *p = f.picture.pixel(c % 4 * 8, c / 4 * 14);
        p[0] = p[1] = p[2] = p[3] = 255;
    }
    return f;
}

std::tm newYear() {
    std::tm t{};
    t.tm_year = 100;
    t.tm_mday = 1;
    return t;
}

image::Image page() {
    return image::Image{Notebook::kWidth, Notebook::kHeight,
                        std::vector<uint8_t>(size_t(Notebook::kWidth) * Notebook::kHeight * 4)};
}

void testEntries() {
    Notebook n;
    CHECK(n.add(3, newYear()) && !n.add(3, newYear()) && n.add(0, newYear()));
    CHECK(n.entries().size() == 2 && n.entries()[0].message == 3);
    std::tm t{};
    t.tm_year = 126;
    t.tm_mon = 11;
    t.tm_mday = 15;
    t.tm_hour = 9;
    t.tm_min = 5;
    const std::vector<Message> messages = {{"first", 0}, {"second", 0}};
    CHECK(notebookLine({1, t}, messages) == "[12/15/2026 9:5] second");
    CHECK(notebookLine({7, t}, messages) == "[12/15/2026 9:5] "); // a number past the list
    n.clear();
    CHECK(n.entries().empty());
}

void testPages() {
    const Font f = font();
    const std::vector<Message> messages = {{"x", 0}, {"aaaaaaaaa bbbbbbbbbbbbbbbbbbbbbbb cccccccccccccccccccccc", 0}};
    // 30 entries of a line each: 27 end before the last line; the 28th, ending on it, goes over.
    Notebook n;
    for (int i = 0; i < 30; i++)
        n.add(i == 0 ? 0 : 100 + i, newYear());
    image::Image p = page();
    CHECK(drawNotebookPage(p, f, n, messages, 0) == 27);
    CHECK(p.pixel(0, 0)[3] == 255 && p.pixel(0, 27 * 14)[3] == 255); // drawn cut off all the same
    CHECK(!n.previous() && n.next(27) && n.page() == 1 && n.start() == 27);
    p = page();
    CHECK(drawNotebookPage(p, f, n, messages, n.start()) == 30 && !n.next(30));
    // Where a page starts stays, though more come in.
    n.add(1, newYear());
    CHECK(n.previous() && n.page() == 0 && n.next(27) && n.start() == 27);

    // Newest first: the three-line one at the top, then 24 more before the last line.
    Notebook m;
    for (int i = 0; i < 26; i++)
        m.add(10 + i, newYear());
    m.add(1, newYear());
    p = page();
    CHECK(drawNotebookPage(p, f, m, messages, 0) == 25);
    CHECK(p.pixel(0, 2 * 14)[3] == 255 && p.pixel(0, 3 * 14)[3] == 255);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.notebook",
                                        {
                                            {"entries", [](const std::filesystem::path &) { testEntries(); }},
                                            {"pages", [](const std::filesystem::path &) { testPages(); }},
                                        });
