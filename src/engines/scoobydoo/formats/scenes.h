// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/scripts.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::scoobydoo {

/** The cursors things are shown with, by number (`theGameCursors`). */
///@{
constexpr uint32_t kNoCursor = 3;       // none at all: while a sequence plays (0x43ef90, 0x43cb30, 0x4202da)
constexpr uint32_t kArrowCursor = 100;  // over the background (0x43565c)
constexpr uint32_t kPawCursor = 159;    // over what can be clicked and the characters (0x431b83, 0x42f2fd)
constexpr uint32_t kSnackCursor = 150;  // while a Scooby Snack is held, over anything (0x43fa5f)
constexpr uint32_t kHelpCursor = 160;   // in help mode, over what has help (0x4343ac)
constexpr uint32_t kNoHelpCursor = 101; // in help mode, over the rest
/** Item 0's, with each item's the next: half a scarab 138 to the stone 149 (0x43eea4). */
constexpr uint32_t kFirstItemCursor = 138;
///@}

/** A picture a still of a scene draws, and where. */
struct ScenePiece {
    ResourceRef picture;
    int x = 0; // its top left corner on the 640 by 480 screen
    int y = 0;
    /** Its depth, as the scene's record gives it: the deeper, the further in front. */
    uint16_t depth = 0;
    std::string from; // the entry that puts it there: a picture object, a clickable's animation, a character
    int actor = -1;   // the layout's actor it is part of, or -1
};

/** A scene as it stands before anything moves: its background, and the pictures over it. */
struct SceneStill {
    ResourceRef background;
    std::vector<ScenePiece> pieces; // in the order they're drawn: by depth, then as the scene lists them
};

/** One of a character's mouths: its picture, shown while the line's lip value is below `below`. */
struct LipShape {
    ResourceRef picture;
    uint8_t below = 0;
};

/**
 * One thing a scene puts over its background: a picture that stays put,
 * or an animation playing a part from a point.
 */
struct SceneActor {
    int animation = -1;  // the animation's entry, or -1 for a picture
    uint16_t mark = 0;   // the part it starts at: 0 for its first frame
    ResourceRef picture; // for a picture
    int x = 0;           // a picture's top left corner, or the point an animation's layers are from
    int y = 0;
    uint16_t depth = 0;
    bool character = false;          // a character, standing; else a picture, or what can be clicked
    uint16_t person = 0;             // a character's number: 1 Scooby, 2 Fred, 3 Daphne, 4 Shaggy, 5 Velma, ...
    uint32_t number = 0;             // a picture's or an animating object's number, as a sequence names it
    bool numbered = false;           // whether it is one of those, which sequences can show, hide and play
    bool clickable = false;          // what can be clicked (kind 8), its number in `number`
    uint16_t clickParts = 0;         // what can be clicked: its parts a click plays in turn, from 2
    uint32_t cursor = kArrowCursor;  // shown over it
    std::optional<ResourceRef> help; // what Scrappy says of it in help mode: a character's or a picture's
    /** A character's lines when clicked with no rule to take it, in turn, each with the part played saying it. */
    std::vector<std::pair<uint16_t, ResourceRef>> clickLines;
    /** A character's mouths while they speak, quietest first; the last for any value past them. */
    std::vector<LipShape> lips;
    int lipsLayer = -1;     // the layer of their animation the mouth is shown in
    uint32_t lipsEvery = 0; // in milliseconds: how often the mouth may change
    std::string from;       // the entry that puts it there
};

/** A line one of the characters may say while the scene waits for the player: who, and the sound. */
struct IdleLine {
    uint16_t person = 0;
    ResourceRef line; // the sound and its file
};

/** One of a scene's sequences, by the number its sets give it. */
struct NumberedSequence {
    uint32_t number = 0;
    int entry = -1; // the Sequence's entry
};

/** One of a scene's exits: the place it leads to, and the box that is clicked. */
struct SceneExit {
    uint32_t place = 0;
    int left = 0; // the box, right and bottom outside it
    int top = 0;
    int right = 0;
    int bottom = 0;
    uint16_t depth = 0; // as the actors'
    uint32_t cursor = 0;
    std::optional<ResourceRef> help; // what Scrappy says of it in help mode
};

/** A sequence a scene plays on coming in from a place, or going out to one. */
struct PlaceSequence {
    uint32_t place = 0;  // as an exit and byte 123 of a save number it
    uint32_t number = 0; // the sequence's, in the scene's sets
};

/** A picture or animating object's number, and a sequence a click on it may play (`ObjectAndSequence`). */
struct ObjectSequence {
    uint32_t object = 0;
    uint32_t number = 0; // the sequence's, in the scene's sets
};

/** A place a scene is entered from or left for the first time, and the flag that says it has been. */
struct PlaceFlag {
    uint32_t place = 0;
    uint32_t flag = 0;
};

/** One pair of a `LogicStatement`: a kind (systems/scripts.md, Logic statements) and its value. */
struct LogicTerm {
    uint16_t kind = 0;
    uint32_t value = 0;
};

/** A rule for what plays when something happens: conditions, then the sequence to play. */
struct LogicStatement {
    std::string name;
    std::vector<LogicTerm> terms;
};

/** A point on the 640 by 480 screen. */
struct ScreenPoint {
    int x = 0;
    int y = 0;
};

/**
 * The toolbar along the bottom of a scene (`ToolbarScene`), its points
 * on the screen: its buttons, its four item slots, the Scooby Snacks
 * count, the diary, and its animations
 * (docs/engines/scoobydoo/games/jinx/systems/scripts.md, The toolbar).
 */
struct Toolbar {
    ScreenPoint corner;                 // the top left corner its records' points are from (kind 0)
    int downX = 0;                      // how far across it is moved to be down, where only the van shows
    int step = 0;                       // how far it slides each step, in pixels
    uint32_t stepEvery = 0;             // in milliseconds
    std::optional<ScenePiece> mainMenu; // the button's picture
    std::optional<ScenePiece> suspectsAndClues;
    ResourceRef emptySlot;              // a slot's picture with no item in it
    ResourceRef fullSlot;               // and with one, under the item's
    std::array<ScreenPoint, 4> slots{}; // the first item held goes in the first
    uint16_t slotDepth = 0;
    uint16_t itemDepth = 0;
    std::map<uint32_t, ResourceRef> items; // each item's picture, by its number
    std::vector<ResourceRef> digits;       // 0 to 9
    ScreenPoint count;                     // the count's middle and top, from the Snack box's point
    std::optional<ScenePiece> diary;       // shown once flag 4 is set
    std::vector<SceneActor> animations;    // the Mystery Machine, the Snack box, then Scrappy, a character
    int snackBox = -1;                     // of the animations, or -1
    int van = -1;
};

/** What a scene's records put on the screen, before anything moves, and what it plays while it waits. */
struct SceneLayout {
    ResourceRef background;
    std::optional<ResourceRef> music;            // played looping as the scene is made, or none to stop it (kind 1)
    std::vector<SceneActor> actors;              // in the order the scene lists them
    std::vector<SceneExit> exits;                // kind 2
    std::vector<IdleLine> idleLines;             // the scene's own (kind 16)
    std::vector<IdleLine> gangIdleLines;         // the gang's, shared with other places (kind 14)
    std::vector<IdleLine> wrongItemLines;        // said in turn when an item is used where it does nothing (kind 12)
    std::vector<uint32_t> idleSequences;         // the scene's own, by number (kind 17)
    std::vector<uint32_t> gangIdleSequences;     // the gang's (kind 15)
    std::vector<NumberedSequence> sequences;     // from all its sets (kind 23)
    std::vector<PlaceSequence> entrances;        // by where from (kind 4)
    std::vector<PlaceSequence> departures;       // by where to (kind 5)
    std::vector<PlaceFlag> firstEntrances;       // kind 21
    std::vector<PlaceFlag> firstDepartures;      // kind 22
    std::vector<ObjectSequence> objectSequences; // played at random when no rule takes a click on the object (kind 18)
    std::vector<LogicStatement> logic;           // tried on entering, clicking and using an item (kind 19)
    std::vector<LogicStatement> startup;         // all tried on entering (kind 20)
    std::optional<uint32_t> firstArrival;        // the sequence played on the first visit ever, by number (kind 6)
    std::optional<uint32_t> fright; // may play in place of a click on what can be clicked, by number (kind 7)
    std::optional<Toolbar> toolbar; // kind 9; the activity screens have none
};

/**
 * One of the game's mouse pointers (`Cursor`): the number things name it
 * by, and its pictures, shown in turn.
 */
struct GameCursor {
    uint32_t number = 0;
    int hotX = 0; // the point in its pictures put at the mouse's (0x425a56)
    int hotY = 0;
    uint32_t every = 0; // in milliseconds: how long each picture shows; 0 for one that stays
    std::vector<ResourceRef> pictures;
    /// Played as the cursor comes up, stopped as it goes (0x445d90, 0x445e80): only the help cursor has one.
    std::optional<ResourceRef> sound;
};

/** How likely a fright is to play as what can be clicked is clicked, in percent, at *Spooky*, *Spookier* and *Spooktacular*. */
using FrightChances = std::array<uint32_t, 3>;

/** The part of a character's animation that has them standing still. */
constexpr uint16_t kStandingMark = 2;
/**
 * The parts a character plays now and then while standing: each ends on
 * its own, where the parts after them loop.
 */
constexpr uint16_t kFirstIdleMark = 3;
constexpr uint16_t kLastIdleMark = 5;
/** The part a speaker plays through their line (0x440575): it shows their mouth's layer. */
constexpr uint16_t kTalkingMark = 6;
/** The part what can be clicked starts on; its clicks play the parts after (0x431d30, 0x431cf0). */
constexpr uint16_t kClickableStillMark = 1;

/**
 * The layers an animation shows at the first frame of the part starting
 * at `mark` that shows anything: each layer's picture and point. A mark
 * of 0 is the animation's first frame. The points are as the animation
 * gives them, so a character's are from their own point.
 * @return An error if no frame has that mark.
 */
Error animationStill(const ScriptAnimation &animation, uint16_t mark, std::vector<ScenePiece> &out);

/**
 * Reads what a scene puts on the screen from the scripts: entry `index` is a
 * `CommonInteractionScene`, or a scene that names one first, as a
 * `GenericScene` and the camp's `GameCenterScene` do. Its background (kind 0), its
 * pictures that come and go (kind 10), what can be clicked at its first
 * part (kind 8), and the characters standing (kind 3), all of them,
 * whether or not the game would show them at that moment
 * (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Drawing a scene);
 * its idle lines and sequences (kinds 14 to 17), its wrong-item lines (kind 12), its sequences' numbers
 * (kind 23), its entrance and exit sequences by place and the places
 * first come from and gone to (kinds 4, 5, 21 and 22), its
 * first-arrival and fright sequences (kinds 6 and 7), its logic
 * statements (kinds 19 and 20), and its toolbar (kind 9).
 */
Error readSceneLayout(const ScriptFile &scripts, size_t index, SceneLayout &out);
/**
 * Reads the game's cursors from `theGameCursors`, in the order it lists
 * them. Those numbered below 151 stay on their first picture, whatever
 * their records say (0x43d2a9).
 */
Error readCursors(const ScriptFile &scripts, std::vector<GameCursor> &out);
/**
 * Reads what Scrappy says when the Snack box is clicked with no Snacks:
 * `theScrappyNoScoobySnackSoundPool`, which `theCommonApplicationData`'s
 * first number names (0x43c7f8).
 */
Error readNoSnackLines(const ScriptFile &scripts, std::vector<ResourceRef> &out);
/** Reads the frights' chances from `theCommonApplicationData`, its second to fourth numbers (0x43c830). */
Error readFrightChances(const ScriptFile &scripts, FrightChances &out);
/** Reads the sound the toolbar's main menu button plays, `theCommonApplicationData`'s fifth number (0x43e9e6). */
Error readMainMenuSound(const ScriptFile &scripts, std::optional<ResourceRef> &out);

/** One step of a `Sequence`: an operation and its numbers (systems/scripts.md, Sequences). */
struct SequenceStep {
    uint16_t op = 0;
    uint16_t value = 0; // its first number
    uint16_t extra = 0; // its second, as a line's or a film's file
    uint32_t entry = 0; // the first two as one, for a step that names an entry
};

/** The steps of `Sequence` entry `index`. */
Error readSequence(const ScriptFile &scripts, size_t index, std::vector<SequenceStep> &out);

/** A scene's layout drawn as a still, each animation at the first frame of its part that shows anything. */
Error readSceneStill(const ScriptFile &scripts, size_t index, SceneStill &out);

/**
 * A `ThreeStateButton`: a button of a screen that isn't a place, as the
 * board's and the diary's. Its pictures are shown as the pointer is off it,
 * over it, and holding it down (0x43871e, 0x431d30, 0x4346d0).
 */
struct ScreenButton {
    uint32_t id = 0;
    uint16_t depth = 0;
    int x = 0;
    int y = 0;
    std::optional<ResourceRef> normal; // none for a slot the screen fills
    std::optional<ResourceRef> hover;
    std::optional<ResourceRef> pressed;
    uint32_t cursor = kArrowCursor;
    // Takes clicks over its picture's whole box, not only where it
    // shows, as the mini computer's boxes do (0x4512f0).
    bool wholeBox = false;
    // With no picture, the box from x, y it takes clicks in, as the
    // prize machine's coin slot (0x433720); 0 by 0 is the whole screen.
    int width = 0;
    int height = 0;
};

/** A suspect on the Suspects and Clues board (`SuspectInformation`). */
struct Suspect {
    uint32_t number = 0; // as variable 8 names them at the finale
    uint32_t button = 0; // their poster's, on the board
    std::optional<ResourceRef> line;
};

/** A clue (`ClueInformation`), as the board shows it once found. */
struct Clue {
    uint32_t id = 0; // as variables 9 to 14 name it
    uint32_t suspect = 0;
    std::optional<ResourceRef> normal;
    std::optional<ResourceRef> hover;
    std::optional<ResourceRef> pressed;
    ScenePiece text; // what it says, shown on the scroll while the pointer is over it
    std::optional<ResourceRef> line;
    uint32_t levels = 0; // 0 any level, 1 only Spooky, 2 only above it (0x4015f1)
};

/**
 * The Suspects and Clues board (`theSuspectsAndCluesScene`, place 10),
 * its suspects (`theSuspects`) and its clues (`theClues`)
 * (docs/engines/scoobydoo/games/jinx/systems/screens.md).
 */
struct SuspectsAndClues {
    ResourceRef background;
    std::optional<ResourceRef> enterLine;  // said on coming in (0x45e427)
    std::optional<ResourceRef> finaleLine; // said in its place once flag 72 is set (0x45e2c4)
    std::vector<ScreenButton> buttons;     // 0 the jar, 1 to 5 the posters, 6 to 11 the clues' slots
    std::vector<ResourceRef> idleLines;    // said in turn while nothing is clicked
    std::vector<ResourceRef> finalIdleLines;
    uint32_t idleEvery = 0; // in milliseconds
    std::vector<Suspect> suspects;
    std::vector<Clue> clues;
};

/** Reads the Suspects and Clues board, its suspects and its clues. */
Error readSuspectsAndClues(const ScriptFile &scripts, SuspectsAndClues &out);

/**
 * The diary (`theDiaryScene`, place 11): a book, an animation with a part
 * for each spread of its pages, and its buttons
 * (docs/engines/scoobydoo/games/jinx/systems/screens.md).
 */
struct Diary {
    std::vector<ScreenButton> buttons; // 0 the rest of the screen, which closes it; 1 the pages' edge, which turns them
    int animation = -1;                // the book's, by entry
    int x = 0;                         // where its points are from
    int y = 0;
    uint16_t depth = 0;
    std::vector<uint16_t> pages; // each spread's part, by mark, in the order they're turned to
};

/** Reads the diary. */
Error readDiary(const ScriptFile &scripts, Diary &out);

/** The large map (`theMapScene`, place 38): one of five pictures, and its button. */
struct LargeMap {
    std::array<ScenePiece, 5> maps{}; // by variable 15
    std::vector<ScreenButton> buttons;
};

/** Reads the large map. */
Error readLargeMap(const ScriptFile &scripts, LargeMap &out);

/**
 * What the puzzles' scenes share (`ActivityScene`, 0x439010): a
 * background, music, buttons, and the place a puzzle goes back to.
 */
struct ActivityScene {
    ResourceRef background;            // kind 1
    std::optional<ResourceRef> music;  // kind 2; none stops what plays (0x439104)
    std::vector<ScreenButton> buttons; // kind 0
    uint32_t backTo = 0;               // kind 3, the place left for (0x43fe26)
};

/** One of the Sphinx door's groups of symbols (`SphinxDoorPuzzleHieroglyph`, 0x45b440). */
struct Hieroglyph {
    uint32_t number = 0; // what the stone's order is compared with (0x45c504)
    ResourceRef normal;
    ResourceRef pressed;
    ResourceRef hover;
    ResourceRef onStone; // its picture on the Rosetta stone (0x45b1b6)
    int entry = -1;      // its own, as the save names those drawn
};

/**
 * The Sphinx's door (`theSphinxDoorPuzzleScene`, place 32, 0x45b5b0), at
 * one level: ten groups of symbols to draw from, the wall's places for
 * those drawn, the Rosetta stone, and the puzzle's sounds and lines.
 */
struct DoorPuzzle {
    ActivityScene activity;
    std::vector<Hieroglyph> hieroglyphs; // the level's ten
    std::vector<ScreenPoint> places;     // on the wall, one for each drawn
    uint32_t stoneShows = 0;             // how many are drawn: 3, 4 or 5
    std::vector<ScreenPoint> stoneOffsets;
    ScreenPoint stone;
    std::optional<ResourceRef> right; // the sounds of a right press, a wrong one, and coming over a group
    std::optional<ResourceRef> wrong;
    std::optional<ResourceRef> rollover;
    std::optional<ResourceRef> firstLine; // said on coming in, then the second
    std::optional<ResourceRef> secondLine;
    std::vector<ResourceRef> wrongLines;
};

/** Reads the Sphinx's door at level `level`, 0 to 2, as variable 3 is (0x45b6a1). */
Error readDoorPuzzle(const ScriptFile &scripts, uint32_t level, DoorPuzzle &out);

/** A bottle at the soda fountain (`PizzeriaFountainBottle`, 0x454010). */
struct FountainBottle {
    uint32_t number = 0; // 0 to 5 from the left, as the tune names it
    int animation = -1;  // its entry, or -1 if it names none
    std::optional<ResourceRef> note;
};

/**
 * The bottle game at the pizzeria's soda fountain
 * (`thePizzeriaFountainScene`, place 25, 0x454280), at one level: six
 * bottles, the tune to play back on them and its sound, and the lines.
 */
struct BottleGame {
    ActivityScene activity;
    std::vector<FountainBottle> bottles;
    std::vector<uint32_t> tune;           // bottles' numbers, in order
    std::optional<ResourceRef> song;      // the whole tune, played before it is struck
    std::optional<ResourceRef> firstLine; // said on the first visit only
    std::optional<ResourceRef> wrongLine;
    std::optional<ResourceRef> winLine;
    std::vector<ResourceRef> leaveLines; // one said on clicking the way out
};

/** Reads the bottle game at level `level`, 0 to 2, as variable 3 is (0x454324). */
Error readBottleGame(const ScriptFile &scripts, uint32_t level, BottleGame &out);

/** A landmark on the mini computer (`MiniComputerGameLandmark`, 0x451925). */
struct Landmark {
    ResourceRef large;   // shown on the screen, centred on its point
    ResourceRef small;   // in a box
    uint32_t cursor = 0; // while it is held, 108 to 137
    uint32_t rank = 0;   // its place in the order, among the level's ten
};

/** One of the mini computer's eight boxes (`MiniComputerGameSlot`, 0x450fb0). */
struct LandmarkBox {
    ScreenPoint at;          // where a landmark's small picture goes
    ScreenPoint highlightAt; // where its highlight shows, and its area for clicks
};

/**
 * The mini computer in the Sphinx's hidden chamber
 * (`theMiniComputerGameScene`, place 37, 0x4515e0), at one level: the
 * level's ten landmarks, the arrows and *Test Data*, the eight boxes,
 * and the lines and sounds.
 */
struct MiniComputer {
    ActivityScene activity;
    ScreenPoint centre; // of the landmark shown
    std::vector<Landmark> landmarks;
    std::vector<ScreenButton> gameButtons; // the arrows, 9 and 10, and Test Data, 11
    std::vector<LandmarkBox> boxes;
    std::optional<ResourceRef> highlight;
    std::optional<ResourceRef> firstLine; // on the first visit
    std::vector<ResourceRef> idleLines;
    std::vector<ResourceRef> wrongLines; // one after a test that fails
    std::optional<ResourceRef> solvedLine;
    std::optional<ResourceRef> pickUp; // the sounds, as their names say
    std::optional<ResourceRef> putDown;
    std::optional<ResourceRef> left;
    std::optional<ResourceRef> right;
    std::optional<ResourceRef> test;
    std::optional<ResourceRef> quit;
};

/** Reads the mini computer at level `level`, 0 to 2, as variable 3 is (0x4517a2). */
Error readMiniComputer(const ScriptFile &scripts, uint32_t level, MiniComputer &out);

/** A pair of rugs in the rug game (`RugBoothGameRug`, 0x458640): two are made of each. */
struct Rug {
    uint32_t pair = 0;  // two turned over match when theirs are equal
    int animation = -1; // its entry, or -1 if it names none
};

/** A pile matched rugs go to (`RugBoothGameStack`), one for each rug of a pair. */
struct RugPile {
    uint16_t part = 0; // the rug's part going there, 154 or 155
    ScreenPoint step;  // taken from the pile's point after each rug lands
};

/**
 * The rug game at the rug booth (`theRugBoothGameScene`, place 23,
 * 0x458af0), at one level: the ropes, the rugs, their places and the
 * two piles.
 */
struct RugGame {
    ActivityScene activity;
    std::vector<RugPile> piles;
    std::optional<ResourceRef> ropes;
    ScreenPoint ropesAt;
    std::vector<Rug> rugs;
    std::vector<ScreenPoint> places; // two for each rug, given out at random
};

/** Reads the rug game at level `level`, 0 to 2, as variable 3 is (0x458b72). */
Error readRugGame(const ScriptFile &scripts, uint32_t level, RugGame &out);

/** A prize in the prize machine (`RedemptionGamePrize`, 0x4560a0). */
struct MachinePrize {
    uint32_t kind = 0; // what winning it does: 0 six Scooby Snacks, 3 the scarab's flag 84
    ResourceRef picture;
    ScreenPoint at;
    int animation = -1; // played as it is won, or -1 if it names none
};

/**
 * The prize machine at the pizzeria (`theRedemptionGameScene`, place
 * 26, 0x4560a0), with its lights for one level.
 */
struct PrizeMachine {
    ActivityScene activity;
    MachinePrize scarab;     // top left, flag 80
    MachinePrize burger;     // top right, flag 81
    MachinePrize snacks;     // bottom left, flag 83
    MachinePrize sandburger; // bottom right with the statue, flag 82
    MachinePrize statue;
    std::vector<uint16_t> demos; // the lights' parts played while nobody plays
    uint16_t starting = 0;       // the lights' parts: flashing as a game starts,
    uint16_t anticlockwise = 0;  // going round each way,
    uint16_t clockwise = 0;
    uint16_t won = 0;        // flashing for a prize,
    uint16_t brokenDown = 0; // and the last, all four won
    int lights = -1;
    ScreenPoint slotFrom; // the coin slot's box
    ScreenPoint slotTo;
    uint16_t coinBlinks = 0; // the coin sign's parts
    uint16_t coinIn = 0;
    int coinSign = -1;
    std::optional<ResourceRef> noCoin; // Shaggy, the slot clicked with no coin
    std::optional<ResourceRef> instructions;
    std::optional<ResourceRef> coinDrop;
    std::optional<ResourceRef> stopHit;
    std::optional<ResourceRef> lose;
};

/** Reads the prize machine with its lights at level `level`, 0 to 2, as variable 3 is (0x456990). */
Error readPrizeMachine(const ScriptFile &scripts, uint32_t level, PrizeMachine &out);

/** A kind of fish in the pulley puzzle (`BoatPuzzleFish`, 0x446260). */
struct PulleyFish {
    ResourceRef picture;
    uint32_t cursor = 0; // while it is held
    float weight = 0;    // in pounds
    std::optional<ResourceRef> taken;
    std::optional<ResourceRef> putDown;
};

/** A basket of fish of one weight (`BoatPuzzlePileOfFish`, 0x4463d0). */
struct FishBasket {
    float weight = 0;  // a fish dropped on it goes back only with this weight
    ScreenPoint first; // where the first fish is drawn
    ScreenPoint step;  // from one fish to the next
    PulleyFish fish;
    ResourceRef picture; // at depth 400
    ScreenPoint at;
    ResourceRef mask; // in front of the fish
    ScreenPoint maskAt;
    ResourceRef label; // its weight
    ScreenPoint labelAt;
    uint32_t count = 0; // how many fish it starts with, in the set drawn
};

/** A barrel on the pulleys (`BoatPuzzleBucket`, 0x446a60), with its counterweight. */
struct PulleyBarrel {
    int animation = -1;
    ScreenPoint firstFish; // from its layer 4's point: the bottom middle of the first fish
    ScreenPoint step;      // for each fish after
    ResourceRef label;     // the counterweight's, drawn at its layer 83
    float weight = 0;      // the counterweight's, in pounds
};

/**
 * The pulley puzzle at the dock (`theBoatPuzzleGameScene`, place 29,
 * 0x447f80), one set of one level: the fish to put in the barrels till
 * each balances its counterweight, Ishmael on his rope rising a stage
 * for each.
 */
struct PulleyPuzzle {
    ActivityScene activity;
    std::vector<FishBasket> baskets;
    std::vector<PulleyBarrel> barrels; // as many as the set's counterweights
    int rope = -1;
    std::vector<uint16_t> ropeUp; // the rope's parts by the stage it leaves, 65535 for none
    std::vector<uint16_t> ropeDown;
    ScreenPoint ishmaelBelow; // he hangs at the rope's layer 5 less this
    int ishmael = -1;
    ResourceRef ropeMask; // at depth 1101
    ScreenPoint ropeMaskAt;
    ResourceRef cloth; // at depth 1102
    ScreenPoint clothAt;
    std::optional<ResourceRef> firstLine;
};

/**
 * Reads the pulley puzzle at level `level`, 0 to 2, as variable 3 is
 * (0x448044), with set `set` of its three, which the game draws at
 * random (0x4480a7).
 */
Error readPulleyPuzzle(const ScriptFile &scripts, uint32_t level, uint32_t set, PulleyPuzzle &out);

/** An animation placed on the stage (`AnimationInstance`). */
struct PlacedAnimation {
    int animation = -1;
    ScreenPoint at; // added to its layers' points
    uint16_t depth = 0;
};

/**
 * Scooby or a fruit in the fruit stall's game (`PhysicsAnimationInstance`,
 * 0x44ad10): its animation, and the ranges its speeds are drawn from.
 */
struct Thrown {
    PlacedAnimation look;
    int32_t risingLeast = 0; // pixels a second, negative upward
    int32_t risingMost = 0;
    ScreenPoint boxFrom; // its box, from its point
    ScreenPoint boxTo;
    uint32_t sidewaysLeast = 0; // pixels a 20 ms tick
    uint32_t sidewaysMost = 0;
};

/**
 * The fruit stall's catching game (`theFoodFightScene`, place 19,
 * 0x44bc40), for one level: Scooby with his basket, the crows that
 * throw the fruit, and those on the ropes that time it.
 */
struct FruitStall {
    ResourceRef background;
    std::optional<ResourceRef> music;
    ScenePiece foreground; // over the fruit
    uint32_t backTo = 0;
    Thrown scooby;
    float speed = 0; // Scooby's, pixels a millisecond
    std::vector<Thrown> fruit;
    ScreenPoint throwRight; // where the left crow, flying right, throws from
    ScreenPoint throwLeft;
    PlacedAnimation leftCrow;
    PlacedAnimation rightCrow;
    std::vector<PlacedAnimation> timerCrows;
    uint32_t timerMs = 0; // between the timer crows' turns, at the level
    float gravity = 0;    // pixels a second a second
    uint32_t tickMs = 0;
    ScreenPoint basketFrom; // the basket's box, from Scooby's point
    ScreenPoint basketTo;
    std::vector<ResourceRef> digits; // the counter's, 0 to 9
    ScreenPoint tensAt;
    ScreenPoint unitsAt;
    uint32_t flightGapMs = 0; // the least time between two crows' flights, at the level
    std::vector<ResourceRef> catchLines;
    std::vector<ResourceRef> catchSounds;
    std::optional<ResourceRef> firstLine;
    std::vector<ScreenButton> buttons;
};

/** Reads the fruit stall's game at level `level`, 0 to 2, as variable 3 is (0x44c62c). */
Error readFruitStall(const ScriptFile &scripts, uint32_t level, FruitStall &out);

/**
 * A menu screen of buttons and lines said as the pointer comes over
 * them: the main menu (`theMainMenuScene`, place 8) and the level screen
 * (`theLevelScene`, place 3).
 */
struct MenuScreen {
    ResourceRef background;
    std::vector<ScreenButton> buttons;
    std::vector<std::pair<uint32_t, ResourceRef>> overLines; // by button id
};

/** Reads the main menu (0x450bb0). */
Error readMainMenu(const ScriptFile &scripts, MenuScreen &out);
/** Reads the level screen (0x44e330). */
Error readLevelScreen(const ScriptFile &scripts, MenuScreen &out);

/** One of the Sound screen's sliders (`Slider`, 0x433150). */
struct Slider {
    uint16_t depth = 0;
    int left = 0; // the track's ends, where the knob's picture is put
    int right = 0;
    int y = 0;
    ResourceRef knob;
    uint32_t cursor = kArrowCursor;
};

/** The Sound screen (`theSoundScene`, place 9). */
struct SoundScreen {
    ResourceRef background;
    std::optional<ResourceRef> effectsSound; // played as the effects' slider moves
    std::optional<ResourceRef> dialogLine;   // said as the dialog's moves
    std::vector<ScreenButton> buttons;
    std::array<Slider, 3> sliders{}; // the music's, the dialog's, the effects', for variables 4 to 6
};

/** Reads the Sound screen (0x45a840). */
Error readSoundScreen(const ScriptFile &scripts, SoundScreen &out);

/** The Quit screen (`theQuitScene`, place 4): Yes, No, and Scooby. */
struct QuitScreen {
    ResourceRef background;
    std::vector<ScreenButton> buttons;
    int animation = -1;  // Scooby's, an entry
    uint32_t exitTo = 0; // the place Yes goes to, 50, which ends the program
};

/** Reads the Quit screen (0x455a60). */
Error readQuitScreen(const ScriptFile &scripts, QuitScreen &out);

/** A line of text drawn in a font of a picture a letter (`TextDisplay`). */
struct TextDisplay {
    uint16_t depth = 0;
    int x = 0;
    int y = 0;
    std::vector<std::pair<uint32_t, ResourceRef>> font; // by the letter's number
};

/** One of the scroll's rows of saved players (`SelectableTextDisplay`). */
struct ScrollRow {
    TextDisplay text;
    std::vector<std::pair<uint32_t, ResourceRef>> highlightFont; // while the row is chosen
    ResourceRef highlight;                                       // the bar behind a chosen row
    ScreenPoint highlightAt;
};

/** The Sign In screen (`theSignInScene`, place 5). */
struct SignInScreen {
    ResourceRef background;
    std::optional<ResourceRef> music;
    std::vector<ScreenButton> buttons;
    TextDisplay name;
    std::vector<ScrollRow> rows;
    std::vector<std::pair<char, uint32_t>> letters; // a character, and its letter's number and button
    std::optional<ResourceRef> clickSound;
    std::optional<ResourceRef> introLine;
    std::optional<ResourceRef> namePromptLine;
    std::optional<ResourceRef> donePromptLine;
    std::optional<ResourceRef> savedGameLine;
    std::optional<ResourceRef> playLine;
    std::optional<ResourceRef> quitLine;
    uint32_t idleMs = 0;
};

/** Reads the Sign In screen (0x44e870). */
Error readSignInScreen(const ScriptFile &scripts, SignInScreen &out);

} // namespace reluva::scoobydoo
