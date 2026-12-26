// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/collision.h"
#include "engines/jedi/world/mission_state.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::jedi {

/** What machines tell one another; the numbers are the game's. */
enum class MachineMessage {
    kTrigger = 0x7,
    kNextStop = 0x8,
    kPreviousStop = 0x9,
    kGoToStop = 0xb,
    kCrush = 0xc,
    kDone = 0x15,
    kWakeUp = 0x19,
    kMasterOn = 0x1d,
    kMasterOff = 0x1e,
    kSetBits = 0x1f,
    kClearBits = 0x20,
    kComplete = 0x21,
    kLights = 0x22,
};

/**
 * A level's elevators, triggers and chutes (.inf;
 * docs/engines/jedi/games/darkforces/systems/machinery.md). It changes the
 * scene, and moves what stands on what moves.
 */
class Machinery {
public:
    /** What can happen to a wall or a sector; the machines tied to it say which they mind. */
    enum Event : uint32_t {
        kCrossFront = 0x1,
        kCrossBack = 0x2,
        kEnter = 0x4,
        kLeave = 0x8,
        kUseFront = 0x10, // and a sector, from inside
        kUseBack = 0x20,  // and a sector, from outside
        kExplode = 0x40,
        kShoot = 0x100,
        kLand = 0x200,
    };

    /** A message, and what goes with it. */
    struct Call {
        MachineMessage message = MachineMessage::kTrigger;
        uint32_t event = 0;
        uint32_t entity = 0; // the type of the object it's from; 0 for none
        int first = 0;
        int second = 0;
    };

    /** @param scene With the player's object in it, and `state` telling which it is. */
    Machinery(Scene &scene, MissionState &state, MissionHost &host);

    /** Makes the machines and puts each at its first stop, as they are when a mission starts (0x1638d). */
    void build(const LevelScript &script);

    /** Begins a frame: the time holds for what the player sets going too. */
    void startFrame(uint32_t clock, Fixed seconds) {
        _clock = clock;
        _seconds = seconds;
    }
    /** Moves all that moves; after the player, as in the game. */
    void run();

    /** Tells a sector's machines, or a wall's, of something (0x5ad08, 0x56c88). */
    ///@{
    void tellSector(int sector, const Call &call);
    void tellWall(const WallPlace &wall, const Call &call);
    ///@}
    /** Tells the machines of the sector with a name, if there is one. */
    void tellNamed(const std::string &sector, const Call &call);

    /**
     * A wall and the one behind it are used, by a hand or a shot (0x56b34).
     * With a sign on the wall, only the sign can be.
     * @param along From its left end; 0 for anywhere. @param height 0 for any.
     */
    void useWall(const WallPlace &wall, uint32_t entity, uint32_t event, Fixed along, Fixed height);
    /** Tells a wall of an event, and the one behind it of the same from its side, twice the number. */
    void tellCrossing(const WallPlace &wall, uint32_t entity, uint32_t event);
    /** Puts an object in another sector, and tells both (0x59ec4). */
    void enterSector(int object, int sector);

    /** A move of an object, and what it can get over on its way. */
    struct Push {
        int object = -1;
        Vector3 by;
        Fixed step = 0;           // up
        Fixed drop = Stand::kFar; // down
        Fixed room = 0;           // from floor to ceiling
        Fixed radius = 0;         // 0 to mind walls only
    };
    /**
     * Moves an object, unless something is in its way: then it only goes up
     * or down (0x8a590). @return What that is.
     */
    std::optional<Obstacle> pushObject(const Push &push);

    /** How a sector's machines carry what's on its floor, or on its walkway or in its water (0x35df4). */
    Level::Vertex drift(int sector, bool onFloor) const;
    /**
     * How a sector's machine carries a thing at a height, by the only one that
     * things heed (0x8af47). @return None if that has no hold on it.
     */
    std::optional<Level::Vertex> driftOf(int sector, Fixed y) const;

    /** Whether a sector is a door, or anything in it goes up and down, slides or turns (0x1ca4d). */
    bool canMove(int sector) const;

    /** Every so many ticks, a sound. */
    struct Ambience {
        std::string sound;
        int period = 0;
    };
    const std::vector<Ambience> &ambience() const { return _ambience; }

    /** Says who hears of it when a sector is told to wake up what waits there. */
    void onObjects(std::function<void(int sector, MachineMessage message)> tell) { _tellObjects = std::move(tell); }

private:
    enum class Kind {
        kCeiling,
        kFloor,
        kSecond,
        kMoveWalls,
        kTurnWalls,
        kScrollWalls,
        kScrollFloor,
        kScrollCeiling,
        kLight,
        kFloorAndCeiling,
        kWallLight,
    };

    /** Whom a message is for: a wall's machines or a sector's, or the mission itself. */
    struct Target {
        int sector = -1;
        int wall = -1;
    };
    struct Note {
        Target to;
        Call call;
    };
    struct Opening {
        WallPlace one;
        WallPlace other;
    };

    struct Stop {
        Fixed value = 0;
        int delay = 0; // in ticks, or one of these
        static constexpr int kHold = -1;
        static constexpr int kTerminate = -2;
        static constexpr int kCompleteLevel = -3;
        std::vector<Note> notes;
        std::vector<Opening> openings;
        std::string page; // a sound
        int floorTexture = -1;
        int ceilingTexture = -1;
    };

    struct Slave {
        int sector = -1;
        int angle = 0;
    };

    struct Elevator {
        enum class Key { kNone, kRed, kYellow, kBlue };
        /** What a trigger makes it do. */
        enum class Action { kStart, kToLast, kToNext, kToPrevious };

        Kind kind = Kind::kFloor;
        Action action = Action::kToNext;
        int sector = -1;
        Key key = Key::kNone;
        bool isOn = true;
        bool isMoving = false;
        bool wasBlocked = false;
        bool isGone = false;
        uint32_t next = 0; // the time it moves, or goes on; kNever for not until it's told
        static constexpr uint32_t kNever = 0xffffffff;
        std::vector<Stop> stops;
        int stop = -1;    // where it goes next
        int counted = -1; // the stop that the next and previous ones are counted from
        std::vector<Slave> slaves;
        Fixed speed = 0;
        Fixed value = 0; // for those that don't move a height or a light
        /** Which way it goes, or the place it turns about. */
        ///@{
        Fixed x = 0;
        Fixed z = 0;
        ///@}
        int flags = 0;
        static constexpr int kCarriesFloor = 1;
        static constexpr int kCarriesSecond = 2;
        static constexpr int kCarriesCeiling = 4;
        static constexpr int kSmart = 8; // enemies can use it, whatever its sector says
        std::string startSound;
        std::string moveSound;
        std::string stopSound;
        int playing = 0;
    };

    struct Trigger {
        enum class Kind { kStandard, kSector, kSwitch, kToggle, kSingle };
        struct Client {
            Target to;
            uint32_t events = 0xffffffff;
        };

        Kind kind = Kind::kStandard;
        WallPlace wall; // whose sign is its switch
        bool isOn = true;
        std::vector<Client> clients;
        Call call; // what it sends
        std::string sound;
        int text = 0;
        int frames = 0; // the switch's
    };

    /** A way down: what comes to one sector's floor goes on in the other. */
    struct Chute {
        int from = -1;
        int to = -1;
    };

    /** A machine's tie to a wall or a sector. */
    struct Link {
        enum class Kind { kElevator, kTrigger, kChute };
        Kind kind = Kind::kElevator;
        size_t machine = 0;
        uint32_t events = 0;
        uint32_t entities = SceneObject::kPlayer;
    };
    using Links = std::vector<Link>;

    /** A trigger that was stopped halfway by the elevators' own turn, and what it had left to tell. */
    struct Halted {
        size_t trigger = 0;
        size_t client = 0;
        size_t link = 0;
        uint32_t event = 0;
    };

    /** The .inf: machinery_loader.cpp. */
    ///@{
    struct Builder;
    Elevator &addElevator(Kind kind, int sector);
    /** One the level has ready-made, such as a door. @return Whether there's one of that type. */
    bool addSpecial(const std::string &type, int sector);
    void addBlastDoor(int sector);
    static void addStop(Elevator &elevator, Fixed value, int delay);
    ///@}

    /** Puts an elevator at a stop, at once (0x35c7c). */
    void startAt(size_t elevator, int stop);
    void runElevators();
    void runElevator(size_t index);
    void atStop(size_t index, int stop);
    void remove(size_t elevator);
    /** Sends it so many stops on, past the last to the first. */
    static void skipStops(Elevator &elevator, int steps);
    bool isAtStop(const Elevator &elevator) const;
    Level::Vertex driftBy(const Elevator &elevator) const;
    Fixed valueOf(const Elevator &elevator) const;
    /** @param speed 0 for getting there at once. @return Whether it's at its stop. */
    bool step(Elevator &elevator, Fixed speed);
    void move(Elevator &elevator, Fixed by);
    void moveHeights(Elevator &elevator, Fixed by);
    void moveWalls(Elevator &elevator, Fixed by);
    void turnWalls(Elevator &elevator, Fixed by);
    void scroll(const Elevator &elevator, int sector, Fixed by);
    void setMoving(Elevator &elevator);
    void setStopped(Elevator &elevator);
    Vector3 placeOf(const Elevator &elevator) const;

    /** Moving what's in and about a sector: machinery_moves.cpp. */
    ///@{
    Fixed tallestIn(int sector) const;
    void crushIn(int sector);
    bool secondFits(int sector, Fixed by) const;
    void changeHeights(int sector, Fixed floor, Fixed ceiling, Fixed second);
    void moveTextures(int sector, Fixed floor);
    /** The walls that move in a sector, and those behind them that do. */
    std::vector<WallPlace> movingWalls(int sector) const;
    /** Where a wall's left end goes when it's turned to an angle (0x571e4). */
    Level::Vertex turned(const WallPlace &wall, const Elevator &elevator, int angle) const;
    /** Whether the player would be touched by a wall, or passed over. @param turns Rather than slides. */
    bool playerInWay(const WallPlace &wall, const Level::Vertex &to, bool turns) const;
    struct Nearness {
        int side = 0; // 0 when past its ends
        bool touches = false;
    };
    /** Where the player is about a wall whose left end is at a place (0x57664). */
    Nearness playerBy(int sector, const SceneWall &wall, const Level::Vertex &left) const;
    void placeWall(const WallPlace &wall, const Level::Vertex &to);
    bool slideWalls(int sector, const Elevator &elevator, Fixed by);
    bool canTurn(int sector, const Elevator &elevator, int angle) const;
    void carry(int sector, Fixed dx, Fixed dz, int flags);
    void carryAbout(int sector, const Elevator &elevator, int angle);
    /** Pushes one, along a wall if need be. */
    void slideObject(int object, Fixed dx, Fixed dz);
    static bool isCarried(const SceneObject &object, const SceneSector &sector, int flags);
    void takeQueued();
    ///@}

    void deliver(const Link &link, const Call &call);
    void tellElevator(size_t index, const Call &call);
    void tellTrigger(size_t index, const Call &call);
    void runTrigger(Halted at);
    void finishTrigger(size_t index);
    void changeBits(std::array<int, 3> &flags, const Call &call);
    void tellMission(const Call &call);
    void tell(const Target &to, const Call &call);
    Links *linksOf(const Target &to);
    void runChutes();

    Scene &_scene;
    MissionState &_state;
    MissionHost &_host;
    std::function<void(int, MachineMessage)> _tellObjects;
    std::vector<Elevator> _elevators;
    std::vector<Trigger> _triggers;
    std::vector<Chute> _chutes;
    std::vector<Links> _sectorLinks;
    std::map<std::pair<int, int>, Links> _wallLinks;
    std::vector<Ambience> _ambience;
    uint32_t _clock = 0;
    Fixed _seconds = 0;
    bool _chutesRun = false;
    bool _isElevatorsTurn = false;
    bool _isMoving = false;                      // walls, with those on them
    std::deque<std::pair<size_t, Call>> _queued; // for elevators, until the walls stand
    bool _isTriggerBusy = false;
    std::optional<Halted> _halted;
};

} // namespace reluva::jedi
