// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/formats/exe_image.h"
#include "engines/newworlds/formats/x86_calls.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::newworlds {

// The mission tables of the release STNW.exe (build of 17 Aug 2000), read
// from the static initializers that build them (x86_calls.h). See
// docs/engines/newworlds/formats/exe-tables.md for the records and their fields.
// The constructor addresses below are that build's; another build would
// need its own.
namespace builders {
constexpr uint32_t kLevel = 0x4bda50;       // a level: name, map, planet, data, ...
constexpr uint32_t kLevelData = 0x582c77;   // (0, 0, the 7 sides' setups)
constexpr uint32_t kSideSetup = 0x582acc;   // one side's tables (21 arguments)
constexpr uint32_t kStances = 0x582912;     // 7 x (stance, attack tolerance)
constexpr uint32_t kStock = 0x57ccff;       // a starting stock: a chain of units
constexpr uint32_t kStockUnit = 0x5babf0;   // (material, amount in kg), linked to the previous unit
constexpr uint32_t kList = 0x500af0;        // (count, first entry): the build lists, the pass and fail lists
constexpr uint32_t kBriefing = 0x4bda20;    // (first scene, count)
constexpr uint32_t kScene = 0x4de050;       // a briefing scene (15 arguments)
constexpr uint32_t kStartObject = 0x58229a; // a starting object: type, position, name, ...
constexpr uint32_t kOfficer = 0x57cbe6;     // an officer
constexpr uint32_t kResearch = 0x5821c4;    // a research topic
constexpr uint32_t kRaid = 0x5810c4;        // a raid: a script node watching a group's capture or scan
constexpr uint32_t kBuildEntry = 0x5b9140;  // a build-menu entry
constexpr uint32_t kCost = 0x5ae5fa;        // a type's cost: (type, build value, a chain of units)
constexpr uint32_t kPlanet = 0x4ddfc0;      // a planet record (14 arguments)
} // namespace builders

// Tables at fixed addresses in that build.
namespace exeaddr {
constexpr uint32_t kLevelFlow = 0x659f60; // per level number: prev[6], next[6] by alignment
constexpr int kLevelFlowCount = 49;
constexpr uint32_t kPortraitsSmall = 0x651264; // per actor type: resource id
constexpr uint32_t kPortraitsLarge = 0x65175c;
constexpr int kActorTypes = 318;
constexpr uint32_t kTileSets = 0x65c054; // per terrain 1-6: 60 model description ids by tile slot
constexpr int kTileSlots = 60;
constexpr uint32_t kSkySets = 0x65c0d0; // per sky 1-12: (main model, band model)
constexpr int kSkies = 12;
constexpr uint32_t kDecorModels = 0x65c404; // per decor set 1-6: 32 model description ids by slot
constexpr uint32_t kDecorShadows = 0x65c6a0;
constexpr uint32_t kDecorLowDetail = 0x65c9bc; // texture-set ids
constexpr int kDecorSlots = 32;
constexpr int kTerrains = 6;
constexpr uint32_t kDialogSlots = 0x6580a0; // 8 x (id, x, y, w, h) on a 640 x 480 screen; slot 0 is none (-1)
constexpr int kDialogSlotCount = 8;
} // namespace exeaddr

// One side of a level (slot 0 Federation ... 6).
struct ExeSide {
    int slot = 0;
    uint32_t address = 0;
    const X86Call *setup = nullptr;
    std::vector<const X86Call *> orders;      // the AI's unit orders
    std::vector<const X86Call *> scriptNodes; // timers, raids, scans, spawners, top-ups
    std::vector<const X86Call *> startObjects;
    std::vector<const X86Call *> research;
    std::vector<const X86Call *> officers;
    std::vector<const X86Call *> pass;
    std::vector<const X86Call *> fail;
    std::vector<std::string> selectionSets; // named objects (UTF-8)
    bool hasStances = false;
    // toward each slot
    std::array<int, 7> stance{};
    std::array<int, 7> tolerance{};
    bool hasStock = false;
    std::vector<std::pair<int, uint32_t>> stock; // (material 1-6, kg); material 0 entries dropped
    uint32_t startUnlocks = 0;                   // the race's table of things unlocked at the start
};

struct ExeBuildEntry {
    uint32_t address = 0;
    std::string name;           // "Federation cargo bee"
    int locks = 0;              // times its name must be sent before it shows in the menu
    int type = 0;               // the actor type it builds
    std::array<int, 4> needs{}; // actor types (buildings, upgrades, labs) it needs; 1: nothing
};

struct ExeCost {
    int type = 0;
    uint32_t value = 0;                          // build value (time)
    std::vector<std::pair<int, uint32_t>> units; // (material 1-6, kg)
};

struct ExePlanet {
    uint32_t address = 0;
    const X86Call *record = nullptr;
    int terrain = 0;
    int sky = 0;
    std::array<int, 3> decor{};              // decor model, shadow and low-detail set
    int systemType = 0;                      // the star system's actor type
    uint32_t systemModel = 0;                // its model description id
    std::array<uint32_t, 4> ambientSounds{}; // resource ids; 0: none
    // red, green, blue
    std::array<float, 3> fog{};
    std::array<float, 3> ambient{};
    std::array<float, 3> diffuse{};
};

struct ExeLevel {
    std::string name; // "Federation Level 01"
    uint32_t address = 0;
    const X86Call *record = nullptr;
    uint32_t map = 0;                                     // resource id of the .gmf
    int planet = 0;                                       // index into the planet records
    std::array<uint32_t, 6> strings{};                    // string-table resource id per alignment (0: none)
    std::array<std::vector<const X86Call *>, 6> briefing; // scenes per alignment
    std::vector<ExeSide> sides;
};

class ExeTables {
public:
    Error load(const std::filesystem::path &path);

    const ExeImage &exe() const { return _exe; }
    const std::vector<X86Call> &calls() const { return _calls; }
    int indexOf(const X86Call *c) const { return c ? int(c - _calls.data()) : -1; }

    // The call that built the object at addr: a constructor called with
    // this == addr (one with arguments if there are several), or the call
    // whose local object was copied there; nullptr if none.
    const X86Call *builder(uint32_t addr) const;
    // count objects of an array starting at addr, stride bytes apart (0:
    // the distance to the next built object). Entries no call built are
    // left out.
    std::vector<const X86Call *> table(uint32_t addr, int count, uint32_t stride = 0) const;
    // A starting stock's (material, kg) units, from its Stock call.
    std::vector<std::pair<int, uint32_t>> stockUnits(const X86Call &stock) const;
    // An argument as a constant, if it is one.
    static bool imm(const X86Call &c, size_t i, uint32_t &out);
    static uint32_t immOr(const X86Call &c, size_t i, uint32_t fallback = 0);

    std::vector<ExeLevel> levels() const;
    std::vector<ExeBuildEntry> buildEntries() const;
    std::vector<ExeCost> costs() const;
    std::vector<ExePlanet> planets() const;
    // count 4-byte words at addr as the program starts: from the file, or
    // the constant its initializers store there.
    std::vector<uint32_t> words(uint32_t addr, int count) const;
    uint32_t word(uint32_t addr) const;
    // A table of pointers indexed 0..count (entry 0 unused), each to n words;
    // empty for a null entry.
    std::vector<std::vector<uint32_t>> indexedTables(uint32_t addr, int count, int n) const;

private:
    ExeImage _exe;
    std::vector<X86Call> _calls;
    std::unordered_map<uint32_t, uint32_t> _stored; // address -> first constant stored there
    std::unordered_map<uint32_t, int> _builders;    // object address -> call index
    std::vector<uint32_t> _builtAddresses;          // sorted
};

} // namespace reluva::newworlds
