// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/audio/sound.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/tileset.h"

#include <array>
#include <cstdint>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace reluva::platformer {

/** The world's distances are in 16ths of a pixel: a tile is 256 of them. */
///@{
constexpr int kUnit = 16;
constexpr int kTileUnits = kTileSize * kUnit;
///@}
/** The game's ticks a second: the world moves on by one each tick. */
constexpr int kTicksPerSecond = 60;
/**
 * How long after coming back from a lost life that enemies, darts and
 * zapper beams can't kill, in ticks, so that what was beside the checkpoint
 * can't take every life in turn.
 */
constexpr int kRespawnSafeTicks = 90;

/** How long a secret area's tiles take to fade once it's found, in ticks. */
constexpr int kSecretFade = 30;

/** How long a shot's flash is seen where it hit, in ticks. */
constexpr int kZapTicks = 10;

/** How long a bomb's blast is seen, in ticks. */
constexpr int kBlastTicks = 24;

/** How long a box or device shakes once hit, and a box takes to break apart once opened, in ticks. */
///@{
constexpr int kShakeTicks = 8;
constexpr int kBoxBreakTicks = 20;
///@}

/**
 * A teleporter in a level: its whole way, in ticks, the view fading out and
 * in; the players are moved to its target half way, while it's dark.
 */
constexpr int kWarpTicks = 40;

/**
 * Two players: how far apart they can be, across and up and down, in
 * units, and still both be in the narrowest view; and how long, in ticks,
 * the second can be farther than that before being brought back to the
 * first (docs/engines/platformer/systems/physics.md#two-players).
 */
///@{
constexpr int kApartX = 17 * kTileUnits;
constexpr int kApartY = 10 * kTileUnits;
constexpr int kApartTicks = 2 * kTicksPerSecond;
///@}

/** The player's size, in units: in a level, and walking a map (just the feet). */
///@{
constexpr int kPlayerHalfWidth = 5 * kUnit;
constexpr int kPlayerHeight = 22 * kUnit;
constexpr int kMapHalfWidth = 5 * kUnit;
constexpr int kMapHeight = 8 * kUnit;
///@}

/** A rectangle in the world's units: left and top inside, right and bottom outside. */
struct Box {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    /** Whether the two share any of the world. */
    bool overlaps(const Box &o) const { return left < o.right && o.left < right && top < o.bottom && o.top < bottom; }
};

/** The height of the top of the floor tile (tx, ty) at `x`, in units: a slope's where `x` is over it. */
int surfaceOf(const TileInfo &info, int tx, int ty, int x);

/** What a thing in a level is, once it's playing. */
enum class ActorType : uint8_t {
    kItem,
    kShot,
    kDart,
    kZap,   // a shot's flash where it hit
    kPopup, // the points an item was worth, rising
    kPiece, // a quarter of a broken tile, falling
    kWalker,
    kHopper,
    kFlyer,
    kCharger,
    kDropper,
    kGuard,
    kShooter,
    kPlatform,
    kFallPlatform,
    kSwitch,
    kPlate,
    kBridge,
    kDoor,
    kHolder,
    kZapper,
    kCheckpoint,
    kSign,
    kExit,
    kEntrance,
    kGate,
    kTeleport,
    kSecret,
    kEnemy,    // one of the game's own enemy types: Actor::kind is its place in Project::enemies
    kWanderer, // walking a world map: Actor::text is the level it plays, empty for one that sends the player back
    kBlocker,  // standing in a world map's way until it has what it needs
    kLight,    // a light with a name, which a switch turns off and on
    kDarkness, // a level's darkness, which a switch turns off and on
    kCounter,  // a collection: works its target once every item of its set is taken
    kBomb,     // put down or thrown, its fuse burning: Actor::kind its item's place in Project::items
    kBlast,    // a bomb's blast, seen a moment: Actor::value its reach, in units
    kBox,      // an item box: solid till opened, its pickup the actor after it
    kDevice,   // a fixed machine, shot or bombed down
    kWord,     // a bonus word: its letters are the items whose Actor::target is its id
    kTrigger,  // an area that works its target as a player comes into it
    kSpawner,  // brings in enemies of a type, Actor::text, while it's on
    kShake,    // shakes the view while its Actor::timer lasts
    kFlood,    // water or lava in its area, under a top that moves: Actor::homeY
    kCrusher,  // a solid block that drops and rises
    kScroll,   // moves the view across its area, the players kept in it
    kCrate,    // a block the players push, falling, solid on every side
    kRope,     // a rope hanging from its tile, swung on: Actor::homeX and homeY where it hangs from
};

/** A rope's angles are in this many parts of a whole turn, fine enough that a swing slows smoothly. */
constexpr int kRopeTurn = 1 << 20;

/** Whether it's an enemy: the engine's own, or one of the game's types. */
inline bool isEnemyType(ActorType type) {
    return (type >= ActorType::kWalker && type <= ActorType::kShooter) || type == ActorType::kEnemy;
}

/** What works a switch: bits of an ActorType::kSwitch's Actor::kind. */
enum SwitchBy : uint8_t { kByUp = 1, kByShot = 2 };

/** What an item is: an ActorType::kItem's Actor::kind. */
enum class ItemKind : uint8_t {
    kPoints,
    kDrop,
    kLife,
    kAmmo,
    kKey,
    kGoal,
    kAbility,
    kHealth,   // Actor::value of health back
    kHealthUp, // Actor::value more health at most
    kWeapon,   // Actor::value its place in Project::weapons, Actor::speed its shots
    kBoost,    // Actor::value its Boost, Actor::speed its ticks
    kCarried,  // one of the game's items to carry: Actor::value its place in Project::items, Actor::speed how many
    kLetter,   // a bonus word's letter: Actor::value its place in the word, Actor::text it, Actor::points its points
};

/** Where an item is: its Actor::state. */
enum ItemState : uint8_t {
    kItemStill,   // where it was placed, as every item is but those from a box
    kItemFalling, // out of its box: it falls, and is carried, as a stunned enemy is
    kItemInBox,   // in a shut box, neither seen nor touched
};

/** What opens a box: bits of an ActorType::kBox's Actor::kind. */
enum BoxBy : uint8_t { kBoxByShot = 1, kBoxByHead = 2, kBoxByPogo = 4, kBoxByBomb = 8 };

/** What harms a device: bits of an ActorType::kDevice's Actor::kind. */
enum DeviceBy : uint8_t { kDeviceByShot = 1, kDeviceByBomb = 2 };

/** Where a crusher is in its round: its Actor::state. */
enum CrusherState : uint8_t { kCrusherUp, kCrusherDropping, kCrusherDown, kCrusherRising };

/** Where an auto-scroll is: its Actor::state. */
enum ScrollState : uint8_t { kScrollWaiting, kScrollGoing, kScrollDone };

/**
 * The part of a level an auto-scroll keeps the players in, in units: the
 * narrowest screen's, 320 x 200, so that a wider one plays the same.
 */
///@{
constexpr int kScrollViewW = 320 * kUnit;
constexpr int kScrollViewH = 200 * kUnit;
///@}

/** What an enemy is doing: its Actor::state. */
enum EnemyState : uint8_t {
    kMoving,
    kStunned,  // for good, harmless
    kCharging, // a charger, at the player
    kPaused,   // a guard, shot
    kHanging,  // a dropper, on its ceiling
    kDropping,
    kLanded,
    kRising,
    kAttached, // carried by another (its boss), Actor::dx places before it in World::actors()
};

/**
 * A thing in a level as it plays: an item, an enemy, a platform, a
 * mechanism. Placed by its feet: x the middle, y the bottom.
 */
struct Actor {
    ActorType type = ActorType::kItem;
    int object = -1; // its object's number in the level; -1 for one made in play (a shot)
    int x = 0;       // the world's units
    int y = 0;
    int vx = 0; // speed; a platform's or crusher's move this tick, which carries what stands on it
    int vy = 0;
    int halfWidth = 0;
    int height = 0;
    int dir = 1;    // facing: -1 left, 1 right
    int state = 0;  // an enemy's EnemyState; an item's ItemState; a plate's 1 while it holds its target; a platform's
                    // or wanderer's tile last turned at, + 1; a word's 1 once a letter is taken out of order; a
                    // trigger's players in it, bit 1 the first's, 2 the second's; a spawner's 1 once its target is
                    // worked; a crusher's CrusherState; an auto-scroll's ScrollState
    int timer = 0;  // a switch's or plate's ticks left before its target switches back; a secret's left fading; a
                    // game's enemy's ticks to its next hop; a bomb's to blowing up; a blast's left; a box's or device's
                    // left of shaking from a hit, or of a box's breaking; a spawner's to its next enemy; a shake's
                    // left; a crusher's left of waiting
    int health = 1; // an enemy's shots left to stun it; a box's or device's hits left
    int maxHealth = 1; // an enemy's shots to stun, whole; a box's or device's hits
    int points = 0;    // given for stunning an enemy or destroying a device; for taking a bonus letter
    bool boss = false; // an enemy whose health shows as a bar over the play
    int kind = -1;     // an item's ItemKind; a door's or holder's colour (-1 none); a switch's SwitchBy bits; a piece's
                       // quarter of its tile; a game's enemy's type; a collection's 1 to show its count, + 2 a secret;
                       // a shot's weapon, by its place in Project::weapons, -1 the blaster; a bomb's item, by its
                       // place in Project::items; a box's BoxBy bits; a device's DeviceBy bits; a word's 1 for an
                       // extra life; a trigger's 1 to work each time; a shake's strength, in pixels; a flood's 1 for
                       // lava; a crusher's 1 to drop once each time it's worked; a rope's angle from straight down, in
                       // kRopeTurn parts of a turn, positive to the right
    int value = 0;     // an item's points, shots, colour or Ability bit (ItemKind); a shooter's or zapper's interval; a
                       // switch's or plate's ticks; a piece's tile; a game's enemy's ticks to its next dart; 1 for a
                       // level's teleporter worked by touch; a collection's members at the start; a dart's damage, 0
                       // for 1; a door's or holder's item asked for, its place in Project::items + 1, 0 none, past
                       // them all one the game doesn't make; a blast's reach; a box's 1 to stay, empty, once
                       // opened; a device's 1 to harm on touch; a word's bonus; a spawner's enemies to bring, 0 no
                       // end; a shake's ticks; a crusher's speed rising
    int homeX = 0; // where it started, for those that go back; a carried enemy's feet from its boss's, facing right;
                   // a spawner's reach to a player, 0 any; a crusher's lowest feet; an auto-scroll's view's left
                   // (or top, going up or down); where a rope hangs from, across
    int homeY = 0; // a flood's top; a crusher's feet at rest; where a rope hangs from, with homeX
    int dx = 0; // a platform's, shooter's, wanderer's or auto-scroll's way; a game's enemy's step of its pattern, or a
                // carried one's places back to its boss; a box's 1 when its pickup is the actor after it; a
                // spawner's enemies brought; a crusher's ticks waiting up
    int dy = 0; // a platform's, shooter's, wanderer's or auto-scroll's way down; a game's enemy's ticks left of its
                // step, 0 to begin it; a spawner's most alive at once; a flood's way, -1 up; a crusher's ticks waiting
                // down
    int speed = 0;  // a platform's, wanderer's, flood's or auto-scroll's; a zapper's ticks off; a game's enemy's ticks
                    // left stopped by a shot; a weapon's or a boost's item's shots or ticks; a spawner's ticks between;
                    // a crusher's dropping; a rope's swing, in kRopeTurn parts of a turn a tick
    bool on = true; // a switch, a plate pressed, a bridge, a platform moving, a zapper working, a door closed, a
                    // map's entrance not done, a secret not found, a light lit, a darkness dark, an exit hidden, a
                    // collection not done, a box shut, a device working, a word not spelt, a trigger able to work, a
                    // spawner bringing, a flood moving, a crusher going round, an auto-scroll moving
    bool alive = true;
    bool ground = false;
    bool stomp = false;    // an enemy landed on from above on the pogo stick takes it as a shot
    int holds = 0;         // the timed switches and plates holding a target switched; a summoned enemy's summoner's
                           // object + 1, 0 none (it has no id, so nothing holds it)
    bool heldFrom = false; // a target's `on` before the first of them switched it
    std::string id;        // its name, for links
    std::string target;    // the id of what it works; an item's collection; a letter's word
    std::string text;      // a sign's message, an ability's, a blocker's or a collection's; an entrance's, gate's or
                           // wanderer's level; a popup's words in place of its points; an enemy's, box's or device's
                           // collection; a word's letters; a letter's own; a spawner's enemy type
    int areaW = 0;         // an area's: a door's, bridge's, gate's, zapper's, secret's, trigger's, flood's... in tiles
    int areaH = 0;
    std::vector<uint16_t> saved; // a bridge's front tiles, while it's gone; a found secret's tiles that went, each
                                 // plane's in turn; the enemies a piercing shot has hit, by their places in actors()

    /** The space it takes up in the world. */
    Box box() const { return {x - halfWidth, y - height, x + halfWidth, y}; }
};

/**
 * A rope's point `along` units down it from where it hangs, as it swings
 * now (its Actor::value), in the world's units.
 */
void ropePoint(const Actor &rope, int along, int &x, int &y);

/** What the player is doing. */
enum class PlayerState : uint8_t {
    kGround,
    kAir,
    kPogo,
    kPole,
    kHang,  // from a ledge
    kClimb, // up onto a ledge
    kDoor,  // going in at the exit
    kDead,
    kMap,    // walking a world map
    kWarp,   // going by a level's teleporter, for kWarpTicks
    kLadder, // on a ladder or a vine
    kCling,  // to a wall, sliding down it (Tuning::wallCling)
    kRope,   // on a rope, swinging with it: Player::hold
};

/** The player, in the world's units, by the feet. */
struct Player {
    int x = 0;
    int y = 0;
    int vx = 0;
    int vy = 0;
    int dir = 1;
    PlayerState state = PlayerState::kGround;
    int stateTicks = 0;    // in this state
    int jumpTicks = 0;     // left of a jump's (or bounce's) speed kept while it's held
    int coyote = 0;        // left of Tuning::coyote, walked off an edge
    bool stood = false;    // on a floor since placed: one placed in the air has no coyote time
    int jumpBuffer = 0;    // left of Tuning::jumpBuffer, jump pressed in the air
    int shootTicks = 0;    // left of showing the shot
    int shootDir = 0;      // -1 up, 0 ahead, 1 down
    int cooldown = 0;      // before the next shot
    int walkTicks = 0;     // walking, for the frames
    int lookTicks = 0;     // up held (negative) or down held
    int look = 0;          // how far the view is moved for it, in pixels
    int platform = -1;     // the actor stood on, or bounced off on the pogo stick this tick
    bool stomping = false; // coming down on the pogo stick this tick, whether or not it bounced off the floor
    int stompFrom = 0;     // the feet before that fall
    int dropped = -1;      // the platform dropped through, no floor until the player is clear of it
    int noGrab = 0;        // ticks before a ledge or a pole can be caught again
    int safeTicks = 0;     // left of kRespawnSafeTicks; on a map, out of its wanderers' reach
    int ledgeX = 0;        // where it ends up, climbing onto a ledge
    int ledgeY = 0;
    int fromX = 0; // where it hung from, climbing
    int fromY = 0;
    bool fell = false;  // out of the level, dying
    bool water = false; // the middle of the body in a water tile
    int mapDx = 0;      // facing on the map
    int mapDy = 1;
    bool out = false; // two players: fallen while the other plays on, and not back yet
    int warpX = 0;    // where a teleporter puts them, half way through kWarp
    int warpY = 0;
    int teleporter = -1; // the teleporter worked by touch they're on, by its place in actors(): left before it works
    int health = 0;      // in a game with health, what's left; 0 in one without
    int knock = 0;       // ticks left of being thrown back by a hit, steering nothing, while in the air
    int boost = 0;       // the Boost had, kBoostNone for none
    int boostTicks = 0;  // and its ticks left
    int kick = 0;        // ticks left of a jump off a wall, in which the air's steering is the jump's
    int hold = -1;       // the rope held, by its place in actors(); -1 for none
    int holdAt = 0;      // how far down it from where it hangs the hands are, in units

    /** The space it takes up in the world. */
    Box box() const;
};

/** What the player carries from level to level; with two players, what they share. */
struct Carried {
    int64_t score = 0;
    int64_t nextLife = 0; // the score that gives the next life
    int lives = 3;
    int ammo = 5;
    int drops = 0;
    int goals = 0;
    int abilities = kAllAbilities;             // Ability bits
    int healthUps = 0;                         // the more health Health Ups have given, by healthAt
    int weapons = 0;                           // the game's weapons had, bits by their places in Project::weapons
    std::array<int, kMaxWeapons> weaponAmmo{}; // each one's shots
    std::array<int, 2> weapon = {-1, -1};      // each player's in hand, by its place; -1 the blaster
    std::array<int, kMaxItems> items{};        // how many of each of the game's items, by its place in Project::items
    std::array<int, 2> item = {-1, -1};        // each player's chosen to use, by its place; -1 none

    /** Equal when every field is. */
    bool operator==(const Carried &) const = default;
};

/** What a level's end gives as a bonus, and what it's for. */
struct Tally {
    int seconds = 0; // taken over it, whole
    int par = 0;     // the level's; 0 for none
    int64_t timeBonus = 0;
    int secrets = 0; // secret areas in it
    int secretsFound = 0;
    int64_t secretBonus = 0;
    int items = 0; // items in it at the start
    int itemsTaken = 0;
    int64_t itemsBonus = 0;
    bool itemsShown = false; // the game gives a bonus for every item, and the level has some

    /** All the bonus together. */
    int64_t total() const { return timeBonus + secretBonus + itemsBonus; }
    /** Whether the level has anything to tally: a par, a secret, or items with a bonus for all. */
    bool shown() const { return par > 0 || secrets > 0 || itemsShown; }
};

/** The player's controls, as the game reads them each tick. */
struct Controls {
    bool left = false;
    bool right = false;
    bool up = false;
    bool down = false;
    bool jump = false;
    bool pogo = false;
    bool shoot = false;
    bool weapon = false;   // to the next weapon had, in a game with weapons
    bool item = false;     // uses the item chosen, in a game with items
    bool nextItem = false; // chooses the next item carried
};

/**
 * The maker's debug keys' powers over the players (front-end.md#debug-keys):
 * none in a world just made, nor in what saveState writes.
 */
struct Powers {
    bool god = false; // nothing kills: hazards, enemies, darts, zappers, water; a fall out of the level puts them back
    bool noClip = false; // in a level, flying through everything, gravity off: the controls' four ways move them

    /** Equal when every field is. */
    bool operator==(const Powers &) const = default;
};

/** How a level's play has ended, if it has. */
enum class Outcome {
    kPlaying,
    kExited, // by its exit door
    kDied,   // the player lost a life
    kEnter,  // a map's entrance taken: enterLevel() says which level
};

/**
 * A level or world map, playing: its tiles as they are now, the things
 * in it, the player. Copied whole for a checkpoint. Moves on a tick at a
 * time, the same for the same controls (docs/engines/platformer/systems/physics.md).
 */
class World {
public:
    /**
     * A level starting: its objects placed (those for the difficulty),
     * the player at its start.
     * @param file The level's file, naming its goal items in `taken`.
     * @param taken Goal items collected already, which aren't placed again.
     * @param done Levels finished, for a map's entrances and gates.
     * @param players 1, or 2 for two playing together; a map always has one, whom either steers.
     */
    World(const Level &level, const std::string &file, const TileSet &tiles, const Project &project, int skill,
          const Carried &carried, const std::set<std::string> &taken = {}, const std::set<std::string> &done = {},
          int players = 1);

    /** Moves the world on one tick. */
    void tick(const Controls &in);
    /**
     * The same with two players, each with their controls: the first moved
     * first. With one player, theirs are the two together.
     */
    void tick(const Controls &one, const Controls &two);

    /**
     * What has changed since the level began, as lines of text for a saved
     * game's [level state] (docs/engines/platformer/formats/sav.md): the
     * tiles, the things in it and the player, what's carried, the clock and
     * the random numbers' place. Taken back by loadState, it plays on the same.
     */
    std::vector<std::string> saveState() const;
    /**
     * Puts back what saveState wrote, on a world just made from the same
     * level, skill and project.
     * @return false when the lines are for another level (or the level has
     *     been changed since), or can't be read; the world is then as it was.
     */
    bool loadState(const std::vector<std::string> &lines);

    /** The level as it is now: its tiles opened, bridged and cleared. */
    const Level &level() const { return _level; }
    /** Its file's name. */
    const std::string &file() const { return _file; }
    /** The game it's of. */
    const Project &project() const { return *_project; }
    /** The things in it, the player apart; those no longer there aren't `alive`. */
    const std::vector<Actor> &actors() const { return _actors; }
    /** How many play: 1, or 2 in a level of a two-player game. */
    int players() const { return _count; }
    /** A player, the first or the second. */
    ///@{
    const Player &player(int which = 0) const { return _players[size_t(which)]; }
    Player &player(int which = 0) { return _players[size_t(which)]; }
    ///@}
    /** Whether a player is in the level and not falling: not out, not dead. */
    bool standing(int which) const;
    /** The player the view keeps to when the two can't both be in it: the first, unless they're down. */
    int leader() const;
    /** The player an enemy goes for, 0 or 1: the nearer of those standing, the first on a tie. */
    int targetOf(const Actor &a) const;
    /** Two players: lives lost by one falling while the other played on, since the level began. */
    int lost() const { return _lost; }
    /** Two players: how long they've been too far apart, in ticks. */
    int apart() const { return _apart; }
    /** What the player carries. */
    ///@{
    const Carried &carried() const { return _carried; }
    Carried &carried() { return _carried; }
    ///@}
    /** Key gems held, by colour. */
    const std::array<int, 4> &keys() const { return _keys; }
    /** Goal items collected, as "<file>#<x>,<y>", by the goal's tile. */
    const std::set<std::string> &taken() const { return _taken; }
    /** Ticks since it began. */
    uint64_t ticks() const { return _ticks; }
    /** Whether it's a world map. */
    bool isMap() const { return _level.kind == LevelKind::kMap; }
    /** The difficulty it's played at, a Skill. */
    int skill() const { return _skill; }

    /** How it has ended, if it has. */
    Outcome outcome() const { return _outcome; }
    /** The level a map's entrance leads to, after Outcome::kEnter. */
    const std::string &enterLevel() const { return _enter; }
    /** The Exit Door the player went in at, by its place in the level's objects; -1 before one is. */
    int exitObject() const { return _exitObject; }
    /** The entrance the player stands on, walking a map; null for none. */
    const Actor *entranceHere() const;
    /**
     * Puts the player on the tile of the object named `id`, as placePlayer
     * does: where an exit says to arrive on a map. @return Whether there's one.
     */
    bool placeAt(const std::string &id);
    /** Takes back an Outcome::kEnter, the player left on the entrance. */
    void cancelEnter();
    /** A sign's message read, for the front end to show; empty when none. Taking it clears it. */
    std::string takeMessage();
    /** The sounds made since the last call. */
    std::vector<Sfx> takeSounds();
    /** Whether a checkpoint was touched since the last call: the world is then worth copying. */
    bool takeCheckpoint();
    /** Whether a teleporter moved the players this tick: a view following them goes straight there. */
    bool warpedNow() const;
    /** Whether the level is dark now: it has a `dark`, and no Darkness in it is switched off. */
    bool dark() const;
    /**
     * Whether it's a map with wanderers: its state is then saved with the
     * game, and the player put on it is out of their reach a moment.
     */
    bool wanderers() const;
    /** The debug keys' powers, from the next tick on; the front end sets them, a copy keeps them. */
    ///@{
    const Powers &powers() const { return _powers; }
    void setPowers(const Powers &powers) { _powers = powers; }
    ///@}
    /** A key gem of each colour held, at least: the debug keys' and the cheats' supplies. */
    void giveKeys();
    /**
     * Whether a player's body is in a tile solid on every side, a crusher or
     * a crate: there, No-Clip turned off would leave them stuck, so the debug
     * key keeps it on.
     */
    bool inWall(int which) const;
    /** Whether the player can do it, by the Ability bits carried. */
    bool can(int ability) const { return (_carried.abilities & ability) != 0; }
    /** A player's health when full (healthAt), by the Health Ups carried; 0 in a game without health. */
    int fullHealth() const { return healthAt(*_project, _skill, _carried.healthUps); }
    /** A player's weapon in hand, by its place in Project::weapons; null for the blaster. */
    const Weapon *weaponOf(int which) const;
    /** Shots left for a player's weapon in hand; -1 for one that never runs out. */
    int shotsOf(int which) const;
    /**
     * Gives every weapon of the game, as many of each item as can be carried,
     * and a player's health back: the cheats' and debug keys' supplies.
     */
    void giveWeapons();
    /** A player's item chosen to use, by its place in Project::items; null for none. */
    const ItemType *itemOf(int which) const;

    /** Puts the players at (x, y), standing (or walking the map), as at the level's start. */
    void placePlayer(int x, int y);
    /**
     * Puts the players back at the last checkpoint touched, or the start,
     * playing again, and for kRespawnSafeTicks out of reach of enemies,
     * darts and zapper beams.
     */
    void respawn();
    /** Starts the player somewhere else, and back there after losing a life: the editor's "try from here". */
    void startAt(int x, int y);
    /** The player's start: the first start object's feet, else the top left. */
    void startPosition(int &x, int &y) const;
    /** What the level's end gives: time, secrets found and items collected, with their bonuses. */
    Tally tally() const;
    /** Adds the tally's bonus to the score, extra lives with it, once; for a level left by its exit. */
    void awardBonus();
    /**
     * A Bonus Word's letters, each true once its letter is taken; one the
     * difficulty leaves out of the level is never taken.
     */
    std::vector<bool> lettersTaken(const Actor &word) const;
    /** The enemy, or device, whose health shows as a bar, inside `view` and not stunned or destroyed; null for none. */
    const Actor *bossIn(const Box &view) const;

    /**
     * How far the view shakes now, in pixels: the strongest Screen Shake
     * going, easing off over its last ticks; 0 for none. Only what's drawn
     * shakes, never the play.
     */
    int shake() const;
    /**
     * The part of the level an Auto-Scroll going keeps the players in, in
     * units, the whole level's height (or width) across its way; false when
     * none is going.
     * @param across Set to whether it moves across, left or right.
     */
    bool scrollView(Box &view, bool &across) const;
    /** Whether a level's point is under the top of a Rising Liquid: kWater, kHazard for lava, else kNone. */
    TileKind liquidAt(int x, int y) const;

    /** Whether a zapper's beam is on now. */
    bool zapperLit(const Actor &a) const;
    /** A zapper's beam: the part of its area that kills. */
    static Box beamBox(const Actor &a);

    /** The front tile's info at a tile: outside the level, a wall at the sides (and all round a map). */
    const TileInfo &tileAt(int tx, int ty) const;
    /**
     * The highest floor between heights `from` and `to` under a thing at
     * `x`, `halfWidth` either side, in units. On a slope only the tile
     * under the middle counts, so that the feet follow it.
     * @param platform Where to say which platform it is, if platforms count.
     * @param skip A platform that doesn't count, by its number in actors(); -1 for none.
     * @return -1 when there's none.
     */
    int floorBetween(int x, int halfWidth, int from, int to, int *platform = nullptr, int skip = -1) const;
    /**
     * Moves a thing across by `dx`, stopping it at the first wall.
     * @param margin How much of its bottom walls don't stop, so that it
     *     walks up slopes onto the ground beside them.
     * @return Whether it met a wall.
     */
    bool moveAcross(int &x, int y, int halfWidth, int height, int dx, int margin) const;
    /** Moves a thing up by -`dy`, stopping it at the first ceiling. @return Whether it met one. */
    bool moveUp(int x, int &y, int halfWidth, int height, int dy) const;

private:
    // The player: player.cpp.
    void tickPlayer(const Controls &given);
    void tickGround(const Controls &in, int want);
    void startJump(int want);
    void tickAir(const Controls &in, int want);
    void tickPole(const Controls &in, int want);
    void tickHang(const Controls &in, int want);
    void tickClimb();
    void tickDead();
    void tickMap(const Controls &in);
    void tickWarp();
    void flyThrough(const Controls &in, int want);
    void godFall();
    int padUnder(const Player &p) const;
    const Actor *teleportTarget(const Actor &from) const;
    void startWarp(const Actor &to);
    bool tryGrabPole(bool below);
    bool tryGrabClimb(bool below);
    bool holdsClimb(int x, int y, TileKind kind) const;
    void tickLadder(const Controls &in, int want);
    bool canCling(int wall) const;
    void tickCling(const Controls &in, int want);
    bool tryGrabRope();
    void tickRope(const Controls &in, int want);
    void leaveRope(Player &p);
    bool pushCrate(int dir);
    bool tryGrabLedge(int want, int oldTop);
    bool onLedgeTile() const;
    TileKind groundKind() const;
    bool inWater() const;
    bool breakUnder(int floor);
    void shoot(const Controls &in, bool canShootDown);
    bool wantsShot(const Controls &in) const;
    void nextWeapon();
    void nextItem(int which);
    void useItem();
    void throwBomb(int item);
    void chooseItems();
    bool spendCard(int item);
    void kill();
    void harm(int damage, int fromX);
    int walkSpeed() const;
    int jumpSpeed() const;
    int boostOf(const Player &p) const { return p.boostTicks > 0 ? p.boost : kBoostNone; }
    bool pointsBoosted() const;
    void touch(const Controls &in);
    bool pressUp();
    void mapAction();
    void fallen();
    void comeBack(int x, int y);
    void keepTogether();
    bool pressed(bool now, bool was) const { return now && !was; }
    // The player being moved, and their controls last tick.
    Player &me() { return _players[size_t(_who)]; }
    const Player &me() const { return _players[size_t(_who)]; }
    const Controls &was() const { return _was[size_t(_who)]; }
    const Player &target(const Actor &a) const { return _players[size_t(targetOf(a))]; }

    // What's in the level: actors.cpp.
    void spawn(const LevelObject &object, int index, const std::set<std::string> &done);
    void tickActor(size_t index);
    void tickEnemy(Actor &a);
    void tickGameEnemy(Actor &a, const EnemyType &type);
    void tickPattern(Actor &a, const EnemyType &type, const std::vector<PatternStep> &steps);
    void beginStep(Actor &a, const EnemyType &type, const PatternStep &step);
    void moveAsType(Actor &a, const EnemyType &type, const Player &p);
    void shootAsType(Actor &a, const EnemyType &type, const Player &p);
    void fireSpread(Actor &a, const EnemyType &type, int darts);
    void summon(const Actor &a, const std::string &type);
    void tickCarried(Actor &a, const EnemyType &type);
    void enterPhase(Actor &a, const EnemyType &type);
    Actor makeEnemy(int kind, int x, int y, int dir) const;
    // Puts what the last actor, an enemy of the type, carries straight after it.
    void attach(const EnemyType &type);
    bool guarded(const Actor &boss) const;
    bool onWeakSpot(const Actor &e, const Box &hit) const;
    Actor *carriedHit(const Actor &boss, const Box &hit);
    // The parts enemies are made of: the engine's own and the game's types alike.
    void hopPart(Actor &a, int up, int upRandom, int every, int everyRandom, bool face);
    void flyPart(Actor &a, int speed, int follow, int period, int wave);
    void chargePart(Actor &a, int speed, bool turnAtEdges, int sight, int chargeSpeed, int chargeTicks);
    void dropPart(Actor &a, int across, int down, int wait, int climb);
    const EnemyType *gameEnemy(const Actor &a) const;
    void tickPlatform(Actor &a, int index);
    void tickWanderer(Actor &a);
    bool pathOpen(int tx, int ty) const;
    bool meetWanderers();
    void stopAtBlockers(Player &p, int fromX, int fromY);
    void tickShot(Actor &a);
    void tickBomb(Actor &a);
    void blowUp(Actor &a);
    bool walk(Actor &a, int speed, bool turnAtEdges) const;
    void fall(Actor &a) const;
    bool hitEnemy(Actor &a, const Box *hit = nullptr, int damage = 1);
    void hitShot(Actor &a);
    void beaten(const Actor &enemy);
    void breakTile(int tx, int ty);
    void findSecret(Actor &a);
    void carry(Actor &a) const;
    void carryPlayer(Player &p, const Actor &a, int dx) const;
    int enemySpeed(int speed) const;
    bool enemyFalls(const Actor &a) const;
    bool enemyInWater(const Actor &a) const;
    int enemyUp(const Actor &a, int speed) const;
    void collect(Actor &a);
    void takeLetter(const Actor &letter);
    bool inSet(const Actor &a, const std::string &set) const;
    void countSet(const std::string &set, int x, int y);
    void finishSet(Actor &counter, bool quietly);
    // Item boxes and devices: boxes.cpp.
    void placeBlocks();
    Actor *boxAt(int tx, int ty);
    bool hitBox(Actor &box, int by, int damage = 1);
    void openBox(Actor &box);
    bool bumpBox(int row, int by);
    void hitDevice(Actor &device, int damage);
    // Scripted events: events.cpp.
    void tickTrigger(Actor &a);
    void tickSpawner(size_t index);
    void tickFlood(Actor &a);
    void tickCrusher(Actor &a, int index);
    void tickScroll(Actor &a);
    // Crates and ropes: climbing.cpp.
    void tickCrate(Actor &a, int index);
    bool moveCrate(Actor &a, int index, int dx);
    void tickRopeActor(Actor &a, int index);
    bool ropeClear(const Actor &rope, int angle, int index) const;
    int headUnder(const Actor &a, int to) const;
    void liftCrate(Actor &a, int index, int dy);
    void startScroll(Actor &a);
    void holdInView();
    void workEvent(Actor &a);
    void releaseEvent(Actor &a);
    int crushStep(const Actor &a, int step) const;
    void crushPlayers(const Actor &a, const Box &now, int step, int index);
    void crushEnemies(const Actor &a, const Box &now, int step);
    void squash(int which);
    void crushed(Actor &e);
    bool lavaIn(const Box &hurt) const;
    bool crusherIn(const Box &box) const;
    void addScore(int points, int x, int y);
    void popup(const std::string &words, int x, int y);
    void addPoints(int64_t points);
    void addLife(int64_t count = 1);
    void work(const std::string &target);
    void hold(const std::string &target);
    void release(const std::string &target);
    void workSwitch(Actor &a);
    void tickSwitch(Actor &a);
    void tickPlate(Actor &a);
    bool standsOn(const Actor &plate) const;
    bool wouldTrap(const std::string &target);
    void tickTime(int left);
    void setBridge(Actor &a, bool on);
    void openArea(Actor &a);
    void fireDart(const Actor &shooter, int dx, int dy, int speed, int damage = 1);
    Actor *findById(const std::string &id);
    void add(const Actor &a) { _spawned.push_back(a); }
    void sound(Sfx sfx) { _sounds.push_back(sfx); }
    uint32_t below(uint32_t n);
    uint64_t fingerprint() const;

    // The level's tiles and things as it began, shared by its copies: what saveState tells the changes from.
    struct Start {
        std::array<std::vector<uint16_t>, kPlanes> planes;
        std::vector<Actor> actors;
    };

    Level _level;
    std::string _file;
    const TileSet *_tiles;
    const Project *_project;
    int _skill;
    Carried _carried;
    std::array<int, 4> _keys{};
    std::set<std::string> _taken;
    std::vector<Actor> _actors;
    std::vector<Actor> _spawned;  // made this tick, added at its end
    std::vector<int> _platforms;  // where in _actors the platforms are, for the floors they make
    std::vector<int8_t> _arrows;  // each tile's arrow: 1 + (dx + 1) + 3 * (dy + 1); 0 for none
    std::vector<uint8_t> _blocks; // each tile's 1 while a box makes it solid; empty in a level without boxes
    std::vector<int> _solids;     // where in _actors the crushers and crates are, solid on every side
    std::vector<int> _crates;     // and the crates, pushed
    std::vector<int> _ropes;      // and the ropes, taken hold of
    std::vector<int> _floods;     // and the Rising Liquids, for what's in them
    std::vector<int> _scrolls;    // and the Auto-Scrolls, for who's kept in their view
    std::array<Player, 2> _players;
    std::array<Controls, 2> _was; // last tick's, for what's newly pressed
    int _count = 1;
    int _who = 0; // the player tickPlayer is moving
    int _lost = 0;
    int _apart = 0;
    std::mt19937 _random;
    uint64_t _ticks = 0;
    Outcome _outcome = Outcome::kPlaying;
    std::string _enter;
    int _exitObject = -1;
    std::string _message;
    std::vector<Sfx> _sounds;
    bool _checkpoint = false;
    bool _bonusGiven = false;
    int _items = 0; // in the level at its start
    int _itemsTaken = 0;
    int _secrets = 0;
    int _secretsFound = 0;
    int _respawnX = 0;
    int _respawnY = 0;
    std::shared_ptr<const Start> _start;
    Powers _powers;
    // Each of the game's enemy types' patterns as read, by its place in Project::enemies.
    std::vector<std::vector<PatternStep>> _patterns;
};

} // namespace reluva::platformer
