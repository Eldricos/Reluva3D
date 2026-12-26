// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the editor's Pixels panel, drawing a tile's or a
// sprite frame's picture and saving tiles.png, sprites.png and sprites.ini
// (docs/engines/platformer/systems/editor.md#the-pixels-panel).

#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/editor/pixel_edit.h"
#include "engines/platformer/formats/stamp.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/render/art.h"
#include "image/image.h"

#include "tests/engines/platformer/unit/editing.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
using namespace reluva::platformer::editing;

namespace {

const Rgba kRed = {255, 0, 0, 255};
const Rgba kBlue = {0, 0, 255, 255};
// The tile info's Draw Pixels button, in the palette's panel.
constexpr int kDrawPixelsX = 575;
constexpr int kDrawPixelsY = 274;

image::Image picture(int w, int h, Rgba c) {
    image::Image img;
    img.w = w;
    img.h = h;
    for (int i = 0; i < w * h; ++i)
        img.rgba.insert(img.rgba.end(), {c.r, c.g, c.b, c.a});
    return img;
}

// Where on the screen a pixel of the picture being drawn is: its middle.
std::pair<int, int> onScreen(const Editor &ed, int px, int py) {
    const Editor::Region box = ed.pixelBox();
    const int z = ed.pixelZoom();
    return {box.x + px * z + z / 2, box.y + py * z + z / 2};
}

void click(Editing &e, int px, int py, MouseButton button = MouseButton::kLeft) {
    const auto [sx, sy] = onScreen(e.ed(), px, py);
    e.sys.click(sx, sy, button);
    CHECK(e.ed().step());
}

image::Image readPng(const std::filesystem::path &path) {
    std::vector<uint8_t> data;
    image::Image img;
    CHECK(readFile(path, data));
    CHECK(!image::decode(data, img));
    return img;
}

// A tile's pixel in a tileset's picture.
Rgba tilePixel(const image::Image &tiles, int tile, int x, int y) {
    return pixels::at(tiles, (tile % 16) * kTileSize + x, (tile / 16) * kTileSize + y);
}

void testOperations() {
    image::Image img = picture(4, 3, kRed);
    CHECK(pixels::at(img, 0, 0) == kRed && pixels::at(img, 4, 0) == Rgba{} && pixels::at(img, -1, 0).clear());
    CHECK(pixels::put(img, 1, 1, kBlue) && !pixels::put(img, 1, 1, kBlue) && !pixels::put(img, 9, 9, kBlue));
    // A fill takes the pixels of one colour joined across and down, not across a corner.
    CHECK(pixels::put(img, 0, 1, kBlue) && pixels::put(img, 2, 0, kBlue));
    CHECK(pixels::fill(img, 1, 1, Rgba{}) == 2);
    CHECK(pixels::at(img, 0, 1).clear() && pixels::at(img, 1, 1).clear() && pixels::at(img, 2, 0) == kBlue);
    CHECK(pixels::fill(img, 1, 1, Rgba{}) == 0);
    // Every clear pixel is alike, whatever else it holds.
    CHECK(pixels::put(img, 1, 2, Rgba{9, 9, 9, 10}));
    CHECK(pixels::fill(img, 0, 1, kBlue) == 3);
    CHECK(pixels::at(img, 1, 2) == kBlue);
    // Turned round, cut and pasted.
    image::Image row = picture(3, 1, kRed);
    pixels::put(row, 0, 0, kBlue);
    pixels::mirror(row);
    CHECK(pixels::at(row, 2, 0) == kBlue && pixels::at(row, 0, 0) == kRed);
    const image::Image part = pixels::cut(row, 1, 0, 4, 2);
    CHECK(part.w == 4 && part.h == 2 && pixels::at(part, 1, 0) == kBlue && pixels::at(part, 3, 0).clear());
    image::Image into = picture(2, 2, kRed);
    pixels::paste(into, part, -1, 0);
    CHECK(pixels::at(into, 0, 0) == kBlue && pixels::at(into, 1, 0).clear() && pixels::at(into, 0, 1).clear());
    // The colours a picture has, the most used first, clear left out.
    image::Image mixed = picture(3, 1, kRed);
    pixels::put(mixed, 2, 0, kBlue);
    CHECK(pixels::colours(mixed, 8) == std::vector<Rgba>({kRed, kBlue}));
    CHECK(pixels::colours(mixed, 1) == std::vector<Rgba>({kRed}));

    // Frames into a sheet: one new into none, where there's room; one as big as before in its place.
    SpriteSheet sheet;
    putFrame(sheet, "a", picture(16, 16, kRed), 8, 16);
    CHECK(sheet.frames.at("a") == (SpriteFrame{0, 0, 16, 16, 8, 16}));
    CHECK(sheet.image.w == 256 && sheet.image.h == 16);
    putFrame(sheet, "b", picture(10, 20, kBlue), 5, 20);
    CHECK(sheet.frames.at("b").x == 16 && sheet.frames.at("b").y == 0 && sheet.image.h == 20);
    putFrame(sheet, "a", picture(16, 16, kBlue), 3, 4);
    CHECK(sheet.frames.at("a") == (SpriteFrame{0, 0, 16, 16, 3, 4}));
    CHECK(pixels::at(sheet.image, 0, 0) == kBlue);
    // Made bigger, it goes where it fits, and the place it had is cleared.
    putFrame(sheet, "a", picture(30, 8, kRed), 0, 0);
    const SpriteFrame a = sheet.frames.at("a");
    CHECK(a.w == 30 && a.h == 8 && a.x + a.w <= sheet.image.w && a.y + a.h <= sheet.image.h);
    CHECK(!(a.x < 26 && a.y < 20 && a.x + a.w > 16));
    CHECK(pixels::at(sheet.image, 0, 15).clear() || (a.x == 0 && a.y <= 15 && a.y + a.h > 15));
    // Wider than the sheet, it's made wider; none overlap.
    putFrame(sheet, "c", picture(300, 2, kRed), 0, 0);
    CHECK(sheet.image.w >= 300);
    for (const auto &[n1, f1] : sheet.frames)
        for (const auto &[n2, f2] : sheet.frames)
            if (n1 != n2)
                CHECK(f1.x >= f2.x + f2.w || f2.x >= f1.x + f1.w || f1.y >= f2.y + f2.h || f2.y >= f1.y + f1.h);
    // Taken out, its pixels are cleared.
    const SpriteFrame b = sheet.frames.at("b");
    takeFrame(sheet, "b");
    CHECK(!sheet.find("b") && pixels::at(sheet.image, b.x, b.y).clear());

    // The panel's own undo: a step, undone and redone.
    PixelHistory history;
    history.done({{false, 3, {}}, picture(1, 1, kRed), 0, 0, true, 0, {}, 0});
    CHECK(history.nextUndo() && !history.nextRedo());
    const PixelState back = history.undo({{false, 3, {}}, picture(1, 1, kBlue), 0, 0, true, 0, {}, 0});
    CHECK(pixels::at(back.pixels, 0, 0) == kRed && history.redoSteps() == 1);
    const PixelState on = history.redo(back);
    CHECK(pixels::at(on.pixels, 0, 0) == kBlue && history.undoSteps() == 1);
    for (size_t i = 0; i < PixelHistory::kMaxSteps + 5; ++i)
        history.done({});
    CHECK(history.undoSteps() == PixelHistory::kMaxSteps && history.redoSteps() == 0);

    // An animation's frames are listed together.
    const std::vector<FrameGroup> groups = frameGroups(builtinSprites().frames, {});
    const auto walker =
        std::find_if(groups.begin(), groups.end(), [](const FrameGroup &g) { return g.frames.front() == "walker0"; });
    CHECK(walker != groups.end() && walker->frames == std::vector<std::string>({"walker0", "walker1"}));
}

void testTilePixels(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    ed.setBrush(tile::kStone);
    CHECK(ed.step());
    e.sys.click(kDrawPixelsX, kDrawPixelsY);
    CHECK(ed.step());
    CHECK(ed.drawingPixels() && !ed.pixelTarget().frame && ed.pixelTarget().tile == tile::kStone);
    CHECK(ed.pixels().w == kTileSize && ed.pixels().h == kTileSize);
    CHECK(ed.pixelZoom() == 16);
    CHECK(!ed.editTilePixels(0));

    // The pencil: in the game's art at once.
    ed.setPixelColour(kRed);
    click(e, 0, 0);
    CHECK(pixels::at(ed.pixels(), 0, 0) == kRed);
    CHECK(tilePixel(ed.tiles().image, tile::kStone, 0, 0) == kRed);
    CHECK(ed.tilePixelsDirty() && ed.dirty());
    // A drag is one step, each pixel on its way drawn.
    const size_t steps = ed.pixelHistory().undoSteps();
    const auto [x0, y0] = onScreen(ed, 2, 3);
    const auto [x1, y1] = onScreen(ed, 9, 3);
    e.sys.drag(x0, y0, x1, y1);
    CHECK(ed.step());
    CHECK(ed.pixelHistory().undoSteps() == steps + 1);
    for (int x = 2; x <= 9; ++x)
        CHECK(pixels::at(ed.pixels(), x, 3) == kRed);
    // Undone with Ctrl+Z, which is the panel's while it's open; the level's history is left alone.
    const size_t levelSteps = ed.history().undoSteps();
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(pixels::at(ed.pixels(), 5, 3) != kRed && pixels::at(ed.pixels(), 0, 0) == kRed);
    CHECK(tilePixel(ed.tiles().image, tile::kStone, 5, 3) != kRed);
    CHECK(ed.history().undoSteps() == levelSteps);
    e.sys.key('y', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(pixels::at(ed.pixels(), 5, 3) == kRed);
    // The right button draws clear; the fill takes the colour joined; the picker takes a pixel's colour.
    click(e, 15, 15, MouseButton::kRight);
    CHECK(pixels::at(ed.pixels(), 15, 15).clear());
    e.sys.key('f');
    CHECK(ed.step());
    CHECK(ed.pixelTool() == Editor::PixelTool::kFill);
    ed.setPixelColour(kBlue);
    click(e, 2, 3);
    CHECK(pixels::at(ed.pixels(), 9, 3) == kBlue && pixels::at(ed.pixels(), 0, 0) == kRed);
    e.sys.key('p');
    CHECK(ed.step());
    click(e, 0, 0);
    CHECK(ed.pixelColour() == kRed);
    click(e, 15, 15);
    CHECK(ed.pixelColour().clear());
    ed.flipPixels();
    CHECK(pixels::at(ed.pixels(), 15, 0) == kRed && pixels::at(ed.pixels(), 0, 15).clear());
    const image::Image drawn = ed.pixels();

    // Saved: the engine's tiles copied into the game, as drawn, with tiles.ini and its groups.
    e.sys.key('s', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(!ed.dirty() && !ed.tilePixelsDirty());
    const image::Image png = readPng(e.target.path / "tiles.png");
    CHECK(png.w == ed.tiles().image.w && png.h == ed.tiles().image.h);
    CHECK(pixels::cut(png, (tile::kStone % 16) * kTileSize, 0, kTileSize, kTileSize).rgba == drawn.rgba);
    CHECK(tilePixel(png, tile::kGrass, 0, 0) == tilePixel(builtinTiles().image, tile::kGrass, 0, 0));
    std::string ini;
    CHECK(readText(e.target.path / "tiles.ini", ini));
    CHECK(ini.find("[group Grass]") != std::string::npos);
    CHECK(ed.art().ownTiles());
    // The level's palette shows it as drawn, once the panel's closed.
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.drawingPixels());
    const uint8_t *shown = ed.screen().row(24) + size_t(465 + tile::kStone * 17 + 15) * 4;
    CHECK(shown[0] == 255 && shown[1] == 0 && shown[2] == 0);
    // An editor opened afresh has it.
    Editing afresh(tmp, true);
    CHECK(pixels::cut(afresh.ed().tiles().image, (tile::kStone % 16) * kTileSize, 0, kTileSize, kTileSize).rgba ==
          drawn.rgba);
    CHECK(afresh.ed().tiles().info == ed.tiles().info);

    // Drawn on again, only tiles.png is saved: a tiles.ini of the game's own is left as it is.
    CHECK(!writeText(e.target.path / "tiles.ini", "# kept\n" + ini));
    Editor &a = afresh.ed();
    CHECK(a.editTilePixels(tile::kBrick));
    a.setPixelColour(kBlue);
    a.pixelClick(4, 4, false, true);
    CHECK(a.save());
    CHECK(readText(e.target.path / "tiles.ini", ini));
    CHECK(ini.starts_with("# kept\n"));
    CHECK(tilePixel(readPng(e.target.path / "tiles.png"), tile::kBrick, 4, 4) == kBlue);
}

void testFramePixels(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(!ed.editFramePixels("no.such.frame"));
    CHECK(ed.editFramePixels("walker0"));
    const SpriteFrame engine = *builtinSprites().find("walker0");
    CHECK(ed.pixels().w == engine.w && ed.pixels().h == engine.h);
    CHECK(ed.pixelHandle() == std::pair(engine.handleX, engine.handleY));
    CHECK(!ed.art().ownFrame("walker0"));
    CHECK(ed.step());
    ed.setPixelColour(kRed);
    click(e, 1, 1);
    // The engine's frame is the game's own once it's drawn on, in the level at once.
    CHECK(ed.art().ownFrame("walker0") && ed.spritesDirty());
    const image::Image *image = nullptr;
    const SpriteFrame *f = ed.art().frame("walker0", &image);
    CHECK(f && pixels::at(*image, f->x + 1, f->y + 1) == kRed);
    CHECK(!ed.art().ownFrame("walker1"));
    // Saved: sprites.png and a sprites.ini with that frame alone.
    CHECK(ed.save());
    CHECK(!ed.spritesDirty() && !ed.dirty());
    std::string ini;
    CHECK(readText(e.target.path / "sprites.ini", ini));
    SpriteFrames frames;
    const image::Image png = readPng(e.target.path / "sprites.png");
    CHECK(!parseSpriteFrames(ini, png.w, png.h, frames));
    CHECK(frames.size() == 1 && frames.count("walker0"));
    const SpriteFrame saved = frames.at("walker0");
    CHECK(saved.w == engine.w && saved.h == engine.h && saved.handleX == engine.handleX);
    CHECK(pixels::at(png, saved.x + 1, saved.y + 1) == kRed);
    CHECK(pixels::cut(png, saved.x, saved.y, saved.w, saved.h).rgba == ed.pixels().rgba);
    CHECK(ed.art().ownFrame("walker0") && ed.art().spritesProblem().empty());

    // Drawn again at the same size, sprites.ini is left as it is.
    CHECK(!writeText(e.target.path / "sprites.ini", "# mine\n" + ini));
    click(e, 2, 2);
    CHECK(ed.save());
    CHECK(readText(e.target.path / "sprites.ini", ini));
    CHECK(ini.starts_with("# mine\n"));
    // Made bigger, and its handle moved: sprites.ini says so.
    CHECK(ed.resizeFrame(engine.w + 6, engine.h + 2));
    CHECK(ed.pixels().w == engine.w + 6 && pixels::at(ed.pixels(), engine.w + 3, 0).clear());
    CHECK(pixels::at(ed.pixels(), 1, 1) == kRed);
    e.sys.key('h');
    CHECK(ed.step());
    CHECK(ed.pixelTool() == Editor::PixelTool::kHandle);
    click(e, 4, engine.h + 1);
    CHECK(ed.pixelHandle() == std::pair(4, engine.h + 1));
    CHECK(ed.save());
    CHECK(readText(e.target.path / "sprites.ini", ini));
    const image::Image grown = readPng(e.target.path / "sprites.png");
    CHECK(!parseSpriteFrames(ini, grown.w, grown.h, frames));
    CHECK(frames.at("walker0").w == engine.w + 6 && frames.at("walker0").h == engine.h + 2);
    CHECK(frames.at("walker0").handleX == 4 && frames.at("walker0").handleY == engine.h + 1);
    // Undone, it's as big as it was.
    ed.undoPixels();
    CHECK(ed.pixelHandle() == std::pair(engine.handleX, engine.handleY));
    ed.undoPixels();
    CHECK(ed.pixels().w == engine.w);

    // Another of the engine's, drawn on and undone, is the engine's again.
    e.sys.key(']');
    CHECK(ed.step());
    CHECK(ed.pixelTarget().name == "walker1");
    e.sys.key('d');
    CHECK(ed.step());
    click(e, 0, 0);
    CHECK(ed.art().ownFrame("walker1"));
    e.sys.key('z', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(!ed.art().ownFrame("walker1"));
    CHECK(ed.pixels().rgba == pixels::cut(builtinSprites().image, builtinSprites().find("walker1")->x,
                                          builtinSprites().find("walker1")->y, ed.pixels().w, ed.pixels().h)
                                  .rgba);

    // An editor opened afresh draws the game's own frame.
    CHECK(ed.save());
    Editing afresh(tmp, true);
    CHECK(afresh.ed().art().ownFrame("walker0") && !afresh.ed().art().ownFrame("walker1"));
    const SpriteFrame *again = afresh.ed().art().frame("walker0", &image);
    CHECK(again && again->w == engine.w && pixels::at(*image, again->x + 1, again->y + 1) == kRed);
    // From the Art panel, I opens its frame.
    CHECK(afresh.ed().step());
    afresh.sys.click(625, 10); // the Art panel
    CHECK(afresh.ed().step());
    afresh.sys.key('i');
    CHECK(afresh.ed().step());
    CHECK(afresh.ed().drawingPixels() && afresh.ed().pixelTarget().frame);
}

void testUnreadable(const std::filesystem::path &tmp) {
    // A sprites.png that couldn't be read isn't saved over till the maker says so.
    { Editing made(tmp); }
    const std::vector<uint8_t> junk = {'n', 'o', 't', ' ', 'a', ' ', 'p', 'n', 'g'};
    CHECK(writeFile(tmp / "game" / "sprites.png", junk));
    CHECK(writeFile(tmp / "game" / "tiles.png", junk));
    Editing e(tmp, true);
    Editor &ed = e.ed();
    CHECK(!ed.art().spritesProblem().empty() && !ed.art().tilesProblem().empty());
    CHECK(ed.editFramePixels("hopper0"));
    ed.setPixelColour(kRed);
    ed.pixelClick(0, 0, false, true);
    CHECK(!ed.save());
    CHECK(ed.question().find("sprites couldn't be read") != std::string::npos);
    CHECK(ed.answer("Don't Save"));
    std::vector<uint8_t> data;
    CHECK(readFile(tmp / "game" / "sprites.png", data) && data == junk);
    CHECK(ed.spritesDirty());
    CHECK(!ed.save());
    CHECK(ed.answer("Save Over"));
    CHECK(!ed.spritesDirty());
    CHECK(ed.art().spritesProblem().empty() && ed.art().ownFrame("hopper0"));
    // tiles.png too.
    CHECK(ed.editTilePixels(tile::kGrass));
    ed.pixelClick(0, 0, false, true);
    CHECK(!ed.save());
    CHECK(ed.question().find("tiles couldn't be read") != std::string::npos);
    CHECK(ed.answer("Don't Save"));
    CHECK(readFile(tmp / "game" / "tiles.png", data) && data == junk);
    CHECK(!ed.save());
    CHECK(ed.answer("Save Over"));
    CHECK(!ed.dirty() && ed.art().ownTiles());
    CHECK(tilePixel(readPng(tmp / "game" / "tiles.png"), tile::kGrass, 0, 0) == kRed);
}

} // namespace

// A picture's pixels as rows of '#' where they aren't clear.
std::vector<std::string> shape(const image::Image &img) {
    std::vector<std::string> rows;
    for (int y = 0; y < img.h; ++y) {
        std::string row;
        for (int x = 0; x < img.w; ++x)
            row += pixels::at(img, x, y).clear() ? '.' : '#';
        rows.push_back(row);
    }
    return rows;
}

int drawn(const image::Image &img) {
    int n = 0;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            n += pixels::at(img, x, y).clear() ? 0 : 1;
    return n;
}

// Lines, boxes and ellipses of whole pixels, the same whichever end is first; a picture turned a quarter round.
void testShapes() {
    image::Image one = picture(9, 6, Rgba{});
    image::Image two = picture(9, 6, Rgba{});
    CHECK(pixels::line(one, 1, 1, 8, 4, kRed) && pixels::line(two, 8, 4, 1, 1, kRed));
    CHECK(one.rgba == two.rgba && drawn(one) == 8);
    CHECK(pixels::at(one, 1, 1) == kRed && pixels::at(one, 8, 4) == kRed);
    CHECK(!pixels::line(one, 1, 1, 8, 4, kRed));
    // Clipped to the picture.
    CHECK(pixels::line(one, -5, 0, 20, 0, kBlue) && drawn(one) == 8 + 9);

    image::Image box = picture(6, 5, Rgba{});
    CHECK(pixels::box(box, 4, 3, 1, 0, kRed, false));
    CHECK(drawn(box) == 12 && pixels::at(box, 2, 1).clear() && pixels::at(box, 1, 0) == kRed);
    CHECK(pixels::box(box, 1, 0, 4, 3, kRed, true) && drawn(box) == 16);
    CHECK(pixels::box(box, -2, -2, 0, 0, kBlue, true) && pixels::at(box, 0, 0) == kBlue);

    // An ellipse touches its box's sides; an odd or even width or height alike.
    const auto ellipse = [](int w, int h, bool filled) {
        image::Image img = picture(w, h, Rgba{});
        pixels::ellipse(img, w - 1, h - 1, 0, 0, kRed, filled);
        return shape(img);
    };
    CHECK(ellipse(5, 5, false) == std::vector<std::string>({".###.", "#...#", "#...#", "#...#", ".###."}));
    CHECK(ellipse(8, 3, false) == std::vector<std::string>({"..####..", "##....##", "..####.."}));
    CHECK(ellipse(2, 4, false) == std::vector<std::string>({"##", "##", "##", "##"}));
    CHECK(ellipse(1, 1, false) == std::vector<std::string>({"#"}));
    CHECK(ellipse(7, 4, true) == std::vector<std::string>({".#####.", "#######", "#######", ".#####."}));
    const std::vector<std::string> big = ellipse(12, 9, false);
    const std::vector<std::string> bigFilled = ellipse(12, 9, true);
    for (size_t y = 0; y < big.size(); ++y) {
        // As it is turned round either way, and filled from its left to its right.
        CHECK(big[y] == std::string(big[y].rbegin(), big[y].rend()) && big[y] == big[big.size() - 1 - y]);
        const size_t from = big[y].find('#');
        const size_t to = big[y].rfind('#');
        CHECK(from != std::string::npos && bigFilled[y] == std::string(from, '.') + std::string(to - from + 1, '#') +
                                                               std::string(big[y].size() - 1 - to, '.'));
    }
    CHECK(big.front()[0] == '.' && big[4][0] == '#' && big[4][11] == '#' && big.front()[6] == '#');

    // Turned: its top left goes to the top right; four turns are none.
    image::Image t = picture(3, 2, kRed);
    pixels::put(t, 0, 0, kBlue);
    const image::Image was = t;
    pixels::turn(t);
    CHECK(t.w == 2 && t.h == 3 && pixels::at(t, 1, 0) == kBlue && pixels::at(t, 0, 0) == kRed);
    pixels::turn(t);
    pixels::turn(t);
    pixels::turn(t);
    CHECK(t.w == was.w && t.h == was.h && t.rgba == was.rgba);
}

// Line, Box, Ellipse and Select dragged on the picture; the selection copied, pasted on another tile, turned and
// flipped, and cleared; each a step of the panel's undo.
void testPixelTools(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.editTilePixels(tile::kStone));
    CHECK(ed.step());
    // Ctrl+A and Delete make it clear; Esc drops the selection first, then the panel.
    e.sys.key('a', keymod::kCtrl);
    e.sys.key(key::kDelete);
    CHECK(ed.step());
    CHECK(drawn(ed.pixels()) == 0 && ed.pixelSelection());
    e.sys.key(key::kEscape);
    CHECK(ed.step());
    CHECK(!ed.pixelSelection() && ed.drawingPixels());
    ed.setPixelColour(kRed);
    const auto drag = [&](std::vector<std::pair<int, int>> through, MouseButton button = MouseButton::kLeft) {
        const auto [x0, y0] = onScreen(ed, through.front().first, through.front().second);
        e.sys.mouse(EventType::kMouseMove, x0, y0);
        e.sys.mouse(EventType::kMouseDown, x0, y0, button);
        for (const auto &[px, py] : through) {
            const auto [sx, sy] = onScreen(ed, px, py);
            e.sys.mouse(EventType::kMouseMove, sx, sy);
        }
        const auto [x1, y1] = onScreen(ed, through.back().first, through.back().second);
        e.sys.mouse(EventType::kMouseUp, x1, y1, button);
        CHECK(ed.step());
    };

    // A line follows the mouse: what it was drawn as on the way isn't left; one step.
    e.sys.key('l');
    CHECK(ed.step());
    CHECK(ed.pixelTool() == Editor::PixelTool::kLine);
    size_t steps = ed.pixelHistory().undoSteps();
    drag({{1, 1}, {10, 1}, {10, 8}});
    image::Image expect = picture(16, 16, Rgba{});
    pixels::line(expect, 1, 1, 10, 8, kRed);
    CHECK(ed.pixels().rgba == expect.rgba && ed.pixelHistory().undoSteps() == steps + 1);
    // Past the picture's edge, it stops at it.
    drag({{12, 2}, {40, 2}});
    pixels::line(expect, 12, 2, 15, 2, kRed);
    CHECK(ed.pixels().rgba == expect.rgba);
    // Shift+B a filled box, O an ellipse; the right button draws clear.
    e.sys.key('b', keymod::kShift);
    CHECK(ed.step());
    CHECK(ed.pixelTool() == Editor::PixelTool::kBox && ed.pixelFilled());
    drag({{2, 10}, {5, 12}});
    pixels::box(expect, 2, 10, 5, 12, kRed, true);
    CHECK(ed.pixels().rgba == expect.rgba);
    e.sys.key('o');
    CHECK(ed.step());
    CHECK(ed.pixelTool() == Editor::PixelTool::kEllipse && !ed.pixelFilled());
    drag({{8, 9}, {14, 15}});
    pixels::ellipse(expect, 8, 9, 14, 15, kRed, false);
    CHECK(ed.pixels().rgba == expect.rgba);
    drag({{2, 10}, {3, 11}}, MouseButton::kRight);
    pixels::ellipse(expect, 2, 10, 3, 11, Rgba{}, false);
    CHECK(ed.pixels().rgba == expect.rgba);
    CHECK(tilePixel(ed.tiles().image, tile::kStone, 1, 1) == kRed && ed.tilePixelsDirty());

    // Selected, copied and pasted at the mouse on the next tile, where it's then the selection.
    e.sys.key('s');
    CHECK(ed.step());
    drag({{3, 1}, {1, 2}});
    CHECK(ed.pixelSelection() && *ed.pixelSelection() == (Editor::Region{1, 1, 3, 2}));
    e.sys.key('c', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.pixelClip().w == 3 && ed.pixelClip().h == 2 &&
          ed.pixelClip().rgba == pixels::cut(expect, 1, 1, 3, 2).rgba);
    e.sys.key(']');
    CHECK(ed.step());
    const int next = ed.pixelTarget().tile;
    CHECK(next == tile::kStone + 1);
    const image::Image nextWas = ed.pixels();
    steps = ed.pixelHistory().undoSteps();
    const auto [mx, my] = onScreen(ed, 6, 6);
    e.sys.mouse(EventType::kMouseMove, mx, my);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(pixels::cut(ed.pixels(), 6, 6, 3, 2).rgba == ed.pixelClip().rgba);
    CHECK(*ed.pixelSelection() == (Editor::Region{6, 6, 3, 2}) && ed.pixelHistory().undoSteps() == steps + 1);
    CHECK(tilePixel(ed.tiles().image, next, 6, 6) == pixels::at(ed.pixelClip(), 0, 0));
    // Turned a quarter round, about its top left, and flipped: the selection alone.
    image::Image part = ed.pixelClip();
    pixels::turn(part);
    e.sys.key('t');
    CHECK(ed.step());
    CHECK(*ed.pixelSelection() == (Editor::Region{6, 6, 2, 3}) &&
          pixels::cut(ed.pixels(), 6, 6, 2, 3).rgba == part.rgba);
    CHECK(pixels::cut(ed.pixels(), 0, 0, 6, 16).rgba == pixels::cut(nextWas, 0, 0, 6, 16).rgba);
    pixels::mirror(part);
    ed.flipPixels();
    CHECK(pixels::cut(ed.pixels(), 6, 6, 2, 3).rgba == part.rgba);
    // Ctrl+X takes it away, leaving it clear; undone a step at a time, back past the paste.
    e.sys.key('x', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(drawn(pixels::cut(ed.pixels(), 6, 6, 2, 3)) == 0 && ed.pixelClip().rgba == part.rgba);
    for (int i = 0; i < 4; ++i)
        ed.undoPixels();
    CHECK(ed.pixelTarget().tile == next && ed.pixels().rgba == nextWas.rgba);

    // The whole of a tile, nothing selected, into another, the mouse off the picture: at its top left.
    ed.dropPixelSelection();
    e.sys.key('[');
    CHECK(ed.step());
    CHECK(ed.pixelTarget().tile == tile::kStone);
    e.sys.key('c', keymod::kCtrl);
    e.sys.key(']');
    e.sys.mouse(EventType::kMouseMove, 600, 300);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.pixelTarget().tile == next && ed.pixels().rgba == expect.rgba);

    // The whole of a frame turned is its height wide, its handle going round with it.
    CHECK(ed.editFramePixels("walker0"));
    ed.dropPixelSelection();
    const image::Image frame = ed.pixels();
    const auto [hx, hy] = ed.pixelHandle();
    ed.turnPixels();
    CHECK(ed.pixels().w == frame.h && ed.pixels().h == frame.w && ed.pixelHandle() == std::pair(frame.h - hy, hx));
    const image::Image *image = nullptr;
    const SpriteFrame *f = ed.art().frame("walker0", &image);
    CHECK(f && f->w == frame.h && f->h == frame.w);
    // Pasted into a frame, a tile's picture is clipped to it.
    e.sys.mouse(EventType::kMouseMove, 600, 300);
    e.sys.key('v', keymod::kCtrl);
    CHECK(ed.step());
    CHECK(ed.pixels().w == frame.h && pixels::at(ed.pixels(), 1, 1) == kRed);
    ed.undoPixels();
    ed.undoPixels();
    CHECK(ed.pixels().rgba == frame.rgba && ed.pixelHandle() == std::pair(hx, hy));
}

// Tiles added to tiles.png: a row of clear tiles, their settings none, the rest as it was; the palette has them, a
// level has them, they're saved and read back as the game reads them; undone, while nothing has them.
void testAddTiles(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    const TileSet was = ed.tiles();
    const int across = was.image.w / kTileSize;
    const int first = across * (was.image.h / kTileSize);
    CHECK(first == was.count());
    CHECK(ed.editTilePixels(tile::kStone));
    CHECK(!ed.editFramePixels("no.such.frame"));
    CHECK(ed.addTiles());
    CHECK(ed.tiles().count() == was.count() + across && ed.tiles().image.h == was.image.h + kTileSize);
    CHECK(ed.pixelTarget().tile == first && drawn(ed.pixels()) == 0);
    CHECK(pixels::cut(ed.tiles().image, 0, 0, was.image.w, was.image.h).rgba == was.image.rgba);
    CHECK(ed.tiles().groups == was.groups && std::equal(was.info.begin(), was.info.end(), ed.tiles().info.begin()));
    CHECK(ed.tiles().info.back() == TileInfo{} && ed.tilePixelsDirty());
    // Undone and redone, before anything has them.
    ed.undoPixels();
    CHECK(ed.tiles().count() == was.count() && ed.tiles().image.rgba == was.image.rgba);
    CHECK(ed.pixelTarget().tile == tile::kStone);
    ed.redoPixels();
    CHECK(ed.tiles().count() == was.count() + across && ed.pixelTarget().tile == first);
    // Not while the clipboard has one, nor a step to undo or redo, which would put it back in the level.
    std::filesystem::create_directories(e.target.path / kStampsFolder);
    CHECK(!writeText(e.target.path / kStampsFolder / "new.txt",
                     text::format("[stamp]\nwidth=1\nheight=1\n[background]\n0\n[foreground]\n%d\n", first)));
    CHECK(ed.takeStamp("new"));
    ed.undoPixels();
    CHECK(ed.tiles().count() == was.count() + across && ed.status().starts_with("The clipboard has tile"));
    ed.closePixels();
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(uint16_t(first));
    ed.paint(4, 4);
    ed.undo();
    CHECK(e.level().tile(kFrontPlane, 4, 4) != first);
    CHECK(ed.editTilePixels(first));
    ed.undoPixels();
    CHECK(ed.tiles().count() == was.count() + across && ed.status().starts_with("A step to undo or redo"));

    // Drawn on; put in the level with the palette's brush; then it can't be undone past.
    ed.setPixelColour(kRed);
    ed.pixelClick(3, 4, false, true);
    CHECK(tilePixel(ed.tiles().image, first, 3, 4) == kRed);
    ed.closePixels();
    ed.setLayer(Editor::Layer::kFront);
    ed.setBrush(uint16_t(first));
    ed.paint(2, 2);
    CHECK(e.level().tile(kFrontPlane, 2, 2) == first);
    CHECK(ed.editTilePixels(first));
    ed.undoPixels();
    CHECK(drawn(ed.pixels()) == 0);
    ed.undoPixels();
    CHECK(ed.tiles().count() == was.count() + across && ed.status().starts_with("The level has tile"));
    ed.redoPixels();
    // A frame drawn too, so that the sprites are saved first and read back, the tiles added kept for theirs.
    CHECK(ed.editFramePixels("walker0"));
    ed.pixelClick(0, 0, false, true);

    // Saved, and read back as the game reads them.
    CHECK(ed.save());
    CHECK(!ed.dirty());
    const image::Image png = readPng(e.target.path / "tiles.png");
    CHECK(png.w == was.image.w && png.h == was.image.h + kTileSize);
    Art art;
    CHECK(art.load(e.target.path).empty());
    CHECK(art.tiles().count() == was.count() + across && tilePixel(art.tiles().image, first, 3, 4) == kRed);
    CHECK(art.tiles().groups == was.groups);
    Level saved;
    const std::filesystem::path level = e.target.path / kLevelsFolder / "level1.lvl";
    CHECK(!loadLevel(level, saved, art.tiles().count()) && saved.tile(kFrontPlane, 2, 2) == first);
    CHECK(loadLevel(level, saved, was.count())); // a game without them couldn't have it
    // Saved, they stay, as another level may have them now.
    ed.setBrush(0);
    ed.paint(2, 2);
    CHECK(e.level().tile(kFrontPlane, 2, 2) == 0);
    CHECK(ed.editTilePixels(first));
    for (int i = 0; i < 3; ++i)
        ed.undoPixels(); // the frame, the tile, then the tiles added
    CHECK(ed.tiles().count() == was.count() + across && ed.status().starts_with("The tiles added are saved"));

    // Added again in an editor opened afresh: tiles.ini, the game's own now, is left as it is.
    std::string ini;
    CHECK(readText(e.target.path / "tiles.ini", ini));
    CHECK(!writeText(e.target.path / "tiles.ini", "# kept\n" + ini));
    Editing afresh(tmp, true);
    CHECK(afresh.ed().tiles().count() == was.count() + across);
    CHECK(afresh.ed().editTilePixels(1) && afresh.ed().addTiles());
    CHECK(afresh.ed().save());
    CHECK(readText(e.target.path / "tiles.ini", ini) && ini.starts_with("# kept\n"));
    CHECK(readPng(e.target.path / "tiles.png").h == was.image.h + 2 * kTileSize);

    // A tiles.png of 4096 tiles has no room for more.
    CHECK(writeFile(e.target.path / "tiles.png", image::encodePng(picture(256, 4096, kBlue))));
    Editing full(tmp, true);
    CHECK(full.ed().tiles().count() == kMaxTiles);
    CHECK(full.ed().editTilePixels(1) && !full.ed().addTiles() && full.ed().tiles().count() == kMaxTiles);
}

static const reluva::test::Suite
    kSuite("platformer.unit.pixels",
           {
               {"operations", [](const std::filesystem::path &) { testOperations(); }},
               {"shapes", [](const std::filesystem::path &) { testShapes(); }},
               {"pixel tools", [](const std::filesystem::path &tmp) { testPixelTools(tmp); }},
               {"add tiles", [](const std::filesystem::path &tmp) { testAddTiles(tmp); }},
               {"tile pixels", [](const std::filesystem::path &tmp) { testTilePixels(tmp); }},
               {"frame pixels", [](const std::filesystem::path &tmp) { testFramePixels(tmp); }},
               {"unreadable files", [](const std::filesystem::path &tmp) { testUnreadable(tmp); }},
           });
