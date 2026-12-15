// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The special items' callbacks: what one does when it's clicked in the
// inventory, the item in the hand put to it, and level 3's torches with the
// gauge they start. See docs/engines/phoenixvr/games/shmummy/systems/items.md.

#include "engines/phoenixvr/game/game.h"

#include "common/fs.h"

#include <array>
#include <string>

namespace reluva::phoenixvr {

namespace {

// Each stick's three steps: the item it takes, then the name it gets, stick 1's and stick 2's, and the
// sprite's frame (0x406660, 0x4067a0). Their items.txt line is "Torch".
struct TorchStep {
    const char *takes;
    std::array<const char *, 2> becomes;
    int frame;
};
constexpr std::array<TorchStep, 3> kTorchSteps{{
    {"WINE_RAG", {"WINE_TORCH1", "WINE_TORCH2"}, 0},
    {"WINE_BOTTLWISK", {"WINE_TORCH3", "WINE_TORCH4"}, 0},
    {"W_MATCHES", {"WINE_TORCH5", "WINE_TORCH6"}, 11},
}};
constexpr int kTorchNumber = 54;
constexpr size_t kLit = 0; // the torches' flags: each lit, the warning given, each put out
constexpr size_t kWarned = 2;
constexpr size_t kOut = 3;
// The warning's seconds before the end, and how long it's shown (0x476090, 0x40cc2c).
constexpr float kWarningBefore = 120;
constexpr float kWarningSeconds = 10;
// The game's own text for it, English's in the table at 0x47cbe0, its row 18.
constexpr const char *kWarning = "You've got two minutes to build second torch and complete the enigma. Hurry up!!";

// The value bits a callback gives back (0x421a5b): the click taken, and the item clicked taken out.
constexpr int kTaken = 1;
constexpr int kRemove = 2;

bool contains(const std::string &name, std::string_view part) {
    return name.find(part) != std::string::npos;
}

std::string &torchItem(SavedTorches &torches, int stick) {
    return stick == 0 ? torches.firstItem : torches.secondItem;
}

} // namespace

int Game::runCallback(const Item &clicked) {
    const Item *held = _inventory.held();
    const std::string name = clicked.name;
    const int number = clicked.number;
    // The old name kept, used up: its variable 3, and the scripts' Add_Item of it nothing (0x41ee40, flag 4).
    const auto renamed = [&](const std::string &to) {
        if (Item *item = _inventory.shownItem(name)) {
            item->name = to;
            item->callback = ItemCallback::kNone;
        }
        apply(_inventory.add(name, number, Inventory::Added::kUsedUp));
    };
    switch (clicked.callback) {
    case ItemCallback::kNone:
        return 0;
    case ItemCallback::kBag: {
        // Whatever is in the hand: the letter taken out, once (0x41ffa0).
        const std::optional<Inventory::Change> letter = _inventory.add("I_NOTE_BAG", 65);
        if (!letter)
            return kTaken | kRemove;
        apply(letter);
        if (Item *note = _inventory.shownItem("I_NOTE_BAG"))
            note->callback = ItemCallback::kLetter;
        if (Item *bag = _inventory.shownItem(name)) {
            bag->callback = ItemCallback::kNone;
            bag->combines = 0;
        }
        return kTaken;
    }
    case ItemCallback::kLetter:
        // Read: in the letters, and gone from the inventory (0x420040).
        _interpreter.setVariable("TEXT_TREASURE_BAG", 1);
        _interpreter.setVariable("L_POS", _interpreter.variable("L_TREASURE_BAG").value_or(0));
        display(Panels::kLetters, true);
        showRow(5);
        return kTaken | kRemove;
    case ItemCallback::kStick:
        return stickCallback(0, name);
    case ItemCallback::kStick2:
        return stickCallback(1, name);
    case ItemCallback::kOilLamp: {
        // The oil in the lamp: the torches done with, all they were made of used up (0x420160).
        if (!held || !contains(held->name, "ST_BOTTLE"))
            return 0;
        apply(_inventory.use(held->name, true));
        renamed("ST_HOT_LAMP");
        _gauge.hide();
        _torches.flags[kLit] = _torches.flags[kLit + 1] = 0;
        _torches.firstItem.clear();
        _torches.secondItem.clear();
        std::vector<std::string> parts;
        for (const TorchStep &step : kTorchSteps)
            parts.insert(parts.end(), step.becomes.begin(), step.becomes.end());
        for (const char *part :
             {"WINE_STICK", "WINE_STICK2", "WINE_RAG", "WINE_RAG2", "WINE_BOTTLWISK", "WINE_BOTTLWISK"})
            parts.emplace_back(part);
        for (const std::string &part : parts)
            apply(_inventory.useUp(part));
        if (Item *matches = _inventory.shownItem("W_MATCHES"))
            matches->usesLeft = 1;
        return 0;
    }
    case ItemCallback::kAxe:
        // No script has the axe or the rope (0x4205f0).
        if (!held || fs::toLower(held->name) != "i_rope")
            return 0;
        apply(_inventory.use(held->name, true));
        renamed("I_AXE1");
        return 0;
    case ItemCallback::kLamp:
        // Level 1's oil flask is I_LAMP, but no script has I_LAMP1 (0x420700).
        if (!held || !contains(held->name, "I_LAMP"))
            return 0;
        apply(_inventory.use(held->name, true));
        renamed("I_LAMP2");
        return 0;
    case ItemCallback::kPackage:
        // Opened with nothing in the hand: its contents out, the parcel used up (0x4250b0).
        if (held)
            return 0;
        for (const auto &[part, line] : Inventory::packageContents())
            apply(_inventory.add(part, line));
        apply(_inventory.useUp(name));
        showRow(32);
        return 0;
    }
    return 0;
}

int Game::stickCallback(int stick, const std::string &clicked) {
    // 0x41f6a0 for the first stick, 0x41fb20 the same for the second.
    const Item *held = _inventory.held();
    const size_t k = _torches.steps[size_t(stick)];
    if (!held || k >= kTorchSteps.size() || !contains(held->name, kTorchSteps[k].takes))
        return 0;
    // While the other torch is made, this one takes nothing until the warning (0x41f727).
    const int other = 1 - stick;
    if (_torches.steps[size_t(other)] >= kTorchSteps.size() && !_torches.flags[kWarned])
        return 0;
    Item *item = _inventory.shownItem(clicked);
    if (!item)
        return 0;
    const int number = item->number;
    apply(_inventory.use(held->name, true));
    item = _inventory.shownItem(clicked);
    item->name = kTorchSteps[k].becomes[size_t(stick)];
    item->frame = kTorchSteps[k].frame;
    item->number = kTorchNumber;
    const std::string torch = item->name;
    apply(_inventory.add(clicked, number, Inventory::Added::kUsedUp));
    torchItem(_torches, stick) = torch;
    _torches.steps[size_t(stick)]++;
    if (_torches.steps[size_t(stick)] < kTorchSteps.size())
        return 0;
    // Lit: the other one put out, and the gauge burning (0x41f852).
    if (_torches.flags[kLit + other] && !_torches.flags[kOut + other] && !torchItem(_torches, other).empty()) {
        _torches.flags[kLit + other] = 0;
        _torches.flags[kOut + other] = 1;
        apply(_inventory.useUp(torchItem(_torches, other)));
    }
    _torches.flags[kLit + stick] = 1;
    loadGauge();
    _gauge.show("BOMB_TORCH", _torches.limit, "warp_c_dead.vr", -2, true);
    _interpreter.setVariable("BOMB_TORCH", 0);
    _interpreter.setVariable("TORCH_LIGHTED", 1);
    if (Item *lit = _inventory.shownItem(torch))
        lit->callback = ItemCallback::kNone;
    return 0;
}

int Game::torchesCallback(float elapsed) {
    // 0x40cbe0, each frame the gauge moves.
    if (!_torches.flags[kLit] && !_torches.flags[kLit + 1] && !_gauge.shown())
        return -1;
    if (elapsed > _torches.limit - kWarningBefore && !_torches.flags[kWarned]) {
        _torches.flags[kWarned] = 1;
        _messages.show(kWarning, kWarningSeconds, messageColour(4));
    }
    int code = 0;
    if (_inventory.shownItem("ST_HOT_LAMP")) {
        for (int stick = 0; stick < 2; stick++)
            if (_torches.flags[kLit + size_t(stick)] && !_torches.flags[kOut + size_t(stick)]) {
                _torches.flags[kLit + size_t(stick)] = 0;
                _torches.flags[kOut + size_t(stick)] = 1;
                apply(_inventory.useUp(torchItem(_torches, stick)));
                code = 1;
            }
    } else if (elapsed > _torches.limit) {
        code = 2;
        _torches.flags[_torches.flags[kLit] ? kLit : kLit + 1] = 0;
    }
    if (code != 0)
        _gauge.hide();
    return code;
}

void Game::showRow(int row) {
    // As Display_Message's text, but no voice, no note and no time of its own (0x40c7e0).
    if (row < 0 || size_t(row) >= _messageList.size() || _messageList[size_t(row)].text.empty())
        return;
    _messages.replace(_messageList[size_t(row)].text, 5);
}

} // namespace reluva::phoenixvr
