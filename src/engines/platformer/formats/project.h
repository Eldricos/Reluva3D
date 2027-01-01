// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/platformer/formats/text_file.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** The file that makes a folder a game of this engine's. */
constexpr const char *kProjectFile = "game.ini";
/** A game's folders: its levels and maps, its music, and its own sounds. */
///@{
constexpr const char *kLevelsFolder = "levels";
constexpr const char *kMusicFolder = "music";
constexpr const char *kSoundsFolder = "sounds";
///@}

/**
 * The files a game's sounds can be, as Reluva's sound decoder reads them
 * (audio/decode.h): a sound is looked for with each in turn.
 */
constexpr std::array<const char *, 5> kSoundExtensions = {".wav", ".ogg", ".flac", ".mp3", ".voc"};
/**
 * The files a game's music can be, told by their extensions: MIDI, tracker
 * modules, and recorded tunes, as audio/ reads each.
 */
///@{
constexpr std::array<const char *, 2> kMidiExtensions = {".mid", ".midi"};
constexpr std::array<const char *, 4> kTrackerExtensions = {".mod", ".s3m", ".xm", ".it"};
constexpr std::array<const char *, 11> kMusicExtensions = {".mid", ".midi", ".mod", ".s3m", ".xm", ".it",
                                                           ".ogg", ".flac", ".mp3", ".wav", ".voc"};
///@}

/** Whether a file's extension, in any case, is one of `extensions`. */
template<size_t N>
bool hasExtensionOf(const std::filesystem::path &file, const std::array<const char *, N> &extensions) {
    std::string ext = file.extension().string();
    for (char &c : ext)
        c = char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    for (const char *e : extensions)
        if (ext == e)
            return true;
    return false;
}

/**
 * How the player moves: speeds in 16ths of a pixel each of the game's
 * ticks (60 a second), accelerations in those each tick, times in ticks.
 * A game can change any of them in its game.ini's [player].
 */
struct Tuning {
    int walk = 24;      // the speed walking
    int air = 2;        // how quickly the speed in the air changes towards walk
    int jump = 56;      // the speed going up, jumping
    int jumpHold = 10;  // the longest the jump keeps that speed while held
    int coyote = 6;     // after walking off an edge, the ticks in which a jump pressed still jumps; 0: none
    int jumpBuffer = 6; // the ticks before landing in which a jump pressed in the air jumps on landing; 0: none
    int gravity = 4;    // added to the speed down each tick
    int maxFall = 72;   // the fastest fall
    int pogo = 52;      // a bounce on the pogo stick
    int pogoHigh = 62;  // a bounce with jump held
    int pogoHold = 14;  // the longest a bounce keeps its speed while jump is held
    int climb = 16;     // up a pole
    int slide = 40;     // down a pole
    int shot = 80;      // a shot's speed
    int shotTicks = 90; // how long a shot flies, at most
    int conveyor = 12;  // the speed a conveyor tile carries what stands on it
    int spring = 80;    // the speed up off a spring tile
    int swim = 20;      // the speed up of a stroke, jump pressed in water
    int waterWalk = 12; // the speed walking, and the most steered to, in water
    int waterGravity = 1;
    int waterFall = 16;  // the fastest sinking; a faster fall slows to it
    int knockBack = 24;  // in a game with health, the speed across a hit throws the player away from what hit
    int knockUp = 32;    // and up
    int hurtTicks = 90;  // and how long after it nothing that moves can hurt them again
    int boostJump = 130; // a jump boost's jump, in percent of `jump`
    int boostWalk = 150; // a speed boost's walk, in percent of `walk`
    int ladder = 16;     // up, down and along a ladder or vine
    int wallCling = 0;   // 1: falling against a wall, held towards it, the player clings to it; 0: they don't
    int clingSlide = 8;  // the speed sliding down a wall clung to; 0: held still
    int wallKick = 32;   // the speed across a jump off a wall clung to, away from it
    int push = 8;        // the speed a crate is pushed at
    int ropePump = 48;   // how much left or right held speeds a rope's swing each tick, in 1048576ths of a turn a tick

    /** Equal when every field is. */
    bool operator==(const Tuning &) const = default;
};

/**
 * How the view follows the player (docs/engines/platformer/systems/physics.md#the-view):
 * distances in pixels, times in ticks, places in the view in percent of
 * its width or height. A game can change any of them in its game.ini's [view].
 */
struct ViewTuning {
    int lead = 48;      // how far ahead of the player, the way they face, the view keeps in its middle
    int leadTurn = 24;  // the ticks they face the other way before it looks that way
    int leadSpeed = 3;  // the most a tick the lead, and the falling lead, move: eased, an eighth of the way
    int zone = 20;      // the width of the view's middle, where the point ahead is kept, in percent
    int standAt = 60;   // where the feet settle, standing, from the view's top in percent
    int settle = 6;     // standing, the view moves a settle'th of the way there each tick, a pixel at least
    int top = 20;       // the least, in percent, between the head and the view's top
    int bottom = 15;    // the least, in percent, between the feet and the view's bottom
    int fastFall = 32;  // falling at least this fast, in units a tick, the view leads down
    int fallShows = 64; // until this much shows below the feet
    int lookAfter = 20; // the ticks up or down is held before the view looks that way
    int lookUp = 64;
    int lookDown = 72;
    int lookSpeed = 3; // the pixels a tick looking moves the view

    /** Equal when every field is. */
    bool operator==(const ViewTuning &) const = default;
};

/** What a difficulty changes: a game's game.ini's [easy], [normal] or [hard]. */
struct SkillTuning {
    int extraLives = 0;     // added to game.ini's lives at a new game's start, at least 1 left
    int extraAmmo = 0;      // added to its ammo, at least 0 left
    int enemySpeed = 100;   // the enemies' speeds across, in percent
    int extraShots = 0;     // added to each enemy's shots to stun, at least 1 left
    int dartInterval = 100; // each shooter's interval, in percent
    int extraHealth = 0;    // added to game.ini's health, in a game with health, at least 1 left

    /** Equal when every field is. */
    bool operator==(const SkillTuning &) const = default;
};

/** Each difficulty's settings when game.ini doesn't change them: Easy kinder, Hard quicker. */
constexpr std::array<SkillTuning, 3> kSkillDefaults = {SkillTuning{2, 5, 75, 0, 150, 1}, SkillTuning{},
                                                       SkillTuning{0, 0, 125, 0, 75, 0}};

/** How an enemy type gets about: the engine's own enemies' ways, one to a type. */
enum class EnemyMove : uint8_t {
    kWalk,   // to and fro, as the walker
    kHop,    // hops at the player, as the hopper, moving across only in the air
    kFly,    // to and fro in waves, as the flyer
    kCharge, // walks, and charges at a player it sees ahead, as the charger
    kDrop,   // hangs from its ceiling and drops on a player below, as the dropper
    kFixed,  // stays put, as the shooter
};
/** How many there are. */
constexpr int kEnemyMoves = 6;
/** Each EnemyMove's name in game.ini, in its order. */
extern const char *const kEnemyMoveNames[kEnemyMoves];

/** Which way an enemy type's darts go. */
enum class EnemyAim : uint8_t {
    kAhead,  // the way it faces
    kPlayer, // across, to the player's side
    kUp,
    kDown,
};
/** How many there are, and their names in game.ini. */
///@{
constexpr int kEnemyAims = 4;
extern const char *const kEnemyAimNames[kEnemyAims];
///@}

/** The engine's own enemies, whose art a game's own type can be drawn with: their objects' types. */
///@{
constexpr int kEnemyLooks = 7;
extern const char *const kEnemyLookNames[kEnemyLooks];
///@}

/**
 * An enemy a game makes from the engine's parts, in its game.ini's
 * `[enemy <name>]` (docs/engines/platformer/formats/game-ini.md#enemy-types):
 * placed in a level as an `enemy` object with `kind=<name>`. Speeds are in
 * units (16ths of a pixel) a tick, times in ticks, reaches in tiles. Which
 * parts count depends on `move`; the defaults are those of the engine's
 * enemy that moves so (enemyDefaults).
 */
struct EnemyType {
    std::string name;  // letters, digits, '-' and '_', up to 32 (enemyTypeName)
    std::string label; // in the editor; empty: the name
    EnemyMove move = EnemyMove::kWalk;
    int speed = 8;           // across: walking, in a hop, flying; 0 stays put
    bool edges = true;       // walking, it turns at an edge rather than walk off
    bool gravity = true;     // a walker, charger or fixed one falls; without, it stays at its height
    int hop = 0;             // a hop's speed up, at least; 0: a walker doesn't hop
    int hopRandom = 0;       // up to this less one more, picked each hop
    int hopEvery = 30;       // ticks on the ground between hops, at least
    int hopEveryRandom = 40; // up to this less one more, picked each hop
    int hopNear = 0;         // a walker hops only with the player this many tiles across or nearer; 0: wherever
    int wave = 12;           // a flyer's waves up and down, in pixels
    int waveTicks = 90;      // and how long one takes
    int follow = 10;         // its middle height drifts towards a player this many tiles across or nearer; 0: never
    int sight = 8;           // a charger sees the player this many tiles ahead
    int chargeSpeed = 32;
    int chargeTicks = 120; // the longest a charge lasts
    int dropAcross = 2;    // a dropper drops on a player under 2 tiles across from it
    int dropDown = 10;     // and under 10 below
    int dropWait = 60;     // where it lands, before it climbs back
    int climb = 16;        // its speed back up
    int shots = 1;         // to stun it; 0: never stunned
    int pause = 0;         // ticks a shot that doesn't stun it stops it for; 0: none
    bool harms = true;     // touching it kills the player
    int damage = 1;        // in a game with health, what touching it takes
    int dartDamage = 1;    // and what its darts take
    bool stomp = false;    // landed on from above on the pogo stick, it takes a shot
    int points = 100;      // for stunning it
    bool boss = false;     // its shots left show as a bar
    int shoot = 0;         // ticks between its darts; 0: none
    int shootRange = 0;    // it fires only with the player this many tiles across or nearer; 0: wherever
    EnemyAim aim = EnemyAim::kAhead;
    int dartSpeed = 48;
    int width = 12; // its body, in pixels: what's touched, shot and stood on
    int height = 14;
    std::string sprite;   // its frames in sprites.ini start with this; empty: the name
    int looks = 0;        // the engine's enemy it's drawn as without frames of its own, in kEnemyLookNames
    int scale = 1;        // its frames drawn this many times their size
    std::string pattern;  // its attack pattern, steps between commas (parsePattern); empty: none
    int summons = 3;      // the most of a type its pattern summons alive at once
    int phase2 = 0;       // shots left at which it moves, fights and looks as phase2As; 0: never
    std::string phase2As; // another type's name
    int phase3 = 0;       // the same again, lower
    std::string phase3As; // another type's name
    int weakX = 0;        // its weak spot, in pixels from its top left as it faces right
    int weakY = 0;        // (mirrored as it faces left): only shots there hurt it; weakW 0: none
    int weakW = 0;
    int weakH = 0;
    std::string attached;            // other types carried on it, "<type> <x> <y>" between commas (parseAttached)
    bool guarded = false;            // shots don't hurt it while it carries any of its attached that can be destroyed
    std::vector<std::string> unused; // its lines of keys the engine doesn't know, kept

    /** Its frames' names' start: `sprite`, else the name. */
    const std::string &spriteName() const { return sprite.empty() ? name : sprite; }
    /** Its name in the editor: `label`, else the name. */
    const std::string &shownName() const { return label.empty() ? name : label; }
    /** Equal when every field is. */
    bool operator==(const EnemyType &) const = default;
};

/** A type's parts as the engine's enemy that moves so has them, named `name`: what game.ini leaves out. */
EnemyType enemyDefaults(EnemyMove move, const std::string &name = {});

/** Whether a name can be an enemy type's: 1 to 32 letters, digits, '-' and '_'. */
bool enemyTypeName(std::string_view name);

/**
 * An enemy type's part, as game.ini names it: for the editor, which sets
 * each by its key, and for Check, which says which do nothing.
 */
struct EnemyPart {
    const char *key;
    const char *label;
    std::vector<const char *> choices; // empty: a number from min to max
    int min = 0;
    int max = 0;
    const char *unit = "";      // after a number, as the editor shows it
    const char *zero = nullptr; // what 0 means, where it isn't a number like the rest: "Never"
    bool text = false;          // any text, typed: a pattern, a type's name
};
/** Every part but the name, label and sprite, in game.ini's order. */
const std::vector<EnemyPart> &enemyParts();
/** A part's value as game.ini writes it: a number, or one of its choices. */
std::string enemyPartValue(const EnemyType &type, const char *key);
/** Sets a part from what game.ini would say. @return false for a key it hasn't, or a value the part can't have. */
bool setEnemyPart(EnemyType &type, const char *key, const std::string &value);
/** Whether the part does anything for a type with its other parts as they are: a flyer's waves, not a walker's. */
bool enemyPartUsed(const EnemyType &type, const char *key);

/** What a step of an enemy type's attack pattern does (docs/engines/platformer/formats/game-ini.md#bosses). */
enum class PatternAction : uint8_t {
    kWalk,   // moves, and fires its darts, as it does without a pattern
    kCharge, // turned to the player, rushes at its charge speed, to a wall
    kHop,    // turned to the player, hops at its hop speed, moving across in the air
    kShoot,  // fires a spread of darts at once
    kSummon, // an enemy of another type comes out of it
    kRest,   // stays still, firing nothing
};
/** How many there are, and their names in a pattern. */
///@{
constexpr int kPatternActions = 6;
extern const char *const kPatternActionNames[kPatternActions];
///@}
/** The most darts a pattern's shoot fires at once, and the longest a step lasts, in ticks. */
///@{
constexpr int kMaxSpread = 9;
constexpr int kMaxStepTicks = 6000;
///@}

/** One step of an enemy type's attack pattern: "walk 120", "shoot 3", "summon imp". */
struct PatternStep {
    PatternAction action = PatternAction::kWalk;
    int amount = 1;     // its ticks; for shoot, its darts, the step a tick long; for summon, a tick
    std::string summon; // the type summon makes

    /** Equal when every field is. */
    bool operator==(const PatternStep &) const = default;
};

/**
 * A pattern as game.ini's `pattern` has it: steps between commas, each an
 * action and its number, or summon and a type's name. A step that isn't one
 * is left out, and said in `problems`, a sentence each, when they're asked for.
 */
std::vector<PatternStep> parsePattern(std::string_view text, std::vector<std::string> *problems = nullptr);

/** One of an enemy type's attached: another type carried on it, its middle at (x, y) in pixels from its top left. */
struct Attachment {
    std::string type;
    int x = 0;
    int y = 0;

    /** Equal when every field is. */
    bool operator==(const Attachment &) const = default;
};
/** The most a type carries. */
constexpr int kMaxAttached = 8;

/**
 * game.ini's `attached`: "<type> <x> <y>" between commas, x and y from -64
 * to 128. One that isn't, or past kMaxAttached, is left out, and said in
 * `problems` when they're asked for.
 */
std::vector<Attachment> parseAttached(std::string_view text, std::vector<std::string> *problems = nullptr);

/**
 * What's wrong with a type that game.ini can still hold: parts set that
 * do nothing for the way it moves, or that undo each other, and keys it
 * doesn't know, a sentence each, starting "The enemy type <name>".
 */
std::vector<std::string> enemyTypeProblems(const EnemyType &type);

/**
 * What the player can do that a game can make something found
 * (docs/engines/platformer/systems/objects.md#abilities): bits, together
 * in an int, the player's and the game's at its start.
 */
enum Ability : int {
    kAbilitySwim = 1,  // without it, deep water drowns
    kAbilityPogo = 2,  // the pogo stick
    kAbilityShoot = 4, // shooting
};
/** How many there are; every one; and their names in game.ini, saved games and levels, by their bits' order. */
///@{
constexpr int kAbilities = 3;
constexpr int kAllAbilities = kAbilitySwim | kAbilityPogo | kAbilityShoot;
extern const char *const kAbilityNames[kAbilities];
///@}
/** An ability's bit by its name; 0 for a name that isn't one. */
int abilityBit(std::string_view name);
/**
 * Abilities named between commas or spaces, as game.ini's `abilities` has
 * them: "pogo, shoot". @return false for a name that isn't one; `out` is then 0.
 */
bool parseAbilities(std::string_view names, int &out);
/** Abilities as parseAbilities reads them back: their names between commas, in order; empty for none. */
std::string abilityNames(int abilities);

/** The most episodes a game has: the New Game page lists them all on one screen. */
constexpr int kMaxEpisodes = 8;

/**
 * One of a game's episodes, its game.ini's `[episode <id>]`
 * (docs/engines/platformer/formats/game-ini.md#episodes): a set of levels
 * of its own, sharing the game's art, sounds, music and settings, chosen
 * on New Game. What it leaves empty, or at -1, is [game]'s.
 */
struct Episode {
    std::string id;      // as enemyTypeName takes names; its saves, scores and times are kept by it
    std::string title;   // on the New Game page; empty: the id
    std::string blurb;   // under the list there, wrapped
    std::string picture; // a PNG in the game's folder, over the list; empty: none
    std::string levels;  // the folder in levels/ its levels and maps are in; empty: levels/ itself
    std::string needs;   // another episode's id, to be finished before this one is played; empty: none
    std::string start;   // the map or level it begins in, in its folder
    std::string story;   // in place of story.txt and ending.txt, files in the game's folder
    std::string ending;
    std::string mapMusic; // a file in music/
    std::string goalName;
    int lives = -1; // at its start, 0 to 99
    int ammo = -1;
    int goalCount = -1;
    int abilities = -1;              // Ability bits it starts with
    std::vector<std::string> unused; // its lines of keys the engine doesn't know, kept

    /** Its name on the New Game page: `title`, else the id. */
    const std::string &shownName() const { return title.empty() ? id : title; }
    /** Equal when every field is. */
    bool operator==(const Episode &) const = default;
};

/** The most weapons a game makes, the engine's blaster apart. */
constexpr int kMaxWeapons = 8;

/** How a weapon's shots and pickup are drawn: the engine's frames, which a game's own sprites.png can repaint. */
///@{
constexpr int kWeaponLooks = 3;
extern const char *const kWeaponLookNames[kWeaponLooks];
///@}

/**
 * A weapon a game makes, in its game.ini's `[weapon <name>]`
 * (docs/engines/platformer/formats/game-ini.md#weapons): found by a
 * `weapon` object in a level, beside the engine's blaster, which every
 * game has. Speeds are in units (16ths of a pixel) a tick, times in ticks.
 */
struct Weapon {
    std::string name;                // as enemyTypeName takes names
    std::string label;               // in the status window and the editor; empty: the name
    int speed = 80;                  // a shot's
    int ticks = 90;                  // the longest a shot flies
    int every = 14;                  // the least between two shots
    bool hold = false;               // held, it fires each `every` ticks; else once a press
    int spread = 1;                  // shots at once, fanned out, up to kMaxSpread
    int spreadStep = 12;             // the speed sideways between two of them
    int damage = 1;                  // a shot's worth to an enemy: shots to stun it takes
    bool pierce = false;             // a shot goes on through the enemies it hits, each hit once
    int ammo = 10;                   // shots a pickup gives, unless the pickup says
    bool unlimited = false;          // it never runs out
    int looks = 0;                   // in kWeaponLookNames
    std::vector<std::string> unused; // its lines of keys the engine doesn't know, kept

    /** Its name in the status window and the editor: `label`, else the name. */
    const std::string &shownName() const { return label.empty() ? name : label; }
    /** Equal when every field is. */
    bool operator==(const Weapon &) const = default;
};

/** A weapon's part as game.ini names it, for the editor and Check: as an enemy type's are. */
const std::vector<EnemyPart> &weaponParts();
/** A part's value as game.ini writes it. */
std::string weaponPartValue(const Weapon &weapon, const char *key);
/** Sets a part from what game.ini would say. @return false for a key it hasn't, or a value the part can't have. */
bool setWeaponPart(Weapon &weapon, const char *key, const std::string &value);
/** What's wrong with a weapon that game.ini can still hold, a sentence each, starting "The weapon <name>". */
std::vector<std::string> weaponProblems(const Weapon &weapon);

/** The most kinds of item a game makes for the players to carry and use. */
constexpr int kMaxItems = 8;

/**
 * What an item carried does when it's used (docs/engines/platformer/formats/game-ini.md#items):
 * an ItemType's `use`.
 */
enum class ItemUse : uint8_t {
    kBomb,  // put down or thrown, it blows up once its fuse has burnt
    kCard,  // opens a door or fills a holder that asks for it, touched
    kHeal,  // health back, in a game with health
    kBoost, // a boost, for its seconds
};
/** How many there are, and their names in game.ini. */
///@{
constexpr int kItemUses = 4;
extern const char *const kItemUseNames[kItemUses];
///@}

/**
 * An item a game makes, in its game.ini's `[item <name>]`, for the players
 * to pick up, carry and use when they choose: found by an `item` object in
 * a level. Which parts count depends on `use`; speeds are in units (16ths
 * of a pixel) a tick, times in ticks.
 */
struct ItemType {
    std::string name;  // as enemyTypeName takes names
    std::string label; // in the status window and the editor; empty: the name
    ItemUse use = ItemUse::kBomb;
    int max = 9;        // the most carried
    int amount = 1;     // what a pickup gives, unless the pickup says
    int fuse = 90;      // a bomb's ticks from put down to blowing up
    int radius = 2;     // and how far its blast reaches, in tiles
    int damage = 3;     // and its worth to each enemy it reaches: shots to stun it takes
    int selfDamage = 0; // and what it takes from a player it reaches: health, or with none any kills; 0: harmless
    int throwSpeed = 0; // a bomb's speed thrown ahead; 0: put down at the feet
    bool kept = false;  // a card isn't used up by what it opens
    int heal = 1;       // health a heal gives back
    int boost = 1;      // a boost's Boost: invincibility unless it says
    int seconds = 10;   // and how long it lasts
    std::vector<std::string> unused; // its lines of keys the engine doesn't know, kept

    /** Its name in the status window and the editor: `label`, else the name. */
    const std::string &shownName() const { return label.empty() ? name : label; }
    /** Equal when every field is. */
    bool operator==(const ItemType &) const = default;
};

/** An item's part as game.ini names it, for the editor and Check: as a weapon's are. */
const std::vector<EnemyPart> &itemParts();
/** A part's value as game.ini writes it. */
std::string itemPartValue(const ItemType &item, const char *key);
/** Sets a part from what game.ini would say. @return false for a key it hasn't, or a value the part can't have. */
bool setItemPart(ItemType &item, const char *key, const std::string &value);
/** Whether a part does anything for an item of its use: a bomb's fuse, not a card's. */
bool itemPartUsed(const ItemType &item, const char *key);
/**
 * What's wrong with an item that game.ini can still hold: parts set that do
 * nothing for its use, keys it doesn't know; a sentence each, starting "The item <name>".
 */
std::vector<std::string> itemTypeProblems(const ItemType &item);

/**
 * What a timed boost gives the player who takes it, for its time
 * (docs/engines/platformer/systems/objects.md#boosts): a Player's
 * `boost`, and in game.ini's `boosts` each one's bit, 1 << (boost - 1).
 */
enum Boost : int {
    kBoostNone = 0,
    kBoostInvincible = 1, // nothing but a fall or deep water harms them, and enemies touched are stunned
    kBoostJump = 2,       // jumps [player]'s boost_jump percent as high
    kBoostSpeed = 3,      // walks at its boost_walk percent
    kBoostPoints = 4,     // points twice over
};
/** How many there are, and their names in game.ini and levels, from kBoostInvincible on. */
///@{
constexpr int kBoosts = 4;
extern const char *const kBoostNames[kBoosts];
///@}
/** A boost by its name; kBoostNone for a name that isn't one. */
int boostByName(std::string_view name);
/** Boosts' bits, named between commas or spaces. @return false for a name that isn't one; `out` is then 0. */
bool parseBoosts(std::string_view names, int &out);
/** Boosts' bits as parseBoosts reads them back. */
std::string boostNames(int boosts);

/**
 * Objects a game's levels can have beyond those every game has
 * (docs/engines/platformer/systems/objects.md#boxes-devices-and-letters and
 * #scripted-events): bits of game.ini's `objects`. A game without them is offered none, and
 * places none of them.
 */
enum ExtraObject : int {
    kExtraBox = 1,       // an Item Box, holding a pickup
    kExtraDevice = 2,    // a Device, shot or bombed down
    kExtraLetter = 4,    // a Bonus Word and its letters
    kExtraTrigger = 8,   // a Trigger Area, working its target as a player comes in
    kExtraSpawner = 16,  // a Spawner, bringing in enemies
    kExtraShake = 32,    // a Screen Shake
    kExtraFlood = 64,    // a Rising Liquid, water or lava
    kExtraCrusher = 128, // a Crusher, a block dropping and rising
    kExtraScroll = 256,  // an Auto-Scroll, moving the view
    kExtraCrate = 512,   // a Crate, pushed
    kExtraRope = 1024,   // a Rope, swung on
};
/** How many there are, and their names in game.ini, from kExtraBox on. */
///@{
constexpr int kExtraObjects = 11;
extern const char *const kExtraObjectNames[kExtraObjects];
///@}
/** The objects' bits, named between commas or spaces. @return false for a name that isn't one; `out` is then 0. */
bool parseExtraObjects(std::string_view names, int &out);
/** The objects' bits as parseExtraObjects reads them back. */
std::string extraObjectNames(int objects);

/** game.ini's `sound_effects`, by Project::speaker and Project::soundChoice: card, speaker, card-only, speaker-only. */
///@{
bool parseSoundEffects(std::string_view value, bool &speaker, bool &choice);
std::string soundEffectsName(bool speaker, bool choice);
///@}

/** A game made with the engine: its game.ini (docs/engines/platformer/formats/game-ini.md). */
struct Project {
    std::string title = "Untitled Game";
    std::string author;
    std::string start = "world.lvl"; // the map or level a new game starts in, in levels/
    int lives = 3;                   // at the start of a game
    int extraLife = 20000;           // a life each time the score passes a multiple of this; 0: never
    int dropsForLife = 100;          // a life for collecting this many drops; 0: never
    int ammo = 5;                    // shots at the start of a game
    int goalCount = 0;               // goal items to collect to win; 0: the game is won otherwise
    std::string goalName = "goal items";
    std::string titleMusic; // files in music/
    std::string mapMusic;
    bool editor = true;            // whether the main menu offers the level editor
    bool cheats = true;            // whether its players' cheats work (front-end.md#cheats)
    int timeBonus = 10;            // points at a level's end for each second left of its par
    int secretBonus = 1000;        // points at a level's end for each secret area found in it
    int itemsBonus = 0;            // points at a level's end for every item in it collected; 0: none
    int demoWait = 20;             // seconds on the title screen before a demo plays; 0: none
    bool speaker = false;          // the PC speaker's sound effects at first, not the sound card's
    bool soundChoice = true;       // whether Options offers the other of the two
    bool enemySprings = true;      // springs throw the enemies that fall, as they do the player
    bool enemyWater = true;        // water slows the enemies that fall, and buoys them
    int abilities = kAllAbilities; // Ability bits a new game starts with; the rest are found in levels
    int health = 0;                // a player's at a level's start; 0: every hit kills, as in a game without health
    int maxHealth = 10;            // the most Health Ups raise it to
    int hazardDamage = 1;          // what hazard tiles and zapper beams take, in a game with health
    int boosts = 0;                // the boosts its levels can have, bits of 1 << (Boost - 1)
    int objects = 0;               // the ExtraObject bits its levels can have
    Tuning tuning;
    ViewTuning view;
    std::array<SkillTuning, 3> skills = kSkillDefaults; // by Skill
    std::vector<EnemyType> enemies;                     // the game's own, in game.ini's order
    std::vector<Episode> episodes;                      // in game.ini's order; none for a game of one
    std::vector<Weapon> weapons;                        // the game's own, beside the blaster, in game.ini's order
    std::vector<ItemType> items;                        // what its players carry and use, in game.ini's order
    UnusedLines unused; // [game]'s, [player]'s and [view]'s keys and the sections the engine doesn't know

    /** Equal when every field is. */
    bool operator==(const Project &) const = default;
};

/** A difficulty's settings, by its Skill; one out of range is Normal's. */
inline const SkillTuning &skillTuning(const Project &project, int skill) {
    return project.skills[skill >= 0 && skill < 3 ? size_t(skill) : 1];
}

/** The place of the game's enemy type of that name in Project::enemies; -1 for none. */
int enemyTypeIndex(const Project &project, std::string_view name);

/**
 * The type an enemy of type `type` with `health` shots left moves, fights
 * and looks as: its lowest phase that health has reached, whose type the
 * game has; else its own.
 */
const EnemyType &enemyPhase(const Project &project, const EnemyType &type, int health);

/**
 * What's wrong with the game's enemy types that only the game knows: a phase,
 * a summon or an attached of a type it hasn't, and what those types do that
 * where they're used they can't. A sentence each, starting "The enemy type <name>".
 */
std::vector<std::string> enemyTypesProblems(const Project &project);

/** The place of the game's weapon of that name in Project::weapons; -1 for none. */
int weaponIndex(const Project &project, std::string_view name);

/** The place of the game's item of that name in Project::items; -1 for none. */
int itemIndex(const Project &project, std::string_view name);

/**
 * A player's health at a level's start, by the game, its difficulty and
 * the Health Ups had: game.ini's health and the difficulty's extra_health,
 * at least 1, each Health Up one more, up to max_health; 0 in a game
 * without health.
 */
int healthAt(const Project &project, int skill, int healthUps);

/** The place of the game's episode of that id in Project::episodes; -1 for none. */
int episodeIndex(const Project &project, std::string_view id);

/** What episodeOf says of an episode the game hasn't. */
constexpr int kNoEpisode = -2;

/**
 * The episode a saved game or a demo is of, by the id it names: -1 for
 * none named in a game without episodes; the first for none named in a
 * game with them, as one from before it had them; kNoEpisode for one
 * the game hasn't.
 */
int episodeOf(const Project &project, std::string_view id);

/**
 * The game as an episode plays it: [game]'s settings with the episode's
 * over them, for the World and the front end; the game itself for -1, or
 * a game without episodes.
 */
Project episodeProject(const Project &project, int episode);

/** Where an episode's levels are, from the game's folder: "levels", or "levels/<its folder>". */
std::string levelsFolder(const Project &project, int episode);

/**
 * What's wrong with the game's episodes that game.ini alone shows: one that
 * needs an episode the game hasn't, or itself, or one that can never be
 * played, its needs going round. A sentence each, starting "The episode <id>".
 */
std::vector<std::string> episodeProblems(const Project &project);

/**
 * Whether `text` is a game.ini of this engine's: a [game] section saying
 * `engine=platformer`. Read for every folder the launcher looks in.
 */
bool isProjectText(std::string_view text);

/**
 * Reads a game.ini; other keys of [game], [player], [view] and the
 * difficulties' sections, and other sections, are kept in Project::unused,
 * an [enemy]'s keys the engine doesn't know in its EnemyType::unused, a
 * [weapon]'s in its Weapon::unused, and an [item]'s in its ItemType::unused.
 * @return An error naming the line at fault.
 */
Error parseProject(std::string_view text, Project &out);

/** A game.ini as parseProject reads it back. */
std::string writeProject(const Project &project);

/** Reads a game's game.ini from its folder. */
Error loadProject(const std::filesystem::path &dir, Project &out);

/**
 * The files in a game's levels/ (and its episodes' folders in it), music/
 * and own folder, of the kinds it reads from each (.lvl, kMusicExtensions,
 * .png), that it can't use for their names (plainFileName), each with its
 * folder (`levels/Level 2.lvl`), in order.
 * @param project Its episodes' folders are looked in too; null for levels/ alone.
 */
std::vector<std::string> badlyNamedFiles(const std::filesystem::path &gameDir, const Project *project = nullptr);

/** Why a file can't be used for its name, as a sentence that starts with it. */
std::string badFileName(const std::string &file);

} // namespace reluva::platformer
