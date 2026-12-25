// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's (0560:0000).

#include "engines/carmen/game/chronoskimmer.h"

#include "engines/carmen/game/animate.h"
#include "engines/carmen/render/lettering.h"

#include <algorithm>
#include <array>

namespace reluva::carmen {

namespace {

// Of the program's colours.
constexpr uint8_t kBlack = 0;
constexpr uint8_t kGreen = 2;
constexpr uint8_t kRed = 4;

// Its parts, and where in their set they are.
constexpr uint16_t kPartSet = 300;
constexpr int kPartBank = 8;
constexpr int kButtonPart = 0;
constexpr int kAbortPart = 2;
constexpr int kButtonNames = 6;
constexpr int kNoHour = 9;    // before the ten for hours
constexpr int kYearZero = 21; // the first of ten
constexpr int kLitLamp = 31;
constexpr int kUnlitLamp = 32;
constexpr int kPlateColor = 1; // of theirs

// The case it's in: all of it, then what's behind the lid, the lid, and the screen.
constexpr uint16_t kPanelSet = 350;
constexpr int kPanelBank = 5;
enum Panel { kCase, kWorks, kLid, kScreen };

constexpr uint16_t kHomeSet = 67; // the view at Acme's
constexpr int kPlaceBank = 6;
constexpr Point kPlaceAt{8, 32};
constexpr Rect kNamePlate{3, 6, 153, 17}; // DS:29fe

constexpr int kFirstYear = 1990; // when the game is from; it takes an earlier one for a clock that isn't set
constexpr int kYearDigits = 4;
constexpr Point kYearAt{192, 6};
constexpr int kYearApart = 17;
constexpr int kHoursTop = 153;
constexpr std::array<int, 2> kHoursLeft = {250, 262};

constexpr int kButtons = 4;
constexpr int kAbort = 3;
constexpr Point kButtonAt{158, 168}; // DS:379f
constexpr int kButtonsApart = 38;
constexpr Rect kButtonLamp{173, 179, 180, 183}; // DS:29f6

constexpr int kLamps = 4;
constexpr Point kLampAt{167, 149};
constexpr int kLampsApart = 16;
constexpr int kLampTicks = 8;
constexpr uint16_t kBeeps = 10260;                                         // the first of four, one for each lamp
constexpr std::array<int, kLamps> kBeepRates = {8000, 9500, 11000, 12500}; // of that one, if it's digitised, DS:2a1c

constexpr Rect kInside{152, 23, 320, 143}; // DS:29de
constexpr uint16_t kSliding = 10302;
constexpr uint16_t kClick = 10300;
constexpr int kClosedTicks = 36;
constexpr int kOpenTicks = 72;

} // namespace

Chronoskimmer::Chronoskimmer(Screen &screen, Sounds &sounds, Chance &chance)
    : _screen(screen), _sounds(sounds), _chance(chance),
      _parts(screen.load(DataFile::kInterface, kPartSet, kPartBank)) {
}

void Chronoskimmer::open(int year) {
    const PictureBank panels = _screen.load(DataFile::kInterface, kPanelSet, kPanelBank);
    Canvas next;
    next.picture(0, 0, panels[kCase]);
    next.picture(kInside.left, kInside.top, panels[kLid]);
    drawPlace(next, kHomeSet, _screen.data().program().text(Text::kHome));
    drawNoHours(next);
    drawYear(next, std::max(year, kFirstYear));
    drawButtons(next);
    for (int lamp = 0; lamp < kLamps; ++lamp)
        drawLamp(next, lamp, false);
    _screen.reveal(next);
    _screen.wait(kClosedTicks);
    slideLid(panels);
    _screen.wait(kOpenTicks);
    slideScreen(panels);
}

// By 0560:267f and 0560:0762.
void Chronoskimmer::drawPlace(Canvas &canvas, uint16_t set, const std::string &name) {
    canvas.picture(kPlaceAt.x, kPlaceAt.y, _screen.load(DataFile::kInterface, set, kPlaceBank)[0]);
    canvas.fill(kNamePlate, _parts.color(kPlateColor));
    write(canvas, _screen.font(), name, kNamePlate, Along::kCenter, Along::kCenter, kBlack);
}

// By 0560:0643.
void Chronoskimmer::drawYear(Canvas &canvas, int year) const {
    int unit = 1000;
    for (int i = 0; i < kYearDigits; ++i, unit /= 10)
        canvas.picture(kYearAt.x + i * kYearApart, kYearAt.y, _parts[kYearZero + year / unit % 10]);
}

// By 0560:0582.
void Chronoskimmer::drawNoHours(Canvas &canvas) const {
    for (const int left : kHoursLeft)
        canvas.picture(left, kHoursTop, _parts[kNoHour]);
}

// By 0560:06be and 0560:0c40.
void Chronoskimmer::drawButtons(Canvas &canvas) const {
    for (int i = 0; i < kButtons; ++i) {
        const int left = kButtonAt.x + i * kButtonsApart;
        canvas.picture(left, kButtonAt.y, _parts[i == kAbort ? kAbortPart : kButtonPart]);
        if (i != kAbort)
            canvas.shape(left + 2, kButtonAt.y + 4, _parts[kButtonNames + i], kBlack);
        Rect lamp = kButtonLamp;
        lamp.translate(i * kButtonsApart, 0);
        canvas.fill(lamp, i == kAbort ? kRed : kGreen);
    }
}

void Chronoskimmer::drawLamp(Canvas &canvas, int which, bool lit) const {
    canvas.picture(kLampAt.x + which * kLampsApart, kLampAt.y, _parts[lit ? kLitLamp : kUnlitLamp]);
}

// By 0560:0836.
void Chronoskimmer::slideLid(const PictureBank &panels) {
    constexpr int kSteps = 30;
    constexpr int kStep = 4;
    constexpr int kStepTicks = 6;
    constexpr int kBack = 2; // where it stays, down from where it would go next

    const auto show = [&](int up) {
        Canvas next;
        next.setClip(kInside);
        next.picture(kInside.left, kInside.top, panels[kWorks]);
        next.picture(kInside.left, kInside.top - up, panels[kLid]);
        _screen.canvas().copy(next, kInside);
    };
    blink();
    _sounds.play(kSliding);
    for (int i = 0; i < kSteps; ++i) {
        const uint64_t end = _screen.after(kStepTicks);
        show(i * kStep);
        _screen.waitTill(end);
    }
    _sounds.stop();
    show(kSteps * kStep - kBack);
    click();
}

// By 0560:0969.
void Chronoskimmer::slideScreen(const PictureBank &panels) {
    constexpr int kSteps = 61;
    constexpr int kStep = 2;
    constexpr int kStepTicks = 3;
    constexpr int kAcross = 8; // in from the case's edges
    constexpr int kDown = 3;

    const Picture &picture = panels[kScreen];
    blink();
    _sounds.play(kSliding);
    for (int i = 0; i < kSteps; ++i) {
        const uint64_t end = _screen.after(kStepTicks);
        Canvas &canvas = _screen.canvas();
        canvas.setClip(kInside);
        canvas.picture(kInside.left + kAcross, kInside.top + kDown + picture.height - i * kStep, picture);
        canvas.clearClip();
        _screen.waitTill(end);
    }
    _sounds.stop();
    click();
}

// By 0560:0ceb.
void Chronoskimmer::blink() {
    int last = -1;
    for (int i = 0; i < kLamps; ++i) {
        int lamp = last;
        while (lamp == last)
            lamp = _chance.upTo(kLamps - 1);
        last = lamp;
        if (_sounds.digitised())
            _sounds.play(kBeeps, kBeepRates[size_t(lamp)]);
        else
            _sounds.play(uint16_t(kBeeps + lamp));
        drawLamp(_screen.canvas(), lamp, true);
        _screen.wait(kLampTicks);
        drawLamp(_screen.canvas(), lamp, false);
    }
}

// By 0560:25e2.
void Chronoskimmer::click() {
    constexpr int kBefore = 6;
    constexpr int kAfter = 18;
    _screen.wait(kBefore);
    _sounds.play(kClick);
    waitForSounds(_screen, _sounds);
    _screen.wait(kAfter);
}

} // namespace reluva::carmen
