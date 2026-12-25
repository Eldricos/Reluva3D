// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/checks.h"

#include "engines/strata/content/textures.h"
#include "engines/strata/game/things.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace reluva::strata {

namespace {

// Specials that act on the sectors tagged as they are, or with tag 0 on the sector across.
bool actsOnSectors(Action a) {
    switch (a) {
    case Action::kDoor:
    case Action::kDoorOpen:
    case Action::kDoorClose:
    case Action::kLift:
    case Action::kFloorRaise:
    case Action::kFloorLower:
    case Action::kCrusher:
    case Action::kLightsOn:
    case Action::kLightsOff:
        return true;
    default:
        return false;
    }
}

Vec2 middle(const Level &level, const Wall &w) {
    return (level.start(w) + level.end(w)) * 0.5f;
}

Vec2 centre(const Sector &s) {
    return (s.bounds.min + s.bounds.max) * 0.5f;
}

// Specials whose trigger, action and key can't all work together.
void checkCombinations(const Level &level, std::vector<Problem> &out) {
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Special &sp = w.special;
        if (!sp)
            continue;
        const std::string name = "Wall " + std::to_string(i) + " (" + specialLabel(sp) + ")";
        auto warn = [&](const std::string &text) {
            out.push_back({Problem::Severity::kWarning, Problem::Where::kWall, int(i), middle(level, w), name + text});
        };
        const bool walk = sp.trigger == Trigger::kWalkOnce || sp.trigger == Trigger::kWalkRepeat;
        if (sp.action == Action::kScroll) {
            if (sp.trigger != Trigger::kNone || sp.key != KeyColor::kNone)
                warn(" scrolls from the start: its trigger and key do nothing.");
        } else if (sp.trigger == Trigger::kNone) {
            warn(" has no trigger, so nothing sets it off.");
        } else if (walk && (!w.twoSided() || (w.flags & wallflag::kImpassable))) {
            warn(" is set off by walking over it, but nothing can cross it.");
        }
        if (sp.speed > 0 && !takesSpeed(sp.action))
            warn(" has a speed, but its action moves nothing.");
        if (sp.wait > 0 && !takesWait(sp.action))
            warn(" has a wait, but only a door or a lift waits.");
    }
}

// The walls set off when their tagged monsters die, at each skill only if a monster with the tag is on it.
void checkKilled(const Level &level, const ThingCatalog &things, std::vector<Problem> &out) {
    std::map<int, uint32_t> skills; // by tag: the thingflag skill bits its monsters are on
    for (const Thing &t : level.things)
        if (const int def = things.find(t.type); def != kNone && things[def].kind == ThingKind::kMonster && t.tag != 0)
            skills[t.tag] |= t.flags & thingflag::kAllSkills;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.special.trigger != Trigger::kKilled || !w.special)
            continue;
        const std::string name = "Wall " + std::to_string(i) + " (" + specialLabel(w.special) + ")";
        auto add = [&](Problem::Severity sev, const std::string &text) {
            out.push_back({sev, Problem::Where::kWall, int(i), middle(level, w), name + text});
        };
        const uint32_t on = skills[w.tag];
        if (w.tag == 0)
            add(Problem::Severity::kError, " is set off when its tagged monsters die, but has tag 0, so it never is.");
        else if (on == 0)
            add(Problem::Severity::kError,
                " is set off when the monsters with tag " + std::to_string(w.tag) + " die, but none has it.");
        else
            for (const auto &[bit, skill] :
                 {std::pair{thingflag::kEasy, "the easy skills"}, std::pair{thingflag::kMedium, "Standard issue"},
                  std::pair{thingflag::kHard, "the hard skills"}})
                if (!(on & bit))
                    add(Problem::Severity::kWarning, std::string(" never goes off on ") + skill +
                                                         ", where no monster has tag " + std::to_string(w.tag) + ".");
        if (w.special.key != KeyColor::kNone)
            add(Problem::Severity::kWarning, " has a key, but monsters dying set it off whoever holds what.");
    }
}

} // namespace

std::vector<Problem> checkMap(const Level &level, const TextureSet &textures, const ThingCatalog &things) {
    std::vector<Problem> out;
    auto add = [&](Problem::Severity sev, Problem::Where where, int index, Vec2 at, std::string text) {
        out.push_back({sev, where, index, at, std::move(text)});
    };
    using S = Problem::Severity;
    using W = Problem::Where;

    // Things.
    int starts = 0;
    std::set<int> teleportTags;
    std::set<int> keysPlaced;
    for (size_t i = 0; i < level.things.size(); ++i) {
        const Thing &t = level.things[i];
        const int def = things.find(t.type);
        if (def == kNone) {
            add(S::kError, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " is a " + t.type + ", which isn't a kind of thing Strata knows.");
            continue;
        }
        const ThingDef &d = things[def];
        if (d.kind == ThingKind::kPlayerStart)
            ++starts;
        if (d.kind == ThingKind::kTeleportDest)
            teleportTags.insert(t.tag);
        if (d.kind == ThingKind::kPickup && d.pickup == Pickup::kKey)
            keysPlaced.insert(d.sub);
        if (!(t.flags & thingflag::kAllSkills))
            add(S::kWarning, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " (" + d.label + ") is on no skill level, so it never appears.");
        const int sector = level.sectorAt(t.pos);
        if (sector == kNone) {
            add(S::kError, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " (" + d.label + ") is outside the map.");
            continue;
        }
        if (d.kind == ThingKind::kMonster || d.kind == ThingKind::kPlayerStart) {
            const Sector &s = level.sectors[size_t(sector)];
            if (s.ceilZ - s.floorZ < d.height)
                add(S::kWarning, W::kThing, int(i), t.pos,
                    "Thing " + std::to_string(i) + " (" + d.label + ") doesn't fit under its sector's ceiling.");
            std::vector<int> near;
            level.wallsNear(t.pos, d.radius, near);
            for (int wi : near) {
                const Wall &w = level.walls[size_t(wi)];
                if (w.twoSided() && !(w.flags & wallflag::kImpassable))
                    continue;
                if (distanceToSegment(t.pos, level.start(w), level.end(w)) < d.radius - 0.5f) {
                    add(S::kWarning, W::kThing, int(i), t.pos,
                        "Thing " + std::to_string(i) + " (" + d.label + ") is stuck in a wall, and can't move.");
                    break;
                }
            }
        }
        if (d.kind == ThingKind::kTerminal && (t.tag < 1 || size_t(t.tag) > level.info.messages.size()))
            add(S::kWarning, W::kThing, int(i), t.pos,
                "Terminal " + std::to_string(i) + " has tag " + std::to_string(t.tag) +
                    ", but the map has no message with that number: it shows a blank screen.");
    }
    if (starts == 0)
        add(S::kError, W::kMap, kNone, {}, "The map has no player start: place a Player 1 Start.");
    if (starts > 1)
        add(S::kWarning, W::kMap, kNone, {},
            "The map has " + std::to_string(starts) + " player starts: the player starts at the first.");

    // Sectors.
    std::map<int, int> sectorTags;
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        const Sector &s = level.sectors[i];
        if (s.tag != 0)
            ++sectorTags[s.tag];
        if (s.walls.empty()) {
            add(S::kError, W::kSector, int(i), {}, "Sector " + std::to_string(i) + " has no walls.");
            continue;
        }
        if (s.floorZ > s.ceilZ)
            add(S::kError, W::kSector, int(i), centre(s),
                "Sector " + std::to_string(i) + "'s floor is above its ceiling.");
        if (s.floorTex == kNone || s.ceilTex == kNone)
            add(S::kWarning, W::kSector, int(i), centre(s),
                "Sector " + std::to_string(i) + " has no floor or ceiling texture.");
        // Closed: every corner of it has as many of its walls going in as out.
        std::map<int, int> ends;
        for (int wi : s.walls) {
            const Wall &w = level.walls[size_t(wi)];
            if (w.front == int(i) && w.back == int(i))
                continue;
            ++ends[w.v1];
            ++ends[w.v2];
        }
        for (const auto &[v, n] : ends)
            if (n % 2 != 0) {
                add(S::kError, W::kVertex, v, level.vertices[size_t(v)],
                    "Sector " + std::to_string(i) + " isn't closed: it has a loose end at vertex " + std::to_string(v) +
                        ".");
                break;
            }
    }

    // Walls.
    std::set<int> keyDoors;
    bool exit = false;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Vec2 at = middle(level, w);
        const std::string name = "Wall " + std::to_string(i);
        if (length(level.end(w) - level.start(w)) < 0.01f) {
            add(S::kError, W::kWall, int(i), at, name + " has no length.");
            continue;
        }
        if (w.front == kNone) {
            add(S::kError, W::kWall, int(i), at, name + " has no sector in front of it.");
            continue;
        }
        if (!w.twoSided()) {
            if (w.frontSide.middle == kNone)
                add(S::kWarning, W::kWall, int(i), at, name + " has no texture.");
        } else {
            const Sector &f = level.sectors[size_t(w.front)];
            const Sector &b = level.sectors[size_t(w.back)];
            auto steps = [&](const Side &side, const Sector &near, const Sector &far, const char *which) {
                const bool sky = near.ceilTex == textures.sky() && far.ceilTex == textures.sky();
                if (far.floorZ > near.floorZ + 0.5f && side.lower == kNone)
                    add(S::kWarning, W::kWall, int(i), at,
                        name + "'s " + which + " side has a step up with no lower texture.");
                if (far.ceilZ < near.ceilZ - 0.5f && side.upper == kNone && !sky)
                    add(S::kWarning, W::kWall, int(i), at,
                        name + "'s " + which + " side has a lower ceiling beyond with no upper texture.");
            };
            steps(w.frontSide, f, b, "front");
            steps(w.backSide, b, f, "back");
        }
        if (!w.special)
            continue;
        const Special *sp = &w.special;
        if (sp->action == Action::kExit || sp->action == Action::kSecretExit)
            exit = true;
        if (sp->key != KeyColor::kNone)
            keyDoors.insert(int(sp->key));
        if (sp->action == Action::kTeleport) {
            if (w.tag == 0 || !teleportTags.contains(w.tag))
                add(S::kError, W::kWall, int(i), at,
                    name + " teleports to tag " + std::to_string(w.tag) + ", but no Teleport Destination has it.");
        } else if (actsOnSectors(sp->action)) {
            if (w.tag == 0 && !w.twoSided())
                add(S::kError, W::kWall, int(i), at,
                    name + " (" + specialLabel(*sp) +
                        ") has tag 0, so it acts on the sector across it, but it has none.");
            else if (w.tag != 0 && !sectorTags.contains(w.tag))
                add(S::kError, W::kWall, int(i), at,
                    name + " (" + specialLabel(*sp) + ") acts on tag " + std::to_string(w.tag) +
                        ", which no sector has.");
        } else if ((sp->action == Action::kMessage) && (w.tag < 1 || size_t(w.tag) > level.info.messages.size())) {
            add(S::kWarning, W::kWall, int(i), at,
                name + " shows message " + std::to_string(w.tag) + ", which the map doesn't have.");
        }
    }
    const char *keyNames[] = {"", "red", "blue", "yellow"};
    for (int k : keyDoors)
        if (!keysPlaced.contains(k))
            add(S::kWarning, W::kMap, kNone, {},
                std::string("The map has a ") + keyNames[k] + " key door but no " + keyNames[k] + " keycard.");
    if (!exit && level.info.next.empty())
        add(S::kWarning, W::kMap, kNone, {}, "The map has no exit.");
    else if (!exit)
        add(S::kWarning, W::kMap, kNone, {}, "The map has no exit, so " + level.info.next + " is never reached.");

    checkCombinations(level, out);
    checkKilled(level, things, out);

    // Errors first, each kind in the order found.
    std::stable_sort(out.begin(), out.end(), [](const Problem &a, const Problem &b) {
        return a.severity == S::kError && b.severity != S::kError;
    });
    return out;
}

} // namespace reluva::strata
