// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's Pixels panel: a tile's or a sprite frame's picture drawn
// pixel by pixel, over the level, with its own undo.

#include "common/text.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <utility>

namespace reluva::platformer {

namespace {

constexpr int kRowH = 11;
// The picture's room on the screen, at the map's top left, and how much it's zoomed at most.
constexpr int kCanvasX = 8;
constexpr int kCanvasW = 300;
constexpr int kCanvasH = 340;
constexpr int kMostZoom = 16;
constexpr int kMostFrame = 512; // a frame's width or height
constexpr int kSwatch = 10;     // a colour of the palette and the gap after it
// The engine's own colours, by their codes in its art (artColor): the EGA's, then a skin tone.
constexpr const char *kArtCodes = "kbgcrmyWKBGCRMYws";

const Color kBackground = {28, 28, 40};
const Color kLabelColour = {160, 160, 184};
const Color kYellow = {255, 255, 85};
const Color kWhite = {255, 255, 255};
const Color kBlack = {0, 0, 0};
const Color kRed = {255, 96, 96};
const Color kGridColour = {52, 52, 66};
// Clear pixels, a checkerboard, as drawing programs show them.
const Color kClearLight = {120, 120, 132};
const Color kClearDark = {88, 88, 100};

Rgba rgbaOf(Color c) {
    return {c.r, c.g, c.b, 255};
}

Color colourOf(Rgba c) {
    return {c.r, c.g, c.b};
}

std::string colourText(Rgba c) {
    return c.clear() ? std::string("Clear") : formatColor(colourOf(c));
}

std::string clip(const std::string &text, int width) {
    const int columns = std::max(1, width / font::kAdvance);
    return int(text.size()) <= columns ? text : text.substr(0, size_t(std::max(1, columns - 1))) + "~";
}

// A pixel square on the screen: its colour, or the checkerboard where it's clear.
void swatch(Surface &s, int x, int y, int size, Rgba c) {
    if (!c.clear()) {
        canvas::fill(s, x, y, size, size, colourOf(c));
        return;
    }
    const int half = std::max(1, size / 2);
    for (int j = 0; j < size; j += half)
        for (int i = 0; i < size; i += half)
            canvas::fill(s, x + i, y + j, std::min(half, size - i), std::min(half, size - j),
                         (i / half + j / half) % 2 ? kClearDark : kClearLight);
}

// Every frame either art has, in the Art panel's order: an animation's together.
std::vector<std::string> allFrames(const Art &art) {
    std::vector<std::string> names;
    for (const FrameGroup &g : frameGroups(builtinSprites().frames, art.ownFrames()))
        names.insert(names.end(), g.frames.begin(), g.frames.end());
    return names;
}

// The tools that are dragged from a pixel to another, and drawn from the picture as it was at the press.
bool dragged(Editor::PixelTool tool) {
    return tool == Editor::PixelTool::kLine || tool == Editor::PixelTool::kBox || tool == Editor::PixelTool::kEllipse ||
           tool == Editor::PixelTool::kSelect;
}

// Where two regions meet; none when they don't.
std::optional<Editor::Region> meet(const Editor::Region &a, const Editor::Region &b) {
    const int x0 = std::max(a.x, b.x);
    const int y0 = std::max(a.y, b.y);
    const int x1 = std::min(a.x + a.w, b.x + b.w);
    const int y1 = std::min(a.y + a.h, b.y + b.h);
    if (x1 <= x0 || y1 <= y0)
        return std::nullopt;
    return Editor::Region{x0, y0, x1 - x0, y1 - y0};
}

} // namespace

bool Editor::editTilePixels(int tile) {
    if (tile <= 0 || tile >= _art.tiles().count()) {
        message("Tile 0 is always empty: choose another tile to draw");
        return false;
    }
    return openPixels({false, tile, {}});
}

std::string Editor::enemyFrameBase(const std::string &frame) const {
    for (const EnemyType &type : _project.enemies) {
        const std::string &sprite = type.spriteName();
        if (frame == sprite + "0" || frame == sprite + "1" || frame == sprite + ".stun")
            return enemyIcon(type, _art);
    }
    return {};
}

bool Editor::editFramePixels(const std::string &frame) {
    const image::Image *image = nullptr;
    if (!_art.frame(frame, &image) && enemyFrameBase(frame).empty()) {
        message("There's no sprite frame " + frame + " to draw");
        return false;
    }
    return openPixels({true, 0, frame});
}

bool Editor::openPixels(const PixelTarget &target) {
    if (_field.active)
        endField();
    setPixelState(stateOf(target));
    _panel = Panel::kPixels;
    _pixStroke = false;
    if (target.frame && !_art.ownFrame(target.name))
        message("The engine's frame " + target.name + ": drawn on, it's the game's own, saved in sprites.png");
    else if (!target.frame && !_art.ownTiles())
        message("The engine's tiles: saving copies them all into the game as tiles.png, with tiles.ini");
    else
        message("Drawing " + (target.frame ? "the frame " + target.name : text::format("tile %d", target.tile)) +
                "; Esc goes back to the level");
    return true;
}

void Editor::closePixels() {
    if (_panel != Panel::kPixels)
        return;
    _panel = Panel::kPalette;
    _leftDown = _rightDown = false;
    computeTileColours();
    message("");
}

PixelState Editor::pixelState() const {
    return {_pixTarget, _pixels, _pixHandleX, _pixHandleY, !_pixTarget.frame || _art.ownFrame(_pixTarget.name), 0,
            {},         0};
}

PixelState Editor::stateOf(const PixelTarget &target) const {
    PixelState state;
    state.target = target;
    if (!target.frame) {
        const TileSet &tiles = _art.tiles();
        const int across = std::max(1, tiles.image.w / kTileSize);
        state.pixels = pixels::cut(tiles.image, (target.tile % across) * kTileSize, (target.tile / across) * kTileSize,
                                   kTileSize, kTileSize);
        return state;
    }
    state.own = _art.ownFrame(target.name);
    const image::Image *image = nullptr;
    // A game's enemy type's frame it hasn't yet starts as the engine's enemy it looks like.
    const SpriteFrame *f = _art.frame(target.name, &image);
    if (!f)
        f = _art.frame(enemyFrameBase(target.name), &image);
    if (f) {
        state.pixels = pixels::cut(*image, f->x, f->y, f->w, f->h);
        state.handleX = f->handleX;
        state.handleY = f->handleY;
    }
    return state;
}

void Editor::setPixelState(const PixelState &state) {
    _pixTarget = state.target;
    _pixels = state.pixels;
    _pixHandleX = state.handleX;
    _pixHandleY = state.handleY;
}

void Editor::pixelsChanged() {
    if (!_pixTarget.frame) {
        TileSet &tiles = _art.tiles();
        const int across = std::max(1, tiles.image.w / kTileSize);
        pixels::paste(tiles.image, _pixels, (_pixTarget.tile % across) * kTileSize,
                      (_pixTarget.tile / across) * kTileSize);
        _tilePixelsDirty = true;
        return;
    }
    SpriteSheet sheet = _art.ownSprites();
    putFrame(sheet, _pixTarget.name, _pixels, _pixHandleX, _pixHandleY);
    _art.setOwnSprites(std::move(sheet));
    _spritesDirty = true;
}

void Editor::setPixelTool(PixelTool tool) {
    if (tool == PixelTool::kHandle && !_pixTarget.frame) {
        message("A tile has no handle; a sprite frame's is the point put on the thing's place");
        return;
    }
    _pixTool = tool;
}

void Editor::setPixelColour(Rgba colour) {
    // Clear is clear, whatever else it holds, so that it matches clear pixels as the fill takes them.
    _pixColour = colour.clear() ? Rgba{} : Rgba{colour.r, colour.g, colour.b, 255};
}

void Editor::pixelClick(int px, int py, bool right, bool first) {
    if (first) {
        _pixStroke = false;
        _pixLastX = _pixLastY = -1;
    }
    if (dragged(_pixTool)) {
        // Kept on the picture as the mouse goes past its edge; begun only on it.
        if (first && (px < 0 || py < 0 || px >= _pixels.w || py >= _pixels.h))
            return;
        if (!first && _pixLastX < 0)
            return;
        px = std::clamp(px, 0, std::max(0, _pixels.w - 1));
        py = std::clamp(py, 0, std::max(0, _pixels.h - 1));
        if (first) {
            _pixFromX = px;
            _pixFromY = py;
            _pixBefore = _pixels;
        }
        _pixLastX = px;
        _pixLastY = py;
        if (_pixTool == PixelTool::kSelect) {
            if (right)
                _pixSelection.reset();
            else
                selectPixels({std::min(_pixFromX, px), std::min(_pixFromY, py), std::abs(px - _pixFromX) + 1,
                              std::abs(py - _pixFromY) + 1});
            return;
        }
        // Drawn afresh on the picture as it was at the press, each time the mouse moves, till it's let go.
        image::Image drawn = _pixBefore;
        const Rgba colour = right ? Rgba{} : _pixColour;
        if (_pixTool == PixelTool::kLine)
            pixels::line(drawn, _pixFromX, _pixFromY, px, py, colour);
        else if (_pixTool == PixelTool::kBox)
            pixels::box(drawn, _pixFromX, _pixFromY, px, py, colour, _pixFilled);
        else
            pixels::ellipse(drawn, _pixFromX, _pixFromY, px, py, colour, _pixFilled);
        if (drawn.rgba == _pixels.rgba)
            return;
        PixelState before = pixelState();
        before.pixels = _pixBefore;
        _pixels = std::move(drawn);
        if (!std::exchange(_pixStroke, true))
            _pixHistory.done(std::move(before));
        pixelsChanged();
        return;
    }
    if (px < 0 || py < 0 || px >= _pixels.w || py >= _pixels.h)
        return;
    if (_pixTool == PixelTool::kPicker) {
        setPixelColour(pixels::at(_pixels, px, py));
        message("Picked " + colourText(_pixColour));
        return;
    }
    if (_pixTool == PixelTool::kHandle) {
        setFrameHandle(px, py);
        return;
    }
    const Rgba colour = right ? Rgba{} : _pixColour;
    PixelState before = pixelState();
    bool changed = false;
    if (_pixTool == PixelTool::kFill) {
        changed = first && pixels::fill(_pixels, px, py, colour) > 0;
    } else {
        // Each pixel of the line from the last one, as a quick mouse passes some by.
        changed = pixels::line(_pixels, _pixLastX < 0 ? px : _pixLastX, _pixLastX < 0 ? py : _pixLastY, px, py, colour);
    }
    _pixLastX = px;
    _pixLastY = py;
    if (!changed)
        return;
    if (!std::exchange(_pixStroke, true))
        _pixHistory.done(std::move(before));
    pixelsChanged();
}

void Editor::selectPixels(const Region &region) {
    _pixSelection = meet(region, {0, 0, _pixels.w, _pixels.h});
    if (_pixSelection)
        message(text::format("Selected %d x %d from %d, %d", _pixSelection->w, _pixSelection->h, _pixSelection->x,
                             _pixSelection->y));
}

bool Editor::selectionOr(Region &out) const {
    const Region whole = {0, 0, _pixels.w, _pixels.h};
    const std::optional<Region> on = _pixSelection ? meet(*_pixSelection, whole) : std::nullopt;
    out = on ? *on : whole;
    return on.has_value();
}

void Editor::copyPixels() {
    Region r;
    selectionOr(r);
    _pixClip = pixels::cut(_pixels, r.x, r.y, r.w, r.h);
    message(text::format("Copied %d x %d pixels; Ctrl+V pastes them at the mouse", r.w, r.h));
}

void Editor::cutPixels() {
    copyPixels();
    clearPixels();
}

void Editor::clearPixels() {
    Region r;
    selectionOr(r);
    PixelState before = pixelState();
    pixels::paste(_pixels, pixels::cut({}, 0, 0, r.w, r.h), r.x, r.y);
    if (_pixels.rgba == before.pixels.rgba)
        return;
    _pixHistory.done(std::move(before));
    pixelsChanged();
}

void Editor::pastePixels() {
    if (_pixClip.w <= 0 || _pixClip.h <= 0) {
        message("Nothing has been copied: Ctrl+C copies the selection, or the whole picture");
        return;
    }
    int x = 0;
    int y = 0;
    if (!toPixel(_mouseX, _mouseY, x, y) && _pixSelection) {
        x = _pixSelection->x;
        y = _pixSelection->y;
    }
    PixelState before = pixelState();
    pixels::paste(_pixels, _pixClip, x, y);
    selectPixels({x, y, _pixClip.w, _pixClip.h});
    if (_pixels.rgba == before.pixels.rgba)
        return;
    _pixHistory.done(std::move(before));
    pixelsChanged();
    message(text::format("Pasted %d x %d pixels at %d, %d", _pixClip.w, _pixClip.h, x, y));
}

void Editor::flipPixels() {
    Region r;
    if (selectionOr(r)) {
        PixelState before = pixelState();
        image::Image part = pixels::cut(_pixels, r.x, r.y, r.w, r.h);
        pixels::mirror(part);
        pixels::paste(_pixels, part, r.x, r.y);
        if (_pixels.rgba == before.pixels.rgba)
            return;
        _pixHistory.done(std::move(before));
        pixelsChanged();
        message("The selection turned round left to right");
        return;
    }
    _pixHistory.done(pixelState());
    pixels::mirror(_pixels);
    // Turned round, the handle's on the same pixel of it.
    _pixHandleX = _pixels.w - _pixHandleX;
    pixelsChanged();
    message("Turned round left to right");
}

void Editor::turnPixels() {
    Region r;
    if (selectionOr(r)) {
        // Turned about its top left, what goes past the picture's edge cut off.
        PixelState before = pixelState();
        image::Image part = pixels::cut(_pixels, r.x, r.y, r.w, r.h);
        pixels::turn(part);
        pixels::paste(_pixels, pixels::cut({}, 0, 0, r.w, r.h), r.x, r.y);
        pixels::paste(_pixels, part, r.x, r.y);
        _pixSelection = meet({r.x, r.y, part.w, part.h}, {0, 0, _pixels.w, _pixels.h});
        if (_pixels.rgba == before.pixels.rgba)
            return;
        _pixHistory.done(std::move(before));
        pixelsChanged();
        message("The selection turned a quarter round");
        return;
    }
    _pixHistory.done(pixelState());
    const int high = _pixels.h;
    pixels::turn(_pixels);
    // The handle, a point between pixels, goes round with them.
    const int handleX = _pixHandleX;
    _pixHandleX = high - _pixHandleY;
    _pixHandleY = handleX;
    pixelsChanged();
    message(_pixTarget.frame && _pixels.w != _pixels.h
                ? text::format("Turned a quarter round: the frame is %d x %d", _pixels.w, _pixels.h)
                : std::string("Turned a quarter round"));
}

bool Editor::addTiles() {
    if (_pixTarget.frame) {
        message("Tiles are added while drawing a tile");
        return false;
    }
    TileSet &tiles = _art.tiles();
    const int across = tiles.image.w / kTileSize;
    const int rows = tiles.image.h / kTileSize;
    if (across < 1 || across * (rows + 1) > kMaxTiles) {
        message(text::format("A game has %d tiles at most: tiles.png has no room for another row", kMaxTiles));
        return false;
    }
    PixelState before = pixelState();
    before.tilesHeight = tiles.image.h;
    before.tilesBelow = pixels::cut(tiles.image, 0, rows * kTileSize, tiles.image.w, tiles.image.h - rows * kTileSize);
    before.tileSaves = _tileSaves;
    PixelState grown;
    grown.tilesHeight = (rows + 1) * kTileSize;
    setTilesHeight(grown);
    _pixHistory.done(std::move(before));
    const int first = across * rows;
    editTilePixels(first);
    message(text::format("Tiles %d to %d added, empty, in a new row of tiles.png; drawing tile %d", first,
                         first + across - 1, first));
    return true;
}

void Editor::setTilesHeight(const PixelState &state) {
    TileSet &tiles = _art.tiles();
    const int high = state.tilesHeight;
    if (high <= 0 || high == tiles.image.h)
        return;
    // The whole rows of tiles both heights have are kept; below them, a row added is clear, and one taken away
    // gives back what was there before it.
    const int whole = std::min(tiles.image.h, high) / kTileSize * kTileSize;
    image::Image img = pixels::cut(tiles.image, 0, 0, tiles.image.w, high);
    pixels::paste(img, pixels::cut({}, 0, 0, img.w, high - whole), 0, whole);
    if (high < tiles.image.h)
        pixels::paste(img, state.tilesBelow, 0, whole);
    tiles.image = std::move(img);
    tiles.info.resize(size_t(tilesInImage(tiles.image.w, tiles.image.h)));
    // Nothing of the editor's names a tile the picture hasn't.
    for (uint16_t &t : _brush)
        if (t >= tiles.count())
            t = 0;
    _tileShown = std::min(_tileShown, tiles.count() - 1);
    _history.retile(tiles);
    _tilePixelsDirty = true;
    ++_revision;
    computeTileColours();
}

std::string Editor::newTilesUsed(int first) const {
    const TileSet &tiles = _art.tiles();
    for (const auto &plane : _level.planes)
        for (const uint16_t t : plane)
            if (t >= first)
                return text::format("The level has tile %d: take it out first, to take the tiles added away", t);
    // Undone, or pasted, they'd put back a tile the picture hasn't, and the level saved so the game couldn't read.
    if (_history.hasTileFrom(first))
        return "A step to undo or redo in the level has one of the tiles added: they stay";
    if (_clipTiles)
        for (const auto &plane : _clip.planes)
            for (const uint16_t t : plane)
                if (t >= first)
                    return text::format("The clipboard has tile %d: copy something else first, to take the tiles "
                                        "added away",
                                        t);
    for (int t = 0; t < tiles.count(); ++t) {
        const TileInfo &info = tiles.info[size_t(t)];
        if (t >= first && info != TileInfo{})
            return text::format("Tile %d has settings: set it back first, to take the tiles added away", t);
        if (info.animNext >= first)
            return text::format("Tile %d turns into tile %d: set it back first, to take the tiles added away", t,
                                info.animNext);
    }
    const auto anyNew = [&](const std::vector<uint16_t> &list) {
        return std::any_of(list.begin(), list.end(), [&](uint16_t t) { return t >= first; });
    };
    for (const TileGroup &g : tiles.groups) {
        bool has = anyNew(g.joins);
        for (const TileRule &r : g.rules)
            has = has || anyNew(r.tiles);
        for (const TileCondition &c : g.conditions)
            has = has || anyNew(c.tiles);
        if (has)
            return "The group " + g.name + " has one of the tiles added: take it out first, to take them away";
    }
    return {};
}

bool Editor::resizeFrame(int w, int h) {
    if (!_pixTarget.frame || w < 1 || h < 1 || w > kMostFrame || h > kMostFrame) {
        message(text::format("A frame is 1 to %d pixels each way", kMostFrame));
        return false;
    }
    if (w == _pixels.w && h == _pixels.h)
        return true;
    _pixHistory.done(pixelState());
    _pixels = pixels::cut(_pixels, 0, 0, w, h);
    pixelsChanged();
    message(text::format("The frame is %d x %d; saving puts it where it fits in sprites.png", w, h));
    return true;
}

void Editor::setFrameHandle(int x, int y) {
    if (!_pixTarget.frame || (x == _pixHandleX && y == _pixHandleY))
        return;
    // A drag of the handle is one step.
    if (!std::exchange(_pixStroke, _leftDown || _rightDown))
        _pixHistory.done(pixelState());
    _pixHandleX = x;
    _pixHandleY = y;
    pixelsChanged();
    message(text::format("The handle is at %d, %d", x, y));
}

void Editor::undoPixels() {
    const PixelState *next = _pixHistory.nextUndo();
    if (!next) {
        message("Nothing to undo in the Pixels panel");
        return;
    }
    if (next->tilesHeight > 0) {
        if (next->tileSaves != _tileSaves) {
            message("The tiles added are saved, and other levels may have them: they stay");
            return;
        }
        const int first = tilesInImage(_art.tiles().image.w, next->tilesHeight);
        if (const std::string why = newTilesUsed(first); !why.empty()) {
            message(why);
            return;
        }
        // Redone, it shows the first tile added again.
        PixelState now = stateOf({false, first, {}});
        now.tilesHeight = _art.tiles().image.h;
        const PixelState back = _pixHistory.undo(std::move(now));
        setTilesHeight(back);
        setPixelState(stateOf(back.target));
        _pixStroke = false;
        message("Undone: the tiles added are taken away");
        return;
    }
    PixelState now = next->target == _pixTarget ? pixelState() : stateOf(next->target);
    const PixelState back = _pixHistory.undo(std::move(now));
    setPixelState(back);
    // A frame that was the engine's till the step is the engine's again.
    if (back.target.frame && !back.own) {
        SpriteSheet sheet = _art.ownSprites();
        takeFrame(sheet, back.target.name);
        _art.setOwnSprites(std::move(sheet));
        _spritesDirty = true;
        setPixelState(stateOf(back.target));
    } else {
        pixelsChanged();
    }
    _pixStroke = false;
    message("Undone");
}

void Editor::redoPixels() {
    const PixelState *next = _pixHistory.nextRedo();
    if (!next) {
        message("Nothing to redo in the Pixels panel");
        return;
    }
    if (next->tilesHeight > 0) {
        const TileSet &tiles = _art.tiles();
        const int whole = tiles.image.h / kTileSize * kTileSize;
        PixelState now = pixelState();
        now.tilesHeight = tiles.image.h;
        now.tilesBelow = pixels::cut(tiles.image, 0, whole, tiles.image.w, tiles.image.h - whole);
        now.tileSaves = _tileSaves;
        const PixelState on = _pixHistory.redo(std::move(now));
        setTilesHeight(on);
        setPixelState(stateOf(on.target));
        _pixStroke = false;
        message("Redone: the tiles are added again");
        return;
    }
    PixelState now = next->target == _pixTarget ? pixelState() : stateOf(next->target);
    setPixelState(_pixHistory.redo(std::move(now)));
    pixelsChanged();
    _pixStroke = false;
    message("Redone");
}

void Editor::stepPixels(int by) {
    if (!_pixTarget.frame) {
        const int count = _art.tiles().count() - 1;
        if (count < 1)
            return;
        // Round tiles 1 to the last, tile 0 left out.
        editTilePixels((_pixTarget.tile - 1 + by + count * 2) % count + 1);
        return;
    }
    const std::vector<std::string> names = allFrames(_art);
    const auto it = std::find(names.begin(), names.end(), _pixTarget.name);
    if (names.empty() || it == names.end())
        return;
    const int n = int(names.size());
    editFramePixels(names[size_t((int(it - names.begin()) + by + n * 2) % n)]);
}

Editor::Region Editor::pixelBox() const {
    const int z = pixelZoom();
    return {kCanvasX, kMapTop + 8, _pixels.w * z, _pixels.h * z};
}

int Editor::pixelZoom() const {
    if (_pixels.w <= 0 || _pixels.h <= 0)
        return 1;
    return std::clamp(std::min(kCanvasW / _pixels.w, kCanvasH / _pixels.h), 1, kMostZoom);
}

bool Editor::toPixel(int sx, int sy, int &px, int &py) const {
    const Region box = pixelBox();
    if (!box.contains(sx, sy))
        return false;
    px = (sx - box.x) / pixelZoom();
    py = (sy - box.y) / pixelZoom();
    return true;
}

void Editor::pixelMouse(int sx, int sy, bool right, bool first) {
    int px = 0;
    int py = 0;
    if (_pixTool == PixelTool::kHandle) {
        // A handle can be outside its frame: where the mouse is, in the frame's pixels, wherever that is.
        const Region box = pixelBox();
        const int z = pixelZoom();
        px = (sx - box.x + z * 1024) / z - 1024;
        py = (sy - box.y + z * 1024) / z - 1024;
        if (first)
            _pixStroke = false;
        setFrameHandle(px, py);
        return;
    }
    if (dragged(_pixTool) && !first) {
        // Followed past the picture's edge, as pixelClick keeps it on the picture.
        const Region box = pixelBox();
        const int z = pixelZoom();
        pixelClick((sx - box.x + z * 1024) / z - 1024, (sy - box.y + z * 1024) / z - 1024, right, false);
        return;
    }
    if (toPixel(sx, sy, px, py))
        pixelClick(px, py, right, first);
    else if (first)
        pixelClick(-1, -1, right, true);
}

bool Editor::pixelKey(const Event &ev) {
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    if (ctrl) {
        if (ev.key == 'z')
            shift ? redoPixels() : undoPixels();
        else if (ev.key == 'y')
            redoPixels();
        else if (ev.key == 'c')
            copyPixels();
        else if (ev.key == 'x')
            cutPixels();
        else if (ev.key == 'v')
            pastePixels();
        else if (ev.key == 'a')
            selectPixels({0, 0, _pixels.w, _pixels.h});
        // Ctrl+S saves as it does anywhere; the rest are the panel's, not the level's.
        return ev.key != 's';
    }
    switch (ev.key) {
    case key::kEscape:
        // A selection goes first, then the panel.
        if (_pixSelection)
            _pixSelection.reset();
        else
            closePixels();
        break;
    case key::kDelete:
        if (_pixSelection)
            clearPixels();
        break;
    case 'l':
        setPixelTool(PixelTool::kLine);
        break;
    case 'b':
    case 'o':
        setPixelTool(ev.key == 'b' ? PixelTool::kBox : PixelTool::kEllipse);
        _pixFilled = shift;
        break;
    case 's':
        setPixelTool(PixelTool::kSelect);
        break;
    case 't':
        turnPixels();
        break;
    case 'd':
        setPixelTool(PixelTool::kPencil);
        break;
    case 'f':
        setPixelTool(PixelTool::kFill);
        break;
    case 'p':
        setPixelTool(PixelTool::kPicker);
        break;
    case 'h':
        setPixelTool(PixelTool::kHandle);
        break;
    case '[':
        stepPixels(-1);
        break;
    case ']':
        stepPixels(1);
        break;
    case key::kF1:
    case key::kF1 + 4: // F5
        return false;
    default:
        break;
    }
    return true;
}

void Editor::drawPixels() {
    canvas::fill(_screen, 0, kMapTop, kMapW, kMapH, kBackground);
    const Region box = pixelBox();
    const int z = pixelZoom();
    for (int y = 0; y < _pixels.h; ++y)
        for (int x = 0; x < _pixels.w; ++x)
            swatch(_screen, box.x + x * z, box.y + y * z, z, pixels::at(_pixels, x, y));
    // The grid between pixels, where they're big enough to tell apart; every eighth line stronger.
    if (z >= 4) {
        for (int x = 1; x < _pixels.w; ++x)
            canvas::fill(_screen, box.x + x * z, box.y, 1, box.h, x % 8 == 0 ? kBlack : kGridColour);
        for (int y = 1; y < _pixels.h; ++y)
            canvas::fill(_screen, box.x, box.y + y * z, box.w, 1, y % 8 == 0 ? kBlack : kGridColour);
    }
    canvas::frame(_screen, box.x - 1, box.y - 1, box.w + 2, box.h + 2, kLabelColour);
    if (_pixTarget.frame) {
        const int hx = box.x + _pixHandleX * z;
        const int hy = box.y + _pixHandleY * z;
        canvas::fill(_screen, hx - 6, hy, 13, 1, kRed);
        canvas::fill(_screen, hx, hy - 6, 1, 13, kRed);
    }
    Region chosen;
    if (selectionOr(chosen)) {
        canvas::frame(_screen, box.x + chosen.x * z - 1, box.y + chosen.y * z - 1, chosen.w * z + 2, chosen.h * z + 2,
                      kBlack);
        canvas::frame(_screen, box.x + chosen.x * z, box.y + chosen.y * z, chosen.w * z, chosen.h * z, kYellow);
    }
    int px = 0;
    int py = 0;
    if (toPixel(_mouseX, _mouseY, px, py))
        canvas::frame(_screen, box.x + px * z, box.y + py * z, z, z, kWhite);

    // As it's seen: a tile among copies of itself, to see how it joins; a frame playing with its animation's.
    const int x = kCanvasX + kCanvasW + 14;
    int y = kMapTop + 8;
    const int w = kMapW - x - 6;
    if (!_pixTarget.frame) {
        canvas::text(_screen, x, y, "Tiled, twice size", kLabelColour);
        y += kRowH + 2;
        canvas::fill(_screen, x, y, 6 * kTileSize, 6 * kTileSize, kBlack);
        for (int j = 0; j < 3; ++j)
            for (int i = 0; i < 3; ++i)
                drawTile(_screen, _art.tiles(), uint16_t(_pixTarget.tile), x + i * 2 * kTileSize, y + j * 2 * kTileSize,
                         2);
        y += 6 * kTileSize + 6;
        canvas::text(_screen, x, y, "As it is", kLabelColour);
        canvas::fill(_screen, x + 60, y - 2, kTileSize, kTileSize, kBlack);
        drawTile(_screen, _art.tiles(), uint16_t(_pixTarget.tile), x + 60, y - 2);
        y += kTileSize + 6;
    } else {
        const std::vector<FrameGroup> groups = frameGroups(builtinSprites().frames, _art.ownFrames());
        const auto in = std::find_if(groups.begin(), groups.end(), [&](const FrameGroup &g) {
            return std::find(g.frames.begin(), g.frames.end(), _pixTarget.name) != g.frames.end();
        });
        const FrameGroup group = in != groups.end() ? *in : FrameGroup{_pixTarget.name, {_pixTarget.name}};
        canvas::text(_screen, x, y, clip(group.label, w), kLabelColour);
        y += kRowH + 2;
        const int boxH = 120;
        canvas::fill(_screen, x, y, w, boxH, kBlack);
        const uint64_t ticks = _sys.getMillis() * kTicksPerSecond / 1000;
        const std::string &name = group.frames[size_t(ticks / 10 % group.frames.size())];
        const image::Image *image = nullptr;
        if (const SpriteFrame *f = _art.frame(name, &image)) {
            const int scale = f->w * 2 <= w - 8 && f->h * 2 <= boxH - 16 ? 2 : 1;
            const int hx = x + w / 2;
            const int hy = y + boxH - 10;
            canvas::fill(_screen, x + 4, hy, w - 8, 1, kGridColour);
            drawSprite(_screen, _art, name, hx, hy, false, scale);
        }
        y += boxH + 4;
        canvas::text(_screen, x, y, group.frames.size() > 1 ? "Its animation, a" : "", kLabelColour);
        canvas::text(_screen, x, y + kRowH, group.frames.size() > 1 ? "frame a sixth second" : "", kLabelColour);
        y += 2 * kRowH + 4;
    }
    const bool own = _pixTarget.frame ? _art.ownFrame(_pixTarget.name) : _art.ownTiles();
    const bool unsaved = _pixTarget.frame ? _spritesDirty : _tilePixelsDirty;
    canvas::text(_screen, x, y, own ? "The game's own" : "The engine's", kLabelColour);
    canvas::text(_screen, x, y + kRowH, unsaved ? "Not saved" : "Saved", unsaved ? kYellow : kLabelColour);
}

void Editor::drawPixelPanel(int x, int y, int w, int h) {
    const int foot = y + h;
    canvas::text(_screen, x, y, "Draw Pixels", kYellow);
    y += kRowH + 2;
    const std::string what = _pixTarget.frame ? _pixTarget.name : std::to_string(_pixTarget.tile);
    y = row(x, y, w, _pixTarget.frame ? "Frame" : "Tile", what, [this] { stepPixels(1); }, [this] { stepPixels(-1); });
    y += 2;
    const struct {
        const char *label;
        PixelTool tool;
    } tools[] = {{"Pencil", PixelTool::kPencil},   {"Fill", PixelTool::kFill},    {"Pick", PixelTool::kPicker},
                 {"Handle", PixelTool::kHandle},   {"Line", PixelTool::kLine},    {"Box", PixelTool::kBox},
                 {"Ellipse", PixelTool::kEllipse}, {"Select", PixelTool::kSelect}};
    int bx = x;
    for (const auto &t : tools) {
        if (t.tool == PixelTool::kHandle && !_pixTarget.frame)
            continue;
        // A row of the drawing tools, then one of the shapes.
        if (t.tool == PixelTool::kLine) {
            bx = x;
            y += kRowH + 5;
        }
        const int bw = canvas::textWidth(t.label) + 6;
        button(bx, y, bw, t.label, _pixTool == t.tool, [this, tool = t.tool] { setPixelTool(tool); });
        bx += bw + 2;
    }
    y += kRowH + 5;
    button(x, y, 46, "Filled", _pixFilled, [this] { _pixFilled = !_pixFilled; });
    button(x + 48, y, 34, "Flip", false, [this] { flipPixels(); });
    button(x + 84, y, 34, "Turn", false, [this] { turnPixels(); });
    button(x + 120, y, 40, "Clear", false, [this] { clearPixels(); });
    y += kRowH + 5;
    button(x, y, 34, "Copy", false, [this] { copyPixels(); });
    button(x + 36, y, 40, "Paste", false, [this] { pastePixels(); });
    button(x + 78, y, 34, "Undo", false, [this] { undoPixels(); });
    button(x + 114, y, 34, "Redo", false, [this] { redoPixels(); });
    y += kRowH + 7;

    // The palette: clear and the engine's colours; then the picture's own, the most used first.
    canvas::text(_screen, x, y, "Colours", kLabelColour);
    y += kRowH;
    std::vector<Rgba> swatches = {Rgba{}};
    for (const char *code = kArtCodes; *code; ++code)
        swatches.push_back(rgbaOf(artColor(*code)));
    const size_t perRow = size_t(w / kSwatch);
    for (const Rgba &c : pixels::colours(_pixels, perRow * 2)) {
        if (std::find(swatches.begin(), swatches.end(), c) == swatches.end())
            swatches.push_back(c);
    }
    for (size_t i = 0; i < swatches.size() && i < perRow * 4; ++i) {
        const int sx = x + int(i % perRow) * kSwatch;
        const int sy = y + int(i / perRow) * kSwatch;
        swatch(_screen, sx, sy, kSwatch - 1, swatches[i]);
        if (swatches[i] == _pixColour)
            canvas::frame(_screen, sx - 1, sy - 1, kSwatch + 1, kSwatch + 1, kYellow);
        _buttons.push_back({sx, sy, kSwatch, kSwatch, [this, c = swatches[i]] { setPixelColour(c); }, {}});
    }
    y += int((std::min(swatches.size(), perRow * 4) + perRow - 1) / perRow) * kSwatch + 4;
    swatch(_screen, x, y, kRowH - 1, _pixColour);
    y = row(x + kRowH + 2, y, w - kRowH - 2, "Drawing With", colourText(_pixColour), [this] {
        typeInto("A colour, #rrggbb (empty for clear)", _pixColour.clear() ? "" : formatColor(colourOf(_pixColour)),
                 [this](const std::string &typed) {
                     Color c;
                     if (text::trim(typed).empty()) {
                         setPixelColour({});
                     } else if (parseColor(text::trim(typed), c)) {
                         setPixelColour(rgbaOf(c));
                     } else {
                         message("A colour is #rrggbb: red, green and blue, 00 to ff each");
                     }
                 });
    });
    // Each part of the colour, a step of 17 at a time: the EGA's are on the steps.
    const struct {
        const char *label;
        uint8_t Rgba::*part;
    } parts[] = {{"Red", &Rgba::r}, {"Green", &Rgba::g}, {"Blue", &Rgba::b}};
    for (const auto &p : parts) {
        const auto step = [this, part = p.part](int by) {
            Rgba c = _pixColour.clear() ? Rgba{0, 0, 0, 255} : _pixColour;
            c.*part = uint8_t(std::clamp(int(c.*part) + by, 0, 255));
            setPixelColour(c);
        };
        y = row(
            x, y, w, p.label, _pixColour.clear() ? "-" : std::to_string(_pixColour.*(p.part)) + "  + -",
            [step] { step(17); }, [step] { step(-17); });
    }
    y += 4;
    if (_pixTarget.frame) {
        y = row(x, y, w, "Size", text::format("%d x %d", _pixels.w, _pixels.h), [this] {
            typeInto("The frame's width and height, in pixels", text::format("%d %d", _pixels.w, _pixels.h),
                     [this](const std::string &typed) {
                         std::vector<std::string> words;
                         int fw = 0;
                         int fh = 0;
                         if (!splitWords(typed, words) || words.size() != 2 ||
                             !parseNumber(words[0], fw, 1, kMostFrame) || !parseNumber(words[1], fh, 1, kMostFrame)) {
                             message(text::format("Two numbers, the width then the height, 1 to %d", kMostFrame));
                             return;
                         }
                         resizeFrame(fw, fh);
                     });
        });
        y = row(x, y, w, "Handle", text::format("%d, %d", _pixHandleX, _pixHandleY), [this] {
            typeInto("The handle, from the frame's top left: across then down",
                     text::format("%d %d", _pixHandleX, _pixHandleY), [this](const std::string &typed) {
                         std::vector<std::string> words;
                         int hx = 0;
                         int hy = 0;
                         if (!splitWords(typed, words) || words.size() != 2 ||
                             !parseNumber(words[0], hx, -1024, 1024) || !parseNumber(words[1], hy, -1024, 1024)) {
                             message("Two numbers, across then down, -1024 to 1024");
                             return;
                         }
                         _pixStroke = false;
                         setFrameHandle(hx, hy);
                     });
        });
        y += 4;
    }
    if (!_pixTarget.frame) {
        button(x, y, 76, "Add Tiles", false, [this] { addTiles(); });
        canvas::text(_screen, x + 82, y + 1, text::format("%d now", _art.tiles().count()), kLabelColour);
        y += kRowH + 6;
    }
    const int by = std::max(y, foot - 2 * (kRowH + 5));
    button(x, by, 50, "Save", false, [this] { save(); });
    button(x + 54, by, 50, "Done", false, [this] { closePixels(); });
    canvas::text(_screen, x, by + kRowH + 6, "Right: clear. [ ]: step", kLabelColour);
}

} // namespace reluva::platformer
