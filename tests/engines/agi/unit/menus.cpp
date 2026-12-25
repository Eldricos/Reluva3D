// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: the menus, opened over a picture.

#include "engines/agi/game/menus.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

constexpr uint8_t kBlack = 0;
constexpr uint8_t kWhite = 15;

/** Two menus and one of no items; an item that can't be chosen first. */
Menus someMenus() {
    Menus menus;
    menus.addMenu(" One ");
    menus.addItem("First ", 1);
    menus.addItem("Second", 2);
    menus.addItem("Third ", 3);
    menus.addMenu(" Empty ");
    menus.addMenu(" Two ");
    menus.addItem("Fourth", 4);
    menus.close();
    menus.addItem("Late", 5);
    return menus;
}

/** What is chosen by going some ways and pressing a key; waiting for more ends it. */
std::optional<uint8_t> chosenBy(Menus &menus, const std::vector<uint8_t> &directions, uint16_t key) {
    Screen screen;
    Canvas canvas;
    InputQueue input;
    for (const uint8_t direction : directions)
        input.addDirection(direction);
    if (key != 0)
        input.addKey(key);
    return menus.choose(screen, canvas, input, [] { return false; });
}

void testChoosing() {
    Menus menus = someMenus();
    CHECK(chosenBy(menus, {}, pckey::kEnter) == 1);
    CHECK(chosenBy(menus, {5}, pckey::kEnter) == 2);
    // Where it was is kept; it goes round at the end, and to the first and the last at once.
    CHECK(chosenBy(menus, {5, 5}, pckey::kEnter) == 1);
    CHECK(chosenBy(menus, {1}, pckey::kEnter) == 3);
    CHECK(chosenBy(menus, {2}, pckey::kEnter) == 1);
    CHECK(chosenBy(menus, {4}, pckey::kEnter) == 3);
    // The menu without items isn't there.
    CHECK(chosenBy(menus, {3}, pckey::kEnter) == 4);
    CHECK(chosenBy(menus, {3}, pckey::kEnter) == 3);
    CHECK(chosenBy(menus, {6}, pckey::kEnter) == 4);
    CHECK(chosenBy(menus, {8}, pckey::kEscape) == std::nullopt);
    CHECK(chosenBy(menus, {}, 0) == std::nullopt);
    Menus none;
    CHECK(chosenBy(none, {}, pckey::kEnter) == std::nullopt);
}

void testDisabled() {
    Menus menus = someMenus();
    menus.enable(1, false);
    CHECK(chosenBy(menus, {}, pckey::kEnter) == std::nullopt);
    menus.enable(1, true);
    CHECK(chosenBy(menus, {}, pckey::kEnter) == 1);
}

void testScreen() {
    Menus menus = someMenus();
    Screen screen;
    Canvas canvas;
    screen.setPictureRow(1);
    screen.showPicture(canvas);
    screen.setTextColours(kWhite, kBlack);
    const std::vector<uint8_t> before = screen.surface().pixels;
    InputQueue input;
    std::vector<uint8_t> during;
    menus.choose(screen, canvas, input, [&] {
        during = screen.surface().pixels;
        return false;
    });
    const auto pixel = [&](int x, int y) { return during[size_t(y) * kScreenWidth + size_t(x)]; };
    // The bar, the open menu's name on it turned to white on black, and its box under it.
    CHECK(pixel(300, 4) == kWhite && pixel(8, 0) == kBlack && pixel(60, 0) == kWhite);
    CHECK(pixel(48, 16) == kBlack && pixel(8, 31) == kWhite && pixel(1, 20) == kWhite);
    // The box is gone after; the bar is the caller's.
    const std::vector<uint8_t> &after = screen.surface().pixels;
    CHECK(std::equal(after.begin() + ptrdiff_t(8) * kScreenWidth, after.end(),
                     before.begin() + ptrdiff_t(8) * kScreenWidth));
    CHECK(screen.textColours().foreground == kWhite && screen.textColours().background == kBlack);
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.menus",
                                        {
                                            {"choosing", [](const std::filesystem::path &) { testChoosing(); }},
                                            {"disabled", [](const std::filesystem::path &) { testDisabled(); }},
                                            {"screen", [](const std::filesystem::path &) { testScreen(); }},
                                        });
