// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's (0166:000a).

#include "engines/carmen/game/search.h"

#include "engines/carmen/game/animate.h"
#include "engines/carmen/ui/window.h"

#include <optional>

namespace reluva::carmen {

namespace {

constexpr uint16_t kScanning = 10350;
constexpr uint16_t kObjectSound = 10280;
constexpr int kObjectTicks = 72;

// The accomplices and the henchmen: each has a set of pictures, 20 after the one before, and any of a few voices.
constexpr uint16_t kAccompliceSets = 560;
constexpr uint16_t kHenchmanSets = 400;
constexpr int kSetsApart = 20;
constexpr uint16_t kVoices = 11000;
constexpr uint16_t kCries = 12000;
constexpr int kSilentAccomplice = 1;
constexpr int kRightTrackTicks = 108;

constexpr int kObjectPicture = 3; // of a place's resources
constexpr int kObjectBank = 3;
constexpr Point kObjectMiddle{76, 107};
constexpr int kObjectMargin = 8;
constexpr WindowFrame kObjectFrame{3, 3, false}; // DS:42f4

constexpr int kFurtherButton = 5;

void meetAccomplice(Dashboard &dashboard, const Clue &clue) {
    const PictureBank pictures =
        dashboard.screen().load(DataFile::kInterface, uint16_t(kAccompliceSets + clue.accomplice * kSetsApart));
    dashboard.clearView();
    animate(dashboard.screen(), dashboard.sounds(),
            dashboard.program().scene(Scene::kAccomplices).at(size_t(clue.accomplice)), pictures);
    if (clue.accomplice != kSilentAccomplice)
        dashboard.playThrough(uint16_t(kVoices + clue.voice));
    dashboard.restoreView();
}

void meetHenchman(Dashboard &dashboard, Case &theCase, int henchman) {
    const PictureBank pictures =
        dashboard.screen().load(DataFile::kInterface, uint16_t(kHenchmanSets + henchman * kSetsApart));
    dashboard.announce(Text::kHenchman);
    theCase.dismissHenchman();
    dashboard.sounds().play(uint16_t(kCries + theCase.cry()));
    animate(dashboard.screen(), dashboard.sounds(), dashboard.program().scene(Scene::kHenchmen).at(size_t(henchman)),
            pictures);
    waitForSounds(dashboard.screen(), dashboard.sounds());
    if (theCase.early())
        dashboard.announce(Text::kRightTrack, kRightTrackTicks);
}

// The object, in a window over the view, and two hints of it, each dearer than the last.
int lookAtObject(Dashboard &dashboard, Case &theCase) {
    constexpr int kHints = 2;
    constexpr int kHintHours = 2; // for the first; the second takes as many again

    Screen &screen = dashboard.screen();
    const Place &next = theCase.next();
    const PictureBank object =
        screen.loadOne(DataFile::kPlaces, uint16_t(placeId(theCase.hideout()) + kObjectPicture), kObjectBank);
    const Point at{kObjectMiddle.x - object[0].width / 2, kObjectMiddle.y - object[0].height / 2};
    const Rect area{at.x, at.y, at.x + object[0].width, at.y + object[0].height};
    dashboard.clearPanel();
    const Window window(screen.canvas(), grown(area, kObjectMargin, kObjectMargin), kObjectFrame);
    screen.canvas().picture(at.x, at.y, object[0]);
    dashboard.write(theCase.nameObject());
    spend(dashboard, theCase, 1);

    int hints = 0;
    int current = kFurtherButton;
    for (;;) {
        dashboard.label(0, dashboard.text(Text::kContinue));
        if (hints < kHints)
            dashboard.label(kFurtherButton, dashboard.text(Text::kScanFurther));
        const Dashboard::Choice choice = dashboard.pick(current);
        if (!choice.small)
            return choice.large;
        current = choice.small;
        if (current != kFurtherButton || hints == kHints)
            continue;
        ++hints;
        dashboard.say(hints == 1 ? next.shown.where : fillIn(dashboard.text(Text::kBackground), {next.shown.when}));
        spend(dashboard, theCase, hints * kHintHours);
        if (!theCase.hours())
            return kNoButton;
        if (hints == kHints)
            current = 0;
    }
}

} // namespace

void spend(Dashboard &dashboard, Case &theCase, int hours) {
    theCase.spend(hours);
    dashboard.showHours(theCase.hours());
}

void scan(Dashboard &dashboard, const PictureBank &ray) {
    dashboard.sounds().play(kScanning);
    animate(dashboard.screen(), dashboard.sounds(), dashboard.program().scene(Scene::kScan).at(0), ray);
    dashboard.sounds().stop();
}

int search(Dashboard &dashboard, Case &theCase, Source source) {
    const Clue clue = theCase.search(source);
    if (clue.accomplice >= 0)
        meetAccomplice(dashboard, clue);
    else if (const auto henchman = theCase.henchman())
        meetHenchman(dashboard, theCase, *henchman);
    if (source == kScanner && theCase.onTrail()) {
        dashboard.announce(Text::kObjectFound);
        dashboard.sounds().play(kObjectSound);
        dashboard.screen().wait(kObjectTicks);
    }
    int pressed = kNoButton;
    if (clue.pictured) {
        pressed = lookAtObject(dashboard, theCase);
    } else {
        dashboard.say(clue.words);
        spend(dashboard, theCase, theCase.searchHours(source));
        if (!clue.more.empty()) {
            pressed = dashboard.waitForAny(dashboard.text(Text::kMore));
            if (pressed == kNoButton)
                dashboard.say(clue.more);
        }
        if (pressed == kNoButton)
            pressed = dashboard.waitForAny(dashboard.text(Text::kContinue));
    }
    theCase.endSearch(source);
    return pressed;
}

} // namespace reluva::carmen
