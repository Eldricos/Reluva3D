// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/computer_soldiers.h"
#include "engines/zero/battle/conquest.h"
#include "engines/zero/battle/fixtures.h"
#include "engines/zero/battle/soldier_camera.h"
#include "engines/zero/battle/statistics.h"
#include "engines/zero/media/battle_sounds.h"
#include "engines/zero/render/battle_scene.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/swbf/battle_hud.h"
#include "engines/zero/swbf/battle_voices.h"
#include "engines/zero/swbf/map_sounds.h"
#include "engines/zero/swbf/post_holograms.h"
#include "engines/zero/swbf/shell.h"
#include "engines/zero/swbf/spawn_screen.h"

#include <array>
#include <memory>
#include <optional>
#include <random>
#include <vector>

namespace reluva::zero::swbf {

/** The controls held down, by what a profile's keys make them do. */
class HeldControls {
public:
    /** Whose keys count: Profile::keys has them for each. */
    enum class Mode : uint8_t { kFoot, kVehicle, kFlyer };

    /** What a control does: its number in Profile::keys. */
    enum class Action : uint8_t {
        kFire = 0,
        kFireOther = 1,
        kJump = 2,
        kPosture = 3,
        kZoom = 4,
        kView = 5,
        kReload = 6,
        kUse = 7,
        kNext = 12,
        kLast = 13,
        kNextOther = 14,
        kLastOther = 15,
        kMap = 28,
        kRight = 35,
        kLeft = 36,
        kForward = 37,
        kBack = 38,
        kTurnRight = 39,
        kTurnLeft = 40,
        kLookUp = 41,
        kLookDown = 42,
    };

    void press(ControlCode code);
    void release(ControlCode code) { std::erase(_held, code); }
    /** Lets go of everything. */
    void clear();
    void setMode(Mode mode) { _mode = mode; }
    Mode mode() const { return _mode; }
    /** Whether something's held, and whether it was pressed since the last forget(). */
    ///@{
    bool holds(const Profile &profile, Action action) const { return isIn(_held, profile, action); }
    bool pressed(const Profile &profile, Action action) const { return isIn(_pressed, profile, action); }
    ///@}
    void forget() { _pressed.clear(); }

private:
    bool isIn(const std::vector<ControlCode> &codes, const Profile &profile, Action action) const;

    Mode _mode = Mode::kFoot;
    std::vector<ControlCode> _held;
    std::vector<ControlCode> _pressed;
};

/**
 * A battle being played: a mission's map and rules, the player and the
 * computer's soldiers, and the screens over it
 * (docs/engines/zero/games/swbf/systems/hud.md).
 */
class BattleGame {
public:
    /** What the player is doing. */
    enum class Stage : uint8_t { kChoosing, kPlaying, kDead, kOver, kStats };

    /** Everything given must outlive it. @param shell A battle's, started. */
    BattleGame(gfx::Renderer3D &renderer, const Catalog &catalog, Shell &shell, Mission mission, uint32_t seed);
    ~BattleGame();
    BattleGame(const BattleGame &) = delete;
    BattleGame &operator=(const BattleGame &) = delete;

    /** Loads the map and begins. */
    Error start();
    void handle(const Event &event);
    void update(float seconds);
    Error draw();

    /** Whether the mouse turns the player's soldier, rather than moving a pointer. */
    bool turnsByMouse() const;
    /** Whether the player is done with it. */
    bool isLeaving() const { return _leaving; }
    /** Whether it was fought out, and the player's side won. */
    ///@{
    bool isWon() const { return winner() == _team; }
    bool isDecided() const { return winner() != 0; }
    ///@}
    /** The team that won; 0 before one has. */
    int winner() const { return _fight ? _fight->conquest.winner() : 0; }
    Stage stage() const { return _stage; }
    bool isPaused() const { return _paused; }
    int team() const { return _team; }
    /** What's fought, for tests. */
    Battle &battle() { return _fight->battle; }
    /** The rules, for tests. */
    const Conquest &conquest() const { return _fight->conquest; }
    /** How good each team is, in place of the difficulty's, for tests; from the next start or restart on. */
    void setSkills(const std::array<int, kTeams> &skills) { _skills = skills; }

private:
    // All that a restart makes anew.
    struct Fight {
        Fight(const Catalog &catalog, const Battlefield &field, const MissionSetup &setup, size_t file, uint32_t seed);
        ClassBook book;
        Battle battle;
        Conquest conquest;
        Statistics statistics;
        std::unique_ptr<Fixtures> fixtures;
        std::unique_ptr<ComputerSoldiers> minds;
        std::unique_ptr<BattleScene> scene;
        std::unique_ptr<PostHolograms> holograms;
        std::unique_ptr<BattleSounds> sounds;
        std::unique_ptr<BattleVoices> voices;
        std::unique_ptr<BattleNames> names;
        std::unique_ptr<BattleHud> hud;
        std::unique_ptr<SpawnScreen> spawn;
        SoldierCamera camera;
    };

    Error begin();
    void end();
    void enter(Stage stage);
    void pause();
    void resume();
    void takeRequests();
    void openStats();
    ShellBattle::Row rowOf(int character) const;
    Difficulty difficulty() const;
    void takeChoice();
    void step(float seconds);
    void updateStage(float seconds);
    void updateAir(float seconds);
    void updateSounds(float seconds, const std::vector<BattleEvent> &events);
    void control(Fighter &self, float seconds);
    Fighter *self();
    BattleView view(float &fov);
    void drawWorld();
    void drawHud();

    gfx::Renderer3D &_renderer;
    const Catalog &_catalog;
    Shell &_shell;
    Mission _mission;
    MissionSetup _setup;
    size_t _file = 0;
    Battlefield _field;
    MapScene _scene;
    InterfacePainter _painter;
    std::unique_ptr<MapSounds> _mapSounds;
    std::unique_ptr<Fight> _fight;
    std::optional<std::array<int, kTeams>> _skills;
    std::mt19937 _random;
    float _splashes = 0; // how many of the rain's are due

    Stage _stage = Stage::kChoosing;
    float _stageTime = 0;
    float _seconds = 0;
    bool _paused = false;
    bool _leaving = false;
    int _team = 1;
    int _player = -1;
    int _self = -1; // the fighter they are or last were
    CameraShot _shot;
    HeldControls _held;
    float _turn = 0; // by the mouse since the last update
    float _look = 0;
    bool _firstPerson = true;
    bool _wholeMap = false;
};

} // namespace reluva::zero::swbf
