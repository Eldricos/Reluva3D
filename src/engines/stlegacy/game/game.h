// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The native game: a mission's map made into the world, its DLLs hosted,
// and both run a game cycle at a time. See
// docs/engines/stlegacy/systems/native-game.md.

#include "common/types.h"
#include "engines/stlegacy/formats/key_map.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game/camera.h"
#include "engines/stlegacy/game/commands.h"
#include "engines/stlegacy/game/mission_host.h"
#include "engines/stlegacy/game/world.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/**
 * The first mission of the campaign the shell starts (campaign/Legacy/
 * Legacy.xml, its first element's `file`), or nothing when the file isn't
 * there or names none.
 */
std::optional<std::string> firstCampaignMission(const GameFiles &files);

class Game;

/**
 * An input of a hosted run's, as its trace records it (traceInputLine),
 * given to the native game: `key f down` (a key by its name in input.map),
 * `move 800,600` (a point of the interface's space), `button down`.
 * @return false for one not known, and nothing given.
 */
bool giveTracedInput(Game &game, std::string_view input);

/** A mission played natively. */
class Game : public MissionGame {
public:
    /**
     * A game cycle's length. The single-player game's is the frame's own
     * time, 1 to 200 ms (0x5be5a1, 0x5be5c4); here it is fixed, as the
     * menus' is (cfg_MainMenuFakeDtPC, 0.02 s, 0x74df6c), so that a run
     * goes the same way each time.
     */
    static constexpr int kCycleMs = 20;
    /** Game seconds a real one: cfg_SP_GAME_SPEED (0x74c60c) over 3 (0x6b54c4), as the cycle scales it (0x474a20). */
    static constexpr float kGameSpeed = 1;

    Game();
    ~Game() override;

    /** Told of each call the mission makes, and each fault. */
    void setLog(std::function<void(const std::string &)> log);
    /** Told of the objects at the first cycle, then of the mission's trace lines (MissionHost::trace). */
    void setTrace(std::function<void(const std::string &)> trace);
    /** The cycle from which a trace tells each craft's flight as the cycle begins (traceFlightLine); 0, never. */
    uint64_t traceFlightFrom = 0;

    /**
     * Reads the mission's map (a .sol by its name, as in the campaign's
     * list), makes its objects, loads its DLLs and starts them. `files`
     * must last as long as the game: the objects the mission spawns are
     * read from it.
     * @return An error for a map that can't be read or DLLs that won't
     *         load; a map without a mission is played without one.
     */
    Error open(const GameFiles &files, const std::string &mission);
    /**
     * One game cycle: the mission's pass (0x419380), the interface's (the
     * input given since the last, and the commands due), the crafts'
     * motion (World::step), the camera shot moved on, then the game's time.
     */
    void cycle();
    /**
     * A cycle of `seconds` of the game rather than kCycleMs: to follow a
     * trace of the hosted program, whose cycles are as long as its frames.
     */
    void cycle(float seconds);

    const SolMap &map() const { return _map; }
    /** The map's file, read whole: what's drawn is read from it. */
    const std::vector<uint8_t> &mapBytes() const { return _mapBytes; }
    const World &world() const { return _world; }
    World &world() { return _world; }
    /** The mission's host; null when the map has none. */
    MissionHost *mission() { return _mission.get(); }
    const MissionHost *mission() const { return _mission.get(); }
    uint64_t cycles() const { return _cycles; }
    /** The game's seconds since the mission started, a float as the program keeps it ([0x7629a8]). */
    float time() const { return _time; }
    /**
     * The ship the camera follows: the first craft of team 1, a stand-in
     * (how the program picks the player's isn't traced); null when there's none.
     */
    const GameObject *player() const;
    /** The cineractive director, while a cinematic has it (+0x4dc to +0x52c); null between. */
    const Cineractive *director() const { return _director.get(); }
    /** The screen's fade (+0x484, +0x488, +0x48c). */
    const ScreenFade &fade() const { return _fade; }
    /** The camera as the game has it: the director's, else the chase camera's. */
    CameraFrame camera() const;

    /**
     * A key of Reluva's pressed or let go. The key map the mission opened
     * with (user.map, else input.map: 0x4cc010) says which of its channels
     * each key drives; once one of the flight's is held, the player's ship
     * is flown by them (World::step, flyDirect()): Reluva's own, as
     * DirectControl says.
     * The target key (DoTarget) and the warp's (throttle_warp) are the
     * interface's, taken at the next cycle (the player's commands).
     * @return Whether the key is one a flight channel, the target key or
     *         the warp's is bound to, as it is now with the other keys held.
     */
    bool setKey(uint32_t key, bool down);
    /**
     * The pointer moved, to a point of the interface's space (kInterfaceW
     * by kInterfaceH), taken at the next cycle: it turns the free camera,
     * unless the objectives' screen or the context menu has it.
     */
    void pointer(float x, float y);
    /** The pointer's button pressed or let go, at its point, taken at the next cycle. */
    void button(bool down);
    /** The free camera, which the crosshair is at the middle of. */
    const FreeCamera &freeCamera() const { return _camera; }
    /** The object under the crosshair, by the last cycle; 0 for none. */
    int32_t crosshair() const { return _picked; }
    /** Whether the objectives' screen is up (+0x458), which its Close button takes down. */
    bool objectivesShown() const { return _objectives; }
    /** Whether the context menu is open. */
    bool menuOpen() const { return _targetKey.menu(); }
    /** The flight channels' presses taken since the mission opened. */
    uint64_t keyPresses() const { return _presses; }

    /**
     * The player's craft using an object, as the interface's doUse sends
     * it (0x4cee50, 0x4ce3f0): an order (0x5b5010) that, carried out
     * (0x5b6e70), records the use on the object (0x48a270), which the
     * missions ask of (+0x604). The context menu offers a scan only of an
     * object that isn't a player's craft, within 3,000 of it
     * (hud/context_menu.xml); the order checks neither.
     * @param type of GameObject::kUses: 1 a scan
     * @return Whether it was recorded: not with no live player's craft,
     *         the object not there or dead, or the use made already.
     */
    bool use(size_t type, int32_t target);

    /** The calls the native game answers itself, as the program's interface does. */
    bool answer(MissionHost &host, MissionCall &call) override;
    /**
     * Gives the slots `answers` has the answers the hosted program gave,
     * where its trace has them, before the game's own: for a comparison
     * to see past slots not yet answered as the program does (speech,
     * with no sound yet). Empty, the game's own.
     */
    void replayAnswers(TraceAnswers answers);
    /**
     * Gives the planets of the ids the turning the hosted program drew for
     * them (InterfaceTrace::spins), in place of the world's own draws,
     * which aren't the program's: for a comparison, after open().
     */
    void setSpins(const std::map<int32_t, float> &spins);
    /**
     * Gives the crafts the hits the hosted program's trace has
     * (InterfaceTrace::hits), each in the cycle of its pass after the
     * world's step, drawing from the program's random numbers as they
     * were then, in place of their own weapons' (World::weaponsHit): for a
     * comparison, the native AI and weapons not dealing the program's.
     */
    void giveHits(std::vector<std::pair<uint64_t, TracedHit>> hits);
    /**
     * Gives the AI's draws the states the hosted program's had for its
     * own (InterfaceTrace::draws, World::giveDraws): for a comparison,
     * the native game not drawing all the program draws.
     */
    void giveDraws(const std::vector<std::pair<uint64_t, TracedDraw>> &draws);

    /**
     * Gives the game camera the frames the hosted program's ran (TracedCamera's
     * `seconds`, by the pass whose trace tells them), in
     * place of one a cycle of the cycle's seconds: the program's frames
     * aren't its passes, and its camera's seconds are the frame's.
     */
    void giveCameraFrames(const std::map<uint64_t, TracedCamera> &cameras);
    /**
     * The game camera's rule run on the hosted program's own inputs, as its
     * trace tells them at each pass (its mode, frames and their seconds,
     * angles, the object looked at and the ship's matrix), with the
     * player's craft's sphere and scales: the cameras it makes, by pass,
     * to compare with the program's (compareCameraTraces).
     */
    std::map<uint64_t, TracedCamera> chaseOnHosted(const std::map<uint64_t, TracedCamera> &hosted) const;
    /** The game camera between the cinematics. */
    const ChaseCamera &chaseCamera() const { return _chase; }

    /** The options' Tutorial, which the missions ask of (+0x660); on, as in a fresh copy of the game. */
    bool tutorial = true;

private:
    SolMap _map;
    std::vector<uint8_t> _mapBytes;
    World _world;
    std::unique_ptr<MissionHost> _mission;
    std::function<void(const std::string &)> _log;
    std::function<void(const std::string &)> _trace;
    uint64_t _cycles = 0;
    float _time = 0;
    // The room in the missions' process each object's position is given in (+0x350), by id; 0 for the zeros.
    std::map<int32_t, uint32_t> _positions;
    // A team's values the missions set (+0x44c: [0x766ca4 + 4 team] + 0x3c + 4 n), by team and n.
    std::map<std::pair<int32_t, int32_t>, uint32_t> _teamValues;
    std::unique_ptr<Cineractive> _director;
    // What +0x524 gives: a room standing for the director's object.
    uint32_t _directorRoom = 0;
    ScreenFade _fade;
    uint32_t _process = 0; // the room +0x288 gives back for a craft's AI
    const GameFiles *_files = nullptr;
    TraceAnswers _replay;
    std::vector<std::pair<uint64_t, TracedHit>> _givenHits;
    size_t _nextHit = 0;
    // How many of each slot's calls have been answered in each pass, for the replay.
    std::map<std::pair<uint64_t, int>, size_t> _replayed;
    // The key map's bindings, the keys held, and the flight channels as
    // they were held at the last cycle, for their presses.
    std::vector<KeyBinding> _bindings;
    std::set<uint32_t> _held;
    std::vector<uint8_t> _wasHeld;
    DirectControl _control;
    bool _flown = false;
    uint64_t _presses = 0;

    // The interface's: what it was given since the last cycle, and what it
    // has sent on, due at a cycle (by the cycles' count, from 1).
    struct Input {
        enum class Kind { kMove, kButton, kTarget, kWarp } kind = Kind::kMove;
        float x = 0;
        float y = 0;
        bool down = false;
    };
    struct Command {
        enum class Kind { kOrder, kUse, kWarp, kFire } kind = Kind::kOrder;
        uint64_t due = 0;
        int32_t target = 0;
        size_t type = 0;
    };
    std::vector<Input> _inputs;
    std::vector<Command> _commands;
    float _pointerX = 0;
    float _pointerY = 0;
    bool _pointerKnown = false;
    // Level along +z at first, whichever way the ship faces, as the hosted run's was measured.
    FreeCamera _camera;
    TargetKey _targetKey;
    ContextMenu _menu;
    std::optional<UiBox> _objectivesClose;
    bool _objectives = false;
    bool _flight = false; // the flight interface given back (+0x52c)
    int32_t _chosen = 0;  // the player's craft the interface has chosen ([0x790f8c])
    int32_t _picked = 0;
    int32_t _menuTarget = 0;
    float _fovY = 0.9f;
    float _reticule = 16;
    // The game camera, and its settings in the free mode, at the ship's
    // target and at an object of the interface's (SetupFreeCam,
    // SetupCombatCam, SetupTargetCam).
    ChaseCamera _chase;
    std::array<ChaseSettings, 3> _chaseSettings;
    // Whether its frames after the last cycle are still to be made, and that cycle's seconds.
    bool _chasePending = false;
    float _chaseDt = 0;
    // Free again, the frames it is still to be held at its object for, once counted.
    int _chaseHold = 0;
    bool _chaseHeld = false;
    // The hosted program's frames' seconds, by the pass that tells them.
    std::map<uint64_t, std::vector<float>> _cameraFrames;
    // The seconds of the game camera's frames before this cycle, and the object it looked at.
    std::vector<float> _chaseSeconds;
    Vec3 _chaseTarget = {0, 0, 0};
    // The director's answer for an object: its place (+0xe8) and its node's forward.
    CameraObject cameraObjects() const;
    // +0x3dc's flag ([0x72fea8]).
    bool _craftsFlag = true;
    // +0x328's count of the titles shown ([0x7988f8]).
    uint32_t _titles = 0;
    // The ObjectTracker elements of ui/scriptinterface.xml's ScriptInterfaceMode, by name.
    std::set<std::string> _trackers;

    // Reads what the interface lays out and its timers from the game's files.
    void readInterface(const GameFiles &files);
    // The interface's part of a cycle, after the mission's pass.
    void interfaceStep(float dt);
    void carryOut(const Command &c);
    // The object under the crosshair as the camera is now.
    int32_t pickNow() const;
    CrosshairView crosshairView() const;
    MenuTarget menuTarget(int32_t id) const;

    bool held(const KeyBinding &b) const;
    bool channelHeld(std::string_view channel) const;
    // The player's keys, before the world's step.
    void applyKeys();
    // The teams' strengths into the game's variables.
    void countStrengths();
    // The game camera's frames after the cycle, with no cinematic.
    void chaseStep(float dt);
    ChaseShip chaseShip(const GameObject &o) const;
    const ChaseSettings &chaseSettings(ChaseCamera::Mode mode) const;

    uint32_t positionOf(MissionHost &host, const GameObject *o);
    // A path by its name, compared exactly (0x4060c0, strcmp); -1 for none.
    int pathNamed(const std::string &name) const;
    // A live craft taking the mission's orders (0x4107a0, +0x33c), or null.
    GameObject *orderable(int32_t id);
};

} // namespace reluva::stlegacy
