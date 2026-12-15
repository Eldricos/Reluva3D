// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/inventory.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::phoenixvr {

namespace {

// The cells shown, drawn by hand on the inventory's picture (0x47e348).
constexpr std::array<Inventory::Rect, Inventory::kColumns * Inventory::kRows> kSlots{{
    {134, 122, 190, 175},
    {209, 121, 268, 174},
    {288, 119, 348, 174},
    {370, 118, 427, 175},
    {449, 117, 505, 176},
    {141, 198, 198, 248},
    {214, 196, 273, 248},
    {290, 195, 350, 250},
    {365, 196, 421, 250},
    {441, 195, 496, 252},
    {147, 268, 205, 322},
    {220, 270, 276, 322},
    {290, 270, 347, 321},
    {360, 270, 437, 322},
    {434, 269, 490, 322},
}};

// The three items a level keeps from the one before (0x41f3ee).
bool kept(const Item &i) {
    return i.name == "I_BANDAGE" || i.name == "I_RIBBON" || i.name == "I_CORR_CLOTH";
}

// The items used more than once before they're used up (0x41efe7, 0x41f0dc).
int usesOf(std::string_view name) {
    if (name == "WINE_BOTTLWISK" || name == "WINE_BATON")
        return 2;
    if (name == "W_MATCHES")
        return 3;
    return 1;
}

} // namespace

std::optional<Inventory::Change> Inventory::add(std::string_view name, int number, bool invisible) {
    if (find(name))
        return std::nullopt;
    Item item;
    item.name = std::string(name);
    item.number = number;
    item.usesLeft = usesOf(name);
    if (invisible) {
        item.state = Item::kHad | Item::kInvisible;
        _hidden.push_back(std::move(item));
    } else {
        item.state = Item::kHad;
        item.cell = freeCell();
        _shown.push_back(std::move(item));
    }
    return Change{std::string(name), 1};
}

std::optional<Inventory::Change> Inventory::remove(std::string_view name) {
    const auto gone = [&](std::vector<Item> &list) {
        const auto it = std::find_if(list.begin(), list.end(), [&](const Item &i) { return i.name == name; });
        if (it == list.end())
            return false;
        list.erase(it);
        return true;
    };
    if (_held == name)
        _held.clear();
    if (!gone(_shown) && !gone(_hidden))
        return std::nullopt;
    _scroll = std::min(_scroll, std::max(0, lastRow() - kRows + 1));
    return Change{std::string(name), 3};
}

std::optional<Inventory::Change> Inventory::take(std::string_view name) {
    Item *item = findShown(name);
    if (!item || item->state != Item::kHad)
        return std::nullopt;
    // One already in the hand stays there, in the hand as far as its state goes (0x420dd0).
    item->state |= Item::kInHand;
    _held = item->name;
    return Change{item->name, 2};
}

std::optional<Inventory::Change> Inventory::use(std::string_view name, bool consume) {
    Item *item = findShown(name);
    if (!item || _held != name || !(item->state & Item::kInHand))
        return std::nullopt;
    _held.clear();
    item->state &= ~Item::kInHand;
    float value = 1;
    if (consume && --item->usesLeft <= 0) {
        item->state |= Item::kUsedUp;
        item->cell = -1;
        value = 3;
        const auto it = std::find_if(_shown.begin(), _shown.end(), [&](const Item &i) { return i.name == name; });
        _hidden.push_back(std::move(*it));
        _shown.erase(it);
    }
    return Change{std::string(name), value};
}

std::optional<Inventory::Change> Inventory::drop() {
    Item *item = findShown(_held);
    _held.clear();
    if (!item)
        return std::nullopt;
    item->state &= ~Item::kInHand;
    return Change{item->name, 1};
}

std::optional<Inventory::Change> Inventory::resurrect(std::string_view name) {
    const auto it = std::find_if(_hidden.begin(), _hidden.end(), [&](const Item &i) { return i.name == name; });
    if (it == _hidden.end())
        return std::nullopt;
    Item item = std::move(*it);
    _hidden.erase(it);
    item.state ^= Item::kUsedUp;
    item.cell = freeCell();
    _shown.push_back(std::move(item));
    return Change{std::string(name), 1};
}

bool Inventory::rename(std::string_view from, std::string_view to) {
    Item *item = findShown(from);
    if (!item || !(item->state & Item::kInHand))
        return false;
    item->name = std::string(to);
    if (_held == from)
        _held = item->name;
    return true;
}

const Item *Inventory::find(std::string_view name) const {
    for (const std::vector<Item> *list : {&_shown, &_hidden})
        for (const Item &i : *list)
            if (i.name == name)
                return &i;
    return nullptr;
}

const Item *Inventory::held() const {
    if (_held.empty())
        return nullptr;
    for (const Item &i : _shown)
        if (i.name == _held)
            return &i;
    return nullptr;
}

void Inventory::keepAcrossLevels() {
    if (const Item *h = held(); h && !kept(*h))
        _held.clear();
    _shown.erase(std::remove_if(_shown.begin(), _shown.end(), [&](const Item &i) { return !kept(i); }), _shown.end());
    _scroll = 0;
}

void Inventory::save(std::vector<SavedItem> &shown, std::vector<SavedItem> &hidden) const {
    const auto saved = [](const Item &i) {
        SavedItem s;
        s.keep = kept(i);
        s.state = uint32_t(i.state);
        s.number = uint32_t(i.number);
        // As an item's making puts its cell (0x41efd5); one in none is at column -1.
        s.column = i.cell < 0 ? -1 : i.cell % kColumns;
        s.row = i.cell < 0 ? 0 : i.cell / kColumns;
        s.usesLeft = uint32_t(i.usesLeft);
        s.name = i.name;
        // Each callback none: three words 0 and a -1 (0x41f00c).
        for (size_t at : {size_t(12), size_t(28)})
            for (size_t b = 0; b < 4; b++)
                s.callbacks[at + b] = 0xff;
        return s;
    };
    shown.clear();
    hidden.clear();
    for (const Item &i : _shown)
        shown.push_back(saved(i));
    for (const Item &i : _hidden)
        hidden.push_back(saved(i));
}

void Inventory::load(const std::vector<SavedItem> &shown, const std::vector<SavedItem> &hidden) {
    const auto item = [](const SavedItem &s) {
        Item i;
        i.name = s.name;
        i.number = int(s.number);
        i.state = int(s.state);
        i.usesLeft = int(s.usesLeft);
        i.cell = s.column < 0 ? -1 : int(s.row) * kColumns + int(s.column);
        return i;
    };
    _shown.clear();
    _hidden.clear();
    _held.clear();
    for (const SavedItem &s : shown) {
        _shown.push_back(item(s));
        if (_shown.back().state & Item::kInHand)
            _held = s.name;
    }
    for (const SavedItem &s : hidden)
        _hidden.push_back(item(s));
    _scroll = 0;
}

void Inventory::scrollBy(int rows) {
    _scroll = std::clamp(_scroll + rows, 0, std::max(0, lastRow() - kRows + 1));
}

const Item *Inventory::inSlot(int slot) const {
    if (slot < 0 || slot >= kColumns * kRows)
        return nullptr;
    const int cell = _scroll * kColumns + slot;
    for (const Item &i : _shown)
        if (i.cell == cell)
            return &i;
    return nullptr;
}

int Inventory::slotAt(int x, int y) {
    for (size_t s = 0; s < kSlots.size(); s++)
        if (x >= kSlots[s].left && x <= kSlots[s].right && y >= kSlots[s].top && y <= kSlots[s].bottom)
            return static_cast<int>(s);
    return -1;
}

Inventory::Rect Inventory::slotRect(int slot) {
    return kSlots[size_t(slot)];
}

std::optional<Inventory::Change> Inventory::click(int x, int y) {
    if (_locked)
        return std::nullopt;
    const int slot = slotAt(x, y);
    if (slot < 0)
        return std::nullopt;
    const Item *there = inSlot(slot);
    Item *held = findShown(_held);
    if (!held)
        return there ? take(there->name) : std::nullopt;
    // On another item's cell nothing happens: putting one thing to another
    // is the special items' (0x423260), not yet here.
    if (there && there != held)
        return std::nullopt;
    _held.clear();
    putBack(*held, _scroll * kColumns + slot);
    return Change{held->name, 1};
}

Item *Inventory::findShown(std::string_view name) {
    if (name.empty())
        return nullptr;
    for (Item &i : _shown)
        if (i.name == name)
            return &i;
    return nullptr;
}

int Inventory::freeCell() const {
    for (int cell = 0;; cell++)
        if (std::none_of(_shown.begin(), _shown.end(), [&](const Item &i) { return i.cell == cell; }))
            return cell;
}

int Inventory::lastRow() const {
    int last = 0;
    for (const Item &i : _shown)
        last = std::max(last, i.cell / kColumns);
    return last;
}

void Inventory::putBack(Item &item, int cell) {
    item.state &= ~Item::kInHand;
    item.cell = cell;
}

} // namespace reluva::phoenixvr
