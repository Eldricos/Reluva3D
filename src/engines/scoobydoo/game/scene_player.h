// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/game/animation_player.h"
#include "image/image.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace reluva::scoobydoo {

/** The speaker of a sound no one says, as the main menu button's. */
constexpr uint16_t kNoSpeaker = 0xffff;

/** A line a sequence has spoken: which, who says it, and when it starts. */
struct SceneLine {
    ResourceRef line;     // the sound and its file
    uint16_t speaker = 0; // kNoSpeaker for a sound of the scene's own
    uint32_t at = 0;      // in milliseconds since the scene opened
};

/** A change of the music: what plays from then on, looping, or none, and when. */
struct SceneMusic {
    std::optional<ResourceRef> music; // the sound and its file, or none: stopped
    uint32_t at = 0;                  // in milliseconds since the scene opened
};

/** A film a sequence has played: which, and when it starts. */
struct SceneFilm {
    ResourceRef film; // the film and its file
    uint32_t at = 0;  // in milliseconds since the scene opened
};

/** What happened in a scene, as its logic statements test it (0x437550). */
struct SceneEvent {
    enum What : uint32_t { kClick = 0, kItemUsed = 1, kEntered = 3, kSnackGiven = 4, kStartup = 5 };
    enum Target : uint32_t { kExit = 0, kObject = 1, kPerson = 2, kNothing = 3 };
    uint32_t what = kClick;
    uint32_t target = kNothing;     // what was clicked, or what the item was used on
    uint32_t item = 0;              // the item used
    uint32_t person = 0;            // the person clicked
    uint32_t object = 0;            // the picture object or clickable clicked, by its number
    uint32_t place = 0;             // the exit's place, or the place the gang came from
    uint32_t cursor = kArrowCursor; // what hit() found's, as the game shows it over it
    int actor = -1;                 // the layout's actor clicked, if any
    bool helps = false;             // whether it shows the help cursor in help mode (0x434272)
};

/** What on a scene's toolbar a point is on. */
struct ToolbarHit {
    enum Part { kNone, kMainMenu, kSuspectsAndClues, kSlot, kMysteryMachine, kSnackBox, kScrappy, kDiary };
    Part part = kNone;
    size_t slot = 0;              // for a slot: 0 the first
    std::optional<uint32_t> item; // a slot's item, if it holds one
};

/**
 * Plays a scene: its pictures where they stand, what can be clicked
 * playing its first part, and the characters standing, each animation
 * at its own frames' times. Now and then one of the characters standing
 * plays one of their idle parts, and then stands again. A sequence run
 * in it has the characters speak and play their parts, and changes what
 * shows (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Playing a
 * scene, Running a sequence).
 */
class ScenePlayer {
public:
    /** What a line's sound gives: how long it plays, and its lips, a value each 40 milliseconds. */
    struct LineSound {
        uint32_t milliseconds = 0;
        std::vector<uint8_t> lips;
    };
    /** A line's sound, by the sound and its file as a sequence names them. */
    using LineInfo = std::function<LineSound(const ResourceRef &line)>;
    /** How long a film plays, in milliseconds, by the film and its file as a sequence names them. */
    using FilmLength = std::function<uint32_t(const ResourceRef &film)>;

    ScenePlayer() = default;
    // The players point into _animations, and _playing into _layout.
    ScenePlayer(const ScenePlayer &) = delete;
    ScenePlayer &operator=(const ScenePlayer &) = delete;

    /**
     * Reads scene `index` from `scripts` (as readSceneLayout() does) and starts its animations.
     * @param seed Picks who plays which idle part when, the same each time for the same seed.
     */
    Error open(const ScriptFile &scripts, size_t index, uint32_t seed = 1);
    /**
     * Starts `Sequence` entry `index`, in place of any running. Its lines
     * last, and move the speaker's lips, as `lineInfo` says, and its
     * films last as `filmLength` says; without them they take no time.
     */
    Error run(size_t index, LineInfo lineInfo = {}, FilmLength filmLength = {});
    /**
     * Says how long the lines and films last, and how the lips move, in the
     * idle lines and sequences the scene plays by itself while it waits.
     */
    void setSounds(LineInfo lineInfo, FilmLength filmLength) {
        _sceneLineInfo = std::move(lineInfo);
        _sceneFilmLength = std::move(filmLength);
    }
    /**
     * Comes into the scene from place `from`, or from nowhere, as when a
     * game is loaded (0x437230). On the first visit ever, as the save's
     * scenes seen tell, it plays the scene's first-arrival sequence, if it
     * has one; else what its logic statements pick, or its entrance
     * sequence from that place, as pickByPlace() picks it. Then every
     * start-up statement that holds runs its sequence at once.
     * @return Whether a first-arrival, logic or entrance sequence played.
     */
    bool arrive(std::optional<uint32_t> from, bool firstVisit);
    /**
     * Rolls for the scene's fright as what can be clicked is clicked, at
     * `level` (0 *Spooky*, 1 *Spookier*, 2 or more *Spooktacular*): a roll
     * of 0 to 100 below the level's chance plays it, if the scene has one
     * (0x43e6b0).
     * @return Whether the fright played; if not, the click plays its part.
     */
    bool tryFright(uint8_t level);
    /**
     * Takes an exit to place `to`: plays what the scene's logic statements
     * pick for a click on it, after which the scene goes on (0x43e47b); or
     * else its exit sequence to it, as pickByPlace() picks it, after which
     * the game goes there, as takePlace() gives it, or at once with none
     * (0x43e4e6, `EndSceneState`, 0x43fc20).
     * @param go Whether to go there: without, only the sequence plays.
     * @return Whether a sequence played.
     */
    bool leave(uint32_t to, bool go = true);
    /**
     * Clicks person, object or exit `number`, or uses `item` on it when
     * `what` is an item used, and plays what the scene's logic statements
     * pick, if any. An item no rule takes has the gang say it does
     * nothing, as sayWrongItem().
     * @return Whether a sequence played.
     */
    bool happen(const SceneEvent &event);
    /** A picture's pixels, by the picture and its file, or null if it can't be had. */
    using PictureOf = std::function<const image::Image *(const ResourceRef &picture)>;
    /**
     * What a click at (x, y) on the 640 by 480 screen is on: the frontmost
     * of what's drawn there, at a pixel not wholly clear, and the exits'
     * boxes (0x424b10, 0x425040, 0x424e80). Its target is kNothing for the
     * background, or what's drawn that no click is for, such as a whole-screen
     * animation, which takes the click all the same.
     */
    SceneEvent hit(int x, int y, const PictureOf &pictureOf) const;
    /**
     * Clicks at (x, y), or uses `item` there, as hit() finds what's there:
     * an exit clicked is taken as leave() takes it; what can be clicked rolls
     * for the fright at variable 3's level, else plays its next part
     * (0x43e6b0, 0x431cf0); anything else plays what happen() picks, and a
     * character no rule takes says a click line or fidgets (0x42fbf0).
     * While a sequence runs, a click does nothing. In help mode, a click
     * on a character, an exit or a picture object has Scrappy say its help
     * line, if it has one and no idle or help line is being said, and
     * help mode ends (0x43f120, 0x43f2a0, 0x43f440); but a click on an
     * exit while a line is said does nothing. With a Snack held, a click
     * on Scooby or Shaggy gives it, as giveSnack(); on a picture, an animating
     * object or what can be clicked does nothing, and the Snack stays held;
     * on anything else, the gang say the wrong-item line and the Snack is
     * put back (0x43fa70, 0x43f8c0).
     * @return Whether a sequence played.
     */
    bool clickAt(int x, int y, const PictureOf &pictureOf, std::optional<uint32_t> item = std::nullopt);
    /**
     * The cursor shown with the pointer at (x, y), by number: none while
     * a sequence runs (0x43ef90); in help mode, the help cursor over what
     * has help and the other elsewhere (0x434370); an item's while it is held, wherever the
     * pointer is (0x43eea4, 0x434370); or else the paw over the toolbar's
     * buttons, or that of what hit() finds there, the background's arrow
     * under all.
     */
    uint32_t cursorAt(int x, int y, const PictureOf &pictureOf, std::optional<uint32_t> item = std::nullopt) const;
    /**
     * Fills the toolbar again: its slots from the items held, the Snack
     * count from variable 0, shown, and the diary if flag 4 is set
     * (0x401d20). What it shows changes only when it is filled again, as
     * when the scene opens, an item is given or taken, or a Snack is
     * given or put back.
     */
    void refillToolbar();
    /** Whether the toolbar is up, all of it on the screen; down, only the van shows, at the left. */
    bool toolbarUp() const { return _toolbarX == 0; }
    bool toolbarSliding() const { return _sliding; }
    /** Puts the toolbar up or down at once, as a scene the van had raised it in would have it. */
    void setToolbarUp(bool up);
    /**
     * What on the toolbar (x, y) is on: the frontmost of its pieces drawn
     * there, at a pixel not wholly clear. Elsewhere in its strip, a click
     * is the scene's.
     */
    ToolbarHit toolbarAt(int x, int y, const PictureOf &pictureOf) const;
    /**
     * Clicks the toolbar where toolbarAt() found `hit`, with `item` held.
     * In help mode, or with a Snack or an item held, any click on it ends
     * that and does nothing more (0x43e310). Otherwise Scrappy starts help
     * mode, the Snack box takes a Snack as takeSnack() does, a slot
     * with an item has it held (0x43e820, 0x43ee20), and the van sends the
     * toolbar down or brings it up (0x4452f0, 0x445270). While a sequence
     * runs, it does nothing.
     * @return The item held after.
     */
    std::optional<uint32_t> clickToolbar(const ToolbarHit &hit, std::optional<uint32_t> item);
    /**
     * Clicks the toolbar's Snack box: with a Snack or more (variable 0),
     * one is held for the next click; with none, Scrappy says the next of
     * his no-Snack lines, in turn across scenes, unless a line is being
     * said (0x43e856, 0x43ff20).
     * @return Whether a Snack is now held.
     */
    bool takeSnack();
    /** Puts back a Snack held, as a click on the toolbar does (0x43e310), and fills the toolbar again (0x43f956). */
    void dropSnack();
    bool snackHeld() const { return _snackHeld; }
    /**
     * Starts or ends help mode, as Scrappy's button on the toolbar starts
     * it (0x43ead9) and a click on the toolbar ends it (0x43e300). In it,
     * a click has Scrappy say what is clicked, as clickAt() says.
     */
    void setHelping(bool on) { _helping = on; }
    bool helping() const { return _helping; }
    /**
     * The game's Escape, its command 5 to the scene's state (0x437130): out
     * of help mode (0x43e300), or, while the main menu button's sound
     * plays, to the menu at once (0x43fe80).
     */
    void escape();
    /** Whether the main menu button's sound is playing, the menu to come once it ends. */
    bool leavingForMenu() const { return _toMenuIn.has_value(); }
    /**
     * Has the gang say the scene's next wrong-item line, in turn from where
     * the scene started (0x437fd0), as when an item is used where no rule
     * takes it; while a line is said, once it ends (0x43f8c0, 0x43fc80).
     */
    void sayWrongItem();
    /**
     * The sequence number statement `statement` picks for `event`, or -1
     * if one of its conditions doesn't hold (0x437550).
     */
    int64_t evaluate(const LogicStatement &statement, const SceneEvent &event) const;

    /** Game flag `flag`, as the sequences and first visits set it; they keep from one scene to the next. */
    bool flag(uint32_t flag) const { return flag < _flags.size() && _flags[flag]; }
    void setFlag(uint32_t flag, bool on);
    /** Whether the gang has item `item`, as the sequences give and take them. */
    bool hasItem(uint32_t item) const { return std::find(_items.begin(), _items.end(), item) != _items.end(); }
    /** Gives or takes item `item`; one given goes after those held, as the toolbar's slots show them (0x430e60). */
    void setItem(uint32_t item, bool has);
    /** The items held, in the order they were given. */
    const std::vector<uint32_t> &items() const { return _items; }
    /** Game variable `variable`, as the sequences set it; 3 is the level. */
    int32_t variable(uint32_t variable) const;
    void setVariable(uint32_t variable, int32_t value);
    /** Moves every animation, and the sequence, on by `ms` milliseconds. */
    void advance(uint32_t ms);

    /** Whether a sequence is running: steps left, or Scooby's line or part waiting for his cue. */
    bool running() const { return _step < _steps.size() || _held; }
    /** What the sequences did that isn't drawn, since the last call: lines, films, items, flags. */
    std::vector<std::string> takeNotes();
    /** The lines started since the last call, to be heard from their times. */
    std::vector<SceneLine> takeLines();
    /** The films started since the last call, to be heard from their times. */
    std::vector<SceneFilm> takeFilms();
    /**
     * The music's changes since the last call: a scene opened with other
     * music than the last one's, which plays on through one with the same
     * (0x4356f2, 0x436990, 0x43cb90), and steps 15 and 16.
     */
    std::vector<SceneMusic> takeMusic();
    /**
     * Asks for `music`, looping, as a scene or a puzzle does as it is made:
     * the same as last asked for plays on, and none stops it (0x43cb90).
     */
    void setMusic(const std::optional<ResourceRef> &music);
    /** The Sphinx door's groups of symbols drawn, by their rows in the level's list, kept as the save keeps them. */
    const std::vector<uint32_t> &hieroglyphs() const { return _hieroglyphs; }
    void setHieroglyphs(std::vector<uint32_t> rows) { _hieroglyphs = std::move(rows); }
    /**
     * The place a sequence's step 9 or the toolbar's poster or diary has
     * said to go to since the last call, if any: the player stays in the
     * scene, and whoever plays it goes there.
     */
    std::optional<uint32_t> takePlace();
    /** The film playing over the whole screen, or null: what's drawn in place of the scene. */
    const ResourceRef *film() const { return _film ? &*_film : nullptr; }
    /** How far into the film playing it is, in milliseconds. */
    uint32_t filmTime() const { return _filmTime; }

    const ResourceRef &background() const { return _layout.background; }
    /** The scene as its records set it up, with the idle sequences its sequences have changed since. */
    const SceneLayout &layout() const { return _layout; }
    /**
     * What's over the background now, in the order it's drawn: by depth,
     * then as the scene lists it; then the toolbar, over the scene, and
     * then a sequence's animation over the whole screen, if one plays.
     * The Snack count's digits are placed by their widths, as `pictureOf`
     * gives them; without it, as if they had none.
     */
    std::vector<ScenePiece> pieces(const PictureOf &pictureOf = {}) const;

private:
    // Runs the sequence's steps until one waits.
    void step();
    // The game's idle timer: four ticks that fidget, then one for an idle line or sequence.
    void idleTick();
    // Has one of the characters, at random, play their next idle part.
    void fidget();
    // Has player `who` play their next idle part, if they have any.
    void fidgetOne(size_t who);
    void goToMenu();
    void goOut();
    // Plays the next part of what can be clicked, layout actor `actor`,
    // unless its part is still playing (0x431cf0).
    void playClickable(size_t actor);
    // A click on character `actor` that no rule takes: their next click
    // line, or a fidget, or a coin tossed between them (0x42fbf0).
    void clickPerson(size_t actor);
    // Whether an idle or wrong-item line is said, or waits for Scooby's cue,
    // as the game counts them (0x437d80).
    bool sayingIdle() const;
    // Gives the Snack held to `person`, Scooby or Shaggy, unless they are
    // busy: they eat it (their part 199), the Snacks go down by one, at the
    // camp flag 5 is set (0x44dec0), and the scene's rules are tried for a
    // Snack given (0x43fa92, 0x438260).
    void giveSnack(uint16_t person);
    // A click on object `object` that no rule took: one of the sequences paired with it, at random (kind 18).
    // @return Whether one plays.
    bool playObjectSequence(uint32_t object);
    // What's done once the toolbar is up, if it was down: as 0x445270's callers ask.
    enum class OnceUp { kNothing, kRefill, kHideCount };
    // Gives item `item` as a sequence's step does (0x401ec0): one held already is given no more; the
    // whole scarab takes the half's place, and the charcoal and the papyrus together become item 6.
    // The toolbar is filled again, once up.
    void giveItem(uint32_t item);
    // Hides the Snack count, and the box plays its part 232 (0x442910).
    void hideCount();
    // Starts the toolbar sliding with the van's part 227, unless it is already: down if it is up, up if
    // it is down (0x4452f0).
    void slideToolbar();
    // Does `then` now if the toolbar is up; else slides it up, and does `then` once it is, unless it is
    // already sliding, when neither is done (0x445270).
    void onceUp(OnceUp then);
    // One step of the slide (0x444bf0).
    void stepToolbar();
    // Has the toolbar's animation `index`, of its animations, play the part at `mark`.
    void playOnToolbar(int index, uint16_t mark);
    // The scene's pieces, without the toolbar or a sequence's animation over the whole screen.
    std::vector<ScenePiece> scenePieces() const;
    // The pieces of a sequence's animation over the whole screen, if one plays.
    std::vector<ScenePiece> overlayPieces() const;
    // The toolbar's pieces in the order they're drawn, and what each is of; none without a toolbar.
    std::vector<ScenePiece> toolbarPieces(const PictureOf &pictureOf, std::vector<ToolbarHit> *parts = nullptr) const;
    // Has Scrappy say the help line of what `event` is on, as help mode's click handlers do.
    void helpOn(const SceneEvent &event);
    // Has an idle line said, by its speaker if they're here.
    void sayIdle(const IdleLine &line);
    // The number of the sequence to play coming from or going to `place`
    // (0x437af0, 0x437bb0): with no first-time flag for the place, any of
    // its sequences; the first time, its first, setting the flag; later,
    // any but the first, or none if it has one only. -1 if none.
    int64_t pickByPlace(const std::vector<PlaceSequence> &sequences, const std::vector<PlaceFlag> &firsts,
                        uint32_t place);
    // The number of the first of `statements` that holds for `event`, or -1 (0x437510).
    int64_t firstHolding(const std::vector<LogicStatement> &statements, const SceneEvent &event) const;
    // The value term `term` of a comparison stands for (0x4377bd).
    int32_t operand(const LogicTerm &term) const;
    // A number from `low` to `high`, both included, as the game's draws (0x42b950).
    uint32_t draw(uint32_t low, uint32_t high);
    // Runs the scene's sequence numbered `number`, its lines and films as setSounds() says.
    void runNumber(uint32_t number);
    // Whether player `player`'s animation has a part at `mark`.
    bool hasPart(size_t player, uint16_t mark) const;
    // Whether player `player` is busy, as the idle timer asks before it
    // has them fidget or say a line (0x42ff6e, 0x4300a9).
    bool busy(size_t player) const;
    // The layout's actor a sequence names by `number`: a picture first,
    // then an animating object; only the latter if `animated`. -1 if none.
    int numbered(uint32_t number, bool animated = false) const;
    // The player of the layout's actor `actor`, or -1 for a picture.
    int playerOf(size_t actor) const;
    // Whether player `player` is Scooby's: his lines and most parts start
    // only at his next ready cue (0x42f620, 0x42f690), where the others'
    // start at once.
    bool waitsForCue(int player) const;
    // Says line `s`: its sound, and the speaker's mouth. A sequence's wait
    // waits for it if `waited`.
    void startLine(const SequenceStep &s, uint16_t speaker, bool waited, uint16_t talking = kTalkingMark);
    // Tells a sequence's wait that player `player` is done with what it
    // asked of them, as the game calls back once for each (0x440320).
    void done(size_t player);
    // Has player `actor` play the part at `mark`, which a wait then waits for.
    void startPart(size_t actor, uint16_t mark);
    // Starts the line or part held for Scooby's cue, on his player.
    void startHeld(size_t scooby);
    // The player of person `person`'s animation, or -1.
    int personPlayer(uint16_t person) const;
    // Moves the speaker's mouth on to its shape for the line's time now.
    void moveLips();
    // Stops the speaker's mouth, and has them stand if they were talking.
    void stopLips();
    // Plays a film over the whole screen, in place of any playing.
    void playFilm(const ResourceRef &film);
    void note(std::string text);

    const ScriptFile *_scripts = nullptr;
    SceneLayout _layout;
    std::deque<ScriptAnimation> _animations;  // a deque, so the players' pointers into it stay good
    std::vector<AnimationPlayer> _players;    // the layout's animations, in its order, then the toolbar's
    size_t _scenePlayers = 0;                 // of them, the layout's
    std::vector<const SceneActor *> _playing; // the actor each player plays
    std::vector<bool> _hidden;                // for each of the layout's actors
    std::mt19937 _random;
    std::optional<FrightChances> _frightChances; // none if the scripts don't give them
    std::optional<ResourceRef> _mainMenuSound;   // played as the toolbar's main menu button is clicked
    std::vector<bool> _flags;                    // by number; open() keeps them, and the items and variables
    std::vector<uint32_t> _items;                // in the order given
    std::map<uint32_t, int32_t> _variables;
    bool _firstVisit = false;     // whether arrive() came in for the first time, as kind 13 asks
    size_t _nextWrongItem = 0;    // in the layout's wrong-item lines
    bool _wrongItemWaits = false; // for the line being said to end
    bool _helping = false;
    bool _snackHeld = false;
    int _toolbarX = 0; // across from where it is up: 0 up, the toolbar's downX down
    bool _sliding = false;
    bool _slidingDown = false; // as it was up when it started
    bool _braking = false;     // the van's part 229 played, on this slide
    uint32_t _sinceStep = 0;   // in milliseconds
    OnceUp _onceUp = OnceUp::kNothing;
    std::vector<uint32_t> _slotItems; // as the toolbar was last filled
    int32_t _count = 0;
    bool _countShown = true;
    bool _diaryShown = false;
    bool _camp = false;                     // the scene is the camp's, which keeps flag 5 for a Snack given
    int _snacksNeeded = -1;                 // the variable a Snack given here counts down, or -1
    std::vector<ResourceRef> _noSnackLines; // Scrappy's, with no Snacks
    size_t _nextNoSnack = 0;                // kept across scenes, as the game keeps it (0x43ff20)
    uint16_t _lineSpeaker = 0;              // who says the line being said: the scene's people, or Scrappy
    uint32_t _sinceFidget = 0;              // in milliseconds
    uint32_t _idleTicks = 0;                // since the timer started, or the last idle line
    uint32_t _idlesPlayed = 0;              // the fifth ticks since the scene opened
    std::vector<uint16_t> _nextIdle;        // for each player, the idle part it plays next
    std::vector<uint16_t> _nextClick;       // for each of the layout's actors: its next click part, or line
    std::optional<SequenceStep> _heldIdle;  // Scooby's idle part or line, until his cue
    LineInfo _sceneLineInfo;                // for the idle lines and sequences
    FilmLength _sceneFilmLength;
    uint32_t _clock = 0; // since open(), in milliseconds

    std::vector<SequenceStep> _steps;
    size_t _step = 0;
    LineInfo _lineInfo;
    FilmLength _filmLength;
    uint16_t _speaker = 0;
    int _actor = -1;                                  // the player step 2 chose
    std::vector<size_t> _busy;                        // players whose line or part a wait waits for
    uint32_t _speaking = 0;                           // what's left of the line, in milliseconds
    int _talker = -1;                                 // the player saying the line, or -1
    std::vector<std::pair<size_t, uint32_t>> _saidOn; // earlier lines of others still said: player, ms left
    int _lipsPlayer = -1;                             // the player whose mouth moves, or -1
    std::vector<uint8_t> _lips;                       // the line's lips
    uint32_t _lineClock = 0;                          // since the line started, in milliseconds
    uint32_t _sinceLips = 0;                          // since the mouth last moved, in milliseconds
    size_t _lipShape = 0;                             // the mouth shown, in the actor's lips
    uint32_t _waiting = 0;                            // what's left of a timed wait, in milliseconds
    bool _waitForAll = false;                         // waiting for the lines and the parts to end
    std::optional<SequenceStep> _held;                // Scooby's line or part, until his cue; one, as the game keeps
    std::unique_ptr<ScriptAnimation> _overlay;        // a whole-screen animation a sequence plays, while it plays
    std::unique_ptr<AnimationPlayer> _overlayPlayer;
    std::optional<ResourceRef> _film; // the film playing
    uint32_t _filmTime = 0;           // into it, in milliseconds
    uint32_t _filmLeft = 0;           // of it, in milliseconds
    std::vector<SceneFilm> _films;
    std::optional<uint32_t> _goTo;      // as takePlace() gives it
    std::optional<uint32_t> _toMenuIn;  // milliseconds of the main menu button's sound left
    std::optional<uint32_t> _leavingTo; // the exit's place, gone to once its sequence ends
    std::optional<ResourceRef> _music;  // the stage's, kept from one scene to the next, played or stopped
    std::vector<SceneMusic> _musicChanges;
    std::vector<uint32_t> _hieroglyphs;
    std::vector<std::string> _notes;
    std::vector<SceneLine> _lines;
};

} // namespace reluva::scoobydoo
