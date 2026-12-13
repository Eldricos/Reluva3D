// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The game's saved games (motoe.exe 0x411230 writes, 0x411c60 reads):
// Saved.Games\slot<N>.ac2, quick.ac2, and the developers' starting points
// Text\Scripts\slot<N>.ac2. Tagged records like the scenes' (DESC, TIME,
// DATE, GLBT...), but back to back with no lengths, to the end of the
// file; text in fixed UTF-16 buffers. See docs/engines/awe/games/motoe/systems/saves.md.

namespace reluva::awe {

/** Where a character stood: CHAR, FLLW and POSI. */
// Declared outside SaveGame so it's complete before
// std::optional<SavedPlacement> is: inside the class, Clang decides
// SavedPlacement isn't default-constructible (its default member
// initializers aren't usable yet) and optional::emplace() fails to compile.
struct SavedPlacement {
    float position[3] = {0, 0, 0};
    float rotation[3] = {0, 0, 0}; // radians; y is the heading
};

/** A saved game's records, each member by the tag it's saved under. */
struct SaveGame {
    // "VGFDGFDG", "10:41", "11-02-06"
    std::string description;
    std::string time;
    std::string date;
    // GLBT, GLBW, GLBM: the globals when saved
    int timeOfDay = 0;
    int weather = 0;
    int moving = 0;
    // INFO: the location, the saved scene's path
    // ("Locations\Calais.Hall\Calais.Hall_03_06b.ac2"), the act.
    std::string location;
    std::string scene;
    int actMajor = 1;
    int actMinor = 1;
    /** ACTI: the act's row as the game held it (acts.txt isn't read again). */
    struct Act {
        std::string preLoad;
        std::string location;
        std::string postLoad;
        std::string completion;
        std::string completion2; // Evil Under the Sun's two more (longAct)
        std::string completion3;
        std::string event;
        std::string music;
        int weather = 0;
        int timeOfDay = 0;
        int moving = 0;
    } act;
    /** Where a character stood. */
    using Placement = SavedPlacement;
    // CHAR, FLLW
    std::optional<Placement> player;
    std::optional<Placement> follower;
    // TAGS, TIMS
    std::vector<std::pair<std::string, int>> tags;
    std::vector<std::pair<std::string, int>> timers;
    float clock = 0; // TIMR without TIMS (And Then There Were None's one timer); Orient Express's is 0
    std::vector<std::pair<std::string, std::string>> texts; // STAT: text tags
    /** POSI: where characters were, by scene file and model file ("Sirkeci.Market_01.ac2", "klaus_model.gr2"). */
    struct Position {
        std::string scene;
        std::string character;
        Placement at;
    };
    std::vector<Position> positions;
    /** TALK: conversations' progress (part a = 0; thread "1" = 96). */
    struct Talk {
        std::string name;
        std::string act;
        int part = 0;
        int thread = 0;
        int status = 0;
        int nest = -1;
    };
    std::vector<Talk> talks;
    // ITEM: the inventory page shown, then each item: its state (2 in the
    // bag, 4 taken away but kept, 5 a passport, 6 a fingerprint card), its
    // slot and page (16 slots a page).
    int itemPage = 0;
    /** An item as ITEM has it. */
    struct Item {
        std::string name;
        int state = 2;
        int slot = -1;
        int page = -1;
    };
    std::vector<Item> items;
};

/**
 * How a game lays its saves out; Orient Express's by default. And Then
 * There Were None's (ac.exe 0x412e9f) has its text a byte a character
 * (Windows-1252) in buffers as many characters long, and no GLBM, ACTI or
 * TIMS.
 */
struct SaveLayout {
    bool narrow = false;
    bool moving = true; // GLBM, the train's moving
    bool act = true;    // ACTI, the act's row
    bool timers = true; // TIMS
    // TALK's threads and nests coded as And Then There Were None's loader
    // codes them: a number n as n + 0x19, a nest by its first character
    // alone; the saved game's own codes are Orient Express's either way.
    bool shortCodes = false;
    // ACTI as Evil Under the Sun's (euts.exe 0x414052): PreLoad and Post
    // Load in 512, three completion cells and no Event, the moving's s16
    // whatever was on the stack (read and dropped, written 0).
    bool longAct = false;
};

/** Reads a saved game; fails on a record it doesn't know or a short file. */
Error readSaveGame(const std::vector<uint8_t> &data, SaveGame &out, const SaveLayout &layout = {});
/** A saved game's file, as the game writes it. */
std::vector<uint8_t> writeSaveGame(const SaveGame &save, const SaveLayout &layout = {});
/** The first three records alone (0x412440): for the load screen's list. */
Error readSaveHeader(const std::vector<uint8_t> &data, std::string &description, std::string &date, std::string &time,
                     const SaveLayout &layout = {});

/** A 24-bit BMP of an RGBA picture (the slots' 256x192 thumbnails), as the game writes them (alpha dropped). */
std::vector<uint8_t> encodeBmp24(int width, int height, const std::vector<uint8_t> &rgba);

} // namespace reluva::awe
