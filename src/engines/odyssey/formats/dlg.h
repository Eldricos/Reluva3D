// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A conversation, a GFF of kind "DLG " (docs/engines/odyssey/games/kotor/
// formats/dlg.md): the lines the other side says (entries), the player's
// (replies), the links between them with their conditions, and where it
// starts.

#include "engines/odyssey/formats/gff.h"

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::odyssey {

/** A link from a line to one that may follow it, or a start. */
struct DialogLink {
    uint32_t index = 0;   ///< Into the other list; a start's, into the entries
    std::string active;   ///< The script that must say true for it to be taken; "" for always
    bool isChild = false; ///< Whether it's a second way to a line another link reaches first
    std::string comment;  ///< The writer's note on a second way
};

/** A participant played an animation as a line is said. */
struct DialogAnimation {
    std::string participant; ///< A tag, or OWNER or PLAYER
    uint16_t animation = 0;  ///< By number (dlg.md)
};

/** An entry or a reply. */
struct DialogNode {
    std::string speaker;  ///< An entry's speaker's tag; "" for the conversation's owner
    std::string listener; ///< A tag; "" for the player
    GFFLocString text;
    std::string script; ///< Run as the line is said; "" for none
    std::string sound;
    std::string voice; ///< VO_ResRef, the line's voice-over
    std::string comment;
    std::string quest; ///< A journal entry's tag, set as it's said; "" for none
    uint32_t questEntry = 0;
    int32_t plotIndex = 0; ///< -1 for none; missing is 0, as the program reads it (0x59f290)
    float plotXPPercentage = 0;
    uint32_t delay = 0; ///< Seconds; 0xffffffff for as long as its voice or text takes
    uint32_t waitFlags = 0;
    uint32_t cameraAngle = 0;
    int32_t cameraID = -1; ///< A placed camera's number; -1 unless cameraAngle is 6 (0x59e6b7)
    float camHeightOffset = 0;
    float tarHeightOffset = 0;
    uint16_t cameraAnimation = 0;
    int32_t camVidEffect = -1;
    float camFieldOfView = -1; ///< Degrees; -1 for the camera's own (0x59e6b0)
    uint8_t fadeType = 0;
    float fadeDelay = 0; ///< Seconds
    float fadeLength = 0;
    std::array<float, 3> fadeColor{};
    std::vector<DialogAnimation> animations;
    std::vector<DialogLink> links; ///< An entry's replies, a reply's entries, in the order they're tried
};

/** A participant's model swapped for the conversation. */
struct DialogStunt {
    std::string participant;
    std::string model;
};

/** A conversation as its file holds it. */
class Dialog {
public:
    /** Reads a DLG file's tree; Error, and nothing kept, if it isn't one or a link leads past its list. */
    Error read(const GFF &gff);

    const std::vector<DialogNode> &entries() const { return _entries; }
    const std::vector<DialogNode> &replies() const { return _replies; }
    /** Into the entries, in the order they're tried. */
    const std::vector<DialogLink> &starts() const { return _starts; }
    const std::vector<DialogStunt> &stunts() const { return _stunts; }

    const std::string &endScript() const { return _endScript; }     ///< Run when it ends
    const std::string &abortScript() const { return _abortScript; } ///< Run when it's broken off
    bool skippable() const { return _skippable; }
    /** 0 a conversation, 1 a computer's screen, 2 a third kind (dlg.md). */
    int32_t conversationType() const { return _conversationType; }
    uint8_t computerType() const { return _computerType; }
    const std::string &cameraModel() const { return _cameraModel; }
    const std::string &ambientTrack() const { return _ambientTrack; }
    const std::string &voiceID() const { return _voiceID; } ///< VO_ID
    bool animatedCut() const { return _animatedCut; }
    bool oldHitCheck() const { return _oldHitCheck; }
    bool unequipItems() const { return _unequipItems; }
    bool unequipHandItems() const { return _unequipHandItems; }

private:
    std::vector<DialogNode> _entries;
    std::vector<DialogNode> _replies;
    std::vector<DialogLink> _starts;
    std::vector<DialogStunt> _stunts;
    std::string _endScript;
    std::string _abortScript;
    bool _skippable = false;
    int32_t _conversationType = 0;
    uint8_t _computerType = 0;
    std::string _cameraModel;
    std::string _ambientTrack;
    std::string _voiceID;
    bool _animatedCut = false;
    bool _oldHitCheck = false;
    bool _unequipItems = false;
    bool _unequipHandItems = false;
};

} // namespace reluva::odyssey
