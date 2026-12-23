// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"
#include "engines/idtech3/eliteforce/game_layout.h"
#include "engines/idtech3/client/bindings.h"
#include "engines/idtech3/botlib/bot_library.h"
#include "engines/idtech3/formats/bsp.h"
#include "engines/idtech3/collision.h"
#include "engines/idtech3/server/server_world.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/formats/entities.h"
#include "engines/idtech3/games.h"
#include "engines/idtech3/jk2/ghoul2_instances.h"
#include "engines/idtech3/raven/roff.h"
#include "engines/idtech3/vm/qvm.h"
#include "engines/idtech3/vm/vm_services.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::idtech3::eliteforce {

/**
 * Elite Force's game logic (vm/qagame.qvm, the server side of Holomatch)
 * run with the engine side of its system calls, in Elite Force's
 * numbering (docs/engines/idtech3/games/stvef/systems/syscalls.md): its
 * levels, the players and bots in them, and what it tells them. Calls
 * not implemented yet are counted in unhandled().
 */
class GameHost {
public:
    /**
     * vmMain's commands (Quake III's order; Init confirmed on Elite
     * Force's qagame.qvm).
     */
    enum Command : int32_t {
        kInit = 0, // (levelTime, randomSeed, restart)
        kShutdown = 1,
        kClientConnect = 2,
        kClientBegin = 3,
        kClientUserinfoChanged = 4,
        kClientDisconnect = 5,
        kClientCommand = 6,
        kClientThink = 7,
        kRunFrame = 8, // (levelTime)
        kConsoleCommand = 9,
        kBotAiStartFrame = 10,
    };

    /**
     * Over the game's files and the server's cvars, which must outlive it.
     * @param game Whose game module it runs, Elite Force's or Jedi
     *     Outcast's multiplayer one, numbered and laid out as that game's.
     * @param release Jedi Outcast's, whose engines number the game's calls
     *     and lay out its player state differently.
     */
    GameHost(const SearchSet &files, CvarStore &cvars, GameCode game = GameCode::kEliteForce,
             JediRelease release = JediRelease::k102a);

    /**
     * Reads the game module (vm/qagame.qvm; Jedi Outcast's
     * vm/jk2mpgame.qvm), and tells its layout (layout()).
     */
    Error load();
    /**
     * Starts a level: sets the map's cvars, hands the game its entity
     * text (the BSP's entity lump) and calls Init, then runs a few frames
     * as the original server does to let things settle. The map is also
     * what things collide with.
     */
    Error startLevel(const std::string &mapName, std::shared_ptr<const Bsp> map, int32_t randomSeed = 0);
    /**
     * One server frame (kFrameMs): a delayed map_restart if it's due, the
     * bots' thinking, then the game's RunFrame and the commands it queued.
     */
    Error runFrame();
    /**
     * A player joining, as the original server does it: their userinfo
     * (an info string: \\name\\...\\model\\...), then ClientConnect,
     * which may refuse them (`refused` gets the game's reason), then
     * ClientBegin (beginClient), which puts them in the level.
     */
    ///@{
    Error connectClient(int32_t clientNum, const std::string &userinfo, std::string &refused);
    Error beginClient(int32_t clientNum);
    ///@}
    /**
     * map_restart, done now: the game code restarted in place and
     * everyone back in the level (a full change to the same map, through
     * takeRequestedMap(), if the game type or player count changed).
     */
    Error restartLevel();
    /** How many restarts there have been (the server tells players of each). */
    int restarts() const { return _restarts; }
    /**
     * What the original's map commands set before the level starts:
     * spmap and spdevmap make it a solo match (g_gametype 2, no warmup,
     * room for 8), and the bots already there leave; map and devmap end a
     * solo match's game type (free for all), devmap's bots leaving too.
     * @return Whether the bots leave.
     */
    static bool applyMapCommand(CvarStore &cvars, std::string_view verb);
    /**
     * A level the game or a player asked for (map, devmap), for the page to
     * load and hand to changeLevel(): whether there's one, and taking it
     * (empty if none).
     */
    ///@{
    bool levelRequested() const { return !_requestedMap.empty(); }
    std::string takeRequestedMap() { return std::exchange(_requestedMap, std::string()); }
    ///@}
    /**
     * A new level: the game code started afresh on it and everyone
     * connected again; `players` gets the players (not bots), who are put
     * in the level when they've loaded it.
     */
    Error changeLevel(const std::string &mapName, std::shared_ptr<const Bsp> map, int32_t randomSeed,
                      std::vector<int32_t> &players);
    /** The level running. */
    const std::string &mapName() const { return _mapName; }
    /** A player's settings changed (their userinfo, ClientUserinfoChanged). */
    Error userinfoChanged(int32_t clientNum, const std::string &userinfo);
    /** A player leaving (ClientDisconnect); their slot is free again. */
    Error disconnectClient(int32_t clientNum);
    /** Whether no player or bot has slot `clientNum`. */
    bool clientSlotFree(int32_t clientNum) const { return !_clientsInUse.count(clientNum); }
    /**
     * Keeps a client number from bots (BotAllocateClient): the local
     * player's, who joins after the level has started and the game has
     * added a solo match's bots.
     */
    void reserveClient(int32_t clientNum) { _reserved.insert(clientNum); }
    /** Whether a client is one of the bots. */
    bool isBot(int32_t clientNum) const { return _botClients.count(clientNum) != 0; }
    /**
     * A player's input for one moment, as usercmd_t: Elite Force's (24
     * bytes, see docs/engines/idtech3/games/stvef/systems/syscalls.md), Quake III's fields with the
     * buttons before the angles, or Jedi Outcast's, with the force power,
     * inventory item and generic command it selects.
     */
    struct UserCommand {
        int32_t serverTime = 0;          // ms, the level time it applies to
        std::array<int32_t, 3> angles{}; // view pitch, yaw, roll: 65536 = a full turn
        int32_t buttons = 0;
        uint8_t weapon = 0;
        // -127..127
        int8_t forward = 0;
        int8_t right = 0;
        int8_t up = 0;
        uint8_t forceSelect = 0;
        uint8_t inventorySelect = 0;
        uint8_t genericCommand = 0;
    };
    /**
     * Hands the game a player's command and lets it act on it (ClientThink,
     * which reads it with GetUsercmd), as the server does for each
     * command a client sends.
     */
    Error clientThink(int32_t clientNum, const UserCommand &cmd);
    /**
     * A command a player sent the server ("say hello", "kill"...), which
     * the game reads with Argc and Argv (ClientCommand).
     */
    Error clientCommand(int32_t clientNum, const std::string &text);
    /**
     * A command typed at the server's console that the engine doesn't
     * know ("addbot munro 3", "kick"...), handed to the game
     * (ConsoleCommand); `handled` gets whether the game knew it.
     */
    Error serverCommand(const std::string &text, bool *handled = nullptr);
    /** The bots (clients the game asked for with BotAllocateClient). */
    const std::set<int32_t> &botClients() const { return _botClients; }
    /** The bot library the game's bots use. */
    botlib::BotLibrary &botLibrary() { return _bots; }
    /**
     * Each system call of the bot library's ranges (200 on) with its first
     * arguments the first few times it was made, for finding out what
     * Elite Force's numbers are.
     */
    const std::map<int, std::vector<std::vector<int32_t>>> &botCallSamples() const { return _botCallSamples; }
    /**
     * Writes a command into game code's memory, laid out as usercmd_t:
     * Elite Force's server time 0, buttons 4 and weapon 5 (a byte each),
     * angles 8, forward, right and up moves 20-22; Jedi Outcast's server
     * time 0, angles 4, buttons 16, then a byte each: weapon, force power,
     * item, generic command, forward, right, up.
     */
    static void writeUserCommand(Qvm &vm, int32_t address, const UserCommand &cmd,
                                 const GameLayout &layout = kLayout10);
    /** vmMain(command, args...). */
    Error call(int32_t command, const std::vector<int32_t> &args, int32_t &result);

    /** The game's program. */
    Qvm &vm() { return _vm; }
    /** The level's time in ms, kFrameMs on each frame. */
    int32_t levelTime() const { return _levelTime; }
    /**
     * The layout the game code was built with (1.0 or patch 1.2's), known
     * once it's loaded.
     */
    const GameLayout &layout() const { return _layout; }

    /** What the game has told the engine (LocateGameData). */
    struct GameData {
        int32_t entities = 0;   // address of the entity array
        int32_t count = 0;      // entities in use so far (the highest + 1)
        int32_t entitySize = 0; // bytes per entity
        int32_t clients = 0;    // address of the client array
        int32_t clientSize = 0;
    };
    /** What the game has told the engine of its entities and clients. */
    const GameData &gameData() const { return _gameData; }
    /**
     * A field of an entity, read from the game's memory at a byte offset
     * (see GameLayout); 0 for an entity there isn't.
     */
    ///@{
    int32_t entityInt(int32_t number, int32_t offset);
    Vec3f entityVec(int32_t number, int32_t offset);
    ///@}
    /**
     * A field of a client (gclient_t, which starts with the player state);
     * 0 for an offset past the client's size.
     */
    int32_t clientInt(int32_t clientNum, int32_t offset);
    /** How many snapshots have been made (snapshot()), for counting. */
    int snapshotsMade() const { return _snapshotsMade; }
    /** A vector field of a client, as clientInt. */
    Vec3f clientVec(int32_t clientNum, int32_t offset);
    /** The one or two areas entity `n`'s box touched when last linked (-1 for none). */
    std::pair<int, int> entityAreas(int32_t n);
    /** Whether two areas join up through open doors. */
    bool areasConnected(int area1, int area2) const;
    /**
     * A trace as the game's Trace call makes it: the world and (unless
     * `entities` is false) linked entities; `hit` gets what stopped it
     * (an entity number, 1022 the world, 1023 nothing). With `capsule`,
     * Jedi Outcast's capsule trace (CollisionWorld::trace).
     */
    TraceResult traceMove(const Vec3f &start, const Vec3f &mins, const Vec3f &maxs, const Vec3f &end,
                          int32_t passEntity, int32_t mask, int32_t &hit, bool entities = true, bool capsule = false);
    /**
     * What the server sends a player each frame: the level time, their
     * player state and the entities they can see, copied byte for byte
     * from the game's memory (the start of their client, as long as the
     * layout's player state; the start of each entity, as long as its
     * entity state), and how many commands the game has sent them so far.
     */
    struct Snapshot {
        int32_t serverTime = 0;
        std::vector<uint8_t> playerState;
        std::vector<std::vector<uint8_t>> entities; // entity states, in entity order
        int32_t serverCommandSequence = 0;
        // The server message it came in (from a server elsewhere or a
        // demo), which the client game numbers it by; 0 for one of our
        // own server's, numbered as they come.
        int32_t messageNum = 0;
        // A bit set for each area the player's isn't joined to (behind a
        // closed door), as the original's server works it out; the client
        // game hands it to the renderer.
        std::array<uint8_t, 32> areaMask{};
        // 2: sent while the player is still loading the level (not
        // active); 4: changes with each level; 1: delayed by the rate.
        int32_t snapFlags = 0;
    };
    /** Milliseconds a server frame: 20 a second, Quake III's default sv_fps. */
    static constexpr int32_t kFrameMs = 50;
    // 1.0's; see layout()
    static constexpr int32_t kPlayerStateSize = 460;
    static constexpr int32_t kEntityStateSize = 204;
    /**
     * A word of the player state the original's network protocol doesn't
     * send, which snapshots carry as 0.
     */
    static constexpr int32_t kPlayerStateServerOnly = 48;
    /** The snapshot for a client now. */
    Snapshot snapshot(int32_t clientNum);
    /**
     * Jedi Outcast's ROFF system, which a client game in the same program
     * shares (the numbers the server puts in events are the client's too).
     */
    const std::shared_ptr<raven::RoffSystem> &roffs() const { return _roffs; }
    /**
     * Where svFlags is in Elite Force's entities (208 or 212: one of the
     * two words between `linked` and `bmodel`), the layout's if it knows,
     * else found from the entities themselves; and the evidence: how many
     * linked entities have flags at each.
     */
    ///@{
    int32_t svFlagsOffset();
    std::pair<int, int> svFlagsEvidence();
    ///@}
    /** How many times each system call has been made since the start. */
    std::map<int, int> callCounts() const { return _callCounts.map(); }
    /** Entity numbers linked into the world (LinkEntity), not unlinked since. */
    const std::set<int32_t> &linked() const { return _serverWorld.linked(); }
    /**
     * The files the game code and its bots have read since the level
     * started (the map is handed over, not read), by name.
     */
    const std::set<std::string> &filesRead() const { return _filesRead; }
    /**
     * The map's areas (cut by its doors' portals), and how many times
     * InPvs said no only because a closed door stood between.
     */
    ///@{
    int areaCount() const { return _world ? _world->areaCount() : 0; }
    int closedDoorBlocks() const { return _closedDoorBlocks; }
    ///@}
    /** The configstrings the game has set (0 and 1 the server's info), by index. */
    const std::map<int32_t, std::string> &configstrings() const { return _configstrings; }
    /**
     * What the game sent to clients (SendServerCommand), in order: the
     * client (-1 for all) and the command text.
     */
    const std::vector<std::pair<int32_t, std::string>> &serverCommands() const { return _serverCommands; }
    /** Clients the game dropped, with its reason. */
    const std::map<int32_t, std::string> &dropped() const { return _dropped; }
    /** Every DropClient, in order: the client and the reason. */
    const std::vector<std::pair<int32_t, std::string>> &drops() const { return _drops; }
    /** Entity `number`'s state (its first 204 bytes); empty if there's none. */
    std::vector<uint8_t> entityState(int32_t number);
    /** Commands the game ran (SendConsoleCommand), in order. */
    const std::vector<std::string> &consoleCommands() const { return _consoleCommands; }

    std::function<void(const std::string &)> print;
    /** The last of what the game has printed (4 to 8 KB), whether or not `print` is set. */
    const std::string &log() const { return _log; }
    /** Calls not implemented yet: number -> how many times. */
    const std::map<int, int> &unhandled() const { return _unhandled; }
    std::function<void(int number, const int32_t *args)> trace;

private:
    bool _changingLevel = false; // startLevel called by changeLevel
    int32_t systemCall(Qvm &vm, int number, const int32_t *args);
    // The next token of the entity text, the way the original parses it:
    // a quoted string, or anything up to white space. Empty at the end.
    int32_t entityNumber(int32_t address) const;
    std::string infoString(int32_t flag) const;
    void updateInfoConfigstrings();
    int32_t entityAddress(int32_t number) const;
    Vec3f readVec(int32_t address);
    void writeVec(int32_t address, const Vec3f &v);
    void linkEntity(int32_t address);
    // Whether the box (or, `capsule`, the capsule in it) at mins-maxs
    // touches entity `n` (EntityContact).
    int32_t entityContact(const Vec3f &mins, const Vec3f &maxs, int32_t n, bool capsule);
    void clipMove(int32_t results, const Vec3f &start, const Vec3f &mins, const Vec3f &maxs, const Vec3f &end,
                  int32_t passEntity, int32_t mask, bool capsule = false);
    int32_t pointContents(const Vec3f &point, int32_t passEntity);
    // The bot library's calls (game_bots.cpp).
    int32_t botCall(Qvm &vm, int number, const int32_t *args);
    // Jedi Outcast's calls beyond those it numbers as Elite Force's (39 on:
    // ROFF, string packages, maths, the bot library's, Ghoul2's).
    int32_t jk2Call(Qvm &vm, int number, const int32_t *args);
    void runBotFrame();
    void runQueuedConsoleCommands();
    bool engineCommand(const std::vector<std::string> &words);
    Error reloadGame();
    Error reconnectClients(const std::set<int32_t> &clients, bool beginHumans);
    std::vector<int32_t> botSnapshotEntities(int32_t clientNum);
    // What a snapshot for a player holds (in entity order), and from where
    // they look.
    std::vector<int32_t> visibleEntities(int32_t clientNum);
    Vec3f eyeOf(int32_t clientNum);
    // Entity `n` as the server's world sees it.
    bool entityShape(int32_t n, EntityShape &out);

    const SearchSet &_files;
    CvarStore &_cvars;
    GameCode _game;
    JediRelease _release;
    Qvm _vm;
    VmFiles _vmFiles;
    std::set<std::string> _filesRead;
    std::shared_ptr<const Bsp> _map;
    std::unique_ptr<CollisionWorld> _world;
    std::unique_ptr<AreaPortals> _areaPortals; // which areas join up through open doors
    ServerWorld _serverWorld;                  // the entities linked, and moves against them
    int _closedDoorBlocks = 0;                 // InPvs answers a closed door made "no"
    std::string _entityText;
    std::vector<std::string> _args; // the command being handled
    size_t _entityPos = 0;
    GameData _gameData;
    GameLayout _layout = kLayout10;
    std::vector<uint8_t> _qvmData; // for restarting the game code
    std::string _mapName;
    std::string _requestedMap;
    bool _killBots = false; // the map command asking for the next level drops the bots
    int32_t _randomSeed = 0;
    int32_t _restartTime = 0; // a delayed map_restart's level time (0: none)
    int _restarts = 0;
    // as the level started
    std::string _levelGametype;
    std::string _levelMaxClients;
    int _snapshotsMade = 0;
    std::map<int32_t, std::string> _configstrings;
    std::vector<std::string> _consoleCommands;
    std::map<int32_t, std::string> _userinfo;
    std::map<int32_t, UserCommand> _commands;
    std::vector<std::pair<int32_t, std::string>> _serverCommands;
    std::map<int32_t, std::string> _dropped;
    std::vector<std::pair<int32_t, std::string>> _drops;
    std::string _log;
    std::map<int, int> _unhandled;
    CallCounts _callCounts;
    int32_t _levelTime = 0;
    uint64_t _startMs = 0;
    // Bots.
    botlib::BotLibrary _bots;
    std::set<int32_t> _clientsInUse;
    std::set<int32_t> _botClients;
    std::set<int32_t> _reserved;
    std::map<int32_t, size_t> _botMessagesRead;            // per bot, server commands read so far
    std::map<int32_t, std::vector<int32_t>> _botSnapshots; // per bot, the entities it sees this frame
    // Jedi Outcast's bots: their input this frame (bot_input_t, with
    // Quake III's newer action bits), and whether the game set them up.
    struct BotInputJk2 {
        float thinkTime = 0;
        Vec3f dir{};
        float speed = 0;
        Vec3f viewAngles{};
        int32_t actionFlags = 0;
        int32_t weapon = 0;
    };
    std::array<BotInputJk2, 64> _jk2BotInputs{};
    bool _jk2BotsSetup = false;
    // Its Ghoul2 instances on the server (the saber's and hits' bolts).
    jk2::Ghoul2Instances _ghoul2{_files};
    std::shared_ptr<raven::RoffSystem> _roffs = std::make_shared<raven::RoffSystem>(_files);
    // The ROFF system's view of the game's entities.
    raven::RoffSystem::Side roffSide();
    int32_t _nextAiState = 1; // the bot library's goal, move and weapon states handed out
    std::vector<Entity> _bspEntities;
    std::map<int, std::vector<std::vector<uint8_t>>> _goalStacks; // per goal state, its goals' bytes
    std::map<int, std::vector<std::vector<int32_t>>> _botCallSamples;
    size_t _consoleCommandsRun = 0;
};

} // namespace reluva::idtech3::eliteforce
