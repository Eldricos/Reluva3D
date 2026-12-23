// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/exe_image.h"
#include "engines/newworlds/x86_calls.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::newworlds {

// The mission tables of the release STNW.exe (build of 17 Aug 2000), read
// from the static initializers that build them (x86_calls.h). See
// docs/formats/newworlds/exe-tables.md for the records and their fields.
// The constructor addresses below are that build's; another build would
// need its own.
namespace exector {
constexpr uint32_t Level = 0x4bda50;        // a level: name, map, planet, data, ...
constexpr uint32_t LevelData = 0x582c77;    // (0, 0, the 7 sides' setups)
constexpr uint32_t SideSetup = 0x582acc;    // one side's tables (21 arguments)
constexpr uint32_t Posture = 0x582912;      // 7 x (stance, attack tolerance)
constexpr uint32_t Stock = 0x57ccff;        // a starting stock: a chain of units
constexpr uint32_t StockUnit = 0x5babf0;    // (material, amount in kg), linked to the previous unit
constexpr uint32_t List = 0x500af0;         // (count, first entry): databases, pass/fail bindings
constexpr uint32_t Briefing = 0x4bda20;     // (first scene, count)
constexpr uint32_t Scene = 0x4de050;        // a briefing scene (15 arguments)
constexpr uint32_t Construct = 0x58229a;    // a starting object: type, position, name, ...
constexpr uint32_t Staff = 0x57cbe6;        // an officer
constexpr uint32_t Research = 0x5821c4;     // a research topic
constexpr uint32_t Raid = 0x5810c4;         // a capture or scan raid director
constexpr uint32_t BuildEntry = 0x5b9140;   // a build-menu entry
constexpr uint32_t Cost = 0x5ae5fa;         // a type's cost: (type, build value, a chain of units)
constexpr uint32_t Planet = 0x4ddfc0;       // a planet record (14 arguments)
} // namespace exector

// Tables at fixed addresses in that build.
namespace exeaddr {
constexpr uint32_t LevelFlow = 0x659f60;      // per level number: prev[6], next[6] by alignment
constexpr int LevelFlowCount = 49;
constexpr uint32_t PortraitsSmall = 0x651264; // per actor type: resource id
constexpr uint32_t PortraitsLarge = 0x65175c;
constexpr int ActorTypes = 318;
constexpr uint32_t TileSets = 0x65c054;       // per terrain 1-6: 60 metamodel ids by tile slot
constexpr int TileSlots = 60;
constexpr uint32_t SkySets = 0x65c0d0;        // per sky 1-12: (main model, band model)
constexpr int Skies = 12;
constexpr uint32_t DecorModels = 0x65c404;    // per decor set 1-6: 32 metamodel ids by slot
constexpr uint32_t DecorShadows = 0x65c6a0;
constexpr uint32_t DecorLowDetail = 0x65c9bc; // texture-set ids
constexpr int DecorSlots = 32;
constexpr int Terrains = 6;
constexpr uint32_t DialogSlots = 0x6580a0;    // 8 x (id, x, y, w, h) on a 640 x 480 screen; slot 0 is none (-1)
constexpr int DialogSlotCount = 8;
} // namespace exeaddr

// One side of a level (slot 0 Federation ... 6).
struct ExeSide {
    int slot = 0;
    uint32_t address = 0;
    const X86Call* setup = nullptr;
    std::vector<const X86Call*> lobbyists, directors, constructs, research, staff, pass, fail;
    std::vector<std::string> selectionSets; // named objects (UTF-8)
    bool hasPosture = false;
    std::array<int, 7> stance{}, tolerance{}; // toward each slot
    bool hasStock = false;
    std::vector<std::pair<int, uint32_t>> stock; // (material 1-6, kg); material 0 entries dropped
    uint32_t preTriggers = 0; // the race's table of things unlocked at the start
};

struct ExeBuildEntry {
    uint32_t address = 0;
    std::string name;        // "Federation cargo bee"
    int triggers = 0;        // times its name must be sent before it shows in the menu
    int type = 0;            // the actor type it builds
    std::array<int, 4> needs{}; // actor types (buildings, upgrades, labs) it needs; 1: nothing
};

struct ExeCost {
    int type = 0;
    uint32_t value = 0;      // build value (time)
    std::vector<std::pair<int, uint32_t>> units; // (material 1-6, kg)
};

struct ExePlanet {
    uint32_t address = 0;
    const X86Call* record = nullptr;
    int terrain = 0, sky = 0;
    std::array<int, 3> decor{};     // decor model, shadow and low-detail set
    int systemType = 0;             // the star system's actor type
    uint32_t systemModel = 0;       // its metamodel id
    std::array<uint32_t, 4> ambientSounds{}; // resource ids; 0: none
    std::array<float, 3> fog{}, ambient{}, diffuse{}; // red, green, blue
};

struct ExeLevel {
    std::string name;        // "Federation Level 01"
    uint32_t address = 0;
    const X86Call* record = nullptr;
    uint32_t map = 0;        // resource id of the .gmf
    int planet = 0;          // index into the planet records
    std::array<uint32_t, 6> strings{}; // string-table resource id per alignment (0: none)
    std::array<std::vector<const X86Call*>, 6> briefing; // scenes per alignment
    std::vector<ExeSide> sides;
};

class ExeTables {
public:
    Error load(const std::filesystem::path& path);

    const ExeImage& exe() const { return exe_; }
    const std::vector<X86Call>& calls() const { return calls_; }
    int indexOf(const X86Call* c) const { return c ? int(c - calls_.data()) : -1; }

    // The call that built the object at addr: a constructor called with
    // this == addr (one with arguments if there are several), or the call
    // whose local object was copied there; nullptr if none.
    const X86Call* builder(uint32_t addr) const;
    // count objects of an array starting at addr, stride bytes apart (0:
    // the distance to the next built object). Entries no call built are
    // left out.
    std::vector<const X86Call*> table(uint32_t addr, int count, uint32_t stride = 0) const;
    // A starting stock's (material, kg) units, from its Stock call.
    std::vector<std::pair<int, uint32_t>> stockUnits(const X86Call& stock) const;
    // An argument as a constant, if it is one.
    static bool imm(const X86Call& c, size_t i, uint32_t& out);
    static uint32_t immOr(const X86Call& c, size_t i, uint32_t fallback = 0);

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
    ExeImage exe_;
    std::vector<X86Call> calls_;
    std::unordered_map<uint32_t, uint32_t> stored_; // address -> first constant stored there
    std::unordered_map<uint32_t, int> builders_; // object address -> call index
    std::vector<uint32_t> builtAddresses_;       // sorted
};

} // namespace reluva::newworlds
