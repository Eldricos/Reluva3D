// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/opening.h"

#include "common/events.h"

#include <cstdint>

namespace reluva::cluemd {

namespace {

constexpr uint64_t kSceneMs = 5000;
// The dark in which the murder is done: 69 frames, at 60 a second (013a:000d).
constexpr uint64_t kMurderMs = 1150;

// False once the player wants to leave.
bool hold(Stage &stage, uint64_t ms) {
    using enum Input::Kind;
    const uint64_t until = stage.now() + ms;
    for (;;) {
        const Input input = stage.next(until);
        if (input.kind == kLeave)
            return false;
        if (input.kind == kNone || input.kind == kPress ||
            (input.kind == kKey && (input.key == key::kReturn || input.key == key::kEscape)))
            return true;
    }
}

} // namespace

void showOpening(Stage &stage, const Pictures &pictures) {
    for (const Screen screen : {kTitleScreen, kAliveScreen, kDeadScreen}) {
        stage.canvas().clear();
        if (screen == kDeadScreen && !hold(stage, kMurderMs))
            return;
        stage.canvas().picture(pictures.screens[screen], 0, 0);
        if (!hold(stage, kSceneMs))
            return;
    }
}

} // namespace reluva::cluemd
