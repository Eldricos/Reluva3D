// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/collision.h"
#include "engines/jedi/world/machinery.h"
#include "engines/jedi/world/mission_state.h"
#include "engines/jedi/world/stage.h"
#include "engines/jedi/world/view.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::jedi {

/** What the player's hands do, as long as each key is held. */
struct PlayerControls {
    bool turnRight = false;
    bool turnLeft = false;
    bool forward = false;
    bool back = false;
    bool stepRight = false;
    bool stepLeft = false;
    bool run = false;
    bool slow = false;
    bool crouch = false;
    bool jump = false;
    bool use = false;
    bool lookUp = false;
    bool lookDown = false;
    bool lookAhead = false;
    /** The weapon's two triggers. */
    ///@{
    bool fire = false;
    bool fireSecond = false;
    ///@}
    /** What the mouse adds to a frame: a turn to the right, in angle units. */
    int mouseTurn = 0;
    /** And how hard it pushes ahead and to the right, in 65536ths of what a key does. */
    ///@{
    int mouseForward = 0;
    int mouseStep = 0;
    ///@}
    /** How far it moves the view up, in angle units; the original's mouse can't. */
    int mouseLook = 0;
    /** How far a joystick is held to the right, ahead or up, from -1 to 1. */
    ///@{
    Fixed stickTurn = 0;
    Fixed stickForward = 0;
    Fixed stickStep = 0;
    Fixed stickLook = 0;
    ///@}
};

/**
 * The player's body in a level: how it walks, turns, jumps, falls and
 * climbs, and what hurts it
 * (docs/engines/jedi/games/darkforces/systems/moving.md).
 */
class Player {
public:
    /** Puts the player's object, `state.object`, where the level starts. */
    Player(Scene &scene, Machinery &machinery, MissionState &state, MissionHost &host);

    /** What goes by the clock, not by the frame, at each of its ticks: turning and falling (0x2f9ec). */
    void tick(const PlayerControls &controls);
    /**
     * One frame of it (0x2aac4).
     * @param clock In ticks. @param seconds Since the last frame.
     */
    void run(const PlayerControls &controls, uint32_t clock, Fixed seconds);

    /** Called for each item that the player touches. */
    void onTouch(std::function<void(int object)> take) { _take = std::move(take); }

    /** Tells it which floor it's on, when it has been put there. */
    void standIn(int sector) { _floorSector = sector; }

    /** The eyes: with each step the head goes up and down. */
    Camera camera() const;

    /** How far what's in the hands, or worn on the face, is moved from its place on the screen, in pixels. */
    struct Sway {
        int x = 0;
        int y = 0;
    };
    /** By looking up and falling over, and by each step (0x2e2be, 0x2e094). */
    ///@{
    Sway lean() const { return {-_roll / 13, _pitch / 64}; }
    Sway stepSway() const { return {_stepAside, _state.nod >> 13}; }
    ///@}

    int health() const { return _state.carried.count(Supply::kHealth); }
    int shields() const { return _state.carried.count(Supply::kShields); }
    /** Hurts by some 65536ths of a health point (0x2ecf0). @param loud Whether they cry out. */
    void hurt(Fixed by, bool loud);
    /** The same for what shields are for. They take less the lower they are (0x2ecf0). */
    void hit(Fixed by, bool loud);

    /** What a shot or a blast does to them (0x2aac4). @return For a shot that's thrown back, from which angle. */
    std::optional<int> heed(const Notice &notice);
    /** Whether nothing that's shot or goes off can hurt, and shots are thrown back. */
    bool isShielded() const { return _state.protection != MissionState::Protection::kNone || _superShield; }
    /** The setting of that name, which makes it always so. */
    void setSuperShield(bool on) { _superShield = on; }
    /** Whether the head goes up and down with each step. */
    void setHeadMoves(bool moves) { _headMoves = moves; }
    /** Makes the player whole again. */
    void revive(int shields);

    /** Goes on from the last safe place, whole again (0x2f049). @return Whether there's one. */
    bool startAgain();

private:
    struct Velocity {
        Fixed x = 0;
        Fixed z = 0;

        bool isZero() const { return (x | z) == 0; }
        /** Slows it down by a part, some number of times, till it's too slow to go on. */
        void fade(Fixed part, int times);
        void push(int angle, Fixed by);
        void limit(Fixed most);
        /** Keeps only what goes along a direction. */
        void turnAlong(Fixed directionX, Fixed directionZ);
    };

    SceneObject &object() { return _scene.objects[size_t(_state.object)]; }
    const SceneObject &object() const { return _scene.objects[size_t(_state.object)]; }
    SceneSector &floorSector() { return _scene.sectors[size_t(_floorSector)]; }
    Fixed eachSecond(Fixed by) const { return multiply(by, _seconds); }

    void obey(const PlayerControls &controls);
    /** Run, slowed and carried: each doubles it or halves it. */
    Fixed atPace(Fixed speed) const;
    void slowDown(int ticks);
    void ride();
    void walk();
    /** Tries the way there, along walls if need be. @return The direction of the last wall, if any. */
    bool tryMove();
    Fixed highestStep() const;
    Stand standAt(Fixed x, Fixed z) const;
    void slideAlong(const Obstacle &obstacle);
    bool crossSectors();
    void touchItems();
    void findSafePlace();
    void fallAndClimb();
    void land();
    void bend();
    void nod(bool hasMoved);
    void sufferFloor();
    void use();
    void push(const Vector3 &by);

    Scene &_scene;
    Machinery &_machinery;
    MissionState &_state;
    MissionHost &_host;
    std::function<void(int)> _take;

    uint32_t _clock = 0;
    uint32_t _lastClock = 0;
    Fixed _seconds = 0;

    Velocity _velocity;
    Velocity _carried;                   // by what's underfoot
    Velocity _way;                       // in this frame
    Fixed _lift = 0;                     // how much lower the feet are than the object, in the last frame
    std::optional<Level::Vertex> _along; // the last wall's direction, when it's in the way
    std::optional<WallPlace> _touched;
    Footing _footing;
    int _floorSector = -1;

    Fixed _fall = 0;     // a second, down
    Fixed _fallSeen = 0; // the same, as the frame began
    Fixed _highest = 0;  // above the floor, since they stood on it
    Fixed _rise = 0;     // how fast the knees bend, a second; below 0 to stand up
    Fixed _squat = 0;    // the same, of a landing
    Fixed _landed = 0;   // how fast
    Fixed _forward = 0;
    Fixed _sideways = 0;
    Fixed _mostSpeed = 0;
    int _pitch = 0;
    int _roll = 0; // how far they've fallen over, when dead
    bool _runs = false;
    bool _isSlow = false;
    bool _isCarried = false;
    bool _isInWater = false;
    bool _isOnGround = false;
    bool _hasJumped = false; // and holds the key still
    bool _hasUsed = false;
    Fixed _stride = 0;

    Fixed _healthPart = 0; // of a health point, over the whole ones
    bool _superShield = false;
    bool _headMoves = true;
    int _stepAside = 0;
    uint32_t _safeUntil = 0; // from what shields are for
    uint32_t _nextCry = 0;
    uint32_t _nextCough = 0;
    int _scream = 0;
    int _crushing = 0;
    std::optional<Scene::Start> _safe;
};

} // namespace reluva::jedi
