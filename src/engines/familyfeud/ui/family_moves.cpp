// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/family_moves.h"

namespace reluva::familyfeud {

namespace {

constexpr int kFrameTime = 4;
constexpr int kMiddle = 2; // of the five

void show(Stage &stage, int frame) {
    stage.screen.frame(frame);
    stage.wait(kFrameTime);
}

void standOneByOne(Stage &stage, int family) {
    for (int member = 0; member < kPeoplePerFamily; ++member) {
        stage.screen.member(family, member);
        stage.wait(kFrameTime);
    }
}

} // namespace

// (0x3aec)
void turnToMember(Stage &stage, int family, int member) {
    // The first four frames turn one way and the last four the other, for
    // those on either side of the one who's asked. Three more are in the code itself.
    if (member > 0)
        show(stage, family == 0 ? 5 : 34);
    if (member < kMiddle)
        show(stage, family == 0 ? 17 : 44);
    if (member > kMiddle)
        show(stage, family == 0 ? 14 : 47);
    const auto frames = stage.program().turningFrames(family);
    const size_t oneSide = size_t(kPeoplePerFamily - 1 - member);
    for (size_t i = 0; i < frames.size() / 2; ++i)
        show(stage, frames[i < oneSide ? i : i + frames.size() / 2]);
}

void turnTogether(Stage &stage, int family) {
    turnToMember(stage, family, kMiddle);
}

// (0x3b97)
void react(Stage &stage, int family, bool glad) {
    constexpr int kPause = 2;
    stage.screen.family(family);
    stage.wait(kPause);
    standOneByOne(stage, family);
    for (const int frame : glad ? stage.program().gladFrames(family) : stage.program().sorryFrames(family))
        show(stage, frame);
    standOneByOne(stage, family);
    stage.wait(kPause);
    stage.screen.family(family);
}

} // namespace reluva::familyfeud
