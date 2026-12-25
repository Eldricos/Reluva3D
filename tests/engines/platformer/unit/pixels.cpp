// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the editor's Pixels panel, drawing a tile's or a
// sprite frame's picture and saving tiles.png, sprites.png and sprites.ini
// (docs/engines/platformer/systems/editor.md#the-pixels-panel).

#include "common/stream.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/editor/pixel_edit.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/render/art.h"
#include "image/image.h"

#include "tests/engines/platformer/unit/editing.h"
#include "tests/support/test.h"

#include <algorithm>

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
    history.done({{false, 3, {}}, picture(1, 1, kRed), 0, 0, true});
    CHECK(history.nextUndo() && !history.nextRedo());
    const PixelState back = history.undo({{false, 3, {}}, picture(1, 1, kBlue), 0, 0, true});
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

static const reluva::test::Suite
    kSuite("platformer.unit.pixels",
           {
               {"operations", [](const std::filesystem::path &) { testOperations(); }},
               {"tile pixels", [](const std::filesystem::path &tmp) { testTilePixels(tmp); }},
               {"frame pixels", [](const std::filesystem::path &tmp) { testFramePixels(tmp); }},
               {"unreadable files", [](const std::filesystem::path &tmp) { testUnreadable(tmp); }},
           });
