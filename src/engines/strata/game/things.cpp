// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/game/things.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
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
    "",          "pistol",      "shotgun",     "rifle",      "plasma",      "rocket",
    "explode",   "punch",       "player_pain", "player_die", "oof",         "noway",
    "item",      "weapon_up",   "powerup",     "door_open",  "door_close",  "lift",
    "lift_stop", "switch",      "teleport",    "secret",     "human_sight", "human_pain",
    "human_die", "drone_sight", "drone_pain",  "drone_die",  "beast_sight", "beast_pain",
    "beast_die", "brute_sight", "brute_die",   "active",     "claw",        "bolt",
    "splash",    "break",       "message",     "menu",       "menu_choose",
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
    w[kPistol].flashLight = 32;
    w[kPistol].charge = 5;
    w[kPistol].rechargeTics = 60;

    w[kScattergun] = makeWeapon("scattergun", "Scattergun", kShells, 52, "SCATTER", "SCATTER_FIRE", "SCATTER_PUMP");
    w[kScattergun].pellets = 7;
    w[kScattergun].damageMin = 5;
    w[kScattergun].damageMax = 15;
    w[kScattergun].spread = 0.09f;
    w[kScattergun].sound = Sound::kShotgun;
    w[kScattergun].flash = 8;
    w[kScattergun].flashLight = 48;

    w[kRifle] = makeWeapon("autorifle", "Autorifle", kBullets, 7, "RIFLE", "RIFLE_FIRE", "RIFLE");
    w[kRifle].damageMin = 5;
    w[kRifle].damageMax = 15;
    w[kRifle].refireSpread = 0.015f;
    w[kRifle].refireShots = 4;
    w[kRifle].sound = Sound::kRifle;
    w[kRifle].flash = 4;
    w[kRifle].flashLight = 32;

    w[kPlasmaGun] = makeWeapon("plasma_gun", "Plasma Gun", kCells, 6, "PLASMAGUN", "PLASMAGUN_FIRE", "PLASMAGUN");
    w[kPlasmaGun].projectile = "plasma";
    w[kPlasmaGun].flash = 4;
    w[kPlasmaGun].flashLight = 24;

    w[kLauncher] = makeWeapon("launcher", "Launcher", kRockets, 36, "LAUNCHER", "LAUNCHER_FIRE", "LAUNCHER");
    w[kLauncher].projectile = "rocket";
    w[kLauncher].flash = 8;
    w[kLauncher].flashLight = 48;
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
    // The new things this file makes, with their kinds, for settings that name one before it's made.
    std::vector<std::pair<std::string, ThingKind>> coming;

    ThingKind kindOf(const std::string &name, bool &found) const {
        const int i = catalog.find(name);
        found = i >= 0;
        if (found)
            return catalog[i].kind;
        for (const auto &[n, kind] : coming)
            if (n == name) {
                found = true;
                return kind;
            }
        return ThingKind::kDecoration;
    }
    bool isThing(const std::string &name) const {
        bool found = false;
        kindOf(name, found);
        return found;
    }
    bool isProjectile(const std::string &name) const {
        bool found = false;
        return kindOf(name, found) == ThingKind::kProjectile && found;
    }
};

struct FlagName {
    const char *name;
    uint32_t bit;
};

constexpr FlagName kFlagNames[] = {
    {"solid", defflag::kSolid},         {"shootable", defflag::kShootable},
    {"flying", defflag::kFlying},       {"hanging", defflag::kHanging},
    {"countkill", defflag::kCountKill}, {"countitem", defflag::kCountItem},
    {"noblood", defflag::kNoBlood},     {"shadow", defflag::kShadow},
    {"boss", defflag::kBoss},           {"translucent", defflag::kTranslucent},
    {"fixed", defflag::kFixed},
};

// A flags= value: names that set the flags, or names each after + or - that add to or take from `flags`.
bool parseThingFlags(const std::string &value, uint32_t &flags) {
    std::vector<std::string> words;
    for (std::string &w : text::split(value, ','))
        for (std::string &part : text::split(text::trim(w), ' '))
            if (!part.empty())
                words.push_back(part);
    if (words.empty())
        return false;
    if (words.size() == 1 && words[0] == "none") {
        flags = 0;
        return true;
    }
    const bool changes = words[0][0] == '+' || words[0][0] == '-';
    uint32_t out = changes ? flags : 0;
    for (const std::string &w : words) {
        const bool sign = w[0] == '+' || w[0] == '-';
        if (sign != changes)
            return false;
        const std::string name = sign ? w.substr(1) : w;
        const auto f = std::find_if(std::begin(kFlagNames), std::end(kFlagNames),
                                    [&](const FlagName &n) { return name == n.name; });
        if (f == std::end(kFlagNames))
            return false;
        if (w[0] == '-')
            out &= ~f->bit;
        else
            out |= f->bit;
    }
    flags = out;
    return true;
}

// The kinds a new thing may be made, from one of them.
constexpr std::pair<const char *, ThingKind> kKindNames[] = {
    {"monster", ThingKind::kMonster},   {"item", ThingKind::kPickup},         {"decoration", ThingKind::kDecoration},
    {"terminal", ThingKind::kTerminal}, {"character", ThingKind::kCharacter}, {"station", ThingKind::kStation},
};

bool changeableKind(ThingKind kind) {
    return std::any_of(std::begin(kKindNames), std::end(kKindNames), [&](const auto &k) { return k.second == kind; });
}

// A new thing's name, as maps write it: lower-case letters, digits and '_'.
bool thingNamed(std::string_view name) {
    return !name.empty() && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

// What frames=<to> renames by default: the base's first frame up to its first '_' or digit (GRUNT of GRUNT_STAND).
std::string frameStem(const std::string &frame) {
    size_t n = 0;
    while (n < frame.size() && frame[n] != '_' && !(frame[n] >= '0' && frame[n] <= '9'))
        ++n;
    return frame.substr(0, n);
}

// A frame renamed if it starts with `from` as a word: GRUNT_WALK1 and GRUNT2, not GRUNTS.
std::string renamed(const std::string &frame, const std::string &from, const std::string &to) {
    if (from.empty() || frame.compare(0, from.size(), from) != 0)
        return frame;
    if (frame.size() > from.size() && frame[from.size()] != '_' &&
        !(frame[from.size()] >= '0' && frame[from.size()] <= '9'))
        return frame;
    return to + frame.substr(from.size());
}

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

// A thing's runs of states, as things.ini names them.
constexpr const char *kRunNames[] = {"spawn", "see", "melee", "missile", "pain", "death"};
constexpr int ThingDef::*kRuns[] = {&ThingDef::spawn,   &ThingDef::see,  &ThingDef::melee,
                                    &ThingDef::missile, &ThingDef::pain, &ThingDef::death};
constexpr int kRunCount = int(std::size(kRuns));

constexpr std::pair<const char *, Act> kActNames[] = {
    {"look", Act::kLook},       {"chase", Act::kChase},     {"face", Act::kFace},     {"melee", Act::kMelee},
    {"shoot", Act::kShoot},     {"missile", Act::kMissile}, {"scream", Act::kScream}, {"fall", Act::kFall},
    {"explode", Act::kExplode}, {"pain", Act::kPain},       {"guard", Act::kGuard},   {"drip", Act::kDrip},
};

// A run of states things.ini gives a thing: its steps, and where the last goes on to.
struct RunSetting {
    const IniValue *setting = nullptr;
    int run = 0;          // in kRuns
    bool removed = false; // "-": the thing has none
    std::vector<State> steps;
    int then = kStop; // kLoop, kStop, or a run, in kRuns
};

// A run's steps, "FRAME TICS [act] [bright]" between commas, perhaps ending with loop, stop or a run's name.
bool parseRun(const std::string &value, RunSetting &out, std::string &problem) {
    if (value == "-") {
        out.removed = true;
        return true;
    }
    const std::vector<std::string> items = text::split(value, ',');
    for (size_t i = 0; i < items.size(); ++i) {
        std::vector<std::string> words;
        for (const std::string &w : text::split(text::trim(items[i]), ' '))
            if (!w.empty())
                words.push_back(w);
        if (words.size() == 1 && i + 1 == items.size() && i > 0) {
            const auto run = std::find(std::begin(kRunNames), std::end(kRunNames), words[0]);
            if (words[0] == "loop")
                out.then = kLoop;
            else if (words[0] == "stop")
                out.then = kStop;
            else if (run != std::end(kRunNames))
                out.then = int(run - std::begin(kRunNames));
            else
                problem = words[0] + " isn't loop, stop or a run's name";
            return problem.empty();
        }
        State st{"", 0, Act::kNone, 0, false};
        char *end = nullptr;
        const long tics = words.size() >= 2 ? std::strtol(words[1].c_str(), &end, 10) : 0;
        if (words.size() < 2 || words.size() > 4 || !frameNamed(words[0], st.frame)) {
            problem = "\"" + text::trim(items[i]) + "\" isn't a frame's name and its ticks, then perhaps what it does";
            return false;
        }
        if (*end != '\0' || (tics != -1 && (tics < 1 || tics > 3600))) {
            problem = words[1] + " isn't -1 (for ever) or ticks from 1 to 3600";
            return false;
        }
        st.tics = int(tics);
        bool acted = false;
        for (size_t w = 2; w < words.size(); ++w) {
            const auto act = std::find_if(std::begin(kActNames), std::end(kActNames),
                                          [&](const auto &a) { return words[w] == a.first; });
            if (words[w] == "bright" && !st.bright) {
                st.bright = true;
            } else if (act != std::end(kActNames) && !acted) {
                st.act = act->second;
                acted = true;
            } else {
                problem = words[w] + (acted && act != std::end(kActNames) ? ": a step does one thing"
                                      : words[w] == "bright"              ? " twice"
                                                                          : " isn't something a step does, or bright");
                return false;
            }
        }
        out.steps.push_back(std::move(st));
    }
    if (out.steps.size() > 64)
        problem = "more than 64 steps";
    return problem.empty();
}

// Leaves out the runs that would leave the thing without its spawn or see run, go on to a run it won't have,
// or wait for the player with no see run to wake into; dropping one can make another such, so until none is.
void checkRuns(const ThingDef &d, std::vector<RunSetting> &runs, const std::string &file, const std::string &section,
               std::vector<std::string> &warnings) {
    for (bool dropped = true; dropped;) {
        dropped = false;
        std::array<bool, kRunCount> has{};
        for (int k = 0; k < kRunCount; ++k)
            has[size_t(k)] = d.*kRuns[k] >= 0;
        for (const RunSetting &rs : runs)
            has[size_t(rs.run)] = !rs.removed;
        for (auto it = runs.begin(); it != runs.end(); ++it) {
            std::string problem;
            if (it->removed && (it->run == 0 || (it->run == 1 && d.see >= 0)))
                problem = "a thing can't be without its " + std::string(kRunNames[it->run]) + " run";
            else if (it->then >= 0 && !has[size_t(it->then)])
                problem = "goes on to a " + std::string(kRunNames[it->then]) + " run it won't have";
            else if (!has[1] && std::any_of(it->steps.begin(), it->steps.end(),
                                            [](const State &st) { return st.act == Act::kLook; }))
                problem = "look wakes into the see run, which it won't have";
            if (!problem.empty()) {
                Setting(*it->setting, file, section, warnings).warn(problem);
                runs.erase(it);
                dropped = true;
                break;
            }
        }
    }
}

// A section's settings for a thing: Strata's own, or a new one (`made`) whose base= and frames= are already used.
// The runs of states it gives are checked and left in `runs`, for the catalog to make.
void applyThing(const Reading &r, ThingDef &d, const IniSection &section, bool made, std::vector<RunSetting> &runs) {
    bool editorFrame = false;
    const ThingDef before = d;
    const bool place = d.kind == ThingKind::kPlayerStart || d.kind == ThingKind::kTeleportDest;
    // Where each range's ends were last set, for a warning about the pair.
    int damageLine = section.line;
    int meleeLine = section.line;
    int givesLine = 0;
    for (const IniValue &v : section.values) {
        Setting set(v, r.file, section.name, r.warnings);
        const std::string &key = v.key;
        const std::string &value = v.value;
        if (key == "damage_min" || key == "damage_max")
            damageLine = v.line;
        if (key == "melee_min" || key == "melee_max")
            meleeLine = v.line;
        if (key == "base" || key == "frames") {
            if (!made)
                set.warn("[" + section.name + "] is one of Strata's own; " + key + "= is for a new thing");
        } else if (key == "label") {
            d.label = value;
        } else if (key == "message") {
            d.message = value;
        } else if (key == "category") {
            d.category = value;
        } else if (std::find(std::begin(kRunNames), std::end(kRunNames), key) != std::end(kRunNames)) {
            if (place) {
                set.warn("a place's states stay as they are");
                continue;
            }
            RunSetting rs;
            rs.setting = &v;
            rs.run = int(std::find(std::begin(kRunNames), std::end(kRunNames), key) - std::begin(kRunNames));
            std::string problem;
            if (!parseRun(value, rs, problem)) {
                set.warn(problem);
                continue;
            }
            std::erase_if(runs, [&](const RunSetting &o) { return o.run == rs.run; });
            runs.push_back(std::move(rs));
        } else if (key == "editor_frame") {
            if (frameNamed(value, d.editorFrame))
                editorFrame = true;
            else
                set.warn(value + " isn't a frame's name");
        } else if (key == "flags") {
            if (place)
                set.warn("a place's flags stay as they are");
            else if (!parseThingFlags(value, d.flags))
                set.warn(value + " isn't a list of flags, or of flags each after + or -");
        } else if (key == "kind") {
            const auto k = std::find_if(std::begin(kKindNames), std::end(kKindNames),
                                        [&](const auto &n) { return value == n.first; });
            if (!made)
                set.warn("only a new thing's kind can be changed");
            else if (!changeableKind(d.kind))
                set.warn("a projectile's, an effect's or a place's kind stays as it is");
            else if (k == std::end(kKindNames))
                set.warn(value + " isn't monster, item, decoration, terminal, character or station");
            else
                d.kind = k->second;
        } else if (key == "drop") {
            if (value == "-")
                d.drop.clear();
            else if (r.isThing(value))
                d.drop = value;
            else
                set.warn("no thing called " + value);
        } else if (key == "projectile") {
            if (r.isProjectile(value))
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
        } else if (key == "points") {
            set.toInt(d.points, 0, 1000000);
        } else if (key == "carried") {
            set.toFlag(d.carried);
        } else if (key == "pellets") {
            set.toInt(d.pellets, 0, 64);
        } else if (key == "spread") {
            set.toFloat(d.spread, 0, 1);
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
        } else if (key == "gives") {
            // Read once all the settings are, a kind= after it may make it a station.
            const auto ammo = std::find(kAmmoNames.begin(), kAmmoNames.end(), value);
            if (value == "health") {
                d.pickup = Pickup::kHealth;
                d.sub = 0;
            } else if (ammo != kAmmoNames.end()) {
                d.pickup = Pickup::kAmmo;
                d.sub = int(ammo - kAmmoNames.begin());
            } else {
                set.warn(value + " isn't health, bullets, shells, cells or rockets");
            }
            givesLine = v.line;
        } else {
            set.warn("no such setting");
        }
    }
    checkRuns(d, runs, r.file, section.name, r.warnings);
    // The editor shows a thing by its first frame unless it's told otherwise.
    for (const RunSetting &rs : runs)
        if (rs.run == 0 && !editorFrame)
            d.editorFrame = rs.steps.front().frame;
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
    // A pickup's gift is what it is; only a station's is chosen this way.
    if (givesLine && d.kind != ThingKind::kStation) {
        Setting({"gives", "", givesLine}, r.file, section.name, r.warnings).warn("only a station gives on use");
        d.pickup = before.pickup;
        d.sub = before.sub;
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
        } else if (key == "flash_light") {
            set.toInt(w.flashLight, 0, 255);
        } else if (key == "berserk") {
            set.toInt(w.berserk, 1, 100);
        } else if (key == "charge") {
            set.toInt(w.charge, 0, 100);
        } else if (key == "recharge") {
            set.toInt(w.rechargeTics, 1, 3600);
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

// Makes a thing's runs of states from things.ini at the end of `states`. A run replaced is replaced wherever
// the thing went to it: from the ends of its other runs, and as another run that was the same (the brute's
// melee is its missile).
void buildRuns(ThingDef &d, const std::vector<RunSetting> &runs, std::vector<State> &states) {
    std::array<int, kRunCount> old{};
    std::array<int, kRunCount> made{};
    for (int k = 0; k < kRunCount; ++k)
        old[size_t(k)] = made[size_t(k)] = d.*kRuns[k];
    for (const RunSetting &rs : runs) {
        made[size_t(rs.run)] = rs.removed ? -1 : int(states.size());
        for (const State &st : rs.steps) {
            states.push_back(st);
            states.back().next = int(states.size());
        }
    }
    // Before the runs' ends are written, so that one going on to the brute's melee goes on to its new missile.
    for (const RunSetting &rs : runs) {
        const int was = old[size_t(rs.run)];
        if (rs.removed || was < 0)
            continue;
        for (int k = 0; k < kRunCount; ++k)
            if (old[size_t(k)] == was &&
                std::none_of(runs.begin(), runs.end(), [&](const RunSetting &o) { return o.run == k; }))
                made[size_t(k)] = made[size_t(rs.run)];
    }
    for (const RunSetting &rs : runs) {
        if (rs.removed)
            continue;
        const int first = made[size_t(rs.run)];
        State &last = states[size_t(first) + rs.steps.size() - 1];
        last.next = rs.then == kLoop ? first : rs.then == kStop ? kStop : made[size_t(rs.then)];
    }
    for (const RunSetting &rs : runs) {
        const int was = old[size_t(rs.run)];
        if (rs.removed || was < 0)
            continue;
        for (int i = d.firstState; i < d.firstState + d.stateCount; ++i)
            if (states[size_t(i)].next == was)
                states[size_t(i)].next = made[size_t(rs.run)];
    }
    for (int k = 0; k < kRunCount; ++k)
        d.*kRuns[k] = made[size_t(k)];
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

namespace {

// The shortest text that reads back as the same float.
std::string shortest(float f) {
    char text[32];
    const auto [end, ec] = std::to_chars(text, text + sizeof(text), f);
    return ec == std::errc() ? std::string(text, end) : "0";
}

// One section's lines, each key=value.
class SectionText {
public:
    SectionText(std::string &out, const std::string &name) : _out(out) { _out += "\n[" + name + "]\n"; }
    void put(const char *key, const std::string &value) const { _out += std::string(key) + "=" + value + "\n"; }
    void put(const char *key, int value) const { put(key, std::to_string(value)); }
    void put(const char *key, float value) const { put(key, shortest(value)); }

private:
    std::string &_out;
};

} // namespace

std::string ThingCatalog::settingsText(const std::vector<std::string> &sounds) const {
    const auto named = [&](Sound s) {
        if (sounds.empty())
            return std::string(soundName(s));
        return size_t(s) < sounds.size() ? sounds[size_t(s)] : std::string();
    };
    // What a project took away of Strata's own is written as "-", or reading it back would bring it again.
    const ThingCatalog own;
    std::string out =
        "; Every thing's and weapon's settings, as things.ini sets them (docs/engines/strata/formats/things.md).\n"
        "; Copy a section into a project's things.ini to change it there; states aren't listed.\n";
    for (const ThingDef &d : _defs) {
        const int ownIndex = own.find(d.name);
        const ThingDef *before = ownIndex >= 0 ? &own[ownIndex] : nullptr;
        const SectionText s(out, d.name);
        s.put("label", d.label);
        s.put("category", d.category);
        // Only what reading it back accepts of each kind, and settings a kind of it has at all.
        if (d.kind != ThingKind::kPlayerStart && d.kind != ThingKind::kTeleportDest) {
            std::string flags;
            for (const FlagName &f : kFlagNames)
                if (d.flags & f.bit)
                    flags += (flags.empty() ? "" : " ") + std::string(f.name);
            s.put("flags", flags.empty() ? "none" : flags);
        }
        s.put("radius", d.radius);
        s.put("height", d.height);
        if (d.speed > 0)
            s.put("speed", d.speed);
        if (d.health > 0) {
            s.put("health", d.health);
            s.put("pain_chance", d.painChance);
        }
        if (d.points > 0)
            s.put("points", d.points);
        if (d.carried)
            s.put("carried", 1);
        if (d.damageMax > 0) {
            s.put("pellets", d.pellets);
            s.put("damage_min", d.damageMin);
            s.put("damage_max", d.damageMax);
            s.put("spread", d.spread);
        }
        if (d.meleeMax > 0) {
            s.put("melee_min", d.meleeMin);
            s.put("melee_max", d.meleeMax);
        }
        if (d.splash > 0)
            s.put("splash", d.splash);
        if (!d.projectile.empty())
            s.put("projectile", d.projectile);
        if (!d.drop.empty() || (before && !before->drop.empty()))
            s.put("drop", d.drop.empty() ? "-" : d.drop);
        if (d.amount > 0)
            s.put("amount", d.amount);
        if (d.kind == ThingKind::kStation && d.pickup == Pickup::kHealth)
            s.put("gives", std::string("health"));
        else if (d.kind == ThingKind::kStation && d.pickup == Pickup::kAmmo && d.sub >= 0 && d.sub < kAmmoTypes)
            s.put("gives", std::string(kAmmoNames[size_t(d.sub)]));
        if (!d.message.empty())
            s.put("message", d.message);
        for (const auto &[key, field] : {std::pair{"sight_sound", &ThingDef::sightSound},
                                         {"active_sound", &ThingDef::activeSound},
                                         {"attack_sound", &ThingDef::attackSound},
                                         {"pain_sound", &ThingDef::painSound},
                                         {"death_sound", &ThingDef::deathSound}}) {
            const Sound sound = d.*field;
            if (sound != Sound::kNone && !named(sound).empty())
                s.put(key, named(sound));
            else if (before && before->*field != Sound::kNone)
                s.put(key, std::string("-"));
        }
        if (!d.editorFrame.empty())
            s.put("editor_frame", d.editorFrame);
    }
    for (const WeaponDef &w : _weapons) {
        const SectionText s(out, kWeaponSection + w.name);
        s.put("label", w.label);
        s.put("ammo", w.ammo >= 0 && w.ammo < kAmmoTypes ? std::string(kAmmoNames[size_t(w.ammo)]) : "none");
        s.put("per_shot", w.perShot);
        s.put("cooldown", w.cooldown);
        s.put("frames", w.frames[0] + " " + w.frames[1] + " " + w.frames[2]);
        s.put("damage_min", w.damageMin);
        s.put("damage_max", w.damageMax);
        if (w.melee) {
            s.put("berserk", w.berserk);
        } else {
            s.put("pellets", w.pellets);
            s.put("spread", w.spread);
            s.put("refire_spread", w.refireSpread);
            s.put("refire_shots", w.refireShots);
            s.put("steady_first", w.steadyFirst ? 1 : 0);
            s.put("projectile", w.projectile.empty() ? "-" : w.projectile);
        }
        s.put("sound", w.sound == Sound::kNone || named(w.sound).empty() ? "-" : named(w.sound));
        s.put("flash", w.flash);
        s.put("flash_light", w.flashLight);
        s.put("charge", w.charge);
        s.put("recharge", std::max(1, w.rechargeTics));
    }
    return out;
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
        // The players' actors are player1's, so its states are how the others see a player; the editor shows
        // the start marker.
        ThingDef d = makeDef("player1", "Player 1 start", "Places", ThingKind::kPlayerStart, 16, 56);
        d.health = 100;
        d.flags = defflag::kSolid | defflag::kShootable;
        d.spawn = still("PLAYER_STAND");
        d.see = b.run({{"PLAYER_WALK1", 6}, {"PLAYER_WALK2", 6}, {"PLAYER_WALK3", 6}, {"PLAYER_WALK4", 6}}, kLoop);
        d.missile = b.run({{"PLAYER_FIRE", 8, Act::kNone, true}}, d.spawn);
        d.pain = b.run({{"PLAYER_PAIN", 6}}, d.spawn);
        d.death =
            b.run({{"PLAYER_DIE1", 8}, {"PLAYER_DIE2", 8}, {"PLAYER_DIE3", 8}, {"PLAYER_DIE4", 8}, {"PLAYER_DEAD", -1}},
                  kStop);
        d.editorFrame = "PLAYER_START";
        add(d);
        // Where the other players start, and where a deathmatch's players start and come back: only places.
        for (int i = 1; i < 4; ++i) {
            const std::string n = std::to_string(i + 1);
            ThingDef o = makeDef("player" + n, "Player " + n + " start", "Places", ThingKind::kPlayerStart, 16, 56);
            o.spawn = still(("PLAYER" + n + "_START").c_str());
            add(o);
        }
        ThingDef m = makeDef("dm_start", "Deathmatch start", "Places", ThingKind::kPlayerStart, 16, 56);
        m.spawn = still("DM_START");
        add(m);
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

        // A dripper's acid: it falls straight, as fast as a dropped thing comes to fall.
        ThingDef drop = makeDef("acid_drop", "Acid drop", "Projectiles", ThingKind::kProjectile, 4, 6);
        drop.speed = 5;
        drop.flags = defflag::kFlying;
        drop.spawn = b.run({{"DRIP", 4, Act::kNone, true}}, kLoop);
        drop.death = b.run({{"DRIP_HIT1", 5, Act::kNone, true}, {"DRIP_HIT2", 5, Act::kNone, true}}, kStop);
        drop.damageMin = 5;
        drop.damageMax = 15;
        drop.deathSound = Sound::kSplash;
        add(drop);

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
        d.points = 100;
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
        e.points = 200;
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
        c.points = 300;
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

        // Turrets: a gun that never moves, turning to whatever it sees all round, on a stand or hanging from the
        // ceiling. Bolted down, a blast doesn't move one; dead, one on the ceiling falls.
        ThingDef tu = makeDef("turret", "Turret (rifle)", "Monsters", ThingKind::kMonster, 16, 40);
        tu.health = 60;
        tu.points = 300;
        tu.flags = defflag::kSolid | defflag::kShootable | defflag::kCountKill | defflag::kNoBlood | defflag::kFixed;
        tu.spawn = b.run({{"TURRET", 8, Act::kGuard}, {"TURRET2", 8, Act::kGuard}}, kLoop);
        tu.see = tu.spawn;
        tu.missile = b.run({{"TURRET_FIRE", 6, Act::kShoot, true}, {"TURRET", 10}}, tu.spawn);
        tu.death =
            b.run({{"TURRET_DIE1", 6, Act::kScream, true}, {"TURRET_DIE2", 6, Act::kFall}, {"TURRET_DEAD", -1}}, kStop);
        tu.sightSound = Sound::kActive;
        tu.deathSound = Sound::kExplode;
        tu.attackSound = Sound::kRifle;
        tu.damageMin = 3;
        tu.damageMax = 12;
        tu.spread = 0.06f;
        add(tu);

        ThingDef ct = tu;
        ct.name = "ceiling_turret";
        ct.label = "Ceiling turret (rifle)";
        ct.height = 32;
        ct.health = 40;
        ct.points = 300;
        ct.flags |= defflag::kHanging | defflag::kFlying;
        ct.spawn = b.run({{"CTURRET", 8, Act::kGuard}, {"CTURRET2", 8, Act::kGuard}}, kLoop);
        ct.see = ct.spawn;
        ct.missile = b.run({{"CTURRET_FIRE", 6, Act::kShoot, true}, {"CTURRET", 10}}, ct.spawn);
        ct.death = b.run(
            {{"CTURRET_DIE1", 6, Act::kScream, true}, {"CTURRET_DIE2", 6, Act::kFall}, {"CTURRET_DEAD", -1}}, kStop);
        ct.editorFrame.clear();
        add(ct);

        ThingDef dr = makeDef("drone", "Drone (plasma)", "Monsters", ThingKind::kMonster, 20, 40);
        dr.speed = 1.8f;
        dr.health = 80;
        dr.points = 400;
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
        br.points = 5000;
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
    pickup("goggles", "Light goggles", blink("GOGGLES", "GOGGLES2", 8, true), Pickup::kGoggles, 120 * 60, 0,
           "Light goggles: you see as well in the dark.");
    pickup("cloak", "Cloak", blink("CLOAK", "CLOAK2", 6, true), Pickup::kCloak, 60 * 60, 0,
           "Cloak! Monsters can hardly see you.")
        .flags |= defflag::kTranslucent;
    // Worth points and nothing else: the score is shown with Classic Rules on, but kept in every game.
    pickup("credit_chip", "Credit chip (100 points)", still("CHIP"), Pickup::kTreasure, 100, 0, "A credit chip.");
    pickup("gold_bar", "Gold bar (500 points)", still("GOLDBAR"), Pickup::kTreasure, 500, 0, "A gold bar.");
    pickup("jewel", "Jewel (1000 points)", blink("JEWEL", "JEWEL2", 10, true), Pickup::kTreasure, 1000, 0, "A jewel!");
    pickup("strongbox", "Strongbox (5000 points)", still("STRONGBOX"), Pickup::kTreasure, 5000, 0,
           "A strongbox, full!");
    pickup("extra_life", "Extra life", blink("LIFE", "LIFE2", 8, true), Pickup::kLife, 100, 0, "An extra life!");
    // Carried: into the pack, to use when wanted.
    pickup("field_kit", "Field kit (carried: 25 health)", still("FIELDKIT"), Pickup::kHealth, 25, 0,
           "A field kit, for later.")
        .carried = true;
    pickup("shield_charge", "Shield charge (carried: 10 seconds' shield)", blink("SCHARGE", "SCHARGE2", 8, true),
           Pickup::kShield, 10 * 60, 0, "A shield charge, for later.")
        .carried = true;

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
    // Scenery that breaks when shot enough, into pieces that are passed over.
    auto breakable = [&](ThingDef &d, int health, const char *broken) {
        d.flags |= defflag::kShootable | defflag::kNoBlood;
        d.health = health;
        d.death = b.run({{broken, -1, Act::kScream}}, kStop);
        d.deathSound = Sound::kBreak;
    };
    breakable(deco("lamp", "Floor lamp (breaks)", still("LAMP", true), 12, 64, defflag::kSolid), 10, "LAMP_BROKEN");
    deco("column", "Tech column", still("COLUMN"), 16, 64, defflag::kSolid);
    breakable(deco("plant", "Potted plant (breaks)", still("PLANT"), 14, 48, defflag::kSolid), 15, "PLANT_BROKEN");
    breakable(deco("crate", "Small crate (breaks)", still("CRATE_SMALL"), 16, 32, defflag::kSolid), 30, "CRATE_BROKEN");
    deco("hanging_light", "Hanging light", still("HANGING_LIGHT", true), 8, 32, defflag::kHanging);
    deco("pipes", "Hanging pipes", still("HANGING_PIPES"), 8, 48, defflag::kHanging);
    // A ceiling hazard: acid drops on whoever stands under it, then it takes a second and a half to fill again.
    {
        ThingDef &dripper =
            deco("dripper", "Acid dripper (drops on who's under it)", 0, 8, 16, defflag::kHanging | defflag::kFixed);
        dripper.spawn = b.run({{"DRIPPER", 4, Act::kDrip}}, kLoop);
        dripper.missile = b.run({{"DRIPPER_EMPTY", 90}}, dripper.spawn);
        dripper.projectile = "acid_drop";
    }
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

    // People to talk to: Use, and one turns to the player and says its message, by its tag. Shot, it dies, but it's
    // no monster: no kill, and nothing goes after it.
    struct Person {
        const char *name;
        const char *label;
        const char *frames[7]; // standing, standing again, hurt, dying (three), dead
    };
    for (const Person &person :
         {Person{"technician",
                 "Technician (says message by tag)",
                 {"TECH_STAND", "TECH_STAND2", "TECH_PAIN", "TECH_DIE1", "TECH_DIE2", "TECH_DIE3", "TECH_DEAD"}},
          Person{"worker",
                 "Worker (says message by tag)",
                 {"WORKER_STAND", "WORKER_STAND2", "WORKER_PAIN", "WORKER_DIE1", "WORKER_DIE2", "WORKER_DIE3",
                  "WORKER_DEAD"}}}) {
        const auto &f = person.frames;
        ThingDef d = makeDef(person.name, person.label, "Characters", ThingKind::kCharacter, 16, 56);
        d.health = 20;
        d.flags = defflag::kSolid | defflag::kShootable;
        d.spawn = b.run({{f[0], 40}, {f[1], 20}}, kLoop);
        d.pain = b.run({{f[2], 6}, {f[2], 6, Act::kPain}}, d.spawn);
        d.death = b.run({{f[3], 8}, {f[4], 8, Act::kScream}, {f[5], 8, Act::kFall}, {f[6], -1}}, kStop);
        d.painSound = Sound::kHumanPain;
        d.deathSound = Sound::kHumanDeath;
        add(d);
    }

    // Stations: Use, and one gives what the player lacks of its kind, up to its charge (its health), until it's
    // empty, its see run then showing.
    {
        ThingDef h =
            makeDef("health_station", "Health station (refills on use)", "Stations", ThingKind::kStation, 16, 56);
        h.flags = defflag::kSolid;
        h.pickup = Pickup::kHealth;
        h.health = 100;
        h.spawn = blink("HEALTH_STATION", "HEALTH_STATION2", 30, false);
        h.see = still("HEALTH_STATION_EMPTY");
        add(h);
        ThingDef a = h;
        a.name = "ammo_station";
        a.label = "Ammo station (refills bullets on use)";
        a.pickup = Pickup::kAmmo;
        a.sub = 0;
        a.health = 200;
        a.spawn = blink("AMMO_STATION", "AMMO_STATION2", 30, false);
        a.see = still("AMMO_STATION_EMPTY");
        a.editorFrame.clear();
        add(a);
    }
    for (ThingDef &d : _defs)
        measureStates(d);
}

void ThingCatalog::measureStates(ThingDef &d) const {
    std::vector<int> todo;
    for (const int run : {d.spawn, d.see, d.melee, d.missile, d.pain, d.death})
        if (run >= 0)
            todo.push_back(run);
    std::vector<bool> seen(_states.size());
    int low = int(_states.size());
    int high = -1;
    while (!todo.empty()) {
        const int st = todo.back();
        todo.pop_back();
        if (seen[size_t(st)])
            continue;
        seen[size_t(st)] = true;
        low = std::min(low, st);
        high = std::max(high, st);
        if (_states[size_t(st)].next >= 0)
            todo.push_back(_states[size_t(st)].next);
    }
    d.firstState = high >= 0 ? low : 0;
    d.stateCount = high >= 0 ? high - low + 1 : 0;
}

void ThingCatalog::copyStates(ThingDef &d, const std::string &from, const std::string &to) {
    const int first = d.firstState;
    const int count = d.stateCount;
    const int at = int(_states.size());
    // Within the run, a state goes on to its copy; one not on the kind's way that went beyond it stops.
    const auto moved = [&](int st) { return st >= first && st < first + count ? st - first + at : kStop; };
    for (int i = 0; i < count; ++i) {
        State st = _states[size_t(first + i)];
        st.frame = renamed(st.frame, from, to);
        if (st.next >= 0)
            st.next = moved(st.next);
        _states.push_back(std::move(st));
    }
    for (int *run : {&d.spawn, &d.see, &d.melee, &d.missile, &d.pain, &d.death})
        if (*run >= 0)
            *run = moved(*run);
    d.firstState = at;
    d.editorFrame = renamed(d.editorFrame, from, to);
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
    Reading r{*this, fileName, sounds, warnings, {}};
    if (r.sounds.empty())
        r.sounds.assign(kSoundNames.begin(), kSoundNames.end());
    const auto warn = [&](int line, const std::string &what) {
        warnings.push_back(fileName + " line " + std::to_string(line) + ": " + what);
    };
    const auto isWeapon = [](const IniSection &section) { return section.name.rfind(kWeaponSection, 0) == 0; };
    const auto lastValue = [](const IniSection &section, const char *key) -> const IniValue * {
        const IniValue *found = nullptr;
        for (const IniValue &v : section.values)
            if (v.key == key)
                found = &v;
        return found;
    };

    // A thing's section, and the runs of states it gives: a thing of Strata's own first gets states of its own
    // to change, so that another sharing its states (the stalker a crawler's) keeps them.
    const auto applyRuns = [&](const Reading &with, ThingDef &d, const IniSection &section, bool made) {
        std::vector<RunSetting> runs;
        applyThing(with, d, section, made, runs);
        if (runs.empty())
            return;
        if (!made)
            copyStates(d, "", "");
        buildRuns(d, runs, _states);
        measureStates(d);
    };

    // Sections naming no thing there is make new ones, each from its base.
    struct Fresh {
        const IniSection *section;
        const IniValue *base;
        bool ready = false;
    };
    std::vector<Fresh> fresh;
    for (const IniSection &section : ini) {
        if (isWeapon(section) || find(section.name) >= 0)
            continue;
        const IniValue *base = lastValue(section, "base");
        if (!base)
            warn(section.line, "no thing called [" + section.name + "]; a new thing needs base= to start from");
        else if (!thingNamed(section.name))
            warn(section.line, "[" + section.name + "]: a new thing's name is of lower-case letters, digits and _");
        else
            fresh.push_back({&section, base});
    }
    const auto freshNamed = [&](const std::string &name) {
        return std::find_if(fresh.begin(), fresh.end(), [&](const Fresh &f) { return f.section->name == name; });
    };
    // Each after its base, so one may be made from another made here, whatever their order in the file.
    std::vector<const Fresh *> order;
    for (bool more = true; more;) {
        more = false;
        for (Fresh &f : fresh) {
            const auto base = freshNamed(f.base->value);
            if (!f.ready && (find(f.base->value) >= 0 || (base != fresh.end() && base->ready))) {
                f.ready = more = true;
                order.push_back(&f);
            }
        }
    }
    for (const Fresh &f : fresh) {
        if (f.ready)
            continue;
        // Made from nothing there is, or from itself by way of others; or from one that can't be made itself.
        Setting set(*f.base, fileName, f.section->name, warnings);
        auto b = freshNamed(f.base->value);
        if (b == fresh.end()) {
            set.warn("no thing called " + f.base->value);
            continue;
        }
        std::string path = f.section->name;
        bool loop = false;
        for (size_t steps = 0; b != fresh.end() && steps <= fresh.size() && !loop; ++steps) {
            path += " from " + b->section->name;
            loop = b->section->name == f.section->name;
            b = freshNamed(b->base->value);
        }
        set.warn(loop ? "made from itself: " + path : f.base->value + " can't be made");
    }
    for (const Fresh *f : order) {
        // Kinds can't change to or from a projectile's, so the base's says whether it's one.
        bool found = false;
        r.coming.emplace_back(f->section->name, r.kindOf(f->base->value, found));
    }

    for (const IniSection &section : ini)
        if (!isWeapon(section) && find(section.name) >= 0)
            applyRuns(r, _defs[size_t(find(section.name))], section, false);
    for (const Fresh *f : order) {
        const IniSection &section = *f->section;
        ThingDef d = _defs[size_t(find(f->base->value))];
        d.name = section.name;
        d.label = section.name;
        std::string from;
        std::string to;
        if (const IniValue *frames = lastValue(section, "frames")) {
            const Setting set(*frames, fileName, section.name, warnings);
            const size_t colon = frames->value.find(':');
            const bool named = colon == std::string::npos ? frameNamed(frames->value, to)
                                                          : frameNamed(frames->value.substr(0, colon), from) &&
                                                                frameNamed(frames->value.substr(colon + 1), to);
            if (colon == std::string::npos && named && d.spawn >= 0)
                from = frameStem(_states[size_t(d.spawn)].frame);
            if (!named) {
                // OLD may have been read before NEW wasn't: the frames keep their base's names.
                from.clear();
                set.warn(frames->value + " isn't a frame's name, or two with : between");
            } else if (from.empty()) {
                set.warn(f->base->value + "'s frames have no name to change: give the part to change, as OLD:NEW");
            }
        }
        copyStates(d, from, to);
        _defs.push_back(std::move(d));
        applyRuns(r, _defs.back(), section, true);
    }

    for (const IniSection &section : ini) {
        if (!isWeapon(section))
            continue;
        const std::string_view name = std::string_view(section.name).substr(std::strlen(kWeaponSection));
        const auto w =
            std::find_if(_weapons.begin(), _weapons.end(), [&](const WeaponDef &d) { return d.name == name; });
        if (w == _weapons.end())
            warn(section.line, "no weapon called [" + section.name + "]");
        else
            applyWeapon(r, *w, section);
    }
    return warnings;
}

} // namespace reluva::strata
