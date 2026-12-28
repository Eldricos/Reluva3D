// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: a level played from its script, warp to warp,
// in a folder of its own with hot spots but no pictures.

#include "engines/phoenixvr/game/game.h"

#include "audio/wav.h"
#include "common/bytes.h"
#include "common/stream.h"
#include "engines/phoenixvr/formats/save.h"
#include "image/image.h"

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
                            "\t[ifand]:N<20\r\n"
                            "\tsh_goto_warp(b.vr)\r\n" // where it is: loaded again
                            "\t[endif]\r\n"
                            "\tno_such_command(x)\r\n"
                            "\tno_such_command(y)\r\n"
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
    CHECK(g.interpreter().variable("N") == 21.0f);
    const std::vector<std::string> reports = g.takeReports();
    CHECK(!reports.empty() && reports[0] == "no picture start.vr");
    int unknown = 0;
    for (const std::string &r : reports)
        unknown += r.find("'no_such_command' isn't known yet") != std::string::npos;
    CHECK(unknown == 1);

    g.step(false);
    CHECK(g.look().mode() == PointerMode::kStatic && g.spotUnderPointer() == 0);
    g.step(true); // to c, which goes back
    CHECK(g.warp() && g.warp()->picture == "b.vr" && g.interpreter().variable("N") == 31.0f);
    CHECK(!g.goTo("nowhere.vr") && g.warp()->picture == "b.vr");

    Surface out;
    out.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
    out.pixels[0] = 9;
    g.draw(out);
    CHECK(out.pixels[0] == 0);
    out.pixels[0] = 9;
    g.draw(out, 0.5f); // between steps, as the display refreshes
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
                             "\tSprite_Screen(110, GameFailed, 1, 1)\r\n"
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
    // One of the game's own sprites, which any level can show.
    write(game / "data" / "EN" / "Sprites" / "GameFailedTransp.tga", dot.data(), dot.size());
    Game g;
    CHECK(!g.start(game, "level1"));
    CHECK(g.interpreter().variable("V") == 0.0f && g.interpreter().variable("EV") == 11.0f);
    CHECK(g.sprites().slot(false, 110)->sprite >= 0);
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
    // A panel shown empties the screen's slots up to 100.
    CHECK(g.display(Panels::kMainMenu, true));
    CHECK(g.sprites().slot(false, 3)->sprite == -1 && g.sprites().slot(false, 110)->sprite >= 0);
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
                              "\tPlay_Sound(drip.wav, 50, 0)\r\n" // the engine's own: none kept, so twice
                              "\tPlay_Sound(DRIP.wav, 50, 0)\r\n"
                              "\tDisplay_Message(1, 0)\r\n"
                              "\tDisplay_Message(0)\r\n"
                              "[test]:9\r\n"
                              "\tDisplay_Message(1, 0)\r\n";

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
    CHECK(g.sounds().musicPlaying() && !g.messages().shown() && g.sounds().playing("drip.wav") == 4);
    // A panel shown takes the message away with the screen's slots, as the recordings show.
    g.interpreter().event(*g.warp(), 9, 2);
    CHECK(g.messages().shown());
    CHECK(g.display(Panels::kMainMenu, true) && !g.messages().shown());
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
                           "\tDisplay(1, 10)\r\n"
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
    // The frame's buttons by name, where they are.
    const Button *bag = g.panels().findButton("inventory");
    CHECK(bag && bag->x == 65 && bag->y == 425 && !g.panels().findButton("b_newgame"));
    g.interpreter().event(*g.warp(), 7, 2);
    g.step(false);
    CHECK(g.warp()->picture == "room.vr" && g.panels().current() == 10);
    // The plain panel, as level 4's letters' board has it: shown, empty, and nothing reported.
    bool reported = false;
    for (const std::string &r : g.takeReports())
        reported = reported || r.find("panel 10") != std::string::npos;
    CHECK(!reported);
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
                            "\tsh_play_movie(Clip.4XM,2)\r\n"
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
    std::vector<int> tracks;
    g.setMoviePlayer([&](const std::filesystem::path &file, int track) {
        played.push_back(file);
        tracks.push_back(track);
        before = before || g.interpreter().variable("N") == 0.0f;
    });
    CHECK(!g.start(game, "level1"));
    CHECK(played.size() == 2 && before && g.interpreter().variable("N") == 1.0f);
    CHECK(played.size() == 2 && played[0] == game / "level1" / "clip.4xm" && played[1] == game / "logos.4xm");
    CHECK(tracks == std::vector<int>({2, 0}));
    bool reported = false;
    for (const std::string &r : g.takeReports())
        reported = reported || r.find("no movie gone.4xm") != std::string::npos;
    CHECK(reported);
}

const char *const kMenus = "[var]:A = 0\r\n"
                           "[var]:LOOPS = 0\r\n"
                           "[warp]:room.vr\r\n"
                           "[test]:-1\r\n"
                           "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                           "\tDisplay_Message(1, 0)\r\n"
                           "[test]:5\r\n"
                           "\tDisplay_Message(0)\r\n"
                           "\tDisplay_Message(2, 0)\r\n"
                           "\tDisplay_Message(3, 0)\r\n"
                           "\tsh_goto_warp(Letter_Inventory.vr)\r\n"
                           "[test]:6\r\n"
                           "\tCall(7)\r\n"
                           "[test]:7\r\n"
                           "\tadd(LOOPS, LOOPS, 1)\r\n"
                           "\tCall(7)\r\n" // to no end: cut short
                           "[test]:8\r\n"
                           "\tMain_Menu()\r\n"
                           "\tA = 1\r\n"
                           "[warp]:General_Menu.vr\r\n"
                           "[test]:-1\r\n"
                           "[warp]:Notes_Menu.vr\r\n"
                           "[test]:-1\r\n"
                           "[warp]:Options_Menu.vr\r\n"
                           "[test]:-1\r\n"
                           "[warp]:letter_inventory.vr, letter_inventory.tst\r\n"
                           "[test]:-1\r\n"
                           "[test]:0\r\n"
                           "\tDisplay(0)\r\n";

// Moves the static pointer to (x, y) of the 640 x 480 screen from (fromX, fromY): 1.6 and 1.2 a step.
void pointTo(Game &g, int fromX, int fromY, int x, int y) {
    g.moveMouse(int(std::lround((x - fromX) / 1.6)), int(std::lround((y - fromY) / 1.2)));
}

// A click where the pointer is: pressed in a step, let go in the next, as the buttons take it.
void click(Game &g) {
    g.setButtons(true, false);
    g.step(true);
    g.setButtons(false, false);
    g.step(false);
}

void testMenus(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kMenus, std::strlen(kMenus));
    const char msgs[] = "one\r\n\r\nthree";
    write(game / "level1" / "data" / "EN" / "msgs.txt", msgs, std::strlen(msgs));
    // The letters' way back, at the bottom left as the game's: under the frame's bag.
    const float back[] = {5.58f, 5.79f, 1.29f, 1.05f};
    write(game / "level1" / "letter_inventory.tst", back, sizeof(back));
    Game g;
    CHECK(!g.start(game, "level1"));
    CHECK(g.notebook().entries().size() == 1 && g.notebook().entries()[0].message == 0);
    g.step(false);
    // The frame's notebook opens the general menu, on its own warp.
    pointTo(g, 320, 240, 155, 429);
    click(g);
    CHECK(g.panels().current() == Panels::kGeneralMenu && g.warp()->picture == "General_Menu.vr");
    pointTo(g, 155, 429, 387, 118); // its notes
    click(g);
    CHECK(g.panels().current() == Panels::kNotebook && g.warp()->picture == "Notes_Menu.vr");
    pointTo(g, 387, 118, 476, 455); // back to the menu
    click(g);
    CHECK(g.panels().current() == Panels::kGeneralMenu && g.warp()->picture == "General_Menu.vr");
    pointTo(g, 476, 455, 257, 327); // options
    click(g);
    CHECK(g.panels().current() == Panels::kOptions && g.messagesOn());
    pointTo(g, 257, 327, 359, 250); // its check box: the messages off
    click(g);
    CHECK(!g.messagesOn());
    // The filter's slider: 1 at first, its last step at the track's right end.
    CHECK(g.filter() == 1);
    pointTo(g, 359, 250, 420, 161);
    click(g);
    CHECK(g.filter() == 2 && g.panels().filterStep() == 2);
    pointTo(g, 420, 161, 319, 373);
    click(g);
    // Quitting asks first; while the box is shown the menu under it takes no click.
    pointTo(g, 319, 373, 317, 396);
    click(g);
    CHECK(g.panels().asking() == Ask::kQuit && !g.quitAsked());
    pointTo(g, 317, 396, 388, 326);
    click(g);
    CHECK(g.panels().current() == Panels::kGeneralMenu && g.panels().asking() == Ask::kQuit);
    pointTo(g, 388, 326, 354, 267); // its Cancel
    click(g);
    CHECK(g.panels().asking() == Ask::kNone && !g.quitAsked());
    pointTo(g, 354, 267, 388, 326); // and out of the menu
    click(g);
    CHECK(g.panels().current() == Panels::kFrame && g.warp()->picture == "room.vr");
    // With the messages off, one is noted but not shown; one without text isn't noted.
    g.interpreter().event(*g.warp(), 5, 2);
    CHECK(!g.messages().shown() && g.notebook().entries().size() == 2 && g.notebook().entries()[1].message == 2);
    // A panel's warp opens the panel.
    g.step(false);
    CHECK(g.panels().current() == Panels::kLetters && g.warp()->picture == "letter_inventory.vr");
    // Closed by a press over the frame's bag, let go there once the room is back: taking the letters away
    // forgot the press, so the bag doesn't take it. A press after it does.
    pointTo(g, 388, 326, 65, 425);
    g.setButtons(true, false);
    g.step(true);
    CHECK(g.warp()->picture == "room.vr");
    g.step(false);
    g.setButtons(false, false);
    g.step(false);
    CHECK(g.panels().current() == Panels::kFrame && g.warp()->picture == "room.vr");
    click(g);
    CHECK(g.panels().current() == Panels::kInventory);
    CHECK(g.display(Panels::kInventory, false) && g.panels().current() == Panels::kFrame);
    g.interpreter().event(*g.warp(), 6, 2);
    bool cut = false;
    for (const std::string &r : g.takeReports())
        cut = cut || r.find("Call nested more than 64 deep") != std::string::npos;
    CHECK(cut && g.interpreter().variable("LOOPS") == 64.0f);
    g.interpreter().event(*g.warp(), 8, 2);
    CHECK(g.menuAsked() && g.ended() && g.interpreter().variable("A") == 0.0f);
    // A new game empties the notebook; a script of the game's own folder starts with no panel.
    g.newGame();
    CHECK(g.notebook().entries().empty());
    write(game / "Script.lst", kMenus, std::strlen(kMenus));
    CHECK(!g.start(game, "", "Script.lst") && g.panels().current() == -1 && !g.menuAsked());
}

void testButtons() {
    Button b;
    b.x = 100;
    b.y = 100;
    b.halfWidth = 10;
    b.halfHeight = 10;
    // Over it, then held; let go over it, a click.
    CHECK(!b.track(105, 100, false) && b.hovered && !b.held);
    CHECK(!b.track(105, 100, true) && b.hovered && b.held);
    CHECK(b.track(105, 100, false) && !b.hovered && !b.held);
    // Held and taken off it while still pressed, nothing.
    CHECK(!b.track(100, 100, true) && b.held);
    CHECK(!b.track(200, 100, true) && !b.hovered && !b.held);
    CHECK(!b.track(100, 100, false));
    // Let go in the frame it left, it's still held, and clicks when the pointer comes back.
    CHECK(!b.track(100, 100, true));
    CHECK(!b.track(200, 100, false) && b.held);
    CHECK(b.track(100, 100, false));
    // A check box is never over.
    b.check = true;
    CHECK(!b.track(100, 100, true) && !b.hovered && b.held);
    CHECK(b.track(100, 100, false) && !b.hovered);
}

void testSlider() {
    Slider s;
    s.x = 357;
    s.y = 161;
    s.halfWidth = 77;
    s.halfHeight = 6;
    s.steps = 3;
    s.step = 1;
    CHECK(s.knobMiddle() == std::make_pair(357, 164));
    // Only over it, nothing; pressed, the step under the pointer.
    CHECK(!s.trackMouse(295, 161, false) && !s.held && s.step == 1);
    CHECK(s.trackMouse(295, 161, true) && s.held && s.step == 0 && s.knobMiddle().first == 290);
    // Dragged while held; the right end is the last step.
    CHECK(s.trackMouse(424, 165, true) && s.step == 2 && s.knobMiddle().first == 424);
    CHECK(!s.trackMouse(424, 165, false) && !s.held);
    // Off the track, by the ends' 10 or by height, it takes nothing.
    CHECK(!s.contains(284, 161) && !s.contains(357, 168) && s.contains(290, 155));
    CHECK(!s.trackMouse(284, 161, true) && !s.held && s.step == 2);
}

void testQuit(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kMenus, std::strlen(kMenus));
    Game g;
    CHECK(!g.start(game, "level1"));
    g.step(false);
    pointTo(g, 320, 240, 155, 429);
    click(g);
    pointTo(g, 155, 429, 317, 396);
    click(g);
    // The box's OK leaves.
    pointTo(g, 317, 396, 286, 267);
    click(g);
    CHECK(g.quitAsked() && g.panels().asking() == Ask::kNone);
}

const char *const kSaves = "[var]:LOADMODE=0\r\n"
                           "[var]:MUSIC_TYPE=0\r\n"
                           "[var]:MUSIC=0\r\n"
                           "[var]:A = 0\r\n"
                           "[var]:TEXT_NEWS1\r\n"
                           "[warp]:black.vr\r\n"
                           "[test]:-1\r\n"
                           "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                           "\tload_letters()\r\n"
                           "\tload_context()\r\n"
                           "\t[IFAND]:LOADMODE=0\r\n"
                           "\t\tsh_goto_warp(room.vr)\r\n"
                           "\t[ENDIF]\r\n"
                           "[warp]:room.vr\r\n"
                           "[test]:-1\r\n"
                           "\tAdd_Item(I_KEY, 1)\r\n"
                           "\tAdd_Item(I_BANDAGE, 2)\r\n"
                           "\tDisplay_Message(1, 0)\r\n"
                           "\tsh_play_music(tune.wav)\r\n"
                           "[test]:0\r\n"
                           "\tA = 5\r\n"
                           "[test]:1\r\n"
                           "\tTEXT_NEWS1 = 1\r\n"
                           "\tsh_goto_warp(LoadBack.vr)\r\n"
                           "[warp]:hall.vr\r\n"
                           "[test]:-1\r\n"
                           "[warp]:General_Menu.vr\r\n"
                           "[test]:-1\r\n"
                           "[warp]:Load_Menu.vr\r\n"
                           "[test]:-1\r\n"
                           "[warp]:LoadBack.vr\r\n"
                           "[test]:-1\r\n"
                           "\tdisplay(0)\r\n"
                           "\tsave_context()\r\n"
                           "\tend()\r\n";

const char *const kMenuScript = "[warp]:Main_Menu.vr\r\n"
                                "[test]:-1\r\n"
                                "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                                "[warp]:Load_Menu.vr\r\n"
                                "[test]:-1\r\n"
                                "[warp]:LoadBack.vr\r\n"
                                "[test]:-1\r\n"
                                "\tEnd_Script()\r\n";

void testShortFolder() {
    // As game.exe takes its folder: short names, as Windows makes the first for each long one.
    CHECK(shortWindowsFolder("C:\\Program Files\\Dreamcatcher\\The Mystery of the Mummy") ==
          "C:\\PROGRA~1\\DREAMC~1\\THEMYS~1\\");
    CHECK(shortWindowsFolder("C:\\PROGRA~1\\DREAMC~1\\THEMYS~1\\") == "C:\\PROGRA~1\\DREAMC~1\\THEMYS~1\\");
    CHECK(shortWindowsFolder("e:/games/Mummy/GAME.EXE") == "e:\\games\\Mummy\\");
    CHECK(shortWindowsFolder("C:\\Sherlock.Holmes\\a+b\\x.y.z") == "C:\\SHERLO~1.HOL\\A_B~1\\XY~1.Z\\");
}

void testSaves(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kSaves, std::strlen(kSaves));
    write(game / "level2" / "script.lst", kSaves, std::strlen(kSaves));
    write(game / "Script.lst", kMenuScript, std::strlen(kMenuScript));
    const char msgs[] = "one&2\r\ntwo";
    write(game / "level1" / "data" / "EN" / "msgs.txt", msgs, std::strlen(msgs));
    Game g;
    g.setSaveFolder(tmp / "saves");
    CHECK(!g.start(game, "level1") && g.level() == 0 && g.warp()->picture == "room.vr");
    g.interpreter().event(*g.warp(), 0, 2);
    CHECK(g.goTo("hall.vr"));
    g.step(false);
    // Saved from the general menu, in the second slot.
    pointTo(g, 320, 240, 155, 429);
    click(g);
    pointTo(g, 155, 429, 419, 223);
    click(g);
    CHECK(g.panels().current() == Panels::kSave && g.warp()->picture == "Load_Menu.vr");
    pointTo(g, 419, 223, 418, 85);
    click(g);
    CHECK(g.slot(1) && g.slot(1)->file == "Slot1" && !g.slot(0) && g.panels().asking() == Ask::kNone);
    std::vector<uint8_t> data;
    SaveGame saved;
    CHECK(readFile(tmp / "saves" / "Slot1.sav", data) && !readSave(data, saved));
    CHECK(saved.level == 0 && saved.warp == "hall.vr" && saved.variables.size() == 5 &&
          saved.variables[3].name == "A" && saved.variables[3].value == 5.0f && saved.variables[4].value == 0.0f);
    CHECK(saved.shown.size() == 2 && saved.notebook.size() == 1 && (saved.timesLeft == std::vector<int32_t>{1, -1}));
    // The pointers as the general menu chose them when shown (0x429430).
    CHECK(saved.music.size() == 1 && saved.music[0].path == "C:\\PROGRA~1\\DREAMC~1\\THEMYS~1\\\\Level1\\tune.wav" &&
          saved.music[0].volume == 1.0f && saved.onIdle == 0 && saved.onTest == 1 && saved.filter == 1);
    std::vector<uint8_t> picture;
    image::Image shot;
    CHECK(readFile(tmp / "saves" / "Slot1.tga", picture) && !image::decode(picture, shot) &&
          shot.w == Game::kShotWidth && shot.h == Game::kShotHeight);
    // No menu's picture to put round it: the screen's own, its alpha the game's 255 + 16 x 255 in a byte.
    CHECK(shot.rgba[3] == 239 && shot.rgba[shot.rgba.size() - 1] == 239);
    // Pressed on a slot and let go off it, it takes nothing (0x432110).
    pointTo(g, 418, 85, 222, 85);
    g.setButtons(true, false);
    g.step(true);
    pointTo(g, 222, 85, 320, 160);
    g.step(false);
    g.setButtons(false, false);
    g.step(false);
    CHECK(!g.slot(0) && g.panels().asking() == Ask::kNone);
    pointTo(g, 320, 160, 418, 85);
    // A slot with a game asks first, and with Cancel isn't written over.
    g.interpreter().setVariable("A", 7);
    pointTo(g, 418, 85, 418, 85);
    click(g);
    CHECK(g.panels().asking() == Ask::kSave);
    pointTo(g, 418, 85, 354, 267);
    click(g);
    CHECK(g.panels().asking() == Ask::kNone && readFile(tmp / "saves" / "Slot1.sav", data) && !readSave(data, saved) &&
          saved.variables[3].value == 5.0f);
    g.interpreter().setVariable("A", 5);
    // Out of the menus, A changed, and the game loaded back in the same level: at once.
    pointTo(g, 354, 267, 561, 415);
    click(g);
    pointTo(g, 561, 415, 388, 326);
    click(g);
    CHECK(g.panels().current() == Panels::kFrame && g.warp()->picture == "hall.vr");
    g.interpreter().setVariable("A", 9);
    CHECK(g.goTo("room.vr"));
    pointTo(g, 388, 326, 155, 429);
    click(g);
    pointTo(g, 155, 429, 227, 223);
    click(g);
    CHECK(g.panels().current() == Panels::kLoad);
    pointTo(g, 227, 223, 418, 85);
    click(g);
    CHECK(g.panels().asking() == Ask::kLoad && g.interpreter().variable("A") == 9.0f);
    pointTo(g, 418, 85, 286, 267); // the box's OK
    click(g);
    CHECK(g.interpreter().variable("A") == 5.0f && g.interpreter().variable("LOADMODE") == 1.0f &&
          g.interpreter().variable("MUSIC") == 100.0f && !g.loadPending());
    CHECK(g.panels().current() == Panels::kFrame && g.warp()->picture == "hall.vr");
    // The original's folder set: the sounds saved in it, in short names, a game loaded not changing it.
    g.setOriginalFolder("D:/Old Games/Mummy/game.exe");
    CHECK(!g.save(2) && readFile(tmp / "saves" / "Slot2.sav", data) && !readSave(data, saved) &&
          saved.music.size() == 1 && saved.music[0].path == "D:\\OLDGAM~1\\Mummy\\\\Level1\\tune.wav");
    CHECK(!g.load(1));
    for (int i = 0; i < 10 && g.loadPending(); i++)
        g.step(false);
    CHECK(!g.save(3) && readFile(tmp / "saves" / "Slot3.sav", data) && !readSave(data, saved) &&
          saved.music.size() == 1 && saved.music[0].path.starts_with("D:\\OLDGAM~1\\Mummy\\"));
    g.setOriginalFolder("");
    CHECK(!g.save(3) && readFile(tmp / "saves" / "Slot3.sav", data) && !readSave(data, saved) &&
          saved.music[0].path.starts_with("C:\\PROGRA~1\\DREAMC~1\\THEMYS~1\\"));

    // A level's end keeps its letters for Load_Letters, and only the three items.
    CHECK(g.goTo("room.vr"));
    g.interpreter().event(*g.warp(), 1, 2);
    g.step(false);
    CHECK(g.ended());
    g.endLevel();
    CHECK(g.inventory().shown().size() == 1 && g.notebook().entries().empty());
    CHECK(!g.start(game, "level2") && g.level() == 1 && g.interpreter().variable("TEXT_NEWS1") == 1.0f);

    // Loaded from another level: its LoadBack.vr ends this one, which keeps the items loaded.
    g.step(false);
    pointTo(g, 320, 240, 155, 429);
    click(g);
    pointTo(g, 155, 429, 227, 223);
    click(g);
    pointTo(g, 227, 223, 418, 85);
    click(g);
    pointTo(g, 418, 85, 286, 267);
    click(g);
    CHECK(g.ended() && g.loadPending() && g.level() == -1);
    g.endLevel();
    CHECK(g.inventory().shown().size() == 2);
    CHECK(!g.start(game, "level1") && g.warp()->picture == "hall.vr" && g.interpreter().variable("A") == 5.0f);

    // A game's volumes, which only a load changes, kept for the next save (0x40f176); and its game.exe's
    // folder, for the sounds' paths.
    CHECK(readFile(tmp / "saves" / "Slot1.sav", data) && !readSave(data, saved));
    saved.musicVolume = 0.5f;
    saved.soundVolume = 0.25f;
    saved.music[0].path = "D:\\GAMES\\MUMMY\\\\level1\\Tune.wav";
    const std::vector<uint8_t> louder = writeSave(saved);
    write(tmp / "saves" / "Slot1.sav", louder.data(), louder.size());

    // And from the main menu: its LoadBack.vr ends the menu's script, for the level loaded.
    CHECK(!g.start(game, "", "Script.lst") && g.level() == -1);
    g.display(Panels::kMainMenu, true);
    g.step(false);
    pointTo(g, 320, 240, 227, 223);
    click(g);
    CHECK(g.panels().current() == Panels::kLoad);
    pointTo(g, 227, 223, 418, 85);
    click(g);
    pointTo(g, 418, 85, 286, 267);
    click(g);
    CHECK(g.ended() && g.loadPending() && g.level() == 0);
    CHECK(!g.start(game, "level1") && !g.loadPending() && g.warp()->picture == "hall.vr");
    CHECK(g.interpreter().variable("MUSIC") == 50.0f && !g.save(2));
    CHECK(readFile(tmp / "saves" / "Slot2.sav", data) && !readSave(data, saved) && saved.musicVolume == 0.5f &&
          saved.soundVolume == 0.25f && saved.music.size() == 1 && saved.music[0].volume == 0.5f &&
          saved.music[0].path == "D:\\GAMES\\MUMMY\\\\Level1\\Tune.wav");

    // Continue Game: the slot loaded over the main menu as soon as it's shown, as its Load does.
    CHECK(!g.start(game, "", "Script.lst") && g.level() == -1);
    g.display(Panels::kMainMenu, true);
    CHECK(g.load(5) && !g.load(1)); // slot 5 is empty
    g.step(false);
    CHECK(g.ended() && g.loadPending() && g.level() == 0);
}

void writeSaved(const std::filesystem::path &file, const SaveGame &save) {
    const std::vector<uint8_t> data = writeSave(save);
    write(file, data.data(), data.size());
}

void testDamagedSaves(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    const std::filesystem::path file = tmp / "saves" / "Slot0.sav";
    write(game / "level1" / "script.lst", kSaves, std::strlen(kSaves));
    write(game / "level2" / "script.lst", kSaves, std::strlen(kSaves));
    const char msgs[] = "one&2\r\ntwo";
    write(game / "level1" / "data" / "EN" / "msgs.txt", msgs, std::strlen(msgs));
    writeWav(game / "level1" / "tune.wav");
    Game g;
    g.setColour(ColourDepth::kTrue); // the 16-bit colours' dither would take most of the test's time
    g.setSaveFolder(tmp / "saves");
    CHECK(!g.start(game, "level1") && g.goTo("hall.vr"));
    g.interpreter().setVariable("A", 5);
    pointTo(g, 320, 240, 155, 429); // the frame's notebook: the general menu
    click(g);
    CHECK(!g.save(0));
    std::vector<uint8_t> sound;
    SaveGame saved;
    CHECK(readFile(file, sound) && !readSave(sound, saved) && saved.warp == "hall.vr");

    // One that can't be loaded leaves the game as it was: a warp or a level that isn't there, a value no save has.
    CHECK(!g.start(game, "level1") && g.warp()->picture == "room.vr");
    g.interpreter().setVariable("A", 9);
    const auto refused = [&](void (*damage)(SaveGame &)) {
        SaveGame save = saved;
        damage(save);
        writeSaved(file, save);
        return g.load(0) && !g.loadPending() && g.level() == 0 && g.warp()->picture == "room.vr" &&
               g.interpreter().variable("A") == 9.0f && g.inventory().shown().size() == 2;
    };
    CHECK(refused([](SaveGame &s) { s.shown.clear(), s.warp = "nowhere.vr"; }));
    CHECK(refused([](SaveGame &s) { s.shown.clear(), s.level = 2; }));
    CHECK(refused([](SaveGame &s) { s.shown.clear(), s.level = 1, s.warp = "nowhere.vr"; }));
    CHECK(refused([](SaveGame &s) { s.shown.clear(), s.zoom = 0; }));

    // Loaded by its menu, the player is told, in the menu still.
    pointTo(g, 320, 240, 155, 429);
    click(g);
    pointTo(g, 155, 429, 227, 223);
    click(g);
    pointTo(g, 227, 223, 222, 85);
    click(g);
    CHECK(g.panels().asking() == Ask::kLoad);
    pointTo(g, 222, 85, 286, 267);
    click(g);
    CHECK(g.panels().asking() == Ask::kNone && g.panels().current() == Panels::kLoad &&
          g.messages().text().starts_with("This saved game is damaged"));

    // The slot's picture is its own, drawn over the middle of the slot; never one from outside the saves' folder.
    const image::Image white{Game::kShotWidth, Game::kShotHeight,
                             std::vector<uint8_t>(size_t(Game::kShotWidth) * Game::kShotHeight * 4, 255)};
    const std::vector<uint8_t> picture = image::encodeTga(white, true);
    write(tmp / "saves" / "Slot0.tga", picture.data(), picture.size());
    write(tmp / "outside.tga", picture.data(), picture.size());
    Surface screen;
    screen.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
    const auto drawn = [&](const std::string &name) {
        SaveGame save = saved;
        save.slot.file = name;
        writeSaved(file, save);
        g.setSaveFolder(tmp / "saves");
        g.draw(screen);
        const auto [x, y] = Panels::slotMiddle(0);
        return screen.row(y)[x * 4] == 255;
    };
    CHECK(drawn("Slot0") && !drawn("../outside") && !drawn((tmp / "outside").string()));
    // One wider or higher than the screen is damaged; one that only says so could take gigabytes.
    const auto large = [](int width, int height) {
        return image::encodeTga({width, height, std::vector<uint8_t>(size_t(width) * size_t(height) * 4, 255)}, true);
    };
    std::vector<uint8_t> says = picture;
    writeLE16(&says[12], 65415);
    writeLE16(&says[14], 8056);
    for (const std::vector<uint8_t> &damaged :
         {large(Game::kWidth + 1, Game::kShotHeight), large(Game::kShotWidth, Game::kHeight + 1), says}) {
        write(tmp / "saves" / "Slot0.tga", damaged.data(), damaged.size());
        CHECK(!drawn("Slot0"));
    }

    // Damaged anywhere, a save is refused or played on from, saved and loaded again.
    screen.create(Game::kWidth / 10, Game::kHeight / 10, PixelFormat::kRGBA32);
    int loaded = 0;
    for (size_t at = 0; at + 4 <= sound.size(); at += 3)
        for (uint32_t v : {0u, 0x7fffffffu, 0x80000000u, 0xffffffffu, 0x7f800000u}) { // the last, infinity
            std::vector<uint8_t> data = sound;
            writeLE32(data.data() + at, v);
            write(file, data.data(), data.size());
            if (g.load(0))
                continue;
            loaded++;
            const std::string level = "level" + std::to_string(g.ended() ? 2 : 1);
            CHECK(level == "level1" || !g.start(game, level));
            g.step(false);
            g.draw(screen);
            if (g.save(1) || g.load(1))
                test::fail("a damaged save loaded, and not the one made from it: byte " + std::to_string(at));
            CHECK(!g.start(game, "level1"));
        }
    CHECK(loaded > 0);
    write(file, sound.data(), sound.size());
    CHECK(!g.load(0));
    g.step(false);
    CHECK(g.warp()->picture == "hall.vr" && g.interpreter().variable("A") == 5.0f && g.inventory().shown().size() == 2);
}

const char *const kPuzzles = "[var]:DONE = 0\r\n"
                             "[var]:A = 0\r\n"
                             "[var]:BOMB = 0\r\n"
                             "[var]:DEAD = 0\r\n"
                             "[var]:T = 0\r\n"
                             "[var]:TICKS = 0\r\n"
                             "[var]:ENDED = 0\r\n"
                             "[warp]:a.vr\r\n"
                             "[test]:-1\r\n"
                             "\tcreate_puzzle(DONE,1,A)\r\n"
                             "\tset_puzzle(A)\r\n"
                             "\tgauge_show(BOMB,2)\r\n"
                             "\ttimer_start(T,1,1,2,3)\r\n"
                             "[test]:1000\r\n"
                             "\tDEAD = 1\r\n"
                             "\tgauge_hide()\r\n"
                             "[test]:2\r\n"
                             "\tENDED = 1\r\n"
                             "[test]:3\r\n"
                             "\tadd(TICKS,TICKS,1)\r\n";

void testPuzzlesAndGauge(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kPuzzles, std::strlen(kPuzzles));
    Game g;
    g.setSaveFolder(tmp / "saves");
    CHECK(!g.start(game, "level1"));
    CHECK(g.interpreter().variable("DONE") == 1.0f && g.puzzles().saved().size() == 1);
    CHECK(g.gauge().shown() && g.timers().timers().size() == 1);
    // Gauge_Show's callback none: 0, 0, 0, -1 (0x41c9ec).
    const std::array<uint8_t, 16> &none = g.gauge().saved().callback;
    CHECK(none[0] == 0 && none[11] == 0 && none[12] == 0xff && none[15] == 0xff && !g.gauge().torches());
    // The timer's second: its frame event each frame, then its end; steps of a 30th of a second.
    constexpr float kStep = 1.0f / 30;
    for (int n = 0; n < 31; n++)
        g.step(false, kStep);
    CHECK(g.interpreter().variable("T") == 1.0f && g.interpreter().variable("ENDED") == 1.0f);
    CHECK(g.timers().timers().empty() && g.interpreter().variable("TICKS").value_or(0) >= 29);
    const float bomb = g.interpreter().variable("BOMB").value_or(0);
    CHECK(bomb > 0.3f && bomb < 0.7f && g.sprites().slot(false, Gauge::kSlot));
    CHECK(!g.save(0));
    // Full: its event 1000, which hides it; its slot then emptied.
    for (int n = 0; n < 40; n++)
        g.step(false, kStep);
    CHECK(g.interpreter().variable("DEAD") == 1.0f && !g.gauge().shown());
    CHECK(g.sprites().slot(false, Gauge::kSlot)->sprite < 0);
    // Loaded in the level: the gauge again, where it was.
    CHECK(!g.load(0));
    CHECK(g.gauge().shown() && g.interpreter().variable("BOMB") == bomb);
    CHECK(g.puzzles().saved().size() == 1);
    // Under the frame it goes on; with no panel at all it waits, as under a menu.
    CHECK(g.display(Panels::kFrame, true));
    for (int n = 0; n < 3; n++)
        g.step(false);
    const float moved = g.interpreter().variable("BOMB").value_or(0);
    CHECK(moved > bomb && g.display(Panels::kFrame, false) && g.panels().current() < 0);
    for (int n = 0; n < 30; n++)
        g.step(false);
    CHECK(g.interpreter().variable("BOMB") == moved);
    // A level's end lets the puzzles go and hides the gauge.
    g.endLevel();
    CHECK(g.puzzles().saved().empty() && !g.gauge().shown());
}

const char *const kCallbacks = "[var]:WINE_STICK = 0\r\n"
                               "[var]:WINE_STICK2 = 0\r\n"
                               "[var]:WINE_RAG = 0\r\n"
                               "[var]:WINE_RAG2 = 0\r\n"
                               "[var]:WINE_BOTTLWISK = 0\r\n"
                               "[var]:W_MATCHES = 0\r\n"
                               "[var]:WINE_TORCH1 = 0\r\n"
                               "[var]:WINE_TORCH5 = 0\r\n"
                               "[var]:BOMB_TORCH = 1\r\n"
                               "[var]:TORCH_LIGHTED = 0\r\n"
                               "[var]:ST_LAMP = 0\r\n"
                               "[var]:ST_BOTTLE = 0\r\n"
                               "[var]:I_PACKAGE = 0\r\n"
                               "[var]:I_RIBBON = 0\r\n"
                               "[var]:I_MOSAIC4 = 0\r\n"
                               "[var]:I_BAG = 0\r\n"
                               "[var]:I_NOTE_BAG = 0\r\n"
                               "[var]:TEXT_TREASURE_BAG = 0\r\n"
                               "[var]:L_POS = 0\r\n"
                               "[var]:L_TREASURE_BAG = 25\r\n"
                               "[warp]:room.vr\r\n"
                               "[test]:-1\r\n"
                               "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                               "\tAdd_Item(WINE_STICK, 46)\r\n"
                               "\tAdd_Item(WINE_RAG, 47)\r\n"
                               "\tAdd_Item(WINE_BOTTLWISK, 48)\r\n"
                               "\tAdd_Item(W_MATCHES, 49)\r\n"
                               "\tAdd_Item(WINE_STICK2, 46)\r\n"
                               "\tAdd_Item(WINE_RAG2, 47)\r\n"
                               "[test]:1\r\n"
                               "\tDisplay(1, 7)\r\n"
                               "[warp]:inventory.vr\r\n" // tests 2 and 3 run while it's open
                               "[test]:-1\r\n"
                               "\tCursor_Mode(_CURSOR_STATIC)\r\n"
                               "[test]:0\r\n"
                               "\tDisplay(0)\r\n"
                               "[test]:2\r\n"
                               "\tAdd_Item(ST_LAMP, 55)\r\n"
                               "\tAdd_Item(ST_BOTTLE, 6)\r\n"
                               "[test]:3\r\n"
                               "\tAdd_Item(I_PACKAGE, 38)\r\n"
                               "\tAdd_Item(I_BAG, 66)\r\n";

// A click in the inventory on cell `slot` shown, the pointer moved there from where it was.
struct Clicker {
    Game &g;
    int x = 320;
    int y = 240;
    void at(int slot) {
        const Inventory::Rect r = Inventory::slotRect(slot);
        const int tx = (r.left + r.right) / 2;
        const int ty = (r.top + r.bottom) / 2;
        pointTo(g, x, y, tx, ty);
        x = tx;
        y = ty;
        click(g);
    }
};

// The first stick made a torch and lit: cells 0 the stick, 1 the rag, 2 the whisky, 3 the matches.
void makeTorch(Game &g, Clicker &c) {
    const Interpreter &in = g.interpreter();
    g.interpreter().event(*g.warp(), 1, 2);
    g.step(false);
    CHECK(g.panels().current() == Panels::kInventory);
    c.at(1); // the rag in the hand
    CHECK(in.variable("WINE_RAG") == 2.0f);
    c.at(0); // to the stick
    CHECK(in.variable("WINE_RAG") == 3.0f && in.variable("WINE_STICK") == 3.0f && !g.inventory().held());
    const Item *torch = g.inventory().find("WINE_TORCH1");
    CHECK(torch && torch->cell == 0 && torch->number == 54 && torch->callback == ItemCallback::kStick);
    CHECK(in.variable("WINE_TORCH1") == 0.0f); // renamed, its variable not set
    c.at(2);
    c.at(0);
    CHECK(in.variable("WINE_BOTTLWISK") == 1.0f && in.variable("WINE_TORCH1") == 3.0f); // a use left
    c.at(3);
    c.at(0);
    torch = g.inventory().find("WINE_TORCH5");
    CHECK(torch && torch->frame == 11 && torch->callback == ItemCallback::kNone);
    CHECK(in.variable("W_MATCHES") == 1.0f && in.variable("TORCH_LIGHTED") == 1.0f);
    CHECK(in.variable("BOMB_TORCH") == 0.0f && g.gauge().shown() && g.gauge().torches());
    CHECK(g.gauge().warp() == "warp_c_dead.vr" && g.gauge().event() == -2);
}

void testCallbacks(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kCallbacks, std::strlen(kCallbacks));
    {
        Game g;
        CHECK(!g.start(game, "level1"));
        Clicker c{g};
        makeTorch(g, c);
        const Interpreter &in = g.interpreter();
        // A cell takes its click as the button's let go, not as it's pressed (0x40b240).
        const Inventory::Rect rag = Inventory::slotRect(5);
        pointTo(g, c.x, c.y, (rag.left + rag.right) / 2, (rag.top + rag.bottom) / 2);
        c.x = (rag.left + rag.right) / 2;
        c.y = (rag.top + rag.bottom) / 2;
        g.setButtons(true, false);
        g.step(true);
        CHECK(!g.inventory().held());
        g.setButtons(false, false);
        g.step(false);
        CHECK(g.inventory().held() && g.inventory().held()->name == "WINE_RAG2");
        // The second stick takes nothing while the first is made and there's been no warning.
        c.at(4); // to the second stick
        CHECK(g.inventory().held() && g.inventory().held()->name == "WINE_RAG2" && in.variable("WINE_STICK2") == 1.0f);
        c.at(5); // put back
        // Burnt out: the warning, then the gauge's warp.
        g.interpreter().event(*g.warp(), 0, 2);
        g.step(false);
        CHECK(g.panels().current() == Panels::kFrame);
        g.step(false, 2000);
        CHECK(!g.gauge().shown() && g.torches().flags[2] == 1 && g.torches().flags[0] == 0);
        bool dead = false;
        for (const std::string &r : g.takeReports())
            dead = dead || r.find("warp_c_dead.vr") != std::string::npos;
        CHECK(dead);
    }
    {
        Game g;
        CHECK(!g.start(game, "level1"));
        Clicker c{g};
        makeTorch(g, c);
        const Interpreter &in = g.interpreter();
        // The oil lamp filled: the torches done with.
        g.interpreter().event(*g.warp(), 2, 2);
        const int bottle = g.inventory().find("ST_BOTTLE")->cell;
        const int lamp = g.inventory().find("ST_LAMP")->cell;
        c.at(bottle);
        c.at(lamp);
        const Item *hot = g.inventory().find("ST_HOT_LAMP");
        CHECK(hot && hot->cell == lamp && in.variable("ST_LAMP") == 3.0f && in.variable("ST_BOTTLE") == 3.0f);
        CHECK(!g.gauge().shown() && in.variable("WINE_TORCH5") == 3.0f && in.variable("WINE_BOTTLWISK") == 3.0f);
        CHECK(g.inventory().find("W_MATCHES")->usesLeft == 1 && in.variable("WINE_STICK2") == 3.0f);

        // The parcel opened with nothing in the hand, the bag's letter taken out and read.
        g.interpreter().event(*g.warp(), 3, 2);
        const int package = g.inventory().find("I_PACKAGE")->cell;
        c.at(package);
        CHECK(in.variable("I_PACKAGE") == 3.0f && in.variable("I_RIBBON") == 1.0f && in.variable("I_MOSAIC4") == 1.0f);
        CHECK(!g.inventory().held());
        const int bag = g.inventory().find("I_BAG")->cell;
        c.at(bag);
        CHECK(in.variable("I_NOTE_BAG") == 1.0f && !g.inventory().held() && in.variable("I_BAG") == 1.0f);
        CHECK(g.inventory().find("I_BAG")->callback == ItemCallback::kNone);
        c.at(g.inventory().find("I_NOTE_BAG")->cell);
        CHECK(in.variable("I_NOTE_BAG") == 3.0f && in.variable("TEXT_TREASURE_BAG") == 1.0f);
        CHECK(in.variable("L_POS") == 25.0f && g.panels().current() == Panels::kLetters);
    }
}

const char *const kJumpKeys = "[warp]:a.vr\r\n"
                              "[test]:-1\r\n"
                              "\tSet_Jump_Key(_KEY_A, b.vr)\r\n"
                              "\tSet_Jump_Key(_KEY_B, a.vr)\r\n"
                              "\tSet_Jump_Key(_KEY_C, b.vr)\r\n"
                              "\tSet_Jump_Key(_KEY_C)\r\n"
                              "\tSet_Jump_Key(_KEY_Q, nowhere.vr, 3)\r\n"
                              "[warp]:b.vr\r\n"
                              "[test]:-1\r\n"
                              "\tSet_Jump_Key(_KEY_BACK, _BACK)\r\n"
                              "[warp]:c.vr\r\n"
                              "[test]:-1\r\n"
                              "\tSet_Jump_Key(0)\r\n";

void testJumpKeys(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kJumpKeys, std::strlen(kJumpKeys));
    Game g;
    CHECK(!g.start(game, "level1"));
    bool reported = false;
    for (const std::string &r : g.takeReports())
        reported = reported || r.find("no parameter expected (1 or 2)") != std::string::npos;
    CHECK(reported);
    auto press = [&](int key) {
        g.setKey(key, true);
        g.step(false);
    };
    // A key without a warp, and a key cleared, do nothing; one to the warp it's in neither.
    press('C');
    press('B');
    CHECK(g.warp()->picture == "a.vr");
    // A, to b; held, once.
    press('A');
    CHECK(g.warp()->picture == "b.vr");
    g.goTo("c.vr");
    g.goTo("b.vr");
    // Backspace, back: to c.
    press(8);
    CHECK(g.warp()->picture == "c.vr");
    // All cleared by c.
    press('A');
    CHECK(g.warp()->picture == "c.vr");
    g.setKey(-1, true);
    g.setKey(Game::kKeys, true);
}

const char *const kListeners = "[var]:DONE\r\n"
                               "[var]:GONE\r\n"
                               "[var]:EV = 0\r\n"
                               "[warp]:a.vr\r\n"
                               "[test]:-1\r\n"
                               "\tDONE = 5\r\n"
                               "\tListen_Anim(DONE, 7)\r\n"
                               "\tListen_Anim(DONE, 8)\r\n"
                               "\tListen_Anim(DONE, 9)\r\n"
                               "\tStop_Listen_Anim(DONE)\r\n"
                               "\tListen_Anim(GONE, 8)\r\n"
                               "\tStop_Listen_Anim(GONE)\r\n"
                               "\tListen_Anim(DONE)\r\n"
                               "\tConsole_Message(0, EV)\r\n"
                               "\tConsole_Message(1, EV)\r\n"
                               "[test]:7\r\n"
                               "\tadd(EV, EV, 1)\r\n"
                               "[test]:8\r\n"
                               "\tadd(EV, EV, 10)\r\n"
                               "[test]:9\r\n"
                               "\tadd(EV, EV, 100)\r\n";

void testListeners(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    write(game / "level1" / "script.lst", kListeners, std::strlen(kListeners));
    Game g;
    CHECK(!g.start(game, "level1"));
    int said = 0;
    for (const std::string &r : g.takeReports())
        said += r.find("[VAR]: EV = 0.00") != std::string::npos ? 1 : 0;
    CHECK(said == 1);
    // Listening sets the variable to 0, and nothing runs till it's changed.
    Interpreter &in = g.interpreter();
    CHECK(in.variable("DONE") == 0.0f);
    g.step(false);
    CHECK(in.variable("EV") == 0.0f);
    // One a frame, first first; those stopped, the last of their names, never run, as the original ran.
    in.setVariable("DONE", 1);
    in.setVariable("GONE", 1);
    g.step(false);
    CHECK(in.variable("EV") == 1.0f);
    g.step(false);
    CHECK(in.variable("EV") == 11.0f);
    g.step(false);
    CHECK(in.variable("EV") == 11.0f);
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
               {"menus", [](const std::filesystem::path &tmp) { testMenus(tmp); }},
               {"buttons", [](const std::filesystem::path &) { testButtons(); }},
               {"slider", [](const std::filesystem::path &) { testSlider(); }},
               {"quit", [](const std::filesystem::path &tmp) { testQuit(tmp); }},
               {"saves", [](const std::filesystem::path &tmp) { testSaves(tmp); }},
               {"damaged saves", [](const std::filesystem::path &tmp) { testDamagedSaves(tmp); }},
               {"short folder", [](const std::filesystem::path &) { testShortFolder(); }},
               {"puzzles and gauge", [](const std::filesystem::path &tmp) { testPuzzlesAndGauge(tmp); }},
               {"item callbacks", [](const std::filesystem::path &tmp) { testCallbacks(tmp); }},
               {"jump keys", [](const std::filesystem::path &tmp) { testJumpKeys(tmp); }},
               {"listeners", [](const std::filesystem::path &tmp) { testListeners(tmp); }},
           });
