// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the Jedi engine can do beyond the original: larger and wider
// pictures, and more of them than the game has frames.

#include "audio/fm_synth.h"
#include "audio/imuse.h"
#include "engines/jedi/enlarged.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/game/extras.h"
#include "engines/jedi/game/in_between.h"
#include "engines/jedi/game/mission_play.h"
#include "engines/jedi/menus/agent_menu.h"
#include "engines/jedi/world/renderer.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/menus.h"
#include "tests/engines/jedi/missions.h"
#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

using Settings = std::map<std::string, std::string>;

void testOptions(const std::filesystem::path &) {
    // Without a choice, and with what each offers first, all is as in the original.
    Settings first;
    for (const GameOption &option : extraOptions()) {
        CHECK(option.choices.size() > 1 && !option.label.empty());
        first[option.key] = option.choices.front().first;
    }
    for (const Settings &settings : {Settings(), first, Settings{{"picture_size", "0"}, {"widescreen", "wide"}}})
        CHECK(screenSizeOf(settings).isOriginal() && !isSmooth(settings));
    const ScreenSize size = screenSizeOf({{"picture_size", "6"}, {"widescreen", "16:9"}});
    CHECK(size.w() == 2136 && size.h() == 1200 && size.left() == 108);
    CHECK(screenSizeOf({{"widescreen", "21:9"}}).w() == 474);
    CHECK(isSmooth({{"frame_rate", "display"}}));
}

/** A picture of a level on some screen. */
struct Shot {
    Surface screen;

    Shot(const Scene &scene, const Camera &camera, const ScreenSize &size, int smaller = 0, int step = 1) {
        screen.create(size.w(), size.h(), PixelFormat::kCLUT8);
        std::ranges::fill(screen.pixels, kUntouched);
        SceneRenderer renderer(scene);
        renderer.set({frameOfSize(smaller, size), step});
        renderer.draw(camera, screen);
        renderer.widenColumns();
    }
    int at(int x, int y) const { return screen.pixels[size_t(y) * size_t(screen.w) + size_t(x)]; }
    size_t untouched() const { return size_t(std::ranges::count(screen.pixels, kUntouched)); }

    static constexpr uint8_t kUntouched = 0xee;
};

Scene openScene(const std::filesystem::path &tmp, const MadeUpLevel &made) {
    Scene scene;
    LevelScript script;
    CHECK(!loadOne(tmp, makeLevel(made), scene, script));
    return scene;
}

void testLarger(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.hasFence = made.hasSign = true;
    made.objects = "CLASS: 3D DATA: 0 X: 5.00 Y: -3.00 Z: 9.00 PCH: 30.00 YAW: 40.00 ROL: 50.00 DIFF: 1\n";
    made.count = 1;
    const Scene scene = openScene(tmp, made);
    const Camera camera = {{8 * kOne, -5 * kOne, 2 * kOne}, 0, 0, 0};
    const Shot small(scene, camera, {});
    for (const int scale : {2, 3, 6}) {
        const Shot large(scene, camera, {.scale = scale});
        // The same but for the edges of things, which are finer.
        int unlike = 0;
        for (int y = 2; y < kScreenHeight - 2; ++y)
            for (int x = 0; x < kScreenWidth; ++x)
                unlike += large.at(x * scale + scale / 2, y * scale + scale / 2) != small.at(x, y);
        CHECK(unlike < kScreenWidth * kScreenHeight / 25);
    }
    for (const int width : {356, 474}) {
        const ScreenSize size = {.scale = 1, .width = width};
        const Shot wide(scene, camera, size);
        CHECK(wide.untouched() == small.untouched() / kScreenWidth * size_t(width));
        int unlike = 0;
        for (int y = 2; y < kScreenHeight - 2; ++y)
            for (int x = 0; x < kScreenWidth; ++x)
                unlike += wide.at(x + size.left(), y) != small.at(x, y);
        CHECK(unlike < kScreenWidth * kScreenHeight / 25);
    }
}

void testEverySize(const std::filesystem::path &tmp) {
    // Nothing is drawn out of its place, from however near a wall or far off.
    MadeUpLevel made;
    made.hasFence = made.hasSign = true;
    made.objects = "CLASS: 3D DATA: 0 X: 5.00 Y: -3.00 Z: 9.00 PCH: 30.00 YAW: 40.00 ROL: 50.00 DIFF: 1\n";
    made.count = 1;
    const Scene scene = openScene(tmp, made);
    const ScreenSize size = {.scale = 2, .width = 474};
    for (const Fixed x : {0, 1, 5 * kOne, 16 * kOne - 1, 30000 * kOne}) {
        for (const Fixed z : {-30000 * kOne, 0, 9 * kOne, 16 * kOne, 32 * kOne}) {
            for (int yaw = 0; yaw < kFullTurn; yaw += kFullTurn / 8) {
                const Camera camera = {{x, -5 * kOne, z}, yaw, yaw % 3 * 700 - 700, z < 16 * kOne ? 0 : 1};
                (void)Shot(scene, camera, size);
            }
        }
    }
    // The smaller views, and plainer ones, fill their part and no more.
    const Camera camera = {{8 * kOne, -5 * kOne, 2 * kOne}, 0, 0, 0};
    for (int smaller = 0; smaller <= 9; ++smaller) {
        for (const int step : {1, 2, 4}) {
            const Frame frame = frameOfSize(smaller, size);
            const Shot shot(scene, camera, size, smaller, step);
            CHECK(shot.untouched() == shot.screen.pixels.size() - size_t(frame.w) * size_t(frame.h));
        }
    }
}

void testMiddle(const std::filesystem::path &) {
    std::vector<uint8_t> pixels(size_t(kScreenWidth) * kScreenHeight, 5);
    pixels.front() = 6;
    pixels.back() = 7;
    Surface screen;
    const ScreenSize size = {.scale = 2, .width = 356};
    screen.create(size.w(), size.h(), PixelFormat::kCLUT8);
    putInMiddle(pixels, size, 9, screen);
    const auto at = [&screen](int x, int y) { return screen.pixels[size_t(y) * size_t(screen.w) + size_t(x)]; };
    CHECK(at(35, 0) == 9 && at(36, 0) == 6 && at(37, 1) == 6 && at(38, 0) == 5);
    CHECK(at(675, 399) == 7 && at(674, 398) == 7 && at(676, 399) == 9);
    // What isn't on the screen is left out.
    putPixel(screen, 2, -1, 0, 1);
    putPixel(screen, 2, 0, 200, 1);
    CHECK(std::ranges::find(screen.pixels, uint8_t(1)) == screen.pixels.end());
}

void testMenus(const std::filesystem::path &tmp) {
    makeDarkForces(tmp);
    makeMenus(tmp);
    GameFiles files;
    CHECK(!files.open(tmp));
    const ScreenSize size = {.scale = 3, .width = 356};
    MenuPlayer player;
    MenuScreen screen(player, files, {}, size);
    CHECK(!screen.open());
    screen.useColors();
    const std::vector<uint8_t> menu(size_t(kScreenWidth) * kScreenHeight, 5);
    screen.present(menu);
    CHECK(player.at(size.left() - 1, 0) != 5 && player.at(size.left(), 0) == 5);

    // Over a backdrop, only what the menu drew is over it.
    screen.setBackdrop(std::vector<uint8_t>(size_t(size.w()) * size_t(size.h()), 8));
    std::vector<uint8_t> onOne(menu.size(), 0);
    std::vector<uint8_t> onOther(menu.size(), 1);
    onOne[0] = onOther[0] = 5;
    screen.present(onOne, onOther);
    CHECK(player.at(0, 0) == 8 && player.at(54, 0) == 5 && player.at(56, 2) == 5 && player.at(57, 0) == 8);

    // The mouse is told of in the original's pixels.
    player.click((18 + 100) * 3 + 1, 50 * 3 + 2);
    Event event;
    while (!screen.poll(event) && !screen.left())
        screen.wait();
    CHECK(event.type == EventType::kMouseDown && event.mouseX == 100 && event.mouseY == 50);
}

/** Someone who watches, and leaves after a while. */
class Viewer : public HeadlessSystem {
public:
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        last = screen;
    }
    Surface last;
};

void testCutScene(const std::filesystem::path &tmp) {
    makeDarkForces(tmp);
    writeBytes(tmp / "LFD" / "ONE.LFD", makeLfd({{"one.FILM", makeFilm(10, {{"p.DELT", {{3, 0}, {13, 1}}}})},
                                                 {"p.DELT", makeDelta(0, 0, 1, 1, 1)}}));
    writeBytes(tmp / "DARK.GOB", makeGob({{"CUTMUSE.TXT", bytesOf("SEQUENCE: 1\n")}}));
    writeBytes(tmp / "CUTSCENE.LST", bytesOf("CUT 1.0\r\nCUTS 1\r\n10: one.lfd one 10 0 0 0 100\r\n"));
    GameFiles files;
    CHECK(!files.open(tmp));
    Viewer system;
    const ScreenSize size = {.scale = 2, .width = 356};
    CutScenes scenes(system, files, nullptr, {}, size);
    CHECK(!scenes.open() && scenes.play(10));
    CHECK(system.last.w == size.w() && system.last.h == size.h());
    if (system.last.w == size.w())
        CHECK(system.last.pixels[36] == 1 && system.last.pixels[37] == 1 && system.last.pixels[38] != 1);
}

void testInBetween(const std::filesystem::path &tmp) {
    CHECK(InBetween::between(0, 100, 0.25) == 25 && InBetween::between(100, -100, 1) == -100);
    CHECK(InBetween::between(-0x7fffffff, 0x7fffffff, 0.5) == 0);

    MadeUpLevel made;
    made.machines =
        "ITEM: SECTOR NAME: far\nSEQ\nCLASS: ELEVATOR MOVE_FLOOR\nSPEED: 8\nSTOP: -2 0\nSTOP: -6 HOLD\nSEQEND\n";
    Played played(tmp, made);
    const Mission &mission = *played.mission;
    InBetween between(mission);
    bool hasMoved = false;
    bool hasRisen = false;
    played.hands.forward = true;
    for (int frame = 0; frame < 60; ++frame) {
        const Camera before = mission.camera();
        const Fixed floor = mission.scene().sectors[1].floorHeight;
        played.run(1);
        between.take(mission);
        const Camera after = mission.camera();
        const Fixed there = mission.scene().sectors[1].floorHeight;
        between.moveTo(0);
        CHECK(between.camera().place.z == before.place.z && between.scene().sectors[1].floorHeight == floor);
        between.moveTo(0.5);
        CHECK(std::abs(2 * between.camera().place.z - before.place.z - after.place.z) <= 1);
        CHECK(std::abs(2 * between.scene().sectors[1].floorHeight - floor - there) <= 1);
        hasMoved = hasMoved || before.place.z != after.place.z;
        hasRisen = hasRisen || floor != there;
        // It's always in the sector it's said to be in.
        const Camera &camera = between.camera();
        CHECK(between.scene().sectors[size_t(camera.sector)].has({camera.place.x, camera.place.z}));
        between.moveTo(1);
        CHECK(between.camera().place.z == after.place.z && between.camera().sector == after.sector);
        CHECK(between.scene().sectors[1].floorHeight == there);
    }
    CHECK(hasMoved && hasRisen && mission.camera().sector == 1);

    // Nobody glides to a place they're put in.
    played.hands.forward = false;
    const Fixed from = mission.camera().place.z;
    CHECK(played.mission->putPlayer({8 * kOne, 0, 2 * kOne}, 0));
    played.run(1);
    between.take(mission);
    between.moveTo(0.5);
    CHECK(from > 23 * kOne && between.camera().place.z == mission.camera().place.z);
}

/** A mission walked through on some screen. @return How many pictures there were. */
int walk(const std::filesystem::path &dir, const Settings &settings, MenuPlayer &player) {
    makeDarkForces(dir);
    makeMenus(dir);
    writeBytes(dir / "DARK.GOB", makeGob(makeMission({})));
    GameFiles files;
    CHECK(!files.open(dir));
    MenuScreen screen(player, files, settings, screenSizeOf(settings));
    CHECK(!screen.open());
    PlayerFiles kept(dir, {});
    audio::ImusePlayer music([](int rate) { return std::make_unique<audio::FMSynth>(rate); });
    MissionPlay::Outcome outcome{};
    Belongings carried = Belongings::first();
    Cheats cheats;
    CHECK(!MissionPlay(player, files, screen, nullptr, music, kept, cheats, settings)
               .run("ONE", 1, Difficulty::kMedium, carried, outcome));
    CHECK(outcome == MissionPlay::Outcome::kGivenUp && player.idle());
    return player.frames();
}

void testPlaying(const std::filesystem::path &tmp) {
    const auto player = [](MenuPlayer &who) {
        who.wait(300).press({key::kUp}).wait(500).release({key::kUp}).press({key::kEscape, 'a', 'y'});
    };
    MenuPlayer plain;
    player(plain);
    const int frames = walk(tmp / "plain", {}, plain);
    MenuPlayer smooth;
    player(smooth);
    CHECK(walk(tmp / "smooth", {{"frame_rate", "display"}}, smooth) > 2 * frames);

    // The displays are in the corners of a wide screen, the weapon in its middle.
    MenuPlayer wide;
    wide.wait(300).look([&] { CHECK(wide.at(4, 340) == kStatusPaint && wide.at((18 + 170) * 2, 290) == kHandPaint); });
    player(wide);
    walk(tmp / "wide", {{"frame_rate", "display"}, {"picture_size", "2"}, {"widescreen", "16:9"}}, wide);
}

} // namespace

static const test::Suite kSuite("jedi.unit.extras", {{"options", testOptions},
                                                     {"larger", testLarger},
                                                     {"every size", testEverySize},
                                                     {"middle", testMiddle},
                                                     {"menus", testMenus},
                                                     {"cut scene", testCutScene},
                                                     {"in between", testInBetween},
                                                     {"playing", testPlaying}});
