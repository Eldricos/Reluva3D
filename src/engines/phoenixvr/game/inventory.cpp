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

// The special items, by their names (0x41ef09, 0x41f23c), whether they're added shown or not.
ItemCallback callbackOf(std::string_view name) {
    if (name == "I_BAG")
        return ItemCallback::kBag;
    if (name == "WINE_STICK")
        return ItemCallback::kStick;
    if (name == "WINE_STICK2")
        return ItemCallback::kStick2;
    if (name == "ST_LAMP")
        return ItemCallback::kOilLamp;
    if (name == "I_AXE")
        return ItemCallback::kAxe;
    if (name == "I_LAMP" || name == "I_LAMP1")
        return ItemCallback::kLamp;
    if (name == "I_PACKAGE")
        return ItemCallback::kPackage;
    return ItemCallback::kNone;
}

// Each callback as game.exe saves it, the address of the function's jump (0x41f23c); the parcel's is
// its kind, not one of these.
constexpr std::array<std::pair<ItemCallback, uint32_t>, 7> kCallbackAddresses{{
    {ItemCallback::kBag, 0x4015f5},
    {ItemCallback::kLetter, 0x40111d},
    {ItemCallback::kStick, 0x40178f},
    {ItemCallback::kStick2, 0x40145b},
    {ItemCallback::kOilLamp, 0x401b27},
    {ItemCallback::kAxe, 0x4013ed},
    {ItemCallback::kLamp, 0x40167c},
}};

// The parcel's contents, each with its line of items.txt (0x47e668).
constexpr std::array<std::pair<const char *, int>, 5> kPackage{{
    {"I_RIBBON", 30},
    {"I_MOSAIC1", 29},
    {"I_MOSAIC2", 29},
    {"I_MOSAIC3", 29},
    {"I_MOSAIC4", 29},
}};

} // namespace

std::vector<std::pair<std::string, int>> Inventory::packageContents() {
    std::vector<std::pair<std::string, int>> out;
    for (const auto &[name, number] : kPackage)
        out.emplace_back(name, number);
    return out;
}

std::optional<Inventory::Change> Inventory::add(std::string_view name, int number, Added how) {
    if (find(name))
        return std::nullopt;
    Item item;
    item.name = std::string(name);
    item.number = number;
    item.usesLeft = usesOf(name);
    item.callback = callbackOf(name);
    item.combines = name == "I_BAG" ? 2 : 1;
    // Made with the first free cell's place, shown or not; one not shown doesn't take it (0x41ee88).
    item.cell = freeCell();
    if (how == Added::kShown) {
        item.state = Item::kHad;
        _shown.push_back(std::move(item));
        return Change{std::string(name), 1};
    }
    if (how == Added::kInvisible) {
        item.state = Item::kHad | Item::kInvisible;
        _hidden.push_back(std::move(item));
        return Change{std::string(name), 1};
    }
    item.state = Item::kHad | Item::kUsedUp;
    _hidden.push_back(std::move(item));
    return Change{std::string(name), 3};
}

std::optional<Inventory::Change> Inventory::remove(std::string_view given) {
    const std::string name(given);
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

std::optional<Inventory::Change> Inventory::use(std::string_view given, bool consume) {
    // A copy: `given` may be the item's own name, which moves with it.
    const std::string name(given);
    Item *item = findShown(name);
    if (!item || _held != name || !(item->state & Item::kInHand))
        return std::nullopt;
    _held.clear();
    item->state &= ~Item::kInHand;
    float value = 1;
    if (consume && --item->usesLeft <= 0) {
        item->state |= Item::kUsedUp;
        value = 3;
        const auto it = std::find_if(_shown.begin(), _shown.end(), [&](const Item &i) { return i.name == name; });
        _hidden.push_back(std::move(*it));
        _shown.erase(it);
    }
    return Change{std::string(name), value};
}

std::optional<Inventory::Change> Inventory::useUp(std::string_view given) {
    const std::string name(given);
    Item *item = findShown(name);
    if (!item)
        return std::nullopt;
    if (_held == name)
        _held.clear();
    item->state &= ~Item::kInHand;
    if (--item->usesLeft > 0)
        return Change{std::string(name), 1};
    item->state |= Item::kUsedUp;
    const auto it = std::find_if(_shown.begin(), _shown.end(), [&](const Item &i) { return i.name == name; });
    _hidden.push_back(std::move(*it));
    _shown.erase(it);
    return Change{std::string(name), 3};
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
    // Every hidden one goes, kept or not (0x41ecf2): level 1's I_WOOD, used up, would stop level 4's.
    _hidden.clear();
    _scroll = 0;
}

void Inventory::save(std::vector<SavedItem> &shown, std::vector<SavedItem> &hidden) const {
    const auto saved = [](const Item &i) {
        SavedItem s;
        s.keep = kept(i);
        s.state = uint32_t(i.state);
        s.number = uint32_t(i.number);
        // As an item's making puts its cell (0x41efd5), kept when it's used up; -1 only from a save that had it.
        s.column = i.cell < 0 ? -1 : i.cell % kColumns;
        s.row = i.cell < 0 ? 0 : i.cell / kColumns;
        s.usesLeft = uint32_t(i.usesLeft);
        s.combines = uint32_t(i.combines);
        s.frame = uint32_t(i.frame);
        s.name = i.name;
        // Each callback a function and three words: none's function 0 and its last word -1 (0x41f00c); one
        // set, the three words 0 (0x41f24a).
        for (size_t at : {size_t(12), size_t(28)})
            for (size_t b = 0; b < 4; b++)
                s.callbacks[at + b] = 0xff;
        for (const auto &[callback, address] : kCallbackAddresses)
            if (callback == i.callback)
                for (size_t b = 0; b < 4; b++) {
                    s.callbacks[16 + b] = uint8_t(address >> (8 * b));
                    s.callbacks[28 + b] = 0;
                }
        if (i.callback == ItemCallback::kPackage) {
            s.tag = 3;
            for (const auto &[name, number] : kPackage)
                s.parts.push_back({name, uint32_t(number), {}});
        }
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
        i.combines = int(s.combines);
        i.frame = int(s.frame);
        i.cell = s.column < 0 ? -1 : int(s.row) * kColumns + int(s.column);
        // The game's loader puts its own functions back by the item's name (0x422631); a torch half made
        // keeps the address saved, which is the stick's.
        const uint32_t address = uint32_t(s.callbacks[16]) | uint32_t(s.callbacks[17]) << 8 |
                                 uint32_t(s.callbacks[18]) << 16 | uint32_t(s.callbacks[19]) << 24;
        if (address != 0) {
            i.callback = callbackOf(s.name);
            for (const auto &[callback, known] : kCallbackAddresses)
                if (known == address)
                    i.callback = callback;
        }
        if (s.tag == 3)
            i.callback = ItemCallback::kPackage;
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
    // On another item's cell nothing happens (0x4214a0).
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
