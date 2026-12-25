// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the editor's ways of seeing a level (zoom, the
// minimap, planes hidden, the game's screen, the backdrop), its Reach and
// ruler, the text box for long text, and its Art panel and the art and
// sound Check finds the engine passes over (docs/engines/platformer/systems/editor.md).

#include "audio/mixer.h"
#include "common/stream.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/editor/reach.h"
#include "engines/platformer/editor/text_edit.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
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

const ReachPath *pathOf(const std::vector<ReachPath> &paths, ReachMove move, int dir) {
    for (const ReachPath &p : paths)
        if (p.move == move && p.dir == dir)
            return &p;
    return nullptr;
}

// The paths go as high as the physics tests' jumps, for the game's numbers, and stop at a hazard.
void testReach(const std::filesystem::path &) {
    const Level level = flatLevel();
    Project project;
    const std::vector<ReachPath> paths = reachPaths(level, builtinTiles(), project, 3, 11);
    CHECK(paths.size() == 6);
    const ReachPath *held = pathOf(paths, ReachMove::kJumpHeld, 1);
    const ReachPath *tapped = pathOf(paths, ReachMove::kJumpTapped, -1);
    const ReachPath *pogo = pathOf(paths, ReachMove::kPogoHigh, 1);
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
    const std::vector<ReachPath> fallen = reachPaths(level, builtinTiles(), project, 3, 4);
    CHECK(!fallen.empty() && fallen.front().feet.front().second == 12 * kTileUnits);
    // Another jump number, another height.
    project.tuning.jump = 64;
    CHECK(height(*pathOf(reachPaths(level, builtinTiles(), project, 3, 11), ReachMove::kJumpHeld, 1)) == 1120);
    // Lava to the right ends the paths that way, and not those to the left.
    Level lava = level;
    for (int x = 6; x < lava.width; ++x)
        lava.setTile(kFrontPlane, x, 12, tile::kLava);
    project = Project{};
    const std::vector<ReachPath> burnt = reachPaths(lava, builtinTiles(), project, 3, 11);
    CHECK(pathOf(burnt, ReachMove::kJumpHeld, 1)->died);
    CHECK(!pathOf(burnt, ReachMove::kJumpHeld, -1)->died);
    // Enemies left out: a walker beside the start doesn't end a path.
    Level walker = level;
    walker.objects.push_back({"walker", 4, 11, 1, 1, {}});
    CHECK(!pathOf(reachPaths(walker, builtinTiles(), project, 3, 11), ReachMove::kJumpHeld, 1)->died);
    // None on a map, or from outside the level.
    Level map = level;
    map.kind = LevelKind::kMap;
    CHECK(reachPaths(map, builtinTiles(), project, 3, 11).empty());
    CHECK(reachPaths(level, builtinTiles(), project, -1, 11).empty());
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
    const int before = height(*pathOf(ed.reach(), ReachMove::kJumpHeld, 1));
    CHECK(before == 924);
    // A ceiling two tiles over the head.
    for (int x = 3; x < 9; ++x)
        ed.paint(x, 8);
    CHECK(ed.step());
    CHECK(height(*pathOf(ed.reach(), ReachMove::kJumpHeld, 1)) < before);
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
}

// A sign's message typed in the box: line breaks kept, a long text whole, saved and read back the same.
void testMessageBox(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const int sign = ed.placeObject("sign", 5, 11);
    CHECK(sign >= 0);
    ed.setLayer(Editor::Layer::kObjects);
    ed.chooseObject(sign);
    const auto inLevel = std::count_if(objectSpecs().begin(), objectSpecs().end(),
                                       [](const ObjectSpec &spec) { return spec.where != Where::kMap; });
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

// Music is played as its extension says: MIDI, a tracker module played through to its loop, or a recording looped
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

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.editortools",
           {
               {"zoom", [](const std::filesystem::path &tmp) { testZoom(tmp); }},
               {"hidden planes", [](const std::filesystem::path &tmp) { testHidden(tmp); }},
               {"backdrop", [](const std::filesystem::path &tmp) { testBackdrop(tmp); }},
               {"minimap", [](const std::filesystem::path &tmp) { testMinimap(tmp); }},
               {"screen frame", [](const std::filesystem::path &tmp) { testScreenFrame(tmp); }},
               {"reach", [](const std::filesystem::path &tmp) { testReach(tmp); }},
               {"reach in the editor", [](const std::filesystem::path &tmp) { testReachInEditor(tmp); }},
               {"ruler", [](const std::filesystem::path &tmp) { testRuler(tmp); }},
               {"text edit", [](const std::filesystem::path &tmp) { testTextEdit(tmp); }},
               {"message box", [](const std::filesystem::path &tmp) { testMessageBox(tmp); }},
               {"message pages", [](const std::filesystem::path &tmp) { testMessagePages(tmp); }},
               {"media check", [](const std::filesystem::path &tmp) { testMediaCheck(tmp); }},
               {"art panel", [](const std::filesystem::path &tmp) { testArtPanel(tmp); }},
               {"music kinds", [](const std::filesystem::path &tmp) { testMusicKinds(tmp); }},
           });
