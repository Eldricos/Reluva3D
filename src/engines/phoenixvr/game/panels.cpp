// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/panels.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/phoenixvr/formats/text.h"
#include "engines/phoenixvr/game/pointers.h"

#include <utility>

namespace reluva::phoenixvr {

namespace {

// Where the item in the hand is named, white, by the box's top left (0x421c70).
constexpr int kLabelLeft = 180;
constexpr int kLabelTop = 400;
constexpr int kLabelWidth = 400;
constexpr int kLabelHeight = 60;

Error readPicture(const std::filesystem::path &dir, const std::string &file, image::Image &out) {
    const auto path = fs::findFile(dir, file);
    std::vector<uint8_t> data;
    if (!path || !readFile(*path, data))
        return Error::fail("Couldn't read " + file);
    if (Error err = image::decode(data, out))
        return Error::fail(file + ": " + err.message);
    return Error::success();
}

Button button(const char *name, int x, int y, int halfWidth, int halfHeight) {
    Button b;
    b.name = name;
    b.x = x;
    b.y = y;
    b.halfWidth = halfWidth;
    b.halfHeight = halfHeight;
    return b;
}

} // namespace

Panels::Panels() {
    // 0x427f70, 0x4278f0, and the inventory's arrows (0x41e44f, 0x41e47f).
    _buttons[kButton] = {button("inventory", 65, 425, 31, 34)};
    _buttons[kFrame] = {button("inventory", 65, 425, 31, 34), button("notebook", 155, 429, 22, 24)};
    _buttons[kInventory] = {button("arrow2", 90, 80, 12, 20), button("arrow", 90, 340, 12, 20)};
}

Error Panels::load(const std::filesystem::path &game, const std::filesystem::path &level) {
    Error first = Error::success();
    const auto keep = [&](Error err) {
        if (err && !first)
            first = std::move(err);
    };
    for (std::vector<Button> &panel : _buttons)
        for (Button &b : panel)
            keep(readPicture(game, "data/" + b.name + ".tga", b.picture));
    // The level's own, taken to come first: each level and the game's folder have one.
    if (readPicture(level, "inter.tga", _frame))
        keep(readPicture(game, "inter.tga", _frame));
    keep(loadFont(game, _font));
    std::vector<uint8_t> data;
    if (const auto items = fs::findFile(game, "data/EN/items.txt"); items && readFile(*items, data))
        _items = parseTextList(data);
    else
        keep(Error::fail("Couldn't read data/EN/items.txt"));
    return first;
}

bool Panels::show(int panel) {
    if (panel < 0 || panel >= kCount || panel == _current)
        return false;
    _before.push_back(_current);
    _current = panel;
    return true;
}

bool Panels::hide() {
    if (_current < 0)
        return false;
    _current = _before.empty() ? -1 : _before.back();
    if (!_before.empty())
        _before.pop_back();
    return true;
}

void Panels::reset() {
    _current = -1;
    _before.clear();
}

void Panels::moveButton(int panel, int n, int x, int y) {
    if (panel < 0 || panel >= kCount || n < 0 || size_t(n) >= _buttons[size_t(panel)].size())
        return;
    _buttons[size_t(panel)][size_t(n)].x = x;
    _buttons[size_t(panel)][size_t(n)].y = y;
}

const Button *Panels::buttonAt(int x, int y) const {
    if (_current < 0)
        return nullptr;
    for (const Button &b : _buttons[size_t(_current)])
        if (b.contains(x, y))
            return &b;
    return nullptr;
}

const std::string &Panels::itemName(int number) const {
    return textEntry(_items, number);
}

void Panels::drawCentred(Surface &out, const image::Image &picture, int x, int y) const {
    const float sx = float(out.w) / 640.0f;
    const float sy = float(out.h) / 480.0f;
    drawPicture(out, picture, picture.w / 2, picture.h / 2, float(x) * sx, float(y) * sy);
}

void Panels::draw(Surface &out, const Inventory &inventory, const Sprites &sprites) const {
    if (_current < 0)
        return;
    if (_current == kFrame)
        drawCentred(out, _frame, 320, 240);
    for (const Button &b : _buttons[size_t(_current)])
        drawCentred(out, b.picture, b.x, b.y);
    if (_current != kInventory)
        return;
    const float sx = float(out.w) / 640.0f;
    const float sy = float(out.h) / 480.0f;
    // Each item as Sprite_Screen puts it, by its hot point at the cell's middle; the one
    // in the hand leaves its cell empty (0x421c70).
    for (int slot = 0; slot < Inventory::kColumns * Inventory::kRows; slot++) {
        const Item *item = inventory.inSlot(slot);
        if (!item || (item->state & Item::kInHand))
            continue;
        const Sprite *sprite = sprites.find(item->name);
        if (!sprite || sprite->frames.empty())
            continue;
        const Inventory::Rect r = Inventory::slotRect(slot);
        drawPicture(out, sprite->frames[0], sprite->hotX, sprite->hotY, float((r.left + r.right) / 2) * sx,
                    float((r.top + r.bottom) / 2) * sy);
    }
    if (const Item *held = inventory.held()) {
        image::Image label{kLabelWidth, kLabelHeight, std::vector<uint8_t>(size_t(kLabelWidth) * kLabelHeight * 4)};
        drawText(label, _font, itemName(held->number), 0xffffff, 0, 0);
        drawPicture(out, label, 0, 0, float(kLabelLeft) * sx, float(kLabelTop) * sy);
    }
}

} // namespace reluva::phoenixvr
