// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/menus/briefing_menu.h"

#include "engines/jedi/formats/archives.h"

#include <algorithm>
#include <string>

namespace reluva::jedi {

namespace {

constexpr size_t kParts = 16;
constexpr size_t kTextPlace = 1; // also what's drawn around the text

// The buttons; the difficulties' three are in Difficulty's order.
constexpr int kAccept = 200;
constexpr int kUp = 210;
constexpr int kDown = 220;
constexpr int kCancel = 230;
constexpr int kEasy = 240;
constexpr int kMedium = 250;
constexpr int kHard = 260;
constexpr int kDifficultyStep = 10;

constexpr int kLine = 12;
constexpr int kPage = 120;
// The rows of text the original takes to be seen when it works out how far
// it can be scrolled; there are 26 more.
constexpr int kSeen = 130;

} // namespace

Error BriefingPictures::open(const GameFiles &files, const Briefing &briefing, std::string_view level) {
    LfdArchive archive;
    const auto *path = files.findLfd(briefing.archive);
    if (!path)
        return Error::fail(briefing.archive + " isn't there");
    if (Error err = archive.open(*path))
        return err;
    const auto read = [&archive](const std::string &name, auto parse, auto &out) {
        std::vector<uint8_t> data;
        Error err = archive.read(name, data);
        if (!err)
            err = parse(data, out);
        return err ? Error::fail(name + ": " + err.message) : err;
    };
    if (Error err = read(briefing.background + ".ANIM", parseAnimation, parts))
        return err;
    if (parts.size() < kParts)
        return Error::fail(briefing.background + ".ANIM: some of its pictures are missing");
    if (Error err = read(briefing.palette + ".PLTT", parsePartialPalette, colors))
        return err;
    return read(std::string(level) + ".DELT", parseDelta, text);
}

// 0x946d5
BriefingMenu::BriefingMenu(MenuScreen &screen, const BriefingPictures &pictures, Difficulty difficulty)
    : Menu(screen, pictures.parts, nullptr), _briefing(pictures), _difficulty(difficulty) {
    _buttons = {{.number = kAccept, .up = 3, .down = 2},
                {.number = kUp, .up = 5, .down = 4, .scrolls = true},
                {.number = kDown, .up = 7, .down = 6, .scrolls = true},
                {.number = kCancel, .up = 9, .down = 8},
                {.number = kEasy, .up = 11, .down = 10},
                {.number = kMedium, .up = 13, .down = 12},
                {.number = kHard, .up = 15, .down = 14}};
    const int unseen = _briefing.text.bottom - _briefing.text.top + 1 - kSeen;
    _mostScrolled = std::max(unseen + kLine - unseen % kLine, 0);
}

void BriefingMenu::draw(Canvas &canvas) const {
    const Delta &place = pictures()[kTextPlace];
    const Delta &text = _briefing.text;
    // In the middle across, if it isn't as wide.
    const int x = place.left + (place.right - place.left - (text.right - text.left)) / 2 - text.left;
    canvas.draw(pictures().front());
    Canvas whole = canvas;
    whole.draw(text, x, place.top - text.top - _scrolled);
    canvas.copy(whole, {place.left, place.top, place.right + 1, place.bottom + 1});
    canvas.draw(place);
    drawButtons(canvas);
}

bool BriefingMenu::looksDown(const MenuButton &button) const {
    return Menu::looksDown(button) || button.number == kEasy + int(_difficulty) * kDifficultyStep;
}

void BriefingMenu::act(int button) {
    switch (button) {
    case kAccept:
        end(1);
        break;
    case kCancel:
        end(0);
        break;
    case kUp:
        scroll(-kLine);
        break;
    case kDown:
        scroll(kLine);
        break;
    default:
        _difficulty = Difficulty((button - kEasy) / kDifficultyStep);
        break;
    }
}

// 0x949f3
bool BriefingMenu::pressKey(uint32_t key, uint16_t /*mods*/) {
    if (key == key::kUp || key == key::kDown)
        pressBriefly(button(key == key::kUp ? kUp : kDown));
    else if (key == key::kPageUp || key == key::kPageDown)
        scroll(key == key::kPageUp ? -kPage : kPage);
    else
        return false;
    return true;
}

void BriefingMenu::scroll(int by) {
    _scrolled = std::clamp(_scrolled + by, 0, _mostScrolled);
}

} // namespace reluva::jedi
