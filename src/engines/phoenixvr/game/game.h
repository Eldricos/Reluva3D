// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's game as it is played: a level's script run from its first
// warp, the warp's picture looked round, its hot spots pointed at and
// clicked. See docs/engines/phoenixvr/games/shmummy/systems/interpreter.md.

#include "common/types.h"
#include "engines/phoenixvr/formats/hotspots.h"
#include "engines/phoenixvr/formats/save.h"
#include "engines/phoenixvr/formats/script.h"
#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/formats/text.h"
#include "engines/phoenixvr/game/griddlers.h"
#include "engines/phoenixvr/game/letterboard.h"
#include "engines/phoenixvr/game/interpreter.h"
#include "engines/phoenixvr/game/inventory.h"
#include "engines/phoenixvr/game/look.h"
#include "engines/phoenixvr/game/messages.h"
#include "engines/phoenixvr/game/notebook.h"
#include "engines/phoenixvr/game/panels.h"
#include "engines/phoenixvr/game/pointers.h"
#include "engines/phoenixvr/game/puzzles.h"
#include "engines/phoenixvr/game/sounds.h"
#include "engines/phoenixvr/game/sprites.h"
#include "engines/phoenixvr/game/timers.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::achievements {
class Session;
}

namespace reluva::phoenixvr {

/**
 * A Windows folder as `game.exe` takes its own (0x4082fd, `GetShortPathNameA`):
 * in short names, each ending in `\`. A name already short is kept as
 * written; a longer one is made as Windows makes the first short name for it,
 * its spaces and other dots left out, six characters and `~1`, and three of its
 * extension *(inferred)*. A trailing `game.exe` is dropped.
 */
std::string shortWindowsFolder(const std::string &folder);

/**
 * A level being played. It knows the commands that move between warps,
 * look and point; the others are reported once each and passed over.
 */
class Game {
public:
    /** The game's view, as game.exe's window: what the pointer's moves and the pictures are sized for. */
    static constexpr int kWidth = 640;
    static constexpr int kHeight = 480;
    /** How long a step is, in seconds: the engine steps 60 times a second (systems/panorama.md). */
    static constexpr float kStepSeconds = 1.0f / 60.0f;
    /** Level1 to Level5 (0x409100). */
    static constexpr int kLevels = 5;
    /** A saved game's picture: the screen's, made smaller (0x40b910). */
    static constexpr int kShotWidth = 135;
    static constexpr int kShotHeight = 120;

    /**
     * Reads a script and enters its first warp: `level`'s (`level1`: its
     * folder in the game's, its `script.lst`), as a level's load does with
     * the frame shown (0x40b580); or, with `level` "", one of the game's
     * folder (`Logos.lst`, `Script.lst`), with no panel.
     */
    Error start(const std::filesystem::path &game, const std::string &level, const std::string &script = "script.lst");

    /** A new game, as the main menu starts one (0x47b6ff): the inventory, the notebook and the puzzles emptied. */
    void newGame();

    /**
     * The level played, from 0 (`level1`), or -1 for a script of the game's
     * folder (engine +0x51c). A game loaded from another level sets it to the
     * one before that level's, which the game goes on to (0x41141d).
     */
    int level() const { return _levelNumber; }

    /**
     * What a level's script ending does (0x40b6ad): unless a game was just
     * loaded, the letters' values kept for `Load_Letters` from the level's
     * `Save_Context`, the items not kept and the notebook emptied, and the
     * puzzles let go and the gauge hidden.
     */
    void endLevel();

    /** Whether a game loaded waits for its level's `Load_Context` (0x48c03e). */
    bool loadPending() const { return _loadPending; }

    /** The folder the saved games are kept in, `Slot<n>.sav` and its picture `Slot<n>.tga`. */
    void setSaveFolder(const std::filesystem::path &folder);

    /**
     * Where the player's original game is on Windows, for the saves' sounds:
     * the original finds a saved sound only by a path in its own folder.
     * Kept over a loaded game's folder; empty, the install's or a loaded game's.
     *
     * @param windowsFolder `game.exe`'s folder, or `game.exe` itself, in long or short names
     */
    void setOriginalFolder(const std::string &windowsFolder);

    /** The colours everything is read and drawn in, kHigh at first; set before start(). */
    void setColour(ColourDepth colour) {
        _colour = colour;
        _pointers.setColour(colour);
        _sprites.setColour(colour);
    }

    /**
     * Saves the game in slot `n` (0 to 5), as the saving menu does
     * (0x432a80): its picture, the screen's when the general menu was
     * opened, with the level and the time on it, and its file (0x4326f0).
     */
    Error save(int n);

    /**
     * Loads the game in slot `n` (0x433290, 0x4103d0): the items and the
     * notebook at once; the rest by its level's `Load_Context`, at once if
     * it's this one, else once the game has gone to it.
     */
    Error load(int n);

    /** Slot `n`'s game, as the menus list it, or nothing for an empty one (0x431bf0). */
    const std::optional<SaveSlot> &slot(int n) const { return _slots[size_t(n)]; }

    /** Whether the player or a script has asked to quit (`Exit_Game`, 0x48c03c), or for the main menu (`Main_Menu`, 0x48c03d). */
    ///@{
    bool quitAsked() const { return _quit; }
    bool menuAsked() const { return _toMenu; }
    ///@}

    /**
     * Where the sounds are heard; none, they're kept count of but not
     * heard. The sounds playing are forgotten.
     */
    void setMixer(audio::Mixer *mixer) {
        _mixer = mixer;
        _sounds = Sounds(mixer);
        _sounds.setFolder(_level);
    }

    /**
     * What plays a movie, the file found and its sound's track: the
     * scripts wait for it, as the game's do (0x43c650). Without one, a
     * movie found is passed over.
     */
    using MoviePlayer = std::function<void(const std::filesystem::path &, int track)>;
    /** Sets what plays the movies. */
    void setMoviePlayer(MoviePlayer player) { _moviePlayer = std::move(player); }

    /**
     * What judges the game's achievements after each step (progress.h), and in a fair session keeps the
     * scripts' own skips from working: their jump keys and `Griddlers_Cheat`. Null: nothing does.
     *
     * @param session Not owned; outlives the game or is set to null first
     */
    void setAchievements(achievements::Session *session) { _achievements = session; }

    /**
     * One step of the game, a frame's (0x43a9b5): the look, then the hot
     * spots the pointer left, came over and, if `clicked`, is over; then
     * the gauge and the timers, `seconds` on; then the warp the scripts went
     * to; then `seconds` of the sprites' frames and the picture's animations.
     */
    void step(bool clicked, float seconds = kStepSeconds);

    /**
     * The mouse's buttons held now, which the griddlers look at as the
     * game asks Windows for them (`GetAsyncKeyState`, 0x41dc19); either
     * button's press is a click.
     */
    void setButtons(bool left, bool right) {
        _left = left;
        _right = right;
    }

    /** Windows' key codes the game keeps a flag for (+0x94cc), 0 to 0xa3. */
    static constexpr int kKeys = 0xa4;

    /**
     * A key pressed or let go, by its Windows key code (`VK_`), as the game's
     * window keeps them (+0x94cc); a press may go to its `Set_Jump_Key` warp
     * at the next step.
     */
    void setKey(int key, bool down) {
        if (key >= 0 && key < kKeys)
            _keys[size_t(key)] = down;
    }

    /** The mouse's move since the last step, in pixels, right and down positive. */
    void moveMouse(int dx, int dy) { _look.moveMouse(dx, dy); }

    /** The sprite the pointer carries (`SH_Sprite_Cursor`), or "". */
    const std::string &carried() const { return _carried; }

    /**
     * Draws the view and the pointer, filling an RGBA32 surface.
     * @param between how far through the last step to draw the view, 0 as it
     *     began to 1 as it ended, for drawing more often than the game steps;
     *     under 1 the pointer is drawn where the mouse has put it since
     *     (Look::pointerAhead()). 1 draws as the game does, once a step.
     */
    void draw(Surface &out, float between = 1) const;

    /**
     * Goes to a warp by its picture's name, as `Goto_Warp` does (0x438af0):
     * its picture and hot spots, the view kept on a panorama, and its test
     * -1 run. False, and the warp kept, if the script has no such warp.
     */
    bool goTo(const std::string &picture);

    /** Puts the pointer on a direction at once, as Look::pointAt() does; for tools and tests. */
    bool pointAt(float yaw, float pitch) {
        const bool done = _look.pointAt(yaw, pitch, kWidth, kHeight);
        _lookBefore = _look; // a jump, not a turn to draw between
        return done;
    }

    /** The warp's hot spots, its `[test]:n` the nth. */
    const std::vector<HotSpot> &spots() const { return _spots; }

    /** The warp the player is in, or nullptr before start(). */
    const Warp *warp() const { return _warp; }

    /** The hot spot the pointer is over, or -1. */
    int spotUnderPointer() const;

    /** Whether the pointer was over a hot spot or a warp sprite at the last step (+0xa5a8). */
    bool over() const { return _over; }

    /** Whether a script has ended the level (`End`, `End_Script`). */
    bool ended() const { return _interpreter.ended(); }

    /** The game's parts, for the drawing, the saves and the tests. */
    ///@{
    Interpreter &interpreter() { return _interpreter; }
    const Interpreter &interpreter() const { return _interpreter; }
    const Look &look() const { return _look; }
    const Pointers &pointers() const { return _pointers; }
    const Sprites &sprites() const { return _sprites; }
    const Messages &messages() const { return _messages; }
    const Inventory &inventory() const { return _inventory; }
    const Panels &panels() const { return _panels; }
    const Notebook &notebook() const { return _notebook; }
    const Puzzles &puzzles() const { return _puzzles; }
    const Gauge &gauge() const { return _gauge; }
    const Timers &timers() const { return _timers; }
    const SavedTorches &torches() const { return _torches; }
    const Griddlers &griddlers() const { return _griddlers; }
    ///@}

    /** The options' "Show Notes" (0x47cdf0): with it off, the messages aren't shown or heard, but are noted. */
    bool messagesOn() const { return _messagesOn; }

    /**
     * The filter's mode, as the options' slider sets it (0x47cdfc): 0 none,
     * 1 once the view is still, 2 always; 1 at first. With it on, a
     * panorama is drawn twice as big and halved (0x4410b0).
     */
    int filter() const { return _filter; }

    /** Whether this frame's panorama is drawn through the filter (0x438a40). */
    bool filtering() const;

    /** Chooses a scripts' pointer and keeps it as the game's (0x47ce00, 0x47ce04), for a save. */
    void choosePointer(int kind, int n);
    /** The pointers a menu or a box chooses when shown: idle the pipe, over a hot spot 1 (0x429430). */
    void menuPointers();
    /** A load's sounds and music, as Load_Context's events 10 and 11 start them. */
    void restoreSounds();
    /**
     * `Display(on, panel)` (0x40c430): a panel shown, or the one shown taken
     * away; the inventory's goes to its warp, `inventory.vr`, and back.
     * False if nothing changed.
     */
    bool display(int panel, bool on);

    /** The sounds playing, and the music. */
    ///@{
    const Sounds &sounds() const { return _sounds; }
    Sounds &sounds() { return _sounds; }
    ///@}

    /** The warp's picture as it is now, its animations' frames on it: a still, or a panorama's strip. */
    const image::Image &picture() const { return _picture; }

    /** Whether the picture's animation `name` is playing. */
    bool playing(std::string_view name) const;

    /** What the scripts and the warps' files have reported since the last call. */
    std::vector<std::string> takeReports();

private:
    // An animation of the warp's picture playing (`Play_Animbloc`, 0x43c310).
    struct Animation {
        const VrAnimation *frames = nullptr;
        size_t next = 0; // the frame to put on next
        std::string variable;
        float value = 0; // what the variable is set to once the last frame is on
        float secondsPerFrame = 0;
        float since = 0; // since the last frame was put on
    };

    void defineCommands();
    void defineSpriteCommands();
    void defineMessageCommands();
    void defineSoundCommands();
    void defineItemCommands();
    void defineMenuCommands();
    void defineSaveCommands();
    void definePuzzleCommands();
    int runCallback(const Item &clicked);
    int stickCallback(int stick, const std::string &clicked);
    int torchesCallback(float elapsed);
    void showRow(int row);
    void defineGriddlersCommands();
    void clickGriddlers(int mode, bool start);
    void drawGriddlers();
    int random();
    void loadStartSprites();
    void loadGauge();
    void showGauge(const std::string &progress, float seconds, const std::string &warp);
    void stepTimers(float seconds);
    void stepListeners();
    void placeLetter();
    void saveContext();
    void loadContext();
    SaveGame saved();
    void scanSlots();
    void takeShot();
    void clickButton(const Button &button);
    void refreshPanels();
    void playMovie(Interpreter &in, int line, const std::filesystem::path &folder, const std::string &file, int track);
    void apply(const std::optional<Inventory::Change> &change);
    /** The pointers and the sprite carried as the scripts last chose them (0x40e030). */
    void recordedPointers();
    /** What the pointer carries as the panel now shown has it. */
    void carryForPanel();
    void carryHeld();
    bool clickPanel(bool clicked);
    void clickSlots(int x, int y, bool held);
    void clickInventory(int x, int y);
    bool playAnimation(const std::string &name, const std::string &variable, float value, float rate);
    bool nextFrame(Animation &animation);
    void stepAnimations(float seconds);
    void goPending();
    void jumpKeys();
    void judge();
    bool fairPlay() const;
    bool still() const { return _picture.w == kWidth; }
    int musicLevel() const { return volumeLevel(_musicVolume); }
    int soundLevel() const { return volumeLevel(_soundVolume); }
    static int volumeLevel(float volume) {
        return std::clamp(int(volume * float(audio::kMaxVolume)), 0, audio::kMaxBoostVolume);
    }
    static constexpr std::array<float, 36> noLetters() {
        std::array<float, 36> values{};
        values.fill(-1);
        return values;
    }

    std::filesystem::path _game;
    std::filesystem::path _level;
    Script _script;
    Interpreter _interpreter;
    Look _look;
    ColourDepth _colour = ColourDepth::kHigh;
    Pointers _pointers;
    const Warp *_warp = nullptr;
    std::vector<const Warp *> _history; // the warps before, for Go_Back; the last first
    image::Image _picture;              // a still, or a panorama's strip
    VrFile _vr;
    std::vector<Animation> _animations;
    Sprites _sprites;
    std::vector<HotSpot> _spots;
    std::string _pending; // where Sh_Goto_Warp goes once its lines are done
    std::array<bool, kKeys> _keys{};
    std::array<std::string, kKeys> _jumpKeys; // Set_Jump_Key's warps (+0xa1ec), "" for none
    // Go_Back's and the panels' events waiting, in order: a panel's warp (3), or "" for going back (5).
    std::vector<std::string> _panelEvents;
    bool _over = false;
    audio::Mixer *_mixer = nullptr;
    MoviePlayer _moviePlayer;
    achievements::Session *_achievements = nullptr;
    Sounds _sounds;
    // The sounds Sh_Play_Sound plays over and over (0x48b750): by their names in lower case, each as the script
    // named it.
    std::map<std::string, std::string> _looping;
    bool _soundsPending = false; // a load's sounds and music, to come after its warp
    std::string _music;          // what Sh_Play_Music played last (0x48b990), as the script named it
    std::string _voice;          // the message's voice playing (0x48c174)
    // Where the English release installs to, C:\Program Files\Dreamcatcher\The Mystery of the Mummy\ by
    // its Setup\shremove.hst, as game.exe takes its folder: by GetModuleFileNameA, cut after the last \,
    // then GetShortPathNameA (0x4082ab, 0x4082fd); the short names Windows' first for them *(inferred)*.
    static constexpr const char *kInstalledRoot = "C:\\PROGRA~1\\DREAMC~1\\THEMYS~1\\";
    // What a saved sound's path starts with, game.exe's folder (0x48b9d4): the install's, or the one a game
    // loaded had.
    std::string _soundRoot = kInstalledRoot;
    bool _originalFolderSet = false; // _soundRoot the player's, not to be taken from a load
    Inventory _inventory;
    Panels _panels;
    Notebook _notebook;
    Puzzles _puzzles;
    Gauge _gauge;
    // Level 3's torches (engine +0x520), never reset: lit, the warning given and put out, the time they
    // burn, each stick's steps made and the name it has now (0x408d82).
    SavedTorches _torches{{}, 1200, {}, {}, {}};
    Timers _timers;
    // Listen_Anim's (0x48b584): a variable, and the event to run once it isn't 0.
    struct Listener {
        std::string variable;
        int event = 0;
    };
    std::vector<Listener> _listeners;
    Griddlers _griddlers;
    LetterBoard _letterBoard;
    std::array<image::Image, 2> _pieces; // the cells marked empty and filled, piece0.tga and piece1.tga
    bool _left = false;
    bool _right = false;
    bool _heldBefore = false;                    // a button held at the last step, for the panels' let-go (0x48c03f)
    bool _pressLost = false;                     // held as a panel was taken away: let go, for the panels, until it is
    std::array<bool, kSaveSlots> _slotPressed{}; // each slot pressed on and not yet let go off it (0x432110)
    uint32_t _seed = 1;                          // rand()'s, unseeded
    image::Image _notebookPage;                  // the page shown, written
    size_t _notebookEnd = 0;                     // where it ends
    bool _messagesOn = true;
    int _filter = 1;
    float _musicVolume = 1;            // the options' music volume (0x47cdf4), only a loaded game changing it
    float _soundVolume = 1;            // and the sounds', the voices' too (0x47cdf8)
    float _stillFor = 0;               // seconds since the view last moved (the look's +0x88)
    ViewAngles _lastView;              // the view the last step had
    const Warp *_lastWarp = nullptr;   // and its warp
    Look _lookBefore;                  // the look as the last step began, to draw between steps from
    const Warp *_warpBefore = nullptr; // and its warp
    bool _quit = false;
    bool _toMenu = false;
    int _levelNumber = -1;
    // Each level's variables as its last Save_Context left them, or as declared; -1 for none
    // (the level's record +0x30c, made by 0x406280).
    std::array<std::vector<SavedVariable>, kLevels> _levelVariables;
    SaveGame _context;              // the level, warp, view and options of the last Save_Context, or a load's
    bool _contextMessagesOn = true; // Save_Context's (+0x1f0), which a save doesn't keep
    bool _loadPending = false;
    bool _resetAtEnd = true; // 0x47b6ff
    std::array<float, 36> _letterValues =
        noLetters();                      // what Load_Letters sets each letter's variable to, -1 for nothing
    std::string _contextWarp;             // where a load goes, after any way back
    std::optional<ViewAngles> _viewAfter; // where Load_Context's warp looks, once it's gone to
    std::filesystem::path _saveFolder;
    std::array<std::optional<SaveSlot>, kSaveSlots> _slots;
    int _askedSlot = 0; // the slot a box asks to load or save (+0xec0)
    std::array<image::Image, kSaveSlots> _slotPictures;
    std::string _menuWarp; // the warp the general menu was opened from (+0x3f8)
    image::Image _shot;    // the screen then
    int _shIdle = 1;       // the scripts' pointers chosen last (0x47ce04, 0x47ce00), which a save keeps
    int _shTest = 0;
    std::string _carried; // SH_Sprite_Cursor's sprite, its place and frame (0x47ce08)
    int _carriedX = 0;
    int _carriedY = 0;
    int _carriedFrame = 0;
    int _musicLoops = 0;
    static constexpr int kMostCalls = 64;
    int _calls = 0; // how deep Call is
    Messages _messages;
    Error _messagesRead;               // whether the font and frame were read
    std::vector<Message> _messageList; // the level's (data/EN/msgs.txt)
    std::set<std::string> _unknown;    // commands not known yet, reported once
    std::vector<std::string> _reports;
};

} // namespace reluva::phoenixvr
