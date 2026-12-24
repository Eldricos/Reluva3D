// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sfc/host/battle.h"

#include <bit>
#include <charconv>
#include <cmath>

namespace reluva::sfc {

namespace {

// The world object the battle's code works on (0x83fea0): the player's
// object's number at +0x24, objects by number from +0x30 (0x422404).
constexpr uint32_t kWorld = 0x83fea0;
constexpr uint32_t kPlayerId = kWorld + 0x24;
constexpr uint32_t kObjects = kWorld + 0x30;
// The numbers it accepts (0x422172).
constexpr int kMaxObjects = 0x4000;
// The ships' class: the table of methods every ship's object starts with
// (seen in battles; numbered from 1024 there).
constexpr uint32_t kShipKind = 0x71bd3c;
constexpr uint32_t kAsteroidKind = 0x71acf8;
constexpr uint32_t kEdgeKind = 0x71b664;
constexpr uint32_t kSeekerKind = 0x71c654;
constexpr uint32_t kDriftingSeekerKind = 0x71c824;
// The mission's teams (0x8872d4, made at 0x4be5b5): the player's slot at
// +0x6200 (0x4bf781). The table of how teams stand to each other
// (0x86a758): a row for each of 20 slots from +0x54, each row's entries
// from +0x10 (0x424fbf).
constexpr uint32_t kTeams = 0x8872d4;
constexpr uint32_t kPlayerSlot = 0x6200;
constexpr uint32_t kRelations = 0x86a758;
constexpr int kSlots = 20;
// The systems' objects by slot (+0x584): the shield group's (28) holds its
// six facings from +0x5c; the weapon mounts are 52 to 76, each its
// weapon's number at +0xc (docs/engines/sfc/games/sfc2/systems/ship-systems.md).
constexpr uint32_t kSystemSlots = 0x584;
constexpr uint32_t kShieldGroup = 28;
constexpr uint32_t kFacings = 0x5c;
constexpr uint32_t kFirstMount = 52;
constexpr uint32_t kMounts = 25;
constexpr int kPhoton = 0;
constexpr int kHellbore = 9;
// PlaR to PlaD, then the PPD after ESG, in the shiplist's weapons.
constexpr int kFirstPlasma = 11;
constexpr int kLastPlasma = 16;
constexpr int kPpd = 18;
constexpr int kEsg = 17;
// Dis1 to Dis4, and DisF.
constexpr int kFirstDisruptor = 2;
constexpr int kLastDisruptor = 6;
// What a disruptor holds for a shot; an overloaded one twice this.
constexpr float kDisruptorShot = 2.0f;

} // namespace

float Battle::readFloat(uint32_t address) const {
    return std::bit_cast<float>(_cpu.read32(address));
}

int Battle::playerId() const {
    const int id = static_cast<int>(_cpu.read32(kPlayerId));
    return id >= 0 && id < kMaxObjects ? id : -1;
}

bool Battle::Object::called(const std::string &n) const {
    if (n.size() > 1 && n[0] == '#') {
        int number = -1;
        const auto [end, error] = std::from_chars(n.data() + 1, n.data() + n.size(), number);
        return error == std::errc() && end == n.data() + n.size() && number == id;
    }
    return name == n;
}

bool Battle::running() const {
    const int id = playerId();
    return id >= 0 && _cpu.read32(kObjects + 4 * uint32_t(id)) != 0;
}

Battle::Object Battle::object(int id) const {
    Object o;
    if (id < 0 || id >= kMaxObjects)
        return o;
    const uint32_t a = _cpu.read32(kObjects + 4 * uint32_t(id));
    if (a == 0 || !_cpu.valid(a, 0x40))
        return o;
    o.id = id;
    o.address = a;
    o.kind = _cpu.read32(a);
    o.flags = _cpu.read32(a + 0x18);
    // Where it is, as the range between two objects is taken (0x4221ab).
    o.x = readFloat(a + 0x34);
    o.y = readFloat(a + 0x38);
    o.z = readFloat(a + 0x3c);
    o.ship = o.kind == kShipKind;
    o.asteroid = o.kind == kAsteroidKind;
    o.edge = o.kind == kEdgeKind;
    o.seeker = o.kind == kSeekerKind || o.kind == kDriftingSeekerKind;
    // A seeker's team is at a ship's place for it: those launched in the
    // Patrol after the player's shots read 1, after the Faux's 6 (seen, not traced).
    if (o.seeker) {
        o.slot = static_cast<int>(_cpu.read32(a + 0x60));
        o.relation = relation(o.slot);
    }
    if (!o.asteroid)
        o.radius = readFloat(a + 0x2c);
    if (o.ship) {
        for (uint32_t i = 0; i < 32; ++i) {
            const char ch = char(_cpu.read8(a + 0x13c + i));
            if (!ch)
                break;
            o.name += ch;
        }
        while (!o.name.empty() && o.name.back() == ' ')
            o.name.pop_back();
        o.target = static_cast<int>(_cpu.read32(a + 0x28));
        o.slot = static_cast<int>(_cpu.read32(a + 0x60));
        o.relation = relation(o.slot);
        o.headingX = readFloat(a + 0x98);
        o.headingY = readFloat(a + 0xa0);
        // The systems' values: plain floats for the phasers' charge, and
        // for the others records with the value at +0x18, its most at
        // +0x1c (each record's place by the serializer, 0x443bec).
        if (const uint32_t systems = _cpu.read32(a + 0xac8); systems && _cpu.valid(systems, 0x920)) {
            o.phaserCharge = readFloat(systems + 0x6fc);
            o.phaserCapacity = readFloat(systems + 0x700);
            o.speed = readFloat(systems + 0x754 + 0x18);
            o.maxSpeed = readFloat(systems + 0x754 + 0x1c);
            o.health = readFloat(systems + 0x8bc + 0x18);
            const uint32_t group = _cpu.read32(systems + kSystemSlots + 4 * kShieldGroup);
            if (group && _cpu.valid(group, 0x80))
                for (uint32_t i = 0; i < 6; ++i)
                    if (const uint32_t facing = _cpu.read32(group + kFacings + 4 * i);
                        facing && _cpu.valid(facing, 0x20)) {
                        o.shield[i] = static_cast<int>(_cpu.read32(facing + 0x10));
                        o.shieldMax[i] = static_cast<int>(_cpu.read32(facing + 0x14));
                    }
            for (uint32_t i = 0; i < kMounts; ++i)
                if (const uint32_t mount = _cpu.read32(systems + kSystemSlots + 4 * (kFirstMount + i));
                    mount && _cpu.valid(mount, 0x40)) {
                    // A tube fires once what it holds reaches what the shot
                    // takes: 4, or 8 overloaded (0x4cf64d, 0x4cf776). A
                    // hellbore by the same test (0x4cd0d4); a disruptor
                    // was seen to hold 2, 4 overloaded, and fire.
                    Object::Mount &m = o.mounts.emplace_back(Object::Mount{
                        static_cast<int>(_cpu.read32(mount + 0xc)), readFloat(mount + 0x38), readFloat(mount + 0x3c)});
                    // One bit for radius 0, 1 or 2, none for 3, in the ESG's +0x100 (0x4caa93, set by 0x4caab6).
                    if (m.weapon == kEsg && _cpu.valid(mount, 0x104)) {
                        const uint32_t bits = _cpu.read8(mount + 0x100);
                        m.radius = (bits & 4) ? 2 : (bits & 2) ? 1 : (bits & 1) ? 0 : 3;
                    }
                    m.online = _cpu.read8(mount + 0x45) != 0;
                    const bool armed = m.needs > 0 && m.holds >= m.needs;
                    if (armed && m.weapon == kPhoton)
                        ++o.photonsArmed;
                    if (armed && ((m.weapon >= kFirstPlasma && m.weapon <= kLastPlasma) || m.weapon == kPpd))
                        ++o.heavyArmed;
                    if (m.weapon == kHellbore) {
                        ++o.hellbores;
                        if (armed)
                            ++o.hellboresArmed;
                    }
                    if (m.weapon >= kFirstDisruptor && m.weapon <= kLastDisruptor) {
                        ++o.disruptors;
                        if (armed)
                            ++o.disruptorsArmed;
                        if (armed && m.needs > kDisruptorShot)
                            ++o.disruptorsOverloaded;
                    }
                }
        }
    }
    return o;
}

int Battle::relation(int slot) const {
    const uint32_t teams = _cpu.read32(kTeams);
    const uint32_t table = _cpu.read32(kRelations);
    if (!teams || !table || !_cpu.valid(teams + kPlayerSlot, 4))
        return 0;
    const int mine = static_cast<int>(_cpu.read32(teams + kPlayerSlot));
    if (mine < 0 || mine >= kSlots || slot < 0 || slot >= kSlots)
        return 0;
    if (slot == mine)
        return 1;
    const uint32_t row = _cpu.read32(table + 0x54 + 4 * uint32_t(mine));
    return row ? static_cast<int>(_cpu.read32(row + 0x10 + 4 * uint32_t(slot))) : 0;
}

float Battle::range(const Object &a, const Object &b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) / 10.0f;
}

float Battle::weaponRange(int weapon) {
    // The brackets' last edges, a tenth of the distances the weapons'
    // code compares (0x7c5a10 for photons fired as they come, 0x4cf31f;
    // the phasers' by weapon at 0x4cdae4).
    switch (weapon) {
    case 0: // Phot
        return 31.0f;
    case 9: // HB, its brackets 0x7c5564 (set at 0x4ccbb2)
        return 41.0f;
    case 2: // Dis1 to Dis4 and DisF, their brackets 0x7c4e78 (set at 0x4c84f9)
    case 3:
    case 4:
    case 5:
    case 6:
        return 41.0f;
    case 33: // Ph1
        return 76.0f;
    case 34: // Ph2
        return 51.5f;
    case 35: // Ph3
    case 36: // PhG
        return 16.0f;
    case 37: // Ph4
        return 101.0f;
    default:
        return 0.0f;
    }
}

std::vector<Battle::Object> Battle::objects() const {
    std::vector<Object> out;
    for (int id = 0; id < kMaxObjects; ++id)
        if (Object o = object(id); o.address)
            out.push_back(o);
    return out;
}

} // namespace reluva::sfc
