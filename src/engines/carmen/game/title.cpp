// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's title (0000:05cd).

#include "engines/carmen/game/title.h"

#include "engines/carmen/game/animate.h"
#include "engines/carmen/render/lettering.h"

#include <algorithm>

namespace reluva::carmen {

namespace {

// The sets of pictures, and the banks they take.
constexpr uint16_t kCrownSet = 50;
constexpr int kCrownBank = 1;
constexpr uint16_t kLogoSet = 30;
constexpr int kLogoBank = 5;
constexpr uint16_t kNameSet = 40;

constexpr uint16_t kTune = 13000;

// In the crowns' set, after the crown.
constexpr int kMakers = 1;
constexpr int kSparkle = 2;
constexpr int kSparkles = 4;
// In the name's, after the four sizes it grows through.
constexpr int kCredits = 4;

constexpr std::array<Point, 3> kCrowns = {{{32, 20}, {192, 20}, {112, 60}}}; // DS:1f6
constexpr Point kMakersAt{38, 140};
constexpr std::array<Point, 4> kGems = {{{11, 20}, {43, 3}, {44, 16}, {77, 20}}}; // of a crown, DS:202
constexpr int kSparkleTicks = 12;
constexpr int kCrownTicks = 288;

constexpr std::array<uint8_t, 5> kStarColors = {6, 2, 15, 15, 2}; // DS:11e
constexpr int kStarsAtOnce = 4;
constexpr int kTwinkleTicks = 4;
constexpr int kGlowing = 14; // of the set's colours, from the second

// The program's own colours, as the title uses them.
constexpr int kDimStar = 2;
constexpr int kCreditsColor = 3;
constexpr int kNoticeColor = 4;
constexpr int kDimmestStar = 6;
constexpr int kStar = 15;
constexpr Color kGold = vgaColor(60, 44, 16);

constexpr uint8_t kCopyrightSign = 0x83;
constexpr Point kCopyrightAt{10, 170};
constexpr Point kLogoAt{0, 23};
constexpr std::array<int, 3> kReds = {56, 40, 24}; // the logo's, brought up in turn, DS:212

constexpr Rect kCreditsArea{104, 0, 216, 200}; // DS:1ee
constexpr int kCreditsHeight = 534;
constexpr int kCreditsStep = 4;
constexpr int kCreditsTicks = 7;

// The player has had enough of the title.
struct Started {};

// A colour coming up from black, its red, green and blue reaching theirs together (0000:1594 and 0000:160a).
class Dawn {
public:
    Dawn(Screen &screen, int color, int red, int green, int blue)
        : _screen(screen), _color(color), _levels{red, green, blue}, _left(std::max({red, green, blue})) {
        _screen.setColor(color, {});
    }

    void run(int ticksEach) {
        while (_left) {
            --_left;
            const auto level = [&](size_t i) { return std::max(_levels[i] - _left, 0); };
            const uint64_t next = _screen.after(ticksEach);
            _screen.setColor(_color, vgaColor(level(0), level(1), level(2)));
            _screen.waitTill(next);
        }
    }

private:
    Screen &_screen;
    int _color;
    std::array<int, 3> _levels;
    int _left; // steps
};

} // namespace

Title::Title(Screen &screen, Sounds &sounds, Chance &chance) : _screen(screen), _sounds(sounds), _chance(chance) {
    // On even places, so that none are side by side.
    const auto even = [&](int most) {
        const int drawn = _chance.upTo(most);
        return drawn + drawn % 2;
    };
    for (Star &star : _stars) {
        star.x = even(kScreenWidth - 2);
        star.y = even(kScreenHeight - 2);
    }
}

void Title::run() {
    const WhileWaiting watching(_screen, [this] { return watch(); });
    try {
        for (;;) {
            crowns();
            name();
        }
    } catch (const Started &) {
        // On with the game.
    }
}

Input Title::watch() {
    if (_screen.poll() != Input::kNone)
        throw Started{};
    return Input::kNone;
}

void Title::crowns() {
    const PictureBank pictures = _screen.load(DataFile::kInterface, kCrownSet, kCrownBank);
    Canvas next;
    for (const Point &at : kCrowns)
        next.seeThrough(at.x, at.y, pictures[0]);
    next.shape(kMakersAt.x, kMakersAt.y, pictures[kMakers], pictures.color(15));
    _screen.reveal(next);
    _screen.restoreColors();
    sparkle(pictures);
}

// By 0000:1142.
void Title::sparkle(const PictureBank &pictures) {
    const uint64_t end = _screen.after(kCrownTicks);
    const Canvas crowns = _screen.canvas();
    const Picture &size = pictures[kSparkle];
    do {
        std::array<Rect, kCrowns.size()> places;
        for (size_t i = 0; i < places.size(); ++i) {
            const Point gem = kGems[size_t(_chance.upTo(int(kGems.size()) - 1))];
            places[i] = {0, 0, size.width, size.height};
            places[i].translate(kCrowns[i].x + gem.x, kCrowns[i].y + gem.y);
        }
        for (int frame = 0; frame < kSparkles; ++frame) {
            const uint64_t next = _screen.after(kSparkleTicks);
            for (size_t i = 0; i < places.size(); ++i) {
                _screen.canvas().copy(crowns, places[i]);
                _screen.canvas().shape(places[i].left, places[i].top, pictures[kSparkle + (frame + int(i)) % kSparkles],
                                       kStar);
            }
            _screen.waitTill(next);
        }
        for (const Rect &place : places)
            _screen.canvas().copy(crowns, place);
    } while (!_screen.over(end));
}

void Title::name() {
    const Program &program = _screen.data().program();
    Canvas next;
    for (Star &star : _stars) {
        star.state = 2;
        next.dot(star.x, star.y, kStarColors[2]);
    }
    next.seeThrough(kLogoAt.x, kLogoAt.y, _screen.load(DataFile::kInterface, kLogoSet, kLogoBank)[0]);
    if (const Font::Character *sign = _screen.font().find(kCopyrightSign))
        next.letter(kCopyrightAt.x, kCopyrightAt.y, *sign, kNoticeColor);
    write(next, _screen.font(), program.text(Text::kCopyright), kWholeScreen, Along::kCenter, Along::kEnd,
          kNoticeColor);

    Dawn stars(_screen, kStar, kBrightest, kBrightest, kBrightest);
    Dawn notice(_screen, kNoticeColor, 32, 0, 0);
    const int logoReds = kLogoBank * kColors + 2;
    for (size_t i = 0; i < kReds.size(); ++i)
        _screen.setColor(logoReds + int(i), {});
    _screen.setColor(kCreditsColor, kGold);
    _screen.setColor(kDimStar, program.colors()[8]);
    _screen.setColor(kDimmestStar, program.colors()[7]);
    _screen.reveal(next);
    _sounds.play(kTune);
    stars.run(4);

    const PictureBank pictures = _screen.load(DataFile::kInterface, kNameSet);
    _glowAt = 0;
    // By 0000:04c2, which takes four ticks each time: so does every wait from here on, at least.
    const WhileWaiting moving(_screen, [this, &pictures] {
        const uint64_t end = _screen.after(kTwinkleTicks);
        twinkle();
        glow(pictures);
        do
            watch();
        while (!_screen.over(end));
        return Input::kNone;
    });
    for (int level = 0; level <= kReds[0]; ++level) {
        for (size_t i = 0; i < kReds.size(); ++i)
            if (level <= kReds[i])
                _screen.setColor(logoReds + int(i), vgaColor(level, 0, 0));
        _screen.wait(4);
    }
    animate(_screen, _sounds, program.scene(Scene::kTitle).at(0), pictures);
    notice.run(2);
    credits(pictures);
    _screen.fadeOut({kStar, kDimmestStar, kDimStar});
    while (!_sounds.playing().empty())
        _screen.idle();
}

void Title::credits(const PictureBank &pictures) {
    const Canvas behind = _screen.canvas();
    for (int up = 0; up < kCreditsHeight; up += kCreditsStep) {
        const uint64_t end = _screen.after(kCreditsTicks);
        Canvas next = behind;
        next.shape(kCreditsArea.left, kScreenHeight - up, pictures[kCredits], kCreditsColor);
        _screen.canvas().copy(next, kCreditsArea);
        _screen.waitTill(end);
    }
    _screen.canvas().copy(behind, kCreditsArea);
}

// By 0000:0515: a star that something's drawn over keeps its state.
void Title::twinkle() {
    for (int i = 0; i < kStarsAtOnce; ++i) {
        Star &star = _stars[size_t(_chance.upTo(int(_stars.size()) - 1))];
        const uint8_t there = _screen.canvas().at(star.x, star.y);
        if (there && !std::ranges::count(kStarColors, there))
            continue;
        star.state = (star.state + 1) % int(kStarColors.size());
        _screen.canvas().dot(star.x, star.y, kStarColors[size_t(star.state)]);
    }
}

// By 0000:043b.
void Title::glow(const PictureBank &pictures) {
    const Glow &colors = _screen.data().program().titleGlow();
    for (int i = 1; i <= kGlowing; ++i)
        _screen.setColor(pictures.color(kColors - 1 - i), colors[size_t(_glowAt + i) % colors.size()]);
    _glowAt = (_glowAt + 1) % int(colors.size());
}

} // namespace reluva::carmen
