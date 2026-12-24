// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/fog.h"

#include "engines/newworlds/game/ai_data.h"

#include <cstdlib>
#include <string_view>

namespace reluva::newworlds {

namespace {

constexpr float kBlock = 16384;

// The masks' shapes (docs/engines/newworlds/systems/fog-of-war.md#fog-of-war), centred on the object's block:
// whether an offset is inside.
enum Shape { kNone, kDisc7, kDisc5, kSquare3, kPlus, kCentre };

bool inside(Shape s, int dx, int dy) {
    const int ax = std::abs(dx);
    const int ay = std::abs(dy);
    switch (s) {
    case kDisc7: // rows 3, 5, 7, 7, 7, 5, 3 wide
        return ay <= 3 && ax <= (ay == 3 ? 1 : ay == 2 ? 2 : 3);
    case kDisc5: // rows 3, 5, 5, 5, 3
        return ay <= 2 && ax <= (ay == 2 ? 1 : 2);
    case kSquare3:
        return ax <= 1 && ay <= 1;
    case kPlus:
        return ax + ay <= 1;
    case kCentre:
        return ax == 0 && ay == 0;
    default:
        return false;
    }
}

// Each fog class's shape per channel (seen, scanned, surveyed, deep,
// deeper, shielded). Class 8 marks nothing (it hides; see stamp).
constexpr Shape kClasses[9][Fog::kChannels] = {
    {kNone, kNone, kNone, kNone, kNone, kNone},        {kDisc7, kNone, kNone, kNone, kNone, kNone},
    {kDisc7, kNone, kNone, kNone, kNone, kSquare3},    {kDisc5, kNone, kNone, kNone, kNone, kNone},
    {kDisc7, kSquare3, kDisc7, kDisc7, kDisc7, kNone}, {kDisc7, kNone, kDisc7, kNone, kNone, kNone},
    {kDisc7, kNone, kNone, kNone, kNone, kPlus},       {kDisc7, kNone, kNone, kNone, kNone, kCentre},
    {kNone, kNone, kNone, kNone, kNone, kNone},
};

int fogClass(const Unit &u) {
    const CombatType *t = combatType(u.type);
    if (!t || t->fog < 0 || t->fog > 8)
        return 0;
    // A shield generator's field follows its efficiency: 3 x 3 above 0.6,
    // a plus above 0.2, else its own block (docs/engines/newworlds/systems/combat.md#shields).
    if (t->building && std::string_view(t->name) == "shield-generator")
        return u.efficiency > 0.6f ? 2 : u.efficiency > 0.2f ? 6 : 7;
    return t->fog;
}

} // namespace

Fog::Fog(int blocksWide, int blocksHigh)
    : _w(std::max(1, blocksWide)), _h(std::max(1, blocksHigh)), _cells(size_t(_w) * size_t(_h)) {
    for (auto &c : _cells)
        c.fill(0);
}

std::array<uint8_t, Fog::kChannels> *Fog::cell(int bx, int by) {
    if (bx < 0 || by < 0 || bx >= _w || by >= _h)
        return nullptr;
    return &_cells[size_t(by) * size_t(_w) + size_t(bx)];
}

bool Fog::has(int bx, int by, Channel c, int slot) const {
    if (bx < 0 || by < 0 || bx >= _w || by >= _h || slot < 0 || slot > 5)
        return false;
    return (_cells[size_t(by) * size_t(_w) + size_t(bx)][size_t(c)] >> slot) & 1;
}

bool Fog::seenAt(float x, float y, int slot) const {
    return has(int(x / kBlock), int(y / kBlock), kSeen, slot);
}

// Marks round every object for its side, on the cells of one residue (the
// cells whose x and y modulo 8 are rx, ry), or on every cell (rx < 0).
void Fog::stamp(const World &world, int rx, int ry) {
    auto mine = [&](int bx, int by) { return rx < 0 || ((bx & 7) == rx && (by & 7) == ry); };
    for (const Unit &u : world.units()) {
        if (u.hp <= 0 || u.slot < 0 || u.slot > 5)
            continue;
        const int cls = fogClass(u);
        const int cx = int(u.x / kBlock);
        const int cy = int(u.y / kBlock);
        const uint8_t bit = uint8_t(1 << u.slot);
        if (cls == 8) {
            // A jammer: on its own block, only its own side's marks stay.
            if (auto *c = cell(cx, cy); c && mine(cx, cy))
                for (int ch = 0; ch < 5; ++ch)
                    (*c)[size_t(ch)] &= bit;
            continue;
        }
        if (cls == 0)
            continue;
        for (int dy = -4; dy < 4; ++dy)
            for (int dx = -4; dx < 4; ++dx) {
                if (!mine(cx + dx, cy + dy))
                    continue;
                auto *c = cell(cx + dx, cy + dy);
                if (!c)
                    continue;
                for (int ch = 0; ch < kChannels; ++ch)
                    if (inside(kClasses[cls][ch], dx, dy))
                        (*c)[size_t(ch)] |= bit;
            }
    }
}

void Fog::tick(const World &world) {
    // This tick's residue: cleared, then marked again.
    const int rx = _step % 8;
    const int ry = _step / 8;
    _step = (_step + 1) % 64;
    for (int by = ry; by < _h; by += 8)
        for (int bx = rx; bx < _w; bx += 8)
            cell(bx, by)->fill(0);
    stamp(world, rx, ry);
}

void Fog::refresh(const World &world) {
    for (auto &c : _cells)
        c.fill(0);
    stamp(world, -1, -1);
}

void Fog::syncState(save::Serializer &s) {
    s(_cells)(_step);
    if (s.loading() && _cells.size() != size_t(_w) * size_t(_h))
        s.fail("a fog of another map's size");
}

} // namespace reluva::newworlds
