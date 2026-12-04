// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sfc/formats/ship_list.h"

#include <cctype>
#include <cstdlib>
#include <optional>

namespace reluva::sfc {

// The game's own lists, in its order: a name's place is what it stores.
// 1.0's tables are at 0x7afbd8, 0x7aec28, 0x7aecf0, 0x7aecd0, 0x7aed44,
// 0x7b3088 and 0x7b32b0.
const std::array<std::string_view, 18> ShipList::kRaces = {
    "Federation", "Klingon", "Romulan", "Lyran", "Hydran",    "Gorn",  "ISC",     "Mirak",  "Orion",
    "Monster",    "Tholian", "LDR",     "WYN",   "Jindarian", "Andro", "Neutral", "Mirror", "All Races"};
const std::array<std::string_view, 42> ShipList::kHullTypes = {
    "FF",   "DD",   "CL",       "CA",     "DN",    "F",     "SB",  "BS",  "BT",     "KLP", "KDP",
    "KSD",  "MAM",  "MSG",      "MDM",    "MLC",   "MMT",   "MSS", "XMN", "FTR",    "SHT", "Planet",
    "Moon", "Star", "Asteroid", "Plasma", "Drone", "KDEAD", "ASF", "ABH", "AWH",    "FSH", "KSH",
    "RSH",  "LSH",  "HSH",      "GSH",    "ISH",   "ZSH",   "OSH", "BOX", "UNKNOWN"};
const std::array<std::string_view, 20> ShipList::kClassTypes = {"SHUTTLE",
                                                                "PF",
                                                                "FREIGHTER",
                                                                "CARRIER",
                                                                "FRIGATE",
                                                                "DESTROYER",
                                                                "WAR_DESTROYER",
                                                                "LIGHT_CRUISER",
                                                                "NEW_HEAVY_CRUISER",
                                                                "HEAVY_CRUISER",
                                                                "HEAVY_BATTLECRUISER",
                                                                "DREADNOUGHT",
                                                                "BATTLESHIP",
                                                                "LISTENING_POST",
                                                                "BASE_STATION",
                                                                "BATTLE_STATION",
                                                                "STARBASE",
                                                                "MONSTER",
                                                                "PLANET",
                                                                "SPECIAL"};
const std::array<std::string_view, 8> ShipList::kRoles = {"C", "D", "K", "KM", "M", "S", "R", "NT"};
const std::array<std::string_view, 9> ShipList::kTurnModes = {"AA", "A", "B", "C", "D", "E", "F", "G", "H"};

namespace {

// 2.0.3.6 adds the last three (its table at 0x825998).
constexpr std::array<std::string_view, 41> kWeapons = {
    "Phot", "PhoF", "Dis1", "Dis2", "Dis3", "Dis4", "DisF",  "Fus",  "FusF",     "HB",       "Hellf",
    "PlaR", "PlaS", "PlaG", "PlaF", "PlaI", "PlaD", "ESG",   "PPD",  "Shuttles", "Fighters", "DroA",
    "DroB", "DroC", "DroD", "DroE", "DroF", "DroG", "DroH",  "DroI", "DroVI",    "Opt",      "OptW",
    "Ph1",  "Ph2",  "Ph3",  "PhG",  "Ph4",  "ADD6", "ADD12", "ADD30"};
// 2.0.3.6 adds the last two (its table at 0x825bc0).
constexpr std::array<std::string_view, 37> kArcs = {
    "1",  "2",   "3",   "Arc360", "Arc240", "Arc210", "Arc180", "Arc120", "FA",   "RS",  "FRR", "FLL", "FH",
    "RH", "LS",  "FX",  "RX",     "RRR",    "LLR",    "FAR",    "FAL",    "ALL",  "RW",  "LW",  "FHR", "FHL",
    "RA", "RWX", "LWX", "RP",     "LP",     "RAR",    "RAL",    "FLLX",   "FRRX", "KFX", "FARA"};

enum class Kind {
    kRace,
    kHullType,
    kClassType,
    kRole,
    kTurnMode,
    kText,
    kNumber,
    kDecimal,
    kShield,
    kCount,
    kWeapon,
    kArc,
    kFighterBay,
    kFighterType,
    kWarp,
};

struct Column {
    std::string_view heading;
    Kind kind;
    int index = 0;
    int extra = 0;        // Shield: the facing opposite, which gets the same value
    int32_t fallback = 0; // Number: the value for an empty cell
    std::string ShipList::Ship::*text = nullptr;
    float ShipList::Ship::*decimal = nullptr;
};

using Ship = ShipList::Ship;

Column number(std::string_view heading, int32_t fallback = 0) {
    return {heading, Kind::kNumber, 0, 0, fallback};
}
Column text(std::string_view heading, std::string Ship::*member) {
    return {heading, Kind::kText, 0, 0, 0, member};
}

// The columns 1.0 and 2.0.3.6 know, built at 0x40697c in 1.0. "Stealth
// (+ECM) " ends in a space the game trims off every cell, so it never
// matches; the Suicide, ScatterPack and Wild Weasel columns aren't in
// either version's file.
std::vector<Column> makeColumns() {
    std::vector<Column> c = {
        {"Race", Kind::kRace},
        {"Hull Type", Kind::kHullType},
        text("Class", &Ship::className),
        {"Class Type", Kind::kClassType},
        number("BPV"),
        {"Special Role", Kind::kRole},
        number("Year First Available"),
        number("Year Last Available"),
        number("Size Class", 4),
        {"Turn mode", Kind::kTurnMode},
        {"Move Cost", Kind::kDecimal, 0, 0, 0, nullptr, &Ship::moveCost},
        number("HET +2 Turns & Nimble"),
        number("HET Breakdown"),
        number("Stealth (+ECM) "),
        number("Regular Crew"),
        number("Boarding Parties Base"),
        number("Boarding Parties Max"),
        number("Deck Crews"),
        number("Total Crew"),
        number("Min Crew"),
        {"Shield 1", Kind::kShield, 1, 0},
        {"Shield 2 _ 6", Kind::kShield, 2, 6},
        {"Shield 3 _ 5", Kind::kShield, 3, 5},
        {"Shield 4", Kind::kShield, 4, 0},
        number("Cloak"),
        {"Num", Kind::kCount},
        {"Arc", Kind::kArc},
    };
    static constexpr std::array<std::string_view, 25> kMounts = {
        "Heavy Weapon 1", "Heavy Weapon 2", "Heavy Weapon 3", "Heavy Weapon 4", "Heavy Weapon 5",
        "Heavy Weapon 6", "Heavy Weapon 7", "Heavy Weapon 8", "Heavy Weapon 9", "Heavy Weapon 10",
        "Weapon 11",      "Weapon 12",      "Weapon 13",      "Weapon 14",      "Weapon 15",
        "Weapon 16",      "Weapon 17",      "Weapon 18",      "Weapon 19",      "Weapon 20",
        "Weapon 21",      "Weapon 22",      "Weapon 23",      "Weapon 24",      "Weapon 25"};
    for (size_t i = 0; i < kMounts.size(); ++i)
        c.push_back({kMounts[i], Kind::kWeapon, int(i + 1)});
    for (const char *h :
         {"Probes", "T Bombs Base", "T Bombs Max", "Nuclear Mine Base", "Nuclear Mine Max", "Drone Control", "ADD_6",
          "ADD_12", "Shuttles Size", "Launch Rate", "General Base", "General Max", "Suicide Base", "Suicide Max",
          "ScatterPack Base", "ScatterPack Max", "Wild Weasel Base", "Wild Weasel Max"})
        c.push_back(number(h));
    static constexpr std::array<std::string_view, 8> kFighters = {"Fighter Bay 1",  "Fighter Type 1", "Fighter Bay 2",
                                                                  "Fighter Type 2", "Fighter Bay 3",  "Fighter Type 3",
                                                                  "Fighter Bay 4",  "Fighter Type 4"};
    for (size_t i = 0; i < kFighters.size(); ++i)
        c.push_back({kFighters[i], i % 2 ? Kind::kFighterType : Kind::kFighterBay, int(i / 2)});
    for (const char *h : {"Armor", "Forward Hull", "Center Hull", "Aft Hull", "Cargo", "Barracks", "Repair"})
        c.push_back(number(h));
    c.push_back({"R_L_Warp", Kind::kWarp});
    for (const char *h : {"C_Warp", "Impulse", "Apr", "Battery", "Bridge", "Security", "Lab", "Transporters",
                          "Tractors", "Mech Tractors", "Special Sensors", "Sensors", "Scanners", "Explosion Strength",
                          "Acceleration", "Damage Control", "Extra Damage"})
        c.push_back(number(h));
    c.push_back({"Ship Cost", Kind::kDecimal, 0, 0, 0, nullptr, &Ship::shipCost});
    c.push_back(text("Refit Base Class", &Ship::refitBaseClass));
    c.push_back(text("Geometry", &Ship::geometry));
    c.push_back(text("UI", &Ship::ui));
    c.push_back(text("Full Name", &Ship::fullName));
    c.push_back(text("refits", &Ship::refits));
    return c;
}

const std::vector<Column> &columns() {
    static const std::vector<Column> kColumns = makeColumns();
    return kColumns;
}

bool trimmed(char ch) {
    return ch == ' ' || ch == ',' || ch == '\t';
}

// The game's cell reader (0x40809c): up to the next tab or line end, or
// with lineOnly the next line end, with spaces, commas and tabs trimmed
// from both ends; cells are cut to 1,023 characters.
class Cells {
public:
    explicit Cells(std::string_view text) : _text(text) {}

    bool done() const { return _pos >= _text.size(); }

    std::string_view next(bool lineOnly = false) {
        const std::string_view rest = _text.substr(_pos);
        size_t end = rest.find('\n');
        if (!lineOnly)
            end = std::min(end, rest.find('\t'));
        std::string_view cell = rest.substr(0, end);
        _pos = end == std::string_view::npos ? _text.size() : _pos + end + 1;
        cell = cell.substr(0, 1023);
        while (!cell.empty() && trimmed(cell.front()))
            cell.remove_prefix(1);
        while (!cell.empty() && trimmed(cell.back()))
            cell.remove_suffix(1);
        return cell;
    }

private:
    std::string_view _text;
    size_t _pos = 0;
};

// Names match without regard to case (0x407ff5, 0x40f66b).
int lookup(std::span<const std::string_view> names, std::string_view cell) {
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string_view n = names[i];
        bool same = n.size() == cell.size();
        for (size_t k = 0; same && k < n.size(); ++k)
            same = std::tolower(static_cast<unsigned char>(n[k])) == std::tolower(static_cast<unsigned char>(cell[k]));
        if (same)
            return int(i);
    }
    return -1;
}

// sscanf's "%ld" (0x40803a) and "%e" (0x408068): what can't be read keeps
// the fallback, and "0.5" read as a whole number is 0.
int32_t wholeNumber(std::string_view cell, int32_t fallback) {
    const std::string s(cell);
    char *end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    return end == s.c_str() ? fallback : int32_t(v);
}

float decimalNumber(std::string_view cell) {
    const std::string s(cell);
    char *end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    return end == s.c_str() ? 0.0f : v;
}

// What the Num and weapon cells leave for the Arc cell after them (the
// game keeps them in the reader, 0x40a572, 0x40a589); not reset between rows.
struct Pending {
    int32_t count = 0;
    int mount = 0;
    int weapon = -1;
};

// One cell into a ship; false leaves the row out.
bool apply(const Column &col, std::string_view cell, bool patched, Pending &pending, Ship &ship) {
    switch (col.kind) {
    case Kind::kRace:
        ship.race = lookup(ShipList::kRaces, cell);
        return ship.race >= 0;
    case Kind::kHullType:
        ship.hullType = lookup(ShipList::kHullTypes, cell);
        return true;
    case Kind::kClassType:
        ship.classType = lookup(ShipList::kClassTypes, cell);
        return ship.classType >= 0;
    case Kind::kRole:
        ship.role = lookup(ShipList::kRoles, cell);
        return true;
    case Kind::kTurnMode:
        ship.turnMode = lookup(ShipList::kTurnModes, cell);
        return true;
    case Kind::kText:
        ship.*col.text = std::string(cell);
        return true;
    case Kind::kNumber:
        ship.values[std::string(col.heading)] = wholeNumber(cell, col.fallback);
        return true;
    case Kind::kDecimal:
        ship.*col.decimal = decimalNumber(cell);
        return true;
    case Kind::kShield: {
        // Halved, rounding toward zero (0x40a53b).
        const int32_t v = wholeNumber(cell, 0) / 2;
        ship.shields[col.index] = v;
        if (col.extra > 0)
            ship.shields[col.extra] = v;
        return true;
    }
    case Kind::kCount:
        pending.count = wholeNumber(cell, 0);
        return true;
    case Kind::kWeapon:
        pending.weapon = lookup(ShipList::weapons(patched), cell);
        pending.mount = col.index;
        return true;
    case Kind::kArc:
        ship.mounts[pending.mount] = {pending.count, pending.weapon, lookup(ShipList::arcs(patched), cell)};
        return true;
    case Kind::kFighterBay:
        ship.fighterBays[col.index] = wholeNumber(cell, 0);
        return true;
    case Kind::kFighterType:
        ship.fighterTypes[col.index] = std::string(cell);
        return true;
    case Kind::kWarp:
        ship.warp = wholeNumber(cell, 0);
        return true;
    }
    return false;
}

std::optional<size_t> findColumn(std::string_view heading) {
    const auto &cols = columns();
    for (size_t i = 0; i < cols.size(); ++i)
        if (cols[i].heading == heading)
            return i;
    return std::nullopt;
}

} // namespace

std::span<const std::string_view> ShipList::weapons(bool patched) {
    return std::span(kWeapons).first(patched ? 41 : 38);
}

std::span<const std::string_view> ShipList::arcs(bool patched) {
    return std::span(kArcs).first(patched ? 37 : 35);
}

int32_t ShipList::Ship::value(std::string_view heading) const {
    const auto it = values.find(heading);
    return it == values.end() ? 0 : it->second;
}

// As the game reads it (0x408297): cells up to one that says "Race" are
// skipped; from there to "End" are the headings, matched exactly, and the
// rest of that line is skipped. Then each row is read one cell a heading,
// stopping at the first cell that leaves it out, and the rest of its line
// skipped; a row of no more cells than headings would lose the next line.
Error ShipList::read(const std::vector<uint8_t> &data, bool patched) {
    ships.clear();
    ignored.clear();
    skipped = 0;
    Cells cells(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()));
    while (!cells.done() && cells.next() != "Race") {}
    if (cells.done())
        return Error::fail("shiplist: no \"Race\" heading");
    std::vector<const Column *> headings = {&columns()[0]};
    bool ended = false;
    while (!cells.done()) {
        const std::string_view h = cells.next();
        if (h == "End") {
            cells.next(true);
            ended = true;
            break;
        }
        const auto col = findColumn(h);
        headings.push_back(col ? &columns()[*col] : nullptr);
        if (!col)
            ignored.emplace_back(h);
    }
    if (!ended)
        return Error::fail("shiplist: no \"End\" heading");

    Ship blank;
    for (const Column &col : columns())
        if (col.kind == Kind::kNumber)
            blank.values[std::string(col.heading)] = col.fallback;
    Pending pending;
    while (!cells.done()) {
        Ship ship = blank;
        bool keep = true;
        for (const Column *col : headings) {
            const std::string_view cell = cells.next();
            if (col && !apply(*col, cell, patched, pending, ship)) {
                keep = false;
                break;
            }
            if (cells.done())
                break;
        }
        if (!cells.done())
            cells.next(true);
        if (keep)
            ships.push_back(std::move(ship));
        else
            ++skipped;
    }
    return Error::success();
}

} // namespace reluva::sfc
