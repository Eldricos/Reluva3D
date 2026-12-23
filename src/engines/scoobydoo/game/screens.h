// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/game/animation_player.h"
#include "engines/scoobydoo/game/scene_player.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace reluva::scoobydoo {

/**
 * Plays one of the screens the toolbar and the large map open over a
 * place, which are not places with the gang in them: the Suspects and
 * Clues board, the diary and the large map
 * (docs/engines/scoobydoo/games/jinx/systems/screens.md). Each has
 * buttons, each with a picture as the pointer is off it and over it, and
 * keeps the game's flags and variables in the scene player it is opened
 * from.
 */
/** What a screen asks done with the players' saves. */
struct SaveRequest {
    enum What {
        kWrite,  // the save of the player now playing, if one is (0x43ced0)
        kMake,   // a new one for `name`, which is then the player playing (0x43cc70)
        kLoad,   // `name`'s, who is then the player playing (0x43cf80)
        kDelete, // the save of the player now playing, who then has none to write (0x43cdf0)
    };
    What what = kWrite;
    std::string name; // for kMake and kLoad
};

class ScreenPlayer {
public:
    using PictureOf = ScenePlayer::PictureOf;
    using LineInfo = ScenePlayer::LineInfo;

    virtual ~ScreenPlayer() = default;

    /** The screen's own background, or none for the place it is opened over, at half its brightness (0x43d020). */
    virtual std::optional<ResourceRef> background() const { return std::nullopt; }
    /** What's drawn over the background, by depth, then in the order the screen makes it. */
    std::vector<ScenePiece> pieces() const;
    /** The pointer moved to (x, y): the button under it shows its picture for being over it. */
    void moveTo(int x, int y, const PictureOf &pictureOf);
    /** The cursor shown with the pointer at (x, y): its button's, or the arrow (0x45e1a9, 0x449ed5). */
    uint32_t cursorAt(int x, int y, const PictureOf &pictureOf) const;
    /**
     * The mouse button pressed at (x, y). A button there is held, showing
     * its held picture while the pointer stays on it; what isn't a button
     * takes the press itself.
     */
    void pressAt(int x, int y, const PictureOf &pictureOf);
    /** The mouse button let go at (x, y): a button held and still under the pointer is clicked (0x4346d0). */
    void releaseAt(int x, int y, const PictureOf &pictureOf);
    /** A press and a release at (x, y). */
    void clickAt(int x, int y, const PictureOf &pictureOf);
    /** Moves the screen on by `ms` milliseconds. */
    virtual void advance(uint32_t ms) = 0;
    /**
     * The Escape key, which the game makes its command 5 (0x410f50, its
     * table at 0x4a4b50): the diary and the map go back, and the board
     * does nothing (0x44a190, 0x44a650, 0x404410).
     */
    virtual void escape() {}

    /** Whether the screen asks for music of its own, as the puzzles do; the others let the place's play on. */
    virtual bool setsMusic() const { return false; }
    /** The music it asks for, looping, or none to stop what plays (0x439104). */
    virtual std::optional<ResourceRef> music() const { return std::nullopt; }

    /** The lines started since the last call, in order; each cuts off the one before (0x41c9c0). */
    std::vector<ResourceRef> takeLines();
    /** The sounds started since the last call, beside the lines. */
    std::vector<ResourceRef> takeSounds();
    /** What the screen did that isn't drawn or heard, since the last call. */
    std::vector<std::string> takeNotes();
    /** Whether the line being said has been stopped since the last call, before any takeLines() gives. */
    bool takeSilence() { return std::exchange(_silence, false); }
    /** What the screen has asked done with the saves since the last call, in order. */
    std::vector<SaveRequest> takeSaves() { return std::exchange(_saves, {}); }
    /** Whether a click has left the screen, for leavingTo(). */
    bool leaving() const { return _leaving; }
    /** The place it leaves for, or none for the place it was opened from, if that isn't known. */
    std::optional<uint32_t> leavingTo() const { return _leavingTo; }

protected:
    // Takes a click on button `index`, of _buttons.
    virtual void clicked(size_t index) = 0;
    // Takes a press at (x, y) on no button, for a screen that finds what's there itself.
    virtual void clickedOn(int /*x*/, int /*y*/, const PictureOf & /*pictureOf*/) {}
    // The pointer moved to (x, y), the mouse button held or not, after the buttons have seen it.
    virtual void movedTo(int /*x*/, int /*y*/, const PictureOf & /*pictureOf*/) {}
    // The mouse button let go at (x, y), after the buttons have seen it.
    virtual void releasedAt(int /*x*/, int /*y*/, const PictureOf & /*pictureOf*/) {}
    // The pointer has come over button `index`, or off them all for -1.
    virtual void over(int /*index*/) {}
    // Pictures that are not buttons: drawn, and in front of the buttons below them, taking their clicks.
    virtual std::vector<ScenePiece> drawn() const { return {}; }
    // Pictures that are only shown, taking no click.
    virtual std::vector<ScenePiece> shownOnly() const { return {}; }
    // Whether button `index` is drawn; one that isn't still takes clicks where its picture would be.
    virtual bool drawsButton(size_t /*index*/) const { return true; }
    // A cursor shown over everything, as one for an item held, or none for the buttons' own.
    virtual std::optional<uint32_t> cursorOverAll() const { return std::nullopt; }
    // The cursor at (x, y) on no button: the arrow, the background's (0x43565c).
    virtual uint32_t cursorOffButtons(int /*x*/, int /*y*/) const { return kArrowCursor; }
    // The button frontmost at (x, y), or -1: a button with no picture is
    // the whole screen behind the rest.
    int buttonAt(int x, int y, const PictureOf &pictureOf) const;
    // The pointer at (x, y), for the buttons alone.
    void pointAt(int x, int y, const PictureOf &pictureOf);
    void say(const std::optional<ResourceRef> &line, uint32_t &length);
    void leave(std::optional<uint32_t> to);
    // Starts the screen afresh, as it is opened again: not leaving, the pointer over nothing.
    void restart();
    // Says `line` and leaves for `to` once it ends, as the menus' buttons do (0x435140).
    void leaveAfter(const std::optional<ResourceRef> &line, std::optional<uint32_t> to);
    // Moves a leaveAfter() on: whether the screen is waiting for its line.
    bool waitToLeave(uint32_t ms);
    void note(std::string text) { _notes.push_back(std::move(text)); }
    void sound(const std::optional<ResourceRef> &s) {
        if (s)
            _sounds.push_back(*s);
    }
    void silence() { _silence = true; }
    void ask(SaveRequest::What what, std::string name = {}) { _saves.push_back({what, std::move(name)}); }

    std::vector<ScreenButton> _buttons;
    std::vector<bool> _on; // off, a button is neither shown nor clicked (0x4117d0)
    int _over = -1;
    int _holding = -1; // the button pressed, until let go or the pointer leaves it (0x4346b0)
    bool _mouseDown = false;
    ScreenPoint _pointer;       // where moveTo() last put the pointer
    bool _cursorHidden = false; // the stage's cursor hidden, as while a puzzle shows its tune (0x43cb30)
    LineInfo _lineInfo;

private:
    std::vector<ResourceRef> _lines;
    std::vector<ResourceRef> _sounds;
    std::vector<std::string> _notes;
    std::vector<SaveRequest> _saves;
    bool _leaving = false;
    std::optional<uint32_t> _leavingTo;
    bool _silence = false;
    std::optional<std::optional<uint32_t>> _leaveAfter; // where a leaveAfter() goes
    uint32_t _leaveIn = 0;
};

/**
 * The Suspects and Clues board, place 10 (`SceneSuspectsAndClues`): the
 * suspects met, the clues found on their tags, each clue's text on the
 * scroll while the pointer is over it, and the jar, which goes back
 * (0x45d520). Once flag 72 is set, the treasure's clue found, a poster
 * clicked names the culprit, and the game goes to the finale (0x45d38a).
 */
class BoardPlayer : public ScreenPlayer {
public:
    /**
     * Sets the board up from the game's flags and variables in `game`,
     * and starts its line, as it comes in from place `from`, if known.
     * A clue newly found, flag 66, is said once that line ends, and the
     * flag cleared (0x45dcf2).
     */
    Error open(const ScriptFile &scripts, ScenePlayer &game, std::optional<uint32_t> from, LineInfo lineInfo = {});
    void advance(uint32_t ms) override;
    std::optional<ResourceRef> background() const override { return _board.background; }
    /** Whether flag 72 was set as it opened, so that a poster names the culprit. */
    bool finale() const { return _finale; }

private:
    void clicked(size_t index) override;
    void over(int index) override;
    std::vector<ScenePiece> shownOnly() const override;
    void sayLine(const std::optional<ResourceRef> &line);

    SuspectsAndClues _board;
    ScenePlayer *_game = nullptr;
    std::optional<uint32_t> _from;
    bool _finale = false;
    std::vector<int> _slotClues;    // for each of the six slots, the clue on it, of _board's, or -1
    std::optional<size_t> _newClue; // the button clicked once the line coming in ends
    uint32_t _lineLeft = 0;         // of the line being said, in milliseconds
    uint32_t _idleLeft = 0;         // until the next idle line
    size_t _nextIdle = 0;
    std::optional<ScenePiece> _text; // the scroll's, while the pointer is over a clue
};

/**
 * The diary, place 11 (`SceneDiary`): the book open over the place it
 * was opened from, at a spread, its line read. A click on the pages'
 * edge turns to the next spread, the last to the first, and stops the
 * line; anywhere off the book goes back (0x449e70, 0x449bc0, 0x406b45).
 */
class DiaryPlayer : public ScreenPlayer {
public:
    Error open(const ScriptFile &scripts, std::optional<uint32_t> from);
    void advance(uint32_t ms) override;
    void escape() override { leave(_from); }
    /** The spread shown, of the diary's, from 0. */
    size_t page() const { return _page; }

private:
    void clicked(size_t index) override;
    std::vector<ScenePiece> drawn() const override;
    void turn();

    Diary _diary;
    ScriptAnimation _animation;
    std::unique_ptr<AnimationPlayer> _book;
    std::optional<uint32_t> _from;
    size_t _page = 0;
};

/**
 * The large map, place 38 (`SceneMap`): the map variable 15 picks, over
 * the place it was opened from; a click off it goes back (0x44a1f0).
 */
class MapPlayer : public ScreenPlayer {
public:
    Error open(const ScriptFile &scripts, const ScenePlayer &game, std::optional<uint32_t> from);
    void advance(uint32_t /*ms*/) override {}
    void escape() override { leave(_from); }

private:
    void clicked(size_t index) override;
    std::vector<ScenePiece> drawn() const override;

    LargeMap _map;
    std::optional<ScenePiece> _shown; // none for a variable 15 past the five
    std::optional<uint32_t> _from;
};

/**
 * The Sphinx's door, place 32 (`SceneSphinxDoorPuzzle`, 0x45b5b0): groups
 * of symbols on the wall, to be pressed in the order the Rosetta stone
 * below shows them. On the first visit, as the save's scenes seen tell,
 * the level's count
 * of the ten groups is drawn at random and kept in the save; the wall
 * shows them in a new order each time (0x45b684, 0x45b8f7). Fred and
 * Velma say two lines, then the player presses: a right one stays down,
 * a wrong one has every group let go and one of two lines said
 * (0x45c504, 0x45c559). All pressed sets flag 63, the door open, takes
 * the Poinsettia Stone, item 11, and goes back to the Sphinx's rear
 * (0x45c680); its button 6 goes back as it is (0x45c660).
 */
class DoorPuzzlePlayer : public ScreenPlayer {
public:
    /**
     * @param firstVisit Whether the save's scenes seen don't yet have
     *                   place 32, which the game then sets (0x45b684).
     * @param seed Draws the groups and the wall's order, the same each
     *             time for the same seed.
     */
    Error open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit, LineInfo lineInfo = {},
               uint32_t seed = 0);
    std::optional<ResourceRef> background() const override { return _puzzle.activity.background; }
    bool setsMusic() const override { return true; }
    std::optional<ResourceRef> music() const override { return _puzzle.activity.music; }
    void advance(uint32_t ms) override;
    /** Whether the player can press yet: the two lines on coming in have been said. */
    bool playing() const { return _intro == 2; }
    /** The groups on the stone, by their rows in the level's list, in the order to press them. */
    const std::vector<uint32_t> &order() const { return _drawn; }
    /** The row shown at the wall's place `place`. */
    uint32_t atPlace(size_t place) const { return _drawn[_atPlace[place]]; }
    /** How many have been pressed right. */
    size_t pressed() const { return _pressed; }

private:
    void clicked(size_t index) override;
    void over(int index) override;
    std::vector<ScenePiece> shownOnly() const override;
    void letGo();

    DoorPuzzle _puzzle;
    ScenePlayer *_game = nullptr;
    std::vector<uint32_t> _drawn; // the rows, in the stone's order
    std::vector<size_t> _atPlace; // for each wall place, which of _drawn it shows
    size_t _firstGroup = 0;       // where the wall's buttons start in _buttons
    size_t _pressed = 0;
    std::vector<bool> _down; // by wall place: pressed, so taking no clicks till all are let go
    int _intro = 0;          // 0, 1: saying the first or second line; 2: the player presses
    uint32_t _saying = 0;    // what's left of the line, in milliseconds
    std::mt19937 _random;
};

/**
 * The bottle game at the pizzeria's soda fountain, place 25
 * (`ScenePizzeriaFountain`, 0x453e90): six bottles, struck to play a
 * tune back. The Turnbuckles' line on the first visit, as the save's
 * scenes seen tell;
 * the whole tune's sound; the tune struck on the bottles in turn, each
 * once the notes before have rung out; then the player strikes them. A
 * wrong bottle has the line for it said and the tune struck again; the
 * whole tune sets variable 21 and leaves after the line for it; the
 * jar, button 7, says one of two lines and leaves (0x454b20 to
 * 0x4550a0, the states of `BottleGameStateDescription`).
 */
class BottleGamePlayer : public ScreenPlayer {
public:
    /**
     * @param firstVisit Whether the save's scenes seen don't yet have
     *                   place 25, which the game then sets (0x4544bf).
     * @param lineInfo How long each line and note lasts, which the game
     *                 waits on.
     */
    Error open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit, LineInfo lineInfo = {},
               uint32_t seed = 0);
    std::optional<ResourceRef> background() const override { return _game.activity.background; }
    bool setsMusic() const override { return true; }
    std::optional<ResourceRef> music() const override { return _game.activity.music; }
    void advance(uint32_t ms) override;
    /** Whether the player strikes the bottles now, the tune shown. */
    bool playing() const { return _state == State::kPlaying; }
    /** How many of the tune's notes have been struck, by the game showing it or by the player. */
    size_t struck() const { return _at; }
    /** Its event 6: the line or the tune cut short, nothing while the tune is struck, else out. */
    void escape() override;

private:
    enum class State {
        kFirstLine,
        kSong,
        kShowing,
        kPlaying,
        kRingingWrong,
        kWrongLine,
        kRingingWon,
        kWinLine,
        kLeaveLine,
    };

    void clicked(size_t index) override;
    bool drawsButton(size_t index) const override;
    std::vector<ScenePiece> shownOnly() const override;
    void enter(State state);
    void strike(size_t bottle);
    bool ringing() const;

    BottleGame _game;
    ScenePlayer *_scene = nullptr;
    std::vector<ScriptAnimation> _animations;
    std::vector<AnimationPlayer> _players; // a bottle each, as _game.bottles
    std::vector<uint32_t> _ringing;        // what's left of each bottle's note, in milliseconds
    size_t _firstBottle = 0;               // where the bottles' buttons start in _buttons
    State _state = State::kFirstLine;
    size_t _at = 0;
    uint32_t _saying = 0; // what's left of the line or the song, in milliseconds
    std::mt19937 _random;
};

/**
 * The mini computer in the Sphinx's hidden chamber, place 37
 * (`SceneMiniComputerGame`, 0x450e40): eight of the level's ten
 * landmarks, drawn at random each visit, to be put in the eight boxes in
 * their order, shown one at a time and paged through with the arrows.
 * *Test Data* locks the boxes right and empties the wrong ones; all
 * right sets variable 22 and goes back after Starry's line. The jar
 * plays its sound and goes back (`MiniComputer`'s six states, 0x452420
 * to 0x4525d0).
 */
class MiniComputerPlayer : public ScreenPlayer {
public:
    /**
     * @param firstVisit Whether the save's scenes seen don't yet have
     *                   place 37, which the game then sets (0x451762).
     * @param pictureOf The pictures, to centre the landmark shown.
     * @param seed Draws the landmarks and picks the lines.
     */
    Error open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit, const PictureOf &pictureOf,
               LineInfo lineInfo = {}, uint32_t seed = 0);
    std::optional<ResourceRef> background() const override { return _game.activity.background; }
    bool setsMusic() const override { return true; }
    std::optional<ResourceRef> music() const override { return _game.activity.music; }
    void advance(uint32_t ms) override;
    void escape() override;
    /** Whether the player plays now, the first line said. */
    bool playing() const { return _state == State::kPlaying || _state == State::kHolding; }
    /** The landmarks drawn, as rows of the level's ten, in the order drawn. */
    const std::vector<uint32_t> &landmarks() const { return _drawn; }
    /** Which of landmarks() each box holds, or -1. */
    const std::vector<int> &boxes() const { return _inBox; }
    /** Which of landmarks() is shown. */
    size_t shown() const { return _shown; }
    /** The place in the order of landmarks()'s `index`, 0 to 7: the box it belongs in. */
    uint32_t rankOf(size_t index) const { return _rank[index]; }

private:
    enum class State { kComingIn, kPlaying, kHolding, kSolved, kQuitting };

    void clicked(size_t index) override;
    bool drawsButton(size_t index) const override;
    std::vector<ScenePiece> shownOnly() const override;
    std::optional<uint32_t> cursorOverAll() const override;
    void enter(State state);
    void showLandmark();
    void put(size_t box);
    void testData();

    MiniComputer _game;
    ScenePlayer *_scene = nullptr;
    PictureOf _pictureOf;
    std::vector<uint32_t> _drawn;
    std::vector<uint32_t> _rank;
    std::vector<int> _inBox;     // by box: which of _drawn, or -1
    std::vector<int> _boxOf;     // by drawn: its box, or -1
    std::vector<bool> _locked;   // by box: right at a test, so taking no more clicks
    std::optional<size_t> _held; // of _drawn
    size_t _shown = 0;
    size_t _firstBox = 0; // the boxes' buttons, then the landmark shown's
    State _state = State::kComingIn;
    uint32_t _saying = 0;
    uint32_t _idle = 0; // till an idle line, in milliseconds
    std::mt19937 _random;
};

/**
 * The rug game at the rug booth, place 23 (`SceneRugBoothGame`,
 * 0x4584c0): two of each rug hang face down, at places given out at
 * random; the player turns two over, and a pair goes to the piles, one
 * rug to each, while two that differ turn back. All matched sets
 * variable 24 and goes back (`RugBoothGame`'s four states and each
 * rug's four, 0x459520, 0x458640). Every wait is the rugs' animations'.
 */
class RugGamePlayer : public ScreenPlayer {
public:
    /**
     * @param firstVisit Whether the save's scenes seen don't yet have
     *                   place 23, which picks Joseph's first line (0x458b52).
     * @param seed Gives out the places.
     */
    Error open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit, LineInfo lineInfo = {},
               uint32_t seed = 0);
    std::optional<ResourceRef> background() const override { return _game.activity.background; }
    bool setsMusic() const override { return true; }
    std::optional<ResourceRef> music() const override { return _game.activity.music; }
    void advance(uint32_t ms) override;
    void escape() override;
    /** Whether the player turns rugs now, the line on coming in said. */
    bool playing() const { return _state == State::kPlaying; }
    /** How many rugs there are: two for each of the level's. */
    size_t rugs() const { return _rugs.size(); }
    /** Rug `index`'s pair, as the level's rugs number them. */
    uint32_t pairOf(size_t index) const { return _game.rugs[_rugs[index].row].pair; }
    /** Rug `index`'s place, its point on the screen. */
    ScreenPoint placeOf(size_t index) const { return _rugs[index].at; }
    /** Whether rug `index` is matched, going to or on its pile. */
    bool matched(size_t index) const { return _rugs[index].state == RugState::kMatched; }

private:
    enum class State { kComingIn, kPlaying };
    enum class RugState { kDown, kTurning, kTurningBack, kMatched };
    struct OneRug {
        size_t row = 0;  // of the level's rugs
        size_t pile = 0; // which pile it goes to when matched
        ScreenPoint at;  // added to its animation's points
        uint16_t depth = 0;
        RugState state = RugState::kDown;
        std::unique_ptr<AnimationPlayer> player;
    };

    void clicked(size_t index) override;
    bool drawsButton(size_t index) const override;
    std::vector<ScenePiece> shownOnly() const override;
    bool stopped(const OneRug &rug) const;
    void turn(OneRug &rug, RugState state, uint16_t part);
    void showRugs();
    void win();

    RugGame _game;
    ScenePlayer *_scene = nullptr;
    std::vector<ScriptAnimation> _animations; // by the level's rugs
    std::vector<OneRug> _rugs;
    std::vector<std::pair<size_t, size_t>> _pending; // pairs turned over, acted on once both have stopped
    std::optional<size_t> _first;                    // the first of a pair turned
    std::vector<ScreenPoint> _pilesAt;
    std::vector<uint16_t> _pileDepths;
    size_t _firstRug = 0;
    State _state = State::kComingIn;
    uint32_t _saying = 0;
};

/**
 * The prize machine at the pizzeria, place 26 (`SceneRedemptionGame`,
 * 0x455f20): a coin, item 3, starts the light going round; *Stop* with
 * it on a corner whose window still holds a prize wins that prize.
 * With all four won the machine breaks down (`RedemptionGame`'s ten
 * states, 0x4570e0).
 */
class PrizeMachinePlayer : public ScreenPlayer {
public:
    /** @param seed Picks the sand prize, the lights' parts and their way round. */
    Error open(const ScriptFile &scripts, ScenePlayer &game, LineInfo lineInfo = {}, uint32_t seed = 0);
    std::optional<ResourceRef> background() const override { return _game.activity.background; }
    bool setsMusic() const override { return true; }
    std::optional<ResourceRef> music() const override { return _game.activity.music; }
    void advance(uint32_t ms) override;
    void escape() override;
    /** Whether the light goes round, waiting for *Stop*. */
    bool playing() const { return _state == State::kPlaying; }
    /** The corner the light is on, 0 to 3 from the top left clockwise, or 4 between them. */
    uint32_t lightAt() const { return _at; }
    /** Whether window `window`, 0 to 3 as lightAt() numbers them, still holds a prize. */
    bool holds(size_t window) const { return _windows[window].has_value(); }

private:
    enum class State {
        kInstructions,
        kNoCoin,
        kInsertCoin,
        kStarting,
        kPlaying,
        kMissed,
        kWon,
        kGettingPrize,
        kBreakingDown,
        kLeaving,
    };

    void clicked(size_t index) override;
    std::vector<ScenePiece> shownOnly() const override;
    void enter(State state);
    void update(uint32_t ms);
    void lights(uint16_t part);
    void showAttract();
    void coinIn();
    bool lightsWait() const;

    PrizeMachine _game;
    ScenePlayer *_scene = nullptr;
    std::mt19937 _random;
    ScriptAnimation _lightsAnimation;
    ScriptAnimation _signAnimation;
    std::array<ScriptAnimation, 4> _prizeAnimations;
    std::array<std::optional<MachinePrize>, 4> _windows; // the prizes not yet won, by corner
    std::unique_ptr<AnimationPlayer> _lights;
    std::unique_ptr<AnimationPlayer> _sign;
    std::unique_ptr<AnimationPlayer> _prize;
    bool _lightsOn = false;
    bool _signOn = false;
    bool _frozen = false;     // the light stopped by *Stop*, where it is
    bool _stopCovered = true; // a picture in front of *Stop* takes its clicks (0x456cbb)
    State _state = State::kNoCoin;
    State _afterPrize = State::kStarting;
    uint32_t _at = 4;
    uint32_t _saying = 0;
    uint32_t _idle = 0;
    size_t _slot = 0; // the coin slot's button
    size_t _stop = 0;
};

/**
 * The pulley puzzle at the dock, place 29 (`SceneBoatPuzzle`,
 * 0x446020): fish from the baskets go in the barrels till each
 * balances its counterweight. A barrel has three heights, lighter,
 * balanced and heavier, and moves between them by its animation's
 * parts; the rope lifts Ishmael a stage for each barrel balanced, and
 * all balanced, he climbs out (`BoatPuzzle`'s six states, 0x448820,
 * and each barrel's ten, 0x446a60).
 */
class PulleyPuzzlePlayer : public ScreenPlayer {
public:
    /**
     * @param pictureOf Gives the fish's sizes, which place them in the barrels.
     * @param seed Draws the set and Ishmael's idle lines.
     */
    Error open(const ScriptFile &scripts, ScenePlayer &game, PictureOf pictureOf, LineInfo lineInfo = {},
               uint32_t seed = 0);
    std::optional<ResourceRef> background() const override { return _game.activity.background; }
    bool setsMusic() const override { return true; }
    std::optional<ResourceRef> music() const override { return _game.activity.music; }
    void advance(uint32_t ms) override;
    void escape() override;
    /** Whether the player moves fish now, the line on coming in said. */
    bool playing() const { return _state == State::kPlaying; }
    /** The set drawn, and what it holds. */
    const PulleyPuzzle &puzzle() const { return _game; }
    /** Whether a fish is held, from basket `basket` of the puzzle's. */
    std::optional<size_t> holding() const;
    /** The fish in barrel `barrel`, by their baskets, bottom first. */
    std::vector<size_t> inBarrel(size_t barrel) const;
    /** Whether barrel `barrel` balances its counterweight and has stopped moving. */
    bool balanced(size_t barrel) const;
    /** The stage the rope is at: how many barrels it has risen for. */
    size_t ropeStage() const { return _stage; }

private:
    enum class State { kComingIn, kPlaying, kBalanced, kClimbing };
    // A barrel's states: 0 to 3 at rest, 4 to 9 moving to another (0x446c2c).
    enum class Hang { kLight, kHeavy, kBalanced, kMoving };
    struct Fish {
        size_t basket = 0;
        bool shown = true;
        ScreenPoint at;
        uint16_t depth = 0;
    };
    struct Barrel {
        std::unique_ptr<AnimationPlayer> player;
        std::vector<size_t> fish; // of _fish, bottom first
        float sum = 0;
        Hang hang = Hang::kLight;
        Hang after = Hang::kLight; // where it is moving to
    };

    void clickedOn(int x, int y, const PictureOf &pictureOf) override;
    void clicked(size_t index) override;
    std::vector<ScenePiece> shownOnly() const override;
    std::optional<uint32_t> cursorOverAll() const override;
    std::optional<ShownLayer> layer(const Barrel &barrel, uint16_t index) const;
    void placeInBasket(size_t basket, size_t fish);
    void stackBarrel(Barrel &barrel);
    void move(Barrel &barrel, Hang to, uint16_t part);
    void weighed(Barrel &barrel);
    void ishmael(uint16_t part);
    bool take(const PictureOf &pictureOf, int x, int y);
    bool put(const PictureOf &pictureOf, int x, int y);
    void runRope();
    void win();

    PulleyPuzzle _game;
    ScenePlayer *_scene = nullptr;
    PictureOf _pictureOf;
    std::mt19937 _random;
    ScriptAnimation _ropeAnimation;
    ScriptAnimation _ishmaelAnimation;
    std::vector<ScriptAnimation> _barrelAnimations;
    std::vector<Fish> _fish;
    std::vector<std::vector<size_t>> _baskets; // the fish in each, by _fish
    std::vector<Barrel> _barrels;
    std::unique_ptr<AnimationPlayer> _rope;
    std::unique_ptr<AnimationPlayer> _ishmael;
    std::optional<size_t> _held; // of _fish
    State _state = State::kComingIn;
    size_t _stage = 0;
    size_t _ropeTarget = 0;
    bool _ropeMoving = false;
    bool _ropeHoldsIshmael = true;
    ScreenPoint _ishmaelAt;
    bool _firstHint = true;
    uint32_t _putDown = 0; // fish put down, to every fifth
    uint32_t _idle = 0;
    uint32_t _saying = 0;
};

/**
 * The fruit stall's catching game, place 19 (`SceneFoodFight`,
 * 0x44bc40): Scooby walks after the pointer with a basket while two
 * crows take turns throwing fruit; each caught is a Scooby Snack. The
 * crows on the ropes fly off one by one, and with the last gone the
 * game ends. It has no states: a 20 ms tick runs it all (0x44d240).
 */
class FruitStallPlayer : public ScreenPlayer {
public:
    /** @param seed Draws the fruit's speeds. */
    Error open(const ScriptFile &scripts, ScenePlayer &game, LineInfo lineInfo = {}, uint32_t seed = 0);
    std::optional<ResourceRef> background() const override { return _game.background; }
    bool setsMusic() const override { return true; }
    std::optional<ResourceRef> music() const override { return _game.music; }
    void advance(uint32_t ms) override;
    void escape() override;
    /** The arrow over the top band, else none: Scooby follows the pointer (0x44ce33). */
    uint32_t cursorOffButtons(int x, int y) const override;
    /** Whether the crows fly, the opening line said or cut short. */
    bool playing() const { return _playing; }
    /** Scooby's point: his left edge, and his top. */
    ScreenPoint scooby() const { return {int16_t(_x), _game.scooby.look.at.y}; }
    /** The fruit in the air or splatting, by their points. */
    std::vector<ScreenPoint> fruit() const;
    /** How many of the crows on the ropes are left. */
    size_t timerCrows() const { return _timerCrows.size(); }

private:
    struct Fruit {
        size_t row = 0; // of the stall's fruit
        std::unique_ptr<AnimationPlayer> player;
        float x = 0;
        float y = 0;
        float rising = 0; // pixels a second
        int sideways = 0; // pixels a tick
        int direction = 1;
        float floor = 0;
        bool landed = false;
        bool done = false;
    };
    struct Crow {
        std::unique_ptr<AnimationPlayer> player;
        uint16_t flight = 0;
        uint16_t leaving = 0;
        int direction = 1;
        bool flying = false; // till the leaving part's end
    };
    struct TimerCrow {
        PlacedAnimation at;
        std::unique_ptr<AnimationPlayer> player;
        bool flown = false;
        bool gone = false;
    };

    void clicked(size_t index) override;
    std::vector<ScenePiece> shownOnly() const override;
    void tick(uint32_t ms);
    void moveScooby(uint32_t ms);
    void throwFruit(const Crow &crow);
    void start();
    void caught();
    void timer();

    FruitStall _game;
    ScenePlayer *_scene = nullptr;
    std::mt19937 _random;
    ScriptAnimation _scoobyAnimation;
    std::vector<ScriptAnimation> _fruitAnimations;
    ScriptAnimation _crowAnimation;
    ScriptAnimation _timerAnimation;
    std::unique_ptr<AnimationPlayer> _scooby;
    std::vector<Fruit> _fruit;
    std::array<Crow, 2> _crows;
    std::vector<TimerCrow> _timerCrows;
    bool _playing = false;
    int _x = 0;
    int _direction = 0;
    int _walk = 0; // pixels still to walk this way
    size_t _nextFruit = 0;
    size_t _nextCrow = 0;
    size_t _nextLine = 0;
    size_t _nextSound = 0;
    uint32_t _sinceFlight = 0;
    uint32_t _sinceTimer = 0;
    uint32_t _sinceTick = 0;
    uint32_t _saying = 0;
    uint32_t _sounding = 0;
};

/**
 * The main menu, place 8 (`MainMenuScene`, 0x450bb0): Play goes back
 * to the place in variable 2, Quit to the Quit screen, New Mystery to
 * Sign In, and Sound to the Sound screen (0x450af0). The pointer coming
 * over New Mystery or Sound says its line.
 */
class MainMenuPlayer : public ScreenPlayer {
public:
    Error open(const ScriptFile &scripts, const ScenePlayer &game, LineInfo lineInfo = {});
    void advance(uint32_t /*ms*/) override {}
    std::optional<ResourceRef> background() const override { return _menu.background; }

private:
    void clicked(size_t index) override;
    void over(int index) override;

    MenuScreen _menu;
    const ScenePlayer *_game = nullptr;
};

/**
 * The level screen, place 3 (`LevelScene`, 0x44e330): a click on a
 * level puts it in variable 3, sets up the mystery as setUpMystery()
 * does, has the save written, and goes to the camp, place 12, whose
 * first arrival plays the opening film (0x44e270, 0x403f70). The pointer
 * coming over a level says its name.
 */
class LevelPlayer : public ScreenPlayer {
public:
    /**
     * @param culprit The culprit `Scooby.ini` names, if it does.
     * @param seed The mystery's draws.
     */
    Error open(const ScriptFile &scripts, ScenePlayer &game, LineInfo lineInfo = {},
               std::optional<uint32_t> culprit = std::nullopt, uint32_t seed = 0);
    void advance(uint32_t /*ms*/) override {}
    std::optional<ResourceRef> background() const override { return _menu.background; }

private:
    void clicked(size_t index) override;
    void over(int index) override;

    MenuScreen _menu;
    ScenePlayer *_game = nullptr;
    std::vector<Clue> _clues; // none if the board can't be read
    std::optional<uint32_t> _culprit;
    uint32_t _seed = 0;
};

/**
 * The Sound screen, place 9 (`SoundScene`, 0x45a840): three sliders
 * for variables 4 to 6, the music's, the dialog's and the effects'
 * volumes, from 0 to 1024, and the jar, back to the main menu.
 */
class SoundPlayer : public ScreenPlayer {
public:
    Error open(const ScriptFile &scripts, ScenePlayer &game, PictureOf pictureOf, LineInfo lineInfo = {});
    void advance(uint32_t /*ms*/) override {}
    std::optional<ResourceRef> background() const override { return _screen.background; }
    /** Slider `slider`'s knob: its left edge's x. */
    int knobAt(size_t slider) const;

private:
    void clicked(size_t index) override;
    void clickedOn(int x, int y, const PictureOf &pictureOf) override;
    void movedTo(int x, int y, const PictureOf &pictureOf) override;
    void releasedAt(int x, int y, const PictureOf &pictureOf) override;
    std::vector<ScenePiece> shownOnly() const override;
    bool onKnob(size_t slider, int x, int y, const PictureOf &pictureOf) const;
    // The value of slider `slider` with its knob at `x`.
    int valueAt(size_t slider, int x) const;
    // What a slider does as its value is set: the music's as its knob moves, the others' as it is let go.
    void setValue(size_t slider, int value);

    SoundScreen _screen;
    ScenePlayer *_game = nullptr;
    PictureOf _pictureOf;
    std::optional<size_t> _sliding; // the slider whose knob was pressed, till let go on it (0x4412b0)
    int _grip = 0;                  // the knob's x less the pointer's, as it was pressed (0x4333e0)
    int _knobX = 0;                 // the knob's x while it slides
};

/**
 * The Quit screen, place 4 (`QuitScene`, 0x455a60): Scooby asks, his
 * look following the pointer over Yes and No. Yes has him say goodbye,
 * and the game writes the save and ends; No has him say so, and the
 * game goes back to the place it came from (0x455920).
 */
class QuitPlayer : public ScreenPlayer {
public:
    Error open(const ScriptFile &scripts, LineInfo lineInfo = {});
    void advance(uint32_t ms) override;
    std::optional<ResourceRef> background() const override { return _screen.background; }
    /** Scooby's part playing. */
    uint16_t mark() const { return _scooby->mark(); }

private:
    void clicked(size_t index) override;
    void over(int index) override;
    std::vector<ScenePiece> shownOnly() const override;

    QuitScreen _screen;
    ScriptAnimation _animation;
    std::unique_ptr<AnimationPlayer> _scooby;
    std::optional<bool> _answer; // Yes or No, once clicked
};

/** A saved player, as the Sign In screen's scroll lists them. */
struct SavedPlayer {
    std::string name;
    uint32_t place = 0; // their save's variable 2, where they go back to
};

/**
 * The Sign In screen, place 5 (`SignInScene`, 0x44e870): a name typed
 * on the letters' buttons, or a saved player chosen on the scroll, and
 * Play, which goes on with the save of that name, or makes one and goes
 * to the level screen (0x44ee70). Idle, the screen says one of its
 * prompts (0x44fd10).
 */
class SignInPlayer : public ScreenPlayer {
public:
    /**
     * @param firstOfRun Whether this is the run's first Sign In, which alone starts its music (0x44e9dc).
     */
    Error open(const ScriptFile &scripts, std::vector<SavedPlayer> saved, bool firstOfRun, PictureOf pictureOf,
               LineInfo lineInfo = {}, uint32_t seed = 0);
    void advance(uint32_t ms) override;
    /** Escape ends the wait for Play's or Quit's line (0x43fe80). */
    void escape() override { (void)waitToLeave(UINT32_MAX); }
    std::optional<ResourceRef> background() const override { return _screen.background; }
    bool setsMusic() const override { return _firstOfRun; }
    std::optional<ResourceRef> music() const override { return _screen.music; }
    /** The name typed, as its characters. */
    std::string name() const;
    /** The saved player chosen, of those given, or -1. */
    int chosen() const { return _chosen < 0 ? -1 : _top + _chosen; }

private:
    void clicked(size_t index) override;
    void clickedOn(int x, int y, const PictureOf &pictureOf) override;
    std::vector<ScenePiece> shownOnly() const override;
    void type(uint32_t letter);
    void play();
    void choose(int row);
    void showArrows();
    void sayLine(const std::optional<ResourceRef> &line);
    std::vector<uint32_t> lettersOf(const std::string &name) const;
    void write(const TextDisplay &text, const std::vector<std::pair<uint32_t, ResourceRef>> &font,
               const std::vector<uint32_t> &letters, std::vector<ScenePiece> &out) const;

    SignInScreen _screen;
    std::vector<SavedPlayer> _saved;
    bool _firstOfRun = false;
    PictureOf _pictureOf;
    std::mt19937 _random;
    std::vector<uint32_t> _name; // by the letters' numbers
    int _top = 0;                // the first saved player the scroll shows
    int _chosen = -1;            // the scroll's row chosen, or -1
    uint32_t _idleLeft = 0;
    uint32_t _lineLeft = 0;
    uint32_t _sincePress = UINT32_MAX; // since the last press on the scroll, for a double click
    ScreenPoint _pressedAt;
};

} // namespace reluva::scoobydoo
