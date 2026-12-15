// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: a level played from its script, warp to warp,
// in a folder of its own with hot spots but no pictures.

#include "engines/phoenixvr/game/game.h"

#include "audio/wav.h"

#include "tests/support/test.h"

#include <cmath>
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
                            "\tgauge_show(x)\r\n"
                            "\tgauge_show(y)\r\n"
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
        unknown += r.find("'gauge_show' isn't known yet") != std::string::npos;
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

const char *const kSprites = "[var]:V\r\n"
                             "[var]:HIT = 0\r\n"
                             "[var]:EV = 0\r\n"
                             "[warp]:s.vr\r\n"
                             "[test]:-1\r\n"
                             "\tSprite_Load(dot, dot.tga)\r\n"
                             "\tSprite_LoadV(V, dot.tga)\r\n"
                             "\tSprite_Warp(0, dot, 0, 90, 0, 0, 0, 15)\r\n"
                             "\tSprite_ScreenV(3, V, 100, 100)\r\n"
                             "\tSprite_Screen(4, nothing, 1, 1)\r\n"
                             "\tEvent(5)\r\n"
                             "\tEvent(5, _IN_EVENT)\r\n"
                             "[test]:5\r\n"
                             "\tadd(EV, EV, 1)\r\n"
                             "[in]\r\n"
                             "\tadd(EV, EV, 10)\r\n"
                             "[stest]:0\r\n"
                             "\tHIT = 1\r\n"
                             "\tSprite_Warp(0)\r\n";

// A 2 x 2 Targa picture, 32 bits, its rows from the top.
std::vector<uint8_t> targa() {
    std::vector<uint8_t> t = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 32, 0x28};
    for (int i = 0; i < 4; i++)
        t.insert(t.end(), {0, 0, 255, 255});
    return t;
}

void testSprites(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kSprites, std::strlen(kSprites));
    const std::vector<uint8_t> dot = targa();
    write(game / "level1" / "dot.tga", dot.data(), dot.size());
    Game g;
    CHECK(!g.start(game, "level1"));
    CHECK(g.interpreter().variable("V") == 0.0f && g.interpreter().variable("EV") == 11.0f);
    const Shown *warp = g.sprites().slot(true, 0);
    CHECK(warp && warp->sprite >= 0 && std::abs(warp->y - 1.5707964f) < 1e-5f);
    CHECK(g.sprites().slot(false, 3)->sprite >= 0 && g.sprites().slot(false, 4)->sprite == -1);
    g.step(false);
    CHECK(g.over() && g.interpreter().variable("HIT") == 0.0f);
    g.step(true); // no hot spot, so the sprite's [stest] takes the click
    CHECK(g.interpreter().variable("HIT") == 1.0f && g.sprites().slot(true, 0)->sprite == -1);
    bool reported = false;
    for (const std::string &r : g.takeReports())
        reported = reported || r.find("no sprite 'nothing'") != std::string::npos;
    CHECK(reported);
}

const char *const kMessages = "[warp]:m.vr\r\n"
                              "[test]:-1\r\n"
                              "\tDisplay_Message(2, 1)\r\n"
                              "\tsh_play_sound(drip.wav, 100, 0)\r\n"
                              "\tsh_play_sound(DRIP.wav)\r\n" // played over and over already: not again
                              "\tsh_play_music(m.wav, MUSIC, 0)\r\n"
                              "[test]:7\r\n"
                              "\tsh_stop_sound(drip.wav)\r\n"
                              "\tsh_play_sound(drip.wav)\r\n"
                              "\tsh_play_sound(drip.wav)\r\n"
                              "\tsh_play_music(M.wav)\r\n" // the music it played last: not again
                              "\tDisplay_Message(2)\r\n"   // shown once only
                              "[test]:8\r\n"
                              "\tsh_stop_music(x)\r\n"
                              "\tsh_play_music(m.wav)\r\n"
                              "\tDisplay_Message(1, 0)\r\n"
                              "\tDisplay_Message(0)\r\n";

void writeWav(const std::filesystem::path &file) {
    audio::Sound sound;
    sound.rate = 11025;
    sound.channels = 1;
    sound.samples.assign(100, 0);
    const std::vector<uint8_t> wav = audio::encodePcmWav(sound);
    write(file, wav.data(), wav.size());
}

void testMessagesAndSounds(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kMessages, std::strlen(kMessages));
    const char msgs[] = "one\r\ntwo&1";
    write(game / "level1" / "data" / "EN" / "msgs.txt", msgs, std::strlen(msgs));
    writeWav(game / "level1" / "drip.wav");
    writeWav(game / "level1" / "m.wav");
    writeWav(game / "level1" / "data" / "EN" / "voice" / "0002.wav");
    Game g;
    CHECK(!g.start(game, "level1"));
    CHECK(g.messages().shown() && g.sounds().playing("data/EN/voice/0002.wav") == 1);
    CHECK(g.sounds().playing("drip.wav") == 1 && g.sounds().music() == "m.wav");
    bool reported = false;
    for (const std::string &r : g.takeReports())
        reported = reported || r.find("Courier8_14.tga") != std::string::npos;
    CHECK(reported); // the font isn't there; the message is shown all the same
    g.step(false, 0.6f);
    CHECK(g.messages().shown());
    g.step(false, 0.6f);
    CHECK(!g.messages().shown());
    g.interpreter().event(*g.warp(), 7, 2);
    CHECK(g.sounds().playing("drip.wav") == 2 && !g.messages().shown());
    g.interpreter().event(*g.warp(), 8, 2);
    CHECK(g.sounds().musicPlaying() && !g.messages().shown());
}

const char *const kItems = "[var]:HELD = 0\r\n"
                           "[var]:KEY = 0\r\n"
                           "[var]:ROPE = 0\r\n"
                           "[warp]:room.vr\r\n"
                           "[test]:-1\r\n"
                           "\tAdd_Item(KEY, 1)\r\n"
                           "\tAdd_Item(ROPE, 2)\r\n"
                           "\tTake_Item(KEY)\r\n"
                           "\tHELD = KEY\r\n"
                           "\tUse_Item(KEY)\r\n"
                           "\tTake_Item(ROPE)\r\n"
                           "\tUse_Item(ROPE, 0)\r\n"
                           "[test]:7\r\n"
                           "\tLock()\r\n"
                           "\tDisplay(1, 7)\r\n" // not while locked
                           "\tUnlock()\r\n"
                           "\tDisplay(1, 9)\r\n"
                           "[test]:8\r\n"
                           "\tDisplay(0)\r\n"
                           "\tDisplay(1, 7)\r\n"
                           "[warp]:inventory.vr\r\n"
                           "[test]:-1\r\n"
                           "[test]:0\r\n"
                           "\tDisplay(0)\r\n";

void testItems(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kItems, std::strlen(kItems));
    Game g;
    CHECK(!g.start(game, "level1"));
    const Interpreter &in = g.interpreter();
    CHECK(in.variable("HELD") == 2.0f && in.variable("KEY") == 3.0f && in.variable("ROPE") == 1.0f);
    CHECK(g.panels().current() == Panels::kFrame && g.inventory().shown().size() == 1);
    g.interpreter().event(*g.warp(), 7, 2);
    g.step(false);
    CHECK(g.warp()->picture == "room.vr" && g.panels().current() == 9);
    bool reported = false;
    for (const std::string &r : g.takeReports())
        reported = reported || r.find("panel 9 isn't known yet") != std::string::npos;
    CHECK(reported);
    g.interpreter().event(*g.warp(), 8, 2);
    g.step(false);
    CHECK(g.warp()->picture == "inventory.vr" && g.panels().current() == Panels::kInventory);
    g.interpreter().event(*g.warp(), 0, 2);
    g.step(false);
    CHECK(g.warp()->picture == "room.vr" && g.panels().current() == Panels::kFrame);
}

const char *const kMovies = "[var]:N = 0\r\n"
                            "[warp]:m.vr\r\n"
                            "[test]:-1\r\n"
                            "\tsh_play_movie(Clip.4XM)\r\n"
                            "\tN = 1\r\n"
                            "\tplay_movie(logos.4xm)\r\n"
                            "\tsh_play_movie(gone.4xm)\r\n";

void testMovies(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kMovies, std::strlen(kMovies));
    write(game / "level1" / "clip.4xm", "x", 1);
    write(game / "logos.4xm", "x", 1);
    Game g;
    std::vector<std::filesystem::path> played;
    // The lines after a movie run once it's over.
    bool before = false;
    g.setMoviePlayer([&](const std::filesystem::path &file) {
        played.push_back(file);
        before = before || g.interpreter().variable("N") == 0.0f;
    });
    CHECK(!g.start(game, "level1"));
    CHECK(played.size() == 2 && before && g.interpreter().variable("N") == 1.0f);
    CHECK(played.size() == 2 && played[0] == game / "level1" / "clip.4xm" && played[1] == game / "logos.4xm");
    bool reported = false;
    for (const std::string &r : g.takeReports())
        reported = reported || r.find("no movie gone.4xm") != std::string::npos;
    CHECK(reported);
}

} // namespace

static const reluva::test::Suite
    kSuite("phoenixvr.unit.game",
           {
               {"walk", [](const std::filesystem::path &tmp) { testWalk(tmp); }},
               {"sprites", [](const std::filesystem::path &tmp) { testSprites(tmp); }},
               {"messages and sounds", [](const std::filesystem::path &tmp) { testMessagesAndSounds(tmp); }},
               {"items", [](const std::filesystem::path &tmp) { testItems(tmp); }},
               {"movies", [](const std::filesystem::path &tmp) { testMovies(tmp); }},
           });
