// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "graphics/gfx3d.h"
#include "image/image.h"
#include "common/types.h"
#include "video/bink.h"
#include "engines/awe/ui/game_overlay.h"
#include "engines/awe/formats/ac2.h"
#include "engines/awe/game/actor.h"
#include "engines/awe/game/conditions.h"
#include "engines/awe/game/dialogue.h"
#include "engines/awe/render/particles.h"
#include "engines/awe/game/script.h"
#include "engines/awe/game/story.h"
#include "engines/awe/game/walk_grid.h"
#include "engines/awe/ui/game_text.h"
#include "engines/awe/ui/page.h"
#include "engines/engine.h"
#include "engines/awe/formats/gr2.h"
#include "engines/awe/formats/model.h"
#include "engines/awe/render/model_draw.h"
#include "engines/awe/render/movie_player.h"
#include "engines/awe/formats/savegame.h"
#include "engines/awe/render/shadows.h"
#include "engines/awe/render/sprite.h"
#include "engines/awe/game/camera.h"

#include <array>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::awe {

/**
 * The game's settings, as its options screen sets them (0x490048..):
 * volumes and brightness 0..10, the rest on (1) or off.
 */
struct GameOptions {
    /** The settings, by their index in `values`. */
    enum { kMusic, kSound, kGamma, kCaptions, kShadows, kWater, kFog, kRain, kAntiAlias, kCount };
    int values[kCount];
    /** The game's defaults. */
    GameOptions();
    /** A setting, by its index. */
    int get(int i) const { return values[i]; }
};

namespace motoe {
struct TornLetter;
struct Safe;
struct PuzzleBox;
} // namespace motoe
namespace attwn {
struct DepositBox;
} // namespace attwn
namespace euts {
struct ChemistrySet;
struct FingerBoard;
struct Letter;
struct Phone;
struct RingBox;
struct Timeline;
} // namespace euts

/**
 * The game: its scenes (`Locations/<location>/<scene>.ac2`) shown and
 * played, with the scripts, the characters, the conversations and the
 * game's screens. A game starts when the page is shown.
 *
 * The data viewer's Scenes page (SceneBrowser, pages/scene_browser.h) is
 * this page with the scene browser over it, through the hooks below;
 * reluva has none of it.
 */
class ScenePage : public Page, public ScriptHost, public DialogueHost {
public:
    /** @param gameTitle The window's title: the game's name. */
    explicit ScenePage(ViewerContext &ctx, std::string gameTitle = {});
    ~ScenePage() override;
    // The game's screenshots are named after it.
    const char *name() const override { return "Game"; }
    size_t count() const override { return _names.size(); }
    void activate() override;
    /** Select a local save before activating the game page. */
    void setResumeSave(std::string id) { _resumeSave = std::move(id); }
    /** Startup or asynchronous restore failure, if any. */
    Error sessionError() const override { return _resumeError; }
    /** Enumerate parsed local saves for Murder on the Orient Express. */
    static std::vector<SavedGameInfo> localSaves(const GameTarget &target);
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    /**
     * Adventure shortcuts exposed to the launcher; mouse picking remains native.
     * @param letterKeys whether the game opens its menus with P, S and L
     *        (GameFlow::letterKeys), which are then actions too.
     */
    static std::vector<input::Action> inputActions(bool letterKeys);
    /** Configure local shortcut overrides for the playable frontend only. */
    void configureInput(const std::map<std::string, std::string> &settings);
    void update(uint64_t nowMs) override;
    bool uses3D() const override { return _renderer != nullptr && _drawing; }
    bool wantsEscape() const override { return _movie != nullptr || _playing; }
    bool wantsF12() const override { return _playing && _ctx.game && _ctx.game->developer.code; }
    bool quitRequested() const override { return _quit; }

    // For tools (reluva-tool awe game-run; scene_autoplay.cpp).

    /**
     * A new game started without the menus at an act ("04a": its PreLoad,
     * location and Post Load), from a developer's save ("slot7") or from
     * a player's in the saves folder ("save:slot0"); "new" leaves it at
     * the main menu.
     */
    void startAt(const std::string &where);
    /** A script run as the scenes' are (a tool's: "startpass michel"). */
    void runCommands(const std::string &script) { _runner->run(script); }
    // Every line of the script log, passed on.
    std::function<void(const std::string &line)> onLog;
    /**
     * A player who only waits: the yes/no box closed, movies skipped, the
     * choice `chooser` picks (else the one taken least) taken, lines cut
     * short when cutLines.
     * @return What it did, "" if nothing.
     */
    std::string autoplay();
    /** The seconds of movies autoplay() skipped, what was left of each. */
    double skippedMovieSeconds() const { return _skippedMovieSeconds; }
    // Whether autoplay cuts each line short (a tool in a hurry), or lets it
    // play out, its voice too.
    bool cutLines = true;
    /**
     * Nothing drawn (a tool that only follows the scripts). Drawing again,
     * the page is drawn at once, as it is now (the scene may have changed
     * meanwhile).
     */
    void setDrawing(bool on) {
        const bool was = std::exchange(_drawing, on);
        if (on && !was)
            draw();
    }
    /** Where the game is and what it's busy with, for a tool's report. */
    struct GameStatus {
        std::string scene;
        std::string act;
        std::string event;
        bool idle = true;
        bool talking = false;
        bool movie = false;
        bool loading = false;
        bool puzzle = false;
        bool fading = false;
    };
    /** The game's status now. */
    GameStatus status() const;
    // For the tools: And Then There Were None's timer (GameState::clock)
    // stopped, so a route doesn't depend on how fast its lines go by, and
    // time passed on purpose (passTime).
    bool clockRuns = true;
    /** Moves And Then There Were None's timer on by `seconds`. */
    void passTime(float seconds) { _state.clock += seconds; }
    /** Whether it shows one of the game's menus, the main menu among them. */
    bool inMenu() const { return inMenuScene() || atMainMenu(); }
    /**
     * The hotspots, characters and pictures that could be clicked now, by
     * their names (else their files), in the scene's order; and a click on
     * one (its script run, as a click runs it; false if there's no such
     * one).
     */
    ///@{
    std::vector<std::string> clickables() const;
    bool click(size_t i);
    ///@}
    /**
     * Where a player's mouse would click the clickable i: a point where
     * the game's pick finds it (0x435eb0) and clicks are taken, its
     * rectangle tried first; false if there's none on the screen.
     */
    bool pointFor(size_t i, int &x, int &y) const;
    /** The same with an item in hand (a use's point): the pick tries more. */
    bool pointFor(size_t i, int &x, int &y, const std::string &holding);
    /** An item taken up into the hand, as the inventory's click takes it. */
    void takeUp(const std::string &item) { holdItem(item); }
    /** Whether the clickable i has a script (Antoinette may not). */
    bool clickRuns(size_t i) const;

    // The inventory (scene_inventory.cpp).

    /**
     * An item used on an object, as the game does when one in hand is
     * clicked on it (0x41c050): its conditional scripts asking for it,
     * else uselist.txt for a character, else "can't" (false then).
     */
    bool useItem(const std::string &item, const Ac2Record &target);
    /** Items combined (combinelist.txt), as the combine page or the game's own inventory does. */
    bool combineItems(const std::vector<std::string> &parts);
    /** The items the clickable i asks for (its scripts' "use", uselist.txt) that Poirot has. */
    std::vector<std::string> itemsFor(size_t i);
    /** Of those, the ones the cursor shows would be taken (0x419e90). */
    std::vector<std::string> usableItems(size_t i);
    /** An item used on the clickable i, as useItem(). */
    bool useOn(const std::string &item, size_t i);
    /** The parts of each combinelist.txt row that could be combined now. */
    std::vector<std::vector<std::string>> combinations();
    /**
     * The items a combinelist.txt row lets be taken apart now, and one
     * taken apart (the combine page's right-hand box, then the gears).
     */
    ///@{
    std::vector<std::string> decombinable();
    bool decombineItem(const std::string &item);
    ///@}
    /**
     * The game's own inventory's Examine (GameOverlay::examinable): what
     * it would do something with now, and those items examined; none, or
     * false, without a window of its own.
     */
    ///@{
    std::vector<std::vector<std::string>> examinable() const;
    bool examineItems(const std::vector<std::string> &items);
    ///@}

    // For a player that searches (reluva-tool awe game-run -solve).

    /** The story state. */
    const GameState &gameState() const { return _state; }
    /** The act on, as acts.txt has it; null before the story begins. */
    const ActRow *actRow() const { return _story ? _story->row() : nullptr; }
    /**
     * Every clause of a condition the game tests is told
     * (GameState::onTest); and whether a condition holds now, untold.
     */
    ///@{
    void watchConditions(std::function<void(std::string_view, bool)> f) { _state.onTest = std::move(f); }
    bool holds(const std::string &condition) {
        auto watch = std::move(_state.onTest);
        _state.onTest = nullptr;
        const bool h = testCondition(condition, _state);
        _state.onTest = std::move(watch);
        return h;
    }
    ///@}
    /**
     * The game saved to memory, and loaded from it as the save and load
     * screens do (false if the save doesn't read).
     * @param name the save's name, as typed on the save screen
     */
    ///@{
    std::vector<uint8_t> saveToMemory(const std::string &name = "search") const;
    bool loadFromMemory(const std::vector<uint8_t> &data);
    ///@}
    /**
     * For the tools' save and load: as if the scene had been entered with
     * that scene left last, its objects tested again for "lastscene".
     */
    void setLastScene(const std::string &scene) {
        _state.lastScene = scene;
        retestObjects();
    }
    // Who picks the dialogue's choices: the index, or -1 for the tool's
    // own (the one taken least).
    std::function<int(const std::vector<std::string> &choices)> chooser;
    /** The items whose back has an Examine Event, and that back looked at (false if it can't be). */
    ///@{
    std::vector<std::string> flippableItems();
    bool flipItem(const std::string &item);
    ///@}
    /**
     * The notebook's documents (by the name listed) whose Event reading
     * them runs, and one read so, not shown (false if it can't be).
     */
    ///@{
    std::vector<std::string> readableDocuments();
    bool readDocument(const std::string &name);
    ///@}
    /** The bar's cars that can be travelled to now, and the travel (false if it can't be). */
    ///@{
    std::vector<int> travelCars();
    bool travel(int car);
    ///@}
    /**
     * The fingerprint cards the magnifier would match (a person's print
     * and a thing's whose Flipped Description names it), not compared yet;
     * a pair compared, as the cards page does with them shown.
     */
    ///@{
    std::vector<std::pair<std::string, std::string>> matchingPrints();
    bool comparePrintCards(const std::string &person, const std::string &thing);
    ///@}
    /** Whether clicks are taken now: the runner unlocked, no conversation or movie on. */
    bool clickable() const { return !_runner->locked() && !_dialogue->active() && !_movie; }
    /**
     * The puzzle screen open ("tornletter", "puzzlebox", "depositbox",
     * "chemistry", "phone", or the safe's SafeRules::kind; "" none), whether it's solved, and the
     * next of a player's inputs that solve it, worked out from the
     * puzzle's own checks and made as the mouse makes them (false if
     * there's none to make now).
     */
    ///@{
    std::string puzzleOpen() const;
    bool puzzleSolved() const;
    bool puzzleStep();
    ///@}

    /**
     * A player's hand (scene_interface.cpp): what the mouse or a key does
     * next towards a goal, decided from what's on the screen now. An item
     * is taken up from the inventory window's page and the window put
     * away before it's used; a car is gone to by the bar, shown by the
     * mouse at the top; combining puts the parts in the combine page's
     * boxes and turns the gears; and so on. So a route can be played by
     * the mouse and keys alone (awe game-run -hand).
     */
    struct HandGoal {
        /** What's to be done. */
        enum class Kind { kClick, kUse, kTravel, kCombine, kFlip, kCompare, kExamine, kRead } kind = Kind::kClick;
        size_t target = 0;              // Click, Use: the clickable
        std::vector<std::string> items; // Use, Flip: the item; Combine, Examine: the parts; Compare: person, thing;
                                        // Read: the document
        int car = 0;                    // Travel
        bool done = false;              // the last input made
        bool failed = false;            // no way to do it from here
    };
    /** An input a player makes: none now, the mouse moved, a click, a right click, or a key. */
    struct HandInput {
        /** The kinds of input. */
        enum class Kind { kNone, kMove, kClick, kRightClick, kKey } kind = Kind::kNone;
        int x = 0;
        int y = 0;
        uint32_t key = 0;
    };
    /** The next input towards `goal`, which it marks done or failed. */
    HandInput handStep(HandGoal &goal);
    /** The same through the game's own inventory (GameOverlay::hand). */
    HandInput handStepOverlay(HandGoal &goal);
    /** The same through Evil Under the Sun's windows (InventoryRules::windows). */
    HandInput handStepWindows(HandGoal &goal);
    /** The window and hand as words (for a tool's report). */
    std::string handState() const;
    /**
     * What the game asks of a player while it runs: a movie skipped
     * (Escape), the yes/no box's Yes, the choice `chooser` picks (else the
     * one taken least) clicked in the box, and, when cutLines, each line
     * clicked through once a click ends it.
     */
    HandInput handWhileRunning();

protected:
    // The viewer's hooks (SceneBrowser); the game's do nothing.
    /** What's shown when the page is: a new game. */
    virtual void showFirst() { newGame(); }
    /** A scene about to be loaded. */
    virtual void sceneLoading() {}
    /** Drawn over the scene's pictures (`objects` its objects shown), under the interface. */
    virtual void drawOverlays(const std::vector<const Ac2Record *> & /*objects*/) {}
    /** Drawn last, under the cursor. */
    virtual void drawFooter() {}
    /** The window's title. */
    virtual std::string windowTitle() { return gameTitle(); }
    /**
     * A mouse move, or a key the game didn't take; whether it was used.
     * The game's own come first.
     */
    virtual bool viewerEvent(const Event & /*ev*/) { return false; }

private:
    friend class SceneBrowser;

    // A character placed in the scene, animated as the game animates
    // them (Actor).
    struct Character {
        std::string name;
        std::shared_ptr<GpuModel> model;
        std::unique_ptr<Actor> actor;
        gfx::Mat4 placement{};
        /** A Bip01 bone's box as posed at pickFrame (the pick's, made again once the page has moved on). */
        struct PickBox {
            gfx::Mat4 m;
            const float *lo;
            const float *hi;
        };
        mutable std::vector<PickBox> pickBoxes;
        mutable uint64_t pickFrame = UINT64_MAX;
        // Where it stands and faces; while walking, the points still to
        // reach (world x, z).
        float x = 0;
        float y = 0;
        float z = 0;
        float rotY = 0;
        // Its pitch, roll and scale (0x425e60): the dead lying, the taller.
        float rotX = 0;
        float rotZ = 0;
        float scale[3] = {1, 1, 1};
        float home = 0; // its heading when placed, in degrees ("rotate home")
        bool player = false;
        std::string who;                   // "antoinette": the model's folder
        const Ac2Record *record = nullptr; // its object in the scene
        std::vector<std::pair<float, float>> path;
        float walkSpeed = 0; // world units a second, from the walk itself
        // The walk along it (0x442780, 0x4422c0): the current leg's length
        // still to walk (-1: the next leg to start), whether the first leg
        // turns on the spot first and is turning now, and running.
        float leg = -1;
        bool turnFirst = false;
        bool turningFirst = false;
        bool running = false;
        // The cell a click sent it to: clicked again while it walks there,
        // it runs (0x440de5, ac.exe 0x436169).
        WalkGrid::Cell clickedGoal;
        bool follower = false; // follows the player (FLLW, its COND holding)
        bool shadow = true;    // casts a shadow (MODL shadow, hideshadow/showshadow)
        float walkIn = 0;      // walking in: the distance left
        // A script waiting on it (one at a time, as the game's +0xb5c):
        // for "walk", "run", "rotate" or "anim" (that animation, by the
        // name asked and the name played).
        ScriptRunner *waiting = nullptr;
        std::string waitVerb;
        std::string waitAnim;
        std::string waitAnimAs;
        // Its own routine (the IDLE list), and whether "pause" stopped it.
        std::unique_ptr<ScriptRunner> routine;
        bool paused = false;
        // Props attached ("attach clipboard"), posed by its animations.
        std::vector<std::pair<std::string, std::shared_ptr<GpuModel>>> props;
        // Its meshes and its props' as skinned for the last frame, kept on
        // the GPU from frame to frame.
        SkinnedModel skinned;
        std::vector<SkinnedModel> propsSkinned;
        // Outdoors (scene_outdoors.cpp): the footprints it has left, the
        // time into its stride (+0x14f4) and the foot next down (+0x14f8),
        // and its breath in the cold.
        /** A footprint left. */
        struct Footprint {
            std::shared_ptr<GpuModel> model;
            float x = 0;
            float z = 0;
            float rotY = 0;
            float age = 0;
            size_t serial = 0; // its place after the scene's objects
        };
        std::vector<Footprint> footprints;
        float stride = 0;
        int foot = 0;
        std::unique_ptr<ParticleSystem> breath;
    };
    // What's drawn in 3D among the pictures, by depth: a character, or one
    // of its footprints.
    struct ModelSlot {
        size_t character = 0;
        int footprint = -1;
    };
    // A video loop the scene shows (the countryside going by a window),
    // by the object that places it.
    struct Loop {
        std::unique_ptr<bink::Movie> movie;
        image::Image frame;
        size_t next = 0; // the frame to decode next
        float start = 0; // when it started (shown), in the page's seconds
        // Evil Under the Sun's showings every BNKX "every" seconds: the
        // seconds waited, whether a showing is on, and hidden between.
        float waited = 0;
        bool showing = false;
        bool off = false;
        bool paused = false; // held on its frame (BinkPause)
        bool once = false;   // played once whatever its BNKX says
    };
    void load();
    void loadLoops();
    // Draws a particle system's particles through the scene's camera.
    void drawParticles(const ParticleSystem &system, bool keepAlpha);
    // Advances the loops to `time` seconds; whether any frame changed.
    bool advanceLoops(float time);
    float _loopsAt = 0; // the time advanceLoops last had
    // A loop held on its frame or let go on from it; rewound, to its first
    // frame and held (a Bink's BinkGoto 1 and BinkPause).
    void pauseLoop(const Ac2Record *o, bool pause);
    void rewindLoop(const Ac2Record *o);
    // Whether a loop played once has shown its last frame, or isn't loaded.
    bool loopEnded(const Ac2Record *o) const;
    bink::Movie::Rgb movieColours() const;
    void loadCharacters();
    void draw();
    void releaseGpu();
    void line(int x0, int y0, int x1, int y1, Color c);
    // A convex polygon (screen points), blended over the screen.
    void fillPolygon(const std::vector<std::pair<float, float>> &points, Color c, uint8_t alpha);
    // Walks the player's character to where the screen point is on the
    // floor, along a path through the grid.
    void walkTo(int sx, int sy);
    // Scripts: a click on a hotspot runs its script (or the first of its
    // conditional ones whose condition holds); the page does what they ask.
    bool start(ScriptRunner &runner, const ScriptEvent &e, bool wait) override;
    // The dialogue's host: voices, event files, the scene's name.
    bool playVoice(const std::string &file) override;
    bool voicePlaying() override;
    void stopVoice() override;
    std::string readText(const std::string &file) override;
    std::string sceneName() override;
    void turnHead(const std::string &speaker, const std::string &target) override;
    void loadDialogue();
    bool startTalk(ScriptRunner &runner, const ScriptEvent &e);
    const Ac2Record *characterAt(int sx, int sy) const;
    std::string scriptText(const std::string &name) override;
    const Ac2Record *hotspotAt(int sx, int sy) const;
    void runScript(const Ac2Record &object);
    Character *scriptCharacter(const ScriptRunner &runner);
    // Walks a character to a cell along a path; false if there's none.
    bool walkCharacter(Character &c, WalkGrid::Cell goal, bool toPoint, bool run = false);
    // "scene <name> [wp] [flag]": the act's variant of it, the player at
    // walk point wp (-1: where they were when it was last left).
    bool changeScene(const std::string &name, int entry, bool walkIn = false);
    // A follower goes after the player (0x4400a0).
    void follow(Character &f);
    // A scene shown in a game (N): its visit noted, its music and its
    // first event whose condition holds (0x4362b0).
    void enterScene();
    void playMusic();
    void newGame();

    // Saved games (scene_saves.cpp; docs/engines/awe/games/motoe/systems/saves.md). The
    // game's own format: Saved.Games/slot<N>.ac2 and .bmp, quick.ac2,
    // kept in Reluva's save folder for the game.
    std::filesystem::path savesFolder() const;
    // The game's saves' extension and layout (GameInfo::saves).
    std::string saveExtension() const;
    SlotLayout slotLayout() const;
    OptionsLayout optionsLayout() const;
    SaveLayout saveLayout() const;
    SaveGame captureSave(const std::string &description) const;
    // "preload": the story state from a save; "load" then goes there.
    bool preload(const std::filesystem::path &file, bool fromGame);
    bool preloadData(const std::vector<uint8_t> &data, const std::string &what);
    void finishRestore();
    // "menu <name>", "previous [scene]": the menus and back.
    void openMenu(const std::string &name);
    void previous(bool toScene);
    // A game key: the in-game, save or load menu (the view kept for the
    // thumbnail), F2 quick save, F3 quick load. False if it isn't one.
    bool gameKey(uint32_t key, bool ctrl = false);
    bool adventureInputActive() const;
    bool dispatchAdventureAction(const std::string &id);
    bool handleAdventureInput(const Event &ev);
    void updateAdventureInput();
    input::Resolver _adventureEvents;
    input::Resolver _adventurePads;
    input::Resolver _adventureHeldEvents;
    input::ActionEdges _adventureEventEdges;
    std::vector<input::Action> _adventureActions; // inputActions() for this game
    bool _adventureLetterKeys = true;             // GameFlow::letterKeys
    bool _adventureConfigured = false;
    bool _adventureFocused = true;
    input::ActionEdges _adventurePadEdges;
    bool quickSave();
    void saveLast();
    // The screen's message (0x4168c0): "Save Game" on the placard for 1.5
    // s after F2, put away early by a click or a key; and the caret's
    // blink, on and off every 0.33 s (0x414400).
    std::string _message;
    float _messageTime = 0;
    float _caretTime = 0.33f;
    bool _caretOn = false;
    void drawMessage();
    // The save and load screens (a scene's PUZZ save/load: 0x4347a0,
    // 0x424260).
    struct SlotMenu {
        bool save = false;
        int count = 0; // slots there are
        // first slot shown (a multiple of 3), the row picked
        int page = 0;
        int row = 0;
        std::string name; // save: the name typed
        /** A row shown: its slot's save, if there is one. */
        struct Row {
            bool exists = false;
            std::string description;
            std::string date;
            std::string time;
            image::Image thumbnail;
        } rows[3];
        float sinceClick = 0; // since the last click, the opening or a scroll
    };
    std::unique_ptr<SlotMenu> _slots;
    // The options (scene_options.cpp): kept in Reluva's folder for the
    // game; the screen's staged values (music, sound, brightness,
    // captions) and the toggles as they were (Cancel), the slider dragged.
    GameOptions _options;
    struct OptionsMenu {
        int staged[4] = {0, 0, 0, 0};
        int original[5] = {0, 0, 0, 0, 0};
        int dragging = 0; // 1..3
    };
    std::unique_ptr<OptionsMenu> _optionsMenu;
    // Orient Express's puzzles (motoe/puzzles.cpp;
    // docs/engines/awe/games/motoe/systems/puzzles.md): the torn letter, the
    // baggage car's safe, the puzzle box. Pictures they move and turn are
    // drawn by overrides.
    struct PictureOverride {
        float x = 0;
        float y = 0;
        float depth = 0;
        float roll = 0;
        float cx = 0;
        float cy = 0;
        // Multiplies the picture's red, green, blue and alpha: Orient
        // Express's picked piece (1, 1, 0.75, 1).
        std::array<float, 4> colour{1, 1, 1, 1};
    };
    std::map<const Ac2Record *, PictureOverride> _overrides;
    // Orient Express's puzzles (motoe/puzzles.h, .cpp), behind the hooks
    // below: the scene's PUZZ record opens one by its kind.
    std::unique_ptr<motoe::TornLetter> _torn;
    std::unique_ptr<motoe::Safe> _safe;
    std::unique_ptr<motoe::PuzzleBox> _box;
    // And Then There Were None's (attwn/puzzles.h, .cpp): the bookcase,
    // which keeps nothing but its tags; the deposit boxes.
    bool _bookcase = false;
    std::unique_ptr<attwn::DepositBox> _deposit;
    // Evil Under the Sun's (euts/puzzles.h, .cpp): the Finger of
    // Suspicion.
    std::unique_ptr<euts::FingerBoard> _finger;
    std::unique_ptr<euts::ChemistrySet> _chemistry;
    std::unique_ptr<euts::Timeline> _timeline;
    std::unique_ptr<euts::Phone> _phone;
    bool _seaTractor = false; // the ride's scene, which only queues scripts
    std::unique_ptr<euts::Letter> _letter;
    std::unique_ptr<euts::RingBox> _rings;
    unsigned _puzzleSeed = 1; // the game's rand()
    int puzzleRand();
    bool puzzleActive() const {
        return _torn || _safe || _box || _bookcase || _deposit || _finger || _chemistry || _timeline || _phone ||
               _seaTractor || _letter || _rings;
    }
    void openPuzzle(const std::string &kind);
    void closePuzzle();
    void puzzleClick(int x, int y);
    void puzzleRelease(int x, int y);
    void puzzleUpdate(float seconds);
    void puzzleAction(const std::string &word, const std::string &arg);
    bool puzzleCondition(const std::string &word) const;
    bool puzzleDraws(const Ac2Record &o) const;
    void drawPuzzleBox();
    // Torn letter.
    void saveTornPiece(int i);
    void snapTornPiece(int i);
    bool checkTornLetter();
    // The bookcase and the deposit boxes.
    void bookcaseAction(const std::string &word, const std::string &arg);
    void openDepositBox();
    void placeDepositLetters();
    void saveDepositBox();
    int depositSlotAt(int x, int y) const;
    void depositClick(int x, int y);
    void depositUpdate(float seconds);
    bool depositSolved() const;
    bool depositStep();
    // The Finger of Suspicion.
    mutable std::map<int, Table> _fingerTables; // text/fos/act<n>.txt, by the act's number
    const Table &fingerTable() const;
    bool fingerHints() const;
    void openFinger();
    void fingerClick(int x, int y);
    void fingerRelease(int x, int y);
    void fingerUpdate(float seconds);
    void fingerAction(const std::string &word);
    void fingerAnswer();
    void endSpin();
    void drawFinger();
    // The chemist's bench.
    void chemistryAction(const std::string &word, const std::string &arg);
    bool chemistryCondition(const std::string &word) const;
    void showTube(int tube, bool shown);
    // The map.
    void openTimeline();
    void setTime(int column);
    int timelinePin(int x, int y) const;
    void timelineClick(int x, int y);
    void timelineUpdate(float seconds);
    void timelineAction(const std::string &word);
    bool timelineCondition(const std::string &word) const;
    void drawTimeline();
    std::string timelinePortrait() const;
    // The telephone and the sea tractor.
    void openPhone();
    void phoneAction(const std::string &word, const std::string &arg);
    void phoneUpdate();
    void rideSeaTractor();
    // The torn letter and Linda's puzzle box.
    void openLetter();
    void letterClick(int x, int y);
    void letterUpdate(float seconds);
    void letterAction(const std::string &word);
    void placeLetterPiece(int cell);
    bool letterStep();
    void openRingBox();
    void ringClick(int x, int y);
    void ringUpdate(float seconds);
    int ringAt(int x, int y) const;
    bool ringStep();
    // The chemist's bench: the tube to test next (0 none), and a player's
    // next click towards testing it.
    int chemistryToTest() const;
    bool chemistryStep();
    // The telephone: a player's next digit of the code.
    bool phoneStep();
    // A click on what runs `want`, as the mouse makes it; false if
    // nothing shown runs it.
    bool clickRunning(const std::string &want);
    // Safe.
    const SafeRules &safeRules() const;
    void turnDial(int direction);
    void writeSafeTags();
    // The n-th object of the scene whose file's name is `file` (lower
    // case; 0x436660): the puzzles' parts, the options screen's controls.
    const Ac2Record *objectWithFile(const std::string &file, int n = 0) const;
    // Puzzle box.
    std::string boxEndPicture() const;
    std::string boxSidePicture() const;
    bool hitPicture(const Ac2Record *o, float x, float y, int px, int py) const;
    int boxArrowAt(int x, int y) const;
    bool boxMovePossible(int piece, int arrow) const;
    bool boxMoveCorrect(int piece, int arrow) const;
    int boxPieceAt(int x, int y) const;            // 1 the end's upper half, 2 its lower, 3 the side, 4 the lid; 0 none
    const Ac2Record *tornPick(int x, int y) const; // the letter's front-most picture there
    void writeBoxTags();
    int _lastMouseX = 0;
    int _lastMouseY = 0;
    std::filesystem::path optionsFile() const;
    void loadOptions();
    void saveOptions() const;
    void applyVolumes(int music, int sound);
    void applyBrightness();
    void applyBrightness(std::vector<uint8_t> &rgba) const;
    // Anti-Aliasing: the 3D drawn with 4x multisampling, else 2x, if on.
    void applyAntiAliasing();
    int brightnessLevel() const;
    bool fogged(const Ac2Record &o) const;
    bool frozen(const Ac2Record &o) const;
    void openOptions();
    int thumbX(int slider) const;
    void optionsAction(const std::string &word);
    void optionsRelease();
    void drawOptions();
    void openSlots(bool save);
    void refreshSlots();
    void slotAction(const std::string &word, const std::string &second);
    bool slotCondition(const std::string &word) const;
    bool slotClick(int x, int y);
    void slotKey(uint32_t key);
    void drawSlots();
    // The yes/no popup (0x432930): its question, its kind (what a yes
    // does: 0 quit the program, 1 quit the game, 2 overwrite a save, 3
    // the developers' code typed, with OK and Cancel), Yes's and No's
    // places as last drawn, and which the mouse is over.
    struct YesNo {
        std::string text;
        int kind = 0;
        std::string typed; // the code, as typed (upper case)
        int x[2] = {};
        int w[2] = {};
        int h[2] = {};
        bool drawn = false;
        int highlighted = -1;
    };
    std::unique_ptr<YesNo> _yesNo;
    void answer(bool yes);
    void yesNoKey(uint32_t key);
    void drawYesNo();
    // The developers' mode (GameInfo::developer): on once its code is
    // typed, for as long as the program runs ([0x48b084]); F's frame rate
    // and Ctrl's lists (the game object's +0x19c, +0x150 on; euts.exe's
    // +0x1ac, +0x15c on).
    struct Developer {
        bool on = false;
        bool fps = false;
        bool numbers = false;
        bool texts = false;
        bool conditions = false;
        bool animations = false;
        std::string rate = "0.00 fps"; // frames a second, measured each second
        int frames = 0;
        uint64_t since = 0;
    };
    Developer _developer;
    bool developerKey(uint32_t key, bool ctrl);
    void drawDeveloper();
    YesNoLayout yesNoLayout() const;
    int yesNoAt(int x, int y) const; // 0 Yes, 1 No, -1 neither (0x4330c0)
    std::string interfaceText(const std::string &tag);
    /** The window's title when playing: the game's, as it names its window. */
    const std::string &gameTitle();
    // The game's own window (GameInfo::overlay), made afresh for a game.
    void makeOverlay();
    // Whether the scene is one of the game's menus, and the main menu's.
    bool inMenuScene() const;
    bool atMainMenu() const;
    // The scene's path as the game writes it ("Locations\Salon\Salon_01_06a.ac2").
    std::string savedPath() const;
    // Whether a character's model (its file) is the one named `who` in the item tables.
    bool isModel(const std::string &model, const std::string &who) const;
    // "movie <name> [inscene] [silent]" (0x40a725); false if there's no
    // such movie. endMovie: it's over (or skipped).
    bool startMovie(ScriptRunner &runner, const ScriptEvent &e, bool wait);
    void endMovie();
    // "musica <name>": sound\music\<name>.mp3, looping.
    void playLooping(const std::string &file, bool music);
    void playSound(const std::string &name);
    // A sound effect ("sound"), looping or not; kNoSound if there's none.
    audio::SoundHandle startSound(const std::string &name, bool loop);
    std::vector<std::pair<std::string, audio::SoundHandle>> _sounds; // by name, for "stop"
    ScriptRunner *_soundRunner = nullptr;                            // waiting on a "sound"
    audio::SoundHandle _soundWaited = audio::kNoSound;
    bool _interfaceOff = false;
    // The letterbox (0x416ef0): black bars along the top and the bottom,
    // `height` pixels each; mode 0 off, 1 on, 2 sliding in, 3 sliding out
    // (the runner waiting for those).
    struct Letterbox {
        int mode = 0;
        float height = 0;
        ScriptRunner *runner = nullptr;
    } _letterbox;
    bool _drawing = true;
    // The interface (scene_interface.cpp; docs/engines/awe/games/motoe/systems/interface.md):
    // the bar along the top, the inventory window and its pages, the item
    // in hand, the passport or fingerprint card held up.
    struct Interface {
        // The bar: its alpha (0..255) and whether it's fully shown.
        float barAlpha = 0;
        bool barShown = false;
        // Evil Under the Sun's drop-down (barAlpha how far down it is):
        // its state (0 up or coming down, 1 down or going up, 2 and 3 the
        // Hastings and Poirot icons crossfading to Poirot's or Hastings',
        // 10 to 12 a slot shown by "topmenu"), the crossfade (0..255), the
        // slot shown and the runner waiting for it.
        int dropState = 0;
        float swap = 0;
        int reveal = -1;
        ScriptRunner *revealRunner = nullptr;
        // Evil Under the Sun's windows (`page` the one shown, `fromPage`
        // the one before): the slot the item in hand came from and the
        // seconds since; the notebook's section, by its row in
        // contents.txt (-1 none), with `level`, `at` and `entry`.
        int heldFrom = -1;
        float heldFor = 0;
        int note = -1;
        // The window: open; its page (0 items, 1 examine, 2 combine, 3 the
        // scrapbook, 4 passports, 5 fingerprint cards) and the page it's
        // fading from; the fade (0 none, 1 in, 2 out, 3 page to page) and
        // its alpha; the button under the mouse (-1 none).
        bool open = false;
        int page = 0;
        int fromPage = 0;
        int fade = 0;
        int hover = -1;
        float alpha = 0;
        bool fromInventory = false; // a script it started runs (its talks leave it open)
        std::string freshItem;      // the item just taken, which blinks for 5 s of the window open
        float freshTime = 0;
        int dragging = 0;    // the blip dragged: 1 the top line's, 2 the second's
        std::string hovered; // the item under the mouse
        // Examine: the item, its back shown.
        std::string examined;
        int examinedAt = -1; // its place in the bag's list (bagItems)
        bool back = false;
        // Combine: the four boxes and the result's, the message.
        std::string boxes[5];
        std::string message;
        // Passports: the page, how many, the one shown (by its place).
        int passPage = 0;
        int passPages = 1;
        int passAt = 0;
        // Fingerprint cards: the card shown in each row.
        int printAt[2] = {0, 0};
        // The scrapbook: the section (0 the contents), the level (0 the
        // contents, 1 a section's list, 2 an entry), each level's pages and
        // the page shown, the entry, the picture shown full screen.
        int section = 0;
        int level = 0;
        int pages[3] = {1, 1, 1};
        int at[3] = {0, 0, 0};
        std::string entry;
        std::string zoom;
        // A card held up: the step (0 none, 1 the screen darkening, 2 the
        // card fading in, 3 shown, 4 fading out, 5 the screen brightening),
        // passport (1) or fingerprint card (2), whose; the darkness (0..128)
        // and the pictures' alphas, their clocks; the runner waiting.
        int card = 0;
        int cardKind = 0;
        std::string cardWho;
        int cardRaise = 0; // 160 with the dialogue box up: the card 80 higher
        float dim = 0;
        float cardAlpha = 0;
        float printAlpha = 0;
        float dimClock = 0;
        float cardClock = 0;
        float printClock = 0;
        // 1 out, 2 in
        int cardFade = 0;
        int printFade = 0;
        ScriptRunner *cardRunner = nullptr;
        std::string cardVerb;
    } _ui;
    bool interfaceOn() const;
    int examinedAt(const std::vector<std::string> &items) const;
    bool canAct() const;
    bool interfaceEvent(const Event &ev);
    bool interfaceUpdate(float dt);
    void drawInterface();
    int barSection(int x, int y);
    bool dropDown() const;
    bool dropUpdate(float dt);
    void drawDropDown();
    bool dropSlotOn(int slot) const;
    int dropSlotAt(int x, int y);                 // the slot under the mouse, the drop-down down; -1 none
    HandInput dropInput(int slot, bool &clicked); // a hand's next input towards the slot's click
    void dropClick(int slot);
    bool startTopMenu(ScriptRunner &runner, const ScriptEvent &e);
    bool underBar(int x, int y) const; // where the bar keeps the mouse from the scene
    // Evil Under the Sun's windows (scene_windows.cpp).
    struct NoteRow {
        std::string name;   // Sub-Heading: the suspect, the document, the route
        std::string entry;  // the text, a suspect's label, a document's picture
        std::string entry2; // a suspect's fact
        std::string event;  // run as a document is read
        bool shown = false;
        bool ticked = false; // an instruction done; a route timed twice
    };
    // A line of the notebook's right page: on which page, where, what, and
    // what a click on it opens.
    struct NoteLine {
        int page = 0;
        int l = 0;
        int t = 0;
        int r = 0;
        int b = 0;
        int font = 4;
        int colour = 13;
        int flags = 0;
        std::string text;
        std::string opens;
    };
    bool windows() const;
    const image::Image &windowPicture(int window);
    int windowLeft(int window);
    void toggleWindow(int window);
    void switchWindow(int window);
    bool windowClick(int x, int y);
    bool windowRightClick();
    void windowDrag(int x);
    void drawWindow();
    bool inventoryClick(int x, int y);
    void drawInventory(int alpha);
    int combineRow(const std::string &held, const std::string &target);
    void combineOnto(const std::string &target, int slot);
    std::string inventoryItemAt(int x, int y, int *slot = nullptr);
    void examineFirst();
    bool canMagnify();
    bool examineClick(int x, int y);
    void drawExamine(int alpha);
    bool lineClick(int x, int y, int count, int &at, bool widened);
    void drawLine(int count, int at, int alpha);
    std::vector<NoteRow> noteRows(int section);
    // The hand's next click towards reading a document; `name` if it's the
    // click on its name.
    bool notebookPoint(const std::string &doc, int &x, int &y, bool &name);
    std::vector<NoteLine> noteLines(int &pages);
    bool notebookClick(int x, int y);
    void drawNotebook(int alpha);
    std::string notePortrait();
    bool instructionsLeft();
    bool carOn(int car);
    bool inCar(int car) const;
    std::string carScene(int car) const; // "salon_01 1": where the car's section goes
    void drawCards();
    void toggleInventory();
    void closeInventory();
    void showPage(int page);
    // The screen's text (0x414720): font and colour by their place in
    // fonts.txt, broken at spaces to the rectangle's width, placed by
    // flags (1 centred, 2 right, 4 centred down, 8 at the foot, 0x1000
    // struck through); returns its height.
    int uiText(int font, int colour, int l, int t, int r, int b, int flags, const std::string &text, int alpha);
    int textHeight(int font, int width, const std::string &text, int *lines = nullptr);
    // Items: their itemlist.txt row's columns, pictures and places.
    struct ItemInfo {
        std::string description;
        std::string event;
        std::string examine;
        std::string flipped;
    };
    ItemInfo itemInfo(const std::string &item) const;
    std::string itemPicture(const std::string &item, const char *kind) const;
    int printRow(const std::string &item) const;
    std::vector<std::string> bagItems(); // in the bag, just taken or in hand, in slot order
    std::string itemInSlot(int slot);
    int itemPages();
    void holdItem(const std::string &item, int slot = -1);
    void releaseHeld();
    void endFresh();
    void playItemSound(const std::string &item);
    void runFromInventory(const std::string &script, bool fromInventory);
    // The pages' clicks and drawing.
    bool pageClick(int x, int y);
    int pageButton(int x, int y, int *bx = nullptr, int *by = nullptr);
    void drawPage(int page, int alpha);
    void drawBlip(int row, int count, int at, int alpha);
    bool blipClick(int x, int y, int row, int count, int &at);
    bool combine();
    void comparePrints();
    // The scrapbook (its texts read on each change).
    struct ScrapRow {
        std::string heading;
        std::string condition;
        std::string tick;
        std::string entry;
        std::string entry2;
    };
    std::vector<ScrapRow> scrapRows();
    int drawScrapbook(int alpha, bool drawIt, int clickX = -1, int clickY = -1, std::string *clicked = nullptr);
    void scrapbookBack();
    // A card held up ("startpass", "startprint", their "end"s): false if
    // the event is over at once.
    bool startCard(ScriptRunner &runner, const ScriptEvent &e);
    // A conversation starting (0x43a649): the window closed unless it
    // started it, the item in hand put back unless it's a gen_ or com_.
    void talkStarting(const std::string &name) override;
    void logScript(const std::string &line);
    std::string conditionOf(const Ac2Record &o) const;
    void retestObjects();
    void showObject(const std::string &name, bool show);
    static std::vector<std::string> objectKeys(const Ac2Record &o);
    // Starts the character's walk (or run) along its path: false if it
    // has no such animation.
    bool startWalk(Character &c, bool run = false);
    void beginWalk(Character &c, bool run);
    void stepWalk(Character &c, float dt);
    void arrive(Character &c);
    void placeCharacter(Character &c) const;
    // Shadows (docs/engines/awe/games/motoe/systems/shadows.md): a model's meshes into the
    // stencil, each its shadow (if it casts one) then its body (`ref`); a
    // mask drawn as a coloured quad; the player's white-out in the snow.
    void stencilModel(const gfx::Mat4 &viewProjection, const GpuModel &model, const Pose &pose,
                      const gfx::Mat4 &placement, bool shadow, uint8_t ref, ShadowStencil &stencil) const;
    void drawMask(const CoverageMask &mask, Color colour, uint8_t alpha);
    void drawWhiteOut();
    int whiteOut() const; // the player's white-out's alpha now, 0 none
    void stencilQuad(gfx::TextureId mask, gfx::Renderer3D::StencilMode mode, uint8_t ref, Color colour, uint8_t alpha);
    // Whether the characters are drawn now.
    bool charactersShown() const {
        return _renderer && _showCharacters && _scene.camera() && !_movie && _sceneShown && !_load.screen;
    }
    // The character verbs (turn, look, rotate, anim...): true if the
    // script waits.
    /** Evil Under the Sun's head, eyes, face, pose and home; `body` the heading in degrees. */
    void bodyVerb(Character &c, const ScriptEvent &e, float body);
    bool startCharacterVerb(ScriptRunner &runner, Character &c, const ScriptEvent &e, bool wait, bool &handled);
    // Where a scene object or character is (x, z); false if there's none.
    bool objectAt(const std::string &name, float &x, float &z) const;
    Character *characterNamed(const std::string &who);
    // The scene file named so (`_names`' index), as the game finds it for
    // the act; -1 if none.
    int sceneIndex(const std::string &name) const;
    std::string actSuffix() const; // what an act's scene variants end in
    // Whether "globalhide" hides the object (its hide_ tag).
    bool globallyHidden(const Ac2Record &o) const;
    // A scene's place, by its name (GameFlow::placeOf).
    std::string placeOf(const std::string &scene) const;
    // A line's speaker's character: by name, else by the other names the
    // game's dialogue tries (DialogueRules::speakerElse).
    Character *speakerNamed(const std::string &who);
    // A prop's model (models\objects\...), loaded once; null if none.
    std::shared_ptr<GpuModel> propModel(const std::string &file);
    // A character's routine: its first IDLE entry whose condition holds.
    void queueRoutine(Character &c);
    void pauseRoutine(Character &c); // "pause" (0x4057f0)
    // A script started from a clicked character: its routine paused till
    // the script's over.
    void resumeAfter(const Ac2Record &clicked);
    void lineStarted(const std::string &speaker) override;
    void lineEnded(const std::string &speaker) override;
    void mouth(const std::string &speaker, bool on) override;
    int voiceLevel() override;
    int textRows(const std::string &text) override;

    std::vector<std::string> _names;
    int _index = 0;
    Ac2Scene _scene;
    std::vector<bool> _lightConditions;                // the objects' conditions on entering (lighting.h)
    std::map<const Ac2Record *, bool> _lightsSwitched; // "light <name> on|off" since entering
    // The scene's pictures as the night tints them (LightingRules::nightPictures), by the picture.
    std::map<const image::Image *, image::Image> _nightTinted;
    std::array<float, 3> _nightTint{};
    // The file each picture is drawn from (LightingRules::nightFiles), for
    // the time of day it was found at.
    std::map<const Ac2Record *, std::string> _pictureFiles;
    int _pictureFilesTime = -1;
    std::string _base; // the base scene an act's variant is shown over
    std::string _error;
    bool _showCharacters = true;
    // What the scene's conditions test: the train moving or not (M), the
    // weather (W), the act of the scene's variant.
    GameState _state;
    std::map<const Ac2Record *, Loop> _loops;
    std::map<const Ac2Record *, ParticleSystem> _particles;
    // Scrolling pictures (SPRT scroll): where each is now, and the part
    // of a pixel it has gone beyond that.
    struct Scroll {
        float x = 0;
        float y = 0;
        float part = 0;
    };
    std::map<const Ac2Record *, Scroll> _scrolls;
    bool scrollPictures(float dt); // whether any moved
    // The camera's walk grid and the last path found.
    WalkGrid _grid;
    std::vector<WalkGrid::Cell> _path;
    // The scripts' state: tags, items and the act are _state's.
    std::unique_ptr<ScriptRunner> _runner;
    std::unique_ptr<DialogueManager> _dialogue;
    std::map<std::string, int> _autoChoices; // how often the tool's player took each choice
    std::vector<const Ac2Record *> clickableObjects() const;
    static bool scripted(const Ac2Record &o);         // a script or conditional ones
    mutable std::map<std::string, Table> _itemTables; // uselist.txt, combinelist.txt, itemlist.txt
    const Table &itemTable(const char *file) const;
    // A game played (N): the acts, the music playing (by file), where the
    // player was in each scene left, the screen's fade (0 clear, 1 black)
    // and the runner waiting on it.
    std::unique_ptr<Story> _story;
    bool _playing = false;
    std::string _gameTitle;
    std::string _resumeSave;
    Error _resumeError = Error::success();
    bool _resumeInProgress = false;
    bool _titleRead = false;
    std::map<std::string, audio::SoundHandle> _music;
    std::map<std::string, std::array<float, 3>> _positions; // the player's x, z and heading, by scene file left
    float _fade = 0;
    float _fadeTarget = 0;
    float _fadeWait = 0.01f; // till the screen fade's next step
    // Objects fading in or out (GameFlow::objectFade): their alpha, 0 to
    // 255, and their faded pictures.
    struct ObjectFade {
        int level = 0;
        int step = 8; // -8 fading out
        float wait = 0;
        ScriptRunner *runner = nullptr;
        std::string name;
    };
    std::map<const Ac2Record *, ObjectFade> _objectFades;
    std::map<const Ac2Record *, std::pair<int, image::Image>> _fadedPictures;
    void updateObjectFades(float dt);
    void nightParticles(std::vector<ParticleSystem::Point> &points) const;
    // And Then There Were None's act change (GameFlow::actLoading): faded
    // in to the loading picture, the act's characters a step each, faded
    // out, then the start script and the "act" event over.
    struct ActLoad {
        int phase = 0; // 0 none, 1 fading in, 2 loading, 3 fading out
        ScriptRunner *runner = nullptr;
        bool start = true;
        size_t step = 0;
        size_t steps = 0;
    } _actLoad;
    void updateActLoad();
    void drawActLoad();
    // The game's load state machine (0x422a90) for a location: an act's,
    // or a scene's in another place (after a fade out). Its scene files
    // are read one an update behind the loading screen; then the act's
    // Post Load runs, or the scene is shown and fades in.
    struct LocationLoad {
        int state = 0; // 0 none, 1 fading out, 2 loading, 3 fading the loading screen out, 4 fading the scene in
        bool forAct = false;
        std::string location;
        std::vector<std::string> files;
        size_t next = 0;
        // the loading screen shown; faded in (+0x10f0)
        bool screen = false;
        bool fadedIn = false;
        int wheel = 0;
        // a scene's: its name, and the verb waiting ("scene", "gotoscene")
        std::string scene;
        std::string verb;
        int entry = 1;
        ScriptRunner *runner = nullptr;
        bool restore = false; // a saved game's
        bool walkIn = true;   // a scene's: its flag
    } _load;
    std::string _location; // the current scene's folder ("sirkeci.market")
    void beginLoad(const std::string &location, bool forAct);
    void updateLoad();
    // The location's scene files the game would load (0x423830): variants
    // for the act in place of their base; LOAD 0 ones are read on demand.
    std::vector<std::string> locationFiles(const std::string &location) const;
    // "movie": the one playing over everything, its subtitles, the runner
    // waiting on it; and whether a scene is shown (one not "inscene" is
    // left for the movie: black until the next scene).
    std::unique_ptr<MoviePlayer> _movie;
    std::string _movieName;
    double _skippedMovieSeconds = 0; // by autoplay(), for the tools' clock
    std::vector<Subtitle> _movieSubtitles;
    ScriptRunner *_movieRunner = nullptr;
    bool _sceneShown = true;
    // Saved games: the save being restored (between "preload" and "load"),
    // NPCs' positions by scene file and model file (the game keeps its
    // scenes, so they stay where they were), the game scene and the menu
    // the menus return to, the view grabbed for a thumbnail.
    std::unique_ptr<SaveGame> _restoring;
    NameList<SaveGame::Placement> _npcPositions;
    // The puzzle box opened: the game's box object (made when its place is
    // loaded, 0x433290) keeps it, while its scenes are kept.
    bool _boxOpenedHere = false;
    // What else a character carried when its scene was left, by the same
    // key as _npcPositions (the game keeps the scene, and the character
    // as scripts left it).
    struct KeptCharacter {
        bool paused = false;
        bool shadow = true;
        std::vector<std::string> props; // the models it holds
        std::string endless;            // a base animation playing for ever, else empty
    };
    std::map<std::string, KeptCharacter> _keptCharacters;
    std::string _gameScene;
    std::string _previousMenu;
    image::Image _grab;
    bool _grabDue = false;
    bool _quit = false;
    std::map<std::string, std::string> _interfaceTexts;
    std::unique_ptr<OverlayHost> _overlayHost;
    std::unique_ptr<GameOverlay> _overlay;
    ScriptRunner *_fadeRunner = nullptr;
    std::string _dialogueAct = "-"; // the act whose table is loaded
    // The places met since the act began, in turn (DialogueTables::places),
    // and those whose tables are loaded.
    std::string _placesAct;
    std::vector<std::string> _actPlaces;
    size_t _dialoguePlaces = 0;
    std::map<std::string, Table> _dialogueTables; // by file, as read
    audio::SoundHandle _voice = audio::kNoSound;
    std::shared_ptr<audio::Sound> _voiceSound; // for its level: the lips move
    const Ac2Record *_scriptObject = nullptr;  // the hotspot a script is "this" of
    const Ac2Record *_resumeAfter = nullptr;   // the character clicked, its routine resumed after
    int _entryPoint = -1;                      // the walk point the player arrives at, after "scene"
    bool _entryWalk = false;                   // and whether they walk in
    WalkGrid::Cell _leadGoal;                  // where the player last set off for (followers follow)
    // Whether each of the scene's objects is shown (the game's +0xb04):
    // set by its condition on entering the scene and by "update", and by
    // "hide", "show" and "take" between.
    std::map<const Ac2Record *, bool> _shownNow;
    std::deque<std::string> _scriptLog;
    std::map<std::string, std::string> _soundFiles; // sound name -> file
    float _time = 0;
    image::Image _dot; // stands in for a particle texture that's missing
    uint64_t _lastMs = 0;
    bool _charactersDue = false; // to load, once the page has stayed on the scene
    uint64_t _charactersAt = 0;
    // With 3D: the pictures behind the characters as one texture, the
    // characters, and the models and animations loaded so far.
    gfx::Renderer3D *_renderer = nullptr;
    // The pictures in layers between the characters, back to front:
    // layer k comes after the k-th character in depth order, layer 0
    // (opaque) before them all. Each is a texture, and where its pictures
    // take the shadows off (a byte a pixel; none for layer 0).
    struct PictureLayer {
        /**
         * Drawn in turn: pictures put together over the whole frame, or
         * one drawn alone where it is (one that scrolls, a video loop).
         */
        struct Part {
            gfx::TextureId texture = 0; // put together; 0 for one alone
            const Ac2Record *alone = nullptr;
            const ParticleSystem *particles = nullptr; // or particles, drawn by the GPU
            int w = 0;
            int h = 0;
            SpriteTransform at;
            SpriteTransform at2;
            bool twice = false; // a scrolling one, at at2 as well
        };
        std::vector<Part> parts;
        std::vector<uint8_t> resets;  // where its pictures take shadows off (a byte a pixel)
        gfx::TextureId resetMask = 0; // the same as a texture's alpha, for the GPU's stencil
        std::string key;              // what it was made from; empty: made every time
    };
    void dropLayer(PictureLayer &layer);
    // The texture of a picture drawn alone, made when it changes.
    struct AloneTexture {
        gfx::TextureId texture = 0;
        std::string key;
    };
    std::map<const Ac2Record *, AloneTexture> _aloneTextures;
    void aloneTexture(const Ac2Record &o, const image::Image &img);
    const std::string &pictureFile(const Ac2Record &o);
    std::map<std::string, gfx::TextureId> _pointTextures; // particles' textures, by file
    void drawPointSprites(const ParticleSystem &system);
    uint64_t _layersMade = 0; // a new scene's layers are new
    std::vector<PictureLayer> _layers;
    std::vector<ModelSlot> _characterOrder; // _characters and footprints in depth order, as draw() found it
    gfx::MeshId _quad = 0;
    std::vector<Character> _characters;
    std::map<std::string, std::shared_ptr<GpuModel>> _models;
    std::map<std::string, std::shared_ptr<Animation>> _animations;
    std::vector<gfx::MeshId> _frameMeshes;
    std::vector<gfx::TextureId> _frameTextures;
    std::unique_ptr<CoverageMask> _shadowMask;
    std::unique_ptr<ShadowStencil> _stencil;
    uint64_t _startMs = 0;

    // The mouse (scene_cursor.cpp): the game's pick of the object under a
    // point (0x435eb0), and the cursor drawn there (0x415650).
    bool objectShown(const Ac2Record &o) const;
    bool clickable(const Ac2Record &o) const;
    int cursorOf(const Ac2Record &o) const;
    // Its rectangle on the screen now; false if it has none.
    bool objectRect(const Ac2Record &o, int &left, int &top, int &right, int &bottom) const;
    bool hitObject(const Ac2Record &o, int sx, int sy) const;
    bool hitBones(const Ac2Record &o, int sx, int sy) const;
    // Counts updates and events, after which characters may have moved.
    uint64_t _frame = 0;
    const Ac2Record *pickAt(int sx, int sy) const;
    const std::string &itemInHand() const;
    bool canUseOn(const std::string &item, const Ac2Record &o);
    bool interfaceShown() const;
    bool cursorShown() const;
    bool pickAllowed(int sx, int sy) const;
    int cursorUnder(int sx, int sy, const Ac2Record **under) const;
    void drawCursor();
    bool _cursorMoved = false; // to draw again
    // The hotspots the mouse is over (their pictures shown, their sounds
    // played), in the scene shown.
    void updateHotspots();
    void hotspotPressed(const Ac2Record &o);
    void stopSound(const std::string &name);
    std::set<const Ac2Record *> _over;
    std::string _overScene;
    bool _systemCursor = true; // the system's cursor shown (the game hides it)
    // Footprints and breath (scene_outdoors.cpp): a character's, moved on
    // by dt seconds, `walking` or not; a footprint drawn.
    void updateOutdoors(Character &c, float dt, bool walking);
    void drawFootprint(const Character::Footprint &f, const SceneLighting &lighting, float brightness);
    size_t _footprintSerial = 0;
    // Escape or Enter: the hotspot with that key pressed; false if none.
    bool hotspotKey(uint32_t key);
};

} // namespace reluva::awe
