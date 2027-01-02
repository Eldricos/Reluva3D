// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "audio/mixer.h"
#include "common/types.h"
#include "engines/storm3d/formats/events.h"
#include "engines/storm3d/formats/odf.h"
#include "engines/storm3d/formats/program_save.h"
#include "engines/storm3d/game_files.h"
#include "engines/storm3d/play/cineractive.h"
#include "engines/storm3d/play/combat.h"
#include "engines/storm3d/formats/tech_tree.h"
#include "engines/storm3d/play/computer_player.h"
#include "engines/storm3d/play/directors_cut.h"
#include "engines/storm3d/play/hud.h"
#include "engines/storm3d/play/mission_scripts.h"
#include "engines/storm3d/play/movement.h"
#include "engines/storm3d/play/order_script.h"
#include "engines/storm3d/play/strategy.h"
#include "engines/storm3d/scene/map_scene.h"
#include "engines/storm3d/shell/credits_screen.h"
#include "engines/storm3d/shell/options_screen.h"
#include "engines/storm3d/shell/panel_movie.h"
#include "graphics/gfx3d.h"
#include "image/image.h"

#include <cstdint>
#include <array>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace reluva::storm3d {

/**
 * A mission in play: its map drawn as the game draws it, seen through
 * the game's overview camera, which the player moves with the keys
 * `Input.map` gives it. Nothing moves on the map yet. See
 * docs/engines/storm3d/games/armada/systems/play.md.
 */
class MissionView {
public:
    /** The overview camera: its target on the plane, its height above it, and how it's turned. */
    struct Overview {
        gfx::Vec3 target{};
        float height = 450; // OVERVIEW_INIT_HEIGHT
        float turn = 0;     // radians; 0 faces +z
    };
    /** The camera's actions, as Input.map names them. */
    enum Action { kZoomIn, kZoomOut, kTurnLeft, kTurnRight, kScrollLeft, kScrollRight, kScrollUp, kScrollDown };
    /** The action a key does, if any: the keypad's + − / *, the arrows. */
    static int actionOf(uint32_t key);
    /** The overview after `actions` held for `seconds`. */
    static Overview moved(Overview from, const std::set<int> &actions, double seconds);
    /** Where the overview starts on a map: over its path `Camera_<slot>`'s first point; the area's middle without one. */
    static Overview startOf(const BznMap &map, int slot);

    explicit MissionView(const GameFiles &files) : _files(files), _scene(files) {}
    /** The game menu this mission has: a campaign's, in a cut scene or not, or a skirmish's. */
    OptionsMenu menu() const {
        return !_missionScripts ? OptionsMenu::kSkirmish
               : _cine.on()     ? OptionsMenu::kCampaignCutScene
                                : OptionsMenu::kCampaign;
    }
    /** The menu's Restate Objectives: the objectives box shown again. */
    void restateObjectives() { _objectivesShown = true; }
    /** Where the scripts' voice messages play; none, they're timed but not heard. */
    void setMixer(audio::Mixer *mixer) { _mixer = mixer; }
    ~MissionView() { stop(); }
    MissionView(const MissionView &) = delete;
    MissionView &operator=(const MissionView &) = delete;

    /**
     * Starts a mission: `map` its map ("fed1.bzn"), drawn through
     * `renderer`, the camera over the player's `Camera_<slot>`; the
     * shroud over what the map's objects on `team` don't see (-1: none).
     * @return a failure if the map can't be read
     */
    Error start(gfx::Renderer3D *renderer, const std::string &map, int slot, int team, uint64_t millis);
    /** A skirmish's player: where they start, their race's definition, their colour. */
    struct Player {
        int slot = 1;     // their map path Camera_<slot>
        std::string race; // "fed", "kling", "rom", "borg"
        gfx::Vec3 colour{};
        bool human = false;
        bool stances = false; // a Medium or Hard computer, which turns defensive or offensive; Easy doesn't
        int team = 0;         // players on a team win together
        std::string name;     // as the Game Setup screen says them: "Computer Medium"
        std::string side;     // "Federation"
    };
    /** What a player did, as the debriefing counts it. */
    struct Tally {
        int collected = 0; // dilithium brought in by freighters
        int spent = 0;
        int shipsCreated = 0; // built, not started with
        int stationsCreated = 0;
        int shipsLost = 0;
        int stationsLost = 0;
        int shipsDestroyed = 0; // its own, by other players' shots, as the original counts them
        int stationsDestroyed = 0;
    };
    /** How a skirmish has ended for the player: not yet, or they've won or lost. */
    enum class Ending { kNone, kWon, kLost };
    /**
     * Starts a skirmish on `map`: each player's starting units as the game
     * makes them, in their colour; the camera over the human player's
     * Camera_<slot>; `cover`'s shroud and fog over what their units don't
     * see (its slot is theirs). Every player builds by the tech tree that
     * techlvl.odf names for `techLevel` (`techfile<level>`), not the map's.
     * @return a failure if the map can't be read
     */
    Error startSkirmish(gfx::Renderer3D *renderer, const std::string &map, const std::vector<Player> &players,
                        MapScene::Cover cover, const Hud::Resources &start, uint64_t millis, int techLevel = 0);
    /**
     * The player's counters at the start: `start`'s dilithium and crew; the
     * officers their units cost (officerCost), of `start`'s most and what
     * their units add (officerGain), as the game's first frame of play has it.
     */
    static Hud::Resources resourcesOf(const Hud::Resources &start, const std::vector<std::string> &units,
                                      const SearchSet &files);
    /**
     * The crew after `seconds` more of play at `perSecond`, whole ones to
     * the counter, the rest kept in `carry`, up to `most`, the player's.
     */
    static int grownCrew(int crew, double &carry, double perSecond, double seconds, int most = 99999);
    /**
     * What the minimap shows: each unit in its player's colour, a station
     * (one that doesn't move) bigger, and where the camera's view falls on
     * the plane at `plane`'s height.
     */
    static Hud::Minimap minimapOf(const BznMap &map, const std::vector<MapScene::Unit> &units,
                                  const std::vector<bool> &moves, const MapScene::Camera &camera, float plane);
    /** The map's objects that have a mark on the minimap: their definitions' mapIcon. */
    static std::vector<Hud::Minimap::Icon> mapIconsOf(const BznMap &map, const Odf::Loader &loader);
    /** The definitions' loader, over the game's files, keeping each text after its first read. */
    Odf::Loader odfLoader() const;
    /** The interface's layout's name for a race's definition ("fed" for "fed", "kli" for "kling"). */
    static std::string hudRaceOf(const std::string &race);
    /**
     * What the display shows of a unit, from its definition `odf` ("fbase")
     * as `loader` reads it: `hud` says which weapons are special (those with
     * a button sprite b_<weapon>), `pick` which of its possible names it has.
     */
    static Hud::Unit displayOf(const std::string &odf, const Odf::Loader &loader, const Hud &hud, size_t pick);
    /** Lets go of the renderer and what it made. */
    void stop();
    /** A key pressed or let go, the mouse moved or clicked. */
    void handleEvent(const Event &ev);
    /** The units selected, into the scene's units. */
    const std::vector<int> &selection() const { return _selection; }
    /**
     * The unit under a point of the screen, seen through `viewProj`: the
     * one whose middle is nearest it, of those whose box reaches it there;
     * -1 for none.
     * @param passed units passed over, by index; none if null.
     */
    static int unitAt(const std::vector<MapScene::Unit> &units, const gfx::Mat4 &viewProj,
                      const MapScene::Camera &camera, int x, int y, const std::vector<bool> *passed = nullptr);
    /**
     * The units a box dragged from (x0, y0) to (x1, y1) selects: of
     * `slot`'s (-1: anyone's), those whose middle falls in it on the
     * screen; only those that move (`moves`, by unit), if any do.
     */
    static std::vector<int> boxed(const std::vector<MapScene::Unit> &units, const std::vector<bool> &moves,
                                  const gfx::Mat4 &viewProj, int slot, int x0, int y0, int x1, int y1);
    /**
     * A group's orders: each button any of them has, lit if any of them
     * can; build dark, as one unit builds at a time; their special
     * weapons once each.
     */
    static Hud::Unit ordersOf(const std::vector<Hud::Unit> &units);
    /**
     * The Orders panel's buttons, as the original's for its starbase: green,
     * yellow and red alert; for a ship, patrol, scout, search and destroy
     * and guard (game_cfg.h's places); decommission and back.
     */
    static std::vector<Hud::Unit::Button> orderPanelOf(bool ship);
    /**
     * Sends the units selected that move to a point on the plane, as the
     * program's group move (0x47cc50): in clusters of those within 800 of
     * each other, each in a square grid 100 apart, the slowest by
     * `warpSpeeds` (by unit, as `ships`) leading; the leader by the way
     * `terrain` plans, round a unit that doesn't move (`units`, as `ships`)
     * on each leg of it, and the others on the same way off by their places.
     * In `formation` (Ctrl held, 0x63fa80), all at the leader's
     * FORMATION_LEADER_SLOWDOWN (0.9) of its speed.
     */
    static void sendTo(std::vector<Movement::Ship> &ships, const std::vector<MapScene::Unit> &units,
                       const std::vector<int> &selection, const std::vector<bool> &moves, const gfx::Vec3 &point,
                       const Movement::Terrain &terrain = {}, const std::vector<float> &warpSpeeds = {},
                       bool formation = false, const std::vector<Movement::Link> &links = {},
                       std::vector<std::pair<size_t, size_t>> *through = nullptr);
    /**
     * The cinematic view's close-up of a unit: from above, behind and to
     * its left, looking down at its middle, as the original's steady shot
     * of a construction ship.
     */
    static MapScene::Camera closeUpOf(const MapScene::Unit &unit);
    /**
     * What a unit can build, by its definition's buildItem0, buildItem1
     * and on: the ships and stations, not the officers' upgrades (class
     * "upgrade"), which have a button of their own.
     */
    static std::vector<std::string> buildListOf(const std::string &odf, const Odf::Loader &loader);
    /** buildListOf over the game's files, worked out once for each definition. */
    const std::vector<std::string> &buildItemsOf(const std::string &odf) const;
    /**
     * The control panel while a unit's build menu is open: its items, a
     * button each from the first place on, its icon b_<item> in the build
     * border, dark where the player can't yet: where the map's tech tree
     * says the player hasn't all it needs (without one, a freighter
     * without a mining station, and a guess for the construction ship's
     * last four); the back button in the last place.
     */
    static Hud::Unit buildMenuOf(const std::vector<std::string> &items, const Odf::Loader &loader,
                                 const std::vector<std::string> &owned, const TechTree &tree = TechTree{});
    /** An item a unit builds: what, how long it takes, and what it costs. */
    struct Order {
        std::string item;
        double time = 0;    // buildTime, seconds
        double elapsed = 0; // seconds built so far
        int dilithium = 0;
        int crew = 0;
        int officers = 0;
        bool paid = false;   // paid for as it started (0x458c70)
        bool unpaid = false; // said it couldn't be paid for
    };
    /** An item's order, from its definition's buildTime and costs. */
    static Order orderOf(const std::string &item, const Odf::Loader &loader);
    static constexpr size_t kMostQueued = 5; // a station's queue, the one building too (0x4587a0)
    /**
     * Pays for an order out of `resources`, as the original took it at
     * once: its dilithium and crew, and the officers it needs on the
     * count; false, and nothing taken, if there isn't enough.
     */
    static bool pay(Hud::Resources &resources, const Order &order);
    /** Where a ship built by a unit at `builder` flies to: out to its lower left, above the plane. */
    static gfx::Vec3 launchPointOf(const gfx::Vec3 &builder);
    /** What a station or an object to keep clear of takes: its box's middle and half sides on the plane, and its definition's footprintBuffer. */
    struct Footprint {
        float x = 0;
        float z = 0;
        float halfX = 0;
        float halfZ = 0;
        float buffer = 0;
        bool operator==(const Footprint &) const = default;
    };
    /** A station a construction ship was sent to build: its builder, where, what; whether it's paid and begun. */
    struct Site {
        size_t builder = 0;
        gfx::Vec3 at{};
        Order order;
        bool started = false;
        Footprint footprint; // its station's, from the site, to check it again on arrival
    };
    /** Where a builder waits while it builds at `site`: `distance` short of it, on the side of `from`. */
    static gfx::Vec3 standOffOf(const gfx::Vec3 &site, const gfx::Vec3 &from, float distance);
    /** A freighter's round: to the moon, mining, back to its station, unloading. */
    struct Freighter {
        // kIdle: sent elsewhere by its player, its load kept, out of its rounds.
        enum class State { kToMoon, kMining, kToStation, kUnloading, kIdle };
        size_t unit = 0;
        size_t station = 0;
        State state = State::kToMoon;
        float cargo = 0;      // dilithium aboard
        double timer = 0;     // its mining's seconds, or near its station's; -1 on its way to the moon
        double carry = 0;     // dilithium unloaded, not yet a whole one
        bool lined = false;   // near the point it comes back to, on its way in to the dock
        bool inbound = false; // lined, past its line-up point, on the last way in
        bool docked = false;  // has unloaded once: it flies by fastphys.odf from then
    };
    /**
     * A freighter on by `seconds`, its ship `ship` (arrived when it has no
     * goal), mining from `moon` and unloading at `station`: to the moon's
     * far side, a shot of 15 each 1.5 seconds to its 150 as it laps the
     * moon at `impulse`, back by the point `approach` off its station to
     * its `dock`, then 15 a second into `dilithium`.
     * @param clear how far from the dock it slides out before it's free:
     * 1.1 times its station's sphere and its own together (0x54d6a3); the
     * default, Assimilation's Klingon station's and freighter's
     * @param spheres its sphere and the moon's together; the default,
     * Assimilation's Klingon freighter's and its moon's
     */
    static void work(Freighter &freighter, Movement::Ship &ship, const gfx::Vec3 &moon, const gfx::Vec3 &station,
                     const gfx::Vec3 &dock, const gfx::Vec3 &approach, int &dilithium, double seconds,
                     bool moonTaken = false, bool dockTaken = false, float impulse = 20, float clear = 77.6f,
                     float spheres = 81.1f);
    /** Where a mining station's freighters dock, and the point they come back to before going in. */
    std::pair<gfx::Vec3, gfx::Vec3> dockOf(size_t station);
    std::optional<size_t>
    dockingAt(size_t unit) const; // the station a freighter goes in to, is docked at or slides out of
    /**
     * The placement grid's cells (RTS_CFG.h's STATION_PLACEMENT_GRID_SIZE,
     * 50, counted from the map's least corner, `originX` and `originZ`)
     * these take: those under each one's box widened by its buffer. A
     * station placed may take none another has (0x445b50).
     */
    static std::set<std::pair<int, int>> takenCellsOf(const std::vector<Footprint> &footprints, float originX = 0,
                                                      float originZ = 0);
    /**
     * The cells drawn for a station being placed at `site`: an odd square
     * about the site's cell, as many across as its box widened by its
     * buffer, in whole cells (the cannon one, the mining station five), as
     * the original draws them. Whether it can go there is takenCellsOf's.
     */
    static std::vector<std::pair<int, int>> siteCellsOf(const gfx::Vec3 &site, const Footprint &station);
    /**
     * How far from a station's site its builder waits: the station's
     * ring's half side and 37, as the original's ships stood off a Pulse
     * Cannon (53) and a Mining Station (100).
     */
    static float standOffDistanceOf(const Footprint &station, float builder = 27.3f);
    /** Where the selection's ring lies: its middle, and half its side, from a unit's box. */
    static gfx::Vec3 ringMiddleOf(const MapScene::Unit &unit);
    static float ringHalfOf(const MapScene::Unit &unit);
    /** Where a unit's sphere's middle is from its place, in the world's axes. */
    gfx::Vec3 liftOf(size_t unit) const;
    /** A unit's health bar's place on the screen, from its box there: left, top and width. */
    static std::array<int, 3> healthBarOf(const MapScene::Unit &unit, const gfx::Mat4 &viewProj);
    /** Moves on to `millis` and draws. */
    void draw(uint64_t millis);
    /**
     * Shows a 2D screen in the mission's place (its menu, its debriefing),
     * the mission waiting meanwhile: its clock doesn't run on.
     */
    void drawScreen(const Surface &screen, uint64_t millis);
    /**
     * Where a ship at `from` chasing a target at `to` flies, at `height`:
     * the edge of its weapons' `reach` on the way to it; none while the
     * target is within reach, where it holds.
     */
    static std::optional<gfx::Vec3> chasePointOf(const gfx::Vec3 &from, const gfx::Vec3 &to, float reach, float height);
    /** The skirmish's players, in their slots' order; each one's tally, by slot. */
    const std::vector<Player> &players() const { return _players; }
    const std::map<int, Tally> &tallies() const { return _tallies; }
    /**
     * Whether it's over for the player: lost once they've surrendered;
     * otherwise, 3 seconds after the game is settled (settled()), won if
     * they still have a unit, else lost (0x43d6d9).
     */
    Ending ending() const;
    /**
     * Whether a skirmish is settled, as the original checks each frame
     * (0x43d6d9): every two players still having a unit are on one team and
     * have Allied Victory, so one player left, or one team with it.
     * @param standing the players' slots that still have a unit
     */
    static bool settled(const std::vector<Player> &players, const std::set<int> &standing, bool alliedVictory);
    /** Whether players on a team win together (the Game Setup's Teams), else only a player alone. */
    void setAlliedVictory(bool on) { _alliedVictory = on; }
    /** The player gives up. */
    void surrender() { _surrendered = true; }
    /** Whether the chat line is open, taking what's typed (Esc included). */
    bool chatting() const { return _chatting; }
    /** Whether the MENU button was clicked since this was last asked (it's then forgotten). */
    bool takeMenuRequest() { return std::exchange(_menuWanted, false); }
    const Overview &overview() const { return _overview; }

    /** The map it was started on. */
    const std::string &map() const { return _map; }
    /** Whether the game can be saved now: a campaign's mission, not in a cut scene (0x537020). */
    bool canSave() const { return _missionScripts && !_cine.on(); }
    /** The game settings' difficulty, 1 easy to 3 hard, for a campaign; 2 if it's none of them. */
    void setDifficulty(int difficulty) { _difficulty = difficulty >= 1 && difficulty <= 3 ? difficulty : 2; }
    /**
     * The game's speed, the preferences' second number: the world runs at
     * `speed` thirds of the clock's pace, outside cut scenes.
     * @param speed 1 to 12 (the settings' slider gives 1 to 6); anything
     *        else is 3
     */
    /** The sound settings' Unit Speech, the units' own voices, and Alert Audio, the computer's announcements. */
    void setSpeech(bool units, bool alerts) {
        _unitSpeech = units;
        _alertAudio = alerts;
    }
    /** Whether ships fight as the Director's Cut has them: the centres of combat and their parts. */
    /**
     * For the tools: units whose state is written to stderr each second,
     * by index, by definition ("ktoral"), or a player's ("slot2"), comma
     * separated.
     */
    void setWatch(const std::string &what);
    /** For the tools: orders given by unit and place, as OrderScript reads them; an error is written to stderr. */
    void setOrders(const std::string &text);
    void setDirectorsCut(bool on) { _directorsCut = on; }
    void setGameSpeed(int speed) { _gameSpeed = speed >= 1 && speed <= 12 ? speed : 3; }
    /**
     * The mission as it is, as a saved game holds it: its map, its units
     * as they were made, everything they and the players are doing, and the
     * scripts' variables as their own save functions write them. Reluva's
     * own form, not the program's.
     */
    Error save(std::vector<uint8_t> &data);
    /** Starts the mission a saved game holds, as it was, at `millis`. */
    Error load(gfx::Renderer3D *renderer, const std::vector<uint8_t> &data, uint64_t millis);
    /**
     * Starts the campaign mission on `map` as a game the program saved left
     * it: its units by the handles they were saved under, made where the
     * map hadn't them and gone where it has; their places, shields, crew,
     * special energy and systems; the players' counters; the computer
     * players' files; the scripts' values, through their load functions;
     * the clock, the difficulty and the objectives; their orders, stations'
     * queues, freighters' rounds, repairs and building sites.
     */
    Error loadProgram(gfx::Renderer3D *renderer, const ProgramSave &save, const std::string &map, uint64_t millis);
    /**
     * The mission as it is, as the program's own saved game would hold it,
     * for the program to load: what loadProgram reads, the map's scenery
     * as it was put, and each unit's order as a process.
     * @param campaign the program's campaignNumber, as the single-player screen's
     * @param mission its missionNumber
     */
    Error saveProgram(ProgramSave &save, int campaign, int mission);

private:
    friend struct Saver;       // saving.cpp: what a saved game holds, written and read alike
    std::string _map;          // the map it was started on
    int64_t _millisOffset = 0; // what's added to the clock it's given: a saved game's time, carried on
    const GameFiles &_files;
    // The game's files' texts as first read: they don't change in play, and
    // the computer players look at their units' definitions every pass.
    mutable std::map<std::string, std::string, std::less<>> _texts;
    mutable std::map<std::string, std::vector<std::string>, std::less<>> _buildLists; // buildItemsOf's
    MapScene _scene;
    gfx::Renderer3D *_renderer = nullptr;
    Overview _overview;
    Hud _hud;
    Surface _overlay;
    std::optional<Hud::Resources> _resources; // none: not known (a campaign's are its script's)
    double _crewCarry = 0;                    // crew grown, not yet a whole one
    std::set<int> _held;
    int _mouseX = 320;
    int _mouseY = 240;
    int _pressX = -1; // where the left button went down; -1 while it's up
    int _pressY = -1;
    std::vector<int> _selection;
    bool _dragging = false; // the left button held and moved past a click
    int _barPlayer = -1;    // the player whose unit the pointer was on last frame
    double _barLevel = 0;   // how long it's rested on their units, at most a second
    int _hover = -1;
    int _slot = -1; // the player's, whose units a box selects; -1: anyone's
    int _gameSpeed = 3;
    int _difficulty = 2;      // the campaign's: 1 easy, 2 medium, 3 hard (the preferences' first number)
    std::vector<bool> _moves; // by unit: whether it has engines
    // By unit, those that move: how they fly, and where they are.
    std::vector<std::optional<Movement::Physics>> _physics;
    std::vector<Movement::Ship> _ships;
    std::vector<Hud::Minimap::Icon> _mapIcons; // the map's objects with a mapIcon
    std::vector<int> _displayed;               // the units _display is of
    std::vector<Hud::Unit> _display;
    Hud::Unit _orders;
    bool _building = false; // the build menu open, in place of the orders
    bool _ordering = false; // the Orders panel open, in place of the orders
    std::vector<std::string> _buildItems;
    Hud::Unit _buildMenu;                         // buildMenuOf's, made as it opens
    TechTree _techTree;                           // the map's
    std::map<size_t, std::vector<Order>> _queues; // by builder: what it's building, first first
    std::optional<std::string> _placing;          // a station being placed, from the build menu
    Footprint _placingFootprint;                  // its, about its site
    std::vector<Footprint> _footprints;           // the stations' and the map's objects to keep clear of
    // takenCellsOf(_footprints) as last worked out, and the footprints it was
    // for: the computer players try many sites a pass.
    mutable std::vector<Footprint> _takenFor;
    mutable std::set<std::pair<int, int>> _taken;
    const std::set<std::pair<int, int>> &takenCells() const;
    // The map's objects a station's site can't be on (all but planets and
    // backgrounds), each its middle and its model's radius.
    std::vector<std::array<float, 3>> _siteBlockers;
    std::vector<gfx::Vec3> _moons; // the dilithium moons
    // The map's planets: middle, model's radius and crewModifier.
    struct Planet {
        float x = 0;
        float z = 0;
        float radius = 0;
        float crewModifier = 1.2f;
    };
    std::vector<Planet> _planets;
    // By starbase definition: its race's crewAccumulationRate and
    // planetCrewAccumulationModifier.
    std::map<std::string, std::pair<double, double>> _raceCrew;
    // By build list item: the research a pod gives, empty for all else.
    std::map<std::string, std::string> _podKeys;
    // The crew a second a starbase adds: its race's rate, more by a planet.
    double starbaseCrewRate(size_t unit);
    // The map's black holes, in its order, and each one's GravityRadius.
    struct BlackHole {
        gfx::Vec3 at{};
        float gravity = 50;
    };
    std::vector<BlackHole> _blackHoles;
    // The last black hole in the map's order within `reach` of `at`, as the
    // program finds one (0x44dc80); null if none.
    const BlackHole *blackHoleNear(const gfx::Vec3 &at, float reach) const;
    std::vector<float> _moonsLeft;   // and the dilithium each has left
    std::vector<float> _moonSpheres; // and each one's sphere with its glow, scaled (MapScene::sphereOf)
    std::vector<Freighter> _freighters;
    std::map<size_t, std::pair<gfx::Vec3, gfx::Vec3>> _docks; // dockOf's, by station
    // By unit: its shields and hull, its weapons, what it attacks (-1:
    // nothing), and whether it's been destroyed.
    std::vector<Combat::Vitals> _vitals;
    std::vector<std::vector<Combat::Weapon>> _weapons;
    std::vector<int> _targets;
    std::vector<std::vector<Combat::Special>> _specials; // each unit's special weapons
    std::set<std::string> _pods;                         // the research keys pods give (Combat::researchKeyOf)
    std::map<int, std::set<std::string>> _researched;    // each player's, by slot
    std::map<size_t, std::vector<std::string>> _podsAt;  // each research station's pods, by its podHardpoints
    std::string _arming; // a special weapon's button pressed that wants a target: the next click's
    // A mine dropped: where, whose, and what it does, homing on the nearest
    // enemy ship in its sight.
    struct Mine {
        gfx::Vec3 at{};
        int slot = 0;
        Combat::Special special;
        double left = 0;           // seconds of its life
        int prey = -1;             // what it's homing on, once seen; none, waiting
        gfx::Vec3 facing{0, 0, 1}; // the way it goes
    };
    std::vector<Mine> _mines;
    std::vector<bool> _cloaked; // as _targets: under its cloak
    // As _targets: a cloaked unit's shields and crew at the last frame's end,
    // to see it was hit since (any hit takes one or the other).
    std::vector<std::pair<float, float>> _cloakedWith;
    std::map<size_t, std::set<int>> _revealedTo; // a cloaked unit seen by detectors: their players' slots
    std::map<size_t, double> _selfDestructAt;    // counting down, to the game's seconds
    // A beam from a unit on another: what it does ("hold", "tow",
    // "drainShields", "giveShields", "assimilate"), until when, at what cost
    // a second, how far it reaches, and how much it moves a second.
    struct Hold {
        size_t unit = 0;
        size_t target = 0;
        double until = 0;
        float cost = 0;
        float range = 0;
        std::string kind = "hold";
        float rate = 0;
        gfx::Vec3 offset{};  // a towed ship's place from its tower
        float pull = 60;     // a tractor beam's targetRange: how near it brings what it holds
        double boardAt = -1; // a holding beam's next boarding party, if it sends them
        float boardEvery = 0;
        float boardSize = 0;
    };
    // What special weapons have done to a unit, each until the game's seconds.
    struct Effects {
        double enginesOff = 0;
        double weaponsOff = 0;
        double sensorsOff = 0;
        double frozen = 0; // neither moving nor firing
        // A Gravity Mine's: the share of its speed above impulse it has
        // left, each mine's slowPercent of it again, until it's repaired
        // at a yard (0x5567a8, 0x46d9f0).
        float slowedTo = 1;
        bool slowed() const { return slowedTo < 1; }
        double invulnerable = 0; // its shields take no damage
        double reflecting = 0;   // shots at it go back
        double confused = 0;     // a hologram's on it: its side is turnedTo's
        int turnedTo = -1;       // the slot of the hologram's maker
        double scrambled = 0;    // it takes no orders
        double defending = 0;    // it shoots down shots at it
        double crewDrainUntil = 0;
        float crewDrain = 0; // crew a second, while it lasts
        double energyDrainUntil = 0;
        float energyDrain = 0; // special energy a second, while it lasts (TimedDrain)
        double driftUntil = 0; // pushed by a repulsion field or wave
        gfx::Vec3 drift{};     // its push, units a second
        double fireFaster = 0; // its weapons reload at fireBy times the pace (TimedHyper)
        float fireBy = 1;
    };
    std::vector<Effects> _effects; // as _targets
    // The nebulae's types, mnebula1 to 5 by their definitions' names (any
    // other 5), each acting once on a ship in any of its kind (0x43d060).
    struct NebulaKind {
        bool weapons = false; // disableWeapons...
        bool shields = false;
        bool crew = false;
        bool sensors = false;
        bool cloak = false;
        bool hide = false;         // hideContents
        float damage = 0;          // damageValue, a second
        float variance = 0;        // damageVariance, either way, a second
        Combat::CrewCost crewCost; // damageThreshold, damageCrewModifier, damageHullModifier
        float regen = 0;           // regenValue: shields a second
        bool clear = false;        // clearEffects
        float speedBy = 1;         // craft_speed_coefficient
        float speedMost = -1;      // craft_speed_limit, none if negative
    };
    struct Nebula {
        int kind = 5;
        gfx::Vec3 at{};
        float radius = 0;  // effectRadius
        size_t object = 0; // the map's object it is: its place in _mapObjects, where a script moves it
    };
    std::array<NebulaKind, 6> _nebulaKinds{};
    std::vector<Nebula> _nebulae;
    std::vector<uint8_t> _nebulaKindsIn; // a unit's, a bit a kind, last pass
    std::vector<bool> _veiled;           // a unit hidden by a nebula this pass
    std::vector<int> _veils;             // the hiding nebulae over its cell this pass
    std::vector<uint32_t> _veiledSeenBy; // the slots that see it there, a bit a slot
    std::vector<float> _speedBy;         // its nebulae's least coefficient this pass
    std::vector<float> _speedMost;       // and least limit, negative none
    std::vector<std::string> _watch;     // the units whose state is written each second (setWatch)
    uint64_t _watchedAt = 0;
    std::map<std::string, int32_t> _watchedValues; // the scripts' variables watched, as last logged
    void logWatched();
    // order_script.cpp: engine-shot's -orders.
    std::optional<OrderScript> _orderScript;
    void runOrders();
    void runHunt();                                              // `hunt`'s ships each on the nearest of their quarry
    bool runOrder(const OrderScript::Step &step, double waited); // whether it's done
    std::vector<int> unitsOf(const std::string &spec) const;     // the live units a spec names
    void buildOrdered(size_t builder, const std::string &item, const std::optional<std::pair<double, double>> &at,
                      const std::function<void(const std::string &)> &say);
    void sendSelected(const gfx::Vec3 &point, bool formation); // as a right click on the map sends them
    bool workFor(int station); // the selected freighters for a mining station; whether any were
    void readNebulae(const BznMap &map);
    void runNebulae(double seconds);
    /**
     * An asteroid field on a belt's path (kind 3), carried along it
     * (0x44cd90): at the path's point for its time, `offset` from it, its
     * time on by the path's speed a second and round again past the last.
     */
    struct Belt {
        size_t object = 0; // the map's
        std::string name;  // its path's
        std::vector<gfx::Vec3> path;
        gfx::Vec3 offset{};
        float closest = 0; // where along it it was put
        float time = 0;    // where along it it is: its segments from the first point
        float speed = 0;
    };
    std::vector<Belt> _belts;
    /** The middles of the squares, 75 each way, the asteroids keep stations and paths off (0x4097c0). */
    std::vector<gfx::Vec3> _asteroidSquares;
    /** The belts' fields and the terrain they mark (0x44cf60, 0x432f80). */
    void readBelts(const BznMap &map);
    void runBelts(double seconds);
    /** A path's point at `time` (0x4ab530): its curve, held at its ends. */
    static gfx::Vec3 pathPointOf(const std::vector<gfx::Vec3> &path, float time);
    /** Whether `unit`'s side can see and fire on `target`: not one a nebula hides from it. */
    bool notVeiled(size_t unit, size_t target) const;
    // A field a special weapon leaves on the map: an ion storm, a black
    // hole, a repulsion wave; what it hits a second, as it grows.
    struct Field {
        std::string kind;
        gfx::Vec3 at{};
        int slot = 0;
        double began = 0;
        double until = 0;
        float radius = 0; // now
        float grow = 0;   // units a second
        float damage = 0; // a second, or once as a wave passes
        std::set<size_t> hit;
        // A rift's: its size, scale at first and at most, and the seconds it
        // grows, stays and shrinks (BlackHoleCreator's).
        float size = 0;
        std::array<float, 5> shape{};
        float variance = 0;
        Combat::CrewCost crew{};
        // An Ultritium ball's weapon: its shots' time, the gap between,
        // and the most it hits at once.
        double next = 0;
        double every = 0;
        int most = 0;
    };
    std::vector<Field> _fields;
    // Specials on until pressed again or their energy runs out: by unit and
    // kind, their cost a second, and a regeneration's shields a second.
    struct Running {
        float cost = 0;
        float rate = 0;
    };
    std::map<std::pair<size_t, std::string>, Running> _running;
    std::map<size_t, double> _expiresAt; // Gemini Effect's copies, gone at the game's seconds
    // A unit taken over (Computer Override): whose it was, and until when.
    struct Takeover {
        int slot = 0;
        std::optional<gfx::Vec3> colour;
        double until = 0;
    };
    std::map<size_t, Takeover> _takenOver;
    // A Romulan Spy aboard a unit, showing its player what's round it.
    struct Spy {
        size_t target = 0;
        int slot = 0;
        double until = 0;
    };
    std::vector<Spy> _spies;
    // The map's places ships path round: its asteroid fields and black
    // holes (RTS_CFG.h's pathing), as obstacles.
    Movement::Terrain _openTerrain; // what the map's nebulae, fields and holes cost to path through
    // _openTerrain with the standing units' boxes marked as the program
    // marks them (0x4697c9), and the units it was marked for.
    Movement::Terrain _terrain;
    std::optional<std::vector<size_t>> _terrainStations;
    /** What the map costs to path through, with every station that has stood on it. */
    const Movement::Terrain &terrain();
    // Crew: a unit transporting to another (boarding it, or reinforcing
    // an ally), going near enough first; parties on their way; ships sent
    // to be repaired, and stations recrewing from the pool.
    bool _transporting = false;            // the transport button pressed: the next click's unit
    std::map<size_t, size_t> _transportTo; // by unit: its target
    std::map<size_t, double> _nextParty;   // by unit: when it can send another, the game's seconds
    struct Party {
        size_t from = 0;
        size_t target = 0;
        int slot = 0;
        float crew = 0;
        float boarding = 1;
        double arrives = 0;
    };
    std::vector<Party> _parties;
    std::map<size_t, size_t> _repairingAt; // by ship: the station it's repaired at
    std::set<size_t> _recrewing;           // stations taking crew from the pool
    std::map<size_t, double> _poolCarry;   // crew owed a unit from the pool, not yet a whole one
    std::vector<Hold> _holds;
    std::vector<bool> _chasing; // as _targets: its goal is its target's, set by pursue()
    // As _targets: how each moves for a shot's chance, the program's
    // craftSpeedState, which holds from one move to the next; and whether it
    // had a goal last frame, so a move's end is seen.
    std::vector<Combat::Pace> _paces;
    std::vector<bool> _going;
    // The Director's Cut's fights: the centres, each ship's part and its
    // attack path, the way each fighting ship steers this frame, and the
    // paths read, by the definitions listing them.
    struct Duel {
        int part = DirectorsCut::kNone;
        int path = -1; // which of its attack paths, -1 none yet
        size_t step = 0;
        int climbing = 0;
        bool steering = false; // steered last frame, to `goal`
        gfx::Vec3 goal{};
    };
    bool _directorsCut = false;
    DirectorsCut _fightCentres;
    std::map<size_t, Duel> _duels;
    std::map<size_t, gfx::Vec3> _fightWays;
    std::map<std::string, std::vector<std::vector<gfx::Vec3>>> _attackPaths;
    std::vector<bool> _dead;
    std::vector<Combat::Shot> _shots;
    // A shield glowing where it was last hit: from where, when (the game's
    // seconds), and the shields left of their most.
    struct ShieldHit {
        size_t unit = 0;
        gfx::Vec3 from{};
        double at = 0;
        float left = 1;
        float lasts = 0.8f; // its shot's shieldDuration
    };
    std::vector<ShieldHit> _shieldHits;
    // A unit's explosion: its fireball's model, where, and when it began.
    struct Explosion {
        std::string model;
        gfx::Vec3 at{};
        double began = 0;
        // Its shockwave (the fireball's shockwave, xshock): when, how fast,
        // how far, and how it's drawn.
        double shockDelay = 0;
        float shockRate = 0; // 0: none
        float shockRadius = 0;
        float shockFade = 0; // the share of its way over which it fades out
        int shockRays = 16;
        std::string shockTexture;
        std::array<float, 3> shockColour{1, 1, 1};
        // What it does to those its front has passed, a second, at the
        // centre; less to none at the front.
        float damage = 0;
        float variance = 0;
        Combat::CrewCost crew{};
        int by = -1;     // whose it is: the slot
        size_t unit = 0; // the unit it came from
        /** Its front's radius at `now`: twice its rate a second (0x515580); 0 before it starts or once past its most. */
        float shockAt(double now) const {
            const float r = 2 * shockRate * float(now - began - shockDelay);
            return shockRate > 0 && r > 0 && r <= shockRadius ? r : 0;
        }
    };
    std::vector<Explosion> _explosions;
    std::vector<Player> _players;
    std::map<int, Tally> _tallies; // by slot
    bool _surrendered = false;
    bool _alliedVictory = true;
    // A campaign mission's scripts, and what they ask of the game.
    std::unique_ptr<MissionScripts> _missionScripts;
    std::string _scriptFault;                                   // why they stopped, if they faulted
    std::map<std::string, std::vector<gfx::Vec3>> _paths;       // the map's, by name
    std::vector<std::pair<std::string, gfx::Vec3>> _mapObjects; // the map's objects: name, place
    std::vector<std::string> _mapObjectOdfs;                    // and their definitions
    std::set<size_t> _scripted;                                 // units the scripts order (SetSpecialForcesFlag)
    std::map<size_t, gfx::Vec3> _launching;                     // ships just built, to where they leave the yard
    std::map<size_t, gfx::Vec3> _launchOut;                     // and where their yards stop holding them
    std::map<size_t, int> _picked;                              // targets units took up of themselves, by unit
    std::map<size_t, int32_t> _gotoObjects;                     // what units last went to (goingTo), by unit
    // Each unit's alert level, by its process's AlertStatus (0x424ea0):
    // 0 red, every unit's to start; 1 yellow; 2 green.
    enum Alert : uint8_t { kRedAlert = 0, kYellowAlert = 1, kGreenAlert = 2 };
    std::map<size_t, int> _alerts;
    int alertOf(size_t unit) const;
    void setAlert(size_t unit, int level);
    void runAlerts();      // a computer's one standing hunts; a green one under fire goes to its shipyard
    bool _avoiding = true; // ships steer round each other (ObstacleAvoidence)
    // It, or a friend of its within 400 that its player sees, hit in the
    // last second.
    bool friendHitNear(size_t unit, double now) const;
    // An alert on the minimap (0x483c90): a ring shrinking a pixel each
    // `shrink` seconds from `radius`, again till `life` is spent.
    struct Marker {
        float x = 0;
        float z = 0;
        float shrink = 0.2f;
        float timer = 0;
        float life = 0;
        int radius = 10;
        int now = 10;
        std::array<uint8_t, 3> colour{255, 255, 255};
    };
    std::vector<Marker> _markers;
    void runMarkers(double seconds);
    // A person aboard a ship, as the scripts make them (CreateSpecialFlag,
    // 0x438e00): who may take them from it, by the bits at its +0x10.
    struct SpecialFlag {
        std::string name;
        int holder = -1; // the unit carrying it
        uint32_t restrictions = 0;
        std::vector<std::string> names;
        std::vector<int32_t> handles;
    };
    std::map<int32_t, SpecialFlag> _flags; // by id, from 1
    int32_t _nextFlag = 1;
    // A player's stance towards another, by SetRelation: 0 enemy, 1
    // neutral, 2 ally; enemies where none's been set.
    std::map<std::pair<int, int>, int> _relations;
    int stanceOf(int slot, int other) const;         // 0 enemy, 1 neutral, 2 ally
    void releaseOfficers(size_t unit);               // its officerCost back to its player's count
    bool hostile(int slot, int other) const;         // its stance to the other is enemy
    int looksLike(size_t unit) const;                // the player it seems to be of: SetPerceivedTeam's, or its own
    bool hostileTo(size_t unit, size_t other) const; // its player's stance to the one the other looks like is enemy
    bool allied(int slot, int other) const;          // both stances ally: their sight shared (0x4462e0)
    // A campaign's sides' colours, by their records: on their ships, and on
    // the minimap.
    std::map<int, gfx::Vec3> _teamColours;
    std::map<int, gfx::Vec3> _mapColours;
    // A player's count of attacks on its units by each player it doesn't
    // take for an enemy, ships' and stations' apart, and when each was last
    // counted (0x446210, 0x446260).
    struct AllyAttacks {
        int count = 0;
        double last = -1e9;
    };
    std::map<std::tuple<int, int, bool>, AllyAttacks> _allyAttacks; // by victim, attacker, a station
    void noteAttack(size_t attacker, size_t target);
    std::map<size_t, int> _perceived; // the player a unit looks like it's of (SetPerceivedTeam)
    std::map<size_t, double> _hitAt;  // game seconds it was last hit by another player's
    // When a unit was destroyed: the scripts take it as still exploding
    // for a while after (IsExploding) *(guessed: 2 seconds)*.
    std::map<size_t, double> _explodedAt;
    bool exploding(size_t unit) const;
    // A unit's order from a script, carried out frame by frame (0x425710):
    // along a path; after an object; an attack (5) or the computer's (7),
    // on a target or to a point.
    struct ScriptOrder {
        enum class Kind : uint8_t { kPath, kFollow, kAttack, kHunt };
        Kind kind = Kind::kPath;
        std::string path;
        size_t next = 0;                // the path's point it's flying to
        int32_t target = 0;             // a handle: the object followed, or the unit attacked; 0 none
        bool hostile = true;            // its stance to the target when ordered, which keeps it a target
        std::optional<gfx::Vec3> point; // an attack's point
        bool atPoint = false;
        bool byComputer = false; // the computer's order 7: by its player, or a script's AI_Attack
        bool found = false;      // a hunt's target it looked for itself, not one given
    };
    std::map<size_t, ScriptOrder> _scriptOrders;
    // Search and Destroy (order 0x19, run by 0x42a550): a ship's point on
    // the map it's flying to, and where it last moved from and when.
    struct Search {
        std::optional<gfx::Vec3> point;
        gfx::Vec3 lastAt{};
        double stillSince = 0;
    };
    std::map<size_t, Search> _searching;
    void searchAndDestroy(size_t unit);
    void runSearches();
    std::set<std::string> _loopPaths; // the paths flown round and round: their type 2 (Patrol sets it)
    void scriptOrder(size_t unit);    // its order before given up, as a new one is given
    void runScriptOrders();
    // A special weapon fired at a unit out of its reach: the ship's order
    // (6) is to close to it and fire then, a beam's tow among them.
    struct SpecialOrder {
        std::string weapon;
        size_t target = 0;
    };
    std::map<size_t, SpecialOrder> _specialOrders;
    // A ship's special weapon triggered with nothing to fire at, by its
    // weapon's name: it fires at the ship's next target in its reach.
    std::map<size_t, std::string> _triggered;
    void runSpecialOrders();
    std::set<int> _teamsOff;             // computer players whose AI is off (DisableTeam)
    std::set<int> _atWillSides;          // players whose ships fire specials unpaced (AllowMultipleSpecialWeaponFire)
    std::set<int> _wormholeTravel;       // players whose ships' ways may go through wormholes (EnableWormholeTravel)
    std::map<size_t, gfx::Vec3> _onward; // ships sent into a wormhole on a way, and where it goes on to
    uint64_t _scriptPasses = 0;          // the rule engine's passes, for the strengths' every 200th
    bool _paused = false;                // the world held still, the scripts running on (PauseSimulation)
    std::optional<uint32_t> moreScriptCalls(const std::string &name, const MissionScripts::Arguments &args);
    std::set<size_t> _cannotDie;                        // CraftCannotDie
    std::optional<std::pair<double, bool>> _missionEnd; // when, in game seconds; whether failed
    // The scripts' titles and subtitles (0x648928), by id: shown only in a
    // cut scene, fading in or out over a second.
    struct OverlayText {
        std::array<int, 4> area{}; // x, y, width, height
        std::string text;
        std::array<float, 3> colour{};
        bool title = false;
        float fade = 0;
        bool shown = true;
    };
    std::map<int, OverlayText> _overlayTexts;
    int _nextOverlayText = 0;
    std::string _objectives;     // the objectives box's text
    std::string _objectivesFile; // where it was read from: "F1OB1.txt"
    bool _objectivesShown = false;
    // The scripts' voice messages, by id: until when, by their length.
    struct VoiceMessage {
        audio::SoundHandle handle = audio::kNoSound;
        double until = 0;
    };
    std::map<int, VoiceMessage> _voices;
    int _nextVoice = 0;
    std::map<std::string, std::string> _filesByName; // the install's files by their own names, as the game's index
    audio::Mixer *_mixer = nullptr;
    void drawCutScene(bool clear = true);            // its titles and fade, over what's drawn unless `clear`
    std::string pathByName(const std::string &name); // a file by its own name, wherever it is
    // The music in play (JukeBox, 0x6bb1d0): the player's race's tracks at
    // random, never the same twice running.
    std::vector<std::string> _tracks;
    audio::SoundHandle _track = audio::kNoSound;
    int _lastTrack = -1;
    bool _jukebox = false; // playing, a track after each
    int _jukeboxUpdates = 0;
    uint32_t _trackRoll = 0x2545f491u;
    void playMusic();
    void stopMusic();
    void runMusic();
    // The bridge (0x648180): shown in a cut scene, its race, whether its
    // view screen shows the movie rather than the world, and when its
    // lights began; its movie, the times left to play it, its sound.
    int _bridgeType = 0;
    bool _bridgeShown = false;
    bool _bridgeOnScreen = false;
    double _bridgeLightsFrom = 0;
    std::unique_ptr<PanelMovie> _bridgeMovie;
    bool _bridgeMoviePlaying = false; // else its last frame held, if any
    int _bridgeMoviePasses = 1;       // 0 or under: over and over
    audio::SoundHandle _bridgeMovieSound = audio::kNoSound;
    std::array<int, 4> bridgeScreen() const; // the view screen: x, y, width, height
    std::string bridgePrefix() const;
    void stopBridgeMovie();
    void drawBridge(uint64_t millis, const MapScene::Camera &view);
    std::array<int, 4> _bridgeMovieRect{};            // where it plays: the view screen when it began (0x47a5f0)
    void drawBridgeMovie(uint64_t millis, bool held); // its frame, if it's open, or held
    Cineractive _cine;                                // the scripts' cut scene
    bool _gridShown = true;                           // GridVisible, the same the player's grid key toggles (0x616c20)
    std::map<size_t, float> _warpSpeeds;              // the definitions' warp speeds of those SetWarpSpeed changed
    Cineractive::Locate locateForCine();              // where a unit or map object of a handle is, for it
    void runScripts(double seconds, double clockSeconds);
    std::optional<uint32_t> scriptCall(const std::string &name, const MissionScripts::Arguments &args);
    // The scripts' handles: a unit's kUnitHandles on by its place, a map
    // object's kObjectHandles on by its; well clear of the counts the
    // scripts keep, so a saved game can tell a handle among their values.
    static constexpr int32_t kUnitHandles = 0x40000;
    static constexpr int32_t kObjectHandles = 0x100000;
    static int32_t handleOfUnit(size_t unit) { return kUnitHandles + int32_t(unit); }
    std::optional<size_t> unitOfHandle(int32_t handle) const; // a living unit's
    std::optional<gfx::Vec3> placeOfHandle(int32_t handle) const;
    std::optional<double> _settledAt; // the game's seconds when it was settled
    bool _menuWanted = false;
    bool _targeting = false;   // the attack button pressed: the next click picks the target
    uint32_t _roll = 12345;    // the shots' damage rolls
    int _cineUnit = -1;        // the cinematic view's unit while none is selected
    double _cineUntil = 0;     // the game's second it moves on from it
    uint32_t _cineRoll = 2024; // its choices' rolls
    std::vector<Site> _sites;
    gfx::MeshId _cellMesh = 0;
    gfx::TextureId _cellTaken = 0;
    gfx::TextureId _cellFree = 0;
    gfx::TextureId _cellBlocked = 0;
    gfx::MeshId _ringMesh = 0;
    gfx::TextureId _ringTexture = 0;
    MapScene::Camera camera() const;
    void pressControl(int slot);                              // a control panel's button pressed
    void build(double seconds);                               // the builders' queues on by `seconds`
    void launch(size_t builder, const std::string &item);     // a unit built
    void place(int x, int y);                                 // the station being placed, at a point of the screen
    void raise(const Site &site);                             // a station built
    std::optional<size_t> nearestMiningOf(size_t unit) const; // its side's, a freighter's to work for
    void addFighter(const std::string &odf);
    void fight(double seconds);
    // unitAt's, but not a destroyed one; a target, not a wormhole either
    int liveUnitAt(const gfx::Mat4 &viewProj, int x, int y, bool target = false) const;
    void headFor(size_t unit, const gfx::Vec3 &point); // a script's ship sent there, by the planner's way
    /** Ships sent to a point by sendTo, through a wormhole if their player's way may take one. */
    void moveGroup(const std::vector<int> &group, const gfx::Vec3 &point, bool formation);
    /** The links a player's ways may take: none until EnableWormholeTravel lets it (0x434c30). */
    std::vector<Movement::Link> linksFor(int slot, std::vector<size_t> &holes) const;
    gfx::Mat4 pickingViewProj() const; // the camera's, as clicks are picked by
    // by: the slot of the player whose shot it was; selfDestruct: its radius, if it destroyed itself
    void destroy(size_t unit, int by, float selfDestruct = 0);
    /** A shockwave's definition into `e`: how it spreads, out to its radiusFactor times `size`, and what it does. */
    void shockInto(Explosion &e, const Odf &shock, float size);
    /** An artillery shell come to its point: its blast left there. */
    void land(const Combat::Shot &shell);
    void shake(double now, double seconds);      // the shockwaves' damage
    float harm(size_t unit, float damage) const; // the damage a unit takes, by the campaign's difficulty
    // events.odf's announcements, and when each was last said.
    Events _events;
    std::map<std::string, double> _saidAt;
    void announce(const std::string &event, size_t unit); // about `unit`, in its race's voice
    // An event fired at `unit`: its place kept, its sound, its ring and its
    // text (0x43a1f0), unless it was within its TriggerInterval.
    void fire(const Events::Event &event, const std::string &name, size_t unit);
    // The units' own voices, by the slots of their definitions' keys
    // (0x5a0fd0); said for the player's orders only.
    enum Voice : int {
        kVoiceSelect,
        kVoiceAttack,
        kVoiceRedAlert,
        kVoiceYellowAlert,
        kVoiceGreenAlert,
        kVoiceStop,
        kVoiceMove,
        kVoiceRepair,
        kVoiceTransport,
        kVoiceCloakEngage,
        kVoiceCloakDisengage,
        kVoiceStandDown,
        kVoiceAcknowledge,
        kVoiceCancelBuild,
        kVoices
    };
    void voice(const std::vector<int> &units, Voice slot);
    int _voiceSaid = kVoices; // the slot said last, and when, in the clock's milliseconds
    uint64_t _voiceAt = 0;
    bool _unitSpeech = true; // the sound settings' Unit Speech and Alert Audio
    bool _alertAudio = true;
    // The message lines at the top left, at most 6; the top one goes each
    // RTS_CFG.h SCROLL_INTERVAL (300) frames drawn.
    std::deque<std::string> _messages;
    int _scrollFrames = 0;
    void pushMessage(const std::string &line);
    // The chat line Enter opens (Input.map's chat, 0x4a63d0), and what's
    // typed on it.
    bool _chatting = false;
    std::string _chat;
    bool _cheatWon = false; // kobayashimaru typed (0x4a372a)
    void sendChat();
    std::string playerName() const;
    // The places SaveLocation events kept, newest first, and the next Space
    // jumps to.
    std::array<gfx::Vec3, 3> _places{};
    int _placeCount = 0;
    int _placeCursor = 0;
    void detectCloaked();            // who sees which cloaked units, this frame
    float scanOf(size_t unit) const; // how far it sees now
    bool revealed(size_t unit, int slot) const;
    bool seenBy(size_t unit, int slot) const; // within a sight of the player or its allies
    bool attack(int target); // the selected units with weapons take it as their target: whether any did
    void pursue();
    /** Shows a cloaked unit sent to attack `at` once it is near enough, as the original's orders do. */
    void decloakToAttack(size_t unit, const gfx::Vec3 &at, float reach);
    void directFights();                 // with the Director's Cut: the centres, and each fighting ship's way
    void keepInside(gfx::Vec3 &p) const; // a place kept MAP_EDGE_BUFFER (100) inside the map
    void separateShips();                // ships pushed apart by their shields' ellipsoids, as each frame's 0x461530
    const std::vector<std::vector<gfx::Vec3>> &
    attackPathsOf(const std::string &odf); // ships whose target is out of their weapons' reach fly after it
    bool usable(size_t unit, const Combat::Special &special) const;     // researched, made, charged and ready
    bool on(size_t unit, const Combat::Special &special) const;         // a cloak up, a beam held, a toggle running
    bool researched(size_t unit, const Combat::Special &special) const; // its pod's, if it wants one
    bool yardReady(const std::string &podTooltip) const; // whether the yard of the ship a pod refits can be built
    void useSpecial(const std::string &button,
                    int target); // the selected units with it fire it, at target if it wants one
    void fireSpecial(size_t unit, Combat::Special &special, int target,
                     const std::optional<gfx::Vec3> &point = std::nullopt); // `point` for one fired at a place
    void moveMines(double seconds);
    void uncloakHit();
    // special_weapons.cpp: the special weapons past the first few.
    static bool madeKind(const Combat::Special &special);   // whether Reluva makes it
    static bool wantsPoint(const Combat::Special &special); // fired at a point of the map: the transwarps
    bool fireMore(size_t unit, Combat::Special &special, int target, const std::optional<gfx::Vec3> &point);
    // What an area weapon acts on (0x4ff270, 0x4ff6f0): by its hitCondition,
    // in the square of its range about it in the grid's order, up to its
    // maxTargets, within its range squared.
    std::vector<size_t> areaTargetsOf(size_t unit, const Combat::Special &special) const;
    void firePoint(const std::string &button, const gfx::Vec3 &point);
    // A ship's transwarp drive jumps it alone; a transwarp gate's generator
    // opens or shuts its conduit, a pair of wormholes (0x4e2210, 0x504e20).
    void transwarp(size_t unit, Combat::Special &special, const gfx::Vec3 &point);
    struct Conduit {
        size_t near = 0; // the wormhole by the gate, a unit
        size_t far = 0;  // the one at the point
        double left = 0; // seconds till it shuts
    };
    std::map<size_t, Conduit> _conduits; // by gate
    struct Jump {
        size_t unit = 0;
        gfx::Vec3 to{};
        double at = 0; // the game's seconds it's there
    };
    std::vector<Jump> _jumps;
    void closeConduit(size_t gate);
    void runTranswarps(double seconds);
    void runEffects(double seconds); // the fields, beams, drains and what wears off
    // crew.cpp: transporting, boarding and capture, repair and recrew.
    void transport(size_t unit, size_t target);
    void runCrew(double seconds);
    void fromPool(size_t unit, Hud::Resources &bank, double seconds); // recrewing, 20 a second
    void capture(size_t unit, int slot, float crew);
    std::optional<size_t> repairStationFor(size_t ship) const;
    // Decommissioning: a station at once, a ship once at a repair bay; then,
    // DECONSTRUCT_PERCENT_TIME of its buildTime on, its decommissionValue
    // and crew back to its player (0x4624b0, 0x462510, 0x458f4c).
    struct Decommission {
        std::optional<size_t> bay; // for a ship, the station it goes to
        double left = -1;          // seconds to its end; less than 0 till it's begun
    };
    void decommission(size_t unit);
    /// The freighters among `units` out of their rounds, as an order to go elsewhere takes them.
    void stopWorking(const std::vector<int> &units);
    void runDecommissions(double seconds);
    void forget(size_t unit);    // gone from play: orders, targets and work of it dropped
    void freeCells(size_t unit); // a station's, gone, off the grid
    // wormholes.cpp: the wormholes, paired, and the ships they carry
    // through (docs/.../systems/wormholes.md).
    struct Wormhole {
        enum class State : uint8_t { kClosed, kOpening, kOpen, kClosing };
        std::optional<size_t> unit;   // a unit's, or else the map's object
        std::optional<size_t> object; // its place in _mapObjects
        int partner = -1;
        State state = State::kClosed;
        float scale = 10;
        float closedScale = 10;
        float openScale = 50;
        float rate = 20; // its scale's change a second, opening or closing
        float speedRange = 50;
        float maxSpeed = 4;
        std::string openSound;
        std::string closeSound;
        int team = -1; // only its ships go through, if it's set (SetWormholeTeam)
        bool gone = false;
    };
    // A ship on its way into a wormhole, or out of its partner.
    struct Passage {
        size_t unit = 0;
        size_t hole = 0;
        bool out = false;
        std::array<gfx::Vec3, 4> curve{}; // from, to, and the tangents at each
        float t = 0;                      // 0 to 1 along it
        float length = 1;
        float height = 0;              // the ship's, as it went in
        std::optional<gfx::Vec3> held; // an order given on the way, kept till it's out
    };
    void addWormhole(const Odf &def, std::optional<size_t> unit, std::optional<size_t> object);
    std::optional<size_t> wormholeOfHandle(int32_t handle) const;
    /** The handle scripts know a wormhole by: its unit's, or its map object's. */
    int32_t handleOfWormhole(size_t hole) const;
    /** The wormhole a ship going to `to` is shorter through, if any. */
    std::optional<size_t> shortcutFor(size_t unit, const gfx::Vec3 &to) const;
    /** The map's wormhole under the pointer, if any: one a click there sends ships into. */
    std::optional<size_t> wormholeOnScreen(const gfx::Mat4 &viewProj, int x, int y);
    std::optional<size_t> wormholeNear(const gfx::Vec3 &point) const; // within 5 of its middle
    gfx::Vec3 wormholeAt(size_t hole) const;
    /**
     * Sends a ship into a wormhole, by its queue's point.
     * @param way the planner's way to the wormhole, if it came by one
     * @param onward where that way goes on to from the far side
     */
    void sendThrough(size_t unit, size_t hole, std::vector<gfx::Vec3> way = {},
                     std::optional<gfx::Vec3> onward = std::nullopt);
    void enterWormhole(size_t unit, size_t hole);
    void runWormholes(double seconds);
    void loseWormhole(size_t hole);
    void playWormholeSound(const std::string &name);
    bool inWormholeQueue(size_t unit) const;
    std::vector<Wormhole> _wormholes;
    int _waitingWormhole = -1;                                // the one the next made pairs with
    std::map<size_t, std::pair<size_t, gfx::Vec3>> _boundFor; // ship: the wormhole, the point it joins its queue at
    std::vector<Passage> _passages;
    std::map<size_t, Decommission> _decommissioning;
    bool disabled(size_t unit) const; // without crew, it neither moves nor fires
    bool active(double until) const { return double(_last) / 1000 < until; }
    std::vector<int> obeying(const std::vector<int> &selection) const; // those not scrambled
    std::optional<size_t> addShip(const std::string &odf, const gfx::Vec3 &at, float heading,
                                  const MapScene::Unit &owner);
    void makeCells();
    void makeShotMesh(); // a strip along +x, from -1 at its tail to 0 at its head, a unit either side
    void drawShots(const MapScene::Camera &view);
    // The transporter's glow (xtransport) over a unit: one a script put
    // on it, or one sending or taking a boarding party (0x469be0, 0x463630).
    std::set<size_t> _billboards;
    std::unique_ptr<CreditsScreen> _credits; // the credits over play (StartCredits)
    void drawCredits(uint64_t millis);       // their page over the world, before the interface (0x5ac78c)
    void drawBillboards(const MapScene::Camera &view, double now);
    void drawEffects(double now); // the shields' glows and the explosions, at the game's seconds
    gfx::MeshId _shotMesh = 0;
    // By sprite: its texture, and its rectangle in it (u0, v0, u1, v1).
    std::map<std::string, std::pair<gfx::TextureId, std::array<float, 4>>> _shotLooks;
    std::optional<Footprint> footprintOf(const std::string &odf, const gfx::Vec3 &at, float fallback);
    bool placeable(const gfx::Vec3 &site, const Footprint &station, int slot) const; // for `slot`'s builder
    Hud::Resources *bankOf(int slot); // a player's counters: the player's, or a computer's
    // A mission in play, past what its kind decides: the units it starts
    // with, the players (_players) and their tree.
    Error play(gfx::Renderer3D *renderer, const BznMap &parsed, const std::vector<MapScene::StartUnit> &units,
               MapScene::Cover cover, const Hud::Resources &start, uint64_t millis, const std::string &treeFile);
    void startSite(size_t builder, const gfx::Vec3 &at, const std::string &item, const Footprint &station);
    void think(double seconds);             // the computer players'
    Combat::Pace paceOf(size_t unit) const; // how it moves, for a shot's chance
    void pace();                            // each ship's _paces from how it flies and fights this frame
    // A computer player: its slot, its build list, its counters.
    // A scout exploring (the explore order, 0x42a2a0): how far from where
    // it began it looks, the cell it's making for, and where it was 6
    // seconds since.
    struct Explorer {
        float radius = 500;
        gfx::Vec3 from{};
        gfx::Vec3 target{};
        gfx::Vec3 was{};
        double wasAt = 0;
    };
    struct Computer {
        int slot = 0;
        std::string race;
        bool stances = false;
        ComputerPlayer::Stance stance = ComputerPlayer::Stance::kNormal;
        std::vector<ComputerPlayer::Element> list;
        Hud::Resources bank;
        double crewCarry = 0;
        Strategy::Personality personality;
        std::string personalityFile; // the last AIP laid over it, as AIP_Name keeps it
        std::vector<bool> explored;  // by strategic cell, row by row: seen
        Strategy::Scheduler scheduler;
        std::map<size_t, std::pair<float, float>> escortFrom; // where each ship it escorts was when it came
        std::set<size_t> fighting;                            // its ships sent to fight where they are
        std::map<size_t, Explorer> explorers;                 // its scouts exploring, out of the scheduler's hands
        double specialsIn = 5;                                // seconds till its ships may fire a special weapon
        // At each plan: the hottest threat cell it saw a unit in, and that
        // unit's place; the most enemy stations in a cell it has explored,
        // -1 none explored.
        double hottest = 0;
        gfx::Vec3 hottestAt{};
        int stationsMost = -1;
        // Where its stations go by (AI_Base_Building's m_base_x, m_base_z):
        // its starbase's spot, then a moon for each mining station's base.
        std::vector<gfx::Vec3> bases;
        std::vector<size_t> baseMoons; // into _moons, by base past the first
        size_t lastBase = 0;           // the base it built by last (m_current_base)
        // Spots lately taken, by base and their place in its rings: the looks
        // left before they're tried again (m_location_off_limits).
        std::map<std::pair<size_t, int>, int> offLimits;
    };
    void plan(Computer &c);    // its ships' goals
    void explore(Computer &c); // the cells its units stand in, seen
    void walk(Computer &c);    // its scheduler's bids walked, and its ships ordered
    void runExplorers(Computer &c);
    void fireSpecials(Computer &c, double seconds); // its paced special weapon (0x4193b0)
    // commanded: it has a target it was given, and looks round at nothing
    float specialScore(size_t unit, const Combat::Special &special, int &target, bool commanded,
                       std::optional<gfx::Vec3> *point = nullptr) const;
    std::vector<Strategy::Ship> shipsOf(const Computer &c) const;
    bool leaving(size_t unit) const; // still on its way out of the yard that built it
    bool held(size_t unit) const;    // leaving, and not yet past its yard's radius and its own
    // Where its station goes, by the base `e` names (0x4182f0).
    std::optional<gfx::Vec3> siteFor(Computer &c, const ComputerPlayer::Element &e, const Footprint &station);
    void weighStances(); // each Medium or Hard one's, by its strength against the others'
    void takeStance(Computer &c, ComputerPlayer::Stance stance);
    ConfigFile::Loader aiLoader() const; // reads AI/AIPs
    double _stanceClock = 0;             // seconds to the next weighing
    uint32_t _aiTicks = 0;               // the computer players' updates so far
    double _aiCarry = 0;                 // and the part of one to come
    // The steps from the cells seen of the last computer to plan: one for
    // all of them, which every walk's explore goals are tested against
    // (0x617c5c, 0x41d470, 0x40f590).
    std::vector<int> _seenSteps;
    // And the enemy stations by cell of the last computer to plan, which
    // every walk's attacks on bases are tested against: none there, the
    // goal is done (0x617c54, 0x41ea30, 0x40e5d0).
    std::vector<int> _enemyStations;
    void engage(); // armed units take the nearest enemy in reach
    /// The enemy nearest unit @p i in its weapons' reach that its alert
    /// would take (0x42e540), -1 for none; @p sees says what its player sees.
    int nearestInReach(size_t i, const std::function<bool(int, size_t)> &sees) const;
    /// What unit @p unit last went to, a handle, 0 none: its process's
    /// GotoObject (+0x7c), set by a move (0x425c05), a follow (0x425ef2)
    /// and Search and Destroy (0x42a19b), not by an attack or an alert.
    int32_t goingTo(size_t unit) const;
    int huntTarget(size_t unit) const;               // what a computer's hunt goes for now, or -1
    void gridOrder(std::vector<size_t> &list) const; // sorted as the map's grid gives them
    float reachOf(size_t i) const;                   // its longest weapon's range less 25, hull to hull
    float apart(size_t i, size_t j) const;           // between two units' hulls
    std::vector<float> _scans;                       // by unit: how far it sees (rangeScan)
    std::vector<bool> _aimsAtPlaces;                 // by unit: a weapon of its has targetLocation
    std::vector<float> _damagedScans;                // and with its sensors out (damagedScan)
    std::vector<int> _avoidanceClasses;              // by unit: its avoidanceClass, which smaller ships give way to
    std::vector<bool> _avoidMe;                      // by unit: whether ships steer round it
    std::vector<float> _attackPowers;    // by unit: attackPower, its maxHealth's share a computer player fears
    std::vector<float> _intrinsicValues; // and intrinsicValue, what it's worth to attack
    std::vector<bool> _scouts;           // by unit: a scout (its definition's scout)
    std::vector<bool> _canAttack;        // by unit: its definition's canAttack, 0 for freighters and builders
    std::vector<bool> _atWill;           // by unit: fires its special weapons unpaced (alwaysUseSpecialWeapons)
    std::vector<Computer> _computers;
    std::vector<std::string> _classes; // by unit: its classLabel, lower case
    void drawPlacement(const MapScene::Camera &view);
    std::vector<std::string> ownedOdfs() const; // the player's units' definitions
    void makeRing();
    uint64_t _last = 0;
};

} // namespace reluva::storm3d
