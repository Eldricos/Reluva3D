// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/project.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace reluva::platformer {

namespace {

// [player]'s keys and the fields they set, with the range each may have.
struct TuningKey {
    const char *key;
    int Tuning::*field;
    int min;
    int max;
};
const TuningKey kTuningKeys[] = {
    {"walk", &Tuning::walk, 1, 256},
    {"air", &Tuning::air, 1, 256},
    {"jump", &Tuning::jump, 1, 512},
    {"jump_hold", &Tuning::jumpHold, 0, 120},
    {"coyote", &Tuning::coyote, 0, 60},
    {"jump_buffer", &Tuning::jumpBuffer, 0, 60},
    {"gravity", &Tuning::gravity, 1, 64},
    {"max_fall", &Tuning::maxFall, 1, 256},
    {"pogo", &Tuning::pogo, 1, 512},
    {"pogo_high", &Tuning::pogoHigh, 1, 512},
    {"pogo_hold", &Tuning::pogoHold, 0, 120},
    {"climb", &Tuning::climb, 1, 256},
    {"slide", &Tuning::slide, 1, 256},
    {"shot", &Tuning::shot, 1, 512},
    {"shot_ticks", &Tuning::shotTicks, 1, 600},
    {"conveyor", &Tuning::conveyor, 0, 256},
    {"spring", &Tuning::spring, 1, 512},
    {"swim", &Tuning::swim, 1, 256},
    {"water_walk", &Tuning::waterWalk, 1, 256},
    {"water_gravity", &Tuning::waterGravity, 0, 64},
    {"water_fall", &Tuning::waterFall, 1, 256},
    {"knock_back", &Tuning::knockBack, 0, 256},
    {"knock_up", &Tuning::knockUp, 0, 512},
    {"hurt_ticks", &Tuning::hurtTicks, 0, 600},
    {"boost_jump", &Tuning::boostJump, 100, 300},
    {"boost_walk", &Tuning::boostWalk, 100, 300},
    {"ladder", &Tuning::ladder, 1, 128},
    {"wall_cling", &Tuning::wallCling, 0, 1},
    {"cling_slide", &Tuning::clingSlide, 0, 64},
    {"wall_kick", &Tuning::wallKick, 0, 256},
    {"push", &Tuning::push, 1, 128},
    {"rope_pump", &Tuning::ropePump, 0, 512},
};

// [view]'s, the same way.
struct ViewKey {
    const char *key;
    int ViewTuning::*field;
    int min;
    int max;
};
const ViewKey kViewKeys[] = {
    {"lead", &ViewTuning::lead, 0, 160},
    {"lead_turn", &ViewTuning::leadTurn, 0, 240},
    {"lead_speed", &ViewTuning::leadSpeed, 1, 32},
    {"zone", &ViewTuning::zone, 0, 100},
    {"stand_at", &ViewTuning::standAt, 0, 100},
    {"settle", &ViewTuning::settle, 1, 60},
    {"top", &ViewTuning::top, 0, 50},
    {"bottom", &ViewTuning::bottom, 0, 50},
    {"fast_fall", &ViewTuning::fastFall, 1, 256},
    {"fall_shows", &ViewTuning::fallShows, 0, 200},
    {"look_after", &ViewTuning::lookAfter, 1, 240},
    {"look_up", &ViewTuning::lookUp, 0, 200},
    {"look_down", &ViewTuning::lookDown, 0, 200},
    {"look_speed", &ViewTuning::lookSpeed, 1, 32},
};

// [easy]'s, [normal]'s and [hard]'s keys, the same way.
struct SkillKey {
    const char *key;
    int SkillTuning::*field;
    int min;
    int max;
};
const SkillKey kSkillKeys[] = {
    {"extra_lives", &SkillTuning::extraLives, -98, 98},     {"extra_ammo", &SkillTuning::extraAmmo, -99, 99},
    {"enemy_speed", &SkillTuning::enemySpeed, 25, 400},     {"extra_shots", &SkillTuning::extraShots, -49, 49},
    {"dart_interval", &SkillTuning::dartInterval, 25, 400}, {"extra_health", &SkillTuning::extraHealth, -98, 98},
};

// The sections of each Skill, in its order.
const char *const kSkillSections[] = {"easy", "normal", "hard"};

int skillSection(const std::string &name) {
    for (int i = 0; i < 3; ++i)
        if (name == kSkillSections[i])
            return i;
    return -1;
}

// An enemy type's number parts and the fields they set.
struct EnemyNumber {
    const char *key;
    int EnemyType::*field;
};
const EnemyNumber kEnemyNumbers[] = {
    {"speed", &EnemyType::speed},
    {"hop", &EnemyType::hop},
    {"hop_random", &EnemyType::hopRandom},
    {"hop_every", &EnemyType::hopEvery},
    {"hop_every_random", &EnemyType::hopEveryRandom},
    {"hop_near", &EnemyType::hopNear},
    {"wave", &EnemyType::wave},
    {"wave_ticks", &EnemyType::waveTicks},
    {"follow", &EnemyType::follow},
    {"sight", &EnemyType::sight},
    {"charge_speed", &EnemyType::chargeSpeed},
    {"charge_ticks", &EnemyType::chargeTicks},
    {"drop_across", &EnemyType::dropAcross},
    {"drop_down", &EnemyType::dropDown},
    {"drop_wait", &EnemyType::dropWait},
    {"climb", &EnemyType::climb},
    {"shots", &EnemyType::shots},
    {"pause", &EnemyType::pause},
    {"points", &EnemyType::points},
    {"damage", &EnemyType::damage},
    {"dart_damage", &EnemyType::dartDamage},
    {"shoot", &EnemyType::shoot},
    {"shoot_range", &EnemyType::shootRange},
    {"dart_speed", &EnemyType::dartSpeed},
    {"width", &EnemyType::width},
    {"height", &EnemyType::height},
    {"scale", &EnemyType::scale},
    {"summons", &EnemyType::summons},
    {"phase2", &EnemyType::phase2},
    {"phase3", &EnemyType::phase3},
    {"weak_x", &EnemyType::weakX},
    {"weak_y", &EnemyType::weakY},
    {"weak_w", &EnemyType::weakW},
    {"weak_h", &EnemyType::weakH},
};

// Its parts of any text.
struct EnemyText {
    const char *key;
    std::string EnemyType::*field;
};
const EnemyText kEnemyTexts[] = {
    {"pattern", &EnemyType::pattern},
    {"phase2_as", &EnemyType::phase2As},
    {"phase3_as", &EnemyType::phase3As},
    {"attached", &EnemyType::attached},
};

// Its on-or-off parts: the first choice is false.
struct EnemyFlag {
    const char *key;
    bool EnemyType::*field;
};
const EnemyFlag kEnemyFlags[] = {
    {"edges", &EnemyType::edges}, {"gravity", &EnemyType::gravity}, {"touch", &EnemyType::harms},
    {"stomp", &EnemyType::stomp}, {"boss", &EnemyType::boss},       {"guarded", &EnemyType::guarded},
};

const EnemyPart *findEnemyPart(std::string_view key) {
    for (const EnemyPart &part : enemyParts())
        if (key == part.key)
            return &part;
    return nullptr;
}

int choiceIndex(const EnemyPart &part, const std::string &value) {
    for (size_t i = 0; i < part.choices.size(); ++i)
        if (value == part.choices[i])
            return int(i);
    return -1;
}

const char *const kEnemyPrefix = "enemy";

// Whether a section is an [enemy <name>], and the name it gives.
bool enemySection(const std::string &section, std::string &name) {
    if (!section.starts_with(kEnemyPrefix) || (section.size() > 5 && section[5] != ' ' && section[5] != '\t'))
        return false;
    name = text::trim(section.substr(5));
    return true;
}

const char *const kEpisodePrefix = "episode";

// Whether a section is an [episode <id>], and the id it gives.
bool episodeSection(const std::string &section, std::string &id) {
    if (!section.starts_with(kEpisodePrefix) || (section.size() > 7 && section[7] != ' ' && section[7] != '\t'))
        return false;
    id = text::trim(section.substr(7));
    return true;
}

// What a walker, a hopper and the rest do, for Check: "for one that walks".
const char *const kMoveVerbs[kEnemyMoves] = {"walks", "hops", "flies", "charges", "drops", "stays put"};

} // namespace

const char *const kEnemyMoveNames[kEnemyMoves] = {"walk", "hop", "fly", "charge", "drop", "fixed"};
const char *const kEnemyAimNames[kEnemyAims] = {"ahead", "player", "up", "down"};
const char *const kEnemyLookNames[kEnemyLooks] = {"walker",  "hopper", "flyer",  "charger",
                                                  "dropper", "guard",  "shooter"};
const char *const kAbilityNames[kAbilities] = {"swim", "pogo", "shoot"};
const char *const kWeaponLookNames[kWeaponLooks] = {"blaster", "pellet", "bolt"};
const char *const kBoostNames[kBoosts] = {"invincible", "jump", "speed", "points"};

int boostByName(std::string_view name) {
    for (int i = 0; i < kBoosts; ++i)
        if (name == kBoostNames[i])
            return i + 1;
    return kBoostNone;
}

bool parseBoosts(std::string_view names, int &out) {
    out = 0;
    std::string list(names);
    std::replace(list.begin(), list.end(), ',', ' ');
    for (const std::string &name : text::split(list, ' ')) {
        if (name.empty())
            continue;
        const int boost = boostByName(name);
        if (boost == kBoostNone) {
            out = 0;
            return false;
        }
        out |= 1 << (boost - 1);
    }
    return true;
}

std::string boostNames(int boosts) {
    std::string out;
    for (int i = 0; i < kBoosts; ++i)
        if (boosts & (1 << i))
            out += (out.empty() ? "" : ",") + std::string(kBoostNames[i]);
    return out;
}

const char *const kExtraObjectNames[kExtraObjects] = {"box",   "device",  "letter", "trigger", "spawner", "shake",
                                                      "flood", "crusher", "scroll", "crate",   "rope"};

bool parseExtraObjects(std::string_view names, int &out) {
    out = 0;
    std::string list(names);
    std::replace(list.begin(), list.end(), ',', ' ');
    for (const std::string &name : text::split(list, ' ')) {
        if (name.empty())
            continue;
        const auto at = std::find(std::begin(kExtraObjectNames), std::end(kExtraObjectNames), name);
        if (at == std::end(kExtraObjectNames)) {
            out = 0;
            return false;
        }
        out |= 1 << int(at - std::begin(kExtraObjectNames));
    }
    return true;
}

std::string extraObjectNames(int objects) {
    std::string out;
    for (int i = 0; i < kExtraObjects; ++i)
        if (objects & (1 << i))
            out += (out.empty() ? "" : ",") + std::string(kExtraObjectNames[i]);
    return out;
}

int abilityBit(std::string_view name) {
    for (int i = 0; i < kAbilities; ++i)
        if (name == kAbilityNames[i])
            return 1 << i;
    return 0;
}

bool parseAbilities(std::string_view names, int &out) {
    out = 0;
    std::string list(names);
    std::replace(list.begin(), list.end(), ',', ' ');
    for (const std::string &name : text::split(list, ' ')) {
        if (name.empty())
            continue;
        const int bit = abilityBit(name);
        if (bit == 0) {
            out = 0;
            return false;
        }
        out |= bit;
    }
    return true;
}

std::string abilityNames(int abilities) {
    std::string out;
    for (int i = 0; i < kAbilities; ++i)
        if (abilities & (1 << i))
            out += (out.empty() ? "" : ",") + std::string(kAbilityNames[i]);
    return out;
}

EnemyType enemyDefaults(EnemyMove move, const std::string &name) {
    EnemyType t;
    t.name = name;
    t.move = move;
    switch (move) {
    case EnemyMove::kWalk:
        break;
    case EnemyMove::kHop:
        t.speed = 16;
        t.hop = 36;
        t.hopRandom = 16;
        t.points = 200;
        t.looks = 1;
        break;
    case EnemyMove::kFly:
        t.speed = 10;
        t.height = 12;
        t.points = 200;
        t.looks = 2;
        break;
    case EnemyMove::kCharge:
        t.height = 16;
        t.shots = 2;
        t.points = 500;
        t.looks = 3;
        break;
    case EnemyMove::kDrop:
        t.speed = 0;
        t.height = 12;
        t.points = 200;
        t.looks = 4;
        break;
    case EnemyMove::kFixed:
        // As the shooter: a tile's size, fixed in the wall, harmless and never stunned.
        t.speed = 0;
        t.gravity = false;
        t.shots = 0;
        t.harms = false;
        t.points = 0;
        t.shoot = 120;
        t.width = 16;
        t.height = 16;
        t.looks = 6;
        break;
    }
    return t;
}

bool enemyTypeName(std::string_view name) {
    return !name.empty() && name.size() <= 32 && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

const std::vector<EnemyPart> &enemyParts() {
    static const std::vector<EnemyPart> kParts = {
        {"move", "Moves", {"walk", "hop", "fly", "charge", "drop", "fixed"}},
        {"speed", "Speed", {}, 0, 256, " /16 px"},
        {"edges", "At Edges", {"fall", "turn"}},
        {"gravity", "Gravity", {"off", "on"}},
        {"hop", "Hop", {}, 0, 512, " /16 px", "None"},
        {"hop_random", "Hop Random", {}, 0, 512, " /16 px"},
        {"hop_every", "Hop Every", {}, 1, 6000, " ticks"},
        {"hop_every_random", "Every Random", {}, 0, 6000, " ticks"},
        {"hop_near", "Hop Near", {}, 0, 64, " tiles", "Anywhere"},
        {"wave", "Wave", {}, 0, 64, " px"},
        {"wave_ticks", "Wave Ticks", {}, 2, 6000, " ticks"},
        {"follow", "Follows", {}, 0, 64, " tiles", "Never"},
        {"sight", "Sight", {}, 1, 64, " tiles"},
        {"charge_speed", "Charge Speed", {}, 1, 256, " /16 px"},
        {"charge_ticks", "Charge Ticks", {}, 1, 6000, " ticks"},
        {"drop_across", "Drop Across", {}, 1, 16, " tiles"},
        {"drop_down", "Drop Down", {}, 1, 64, " tiles"},
        {"drop_wait", "Drop Wait", {}, 0, 6000, " ticks"},
        {"climb", "Climb", {}, 1, 256, " /16 px"},
        {"shots", "Shots to Stun", {}, 0, 50, "", "Never"},
        {"pause", "Shot Pauses", {}, 0, 6000, " ticks", "None"},
        {"touch", "Touch", {"safe", "harm"}},
        {"damage", "Damage", {}, 1, 99, " health"},
        {"stomp", "Pogo Stuns", {"off", "on"}},
        {"points", "Points", {}, 0, 100000, ""},
        {"boss", "Health Bar", {"off", "on"}},
        {"shoot", "Shoots Every", {}, 0, 6000, " ticks", "Never"},
        {"shoot_range", "Shoot Range", {}, 0, 64, " tiles", "Anywhere"},
        {"aim", "Fires", {"ahead", "player", "up", "down"}},
        {"dart_speed", "Dart Speed", {}, 1, 256, " /16 px"},
        {"dart_damage", "Dart Damage", {}, 1, 99, " health"},
        {"width", "Width", {}, 2, 64, " px"},
        {"height", "Height", {}, 2, 64, " px"},
        {"looks", "Looks Like", {"walker", "hopper", "flyer", "charger", "dropper", "guard", "shooter"}},
        {"scale", "Drawn Size", {}, 1, 4, "x"},
        {"pattern", "Pattern", {}, 0, 0, "", nullptr, true},
        {"summons", "Summons Up To", {}, 1, 16, ""},
        {"phase2", "Phase 2 At", {}, 0, 50, " shots left", "Never"},
        {"phase2_as", "Phase 2 As", {}, 0, 0, "", nullptr, true},
        {"phase3", "Phase 3 At", {}, 0, 50, " shots left", "Never"},
        {"phase3_as", "Phase 3 As", {}, 0, 0, "", nullptr, true},
        {"weak_x", "Weak Spot X", {}, 0, 64, " px"},
        {"weak_y", "Weak Spot Y", {}, 0, 64, " px"},
        {"weak_w", "Weak Spot W", {}, 0, 64, " px", "None"},
        {"weak_h", "Weak Spot H", {}, 0, 64, " px"},
        {"attached", "Attached", {}, 0, 0, "", nullptr, true},
        {"guarded", "Guarded", {"off", "on"}},
    };
    return kParts;
}

std::string enemyPartValue(const EnemyType &type, const char *key) {
    const std::string_view k = key;
    if (k == "move")
        return kEnemyMoveNames[int(type.move)];
    if (k == "aim")
        return kEnemyAimNames[int(type.aim)];
    if (k == "looks")
        return kEnemyLookNames[std::clamp(type.looks, 0, kEnemyLooks - 1)];
    for (const EnemyFlag &f : kEnemyFlags)
        if (k == f.key)
            return findEnemyPart(k)->choices[type.*f.field ? 1 : 0];
    for (const EnemyNumber &n : kEnemyNumbers)
        if (k == n.key)
            return std::to_string(type.*n.field);
    for (const EnemyText &t : kEnemyTexts)
        if (k == t.key)
            return type.*t.field;
    return {};
}

bool setEnemyPart(EnemyType &type, const char *key, const std::string &value) {
    const EnemyPart *part = findEnemyPart(key);
    if (!part)
        return false;
    if (part->text) {
        for (const EnemyText &t : kEnemyTexts)
            if (std::string_view(key) == t.key)
                type.*t.field = text::trim(value);
        return true;
    }
    if (part->choices.empty()) {
        int n = 0;
        if (!parseNumber(value, n, part->min, part->max))
            return false;
        for (const EnemyNumber &number : kEnemyNumbers)
            if (std::string_view(key) == number.key)
                type.*number.field = n;
        return true;
    }
    const int choice = choiceIndex(*part, value);
    if (choice < 0)
        return false;
    const std::string_view k = key;
    if (k == "move")
        type.move = EnemyMove(choice);
    else if (k == "aim")
        type.aim = EnemyAim(choice);
    else if (k == "looks")
        type.looks = choice;
    for (const EnemyFlag &f : kEnemyFlags)
        if (k == f.key)
            type.*f.field = choice == 1;
    return true;
}

namespace {

// A weapon's number parts and on-or-off parts, as an enemy type's.
struct WeaponNumber {
    const char *key;
    int Weapon::*field;
};
const WeaponNumber kWeaponNumbers[] = {
    {"speed", &Weapon::speed},
    {"ticks", &Weapon::ticks},
    {"every", &Weapon::every},
    {"spread", &Weapon::spread},
    {"spread_step", &Weapon::spreadStep},
    {"damage", &Weapon::damage},
    {"ammo", &Weapon::ammo},
};
struct WeaponFlag {
    const char *key;
    bool Weapon::*field;
};
const WeaponFlag kWeaponFlags[] = {
    {"hold", &Weapon::hold}, {"pierce", &Weapon::pierce}, {"unlimited", &Weapon::unlimited}};

const EnemyPart *findWeaponPart(std::string_view key) {
    for (const EnemyPart &part : weaponParts())
        if (key == part.key)
            return &part;
    return nullptr;
}

const char *const kWeaponPrefix = "weapon";

// Whether a section is a [weapon <name>], and the name it gives.
bool weaponSection(const std::string &section, std::string &name) {
    if (!section.starts_with(kWeaponPrefix) || (section.size() > 6 && section[6] != ' ' && section[6] != '\t'))
        return false;
    name = text::trim(section.substr(6));
    return true;
}

} // namespace

const std::vector<EnemyPart> &weaponParts() {
    static const std::vector<EnemyPart> kParts = {
        {"speed", "Shot Speed", {}, 1, 512, " /16 px"},
        {"ticks", "Shot Ticks", {}, 1, 600, " ticks"},
        {"every", "Fires Every", {}, 1, 600, " ticks"},
        {"hold", "Held Fires", {"off", "on"}},
        {"spread", "At Once", {}, 1, kMaxSpread, " shots"},
        {"spread_step", "Fanned By", {}, 0, 256, " /16 px"},
        {"damage", "Damage", {}, 1, 50, " hits"},
        {"pierce", "Pierces", {"off", "on"}},
        {"ammo", "Pickup Gives", {}, 0, 99, " shots"},
        {"unlimited", "Unlimited", {"off", "on"}},
        {"looks", "Looks Like", {"blaster", "pellet", "bolt"}},
    };
    return kParts;
}

std::string weaponPartValue(const Weapon &weapon, const char *key) {
    const std::string_view k = key;
    if (k == "looks")
        return kWeaponLookNames[std::clamp(weapon.looks, 0, kWeaponLooks - 1)];
    for (const WeaponFlag &f : kWeaponFlags)
        if (k == f.key)
            return weapon.*f.field ? "on" : "off";
    for (const WeaponNumber &n : kWeaponNumbers)
        if (k == n.key)
            return std::to_string(weapon.*n.field);
    return {};
}

bool setWeaponPart(Weapon &weapon, const char *key, const std::string &value) {
    const EnemyPart *part = findWeaponPart(key);
    if (!part)
        return false;
    const std::string_view k = key;
    if (part->choices.empty()) {
        int n = 0;
        if (!parseNumber(value, n, part->min, part->max))
            return false;
        for (const WeaponNumber &number : kWeaponNumbers)
            if (k == number.key)
                weapon.*number.field = n;
        return true;
    }
    const int choice = choiceIndex(*part, value);
    if (choice < 0)
        return false;
    if (k == "looks")
        weapon.looks = choice;
    for (const WeaponFlag &f : kWeaponFlags)
        if (k == f.key)
            weapon.*f.field = choice == 1;
    return true;
}

std::vector<std::string> weaponProblems(const Weapon &w) {
    std::vector<std::string> problems;
    const std::string the = "The weapon " + w.name;
    const Weapon defaults;
    if (w.spread == 1 && w.spreadStep != defaults.spreadStep)
        problems.push_back(the +
                           " sets spread_step, which does nothing for one that fires one shot at once (spread=1)");
    if (w.unlimited && w.ammo != defaults.ammo)
        problems.push_back(the + " sets ammo, which does nothing for one that never runs out (unlimited=on)");
    if (!w.unlimited && w.ammo == 0)
        problems.push_back(the + " gives no shots a pickup (ammo=0), so a pickup that doesn't say gives a weapon "
                                 "that can't fire");
    std::vector<std::string> keys = {"label"};
    for (const EnemyPart &part : weaponParts())
        keys.push_back(part.key);
    for (const std::string &line : w.unused) {
        std::string key;
        std::string value;
        keyValue(line, key, value);
        const std::string near = nearestName(key, keys);
        problems.push_back(the + " has no part called " + key + (near.empty() ? std::string() : " (" + near + "?)"));
    }
    return problems;
}

const char *const kItemUseNames[kItemUses] = {"bomb", "card", "heal", "boost"};

namespace {

// An item's number parts, as a weapon's.
struct ItemNumber {
    const char *key;
    int ItemType::*field;
};
const ItemNumber kItemNumbers[] = {
    {"max", &ItemType::max},          {"amount", &ItemType::amount}, {"fuse", &ItemType::fuse},
    {"radius", &ItemType::radius},    {"damage", &ItemType::damage}, {"self_damage", &ItemType::selfDamage},
    {"throw", &ItemType::throwSpeed}, {"heal", &ItemType::heal},     {"seconds", &ItemType::seconds},
};

const EnemyPart *findItemPart(std::string_view key) {
    for (const EnemyPart &part : itemParts())
        if (key == part.key)
            return &part;
    return nullptr;
}

const char *const kItemPrefix = "item";

// Whether a section is an [item <name>], and the name it gives.
bool itemSection(const std::string &section, std::string &name) {
    if (!section.starts_with(kItemPrefix) || (section.size() > 4 && section[4] != ' ' && section[4] != '\t'))
        return false;
    name = text::trim(section.substr(4));
    return true;
}

} // namespace

const std::vector<EnemyPart> &itemParts() {
    static const std::vector<EnemyPart> kParts = {
        {"use", "Use", {"bomb", "card", "heal", "boost"}},
        {"max", "Most Carried", {}, 1, 99, ""},
        {"amount", "Pickup Gives", {}, 1, 99, ""},
        {"fuse", "Fuse", {}, 1, 600, " ticks"},
        {"radius", "Blast Reach", {}, 1, 8, " tiles"},
        {"damage", "Damage", {}, 1, 50, " hits"},
        {"self_damage", "Hurts Players", {}, 0, 99, " health", "No"},
        {"throw", "Thrown", {}, 0, 128, " /16 px", "Put Down"},
        {"kept", "Kept", {"off", "on"}},
        {"heal", "Heals", {}, 1, 99, " health"},
        {"boost", "Boost", {"invincible", "jump", "speed", "points"}},
        {"seconds", "Seconds", {}, 1, 120, " s"},
    };
    return kParts;
}

std::string itemPartValue(const ItemType &item, const char *key) {
    const std::string_view k = key;
    if (k == "use")
        return kItemUseNames[std::clamp(int(item.use), 0, kItemUses - 1)];
    if (k == "kept")
        return item.kept ? "on" : "off";
    if (k == "boost")
        return kBoostNames[std::clamp(item.boost, 1, kBoosts) - 1];
    for (const ItemNumber &n : kItemNumbers)
        if (k == n.key)
            return std::to_string(item.*n.field);
    return {};
}

bool setItemPart(ItemType &item, const char *key, const std::string &value) {
    const EnemyPart *part = findItemPart(key);
    if (!part)
        return false;
    const std::string_view k = key;
    if (part->choices.empty()) {
        int n = 0;
        if (!parseNumber(value, n, part->min, part->max))
            return false;
        for (const ItemNumber &number : kItemNumbers)
            if (k == number.key)
                item.*number.field = n;
        return true;
    }
    const int choice = choiceIndex(*part, value);
    if (choice < 0)
        return false;
    if (k == "use")
        item.use = ItemUse(choice);
    else if (k == "kept")
        item.kept = choice == 1;
    else if (k == "boost")
        item.boost = choice + 1;
    return true;
}

bool itemPartUsed(const ItemType &item, const char *key) {
    const std::string_view k = key;
    if (k == "fuse" || k == "radius" || k == "damage" || k == "self_damage" || k == "throw")
        return item.use == ItemUse::kBomb;
    if (k == "kept")
        return item.use == ItemUse::kCard;
    if (k == "heal")
        return item.use == ItemUse::kHeal;
    if (k == "boost" || k == "seconds")
        return item.use == ItemUse::kBoost;
    return true;
}

std::vector<std::string> itemTypeProblems(const ItemType &item) {
    std::vector<std::string> problems;
    const std::string the = "The item " + item.name;
    const ItemType defaults;
    for (const EnemyPart &part : itemParts())
        if (!itemPartUsed(item, part.key) && itemPartValue(item, part.key) != itemPartValue(defaults, part.key))
            problems.push_back(the + " sets " + part.key + ", which does nothing for one whose use is " +
                               kItemUseNames[int(item.use)]);
    if (item.amount > item.max)
        problems.push_back(the + text::format(" gives %d a pickup, more than the %d carried at most: a pickup gives "
                                              "no more than that",
                                              item.amount, item.max));
    std::vector<std::string> keys = {"label"};
    for (const EnemyPart &part : itemParts())
        keys.push_back(part.key);
    for (const std::string &line : item.unused) {
        std::string key;
        std::string value;
        keyValue(line, key, value);
        const std::string near = nearestName(key, keys);
        problems.push_back(the + " has no part called " + key + (near.empty() ? std::string() : " (" + near + "?)"));
    }
    return problems;
}

namespace {

// A step's words: split at white space, none empty.
std::vector<std::string> words(std::string_view text) {
    std::vector<std::string> out;
    for (const std::string &word : text::split(text, ' '))
        if (const std::string w = text::trim(word); !w.empty())
            out.push_back(w);
    return out;
}

// Whether a type's pattern has a step of the action.
bool patternDoes(const EnemyType &t, PatternAction action) {
    const std::vector<PatternStep> steps = parsePattern(t.pattern);
    return std::any_of(steps.begin(), steps.end(), [&](const PatternStep &s) { return s.action == action; });
}

// Whether it comes down to the ground, where a hop starts.
bool falls(const EnemyType &t) {
    return t.move == EnemyMove::kHop || t.move == EnemyMove::kDrop || (t.gravity && t.move != EnemyMove::kFly);
}

} // namespace

const char *const kPatternActionNames[kPatternActions] = {"walk", "charge", "hop", "shoot", "summon", "rest"};

std::vector<PatternStep> parsePattern(std::string_view text, std::vector<std::string> *problems) {
    std::vector<PatternStep> steps;
    const auto say = [&](const std::string &step, const std::string &why) {
        if (problems)
            problems->push_back("the step \"" + step + "\" " + why);
    };
    for (const std::string &part : text::split(text, ',')) {
        const std::string step = text::trim(part);
        const std::vector<std::string> w = words(step);
        if (w.empty())
            continue;
        int action = -1;
        for (int i = 0; i < kPatternActions; ++i)
            if (w[0] == kPatternActionNames[i])
                action = i;
        if (action < 0) {
            say(step, "isn't one: a step is walk, charge, hop, shoot, summon or rest, and its number");
            continue;
        }
        PatternStep s;
        s.action = PatternAction(action);
        if (s.action == PatternAction::kSummon) {
            if (w.size() != 2 || !enemyTypeName(w[1])) {
                say(step, "needs the name of the type it summons");
                continue;
            }
            s.summon = w[1];
        } else if (s.action == PatternAction::kShoot) {
            if (w.size() != 2 || !parseNumber(w[1], s.amount, 1, kMaxSpread)) {
                say(step, text::format("needs how many darts it fires, 1 to %d", kMaxSpread));
                continue;
            }
        } else if (w.size() != 2 || !parseNumber(w[1], s.amount, 1, kMaxStepTicks)) {
            say(step, text::format("needs how many ticks it lasts, 1 to %d", kMaxStepTicks));
            continue;
        }
        steps.push_back(std::move(s));
    }
    return steps;
}

std::vector<Attachment> parseAttached(std::string_view text, std::vector<std::string> *problems) {
    std::vector<Attachment> out;
    for (const std::string &part : text::split(text, ',')) {
        const std::string entry = text::trim(part);
        const std::vector<std::string> w = words(entry);
        if (w.empty())
            continue;
        Attachment a;
        if (w.size() != 3 || !enemyTypeName(w[0]) || !parseNumber(w[1], a.x, -64, 128) ||
            !parseNumber(w[2], a.y, -64, 128)) {
            if (problems)
                problems->push_back("\"" + entry + "\" isn't a type's name and where it is, x and y -64 to 128");
            continue;
        }
        if (int(out.size()) == kMaxAttached) {
            if (problems)
                problems->push_back(
                    text::format("carries more than %d, so \"%s\" isn't carried", kMaxAttached, entry.c_str()));
            continue;
        }
        a.type = w[0];
        out.push_back(std::move(a));
    }
    return out;
}

bool enemyPartUsed(const EnemyType &t, const char *key) {
    const std::string_view k = key;
    const EnemyMove m = t.move;
    const bool walks = m == EnemyMove::kWalk || m == EnemyMove::kCharge;
    // A walker hops only off the ground, which it never reaches without gravity.
    const bool hops = m == EnemyMove::kHop || (m == EnemyMove::kWalk && t.gravity && t.hop > 0);
    const auto does = [&](PatternAction action) { return !t.pattern.empty() && patternDoes(t, action); };
    if (k == "speed")
        return (m != EnemyMove::kDrop && m != EnemyMove::kFixed) || does(PatternAction::kHop);
    if (k == "edges")
        return (walks && t.gravity) || (does(PatternAction::kCharge) && falls(t));
    if (k == "gravity")
        return walks || m == EnemyMove::kFixed;
    if (k == "hop")
        return m == EnemyMove::kHop || (m == EnemyMove::kWalk && t.gravity) || does(PatternAction::kHop);
    if (k == "hop_random")
        return hops || does(PatternAction::kHop);
    if (k == "hop_every" || k == "hop_every_random" || k == "hop_near")
        return hops;
    if (k == "wave" || k == "wave_ticks" || k == "follow")
        return m == EnemyMove::kFly;
    if (k == "charge_speed")
        return m == EnemyMove::kCharge || does(PatternAction::kCharge);
    if (k == "sight" || k == "charge_ticks")
        return m == EnemyMove::kCharge;
    if (k == "drop_across" || k == "drop_down" || k == "drop_wait" || k == "climb")
        return m == EnemyMove::kDrop;
    if (k == "stomp" || k == "points" || k == "boss" || k == "phase2" || k == "phase3" || k == "weak_w")
        return t.shots > 0;
    if (k == "phase2_as")
        return t.shots > 0 && t.phase2 > 0;
    if (k == "phase3_as")
        return t.shots > 0 && t.phase3 > 0;
    if (k == "weak_x" || k == "weak_y" || k == "weak_h")
        return t.shots > 0 && t.weakW > 0;
    if (k == "guarded")
        return t.shots > 0 && !t.attached.empty();
    if (k == "summons")
        return does(PatternAction::kSummon);
    if (k == "aim" || k == "dart_speed" || k == "dart_damage")
        return t.shoot > 0 || does(PatternAction::kShoot);
    if (k == "damage")
        return t.harms;
    if (k == "shoot_range")
        return t.shoot > 0;
    return true;
}

std::vector<std::string> enemyTypeProblems(const EnemyType &t) {
    std::vector<std::string> problems;
    const std::string the = "The enemy type " + t.name;
    const EnemyType defaults = enemyDefaults(t.move);
    for (const EnemyPart &part : enemyParts()) {
        if (enemyPartUsed(t, part.key) || enemyPartValue(t, part.key) == enemyPartValue(defaults, part.key))
            continue;
        const std::string k = part.key;
        std::string why;
        if (t.shots == 0 && (k == "stomp" || k == "points" || k == "boss" || k.starts_with("phase") ||
                             k.starts_with("weak") || k == "guarded"))
            why = "for one never stunned (shots=0)";
        else if (k == "phase2_as" || k == "phase3_as")
            why = "without its phase's shots left (" + k.substr(0, 6) + "=0)";
        else if (k.starts_with("weak"))
            why = "without a weak spot's width (weak_w=0)";
        else if (k == "guarded")
            why = "for one that carries nothing (attached is empty)";
        else if (k == "summons")
            why = "for one whose pattern summons nothing";
        else if (k == "shoot_range" || k == "aim" || k == "dart_speed" || k == "dart_damage")
            why = "for one that doesn't shoot (shoot=0)";
        else if (k == "damage")
            why = "for one whose touch is safe (touch=safe)";
        else if (t.move == EnemyMove::kWalk && (k == "hop" || k == "edges") && !t.gravity)
            why = "without gravity: it's never on the ground";
        else if (t.move == EnemyMove::kWalk && k.starts_with("hop"))
            why = "for a walker that doesn't hop (hop=0)";
        else if (k == "edges")
            why = "without gravity: it's never on the ground";
        else
            why = std::string("for one that ") + kMoveVerbs[int(t.move)];
        problems.push_back(the + " sets " + k + ", which does nothing " + why);
    }
    if (t.shots == 0 && !t.harms && t.shoot == 0)
        problems.push_back(the + " neither harms the player nor can be stunned, so it does nothing");
    std::vector<std::string> said;
    const std::vector<PatternStep> steps = parsePattern(t.pattern, &said);
    for (const std::string &problem : said)
        problems.push_back(the + "'s pattern: " + problem + ", so it's left out");
    if (!t.pattern.empty() && steps.empty() && said.empty())
        problems.push_back(the + "'s pattern has no steps");
    const auto is = [&](PatternAction action) {
        return std::any_of(steps.begin(), steps.end(), [&](const PatternStep &s) { return s.action == action; });
    };
    if (is(PatternAction::kHop) && !falls(t))
        problems.push_back(the + "'s pattern hops, but it never comes down to the ground to hop from");
    else if (t.hop == 0 && is(PatternAction::kHop))
        problems.push_back(the + "'s pattern hops, but its hop is 0, so it doesn't leave the ground");
    // Each of these steps lasts a tick, so a pattern of nothing else goes round every tick.
    if (!steps.empty() && std::all_of(steps.begin(), steps.end(), [](const PatternStep &s) {
            return s.action == PatternAction::kShoot || s.action == PatternAction::kSummon;
        })) {
        const bool shoots = is(PatternAction::kShoot);
        const bool summons = is(PatternAction::kSummon);
        const std::string does = shoots && summons ? "shoots and summons" : shoots ? "shoots" : "summons";
        problems.push_back(the + "'s pattern only " + does + ", each step a tick long, so it " + does +
                           " every tick: a rest step (rest 30) would space them");
    }
    said.clear();
    parseAttached(t.attached, &said);
    for (const std::string &problem : said)
        problems.push_back(the + "'s attached: " + problem);
    if (t.shots > 0 && t.weakW > 0) {
        if (t.weakH == 0)
            problems.push_back(the + "'s weak spot has no height (weak_h=0), so no shot hurts it");
        else if (t.weakX + t.weakW > t.width || t.weakY + t.weakH > t.height)
            problems.push_back(the + text::format("'s weak spot goes past its body, %d x %d pixels, so shots "
                                                  "there miss it",
                                                  t.width, t.height));
    }
    if (t.shots > 0)
        for (const auto &[n, at, as] : {std::tuple{2, t.phase2, &t.phase2As}, std::tuple{3, t.phase3, &t.phase3As}}) {
            if (at == 0)
                continue;
            if (as->empty())
                problems.push_back(the + text::format(" has phase%d at %d shots left, but phase%d_as names no type, so "
                                                      "it stays as it is",
                                                      n, at, n));
            else if (at >= t.shots)
                problems.push_back(the + text::format(" has phase%d at %d shots left, but it takes %d, so it starts in "
                                                      "phase %d",
                                                      n, at, t.shots, n));
        }
    if (t.shots > 0 && t.phase2 > 0 && t.phase3 >= t.phase2)
        problems.push_back(the + " has phase3 at as many shots left as phase2 or more, so phase 2 never comes");
    std::vector<std::string> keys = {"label", "sprite"};
    for (const EnemyPart &part : enemyParts())
        keys.push_back(part.key);
    for (const std::string &line : t.unused) {
        std::string key;
        std::string value;
        keyValue(line, key, value);
        const std::string near = nearestName(key, keys);
        problems.push_back(the + " has no part called " + key + (near.empty() ? std::string() : " (" + near + "?)"));
    }
    return problems;
}

const EnemyType &enemyPhase(const Project &project, const EnemyType &type, int health) {
    for (const auto &[at, as] : {std::pair{type.phase3, &type.phase3As}, std::pair{type.phase2, &type.phase2As}})
        if (at > 0 && health <= at)
            if (const int i = enemyTypeIndex(project, *as); i >= 0)
                return project.enemies[size_t(i)];
    return type;
}

std::vector<std::string> enemyTypesProblems(const Project &project) {
    std::vector<std::string> problems;
    std::vector<std::string> names;
    for (const EnemyType &t : project.enemies)
        names.push_back(t.name);
    const auto find = [&](const std::string &name) -> const EnemyType * {
        const int i = enemyTypeIndex(project, name);
        return i < 0 ? nullptr : &project.enemies[size_t(i)];
    };
    const auto unknown = [&](const std::string &name) {
        const std::string near = nearestName(name, names);
        return name + ", which game.ini doesn't make" + (near.empty() ? std::string() : " (" + near + "?)");
    };
    for (const EnemyType &t : project.enemies) {
        const std::string the = "The enemy type " + t.name;
        if (t.shots > 0)
            for (const auto &[n, at, as] :
                 {std::tuple{2, t.phase2, &t.phase2As}, std::tuple{3, t.phase3, &t.phase3As}}) {
                if (at == 0 || as->empty())
                    continue;
                const EnemyType *phase = find(*as);
                const std::string in = text::format(" in phase %d is ", n);
                if (!phase)
                    problems.push_back(the + in + unknown(*as) + ", so it stays as it is");
                else if (phase->move == EnemyMove::kDrop && t.move != EnemyMove::kDrop)
                    problems.push_back(the + in + *as +
                                       ", which drops from its ceiling, but it never hangs from one, so it stands");
                else if (phase->phase2 > 0 || phase->phase3 > 0 || !phase->attached.empty())
                    problems.push_back(the + in + *as +
                                       ", whose own phases and attached are left out: it keeps its own");
            }
        for (const PatternStep &step : parsePattern(t.pattern)) {
            if (step.action != PatternAction::kSummon)
                continue;
            const EnemyType *made = find(step.summon);
            if (!made)
                problems.push_back(the + " summons " + unknown(step.summon) + ", so the step does nothing");
            else if (!made->attached.empty())
                problems.push_back(the + " summons " + step.summon + ", which comes without what it carries");
            else if (made->move == EnemyMove::kDrop)
                problems.push_back(the + " summons " + step.summon +
                                   ", which drops from a ceiling, but summoned it stands where it comes out");
        }
        for (const Attachment &a : parseAttached(t.attached)) {
            const EnemyType *carried = find(a.type);
            if (!carried)
                problems.push_back(the + " carries " + unknown(a.type) + ", so it isn't there");
            else if (!carried->attached.empty() || !carried->pattern.empty() || carried->phase2 > 0 ||
                     carried->phase3 > 0)
                problems.push_back(the + " carries " + a.type +
                                   ", whose own pattern, phases and attached are left out: carried, it only rides, "
                                   "shoots and is shot");
        }
    }
    return problems;
}

namespace {

// An [enemy <name>]: its move first, for the defaults the rest change.
Error parseEnemy(const TextSection &section, const std::string &name, Project &p) {
    if (!enemyTypeName(name))
        return Error::fail(
            text::format("line %d: an enemy type's name is up to 32 letters, digits, - and _: [enemy %s]", section.line,
                         name.c_str()));
    if (enemyTypeIndex(p, name) >= 0)
        return Error::fail(text::format("line %d: a second [enemy %s]", section.line, name.c_str()));
    EnemyMove move = EnemyMove::kWalk;
    for (size_t i = 0; i < section.lines.size(); ++i) {
        std::string key;
        std::string value;
        if (keyValue(section.lines[i], key, value) && key == "move") {
            EnemyType moved;
            if (!setEnemyPart(moved, "move", value))
                return Error::fail(
                    text::format("line %d: \"%s\" isn't a value move can have", section.lineNumbers[i], value.c_str()));
            move = moved.move;
        }
    }
    EnemyType t = enemyDefaults(move, name);
    for (size_t i = 0; i < section.lines.size(); ++i) {
        const int line = section.lineNumbers[i];
        std::string key;
        std::string value;
        if (!keyValue(section.lines[i], key, value))
            return Error::fail(text::format("line %d: a setting is key=value", line));
        bool good = true;
        if (key == "label")
            t.label = value;
        else if (key == "sprite")
            good = (t.sprite = value).empty() || plainFileName(value);
        else if (findEnemyPart(key))
            good = setEnemyPart(t, key.c_str(), value);
        else
            t.unused.push_back(section.lines[i]);
        if (!good)
            return Error::fail(
                text::format("line %d: \"%s\" isn't a value %s can have", line, value.c_str(), key.c_str()));
    }
    p.enemies.push_back(std::move(t));
    return Error::success();
}

// An [episode <id>]: its keys over [game]'s, as the table in game-ini.md has them.
Error parseEpisode(const TextSection &section, const std::string &id, Project &p) {
    if (!enemyTypeName(id))
        return Error::fail(text::format("line %d: an episode's id is up to 32 letters, digits, - and _: [episode %s]",
                                        section.line, id.c_str()));
    // Its saves, scores and times are kept in files named by it, which a system may not tell apart by case.
    for (const Episode &other : p.episodes)
        if (text::toLower(other.id) == text::toLower(id))
            return Error::fail(text::format("line %d: a second [episode %s]", section.line, id.c_str()));
    if (int(p.episodes.size()) >= kMaxEpisodes)
        return Error::fail(text::format("line %d: a game has %d episodes at most", section.line, kMaxEpisodes));
    Episode e;
    e.id = id;
    for (size_t i = 0; i < section.lines.size(); ++i) {
        const int line = section.lineNumbers[i];
        std::string key;
        std::string value;
        if (!keyValue(section.lines[i], key, value))
            return Error::fail(text::format("line %d: a setting is key=value", line));
        const auto file = [&](std::string &field) {
            field = value;
            return value.empty() || plainFileName(value);
        };
        bool good = true;
        if (key == "title")
            e.title = value;
        else if (key == "blurb")
            e.blurb = value;
        else if (key == "picture")
            good = file(e.picture);
        else if (key == "levels")
            good = (e.levels = value).empty() || enemyTypeName(value);
        else if (key == "needs")
            good = (e.needs = value).empty() || enemyTypeName(value);
        else if (key == "start")
            good = file(e.start);
        else if (key == "story")
            good = file(e.story);
        else if (key == "ending")
            good = file(e.ending);
        else if (key == "map_music")
            good = file(e.mapMusic);
        else if (key == "goal_name")
            e.goalName = value;
        else if (key == "lives")
            good = parseNumber(value, e.lives, 0, 99);
        else if (key == "ammo")
            good = parseNumber(value, e.ammo, 0, 99);
        else if (key == "goal_count")
            good = parseNumber(value, e.goalCount, 0, 1000);
        else if (key == "abilities")
            good = parseAbilities(value, e.abilities);
        else
            e.unused.push_back(section.lines[i]);
        if (!good)
            return Error::fail(
                text::format("line %d: \"%s\" isn't a value %s can have", line, value.c_str(), key.c_str()));
    }
    p.episodes.push_back(std::move(e));
    return Error::success();
}

std::string writeEpisode(const Episode &e) {
    std::string out = "\n[episode " + e.id + "]\n";
    for (const auto &[key, value] : {std::pair{"title", &e.title},
                                     {"blurb", &e.blurb},
                                     {"picture", &e.picture},
                                     {"levels", &e.levels},
                                     {"needs", &e.needs},
                                     {"start", &e.start},
                                     {"story", &e.story},
                                     {"ending", &e.ending},
                                     {"map_music", &e.mapMusic},
                                     {"goal_name", &e.goalName}})
        if (!value->empty())
            out += std::string(key) + "=" + *value + "\n";
    for (const auto &[key, value] : {std::pair{"lives", e.lives}, {"ammo", e.ammo}, {"goal_count", e.goalCount}})
        if (value >= 0)
            out += text::format("%s=%d\n", key, value);
    // abilities=, empty, is an episode that starts with none.
    if (e.abilities >= 0)
        out += "abilities=" + abilityNames(e.abilities) + "\n";
    for (const std::string &line : e.unused)
        out += line + "\n";
    return out;
}

// A [weapon <name>].
Error parseWeapon(const TextSection &section, const std::string &name, Project &p) {
    if (!enemyTypeName(name))
        return Error::fail(text::format("line %d: a weapon's name is up to 32 letters, digits, - and _: [weapon %s]",
                                        section.line, name.c_str()));
    if (weaponIndex(p, name) >= 0)
        return Error::fail(text::format("line %d: a second [weapon %s]", section.line, name.c_str()));
    if (int(p.weapons.size()) >= kMaxWeapons)
        return Error::fail(text::format("line %d: a game has %d weapons at most", section.line, kMaxWeapons));
    Weapon w;
    w.name = name;
    for (size_t i = 0; i < section.lines.size(); ++i) {
        const int line = section.lineNumbers[i];
        std::string key;
        std::string value;
        if (!keyValue(section.lines[i], key, value))
            return Error::fail(text::format("line %d: a setting is key=value", line));
        bool good = true;
        if (key == "label")
            w.label = value;
        else if (findWeaponPart(key))
            good = setWeaponPart(w, key.c_str(), value);
        else
            w.unused.push_back(section.lines[i]);
        if (!good)
            return Error::fail(
                text::format("line %d: \"%s\" isn't a value %s can have", line, value.c_str(), key.c_str()));
    }
    p.weapons.push_back(std::move(w));
    return Error::success();
}

std::string writeWeapon(const Weapon &w) {
    std::string out = "\n[weapon " + w.name + "]\n";
    if (!w.label.empty())
        out += "label=" + w.label + "\n";
    const Weapon defaults;
    for (const EnemyPart &part : weaponParts())
        if (const std::string value = weaponPartValue(w, part.key); value != weaponPartValue(defaults, part.key))
            out += std::string(part.key) + "=" + value + "\n";
    for (const std::string &line : w.unused)
        out += line + "\n";
    return out;
}

// An [item <name>].
Error parseItem(const TextSection &section, const std::string &name, Project &p) {
    if (!enemyTypeName(name))
        return Error::fail(text::format("line %d: an item's name is up to 32 letters, digits, - and _: [item %s]",
                                        section.line, name.c_str()));
    if (itemIndex(p, name) >= 0)
        return Error::fail(text::format("line %d: a second [item %s]", section.line, name.c_str()));
    if (int(p.items.size()) >= kMaxItems)
        return Error::fail(text::format("line %d: a game has %d items at most", section.line, kMaxItems));
    ItemType item;
    item.name = name;
    for (size_t i = 0; i < section.lines.size(); ++i) {
        const int line = section.lineNumbers[i];
        std::string key;
        std::string value;
        if (!keyValue(section.lines[i], key, value))
            return Error::fail(text::format("line %d: a setting is key=value", line));
        bool good = true;
        if (key == "label")
            item.label = value;
        else if (findItemPart(key))
            good = setItemPart(item, key.c_str(), value);
        else
            item.unused.push_back(section.lines[i]);
        if (!good)
            return Error::fail(
                text::format("line %d: \"%s\" isn't a value %s can have", line, value.c_str(), key.c_str()));
    }
    p.items.push_back(std::move(item));
    return Error::success();
}

// Its use always, so that the section says what it is; the rest where they aren't as an item just made has them.
std::string writeItem(const ItemType &item) {
    std::string out = "\n[item " + item.name + "]\n";
    if (!item.label.empty())
        out += "label=" + item.label + "\n";
    const ItemType defaults;
    for (const EnemyPart &part : itemParts())
        if (const std::string value = itemPartValue(item, part.key);
            part.key == std::string_view("use") || value != itemPartValue(defaults, part.key))
            out += std::string(part.key) + "=" + value + "\n";
    for (const std::string &line : item.unused)
        out += line + "\n";
    return out;
}

std::string writeEnemy(const EnemyType &t) {
    std::string out = "\n[enemy " + t.name + "]\n";
    if (!t.label.empty())
        out += "label=" + t.label + "\n";
    out += std::string("move=") + kEnemyMoveNames[int(t.move)] + "\n";
    const EnemyType defaults = enemyDefaults(t.move);
    for (const EnemyPart &part : enemyParts()) {
        const std::string value = enemyPartValue(t, part.key);
        if (std::string_view(part.key) != "move" && value != enemyPartValue(defaults, part.key))
            out += std::string(part.key) + "=" + value + "\n";
    }
    if (!t.sprite.empty())
        out += "sprite=" + t.sprite + "\n";
    for (const std::string &line : t.unused)
        out += line + "\n";
    return out;
}

} // namespace

int enemyTypeIndex(const Project &project, std::string_view name) {
    for (size_t i = 0; i < project.enemies.size(); ++i)
        if (project.enemies[i].name == name)
            return int(i);
    return -1;
}

int weaponIndex(const Project &project, std::string_view name) {
    for (size_t i = 0; i < project.weapons.size(); ++i)
        if (project.weapons[i].name == name)
            return int(i);
    return -1;
}

int itemIndex(const Project &project, std::string_view name) {
    for (size_t i = 0; i < project.items.size(); ++i)
        if (project.items[i].name == name)
            return int(i);
    return -1;
}

int healthAt(const Project &project, int skill, int healthUps) {
    if (project.health <= 0)
        return 0;
    const int base = std::clamp(project.health + skillTuning(project, skill).extraHealth, 1, 99);
    return std::min(std::max(base, project.maxHealth), base + std::max(0, healthUps));
}

int episodeIndex(const Project &project, std::string_view id) {
    for (size_t i = 0; i < project.episodes.size(); ++i)
        if (project.episodes[i].id == id)
            return int(i);
    return -1;
}

int episodeOf(const Project &project, std::string_view id) {
    if (project.episodes.empty())
        return id.empty() ? -1 : kNoEpisode;
    if (id.empty())
        return 0;
    const int at = episodeIndex(project, id);
    return at >= 0 ? at : kNoEpisode;
}

Project episodeProject(const Project &project, int episode) {
    Project p = project;
    if (episode < 0 || episode >= int(project.episodes.size()))
        return p;
    const Episode &e = project.episodes[size_t(episode)];
    for (const auto &[field, value] :
         {std::pair{&p.start, &e.start}, {&p.mapMusic, &e.mapMusic}, {&p.goalName, &e.goalName}})
        if (!value->empty())
            *field = *value;
    for (const auto &[field, value] :
         {std::pair{&p.lives, e.lives}, {&p.ammo, e.ammo}, {&p.goalCount, e.goalCount}, {&p.abilities, e.abilities}})
        if (value >= 0)
            *field = value;
    return p;
}

std::string levelsFolder(const Project &project, int episode) {
    if (episode < 0 || episode >= int(project.episodes.size()) || project.episodes[size_t(episode)].levels.empty())
        return kLevelsFolder;
    return std::string(kLevelsFolder) + "/" + project.episodes[size_t(episode)].levels;
}

std::vector<std::string> episodeProblems(const Project &project) {
    std::vector<std::string> problems;
    for (const Episode &e : project.episodes) {
        const std::string the = "The episode " + e.id;
        if (e.needs.empty())
            continue;
        // Alone, it's played without the menu that would lock it.
        if (project.episodes.size() == 1) {
            problems.push_back(the + " needs " + e.needs +
                               ", which does nothing in a game of one episode: New Game starts it at once");
            continue;
        }
        if (e.needs == e.id) {
            problems.push_back(the + " needs itself finished first, so it can never be played");
            continue;
        }
        if (episodeIndex(project, e.needs) < 0) {
            problems.push_back(the + " needs " + e.needs +
                               ", which isn't one of the game's episodes, so it can "
                               "never be played");
            continue;
        }
        // Followed back: one that comes round to it again is never played, nor this.
        std::set<std::string> seen = {e.id};
        for (std::string need = e.needs; !need.empty();) {
            if (!seen.insert(need).second) {
                problems.push_back(the + " needs episodes that need each other, so it can never be played");
                break;
            }
            const int at = episodeIndex(project, need);
            need = at < 0 ? std::string() : project.episodes[size_t(at)].needs;
        }
    }
    return problems;
}

bool isProjectText(std::string_view text) {
    std::vector<TextSection> sections;
    if (splitSections(text, sections, 1u << 20))
        return false;
    for (const TextSection &section : sections) {
        if (section.name != "game")
            continue;
        for (const std::string &line : section.lines) {
            std::string key;
            std::string value;
            if (keyValue(line, key, value) && key == "engine")
                return value == "platformer";
        }
    }
    return false;
}

Error parseProject(std::string_view text, Project &out) {
    out = Project();
    if (!isProjectText(text))
        return Error::fail("it isn't a platformer game's game.ini (its [game] has no engine=platformer)");
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections, 1u << 20))
        return err;
    Project p;
    for (const TextSection &section : sections) {
        // Another's lines are kept as they are, whatever they hold, as a level's are.
        const int skill = skillSection(section.name);
        if (std::string name; enemySection(section.name, name)) {
            if (Error err = parseEnemy(section, name, p))
                return err;
            continue;
        }
        if (std::string name; weaponSection(section.name, name)) {
            if (Error err = parseWeapon(section, name, p))
                return err;
            continue;
        }
        if (std::string name; itemSection(section.name, name)) {
            if (Error err = parseItem(section, name, p))
                return err;
            continue;
        }
        if (std::string id; episodeSection(section.name, id)) {
            if (Error err = parseEpisode(section, id, p))
                return err;
            continue;
        }
        if (section.name != "game" && section.name != "player" && section.name != "view" && skill < 0) {
            p.unused.addSection(section);
            continue;
        }
        for (size_t i = 0; i < section.lines.size(); ++i) {
            const int line = section.lineNumbers[i];
            std::string key;
            std::string value;
            if (!keyValue(section.lines[i], key, value))
                return Error::fail(text::format("line %d: a setting is key=value", line));
            bool good = true;
            if (section.name == "game") {
                const auto file = [&](std::string &field) {
                    field = value;
                    return value.empty() || plainFileName(value);
                };
                if (key == "title")
                    p.title = value;
                else if (key == "author")
                    p.author = value;
                else if (key == "start")
                    good = file(p.start) && !value.empty();
                else if (key == "lives")
                    good = parseNumber(value, p.lives, 0, 99);
                else if (key == "extra_life")
                    good = parseNumber(value, p.extraLife, 0, 100000000);
                else if (key == "drops_for_life")
                    good = parseNumber(value, p.dropsForLife, 0, 10000);
                else if (key == "ammo")
                    good = parseNumber(value, p.ammo, 0, 99);
                else if (key == "goal_count")
                    good = parseNumber(value, p.goalCount, 0, 1000);
                else if (key == "goal_name")
                    p.goalName = value;
                else if (key == "title_music")
                    good = file(p.titleMusic);
                else if (key == "map_music")
                    good = file(p.mapMusic);
                else if (key == "editor")
                    p.editor = value != "0";
                else if (key == "cheats")
                    p.cheats = value != "0";
                else if (key == "time_bonus")
                    good = parseNumber(value, p.timeBonus, 0, 10000);
                else if (key == "secret_bonus")
                    good = parseNumber(value, p.secretBonus, 0, 1000000);
                else if (key == "items_bonus")
                    good = parseNumber(value, p.itemsBonus, 0, 1000000);
                else if (key == "demo_wait")
                    good = parseNumber(value, p.demoWait, 0, 3600);
                else if (key == "sound_effects")
                    good = parseSoundEffects(value, p.speaker, p.soundChoice);
                else if (key == "enemy_springs")
                    p.enemySprings = value != "0";
                else if (key == "enemy_water")
                    p.enemyWater = value != "0";
                else if (key == "abilities")
                    good = parseAbilities(value, p.abilities);
                else if (key == "health")
                    good = parseNumber(value, p.health, 0, 99);
                else if (key == "max_health")
                    good = parseNumber(value, p.maxHealth, 1, 99);
                else if (key == "hazard_damage")
                    good = parseNumber(value, p.hazardDamage, 1, 99);
                else if (key == "boosts")
                    good = parseBoosts(value, p.boosts);
                else if (key == "objects")
                    good = parseExtraObjects(value, p.objects);
                else if (key != "engine")
                    p.unused.addKey(section.name, section.lines[i]);
            } else if (section.name == "player") {
                const auto t = std::find_if(std::begin(kTuningKeys), std::end(kTuningKeys),
                                            [&](const TuningKey &k) { return key == k.key; });
                if (t == std::end(kTuningKeys))
                    p.unused.addKey(section.name, section.lines[i]);
                else
                    good = parseNumber(value, p.tuning.*t->field, t->min, t->max);
            } else if (section.name == "view") {
                const auto v = std::find_if(std::begin(kViewKeys), std::end(kViewKeys),
                                            [&](const ViewKey &k) { return key == k.key; });
                if (v == std::end(kViewKeys))
                    p.unused.addKey(section.name, section.lines[i]);
                else
                    good = parseNumber(value, p.view.*v->field, v->min, v->max);
            } else {
                const auto k = std::find_if(std::begin(kSkillKeys), std::end(kSkillKeys),
                                            [&](const SkillKey &k) { return key == k.key; });
                if (k == std::end(kSkillKeys))
                    p.unused.addKey(section.name, section.lines[i]);
                else
                    good = parseNumber(value, p.skills[size_t(skill)].*k->field, k->min, k->max);
            }
            if (!good)
                return Error::fail(
                    text::format("line %d: \"%s\" isn't a value %s can have", line, value.c_str(), key.c_str()));
        }
    }
    out = std::move(p);
    return Error::success();
}

bool parseSoundEffects(std::string_view value, bool &speaker, bool &choice) {
    for (const bool s : {false, true})
        for (const bool c : {true, false})
            if (value == soundEffectsName(s, c)) {
                speaker = s;
                choice = c;
                return true;
            }
    return false;
}

std::string soundEffectsName(bool speaker, bool choice) {
    return std::string(speaker ? "speaker" : "card") + (choice ? "" : "-only");
}

std::string writeProject(const Project &p) {
    std::string out = "# A game made with Reluva's platformer engine (docs/engines/platformer/formats/game-ini.md).\n"
                      "[game]\nengine=platformer\n";
    out += "title=" + p.title + "\n";
    if (!p.author.empty())
        out += "author=" + p.author + "\n";
    out += "start=" + p.start + "\n";
    out += text::format("lives=%d\nextra_life=%d\ndrops_for_life=%d\nammo=%d\n", p.lives, p.extraLife, p.dropsForLife,
                        p.ammo);
    out += text::format("goal_count=%d\ngoal_name=%s\n", p.goalCount, p.goalName.c_str());
    if (!p.titleMusic.empty())
        out += "title_music=" + p.titleMusic + "\n";
    if (!p.mapMusic.empty())
        out += "map_music=" + p.mapMusic + "\n";
    out += std::string("editor=") + (p.editor ? "1" : "0") + "\n";
    if (!p.cheats)
        out += "cheats=0\n";
    out += text::format("time_bonus=%d\nsecret_bonus=%d\nitems_bonus=%d\n", p.timeBonus, p.secretBonus, p.itemsBonus);
    if (p.demoWait != Project().demoWait)
        out += text::format("demo_wait=%d\n", p.demoWait);
    // Written only for a game that isn't the sound card's with the speaker's to choose, so one that is has no word of it.
    if (p.speaker || !p.soundChoice)
        out += "sound_effects=" + soundEffectsName(p.speaker, p.soundChoice) + "\n";
    if (!p.enemySprings)
        out += "enemy_springs=0\n";
    if (!p.enemyWater)
        out += "enemy_water=0\n";
    // Written only for a game that makes some found, so that one that doesn't has no word of them.
    if (p.abilities != kAllAbilities)
        out += "abilities=" + abilityNames(p.abilities) + "\n";
    // Health, and what goes with it, only for a game that has it; boosts only for one with some.
    const Project defaults;
    if (p.health > 0)
        out += text::format("health=%d\n", p.health);
    if (p.maxHealth != defaults.maxHealth)
        out += text::format("max_health=%d\n", p.maxHealth);
    if (p.hazardDamage != defaults.hazardDamage)
        out += text::format("hazard_damage=%d\n", p.hazardDamage);
    if (p.boosts != 0)
        out += "boosts=" + boostNames(p.boosts) + "\n";
    if (p.objects != 0)
        out += "objects=" + extraObjectNames(p.objects) + "\n";
    out += p.unused.keysOf("game");
    std::string player;
    for (const TuningKey &t : kTuningKeys)
        if (p.tuning.*t.field != defaults.tuning.*t.field)
            player += text::format("%s=%d\n", t.key, p.tuning.*t.field);
    player += p.unused.keysOf("player");
    if (!player.empty())
        out += "\n[player]\n" + player;
    const ViewTuning viewDefaults;
    std::string view;
    for (const ViewKey &v : kViewKeys)
        if (p.view.*v.field != viewDefaults.*v.field)
            view += text::format("%s=%d\n", v.key, p.view.*v.field);
    view += p.unused.keysOf("view");
    if (!view.empty())
        out += "\n[view]\n" + view;
    for (size_t i = 0; i < p.skills.size(); ++i) {
        std::string skill;
        for (const SkillKey &k : kSkillKeys)
            if (p.skills[i].*k.field != kSkillDefaults[i].*k.field)
                skill += text::format("%s=%d\n", k.key, p.skills[i].*k.field);
        skill += p.unused.keysOf(kSkillSections[i]);
        if (!skill.empty())
            out += std::string("\n[") + kSkillSections[i] + "]\n" + skill;
    }
    for (const EnemyType &t : p.enemies)
        out += writeEnemy(t);
    for (const Weapon &w : p.weapons)
        out += writeWeapon(w);
    for (const ItemType &item : p.items)
        out += writeItem(item);
    for (const Episode &e : p.episodes)
        out += writeEpisode(e);
    return out + p.unused.writeSections();
}

Error loadProject(const std::filesystem::path &dir, Project &out) {
    const auto file = fs::findFile(dir, kProjectFile);
    std::string text;
    if (!file || !readText(*file, text, 1u << 20))
        return Error::fail(std::string("The game's ") + kProjectFile + " can't be read");
    if (Error err = parseProject(text, out))
        return Error::fail(std::string(kProjectFile) + ": " + err.message);
    return Error::success();
}

std::vector<std::string> badlyNamedFiles(const std::filesystem::path &gameDir, const Project *project) {
    const auto level = [](const std::filesystem::path &f) { return text::toLower(f.extension().string()) == ".lvl"; };
    struct Kind {
        std::string folder;
        bool (*read)(const std::filesystem::path &);
    };
    std::vector<Kind> kinds = {{kLevelsFolder, level}};
    // Each episode's folder once, whatever case its episodes name it in.
    std::set<std::string> folders = {text::toLower(kLevelsFolder)};
    for (int i = 0; project && i < int(project->episodes.size()); ++i)
        if (folders.insert(text::toLower(levelsFolder(*project, i))).second)
            kinds.push_back({levelsFolder(*project, i), level});
    kinds.push_back({kMusicFolder, [](const std::filesystem::path &f) { return hasExtensionOf(f, kMusicExtensions); }});
    kinds.push_back(
        {"", [](const std::filesystem::path &f) { return text::toLower(f.extension().string()) == ".png"; }});
    std::vector<std::string> bad;
    for (const auto &kind : kinds) {
        const auto dir = !kind.folder.empty() ? fs::findDirectory(gameDir, kind.folder) : std::optional(gameDir);
        if (!dir)
            continue;
        std::vector<std::string> files;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator(*dir, ec)) {
            const std::string name = entry.path().filename().string();
            if (entry.is_regular_file(ec) && kind.read(entry.path()) && !plainFileName(name))
                files.push_back((!kind.folder.empty() ? kind.folder + "/" : std::string()) + name);
        }
        std::stable_sort(files.begin(), files.end());
        bad.insert(bad.end(), files.begin(), files.end());
    }
    return bad;
}

std::string badFileName(const std::string &file) {
    // Short enough for the editor's status line beside a level's name.
    return file + " can't be used: up to 64 letters, digits, -, _ and dots, no dot first or two together";
}

} // namespace reluva::platformer
