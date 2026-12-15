// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: a level played from its script, warp to warp,
// in a folder of its own with hot spots but no pictures.

#include "engines/phoenixvr/game/game.h"

#include "tests/support/test.h"

#include <cstring>
#include <fstream>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

const char *const kScript = "[var]:N = 0\r\n"
                            "[warp]:start.vr, start.tst\r\n"
                            "[test]:-1\r\n"
                            "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                            "\tsh_goto_warp(B.VR)\r\n"
                            "\tN = 1\r\n"
                            "[warp]:b.vr, b.tst\r\n"
                            "[test]:-1\r\n"
                            "\tadd(N, N, 10)\r\n"
                            "\tsh_goto_warp(b.vr)\r\n" // where it is: nothing
                            "\tplay_movie(x.4xm)\r\n"
                            "\tplay_movie(y.4xm)\r\n"
                            "[test]:0\r\n"
                            "\tsh_goto_warp(c.vr)\r\n"
                            "[warp]:c.vr\r\n"
                            "[test]:-1\r\n"
                            "\tgo_back()\r\n"
                            "\tN = 100\r\n";

void write(const std::filesystem::path &file, const void *data, size_t size) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary).write(static_cast<const char *>(data), std::streamsize(size));
}

void testWalk(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "Level1" / "Script.lst", kScript, std::strlen(kScript));
    // One hot spot round where the view looks at first: yaw 0, level.
    const float spot[] = {5.9f, 0.4f, 1.9f, 1.3f};
    write(game / "Level1" / "b.tst", spot, sizeof(spot));

    Game g;
    const Error err = g.start(game, "level1");
    CHECK(!err);
    if (err)
        return;
    CHECK(g.warp() && g.warp()->picture == "b.vr");
    CHECK(g.interpreter().variable("N") == 11.0f);
    const std::vector<std::string> reports = g.takeReports();
    CHECK(!reports.empty() && reports[0] == "no picture start.vr");
    int unknown = 0;
    for (const std::string &r : reports)
        unknown += r.find("'play_movie' isn't known yet") != std::string::npos;
    CHECK(unknown == 1);

    g.step(false);
    CHECK(g.look().mode() == PointerMode::kStatic && g.spotUnderPointer() == 0);
    g.step(true); // to c, which goes back
    CHECK(g.warp() && g.warp()->picture == "b.vr" && g.interpreter().variable("N") == 21.0f);
    CHECK(!g.goTo("nowhere.vr") && g.warp()->picture == "b.vr");

    Surface out;
    out.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
    out.pixels[0] = 9;
    g.draw(out);
    CHECK(out.pixels[0] == 0);

    CHECK(g.start(tmp / "none", "level1"));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.game",
                                        {
                                            {"walk", [](const std::filesystem::path &tmp) { testWalk(tmp); }},
                                        });
