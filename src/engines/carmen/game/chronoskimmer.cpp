// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's (0560:0000), whose cases are in investigation.cpp.

#include "engines/carmen/game/chronoskimmer.h"

#include "engines/carmen/game/investigation.h"

#include <algorithm>

namespace reluva::carmen {

namespace {

// The case it's in: all of it, then what's behind the lid, the lid, and the screen.
constexpr uint16_t kPanelSet = 350;
constexpr int kPanelBank = 5;
enum Panel { kCase, kWorks, kLid, kScreen };

constexpr uint16_t kHomeSet = 67; // the view at Acme's
constexpr int kHomeBank = 6;
constexpr int kFirstYear = 1990; // when the game is from; it takes an earlier one for a clock that isn't set

constexpr Rect kInside{152, 23, 320, 143}; // DS:29de
constexpr uint16_t kSliding = 10302;
constexpr int kClosedTicks = 36;
constexpr int kOpenTicks = 72;
constexpr int kCheckTicks = 216;

} // namespace

Chronoskimmer::Chronoskimmer(Screen &screen, Sounds &sounds, Windows &windows, Chance &chance, Places &places,
                             Agency &agency, int year, bool showAnswer)
    : _screen(screen), _sounds(sounds), _windows(windows), _chance(chance), _places(places), _agency(agency),
      _year(std::max(year, kFirstYear)), _showAnswer(showAnswer) {
}

void Chronoskimmer::use() {
    Dashboard dashboard(_screen, _sounds, _chance, _windows);
    open(dashboard);
    if (!_checked)
        checkSystems(dashboard);
    _checked = true;
    Case theCase(_screen.data(), _places, _chance, _varieties);
    if (Error err = theCase.open())
        throw Ending{err};
    while (Investigation(dashboard, theCase, _agency, _year, _showAnswer).run() != Next::kHome) {}
}

void Chronoskimmer::open(Dashboard &dashboard) {
    const PictureBank panels = _screen.load(DataFile::kInterface, kPanelSet, kPanelBank);
    dashboard.setView(_screen.load(DataFile::kInterface, kHomeSet, kHomeBank));
    Canvas next;
    next.picture(0, 0, panels[kCase]);
    next.picture(kInside.left, kInside.top, panels[kLid]);
    next.copy(dashboard.view(), kView);
    dashboard.drawCountry(next, dashboard.text(Text::kHome));
    dashboard.drawHours(next, {});
    dashboard.drawYear(next, _year);
    for (int i = 0; i < kLargeButtons; ++i)
        dashboard.drawButton(next, i, false, false);
    for (int i = 0; i < Dashboard::kLamps; ++i)
        dashboard.drawLamp(next, i, false);
    _screen.reveal(next);
    _screen.wait(kClosedTicks);
    slideLid(dashboard, panels);
    _screen.wait(kOpenTicks);
    slideScreen(dashboard, panels);
}

// By 0560:11f1.
void Chronoskimmer::checkSystems(Dashboard &dashboard) {
    constexpr int kBlinks = 3;
    for (int i = 0; i < kBlinks; ++i)
        dashboard.blink();
    dashboard.write(dashboard.text(Text::kSystemCheck), Along::kCenter, Along::kCenter);
    _screen.wait(kCheckTicks);
    dashboard.announce(Text::kDiagnostics, kCheckTicks);
    dashboard.announce(Text::kNoAnomalies, kCheckTicks);
}

// By 0560:0836.
void Chronoskimmer::slideLid(Dashboard &dashboard, const PictureBank &panels) {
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
    dashboard.blink();
    _sounds.play(kSliding);
    for (int i = 0; i < kSteps; ++i) {
        const uint64_t end = _screen.after(kStepTicks);
        show(i * kStep);
        _screen.waitTill(end);
    }
    _sounds.stop();
    show(kSteps * kStep - kBack);
    dashboard.click();
}

// By 0560:0969.
void Chronoskimmer::slideScreen(Dashboard &dashboard, const PictureBank &panels) {
    constexpr int kSteps = 61;
    constexpr int kStep = 2;
    constexpr int kStepTicks = 3;
    constexpr int kAcross = 8; // in from the case's edges
    constexpr int kDown = 3;

    const Picture &picture = panels[kScreen];
    dashboard.blink();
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
    dashboard.click();
}

} // namespace reluva::carmen
