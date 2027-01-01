// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/textures.h"
#include "engines/strata/game/script.h"
#include "engines/strata/game/things.h"
#include "engines/strata/world/level.h"
#include "engines/strata/world/specials.h"

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva {
class Serializer;
} // namespace reluva

namespace reluva::strata {

/** Game ticks a second: everything in play moves by these. */
constexpr int kTicRate = 60;

/**
 * How fast a special's mover goes, in map units a tick (a scroll, in
 * texels): its own speed, else its action's; 0 for an action that moves
 * nothing.
 */
float specialSpeed(const Special &s);
/** How long a special's door stays open or lift down, in ticks: its own wait, else its action's; 0 for others. */
int specialWait(const Special &s);

/** The skills, from easiest. */
enum Skill { kTrainee, kEasy, kStandard, kHardened, kRelentless, kMerciless, kSkills };

/** A skill's name in the menus. */
const char *skillName(int skill);
/** The thingflag skill bit a thing needs to be in a map played at `skill`. */
uint32_t skillFlag(int skill);
/** Whether `skill` gives twice the ammunition that's found. */
bool doublesAmmo(int skill);

/** The most players one map is played by. */
constexpr int kMaxPlayers = 4;

/** How a map is played: by one player, by several together, or by several against each other. */
enum class PlayMode : uint8_t { kSingle, kCoop, kDeathmatch };

/** The rules of a game of several players (docs/engines/strata/systems/gameplay.md#several-players). */
struct GameRules {
    PlayMode mode = PlayMode::kSingle;
    int players = 1;      // 1 to kMaxPlayers; 1 for kSingle
    bool monsters = true; // a deathmatch's: the map's monsters there too
    int fragLimit = 0;    // a deathmatch ends when a player has this many frags; 0 for none
    int timeLimit = 0;    // minutes a deathmatch lasts; 0 for no end but the exit
    bool classic = false; // one player's: a death costs a life and starts the map with nothing, the score shown

    bool operator==(const GameRules &) const = default;
};

/** The type of player `player`'s start (0 to kMaxPlayers - 1) in maps: player1 to player4. */
std::string playerStartType(int player);
/** A player's name in messages and on screen: Player 1 to Player 4. */
std::string playerName(int player);
/** The type of a deathmatch start in maps. */
constexpr const char *kDeathmatchStart = "dm_start";
/** Whether `type` is a thing play reads as a place: a player's start, a deathmatch start or a teleport destination. */
bool isPlaceType(std::string_view type);

/** Strata's own random numbers: a generator for random:: whose state goes in saves. */
struct Rng {
    uint32_t state = 0x2545f491;
    static constexpr uint32_t min() { return 0; }
    static constexpr uint32_t max() { return 0xffffffffu; }
    uint32_t operator()() {
        // xorshift32: small enough to save as one number.
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
};

/** What the player does in one tick, from the keys, mouse and pad. */
struct TickInput {
    float forward = 0; // -1 (back) to 1, at running speed when `run`
    float strafe = 0;  // -1 (left) to 1
    float turn = 0;    // radians, counter-clockwise
    float look = 0;    // pitch, in heights of the picture, up positive
    bool run = false;
    bool fire = false;
    bool use = false; // held; acts as it's pressed
    bool jump = false;
    bool crouch = false;  // held: crouched as long as it is, and there's room to stand again when it isn't
    int weapon = -1;      // a weapon slot chosen, -1 for none
    int cycle = 0;        // -1 the weapon before, 1 the weapon after
    bool centre = false;  // the view level again
    bool useItem = false; // the pack's chosen item used, as it's pressed
    int itemCycle = 0;    // -1 the item before in the pack, 1 the item after
};

/** Some of one kind of thing in a player's pack (ThingDef::carried). */
struct Carried {
    int def = 0; // in the ThingCatalog
    int count = 0;
    bool operator==(const Carried &) const = default;
};

/** Carried, by the thing's name, as it goes from map to map and into saves. */
struct PackItem {
    std::string type;
    int count = 0;
    bool operator==(const PackItem &) const = default;
};

/** Bits of Actor::flags. */
namespace actorflag {
constexpr uint32_t kRemoved = 1 << 0; // a free slot
constexpr uint32_t kCorpse = 1 << 1;  // dead: no longer solid or shootable
constexpr uint32_t kAmbush = 1 << 2;  // deaf until it sees the player
constexpr uint32_t kDropped = 1 << 3; // left by a monster: worth half
constexpr uint32_t kJustHit = 1 << 4; // attack back as soon as it can
constexpr uint32_t kOnFloor = 1 << 5; // standing (not falling or jumping)
constexpr uint32_t kCountedKill = 1 << 6;
constexpr uint32_t kCountedItem = 1 << 7;
constexpr uint32_t kJustAttacked = 1 << 8; // a monster moves before it attacks again
constexpr uint32_t kHelped = 1 << 9;       // a character a player has talked to: counted helped, once
constexpr uint32_t kCrouched = 1 << 10;    // a player crouching: rules::kCrouchHeight high
} // namespace actorflag

/** A thing in play: the player, a monster, an item, a projectile. */
struct Actor {
    int def = 0; // in the ThingCatalog
    int state = 0;
    int tics = 0;
    Vec2 pos;
    Vec2 prevPos; // last tick's, to draw between ticks
    Vec2 vel;     // map units a tick
    float z = 0;  // its feet
    float prevZ = 0;
    float velZ = 0;
    float angle = 0;  // radians
    float floorZ = 0; // the highest floor and lowest ceiling under it
    float ceilZ = 0;
    int sector = kNone;
    int health = 0;
    uint32_t flags = 0;
    int target = kNone; // an actor
    int owner = kNone;  // whoever fired a projectile
    int reaction = 0;   // ticks before a monster may first attack
    int moveDir = 0;    // 0-7, east counter-clockwise; 8 for none
    int moveCount = 0;
    int threshold = 0;    // ticks to keep after a monster that hurt it
    int tag = 0;          // the map thing's
    bool hearing = false; // woken by a noise: going to where it was made (`heard`) until it sees its target
    Vec2 heard;
    Vec2 home;           // where it was put, the map's place for a map thing: a monster comes back there (Merciless)
    float homeAngle = 0; // radians
};

/** A floor or ceiling going up or down. */
struct Mover {
    enum Kind { kDoor, kDoorOpen, kDoorClose, kLift, kFloor, kCrusher, kLiftEndless, kElevator };
    Kind kind = kDoor;
    int sector = kNone;
    bool ceiling = false; // which plane it moves; an elevator's ceiling goes with its floor
    float target = 0;     // where it's going
    float low = 0;        // a door's, lift's or crusher's two ends
    float high = 0;
    float speed = 1;     // map units a tick
    int direction = 1;   // 1 up, -1 down, 0 waiting
    int wait = 0;        // ticks left waiting
    int hold = 0;        // ticks a door waits open or a lift down, each time
    bool paused = false; // an endless lift or crusher stopped, until set off again
    bool done = false;
};

/** A push wall sliding: a free-standing block's corners going back, a step a tick. */
struct Push {
    std::vector<int> corners; // Level::freeBlock's
    Vec2 step;                // map units a tick
    float left = 0;           // map units still to go
};

/** A sound to play: where, and from what (for moving it with the thing). */
struct SoundEvent {
    Sound sound = Sound::kNone;
    Vec2 pos;
    int actor = kNone;  // kNone for the world's (doors, lifts)
    bool local = false; // the player's own: heard as if at the ear
    bool cry = false;   // a monster's voice (sight, pain, death, idle), which its next cry cuts short
};

/** The player's state beside their actor's. */
struct PlayerState {
    int armor = 0;
    int armorClass = 0; // 1 absorbs a third, 2 half
    std::array<int, kAmmoTypes> ammo{};
    std::array<int, kAmmoTypes> maxAmmo{};
    std::array<bool, kWeapons> weapons{};
    std::array<bool, 3> keys{}; // red, blue, yellow
    bool backpack = false;
    int weapon = kPistol;
    int pendingWeapon = -1; // being switched to
    int switchTics = 0;     // lowering then raising
    int cooldown = 0;       // ticks before the weapon fires again
    int flashTics = 0;      // the muzzle flash
    int refire = 0;         // shots held without a break: each a little wilder
    int suitTics = 0;
    int shieldTics = 0;
    int gogglesTics = 0;
    int cloakTics = 0;
    int charge = 0;     // shots in the weapons' own cell (WeaponDef::charge)
    int chargeTics = 0; // ticks towards the next
    bool berserk = false;
    bool scanner = false;
    std::vector<Carried> pack; // in the order picked up, none with a count of 0
    int chosen = 0;            // in the pack: what useItem uses
    int damageFlash = 0;       // a red tint, falling a tick at a time
    int bonusFlash = 0;        // a gold tint
    float viewHeight = 41;     // the eye above the feet
    float bob = 0;             // the view's and weapon's sway
    float bobPhase = 0;
    float pitch = 0;
    // The view as the last tick began, drawn moving on to the current one: never saved.
    float prevAngle = 0; // the actor's
    float prevPitch = 0;
    float prevViewZ = 0;   // World::viewZ()'s
    float floorDamage = 0; // health still to lose to a damaging floor, under 1
    bool useHeld = false;
    bool jumpHeld = false;
    // On a ladder this tick, which holds them up, and in water to the waist: worked out again each tick, so
    // never saved.
    bool climbing = false;
    bool swimming = false;
    int air = 20 * 60; // ticks of breath left under water: rules::kAirTics when full
    int deadTics = 0;
    int attacker = kNone; // the actor who last hurt them: the dead view turns to face them
    // When an actor last hurt them (World::time(), 1 in the first tick: 0 never), and from where it was then:
    // the view's arc points there. Not saved, being only a moment's.
    uint32_t hurtAt = 0;
    Vec2 hurtFrom;
    int kills = 0;
    int items = 0;
    int secrets = 0;
    int helped = 0; // characters talked to first
    int harmed = 0; // characters killed
    int score = 0;
    int lives = 3; // with this one: Classic Rules' game ends when the last is lost
    std::string message;
    int messageTics = 0;
    int terminal = 0;    // a terminal's message shown full-screen, 0 for none
    int speaker = kNone; // the character saying it, kNone for a terminal
    // Each player this one has killed, by number; their own for deaths no other player caused (World::frags()).
    std::array<int, kMaxPlayers> frags{};
    bool viewJumped = false; // for drawing only, as World::viewJumped(): never saved
};

/** The parts of the player's state carried from map to map. */
struct Inventory {
    int health = 100;
    int armor = 0;
    int armorClass = 0;
    std::array<int, kAmmoTypes> ammo{50, 0, 0, 0};
    std::array<int, kAmmoTypes> maxAmmo{200, 50, 300, 50};
    std::array<bool, kWeapons> weapons{true, true, false, false, false, false};
    bool backpack = false;
    int weapon = kPistol;
    int score = 0;
    int lives = 3;
    std::vector<PackItem> pack;
};

/** How a map ended. */
enum class Exit {
    kNone,
    kNormal,
    kSecret,
    kTravel, // to another floor of the episode (travelTo()), the map kept to come back to
};

/**
 * One map in play: its actors, its moving floors and ceilings, its
 * lights, and the rules that move them, a tick at a time
 * (docs/engines/strata/systems/gameplay.md).
 */
class World {
public:
    /**
     * Starts `level` (which it changes as it plays: keep a copy to start
     * it again) at `skill`, with the player carrying `inventory`.
     */
    World(Level &level, const ThingCatalog &catalog, const TextureSet &textures, int skill, const Inventory &inventory,
          uint32_t seed);
    /**
     * Starts `level` for `rules.players` players, player `i` carrying
     * `inventories[i]` (or a new game's, past its end), each at their own
     * start, or near the first player's if the map has none for them.
     */
    World(Level &level, const ThingCatalog &catalog, const TextureSet &textures, int skill, const GameRules &rules,
          const std::vector<Inventory> &inventories, uint32_t seed);

    /** One tick of play, of the first player; any others do nothing. */
    void tick(const TickInput &input);
    /** One tick of play, player `i` doing `inputs[i]`: those past its end do nothing. */
    void tick(const std::vector<TickInput> &inputs);

    /**
     * For the editor's preview: wall `wall`'s special set off as the
     * first player standing in sector `side` would, however it's set off
     * and whatever key it asks for. Only what works sectors or slides a
     * push wall, which show without play; whether it did anything.
     */
    bool preview(int wall, int side);
    /**
     * For the editor's preview: the first special that would move sector
     * `sector` set off, as preview() does: a wall beside it with no tag,
     * used from the sector across, then a wall with its tag, from the
     * wall's front. The wall set off, or kNone; `found` says whether any
     * would move it, though none did now.
     */
    int previewSector(int sector, bool &found);
    /** One tick of only what moves by itself, for the preview: floors, ceilings and push walls. */
    void tickMoving();
    /** Whether a floor, ceiling or push wall is going or waiting to go on: an endless lift or crusher always is. */
    bool moving() const;

    /** The map. */
    ///@{
    Level &level() { return _level; }
    const Level &level() const { return _level; }
    ///@}
    const ThingCatalog &catalog() const { return _catalog; }
    /**
     * The actors: the players first, player `i` at index `i`, then the
     * rest. Removed ones are kept as free slots, so indices hold.
     */
    const std::deque<Actor> &actors() const { return _actors; }
    /** The marks shots and blasts have left on the walls, oldest first, for the view to draw. */
    const std::vector<WallMark> &marks() const { return _marks; }
    /** How many play, and by what rules. */
    ///@{
    int players() const { return int(_players.size()); }
    /** What's wrong with the map's script, which play goes on without: empty when nothing is, or it has none. */
    const std::string &scriptError() const { return _scriptError; }
    /** A script variable's value, 0 for one the script doesn't have. */
    int scriptVariable(std::string_view name) const;
    const GameRules &rules() const { return _rules; }
    ///@}
    /** Whether actor `actor` is a player, and so their index too. */
    bool isPlayer(int actor) const { return actor >= 0 && actor < players(); }
    /** Whether actor `actor` is hard to see, and so to aim at: a shadowy monster, or a player with a cloak on. */
    bool shadowy(int actor) const;
    /** Whether something solid stands where a thing of kind `def` put at `pos` would be. */
    bool placeTaken(int def, Vec2 pos) const;
    /**
     * Adds `points` (fewer if negative, never below 0) to player `player`'s score, with a life more for each
     * rules::kLifeEvery points it passes, up to rules::kMostLives.
     */
    void award(int player, int points);
    /**
     * The biggest cell (WeaponDef::charge) of the weapons player `player` holds.
     * @param rechargeTics if given, set to the quickest of those cells' refills, in ticks a shot; 0 with no cell.
     */
    int cellSize(int player, int *rechargeTics = nullptr) const;
    const Actor &player(int i = 0) const { return _actors[size_t(i)]; }
    const PlayerState &playerState(int i = 0) const { return _players[size_t(i)]; }
    /** A player's frags: the players they've killed, less their deaths no other player caused. */
    int frags(int player) const;
    /** A player's eye height on the map. */
    float viewZ(int player = 0) const;
    /** A sector's floor and ceiling as the last tick began: drawn moving on to the sector's own. */
    ///@{
    float prevFloorZ(int sector) const { return _prevFloorZ[size_t(sector)]; }
    float prevCeilZ(int sector) const { return _prevCeilZ[size_t(sector)]; }
    ///@}
    /**
     * Whether the view jumped since the last tick began (the start, a
     * load, the player put somewhere, a teleport): what drawing moves from
     * is then what is now, with whatever the mouse turned in that tick.
     */
    bool viewJumped(int player = 0) const { return _players[size_t(player)].viewJumped; }
    /** The ticks played. */
    uint32_t time() const { return _time; }
    /**
     * A number for the state play goes on from, to tell whether two worlds
     * played on different machines are still the same: every actor, player,
     * sector's heights, wall and mover, the time and the random state. What
     * only shows (messages, flashes, light, the view between ticks) is left
     * out, so that what one machine alone shows doesn't count.
     */
    uint32_t checksum() const;
    int skill() const { return _skill; }
    /** The totals the players' kills, items and secrets are out of. */
    ///@{
    int totalKills() const { return _totalKills; }
    int totalItems() const { return _totalItems; }
    int totalSecrets() const { return _totalSecrets; }
    /** The characters the map started with, people to help and not to shoot. */
    int totalPeople() const { return _totalPeople; }
    ///@}
    /** How the map ended, kNone while it plays. */
    Exit exit() const { return _exit; }
    /** The floor an Exit::kTravel goes to: its wall's tag, 0 for the player to choose. */
    int travelTo() const { return _travelTo; }
    /** Goes on playing the map after all, as if its exit hadn't been set off: a travel to nowhere, or put off. */
    void stay() { _exit = Exit::kNone; }
    /**
     * A player carries `inventory` from now, as onto a map it was
     * started with: a floor come back to, kept with what was carried then.
     */
    void carry(const Inventory &inventory, int player = 0);
    /**
     * Puts the players at the teleport destination tagged `tag`, facing
     * its way, as a teleport does but with no fog and killing nothing:
     * the first there, the others beside them.
     * @return false, leaving the players where they are, if there's none
     */
    bool arrive(int tag);
    /** Takes Use as held: the press that brought the players here sets nothing off until it's let go. */
    void holdUse();
    /**
     * Whether the player has died and pressed to go on: start the map
     * again. Only alone: with others, a player who dies comes back.
     */
    bool restartRequested() const { return _restart; }
    /** A player's state to carry to the next map. */
    Inventory inventory(int player = 0) const;
    /** The sounds made since the last call, which it clears. */
    std::vector<SoundEvent> takeSounds();
    /** Shows a line of text to every player for a few seconds. */
    void message(const std::string &text);
    /** What the players are called in messages, by player: a network game's names. Shown only, never played. */
    void setNames(std::vector<std::string> names) { _names = std::move(names); }
    /** What player `player` is called: their name, or "Player 2" and the like. */
    std::string nameOf(int player) const;
    /** Puts a player somewhere at once: the editor's test play from its view. */
    void placePlayer(Vec2 pos, float angle, int player = 0);
    /** Cheats, from the console, for the first player: invulnerable, every weapon and key, through walls. */
    ///@{
    bool god = false;
    bool noclip = false;
    void giveAll();
    void killAll();
    void revealMap() { _players[0].scanner = true; }
    ///@}
    /** Monsters wake only on seeing the player, not on hearing shots (for tests). */
    bool deafMonsters = false;
    /** The player's shots aim up or down at a monster in line, whatever the view's pitch. */
    bool autoaim = true;
    /**
     * Flickering and strobing lights held at their full light, for those flashing lights trouble. Only drawing reads
     * a sector's light, so play is the same either way.
     */
    bool steadyLights = false;
    /** How much of the eye's bob viewZ() has, and the weapon's sway, 0 to 1; only the view reads them. */
    float viewBob = 1;

    /** Reads or writes everything a saved game keeps (the map's shapes come from its file). */
    void sync(Serializer &s);

private:
    struct Trace {
        Vec2 pos;
        float z = 0;
        float distance = 0;
        int actor = kNone; // what was hit, or a wall
        int wall = kNone;
        int wallFrom = kNone;  // the sector the wall was hit from
        Vec2 wallAt;           // where on the wall
        bool sky = false;      // went into the sky: no puff
        int shootWall = kNone; // the first wall crossed or hit with a special shooting sets off
        int shootSide = kNone; // the sector it was shot from
    };

    int spawn(int def, Vec2 pos, float z, float angle);
    // Leaves a mark `radius` across on wall `wall`, seen from sector `from`, its middle at `at` and `z`; in an
    // opening, on the part above or below it if the mark reaches it, or none.
    void mark(int wall, int from, Vec2 at, float z, WallMark::Kind kind, float radius);
    // A blast's scorches on the walls within `radius` of it that it can see.
    void scorch(Vec2 at, float z, float radius);
    // Wall `wall` takes `amount` of damage, breaking if that's the last of it; a wall that doesn't break takes none.
    void damageWall(int wall, int amount);
    // The middle of wall `wall`: where a sound it makes comes from.
    Vec2 wallMiddle(int wall) const;
    // The ladder a player at `pos` is holding, facing `forward`, or kNone; `top` is how high it goes, and
    // `away` the way off it.
    int ladderAt(const Actor &player, Vec2 forward, float &top, Vec2 &away) const;
    // How tall it is now: its thing's height, but a crouching player's is less.
    float heightOf(const Actor &a) const;
    // Where a player's shots leave from, by their eye, crouching or not.
    float shotZ(const Actor &player) const;
    void remove(int actor);
    bool setState(int actor, int state);
    void runAct(int actor, Act act);
    void tickActor(int actor);
    // Fills slot `slot` with a new actor of `def`, as spawn() does.
    void initActor(size_t slot, int def, Vec2 pos, float z, float angle);
    void tickPlayer(int player, const TickInput &input);
    // Whether the player fired.
    bool tickWeapon(int player, const TickInput &input);
    void fireWeapon(int player);
    // The player's figure, as others see it: standing, walking, firing, hurt or dying.
    void animatePlayer(int player, bool fired);
    // Whether `state` is in the run of states beginning at `run`.
    bool inRun(int state, int run) const;
    // Puts player `player` at their start, a new actor: their own, a deathmatch start, or beside the first player's.
    void placeAtStart(int player);
    // Brings a dead player back at a start, their body left where it lay, as several players play.
    void respawn(int player);
    // A place for player `player` at or near `at`: at, or the nearest of a few around it with room for them.
    Vec2 roomNear(int player, Vec2 at) const;
    // Kills whatever solid stands where actor `actor` arrives at `at`, as a teleport does.
    void telefrag(int actor, Vec2 at);
    // A line of text for one player.
    void tell(int player, std::string text);
    // What a player's view moves from, made what is now: they were put somewhere.
    void jumpView(int player);
    void tickProjectile(int actor);
    void tickSectors();
    /** Starts every handler of the script for `event` with `arg` that isn't running already: whether it has one. */
    bool fireScript(ScriptEvent event, int arg);
    /** Starts the handlers due every so often, then takes each run of the script on until it waits or ends. */
    void tickScripts();
    /** Takes run `run` on: false once it has ended. */
    bool stepScript(size_t run);
    /**
     * Sets off a special's action on sectors: those tagged `tag`, or with
     * 0 the one `across` the wall, called from sector `from` (an
     * elevator's); `byHand` is a door's opened with no tag, by a player's
     * use, which a monster can't shut on them.
     */
    bool workSectors(const Special &sp, int tag, int across, int from, bool byHand);
    /** Moves what stands on a carrying floor by its scroll, as far as walls and solid things let it. */
    void carryOnFloors();
    void tickMovers();
    // What drawing between ticks moves from, made what is now: as a tick begins, and after a jump (the start,
    // a load, a teleport, the player put somewhere), so the jump isn't drawn as a sweep. It notes a jump for
    // viewJumped(), which tick() takes back for the call it begins with.
    void keepPrevious();

    // Movement.
    bool tryMove(int actor, Vec2 to, bool monster);
    bool positionFits(int actor, Vec2 pos, float &floorZ, float &ceilZ, bool monster) const;
    bool wallBlocks(const Actor &a, const Wall &w, bool monster) const;
    void heightsAt(const Actor &a, Vec2 pos, float &floorZ, float &ceilZ) const;
    void moveActor(int actor);
    void crossWalls(int actor, Vec2 from, Vec2 to);
    void zMovement(int actor);
    bool fitsAfterSectorMove(int sector, bool ceiling, float newHeight, bool crush, bool both = false);

    // Monsters.
    bool lookForPlayer(int actor, bool allAround);
    void guard(int actor);
    void drip(int actor);
    // The living player nearest `actor`, kNone if none is living.
    int nearestPlayer(int actor) const;
    void chase(int actor);
    bool tryWalk(int actor);
    void newChaseDir(int actor);
    /** Whether a monster (flying or not) gets from sector `from` through opening `wall`, as routes have it. */
    bool routePasses(const Wall &w, int from, bool flying) const;
    /** The opening to go through next on the fewest openings from sector `from` to `to`; kNone if none goes. */
    int nextOpening(int from, int to, bool flying);
    /** Where to head for, from `pos`, to go through `wall` from sector `from`: a little way past it. */
    Vec2 throughOpening(int wall, int from, Vec2 pos, float radius) const;
    bool checkMeleeRange(int actor) const;
    bool checkMissileRange(int actor);
    void faceTarget(int actor);
    // A noise made where `emitter` is, heard in each sector `reach` or less away by the way through the openings.
    void noiseAlert(int emitter, float reach);
    void tryOpenDoor(int actor);
    /** Where a floor or ceiling mover set off by `sp` takes sector `s`'s plane. */
    float moverTarget(const Special &sp, int s) const;

    // Combat.
    bool sight(const Actor &from, const Actor &to) const;
    bool sightLine(Vec2 a, float za, Vec2 b, float zb) const;
    Trace trace(int shooter, Vec2 from, float z, float angle, float slope, float range) const;
    float aimSlope(int shooter, float angle, float range, int &victim) const;
    void hitscan(int shooter, float angle, float slope, float range, int damage);
    void damage(int target, int inflictor, int source, int amount);
    void kill(int target, int source);
    // Notes a monster's death that leaves none living with its tag, for fireDeaths().
    void noteDeath(int actor);
    // Sets off the walls whose tagged monsters are all dead, once the tick's moves are done: a death within
    // them, under a crusher, mustn't start a mover midway.
    void fireDeaths();
    void splash(int center, int source, int radius, int amount);
    int fireProjectile(int shooter, const std::string &projectile, float angle, float slope);
    void explodeProjectile(int actor);

    // Specials.
    void useLines(int player);
    // The player takes what they lack of station `station`'s kind, up to its charge.
    void refill(int player, int station);
    bool activate(int wall, int actor, Trigger how, int sideSector);
    // Whether the sector's openings with a special all have a door's, and one does: a door, as the editor
    // makes them.
    bool isDoorSector(int sector) const;
    // The door a door special used from `side` works: the sector across, or the one the user stands in when
    // that's an open door (used from inside, a door works itself, not the room beyond).
    int doorBeyond(int side, int across) const;
    // After sync() has loaded: whether every number used as an index names something there is, and every
    // float is one play can go on with.
    bool loadedInRange() const;
    bool startDoor(int sector, const Special &sp, bool manual);
    bool startMover(const Mover &m);
    bool startLift(int sector, const Special &sp);
    bool startEndlessLift(int sector, const Special &sp);
    /** Pauses the endless lift or crusher moving sector `sector`; whether there was one going. */
    bool pauseMover(int sector, Mover::Kind kind);
    /** Steps from sector `start`, each later one beside the one before with its floor texture. */
    bool buildStairs(int start, const Special &sp);
    /** Sector `sector`'s floor and ceiling together, to floor height `to`. */
    bool startElevator(int sector, const Special &sp, float to);
    bool teleport(int actor, int tag);
    // A push wall used at `wall` from its front: its block slides back, as far as `sp` says or it can go.
    bool startPush(int wall, const Special &sp);
    void tickPushes();
    // Whether a solid actor stands where the block of `corners` is, or so near that it'd overlap.
    bool blockHitsActor(const std::vector<int> &corners) const;
    bool touchesSector(const Actor &a, int sector) const;
    void switchTexture(int wall, int sideSector, bool repeat);
    void touchPickups(int player);
    /** Puts one of `def` in the player's pack: false if it's full, of that kind or of kinds. */
    bool stash(int player, int def);
    /** Uses the chosen item in the player's pack, as picking it up would: kept if it would do nothing. */
    void useItem(int player);
    bool givePickup(int player, const Actor &item);
    // Whether a pickup stays for others when a player takes it: weapons and keys, among several players.
    bool pickupStays(const Actor &item) const;
    void enterSector(int player, int sector);

    void sound(Sound s, int actor);
    /** A monster's voice, as sound() is: its next cuts it short. */
    void cry(Sound s, int actor);
    void soundAt(Sound s, Vec2 pos);
    void bestWeapon(int player);
    bool hasAmmoFor(int player, int weapon) const;

    template<typename Fn>
    void eachTagged(int tag, Fn fn) {
        for (size_t s = 0; s < _level.sectors.size(); ++s)
            if (_level.sectors[s].tag == tag)
                fn(int(s));
    }

    Level &_level;
    const ThingCatalog &_catalog;
    const TextureSet &_textures;
    int _skill;
    Rng _rng;
    uint32_t _time = 0;
    std::vector<WallMark> _marks;
    uint32_t _markCount = 0; // how many marks were ever left: the next one's seed
    GameRules _rules;
    std::vector<std::string> _names; // as setNames says
    std::deque<Actor> _actors;       // a deque, so an Actor & holds while spawning adds more
    std::vector<PlayerState> _players;
    std::vector<Mover> _movers;
    std::vector<Push> _pushes;
    std::vector<int> _floorMover; // by sector: a mover's index, or kNone
    std::vector<int> _ceilMover;
    std::vector<int> _baseLight;  // each sector's light before its effect
    std::vector<int> _dimLight;   // the light its effect falls to
    std::vector<int> _noise;      // by sector: when a noise of the player's was last heard there, time + 1; 0 never
    std::vector<Vec2> _noiseFrom; // and where it was made
    std::vector<int> _noiseBy;    // and which player made it
    // Routes into a sector, by the target's sector and whether flying: each sector's next opening towards it. Made
    // as asked for from the map as it is, and dropped when a mover changes what passes, so never saved.
    std::map<std::pair<int, bool>, std::vector<int>> _routes;
    std::vector<float> _scrollSpeed; // by wall
    std::vector<float> _prevFloorZ;  // by sector, for drawing only: never saved
    std::vector<float> _prevCeilZ;
    struct SwitchBack {
        int wall;
        int sideSector;
        int ticks;
    };
    std::vector<SwitchBack> _switchBacks;
    // A deathmatch's items taken, each to come back where the map has it at a time.
    // A monster killed on Merciless comes back the same way, its body going: `corpse` is that, kNone for an item.
    struct Comeback {
        int def;
        Vec2 pos;
        float angle;
        int tag;
        uint32_t at; // World::time()
        int corpse = kNone;
    };
    std::vector<Comeback> _comebacks;
    std::vector<SoundEvent> _sounds;
    std::vector<int> _deaths; // tags noteDeath() found the last of, empty but within a tick: not saved

    /** A handler of the script going on, perhaps waiting. */
    struct ScriptRun {
        int handler = 0;
        int step = 0; // the next to take
        int wait = 0; // ticks before it is
    };
    Script _script; // compiled from the level's: not saved, but checked by its text's sum
    std::string _scriptError;
    std::vector<int> _variables;  // by the script's
    std::vector<ScriptRun> _runs; // in the order they began
    // Each actor and state whose act is under way: things.ini's states can lead back to one as it begins.
    std::vector<std::pair<int, int>> _beginning;
    std::vector<int> _near;            // scratch for wallsNear
    mutable std::vector<int> _scratch; // the same, for the const traces
    int _teleports = 0;                // counted, so a move that set off a teleport stops there
    int _totalKills = 0;
    int _totalItems = 0;
    int _totalSecrets = 0;
    int _totalPeople = 0;
    Exit _exit = Exit::kNone;
    int _travelTo = 0;
    bool _restart = false;
    int _defPlayer = 0;
    int _defPuff = 0;
    int _defBlood = 0;
    int _defFog = 0;
};

} // namespace reluva::strata
