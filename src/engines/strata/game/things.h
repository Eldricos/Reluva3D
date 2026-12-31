// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

/** What a kind of thing is, for play and for the editor's lists. */
enum class ThingKind {
    kPlayerStart,
    kTeleportDest,
    kMonster,
    kPickup,
    kDecoration,
    kTerminal,
    kProjectile,
    kEffect,
    kCharacter, // a person who isn't a monster: Use, and it says its message
    kStation,   // Use, and it refills the player's health or ammunition from its charge
};

/** Whether a thing of this kind shows the map's message its tag names, when used: a terminal, or a character. */
inline bool showsMessage(ThingKind kind) {
    return kind == ThingKind::kTerminal || kind == ThingKind::kCharacter;
}

/** What a state does as it begins. */
enum class Act : uint8_t {
    kNone,
    kLook,    // wait for the player: seen, or heard
    kChase,   // go after the target, attacking when it can
    kFace,    // turn to the target
    kMelee,   // hit the target if near
    kShoot,   // the def's hitscan attack
    kMissile, // fire the def's projectile at the target
    kScream,  // the death sound
    kFall,    // no longer solid: a corpse
    kExplode, // splash damage round it
    kPain,    // the pain sound
    kGuard,   // never moving: turn to whatever's seen all around, and attack it when facing it
    kDrip,    // drop the def's projectile on a player under it, then its missile run while it refills
};

/** A step of a thing's animation: its picture, how long it shows, what it does, and what comes after. */
struct State {
    std::string frame;
    int tics; // game ticks (1/60 s); -1 for ever
    Act act;
    int next;    // the state after; -1: the thing goes
    bool bright; // drawn at full brightness
};

/**
 * Every sound the game makes: Strata's own, then from kCount on a
 * project's new ones, numbered as the SoundBank names them.
 */
enum class Sound : uint16_t {
    kNone,
    kPistol,
    kShotgun,
    kRifle,
    kPlasma,
    kRocket,
    kExplode,
    kPunch,
    kPlayerPain,
    kPlayerDeath,
    kOof,
    kNoWay,
    kItem,
    kWeaponUp,
    kPowerup,
    kDoorOpen,
    kDoorClose,
    kLift,
    kLiftStop,
    kSwitch,
    kTeleport,
    kSecret,
    kHumanSight,
    kHumanPain,
    kHumanDeath,
    kDroneSight,
    kDronePain,
    kDroneDeath,
    kBeastSight,
    kBeastPain,
    kBeastDeath,
    kBruteSight,
    kBruteDeath,
    kActive,
    kClaw,
    kBolt,
    kSplash,
    kBreak,
    kMessage,
    kMenu,
    kMenuChoose,
    kCount
};

/** A built-in sound's name, for a project's sounds/ folder (pistol.wav) and the docs; "" for kNone. */
const char *soundName(Sound s);

/** What a pickup gives. */
enum class Pickup {
    kNone,
    kHealth,
    kHealthBonus,
    kArmor,
    kArmorBonus,
    kAmmo,
    kWeapon,
    kBackpack,
    kKey,
    kSuit,
    kMap,
    kShield,
    kBerserk,
    kGoggles,  // everything seen in full light, for a time
    kCloak,    // hard for monsters to see, for a time: their aim goes wide
    kTreasure, // its amount in points, and nothing else
    kLife,     // a life more, and health up to 100
};

/** Bits of ThingDef::flags. */
namespace defflag {
constexpr uint32_t kSolid = 1 << 0;       // blocks movement
constexpr uint32_t kShootable = 1 << 1;   // takes damage
constexpr uint32_t kFlying = 1 << 2;      // no gravity
constexpr uint32_t kHanging = 1 << 3;     // placed at the ceiling
constexpr uint32_t kCountKill = 1 << 4;   // counts towards the kills
constexpr uint32_t kCountItem = 1 << 5;   // counts towards the items
constexpr uint32_t kNoBlood = 1 << 6;     // sparks rather than blood when hit
constexpr uint32_t kShadow = 1 << 7;      // nearly invisible
constexpr uint32_t kBoss = 1 << 8;        // no splash damage from its own kind
constexpr uint32_t kTranslucent = 1 << 9; // drawn half see-through
constexpr uint32_t kFixed = 1 << 10;      // bolted down: no hit or blast moves it
} // namespace defflag

/** Strata's ammunition, by index into the player's counts. */
enum AmmoType { kBullets, kShells, kCells, kRockets, kAmmoTypes };

/** A kind of thing: a monster, an item, a decoration, a projectile. */
struct ThingDef {
    std::string name;  // in maps and things.ini
    std::string label; // in the editor
    std::string category;
    ThingKind kind = ThingKind::kDecoration;
    float radius = 16;
    float height = 32;
    float speed = 0; // map units a tick
    int health = 0;
    int painChance = 0;   // out of 256
    int points = 0;       // to the score of the player who kills it
    bool carried = false; // a pickup put in the pack, to take effect when used (World::useItem())
    uint32_t flags = 0;
    int spawn = -1; // states
    int see = -1;
    int melee = -1;
    int missile = -1;
    int pain = -1;
    int death = -1;
    // The run of states its own go through: every state it can be in is in it, so a save keeps a state as a place
    // in it. Another kind's may share it (a stalker's is a crawler's).
    int firstState = 0;
    int stateCount = 0;
    Sound sightSound = Sound::kNone;
    Sound painSound = Sound::kNone;
    Sound deathSound = Sound::kNone;
    Sound activeSound = Sound::kNone;
    Sound attackSound = Sound::kNone;
    // A hitscan attack: pellets each doing min to max, spread by up to `spread` radians.
    int pellets = 1;
    int damageMin = 0;
    int damageMax = 0;
    float spread = 0;
    std::string projectile; // what kMissile fires
    int meleeMin = 0;
    int meleeMax = 0;
    int splash = 0; // a projectile's or barrel's splash radius, map units
    Pickup pickup = Pickup::kNone;
    int amount = 0;
    int sub = 0;             // the ammo type, weapon, key colour (1-3) or armour class (1-2)
    std::string drop;        // left behind when it dies
    std::string message;     // a pickup's
    std::string editorFrame; // the picture the editor shows
};

/** The player's weapons, by slot (keys 1 to 6). */
enum Weapon { kFist, kPistol, kScattergun, kRifle, kPlasmaGun, kLauncher, kWeapons };

/**
 * The weapon in a slot: what it fires and how. The slots, and which
 * weapon is the fists, are Strata's own; the rest a project's things.ini
 * can change, in [weapon:`<name>`] sections.
 */
struct WeaponDef {
    std::string name;  // in things.ini
    std::string label; // on the status bar
    int ammo = -1;     // an AmmoType, -1 for none
    int perShot = 1;
    int cooldown = 1;                  // ticks between shots
    std::array<std::string, 3> frames; // idle, firing, then while the cooldown is above 6 ticks
    bool melee = false;                // a blow at arm's reach, not a shot: the fists
    int pellets = 1;
    int damageMin = 0; // each pellet's, or the blow's; a projectile does its own
    int damageMax = 0;
    float spread = 0;           // radians either way, of every pellet
    float refireSpread = 0;     // radians more for each shot fired with the trigger held,
    int refireShots = 0;        // counting up to this many
    bool steadyFirst = false;   // the first shot of a burst goes where it's aimed, whatever the spread
    std::string projectile;     // a thing fired for each pellet, rather than a hit-scan shot
    Sound sound = Sound::kNone; // as it fires; a blow's as it lands
    int flash = 0;              // ticks of muzzle flash
    int flashLight = 0;         // light (of 255) the flash adds to everything in view
    int berserk = 1;            // a blow's damage times this, with adrenaline
    // Shots a cell of its own holds, fired when its ammo's out, and the ticks it takes to make one again: a gun
    // never left empty. The player's cell is one, as big as the biggest of the weapons held.
    int charge = 0;
    int rechargeTics = 0;
};

/**
 * Every kind of thing, with its states: Strata's own, with what a
 * project's things.ini changes and adds
 * (docs/engines/strata/formats/things.md). The states, and their frames'
 * names, live as long as the catalog.
 */
class ThingCatalog {
public:
    /** Strata's things. */
    ThingCatalog();

    /**
     * Applies a things.ini: [name] sections, each changing a thing's
     * health, speed, radius, height, damage and the like, or making a new
     * thing from another (`base=`).
     * @param sounds Every sound's name by its number (SoundBank::names()),
     *     for the settings that name one; empty for Strata's own only.
     * @return Lines about what couldn't be used, each naming the file and
     *     its line, empty when all was.
     */
    std::vector<std::string> applyOverrides(const std::filesystem::path &file,
                                            const std::vector<std::string> &sounds = {});

    /** The kinds of thing, and their states. */
    ///@{
    const std::vector<ThingDef> &defs() const { return _defs; }
    const std::vector<State> &states() const { return _states; }
    ///@}
    /** The index of a kind by name, -1 if there's none. */
    int find(std::string_view name) const;
    /** A kind by index. */
    const ThingDef &operator[](int i) const { return _defs[size_t(i)]; }
    /** The weapon in a slot, 0 to kWeapons - 1. */
    const WeaponDef &weapon(int slot) const { return _weapons[size_t(slot)]; }

    /**
     * Every thing's and weapon's settings as they stand, written as a
     * things.ini would set them: read back, it changes nothing of
     * Strata's own. States aren't written, nor a new thing's base=.
     * @param sounds As for applyOverrides: the names to write sounds by.
     */
    std::string settingsText(const std::vector<std::string> &sounds = {}) const;

private:
    // Finds the run of states a kind's go through.
    void measureStates(ThingDef &d) const;
    // Gives a kind copies of its states, of its own at the end, the frames starting `from` renamed to start `to`.
    void copyStates(ThingDef &d, const std::string &from, const std::string &to);

    std::vector<ThingDef> _defs;
    std::vector<State> _states;
    std::array<WeaponDef, kWeapons> _weapons;
};

} // namespace reluva::strata
