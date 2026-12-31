// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The launcher's display profile editor (gui/launcher_display.cpp): its
// rows, one for each key a profile holds, and the names profiles may take.
//
//   reluva-tests gui.unit.display_profiles

#include "common/settings.h"
#include "gui/launcher_parts.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

using namespace reluva;

namespace {

void testRows() {
    const auto rows = launcher_parts::displayProfileRows();
    // Each of the profile's keys once, in the shared page's order.
    for (const char *key : settings::lookKeys()) {
        int found = 0;
        for (const GameOption &row : rows)
            found += row.key == key;
        CHECK(found == 1);
    }
    CHECK(rows.size() == settings::lookKeys().size());
    for (const GameOption &row : rows) {
        const bool percent = row.key != settings::kPixels && row.key != settings::kShaderScaling &&
                             row.key != settings::kCrtPreset && row.key != settings::kMaskType &&
                             row.key != settings::kDoubleScan && row.key != settings::kInterlace &&
                             row.key != settings::kRendererLook;
        CHECK(bool(row.slider) == percent);
        CHECK(percent || !row.choices.empty());
        if (row.key == settings::kBrightness)
            CHECK(row.slider->lowest == 50 && row.slider->highest == 200 && row.slider->defaultValue == 100);
        if (row.key == settings::kCurvature)
            CHECK(row.slider->lowest == 0 && row.slider->highest == 100 && row.slider->defaultValue == 0);
    }
}

// The shared page's look rows: the first choice is what's shown as the
// default, so it has to be what an unset key reads as.
void testDefaults() {
    const auto &keys = settings::lookKeys();
    for (const GameOption &row : launcher_parts::sharedSettings()) {
        if (row.choices.empty() ||
            std::find_if(keys.begin(), keys.end(), [&](const char *k) { return row.key == k; }) == keys.end())
            continue;
        const bool same = settings::display({{row.key, row.choices.front().first}}) == DisplayOptions{};
        if (!same)
            std::printf("  %s's first choice, %s, isn't its default\n", row.key.c_str(),
                        row.choices.front().first.c_str());
        CHECK(same);
    }
}

void testNames() {
    CHECK(launcher_parts::profileNameFree("Arcade 2", {"TV"}));
    CHECK(!launcher_parts::profileNameFree("TV", {"TV"}));
    CHECK(!launcher_parts::profileNameFree("", {}));
    CHECK(!launcher_parts::profileNameFree("none", {}) && !launcher_parts::profileNameFree("default", {}));
    CHECK(!launcher_parts::profileNameFree("a/b", {}) && !launcher_parts::profileNameFree("x=y", {}));
}

} // namespace

static const test::Suite kSuite("gui.unit.display_profiles",
                                {{"rows", [](const std::filesystem::path &) { testRows(); }},
                                 {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                 {"names", [](const std::filesystem::path &) { testNames(); }}});
