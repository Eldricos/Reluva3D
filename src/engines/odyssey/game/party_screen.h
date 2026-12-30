// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The party selection screen, partyselection.gui
// (docs/engines/odyssey/games/kotor/systems/party.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/gui/message_box.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
class GUIPainter;

/** One of the screen's nine places: an NPC, by nwscript.nss's NPC_ number. */
struct PartySlot {
    bool available = false; ///< A script has made them one that can join
    bool chosen = false;    ///< In the party as the screen opens
    bool forced = false;    ///< ShowPartySelectionGUI's nForceNPC1 or 2: they can't be left out
    std::string portrait;   ///< portraits.2da's baseresref
    std::string name;
    std::string level; ///< "Level 3 Soldier"
};

/** What became of the screen after an event. */
enum class PartyScreenResult { kOpen, kDone, kCancelled };

/** The party selection screen, 640 x 480, centred in the window. */
class PartyScreen {
public:
    /** Most chosen besides the player, by 0x6b9661. */
    static constexpr int kMostChosen = 2;

    /** Reads its layouts, and starts with the chosen and forced members in. */
    Error open(const kotor::Resources &resources, GUIPainter &painter, const std::array<PartySlot, 9> &slots, int width,
               int height);

    /** Takes a pointer's or key's event. */
    PartyScreenResult event(const Event &ev);

    /** Draws the screen, and its message box when one is up, into `overlay`. */
    void draw(Surface &overlay) const;

    /** The NPC numbers chosen, in slot order. */
    std::vector<int> chosen() const;
    /** The slot clicked last, whose name and level show; -1 for none. */
    int selected() const { return _selected; }
    /** The message box's string, or 0xffffffff when none is up. */
    uint32_t message() const { return _message; }

private:
    void toggle(int slot);
    PartyScreenResult back();
    int chosenCount() const;
    GUIExtent box() const;
    std::string buttonAt(int x, int y) const;
    std::optional<MessageBoxPlaces> messagePlaces() const;
    std::string messageButtonAt(int x, int y) const;
    void drawMessage(Surface &overlay) const;
    std::string text(uint32_t strref) const;

    GUIPainter *_painter = nullptr;
    GUILayout _layout;
    GUILayout _confirm;
    std::array<PartySlot, 9> _slots;
    std::array<bool, 9> _in{}; // chosen on the screen
    int _selected = -1;
    uint32_t _message = 0xffffffff;
    bool _question = false; // the message box asks OK or Cancel
    int _width = 0;
    int _height = 0;
    std::string _hovered;
    std::string _pressed;
};

} // namespace reluva::odyssey
