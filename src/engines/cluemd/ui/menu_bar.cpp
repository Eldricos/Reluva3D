// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/menu_bar.h"

#include "engines/cluemd/ui/stage.h"

#include <algorithm>
#include <string>

namespace reluva::cluemd {

namespace {

constexpr uint8_t kTitleColour = 15;
constexpr uint8_t kItemColour = 4;
constexpr uint8_t kDisabledColour = 6;
constexpr char kTick = '/'; // what CHARSET has for it
constexpr int kFirstItemRow = 2;
constexpr int kTitleHeight = 7; // what can be clicked of it

} // namespace

MenuBar::MenuBar(const std::vector<Menu> &menus) : _menus(menus) {
}

// Where its title is clicked and its items come: past the space each title
// starts with (0ca8:0939).
int MenuBar::firstColumn(int menu) const {
    int column = 1;
    for (int i = 1; i < menu; ++i)
        column += int(_menus[size_t(i) - 1].title.size()) + 2;
    return column;
}

void MenuBar::draw(Canvas &canvas) const {
    for (int menu = 1; menu <= int(_menus.size()); ++menu)
        canvas.write(firstColumn(menu) - 1, 0, kTitleColour, _menus[size_t(menu) - 1].title);
}

int MenuBar::menuAt(Point pixel) const {
    for (int menu = 1; menu <= int(_menus.size()); ++menu) {
        const int left = firstColumn(menu);
        const int right = left + int(_menus[size_t(menu) - 1].title.size());
        if (Rect(left * kLetterSize, 0, right * kLetterSize, kTitleHeight).contains(pixel))
            return menu;
    }
    return 0;
}

// A line between two items can't be chosen.
bool MenuBar::canChoose(int menu, int item) const {
    const std::string &text = _menus[size_t(menu) - 1].items[size_t(item) - 1];
    return !text.starts_with('-') && !text.starts_with(' ') && !state(Command(menu * 100 + item)).disabled;
}

void MenuBar::drawMenu(Canvas &canvas, int menu, const Cells &box, int chosen) const {
    canvas.clear(box);
    canvas.frame(box, Frame::kWindow, kItemColour);
    const std::vector<std::string> &items = _menus[size_t(menu) - 1].items;
    for (int item = 1; item <= int(items.size()); ++item) {
        const int row = box.top + item - 1;
        canvas.write(box.left, row, canChoose(menu, item) ? kItemColour : kDisabledColour, items[size_t(item) - 1]);
        if (state(Command(menu * 100 + item)).ticked)
            canvas.write(box.right - 1, row, kItemColour, {&kTick, 1});
        if (item == chosen)
            canvas.invert({box.left, row, box.right, row + 1});
    }
}

Command MenuBar::choose(Stage &stage, int menu) const {
    const std::vector<std::string> &items = _menus[size_t(menu) - 1].items;
    size_t widest = 0;
    for (const std::string &item : items)
        widest = std::max(widest, item.size());
    const int left = firstColumn(menu);
    const Cells box(left, kFirstItemRow, left + int(widest), kFirstItemRow + int(items.size()));

    const auto itemAt = [&](Point pixel) {
        const int item = pixel.y / kLetterSize - box.top + 1;
        return box.pixels().contains(pixel) && canChoose(menu, item) ? item : 0;
    };

    const Surface behind = stage.canvas().surface();
    Input input;
    while (input.kind != Input::Kind::kRelease && input.kind != Input::Kind::kLeave) {
        drawMenu(stage.canvas(), menu, box, itemAt(stage.pointer()));
        input = stage.next();
    }
    const int chosen = input.kind == Input::Kind::kRelease ? itemAt(stage.pointer()) : 0;
    stage.canvas().picture(behind, 0, 0);
    return chosen ? Command(menu * 100 + chosen) : Command::kNone;
}

} // namespace reluva::cluemd
