// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/archive.h"
#include "common/events.h"
#include "common/system.h"
#include "engines/stawayteam/formats/binary_object.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/map.h"
#include "engines/stawayteam/game/particles.h"
#include "engines/stawayteam/game/state_io.h"
#include "engines/stawayteam/game/objectives.h"
#include "engines/stawayteam/game/original_save.h"
#include "engines/stawayteam/game/options.h"
#include "engines/stawayteam/game/team.h"
#include "engines/stawayteam/game/water_warp.h"
#include "engines/stawayteam/game/command.h"
#include "engines/stawayteam/ui/animation.h"
#include "engines/stawayteam/ui/font.h"
#include "engines/stawayteam/ui/game_hud.h"
#include "engines/stawayteam/ui/escape_menu.h"
#include "engines/stawayteam/ui/objectives_window.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva::stawayteam {

/**
 * How a mission's going, the same on each of its maps: its objectives, its
 * Win Action, whether it's over, what's next, and its time
 * (docs/engines/stawayteam/systems/objectives.md).
 */
struct MissionProgress {
    MissionObjectives mission; // keeps its actions alive
    std::vector<Objective> objectives;
    bool won = false;
    bool over = false;
    bool completed = false;
    std::string nextMission;
    std::string overText;
    float time = 0.0f;                   // seconds played
    std::vector<std::string> discover;   // items found, for the next briefing (CDiscoverInventoryNextBriefingAction)
    std::vector<std::string> discovered; // the items found before it, for CIsDiscoveredAction
    std::vector<int> offTeam;            // the officers off the team, on whichever map: off every map's team bar
    std::vector<int> joined;             // those put on the team since it began, in order: at the bar's end
    std::vector<int> banterUsed;         // Rules.txt's banters played, by their places: each plays once a game
};

/** A mission's progress saved, or read back (Reluva's saves): all but its objectives' file. */
void stateOf(StateIo &s, MissionProgress &progress);
/** An officer saved, or read back. */
void stateOf(StateIo &s, TeamMember &member);

/**
 * Officers sent to another of the mission's maps (`CStarTrekRelocateTeamAction`):
 * the map ("Mission 02/02 Security deck.zax"), the part they arrive at, and
 * whether the other players are shown it (this one always is: 0x5caac0).
 * Its officers are those on the map that
 * sent it; the team's on the others go too with `everyMap`, only those
 * chosen with `chosenOnly`, or those in the movement group `group`.
 */
struct Relocation {
    std::string map;
    std::string location;
    std::vector<int> officers;
    bool show = true;
    bool everyMap = false;
    bool chosenOnly = false;
    std::string group;
};

/**
 * The team made anew (`CReplaceTeamAction`, 0x5c74f0): every officer, on
 * every map, taken off it, then those named put back and the first chosen.
 */
struct TeamReplacement {
    std::vector<std::string> names; // the roster's ("Marcus Refelian")
    std::string spawnPoint;         // where one not on the map that sent it is put
    bool deleteOld = false;         // whether those taken off leave no one in their place
};

/**
 * A map seen through the game's view: its ground, the polygons laid on it
 * and its models, the camera scrolled by the keys and the screen's edges
 * (docs/engines/stawayteam/systems/maps.md).
 */
class MapScreen {
public:
    /** An instigator that's enemy `e`: kEnemyInstigator - e (officers are 0 up). */
    static constexpr int kEnemyInstigator = -1000;
    /** A team member's attribute at its whole (0x5e5830). */
    static constexpr float kAttributeWhole = 100.0f;
    /** An instigator that's neither an officer nor an enemy. */
    static constexpr int kNobody = -1;
    /** Hit points for a character whose model gives none (inferred). */
    static constexpr float kDefaultHealth = 100.0f;
    /** Seconds since a character fell, for one that fell before a save. */
    static constexpr float kLongDead = 3600.0f;
    /** Held to a task till told it's done. */
    static constexpr float kHeldForever = 1e9f;
    /**
     * What the player chose that leaves the screen: the main menu, or, as
     * the mission's over, the next mission or this one again on its maps
     * (kRestart); or, from the escape menu, this one again from its
     * beginning (kBeginAgain). kKeyboard opens the keyboard's settings over
     * the map and leaves it running.
     */
    enum class Choice { kNone, kExit, kContinue, kRestart, kBeginAgain, kConfigure, kKeyboard, kSaveGame, kLoadGame };

    /**
     * `map` shown with `rules`' view, `team` on it at its spawn points,
     * walking by `wayPoints`; `data`, `rules` and `options` must outlive it.
     * One of the mission's later maps, `arriving`, has no one on it till
     * they're sent there.
     */
    MapScreen(const Archive &data, const TextObject &rules, GameMap map, GameOptions &options, uint64_t now,
              std::vector<TeamMember> team = {}, WayPoints wayPoints = {}, audio::Mixer *mixer = nullptr,
              bool arriving = false);
    ~MapScreen();

    /** What `ev` does to it at `now` (milliseconds). */
    Choice handleEvent(const Event &ev, audio::Mixer *mixer, uint64_t now);
    /**
     * One of the game's actions (its index in gameActions()) pressed or let
     * go other than by its own binding: by what Game Controls binds it to.
     * @param mods The keyboard's modifiers held (keymod bits).
     */
    void handleAction(size_t action, bool down, uint16_t mods);
    /**
     * Lets go of what's held: the scroll keys, the zoom, a box being
     * dragged. For the window losing the focus or the game paused, when
     * what's let go meanwhile never comes.
     */
    void letGo();
    /** Moves the camera on to `now`, then draws the view. */
    void draw(Surface &screen, uint64_t now);

    /** The map pixel at the view's middle. */
    float cameraX() const { return _cameraX; }
    float cameraY() const { return _cameraY; }
    /** Puts the view's middle at (x, y), kept on the map. */
    void moveCamera(float x, float y);

    /** The ground's cell at (cx, cy), 64 pixels square, as drawn. */
    const image::Image &groundCell(int cx, int cy);

    /** An officer on the map. */
    struct Officer {
        size_t member = 0;                        // in the team
        int spawn = -1;                           // the part they spawned at, or -1
        int standIn = -1;                         // off the team, the part left on the map in their place, or -1
        std::vector<const TextObject *> addedAIs; // AIs given them, their stand-in's if they leave
        float x = 0.0f;                           // where they stand
        float y = 0.0f;
        int settled = 0;            // updates since they were put there (Updates Since Relocate)
        float muzzleForward = 0.0f; // the last weapon fired's offsets, 0 before any (+0x170)
        float muzzleLateral = 0.0f;
        int direction = 0;                             // of their model's 12, 0 facing left
        std::vector<std::pair<float, float>> path;     // where they're walking to, the next first
        float travelled = 0.0f;                        // into their walk's cycle, in pixels
        int move = 0;                                  // walking, running (1) or crouching (2)
        int sprintFrom = -1;                           // sent running with Ctrl: the move they go back to
        bool chosen = false;                           // among those the player has chosen
        audio::SoundHandle hurtLine = audio::kNoSound; // their Damage line said last (+0xec)
        float health = 0.0f;
        float maxHealth = 0.0f;
        const ItemDefinition *weapon = nullptr; // the one they shoot with, if any
        int attacking = -1;                     // the enemy they've been sent to shoot
        float reload = 0.0f;                    // seconds till their weapon shoots again
        float shooting = 0.0f;                  // seconds into their shot's sequence; 0 not shooting
        float dead = -1.0f;                     // seconds since they fell; below 0 alive
        float stunned = 0.0f;                   // seconds of their stun left, till they're up
        float stunTotal = 0.0f;                 // their stun's seconds, falling, lying and getting up
        float stunLength = 0.0f;                // its seconds lying down (Time To Stun)
        bool stunEffect = false;                // their stun shown under the Stun Effect's noise
        float enhanced = 0.0f;                  // seconds their weapons are enhanced for
        std::string discharge = "Shoot1";       // the sequence they're using an item with
        // What their tricorder last said, each officer's own (0x55d410),
        // and how many characters of it are typed out.
        std::string scanText;
        float scanTyped = 0.0f;
        // What they carry: each item's definition and how many uses are
        // left (-1 as many as wanted), as the inventory shows them; the
        // one they've chosen to use.
        struct Held {
            std::string name;
            int count = -1;
            bool stun = false;      // set to stun, one with the phaser's settings
            float energy = 100.0f;  // a charged one's charge, out of 100
            bool on = false;        // a charged one switched on
            float overload = -1.0f; // seconds till an overloaded one goes off; below 0 not overloaded
            float beep = 0.0f;      // seconds till its next beep
        };
        std::vector<Held> items;
        int item = -1;
        // What they've been sent to do with it, walking there first: throw
        // it at a place, or use it on an officer.
        enum class Task { kNone, kThrow, kUseOn, kPlace, kScan, kProcess, kItemProcess, kMeld };
        Task task = Task::kNone;
        float taskX = 0.0f;
        float taskY = 0.0f;
        int taskOfficer = -1;
        int taskPart = -1;                       // what a scan or process is of, or the enemy a meld's with
        const TextObject *taskProcess = nullptr; // the part's process they're going through
        size_t taskStep = 0;                     // its Process Activity they're on
        std::string group;                       // the movement group a CGotoTargetsAI put them in
        int targetStep = -1;                     // the step whose numbered target they chose,
        size_t target = 0;                       // and the part,
        float retarget = 0.0f;                   // and the seconds till it's chosen again
        // The inventory bar's places, an item type's each: which of the
        // place's items it shows (its first, 0, as they come).
        std::vector<int> shown;

        bool present = true;  // on this map, not on another of the mission's
        float opacity = 1.0f; // how much of them shows: a quarter cloaked
        bool cloaked = false; // their cloaking band's on: they fade to a quarter
        float held = 0.0f;    // seconds they're held still (a stasis field's), kHeldForever

        bool alive() const { return dead < 0.0f; }
        /** Fallen, stunned or elsewhere: they can't move, shoot, or be seen as a target. */
        bool down() const { return dead >= 0.0f || stunned > 0.0f || !present; }
    };
    const std::vector<Officer> &officers() const { return _officers; }
    /** The team: each officer's member, by their `member`. */
    const std::vector<TeamMember> &team() const { return _team; }
    /**
     * Another officer: `member`, here at (x, y) if `present`, else on
     * another of the mission's maps; their place among the officers.
     */
    size_t addMember(const TeamMember &member, bool present, float x, float y);
    /** The officer chosen first: whose items the inventory shows; -1 for none. */
    int selected() const { return _selected; }
    /**
     * Carries out a player's command (game/command.h): what their clicks,
     * keys and buttons on the map do.
     * @return false if it did nothing: an item that isn't used there, a
     * click on nothing to act on.
     */
    bool apply(const Command &command);
    /**
     * Carries out a command again, without its sounds: one already heard
     * as it was given, given again over a world from before it.
     */
    bool applyAgain(const Command &command);
    /**
     * Where the commands the player's input makes go: by default they're
     * applied here; `sink` takes them instead (a copy that sends them to
     * the host), nullptr to apply them again.
     */
    void setCommandSink(std::function<void(const Command &)> sink) { _commandSink = std::move(sink); }
    /**
     * How it learns whether another of the mission's maps is open, by the
     * name a `COtherMapAction` gives it; without one, none is.
     */
    void setMapOpen(std::function<bool(const std::string &)> open) { _mapOpen = std::move(open); }
    /**
     * The players: `count` of them, each with their own chosen officers,
     * vision cone and sound cones (the program's CStarTrekNetSaveData, one
     * each), `local` the one at this copy, whose are shown and whose input
     * makes commands. Alone, one player, 0.
     */
    void setPlayers(int count, int local);
    /**
     * A copy that joined a network game: the host decides how the mission
     * ends, so this one doesn't end it by itself (readWorld brings the end),
     * and its voice-overs are the host's, heard as its worlds come.
     */
    void setFollowing(bool following) { _following = following; }
    /**
     * The voice-overs of the next world read are taken as heard: a map
     * opened from the host's world, whose past ones aren't to be heard.
     */
    void hearNoPastSpeech() { _speechHeardAll = true; }
    /**
     * Reads the host's state of the map (state()) over this one, keeping
     * what's this copy's own: the camera and zoom, the local player's
     * chosen officers and vision, the interface, the windows, the keys
     * held and a drag under way, the voice speaking.
     */
    void readWorld(StateIo &s);
    int localPlayer() const { return _localPlayer; }
    /** How a box chooses: those in it, or with Shift adding them, or with Ctrl each one flipped. */
    enum class BoxMode { kReplace, kAdd, kToggle };
    /** Moves everyone on to `now` (the camera, the officers walking). */
    void update(uint64_t now);

    /** Whether the map's camera scripts are still playing. */
    bool scripted() const { return !_scripts.empty(); }
    /** Whether the team has beamed in (or never had to). */
    bool teamShown() const { return _teamShown; }
    /** The words of the info dialog shown; empty if none is. */
    const std::string &dialogText() const { return _dialogText; }
    /** How many of its characters are typed out so far. */
    size_t dialogTyped() const { return std::min(_dialogText.size(), size_t(std::max(0.0f, _dialogTyped))); }

    /** A part's state as the map's triggers change it. */
    struct PartState {
        bool active = true;
        bool visible = true;
        bool deleted = false;
        bool collideable = true; // standing in the way, if it stands full height
    };
    const PartState &partState(size_t part) const { return _partStates[part]; }

    /**
     * A `CScanAreaAI`'s turning, kept as the program keeps it (0x556480,
     * 0x556550): to and fro between its two angles, in degrees from the
     * way it faced as it began.
     */
    struct Scan {
        // What it's set to do: its fields, or a security camera's.
        float start = 0.0f;   // Starting Angle
        float end = 0.0f;     // Ending Angle
        float speed = 0.0f;   // Turning Speed, degrees a second
        float between = 0.0f; // Time Between Turning, seconds
        bool startWaiting = false;
        bool counterclockwise = false; // Start Counterclockwise: to its Starting Angle first
        bool eachTurn = false;         // Execute Each Turn
        bool resetEachBegin = false;
        // Where it's got to.
        float from = 0.0f;                         // Current Start Angle
        float to = 0.0f;                           // Current End Angle
        float complete = 0.0f;                     // Complete Turn Time: seconds for this turn
        float left = 0.0f;                         // Current Turn Time: seconds of it left
        float wait = 0.0f;                         // Current Time To Wait
        bool waiting = false;                      // between turns
        bool back = false;                         // Turning Flag: on the turn back
        float facing = kUnfaced;                   // Starting Facing Angle, radians
        static constexpr float kUnfaced = -999.0f; // never begun
    };

    /** One of the map's characters with an enemy's AI (`CBorgAI`). */
    struct Enemy {
        size_t part = 0; // its part in the map
        const TextObject *ai = nullptr;
        float x = 0.0f; // where it stands
        float y = 0.0f;
        int settled = 0;        // updates since it was put there (Updates Since Relocate)
        float angle = 0.0f;     // which way it faces, as Facing Angle
        std::string state;      // "Patrol", "Alert", "Attack"...
        int target = -1;        // the officer it's after
        int foe = -1;           // or the enemy it's after: one whose category its Valid Targets name
        int foePart = -1;       // or the other character it's after, by its part
        float stateTime = 0.0f; // seconds in its state
        float unseen = 0.0f;    // seconds its target's been out of its sight
        bool walking = false;
        bool running = false;   // walking at its Run's pace and frames
        float travelled = 0.0f; // into its walk's cycle
        // Investigating a noise: where it was heard, the way there, and how
        // long it's looked about since getting there.
        float heardX = 0.0f;
        float heardY = 0.0f;
        // Whom it'll target, by their categories (its Targeting's Valid
        // Targets: Player, Team Member; none for a prisoner).
        std::string validTargets;
        std::vector<size_t> bodiesSeen; // the dead bodies it's looked at, not to again
        float runAway = 0.0f;           // seconds of running away left
        float runRetry = 0.0f;          // seconds till it looks for a spot again; there, below 0
        std::string onceSequence;       // played once and then held (Inactive's shutting down)
        float onceTime = 0.0f;          // seconds into it
        std::string beforeInactive;     // the state it goes back to, activated
        float doTimer = -1.0f;          // DoSomething's repeat timer: seconds till it next acts
        float recharge = 0.0f;          // seconds in Recharge, for its Time To Recharge
        float patrolLeft = -1.0f;       // Patrol's seconds till it goes home to recharge; below 0 never
        int homing = 0;                 // going home: 0 not, 1 to before its spot, 2 onto it, 3 turning
        // Where it started, its home to recharge in (Debug/Start Position,
        // Start FacingAngle).
        float homeX = 0.0f;
        float homeY = 0.0f;
        float homeAngle = 0.0f;
        const TextObject *patrolAI = nullptr; // a CSetPatrolAIAction's, in place of its own
        // Where it last saw its target, to go after them.
        float seenX = 0.0f;
        float seenY = 0.0f;
        bool retreated = false; // it's run to its Retreat AI's place, and holds it
        std::vector<std::pair<float, float>> route;
        float looked = -1.0f; // below 0 not there yet
        float health = 0.0f;
        float maxHealth = 0.0f;
        const ItemDefinition *weapon = nullptr;
        bool stuns = false; // its weapon's set to stun
        float reload = 0.0f;
        float shooting = 0.0f;
        float dead = -1.0f;      // seconds since it fell; below 0 alive
        float stunned = 0.0f;    // seconds of its stun left, till it's up
        float stunTotal = 0.0f;  // its stun's seconds, falling, lying and getting up
        float stunLength = 0.0f; // its seconds lying down (Time To Stun)
        bool stunEffect = false; // its stun shown under the Stun Effect's noise
        bool stunKept = false;   // its Collideable put aside while it lies, to put back
        bool stunLaid = false;   // lying, its Collideable put aside
        float held = 0.0f;       // seconds it's held to a task (a stasis field's, an EM pulse's), kHeldForever
        bool aiDone = false;     // told its AI's done (a CSendAIDoneMessage), for the series running it
        bool aiRemoved = false;  // its CBorgAI taken off by a CRemoveAIAction: it does nothing of itself
        bool unheld = false;     // made one as a script holding the actors played: not held by it
        int decoy = -1;          // the decoy's part it's after, or -1
        float reaction = 0.0f;   // seconds before Got a Target takes a target again, hit by another
        float energy = 100.0f;   // its energy weapon's, out of 100
        // Its CShieldAI, if any: how far it's adapted to each damage type,
        // out of 1, and the type that last hit it (Last Damage Type).
        const TextObject *shield = nullptr;
        std::map<std::string, float> adapted;
        std::string lastDamage;

        bool alive() const { return dead < 0.0f; }
        bool down() const { return dead >= 0.0f || stunned > 0.0f; }
        // Each of its AIs' progress, by the AI.
        struct Progress {
            float time = 0.0f;
            size_t index = 0; // a path's: SIZE_MAX at its end
            std::vector<std::pair<float, float>> points;
            int step = 1; // a path's Order as it now is (kPathOrders' place)
            float from = 0.0f;
            float to = 0.0f;
            bool begun = false;
        };
        std::map<const TextObject *, Progress> progress;
        // Its scans' turning, kept when the AI's begun again.
        std::map<const TextObject *, Scan> scans;
        // Each transition that's run: once, and for whom.
        std::map<const TextObject *, std::pair<bool, int>> transitions;
    };
    const std::vector<Enemy> &enemies() const { return _enemies; }

    /** A security camera: a part with a `CSecurityCameraAI`. */
    struct Camera {
        size_t part = 0;
        const TextObject *ai = nullptr;
        int state = 0;          // Cur State: 0 Scanning, 1 Targeting, 2 Alerting
        float alertLeft = 0.0f; // Cur Alert Time: seconds till it's Alerted
        int officer = -1;       // whom it sees: an officer
        int body = -1;          // or a dead body's part
        Scan scan;              // its Scanning AI's
        bool begun = false;     // its Scanning AI begun as the map began
    };
    const std::vector<Camera> &cameras() const { return _cameras; }
    /**
     * Runs `action` (one of the map's), as a trigger would: `instigator`
     * the officer who set it off (or -1), `trigger` the part whose action
     * it is, `$Trigger` to it (or -1).
     */
    void runAction(const TextObject *action, int instigator = -1, int trigger = -1);

    /** A grenade thrown, flying or lying till it goes off. */
    struct Thrown {
        const ItemDefinition *item = nullptr;
        std::string model;
        float x = 0.0f;
        float y = 0.0f;
        float toX = 0.0f;
        float toY = 0.0f;
        float left = 0.0f; // seconds till it goes off
        int thrower = -1;
        // Its flight: how high it is, and how fast it's going, pixels a
        // second, along the ground and up.
        float z = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float vz = 0.0f;
        bool resting = false;
        int id = 0;           // its instigator is kThrownInstigator less this
        float gravity = 0.0f; // falling by so much a second each second
    };
    const std::vector<Thrown> &thrown() const { return _thrown; }
    /** A thrown thing as an action's instigator: kThrownInstigator less its id. */
    static constexpr int kThrownInstigator = -1000000;
    /** A part an enemy's shot may meet, a decoy: kPartTarget less its part. */
    static constexpr int kPartTarget = -2000000;
    /** A beam shot, from muzzle to target, up off the ground as drawn. */
    /**
     * A beam weapon's shot as it's drawn, the program's CPhaserShot line
     * (docs/engines/stawayteam/systems/maps.md#fighting): from its tail to
     * its head, both along the way from the muzzle.
     */
    struct Beam {
        float x0 = 0.0f; // its tail, on the map
        float y0 = 0.0f;
        float x1 = 0.0f; // its head
        float y1 = 0.0f;
        std::array<uint8_t, 3> outside{};
        std::array<uint8_t, 3> middle{};
        float sx = 0.0f; // the muzzle, and the way from it
        float sy = 0.0f;
        float ux = 0.0f;
        float uy = 0.0f;
        float lift = 0.0f; // how far up the muzzle is
        float tail = 0.0f; // how far out each end is
        float head = 0.0f;
        float reach = 0.0f; // the furthest its head goes
        float left = 0.0f;  // seconds till its tail goes after its head
        int id = 0;
        // Its Starting Flash (the weapon's Shot Flash) on its tail, and its
        // Ending Flash (Hit Flash) on its head once it meets someone, both
        // going round their frames; seconds it's been out.
        std::string shotFlash;
        std::string hitFlash;
        bool hit = false;
        float time = 0.0f;
    };
    const std::vector<Beam> &beams() const { return _beams; }
    /** A mine put down: arming, armed, or set off and about to go. */
    struct Mine {
        const ItemDefinition *item = nullptr;
        std::string model;
        float x = 0.0f;
        float y = 0.0f;
        float placed = 0.0f; // seconds since it was put down
        bool setOff = false;
        float fuse = 0.0f; // seconds till it goes, once set off
        int placedBy = -1;
    };
    const std::vector<Mine> &mines() const { return _mines; }
    /** Whether DETONATE was pressed here since asked last, for the mission's other maps. */
    bool takeDetonation() { return std::exchange(_detonation, false); }
    static constexpr float kDetonateDelay = 0.25f; // seconds from DETONATE till they go (0x481c5d)
    /** How long an overload lasts, in seconds: the panel's button gives 10 (0x5350d7). */
    static constexpr float kOverloadTime = 10.0f;
    /** A particle system on a part: one of its AIs (a CGenericParticleSystemAI). */
    struct Emitter {
        size_t part;
        ParticleSystem system;
        const TextObject *ai = nullptr; // the system's
    };
    const std::vector<Emitter> &emitters() const { return _emitters; }
    /** The map as it is now: its parts' categories changed by the game among it. */
    const GameMap &map() const { return _map; }
    /** The enemy taken over by the Psychic Rack, or -1. */
    int melded() const { return _melded; }
    /** The officer holding it, or -1. */
    int melder() const { return _melder; }
    /** Whether the enemy taken over is the one chosen: the clicks are its orders. */
    bool meldChosen() const { return _meldChosen; }
    /** What the chosen officer's tricorder last said, and how much of it's typed out. */
    const std::string &scanText() const;
    /**
     * A hit on enemy `enemy` by `attacker` (an officer, or -1) with
     * `weapon`: stunning it with `stun`, else hurting it.
     */
    void hurtEnemy(size_t enemy, const ItemDefinition &weapon, int attacker, bool stun);
    /** Whether damage type `type` gets past every Borg shield (its Unavoidable damage). */
    bool unavoidable(const std::string &type) const;
    /** A shot at officer `officer` with `weapon`: stunning them with `stun`, else hurting them. */
    void hurtOfficer(size_t officer, const ItemDefinition &weapon, bool stun);
    // Officer `officer`'s line as they're hurt from health `was`.
    void hurtLine(size_t officer, float was);
    /**
     * The difficulty, 1 easy, 2 normal, as the difficulty window has it:
     * what the officers' hurts are multiplied by (0x4a9ac1).
     */
    void setDifficulty(int level) { _difficulty = level; }
    /**
     * What a change to officer `officer`'s health is divided by: their
     * Stamina of 100, times 1.5, and a half (0x4a99a0, 0x4a9b72); 1 without one.
     */
    float staminaFactor(size_t officer) const;
    /**
     * Who a shot from (x0, y0) at (x1, y1) by `shooter` (an officer, or
     * kEnemyInstigator less an enemy) meets first: the first standing
     * character on its line, the one aimed at if no one's before them; an
     * officer's passes the other officers. An instigator: an officer, or
     * kEnemyInstigator less an enemy; kNobody for none.
     */
    int firstInLine(float x0, float y0, float x1, float y1, int shooter) const;
    /**
     * An energy weapon's bolt fired from (x, y) at (tx, ty) by `self` (an
     * officer, or kEnemyInstigator less an enemy): it flies, hitting the
     * first it meets as `attacker` with `weapon` (stunning with `stun`).
     */
    void fireBolt(const ItemDefinition &weapon, float x, float y, float tx, float ty, int self, int attacker,
                  bool stun);
    /** The bolts in flight. */
    size_t boltsFlying() const { return _bolts.size(); }
    /** A shot by `shooter` with `weapon` hitting `who` (as firstInLine gives). */
    void hitWith(int who, const ItemDefinition &weapon, int shooter, bool stun);
    // What officer `officer`'s weapons' damage and range are multiplied by:
    // more while they're enhanced; 1 for anyone else.
    float enhancement(int officer) const;
    /** The enemy standing at (x, y) on the map, alive, or -1. */
    int enemyAt(float x, float y) const;
    // Whether officer `officer`'s shot at (tx, ty) isn't stopped between their
    // feet and the muzzle by another character (map_combat.cpp).
    bool muzzleClear(size_t officer, float tx, float ty) const;
    /**
     * Whether nothing that stands full height is between two points on the
     * map, but part `self`, the one looking.
     */
    bool clearSight(float x0, float y0, float x1, float y1, size_t self = SIZE_MAX) const;
    /**
     * Whether part `part`'s outline (its model's Bounds Poly) at (x, y)
     * meets a part that collides: a wall, a closed door; not a character.
     *
     * @param struck where given, set to the nearest part met.
     */
    bool blockedAt(size_t part, float x, float y, size_t *struck = nullptr) const;
    /** Whether officer `officer` would fit where part `part` stands, of the officers minding only those before `before`. */
    bool spotFree(size_t officer, size_t part, size_t before = SIZE_MAX) const;
    /** As blockedAt, for `shape` at (x, y), any part but `ignore`; a shape of under 3 points as a point. */
    bool shapeBlockedAt(const std::vector<std::pair<float, float>> &shape, size_t ignore, float x, float y,
                        size_t *struck = nullptr) const;
    // Where officer `officer` puts down a mine of `model` sent to (x, y)
    // (map_items.cpp).
    std::pair<float, float> placeFor(size_t officer, const std::string &model, float x, float y);
    // A thrown thing going from (x0, y0) to (x1, y1) on the ground: false if
    // a wall or a collideable polygon's in the way, its velocity turned off
    // it by its model `model`'s bounce (without one, the program's: a
    // bounce of 1), and `struck`, where given, set to its part
    // (map_combat.cpp).
    bool throwPasses(float x0, float y0, float x1, float y1, float &vx, float &vy, size_t *struck = nullptr,
                     const ModelInfo *model = nullptr) const;
    // A move by `instigator` stopped by part `part`: its collide triggers
    // act (map_triggers.cpp). A `particle`'s has no instigator.
    void collided(size_t part, int instigator, bool particle = false);

    /** A noise the team has made, heard by the enemies about it (0x5194e0). */
    struct Noise {
        float x = 0.0f;
        float y = 0.0f;
        float radius = 0.0f;
        float age = 0.0f;  // seconds it's heard for
        float left = 0.0f; // seconds of it left
    };
    const std::vector<Noise> &noises() const { return _noises; }
    /** Makes a noise at (x, y), heard `radius` away for `age` seconds. */
    void makeNoise(float x, float y, float radius, float age);
    /** The noise a footstep of officer `officer` makes, as Rules.txt and their Stealth make it. */
    float footstepNoise(const Officer &o, const Animation::Noise &step) const;
    /**
     * The mission's objectives, those it starts with first, and its Win
     * Action (docs/engines/stawayteam/systems/objectives.md).
     */
    void setObjectives(MissionObjectives objectives);
    const std::vector<Objective> &objectives() const { return _progress->objectives; }
    /** The items found in missions before, for the maps to ask about. */
    void setDiscovered(std::vector<std::string> items) { _progress->discovered = std::move(items); }
    /** The banters of Rules.txt the game's played, by their places (`Banter Used`). */
    void setBanterUsed(std::vector<int> used) { _progress->banterUsed = std::move(used); }
    /** How much of its colour each officer's head has as the map begins, by roster id: as the last mission left it. */
    void setHeadColours(std::map<std::string, float> colours) { _hud->setHeadColours(std::move(colours)); }
    /** How much of its colour each officer's head now has, by roster id. */
    std::map<std::string, float> headColours() const { return _hud->headColours(); }
    /** Whether a screenplay's playing: its lines said one by one (`CAddBanterAction`). */
    bool screenPlaying() const { return _screenPlay.play != nullptr; }
    /** An objective's words, as the lists show them: its line, with its count. */
    std::string objectiveText(const Objective &o) const;
    /** The mission the triggers have said comes next ("Mission 02/Mission 02"); empty if none. */
    const std::string &nextMission() const { return _progress->nextMission; }
    /** Whether the mission's over, and how: the end game window's showing. */
    bool missionOver() const { return _endGame != nullptr; }
    bool missionCompleted() const { return _progress->completed; }
    /** The words the mission ended with. */
    const std::string &missionOverText() const { return _progress->overText; }
    /** The objectives as the lists show them: those shown, primary or not, with their words. */
    std::vector<ObjectiveLine> objectiveLines() const;
    /** How long the mission's been played, in seconds (the game's Mission Time). */
    float missionTime() const { return _progress->time; }
    /** Shares `progress` with the mission's other maps. */
    void shareProgress(std::shared_ptr<MissionProgress> progress) { _progress = std::move(progress); }
    const std::shared_ptr<MissionProgress> &progress() const { return _progress; }
    /** Whether it's the map shown: only that one counts the mission's time. */
    void setActive(bool active) { _active = active; }
    /** The officers its actions have sent to other maps since asked last. */
    std::vector<Relocation> takeRelocations() { return std::exchange(_relocations, {}); }
    /** The team replacements its actions have asked for since asked last. */
    std::vector<TeamReplacement> takeReplacements() { return std::exchange(_replacements, {}); }
    /**
     * Officer `officer` leaves the team where they stand: a part of the map
     * in their place, with the AIs given them, unless `gone`.
     */
    void takeOffTeam(size_t officer, bool gone);
    /**
     * Officer `officer`, off the team, back on it where the part left in
     * their place stands.
     * @return false if there's no such part on this map.
     */
    bool bringBack(size_t officer);
    /** Officer `officer` put on the team: off the list of those off it, and last on the bar. */
    void onTeamAgain(size_t officer);
    /** The officers on the team bar, top to bottom. */
    std::vector<int> barOrder() const;
    /** The officer the roster names `name` (or whose id it is), or -1. */
    int officerNamed(const std::string &name) const;
    /** Its First Load Action counted as run: a map read back from a save. */
    void skipFirstLoad() { _firstLoaded = true; }
    /** An action to run on another of the mission's maps (`COtherMapAction`), by the instigator here. */
    struct OtherMapAction {
        std::string map;                    // as the action names it ("Mission 02/02 Leyte Gulf Bay.zax")
        const TextObject *action = nullptr; // this map's own, living as long as it does
        int instigator = kNobody;
    };
    /** The actions its actions have sent to other maps since asked last. */
    std::vector<OtherMapAction> takeOtherMapActions() { return std::exchange(_otherMapActions, {}); }
    /** The screenplay its actions have started since asked last, not yet begun; nullptr for none. */
    const TextObject *takeScreenPlay() { return std::exchange(_screenPlayNext, nullptr); }
    /**
     * Plays `play`, ending what's in the slot, as if one of its own actions
     * had started it; `finish` runs its Finished Action, on the map that
     * started it.
     */
    void queueScreenPlay(const TextObject *play, std::function<void(const TextObject *)> finish);
    /**
     * The camera script, from a step naming another map ("Mission 02/02
     * Security Deck") as it begins: the steps left, to play there with the
     * map shown; empty for none. Its map's name is `map`.
     */
    std::vector<CameraScript> takeScriptMove(std::string &map);
    /** Plays `steps` before any script of its own, the first's map taken as this one. */
    void playScriptsFirst(std::vector<CameraScript> steps);
    /** The officer the player chose on the team bar who's on another map, once; -1 for none. */
    int takeSwitch() { return std::exchange(_switchTo, -1); }
    /** Officer `officer` arrives here, as `state` left them, at (x, y). */
    void arrive(size_t officer, const Officer &state, float x, float y);
    /**
     * For a map from one of the original's saves: each officer where the
     * map has them, as its CEntityStarTrekTeamMember part of their Team
     * Member Info, that part taken off; the others not here. Its camera
     * scripts don't play again.
     */
    void restoreTeam();
    /**
     * For a map from one of the original's saves, after restoreTeam: what
     * was under way as it was saved, against the game's clock then,
     * `clock` (Simulation Time): the actions waiting in its Action Queue,
     * each series' next action, the touching triggers' occupants and
     * repeats, the enemies' series and limited-time AIs; and the officers
     * chosen, `chosen` holding the Object IDs of their parts, in order.
     */
    void restoreUnderway(double clock, const std::vector<std::string> &chosen);

    /**
     * The map as it stands as the original program saves one: its object
     * with what Reluva keeps of its parts written in, the team on it as
     * parts of their own, and what's under way against the game's clock
     * `clock`. The team's parts name `playersId` and `dataId` (the save's
     * CPlayerListHolder and CStarTrekSaveData) among their listeners.
     * @param teamParts Given a reference to each officer's part, by their id.
     * @param rings Given each chosen officer's selection ring, for the game
     *        data's Temporary Entity Manager to hold; nullptr for none, a
     *        map not shown.
     * @return nullptr if the map has no object.
     */
    std::unique_ptr<TextObject> originalLayer(ObjectIds &ids, double clock, const std::string &playersId,
                                              const std::string &dataId, std::map<std::string, std::string> &teamParts,
                                              std::vector<OriginalRing> *rings);
    /** Officer `officer` leaves this map. */
    void depart(size_t officer);
    /** Where the part named `name` stands; false if there's none. */
    bool partPosition(const std::string &name, float &x, float &y) const;
    /**
     * Where officer `officer`, relocated here, arrives for `location`: the
     * part of that name, or the first free of its numbered ones, or failing
     * those the team's spawn points (0x5bc2b0); the part in `at` if given.
     * @return false if there's none of them.
     */
    bool arrivalPlace(size_t officer, const std::string &location, float &x, float &y, size_t *at = nullptr) const;
    /**
     * Officer `officer` has arrived at part `part`: a spawn point's
     * CSpawnPointAI turns them to its angle and runs its Spawn Action, as
     * at the start (0x4f8a10, 0x415c20).
     */
    void arrivedAt(size_t officer, size_t part);
    /** Whether the objectives window is open. */
    bool objectivesShown() const { return _objectivesWindow != nullptr; }
    /**
     * The part clicked at (x, y) on the map: the one whose picture, as last
     * drawn, is on top there, or else a polygon with processes it's in.
     * @return its index, or -1 for none.
     */
    int partAt(float x, float y) const;

    /** Whether time's stopped (the pause button): orders can still be given. */
    bool paused() const { return _paused; }
    void setPaused(bool paused) { _paused = paused; }
    /**
     * An officer hit: with the options' Pause Game When Hit, time stops if
     * they're out of the view, and the first time the rules' First Hit
     * Action runs (map_combat.cpp).
     */
    void officerHit(size_t officer);
    /** The vision button's state: 0 off, 1 choosing an enemy, 2 showing its sight. */
    int visionState() const { return _vision; }
    /** The enemy whose sight is shown; -1 for none, or a camera's. */
    int visionEnemy() const { return _visionEnemy; }
    /** The camera whose sight is shown; -1 for none. */
    int visionCamera() const { return _visionEnemy <= kWatchedCamera ? kWatchedCamera - _visionEnemy : -1; }
    /** The first player who has officer `officer` chosen; -1 for none (0x5b8d30). */
    int chooserOf(size_t officer) const;
    /** Officer `officer`, arrived from another map, chosen again by `player`, who had them so. */
    void keepChosen(size_t officer, int player);
    /** Whether the escape menu's open. */
    bool escapeShown() const { return _escape != nullptr; }
    /**
     * Held still by a window over the map: its own (the escape menu, the
     * objectives, the End Game Menu) or one `setHeld` tells it of.
     */
    bool held() const { return _held || _escape || _objectivesWindow || _endGame; }
    /** A window outside the map over it, the keyboard's or the settings'. */
    void setHeld(bool held) { _held = held; }
    /** Whether the team's noises are shown (the sound button). */
    bool listening() const { return _listening; }
    void setListening(bool on) { _listening = on; }

    /**
     * The inventory bar's places for `o`, an item type's each, the last
     * type's first: the items of theirs of that type shown on the bar.
     */
    std::vector<std::vector<int>> itemPlaces(const Officer &o) const;

    /**
     * Whether an energy weapon's `energy` (0-100) holds a shot's Energy Use
     * (0x5d0980); other weapons are always ready.
     */
    static bool hasShot(const ItemDefinition &weapon, float energy);
    /** A shot's Energy Use spent from an energy weapon's `energy`, to none at least (0x5d094b). */
    static void spendShot(const ItemDefinition &weapon, float &energy);

    /** Where the officers, enemies and points of interest are, for the minimap. */
    std::vector<GameHud::Mark> minimapMarks() const;

    /** How many times its size the map's drawn (Zoom In, Out and Reset). */
    float zoom() const { return _zoom; }
    /** Zoom In (1) or Out (-1) held or let go; Reset (0) pressed. */
    void holdZoom(int how, bool held);
    /** The map pixel under screen pixel (sx, sy). */
    float mapX(int sx) const { return _cameraX - float(shownW()) / 2.0f + float(sx - _viewX) / _zoom; }
    float mapY(int sy) const { return _cameraY - float(shownH()) / 2.0f + float(sy - _viewY) / _zoom; }

    /**
     * The mouse pointer for where it is: its name, of Interface/Game
     * Cursors, or "Pointer" for Interface/Cursors' (inferred).
     */
    std::string cursorName();
    /** The mouse pointer's picture at `now`; nullptr for none. */
    const Animation::Picture *cursor(uint64_t now);

    /**
     * Its trees that what's saved points into, for `s` to write by: the
     * map's, its models' and death behaviours' read so far, its items'.
     * Each is named `prefix` and its own name.
     */
    void stateRoots(const std::string &prefix, StateIo &s);
    /** One of those trees by its own name, read if it isn't yet; nullptr if there's none. */
    const TextObject *stateRoot(const std::string &name);
    /**
     * The map as the game stands, saved to `s` or read back from it into
     * the map as it's first opened (Reluva's saves): its parts, the team on
     * it, the enemies, the triggers and all in flight. Its mission's
     * progress is the maps' together, and saved apart (stateOf). Read back,
     * the sounds playing aren't, and its windows are closed.
     */
    void state(StateIo &s);
    /** The view as it's drawn now, at its size, without the windows over it. */
    image::Image viewPicture();

private:
    /** What an action does, pressed or let go; true if it opened a window over the map. */
    bool act(size_t action, bool down, uint16_t mods);
    // Skip In-game Movie: the screenplay playing done with, else the camera
    // script playing on to its end; false if neither is.
    bool skipScript();
    // The player's input as a command, to the sink or applied.
    void issue(const Command &command);
    // Carries out a command for the player whose own are in place.
    bool applyHere(const Command &command);
    std::function<void(const Command &)> _commandSink;
    std::function<bool(const std::string &)> _mapOpen;
    // What a player has of their own on the map, kept here for each
    // player while another's are in place in the fields they're used from.
    struct PlayerView {
        std::vector<bool> chosen; // by officer
        int selected = -1;
        bool meldChosen = false;
        int vision = 0;
        int visionEnemy = -1;
        bool listening = false;
    };
    // Puts player `player`'s own in place, keeping the one's that were.
    void putInPlace(int player);
    // Keeps the own of the player in place; puts `player`'s in place.
    void keepView();
    void takeView(int player);
    bool _following = false;
    std::vector<PlayerView> _views;
    int _inPlace = 0; // the player whose own are in the fields: the local player's but while another's command runs
    int _localPlayer = 0;
    // What the player does, as apply carries out their commands.
    /** Chooses officer `officer` alone, or, with `add`, adds or takes them away. */
    void choose(int officer, bool add = false);
    // As choose(), the officer saying a line to `player` if it's this copy's.
    void chooseSaying(int officer, bool add, int player);
    // Officer `officer`'s number key, pressed by `player`; false if it did nothing.
    bool numberKey(int officer, int player);
    // The chosen kept as group `group` (0-5) of the player in place.
    void storeGroup(int group);
    // That group chosen again; false if it was never kept.
    bool recallGroup(int group);
    // Each player's groups, kGroups for each in turn.
    static constexpr int kGroups = 6;
    struct Group {
        bool stored = false;       // kept at all: one kept empty still clears the choice
        std::vector<int> officers; // by their place on the team
    };
    std::vector<Group> _groups = std::vector<Group>(size_t(kGroups));
    /** Chooses the officers standing in the box between two points on the map, as `mode` says. */
    void chooseIn(float x0, float y0, float x1, float y1, BoxMode mode = BoxMode::kReplace);
    /** Chooses the whole team (Select Entire Team). */
    void chooseAll();
    /**
     * Sends the officers chosen walking to (x, y) on the map, by the
     * waypoints, side by side.
     *
     * @param sprint running there, as with Ctrl, then moving as before.
     */
    void order(float x, float y, bool sprint = false);
    /** How the officers chosen move: 0 walking, 1 running, 2 crouching. */
    void setMove(int move);
    /** Sends the officers chosen to shoot enemy `enemy`, walking into range first. */
    void attack(int enemy);
    /** Makes item `item` (of their items) the one officer `officer` uses; -1 none. */
    void chooseItem(int officer, int item);
    /**
     * Uses the chosen officer's item at (x, y) on the map, as a click there
     * does: a grenade's thrown there, a hypospray used on the officer there;
     * false if their item isn't one used so.
     */
    bool useItem(float x, float y);
    /** Sets off every remote mine put down (the remote mine's DETONATE). */
    void detonate();
    /** Switches the shown officer's chosen item between kill and stun, and every chosen officer's that has both with it. */
    void toggleStun();
    /**
     * Sets the chosen officer's chosen item to overload, one that can be,
     * or back.
     */
    void toggleOverload();
    /** Switches the chosen officer's chosen charged item (the cloaking band) on or off. */
    void toggleCharge();
    /** Chooses the enemy taken over, if there is one. */
    void chooseMelded();
    /** Lets the enemy taken over go (the panel's BREAK CONTROL). */
    void breakMeld();
    /** Sends the enemy taken over to (x, y), or after the enemy there. */
    void orderMelded(float x, float y);
    /** Drops the chosen officers' orders: walking, attacking, using an item. */
    void cancelOrders();
    /** The vision button pressed: off, choosing, showing, and round. */
    void pressVision();
    /** The next enemy in the view whose sight is shown (Cycle Vision Cones), or with `back` the one before. */
    void cycleVision(bool back = false);
    /**
     * Inventory Next (`step` 1) or Prev (-1) for officer `officer`: along
     * the items of the chosen one's place, then on to the next place with
     * any (0x423da0, 0x423e90).
     */
    void stepItem(int officer, int step);

    // What a ground value draws: a texture, and how much of the next one
    // over it (0-255) (0x538d20, the 16-bit table).
    struct Blend {
        int texture = -1;
        int next = -1;
        int weight = 0;
    };

    void scroll(float seconds);
    // A frame of the zoom keys held (map_interface.cpp).
    void stepZoom(float frame);
    void setScale(float scale);
    // How much of the map the view shows, in its pixels.
    int shownW() const { return int(std::lround(float(_viewW) / _zoom)); }
    int shownH() const { return int(std::lround(float(_viewH) / _zoom)); }
    // The camera's scripts and their actions (0x4776a0); the actions
    // waiting their delays, in the game's time.
    void playScripts(float seconds);
    void playDelayed(float seconds);
    // Screenplays (map_mission.cpp): whether the roster's `id` is on the
    // team; whether `play`'s Required Actors are.
    bool actorOnTeam(const std::string &id) const;
    bool playable(const TextObject &play) const;
    // The first of Rules.txt's banters not played and playable, marked
    // played; nullptr if none (0x446ff0).
    const TextObject *nextBanter();
    void playScreenPlay(float seconds);
    // Time stopped: by the pause button, a screenplay's hold, or a camera
    // script's Pause Game.
    bool timeStopped() const { return _paused || _screenPlay.holds || scriptHoldsGame(); }
    bool scriptHoldsGame() const { return !_scripts.empty() && _scripts.front().holdsGame; }
    // Its next line said; false once it has none left.
    bool nextScreenPlayLine();
    // It's done: its Finished Action run and the game let go (0x446a60).
    void endScreenPlay();
    // The enemies (map_enemies.cpp).
    void setupEnemies();
    // Makes the character `part` an enemy, run by `ai` (its CBorgAI).
    void addEnemy(size_t part, const TextObject *ai);
    // An enemy's health and weapon, from its model and inventory.
    void armEnemy(Enemy &e);
    // Runs the enemies a step; while a script holds the actors, only those
    // it didn't (`held`).
    void updateEnemies(float seconds, bool held);
    // Runs `ai` a step for `e`; true once it's done.
    bool runAI(Enemy &e, const TextObject *ai, float seconds);
    void forget(Enemy &e, const TextObject *ai);
    // An AI begun again, as a state's entered: a series at the AI it was
    // on, the rest from the start (map_enemies.cpp).
    void restartAI(Enemy &e, const TextObject *ai);
    // A scan's settings and where it's got to, from a CScanAreaAI's
    // fields.
    static Scan readScan(const TextObject *ai);
    // A scan begun (0x556480), facing `angle`, and run a step (0x556550),
    // turning `angle`; true when its End Turn Action's due.
    static void beginScan(Scan &scan, float angle);
    static bool runScan(Scan &scan, float &angle, float seconds);
    // The security cameras (map_cameras.cpp).
    void setupCameras();
    void updateCameras(float seconds);
    // Its Scanning AI begun, between its model's turning's ends (0x559fe0).
    void beginCamera(Camera &c);
    // Whether camera `c` sees the point (0x55a3a0, 0x55a3e0).
    bool cameraSees(const Camera &c, float x, float y) const;
    // Whom it sees, the nearest, as its officer or body (0x559d70).
    void cameraLooks(Camera &c) const;
    // Its Max Distance and Vision Arc, radians (0x55a470).
    static float cameraReach(const Camera &c);
    static float cameraArc(const Camera &c);
    // The camera standing at (x, y) on the map, or -1.
    int cameraAt(float x, float y) const;
    // Walks `e` towards (x, y) at its walk's pace times `ratio`, or its
    // run's with `running`; true there.
    bool walkTo(Enemy &e, float x, float y, float ratio, float seconds, bool running = false);
    // Whether `e` hears one of the team's noises, and where.
    bool hears(const Enemy &e, float &x, float &y) const;
    // Sends `e` to investigate a noise at (x, y).
    void investigate(Enemy &e, float x, float y);
    // The enemies' messages and actions on them (map_enemies.cpp); true if
    // `action` was one.
    bool runEnemyAction(const TextObject *action, int instigator, int trigger);
    // The team's (map_mission.cpp): characters joining and leaving it, and
    // actors paused.
    bool runTeamAction(const TextObject *action, int instigator, int trigger);
    // A part killed: whose rescue or protection fails.
    void partFell(size_t part);
    // The roster, for characters joining by name and those screenplays name.
    std::vector<TeamMember> _roster;
    // An enemy's state changed, its actions and transitions run.
    void setState(Enemy &e, const std::string &to);
    // A state's name as CBorgAI's field for it: "Run Away" is RunAway.
    static std::string stateKey(const std::string &name);
    // A state's name as the program's table has it, for a save: RunAway
    // is "Run Away" (0x6379c8).
    static std::string stateName(const std::string &key);
    // The gadgets' (map_gadgets.cpp): what's put down, given, used up and
    // held still.
    bool runGadgetAction(const TextObject *action, int instigator, int trigger);
    // A model put down at (x, y) as a part of the map, its Default
    // Entity's AIs running, its sequence from the first frame.
    size_t spawnPart(const std::string &model, const std::string &name, float x, float y, const std::string &sequence);
    // A model's whole object (Cache/Models/<model>.mdl16), kept; nullptr
    // if it won't read.
    const BinaryObject *modelObject(const std::string &model) const;
    // A part's model's Model Activity, which every part of that model
    // shares (0x493670).
    std::vector<const TextField *> modelActivities(size_t part) const;
    // A part's AIs: its own, then its model's (0x5474c0, 0x491237).
    std::vector<const TextObject *> activitiesOf(size_t part) const;
    // The first of a part's AIs of the class `className`, or none.
    const TextObject *activityOf(size_t part, const std::string &className) const;
    void updateDeployed(float seconds);
    // An enemy after a decoy: it goes to it and shoots it (false if it has
    // none).
    bool fightDecoy(Enemy &e, float seconds);
    // The nearest decoy of its Valid Targets it sees, by part, or -1; its
    // distance in `distance`.
    int closestDecoy(const Enemy &e, float &distance) const;
    // Another enemy of its Valid Targets seen, it's alerted and fights
    // them; true while it does (map_enemies.cpp).
    bool fightFoe(size_t self, float seconds);
    // A Death Behaviors file, kept; nullptr if it won't read.
    const TextObject *deathBehaviors(const std::string &type);
    // A part's Death Behaviors, as it's killed: its body's process, its
    // categories (Death Behaviors/<its Default Death Type>).
    void runDeathBehaviors(size_t part, int instigator);
    // Where an action names: a part ($trigger), an officer or enemy
    // ($instigator), or the place it's done at.
    bool placeNamed(const std::string &name, int instigator, int trigger, float &x, float &y) const;
    // An officer (0 up) or enemy (kEnemyInstigator down) by what an action
    // calls them, kNobody for neither.
    int whoNamed(const std::string &name, int instigator, int trigger) const;
    // An item given to an officer, `count` of its uses; one used up.
    void giveItem(int officer, const std::string &item, int count);
    void useUpItem(int officer, const std::string &item);
    // An officer or enemy held to a task for `seconds`.
    void hold(int who, float seconds);
    // What a CConditionalAction tries.
    bool checkAction(const TextObject *attempt, int instigator, int trigger);
    // An officer's item's own Process Activity, as a part's (an audio
    // decoy put down, a stasis field set up).
    bool runItemProcess(size_t officer, float seconds);
    // Where part `part` stands: an enemy where it's got to.
    void placeOf(size_t part, float &x, float &y) const;
    // Where instigator `who` stands: an officer, an enemy or a thrown
    // thing; false for none.
    bool placeOfInstigator(int who, float &x, float &y) const;
    // Its Got a Target state's choice, made at once (map_enemies.cpp).
    void gotATarget(Enemy &e);
    // `e` goes after officer `officer`: attacking, its Attack's Start Action run.
    void attackOfficer(Enemy &e, int officer);
    // Walks `e` along its route; true once it's at its end.
    bool followRoute(Enemy &e, float seconds, bool running);
    /** The middle of model `model`'s Bounds Poly's box, from where it stands: the
     * point the program takes for a part's place (0x4fd4d0). */
    std::pair<float, float> shapeMiddle(const std::string &model) const;
    /** Where part `part` is as the program takes a part's place (0x4fd4d0):
     * where it stands and its shape's middle, a polygon's its corners' box. */
    std::pair<float, float> partMiddle(size_t part) const;
    /** Takes a patrolling Borg home to recharge once its Time to Patrol is out.
     * @return true while it's on its way, its patrol not run. */
    bool goHome(Enemy &e, float seconds);
    // Whether an enemy's state moves it at a run (its Move Mode).
    bool runs(const Enemy &e, const char *state) const;
    // Sends `e` back to where its Retreat AI says, if it's hurt enough (its
    // Retreat At Percent).
    void maybeRetreat(Enemy &e);
    // Its Investigate state a step; true once it's done.
    // Going to look, by its state's investigating AI (Investigate's, or
    // InvestigateDeadBody's).
    bool runInvestigate(Enemy &e, float seconds, const char *state = "Investigate",
                        const char *aiKey = "Investigate AI");
    // Turns `e` towards `angle` at `degreesPerSecond`; true there.
    bool turnTo(Enemy &e, float angle, float degreesPerSecond, float seconds);
    bool sees(const Enemy &e, const Officer &o) const;
    // Whether `o` is in `e`'s cone and in sight, at any distance, and not
    // hidden by a cloak: what attacking and pursuing look at (0x434e20,
    // 0x434e90).
    bool inView(const Enemy &e, const Officer &o) const;
    // The nearest officer it sees, or -1.
    int closestSeen(const Enemy &e) const;
    // An enemy's Max Distance where its AI gives none (0x5dd316).
    static constexpr float kSightDefault = 300.0f;
    // A patrolled area's up and down to its across (0x616fbc).
    static constexpr float kPatrolYToX = 0.712766f;
    // Where its Max Distance and Vision Cone are: its AI's Targeting, a
    // CBorgSetClosestTarget held in it (+0xa0, 0x435360).
    static const TextObject *sightOf(const Enemy &e);
    // Whether a point's in its sight: its Max Distance and Vision Cone, and
    // a clear line.
    bool seesPoint(const Enemy &e, float x, float y) const;
    // Fighting (map_combat.cpp).
    void setupCombat();
    void updateCombat(float seconds);
    const ModelInfo &modelInfo(const std::string &model) const;
    const ItemDefinition *weaponOf(const std::vector<std::string> &items) const;
    // A shot from (x, y) with `weapon` at (tx, ty) by `instigator`: its
    // sound, its flashes, the triggers it sets off; how long the shooter's
    // `model` takes over shooting it. `atTarget`: (tx, ty) is where the
    // shooter's Current Target stands, not a point aimed at.
    float shoot(const ItemDefinition &weapon, const std::string &model, float x, float y, float tx, float ty,
                int instigator, bool atTarget = true);
    // An enemy's shot by its CShootWeaponBehavior, aimed ahead of it.
    void shootAhead(const Enemy &e);
    // An energy weapon's bolt flying from (x0, y0) to (x1, y1) setting off
    // the touching triggers Triggered By Projectiles it crosses.
    // Those in `crossed` (by part) are passed over, and those set off added.
    void shotThrough(float x0, float y0, float x1, float y1, int instigator, std::vector<size_t> *crossed = nullptr);
    // The items (map_items.cpp).
    void setupItems();
    void updateItems(float seconds);
    // The charged items and what they do (map_gadgets.cpp).
    void updateCharges(float seconds);
    // Whether an officer at (fromX, fromY) can use `item` at (x, y): within
    // `range` (0 or less: anywhere), and in sight of it if it Needs LOS.
    bool inItemRange(const ItemDefinition &item, float fromX, float fromY, float x, float y, float range) const;
    // The particle systems: one of a part's AIs taken on, turned on or
    // off by a message, run, and drawn.
    std::vector<Emitter> _emitters;
    void addEmitter(size_t part, const TextObject *ai);
    void turnEmitters(size_t part, bool on);
    void updateEmitters(float seconds);
    void placeParticleWalls();
    // A particle as it's drawn: its picture, by its origin at (x, y) on the
    // map, sorted by `key` among the models.
    struct ParticleDrawn {
        float key;
        const Animation::Picture *picture;
        int x;
        int y;
    };
    std::vector<ParticleDrawn> particlesDrawn();
    // A CCreateCustomEntityAction's entity made a part of the map at (x, y).
    size_t spawnEntity(const TextField &entity, float x, float y, int instigator);
    // A CCloneAction's copy of part `source`, named `name`, at (x, y).
    size_t clonePart(size_t source, const std::string &name, float x, float y, int instigator);
    // A part added to the map, its AIs running, its CActionAIs' actions run
    // for `instigator`.
    size_t addPart(MapPart made, int instigator);
    // The mind meld: whether officer `officer` can take enemy `enemy` over
    // now, taking it over, and each frame, its orders carried out and its
    // charge drained, and the meld ended when it's gone.
    bool canMeld(size_t officer, size_t enemy) const;
    void startMeld(size_t officer, size_t enemy);
    void updateMeld(float seconds);
    int _melded = -1;
    int _melder = -1;
    bool _meldChosen = false;
    std::string _meldCategory; // the enemy's own, given back as it's let go
    // An officer's task done once they're near enough: true when it's done.
    bool doTask(size_t officer);
    void explode(const Thrown &t);
    // Overloaded items counting down, beeping, and going off.
    void updateOverloads(float seconds);
    // Takes item `index` from officer `o`, choosing their weapon again.
    void removeItem(Officer &o, size_t index);
    void updateMines(float seconds);
    // The pointer over (x, y) on the map: a process there that runs on
    // hovering is started as it comes onto its part.
    void hoverAt(float x, float y);
    // The process of part `part` (its CProcessListAI's) for officer `o`'s
    // chosen item, or with none; nullptr if none.
    const TextObject *processFor(size_t part, const Officer &o) const;
    // Whether officer `o` can be given `process` on `part`, clicked at
    // (x, y): what it needs chosen and carried, and in reach.
    bool canTakeProcess(const Officer &o, const TextObject *process, size_t part, float x, float y) const;
    // A part's first process of the Process Type `type` (any, if empty),
    // its own CProcessListAIs' before its model's, or none (0x5474c0).
    const TextObject *processOfType(size_t part, const std::string &type) const;
    // A CGotoRadiusAndGiveItemAI's officer come to `part`: given its item,
    // or failed.
    void pickUp(size_t officer, const TextObject *ai, int part);
    // Sends the chosen officers through the process of the part at (x, y),
    // as many as it allows; false if none is given it.
    bool startProcess(float x, float y);
    // An officer's process a step; true once it's through.
    bool runProcess(size_t officer, float seconds);
    bool stuns(const Officer &o) const;
    // The energy of officer `o`'s weapon, the item of theirs it is; nullptr if none.
    float *weaponEnergy(Officer &o);
    // A line of a script of Levels/; empty if there's none.
    std::string describe(const std::string &script, const std::string &line) const;
    const ItemDefinition *itemOf(const Officer &o) const;
    // The sequence a character's drawn with, and how far into it, for one
    // shooting, fallen or stunned (stunned seconds left of a stun of
    // stunTotal, lying stunLength of them); empty for none of those.
    struct Stun {
        float left = 0.0f;
        float total = 0.0f;
        float length = 0.0f;
    };
    std::string combatSequence(float shooting, float dead, const Stun &stun, int &frame, const std::string &model,
                               const std::string &discharge = "Shoot1");
    // How long a stun by `weapon` lies one down: its Stun Duration by the
    // difficulty (0x5dae70).
    float stunLength(const ItemDefinition &weapon) const;
    // A spot for enemy `e` to run away to from officer `o`: a route there,
    // or none.
    void runAwayFrom(Enemy &e, const Officer &o);
    // A stunned enemy's Collideable put back, if it was put aside.
    void standUp(Enemy &e);
    // A stun of `length` lying down, as a character of `model` falls,
    // lies and gets up: its seconds in all.
    float stunTotal(const std::string &model, float length);
    // The map's triggers (map_triggers.cpp).
    void setupTriggers();
    // A part's AI that's a trigger watched from now on.
    void addTrigger(size_t part, const TextObject *ai);
    void updateTriggers(float seconds);
    // The parts named by `names`, a comma's list; "$Trigger" is `trigger`.
    std::vector<size_t> partsNamed(const std::string &names, int trigger = -1) const;
    void relay(const std::string &names, int instigator);
    bool shown(size_t part) const;
    void showDialog(const std::string &script, const std::string &line, const std::string &speaker,
                    const std::string &voicer = {});
    void drawDialog(Surface &screen);
    // The mission's objectives and its end (map_mission.cpp).
    bool runMissionAction(const TextObject *action, int instigator);
    void setObjectiveStatus(size_t objective, ObjectiveStatus status);
    void addObjective(Objective o, int instigator);
    // Officer `officer` dead: whose rescue or protection fails, and the
    // items needed checked.
    void officerFell(size_t officer);
    // Officer `officer` on the team, joining or back: their rescue's done.
    void joinedTeam(size_t officer);
    // Someone dead: a need-item objective whose item no one living on the
    // team holds has failed.
    void checkNeedItems();
    void runSpawnActions();
    // Officer `o` as a saved game's part `p` of the map had them
    // (restoreTeam).
    void restoreOfficer(Officer &o, const MapPart &p);
    void endMission(bool completed, const std::string &script, const std::string &line);
    // The team's noises: ageing, and their rings shown (map_noise.cpp).
    void updateNoises(float seconds);
    void drawNoises(Surface &view, int left, int top) const;
    // The enemy whose sight is shown: what it can see, tinted (map_vision.cpp).
    void drawVision(Surface &view, int left, int top) const;
    void drawPause(Surface &screen, uint64_t now);
    // Warped polygon `part` drawn on the view, its water warped to now, the
    // view's left and top on the map (map_screen.cpp).
    void drawWater(Surface &view, int left, int top, size_t part);
    // Trans polygon `part`'s colour added to what's drawn under it.
    void drawTrans(Surface &view, int left, int top, size_t part);
    // Ten 16-bit steps of `channel` (0 red, 1 green, 2 blue) added inside
    // the outline `points`, on the view.
    static void addToPolygon(Surface &view, const std::vector<std::pair<float, float>> &points, int channel);
    // Water effect `name`'s texture, warped to now.
    const image::Image *water(const std::string &name);
    void walk(Officer &o, float seconds);
    // A line a pixel wide, `opacity` (0-1) of the colour over what's there.
    static void drawLine(Surface &view, float x0, float y0, float x1, float y1, const std::array<uint8_t, 3> &rgb,
                         float opacity);
    // The way from (x0, y0) to (x1, y1) along the waypoints, round the
    // characters standing in it if that's not much farther, the officer or
    // enemy given not among them; straight there without waypoints, or
    // with no way by them, unless `straight` is false: then none.
    std::vector<std::pair<float, float>> route(float x0, float y0, float x1, float y1, int officer, int enemy,
                                               bool straight = true) const;
    std::vector<std::pair<float, float>> route(const Officer &o, float x, float y) const {
        return route(o.x, o.y, x, y, int(&o - _officers.data()), -1);
    }
    std::vector<std::pair<float, float>> route(const Enemy &e, float x, float y, bool straight = true) const {
        return route(e.x, e.y, x, y, -1, int(&e - _enemies.data()), straight);
    }
    void drawOfficer(Surface &view, const Officer &o, int left, int top, uint64_t now);
    const Animation &animation(const std::string &model, const std::string &sequence);
    // The officer at (x, y) on the map, or -1.
    int officerAt(float x, float y) const;
    // The officer whose saved part is part `part`, by its Team Member Info; -1 for none.
    int officerOfPart(size_t part) const;
    void drawPolygon(const std::function<uint8_t *(int)> &rowOf, int w, int h, int cellX, int cellY,
                     const MapPart &part);
    const image::Image &texture(const std::string &name);

    const Archive &_data;
    const TextObject &_rules;
    GameMap _map;
    GameOptions &_options; // its Show Pause When Hit Help turned off once shown
    int _viewX = 0;        // the view's place on the screen and its size (Screen Pos, Screen Size)
    int _viewY = 0;
    int _viewW = 0;
    int _viewH = 0;
    float _cameraX = 0.0f;
    float _cameraY = 0.0f;
    // The scrolling's velocity, map pixels a second, and the time not yet
    // taken in its steps.
    float _scrollVX = 0.0f;
    float _scrollVY = 0.0f;
    float _scrollTime = 0.0f;
    float _zoom = 1.0f;
    std::array<Blend, 256> _blends{};
    std::vector<image::Image> _groundTextures;
    std::map<std::string, image::Image> _textures; // the polygons', by name
    std::unordered_map<int, image::Image> _cells;
    std::vector<std::vector<size_t>> _cellPolygons; // the ground polygons over each cell
    std::map<std::string, Animation> _models;       // by model and sequence
    std::vector<size_t> _standing;                  // the models, back to front
    // A part's picture as last drawn, on the map: its origin at (x, y),
    // only between clipLeft and clipRight; back to front.
    struct Drawn {
        size_t part = 0;
        const Animation::Picture *picture = nullptr;
        int x = 0;
        int y = 0;
        int clipLeft = 0;
        int clipRight = 0;
    };
    std::vector<Drawn> _drawn;
    std::vector<size_t> _overlays; // the Trans polygons on the ground
    std::vector<size_t> _warped;   // the Warped polygons on the ground: water
    std::vector<size_t> _raised;   // the polygons not on the ground, sorted with the models
    // A Water Warp Effects file's warp, its texture and what it warped to.
    struct Water {
        bool loaded = false;
        WaterWarp warp;
        image::Image picture;
        double at = -1.0; // the game's time `picture` is for
    };
    std::map<std::string, Water> _waters;
    double _waterTime = 0.0; // seconds of the game's time, the water's clock
    // The scroll keys held, and the mouse.
    bool _left = false;
    bool _right = false;
    bool _up = false;
    bool _down = false;
    bool _zoomingIn = false;
    bool _zoomingOut = false;
    int _mouseX = -1;
    int _mouseY = -1;
    int _hovered = -1; // the part the pointer's over, for processes run on hovering
    uint64_t _last = 0;
    std::vector<TeamMember> _team;
    WayPoints _wayPoints;
    std::vector<Officer> _officers;
    int _selected = -1;
    // A box being dragged to choose officers: where it started, on the
    // screen, and whether it's moved far enough to be one.
    bool _pressed = false;
    bool _pressedMove = false; // the press was the Move button's, else the Action button's
    bool _dragging = false;
    int _pressX = 0;
    int _pressY = 0;
    std::unique_ptr<GameHud> _hud;
    audio::Mixer *_mixer;
    // The camera's scripts: the one playing first, panning or waiting.
    std::vector<CameraScript> _scripts;
    std::vector<CameraScript> _scriptMove; // to another map, its first's
    // The screenplay playing, in the slot the camera's scripts have in the
    // program (+0xe0, 0x5c3830); one asked for, started as the map next
    // goes on, as starting it ends what's in the slot.
    struct ScreenPlay {
        const TextObject *play = nullptr;
        int line = -1;                                  // of its Actor Lines
        float lineTime = 0.0f;                          // seconds its line has left at least
        bool holds = false;                             // Pause Game When Run: time stopped while it plays
        std::function<void(const TextObject *)> finish; // its Finished Action's runner, if another map's
    };
    ScreenPlay _screenPlay;
    const TextObject *_screenPlayNext = nullptr;
    std::function<void(const TextObject *)> _screenPlayNextFinish;
    bool _scriptBegun = false;
    bool _scriptWaiting = false;
    float _panStartX = 0.0f;
    float _panStartY = 0.0f;
    float _panDirX = 0.0f;
    float _panDirY = 0.0f;
    float _panDistance = 0.0f;
    float _panTime = 0.0f;
    float _waitLeft = 0.0f;
    struct Delayed {
        float left;
        const TextObject *action;
        int instigator;
        int trigger;
    };
    // A part's trigger: its AI, and how it stands.
    struct Trigger {
        size_t part;
        const TextObject *ai;
        bool done = false; // triggered, and only once
        // A touching trigger's one in it, as an instigator, if it's occupied,
        // and the seconds till its next Repeat Action.
        bool occupied = false;
        int occupant = -1;
        float repeatIn = 0.0f;
        std::vector<bool> touchingEnemies; // a pass-through trigger's: each one who's about
        // An anything-touching trigger's: something in it, and its action
        // waiting out its delay, for whom.
        bool anything = false;
        const TextObject *pending = nullptr;
        float countdown = 0.0f;
        int instigator = -1;
        std::vector<int> thrownIn; // the thrown things in a pass-through trigger, by id
        std::vector<int> inside;   // an every-touching trigger's, as instigators
        float timer = 0.0f;        // a repeat timer's seconds till it next acts
    };
    // How far a shadow's cast left for each pixel of height; down, half
    // (0x491451).
    static constexpr float kShadowSlantX = 0.7014925f;
    // Each character's cells in the program's grid of the map's parts,
    // 64 pixels square, and the count when it last came into them: the
    // grid's searches find them by those (0x569f00, 0x569a20).
    struct GridPlace {
        std::array<int, 4> cells{}; // left, top, right, bottom
        uint64_t since = 0;
    };
    std::map<int, GridPlace> _gridPlaces; // by instigator
    uint64_t _gridCount = 0;
    // A model's sequences' bounds about where it stands, joined: those
    // lifted by its Rendering Height, those on the ground, the shadows;
    // empty, the left past the right.
    std::map<std::string, std::array<std::array<int, 4>, 3>> _modelBoxes;
    // Moves each officer and enemy about in the grid.
    void placeInGrid();
    std::array<int, 4> gridCells(const std::string &model, float x, float y, int lift);
    std::array<int, 4> triggerCells(const Trigger &t) const;
    // The grid's cells an area of the map covers, the map's edges holding
    // them.
    std::array<int, 4> areaCells(float x0, float y0, float x1, float y1) const;
    // Where the grid's search of `area` finds `who`: the row and column of
    // the first cell of both, then when they came into it; the least
    // first.
    std::array<uint64_t, 3> foundAt(int who, const std::array<int, 4> &area) const;
    std::vector<PartState> _partStates;
    std::vector<Enemy> _enemies;
    std::map<size_t, size_t> _enemyOfPart;
    std::vector<Trigger> _triggers;
    // Whether a point's in a touching trigger's oval or polygon.
    bool touches(const Trigger &t, float x, float y) const;
    // The anything-touching, team-touching, collide and pass-through
    // triggers (false for another kind).
    bool updateOtherTrigger(Trigger &t, float seconds);
    std::map<const TextObject *, size_t> _series; // a series' next action
    std::map<std::string, std::vector<size_t>> _byName;
    unsigned _random = 1;
    std::vector<Delayed> _delayed;
    // The team beaming in: shown, and how long of the effect is left.
    bool _teamShown = true;
    float _warpLeft = 0.0f;
    float _warpTime = 0.0f;
    std::string _warpEffect; // its Warp Effect's noise sequence
    bool _warpFadeIn = false;
    bool _warpIn = false; // Warp In: they fade in, rather than out
    // A picture under a warp of noise sequence `effect` gone `amount` (0-1)
    // of the way to it; the picture itself without one.
    const Animation::Picture *underWarp(const Animation::Picture *p, const std::string &effect, float amount);
    // A stun's noise while it's shown (a CStunAI's Show Effect): from its
    // fall till it gets up (0x5e0c98); else none.
    std::string stunNoise(const std::string &model, bool shown, float total, float left, float length);
    static constexpr float kTimedWarp = 0.6f;       // a played noise's share of the way (0x563f9c)
    std::deque<Animation::Picture> _warpedPictures; // this frame's, kept while it's drawn
    // The info dialog.
    std::string _dialogText;
    float _dialogTyped = 0.0f;  // characters of it typed out
    std::string _dialogSpeaker; // their icon's
    image::Image _dialogIcon;
    audio::SoundHandle _dialogVoice = audio::kNoSound;
    std::string _dialogLine;   // the line whose voice-over that is
    std::string _dialogVoicer; // the team member saying it, their own recording first; empty for none
    float _dialogLeft = 0.0f;
    // The voice-overs begun, so that a copy that joined hears the host's:
    // how many all told and the last few, a dialog's line or a sound's
    // name.
    struct Speech {
        std::string name;
        bool dialog = false;
        std::string voicer; // a dialog's, as _dialogVoicer; else, its officer's own line's (name its file)
    };
    void spoke(const std::string &name, bool dialog, const std::string &voicer = {});
    void speak(const Speech &speech);
    // One of officer `officer`'s own lines from their `set` folder
    // (Character/Sounds/<name>/<set>), at random, said if voice-overs are;
    // with `relayed`, for a copy that joined to hear too. Its handle.
    audio::SoundHandle sayOwnLine(size_t officer, const std::string &set, bool relayed);
    // What's in that folder, by name in the archive.
    std::vector<std::string> ownLines(size_t officer, const std::string &set) const;
    // One of them at random; empty for none.
    std::string pickOwnLine(size_t officer, const std::string &set);
    // Recording `file` played if voice-overs are; its handle.
    audio::SoundHandle playOwnLine(const std::string &file);
    // Officer `officer`'s recording `file` said to the player who has them
    // chosen; without voice-overs, the line `written` of their own script.
    void tellChooser(size_t officer, const std::string &file, const std::string &written);
    // The dialog's voice-over, saved `at` seconds in (below 0: none), on from there.
    void resumeVoice(float at);
    uint32_t _spoken = 0;
    std::vector<Speech> _speeches; // at most kSpeechKept, the newest last
    static constexpr size_t kSpeechKept = 8;
    uint32_t _speechHeard = 0; // the joined copy's: of _spoken, heard
    bool _speechHeardAll = false;
    image::Image _dialogBackground;
    Font _dialogFont;
    // Fighting: the weapons, what the models say, what blocks sight and
    // throws (the footprints of the parts that collide, on the map) and the
    // shots' flashes showing.
    std::map<std::string, ItemDefinition> _items;
    mutable std::map<std::string, ModelInfo> _modelInfos; // read as they're first wanted
    mutable std::map<std::string, bool> _unavoidable;     // Damage Types/' Unavoidable damage, as wanted
    struct Wall {
        size_t part;
        bool full; // standing Full Height, so blocking sight
        bool half; // Half Height: cutting an enemy's drawn sight, as full height does
        std::vector<std::pair<float, float>> points;
        // Its bounds.
        float x0;
        float y0;
        float x1;
        float y1;
    };
    std::vector<Wall> _walls;
    // The Collidable particles' outlines, by their models' Bounds Poly
    // where they were as the emitters last moved them (0x524e11).
    std::vector<std::vector<std::pair<float, float>>> _particleWalls;
    std::vector<size_t> _bouncers; // the collideable polygons
    int _thrownIds = 0;
    struct Flash {
        std::string model;
        float x;
        float y;
        float time = 0.0f;             // seconds shown
        std::string sequence = "Idle"; // of its model, played once
        int follow = -1;               // the enemy it's drawn on, or -1 where it is
    };
    std::vector<Flash> _flashes;
    std::vector<Beam> _beams;
    int _beamIds = 0;
    int _pendingBeam = -1; // the beam the next bolt fired goes with
    // Bolts in flight: from (x, y) along (ux, uy), the head `head` on,
    // flying up to `range`; the triggers they've crossed, by part.
    struct Bolt {
        const ItemDefinition *weapon = nullptr;
        int self = kNobody;
        int attacker = kNobody;
        bool stun = false;
        float x = 0.0f;
        float y = 0.0f;
        float ux = 0.0f;
        float uy = 0.0f;
        float aimX = 0.0f;
        float aimY = 0.0f;
        float head = 0.0f;
        float range = 0.0f;
        std::vector<size_t> crossed;
        int beam = -1; // the beam drawn for it, by its id
    };
    std::vector<Bolt> _bolts;
    void updateBolts(float seconds);
    // firstInLine over the part of the line from `from` (0-1) on, the one
    // aimed at at (aimX, aimY).
    int firstOnStretch(float x0, float y0, float x1, float y1, int shooter, float from, float aimX, float aimY) const;
    std::vector<Thrown> _thrown;
    std::vector<Mine> _mines;
    // A model put down, as a part: its sequence and how far into it, the
    // frames whose actions have run, and its hit points if it has them.
    struct Deployed {
        size_t part = 0;
        std::string sequence;
        float time = 0.0f;
        int frames = 0;   // of its sequence passed
        bool once = true; // its sequence plays once, then `then`
        float health = 0.0f;
        std::string painSound;
        float fading = -1.0f; // seconds since its death behaviours began fading it out; below 0 not dead
        std::string then = "Idle";
        const TextObject *done = nullptr; // run as it's played once through
        int doneBy = -1;                  // its instigator
    };
    std::vector<Deployed> _deployed;
    // How much of something put down shows as its death fades it out.
    float deathShown(size_t part) const;
    // A decoy put down hurt by `weapon`, shot by `shooter`.
    void hurtDecoy(size_t part, const ItemDefinition &weapon, int shooter);
    // A character that's neither an officer, an enemy nor put down,
    // standing: one of the map's with Has Hit Points, its hurt short of
    // its model's Hit Points.
    bool characterStanding(size_t part) const;
    // Hurts such a character by `damage`; at its Hit Points it falls.
    void hurtCharacter(size_t part, float damage, int attacker);
    // A part's sequence played once through from its start, then `then`,
    // then `done` run (a door opening, then Open, then After Opened).
    void playSequence(size_t part, const std::string &sequence, const std::string &then, const TextObject *done,
                      int doneBy);
    // An AI given a part (CAddAIAction's).
    void giveAI(size_t part, const TextObject *ai);
    // Whether a part's model has a sequence of that name.
    bool hasSequence(size_t part, const std::string &sequence);
    // The doors (CDoorAI), each's locked and open.
    struct Door {
        bool locked = false;
        bool open = false;
        bool byPlayers = false; // its Triggered By Players and Enemies: theirs to walk through
        bool byEnemies = false;
    };
    std::map<size_t, Door> _doors;
    // Parts told to Stop Animation: the frame, counted from the clock's
    // start, their sequence stops on.
    std::map<size_t, int> _stoppedAt;
    void setupDoors();
    // Opens or closes a door, for `instigator`; true if it's a door.
    bool moveDoor(size_t part, bool open, int instigator);
    mutable std::map<std::string, std::unique_ptr<BinaryObject>> _modelObjects;
    std::map<std::string, std::unique_ptr<TextObject>> _deathBehaviors;
    // Parts beamed in or away.
    struct Warp {
        size_t part;
        float left; // seconds
        float time;
        std::string overlay; // its Warp Overlay Effect's sequence, drawn over it
        int overlayY = 0;    // and how far up it's raised: its Overlay YOffset
        int rotations = 4;   // the overlay's frames as so many directions: Num Rotations
        std::string effect;  // its Warp Effect's noise sequence
        bool fadeIn = false; // Fade In: held a quarter of the time, then fading
        bool warpIn = false; // Warp In: fading in rather than out
        bool remove = false; // Delete When Finished: deleted once it's done
    };
    std::vector<Warp> _warping;
    // How much of a part's shown as it's beamed in or away (0-1).
    float warpShown(size_t part) const;
    // The place an action's done at when it's no part's: where an item's
    // used, where a grenade goes off.
    // The one a radius's action is on: $instigator in its Touching Action.
    bool _hasTouched = false;
    int _touched = kNobody;
    bool _hasHere = false;
    float _hereX = 0.0f;
    float _hereY = 0.0f;
    std::vector<std::string> _itemTypes; // Inventory/Item Types, the bar's places in order
    // Seconds the chosen item's name's still shown over the bar, from when
    // it's chosen (0x423e52).
    static constexpr float kItemTitleTime = 1.5f;
    float _itemTitle = 0.0f;
    std::map<std::string, Animation> _cursors; // by name
    bool _overInterface = false;               // the mouse over the interface, not the map
    int _slotHovered = -1;                     // the officer whose team bar slot the mouse is over
    std::shared_ptr<MissionProgress> _progress;
    int _difficulty = 2;
    bool _active = true;
    std::vector<Relocation> _relocations;
    std::vector<TeamReplacement> _replacements;
    bool _firstLoaded = false; // its First Load Action run
    std::vector<OtherMapAction> _otherMapActions;
    bool _detonation = false;
    int _switchTo = -1;
    bool _ctrlHeld = false; // by the last key, for the typed characters after it
    std::unique_ptr<EndGameWindow> _endGame;
    std::unique_ptr<ObjectivesWindow> _objectivesWindow;
    std::vector<Noise> _noises; // the newest first
    bool _listening = false;
    bool _paused = false;
    bool _held = false; // by a window outside the map
    int _vision = 0;
    int _visionEnemy = -1; // an enemy; a camera is kWatchedCamera less its place
    static constexpr int kWatchedCamera = -2;
    std::vector<Camera> _cameras;
    std::unique_ptr<EscapeWindow> _escape;
    Animation _pauseIndicator;
    Font _pauseFont;
};

} // namespace reluva::stawayteam
