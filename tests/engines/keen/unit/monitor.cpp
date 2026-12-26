// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests of the monitor that the games are shown on: the border round the
// picture, there while it isn't black.

#include "common/headless_system.h"
#include "engines/keen/monitor.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <numeric>

namespace {

using namespace reluva;
using keen::Monitor;

class ShownSystem : public HeadlessSystem {
public:
    void setPalette(const Color *colors, int start, int count) override {
        std::copy_n(colors, count, palette.begin() + start);
    }
    void updateScreen(const Surface &surface) override { screen = surface; }

    std::array<Color, 256> palette = {};
    Surface screen;
};

bool isColor(const Color &color, int r, int g, int b) {
    return color.r == r && color.g == g && color.b == b;
}

void testBorder() {
    ShownSystem system;
    Monitor monitor(system, {});
    CHECK(!monitor.start());
    CHECK(system.width() == 320 && system.height() == 200);
    std::array<uint8_t, 16> colors;
    std::iota(colors.begin(), colors.end(), uint8_t(0));
    monitor.setColors(colors);
    monitor.row(0)[0] = 1;
    monitor.row(199)[319] = 2;

    monitor.setBorder(3);
    CHECK(system.width() == 336 && system.height() == 212);
    CHECK(system.screen.w == 336 && system.screen.h == 212);
    CHECK(system.screen.row(6)[8] == 1 && system.screen.row(205)[327] == 2);
    CHECK(system.screen.row(5)[8] == 16 && system.screen.row(6)[7] == 16 && system.screen.row(211)[335] == 16);
    CHECK(isColor(system.palette[16], 0, 170, 170));
    monitor.setBorder(0xe);
    CHECK(isColor(system.palette[16], 170, 85, 0));
    CHECK(system.width() == 336 && monitor.row(0)[0] == 1);

    // A value that only sets bits that do nothing is black too.
    monitor.setBorder(8);
    CHECK(system.width() == 320 && system.height() == 200);
    CHECK(system.screen.row(0)[0] == 1 && system.screen.row(199)[319] == 2);
}

void testWithout() {
    ShownSystem system;
    Monitor monitor(system, {{keen::kBorderSetting, "0"}});
    CHECK(!monitor.start());
    monitor.setBorder(3);
    CHECK(monitor.border() == 3);
    CHECK(system.width() == 320 && system.screen.w == 320);
}

} // namespace

static const reluva::test::Suite kSuite("keen.unit.monitor",
                                        {
                                            {"the border", [](const std::filesystem::path &) { testBorder(); }},
                                            {"without it", [](const std::filesystem::path &) { testWithout(); }},
                                        });
