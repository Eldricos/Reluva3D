// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's saved games (Slot<n>.sav). See docs/engines/phoenixvr/games/shmummy/formats/save.md.

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

/** What the load and save menus list of a saved game, after its header (0x4326f0, 0x431bf0). */
struct SaveSlot {
    std::string user; // "User<n>", shown nowhere
    std::string file; // "Slot<n>": its .sav's and its picture's name
    uint32_t month = 0;
    uint32_t day = 0;
    uint32_t year = 0;
    uint32_t hour = 0;
    uint32_t minute = 0;
};

/** A level's variable and its value, -1 for one not known (0x40ef50). */
struct SavedVariable {
    std::string name;
    float value = 0;
};

/** A sound played over and over, or the music: its file and two numbers (0x413270, 0x413530). */
struct SavedSound {
    std::string path;   // "<folder>\<level>\<file>"
    float volume = 1;   // the sounds' or the music's, as it was played
    uint32_t loops = 0; // the music's; 0 for a sound
};

/** An item of a parcel, or of the second kind (tags 3 and 2). */
struct SavedPart {
    std::string name;
    uint32_t number = 0;
    std::array<uint8_t, 16> callback{}; // the second kind's only
};

/** An item (0x4232a0), as the inventory writes it. */
struct SavedItem {
    // 1 an item, 2 one of a second kind not looked into, 3 a parcel of items (0x4223a0).
    uint32_t tag = 1;
    bool keep = false; // kept from one level to the next (+0x8)
    uint32_t state = 0;
    uint32_t number = 0;
    int32_t column = -1;
    int32_t row = 0;
    uint32_t usesLeft = 0;
    uint32_t combines = 1; // +0x20, 1 when made (0x41f01a)
    uint32_t frame = 0;    // +0x24
    std::string name;
    // Its two callbacks, as the game's memory had them: none is 0, 0, 0, -1 (0x41f00c).
    std::array<uint8_t, 32> callbacks{};
    uint32_t extra = 0;             // the second kind's +0x88
    std::vector<std::string> names; // the second kind's
    std::vector<SavedPart> parts;   // the parcel's items, or the second kind's
};

/** A note: when it was taken, as Windows' SYSTEMTIME, and its message, from 0 (0x42d200). */
struct SavedNote {
    std::array<uint16_t, 8> time{}; // year, month, day of the week, day, hour, minute, second, millisecond
    uint32_t message = 0;
};

/** The gauge, as `Gauge_Show` or the torches set it (0x48c4c0). */
struct SavedGauge {
    bool shown = false;
    std::string progress;               // the variable it fills, 0 to 1
    int32_t event = 0;                  // run when full: 1000 for Gauge_Show, -2 for the torches
    uint32_t slot = 0;                  // the screen sprite's, 100
    uint32_t frames = 0;                // 11
    float duration = 0;                 // seconds to fill
    float elapsed = 0;                  // seconds since shown
    uint32_t lastTick = 0;              // the time of the last frame counted, not read back
    std::array<uint8_t, 16> callback{}; // the torches'; none is 0, 0, 0, -1 (0x41c9ec), all 0 if never shown
    std::string warp;                   // where it goes when full, "" for none
};

/** Level 3's two torches (engine +0x520). */
struct SavedTorches {
    std::array<uint8_t, 5> flags{};  // the first and second lit, the warning given, the first and second out
    float limit = 0;                 // seconds they burn
    std::array<uint32_t, 2> steps{}; // each stick's steps made: the rag, the whisky, the matches
    std::string firstItem;           // each stick's name now, "" for none
    std::string secondItem;
};

/** A puzzle (`Create_Puzzle`, 0x42ff40). */
struct SavedPuzzle {
    std::string name; // its status variable
    uint32_t mode = 0;
    std::vector<std::string> steps;
    std::vector<uint32_t> expected; // each step's value when done, 1 unless Puzzle_Solution set it
};

/** A saved game, everything in the file in its order (0x40f5e0). */
struct SaveGame {
    SaveSlot slot;
    uint32_t level = 0; // from 0
    std::vector<SavedVariable> variables;
    std::string warp;
    float yaw = 0;
    float pitch = 0;
    float zoom = 0;
    float musicVolume = 1;
    float soundVolume = 1;
    uint32_t filter = 0;
    uint32_t onTest = 1; // the pointers `_ON_TEST` and `_ON_IDDLE` chose
    uint32_t onIdle = 0;
    std::string carried; // the sprite carried by the pointer, "" for none
    uint32_t carriedX = 0;
    uint32_t carriedY = 0;
    uint32_t carriedFrame = 0;
    std::vector<SavedSound> sounds;
    std::vector<SavedSound> music;
    SavedGauge gauge;
    SavedTorches torches;
    std::vector<int32_t> timesLeft; // each message's, -1 for one never counted
    std::vector<SavedItem> shown;
    std::vector<SavedItem> hidden;
    std::vector<SavedNote> notebook;
    std::vector<SavedPuzzle> puzzles;
};

/** Reads a saved game's header and slot, as the menus list them; false if it isn't one. */
bool readSaveSlot(const std::vector<uint8_t> &data, SaveSlot &slot);

/** Reads a saved game. */
Error readSave(const std::vector<uint8_t> &data, SaveGame &save);

/** Writes a saved game, as the game writes one. */
std::vector<uint8_t> writeSave(const SaveGame &save);

} // namespace reluva::phoenixvr
