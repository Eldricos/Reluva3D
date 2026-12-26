// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/title.h"

#include "common/random.h"
#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/control_panel.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/help.h"
#include "engines/keen/galaxy/session.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <numeric>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::keen::galaxy {

namespace {

constexpr int kTitleTicks = 0x1a4;
constexpr int kWidth = Page::kScreenWidth;
constexpr int kHeight = Page::kScreenHeight;

// Has the colours of a part, which the program keeps as the card's registers.
void setColors(Game &game, size_t at) {
    constexpr size_t kColors = 16;
    game.console.setColors(game.data.program.data(at, kColors));
}

void clearPage(Game &game) {
    game.page.setPan(0, 0);
    game.page.fill(0, 0, Page::kWidth, Page::kHeight, 0);
}

const Picture &pictureOf(const Game &game, size_t chunk) {
    return game.data.graphics.pictures[chunk - Graphics::kFirstPicture];
}

// Menus answer the key that ended a part, if one did.
void answerKey(Game &game) {
    const uint8_t key = game.console.key();
    if (key == 0)
        return;
    game.console.setLight(Light::kNormal);
    if (key == scan::kF1)
        showHelp(game);
    else
        game.panel->open();
}

void showTitle(Game &game) {
    clearPage(game);
    game.page.draw(pictureOf(game, game.episode.screens.title), 0, 0);
    game.console.show(game.page);
    game.console.setLight(Light::kNormal);
}

// The opening.

// The giant letters, whose rows may stand for two of the screen's.
class GiantLetters {
public:
    GiantLetters(const Game &game, size_t chunk) {
        if (const Extra *extra = game.extra(chunk); !extra || readLetters(extra->bytes, _picture))
            _picture = {};
    }
    int width() const { return _picture.width; }
    /** Whether there's some of a letter at a place, by the screen's rows. */
    bool at(int x, int y) const {
        return x >= 0 && x < _picture.width && _picture.height > 0 &&
               _picture.pixels[size_t(y * _picture.height / kHeight) * size_t(_picture.width) + size_t(x)] != 0;
    }

private:
    Picture _picture;
};

// The pictures of who made it, one after another: each comes up from below, stays, and goes on up (0x41a8).
class Credits {
public:
    explicit Credits(const Game &game) {
        for (const size_t chunk : game.episode.credits)
            _pictures.push_back(&pictureOf(game, chunk));
    }

    /** Goes on to a time, in ticks. */
    void move(int ticks) {
        const int by = (ticks - std::exchange(_then, ticks)) * 2;
        if (_place == _pictures.size())
            return;
        if (_middle > kStay || _left == 0) {
            _middle -= by;
            if (_left != 0 && _middle <= kStay) {
                _middle = kStay;
                _stayed = ticks;
            }
        } else if (ticks - _stayed > kStayTicks) {
            _left = 0;
        }
        if (_middle < kGone) {
            ++_place;
            _middle = kStart;
            _left = 1;
        }
    }

    /** Adds the one there is to a page, under the letters. */
    void draw(Page &page, std::span<const uint8_t> letters) const {
        if (_place == _pictures.size())
            return;
        const Picture &picture = *_pictures[_place];
        const int left = kWidth / 2 - picture.width / 2;
        const int top = _middle - picture.height / 2;
        for (int y = std::max(top, 0); y < std::min(top + picture.height, kHeight); ++y)
            for (int x = std::max(0, -left); x < std::min(picture.width, kWidth - left); ++x) {
                // In colours of its own, whose first bits are the letters'.
                const int color = (picture.pixels[size_t((y - top) * picture.width + x)] & 3) << 2;
                page.set(left + x, y, uint8_t(color | letters[size_t(y * kWidth + left + x)]));
            }
    }

private:
    // Rows of the picture's middle.
    static constexpr int kStart = 240;
    static constexpr int kStay = 100;
    static constexpr int kGone = -40;
    static constexpr int kStayTicks = 200;

    std::vector<const Picture *> _pictures;
    size_t _place = 0;
    int _middle = kStart;
    int _then = 0;
    int _stayed = 0;
    int _left = 1; // 0 once it's on its way out
};

// The first words come in from the right, and Keen's name goes by from the left to where they meet (0x42bc).
void crossLetters(Game &game, const GiantLetters &first, const GiantLetters &name, int wordsLeft) {
    constexpr int kNameLeft = 200;
    constexpr uint8_t kNameColor = 1;
    constexpr uint8_t kFirstColor = 2;
    Console &console = game.console;
    const int way = wordsLeft - kWidth;
    const int length = std::abs(way);
    Credits credits(game);
    std::vector<uint8_t> letters(size_t(kWidth) * kHeight);
    const uint32_t start = console.clock();
    for (int ticks = 0; ticks <= length && !console.key(); ticks = int(console.clock() - start)) {
        const int nameLeft = kNameLeft - (name.width() + kNameLeft) * (length - ticks) / length;
        const int left = kWidth + way * ticks / length;
        for (int y = 0; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x) {
                const auto color =
                    uint8_t((name.at(x - nameLeft, y) ? kNameColor : 0) | (first.at(x - left, y) ? kFirstColor : 0));
                letters[size_t(y * kWidth + x)] = color;
                game.page.set(x, y, color);
            }
        credits.move(ticks);
        credits.draw(game.page, letters);
        console.show(game.page);
        console.frames(2);
    }
}

// Both shrink to their place on the title (0x4905).
void shrinkLetters(Game &game, const GiantLetters &first, const GiantLetters &name, int wordsLeft) {
    constexpr int kTicks = 30;
    constexpr int kWhole = 256;
    constexpr int kSmallest = 33;
    constexpr int kTop = 4;
    constexpr int kApart = 80;
    constexpr uint8_t kColor = 15;
    Console &console = game.console;
    setColors(game, game.episode.screens.whiteLettersColors);
    uint32_t then = console.clock();
    for (int ticks = 1; !console.key();) {
        const int scale = kWhole - (kWhole - kSmallest) * ticks / kTicks;
        const int left = wordsLeft * (kTicks - ticks) / kTicks;
        const int top = kTop * ticks / kTicks;
        const int height = kHeight * scale / kWhole;
        game.page.fill(0, 0, kWidth, kHeight, 0);
        for (int y = 0; y < height; ++y)
            for (int x = std::max(left, 0); x < kWidth; ++x) {
                const int fromX = (x - left) * kWhole / scale;
                const int fromY = std::min(y * kWhole / scale, kHeight - 1);
                if (first.at(fromX, fromY) || name.at(fromX - first.width() - kApart, fromY))
                    game.page.set(x, y + top, kColor);
            }
        console.show(game.page);
        console.frames(1);
        if (ticks == kTicks)
            return;
        constexpr uint32_t kMost = 8;
        const uint32_t now = console.clock();
        ticks = std::min(ticks + int(std::min(now - then, kMost)), kTicks);
        then = now;
    }
}

// The title comes a few dots at a time, from the top down (0x4be4).
void dissolveTitle(Game &game) {
    constexpr int kRowFrames = 160;
    constexpr int kFrames = 360;
    std::array<int, kWidth> places{};
    std::iota(places.begin(), places.end(), 0);
    std::mt19937 generator(game.console.clock());
    for (int &place : places) {
        const uint32_t other = random::below(generator, kWidth);
        std::swap(place, places[other]);
    }
    std::array<int, kHeight> next{};
    std::copy_n(places.begin(), next.size(), next.begin());
    const Picture &title = pictureOf(game, game.episode.screens.title);
    Console &console = game.console;
    console.setLight(Light::kNormal);
    for (int frame = 0; frame < kFrames; ++frame) {
        for (int y = std::max(frame - kRowFrames, 0); y <= std::min(frame, kHeight - 1); ++y)
            for (int i = 0; i < 2; ++i) {
                int &at = next[size_t(y)];
                const int x = places[size_t(at)];
                at = (at + 1) % kWidth;
                if (x < title.width && y < title.height)
                    game.page.set(x, y, title.pixels[size_t(y * title.width + x)]);
            }
        console.show(game.page);
        console.frames(1);
        if (console.key())
            return;
    }
    console.waitForKey(kTitleTicks);
}

void showOpening(Game &game) {
    // Where the first words end up on the screen: their last part is all that's seen.
    constexpr int kShown = 120;
    clearPage(game);
    game.console.show(game.page);
    setColors(game, game.episode.screens.lettersColors);
    const GiantLetters first(game, game.episode.openings[0]);
    const GiantLetters name(game, game.episode.openings[1]);
    const int left = kShown - first.width();
    crossLetters(game, first, name, left);
    if (!game.console.key())
        shrinkLetters(game, first, name, left);
    if (!game.console.key()) {
        dissolveTitle(game);
    } else if (game.console.key() != scan::kF1) {
        // Skipped, the title is there at once, until another key: whatever it is, it brings the menus.
        showTitle(game);
        game.console.forgetKeys();
        game.console.untilKey();
        game.panel->open();
        return;
    }
    answerKey(game);
}

void showShortTitle(Game &game) {
    showTitle(game);
    game.console.waitForKey(kTitleTicks);
    answerKey(game);
}

// The story.

// A letter of the story as its font has it, which starts with the capitals.
char storyLetter(char c) {
    constexpr std::string_view kOthers = ".,-\" !'";
    constexpr char kFirst = ' ';
    constexpr char kSmall = kFirst + 26;
    constexpr char kSigns = kSmall + 26;
    if (c >= 'A' && c <= 'Z')
        return char(c - 'A' + kFirst);
    if (c >= 'a' && c <= 'z')
        return char(c - 'a' + kSmall);
    const size_t sign = kOthers.find(c);
    return char(kSigns + (sign == std::string_view::npos ? 0 : int(sign)));
}

// The whole of it, a byte for each dot, as wide as a page.
std::vector<uint8_t> writeStory(const Game &game) {
    const Font &font = game.data.graphics.fonts[size_t(Letters::kStory)];
    constexpr int kFirstRow = 1;
    std::string_view left;
    const std::string text = game.data.program.textInImage(game.episode.story);
    const auto lines = size_t(std::ranges::count(text, '\n') + (text.ends_with('\n') ? 0 : 1));
    std::vector<uint8_t> dots(size_t(Page::kWidth) * (kFirstRow + lines * size_t(font.height)));
    size_t row = kFirstRow;
    for (left = text; !left.empty(); row += size_t(font.height)) {
        std::string line(left.substr(0, left.find('\n')));
        left.remove_prefix(std::min(line.size() + 1, left.size()));
        std::ranges::transform(line, line.begin(), storyLetter);
        const auto *bytes = reinterpret_cast<const uint8_t *>(line.data());
        int x = (Page::kWidth - font.measure({bytes, line.size()})) / 2;
        for (const char c : line) {
            const Font::Glyph &glyph = font.glyphs[uint8_t(c)];
            for (size_t i = 0; i < glyph.pixels.size(); ++i) {
                const int at = x + int(i) % glyph.width;
                if (glyph.pixels[i] && at >= 0 && at < Page::kWidth)
                    dots[(row + i / size_t(glyph.width)) * Page::kWidth + size_t(at)] = 1;
            }
            x += glyph.width;
        }
    }
    return dots;
}

// How each row of the screen sees the story, which leans away (0x52b4).
struct StoryRow {
    int left = 0;
    int width = 0;
    int step = 0;  // from one dot to the next, in 2048ths
    int depth = 0; // rows of the text up from the bottom of the screen
};
std::array<StoryRow, kHeight> leanStory() {
    constexpr int kNear = 0xa0000;
    constexpr int kEachRow = 0xb33;
    constexpr int kWholeWidth = 0xa8000;
    constexpr int kShift = 11;
    std::array<StoryRow, kHeight> rows;
    int nearness = kNear;
    int depth = 0;
    for (int y = kHeight - 1; y >= 0; --y) {
        StoryRow &row = rows[size_t(y)];
        row.width = (nearness / 2 >> kShift) * 2;
        row.left = kWidth / 2 - row.width / 2;
        row.step = kWholeWidth / row.width;
        row.depth = depth >> kShift;
        depth += row.step;
        nearness -= kEachRow;
    }
    return rows;
}

// Shows the story's picture from its last row up, and gives it whole; a key ends that (0x52b4).
Page uncoverStory(Game &game, const std::array<StoryRow, kHeight> &rows) {
    // The original makes ready how each row leans before it shows it, so
    // this is as fast as the computer: some 63 instructions for each dot
    // across, by its time in DOSBox, here at 3 million a second.
    constexpr int kDotsAFrame = 680;
    const Screens &screens = game.episode.screens;
    Page whole;
    whole.draw(pictureOf(game, screens.story), 0, 0);
    clearPage(game);
    game.console.show(game.page);
    setColors(game, screens.storyColors);
    int dots = 0;
    for (int y = kHeight - 1; y >= 0 && !game.console.key(); --y) {
        game.page.copy(whole, 0, y, kWidth, 1, y);
        dots += rows[size_t(y)].width;
        if (dots < kDotsAFrame && y > 0)
            continue;
        dots -= kDotsAFrame;
        game.console.show(game.page);
        game.console.frames(1);
    }
    return whole;
}

void showStory(Game &game) {
    constexpr uint8_t kLetters = 8; // the bit of the colours that are them
    constexpr int kShift = 11;
    constexpr int kAfter = 400; // rows until it's out of sight
    constexpr uint32_t kMostTicks = 20;
    constexpr uint32_t kTicksToRow = 4;
    const Screens &screens = game.episode.screens;
    Console &console = game.console;
    const std::vector<uint8_t> dots = writeStory(game);
    const int height = int(dots.size() / Page::kWidth);
    const std::array<StoryRow, kHeight> rows = leanStory();
    const Page empty = uncoverStory(game, rows);
    console.startSong(game.data.program.levelSong(screens.storySong));
    uint32_t then = console.clock();
    uint32_t ticks = 0;
    for (int at = 0; at <= height + kAfter && !console.key();) {
        game.page = empty;
        for (int y = 0; y < kHeight; ++y) {
            const StoryRow &row = rows[size_t(y)];
            const int line = at - row.depth;
            if (line < 0 || line >= height)
                continue;
            const uint8_t *from = &dots[size_t(line) * Page::kWidth];
            for (int i = 0; i < row.width; ++i)
                if (from[std::min((i * row.step) >> kShift, Page::kWidth - 1)])
                    game.page.set(row.left + i, y, uint8_t(empty.shownRow(y)[row.left + i] | kLetters));
        }
        console.show(game.page);
        console.frames(1);
        const uint32_t now = console.clock();
        ticks = std::min(ticks + now - then, kMostTicks);
        then = now;
        at += int(ticks / kTicksToRow);
        ticks %= kTicksToRow;
    }
    console.stopSong();
    clearPage(game);
    console.show(game.page);
    console.setLight(Light::kNormal);
    answerKey(game);
}

void showDemo(Game &game, int number) {
    game.playDemo(number);
    answerKey(game);
}

// The high scores have a level of their own, with a demo that waits in it.
void showScores(Game &game) {
    constexpr int kDemo = 4;
    game.showsScores = true;
    game.console.forgetKeys();
    game.playDemo(kDemo);
    game.showsScores = false;
    answerKey(game);
}

void showPart(Game &game, int part) {
    game.console.forgetKeys();
    switch (part) {
    case 0:
        showOpening(game);
        break;
    case 1:
        showDemo(game, 0);
        break;
    case 2:
        showStory(game);
        break;
    case 3:
        showDemo(game, 1);
        break;
    case 4:
        showScores(game);
        break;
    case 5:
        showDemo(game, 2);
        break;
    default:
        showDemo(game, 3);
        break;
    }
}

} // namespace

[[noreturn]] void runTitle(Game &game) {
    constexpr int kParts = 7;
    for (int part = 0;; part = (part + 1) % kParts) {
        if (!game.request.isGame())
            showPart(game, part);
        while (game.request.isGame()) {
            playGame(game);
            showScores(game);
            if (!game.request.isGame())
                showShortTitle(game);
        }
        game.request = {};
    }
}

} // namespace reluva::keen::galaxy
