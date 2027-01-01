// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "common/types.h"
#include "engines/engine.h"
#include "engines/platformer/audio/sound.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/story.h"
#include "engines/platformer/formats/times.h"
#include "engines/platformer/formats/words.h"
#include "engines/platformer/frontend/controls.h"
#include "engines/platformer/frontend/demo.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/view.h"

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::platformer {

/**
 * The game's picture: 320 x 200, as the genre's games had it, or as tall
 * and wider, near enough 16:9, with the launcher's Screen Shape.
 */
///@{
constexpr int kScreenW = 320;
constexpr int kWideScreenW = 356;
constexpr int kScreenH = 200;
///@}

/** The launcher's Screen Shape setting, and its choice for the wider picture. */
///@{
constexpr const char *kScreenShapeSetting = "screen_shape";
constexpr const char *kWideScreenShape = "wide";
///@}

/** How wide the game's picture is for the target's Screen Shape: kScreenW or kWideScreenW. */
int screenWidth(const GameTarget &target);

/** A message, a sign's or the game's own, as it's shown: so many columns wide, so many lines to a page. */
///@{
constexpr int kMessageColumns = 40;
constexpr int kMessageLines = 14;
///@}

/**
 * Text broken into lines of at most `columns` between words, its own
 * line breaks kept, spaces run together; a word longer than a line is
 * broken across lines. Blank lines at the end are left out.
 */
std::vector<std::string> wrapWords(const std::string &text, size_t columns);

/** How many pages a message of so many lines (wrapWords at kMessageColumns) takes. */
int messagePages(size_t lines);

/**
 * A page of a message's lines, as the game shows it: kMessageLines of
 * them, and on each page but the last a line saying there's more, in `words`.
 */
std::vector<std::string> messagePage(const std::vector<std::string> &lines, int page,
                                     const Words &words = Words::english());

/** A text the game shows, its story, ending or controls: so many columns wide, so many lines at a time, unless a page's picture leaves less room. */
///@{
constexpr int kTextColumns = 46;
constexpr int kTextLines = 12;
///@}

/** Where a story page's picture and its text go on the screen. */
struct PageLayout {
    const image::Image *picture = nullptr;
    // The part of the picture shown, where on the screen, and its top left in the picture.
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int fromX = 0;
    int fromY = 0;
    // What the text's window is put in the middle of.
    int areaX = 0;
    int areaY = 0;
    int areaW = 0;
    int areaH = 0;
    int columns = kTextColumns;
    int rows = kTextLines; // of text shown at a time
};

/**
 * Where a page's picture and its text go on a screen of `w` x `h`, under
 * the window's title; with no page, or a picture the game hasn't, the
 * text alone in the middle of the screen.
 */
PageLayout storyPageLayout(int w, int h, const Art &art, const std::string &title, const StoryPage *page);

/** What the game shows as its ending: ending.txt's text, or the engine's words where that has nothing but blanks. */
std::string endingText(const std::string &text, const std::string &title, const Words &words = Words::english());

/**
 * Whether a story's pages are shown as plain text instead, in one window
 * to scroll: one page or none, with no picture and no motion.
 */
bool plainStory(const std::vector<StoryPage> &pages);

/**
 * A window of text in the middle of an area of the screen, `width`
 * columns wide or as wide as its widest line: its title in yellow, then
 * its lines.
 */
void drawTextWindow(Surface &s, const std::string &title, const std::vector<std::string> &lines, int width, int x,
                    int y, int w, int h);

/** A tick past any page's motion: drawn at it, a page is as its motion leaves it. */
constexpr int kMotionEnd = kMaxStoryTick + 1;

/**
 * A text over the title screen, as the game shows it: with `pages`, the
 * page `page`, its picture and `lines`, its text wrapped at its layout's
 * columns; without, `lines` of plain text. Shown from the line `top`,
 * and at the foot what more there is to read.
 * @param ticks How long the page has been shown, for its motion (storyScene):
 *        its sprites, its picture's pan and slide, and the text typed so far.
 * @param words What the foot says it in.
 */
void drawTextScreen(Surface &s, const Art &art, const std::string &title, const std::vector<StoryPage> &pages, int page,
                    const std::vector<std::string> &lines, int top, int ticks = kMotionEnd,
                    const Words &words = Words::english());

/** How many letters of `lines` a page's [type] types: each line's, without its line break. */
int typedLetters(const std::vector<std::string> &lines);

/** The title screen, behind its menus and texts: the sky and ground, title.png, the game's title and author, the hero. */
void drawTitleScreen(Surface &s, const Art &art, const std::filesystem::path &dir, const Project &project,
                     const Words &words = Words::english());

/** The game speeds Options offers, in percent of the ticks a second, slowest first. */
constexpr int kGameSpeeds[] = {70, 85, 100};

/** The player's own choices (the main menu's Options), kept in the game's save folder. */
struct Preferences {
    int soundVolume = 100; // percent, in steps of 25; 0 is off
    int musicVolume = 100;
    bool scoreBox = true;
    int speed = 100;                // one of kGameSpeeds
    bool endlessLives = false;      // Lives Never Run Out: the last life is never lost
    bool keySymbols = true;         // each key colour's symbol drawn over a game's own gems, holders and doors
    bool fades = true;              // a short fade through black into a level, a map, the ending or the title
    bool levelTimer = false;        // the level's time shown over the play
    Effects effects = Effects::kOn; // how much of a level's weather and darkness is drawn
    std::string language;           // the engine's words', by code (gameLanguages); empty for English
    bool shake = true;              // a Screen Shake moves the view
    std::optional<bool> speaker; // Sound Effects: the PC speaker's or the sound card's; none for the game's own choice

    /** Equal when every field is. */
    bool operator==(const Preferences &) const = default;
};

/**
 * Reads and writes settings.ini in the save folder: what's missing stays as
 * it is (docs/engines/platformer/formats/sav.md).
 */
///@{
void loadPreferences(const std::filesystem::path &savePath, Preferences &out);
void savePreferences(const std::filesystem::path &savePath, const Preferences &prefs);
///@}

/**
 * The game as it's played: its title screen, menus, levels and world
 * map, saved games and high scores (docs/engines/platformer/systems/front-end.md).
 */
class Game {
public:
    /** What the game was left for. */
    enum class Result { kQuit, kEditor };

    /**
     * @param mixer What its sound goes through; null for none.
     * @param instruments What its music plays on; empty for the FM synthesizer.
     */
    Game(System &sys, const GameTarget &target, audio::Mixer *mixer, audio::MidiPlayer::MakeSynth instruments = {});

    /** Reads the game; with the target's resumeSave, the saved game to go on with. */
    Error open();
    /** Runs it until the player quits it or asks for the level editor. */
    Result run();

    /** One frame's work, for the tests: events taken, the world on by the time passed, the screen drawn. */
    bool step();
    /** The screen as last drawn. */
    const Surface &screen() const { return _screen; }
    /** The last message or text shown, as wrapped for the screen. */
    const std::vector<std::string> &lines() const { return _lines; }
    /** How long the story's or ending's page has been shown, in ticks, for its motion: at its end once skipped. */
    int storyTicks() const { return _storyTicks; }
    /** The level or map playing, if any. */
    const World *world() const { return _world ? &*_world : nullptr; }
    /** The demo playing on the title screen, if one is. */
    const World *demo() const { return _demo ? &_demo->world() : nullptr; }
    /** Where the game has got to. */
    const Progress &progress() const { return _progress; }
    /** The sounds and music. */
    const SoundPlayer &sounds() const { return _sounds; }
    /** The player's choices, as Options has them now. */
    const Preferences &preferences() const { return _prefs; }
    /** The best times kept, as times.txt has them: the episode's, in a game of episodes. */
    const BestTimes &bestTimes() const { return _times; }
    /** The episode being played, or the last chosen, by its place in game.ini's; -1 for a game without episodes. */
    int episode() const { return _episode; }
    /** The game as the episode plays it (episodeProject). */
    const Project &project() const { return _project; }
    /** The episodes finished, by their ids, as episodes.txt has them. */
    const std::set<std::string> &finishedEpisodes() const { return _finished; }
    /** The engine's words, in the language Options has. */
    const Words &words() const { return _words; }
    /**
     * The menu shown, for the tests: its title, then each item as drawn,
     * its label, with its date and its details after where it has them;
     * empty when no menu is.
     */
    std::vector<std::string> menuText() const;
    /** The status window's lines as it shows them, for the tests; empty with no level or map playing. */
    std::vector<std::string> statusText() const;
    /** The high scores window's lines as it shows them, for the tests. */
    std::vector<std::string> scoresText() const;
    /** The debug keys' powers over the players now (front-end.md#debug-keys). */
    const Powers &powers() const { return _powers; }
    /** Whether the debug keys' collision boxes are drawn. */
    bool collisionBoxes() const { return _boxes; }
    /** The last short note shown over the play, a debug key's or a cheat's; empty before one. */
    const std::string &note() const { return _note; }
    /**
     * Whether the players' cheats work now (front-end.md#cheats): built in,
     * allowed by the launcher's Allow Cheats, and by the game's `cheats`.
     */
    bool cheatsOn() const;

private:
    enum class Screen { kTitle, kDemo, kMenu, kPlay, kStatus, kMessage, kCard, kTally, kText, kScores, kNameEntry };
    enum class Pending { kNone, kAfterText };
    struct MenuItem {
        std::string label;
        int id = 0;
        bool enabled = true;
        std::string right = {};  // at the line's right end: a saved game's date
        std::string detail = {}; // a second line under it: where a saved game is; an episode's blurb
        bool locked = false;     // shown and chosen among the rest, dim, but not to be picked: a locked episode
    };
    struct Menu {
        std::string title;
        std::vector<MenuItem> items;
        int selected = 0;
        int kind = 0;
    };

    // Screens and their keys.
    void update();
    void draw();
    // The view as drawn: the camera, moved by a Screen Shake unless Options turns them off.
    Camera shaken(const World &world) const;
    void drawTitle();
    void drawMenu(const Menu &menu);
    void drawEpisodes(const Menu &menu);
    void drawStatus();
    void drawWindow(const std::string &title, const std::vector<std::string> &lines, int width);
    void drawText();
    void drawScores();
    void drawEntrance();
    const std::string &levelName(const std::string &file);
    std::vector<std::string> tallyLines(const Tally &tally) const;
    std::string labelled(const std::string &label, const std::string &value) const; // a status or tally line
    void openMainMenu();
    Menu mainMenu() const;
    void chooseLanguage(); // _words for the language Options has, the menus open said again in it
    void pushMenu(Menu menu);
    void choose(const Menu &menu, const MenuItem &item);
    void confirm(int kind, const std::string &title);
    Menu optionsMenu(int selected) const;
    int languageAt() const; // the language chosen's place in _languages
    Menu slotsMenu(int kind) const;
    bool changeOption(int id, int by);
    // Whether the speaker's sounds are played: the player's choice, where the game offers one, else the game's.
    bool speaker() const;
    void applyPreferences();
    void showMessage(const std::string &text);
    void showText(const std::string &title, const std::string &text);
    void showStory(const std::string &title, const std::string &text);
    void showPage(int page);
    void storyCues(int from, int to); // the page's sounds and music after tick `from`, to `to`
    void tickStory();
    void leaveText();
    PageLayout pageLayout() const; // the page shown's
    void showControls();
    void typeName(const std::string &prompt, const std::string &start, int purpose);
    void nameForSave(int slot);
    void finishName();

    // Debug keys and cheats.
    bool developerKey(const Event &ev);
    void typed(const Event &ev);
    void showNote(const std::string &text);
    void supplies(bool abilities);
    void addLives(int count);
    void skipLevel();
    Menu levelsMenu();
    bool anyoneInWall() const; // a player in play, not dying, inside a wall, where only No-Clip keeps them

    // Episodes.
    void useEpisode(int episode); // played from now on: its settings, levels, scores and times
    std::string episodeId() const;
    std::string episodeName(const std::string &id) const; // as menus show it; empty in a game of one
    bool episodeOpen(int episode) const;                  // not locked by its needs
    Menu episodesMenu() const;
    void finishEpisode();
    std::string storyFile() const; // the episode's, else the game's
    std::string endingFile() const;

    // Playing.
    void newGame(int skill);
    bool enter(const std::string &file, bool fromMap);
    void tickPlay();
    void levelDone();
    void died();
    void gameOver(bool won);
    void restartLevel();
    void backToMap();
    void cantRead(const std::string &message);
    Carried carriedFromProgress() const;
    void takeCarried(const Carried &carried);
    void playSounds(World &world);
    void startDemo();
    void endDemo();
    bool readLevel(const std::string &file, Level &out) const;
    void startFade();
    void drawFade();

    // Saved games and scores.
    bool loadSlot(int slot);
    bool saveSlot(int slot, const std::string &name);
    std::optional<Progress> readSlot(int slot) const;
    std::vector<HighScore> readScores(int episode) const;
    void loadScores();
    void saveScores();
    void loadTimes();
    void saveTimes();
    void recordTime(const World &world);

    std::string readGameText(const std::string &file) const;
    std::filesystem::path levelPath(const std::string &file) const;

    System &_sys;
    GameTarget _target;
    std::filesystem::path _dir;
    Project _game;    // game.ini, every episode's settings
    Project _project; // the game as the episode played plays it, which worlds are made with
    int _episode = -1;
    int _newEpisode = 0;   // chosen for the game about to start
    int _demoEpisode = -1; // the episode before a demo of another was played
    std::set<std::string> _finished;
    Art _art;
    SoundPlayer _sounds;
    Preferences _prefs;
    std::vector<Language> _languages; // the game can be played in, English first
    Words _words;
    ControlInput _input;
    Surface _screen;

    Screen _screenNow = Screen::kTitle;
    std::vector<Menu> _menus;
    std::vector<std::string> _lines; // a message's or a text's, wrapped
    int _messagePage = 0;            // the message's page shown
    std::string _textTitle;
    int _textTop = 0;
    std::vector<StoryPage> _pages; // a story's or an ending's with pictures or pages; empty for plain text
    int _page = 0;
    int _storyTicks = 0;        // the page's, for its motion
    bool _storySkipped = false; // its motion skipped to its end by a key, so that it waits for another to turn
    bool _storyMusic = false;   // the story's played music of its own, so that the title's comes back after
    Pending _pending = Pending::kNone;
    std::string _name; // being typed
    std::string _namePrompt;
    int _namePurpose = 0;
    bool _nameAccepted = false;
    bool _nameOffered = false; // the name shown is the one offered, not typed
    bool _nameCancelled = false;
    int _nameSlot = 0;
    int _askedSlot = 0; // the slot a question to load or save over is about
    int _scorePlace = -1;
    std::vector<HighScore> _scores;
    int _scoresShown = -1; // the episode whose table the high scores window shows
    std::vector<HighScore> _shownScores;
    BestTimes _times;
    uint64_t _doneTicks = 0;           // the level just finished's time
    std::optional<uint64_t> _doneBest; // the best kept before it; none for none
    bool _newBest = false;             // its time kept as the best
    bool _won = false;
    bool _hasStory = false;                         // a story.txt with something in it, for the main menu's Story
    std::map<std::string, std::string> _levelNames; // by file, as read for the map's entrances

    std::optional<World> _world;
    std::optional<World> _checkpoint;
    std::optional<DemoPlay> _demo;
    int _titleTicks = 0;   // on the title screen without a key, towards a demo
    size_t _demoTurn = 0;  // the game's own demo to play next, by its place in demoFiles()
    Progress _progress;    // carried from level to level, as at this level's start
    bool _resumed = false; // the level gone on with from a saved game's state, not from its start
    bool _inGame = false;  // a game started, to go back to from the menu
    int _newPlayers = 1;   // chosen for the game about to start
    Camera _camera;
    int _cardTicks = 0;
    int _cardLength = 0;  // the tally's whole time, for when keys start to end it
    Surface _fadeFrom;    // the screen as it was before the one fading in
    int _fadeTicks = 0;   // left of the fade; 0 for none
    uint64_t _millis = 0; // the clock as this frame began, for what blinks
    uint64_t _last = 0;
    uint64_t _behind = 0; // time not yet ticked: a millisecond is kTicksPerSecond times the speed's percent
    bool _quit = false;
    bool _editor = false;
    Powers _powers;                      // the debug keys', given to the world each tick
    bool _boxes = false;                 // collision boxes drawn
    std::string _typed;                  // the last letters typed in play, for the cheats' codes
    std::string _note;                   // over the play till _noteUntil
    uint64_t _noteUntil = 0;             // by the clock
    std::vector<std::string> _jumpFiles; // the levels the debug keys' Go to Level lists, by its items
};

} // namespace reluva::platformer
