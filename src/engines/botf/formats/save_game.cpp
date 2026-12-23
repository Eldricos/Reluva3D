// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/formats/save_game.h"

#include "common/bytes.h"
#include "common/text.h"
#include "engines/botf/formats/alt_res.h"
#include "engines/botf/formats/save_layout.h"

#include <algorithm>
#include <initializer_list>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::botf {

namespace {

using namespace saved;

// One of the archive's files, decompressed; empty files are allowed.
// techinfo's window starts full of zeros, the others' of spaces.
Error readFile(const AltResArchive &save, const char *name, std::vector<uint8_t> &out) {
    const std::string wanted = normalizeArchiveName(name);
    for (const AltResArchive::Entry &e : save.entries())
        if (normalizeArchiveName(e.name) == wanted)
            return save.read(e, out, wanted == normalizeArchiveName("techinfo") ? 0 : kTextWindowFill);
    return Error::fail(std::string("no ") + name);
}

// Opens the save at `path` and reads its files `names` into `out`, in
// order; an error names the save.
Error readFiles(const std::filesystem::path &path, std::initializer_list<const char *> names,
                std::initializer_list<std::vector<uint8_t> *> out) {
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    auto file = out.begin();
    for (const char *name : names)
        if (Error err = readFile(save, name, **file++))
            return Error::fail(path.string() + ": " + err.message);
    return Error::success();
}

Error readSectors(const std::vector<uint8_t> &d, SavedGalaxy &g) {
    if (d.size() % kSectorSize || d.empty())
        return Error::fail("sector.lst isn't whole sectors");
    const size_t count = d.size() / kSectorSize;
    // The last sector's row and column give the grid's size.
    const size_t last = (count - 1) * kSectorSize;
    g.height = s32(d, last) + 1;
    g.width = s32(d, last + 4) + 1;
    if (g.width <= 0 || g.height <= 0 || size_t(g.width) * size_t(g.height) != count)
        return Error::fail("sector.lst isn't a grid");
    g.sectors.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const size_t at = i * kSectorSize;
        if (s32(d, at) != int(i) / g.width || s32(d, at + 4) != int(i) % g.width)
            return Error::fail("sector.lst's sectors aren't in order");
        SavedSector &s = g.sectors[i];
        s.starbase = s16(d, at + 8);
        s.stellarObject = s16(d, at + 10);
        s.system = s16(d, at + 12);
        s.claims = readLE16(&d[at + 14]);
        s.explored = readLE64(&d[at + 40]);
        s.revealed = readLE64(&d[at + 48]);
        for (size_t e = 0; e < s.scanStrength.size(); ++e)
            s.scanStrength[e] = s32(d, at + 0x40 + e * 4);
    }
    return Error::success();
}

Error readSystems(const std::vector<uint8_t> &d, SavedGalaxy &g) {
    for (size_t at = 0; at < d.size();) {
        if (d.size() - at < kSystemSize)
            return Error::fail("systInfo ends in a system");
        SavedSystem s;
        s.control = s32(d, at + 4);
        s.name = field(d, at + 0x08, 40);
        s.starType = d[at + 0x31];
        s.starAnimation = field(d, at + 0x32, 5);
        s.population = s32(d, at + 0x40);
        s.residentRace = s16(d, at + 0x44);
        s.controllingRace = s32(d, at + 0x4C);
        // 0x23, a race past the last, is no one.
        if (s.controllingRace == 0x23)
            s.controllingRace = -1;
        const int planets = s16(d, at + 0x6A);
        const int specials = s16(d, at + 0x6C);
        s.dilithium = s16(d, at + 0x6E);
        for (size_t i = 0; i < s.workers.size(); ++i)
            s.workers[i] = s32(d, at + 0x54 + 4 * i);
        s.buildOrder = s32(d, at + 0x80);
        s.building = s16(d, at + 0x88);
        s.ship = s16(d, at + 0x90);
        // Kept as ten times what the screen shows.
        s.maxPopulation = s32(d, at + 0xBC) / 10;
        s.food = s32(d, at + 0x2AC);
        s.industry = s32(d, at + 0x2C4);
        s.energy = s16(d, at + 0x2B6);
        s.energyUsed = s16(d, at + 0x2B8);
        s.intelligence = s32(d, at + 0x2D8);
        s.research = s32(d, at + 0x2C8);
        s.taxes = s32(d, at + 0x2BC);
        s.morale = s32(d, at + 0x2DC);
        // 32767 for a line it has no building in.
        for (size_t i = 0; i < s.mainBuildings.size(); ++i)
            if (const int b = s16(d, at + 0x2F8 + 2 * i); b != 0x7FFF)
                s.mainBuildings[i] = b;
        s.mapX = s32(d, at + 0x78);
        s.mapY = s32(d, at + 0x7C);
        const int tradeRoutes = d[at + 0x308] + d[at + 0x309];
        if (s32(d, at) != int(g.systems.size()) || planets < 0 || specials < 0)
            return Error::fail("systInfo's system " + std::to_string(g.systems.size()) + " isn't one");
        const size_t size = kSystemSize + size_t(planets) * (kPlanetSize + 4) + size_t(specials) * kSpecialSize +
                            size_t(tradeRoutes) * 4 + (s.control == 2 ? kProductionQueueSize : 0);
        if (d.size() - at < size)
            return Error::fail("systInfo ends in a system");
        // The production queue is the record's last part: four items of
        // 24 bytes, how many are queued, a word always 1, and whether the
        // first is to be bought.
        if (s.control == 2) {
            const size_t q = at + size - kProductionQueueSize;
            const int queued = std::clamp(s32(d, q + kQueueCountAt), 0, kQueueItems);
            for (int k = 0; k < queued; ++k) {
                const size_t item = q + size_t(k) * kQueueItemSize;
                s.queue.push_back({s32(d, item), s16(d, item + 8), s16(d, item + 16), s32(d, item + 20)});
            }
            s.buying = s32(d, at + size - 4) != 0;
        }
        for (int i = 0; i < planets; ++i) {
            const size_t p = at + kSystemSize + size_t(i) * kPlanetSize;
            SavedPlanet planet;
            planet.name = field(d, p, 40);
            // The game ends each planet's name with a line break.
            if (!planet.name.empty() && planet.name.back() == '\n')
                planet.name.pop_back();
            planet.animation = field(d, p + 0x28, 14);
            planet.size = s16(d, p + 0x38);
            planet.terraformNeeded = uint16_t(s16(d, p + 0x3A));
            planet.terraformDone = uint16_t(s16(d, p + 0x3C));
            planet.foodBonus = s16(d, p + 0x3E);
            planet.energyBonus = s16(d, p + 0x40);
            planet.growthBonus = s16(d, p + 0x42);
            planet.type = d[p + 0x48];
            planet.atmosphere = d[p + 0x49];
            s.planets.push_back(std::move(planet));
        }
        g.systems.push_back(std::move(s));
        at += size;
    }
    return Error::success();
}

Error readStellarObjects(const std::vector<uint8_t> &d, SavedGalaxy &g) {
    if (d.size() % kStellarSize)
        return Error::fail("stellInfo isn't whole objects");
    for (size_t at = 0; at < d.size(); at += kStellarSize) {
        SavedStellarObject o;
        o.type = s32(d, at);
        o.name = field(d, at + 4, 40);
        o.mapX = s32(d, at + 68);
        o.mapY = s32(d, at + 72);
        g.stellarObjects.push_back(std::move(o));
    }
    return Error::success();
}

} // namespace

Error readSaveSummary(const std::filesystem::path &path, SaveSummary &summary) {
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    summary = SaveSummary{};
    summary.name = text::windows1252ToUtf8(save.name());
    for (const AltResArchive::Entry &e : save.entries()) {
        if (normalizeArchiveName(e.name) != normalizeArchiveName("gameInfo"))
            continue;
        std::vector<uint8_t> info;
        if (Error err = save.read(e, info, kTextWindowFill))
            return err;
        if (info.size() < kUsed)
            return Error::fail(path.string() + ": gameInfo is too small");
        summary.description = field(info, kDescriptionAt, kDescriptionSize);
        const uint8_t *t = &info[kTurnAt];
        summary.turn = int(uint32_t(t[0] | t[1] << 8 | t[2] << 16) | uint32_t(t[3]) << 24);
        summary.multiplayer = info[kMultiplayerAt] != 0;
        if (info.size() > kEmpireAt && info[kEmpireAt] < 5)
            summary.empire = info[kEmpireAt];
        if (info.size() >= kGalaxySizeInfoAt + 4) {
            summary.galaxyShape = s32(info, kGalaxyShapeAt);
            summary.galaxySize = s32(info, kGalaxySizeInfoAt);
        }
        return Error::success();
    }
    return Error::fail(path.string() + " has no gameInfo");
}

Error readSavedGalaxy(const std::filesystem::path &path, SavedGalaxy &galaxy) {
    galaxy = SavedGalaxy{};
    std::vector<uint8_t> info;
    std::vector<uint8_t> sectors;
    std::vector<uint8_t> systems;
    std::vector<uint8_t> stellar;
    if (Error err =
            readFiles(path, {"galInfo", "sector.lst", "systInfo", "stellInfo"}, {&info, &sectors, &systems, &stellar}))
        return err;
    Error err = Error::success();
    if (info.size() < kGalInfoSize)
        err = Error::fail("galInfo is too small");
    if (!err)
        err = readSectors(sectors, galaxy);
    if (!err)
        err = readSystems(systems, galaxy);
    if (!err)
        err = readStellarObjects(stellar, galaxy);
    if (err)
        return Error::fail(path.string() + ": " + err.message);
    galaxy.size = s32(info, kGalaxySizeAt);
    // galInfo's counts and the sectors' indices must agree with the lists.
    if (s16(info, kSectorCountAt) != int(galaxy.sectors.size()) ||
        s16(info, kSystemCountAt) != int(galaxy.systems.size()) ||
        s16(info, kStellarCountAt) != int(galaxy.stellarObjects.size()))
        return Error::fail(path.string() + ": galInfo's counts don't match the galaxy's files");
    for (const SavedSector &s : galaxy.sectors)
        if (s.system >= int(galaxy.systems.size()) || s.stellarObject >= int(galaxy.stellarObjects.size()))
            return Error::fail(path.string() + ": a sector has a system or object that isn't there");
    return Error::success();
}

Error readSavedEmpires(const std::filesystem::path &path, std::array<SavedEmpire, 5> &empires) {
    empires = {};
    std::vector<uint8_t> info;
    if (Error err = readFiles(path, {"empsInfo"}, {&info}))
        return err;
    // A 444-byte entry an empire: its name and its leader's, then the
    // turn's figures as they are now (0x54) and as the turn began (0x98).
    constexpr size_t kEmpireSize = 444;
    if (info.size() < empires.size() * kEmpireSize)
        return Error::fail(path.string() + ": empsInfo is too small");
    for (size_t e = 0; e < empires.size(); ++e) {
        const size_t at = e * kEmpireSize;
        SavedEmpire &m = empires[e];
        m.name = field(info, at, 40);
        m.leader = field(info, at + 40, 40);
        m.credits = s32(info, at + 0x54);
        m.creditsPerTurn = s32(info, at + 0x58);
        m.dilithiumPerTurn = s32(info, at + 0x60);
        m.researchPoints = s32(info, at + 0x68);
        m.population = s32(info, at + 0x6C);
        // The rest as the Ultimate Editor lays it out (published).
        m.supportCost = s32(info, at + 0x5C);
        m.shipsBuilding = s32(info, at + 0x64);
        m.morale = s16(info, at + 0x74);
        m.intelligence = s32(info, at + 0x78);
        for (size_t o = 0; o < 5; ++o) {
            m.treatyStatus[o] = s32(info, at + 0x110 + o * 4);
            m.territoryAccess[o] = s32(info, at + 0x124 + o * 4) != 0;
            m.tradeAllowed[o] = s32(info, at + 0x138 + o * 4) != 0;
        }
        m.tradeRoutes = s32(info, at + 0x14C);
        m.knownRaces = readLE64(&info[at + 0x158]);
    }
    // Each empire's provinces: a count, then the systems' numbers.
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    for (size_t e = 0; e < empires.size(); ++e) {
        const std::string name = "provInfo" + std::to_string(e);
        if (!save.has(name))
            continue;
        std::vector<uint8_t> d;
        if (Error err = readFile(save, name.c_str(), d))
            return Error::fail(path.string() + ": " + err.message);
        const int count = d.size() >= 4 ? s32(d, 0) : 0;
        for (int i = 0; i < count && 4 + size_t(i) * 2 + 2 <= d.size(); ++i)
            empires[e].systems.push_back(s16(d, 4 + size_t(i) * 2));
    }
    return Error::success();
}

Error readSavedRaces(const std::filesystem::path &path, std::vector<SavedRace> &races) {
    races.clear();
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    if (!save.has("alienInfo"))
        return Error::success();
    std::vector<uint8_t> d;
    if (Error err = readFile(save, "alienInfo", d))
        return Error::fail(path.string() + ": " + err.message);
    // 64 bytes a race (published).
    for (size_t at = 0; at + kRaceSize <= d.size(); at += kRaceSize) {
        SavedRace r;
        r.alive = s16(d, at) != 0;
        r.homeSystem = s16(d, at + 0x18);
        r.knownRaces = readLE64(&d[at + 0x20]);
        for (size_t e = 0; e < r.treaty.size(); ++e)
            r.treaty[e] = s32(d, at + 0x28 + e * 4);
        r.status = s32(d, at + 0x3C);
        races.push_back(r);
    }
    return Error::success();
}

Error readSavedBuildings(const std::filesystem::path &path, std::vector<SavedSystem> &systems) {
    for (SavedSystem &s : systems)
        s.buildings.clear();
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    if (!save.has("strcInfo"))
        return Error::success();
    std::vector<uint8_t> d;
    if (Error err = readFile(save, "strcInfo", d))
        return Error::fail(path.string() + ": " + err.message);
    // For each system with buildings: its number and how many kinds, then
    // each kind's count, its building, how many are powered and 0.
    for (size_t at = 0; at + 4 <= d.size();) {
        const int system = s16(d, at);
        const int kinds = s16(d, at + 2);
        at += 4;
        if (kinds < 0 || size_t(kinds) * kBuildingSize > d.size() - at)
            return Error::fail(path.string() + ": strcInfo ends in a system's buildings");
        for (int k = 0; k < kinds; ++k, at += kBuildingSize)
            if (system >= 0 && size_t(system) < systems.size())
                systems[size_t(system)].buildings.push_back({s16(d, at + 2), s16(d, at), s16(d, at + 4)});
    }
    return Error::success();
}

Error readSavedShips(const std::filesystem::path &path, std::vector<SavedShip> &ships) {
    ships.clear();
    std::vector<uint8_t> head;
    std::vector<uint8_t> list;
    if (Error err = readFiles(path, {"GShipHead", "GShipList"}, {&head, &list}))
        return err;
    // The head as the task forces' (GWTForceHd).
    if (head.size() < 0x1C || s32(head, 0x10) != int(kShipSize) || s32(head, 0x18) < 0 ||
        size_t(s32(head, 0x18)) * kShipSize > list.size())
        return Error::fail(path.string() + ": GShipHead doesn't fit GShipList");
    for (int i = 0; i < s32(head, 0x18); ++i) {
        const size_t at = size_t(i) * kShipSize;
        SavedShip s;
        s.name = field(list, at, 40);
        s.race = s16(list, at + 0x28);
        s.id = s16(list, at + 0x2A);
        s.shields = s32(list, at + 0x38);
        s.hull = s32(list, at + 0x3C);
        s.experience = s32(list, at + 0x40);
        s.taskForce = s16(list, at + 0x50);
        s.shipClass = s32(list, at + 0x52);
        // The rest as the Ultimate Editor lays it out (published).
        s.beamAccuracyBonus = s32(list, at + 0x2C);
        s.torpedoAccuracyBonus = s32(list, at + 0x30);
        s.defenseBonus = s32(list, at + 0x34);
        s.experienceLevel = s32(list, at + 0x44);
        s.cloak = s32(list, at + 0x58);
        s.agility = s32(list, at + 0x5C);
        s.interception = s32(list, at + 0x60);
        s.bombing = s32(list, at + 0x64);
        s.construction = s32(list, at + 0x6C);
        s.groundCombat = s32(list, at + 0x70);
        ships.push_back(std::move(s));
    }
    return Error::success();
}

Error readSavedTaskForces(const std::filesystem::path &path, int width, std::vector<SavedTaskForce> &taskForces) {
    taskForces.clear();
    std::vector<uint8_t> head;
    std::vector<uint8_t> list;
    if (Error err = readFiles(path, {"GWTForceHd", "GWTForce"}, {&head, &list}))
        return err;
    // The head gives each entry's size (0x10) and how many are in use
    // (0x18), at the start of the list's room for more.
    if (head.size() < 0x1C || s32(head, 0x10) != int(kTaskForceSize) || s32(head, 0x18) < 0 ||
        size_t(s32(head, 0x18)) * kTaskForceSize > list.size())
        return Error::fail(path.string() + ": GWTForceHd doesn't fit GWTForce");
    for (int i = 0; i < s32(head, 0x18); ++i) {
        const size_t at = size_t(i) * kTaskForceSize;
        SavedTaskForce t;
        t.id = s16(list, at);
        t.ships = s32(list, at + 0x04);
        // Room for nine ships' numbers.
        for (int k = 0; k < std::min(t.ships, 9); ++k)
            t.shipIds.push_back(s32(list, at + 0x08 + 4 * size_t(k)));
        t.mission = s32(list, at + 0x2C);
        // The destination is a sector's number, row by row.
        if (const int target = s32(list, at + 0x30); target >= 0 && width > 0) {
            t.destinationX = target % width;
            t.destinationY = target / width;
        }
        t.owner = s32(list, at + 0x34);
        t.y = s32(list, at + 0x38);
        t.x = s32(list, at + 0x3C);
        // The rest as the Ultimate Editor lays it out (published).
        t.abilities = uint16_t(s16(list, at + 0x40));
        t.firstColonyShip = s32(list, at + 0x44);
        t.unknown48 = s32(list, at + 0x48);
        t.control = s32(list, at + 0x4C);
        t.production = s16(list, at + 0x50);
        t.scanRange = s16(list, at + 0x52);
        t.orderId = s32(list, at + 0x54);
        t.range = readDouble(list, at + 0x58);
        t.speed = readDouble(list, at + 0x60);
        t.cloaked = s32(list, at + 0x68) != 0;
        taskForces.push_back(t);
    }
    return Error::success();
}

Error readSavedResearch(const std::filesystem::path &path, SavedResearch &research) {
    research = {};
    std::vector<uint8_t> info;
    if (Error err = readFiles(path, {"techinfo"}, {&info}))
        return err;
    // A count and an index of every race, then the five empires' 20-byte
    // entries, their shares 6 bytes in.
    constexpr size_t kFirst = 2 + 2 * kRaceCount;
    constexpr size_t kEntrySize = 20;
    if (info.size() < kFirst + research.size() * kEntrySize)
        return Error::fail(path.string() + ": techinfo is too small");
    for (size_t e = 0; e < research.size(); ++e)
        for (size_t f = 0; f < research[e].size(); ++f)
            research[e][f] = s16(info, kFirst + e * kEntrySize + 6 + 2 * f);
    return Error::success();
}

Error readSavedTechnology(const std::filesystem::path &path, std::array<SavedTechnology, 5> &technology) {
    technology = {};
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    if (!save.has("techinfo"))
        return Error::success();
    std::vector<uint8_t> info;
    if (Error err = readFile(save, "techinfo", info))
        return Error::fail(path.string() + ": " + err.message);
    // The races in the game and an index of every race; the five empires'
    // research shares, 20 bytes each; 8 bytes for each minor race; then
    // an entry for each race, the rest shared out evenly: its race, its
    // fields' levels 4 bytes in, 8 bytes apart, and a bit for each
    // building it may build from 60 bytes in.
    constexpr size_t kSharesSize = 20;
    constexpr size_t kMinorSize = 8;
    constexpr size_t kLevelsAt = 4;
    constexpr size_t kLevelSize = 8;
    constexpr size_t kBuildableAt = 60;
    const int races = info.size() >= 2 ? s16(info, 0) : 0;
    const size_t first = 2 + 2 * kRaceCount + technology.size() * kSharesSize +
                         size_t(std::max(0, races - int(technology.size()))) * kMinorSize;
    if (races <= 0 || info.size() < first || (info.size() - first) % size_t(races) ||
        (info.size() - first) / size_t(races) < kBuildableAt)
        return Error::fail(path.string() + ": techinfo's entries don't fit");
    const size_t entry = (info.size() - first) / size_t(races);
    for (size_t at = first; at < info.size(); at += entry) {
        const int race = s16(info, at);
        if (race < 0 || size_t(race) >= technology.size())
            continue;
        SavedTechnology &t = technology[size_t(race)];
        for (size_t f = 0; f < t.levels.size(); ++f)
            t.levels[f] = s16(info, at + kLevelsAt + f * kLevelSize);
        t.buildable.resize((entry - kBuildableAt) * 8);
        for (size_t b = 0; b < t.buildable.size(); ++b)
            t.buildable[b] = (info[at + kBuildableAt + b / 8] >> (b % 8)) & 1;
    }
    return Error::success();
}

Error readSavedOrders(const std::filesystem::path &path, std::vector<SavedOrder> &orders) {
    orders.clear();
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    if (!save.has("ordInfo"))
        return Error::success();
    std::vector<uint8_t> d;
    if (Error err = readFile(save, "ordInfo", d))
        return Error::fail(path.string() + ": " + err.message);
    // Each order: a 32-byte head (its id, turn, race, type and how long
    // the rest is), then the rest, as its type lays it out.
    constexpr size_t kHeadSize = 32;
    for (size_t at = 0; at < d.size();) {
        const int32_t size = d.size() - at >= kHeadSize ? s32(d, at + 0x1C) : -1;
        if (size < 0 || d.size() - at - kHeadSize < size_t(size))
            return Error::fail(path.string() + ": ordInfo ends in an order");
        SavedOrder o;
        o.id = s32(d, at);
        o.turn = s32(d, at + 4);
        o.race = s16(d, at + 8);
        o.type = s32(d, at + 0x10);
        const size_t c = at + kHeadSize;
        auto has = [&](size_t bytes) { return size_t(size) >= bytes; };
        switch (SavedOrder::Type(o.type)) {
        case SavedOrder::Type::kEconomy:
            if (has(24)) {
                o.buy = s32(d, c);
                o.system = s16(d, c + 4);
                // 0x7FFF for none.
                o.building = s16(d, c + 8) == 0x7FFF ? -1 : s16(d, c + 8);
                o.buildOrder = s32(d, c + 16);
                o.ship = s16(d, c + 20);
            }
            break;
        case SavedOrder::Type::kResearch:
            for (size_t i = 0; i < o.values.size() && has(2 * i + 2); ++i)
                o.values[i] = s16(d, c + 2 * i);
            break;
        case SavedOrder::Type::kMilitary:
            if (has(30)) {
                o.destinationY = s32(d, c + 4);
                o.destinationX = s32(d, c + 8);
                o.mission = s32(d, c + 20);
                o.taskForce = s16(d, c + 28);
            }
            break;
        case SavedOrder::Type::kLabor:
            if (has(24)) {
                o.system = s32(d, c);
                for (size_t i = 0; i < 5; ++i)
                    o.values[i] = s32(d, c + 4 + 4 * i);
            }
            break;
        default:
            break;
        }
        orders.push_back(o);
        at = c + size_t(size);
    }
    return Error::success();
}

Error readSavedResults(const std::filesystem::path &path, std::vector<SavedResult> &results) {
    results.clear();
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    const AltResArchive::Entry *entry = nullptr;
    for (const AltResArchive::Entry &e : save.entries())
        if (normalizeArchiveName(e.name) == normalizeArchiveName("result.lst"))
            entry = &e;
    // Without the file, there were no results.
    if (!entry)
        return Error::success();
    std::vector<uint8_t> d;
    if (Error err = save.readStored(*entry, d))
        return err;
    // Chunks: each the address it loads at, its size decoded and stored,
    // then its LZSS data. The first holds the number of results; each
    // result is a 40-byte header chunk and its content's chunks.
    std::vector<std::vector<uint8_t>> chunks;
    for (size_t at = 0; at + kChunkHeaderSize <= d.size();) {
        const uint32_t size = uint32_t(s32(d, at + 4));
        const uint32_t stored = uint32_t(s32(d, at + 8));
        at += kChunkHeaderSize;
        if (stored > d.size() - at)
            return Error::fail(path.string() + ": result.lst's chunk runs past its end");
        std::vector<uint8_t> &chunk = chunks.emplace_back();
        if (Error err = decompressLzss(&d[at], stored, size, chunk))
            return Error::fail(path.string() + ": result.lst: " + err.message);
        at += stored;
    }
    if (chunks.empty() || chunks.front().size() < 4)
        return Error::fail(path.string() + ": result.lst has no count");
    const int count = s32(chunks.front(), 0);
    for (size_t i = 1; i < chunks.size() && int(results.size()) < count; ++i) {
        const std::vector<uint8_t> &c = chunks[i];
        if (c.size() != kResultHeaderSize)
            continue;
        SavedResult r;
        r.race = s16(c, 4);
        r.kind = s16(c, 8);
        r.eventValue = s32(c, 16);
        r.content = s16(c, 22);
        results.push_back(r);
    }
    return Error::success();
}

Error readSavedOutposts(const std::filesystem::path &path, std::vector<SavedOutpost> &outposts) {
    outposts.clear();
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    if (!save.has("starBaseInfo"))
        return Error::success();
    std::vector<uint8_t> d;
    if (Error err = readFile(save, "starBaseInfo", d))
        return Error::fail(path.string() + ": " + err.message);
    // Its row and column (0x30, 0x34) repeat its sector's number.
    for (size_t at = 0; at + kOutpostSize <= d.size(); at += kOutpostSize) {
        SavedOutpost o;
        o.name = field(d, at, 40);
        o.owner = s16(d, at + 0x28);
        o.sector = s16(d, at + 0x2A);
        o.role = s16(d, at + 0x2C);
        o.shipClass = s16(d, at + 0x2E);
        o.buildCost = readDouble(d, at + 0x38);
        o.constructed = readDouble(d, at + 0x40);
        o.unknown48 = s32(d, at + 0x48);
        o.hitPoints = s32(d, at + 0x4C);
        outposts.push_back(std::move(o));
    }
    return Error::success();
}

Error readSavedTreaties(const std::filesystem::path &path, std::vector<SavedTreaty> &treaties, int &nextNumber) {
    treaties.clear();
    nextNumber = 0;
    AltResArchive save;
    if (Error err = save.open(path))
        return err;
    if (!save.has("treaty"))
        return Error::success();
    std::vector<uint8_t> d;
    if (Error err = readFile(save, "treaty", d))
        return Error::fail(path.string() + ": " + err.message);
    if (d.size() < kTreatyHeaderSize)
        return Error::fail(path.string() + ": treaty is too small");
    const int count = s32(d, 0);
    nextNumber = s32(d, 4);
    for (int i = 0; i < count; ++i) {
        const size_t at = kTreatyHeaderSize + size_t(i) * kTreatySize;
        if (at + kTreatySize > d.size())
            return Error::fail(path.string() + ": treaty ends in a treaty");
        SavedTreaty t;
        t.name = field(d, at, 40);
        t.unknown28 = s32(d, at + 0x28);
        t.number = s32(d, at + 0x2C);
        t.type = s32(d, at + 0x30);
        t.from = s16(d, at + 0x34);
        t.to = s16(d, at + 0x36);
        t.startTurn = s32(d, at + 0x3C);
        t.duration = s32(d, at + 0x38);
        t.endTurn = s32(d, at + 0x40);
        treaties.push_back(std::move(t));
    }
    return Error::success();
}

Error readSavedCounters(const std::filesystem::path &path, SavedGame &game) {
    std::vector<uint8_t> ships;
    std::vector<uint8_t> forces;
    if (Error err = readFiles(path, {"ShipCntr", "TForceCntr"}, {&ships, &forces}))
        return err;
    if (ships.size() < 4 || forces.size() < 4)
        return Error::fail(path.string() + ": ShipCntr or TForceCntr is too small");
    game.nextShipId = s32(ships, 0);
    game.nextTaskForceId = s32(forces, 0);
    return Error::success();
}

Error readSavedGame(const std::filesystem::path &path, SavedGame &game) {
    game = SavedGame{};
    if (Error err = readSaveSummary(path, game.summary))
        return err;
    if (Error err = readSavedGalaxy(path, game.galaxy))
        return err;
    if (Error err = readSavedOutposts(path, game.galaxy.outposts))
        return err;
    if (Error err = readSavedEmpires(path, game.empires))
        return err;
    if (Error err = readSavedShips(path, game.ships))
        return err;
    if (Error err = readSavedTaskForces(path, game.galaxy.width, game.taskForces))
        return err;
    if (Error err = readSavedCounters(path, game))
        return err;
    if (Error err = readSavedTreaties(path, game.treaties, game.nextTreatyNumber))
        return err;
    if (Error err = readSavedRaces(path, game.races))
        return err;
    if (Error err = readSavedBuildings(path, game.galaxy.systems))
        return err;
    if (Error err = readSavedTechnology(path, game.technology))
        return err;
    if (Error err = readSavedOrders(path, game.orders))
        return err;
    return readSavedResults(path, game.results);
}

} // namespace reluva::botf
