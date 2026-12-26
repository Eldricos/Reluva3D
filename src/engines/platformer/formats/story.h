// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/** Where a story page's picture is drawn. */
enum class PicturePlace {
    kAbove, // over the text, in the middle
    kLeft,  // beside it, on the left
    kRight,
    kFull, // the whole screen behind it, the text in a window at the foot
};

/** What a line of a page's motion does (docs/engines/platformer/formats/game-ini.md#moving-pages). */
enum class CueKind {
    kSprite, // a sprite placed, or placed again
    kHide,   // a sprite taken away
    kMove,   // a sprite moved to a place
    kPan,    // the part of the picture shown moved
    kSlide,  // the picture brought in from a side of the screen
    kType,   // the text typed out a letter at a time
    kWait,   // the lines after it held back
    kSound,
    kMusic,
    kTurn, // the page turned by itself
};

/** The side of the screen a picture slides in from. */
enum class SlideFrom { kLeft, kRight, kTop, kBottom };

/** One line of a page's motion, as parseStory reads it. */
struct StoryCue {
    CueKind kind = CueKind::kSprite;
    int at = 0;                      // ticks into the page it begins
    int ticks = 0;                   // how long it takes: a move's, a pan's, a slide's or a wait's; a letter's, typing
    std::string name;                // the sprite's; the sound's; the music's file, empty for none
    std::vector<std::string> frames; // a sprite's, shown in turn
    int x = 0; // a sprite's place or a move's end, on a 320 x 200 screen; a pan's top left in the picture
    int y = 0;
    bool flip = false; // a sprite drawn facing left
    SlideFrom from = SlideFrom::kLeft;
    int line = 0; // in the file, from 1

    /** Equal when every field is. */
    bool operator==(const StoryCue &) const = default;
};

/** One page of a game's story.txt or ending.txt, as the game shows it. */
struct StoryPage {
    std::string picture; // a PNG in the game's folder; empty for none
    PicturePlace place = PicturePlace::kAbove;
    std::string text;           // its lines, each ending in a new line but the last
    std::vector<StoryCue> cues; // its motion, in the order it begins

    /** Equal when every field is. */
    bool operator==(const StoryPage &) const = default;
};

/** The ticks a sprite of a page shows each of its frames for, in turn. */
constexpr int kStoryFrameTicks = 8;
/** The ticks a letter takes to type, for a [type] line that doesn't say. */
constexpr int kStoryTypeTicks = 2;
/** The longest a move, a pan, a slide, a wait or a letter takes, in ticks: ten minutes. */
constexpr int kMaxStoryTicks = 36000;
/**
 * The latest tick of a page its motion reaches, so that every tick and
 * every end of one is a whole number: its waits, added up, no later, and
 * its end (storyEnd) none later either.
 */
constexpr int kMaxStoryTick = (1 << 30) - 1;
/** The furthest from the screen's top left a sprite or a pan goes, each way, in pixels. */
constexpr int kMaxStoryPlace = 4096;

/** A sprite of a page as it is at a tick. */
struct StorySprite {
    std::string name;
    std::string frame;
    int x = 0; // its handle, on a 320 x 200 screen
    int y = 0;
    bool flip = false;

    /** Equal when every field is. */
    bool operator==(const StorySprite &) const = default;
};

/** A page as its motion has it at a tick: what storyScene works out. */
struct StoryScene {
    std::vector<StorySprite> sprites; // the order they were first placed, the first drawn first
    int panX = 0;                     // the top left of the part of the picture shown, in the picture
    int panY = 0;
    SlideFrom slideFrom = SlideFrom::kLeft;
    int slideLeft = 0;  // ticks of its slide still to come; 0: the picture is in its place
    int slideTicks = 0; // the whole slide's
    int typed = -1;     // letters of the text typed so far; -1: all of it

    /** Equal when every field is. */
    bool operator==(const StoryScene &) const = default;
};

/** Whether parseStory takes a line as markup, right or wrong: `[page]`, a `[picture]` or a line of motion. */
bool storyMarkupLine(std::string_view line);

/**
 * A page as its motion has it `ticks` after the page is shown: each
 * sprite's frame and place, the picture's pan and slide, and how much of
 * the text is typed; all whole numbers, the same each time.
 * @param panX Where the part of the picture shown starts, before any pan
 *        moves it: the middle of the picture, as the layout has it.
 */
StoryScene storyScene(const StoryPage &page, int ticks, int panX = 0, int panY = 0);

/**
 * The tick a page's motion is over by: its last move, pan, slide, wait
 * or letter typed done; 0 for a page without any.
 * @param letters How many letters its text has as it's shown, which [type] types.
 */
int storyEnd(const StoryPage &page, int letters);

/** The tick a page turns by itself at, by its [turn]; -1 for one that waits for a key. */
int storyTurn(const StoryPage &page);

/**
 * A story.txt or ending.txt split into its pages
 * (docs/engines/platformer/formats/game-ini.md#story-and-ending): a line
 * `[page]` starts a new one, and `[picture <file>]` starts one with a
 * picture, with `above`, `left`, `right` or `full` after it for where (it
 * is the page's own if nothing is on the page yet). Lines of the page's
 * motion, `[sprite]`, `[hide]`, `[move]`, `[pan]`, `[slide]`, `[type]`,
 * `[wait]`, `[sound]`, `[music]` and `[turn]`, go in StoryPage::cues.
 * Every other line is text. A file without those lines is one page of its
 * text, as it always was.
 * @param problems Where to say what's wrong with a line, as "line 3: ..."; null for nowhere.
 * @param starts Where to put the line each page begins on, from 1: its
 *        `[page]` or `[picture]` line, or the file's first; null for nowhere.
 */
std::vector<StoryPage> parseStory(std::string_view text, std::vector<std::string> *problems = nullptr,
                                  std::vector<int> *starts = nullptr);

} // namespace reluva::platformer
