// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Maps (`.sol`): two text lines, then the world as the game's load/save
// stream writes it in binary mode, records of a type, a size and the bytes.
// What's read here by name: the map's header, its multiplayer description
// with its nine start slots and game type, the world's settings, and each
// object's own part, the mission's names and the AI's paths; each
// object's class part, and the rest of what follows the objects, are kept
// as records unread. See docs/engines/stlegacy/formats/sol.md.

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

/** A record of the binary stream: its type, its size, and where its bytes start in the file. */
struct SolRecord {
    uint32_t type = 0;
    uint32_t size = 0;
    size_t offset = 0;
};

/** The record types the program's readers ask for (0x54c300 checks type and size). */
enum SolRecordType : uint32_t {
    kSolRaw = 0,     ///< bytes; a string's before version 3003
    kSolBool = 1,    ///< 1 byte
    kSolBytes = 2,   ///< a string's bytes, or a buffer written whole
    kSolShort = 3,   ///< 2 bytes: an object's name's length
    kSolInt = 4,     ///< 4 bytes
    kSolFloat = 5,   ///< 4 bytes
    kSolPointer = 8, ///< 4 bytes: an address when it was written, kept as an identity
    kSolVector = 9,  ///< 3 floats
    kSolMatrix = 11, ///< 12 floats: three axes, then the position
};

/** A start slot of the multiplayer description: where a side starts and what it's given. */
struct SolStartSlot {
    float position[3] = {};
    /** "empty", "player" and the like. */
    std::string type;
    int32_t lockedTeam = 0;
    std::string lockedRace;
    float latinum = 0;
    float metal = 0;
    float crew = 0;
    float dilithium = 0;
    std::string teamName;
    std::string color;
};

/** An object of the world, its GameObject part (written from 0x486f3d). */
struct SolObject {
    /** Its object definition's name, as the map spells it. */
    std::string odf;
    uint32_t entityId = 0;
    float position[3] = {};
    int32_t team = 0;
    /** The 40-byte label scripts find it by, to its NUL. */
    std::string label;
    float transform[12] = {};
    /** Its first record, and how many are its: to the next object's, 0 for the last object. */
    size_t firstRecord = 0;
    size_t recordCount = 0;
};

/** A path of the AI's (`[AiPath]`, 0x406790), which orders and cinematics follow by its name. */
struct SolPath {
    std::string name;
    /** Its points, in the game's axes. */
    std::vector<std::array<float, 3>> points;
    /** What the path keeps at +0, +4 and +8 (0x406370 starts them at 5, 0.01 and 6); what reads them isn't traced. */
    int32_t field0 = 5;
    float field4 = 0.01f;
    int32_t field8 = 6;
};

/** A map, read. */
struct SolMap {
    /** The text lines' `version`; 2198 to 3021 in the install. */
    int32_t version = 0;
    std::vector<SolRecord> records;

    /** The saved game's header, from version 2301 (0x5f4b96): empty for a map. */
    std::string description;
    int32_t saveGameType = 0;
    /** A time_t, from version 3001 and in the older reader (0x5f4810). */
    uint32_t timeStamp = 0;

    /** The multiplayer description (0x5af0c0), version 5 of it. */
    int32_t descriptionVersion = 0;
    std::string type;
    std::string guid;
    std::string name;
    std::string fullPath;
    std::string fileName;
    std::string creator;
    float minExtent[3] = {};
    float size[3] = {};
    float starDate = 0;
    std::string scriptFile;
    std::string ruleFile;
    bool mapUnits = false;
    bool lockedTeams = false;
    bool lockedResources = false;
    float defaultTime = 0;
    float latinumCollect = 0;
    int32_t offLimit = 0;
    int32_t startLocations = 0;
    /** Nine (0x6db430). */
    std::vector<SolStartSlot> slots;
    /** The skirmish's game modes as bits (0x6024e1), from version 3004; else 1, as the reader sets it. */
    int32_t gameType = 1;
    /** From version 3004; else 2. */
    int32_t players = 2;
    /** From version 3011; else 0. */
    int32_t mapId = 0;

    /** The load bar's counts (0x5f3a30): each a name and a number. */
    std::vector<std::pair<std::string, int32_t>> loadBar;

    /** The world's settings before its objects. */
    int32_t entitySequence = 0;
    /**
     * The world's extent (0x482a60), x's least and greatest, then y's,
     * then z's (0x4829d0), and a flag: set, six more follow, an
     * extent the objects' x and z are mapped into from this one (0x4823f0).
     * No map of the install sets it; the second extent isn't read, so a
     * map with one is refused.
     */
    float extent[6] = {};
    bool extentFlag = false;
    std::string backgroundArt;
    float backgroundIntensity = 0;
    std::string starfieldOdf;
    float starfieldTransform[12] = {};
    float starfieldIntensity = 0;
    float starfieldColor = 0;
    std::string raceName;

    /** The count before the objects, which there are as many of. */
    int32_t objectCount = 0;
    std::vector<SolObject> objects;

    /** The mission's class, script and rules ([AiMission], 0x40faa7), when its records were found. */
    std::optional<std::string> missionClass;
    std::string missionScript;
    std::string missionRules;

    /** The AI's paths, in the map's order: none when the mission's records weren't found or the paths' records aren't as below. */
    std::vector<SolPath> paths;
    /** Whether the paths' records were found and read, if only a count of 0. */
    bool pathsRead = false;

    /** Records read by name, to the mission's; the rest are the objects' class parts and what follows them. */
    size_t namedRecords = 0;
    /** The paths' records. */
    size_t pathRecords = 0;
};

/**
 * Reads a map. The text lines must give `version` and `BinaryMode` true;
 * then every record must fit the file and end at its end.
 * @return An error for a text-mode map, a version the program refuses
 *         (below 2198, 0x5f4a9d), a description version other than 5, a
 *         saved game, a record of the wrong type or size where a named one
 *         is read, or objects that aren't as many as the map says; the
 *         reason says which and where.
 */
Error readSol(const std::vector<uint8_t> &file, SolMap &out);

/** A record's bytes as text, up to a NUL. */
std::string solText(const std::vector<uint8_t> &file, const SolRecord &record);

} // namespace reluva::stlegacy
