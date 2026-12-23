// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "engines/idtech3/jk2/ghoul2_collision.h"
#include "engines/idtech3/jk2/font_set.h"
#include "engines/idtech3/jk2/ghoul2_instances.h"
#include "engines/idtech3/jk2/menu_defs.h"
#include "engines/idtech3/raven/ambient_sets.h"
#include "engines/idtech3/raven/strings.h"
#include "engines/idtech3/formats/bsp.h"
#include "engines/idtech3/formats/ghoul2.h"
#include "engines/idtech3/collision.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/client/cinematic_slots.h"
#include "engines/idtech3/client/scene.h"
#include "engines/idtech3/raven/savegame.h"
#include "engines/idtech3/server/server_world.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/formats/marks.h"
#include "engines/idtech3/formats/md3.h"
#include "engines/idtech3/audio/sound_system.h"
#include "engines/idtech3/audio/sounds.h"
#include "engines/idtech3/vm/vm_services.h"

#include <array>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::idtech3::raven {
class FeelForces;
} // namespace reluva::idtech3::raven
namespace reluva::idtech3::jk2 {
class ImmersionForces;
} // namespace reluva::idtech3::jk2

namespace reluva::idtech3::eliteforce {

// The save chunks are Raven's (Jedi Knight's single player has them too).
using raven::chunkId;
using raven::chunkName;
using raven::SaveReader;
using raven::SaveWriter;

/**
 * The parts of an entity the engine and the game share (the rest is
 * the game's own), as the original's server reads them: the entity
 * state (232 bytes), then these; byte offsets in the entity.
 */
struct SpEntityLayout {
    int32_t number = 0;
    int32_t modelIndex = 0xa0;
    int32_t solid = 0xb4;
    int32_t stateSize = 0xe8;
    int32_t client = 0xe8;
    int32_t inUse = 0xec;
    int32_t linked = 0xf0;
    int32_t svFlags = 0xf4;
    int32_t bmodel = 0xf8;
    int32_t mins = 0xfc;
    int32_t maxs = 0x108;
    int32_t contents = 0x114;
    int32_t absMin = 0x118;
    int32_t absMax = 0x124;
    int32_t currentOrigin = 0x130;
    int32_t currentAngles = 0x13c;
    int32_t owner = 0x148; // a pointer to the entity, not its number
};

/**
 * Elite Force's single-player game logic (the server side of
 * efgamex86.dll), run in the x86 interpreter, with the engine's side of the
 * interface it was built for (docs/engines/idtech3/games/stvef/systems/sp-interface.md):
 * the 40 functions GetGameAPI is handed, and calls into the 13 it hands
 * back. One player, client 0, as in the original.
 */
class SpGameHost {
public:
    /**
     * The game's functions, by their place in its table (after the API
     * version at 0).
     */
    enum Export : int {
        kInit = 1,
        kShutdown = 2,
        kWriteLevel = 3,
        kReadLevel = 4,
        kGameAllowedToSaveHere = 5,
        kClientConnect = 6,
        kClientBegin = 7,
        kClientUserinfoChanged = 8,
        kClientDisconnect = 9,
        kClientCommand = 10,
        kClientThink = 11,
        kRunFrame = 12,
        kConsoleCommand = 13,
    };
    static constexpr int32_t kApiVersion = 6;
    // Jedi Outcast 1.03's (its engine checks for it, 0x437708): the same
    // tables, the client game's calls numbered anew (jediCgameCall).
    static constexpr int32_t kJedi103ApiVersion = 7;
    static constexpr int32_t kFrameMs = 50;        // 20 frames a second, as the original's server
    static constexpr int32_t kSettleFrameMs = 100; // the frames run before anyone joins
    static constexpr int32_t kStartTimeMs = 1000;  // a level's time as the game starts
    static constexpr int32_t kLoadingMs = 1000;    // Jedi Outcast's: run while the player loads
    static constexpr uint32_t kMemory = 256u << 20;

    /** Where the shared parts of the game's entities are. */
    static constexpr SpEntityLayout kEntity{};
    // Jedi Outcast's: its entity state is 252 bytes, and the rest follows
    // it as Elite Force's does (jk2sp.exe's linkentity, 0x43a620).
    static constexpr SpEntityLayout kJediEntity{.stateSize = 0xfc,
                                                .client = 0xfc,
                                                .inUse = 0x100,
                                                .linked = 0x104,
                                                .svFlags = 0x108,
                                                .bmodel = 0x10c,
                                                .mins = 0x110,
                                                .maxs = 0x11c,
                                                .contents = 0x128,
                                                .absMin = 0x12c,
                                                .absMax = 0x138,
                                                .currentOrigin = 0x144,
                                                .currentAngles = 0x150,
                                                .owner = 0x15c};

    /** Over the game's files and the cvars it shares, which must outlive it. */
    SpGameHost(const SearchSet &files, CvarStore &cvars);
    ~SpGameHost();

    /**
     * Loads the DLL (efgamex86.dll's bytes, or with `jedi` Jedi Outcast's
     * jk2gamex86.dll's), runs its start-up and GetGameAPI, and checks the
     * version.
     */
    Error load(const std::vector<uint8_t> &dll, bool jedi = false);
    /** Whether it runs Jedi Outcast's game code. */
    bool jedi() const { return _jedi; }
    /** The game's API version: 6, or Jedi Outcast 1.03's 7. */
    int32_t apiVersion() const { return _apiVersion; }
    /** The DLL's name, for messages. */
    const char *dllName() const { return _jedi ? "jk2gamex86.dll" : "efgamex86.dll"; }
    /** Where the shared parts of the running game's entities are. */
    const SpEntityLayout &entityLayout() const { return _entity; }
    /** Jedi Outcast's light styles, as its client game last set them. */
    const LightStyleColors &lightStyles() const { return _lightStyles; }
    /**
     * Jedi Outcast's: the models to draw of the Ghoul2 instance whose
     * handle (a CGhoul2Info_v) is at `handleAddress`, posed for `time`
     * (ms); false if it has none.
     */
    bool ghoul2Drawn(uint32_t handleAddress, int32_t time, std::vector<Ghoul2Pose> &out);
    // For the Expansion Pack's game code, which Init tells more: where in
    // the level the player arrives (the spawn target maptransition named:
    // "maptransition <map> <target>"), and whether the level was reached
    // by a level change.
    std::string spawnTarget;
    bool loadTransition = false;
    /** Whether the game code is the Expansion Pack's (known once loaded). */
    bool expansion() const { return _expansion; }
    /**
     * Starts a level: the map's cvars, then the game's Init with the map's
     * entity text.
     * @param checksum The map file's (mapChecksum()).
     * @param loadMode 0 a new level, 1 a saved game being loaded, 2 an
     *        autosave (the game's Init and ClientConnect are told).
     */
    Error startLevel(const std::string &mapName, std::shared_ptr<const Bsp> map, int32_t checksum,
                     int32_t randomSeed = 0, int32_t loadMode = 0);
    /**
     * A map file's checksum as the original's engine makes it (MD4, its
     * four words XOR'd together), which the game is handed.
     */
    static int32_t mapChecksum(const std::vector<uint8_t> &file);
    /**
     * glconfig_t as the original engine fills it (5196 bytes, a 640 x 480
     * screen), for the client game and the menus.
     */
    static void writeGlconfigTo(x86::Cpu &cpu, uint32_t address);
    /**
     * The player joining (ClientConnect, then ClientBegin); `refused` gets
     * the game's reason if it says no.
     */
    Error connectPlayer(const std::string &userinfo, std::string &refused, int32_t loadMode = 0);
    /**
     * One server frame: the level time moves on and the game's RunFrame;
     * then, if `snapshot`, what the player sees is sent (made into a
     * snapshot for the client game). As the original's server, frames
     * caught up on together send one snapshot, after the last
     * (sendSnapshot()).
     */
    Error runFrame(bool snapshot = true);
    /** Makes a snapshot for the client game, if it's running. */
    void sendSnapshot() {
        if (_cgameRunning)
            makeSnapshot();
    }
    // Saved games (raven/savegame.h).
    /**
     * Where the game's own chunks go (AppendToSaveGame) and come from
     * (ReadFromSaveGame); none: it can't save or load.
     */
    void setSaveStream(SaveWriter *writer, SaveReader *reader) {
        _saveWriter = writer;
        _saveReader = reader;
    }
    /**
     * The game's WriteLevel and ReadLevel (`autosave`: the level's start,
     * carrying the player over).
     */
    ///@{
    Error writeLevel(bool autosave);
    Error readLevel(bool autosave);
    ///@}
    /**
     * The player's state into the playersave, playerammo`n` and
     * borgadapt`n` cvars, as before a level change.
     */
    void savePlayer();
    /**
     * The player state's address in the game's memory (0 if there's none
     * yet), and the player's health.
     */
    ///@{
    uint32_t playerState() const;
    int32_t playerHealth() const;
    ///@}
    /** The weapon in the player's hand (0 if there's no player yet). */
    int32_t playerWeapon() const;
    /** The weapons the player has, a bit for each (0 if there's no player yet). */
    uint32_t playerWeapons() const;
    static constexpr uint32_t kPsHealth = 0xbc; // stats[STAT_HEALTH]
    /** The level's time and configstrings, as a saved game being loaded has them. */
    ///@{
    void setLevelTime(int32_t ms) { _levelTime = ms; }
    // The area portals' open counts, as Jedi Outcast's saves keep them
    // (PRTS: areas x areas ints); setting them false if they don't fit.
    std::vector<uint8_t> areaPortalState() const;
    bool setAreaPortalState(const std::vector<uint8_t> &state);
    void replaceConfigstrings(const std::map<int32_t, std::string> &strings);
    ///@}

    /**
     * The game's GameAllowedToSaveHere(flag), which the menus ask through
     * the engine before opening (0 if the call fails).
     */
    uint32_t allowedToSaveHere(uint32_t flag);
    /**
     * A console command the engine doesn't know, for the game
     * (ConsoleCommand); `handled` gets whether it knew it.
     */
    Error consoleCommand(const std::string &text, bool *handled = nullptr);

    // The client game (the DLL's other half).
    /** The client game's vmMain commands. */
    enum CgameCommand : int {
        kCgInit = 0, // (serverCommandSequence)
        kCgShutdown = 1,
        kCgConsoleCommand = 2,
        kCgDrawActiveFrame = 3, // (serverTime, stereo)
        kCgCrosshairPlayer = 4,
        kCgCameraPos = 5, // (vec3 out) -> whether a camera is running
        // Jedi Outcast's datapad (jk2sp.exe's 0x40b790): its frame, then
        // the mission, weapons, inventory and Force powers pages.
        kCgDrawDataPadHud = 11,
        kCgDrawDataPadForcePowers = 15,
    };
    /**
     * A player's input, as SP's usercmd_t (28 bytes): server time 0,
     * buttons 4, weapon 8 (a byte), angles 12 (65536 a turn), forward,
     * right and up moves 24-26 (-127..127).
     */
    struct UserCommand {
        int32_t serverTime = 0;
        int32_t buttons = 0;
        uint8_t weapon = 0;
        std::array<int32_t, 3> angles{};
        int8_t forward = 0;
        int8_t right = 0;
        int8_t up = 0;
    };
    static constexpr int32_t kPlayerStateSize = 544;
    static constexpr int32_t kEntityStateSize = 232;
    static constexpr int32_t kUserCmdSize = 28;
    static constexpr int32_t kRefEntitySize = 152; // refEntity_t, as the original renderer copies it
    /**
     * The structures the client game is handed, as each engine lays them
     * out: Elite Force's sizes above, or Jedi Outcast's (jk2sp.exe's
     * GetSnapshot at 0x401120: a 948-byte player state at 48, the count at
     * 0x3e4, 252-byte entity states from 0x3e8, the command sequence at
     * 0xfff4; a 168-byte refEntity_t).
     */
    struct CgameLayout {
        int32_t playerState = kPlayerStateSize;
        int32_t entityState = kEntityStateSize;
        int32_t refEntity = kRefEntitySize;
        uint32_t snapshotSize = 0xea64;
        uint32_t snapshotCount = 0x250;
        uint32_t snapshotEntities = 0x254;
        uint32_t snapshotSequence = 0xea60;
        uint32_t viewHeight = 168; // in the player state
    };
    /** Jedi Outcast's (its view height: 0x2000e11c in jk2gamex86.dll adds it to the origin). */
    static constexpr CgameLayout kJediCgame{948, 252, 168, 0xfff8, 0x3e4, 0x3e8, 0xfff4, 176};
    /**
     * Starts the client game on the level (its CG_INIT: it registers what
     * it will draw), once the player has joined.
     */
    Error startClientGame();
    /**
     * The player's input for a moment (its server time set by the caller,
     * its weapon the client game's choice), which the server game acts on
     * at once (ClientThink), as the original's server does with each
     * command; the client game reads it back for its prediction.
     */
    Error clientThink(const UserCommand &cmd);
    /**
     * One frame of the client game (CG_DRAW_ACTIVE_FRAME) at `time`, the
     * player's time in the level.
     */
    Error drawClientFrame(int32_t time);
    /**
     * A command the player ran (a key's binding, the console): the client
     * game's if it knows it, else sent to the server game (ClientCommand),
     * as the original engine does.
     */
    Error clientConsoleCommand(const std::string &text);
    /**
     * The client game's loading screen into scene() and pictures(), from
     * inside its start (updateScreen).
     */
    Error drawLoadingFrame();
    // Jedi Outcast's weather commands from the client game (its call 89,
    // R_WorldEffectCommand: "rain init 500"...), for the renderer.
    std::function<void(const std::string &)> worldEffectCommand;
    // The engine's rand() (raven::CrtRandom), which the light amplification
    // goggles' call draws from (Jedi Outcast's call 64).
    std::function<int32_t()> engineRandom;
    // The level's contents at a point (the brushes', not the entities'), as
    // the renderer asks for the eye's; 0 without a level.
    int32_t worldContents(const Vec3f &point) const;
    /**
     * One of Jedi Outcast's datapad commands (kCgDrawDataPadHud to
     * kCgDrawDataPadForcePowers), for the menus' owner draws.
     * @param out gets what it drew, its shaders numbered in shaders().
     */
    Error drawDataPad(int command, std::vector<Picture> &out);
    // Called when the client game asks for the screen to be shown
    // (UpdateScreen, as it loads); none: nothing is shown.
    std::function<void()> updateScreen;
    /**
     * Whether the client game's camera (a scripted sequence's) is running,
     * and where it is (CG_CAMERA_POS).
     */
    bool cameraPosition(Vec3f &at);
    /** The weapon the client game has chosen (SetUserCmdValue), for commands. */
    uint8_t weaponSelect() const { return _clientWeapon; }
    /** As the client game sets it (SetUserCmdValue): for a replay. */
    void setWeaponSelect(uint8_t weapon) { _clientWeapon = weapon; }
    /** Whether startClientGame() has started the client game. */
    bool clientGameRunning() const { return _cgameRunning; }
    /** What the client game registered, by kind. */
    ///@{
    const HandleTable &models() const { return _models; }
    const HandleTable &shaders() const { return _shaders; }
    const HandleTable &skins() const { return _skins; }
    const HandleTable &sounds() const { return _sounds; }
    ///@}
    /**
     * What the last client frame drew: its scenes (each RenderScene's view
     * of the entities, polygons and lights added) and 2D pictures, as the
     * Holomatch client game's, for the same drawer.
     */
    ///@{
    const Scene &scene() const { return _lastScene; }
    const std::vector<Picture> &pictures() const { return _lastPictures; }
    ///@}
    // The screen capture the client game draws (R_DrawScreenShot) where
    // the level has no picture of its own, or while a saved game loads:
    // 256 x 256 RGBA, bottom row first, set by the page (the saved game's,
    // or the last frame before a level change); empty: none. And where the
    // last frame drew it: its rectangle (a negative height draws it the
    // right way up) after so many pictures.
    std::vector<uint8_t> screenShot;
    /** Where a frame drew the screen capture (see screenShot). */
    struct ScreenShotDraw {
        float x = 0;
        float y = 0;
        float w = 0;
        float h = 0;
        size_t picturesBefore = 0;
        // A video's frame drawn there instead (CIN_DrawCinematic): its
        // RGBA, cols x rows, rows top first; null for the capture.
        const std::vector<uint8_t> *rgba = nullptr;
        int cols = 0;
        int rows = 0;
    };
    /** Where the last client frame drew the screen capture, in order. */
    const std::vector<ScreenShotDraw> &screenShotDraws() const { return _lastShots; }
    // The videos the client game plays itself (Jedi Outcast's CIN_* calls,
    // 90 to 94); the page gives them their sound.
    CinematicSlots &cinematics() { return _cinematics; }
    // Whether a shader or picture can be found (R_RegisterShader gives 0
    // for one that can't, as the original's renderer); unset: all can.
    std::function<bool(const std::string &name)> shaderExists;
    /** A scene entity's model handle (refEntity_t's at 8); 0 if it's too short. */
    static int32_t entityModel(const SceneEntity &e);
    /**
     * The snapshots made so far (one each server frame once the client
     * game runs).
     */
    int32_t snapshotCount() const { return _snapshotNumber; }

    /** The level's time in ms. */
    int32_t levelTime() const { return _levelTime; }
    /**
     * Jedi Outcast's Ghoul2 clock (jk2sp.exe 0x450ea0): the client's time
     * while it's set, else the server's. Every Ghoul2 call that takes a
     * time reads this instead of the one it's given, as posing a model to
     * draw it does.
     */
    int32_t ghoul2Time() const { return _ghoul2Clocks[1] ? _ghoul2Clocks[1] : _ghoul2Clocks[0]; }
    /**
     * What the game's table says: its entities' address, how big each is,
     * how many are in use (0 until the game is loaded).
     */
    ///@{
    uint32_t entities() const;
    int32_t entitySize() const;
    int32_t entityCount() const;
    ///@}
    /** A field of an entity, at a byte offset (kEntity); 0 for an entity there isn't. */
    ///@{
    int32_t entityInt(int32_t number, int32_t offset) const;
    Vec3f entityVec(int32_t number, int32_t offset) const;
    ///@}
    /** The entities linked into the world. */
    const std::set<int32_t> &linked() const { return _serverWorld.linked(); }
    /** The configstrings set, by index. */
    const std::map<int32_t, std::string> &configstrings() const { return _configstrings; }
    /** The commands the game ran at the console, in order. */
    const std::vector<std::string> &consoleCommands() const { return _consoleCommands; }
    /** What the game sent to clients, in order: the client (-1 for all) and the command. */
    const std::vector<std::pair<int32_t, std::string>> &serverCommands() const { return _serverCommands; }
    /** How many times the game called each of the engine's functions. */
    std::map<int, int> callCounts() const { return _callCounts.map(); }
    /**
     * The same for the client game's system calls (the server game calls
     * into its client half too: they share the DLL), and those not yet
     * answered.
     */
    ///@{
    std::map<int, int> cgameCallCounts() const { return _cgameCallCounts.map(); }
    const std::map<int, int> &cgameUnhandled() const { return _cgameUnhandled; }
    ///@}

    /** The interpreter the DLL runs in, its process and the DLL's module (valid after load()). */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    const x86::Win32Process::Module *module() const { return _module; }
    ///@}

    // Where the client game's sounds play (none: silent; their lengths are
    // still known, for the game's timing).
    SoundSystem *soundSystem = nullptr;
    /** The game's sounds, read as it asks for them. */
    SoundLibrary &soundLibrary() { return _soundLibrary; }
    // Where the client game's force feedback goes: Elite Force's and Jedi
    // Outcast 1.02a's numbered effects, 1.03's named ones (none: ignored).
    raven::FeelForces *feelForces = nullptr;
    jk2::ImmersionForces *immersionForces = nullptr;

    // Voices starting and ending, for following a scene's timing: a line
    // of text for each ("+12 sound/... 3400 ms", "-12", or why one isn't
    // counted).
    std::function<void(const std::string &)> voiceLog;

    // What the game prints (Printf).
    std::function<void(const std::string &)> print;
    // Each server command as the client game takes it, its number and
    // text ("serverCommand: 16 : cs 907 \"explore\"\n"); unset, none.
    std::function<void(const std::string &)> serverCommandLog;
    // The clock the game's code reads (milliseconds: GetTickCount,
    // timeGetTime, the engine's Milliseconds, Init's start-up time). Unset,
    // the real one; set before load() for runs that repeat exactly (the
    // engine tests).
    std::function<uint32_t()> clock;
    // The install whose mods "$modlist" lists (the Expansion Pack's
    // FS_GetFileList), and its base game's folder. None listed without it.
    std::filesystem::path modInstall;
    std::string modBaseDir;
    // Each call the game makes to the engine: its slot and the address it
    // was called from.
    std::function<void(int slot, uint32_t from)> trace;

private:
    Error callGame(int exportIndex, const std::vector<uint32_t> &args, uint32_t *result = nullptr);
    void addImports();
    // The client game's system calls (dllEntry's function): syscall(number, args...).
    // The client game's call (its number from the stack, or `number`: a
    // Jedi Outcast call handled as Elite Force's of that number).
    uint32_t cgameCall(x86::Cpu &c, int number = -1);
    CgameLayout _cg;
    void playAmbient(const std::vector<raven::AmbientSets::Sound> &sounds);
    void writeVmCvar(uint32_t address, const CvarStore::Cvar &cv);
    uint32_t fsOpen(x86::Cpu &c, uint32_t path, uint32_t handleAddress, uint32_t mode);
    uint32_t fsRead(x86::Cpu &c, uint32_t buffer, uint32_t length, uint32_t handle);
    uint32_t fsWrite(x86::Cpu &c, uint32_t buffer, uint32_t length, uint32_t handle);
    void import(int slot, const std::function<uint32_t(x86::Cpu &)> &fn);
    // Text into emulated memory (freed when the level ends).
    uint32_t text(const std::string &s);
    // The engine's cvar structures the game holds pointers to, kept up to
    // date: name 0, text 4, default 8, latched 12, flags 16, modified 20,
    // modification count 24, value 28, integer 32.
    uint32_t cvarStructure(const std::string &name);
    void syncCvars();
    int32_t entityNumber(uint32_t address) const;
    uint32_t entityAddress(int32_t number) const;
    Vec3f readVec(uint32_t address) const;
    void writeVec(uint32_t address, const Vec3f &v);
    float readFloat(uint32_t address) const;
    void linkEntity(uint32_t address);
    void unlinkEntity(uint32_t address);
    // A trace's result in the game's memory: Quake III's trace_t, and for
    // Jedi Outcast its Ghoul2 records after it (`hits`, the rest free).
    void writeTrace(uint32_t results, const TraceResult &t, int32_t hit,
                    const std::vector<jk2::Ghoul2Hit> *hits = nullptr);
    // A trace stopped at entity `n`'s box, tried against its Ghoul2 models'
    // triangles as jk2sp.exe's clip does (0x43abc0): false if none is met.
    bool ghoul2Collide(int32_t n, const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs,
                       jk2::Ghoul2Trace type, int lod, bool replaced, std::vector<jk2::Ghoul2Hit> &hits,
                       TraceResult &t);
    // Entity `n` as the server's world sees it (its shape, its place).
    bool entityShape(int32_t n, EntityShape &out) const;
    ServerWorld::Placement entityPlacement(int32_t n) const;
    std::string infoString(int32_t flag) const;

    const SearchSet &_files;
    CvarStore &_cvars;
    SoundLibrary _soundLibrary{_files};
    raven::AmbientSets _ambient;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    const x86::Win32Process::Module *_module = nullptr;
    uint32_t _imports = 0;
    uint32_t _exports = 0;
    uint32_t _voiceVolume = 0;
    uint32_t _argvBuffer = 0;
    // The Expansion Pack's game code, whose engine's table has two more
    // functions (docs/engines/idtech3/games/stvef/systems/sp-interface.md): where each goes.
    bool _expansion = false;
    // Jedi Outcast's (docs/engines/idtech3/games/jk2/systems/sp-interface.md):
    // the Expansion Pack's table, Malloc's tag and zeroing, then Ghoul2's
    // functions (jk2/sp_game_calls.cpp); its own client game calls.
    bool _jedi = false;
    int32_t _apiVersion = kApiVersion;
    SpEntityLayout _entity = kEntity;
    void addJediImports();
    uint32_t jediCgameCall(x86::Cpu &c);
    void writeJediGlconfig(uint32_t address);
    std::unique_ptr<jk2::FontSet> _fonts; // made with the first font
    raven::StringTable _strings;
    bool _stringsLoaded = false;
    LightStyleColors _lightStyles{};   // as the client game sets them, full to start
    std::array<float, 3> _cmdAngles{}; // SetUserCmdAngles
    // The engine's menus (calls 97-107, 111) and the menu file being read:
    // its text (kept for the lexer), the copy the client game is handed,
    // and where each token it asks for is put.
    jk2::MenuDefs _menuDefs;
    std::string _menuText;
    std::unique_ptr<Lexer> _menuLexer;
    uint32_t _menuBuffer = 0;
    uint32_t _menuToken = 0;
    // Ghoul2 (jk2/sp_ghoul2.cpp): the instances the engine owns, each a
    // Visual C++ 6 vector of CGhoul2Info in the game's memory, handed out
    // through the array object at _g2Array.
    void addGhoul2Imports();
    // A Ghoul2 engine function's slot by its name, -1 if none.
    static int jediGhoul2Slot(std::string_view name);
    void addGhoul2Array();
    void freeGhoul2Models(uint32_t vector);
    uint32_t ghoul2Vector(uint32_t handleAddress) const;
    // Whether a CGhoul2Info_v has a model in use (model index not -1).
    bool ghoul2HasModels(uint32_t handleAddress) const;
    // G2_SetModels(CGhoul2Info_v &, models, skins): each model in use
    // given its skin, the skin list's entry at its custom skin (0x453180).
    void ghoul2SetSkins(uint32_t handleAddress, uint32_t skinList);
    // The records of instance `handle` (its vector at `vector`) given to the
    // posing code (_g2Pose), when they've changed since last time.
    void syncGhoul2Pose(int32_t handle, uint32_t vector);
    std::unique_ptr<jk2::Ghoul2Instances> _g2Pose;
    std::map<int32_t, uint64_t> _g2PoseHashes; // handle -> its records' hash when last given
    uint32_t vectorCount(uint32_t vector, uint32_t elementSize) const;
    uint32_t vectorAt(uint32_t vector, uint32_t elementSize, uint32_t index) const;
    uint32_t vectorGrow(uint32_t vector, uint32_t elementSize, uint32_t count);
    void vectorFree(uint32_t vector);
    // A Ghoul2 model's files, read once: its mesh and its skeleton.
    struct Ghoul2Files {
        GlmModel mesh;
        GlaSkeleton skeleton;
        bool hasSkeleton = false;
    };
    const Ghoul2Files *ghoul2Files(const std::string &name);
    // A model's files by a CGhoul2Info's file name; none if unreadable.
    const Ghoul2Files *ghoul2FilesOf(uint32_t info);
    // A bone's place in a model's override list (CGhoul2Info's mBlist):
    // found, or (`add`) made; -1 if the skeleton has no such bone.
    int32_t ghoul2BoneRecord(uint32_t info, const std::string &bone, bool add);
    // A bone record's angle override and animation, as SetBoneAngles and
    // SetBoneAnim set them (by its place in the list).
    bool ghoul2SetAngles(x86::Cpu &c, uint32_t info, int32_t record, int firstArg);
    bool ghoul2SetAnimation(x86::Cpu &c, uint32_t info, int32_t record, int firstArg);
    bool ghoul2GetAnimation(x86::Cpu &c, uint32_t info, int32_t record, int firstArg);
    // One of the Ghoul2 clocks set (0 the server's, 1 the client's).
    void setGhoul2Clock(int32_t time, int clock);
    // `count` bone records from `first`, just loaded: each turned one's
    // drawn matrix made its turn's where it's zero.
    void fillDrawnMatrices(uint32_t first, uint32_t count);
    // A bone record's flags cleared (`mask`), and the record given back
    // (its bone -1) once it has none left.
    bool ghoul2ClearBone(uint32_t info, int32_t record, int32_t mask);
    std::map<std::string, std::unique_ptr<Ghoul2Files>> _g2Files; // by name, lower case; none if unreadable
    uint32_t _g2Array = 0;
    std::map<int32_t, uint32_t> _g2AnimNames; // model handle -> its skeleton's name, in the game's memory
    std::map<std::pair<int32_t, int>, uint32_t> _g2SurfaceNames; // (model, surface): its name, in the game's memory
    std::map<int32_t, uint32_t> _g2Instances;                    // handle -> vector
    int32_t _g2Next = 1;
    int importPosition(int slot) const;
    std::shared_ptr<const Bsp> _map;
    LightGrid _lightGrid;
    std::unique_ptr<MarkSurfaces> _marks; // made on the first mark
    std::unique_ptr<CollisionWorld> _world;
    std::unique_ptr<AreaPortals> _areaPortals;
    ServerWorld _serverWorld; // the entities linked, and moves against them
    std::vector<uint32_t> _levelText;
    struct MirroredCvar {
        uint32_t address = 0;
        uint32_t text = 0;
        int32_t modificationCount = -1;
    };
    std::map<std::string, MirroredCvar> _cvarMirrors; // by lower-case name
    uint64_t _cvarChangesSynced = ~uint64_t(0);       // the store's changes() when last synced
    GameFiles _openFiles;
    std::vector<std::string> _args;
    std::map<int32_t, std::string> _configstrings;
    std::map<int32_t, std::string> _userinfo;
    std::vector<std::string> _consoleCommands;
    std::vector<std::pair<int32_t, std::string>> _serverCommands;
    std::vector<size_t> _toClient; // those for the player (0, or -1: everyone), in order
    void addServerCommand(int32_t to, std::string text);
    SaveWriter *_saveWriter = nullptr;
    SaveReader *_saveReader = nullptr;
    CallCounts _callCounts;
    CallCounts _cgameCallCounts;
    std::map<int, int> _cgameUnhandled;
    // Voices playing (sounds on CHAN_VOICE, 3, or CHAN_VOICE_ATTEN, 4), by
    // entity: what the game reads in VoiceVolume (import slot 37) to know
    // a line is still being spoken (its scripts wait for it) and to move
    // the speaker's mouth, as the original's sound code fills it.
    struct Voice {
        std::shared_ptr<const audio::Sound> sound;
        int32_t startMs = 0;
        float average = 0; // the sound's peak (its largest sample's high byte), its thresholds' scale
    };
    std::map<int32_t, Voice> _voices;
    void startVoice(int32_t entity, const std::string &name);
    void updateVoiceVolumes();
    // The client game.
    struct Snapshot {
        int32_t number = 0;
        int32_t serverTime = 0;
        int32_t serverCommandSequence = 0;
        int32_t commandNumber = 0;
        std::array<uint8_t, 32> areaMask{};
        std::vector<uint8_t> playerState;
        std::vector<std::vector<uint8_t>> entities;
    };
    void makeSnapshot();
    // The snapshot's area mask for a view from `eye`: a bit for each area
    // not joined to the one it's in.
    std::array<uint8_t, 32> hiddenAreas(const Vec3f &eye) const;
    // What a brush model's brushes and curves hold, together.
    int32_t brushModelContents(int model) const;
    std::vector<int32_t> visibleEntities(const Vec3f &eye);
    void writeSnapshot(uint32_t address, const Snapshot &snap);
    void writeGameState(uint32_t address);
    void writeGlconfig(uint32_t address);
    void writeUserCommand(uint32_t address, const UserCommand &cmd);
    void tokenize(const std::string &text);
    void clientTrace(x86::Cpu &c, bool transformed);
    bool _cgameRunning = false;
    bool _inUpdateScreen = false;
    uint32_t _cgameVmMain = 0;
    std::vector<Snapshot> _snapshots; // the last 32, by number
    int32_t _snapshotNumber = 0;
    std::vector<UserCommand> _commands = std::vector<UserCommand>(64);
    int32_t _commandNumber = 0;
    uint8_t _clientWeapon = 0;
    std::vector<std::string> _clientCommands; // AddCommand's names
    HandleTable _models;
    HandleTable _shaders;
    HandleTable _skins;
    HandleTable _sounds;
    int32_t registerSkin(const std::string &name);
    std::map<int32_t, int> _skinFaces; // by skin handle: the -1 to -8 skins after it
    Scene _scene;
    Scene _lastScene;
    std::vector<Picture> _pictures;
    std::vector<Picture> _lastPictures;
    std::vector<ScreenShotDraw> _shots;
    std::vector<ScreenShotDraw> _lastShots;
    CinematicSlots _cinematics{_files};
    std::array<float, 4> _color{1, 1, 1, 1};
    std::map<int32_t, std::shared_ptr<Md3Model>> _md3s; // by model handle, loaded for tags and bounds
    const Md3Model *md3(int32_t handle);
    std::vector<std::pair<Vec3f, Vec3f>> _tempBoxes; // CM_TempBoxModel's box
    static constexpr uint32_t kTempBoxModel = 255;
    int32_t _levelTime = 0;
    std::array<int32_t, 2> _ghoul2Clocks{}; // the server's, the client's (ms)
    uint64_t _startMs = 0;
};

/**
 * The Expansion Pack engine's FS_GetFileList (its import 16; 0x415700 in
 * its stvoy.exe): the files under `path` ending in `extension` (any, if
 * empty), named from just past the path. Paks' files up to one folder
 * below it ("sub/name.npc"), in search order and each pak's own order;
 * loose files from the folder itself only. A name already listed (any
 * case) is left out.
 */
std::vector<std::string> expansionFileList(const SearchSet &files, std::string_view path, std::string_view extension);
/**
 * The names into a buffer of `size` bytes as that engine writes them: each
 * with its NUL, the list ended by an empty name. One that doesn't fit is
 * skipped (a shorter one later may still fit), at most 4095.
 * @return How many were written.
 */
uint32_t packFileList(const std::vector<std::string> &names, uint32_t size, std::vector<uint8_t> &out);

// Saving and loading a game (docs/engines/idtech3/games/stvef/systems/sp-interface.md,
// "Saved games"), in the original engine's two steps each.

/** What a saved game holds before its level: its description, map and picture. */
struct SaveHeader {
    std::string comment;
    std::string map;
    std::vector<uint8_t> shot; // 256 x 256 RGBA, bottom row first
    bool autosave = false;
};
/**
 * The engine's chunks before the level, from `header` and the cvars kept
 * with a save (those flagged 2); for an autosave, the player carried over
 * from the level before (its cvars).
 */
void writeSaveHeader(SaveWriter &w, const CvarStore &cvars, const SaveHeader &header);
/**
 * But for an autosave, the level's time and configstrings; then the game's
 * WriteLevel.
 */
Error writeSaveLevel(SaveWriter &w, SpGameHost &game, bool autosave);
/**
 * The engine's chunks before the level: the comment, picture and map, the
 * cvars kept (set into `cvars`), then GAME and, for an autosave, the player
 * carried over (set too).
 */
Error readSaveHeader(SaveReader &r, CvarStore &cvars, SaveHeader &out);
/**
 * Once the level has started (load mode 1, or 2 for an autosave) with
 * `r` as its save stream: but for an autosave, the time and configstrings;
 * then the game's ReadLevel.
 */
Error readSaveLevel(SaveReader &r, SpGameHost &game, bool autosave);

/**
 * Which game code wrote a saved game. 1.0's and 1.1's write the same
 * chunks; the Expansion Pack's player chunk (the game's first, GCLI) is
 * longer (3364 bytes to 2720), and neither reads the other's saves.
 */
enum class SaveKind { kOriginal, kExpansion };
/**
 * Which game code wrote a saved game, told by its GCLI chunk's length;
 * nothing for a file that isn't a saved game or has no GCLI.
 */
///@{
std::optional<SaveKind> saveKind(std::istream &in);
std::optional<SaveKind> saveKind(const std::vector<uint8_t> &file);
///@}

} // namespace reluva::idtech3::eliteforce
