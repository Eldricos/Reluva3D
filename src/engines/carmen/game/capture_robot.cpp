// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's (0166:0b17 and 0166:104e).

#include "engines/carmen/game/capture_robot.h"

#include "engines/carmen/game/animate.h"
#include "engines/carmen/ui/window.h"

#include <array>

namespace reluva::carmen {

namespace {

constexpr uint8_t kBlack = 0;
constexpr uint8_t kWhite = 15; // of the thief's colours

constexpr uint16_t kFlyingSet = 920;
constexpr uint16_t kNearSet = 900;
constexpr uint16_t kManSet = 960;
constexpr uint16_t kWomanSet = 980;

// The thief's pictures that are drawn alone, each from its left and its bottom.
constexpr int kStanding = 0;
constexpr int kCaught = 2;
constexpr Point kThiefFoot{48, 175};
constexpr int kRunning = 8; // the first of those to the left
constexpr int kRunningPictures = 6;
constexpr int kSpot = 17; // of light, under them
constexpr Point kSpotFoot{44, 183};
constexpr int kHovering = 5; // the robot over them
constexpr Point kHoveringAt{58, 83};

constexpr Rect kUnderRobot{40, 83, 112, 177}; // DS:0e9a
constexpr Rect kThiefAlone{48, 122, 96, 180}; // DS:0ea2
constexpr std::array<uint16_t, 2> kOwnSounds = {10360, 10395};
constexpr uint16_t kLaunching = 10005;
constexpr uint16_t kFlying = 10400;
constexpr uint16_t kSpeakerFlying = 10020;
constexpr uint16_t kLight = 10022;
constexpr uint16_t kRay = 10030;
constexpr uint16_t kVanishing = 10255;

constexpr int kSayingTicks = 108;
constexpr int kStartTicks = 12; // that a digitised sound of it is ahead of what's seen
constexpr int kGoneTicks = 24;
constexpr int kStandTicks = 72;

} // namespace

// By 0166:11cf.
CaptureRobot::CaptureRobot(Dashboard &dashboard, bool woman)
    : _dashboard(dashboard), _flying(dashboard.screen().load(DataFile::kInterface, kFlyingSet)),
      _near(dashboard.screen().load(DataFile::kInterface, kNearSet)),
      _thief(dashboard.screen().load(DataFile::kInterface, woman ? kWomanSet : kManSet)) {
}

void CaptureRobot::play(Arrest part, const PictureBank &pictures) {
    animate(_dashboard.screen(), _dashboard.sounds(), _dashboard.program().scene(Scene::kArrest).at(size_t(part)),
            pictures, kOwnSounds);
}

// By 0166:0f66.
void CaptureRobot::drawThief(Canvas &canvas, int picture) const {
    canvas.seeThrough(kThiefFoot.x, kThiefFoot.y - _thief[picture].height, _thief[picture]);
}

// By 0166:0fe0.
void CaptureRobot::drawSpot(Canvas &canvas) const {
    canvas.seeThrough(kSpotFoot.x, kSpotFoot.y - _thief[kSpot].height, _thief[kSpot]);
}

void CaptureRobot::capture() {
    Screen &screen = _dashboard.screen();
    Sounds &sounds = _dashboard.sounds();
    screen.canvas().fill(kView, kBlack);
    drawThief(screen.canvas(), kStanding);
    for (const Text text : {Text::kSuspectLocated, Text::kBayDoorsOpen, Text::kRobotLaunched}) {
        _dashboard.say(_dashboard.text(text));
        screen.wait(kSayingTicks);
    }
    _dashboard.clearPanel();
    screen.wait(kSayingTicks);
    _dashboard.playThrough(kLaunching);

    // The thief runs off to the left, and the robot comes that way; then back past it to the right, and it after them.
    const auto wait = [&] {
        if (sounds.digitised())
            screen.wait(kStartTicks);
    };
    play(Arrest::kTurns, _thief);
    play(Arrest::kLooksAbout, _thief);
    play(Arrest::kRunsLeft, _thief);
    _thief.mirror(kRunning, kRunningPictures);
    sounds.play(kFlying);
    wait();
    play(Arrest::kRobotFliesIn, _flying);
    sounds.stop();
    screen.wait(kGoneTicks);
    play(Arrest::kRunsRight, _thief);
    sounds.play(sounds.digitised() ? kFlying : kSpeakerFlying);
    wait();
    play(Arrest::kRobotFollows, _flying);
    if (sounds.digitised()) {
        wait();
        sounds.stop();
    }
    screen.wait(kStandTicks);
    _thief.mirror(kRunning, kRunningPictures);

    play(Arrest::kStops, _thief);
    play(Arrest::kLooksAgain, _thief);
    play(Arrest::kRobotLowers, _near);
    play(Arrest::kLooksAgain, _thief);
    sounds.play(kLight);
    drawSpot(screen.canvas());
    screen.wait(kStandTicks);
    lowerRay();
    for (const Text text : {Text::kRobotLocked, Text::kSuspectTracked}) {
        _dashboard.say(_dashboard.text(text));
        _dashboard.waitToContinue();
    }
}

void CaptureRobot::lowerRay() {
    constexpr Rect kTop{67, 83, 83, 84}; // the ray's first row
    constexpr int kWidens = 4;           // by a pixel on each side after so many rows
    constexpr int kRowTicks = 2;

    Screen &screen = _dashboard.screen();
    Canvas next = screen.canvas();
    Rect row = kTop;
    for (int i = 1; row.top < kUnderRobot.bottom; ++i) {
        next.fill(row, _thief.color(kWhite));
        row.translate(0, 1);
        if (i % kWidens == 0)
            row = grown(row, 1, 0);
    }
    drawThief(next, kCaught);
    next.seeThrough(kHoveringAt.x, kHoveringAt.y, _near[kHovering]);
    drawSpot(next);

    _dashboard.sounds().play(kRay);
    for (int y = kUnderRobot.top; y < kUnderRobot.bottom; ++y) {
        const uint64_t end = screen.after(kRowTicks);
        screen.canvas().copy(next, {kUnderRobot.left, y, kUnderRobot.right, y + 1});
        screen.waitTill(end);
    }
    _dashboard.sounds().stop();
}

void CaptureRobot::showCaught() {
    _dashboard.clearPanel();
    Canvas next;
    drawThief(next, kCaught);
    next.picture(kHoveringAt.x, kHoveringAt.y, _near[kHovering]);
    _dashboard.screen().canvas().copy(next, {kUnderRobot.left, kUnderRobot.top, kUnderRobot.right, kView.bottom});
    _dashboard.screen().wait(kStandTicks);
}

void CaptureRobot::takeAway() {
    showCaught();
    Canvas empty;
    empty.picture(kHoveringAt.x, kHoveringAt.y, _near[kHovering]);
    _dashboard.sounds().play(kVanishing);
    _dashboard.shake(kThiefAlone, kThiefAlone, empty);
    flyOff();
}

void CaptureRobot::letGo(bool warranted) {
    showCaught();
    _dashboard.say(_dashboard.text(Text::kRobotDisengaged));
    flyOff();
    play(Arrest::kLooksAgain, _thief);
    play(Arrest::kRunsLeft, _thief);
    _dashboard.say(_dashboard.text(warranted ? Text::kNoArrest : Text::kFalseArrest));
    _dashboard.waitToContinue();
}

void CaptureRobot::flyOff() {
    Sounds &sounds = _dashboard.sounds();
    sounds.play(sounds.digitised() ? kFlying : kSpeakerFlying);
    play(Arrest::kRobotRises, _near);
    _dashboard.screen().wait(kGoneTicks);
    sounds.stop();
}

} // namespace reluva::carmen
