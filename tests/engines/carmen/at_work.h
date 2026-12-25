// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// An agent at work on cases in the Chronoskimmer of a made-up Carmen
// Sandiego (install.h).

#include "engines/carmen/tools/sleuth.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <filesystem>
#include <optional>

namespace reluva::carmen {

struct MadeUpGame {
    GameData made;
    explicit MadeUpGame(const std::filesystem::path &dir) { CHECK(!made.open({test::makeCarmen(dir, true)}, dir)); }
};

struct AtWork : MadeUpGame, Sleuth {
    explicit AtWork(const std::filesystem::path &tmp, int rank = 0, int cases = 0, int seed = 5)
        : MadeUpGame(tmp / "game"),
          Sleuth(made, tmp / "saves", {"Ada", uint8_t(rank), uint8_t(cases), 0}, uint32_t(seed)) {}

    // The steps have to be as many as it takes.
    std::optional<Next> work() {
        const std::optional<Next> after = Sleuth::work();
        CHECK(!after || steps.empty());
        return after;
    }
    int cases() const { return agency.agents().at(0).cases; }
    // Whether the thief's among those of the next cases, which are all of the others for a beginner.
    bool comesBack() {
        const int thief = theCase->thief();
        bool back = false;
        for (int i = 0; i < kSuspects - 2; ++i) {
            CHECK(!theCase->begin(0, 0));
            back = back || theCase->thief() == thief;
        }
        return back;
    }
};

} // namespace reluva::carmen
