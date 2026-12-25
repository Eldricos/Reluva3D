// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/opening.h"

#include <cstdint>

namespace reluva::cluemd {

namespace {

constexpr uint64_t kSceneMs = 5000;
// The dark in which the murder is done (013a:000d).
constexpr uint64_t kMurderMs = frames(69);

} // namespace

void showOpening(Stage &stage, const Pictures &pictures) {
    for (const Screen screen : {kTitleScreen, kAliveScreen, kDeadScreen}) {
        stage.canvas().clear();
        if (screen == kDeadScreen && stage.hold(kMurderMs) == Stage::Held::kLeave)
            return;
        stage.canvas().picture(pictures.screens[screen], 0, 0);
        if (stage.hold(kSceneMs) == Stage::Held::kLeave)
            return;
    }
}

} // namespace reluva::cluemd
