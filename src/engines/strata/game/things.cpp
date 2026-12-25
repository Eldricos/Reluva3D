// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/game/things.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <utility>

namespace reluva::strata {

namespace {

// What a section about a weapon begins with: [weapon:pistol].
constexpr const char *kWeaponSection = "weapon:";

// Where a run of states goes after its last.
constexpr int kLoop = -2; // back to its first
constexpr int kStop = -1; // the thing goes (or, with a last state of -1 tics, stays as it is)

struct Step {
    const char *frame;
    int tics;
    Act act = Act::kNone;
    bool bright = false;
};

class StateBuilder {
public:
    explicit StateBuilder(std::vector<State> &states) : _states(states) {}

    int run(std::initializer_list<Step> steps, int then) {
        const int first = int(_states.size());
        for (const Step &s : steps)
            _states.push_back({s.frame, s.tics, s.act, int(_states.size()) + 1, s.bright});
        _states.back().next = then == kLoop ? first : then;
        return first;
    }

private:
    std::vector<State> &_states;
};

constexpr std::array kSoundNames = {
    "",          "pistol",      "shotgun",     "rifle",       "plasma",      "rocket",
    "explode",   "punch",       "player_pain", "player_die",  "oof",         "noway",
    "item",      "weapon_up",   "powerup",     "door_open",   "door_close",  "lift",
    "lift_stop", "switch",      "teleport",    "secret",      "human_sight", "human_pain",
    "human_die", "drone_sight", "drone_pain",  "drone_die",   "beast_sight", "beast_pain",
    "beast_die", "brute_sight", "brute_die",   "active",      "claw",        "bolt",
    "splash",    "message",     "menu",        "menu_choose",
};
static_assert(kSoundNames.size() == size_t(Sound::kCount));

WeaponDef makeWeapon(const char *name, const char *label, int ammo, int cooldown, const char *idle, const char *fire,
                     const char *after) {
    WeaponDef w;
    w.name = name;
    w.label = label;
    w.ammo = ammo;
    w.cooldown = cooldown;
    w.frames = {idle, fire, after};
    return w;
}

// Strata's own arsenal. A weapon with any spread takes a random number for each pellet's angle, even when its
// spread is 0 on that shot (the autorifle's first), unless it's steady on the first shot (the pistol's).
std::array<WeaponDef, kWeapons> builtInWeapons() {
    std::array<WeaponDef, kWeapons> w;
    w[kFist] = makeWeapon("fist", "Fists", -1, 24, "FIST", "FIST_HIT", "FIST");
    w[kFist].perShot = 0;
    w[kFist].melee = true;
    w[kFist].damageMin = 2;
    w[kFist].damageMax = 18;
    w[kFist].sound = Sound::kPunch;
    w[kFist].berserk = 8;

    w[kPistol] = makeWeapon("pistol", "Pistol", kBullets, 22, "PISTOL", "PISTOL_FIRE", "PISTOL");
    w[kPistol].damageMin = 5;
    w[kPistol].damageMax = 15;
    w[kPistol].refireSpread = 0.04f;
    w[kPistol].refireShots = 1;
    w[kPistol].steadyFirst = true;
    w[kPistol].sound = Sound::kPistol;
    w[kPistol].flash = 6;

    w[kScattergun] = makeWeapon("scattergun", "Scattergun", kShells, 52, "SCATTER", "SCATTER_FIRE", "SCATTER_PUMP");
    w[kScattergun].pellets = 7;
    w[kScattergun].damageMin = 5;
    w[kScattergun].damageMax = 15;
    w[kScattergun].spread = 0.09f;
    w[kScattergun].sound = Sound::kShotgun;
    w[kScattergun].flash = 8;

    w[kRifle] = makeWeapon("autorifle", "Autorifle", kBullets, 7, "RIFLE", "RIFLE_FIRE", "RIFLE");
    w[kRifle].damageMin = 5;
    w[kRifle].damageMax = 15;
    w[kRifle].refireSpread = 0.015f;
    w[kRifle].refireShots = 4;
    w[kRifle].sound = Sound::kRifle;
    w[kRifle].flash = 4;

    w[kPlasmaGun] = makeWeapon("plasma_gun", "Plasma Gun", kCells, 6, "PLASMAGUN", "PLASMAGUN_FIRE", "PLASMAGUN");
    w[kPlasmaGun].projectile = "plasma";
    w[kPlasmaGun].flash = 4;

    w[kLauncher] = makeWeapon("launcher", "Launcher", kRockets, 36, "LAUNCHER", "LAUNCHER_FIRE", "LAUNCHER");
    w[kLauncher].projectile = "rocket";
    w[kLauncher].flash = 8;
    return w;
}

// A things.ini as written: its sections in their order, and the line of each value, for warnings that say where.
struct IniValue {
    std::string key;
    std::string value;
    int line = 0;
};

struct IniSection {
    std::string name;
    int line = 0;
    std::vector<IniValue> values;
};

// What isn't a section or a setting gets a warning, as does a setting before any section; a section named
// twice is one, its values in the order they come.
Error readIni(const std::filesystem::path &file, std::vector<IniSection> &out, std::vector<std::string> &warnings) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail("can't be read");
    const std::string where = file.filename().string() + " line ";
    std::string text;
    int number = 0;
    IniSection *section = nullptr;
    while (std::getline(in, text)) {
        ++number;
        const std::string line = text::trim(text);
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            const std::string name = text::trim(line.substr(1, line.size() - 2));
            const auto same = std::find_if(out.begin(), out.end(), [&](const IniSection &s) { return s.name == name; });
            if (same != out.end()) {
                section = &*same;
            } else {
                out.push_back({name, number, {}});
                section = &out.back();
            }
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            warnings.push_back(where + std::to_string(number) + ": not a [section] or a key=value");
        else if (!section)
            warnings.push_back(where + std::to_string(number) + ": a setting before any [section]");
        else
            section->values.push_back({text::trim(line.substr(0, eq)), text::trim(line.substr(eq + 1)), number});
    }
    return Error::success();
}

// One setting of a section, read as a number or a word, with warnings that name the file, line, section and key.
class Setting {
public:
    Setting(const IniValue &v, const std::string &file, const std::string &section, std::vector<std::string> &warnings)
        : _v(v), _where(file + " line " + std::to_string(v.line) + ": [" + section + "] " + v.key + ": "),
          _warnings(warnings) {}

    void warn(const std::string &what) const { _warnings.push_back(_where + what); }

    // A finite number from `low` to `high` sets the field; anything else is a warning, the field left as it was.
    bool toFloat(float &field, float low, float high) const {
        float number = 0;
        if (!readNumber(number))
            return false;
        if (number < low || number > high) {
            warn(_v.value + " is outside " + text::format("%g", double(low)) + " to " +
                 text::format("%g", double(high)));
            return false;
        }
        field = number;
        return true;
    }
    bool toInt(int &field, int low, int high) const {
        float number = 0;
        if (!toFloat(number, float(low), float(high)))
            return false;
        field = int(number);
        return true;
    }
    bool toFlag(bool &field) const {
        if (_v.value != "0" && _v.value != "1") {
            warn(_v.value + " isn't 0 or 1");
            return false;
        }
        field = _v.value == "1";
        return true;
    }

private:
    bool readNumber(float &number) const {
        char *end = nullptr;
        number = std::strtof(_v.value.c_str(), &end);
        if (end != _v.value.c_str() && *end == '\0' && std::isfinite(number))
            return true;
        warn("not something that can be set to \"" + _v.value + "\"");
        return false;
    }

    const IniValue &_v;
    std::string _where;
    std::vector<std::string> &_warnings;
};

// What a section's settings are read against, and where what's wrong with them goes.
struct Reading {
    const ThingCatalog &catalog;
    std::string file; // its name
    std::vector<std::string> sounds;
    std::vector<std::string> &warnings;
};

// A sound by its name, in any case; kNone's empty name isn't one.
bool soundNamed(const Reading &r, std::string_view value, Sound &sound) {
    const std::string name = text::toLower(value);
    for (size_t i = 1; i < r.sounds.size(); ++i)
        if (name == r.sounds[i]) {
            sound = Sound(i);
            return true;
        }
    return false;
}

// A frame's name as the sprites have it: in capitals, of letters, digits and '_' (a picture's file name).
bool frameNamed(std::string_view value, std::string &frame) {
    std::string name = text::toUpper(value);
    if (name.empty() || !std::all_of(name.begin(), name.end(), [](char c) {
            return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        }))
        return false;
    frame = std::move(name);
    return true;
}

constexpr std::array kAmmoNames = {"bullets", "shells", "cells", "rockets"};
static_assert(kAmmoNames.size() == size_t(kAmmoTypes));

// A section's settings for a thing that's there: Strata's own, or one made by an earlier section.
void applyThing(const Reading &r, ThingDef &d, const IniSection &section) {
    const ThingCatalog &catalog = r.catalog;
    const ThingDef before = d;
    // Where each range's ends were last set, for a warning about the pair.
    int damageLine = section.line;
    int meleeLine = section.line;
    for (const IniValue &v : section.values) {
        Setting set(v, r.file, section.name, r.warnings);
        const std::string &key = v.key;
        const std::string &value = v.value;
        if (key == "damage_min" || key == "damage_max")
            damageLine = v.line;
        if (key == "melee_min" || key == "melee_max")
            meleeLine = v.line;
        if (key == "label") {
            d.label = value;
        } else if (key == "message") {
            d.message = value;
        } else if (key == "drop") {
            if (value == "-")
                d.drop.clear();
            else if (catalog.find(value) >= 0)
                d.drop = value;
            else
                set.warn("no thing called " + value);
        } else if (key == "projectile") {
            const int p = catalog.find(value);
            if (p >= 0 && catalog[p].kind == ThingKind::kProjectile)
                d.projectile = value;
            else
                set.warn(value + " isn't a projectile");
        } else if (key.size() > 6 && key.compare(key.size() - 6, 6, "_sound") == 0) {
            Sound *sound = key == "sight_sound"    ? &d.sightSound
                           : key == "pain_sound"   ? &d.painSound
                           : key == "death_sound"  ? &d.deathSound
                           : key == "active_sound" ? &d.activeSound
                           : key == "attack_sound" ? &d.attackSound
                                                   : nullptr;
            if (!sound)
                set.warn("no such setting");
            else if (value == "-")
                *sound = Sound::kNone;
            else if (!soundNamed(r, value, *sound))
                set.warn("no sound called " + value);
        } else if (key == "health") {
            set.toInt(d.health, 1, 1000000);
        } else if (key == "speed") {
            set.toFloat(d.speed, 0, 64);
        } else if (key == "radius") {
            set.toFloat(d.radius, 1, 256);
        } else if (key == "height") {
            set.toFloat(d.height, 1, 512);
        } else if (key == "pain_chance") {
            set.toInt(d.painChance, 0, 256);
        } else if (key == "pellets") {
            set.toInt(d.pellets, 0, 64);
        } else if (key == "damage_min") {
            set.toInt(d.damageMin, 0, 10000);
        } else if (key == "damage_max") {
            set.toInt(d.damageMax, 0, 10000);
        } else if (key == "melee_min") {
            set.toInt(d.meleeMin, 0, 10000);
        } else if (key == "melee_max") {
            set.toInt(d.meleeMax, 0, 10000);
        } else if (key == "splash") {
            set.toInt(d.splash, 0, 1024);
        } else if (key == "amount") {
            set.toInt(d.amount, 0, 1000000);
        } else {
            set.warn("no such setting");
        }
    }
    // A range the wrong way round would draw nonsense: both ends stay as they were.
    if (d.damageMin > d.damageMax) {
        Setting({"damage_min", "", damageLine}, r.file, section.name, r.warnings).warn("more than damage_max");
        d.damageMin = before.damageMin;
        d.damageMax = before.damageMax;
    }
    if (d.meleeMin > d.meleeMax) {
        Setting({"melee_min", "", meleeLine}, r.file, section.name, r.warnings).warn("more than melee_max");
        d.meleeMin = before.meleeMin;
        d.meleeMax = before.meleeMax;
    }
}

// A [weapon:<name>] section's settings.
void applyWeapon(const Reading &r, WeaponDef &w, const IniSection &section) {
    const ThingCatalog &catalog = r.catalog;
    const WeaponDef before = w;
    int damageLine = section.line;
    for (const IniValue &v : section.values) {
        Setting set(v, r.file, section.name, r.warnings);
        const std::string &key = v.key;
        const std::string &value = v.value;
        // What the fists' blow doesn't have, and what only it has.
        const bool shotOnly = key == "pellets" || key == "spread" || key == "refire_spread" || key == "refire_shots" ||
                              key == "steady_first" || key == "projectile";
        if (shotOnly && w.melee) {
            set.warn("the fists strike rather than shoot");
            continue;
        }
        if (key == "berserk" && !w.melee) {
            set.warn("only the fists' blows are stronger with adrenaline");
            continue;
        }
        if (key == "damage_min" || key == "damage_max")
            damageLine = v.line;
        if (key == "label") {
            w.label = value;
        } else if (key == "ammo") {
            const auto it = std::find(kAmmoNames.begin(), kAmmoNames.end(), value);
            if (value == "none")
                w.ammo = -1;
            else if (it != kAmmoNames.end())
                w.ammo = int(it - kAmmoNames.begin());
            else
                set.warn(value + " isn't bullets, shells, cells, rockets or none");
        } else if (key == "per_shot") {
            set.toInt(w.perShot, 0, 1000);
        } else if (key == "cooldown") {
            set.toInt(w.cooldown, 1, 3600);
        } else if (key == "frames") {
            std::vector<std::string> names;
            for (const std::string &word : text::split(value, ' '))
                if (!word.empty())
                    names.push_back(word);
            std::array<std::string, 3> frames;
            bool good = !names.empty() && names.size() <= 3;
            for (size_t i = 0; i < 3 && good; ++i)
                good = frameNamed(names[std::min(i, names.size() - 1)], frames[i]);
            // Two names: the first is shown after firing too.
            if (good && names.size() == 2)
                frames[2] = frames[0];
            if (good)
                w.frames = frames;
            else
                set.warn(value + " isn't one to three frames' names");
        } else if (key == "pellets") {
            set.toInt(w.pellets, 1, 64);
        } else if (key == "damage_min") {
            set.toInt(w.damageMin, 0, 10000);
        } else if (key == "damage_max") {
            set.toInt(w.damageMax, 0, 10000);
        } else if (key == "spread") {
            set.toFloat(w.spread, 0, 1);
        } else if (key == "refire_spread") {
            set.toFloat(w.refireSpread, 0, 1);
        } else if (key == "refire_shots") {
            set.toInt(w.refireShots, 0, 64);
        } else if (key == "steady_first") {
            set.toFlag(w.steadyFirst);
        } else if (key == "projectile") {
            const int p = catalog.find(value);
            if (value == "-")
                w.projectile.clear();
            else if (p >= 0 && catalog[p].kind == ThingKind::kProjectile)
                w.projectile = value;
            else
                set.warn(value + " isn't a projectile");
        } else if (key == "sound") {
            if (value == "-")
                w.sound = Sound::kNone;
            else if (!soundNamed(r, value, w.sound))
                set.warn("no sound called " + value);
        } else if (key == "flash") {
            set.toInt(w.flash, 0, 60);
        } else if (key == "berserk") {
            set.toInt(w.berserk, 1, 100);
        } else {
            set.warn("no such setting");
        }
    }
    if (w.damageMin > w.damageMax) {
        Setting({"damage_min", "", damageLine}, r.file, section.name, r.warnings).warn("more than damage_max");
        w.damageMin = before.damageMin;
        w.damageMax = before.damageMax;
    }
}

ThingDef makeDef(std::string name, std::string label, std::string category, ThingKind kind, float radius,
                 float height) {
    ThingDef d;
    d.name = std::move(name);
    d.label = std::move(label);
    d.category = std::move(category);
    d.kind = kind;
    d.radius = radius;
    d.height = height;
    return d;
}

} // namespace

const char *soundName(Sound s) {
    return size_t(s) < kSoundNames.size() ? kSoundNames[size_t(s)] : "";
}

ThingCatalog::ThingCatalog() : _weapons(builtInWeapons()) {
    StateBuilder b(_states);
    auto add = [&](ThingDef d) -> ThingDef & {
        if (d.editorFrame.empty() && d.spawn >= 0)
            d.editorFrame = _states[size_t(d.spawn)].frame;
        _defs.push_back(std::move(d));
        return _defs.back();
    };
    auto still = [&](const char *frame, bool bright = false) {
        return b.run({{frame, -1, Act::kNone, bright}}, kStop);
    };
    auto blink = [&](const char *a, const char *bFrame, int tics, bool bright = false) {
        return b.run({{a, tics, Act::kNone, bright}, {bFrame, tics, Act::kNone, bright}}, kLoop);
    };

    // Places, not things: shown only in the editor.
    {
        ThingDef d = makeDef("player1", "Player start", "Places", ThingKind::kPlayerStart, 16, 56);
        d.health = 100;
        d.flags = defflag::kSolid | defflag::kShootable;
        d.spawn = still("PLAYER_START");
        add(d);
        ThingDef t = makeDef("teleport_dest", "Teleport destination", "Places", ThingKind::kTeleportDest, 16, 32);
        t.spawn = still("TELEPORT_DEST");
        add(t);
    }

    // Effects.
    const int puff = b.run({{"PUFF1", 4, Act::kNone, true}, {"PUFF2", 4}, {"PUFF3", 4}, {"PUFF4", 4}}, kStop);
    const int blood = b.run({{"BLOOD1", 6}, {"BLOOD2", 6}, {"BLOOD3", 6}}, kStop);
    const int telefog = b.run({{"FOG1", 5, Act::kNone, true},
                               {"FOG2", 5, Act::kNone, true},
                               {"FOG3", 5, Act::kNone, true},
                               {"FOG4", 5, Act::kNone, true},
                               {"FOG3", 5, Act::kNone, true},
                               {"FOG2", 5, Act::kNone, true}},
                              kStop);
    for (auto [name, spawn] : {std::pair{"puff", puff}, {"blood", blood}, {"telefog", telefog}}) {
        ThingDef d = makeDef(name, name, "Effects", ThingKind::kEffect, 4, 4);
        d.spawn = spawn;
        d.flags = defflag::kFlying;
        add(d);
    }

    // Projectiles: their radius is what they hit with, their speed in map units a tick.
    {
        ThingDef d = makeDef("bolt", "Plasma bolt", "Projectiles", ThingKind::kProjectile, 6, 8);
        d.speed = 6;
        d.flags = defflag::kFlying;
        d.spawn = b.run({{"BOLT1", 4, Act::kNone, true}, {"BOLT2", 4, Act::kNone, true}}, kLoop);
        d.death = b.run({{"BOLT_HIT1", 5, Act::kNone, true},
                         {"BOLT_HIT2", 5, Act::kNone, true},
                         {"BOLT_HIT3", 5, Act::kNone, true}},
                        kStop);
        d.damageMin = 4;
        d.damageMax = 20;
        d.attackSound = Sound::kBolt;
        d.deathSound = Sound::kSplash;
        add(d);

        ThingDef p = d;
        p.name = "plasma";
        p.label = "Plasma";
        p.speed = 13;
        p.radius = 8;
        p.damageMin = 6;
        p.damageMax = 32;
        p.spawn = b.run({{"PLASMA1", 3, Act::kNone, true}, {"PLASMA2", 3, Act::kNone, true}}, kLoop);
        p.death = b.run({{"PLASMA_HIT1", 4, Act::kNone, true},
                         {"PLASMA_HIT2", 4, Act::kNone, true},
                         {"PLASMA_HIT3", 4, Act::kNone, true}},
                        kStop);
        p.attackSound = Sound::kPlasma;
        add(p);

        ThingDef r = makeDef("rocket", "Rocket", "Projectiles", ThingKind::kProjectile, 8, 8);
        r.speed = 10;
        r.flags = defflag::kFlying;
        r.spawn = b.run({{"ROCKET", 2, Act::kNone, true}, {"ROCKET2", 2, Act::kNone, true}}, kLoop);
        r.death = b.run(
            {{"BOOM1", 6, Act::kExplode, true}, {"BOOM2", 6, Act::kNone, true}, {"BOOM3", 6, Act::kNone, true}}, kStop);
        r.damageMin = 20;
        r.damageMax = 80;
        r.splash = 128;
        r.attackSound = Sound::kRocket;
        r.deathSound = Sound::kExplode;
        add(r);
    }

    // Monsters.
    {
        ThingDef d = makeDef("grunt", "Grunt (rifle)", "Monsters", ThingKind::kMonster, 18, 56);
        d.speed = 1.5f;
        d.health = 30;
        d.painChance = 200;
        d.flags = defflag::kSolid | defflag::kShootable | defflag::kCountKill;
        d.spawn = b.run({{"GRUNT_STAND", 12, Act::kLook}, {"GRUNT_STAND2", 12, Act::kLook}}, kLoop);
        d.see = b.run({{"GRUNT_WALK1", 7, Act::kChase},
                       {"GRUNT_WALK2", 7, Act::kChase},
                       {"GRUNT_WALK3", 7, Act::kChase},
                       {"GRUNT_WALK4", 7, Act::kChase}},
                      kLoop);
        d.missile =
            b.run({{"GRUNT_AIM", 16, Act::kFace}, {"GRUNT_FIRE", 10, Act::kShoot, true}, {"GRUNT_AIM", 10}}, d.see);
        d.pain = b.run({{"GRUNT_PAIN", 5}, {"GRUNT_PAIN", 5, Act::kPain}}, d.see);
        d.death = b.run({{"GRUNT_DIE1", 8},
                         {"GRUNT_DIE2", 8, Act::kScream},
                         {"GRUNT_DIE3", 8, Act::kFall},
                         {"GRUNT_DIE4", 8},
                         {"GRUNT_DEAD", -1}},
                        kStop);
        d.sightSound = Sound::kHumanSight;
        d.painSound = Sound::kHumanPain;
        d.deathSound = Sound::kHumanDeath;
        d.activeSound = Sound::kActive;
        d.attackSound = Sound::kRifle;
        d.damageMin = 3;
        d.damageMax = 15;
        d.spread = 0.09f;
        d.drop = "clip";
        add(d);

        ThingDef e = d;
        e.name = "enforcer";
        e.label = "Enforcer (shotgun)";
        e.health = 60;
        e.painChance = 170;
        e.spawn = b.run({{"ENFORCER_STAND", 12, Act::kLook}, {"ENFORCER_STAND2", 12, Act::kLook}}, kLoop);
        e.see = b.run({{"ENFORCER_WALK1", 7, Act::kChase},
                       {"ENFORCER_WALK2", 7, Act::kChase},
                       {"ENFORCER_WALK3", 7, Act::kChase},
                       {"ENFORCER_WALK4", 7, Act::kChase}},
                      kLoop);
        e.missile = b.run(
            {{"ENFORCER_AIM", 18, Act::kFace}, {"ENFORCER_FIRE", 10, Act::kShoot, true}, {"ENFORCER_AIM", 12}}, e.see);
        e.pain = b.run({{"ENFORCER_PAIN", 5}, {"ENFORCER_PAIN", 5, Act::kPain}}, e.see);
        e.death = b.run({{"ENFORCER_DIE1", 8},
                         {"ENFORCER_DIE2", 8, Act::kScream},
                         {"ENFORCER_DIE3", 8, Act::kFall},
                         {"ENFORCER_DIE4", 8},
                         {"ENFORCER_DEAD", -1}},
                        kStop);
        e.attackSound = Sound::kShotgun;
        e.pellets = 3;
        e.spread = 0.12f;
        e.drop = "scattergun";
        e.editorFrame.clear();
        add(e);

        ThingDef c = makeDef("crawler", "Crawler (claws)", "Monsters", ThingKind::kMonster, 24, 48);
        c.speed = 3.2f;
        c.health = 120;
        c.painChance = 180;
        c.flags = defflag::kSolid | defflag::kShootable | defflag::kCountKill;
        c.spawn = b.run({{"CRAWLER_STAND", 12, Act::kLook}, {"CRAWLER_STAND2", 12, Act::kLook}}, kLoop);
        c.see = b.run({{"CRAWLER_WALK1", 4, Act::kChase},
                       {"CRAWLER_WALK2", 4, Act::kChase},
                       {"CRAWLER_WALK3", 4, Act::kChase},
                       {"CRAWLER_WALK4", 4, Act::kChase}},
                      kLoop);
        c.melee =
            b.run({{"CRAWLER_BITE1", 10, Act::kFace}, {"CRAWLER_BITE2", 10, Act::kMelee}, {"CRAWLER_BITE1", 8}}, c.see);
        c.pain = b.run({{"CRAWLER_PAIN", 4}, {"CRAWLER_PAIN", 4, Act::kPain}}, c.see);
        c.death = b.run({{"CRAWLER_DIE1", 8},
                         {"CRAWLER_DIE2", 8, Act::kScream},
                         {"CRAWLER_DIE3", 8, Act::kFall},
                         {"CRAWLER_DEAD", -1}},
                        kStop);
        c.sightSound = Sound::kBeastSight;
        c.painSound = Sound::kBeastPain;
        c.deathSound = Sound::kBeastDeath;
        c.activeSound = Sound::kActive;
        c.attackSound = Sound::kClaw;
        c.meleeMin = 6;
        c.meleeMax = 28;
        add(c);

        ThingDef s = c;
        s.name = "stalker";
        s.label = "Stalker (cloaked crawler)";
        s.flags |= defflag::kShadow;
        s.editorFrame.clear();
        add(s);

        ThingDef dr = makeDef("drone", "Drone (plasma)", "Monsters", ThingKind::kMonster, 20, 40);
        dr.speed = 1.8f;
        dr.health = 80;
        dr.painChance = 128;
        dr.flags = defflag::kSolid | defflag::kShootable | defflag::kCountKill | defflag::kFlying | defflag::kNoBlood;
        dr.spawn = b.run({{"DRONE1", 10, Act::kLook, true}, {"DRONE2", 10, Act::kLook, true}}, kLoop);
        dr.see = b.run({{"DRONE1", 6, Act::kChase, true}, {"DRONE2", 6, Act::kChase, true}}, kLoop);
        dr.missile = b.run({{"DRONE_CHARGE", 14, Act::kFace, true},
                            {"DRONE_FIRE", 8, Act::kMissile, true},
                            {"DRONE1", 10, Act::kNone, true}},
                           dr.see);
        dr.pain = b.run({{"DRONE_PAIN", 6, Act::kPain, true}}, dr.see);
        dr.death = b.run({{"DRONE_DIE1", 6, Act::kScream, true},
                          {"DRONE_DIE2", 6, Act::kFall, true},
                          {"DRONE_DIE3", 6, Act::kNone, true},
                          {"DRONE_DEAD", -1}},
                         kStop);
        dr.sightSound = Sound::kDroneSight;
        dr.painSound = Sound::kDronePain;
        dr.deathSound = Sound::kDroneDeath;
        dr.activeSound = Sound::kActive;
        dr.projectile = "bolt";
        dr.drop = "cell";
        add(dr);

        ThingDef br = makeDef("brute", "Brute (rockets)", "Monsters", ThingKind::kMonster, 32, 88);
        br.speed = 1.6f;
        br.health = 1000;
        br.painChance = 40;
        br.flags = defflag::kSolid | defflag::kShootable | defflag::kCountKill | defflag::kBoss;
        br.spawn = b.run({{"BRUTE_STAND", 12, Act::kLook}, {"BRUTE_STAND2", 12, Act::kLook}}, kLoop);
        br.see = b.run({{"BRUTE_WALK1", 8, Act::kChase},
                        {"BRUTE_WALK2", 8, Act::kChase},
                        {"BRUTE_WALK3", 8, Act::kChase},
                        {"BRUTE_WALK4", 8, Act::kChase}},
                       kLoop);
        br.missile = b.run({{"BRUTE_AIM", 18, Act::kFace},
                            {"BRUTE_FIRE", 8, Act::kMissile, true},
                            {"BRUTE_AIM", 10, Act::kFace},
                            {"BRUTE_FIRE", 8, Act::kMissile, true},
                            {"BRUTE_AIM", 10}},
                           br.see);
        br.melee = br.missile;
        br.pain = b.run({{"BRUTE_PAIN", 6}, {"BRUTE_PAIN", 6, Act::kPain}}, br.see);
        br.death = b.run({{"BRUTE_DIE1", 10, Act::kScream},
                          {"BRUTE_DIE2", 10},
                          {"BRUTE_DIE3", 10, Act::kFall},
                          {"BRUTE_DIE4", 10},
                          {"BRUTE_DEAD", -1}},
                         kStop);
        br.sightSound = Sound::kBruteSight;
        br.painSound = Sound::kBeastPain;
        br.deathSound = Sound::kBruteDeath;
        br.activeSound = Sound::kActive;
        br.projectile = "rocket";
        add(br);
    }

    // Pickups.
    auto pickup = [&](const char *name, const char *label, int spawn, Pickup what, int amount, int sub,
                      const char *message) -> ThingDef & {
        ThingDef d = makeDef(name, label, "Items", ThingKind::kPickup, 16, 16);
        d.spawn = spawn;
        d.pickup = what;
        d.amount = amount;
        d.sub = sub;
        d.message = message;
        d.flags = defflag::kCountItem;
        return add(d);
    };
    pickup("health_bonus", "Health vial", blink("VIAL", "VIAL2", 12), Pickup::kHealthBonus, 1, 0,
           "Picked up a health vial.");
    pickup("stimpack", "Stimpack", still("STIMPACK"), Pickup::kHealth, 10, 0, "Picked up a stimpack.").flags = 0;
    pickup("medkit", "Medkit", still("MEDKIT"), Pickup::kHealth, 25, 0, "Picked up a medkit.").flags = 0;
    pickup("armor_bonus", "Armor shard", blink("SHARD", "SHARD2", 12, true), Pickup::kArmorBonus, 1, 0,
           "Picked up an armor shard.");
    pickup("armor_light", "Light armor", blink("VEST", "VEST2", 16), Pickup::kArmor, 100, 1,
           "Picked up the light armor.")
        .flags = 0;
    pickup("armor_heavy", "Heavy armor", blink("PLATE", "PLATE2", 16), Pickup::kArmor, 200, 2,
           "Picked up the heavy armor!")
        .flags = 0;
    pickup("clip", "Ammo clip", still("CLIP"), Pickup::kAmmo, 10, kBullets, "Picked up a clip.").flags = 0;
    pickup("bullet_box", "Box of bullets", still("BULLET_BOX"), Pickup::kAmmo, 50, kBullets,
           "Picked up a box of bullets.")
        .flags = 0;
    pickup("shells", "Shells", still("SHELLS"), Pickup::kAmmo, 4, kShells, "Picked up 4 shells.").flags = 0;
    pickup("shell_box", "Box of shells", still("SHELL_BOX"), Pickup::kAmmo, 20, kShells, "Picked up a box of shells.")
        .flags = 0;
    pickup("cell", "Energy cell", still("CELL", true), Pickup::kAmmo, 20, kCells, "Picked up an energy cell.").flags =
        0;
    pickup("cell_pack", "Cell pack", still("CELL_PACK", true), Pickup::kAmmo, 100, kCells, "Picked up a cell pack.")
        .flags = 0;
    pickup("rocket_ammo", "Rocket", still("ROCKET_AMMO"), Pickup::kAmmo, 1, kRockets, "Picked up a rocket.").flags = 0;
    pickup("rocket_box", "Crate of rockets", still("ROCKET_BOX"), Pickup::kAmmo, 5, kRockets,
           "Picked up a crate of rockets.")
        .flags = 0;
    pickup("backpack", "Backpack", still("BACKPACK"), Pickup::kBackpack, 0, 0, "Picked up a backpack full of ammo!")
        .flags = 0;
    pickup("scattergun", "Scattergun", still("W_SCATTER"), Pickup::kWeapon, 8, kScattergun, "You got the scattergun!")
        .flags = 0;
    pickup("autorifle", "Autorifle", still("W_RIFLE"), Pickup::kWeapon, 20, kRifle, "You got the autorifle!").flags = 0;
    pickup("plasma_gun", "Plasma gun", still("W_PLASMA"), Pickup::kWeapon, 40, kPlasmaGun, "You got the plasma gun!")
        .flags = 0;
    pickup("launcher", "Rocket launcher", still("W_LAUNCHER"), Pickup::kWeapon, 2, kLauncher,
           "You got the rocket launcher!")
        .flags = 0;
    pickup("key_red", "Red keycard", blink("KEY_RED", "KEY_RED2", 10, true), Pickup::kKey, 0, 1,
           "Picked up the red keycard.")
        .flags = 0;
    pickup("key_blue", "Blue keycard", blink("KEY_BLUE", "KEY_BLUE2", 10, true), Pickup::kKey, 0, 2,
           "Picked up the blue keycard.")
        .flags = 0;
    pickup("key_yellow", "Yellow keycard", blink("KEY_YELLOW", "KEY_YELLOW2", 10, true), Pickup::kKey, 0, 3,
           "Picked up the yellow keycard.")
        .flags = 0;
    pickup("suit", "Hazard suit", still("SUIT"), Pickup::kSuit, 60 * 60, 0, "Hazard suit: the floors can't hurt you.");
    pickup("scanner", "Map scanner", blink("SCANNER", "SCANNER2", 8, true), Pickup::kMap, 0, 0,
           "Map scanner: the whole level is on your map.");
    pickup("shield", "Shield generator", blink("SHIELD", "SHIELD2", 6, true), Pickup::kShield, 30 * 60, 0,
           "Shield! Nothing can hurt you for a while.");
    pickup("adrenaline", "Adrenaline", still("ADRENALINE"), Pickup::kBerserk, 100, 0,
           "Adrenaline! Your fists hit like hammers.");

    // Decorations.
    auto deco = [&](const char *name, const char *label, int spawn, float radius, float height,
                    uint32_t flags) -> ThingDef & {
        ThingDef d = makeDef(name, label, "Decorations", ThingKind::kDecoration, radius, height);
        d.spawn = spawn;
        d.flags = flags;
        return add(d);
    };
    {
        ThingDef &barrel = deco("barrel", "Explosive barrel", blink("BARREL", "BARREL2", 12), 12, 40,
                                defflag::kSolid | defflag::kShootable | defflag::kNoBlood);
        barrel.health = 20;
        barrel.death = b.run({{"BARREL_BOOM1", 6, Act::kNone, true},
                              {"BOOM1", 6, Act::kScream, true},
                              {"BOOM2", 6, Act::kExplode, true},
                              {"BOOM3", 8, Act::kNone, true}},
                             kStop);
        barrel.deathSound = Sound::kExplode;
        barrel.splash = 128;
        barrel.damageMax = 128;
    }
    deco("lamp", "Floor lamp", still("LAMP", true), 12, 64, defflag::kSolid);
    deco("column", "Tech column", still("COLUMN"), 16, 64, defflag::kSolid);
    deco("plant", "Potted plant", still("PLANT"), 14, 48, defflag::kSolid);
    deco("crate", "Small crate", still("CRATE_SMALL"), 16, 32, defflag::kSolid);
    deco("hanging_light", "Hanging light", still("HANGING_LIGHT", true), 8, 32, defflag::kHanging);
    deco("pipes", "Hanging pipes", still("HANGING_PIPES"), 8, 48, defflag::kHanging);
    deco("blood_pool", "Blood pool", still("BLOOD_POOL"), 16, 1, 0);
    deco("bones", "Remains", still("BONES"), 16, 8, 0);
    deco("torch", "Fire stand",
         b.run({{"TORCH1", 5, Act::kNone, true}, {"TORCH2", 5, Act::kNone, true}, {"TORCH3", 5, Act::kNone, true}},
               kLoop),
         12, 56, defflag::kSolid);
    {
        ThingDef &t = deco("terminal", "Terminal (shows message by tag)", blink("TERMINAL", "TERMINAL2", 20, true), 16,
                           48, defflag::kSolid);
        t.kind = ThingKind::kTerminal;
    }

    // Corpses a mapper can place: each monster's last frame.
    for (const char *m : {"grunt", "enforcer", "crawler", "drone"}) {
        int s = _defs[size_t(find(m))].death;
        while (_states[size_t(s)].tics != -1)
            s = _states[size_t(s)].next;
        ThingDef d =
            makeDef(std::string("dead_") + m, "Dead " + std::string(m), "Decorations", ThingKind::kDecoration, 16, 8);
        d.spawn = s;
        add(d);
    }
}

int ThingCatalog::find(std::string_view name) const {
    for (size_t i = 0; i < _defs.size(); ++i)
        if (_defs[i].name == name)
            return int(i);
    return -1;
}

std::vector<std::string> ThingCatalog::applyOverrides(const std::filesystem::path &file,
                                                      const std::vector<std::string> &sounds) {
    std::vector<std::string> warnings;
    std::vector<IniSection> ini;
    if (const Error e = readIni(file, ini, warnings)) {
        warnings.push_back(file.filename().string() + ": " + e.message);
        return warnings;
    }
    const std::string fileName = file.filename().string();
    Reading r{*this, fileName, sounds, warnings};
    if (r.sounds.empty())
        r.sounds.assign(kSoundNames.begin(), kSoundNames.end());
    for (const IniSection &section : ini) {
        if (section.name.rfind(kWeaponSection, 0) == 0) {
            const std::string_view name = std::string_view(section.name).substr(std::strlen(kWeaponSection));
            const auto w =
                std::find_if(_weapons.begin(), _weapons.end(), [&](const WeaponDef &d) { return d.name == name; });
            if (w == _weapons.end())
                warnings.push_back(fileName + " line " + std::to_string(section.line) + ": no weapon called [" +
                                   section.name + "]");
            else
                applyWeapon(r, *w, section);
            continue;
        }
        const int i = find(section.name);
        if (i < 0) {
            warnings.push_back(fileName + " line " + std::to_string(section.line) + ": no thing called [" +
                               section.name + "]");
            continue;
        }
        applyThing(r, _defs[size_t(i)], section);
    }
    return warnings;
}

} // namespace reluva::strata
