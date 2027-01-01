// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the editor's ways of seeing a level (zoom, the
// minimap, planes hidden, the game's screen, the backdrop), its Reach and
// ruler, the text box for long text, and its Art panel and the art and
// sound Check finds the engine passes over (docs/engines/platformer/systems/editor.md).

#include "audio/mixer.h"
#include "audio/tracker.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/editor/reach.h"
#include "engines/platformer/editor/text_edit.h"
#include "engines/platformer/formats/story.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "engines/platformer/render/view.h"
#include "image/image.h"

#include "tests/engines/platformer/unit/editing.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstring>

using namespace reluva;
using namespace reluva::platformer;
using namespace reluva::platformer::editing;

namespace {

constexpr int kMapTop = 20;
constexpr int kPanelRowX = 520;
constexpr int kArtButtonX = 625;
constexpr int kToolbarY = 10;
// The level's part of the editor's screen, in its pixels.
constexpr int kViewW = 460;
constexpr int kViewH = 367;

// The colour of the editor's screen at a point.
Color pixel(const Editor &ed, int x, int y) {
    const uint8_t *p = ed.screen().row(y) + size_t(x) * 4;
    return {p[0], p[1], p[2]};
}

// Where on the screen a level's pixel is, at 200%, the editor's zoom at the start.
std::pair<int, int> onScreen(const Editor &ed, int lx, int ly) {
    return {(lx - ed.viewAt().first) * 2, kMapTop + (ly - ed.viewAt().second) * 2};
}

// The test's own picture: one colour, w x h.
std::vector<uint8_t> png(int w, int h, Color c) {
    image::Image img;
    img.w = w;
    img.h = h;
    for (int i = 0; i < w * h; ++i)
        img.rgba.insert(img.rgba.end(), {c.r, c.g, c.b, 255});
    return image::encodePng(img);
}

// A WAV of 16-bit mono samples at 8000 a second; by default a few frames of silence.
std::vector<uint8_t> wav(const std::vector<int16_t> &samples = {0, 0, 0, 0}) {
    std::vector<uint8_t> out;
    const auto text = [&](const char *t) { out.insert(out.end(), t, t + 4); };
    const auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            out.push_back(uint8_t(v >> (8 * i)));
    };
    const auto u16 = [&](uint16_t v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    };
    const auto bytes = uint32_t(samples.size() * 2);
    text("RIFF");
    u32(36 + bytes);
    text("WAVE");
    text("fmt ");
    u32(16);
    u16(1);
    u16(1);
    u32(8000);
    u32(16000);
    u16(2);
    u16(16);
    text("data");
    u32(bytes);
    for (const int16_t v : samples)
        u16(uint16_t(v));
    return out;
}

// A square wave's samples, loud enough to hear.
std::vector<int16_t> square(int frames) {
    std::vector<int16_t> out;
    for (int i = 0; i < frames; ++i)
        out.push_back(int16_t(i / 10 % 2 ? 8000 : -8000));
    return out;
}

// A four-channel MOD of one pattern, a square-wave note at its start.
std::vector<uint8_t> mod() {
    constexpr int kSampleBytes = 400;
    std::vector<uint8_t> b(1084 + 1024);
    std::memcpy(b.data(), "tune", 4);
    b[42] = kSampleBytes / 2 >> 8;
    b[43] = kSampleBytes / 2 & 255; // its length, in words
    b[45] = 64;                     // volume
    b[47] = 0;                      // loop from the start
    b[48] = kSampleBytes / 2 >> 8;
    b[49] = kSampleBytes / 2 & 255; // for all of it
    b[950] = 1;                     // one order
    b[951] = 127;
    std::memcpy(b.data() + 1080, "M.K.", 4);
    constexpr int kPeriod = 428;
    b[1084] = uint8_t(kPeriod >> 8);
    b[1085] = uint8_t(kPeriod & 255);
    b[1086] = 1 << 4; // sample 1
    for (int i = 0; i < kSampleBytes; ++i)
        b.push_back(uint8_t(i / 8 % 2 ? 60 : -60));
    return b;
}

// The same, but a long song: three orders of a pattern at speed 31 (F1F) and tempo 32 (F20), each row 31 ticks of
// 1,722.66 frames at 22,050 Hz, 465 s in all before it goes back to its start.
std::vector<uint8_t> longMod() {
    std::vector<uint8_t> b = mod();
    b[950] = 3; // orders 0, 0, 0
    b[1084 + 4 + 2] = 0x0F;
    b[1084 + 4 + 3] = 0x1F;
    b[1084 + 8 + 2] = 0x0F;
    b[1084 + 8 + 3] = 0x20;
    return b;
}

// Zoom steps from 400% to 25% and no further; at 25% a click still draws on the tile under it.
void testZoom(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.zoomPercent() == 200);
    for (const int want : {100, 50, 25, 25}) {
        e.sys.key('-');
        CHECK(ed.step());
        CHECK(ed.zoomPercent() == want);
    }
    // The level, 40 x 15, in the middle of a view larger than it.
    const auto [vx, vy] = ed.viewAt();
    CHECK(vx < 0 && vy < 0);
    const int sx = (10 * kTileSize + 8 - vx) / 4;
    const int sy = kMapTop + (5 * kTileSize + 8 - vy) / 4;
    CHECK(e.level().tile(kFrontPlane, 10, 5) == 0);
    e.sys.click(sx, sy);
    CHECK(ed.step());
    CHECK(e.level().tile(kFrontPlane, 10, 5) != 0);
    CHECK(e.level().tile(kFrontPlane, 9, 5) == 0 && e.level().tile(kFrontPlane, 11, 5) == 0);
    // Drawn there, as a tile 4 pixels square.
    CHECK(!(pixel(ed, sx, sy) == e.level().sky));
    for (const int want : {50, 100, 200, 300, 400, 400}) {
        e.sys.key('=');
        CHECK(ed.step());
        CHECK(ed.zoomPercent() == want);
    }
}

// Each plane, and the objects, hidden and shown by their keys; the grid at 100% too.
void testHidden(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.step());
    const auto [mx, my] = ed.middleTile();
    ed.paint(mx, my);
    CHECK(ed.step());
    const auto [sx, sy] = onScreen(ed, mx * kTileSize + 8, my * kTileSize + 8);
    const Color drawn = pixel(ed, sx, sy);
    CHECK(!(drawn == e.level().sky));
    e.sys.key('2', keymod::kShift);
    CHECK(ed.step());
    CHECK(!ed.shown(Editor::Shown::kFront));
    CHECK(pixel(ed, sx, sy) == e.level().sky);
    // Drawn on the back plane, it shows with the front hidden.
    ed.setLayer(Editor::Layer::kBack);
    ed.paint(mx, my);
    CHECK(ed.step());
    CHECK(!(pixel(ed, sx, sy) == e.level().sky));
    e.sys.key('1', keymod::kShift);
    CHECK(ed.step());
    CHECK(!ed.shown(Editor::Shown::kBack) && pixel(ed, sx, sy) == e.level().sky);
    e.sys.key('1', keymod::kShift);
    e.sys.key('2', keymod::kShift);
    e.sys.key('o');
    CHECK(ed.step());
    CHECK(ed.shown(Editor::Shown::kBack) && ed.shown(Editor::Shown::kFront) && !ed.shown(Editor::Shown::kObjects));
    // The layers are still 1 and 2.
    CHECK(ed.layer() == Editor::Layer::kBack);
}

// The level's backdrop drawn behind its tiles, as play draws it, and hidden by K.
void testBackdrop(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const Color red = {200, 30, 30};
    CHECK(writeFile(e.target.path / "red.png", png(16, 16, red)));
    Level level = e.level();
    level.backdrops.push_back({"red.png"});
    CHECK(!saveLevel(e.target.path / kLevelsFolder / "level1.lvl", level));
    CHECK(ed.openLevel("level1.lvl"));
    CHECK(ed.step());
    // The view's top left, the level's sky.
    const auto [sx, sy] = onScreen(ed, ed.viewAt().first + 4, ed.viewAt().second + 4);
    CHECK(pixel(ed, sx, sy) == red);
    e.sys.key('k');
    CHECK(ed.step());
    CHECK(pixel(ed, sx, sy) == e.level().sky);
}

// A picture whose every pixel tells where in it it is, so that a layer a pixel out shows.
std::vector<uint8_t> patterned(int w, int h, uint8_t blue) {
    image::Image img;
    img.w = w;
    img.h = h;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            img.rgba.insert(img.rgba.end(), {uint8_t(x * 6), uint8_t(y * 10), blue, 255});
    return image::encodePng(img);
}

// The backdrop under the view as play draws it for the camera at the view's middle: each kind of layer, at view
// places from the level's top left to its foot on the right, at 100% and 50%, and for widescreen.
void testBackdropScrolls(const std::filesystem::path &tmp) {
    const Backdrop kinds[] = {
        {"far.png", 50, 50, false, 0, BackdropRepeat::kBoth},
        {"still.png", 0, 0, false, 30, BackdropRepeat::kNone},
        {"hills.png", 100, 100, true, -6, BackdropRepeat::kAcross},
        {"near.png", 150, 25, true, 8, BackdropRepeat::kBoth},
        {"low.png", 25, 75, true, 0, BackdropRepeat::kNone},
    };
    for (const bool wide : {false, true}) {
        Editing e(tmp / (wide ? "wide" : "narrow"));
        if (wide) {
            e.target.settings[kScreenShapeSetting] = kWideScreenShape;
            e.editor = std::make_unique<Editor>(e.sys, e.target, nullptr);
            CHECK(!e.editor->open());
        }
        Editor &ed = e.ed();
        uint8_t blue = 40;
        for (const Backdrop &b : kinds)
            CHECK(writeFile(e.target.path / b.file, patterned(37, 23, blue += 40)));
        for (const Backdrop &b : kinds) {
            Level level;
            level.create(100, 40);
            level.backdrops = {b};
            CHECK(!saveLevel(e.target.path / kLevelsFolder / "level1.lvl", level));
            CHECK(ed.openLevel("level1.lvl"));
            while (ed.zoomPercent() != 100) {
                e.sys.key(ed.zoomPercent() > 100 ? '-' : '=');
                CHECK(ed.step());
            }
            if (ed.shown(Editor::Shown::kGrid))
                ed.show(Editor::Shown::kGrid, false);
            for (const int shrink : {1, 2}) {
                for (int step = 0; step < 4; ++step) {
                    CHECK(ed.step());
                    const auto [vx, vy] = ed.viewAt();
                    const Camera camera = ed.backdropCamera();
                    const int screenW = wide ? kWideScreenW : kScreenW;
                    // The screen in the view's middle, as far into the level as play lets it be.
                    const int viewW = kViewW * shrink;
                    CHECK(camera.x == std::clamp(vx + viewW / 2 - screenW / 2, 0, 1600 - screenW));
                    CHECK(camera.y == std::clamp(vy + kViewH * shrink / 2 - kScreenH / 2, 0, 640 - kScreenH));
                    Surface game;
                    game.create(screenW, kScreenH, PixelFormat::kRGBA32);
                    canvas::fill(game, 0, 0, game.w, game.h, level.sky);
                    drawBackdrops(game, ed.art(), level, camera);
                    int same = 0;
                    int compared = 0;
                    for (int sy = kMapTop; sy < kMapTop + kViewH; sy += 3)
                        for (int sx = 0; sx < kViewW; sx += 3) {
                            const int lx = vx + sx * shrink - camera.x;
                            const int ly = vy + (sy - kMapTop) * shrink - camera.y;
                            if (lx < 0 || ly < 0 || lx >= game.w || ly >= game.h)
                                continue;
                            const uint8_t *g = game.row(ly) + size_t(lx) * 4;
                            ++compared;
                            same += pixel(ed, sx, sy) == Color{g[0], g[1], g[2]};
                        }
                    CHECK(compared > 1000 && same == compared);
                    // On across and down, to the level's foot on the right.
                    for (int i = 0; i < 12; ++i)
                        e.sys.key(key::kRight);
                    for (int i = 0; i < 5; ++i)
                        e.sys.key(key::kDown);
                }
                e.sys.key('-');
                for (int i = 0; i < 8; ++i) {
                    e.sys.key(key::kLeft, keymod::kShift);
                    e.sys.key(key::kUp, keymod::kShift);
                }
            }
        }
    }
}

// The minimap: a click on it moves the view there, drawing nothing.
void testMinimap(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    e.sys.key('n');
    CHECK(ed.step());
    CHECK(ed.shown(Editor::Shown::kMinimap));
    const Level before = e.level();
    // 40 x 15 tiles as 150 x 56 pixels, at the view's foot on the right: 306 to 456 across, 327 to 383 down.
    e.sys.click(308, 355);
    CHECK(ed.step());
    CHECK(ed.viewAt().first == 0);
    e.sys.click(454, 355);
    CHECK(ed.step());
    CHECK(ed.viewAt().first == 40 * kTileSize - 230);
    CHECK(e.level() == before);
    // Hidden, a click there draws on the level, in the air over the floor.
    e.sys.key('n');
    CHECK(ed.step());
    e.sys.click(454, 255);
    CHECK(ed.step());
    CHECK(!(e.level() == before));
}

// The game's screen, both shapes, its middle at the mouse.
void testScreenFrame(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    e.sys.key('-');
    e.sys.key('v');
    e.sys.mouse(EventType::kMouseMove, 230, 203);
    CHECK(ed.step());
    CHECK(ed.zoomPercent() == 100 && ed.shown(Editor::Shown::kFrame));
    const Color white = {255, 255, 255};
    const Color blue = {85, 170, 255};
    CHECK(pixel(ed, 230 - kScreenW / 2, 150) == white);
    CHECK(pixel(ed, 230 + kScreenW / 2 - 1, 150) == white);
    CHECK(pixel(ed, 230 - kWideScreenW / 2, 150) == blue);
    CHECK(pixel(ed, 200, 203 - kScreenH / 2) == white);
}

// A level 40 x 16 with a grass floor whose top is row 12, as the physics tests have it.
Level flatLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    return level;
}

// The highest the feet go on a path, above the floor at row 12.
int height(const ReachPath &path) {
    int top = path.feet.front().second;
    for (const auto &[x, y] : path.feet)
        top = std::min(top, y);
    return 12 * kTileUnits - top;
}

const ReachPath *pathOf(const std::vector<ReachPath> &paths, TrialMove move, int dir) {
    for (const ReachPath &p : paths)
        if (p.move == move && p.dir == dir)
            return &p;
    return nullptr;
}

// The paths go as high as the physics tests' jumps, for the game's numbers, and stop at a hazard.
void testReach(const std::filesystem::path &) {
    const Level level = flatLevel();
    Project project;
    const std::vector<ReachPath> paths = reachPaths(level, "", builtinTiles(), project, 3, 11);
    CHECK(paths.size() == 6);
    const ReachPath *held = pathOf(paths, TrialMove::kJumpHeld, 1);
    const ReachPath *tapped = pathOf(paths, TrialMove::kJumpTapped, -1);
    const ReachPath *pogo = pathOf(paths, TrialMove::kPogoHigh, 1);
    CHECK(held && tapped && pogo);
    if (!held || !tapped || !pogo)
        return;
    // physics.cpp's testJumpNumbers: 924 held and 364 tapped for the default numbers.
    CHECK(height(*held) == 924);
    CHECK(height(*tapped) == 364);
    CHECK(height(*pogo) > 4 * kTileUnits);
    CHECK(held->feet.size() == size_t(kReachTicks) + 1 && !held->died);
    CHECK(held->feet.back().first > held->feet.front().first);
    CHECK(tapped->feet.back().first < tapped->feet.front().first);
    // Placed in the air, the player falls to the floor first.
    const std::vector<ReachPath> fallen = reachPaths(level, "", builtinTiles(), project, 3, 4);
    CHECK(!fallen.empty() && fallen.front().feet.front().second == 12 * kTileUnits);
    // Another jump number, another height.
    project.tuning.jump = 64;
    CHECK(height(*pathOf(reachPaths(level, "", builtinTiles(), project, 3, 11), TrialMove::kJumpHeld, 1)) == 1120);
    // Lava to the right ends the paths that way, and not those to the left.
    Level lava = level;
    for (int x = 6; x < lava.width; ++x)
        lava.setTile(kFrontPlane, x, 12, tile::kLava);
    project = Project{};
    const std::vector<ReachPath> burnt = reachPaths(lava, "", builtinTiles(), project, 3, 11);
    CHECK(pathOf(burnt, TrialMove::kJumpHeld, 1)->died);
    CHECK(!pathOf(burnt, TrialMove::kJumpHeld, -1)->died);
    // None on a map, or from outside the level.
    Level map = level;
    map.kind = LevelKind::kMap;
    CHECK(reachPaths(map, "", builtinTiles(), project, 3, 11).empty());
    CHECK(reachPaths(level, "", builtinTiles(), project, -1, 11).empty());
}

bool samePaths(const std::vector<ReachPath> &a, const std::vector<ReachPath> &b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].move != b[i].move || a[i].dir != b[i].dir || a[i].feet != b[i].feet || a[i].died != b[i].died)
            return false;
    return true;
}

// Whether the path's feet are ever at height `y` with the middle between `left` and `right`, in units.
bool stoodAt(const ReachPath &path, int y, int left, int right) {
    return std::any_of(path.feet.begin() + 1, path.feet.end(),
                       [&](const auto &f) { return f.second == y && f.first > left && f.first < right; });
}

// The level's objects play along: a platform caught, an enemy ending a path, and the tiles that throw and slow.
void testReachWithObjects(const std::filesystem::path &) {
    const Level level = flatLevel();
    const Project project;
    const std::vector<ReachPath> bare = reachPaths(level, "", builtinTiles(), project, 3, 11);
    // Objects that do nothing in two seconds change nothing; and the same twice over.
    Level quiet = level;
    quiet.objects.push_back({"start", 2, 11, 1, 1, {}});
    quiet.objects.push_back({"sign", 30, 11, 1, 1, {{"text", "Far off"}}});
    CHECK(samePaths(reachPaths(quiet, "", builtinTiles(), project, 3, 11), bare));
    CHECK(samePaths(reachPaths(quiet, "", builtinTiles(), project, 3, 11),
                    reachPaths(quiet, "", builtinTiles(), project, 3, 11)));
    // A platform moving right, three tiles over the floor ahead: the held jump lands on it and is carried.
    Level ride = level;
    ride.objects.push_back({"platform", 5, 9, 1, 1, {{"dir", "right"}, {"speed", "8"}}});
    const World world(ride, "", builtinTiles(), project, kNormal, Carried{});
    const Actor &platform = world.actors().front();
    CHECK(platform.type == ActorType::kPlatform);
    const int top = platform.y - platform.height;
    const std::vector<ReachPath> carried = reachPaths(ride, "", builtinTiles(), project, 3, 11);
    const ReachPath *held = pathOf(carried, TrialMove::kJumpHeld, 1);
    CHECK(held && stoodAt(*held, top, platform.x - platform.halfWidth, 40 * kTileUnits));
    CHECK(!stoodAt(*pathOf(bare, TrialMove::kJumpHeld, 1), top, 0, 40 * kTileUnits));
    // Walkers ahead end the paths that go to them, and not those away.
    Level walkers = level;
    for (int x = 6; x < 12; ++x)
        walkers.objects.push_back({"walker", x, 11, 1, 1, {}});
    const std::vector<ReachPath> bitten = reachPaths(walkers, "", builtinTiles(), project, 3, 11);
    CHECK(pathOf(bitten, TrialMove::kJumpTapped, 1)->died);
    CHECK(!pathOf(bitten, TrialMove::kJumpHeld, -1)->died);
    CHECK(!pathOf(bare, TrialMove::kJumpTapped, 1)->died);
    // A spring under the start throws the held jump higher than the jump alone.
    Level spring = level;
    spring.setTile(kFrontPlane, 3, 12, tile::kSpring);
    CHECK(height(*pathOf(reachPaths(spring, "", builtinTiles(), project, 3, 11), TrialMove::kJumpHeld, 1)) >
          height(*pathOf(bare, TrialMove::kJumpHeld, 1)));
    // Under water the jump is the swimmer's: not as high, and nobody drowns.
    Level pool = level;
    for (int x = 0; x < pool.width; ++x)
        for (int y = 4; y < 12; ++y)
            pool.setTile(kFrontPlane, x, y, tile::kWater);
    const std::vector<ReachPath> swims = reachPaths(pool, "", builtinTiles(), project, 3, 11);
    const ReachPath *swum = pathOf(swims, TrialMove::kJumpTapped, 1);
    CHECK(swum && !swum->died && height(*swum) != height(*pathOf(bare, TrialMove::kJumpTapped, 1)));
}

// In the editor, R shows the paths from the tile under the mouse, worked out again once the level changes.
void testReachInEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.step());
    // The new level's floor's top is row 12; the start at column 2.
    const auto [sx, sy] = onScreen(ed, 5 * kTileSize + 8, 11 * kTileSize + 8);
    e.sys.key('r');
    e.sys.mouse(EventType::kMouseMove, sx, sy);
    CHECK(ed.step());
    CHECK(ed.shown(Editor::Shown::kReach) && ed.reach().size() == 6);
    const int before = height(*pathOf(ed.reach(), TrialMove::kJumpHeld, 1));
    CHECK(before == 924);
    // A ceiling two tiles over the head.
    for (int x = 3; x < 9; ++x)
        ed.paint(x, 8);
    CHECK(ed.step());
    CHECK(height(*pathOf(ed.reach(), TrialMove::kJumpHeld, 1)) < before);
    e.sys.key('r');
    CHECK(ed.step());
    CHECK(ed.reach().empty());
}

// The ruler measures in tiles with a drag, drawing nothing; Esc puts it away.
void testRuler(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.step());
    const Level before = e.level();
    const auto [x0, y0] = onScreen(ed, 2 * kTileSize + 8, 9 * kTileSize + 8);
    const auto [x1, y1] = onScreen(ed, 5 * kTileSize + 8, 5 * kTileSize + 8);
    e.sys.key('m');
    e.sys.drag(x0, y0, x1, y1);
    CHECK(ed.step());
    CHECK(ed.ruler() && *ed.ruler() == (Editor::Region{2, 9, 3, -4}));
    CHECK(ed.status() == "Ruler: 3 across, 4 up, 5.0 tiles straight");
    CHECK(e.level() == before);
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.shown(Editor::Shown::kRuler) && !ed.ruler());
}

// Typing with a cursor: moved by a character, a line, to a line's ends; a line break only in a box; 4096 at most.
void testTextEdit(const std::filesystem::path &) {
    TextEdit one("Hello");
    CHECK(one.cursor() == 5);
    one.left();
    one.left();
    one.insert("p!");
    CHECK(one.text() == "Help!lo");
    one.insert("\n\tx");
    CHECK(one.text() == "Help!xlo");
    one.start();
    one.erase();
    CHECK(one.text() == "elp!xlo" && one.cursor() == 0);
    one.backspace();
    CHECK(one.text() == "elp!xlo");
    one.end();
    one.backspace();
    CHECK(one.text() == "elp!xl");

    // Columns count characters, as the font draws them: "é" is one, though two bytes.
    TextEdit accents("\xc3\xa9t\xc3\xa9\xc3\xa9"
                     "ab",
                     true);
    CHECK((accents.lineStarts(3) == std::vector<size_t>{0, 5, 9}));
    int accentLine = 0;
    int accentColumn = 0;
    accents.cursorAt(3, accentLine, accentColumn);
    CHECK(accentLine == 2 && accentColumn == 0);
    accents.moveTo(3, 0, 2);
    CHECK(accents.cursor() == 3);
    accents.moveTo(3, 0, 9);
    CHECK(accents.cursor() == 3);
    accents.cursorAt(3, accentLine, accentColumn);
    CHECK(accentLine == 0 && accentColumn == 2);

    TextEdit box("", true);
    box.insert("abcdefgh\nij");
    CHECK(box.text() == "abcdefgh\nij");
    // At 5 columns: "abcde", "fgh", "ij".
    CHECK((box.lineStarts(5) == std::vector<size_t>{0, 5, 9}));
    int line = 0;
    int column = 0;
    box.cursorAt(5, line, column);
    CHECK(line == 2 && column == 2);
    box.up(5);
    box.cursorAt(5, line, column);
    CHECK(line == 1 && column == 2 && box.cursor() == 7);
    box.up(5);
    CHECK(box.cursor() == 2);
    box.lineEnd(5);
    CHECK(box.cursor() == 4); // the full line's last character
    box.down(5);
    box.lineEnd(5);
    CHECK(box.cursor() == 8); // before the line break
    box.home(5);
    CHECK(box.cursor() == 5);
    box.down(5);
    box.down(5);
    CHECK(box.cursor() == box.text().size());
    // A full last line has an empty line after it, for the cursor.
    TextEdit full("abcde", true);
    CHECK((full.lineStarts(5) == std::vector<size_t>{0, 5}));

    TextEdit most(std::string(kMaxTyped - 1, 'a'), true);
    most.insert("bcd");
    CHECK(most.text().size() == kMaxTyped && most.text().back() == 'b');
    TextEdit bigger(std::string(kMaxTyped + 10, 'a'), true, kMaxTyped * 2);
    CHECK(bigger.text().size() == kMaxTyped + 10 && bigger.most() == kMaxTyped * 2);
    TextEdit cut("abcdef", false, 4);
    CHECK(cut.text() == "abcd");

    // A character of several bytes, as a file may have it, is stepped over and deleted whole.
    TextEdit utf("a\xc3\xa9"
                 "b\xe2\x80\x94",
                 true);
    utf.left();
    CHECK(utf.cursor() == 4);
    utf.left();
    utf.left();
    CHECK(utf.cursor() == 1);
    utf.erase();
    CHECK(utf.text() == "ab\xe2\x80\x94" && utf.cursor() == 1);
    utf.end();
    utf.backspace();
    CHECK(utf.text() == "ab");
    TextEdit cutWhole("a\xc3\xa9", false, 2);
    CHECK(cutWhole.text() == "a");
    TextEdit at("\xc3\xa9\xc3\xa9\n", true);
    at.moveTo(10, 0, 1);
    CHECK(at.cursor() == 2);
}

// Lines shown are broken after the last space that fits, a space just past the end hanging on; a word longer than a
// line where it fills it.
void testTextWrap(const std::filesystem::path &) {
    TextEdit words("one two three", true);
    CHECK((words.lineStarts(8) == std::vector<size_t>{0, 8}));
    CHECK((words.lineStarts(7) == std::vector<size_t>{0, 8}));
    CHECK((words.lineStarts(5) == std::vector<size_t>{0, 4, 8, 13}));
    CHECK((words.lineStarts(40) == std::vector<size_t>{0}));
    // End goes to before the space a line's broken at.
    words.start();
    words.lineEnd(8);
    CHECK(words.cursor() == 7);
    words.down(8);
    int line = 0;
    int column = 0;
    words.cursorAt(8, line, column);
    CHECK(line == 1 && column == 5);
    TextEdit longWord("abcdefghij kl", true);
    CHECK((longWord.lineStarts(4) == std::vector<size_t>{0, 4, 8, 11}));
    // A space hanging before a line break makes no empty line of its own.
    TextEdit hanging("abc \nd", true);
    CHECK((hanging.lineStarts(3) == std::vector<size_t>{0, 5}));
    // After it, before the line break, the cursor is at the line's end, and so is a selection of both.
    hanging.setCursor(4);
    hanging.cursorAt(3, line, column);
    CHECK(line == 0 && column == 3);
    hanging.select(0, 5);
    int first = 0;
    int last = 0;
    CHECK(hanging.selectedColumns(3, 0, first, last) && first == 0 && last == 4);
    // A word of characters of several bytes is broken between characters.
    TextEdit accents("\xc3\xa9\xc3\xa9\xc3\xa9 \xc3\xa9", true);
    CHECK((accents.lineStarts(2) == std::vector<size_t>{0, 4, 7}));
}

// Selecting with the moves, typing and deleting over it, cutting and pasting, a word, and finding.
void testTextSelect(const std::filesystem::path &) {
    TextEdit t("Hello world", true);
    CHECK(!t.selecting());
    for (int i = 0; i < 5; ++i)
        t.left(true);
    CHECK(t.selecting() && t.selected() == "world" && (t.selection() == std::pair<size_t, size_t>{6, 11}));
    t.insert("there");
    CHECK(t.text() == "Hello there" && !t.selecting() && t.cursor() == 11);
    t.home(40, true);
    CHECK(t.selected() == "Hello there");
    // Nothing that can be typed leaves the selection as it is.
    t.insert("\t");
    CHECK(t.selected() == "Hello there");
    // A move without Shift drops it, to its side.
    t.left();
    CHECK(!t.selecting() && t.cursor() == 0);
    t.end(true);
    t.right();
    CHECK(!t.selecting() && t.cursor() == 11);
    t.selectAll();
    t.backspace();
    CHECK(t.text().empty() && t.cursor() == 0);

    // Characters of several bytes are selected whole, and counted as one column each.
    TextEdit u("a\xc3\xa9"
               "b",
               true);
    u.start();
    u.right(true);
    u.right(true);
    CHECK(u.selected() == "a\xc3\xa9");
    int first = 0;
    int last = 0;
    CHECK(u.selectedColumns(10, 0, first, last) && first == 0 && last == 2);
    u.select(2, 4); // inside "é": kept between characters
    CHECK((u.selection() == std::pair<size_t, size_t>{1, 4}));
    CHECK(u.cut() == "\xc3\xa9"
                     "b" &&
          u.text() == "a");
    // A selection that takes a line break covers a column past its line.
    TextEdit n("ab\ncd", true);
    n.select(1, 4);
    CHECK(n.selectedColumns(10, 0, first, last) && first == 1 && last == 3);
    CHECK(n.selectedColumns(10, 1, first, last) && first == 0 && last == 1);
    n.erase();
    CHECK(n.text() == "ad" && n.cursor() == 1);

    // Pasted: \r\n a line break, a tab a space, a bad byte left out, a character of several kept; one line makes a
    // line break a space.
    TextEdit lines("", true);
    lines.paste("a\r\nb\tc\xff\xc3\xa9\rd");
    CHECK(lines.text() == "a\nb c\xc3\xa9\nd");
    TextEdit one("", false);
    one.paste("a\r\nb\n");
    CHECK(one.text() == "a b ");
    TextEdit most("", true, 4);
    most.paste("ab\xc3\xa9\xc3\xa9");
    CHECK(most.text() == "ab\xc3\xa9");
    // Pasted over a selection, in its place.
    lines.select(2, 5);
    lines.paste("X");
    CHECK(lines.text() == "a\nX\xc3\xa9\nd");

    // A double click's word: letters and digits, spaces, or one of the rest.
    TextEdit w("foo, bar_1  baz", true);
    w.setCursor(6);
    w.selectWord();
    CHECK(w.selected() == "bar_1");
    w.setCursor(11);
    w.selectWord();
    CHECK(w.selected() == "  ");
    w.setCursor(3);
    w.selectWord();
    CHECK(w.selected() == ",");
    w.end();
    w.selectWord();
    CHECK(w.selected() == "baz");

    // Found in either case, going round at the end, and back.
    TextEdit f("Abc abc ABC", true);
    f.start();
    bool wrapped = true;
    CHECK(f.find("abc", false, &wrapped) && !wrapped && (f.selection() == std::pair<size_t, size_t>{0, 3}));
    CHECK(f.find("abc", false) && (f.selection() == std::pair<size_t, size_t>{4, 7}));
    CHECK(f.find("abc", false) && (f.selection() == std::pair<size_t, size_t>{8, 11}));
    CHECK(f.find("abc", false, &wrapped) && wrapped && (f.selection() == std::pair<size_t, size_t>{0, 3}));
    CHECK(f.find("abc", true, &wrapped) && wrapped && (f.selection() == std::pair<size_t, size_t>{8, 11}));
    CHECK(f.find("abc", true, &wrapped) && !wrapped && (f.selection() == std::pair<size_t, size_t>{4, 7}));
    CHECK(!f.find("abd", false) && (f.selection() == std::pair<size_t, size_t>{4, 7}));
    CHECK(!f.find("", false) && !f.find("Abc abc ABC!", false));
}

// The Texts panel: Shift and the keys, the mouse, a double click and Ctrl+A select; Ctrl+C, X and V copy, cut and
// paste through the system's clipboard, each paste or cut a step to undo; Ctrl+F and F3 find.
void testTextsSelecting(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Texts", false));
    Editing e(tmp, true);
    Editor &ed = e.ed();
    const std::string story = ed.gameText(Editor::GameText::kStory).text();
    const auto text = [&]() -> const TextEdit & { return ed.gameText(Editor::GameText::kStory); };
    // A place in the box, by its line and column.
    const auto at = [](int line, int column) { return std::pair<int, int>{8 + column * 6, 36 + line * 11 + 5}; };
    CHECK(ed.editText(Editor::GameText::kStory));
    e.sys.key('a', keymod::kCtrl);
    e.sys.type("One two three.");
    CHECK(ed.step());
    CHECK(text().text() == "One two three.");
    // Typed over everything, and taken back, in one step.
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == story);
    e.sys.key('y', keymod::kCtrl);
    e.sys.key(key::kHome, keymod::kShift);
    e.sys.key('c', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().selected() == "One two three." && e.sys.clipboard() == "One two three.");
    CHECK(ed.clipboard().width == 0); // not the level's
    e.sys.key(key::kEnd);
    e.sys.key(key::kReturn);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == "One two three.\nOne two three.");
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == "One two three.\n");
    e.sys.key('y', keymod::kCtrl);
    for (int i = 0; i < 6; ++i)
        e.sys.key(key::kLeft, keymod::kShift);
    e.sys.key('x', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == "One two three.\nOne two " && e.sys.clipboard() == "three.");
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == "One two three.\nOne two three.");
    e.sys.key('y', keymod::kCtrl);

    // A double click takes a word, and what's typed takes its place, one step with what's typed after.
    const auto [wx, wy] = at(0, 5);
    e.sys.doubleClick(wx, wy);
    CHECK(ed.step());
    CHECK(text().selected() == "two");
    e.sys.type("2");
    e.sys.type("2");
    CHECK(ed.step());
    CHECK(text().text() == "One 22 three.\nOne two ");
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == "One two three.\nOne two ");
    // The word is the one of the character under the mouse, on its right half too, at a word's last letter.
    const auto [ox, oy] = at(0, 6);
    e.sys.doubleClick(ox + 4, oy);
    CHECK(ed.step());
    CHECK(text().selected() == "two");
    // A click, then Shift and a click; a drag across a line's end.
    const auto [x0, y0] = at(0, 0);
    const auto [x3, y3] = at(0, 3);
    e.sys.click(x0, y0);
    e.sys.click(x3, y3, MouseButton::kLeft, keymod::kShift);
    CHECK(ed.step());
    CHECK(text().selected() == "One");
    const auto [dx0, dy0] = at(0, 8);
    const auto [dx1, dy1] = at(1, 3);
    e.sys.drag(dx0, dy0, dx1, dy1);
    CHECK(ed.step());
    CHECK(text().selected() == "three.\nOne");
    e.sys.key(key::kDelete);
    CHECK(ed.step());
    CHECK(text().text() == "One two  two ");
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == "One two three.\nOne two ");

    // Found with Ctrl+F, typed on the status line; F3 the next, going round, Shift+F3 the one before.
    e.sys.key('a', keymod::kCtrl);
    e.sys.type("Alpha beta alpha Beta");
    e.sys.key(key::kHome, keymod::kCtrl);
    e.sys.key('f', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.finding() && ed.finding()->text().empty());
    e.sys.type("alpha");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(text().text() == "Alpha beta alpha Beta" && text().selected() == "Alpha" && text().cursor() == 5);
    e.sys.key(key::kF1 + 2);
    CHECK(ed.step());
    CHECK(text().cursor() == 16 && ed.status() == "Found");
    e.sys.key(key::kF1 + 2);
    CHECK(ed.step());
    CHECK(text().cursor() == 5 && ed.status() == "Found, going round from the start");
    e.sys.key(key::kF1 + 2, keymod::kShift);
    CHECK(ed.step());
    CHECK(text().cursor() == 16 && ed.status() == "Found, going round from the end");
    // Esc puts the search away, the text still shown; F3 goes on finding what was looked for.
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.finding() && ed.editingTexts());
    e.sys.key(key::kF1 + 2);
    CHECK(ed.step());
    CHECK(text().cursor() == 5);
    // Opened again on a selection, that's what's looked for.
    e.sys.key(key::kRight);
    e.sys.key(key::kRight);
    e.sys.key(key::kRight, keymod::kShift);
    e.sys.key(key::kRight, keymod::kShift);
    e.sys.key(key::kRight, keymod::kShift);
    e.sys.key(key::kRight, keymod::kShift);
    e.sys.key('f', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.finding() && ed.finding()->text() == "beta");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(text().cursor() == 21);
    e.sys.key(key::kBackspace);
    e.sys.type("zzz");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.status() == "\"zzz\" isn't in the text" && text().cursor() == 21);
    e.sys.key(key::kEscape);

    // Without a clipboard of the system's, the editor keeps what's copied itself.
    e.sys.noClipboard = true;
    e.sys.key('a', keymod::kCtrl);
    e.sys.key('c', keymod::kCtrl);
    e.sys.key(key::kEnd, keymod::kCtrl);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(text().text() == "Alpha beta alpha BetaAlpha beta alpha Beta");
}

// The sign's box selects, copies, pastes and finds as the Texts panel does; a click in it keeps it open.
void testBoxSelecting(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int sign = ed.placeObject("sign", 5, 11);
    CHECK(sign >= 0);
    ed.setLayer(Editor::Layer::kObjects);
    ed.chooseObject(sign);
    const auto inLevel = std::count_if(objectSpecs().begin(), objectSpecs().end(), [&](const ObjectSpec &spec) {
        return spec.where != Where::kMap && spec.type != std::string_view("enemy") &&
               objectOffered(spec.type, ed.project());
    });
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 69 + int((inLevel + 8) / 9) * 25 + 5);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->text() == "Hello!");
    const Level levelClip = ed.clipboard();
    e.sys.key('a', keymod::kCtrl);
    e.sys.key('x', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->text().empty() && e.sys.clipboard() == "Hello!");
    e.sys.key('v', keymod::kCtrl);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.typing()->text() == "Hello!Hello!" && ed.clipboard() == levelClip);
    // In the box's lines, at 6 pixels a column from x 12 and 11 a line from y 50.
    e.sys.click(12 + 6 * 6, 55);
    e.sys.key(key::kEnd, keymod::kShift);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->selected() == "Hello!");
    e.sys.type("X");
    CHECK(ed.step());
    CHECK(ed.typing()->text() == "Hello!X");
    e.sys.drag(12, 55, 12 + 4 * 6, 55);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->selected() == "Hell");
    e.sys.key('f', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.finding() && ed.finding()->text() == "Hell");
    e.sys.key(key::kBackspace);
    e.sys.type("o!x");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.typing()->selected() == "o!X");
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(ed.typing() && !ed.finding());
    e.sys.key(key::kReturn, keymod::kCtrl);
    CHECK(ed.step());
    CHECK(!ed.typing() && e.level().objects[size_t(sign)].prop("text") == "Hello!X");
}

// A field on the status line shows its selection, and counts a character of several bytes as one column.
void testFieldSelecting(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    e.sys.key('c', keymod::kCtrl | keymod::kShift);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->text().empty());
    CHECK(e.sys.setClipboardText("ab\xc3\xa9"
                                 "cd"));
    e.sys.key('v', keymod::kCtrl);
    e.sys.key(key::kHome, keymod::kShift);
    CHECK(ed.step());
    CHECK(ed.typing()->selected() == "ab\xc3\xa9"
                                     "cd");
    // After "Save as the stamp named: ", 6 pixels a column, on the row above the letters.
    const int tx = 4 + 25 * 6;
    const int y = 400 - 13 + 1;
    const Color selected = {48, 80, 160};
    CHECK(pixel(ed, tx + 4 * 6 + 3, y) == selected && !(pixel(ed, tx + 5 * 6 + 3, y) == selected));
    e.sys.key(key::kEnd);
    CHECK(ed.step());
    const Color cursor = {255, 255, 85};
    CHECK(pixel(ed, tx + 5 * 6 - 1, y) == cursor && !(pixel(ed, tx + 6 * 6 - 1, y) == cursor));
}

// A sign's message typed in the box: line breaks kept, a long text whole, saved and read back the same.
void testMessageBox(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int sign = ed.placeObject("sign", 5, 11);
    CHECK(sign >= 0);
    ed.setLayer(Editor::Layer::kObjects);
    ed.chooseObject(sign);
    const auto inLevel = std::count_if(objectSpecs().begin(), objectSpecs().end(), [&](const ObjectSpec &spec) {
        // A game's enemy is placed by its type, from buttons of their own.
        return spec.where != Where::kMap && spec.type != std::string_view("enemy") &&
               objectOffered(spec.type, ed.project());
    });
    const int firstRowY = 69 + int((inLevel + 8) / 9) * 25 + 5;
    CHECK(ed.step());
    e.sys.click(kPanelRowX, firstRowY);
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->lines() && ed.typing()->text() == "Hello!");
    e.sys.key(key::kBackspace);
    e.sys.type(" Read me.");
    e.sys.key(key::kReturn);
    const std::string longLine(120, 'x');
    e.sys.type(longLine.substr(0, 30));
    e.sys.type(longLine.substr(30, 30));
    e.sys.type(longLine.substr(60, 30));
    e.sys.type(longLine.substr(90, 30));
    // Back to the start of the text, and a word put in there.
    e.sys.key(key::kHome, keymod::kCtrl);
    e.sys.type("Oh. ");
    CHECK(ed.step());
    CHECK(ed.typing() && ed.typing()->text() == "Oh. Hello Read me.\n" + longLine);
    CHECK(objectProp(e.level().objects[size_t(sign)], "text") == "Hello!");
    e.sys.key(key::kReturn, keymod::kCtrl);
    CHECK(ed.step());
    CHECK(!ed.typing());
    CHECK(e.level().objects[size_t(sign)].prop("text") == "Oh. Hello Read me.\n" + longLine);
    CHECK(ed.save());
    Level saved;
    CHECK(!loadLevel(e.target.path / kLevelsFolder / "level1.lvl", saved));
    CHECK(saved.objects[size_t(sign)].prop("text") == "Oh. Hello Read me.\n" + longLine);
    // A field of one line keeps Enter for taking it: the level's name, typed at its start and its end.
    const std::string name = e.level().name;
    e.sys.click(416, kToolbarY);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 53);
    CHECK(ed.step());
    CHECK(ed.typing() && !ed.typing()->lines() && ed.typing()->text() == name);
    e.sys.key(key::kHome);
    e.sys.type("My ");
    e.sys.key(key::kEnd);
    e.sys.type("!");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(!ed.typing() && e.level().name == "My " + name + "!");
}

// A message as the game shows it: wrapped at 40, a page of 14 lines at a time, a word too long broken.
void testMessagePages(const std::filesystem::path &) {
    CHECK((wrapWords("one two  three\n\nfour", 9) == std::vector<std::string>{"one two", "three", "", "four"}));
    CHECK((wrapWords("abcdefghij kl", 4) == std::vector<std::string>{"abcd", "efgh", "ij", "kl"}));
    CHECK(wrapWords("end\n\n", 40).size() == 1);
    // Counted in characters: "été" is three, so it and "a" fit five.
    CHECK((wrapWords("\xc3\xa9t\xc3\xa9 a", 5) == std::vector<std::string>{"\xc3\xa9t\xc3\xa9 a"}));
    CHECK((wrapWords("\xc3\xa9\xc3\xa9\xc3\xa9", 2) == std::vector<std::string>{"\xc3\xa9\xc3\xa9", "\xc3\xa9"}));
    std::vector<std::string> lines;
    for (int i = 0; i < 30; ++i)
        lines.push_back("line");
    CHECK(messagePages(lines.size()) == 3 && messagePages(0) == 1 && messagePages(14) == 1);
    const std::vector<std::string> first = messagePage(lines, 0);
    CHECK(first.size() == size_t(kMessageLines) + 1 && first.back() == "(1 of 3: a key reads on)");
    CHECK(messagePage(lines, 2).size() == 2);
}

// Check names the frames, sounds and music the engine passes over, with the name meant where one is near.
void testMediaCheck(const std::filesystem::path &tmp) {
    Editing e(tmp);
    const std::filesystem::path game = e.target.path;
    CHECK(writeFile(game / "sprites.png", png(32, 32, {10, 200, 10})));
    CHECK(!writeText(game / "sprites.ini", "[frames]\nplayer.stand=0 0 8 8 4 8\nplayer.stnad=0 0 8 8 4 8\n"
                                           "zzzz=0 0 4 4 0 0\n"));
    std::filesystem::create_directories(game / kSoundsFolder);
    std::filesystem::create_directories(game / kMusicFolder);
    CHECK(writeFile(game / kSoundsFolder / "pogo.wav", wav()));
    CHECK(writeFile(game / kSoundsFolder / "jumps.wav", wav()));
    CHECK(writeFile(game / kSoundsFolder / "jump.wav", {'n', 'o', 'p', 'e'}));
    CHECK(writeFile(game / kSoundsFolder / "land.ogg", wav())); // read by what it holds, not its name
    CHECK(writeFile(game / kSoundsFolder / "pogo.ogg", wav()));
    CHECK(writeFile(game / kSoundsFolder / "jump.txt", wav()));
    CHECK(writeFile(game / kMusicFolder / "broken.mid", {'n', 'o', 'p', 'e'}));
    CHECK(writeFile(game / kMusicFolder / "theme.ogg", {'n', 'o'}));
    CHECK(writeFile(game / kMusicFolder / "song.xm", {'n', 'o'}));
    CHECK(writeFile(game / kMusicFolder / "notes.txt", {'n', 'o'}));
    CHECK(writeFile(game / kMusicFolder / "loop.wav", wav()));
    Art art;
    CHECK(art.load(game).empty());
    CHECK((art.unknownFrames() == std::vector<std::string>{"player.stnad", "zzzz"}));
    const std::vector<std::string> problems = mediaProblems(game, art);
    const auto says = [&](const std::string &text) {
        return std::any_of(problems.begin(), problems.end(),
                           [&](const std::string &p) { return p.find(text) != std::string::npos; });
    };
    CHECK(says("frame player.stnad isn't one the engine draws, so it's never shown (player.stand?)"));
    CHECK(says("frame zzzz isn't one the engine draws, so it's never shown") && !says("zzzz isn't one the engine "
                                                                                      "draws, so it's never shown ("));
    CHECK(says("sounds/jumps.wav isn't named as one of the engine's sounds, so it's never played (jump.wav?)"));
    CHECK(says("sounds/jump.wav can't be played"));
    CHECK(says("sounds/pogo.ogg is passed over: sounds/pogo.wav is the one played"));
    CHECK(says("sounds/jump.txt isn't a sound the engine plays"));
    CHECK(says("music/broken.mid can't be read as MIDI"));
    CHECK(says("music/theme.ogg can't be played"));
    CHECK(says("music/song.xm can't be read as a tracker module"));
    CHECK(says("music/notes.txt isn't music the engine plays"));
    CHECK(!says("sounds/pogo.wav isn't") && !says("land.ogg") && !says("loop.wav") && problems.size() == 10);
    CHECK(hasOwnSound(game, Sfx::kPogo) && hasOwnSound(game, Sfx::kJump) && hasOwnSound(game, Sfx::kLand));
    CHECK(ownSoundFile(game, Sfx::kPogo).filename() == "pogo.wav" &&
          ownSoundFile(game, Sfx::kLand).filename() == "land.ogg");
    CHECK(!hasOwnSound(game, Sfx::kShoot));
    CHECK(nearestName("jmup", {"jump", "land"}) == "jump");
    CHECK(nearestName("xyzzy", {"jump", "land"}).empty());
    CHECK(nearestName("ab", {"aa", "bb"}).empty()); // as near to either

    // The editor's Check lists them with the game's own problems.
    Editing again(tmp, true);
    again.sys.click(509, kToolbarY);
    CHECK(again.ed().step());
    again.sys.click(509, kToolbarY);
    CHECK(again.ed().step());
    const std::vector<Problem> &found = again.ed().problems();
    CHECK(std::any_of(found.begin(), found.end(),
                      [](const Problem &p) { return p.text.find("player.stnad") != std::string::npos; }));
    // The sample game has none.
    CHECK(!writeNewGame(tmp / "sample", "Sample", false));
    Art sample;
    CHECK(sample.load(tmp / "sample").empty() && mediaProblems(tmp / "sample", sample).empty());
}

// The PC speaker's sounds: the engine's each short, read back from its text, of a priority from 0 to 3. On the one
// voice a lesser sound doesn't cut a greater, and the rest play as they come; the sound card's play as they did,
// the speaker's turned on and off again or not. A game's speaker.txt gives the sounds of its lines, and Check names
// the lines it passes over.
void testSpeakerSounds(const std::filesystem::path &tmp) {
    for (int i = 0; i < int(Sfx::kCount); ++i) {
        const std::vector<audio::SpeakerStep> steps = builtinSpeakerSteps(Sfx(i));
        std::vector<audio::SpeakerStep> back;
        CHECK(!steps.empty() && !audio::parseSpeakerSteps(audio::formatSpeakerSteps(steps), back) && back == steps);
        CHECK(speakerPriority(Sfx(i)) >= 0 && speakerPriority(Sfx(i)) <= 3);
        int ticks = 0;
        for (const audio::SpeakerStep &step : steps)
            ticks += step.ticks;
        CHECK(ticks <= kSpeakerTicks / 2);
    }
    CHECK(speakerPriority(Sfx::kDie) > speakerPriority(Sfx::kHurt) &&
          speakerPriority(Sfx::kHurt) > speakerPriority(Sfx::kJump) &&
          speakerPriority(Sfx::kJump) > speakerPriority(Sfx::kLand));

    CHECK(!writeNewGame(tmp / "game", "Beeps", false));
    const std::filesystem::path game = tmp / "game";
    constexpr int kRate = 22050;
    std::vector<int16_t> out(2 * 4096);
    std::vector<int16_t> wanted(2 * 4096);
    // What a mixer of its own makes of `sound` alone.
    const auto alone = [&](const audio::Sound &sound) {
        audio::Mixer only(kRate);
        only.play(std::make_shared<audio::Sound>(sound), audio::SoundType::kEffects);
        only.mix(wanted.data(), 4096);
        return wanted;
    };
    {
        audio::Mixer mixer(kRate);
        SoundPlayer sounds(&mixer, game);
        CHECK(!sounds.speaker() && !sounds.speaking());
        sounds.play(Sfx::kJump);
        mixer.mix(out.data(), 4096);
        CHECK(out == alone(makeBuiltinSound(Sfx::kJump, kRate)));
        sounds.setSpeaker(true);
        sounds.setSpeaker(false);
        sounds.play(Sfx::kJump);
        mixer.mix(out.data(), 4096);
        CHECK(out == alone(makeBuiltinSound(Sfx::kJump, kRate)));
    }
    audio::Mixer mixer(kRate);
    SoundPlayer sounds(&mixer, game);
    sounds.setSpeaker(true);
    CHECK(sounds.speaker() && !sounds.ownSpeakerSound(Sfx::kJump));
    sounds.play(Sfx::kJump);
    mixer.mix(out.data(), 4096);
    CHECK(out == alone(makeSpeakerSound(builtinSpeakerSteps(Sfx::kJump), kRate)));
    sounds.play(Sfx::kDie);
    sounds.play(Sfx::kJump);
    CHECK(sounds.speaking() == Sfx::kDie && sounds.played(Sfx::kJump) == 2);
    sounds.play(Sfx::kLife);
    CHECK(sounds.speaking() == Sfx::kLife);
    for (int i = 0; i < 3; ++i)
        mixer.mix(out.data(), 4096);
    CHECK(!sounds.speaking());
    sounds.play(Sfx::kLand);
    CHECK(sounds.speaking() == Sfx::kLand);
    // Off, nothing sounds, and it's counted all the same.
    sounds.setSoundVolume(0);
    sounds.play(Sfx::kDie);
    CHECK(sounds.speaking() == Sfx::kLand && sounds.played(Sfx::kDie) == 2);

    CHECK(!writeText(game / "Speaker.TXT", "# The game's own beeps\n"
                                           "jump = 500-1500x6\n"
                                           "Jump = 400x2\n"
                                           "jmup = 400x2\n"
                                           "land = 400\n"
                                           "just words\n"
                                           "\n"
                                           "POGO=0x3 800x3\r\n"));
    std::vector<std::string> problems;
    const auto own = readSpeakerFile(game, &problems);
    CHECK((own[size_t(Sfx::kJump)] == std::vector<audio::SpeakerStep>{{500, 1500, 6}}));
    CHECK((own[size_t(Sfx::kPogo)] == std::vector<audio::SpeakerStep>{{0, 0, 3}, {800, 800, 3}}));
    CHECK(own[size_t(Sfx::kLand)].empty() && own[size_t(Sfx::kShoot)].empty());
    CHECK((problems == std::vector<std::string>{
                           "speaker.txt: line 3: jump is given already, on line 2, so this is passed over",
                           "speaker.txt: line 4: jmup isn't one of the engine's sounds, so it's never played (jump?)",
                           "speaker.txt: line 5: land can't be played (\"400\" isn't a step: <hz>x<ticks>, "
                           "<from>-<to>x<ticks> or 0x<ticks>), so the engine's own is",
                           "speaker.txt: line 6: it isn't <sound>=<steps>, so it's passed over"}));
    CHECK(speakerFileProblems(game) == problems);
    Art art;
    CHECK(art.load(game).empty());
    const std::vector<std::string> media = mediaProblems(game, art);
    CHECK(std::find(media.begin(), media.end(), problems[1]) != media.end());
    // Read again as it's asked to be.
    CHECK(!sounds.ownSpeakerSound(Sfx::kJump));
    sounds.setSpeaker(true, true);
    CHECK(sounds.ownSpeakerSound(Sfx::kJump) && sounds.ownSpeakerSound(Sfx::kPogo) &&
          !sounds.ownSpeakerSound(Sfx::kLand));
    sounds.setSoundVolume(100);
    for (int i = 0; i < 3; ++i)
        mixer.mix(out.data(), 4096);
    sounds.play(Sfx::kJump);
    mixer.mix(out.data(), 4096);
    CHECK(out == alone(makeSpeakerSound({{500, 1500, 6}}, kRate)));

    // A byte-order mark, as Notepad may write, before the first line's name.
    CHECK(!writeText(game / "Speaker.TXT", "\xEF\xBB\xBFjump = 400x2\r\nland = 90x3\r\n"));
    problems.clear();
    const auto marked = readSpeakerFile(game, &problems);
    CHECK(problems.empty() && (marked[size_t(Sfx::kJump)] == std::vector<audio::SpeakerStep>{{400, 400, 2}}));
}

// Music is played as its extension says: MIDI, a tracker module played as it's heard, or a recording looped
// whole; each through the mixer's music, held by pauseMusic. One that can't be read as its kind isn't played. A sound
// is the game's own in any kind the decoder reads.
void testMusicKinds(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Music", false));
    const std::filesystem::path game = tmp / "game";
    CHECK(writeFile(game / kMusicFolder / "tune.mod", mod()));
    CHECK(writeFile(game / kMusicFolder / "tune.wav", wav(square(8000))));
    CHECK(writeFile(game / kMusicFolder / "bad.xm", {'n', 'o'}));
    CHECK(writeFile(game / kMusicFolder / "bad.ogg", {'n', 'o'}));
    CHECK(writeFile(game / kMusicFolder / "tune.txt", wav(square(800))));
    std::filesystem::create_directories(game / kSoundsFolder);
    CHECK(writeFile(game / kSoundsFolder / "jump.flac", wav(square(800))));
    audio::Mixer mixer(22050);
    SoundPlayer sounds(&mixer, game);
    std::vector<int16_t> out(2 * 4096);
    const auto loud = [&] {
        mixer.mix(out.data(), 4096);
        return std::any_of(out.begin(), out.end(), [](int16_t v) { return v != 0; });
    };
    for (const std::string file : {"title.mid", "tune.mod", "tune.wav"}) {
        sounds.music(file);
        CHECK(sounds.playing() == file && mixer.isTypePlaying(audio::SoundType::kMusic));
        if (file != "title.mid") {
            CHECK(loud());
            sounds.pauseMusic(true);
            CHECK(!loud());
            sounds.pauseMusic(false);
            CHECK(loud());
        }
    }
    // The recording loops: still playing after more than its second.
    sounds.music("tune.wav");
    for (int i = 0; i < 10; ++i)
        mixer.mix(out.data(), 4096);
    CHECK(mixer.isTypePlaying(audio::SoundType::kMusic) && loud());
    for (const std::string file : {"bad.xm", "bad.ogg", "tune.txt", "none.mod"}) {
        sounds.music(file);
        CHECK(!mixer.isTypePlaying(audio::SoundType::kMusic));
    }
    sounds.music("");
    CHECK(!mixer.isTypePlaying(audio::SoundType::kMusic));
    // The game's jump, a FLAC by its name but a WAV within: played instead of the engine's.
    CHECK(ownSoundFile(game, Sfx::kJump).filename() == "jump.flac");
    sounds.play(Sfx::kJump);
    CHECK(mixer.isTypePlaying(audio::SoundType::kEffects));

    // The editor's lists of music have every kind, and Check passes the good ones.
    Art art;
    CHECK(art.load(game).empty());
    const std::vector<std::string> problems = mediaProblems(game, art);
    const auto says = [&](const std::string &text) {
        return std::any_of(problems.begin(), problems.end(),
                           [&](const std::string &p) { return p.find(text) != std::string::npos; });
    };
    CHECK(!says("tune.mod") && !says("tune.wav") && !says("jump.flac") && says("bad.xm") && says("bad.ogg") &&
          says("tune.txt") && problems.size() == 3);
}

// A tracker module plays as the mixer pulls it, from the first block: the whole song's sound as rendered, past the
// five minutes it was once cut at, held where it is while paused, quieter with the music's volume, and round again at
// its end.
void testTrackerStream(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Music", false));
    const std::filesystem::path game = tmp / "game";
    CHECK(writeFile(game / kMusicFolder / "long.mod", longMod()));
    constexpr int kRate = 22050;
    constexpr int kBlock = 4096;
    audio::TrackerModule module;
    audio::Sound whole;
    CHECK(!audio::loadTrackerModule(longMod(), module));
    CHECK(!audio::renderTrackerModule(module, kRate, 0, 320, whole) && whole.frames() == size_t(320 * kRate));
    audio::Mixer mixer(kRate);
    SoundPlayer sounds(&mixer, game);
    sounds.music("long.mod");
    CHECK(sounds.playing() == "long.mod" && mixer.isTypePlaying(audio::SoundType::kMusic));
    std::vector<int16_t> out(2 * kBlock);
    size_t at = 0; // frames heard
    const auto heard = [&] {
        mixer.mix(out.data(), kBlock);
        const bool same = std::equal(out.begin(), out.end(), whole.samples.begin() + std::ptrdiff_t(2 * at));
        at += kBlock;
        return same;
    };
    bool same = true;
    for (int i = 0; i < 50; ++i)
        same = heard() && same;
    CHECK(same);
    sounds.pauseMusic(true);
    mixer.mix(out.data(), kBlock);
    CHECK(std::all_of(out.begin(), out.end(), [](int16_t v) { return v == 0; }));
    CHECK(mixer.isTypePlaying(audio::SoundType::kMusic));
    sounds.pauseMusic(false);
    while (at + kBlock < size_t(305 * kRate))
        same = heard() && same;
    CHECK(same && at > size_t(300 * kRate));
    // Half the volume: about half as loud.
    sounds.setMusicVolume(50);
    mixer.mix(out.data(), kBlock);
    int peak = 0;
    int full = 0;
    for (size_t i = 0; i < out.size(); ++i) {
        peak = std::max(peak, std::abs(int(out[i])));
        full = std::max(full, std::abs(int(whole.samples[2 * at + i])));
    }
    at += kBlock;
    CHECK(full > 1000 && std::abs(2 * peak - full) < full / 10);
    sounds.setMusicVolume(100);
    // Past its 465 s it goes round: still playing, and heard.
    for (; at < size_t(470 * kRate); at += kBlock)
        mixer.mix(out.data(), kBlock);
    CHECK(mixer.isTypePlaying(audio::SoundType::kMusic));
    bool loud = false;
    for (int i = 0; i < 20 && !loud; ++i) {
        mixer.mix(out.data(), kBlock);
        loud = std::any_of(out.begin(), out.end(), [](int16_t v) { return v != 0; });
    }
    CHECK(loud);
}

// The Art panel plays the game's sounds and its music, the music only while it's open, and shows the frames.
void testArtPanel(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Art", false));
    Editing e(tmp, true);
    Editor &ed = e.ed();
    CHECK(ed.step());
    e.sys.click(kArtButtonX, kToolbarY);
    CHECK(ed.step());
    // The frames: the first group shown, then another chosen from the list, from y 177.
    const std::vector<uint8_t> first = ed.screen().pixels;
    e.sys.click(kPanelRowX, 177 + 5 * 11 + 5);
    CHECK(ed.step());
    CHECK(ed.screen().pixels != first);
    // Sounds: a click plays one.
    e.sys.click(kPanelRowX, 42);
    CHECK(ed.step());
    CHECK(ed.sounds().played(Sfx::kJump) == 0);
    e.sys.click(kPanelRowX, 68);
    CHECK(ed.step());
    CHECK(ed.sounds().played(Sfx::kJump) == 1);
    CHECK(ed.status() == "Played jump");
    // Music: played, stopped, and stopped when the panel closes.
    e.sys.click(kPanelRowX, 42);
    CHECK(ed.step());
    e.sys.click(kPanelRowX, 68);
    CHECK(ed.step());
    const std::string tune = ed.sounds().playing();
    CHECK(!tune.empty() && ed.status() == "Playing " + tune);
    e.sys.click(kPanelRowX, 68);
    CHECK(ed.step());
    CHECK(ed.sounds().playing().empty());
    e.sys.click(kPanelRowX, 68);
    CHECK(ed.step());
    CHECK(!ed.sounds().playing().empty());
    e.sys.click(kArtButtonX, kToolbarY);
    CHECK(ed.step());
    CHECK(ed.sounds().playing().empty());
}

// The Texts panel: T opens it on story.txt; what's typed goes into the text, not the level, with its own undo, and
// the game's screen under it follows the page the cursor is on. Ctrl+S saves it with the level, leaving asks
// first, Check reads it as typed, and a problem of it is shown at its line. A file over the most is left alone.
void testTextsPanel(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Texts", false));
    const std::filesystem::path game = tmp / "game";
    std::string story;
    CHECK(readText(game / "story.txt", story));
    Editing e(tmp, true);
    Editor &ed = e.ed();
    const Level before = e.level();
    CHECK(ed.step());
    e.sys.key('t');
    CHECK(ed.step());
    CHECK(ed.editingTexts() && ed.textShown() == Editor::GameText::kStory);
    CHECK(ed.gameText(Editor::GameText::kStory).text() == story && !ed.dirty());
    CHECK(ed.gameText(Editor::GameText::kStory).cursor() == 0 && ed.previewPage() == 0);
    const std::vector<uint8_t> firstPage = ed.textPreview().pixels;

    // Keys that are the level's elsewhere type, here, at the text's end.
    e.sys.key(key::kEnd, keymod::kCtrl);
    e.sys.key('d');
    e.sys.type("[page]");
    e.sys.key(key::kReturn);
    e.sys.type("The seeds wait.");
    CHECK(ed.step());
    const std::string typed = story + "[page]\nThe seeds wait.";
    CHECK(ed.gameText(Editor::GameText::kStory).text() == typed);
    CHECK(ed.textDirty(Editor::GameText::kStory) && ed.dirty() && !ed.textDirty(Editor::GameText::kEnding));
    CHECK(ed.unsavedNames() == "story.txt");
    CHECK(e.level() == before && ed.tool() == Editor::Tool::kDraw);
    const int pages = int(parseStory(typed).size());
    CHECK(pages >= 2 && ed.previewPage() == pages - 1);
    CHECK(ed.textPreview().pixels != firstPage);
    CHECK(ed.textPreview().w == kScreenW && ed.textPreview().h == kScreenH);
    const std::vector<uint8_t> lastPage = ed.textPreview().pixels;
    // Back at the start, the first page again, now one of two.
    e.sys.key(key::kHome, keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.previewPage() == 0 && ed.textPreview().pixels != lastPage && ed.textPreview().pixels != firstPage);

    // Undo takes the typing back a run at a time, and redo puts it back.
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.gameText(Editor::GameText::kStory).text() == story + "[page]\n");
    e.sys.key('z', keymod::kCtrl);
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.gameText(Editor::GameText::kStory).text() == story && !ed.dirty());
    e.sys.key('y', keymod::kCtrl);
    e.sys.key('y', keymod::kCtrl);
    e.sys.key('y', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.gameText(Editor::GameText::kStory).text() == typed);

    // A picture the game hasn't: the panel says so, and so does Check, before it's saved; Check's problem goes to
    // its line.
    e.sys.key(key::kEnd, keymod::kCtrl);
    e.sys.key(key::kReturn);
    e.sys.type("[picture gone.png left]");
    CHECK(ed.step());
    const int pictureLine = int(std::count(typed.begin(), typed.end(), '\n')) + 2;
    const std::string said = text::format("line %d: the picture gone.png isn't in the game's folder", pictureLine);
    CHECK((ed.textProblems() == std::vector<std::string>{said}));
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.editingTexts());
    e.sys.key('a'); // the level's own key again
    CHECK(ed.step());
    e.sys.click(509, kToolbarY);
    CHECK(ed.step());
    CHECK(ed.problems().size() == 1 && ed.problems().front().text == "story.txt: " + said);
    e.sys.key(key::kHome, keymod::kCtrl);
    e.sys.click(kPanelRowX, 45);
    CHECK(ed.step());
    CHECK(ed.editingTexts() && ed.status() == "story.txt: " + said);
    int line = 0;
    int column = 0;
    ed.gameText(Editor::GameText::kStory).cursorAt(int(Editor::kMaxGameText) + 1, line, column);
    CHECK(line == pictureLine - 1 && column == 0);

    // Saved with the level: the story is written, the ending isn't touched.
    std::string ending;
    CHECK(readText(game / "ending.txt", ending));
    e.sys.key('s', keymod::kCtrl);
    CHECK(ed.step());
    std::string saved;
    CHECK(readText(game / "story.txt", saved));
    CHECK(saved == typed + "\n[picture gone.png left]" && !ed.dirty());
    std::string endingAfter;
    CHECK(readText(game / "ending.txt", endingAfter) && endingAfter == ending);

    // Changes not saved are asked about on leaving.
    CHECK(ed.editText(Editor::GameText::kReadme));
    e.sys.type("More.");
    e.sys.key(key::kEscape);
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(ed.textDirty(Editor::GameText::kReadme) && ed.question() == "Save the changes before leaving the editor?");
    CHECK(ed.answer("Save"));
    std::string readme;
    CHECK(readText(game / "readme.txt", readme) && readme.starts_with("More.") && !ed.dirty());

    // A file with \r\n is typed with \n alone, and isn't changed until it is; one over the most isn't offered.
    CHECK(!writeText(game / "ending.txt", "One.\r\nTwo.\r\n"));
    CHECK(writeFile(game / "story.txt", std::vector<uint8_t>(Editor::kMaxGameText + 1, 'a')));
    Editing again(tmp, true);
    CHECK(again.ed().gameText(Editor::GameText::kEnding).text() == "One.\nTwo.\n" && !again.ed().dirty());
    CHECK(!again.ed().editText(Editor::GameText::kStory) && !again.ed().editingTexts());
    CHECK(again.ed().status().find("story.txt is over 1 MB") == 0);
    CHECK(again.ed().save());
    CHECK(std::filesystem::file_size(game / "story.txt") == Editor::kMaxGameText + 1);
}

// The wheel moves the cursor as the keys do: what's typed after it is a step of its own to undo.
void testTextsWheel(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Texts", false));
    Editing e(tmp, true);
    Editor &ed = e.ed();
    CHECK(ed.editText(Editor::GameText::kStory));
    const std::string story = ed.gameText(Editor::GameText::kStory).text();
    CHECK(std::count(story.begin(), story.end(), '\n') >= 3);
    e.sys.key(key::kEnd, keymod::kCtrl);
    e.sys.type("AB");
    CHECK(ed.step());
    e.sys.wheel(100, 100, 1);
    e.sys.type("CD");
    CHECK(ed.step());
    const std::string typed = ed.gameText(Editor::GameText::kStory).text();
    CHECK(typed.size() == story.size() + 4 && typed.find("CD") < story.size());
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.gameText(Editor::GameText::kStory).text() == story + "AB");
}

// A page whose picture the game can't show is drawn as a page without one: its window, saying which page it is,
// even with no text of its own.
void testMissingPicture(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Pages", false));
    Art art;
    CHECK(art.load(tmp / "game").empty());
    const std::vector<StoryPage> pages = {{"gone.png", PicturePlace::kAbove, "", {}},
                                          {"", PicturePlace::kAbove, "Then.", {}}};
    Surface shown;
    shown.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
    drawTextScreen(shown, art, "Story", pages, 0, {}, 0);
    Surface window;
    window.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
    drawTextWindow(window, "Story", {"(page 1 of 2)"}, kTextColumns, 0, 0, kScreenW, kScreenH);
    CHECK(shown.pixels == window.pixels);
    // The same with motion that moves nothing but the picture: the page isn't left blank.
    std::vector<StoryPage> moving = pages;
    moving[0].cues = parseStory("[slide from left in 30]\n[pan to 5 5 in 9]\n")[0].cues;
    for (const int ticks : {0, kMotionEnd}) {
        std::fill(shown.pixels.begin(), shown.pixels.end(), uint8_t(0));
        drawTextScreen(shown, art, "Story", moving, 0, {}, 0, ticks);
        CHECK(shown.pixels == window.pixels);
    }
}

// Typed, a line shows as many letters as the font counts in it, broken UTF-8 among them: each byte that isn't a
// letter's start or its part is a letter of its own, as the font draws it.
void testTypedLetters(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp / "game", "Pages", false));
    Art art;
    CHECK(art.load(tmp / "game").empty());
    const std::string line = std::string("\x80\x80\xc3\xa9") + "ab";
    CHECK(typedLetters({line}) == 5);
    const std::vector<StoryPage> typing = parseStory("[type 1]\n" + line + "\n");
    for (const int letters : {1, 2, 3, 4}) {
        Surface shown;
        shown.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        Surface plain = shown;
        drawTextScreen(shown, art, "Story", typing, 0, {line}, 0, letters);
        const std::string part = line.substr(0, text::utf8PrefixBytes(line, size_t(letters)));
        drawTextScreen(plain, art, "Story", parseStory("[page]\n" + part + "\n"), 0, {part}, 0);
        CHECK(shown.pixels == plain.pixels);
    }
}

// Closing the window names what isn't saved, not always the level.
void testQuitQuestion(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    e.sys.quitLeaves = false;
    const auto quit = [&] {
        Event ev;
        ev.type = EventType::kQuit;
        e.sys.events.push_back(ev);
        return ed.step();
    };
    CHECK(ed.step() && ed.unsavedNames().empty());
    e.sys.key('t');
    e.sys.type("More.");
    CHECK(quit() && ed.unsavedNames() == "story.txt");
    CHECK(e.sys.quitAsked == "Changes to story.txt aren't saved. Leave without them?");
    e.sys.key(key::kEscape);
    e.sys.click(200, 150);
    CHECK(quit() && ed.dirty(Part::kLevel));
    CHECK(e.sys.quitAsked == "Changes to " + ed.file() + " and story.txt aren't saved. Leave without them?");
    e.sys.quitLeaves = true;
    CHECK(!quit());
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.editortools",
           {
               {"zoom", [](const std::filesystem::path &tmp) { testZoom(tmp); }},
               {"hidden planes", [](const std::filesystem::path &tmp) { testHidden(tmp); }},
               {"backdrop", [](const std::filesystem::path &tmp) { testBackdrop(tmp); }},
               {"backdrop scrolls", [](const std::filesystem::path &tmp) { testBackdropScrolls(tmp); }},
               {"minimap", [](const std::filesystem::path &tmp) { testMinimap(tmp); }},
               {"screen frame", [](const std::filesystem::path &tmp) { testScreenFrame(tmp); }},
               {"reach", [](const std::filesystem::path &tmp) { testReach(tmp); }},
               {"reach with objects", [](const std::filesystem::path &tmp) { testReachWithObjects(tmp); }},
               {"reach in the editor", [](const std::filesystem::path &tmp) { testReachInEditor(tmp); }},
               {"ruler", [](const std::filesystem::path &tmp) { testRuler(tmp); }},
               {"text edit", [](const std::filesystem::path &tmp) { testTextEdit(tmp); }},
               {"text wrap", [](const std::filesystem::path &tmp) { testTextWrap(tmp); }},
               {"text select", [](const std::filesystem::path &tmp) { testTextSelect(tmp); }},
               {"texts selecting", [](const std::filesystem::path &tmp) { testTextsSelecting(tmp); }},
               {"box selecting", [](const std::filesystem::path &tmp) { testBoxSelecting(tmp); }},
               {"field selecting", [](const std::filesystem::path &tmp) { testFieldSelecting(tmp); }},
               {"message box", [](const std::filesystem::path &tmp) { testMessageBox(tmp); }},
               {"message pages", [](const std::filesystem::path &tmp) { testMessagePages(tmp); }},
               {"media check", [](const std::filesystem::path &tmp) { testMediaCheck(tmp); }},
               {"art panel", [](const std::filesystem::path &tmp) { testArtPanel(tmp); }},
               {"texts panel", [](const std::filesystem::path &tmp) { testTextsPanel(tmp); }},
               {"texts wheel", [](const std::filesystem::path &tmp) { testTextsWheel(tmp); }},
               {"quit question", [](const std::filesystem::path &tmp) { testQuitQuestion(tmp); }},
               {"missing picture", [](const std::filesystem::path &tmp) { testMissingPicture(tmp); }},
               {"typed letters", [](const std::filesystem::path &tmp) { testTypedLetters(tmp); }},
               {"music kinds", [](const std::filesystem::path &tmp) { testMusicKinds(tmp); }},
               {"speaker sounds", [](const std::filesystem::path &tmp) { testSpeakerSounds(tmp); }},
               {"tracker stream", [](const std::filesystem::path &tmp) { testTrackerStream(tmp); }},
           });
