// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The routines written, each as nwscript.nss's comment on it says, unless
// marked (systems/routines.md).

#include "engines/odyssey/world/world.h"

#include "engines/odyssey/formats/resource_type.h"

#include "common/maths.h"
#include "common/random.h"
#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <utility>

namespace reluva::odyssey {

int tutorialRowOf(int window) {
    switch (window) {
    case 0:
        return 9; // Start_Swoop_Race
    case 1:
        return 40; // Return_To_Base
    case 2:
        return 42; // Movement_Keys
    default:
        return -1;
    }
}

namespace {

constexpr float kPi = 3.14159265f;

int32_t objectType(ObjectKind kind) {
    switch (kind) {
    case ObjectKind::kCreature:
        return 1;
    case ObjectKind::kItem:
        return 2;
    case ObjectKind::kTrigger:
        return 4;
    case ObjectKind::kDoor:
        return 8;
    case ObjectKind::kWaypoint:
        return 32;
    case ObjectKind::kPlaceable:
        return 64;
    case ObjectKind::kStore:
        return 128;
    case ObjectKind::kEncounter:
        return 256;
    case ObjectKind::kSound:
        return 512;
    case ObjectKind::kModule:
    case ObjectKind::kArea:
        break;
    }
    return -1;
}

// Degrees anticlockwise from east, 0 to 360: a door's or placeable's
// bearing, in radians, or the way the rest's orientation points (guessed:
// that the bearing counts from east as the orientation does isn't traced).
float facingOf(const WorldObject &o) {
    float degrees = (o.kind == ObjectKind::kDoor || o.kind == ObjectKind::kPlaceable)
                        ? o.bearing * 180 / kPi
                        : maths::atan2(o.orientation[1], o.orientation[0]) * 180 / kPi;
    degrees = std::fmod(degrees, 360.0f);
    return degrees < 0 ? degrees + 360 : degrees;
}

float distance(const std::array<float, 3> &a, const std::array<float, 3> &b) {
    const float x = a[0] - b[0];
    const float y = a[1] - b[1];
    const float z = a[2] - b[2];
    return std::sqrt(x * x + y * y + z * z);
}

// Across, z left out.
float distance2D(const std::array<float, 3> &a, const std::array<float, 3> &b) {
    const float x = a[0] - b[0];
    const float y = a[1] - b[1];
    return std::sqrt(x * x + y * y);
}

// The substring of `s` `count` long from `start`, clipped to it.
std::string clip(const std::string &s, int32_t start, int32_t count) {
    if (start < 0 || count <= 0 || size_t(start) >= s.size())
        return {};
    return s.substr(size_t(start), size_t(count));
}

} // namespace

// Friends of World, reached by name.
struct Routines {
    using Fn = void (*)(World &, ScriptCall &);

    static GameObject *object(World &w, ScriptCall &c, size_t argument) { return w.find(c.objectArgument(argument)); }

    // Printing goes to the log.
    static void printString(World &w, ScriptCall &c) { w._log.push_back("  print: " + c.stringArgument(0)); }
    static void printInteger(World &w, ScriptCall &c) {
        w._log.push_back("  print: " + std::to_string(c.intArgument(0)));
    }
    static void printFloat(World &w, ScriptCall &c) { w._log.push_back("  print: " + floatText(c, 0, 1, 2)); }
    static void printObject(World &w, ScriptCall &c) {
        char text[16];
        std::snprintf(text, sizeof text, "%x", unsigned(c.objectArgument(0)));
        w._log.push_back(std::string("  print: ") + text);
    }

    // FloatToString's width and decimals, as printf's (guessed: the
    // program's formatting isn't traced).
    static std::string floatText(ScriptCall &c, size_t value, size_t width, size_t decimals) {
        char text[64];
        const int wd = std::clamp(c.intArgument(width), 0, 40);
        const int dp = std::clamp(c.intArgument(decimals), 0, 9);
        std::snprintf(text, sizeof text, "%*.*f", wd, dp, double(c.floatArgument(value)));
        return text;
    }

    static void randomInt(World &w, ScriptCall &c) {
        // 0 for no range (guessed).
        const int32_t n = c.intArgument(0);
        c.returnInt(n > 0 ? int32_t(random::below(w._random, uint32_t(n))) : 0);
    }

    // nNumDice dice of `sides`, at least one.
    template<uint32_t Sides>
    static void dice(World &w, ScriptCall &c) {
        int32_t total = 0;
        for (int32_t i = 0; i < std::max(1, c.intArgument(0)); ++i) {
            const uint32_t roll = random::below(w._random, Sides);
            total += int32_t(roll) + 1;
        }
        c.returnInt(total);
    }

    static void intToString(World &, ScriptCall &c) { c.returnString(std::to_string(c.intArgument(0))); }
    static void floatToString(World &, ScriptCall &c) { c.returnString(floatText(c, 0, 1, 2)); }
    static void stringToInt(World &, ScriptCall &c) {
        c.returnInt(int32_t(std::strtol(c.stringArgument(0).c_str(), nullptr, 10)));
    }
    static void stringToFloat(World &, ScriptCall &c) {
        c.returnFloat(std::strtof(c.stringArgument(0).c_str(), nullptr));
    }
    static void intToFloat(World &, ScriptCall &c) { c.returnFloat(float(c.intArgument(0))); }
    static void floatToInt(World &, ScriptCall &c) {
        // Towards 0; 0 for what no int holds (guessed).
        const float f = c.floatArgument(0);
        c.returnInt(std::isfinite(f) && std::fabs(f) < 2147483520.0f ? int32_t(f) : 0);
    }
    static void stringLength(World &, ScriptCall &c) { c.returnInt(int32_t(c.stringArgument(0).size())); }
    static void upperCase(World &, ScriptCall &c) { c.returnString(text::toUpper(c.stringArgument(0))); }
    static void lowerCase(World &, ScriptCall &c) { c.returnString(text::toLower(c.stringArgument(0))); }
    static void stringRight(World &, ScriptCall &c) {
        const std::string &s = c.stringArgument(0);
        const int32_t n = std::clamp<int32_t>(c.intArgument(1), 0, int32_t(s.size()));
        c.returnString(s.substr(s.size() - size_t(n)));
    }
    static void stringLeft(World &, ScriptCall &c) { c.returnString(clip(c.stringArgument(0), 0, c.intArgument(1))); }
    static void subString(World &, ScriptCall &c) {
        c.returnString(clip(c.stringArgument(0), c.intArgument(1), c.intArgument(2)));
    }
    static void findSubString(World &, ScriptCall &c) {
        const size_t at = c.stringArgument(0).find(c.stringArgument(1));
        c.returnInt(at == std::string::npos ? -1 : int32_t(at));
    }

    // The trigonometry in radians (guessed: no comment says).
    static void absInt(World &, ScriptCall &c) {
        const int32_t v = c.intArgument(0);
        c.returnInt(v < 0 ? int32_t(0u - uint32_t(v)) : v);
    }
    static void fabs(World &, ScriptCall &c) { c.returnFloat(std::fabs(c.floatArgument(0))); }
    static void cos(World &, ScriptCall &c) { c.returnFloat(maths::cos(c.floatArgument(0))); }
    static void sin(World &, ScriptCall &c) { c.returnFloat(maths::sin(c.floatArgument(0))); }
    static void tan(World &, ScriptCall &c) { c.returnFloat(maths::tan(c.floatArgument(0))); }
    static void acos(World &, ScriptCall &c) {
        const float v = c.floatArgument(0);
        c.returnFloat(v > 1 || v < -1 ? 0 : maths::acos(v));
    }
    static void asin(World &, ScriptCall &c) {
        const float v = c.floatArgument(0);
        c.returnFloat(v > 1 || v < -1 ? 0 : maths::asin(v));
    }
    static void atan(World &, ScriptCall &c) { c.returnFloat(maths::atan(c.floatArgument(0))); }
    static void log(World &, ScriptCall &c) {
        const float v = c.floatArgument(0);
        c.returnFloat(v <= 0 ? 0 : maths::log(v));
    }
    static void pow(World &, ScriptCall &c) {
        const float v = c.floatArgument(0);
        const float e = c.floatArgument(1);
        c.returnFloat(v == 0 && e < 0 ? 0 : maths::pow(v, e));
    }
    static void sqrt(World &, ScriptCall &c) {
        const float v = c.floatArgument(0);
        c.returnFloat(v < 0 ? 0 : std::sqrt(v));
    }
    static void vector(World &, ScriptCall &c) {
        c.returnVector({c.floatArgument(0), c.floatArgument(1), c.floatArgument(2)});
    }
    static void vectorMagnitude(World &, ScriptCall &c) { c.returnFloat(distance(c.vectorArgument(0), {})); }
    static void vectorNormalize(World &, ScriptCall &c) {
        std::array<float, 3> v = c.vectorArgument(0);
        const float m = distance(v, {});
        if (m > 0)
            for (float &f : v)
                f /= m;
        c.returnVector(v);
    }

    // Objects.
    static void getTag(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnString(o ? o->info.tag : std::string());
    }
    // The nNth with the tag, case ignored, in the objects' order (guessed:
    // the program's order and case aren't traced).
    // An empty tag finds the objects without one, such as the player: the
    // program's list of tags (0x4c5a20) makes no exception for it. The
    // list is filled from the objects' own code (0x4c7820), not the
    // module's, so the module and the area aren't in it (inferred). One
    // destroyed has left it, as the Trask made when he joins is the one
    // end_trig02 then calls (inferred, as the call comes in a recording).
    static void objectByTag(World &w, ScriptCall &c) {
        int32_t nth = c.intArgument(1);
        for (const auto &o : w._objects)
            if (o->info.kind != ObjectKind::kModule && o->info.kind != ObjectKind::kArea && w.find(o->info.id) &&
                text::equalsIgnoreCase(o->info.tag, c.stringArgument(0)) && nth-- == 0) {
                c.returnObject(o->info.id);
                return;
            }
        c.returnObject(kInvalidObject);
    }
    static void waypointByTag(World &w, ScriptCall &c) {
        for (const auto &o : w._objects)
            if (o->info.kind == ObjectKind::kWaypoint && w.find(o->info.id) &&
                text::equalsIgnoreCase(o->info.tag, c.stringArgument(0))) {
                c.returnObject(o->info.id);
                return;
            }
        c.returnObject(kInvalidObject);
    }
    // The nNth nearest, from 1, of the others with the tag; ties in the
    // objects' order.
    static void nearestByTag(World &w, ScriptCall &c) {
        const GameObject *from = object(w, c, 1);
        int32_t nth = c.intArgument(2);
        if (!from || nth < 1) {
            c.returnObject(kInvalidObject);
            return;
        }
        std::vector<std::pair<float, ObjectId>> found;
        for (const auto &o : w._objects)
            if (o.get() != from && o->info.kind != ObjectKind::kModule && o->info.kind != ObjectKind::kArea &&
                w.find(o->info.id) && text::equalsIgnoreCase(o->info.tag, c.stringArgument(0)))
                found.emplace_back(distance(o->info.position, from->info.position), o->info.id);
        std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        c.returnObject(size_t(nth) <= found.size() ? found[size_t(nth) - 1].second : kInvalidObject);
    }
    static void isObjectValid(World &w, ScriptCall &c) { c.returnInt(object(w, c, 0) != nullptr); }
    static void getModule(World &w, ScriptCall &c) { c.returnObject(w._module); }
    static void getArea(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnObject(o && o->info.kind != ObjectKind::kModule ? w._area : kInvalidObject);
    }
    static void firstPC(World &w, ScriptCall &c) { c.returnObject(w._player); }
    // The one the conversation going on is with; none if none is.
    static void pcSpeaker(World &w, ScriptCall &c) {
        c.returnObject(w._conversation ? w._conversation->with : kInvalidObject);
    }
    // Its owner, the one spoken to, or the speaker or listener of its line.
    static void inConversation(World &w, ScriptCall &c) {
        const ObjectId o = c.objectArgument(0);
        const Conversation *talk = w.conversation();
        c.returnInt(talk && o != kInvalidObject &&
                    (o == talk->owner || o == talk->with || o == talk->speaker || o == talk->listener));
    }
    // Now, not queued, with the caller the owner; the player is the one
    // spoken to for OBJECT_INVALID (guessed: the program's isn't traced).
    static void beginConversation(World &w, ScriptCall &c) {
        const ObjectId with = w.find(c.objectArgument(1)) ? c.objectArgument(1) : w._player;
        c.returnInt(w.startConversation(c.self, with, c.stringArgument(0)));
    }
    static void noObject(World &, ScriptCall &c) { c.returnObject(kInvalidObject); }
    static void isPC(World &w, ScriptCall &c) {
        c.returnInt(c.objectArgument(0) == w._player && w._player != kInvalidObject);
    }
    static void isPartyMember(World &w, ScriptCall &c) {
        const ObjectId o = c.objectArgument(0);
        bool in = o == w._player && o != kInvalidObject;
        for (const auto &[npc, id] : w._party)
            in = in || (id == o && w.find(id));
        c.returnInt(in);
    }
    // GetExitingObject's too: a script is run for one crossing at a time,
    // in or out (World::moveTo).
    static void enteringObject(World &w, ScriptCall &c) { c.returnObject(w.context().entering); }
    static void lastOpenedBy(World &w, ScriptCall &c) {
        const GameObject *o = w.find(c.self);
        c.returnObject(o ? o->openedBy : kInvalidObject);
    }
    // The leader first, then the player and the members as they joined,
    // without the leader (guessed: the program's order isn't traced).
    static void partyMember(World &w, ScriptCall &c) {
        const int32_t i = c.intArgument(0);
        const ObjectId leader = w.leader();
        std::vector<ObjectId> order{leader};
        if (leader != w._player)
            order.push_back(w._player);
        for (const auto &[npc, id] : w._party)
            if (id != leader)
                order.push_back(id);
        c.returnObject(i >= 0 && size_t(i) < order.size() ? order[size_t(i)] : kInvalidObject);
    }
    static void addAvailableByTemplate(World &w, ScriptCall &c) {
        c.returnInt(w.makeAvailable(c.intArgument(0), c.stringArgument(1)));
    }
    static void isAvailable(World &w, ScriptCall &c) { c.returnInt(w.available(c.intArgument(0))); }
    static void isNPCPartyMember(World &w, ScriptCall &c) {
        bool in = false;
        for (const auto &[npc, id] : w._party)
            in = in || npc == c.intArgument(0);
        c.returnInt(in);
    }
    // The creature given joins as NPC `nNPC`, in place of a new one made
    // from its template (guessed), and the player's told; one chosen on the
    // party screen or carried to the next module isn't announced (guessed).
    static void addPartyMember(World &w, ScriptCall &c) {
        const int32_t npc = c.intArgument(0);
        GameObject *o = w.find(c.objectArgument(1));
        bool ok = npc >= 0 && npc < World::kNPCs && o && o->info.kind == ObjectKind::kCreature;
        for (const auto &[n, id] : w._party)
            ok = ok && n != npc;
        if (ok) {
            w._party.emplace_back(npc, o->info.id);
            w._feedback.push_back({38, {}, o->info.id});
        }
        c.returnInt(ok);
    }
    static void removePartyMember(World &w, ScriptCall &c) { c.returnInt(w.removePartyMember(c.intArgument(0))); }
    static void removeAvailable(World &w, ScriptCall &c) { c.returnInt(w.removeAvailable(c.intArgument(0))); }
    static void setPartyLeader(World &w, ScriptCall &c) { c.returnInt(w.setLeader(c.intArgument(0))); }
    // Its number as a row of tutorial.2da (0x547020); one with none asks for nothing.
    static void showTutorialWindow(World &w, ScriptCall &c) {
        if (const int row = tutorialRowOf(c.intArgument(0)); row >= 0)
            w._tutorials.push_back(row);
    }
    static void setTutorialWindowsEnabled(World &w, ScriptCall &c) { w._tutorialsEnabled = c.intArgument(0) != 0; }
    static void showPartySelection(World &w, ScriptCall &c) {
        w._partySelection = World::PartySelection{c.stringArgument(0), {c.intArgument(1), c.intArgument(2)}};
    }
    // At once, whatever the delay and the fade (guessed until objects fade).
    // An item goes from whoever holds it.
    static void destroyObject(World &w, ScriptCall &c) {
        GameObject *o = w.find(c.objectArgument(0));
        if (!o || o->info.kind == ObjectKind::kModule || o->info.kind == ObjectKind::kArea || o->info.id == w._player)
            return;
        if (o->info.kind == ObjectKind::kItem) {
            if (o->slot >= 0) {
                w.worn(o->holder)->erase(o->slot);
            } else {
                std::vector<std::string> &c = *w.carried(o->holder);
                c.erase(std::find(c.begin(), c.end(), o->info.blueprint));
            }
            w._wornChanged = w._wornChanged || (o->slot >= 0 && o->holder == w._player);
            if (o->holder == w._player)
                w._feedback.push_back({51, o->info.blueprint});
        }
        o->destroyed = true;
    }
    static void getPosition(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnVector(o ? o->info.position : std::array<float, 3>{});
    }
    static void getFacing(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnFloat(o ? facingOf(o->info) : -1.0f);
    }
    static void getLocation(World &w, ScriptCall &c) {
        auto l = std::make_shared<Location>();
        if (const GameObject *o = object(w, c, 0)) {
            l->position = o->info.position;
            l->facing = facingOf(o->info);
            l->area = w._area;
        }
        c.returnEngine(std::move(l));
    }
    static void location(World &w, ScriptCall &c) {
        auto l = std::make_shared<Location>();
        l->position = c.vectorArgument(0);
        l->facing = c.floatArgument(1);
        l->area = w._area;
        c.returnEngine(std::move(l));
    }
    static const Location *locationArgument(ScriptCall &c, size_t i) {
        return dynamic_cast<const Location *>(c.engineArgument(i).get());
    }
    static void positionFromLocation(World &, ScriptCall &c) {
        const Location *l = locationArgument(c, 0);
        c.returnVector(l ? l->position : std::array<float, 3>{});
    }
    static void facingFromLocation(World &, ScriptCall &c) {
        const Location *l = locationArgument(c, 0);
        c.returnFloat(l ? l->facing : 0.0f);
    }
    // -1 when either isn't there (guessed: as GetFacing's error).
    static void distanceBetween(World &w, ScriptCall &c) {
        const GameObject *a = object(w, c, 0);
        const GameObject *b = object(w, c, 1);
        c.returnFloat(a && b ? distance(a->info.position, b->info.position) : -1.0f);
    }
    static void distanceToObject(World &w, ScriptCall &c) {
        const GameObject *a = w.find(c.self);
        const GameObject *b = object(w, c, 0);
        c.returnFloat(a && b ? distance(a->info.position, b->info.position) : -1.0f);
    }
    static void distanceBetween2D(World &w, ScriptCall &c) {
        const GameObject *a = object(w, c, 0);
        const GameObject *b = object(w, c, 1);
        c.returnFloat(a && b ? distance2D(a->info.position, b->info.position) : -1.0f);
    }
    static void distanceToObject2D(World &w, ScriptCall &c) {
        const GameObject *a = w.find(c.self);
        const GameObject *b = object(w, c, 0);
        c.returnFloat(a && b ? distance2D(a->info.position, b->info.position) : -1.0f);
    }
    // 0 when either isn't a location (guessed).
    static void locationsApart(World &, ScriptCall &c) {
        const Location *a = locationArgument(c, 0);
        const Location *b = locationArgument(c, 1);
        c.returnFloat(a && b ? distance(a->position, b->position) : 0.0f);
    }
    static void locationsApart2D(World &, ScriptCall &c) {
        const Location *a = locationArgument(c, 0);
        const Location *b = locationArgument(c, 1);
        c.returnFloat(a && b ? distance2D(a->position, b->position) : 0.0f);
    }
    static void getObjectType(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o ? objectType(o->info.kind) : -1);
    }

    // Events, sent to run after the script sending (guessed).
    static void signalEvent(World &w, ScriptCall &c) {
        const auto *e = dynamic_cast<const ScriptEvent *>(c.engineArgument(1).get());
        if (e && w.find(c.objectArgument(0)))
            w._sent.push_back({c.objectArgument(0), e->number});
    }
    static void eventUserDefined(World &, ScriptCall &c) {
        auto e = std::make_shared<ScriptEvent>();
        e->number = c.intArgument(0);
        c.returnEngine(std::move(e));
    }
    static void userDefinedEventNumber(World &w, ScriptCall &c) { c.returnInt(w.context().userEvent); }

    // Only OBJECT_TYPE_CREATURE, 1, is made; whether it comes in by its
    // appearing animation isn't shown (guessed).
    static void createObject(World &w, ScriptCall &c) {
        const auto *l = dynamic_cast<const Location *>(c.engineArgument(2).get());
        const std::string resref = text::toLower(c.stringArgument(1));
        c.returnObject(l && c.intArgument(0) == 1 ? w.createCreature(resref, *l) : kInvalidObject);
    }
    static void jumpToLocation(World &w, ScriptCall &c) {
        if (const auto *l = dynamic_cast<const Location *>(c.engineArgument(0).get()))
            w.jump(c.self, *l);
    }
    static void effectDeath(World &, ScriptCall &c) { c.returnEngine(std::make_shared<ScriptEffect>()); }
    static void effectDamage(World &, ScriptCall &c) {
        auto e = std::make_shared<ScriptEffect>();
        e->kind = ScriptEffect::Kind::kDamage;
        e->amount = c.intArgument(0);
        c.returnEngine(std::move(e));
    }
    // Only an instant one is taken, DURATION_TYPE_INSTANT being 0; a death
    // is damage of all the hit points left, so SetMinOneHP holds it off
    // (guessed: the program's effects aren't traced). Any other effect's
    // maker isn't written, so it comes here as nothing.
    static void applyEffectToObject(World &w, ScriptCall &c) {
        const auto *e = dynamic_cast<const ScriptEffect *>(c.engineArgument(1).get());
        const GameObject *o = w.find(c.objectArgument(2));
        if (!e || !o || c.intArgument(0) != 0)
            return;
        const int damage = e->kind == ScriptEffect::Kind::kDeath ? std::max(1, o->info.hitPoints) : e->amount;
        w.damage(o->info.id, damage);
    }

    // Code held for later: AssignCommand's runs after the script giving it
    // (guessed), as the object given.
    static void assignCommand(World &w, ScriptCall &c) {
        if (c.action && w.find(c.objectArgument(0)))
            w.hold(std::move(*c.action), c.objectArgument(0), 0);
    }
    static void delayCommand(World &w, ScriptCall &c) {
        if (c.action)
            w.hold(std::move(*c.action), c.self, c.floatArgument(0));
    }
    static void actionDoCommand(World &w, ScriptCall &c) {
        GameObject *o = w.find(c.self);
        if (c.action && o && o->commandable)
            o->actions.push_back({c.routine, {}, std::move(*c.action)});
    }
    // What it's doing stops too: an animation playing gives way to its rest.
    static void clearAllActions(World &w, ScriptCall &c) {
        GameObject *o = w.find(c.self);
        if (!o)
            return;
        o->actions.clear();
        o->busyUntil = std::min(o->busyUntil, w._time);
        w._animations.push_back({o->info.id, -1, 1, -1});
        if (o->moving) {
            o->moving = false;
            w._moves.push_back({o->info.id, o->info.position, false, 0, -1, true});
        }
    }
    // At once, as the comment says, as the object given, with the event
    // the caller had (guessed).
    static void executeScript(World &w, ScriptCall &c) {
        const World::Context caller = w.context();
        if (w.find(c.objectArgument(1)))
            w.runScript(c.stringArgument(0), c.objectArgument(1), caller.entering, caller.userEvent, c.intArgument(2));
    }
    static void runScriptVar(World &w, ScriptCall &c) { c.returnInt(w.context().scriptVar); }
    static void setCommandable(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 1))
            o->commandable = c.intArgument(0) != 0;
    }
    // Classes and skills, as the creature's template gives them, and the
    // player's as character creation made them.
    static void getClassByPosition(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 1);
        const int32_t at = c.intArgument(0);
        const bool has = o && at >= 1 && size_t(at) <= o->info.classes.size();
        c.returnInt(has ? o->info.classes[size_t(at - 1)].first : 255);
    }
    static void getLevelByClass(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 1);
        int levels = 0;
        for (const auto &[row, level] : o ? o->info.classes : std::vector<std::pair<int, int>>{})
            levels += row == c.intArgument(0) ? level : 0;
        c.returnInt(levels);
    }
    static void getHitDice(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        int levels = 0;
        for (const auto &[row, level] : o ? o->info.classes : std::vector<std::pair<int, int>>{})
            levels += level;
        c.returnInt(levels);
    }
    // Kept only: levelling up isn't played yet.
    static void getXP(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->info.kind == ObjectKind::kCreature ? o->info.experience : 0);
    }
    static void setXP(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 0); o && o->info.kind == ObjectKind::kCreature)
            o->info.experience = std::max(0, c.intArgument(1));
    }
    static void giveXP(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 0); o && o->info.kind == ObjectKind::kCreature)
            o->info.experience = std::max(0, o->info.experience + c.intArgument(1));
    }
    static int skillRank(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 1);
        const int32_t skill = c.intArgument(0);
        return o && skill >= 0 && size_t(skill) < o->info.skills.size() ? o->info.skills[size_t(skill)] : -1;
    }
    static void getSkillRank(World &w, ScriptCall &c) { c.returnInt(skillRank(w, c)); }
    // Useable as any rank is (guessed: untrained use isn't traced).
    static void getHasSkill(World &w, ScriptCall &c) { c.returnInt(skillRank(w, c) > 0); }

    // A fade from now on: in covers the screen in the colour at its start
    // and clears, out covers it; either holds what's covered until then
    // (guessed: the comments say only when it starts and how long it takes).
    static void fade(World &w, ScriptCall &c, bool out) {
        World::FadeOrder f;
        f.out = out;
        f.before = w.fade().amount;
        f.start = w._time + std::max(0.0f, c.floatArgument(0));
        f.length = std::max(0.0f, c.floatArgument(1));
        f.colour = {std::clamp(c.floatArgument(2), 0.0f, 1.0f), std::clamp(c.floatArgument(3), 0.0f, 1.0f),
                    std::clamp(c.floatArgument(4), 0.0f, 1.0f)};
        w._fade = f;
    }
    static void setGlobalFadeIn(World &w, ScriptCall &c) { fade(w, c, false); }
    static void setGlobalFadeOut(World &w, ScriptCall &c) { fade(w, c, true); }
    static void playMovie(World &w, ScriptCall &c) {
        if (std::string name = c.stringArgument(0); !name.empty())
            w._films.push_back(std::move(name));
    }
    // Kept for the map screen's return to the Ebon Hawk, not drawn yet.
    static void setReturnStrref(World &w, ScriptCall &c) {
        w._returnOffer = {c.intArgument(0) != 0, c.intArgument(1), c.intArgument(2)};
    }

    // A creature's race and faction, as its template gives them. None is
    // spawned by an encounter yet.
    static void getRacialType(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->info.kind == ObjectKind::kCreature ? o->info.race : 8);
    }
    // GENDER_NONE for what isn't a creature (guessed).
    static void getGender(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->info.kind == ObjectKind::kCreature ? o->info.gender : 4);
    }
    static void getSubRace(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->info.kind == ObjectKind::kCreature ? o->info.subrace : 0);
    }
    static void getStandardFaction(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o ? o->info.faction : -1);
    }
    static void changeToStandardFaction(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 0); o && o->info.kind == ObjectKind::kCreature && o->info.id != w._player)
            o->info.faction = c.intArgument(1);
    }
    static void getIsEncounterCreature(World &, ScriptCall &c) { c.returnInt(0); }
    // How many of the spell it has, its Force powers and abilities
    // together (guessed: the comment says only whether).
    static void getHasSpell(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 1);
        c.returnInt(o ? int32_t(std::count(o->info.spells.begin(), o->info.spells.end(), c.intArgument(0))) : 0);
    }
    // Kept in lists the conversation reads as each line begins (0x546dc0,
    // 0x546e40, by way of 0x627990).
    static void setLockOrientationInDialog(World &w, ScriptCall &c) {
        if (c.intArgument(1) != 0)
            w._lockedTurns.insert(c.objectArgument(0));
        else
            w._lockedTurns.erase(c.objectArgument(0));
    }
    static void setLockHeadFollowInDialog(World &w, ScriptCall &c) {
        if (c.intArgument(1) != 0)
            w._lockedHeads.insert(c.objectArgument(0));
        else
            w._lockedHeads.erase(c.objectArgument(0));
    }
    // Turned at once, about the up axis only (guessed); the area shows it.
    static void setFacingPoint(World &w, ScriptCall &c) {
        GameObject *o = w.find(c.self);
        const std::array<float, 3> at = c.vectorArgument(0);
        if (!o || o->info.kind != ObjectKind::kCreature)
            return;
        const float dx = at[0] - o->info.position[0];
        const float dy = at[1] - o->info.position[1];
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length <= 0)
            return;
        o->info.orientation = {dx / length, dy / length, 0};
        if (std::find(w._turned.begin(), w._turned.end(), o->info.id) == w._turned.end())
            w._turned.push_back(o->info.id);
    }
    // Anticlockwise degrees from east, as nwscript.nss has it.
    static void setFacing(World &w, ScriptCall &c) {
        GameObject *o = w.find(c.self);
        if (!o || o->info.kind != ObjectKind::kCreature)
            return;
        const float radians = c.floatArgument(0) * kPi / 180;
        o->info.orientation = {maths::cos(radians), maths::sin(radians), 0};
        if (std::find(w._turned.begin(), w._turned.end(), o->info.id) == w._turned.end())
            w._turned.push_back(o->info.id);
    }
    // Kept for what's to hear them: nothing is said aloud yet.
    static void setListening(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 0))
            o->listening = c.intArgument(1) != 0;
    }
    static void getIsListening(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->listening);
    }
    static void setListenPattern(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 0))
            o->listenPatterns[c.intArgument(2)] = c.stringArgument(1);
    }
    // Kept for when creatures are hurt and die: none is yet.
    static void setMinOneHP(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 0))
            o->minOneHP = c.intArgument(1) != 0;
    }
    // Queued as the caller's own, by 0x4f9d80; run by World::runAttack.
    static void cutsceneAttack(World &w, ScriptCall &c) {
        if (GameObject *o = w.find(c.self))
            o->actions.push_back({c.routine, c.arguments, std::nullopt});
    }
    static void currentHitPoints(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o ? o->info.hitPoints : 0);
    }
    static void maxHitPoints(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o ? o->info.maxHitPoints : 0);
    }
    static void getMinOneHP(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->minOneHP);
    }
    static void setIsDestroyable(World &w, ScriptCall &c) {
        if (GameObject *o = w.find(c.self)) {
            o->destroyable = c.intArgument(0) != 0;
            o->raiseable = c.intArgument(1) != 0;
            o->selectableWhenDead = c.intArgument(2) != 0;
        }
    }

    // Items: each an object where it's held, the party's the player's.
    // One whose UTI can't be read isn't made, as the comment's error says
    // (guessed); a stack is one item.
    static void createItemOnObject(World &w, ScriptCall &c) {
        const std::string resref = text::toLower(c.stringArgument(0));
        const ObjectId target = c.objectArgument(1);
        std::vector<std::string> *items = w.carried(target);
        GFF uti;
        if (!items || resref.empty() || (w._blueprints && !w._blueprints(resref, resourceTypeOf("uti"), uti))) {
            c.returnObject(kInvalidObject);
            return;
        }
        items->push_back(resref);
        if (target == w._player)
            w._feedback.push_back({50, resref});
        w._log.push_back("items: " + resref + " made on " +
                         (target == w._player ? "the party" : w.find(target)->info.tag));
        c.returnObject(w.item(target, -1, resref));
    }
    static void getItemInSlot(World &w, ScriptCall &c) {
        const ObjectId holder = c.objectArgument(1);
        const std::map<int, std::string> *worn = w.worn(holder);
        const auto it = worn ? worn->find(c.intArgument(0)) : std::map<int, std::string>::const_iterator();
        c.returnObject(worn && it != worn->end() ? w.item(holder, it->first, it->second) : kInvalidObject);
    }
    // Worn first, then carried (guessed), the tag's case ignored.
    static void getItemPossessedBy(World &w, ScriptCall &c) {
        const ObjectId holder = c.objectArgument(0);
        const std::string &tag = c.stringArgument(1);
        if (const std::map<int, std::string> *worn = w.worn(holder))
            for (const auto &[slot, resref] : *worn)
                if (text::equalsIgnoreCase(w.itemTag(resref), tag)) {
                    c.returnObject(w.item(holder, slot, resref));
                    return;
                }
        if (const std::vector<std::string> *items = w.carried(holder))
            for (const std::string &resref : *items)
                if (text::equalsIgnoreCase(w.itemTag(resref), tag)) {
                    c.returnObject(w.item(holder, -1, resref));
                    return;
                }
        c.returnObject(kInvalidObject);
    }
    static void getItemPossessor(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnObject(o && o->info.kind == ObjectKind::kItem ? o->holder : kInvalidObject);
    }
    // What's carried, not worn (guessed), in the order it was had.
    static void nextItem(World &w, ScriptCall &c, bool first) {
        const ObjectId holder = c.objectArgument(0);
        const std::vector<std::string> *items = w.carried(holder);
        size_t &at = w._nextItem[holder];
        at = first ? 0 : at + 1;
        c.returnObject(items && at < items->size() ? w.item(holder, -1, (*items)[at]) : kInvalidObject);
    }
    static void getFirstItemInInventory(World &w, ScriptCall &c) { nextItem(w, c, true); }
    static void getNextItemInInventory(World &w, ScriptCall &c) { nextItem(w, c, false); }

    // Locks: a door's or placeable's, shown by the area for a door.
    static void setLocked(World &w, ScriptCall &c) {
        GameObject *o = object(w, c, 0);
        const bool lock = c.intArgument(1) != 0;
        if (!o || o->info.locked == lock)
            return;
        o->info.locked = lock;
        if (o->info.kind == ObjectKind::kDoor)
            w._doorChanges.push_back(
                {o->info.id, lock ? World::DoorChange::Kind::kLock : World::DoorChange::Kind::kUnlock});
    }
    static void getLocked(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->info.locked);
    }
    static void getCommandable(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        c.returnInt(o && o->commandable);
    }

    // Variables. A local boolean outside 0 to 63 is false and isn't kept;
    // a global's name is looked for with case ignored; a global number
    // is kept as a signed byte, -128 to 127 as the comment says (guessed:
    // wrapping, not clamping).
    static void getLocalBoolean(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        const int32_t i = c.intArgument(1);
        c.returnInt(o && i >= 0 && i < 64 && o->booleans[size_t(i)]);
    }
    static void setLocalBoolean(World &w, ScriptCall &c) {
        GameObject *o = object(w, c, 0);
        const int32_t i = c.intArgument(1);
        if (o && i >= 0 && i < 64)
            o->booleans[size_t(i)] = c.intArgument(2) != 0;
    }
    static void getLocalNumber(World &w, ScriptCall &c) {
        const GameObject *o = object(w, c, 0);
        const auto it = o ? o->numbers.find(c.intArgument(1)) : std::map<int32_t, int32_t>::const_iterator();
        c.returnInt(o && it != o->numbers.end() ? it->second : 0);
    }
    static void setLocalNumber(World &w, ScriptCall &c) {
        if (GameObject *o = object(w, c, 0))
            o->numbers[c.intArgument(1)] = c.intArgument(2);
    }
    static void getGlobal(World &w, ScriptCall &c) { c.returnInt(w.global(c.stringArgument(0))); }
    static void setGlobalBoolean(World &w, ScriptCall &c) { setGlobal(w, c, c.intArgument(1) != 0); }
    static void setGlobalNumber(World &w, ScriptCall &c) { setGlobal(w, c, int8_t(c.intArgument(1))); }
    static void addJournalQuestEntry(World &w, ScriptCall &c) {
        w.setJournalState(c.stringArgument(0), uint32_t(c.intArgument(1)), c.intArgument(2) != 0);
    }
    static void removeJournalQuestEntry(World &w, ScriptCall &c) { w.removeJournalState(c.stringArgument(0)); }
    static void getJournalEntry(World &w, ScriptCall &c) { c.returnInt(int32_t(w.journalState(c.stringArgument(0)))); }
    static void setGlobal(World &w, ScriptCall &c, int32_t value) {
        const auto it = w._globals.find(text::toLower(c.stringArgument(0)));
        if (it != w._globals.end())
            it->second = value;
        else
            w._log.push_back("  no global " + c.stringArgument(0));
    }

    struct Entry {
        const char *name;
        Fn fn;
    };
    static constexpr Entry kTable[] = {
        {"Random", randomInt},
        {"PrintString", printString},
        {"PrintFloat", printFloat},
        {"FloatToString", floatToString},
        {"PrintInteger", printInteger},
        {"PrintObject", printObject},
        {"AssignCommand", assignCommand},
        {"DelayCommand", delayCommand},
        {"ExecuteScript", executeScript},
        {"ClearAllActions", clearAllActions},
        {"GetArea", getArea},
        {"GetEnteringObject", enteringObject},
        {"GetLastOpenedBy", lastOpenedBy},
        {"GetPosition", getPosition},
        {"GetFacing", getFacing},
        {"GetDistanceToObject", distanceToObject},
        {"GetIsObjectValid", isObjectValid},
        {"GetStringLength", stringLength},
        {"GetStringUpperCase", upperCase},
        {"GetStringLowerCase", lowerCase},
        {"GetStringRight", stringRight},
        {"GetStringLeft", stringLeft},
        {"GetSubString", subString},
        {"FindSubString", findSubString},
        {"fabs", fabs},
        {"cos", cos},
        {"sin", sin},
        {"tan", tan},
        {"acos", acos},
        {"asin", asin},
        {"atan", atan},
        {"log", log},
        {"pow", pow},
        {"sqrt", sqrt},
        {"abs", absInt},
        {"IntToString", intToString},
        {"d2", dice<2>},
        {"d3", dice<3>},
        {"d4", dice<4>},
        {"d6", dice<6>},
        {"d8", dice<8>},
        {"d10", dice<10>},
        {"d12", dice<12>},
        {"d20", dice<20>},
        {"d100", dice<100>},
        {"VectorMagnitude", vectorMagnitude},
        {"GetObjectType", getObjectType},
        {"SignalEvent", signalEvent},
        {"EventUserDefined", eventUserDefined},
        {"VectorNormalize", vectorNormalize},
        {"Vector", vector},
        {"GetDistanceBetween", distanceBetween},
        {"SetCommandable", setCommandable},
        {"GetCommandable", getCommandable},
        {"GetTag", getTag},
        {"GetWaypointByTag", waypointByTag},
        {"GetObjectByTag", objectByTag},
        {"GetLocation", getLocation},
        {"Location", location},
        {"GetIsPC", isPC},
        {"GetPositionFromLocation", positionFromLocation},
        {"GetFacingFromLocation", facingFromLocation},
        {"GetNearestObjectByTag", nearestByTag},
        {"IntToFloat", intToFloat},
        {"FloatToInt", floatToInt},
        {"StringToInt", stringToInt},
        {"StringToFloat", stringToFloat},
        {"GetPCSpeaker", noObject},
        {"GetModule", getModule},
        {"GetUserDefinedEventNumber", userDefinedEventNumber},
        {"JumpToLocation", jumpToLocation},
        {"CreateObject", createObject},
        {"EffectDeath", effectDeath},
        {"EffectDamage", effectDamage},
        {"ApplyEffectToObject", applyEffectToObject},
        {"ActionDoCommand", actionDoCommand},
        {"GetDistanceBetweenLocations", locationsApart},
        {"GetDistanceBetween2D", distanceBetween2D},
        {"GetDistanceBetweenLocations2D", locationsApart2D},
        {"GetDistanceToObject2D", distanceToObject2D},
        {"GetExitingObject", enteringObject},
        {"GetRunScriptVar", runScriptVar},
        {"GetFirstPC", firstPC},
        {"GetPCSpeaker", pcSpeaker},
        {"GetIsInConversation", inConversation},
        {"BeginConversation", beginConversation},
        {"GetNextPC", noObject},
        {"GetPartyMemberByIndex", partyMember},
        {"IsObjectPartyMember", isPartyMember},
        {"AddAvailableNPCByTemplate", addAvailableByTemplate},
        {"IsAvailableCreature", isAvailable},
        {"IsNPCPartyMember", isNPCPartyMember},
        {"AddPartyMember", addPartyMember},
        {"RemovePartyMember", removePartyMember},
        {"RemoveAvailableNPC", removeAvailable},
        {"ShowTutorialWindow", showTutorialWindow},
        {"SetTutorialWindowsEnabled", setTutorialWindowsEnabled},
        {"SetPartyLeader", setPartyLeader},
        {"ShowPartySelectionGUI", showPartySelection},
        {"DestroyObject", destroyObject},
        {"GetGlobalBoolean", getGlobal},
        {"SetGlobalBoolean", setGlobalBoolean},
        {"GetGlobalNumber", getGlobal},
        {"SetGlobalNumber", setGlobalNumber},
        {"AddJournalQuestEntry", addJournalQuestEntry},
        {"RemoveJournalQuestEntry", removeJournalQuestEntry},
        {"GetJournalEntry", getJournalEntry},
        {"GetLocalBoolean", getLocalBoolean},
        {"SetLocalBoolean", setLocalBoolean},
        {"SetLocked", setLocked},
        {"GetClassByPosition", getClassByPosition},
        {"SetGlobalFadeIn", setGlobalFadeIn},
        {"SetGlobalFadeOut", setGlobalFadeOut},
        {"PlayMovie", playMovie},
        {"SetReturnStrref", setReturnStrref},
        {"GetRacialType", getRacialType},
        {"GetSubRace", getSubRace},
        {"GetGender", getGender},
        {"GetStandardFaction", getStandardFaction},
        {"ChangeToStandardFaction", changeToStandardFaction},
        {"GetIsEncounterCreature", getIsEncounterCreature},
        {"GetHasSpell", getHasSpell},
        {"SetFacingPoint", setFacingPoint},
        {"SetFacing", setFacing},
        {"GetXP", getXP},
        {"SetXP", setXP},
        {"GiveXPToCreature", giveXP},
        {"SetLockOrientationInDialog", setLockOrientationInDialog},
        {"SetLockHeadFollowInDialog", setLockHeadFollowInDialog},
        {"SetListening", setListening},
        {"GetIsListening", getIsListening},
        {"SetListenPattern", setListenPattern},
        {"SetMinOneHP", setMinOneHP},
        {"GetMinOneHP", getMinOneHP},
        {"CutsceneAttack", cutsceneAttack},
        {"GetCurrentHitPoints", currentHitPoints},
        {"GetMaxHitPoints", maxHitPoints},
        {"SetIsDestroyable", setIsDestroyable},
        {"GetLevelByClass", getLevelByClass},
        {"GetHitDice", getHitDice},
        {"GetSkillRank", getSkillRank},
        {"GetHasSkill", getHasSkill},
        {"CreateItemOnObject", createItemOnObject},
        {"GetItemInSlot", getItemInSlot},
        {"GetItemPossessedBy", getItemPossessedBy},
        {"GetItemPossessor", getItemPossessor},
        {"GetFirstItemInInventory", getFirstItemInInventory},
        {"GetNextItemInInventory", getNextItemInInventory},
        {"GetLocked", getLocked},
        {"GetLocalNumber", getLocalNumber},
        {"SetLocalNumber", setLocalNumber},
    };
};

World::World(const NWScript &routines, ScriptLoader loadScript)
    : _routines(routines), _loadScript(std::move(loadScript)), _machine(routines, *this) {
    _written.resize(routines.routines().size());
    for (const Routines::Entry &e : Routines::kTable)
        for (size_t i = 0; i < routines.routines().size(); ++i)
            if (routines.routines()[i].name == e.name)
                _written[i] = e.fn;
}

std::vector<std::string> World::written() {
    std::vector<std::string> out;
    for (const Routines::Entry &e : Routines::kTable)
        out.emplace_back(e.name);
    // Run as their turn in the queue comes, by World::runFirstAction.
    for (const char *name :
         {"ActionOpenDoor", "ActionCloseDoor", "ActionEquipItem", "ActionUnequipItem", "ActionPlayAnimation",
          "ActionMoveToObject", "ActionMoveToLocation", "ActionForceMoveToObject", "ActionForceMoveToLocation",
          "ActionJumpToLocation", "ActionJumpToObject", "ActionStartConversation", "ActionPauseConversation",
          "ActionResumeConversation"})
        out.emplace_back(name);
    return out;
}

} // namespace reluva::odyssey
