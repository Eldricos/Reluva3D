// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/dashboard.h"

#include "engines/carmen/game/animate.h"

#include <array>
#include <utility>

namespace reluva::carmen {

namespace {

// Of the program's colours.
constexpr uint8_t kBlack = 0;
constexpr uint8_t kGreen = 2;
constexpr uint8_t kRed = 4;
constexpr uint8_t kBrightGreen = 10;
constexpr uint8_t kBrightRed = 12;
constexpr uint8_t kYellow = 14;
constexpr uint8_t kWhite = 15;

// The machine's parts, and where in their set they are.
constexpr uint16_t kPartSet = 300;
constexpr int kPartBank = 8;
constexpr int kLargePart = 0; // each button's is followed by the same one pressed
constexpr int kAbortPart = 2;
constexpr int kSmallPart = 4;
constexpr int kButtonNames = 6;
constexpr int kNoHour = 9; // before the ten for hours
constexpr int kHourZero = 10;
constexpr int kYearZero = 21; // the first of ten
constexpr int kLitLamp = 31;
constexpr int kUnlitLamp = 32;
constexpr int kPlateColor = 1; // of theirs

constexpr Rect kPlate{3, 6, 153, 17}; // DS:29fe
constexpr int kYearDigits = 4;
constexpr Point kYearAt{192, 6};
constexpr int kYearApart = 17;
constexpr int kYearRolls = 10;
constexpr int kYearTicks = 6;
constexpr int kLastYear = 9999;
constexpr int kHoursTop = 153;
constexpr std::array<int, 2> kHoursLeft = {250, 262};
constexpr int kHourTicks = 2;
constexpr uint16_t kCounting = 10040;

constexpr int kPressedBy = 3; // how far down a pressed button's name and lamp are
constexpr Point kLargeAt{158, 168};
constexpr int kLargeApart = 38;
constexpr Rect kLargeLamp{173, 179, 180, 183}; // DS:29f6
constexpr Point kSmallAt{167, 32};             // the second; the first is apart
constexpr int kSmallApart = 16;
constexpr int kFirstSmallTop = 124;
constexpr uint16_t kButtonClick = 10012;
constexpr int kPressTicks = 12;

constexpr Point kLampAt{167, 149};
constexpr int kLampsApart = 16;
constexpr int kBlinks = 4;
constexpr int kBlinkTicks = 8;
constexpr uint16_t kBeeps = 10260; // the first of four, one for each lamp
constexpr std::array<int, Dashboard::kLamps> kBeepRates = {8000, 9500, 11000,
                                                           12500}; // of that one, if it's digitised, DS:2a1c
constexpr uint16_t kAlarm = 10900;
constexpr int kAlarms = 4;
constexpr int kAlarmTicks = 12;

constexpr uint16_t kClick = 10300;
constexpr uint16_t kStarting = 10850;
constexpr uint16_t kLeaping = 10800;
constexpr uint16_t kLanding = 10750;

constexpr Rect kPanel{190, 30, 306, 139}; // DS:29ce
constexpr char kArrow = 0x7f;             // to the left, in the game's font

// Where each small button's label is (DS:376e). The last has room for two lines.
constexpr std::array<Rect, kSmallButtons> kLabels = {{{190, 126, 306, 137},
                                                      {190, 34, 306, 45},
                                                      {190, 50, 306, 61},
                                                      {190, 66, 306, 77},
                                                      {190, 82, 306, 93},
                                                      {190, 98, 306, 120}}};
constexpr int kYesButton = 5;

// By the lists at DS:36f4 and DS:379e: the arrow keys go only between the buttons that a list starts with.
constexpr Button smallButton(int i) {
    const int top = i ? kSmallAt.y + (i - 1) * kSmallApart : kFirstSmallTop;
    const Rect area{kSmallAt.x, top, kSmallAt.x + 16, top + 15};
    return {area, i, i, i ? i - 1 : kSmallButtons - 1, (i + 1) % kSmallButtons};
}
constexpr Button largeButton(int i) {
    const int left = kLargeAt.x + i * kLargeApart;
    return {{left, kLargeAt.y, left + 37, kLargeAt.y + 23},
            (i + kLargeButtons - 1) % kLargeButtons,
            (i + 1) % kLargeButtons,
            i,
            i};
}

} // namespace

Dashboard::Dashboard(Screen &screen, Sounds &sounds, Chance &chance, Windows &windows)
    : _screen(screen), _sounds(sounds), _chance(chance), _windows(windows),
      _parts(screen.load(DataFile::kInterface, kPartSet, kPartBank)) {
}

// By 0560:0762.
void Dashboard::drawCountry(Canvas &canvas, const std::string &name) const {
    canvas.fill(kPlate, _parts.color(kPlateColor));
    carmen::write(canvas, _screen.font(), name, kPlate, Along::kCenter, Along::kCenter, kBlack);
}

// By 0560:0643.
void Dashboard::drawYear(Canvas &canvas, int year) const {
    int unit = 1000;
    for (int i = 0; i < kYearDigits; ++i, unit /= 10)
        canvas.picture(kYearAt.x + i * kYearApart, kYearAt.y, _parts[kYearZero + year / unit % 10]);
}

// By 0560:0582.
void Dashboard::drawHours(Canvas &canvas, std::optional<int> hours) const {
    const std::array<int, 2> digits = {hours ? kHourZero + *hours / 10 : kNoHour,
                                       hours ? kHourZero + *hours % 10 : kNoHour};
    for (size_t i = 0; i < digits.size(); ++i)
        canvas.picture(kHoursLeft[i], kHoursTop, _parts[digits[i]]);
}

// By 0560:06be.
void Dashboard::drawButton(Canvas &canvas, int button, bool pressed, bool lit) const {
    const int left = kLargeAt.x + button * kLargeApart;
    canvas.picture(left, kLargeAt.y, _parts[(button == kAbort ? kAbortPart : kLargePart) + pressed]);
    if (button != kAbort)
        canvas.shape(left + 2, kLargeAt.y + 4 + pressed * kPressedBy, _parts[kButtonNames + button], kBlack);
    drawButtonLamp(canvas, button, pressed, lit);
}

// By 0560:0c40.
void Dashboard::drawButtonLamp(Canvas &canvas, int button, bool pressed, bool lit) const {
    Rect lamp = kLargeLamp;
    lamp.translate(button * kLargeApart, pressed * kPressedBy);
    canvas.fill(lamp, button == kAbort ? kRed : kGreen);
    if (lit)
        canvas.fill({lamp.left, lamp.top + 1, lamp.right - 1, lamp.bottom},
                    button == kAbort ? kBrightRed : kBrightGreen);
}

void Dashboard::drawLamp(Canvas &canvas, int which, bool lit) const {
    canvas.picture(kLampAt.x + which * kLampsApart, kLampAt.y, _parts[lit ? kLitLamp : kUnlitLamp]);
}

void Dashboard::turnOff() {
    for (int i = 0; i < kLargeButtons; ++i)
        turnOff(i);
}

// By 0560:259f.
void Dashboard::countHours(int hours) {
    _sounds.play(kCounting);
    for (int i = 0; i <= hours; ++i) {
        showHours(i);
        _screen.wait(kHourTicks);
    }
    _sounds.stop();
}

// By 0560:05f8.
void Dashboard::rollYear(int year) {
    _sounds.play(kCounting);
    for (int i = 0; i < kYearRolls; ++i) {
        const uint64_t end = _screen.after(kYearTicks);
        drawYear(_screen.canvas(), _chance.upTo(kLastYear));
        _screen.waitTill(end);
    }
    drawYear(_screen.canvas(), year);
    _sounds.stop();
}

// By 0560:0ceb.
void Dashboard::blink(int button, bool aloud) {
    int last = -1;
    for (int i = 0; i < kBlinks; ++i) {
        int lamp = last;
        if (button == kNoButton)
            while (lamp == last)
                lamp = _chance.upTo(kLamps - 1);
        else
            lamp = button + i % 2; // DS:2a10
        last = lamp;
        if (aloud && _sounds.digitised())
            _sounds.play(kBeeps, kBeepRates[size_t(lamp)]);
        else if (aloud)
            _sounds.play(uint16_t(kBeeps + lamp));
        drawLamp(_screen.canvas(), lamp, true);
        _screen.wait(kBlinkTicks);
        drawLamp(_screen.canvas(), lamp, false);
    }
}

// By 0560:2303.
void Dashboard::soundAlarm() {
    const auto light = [&](bool lit) {
        for (int i = 0; i < kLamps; ++i)
            drawLamp(_screen.canvas(), i, lit);
    };
    for (int i = 0; i < kAlarms; ++i) {
        light(true);
        _sounds.play(kAlarm);
        _screen.wait(kAlarmTicks);
        light(false);
        waitForSounds(_screen, _sounds);
    }
}

// By 0560:25e2.
void Dashboard::click() {
    constexpr int kBefore = 6;
    constexpr int kAfter = 18;
    _screen.wait(kBefore);
    playThrough(kClick);
    _screen.wait(kAfter);
}

void Dashboard::playThrough(uint16_t sound) {
    _sounds.play(sound);
    waitForSounds(_screen, _sounds);
}

void Dashboard::setView(PictureBank picture) {
    _picture.emplace(std::move(picture));
    _view.picture(kView.left, kView.top, (*_picture)[0]);
}

void Dashboard::clearView() {
    _screen.reveal({}, kView);
}

void Dashboard::restoreView() {
    _screen.reveal(_view, kView);
}

// By 0560:2072.
void Dashboard::leap(const std::string &country) {
    playThrough(kStarting);
    _sounds.play(kLeaping);
    shake(kWholeScreen, kView, _view, &country);
    playThrough(kLanding);
}

// By 0560:239e: six steps to the side and back, three times, the last for no longer than the sound goes on. The second
// time, the picture changes a sixth of its rows at a step.
void Dashboard::shake(const Rect &area, const Rect &changes, const Canvas &to, const std::string *country) {
    constexpr std::array<int, 6> kAcross = {-2, 2, -4, 4, -2, 2}; // DS:3146
    constexpr int kDown = 4;                                      // at most, or up
    constexpr int kStepTicks = 4;

    Canvas still = _screen.canvas();
    for (int time = 0; time < 3; ++time) {
        for (int step = 0; step < int(kAcross.size()); ++step) {
            const uint64_t end = _screen.after(kStepTicks);
            if (time == 1)
                for (int y = changes.top + step; y < changes.bottom; y += int(kAcross.size()))
                    still.copy(to, {changes.left, y, changes.right, y + 1});
            const int down = _chance.upTo(2 * kDown) - kDown;
            _screen.canvas().fill(area, kBlack);
            _screen.canvas().copy(still, area, {kAcross[size_t(step)], down});
            _screen.waitTill(end);
            if (time == 2 && _sounds.playing().empty())
                break;
        }
        if (country && time == 1)
            drawCountry(still, *country);
    }
    _screen.canvas().copy(still, area);
}

void Dashboard::clearPanel() {
    _screen.canvas().fill(kPanel, kBlack);
}

// By 0560:0b72.
void Dashboard::say(std::string_view text, Along across, Along down) {
    blink(kNoButton, false);
    write(text, across, down);
}

void Dashboard::tell(std::string_view text) {
    say(text);
    waitToContinue();
}

void Dashboard::write(std::string_view text, Along across, Along down) {
    clearPanel();
    carmen::write(_screen.canvas(), _screen.font(), _screen.data().writeOut(text, _names), kPanel, across, down,
                  kWhite);
}

void Dashboard::announce(Text text, int ticks) {
    say(this->text(text), Along::kCenter, Along::kCenter);
    _screen.wait(ticks);
}

// By 0560:2608.
void Dashboard::label(int button, const std::string &words) {
    if (!words.empty())
        carmen::write(_screen.canvas(), _screen.font(), std::string{kArrow, ' '} + words, kLabels.at(size_t(button)),
                      Along::kStart, Along::kStart, words == text(Text::kMore) ? kBrightRed : kYellow);
}

// By 0560:1bdc.
void Dashboard::labelSetting(int button, const std::string &name, const std::string &value) {
    const std::string start = std::string{kArrow, ' '} + name;
    Rect area = kLabels.at(size_t(button));
    _screen.canvas().fill(area, kBlack);
    carmen::write(_screen.canvas(), _screen.font(), start, area, Along::kStart, Along::kStart, kWhite);
    area.left += lineWidth(_screen.font(), start);
    carmen::write(_screen.canvas(), _screen.font(), value, area, Along::kStart, Along::kStart, kBrightRed);
}

// By 0560:0a71.
void Dashboard::showMenu(std::span<const std::string> words) {
    clearPanel();
    for (size_t i = 0; i < words.size(); ++i)
        label(int(i), words[i]);
}

// By 0560:26c0, as chooseLarge() is. With the keyboard, only the buttons there's a choice of can be got to.
int Dashboard::choose(int current) {
    std::array<Button, kSmallButtons + kLargeButtons> all;
    for (int i = 0; i < kSmallButtons; ++i)
        all[size_t(i)] = smallButton(i);
    for (int i = 0; i < kLargeButtons; ++i)
        all[size_t(kSmallButtons + i)].area = largeButton(i).area;
    return _windows.choose(all, current, _windows.keyboard() ? kSmallButtons : -1);
}

int Dashboard::chooseLarge(int current) {
    std::array<Button, kLargeButtons + kSmallButtons> all;
    for (int i = 0; i < kLargeButtons; ++i)
        all[size_t(i)] = largeButton(i);
    for (int i = 0; i < kSmallButtons; ++i)
        all[size_t(kLargeButtons + i)].area = smallButton(i).area;
    return _windows.choose(all, current, _windows.keyboard() ? kLargeButtons : -1);
}

// By 0560:0bc3.
void Dashboard::pressSmall(int button) {
    const Rect area = smallButton(button).area;
    _screen.canvas().picture(area.left, area.top, _parts[kSmallPart + 1]);
    _sounds.play(kButtonClick);
    _screen.wait(kPressTicks);
    _screen.canvas().picture(area.left, area.top, _parts[kSmallPart]);
    playThrough(kButtonClick);
}

// By 0560:07c2.
int Dashboard::pressLarge(int button, bool stays) {
    drawButton(_screen.canvas(), button, true, true);
    _sounds.play(kButtonClick);
    _screen.wait(kPressTicks);
    for (int i = 0; i < kLargeButtons; ++i)
        if (i != button)
            turnOff(i);
    drawButton(_screen.canvas(), button, false, stays);
    playThrough(kButtonClick);
    return button;
}

Dashboard::Choice Dashboard::pick(int current) {
    const int chosen = choose(current);
    if (chosen == kNoButton)
        return {};
    if (chosen >= kSmallButtons)
        return {0, pressLarge(chosen - kSmallButtons)};
    pressSmall(chosen);
    return {chosen};
}

// By 0560:0aba.
void Dashboard::waitToContinue() {
    label(0, text(Text::kContinue));
    int chosen = 0;
    do {
        chosen = choose(chosen);
        if (chosen >= kSmallButtons)
            pressLarge(chosen - kSmallButtons, false);
        else if (chosen != kNoButton)
            pressSmall(chosen);
    } while (chosen > 0);
}

// By 0560:0b08.
int Dashboard::waitForAny(const std::string &words) {
    label(0, words);
    Choice choice;
    do
        choice = pick(choice.small);
    while (choice.small);
    return choice.large;
}

// By 0822:0280.
bool Dashboard::ask(Text yes, Text no) {
    label(kYesButton, text(yes));
    label(0, text(no));
    int chosen = kYesButton;
    for (;;) {
        int next = choose(chosen);
        while (next == kNoButton) {
            _sounds.play(kBeep);
            next = choose(chosen);
        }
        chosen = next;
        if (chosen >= kSmallButtons)
            pressLarge(chosen - kSmallButtons, false);
        else
            pressSmall(chosen);
        if (!chosen || chosen == kYesButton)
            return chosen;
    }
}

} // namespace reluva::carmen
