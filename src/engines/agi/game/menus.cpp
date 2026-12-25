// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/game/menus.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr int kBarRow = 0;
constexpr int kFirstItemRow = 2;
constexpr int kRightColumn = 39; // where the items end that are too long to start under their menu
constexpr int kBlack = 0;
constexpr int kWhite = 15;

// What the keys' directions do in the menus.
enum Direction : uint8_t { kUp = 1, kPageUp, kRight, kPageDown, kDown, kEnd, kLeft, kHome };

} // namespace

void Menus::addMenu(const std::string &title) {
    if (_closed)
        return;
    const int column = _menus.empty() ? 1 : _menus.back().column + int(_menus.back().title.size()) + 1;
    _menus.push_back({title, column, column, {}});
}

void Menus::addItem(const std::string &text, uint8_t controller) {
    if (_closed || _menus.empty())
        return;
    Menu &menu = _menus.back();
    // The first item places them all (0x9152).
    const int length = int(text.size());
    if (menu.items.empty() && menu.column + length >= kRightColumn)
        menu.itemColumn = kRightColumn - length;
    menu.items.push_back({text, controller});
}

void Menus::close() {
    _closed = true;
    std::erase_if(_menus, [](const Menu &menu) { return menu.items.empty(); });
}

void Menus::enable(uint8_t controller, bool on) {
    for (Menu &menu : _menus)
        for (Item &item : menu.items)
            if (item.controller == controller)
                item.enabled = on;
}

void Menus::write(Screen &screen, int row, int column, const Item &item, bool chosen) {
    screen.setTextColours(chosen ? kWhite : kBlack, chosen ? kBlack : kWhite);
    if (item.enabled)
        screen.write(row, column, item.text);
    else
        screen.writeFaint(row, column, item.text);
}

// 0x947c
void Menus::open(Screen &screen) const {
    const Menu &menu = _menus[_open];
    write(screen, kBarRow, menu.column, {menu.title}, true);
    screen.drawBox({menu.itemColumn - 1, kFirstItemRow - 1, menu.itemColumn + int(menu.items.front().text.size()) + 1,
                    kFirstItemRow + int(menu.items.size()) + 1});
    for (size_t i = 0; i < menu.items.size(); ++i)
        write(screen, kFirstItemRow + int(i), menu.itemColumn, menu.items[i], i == menu.chosen);
}

// 0x94ce
void Menus::shut(Screen &screen, const Canvas &canvas) const {
    const Menu &menu = _menus[_open];
    write(screen, kBarRow, menu.column, {menu.title}, false);
    screen.eraseBox({menu.itemColumn - 1, kFirstItemRow - 1, menu.itemColumn + int(menu.items.front().text.size()) + 1,
                     kFirstItemRow + int(menu.items.size()) + 1},
                    canvas);
}

void Menus::moveItem(Screen &screen, uint8_t direction) {
    Menu &menu = _menus[_open];
    const auto writeChosen = [&](bool chosen) {
        write(screen, kFirstItemRow + int(menu.chosen), menu.itemColumn, menu.items[menu.chosen], chosen);
    };
    writeChosen(false);
    const size_t last = menu.items.size() - 1;
    if (direction == kUp)
        menu.chosen = menu.chosen > 0 ? menu.chosen - 1 : last;
    else if (direction == kDown)
        menu.chosen = menu.chosen < last ? menu.chosen + 1 : 0;
    else
        menu.chosen = direction == kPageUp ? 0 : last;
    writeChosen(true);
}

void Menus::moveMenu(Screen &screen, const Canvas &canvas, uint8_t direction) {
    shut(screen, canvas);
    const size_t last = _menus.size() - 1;
    if (direction == kLeft)
        _open = _open > 0 ? _open - 1 : last;
    else if (direction == kRight)
        _open = _open < last ? _open + 1 : 0;
    else
        _open = direction == kHome ? 0 : last;
    open(screen);
}

// 0x92f6
std::optional<uint8_t> Menus::choose(Screen &screen, const Canvas &canvas, InputQueue &input, const WaitForTick &wait) {
    if (_menus.empty())
        return std::nullopt;
    const TextColours colours = screen.textColours();
    screen.clearCells(kBarRow, 0, kBarRow, kTextColumns - 1, kWhite);
    for (const Menu &menu : _menus)
        write(screen, kBarRow, menu.column, {menu.title}, false);
    open(screen);
    std::optional<uint8_t> chosen;
    for (bool choosing = true; choosing;) {
        const std::optional<InputEvent> event = input.take();
        if (!event) {
            choosing = wait();
        } else if (event->kind == InputEvent::Kind::kKey) {
            const Menu &menu = _menus[_open];
            const Item &item = menu.items[menu.chosen];
            if (event->value == pckey::kEnter && item.enabled)
                chosen = item.controller;
            choosing = !chosen && event->value != pckey::kEscape;
        } else if (event->kind == InputEvent::Kind::kDirection) {
            const auto direction = uint8_t(event->value);
            if (direction == kUp || direction == kDown || direction == kPageUp || direction == kPageDown)
                moveItem(screen, direction);
            else if (direction != 0)
                moveMenu(screen, canvas, direction);
        }
    }
    shut(screen, canvas);
    screen.setTextColours(colours);
    return chosen;
}

} // namespace reluva::agi
