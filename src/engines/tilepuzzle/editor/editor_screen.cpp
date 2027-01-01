// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/editor_screen.h"

#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/editor/game_list.h"
#include "engines/tilepuzzle/editor/game_screen.h"
#include "engines/tilepuzzle/editor/level_edit.h"
#include "engines/tilepuzzle/editor/pieces.h"
#include "engines/tilepuzzle/editor/pieces_screen.h"
#include "engines/tilepuzzle/editor/solution_screen.h"
#include "engines/tilepuzzle/editor/solver_screen.h"
#include "engines/tilepuzzle/editor/tile_painter.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/game/breakage.h"
#include "engines/tilepuzzle/game/check.h"
#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/render/view.h"
#include "engines/tilepuzzle/ui/hub_screen.h"
#include "engines/tilepuzzle/ui/play_screen.h"
#include "engines/tilepuzzle/ui/standing.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

constexpr int kBarHeight = 18;
constexpr int kStatusHeight = 14;
constexpr int kPanelWidth = 144;
constexpr Rect kMap{0, kBarHeight, kEditorWidth - kPanelWidth, kEditorHeight - kStatusHeight};

constexpr int kPanelLeft = kMap.right + 1;
constexpr int kCell = 17; // a palette's: a tile, and a pixel to the next
constexpr int kPaletteLeft = kPanelLeft + 4;
constexpr int kPaletteColumns = 8;
constexpr int kTabsTop = kBarHeight + 16;
constexpr int kGroundsTop = kTabsTop + 15;
constexpr int kGroundRows = 5; // that there's room for under each tab
constexpr int kThingsTop = kGroundsTop + kGroundRows * kCell + 4;
constexpr int kThingRows = (int(ThingKind::kCount) + kPaletteColumns - 1) / kPaletteColumns;
constexpr int kColorsTop = kThingsTop + kThingRows * kCell + 3;
constexpr int kToolsTop = kColorsTop + 17;
constexpr int kToolColumns = 4;
constexpr int kButtonHeight = 14; // with a pixel to the next
constexpr int kPiecesTop = kToolsTop + 2 * kButtonHeight;
constexpr int kHelpTop = kPiecesTop + kButtonHeight + 3;
constexpr int kMiniTop = kMap.bottom - kMaxLevelSize - 2; // the small map's room: a pixel for each cell at most
constexpr int kMostMiniScale = 4;
constexpr int kListRow = 12; // of the problems' list, over the map
constexpr size_t kMostListed = 6;

constexpr const char *kOnlyInHub = "It leads there in the game's hub only: F3 makes one.";

enum class Tool { kDraw, kLine, kRectangle, kOutline, kFill, kPick, kCopy, kPaste, kCount };
struct ToolInfo {
    const char *label;
    uint32_t key;
};
constexpr ToolInfo kTools[] = {{"Draw", 'b'}, {"Line", 'l'}, {"Rect", 'r'}, {"Box", 'o'},
                               {"Fill", 'f'}, {"Pick", 'i'}, {"Copy", 'c'}, {"Paste", 'v'}};
static_assert(std::size(kTools) == size_t(Tool::kCount));
// Beside the tools, for what's pasted.
constexpr ToolInfo kPieceButtons[] = {{"Pieces", 'p'}, {"Turn", 't'}, {"Mirror", 'x'}};

constexpr const char *kButtons[] = {"F1 Help",  "F2 Setup", "F3 Game", "F4 Check", "F5 Play",
                                    "F7 Watch", "F8 Solve", "Undo",    "Redo",     "Save"};

Rect paletteCell(int top, int i) {
    const int x = kPaletteLeft + i % kPaletteColumns * kCell;
    const int y = top + i / kPaletteColumns * kCell;
    return {x, y, x + kCell, y + kCell};
}

Rect colorArea(int i) {
    const int x = kPanelLeft + 8 + i * 21;
    return {x, kColorsTop, x + 20, kColorsTop + 14};
}

Rect toolArea(int i) {
    const int x = kPanelLeft + 1 + i % kToolColumns * 35;
    const int y = kToolsTop + i / kToolColumns * kButtonHeight;
    return {x, y, x + 34, y + kButtonHeight - 1};
}

Rect pieceButtonArea(int i) {
    const int x = kPanelLeft + 1 + i * 47;
    return {x, kPiecesTop, x + 45, kPiecesTop + kButtonHeight - 1};
}

// Beside the tiles' heading.
constexpr const char *kPaintLabel = "F9 Draw them";
Rect paintArea() {
    const int width = text::width(kPaintLabel) + 6;
    const int right = kPaletteLeft + kPaletteColumns * kCell;
    return {right - width, kTabsTop - 14, right, kTabsTop - 2};
}

Rect buttonArea(int i) {
    int x = kEditorWidth - 2;
    for (int b = int(std::size(kButtons)) - 1; b >= i; --b)
        x -= text::width(kButtons[b]) + 10;
    return {x, 1, x + text::width(kButtons[i]) + 8, kBarHeight - 2};
}

// The grounds are in the palette by what they're for, one tab of them at a time.
constexpr const char *kTabs[] = {"Ground", "Doors", "Machines"};

constexpr int tabOf(Ground ground) {
    return ground < Ground::kDoorRed ? 0 : ground <= Ground::kGemGate || ground >= Ground::kSign ? 1 : 2;
}

// A tab's grounds, in the order the palette has them.
std::vector<Ground> groundsOf(int tab) {
    std::vector<Ground> grounds;
    for (int i = 0; i < int(Ground::kCount); ++i)
        if (tabOf(Ground(i)) == tab)
            grounds.push_back(Ground(i));
    return grounds;
}

// In the first tab, after its grounds.
constexpr Brush kThinWall{false, Ground::kWall, {}, 0, true};

Rect tabArea(int i) {
    int x = kPaletteLeft;
    for (int t = 0; t < i; ++t)
        x += text::width(kTabs[t]) + 7;
    return {x, kTabsTop, x + text::width(kTabs[i]) + 6, kTabsTop + 14};
}

class EditorScreen : public Screen {
public:
    explicit EditorScreen(const Context &ctx)
        : _saved(ctx.pack), _index(levelToShow(standing(ctx.pack, ctx.progress), ctx)),
          _file(ctx.pack.levels[_index].file), _edit(ctx.pack.levels[_index].level, ctx.pack.levels[_index].music) {
        lookAtPlayer();
        review(ctx);
    }

    int width() const override { return kEditorWidth; }
    int height() const override { return kEditorHeight; }

    bool unsaved(const Context &ctx) const override {
        const auto same = [](const Pack::Entry &a, const Pack::Entry &b) {
            return a.file == b.file && a.level == b.level && a.music == b.music && a.before == b.before &&
                   a.after == b.after;
        };
        return !same(ctx.pack.hub, _saved.hub) || ctx.pack.title != _saved.title || ctx.pack.author != _saved.author ||
               ctx.pack.lives != _saved.lives || ctx.pack.music != _saved.music || ctx.pack.ending != _saved.ending ||
               ctx.pack.chapters != _saved.chapters ||
               !std::equal(ctx.pack.levels.begin(), ctx.pack.levels.end(), _saved.levels.begin(), _saved.levels.end(),
                           same);
    }

    void event(Context &ctx, const Event &ev) override {
        switch (ev.type) {
        case EventType::kKeyDown:
            key(ctx, ev);
            break;
        case EventType::kMouseDown:
            _mouse = {ev.mouseX, ev.mouseY};
            press(ctx, ev);
            break;
        case EventType::kMouseMove:
            move({ev.mouseX, ev.mouseY});
            break;
        case EventType::kMouseUp:
            release(ctx);
            break;
        case EventType::kMouseWheel:
            if (ev.mods & keymod::kShift)
                scroll(-ev.wheelY * 2, 0);
            else
                scroll(0, -ev.wheelY * 2);
            break;
        case EventType::kFocusLost:
            release(ctx);
            break;
        default:
            break;
        }
    }

    void update(Context &ctx, const Controls &, int) override {
        if (!_solution.empty()) {
            _edit.setSolution(std::exchange(_solution, {}));
            keep(ctx);
            say(_solutionNews);
        }
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        drawMap(ctx, out);
        if (_listing)
            drawList(out);
        drawPanel(ctx, out);
        drawBar(ctx, out);
        drawStatus(ctx, out);
    }

private:
    enum class Stroke { kNone, kPaint, kErase, kPan, kSelect, kMini };

    const Level &level() const { return _edit.level(); }
    bool isHub() const { return _index == Pack::kHub; }

    // Puts what's been edited back into the game, and looks it over.
    void keep(Context &ctx) {
        ctx.pack.entry(_index).level = _edit.level();
        ctx.pack.entry(_index).music = _edit.music();
        review(ctx);
    }

    void review(const Context &ctx) {
        _problems = isHub() ? hubProblems(ctx.pack) : checkLevel(level());
        _proof = prove(level());
        Level &worked = _worked[ctx.pack.entry(_index).file];
        if (_proof.solved)
            worked = level();
        _breakage = findBreakage(level(), level().solution, worked.solution == level().solution ? &worked : nullptr);
        if (_breakage.kind != Breakage::Kind::kNone)
            _problems.insert(
                std::find_if(_problems.begin(), _problems.end(), [](const Problem &p) { return !p.fatal; }),
                {"The solution doesn't work any more. " + breakageText(_breakage), false, {_breakage.cell}});
        if (_problems.empty())
            _listing = false;
        else
            _problem = std::min(_problem, _problems.size() - 1);
        _place = 0;
    }

    void say(std::string message) { _message = std::move(message); }

    void open(Context &ctx, size_t index) {
        _index = index == Pack::kHub ? index : std::min(index, ctx.pack.levels.size() - 1);
        say({});
        const Pack::Entry &e = ctx.pack.entry(_index);
        // Only its place in the list has changed: what can be undone stays.
        if (_file == e.file)
            return review(ctx); // a hub goes by the list
        _file = e.file;
        _edit = LevelEdit(e.level, e.music);
        _stroke = Stroke::kNone;
        _listing = false;
        lookAtPlayer();
        review(ctx);
    }

    // The list of problems

    // Opens the list, or goes on to the next place it has to show.
    void showProblems() {
        if (_problems.empty())
            return say("Nothing is wrong that can be seen without playing the level.");
        if (!_listing) {
            _listing = true;
            showProblem(0);
        } else if (_place + 1 < _problems[_problem].cells.size()) {
            ++_place;
            showPlace();
        } else {
            showProblem((_problem + 1) % _problems.size());
        }
    }

    void showProblem(size_t index) {
        _problem = index;
        _place = 0;
        showPlace();
    }

    void showPlace() {
        const std::vector<Cell> &cells = _problems[_problem].cells;
        if (cells.empty())
            return;
        lookAt(cells[_place].x, cells[_place].y);
        // Out of the way of what it shows.
        _listOnTop = cellArea(cells[_place]).top - kMap.top > kMap.height() / 2;
    }

    size_t firstListed() const { return _problem < kMostListed ? 0 : _problem - kMostListed + 1; }

    Rect listArea() const {
        const int height = 6 + int(std::min(_problems.size(), kMostListed)) * kListRow;
        const int top = _listOnTop ? kMap.top : kMap.bottom - height;
        return {kMap.left, top, kMap.right, top + height};
    }

    bool overList(Point p) const { return _listing && listArea().contains(p); }

    void pressList() {
        const size_t row = firstListed() + size_t(std::max(0, _mouse.y - listArea().top - 3) / kListRow);
        if (row == _problem)
            showProblems();
        else if (row < _problems.size())
            showProblem(row);
    }

    // The view

    void scroll(int cellsX, int cellsY) {
        const auto along = [](int at, int by, int size, int room) {
            return std::clamp(at + by * kTileSize, 0, std::max(0, size * kTileSize - room));
        };
        _scroll = {along(_scroll.x, cellsX, level().width(), kMap.width()),
                   along(_scroll.y, cellsY, level().height(), kMap.height())};
    }

    void lookAt(int x, int y) {
        _scroll = {(x - kMap.width() / kTileSize / 2) * kTileSize, (y - kMap.height() / kTileSize / 2) * kTileSize};
        scroll(0, 0);
    }

    void lookAtPlayer() {
        _scroll = {};
        for (int y = 0; y < level().height(); ++y)
            for (int x = 0; x < level().width(); ++x)
                if (level().thing(x, y).kind == ThingKind::kPlayer)
                    lookAt(x, y);
    }

    View view() const { return {kMap, {kMap.left - _scroll.x, kMap.top - _scroll.y}}; }

    // The cell at a point of the map; outside the level it's one that isn't there.
    Point cellAt(Point p) const {
        const auto along = [](int v) { return v < 0 ? -1 : v / kTileSize; };
        return {along(p.x - kMap.left + _scroll.x), along(p.y - kMap.top + _scroll.y)};
    }
    // The side of its cell that a point of the map is nearest to.
    Direction sideAt(Point p) const {
        const Rect r = cellArea({cellAt(p).x, cellAt(p).y});
        const int far[] = {p.y - r.top, r.right - 1 - p.x, r.bottom - 1 - p.y, p.x - r.left};
        return Direction(std::min_element(std::begin(far), std::end(far)) - std::begin(far));
    }
    bool overCell() const {
        const Point c = cellAt(_mouse);
        return kMap.contains(_mouse) && !overList(_mouse) && level().inside(c.x, c.y);
    }
    Rect cellArea(const Cell &c) const {
        const Point origin = view().origin;
        return {origin.x + c.x * kTileSize, origin.y + c.y * kTileSize, origin.x + (c.x + 1) * kTileSize,
                origin.y + (c.y + 1) * kTileSize};
    }

    // The mouse

    void press(Context &ctx, const Event &ev) {
        if (_stroke != Stroke::kNone)
            return;
        say({});
        if (kMap.contains(_mouse) && !overList(_mouse)) {
            pressMap(ctx, ev);
        } else if (ev.button == MouseButton::kLeft) {
            if (overList(_mouse))
                return pressList();
            if (_mouse.y >= kMap.bottom)
                return showProblems();
            for (int i = 0; i < int(std::size(kButtons)); ++i)
                if (buttonArea(i).contains(_mouse))
                    return button(ctx, i);
            pressPanel(ctx);
        }
    }

    void pressMap(Context &ctx, const Event &ev) {
        const Point c = cellAt(_mouse);
        _from = _last = c;
        _dragged = false;
        if (ev.button == MouseButton::kMiddle) {
            _stroke = Stroke::kPan;
            _grab = {_mouse.x + _scroll.x, _mouse.y + _scroll.y};
            return;
        }
        if (!level().inside(c.x, c.y))
            return;
        _side = sideAt(_mouse);
        if (ev.button == MouseButton::kRight && _brush.isThinWall) {
            _edit.begin();
            _stroke = Stroke::kErase;
            divide();
            return;
        }
        if (ev.button == MouseButton::kRight) {
            // One button for both layers: a stroke clears the one it starts on.
            _eraser = level().thing(c.x, c.y).kind != ThingKind::kNone ? Brush{true, {}, {}}
                                                                       : Brush{false, Ground::kFloor, {}};
            _edit.begin();
            _stroke = Stroke::kErase;
            _edit.paint(c.x, c.y, _eraser);
            return;
        }
        if (_tool == Tool::kPick)
            return pickUp(c);
        if (_tool == Tool::kCopy) {
            _stroke = Stroke::kSelect;
            return;
        }
        _edit.begin();
        if (_brush.isThinWall && _tool != Tool::kPaste) {
            _stroke = Stroke::kPaint;
            divide();
            return;
        }
        if (_tool == Tool::kFill || _tool == Tool::kPaste) {
            if (_tool == Tool::kFill)
                _edit.fill(c.x, c.y, _brush);
            else
                _edit.paste(c.x, c.y, _placed);
            _edit.commit();
            return keep(ctx);
        }
        _stroke = Stroke::kPaint;
        const Thing there = level().thing(c.x, c.y);
        if (_tool == Tool::kDraw && _brush.isThing && isCreature(there.kind) && there.kind == _brush.thing.kind &&
            there.linkColor == _brush.thing.linkColor)
            _edit.turn(c.x, c.y);
        else
            _edit.paint(c.x, c.y, _brush);
    }

    // The stroke so far, with thin walls: a straight one or, as a rectangle, around the cells.
    void divide() {
        if (_stroke == Stroke::kPaint && (_tool == Tool::kRectangle || _tool == Tool::kOutline) && _dragged)
            _edit.enclose(_from, _last);
        else
            _edit.divide(_from, _last, _side, _stroke == Stroke::kPaint);
    }

    void pressPanel(Context &ctx) {
        if (paintArea().contains(_mouse))
            return paintTiles(ctx);
        for (int i = 0; i < int(std::size(kTabs)); ++i)
            if (tabArea(i).contains(_mouse)) {
                _tab = i;
                return;
            }
        const std::vector<Ground> grounds = groundsOf(_tab);
        for (int i = 0; i < int(grounds.size()); ++i)
            if (paletteCell(kGroundsTop, i).contains(_mouse))
                return setBrush({false, grounds[size_t(i)], {}, _brush.linkColor});
        if (_tab == 0 && paletteCell(kGroundsTop, int(grounds.size())).contains(_mouse))
            return setBrush(kThinWall);
        for (int i = 0; i < int(ThingKind::kCount); ++i)
            if (paletteCell(kThingsTop, i).contains(_mouse))
                return setBrush({true, {}, defaultThing(ThingKind(i)), _brush.linkColor});
        for (int i = 0; i < kLinkColors; ++i)
            if (colorArea(i).contains(_mouse))
                return pickColor(i);
        for (int i = 0; i < int(Tool::kCount); ++i)
            if (toolArea(i).contains(_mouse))
                return setTool(Tool(i));
        for (int i = 0; i < int(std::size(kPieceButtons)); ++i)
            if (pieceButtonArea(i).contains(_mouse)) {
                Event ev;
                ev.key = kPieceButtons[i].key;
                return key(ctx, ev);
            }
        if (miniArea().contains(_mouse)) {
            _stroke = Stroke::kMini;
            move(_mouse);
        }
    }

    void move(Point to) {
        _mouse = to;
        const Point c = cellAt(to);
        switch (_stroke) {
        case Stroke::kPan:
            _scroll = {_grab.x - to.x, _grab.y - to.y};
            scroll(0, 0);
            break;
        case Stroke::kMini:
            lookAt((to.x - miniArea().left) / miniScale(), (to.y - miniArea().top) / miniScale());
            break;
        case Stroke::kErase:
        case Stroke::kPaint:
            if (c == _last)
                break;
            _dragged = true;
            if (_brush.isThinWall) {
                _last = c;
                _edit.restart();
                divide();
                break;
            }
            if (_stroke == Stroke::kErase || _tool == Tool::kDraw) {
                _edit.line(_last, c, _stroke == Stroke::kErase ? _eraser : _brush);
            } else {
                _edit.restart();
                if (_tool == Tool::kLine)
                    _edit.line(_from, c, _brush);
                else if (_tool == Tool::kRectangle)
                    _edit.rectangle(_from, c, _brush);
                else
                    _edit.outline(_from, c, _brush);
            }
            _last = c;
            break;
        case Stroke::kSelect:
            _last = c;
            break;
        default:
            break;
        }
    }

    void release(Context &ctx) {
        const Stroke done = std::exchange(_stroke, Stroke::kNone);
        if (done == Stroke::kPaint || done == Stroke::kErase) {
            _edit.commit();
            keep(ctx);
            // A click with what has a text, on a new one or one that's there: what does it say, or lead to, or take?
            if (done == Stroke::kPaint && _tool == Tool::kDraw && !_brush.isThing && hasText(_brush.ground) &&
                _from == _last && !_dragged)
                ctx.push(_brush.ground == Ground::kSign      ? signForm(_from)
                         : _brush.ground == Ground::kGemGate ? gateForm(_from)
                         : _brush.ground == Ground::kLever   ? leverForm(_from)
                                                             : doorForm(ctx, _from));
        } else if (done == Stroke::kSelect) {
            if (const std::optional<Level> piece = _edit.copy(_from, _last)) {
                takeUp(*piece);
                say("Copied " + std::to_string(piece->width()) + " x " + std::to_string(piece->height()) +
                    ": click where it goes. T turns it, X mirrors it, P keeps it.");
            }
        }
    }

    // Tools

    void setColor(int color) {
        _brush.linkColor = color;
        if (isLinked(_brush.thing.kind))
            _brush.thing.linkColor = uint8_t(color);
    }

    // While pasting, it's the piece's first colour that's picked, and its others stay as different from it.
    void pickColor(int color) {
        const int first = _tool == Tool::kPaste ? firstLinkColor(_placed) : -1;
        if (first < 0)
            return setColor(color);
        _placing.colorsOn = (_placing.colorsOn + color - first + kLinkColors) % kLinkColors;
        _placed = arranged(*_piece, _placing);
    }

    // The link colour stays as it was, unless the brush has one of its own.
    void setBrush(const Brush &brush) {
        const bool linked = brush.isThing ? isLinked(brush.thing.kind) : isLinked(brush.ground);
        const int color = linked ? brush.linkColor : _brush.linkColor;
        _brush = brush;
        if (!brush.isThing)
            _tab = brush.isThinWall ? 0 : tabOf(brush.ground);
        setColor(color);
        if (_tool == Tool::kPick || _tool == Tool::kCopy || _tool == Tool::kPaste)
            _tool = Tool::kDraw;
    }

    void setTool(Tool tool) {
        if (tool == Tool::kPaste && !_piece)
            return say("There's nothing to paste yet: copy a piece of the level (C), or pick one that's kept (P).");
        _tool = tool;
    }

    // Has a piece ready to be put down.
    void takeUp(const Level &piece) {
        _piece = _placed = piece;
        _placing = {};
        _tool = Tool::kPaste;
    }

    // Turns the piece that's being pasted, or the creature to paint with.
    void turn() {
        if (_tool != Tool::kPaste) {
            _brush.thing = turnedThing(_brush.thing);
            return;
        }
        _placing.turn();
        _placed = arranged(*_piece, _placing);
    }

    void mirror() {
        if (_tool != Tool::kPaste)
            return say("Only a piece can be mirrored: copy one (C), or pick one that's kept (P).");
        _placing.mirror();
        _placed = arranged(*_piece, _placing);
    }

    void pickUp(Point c) {
        constexpr int kThinWallRoom = 3; // pixels on each side of it
        const Direction side = sideAt(_mouse);
        const Rect r = cellArea({c.x, c.y});
        const bool near =
            !Rect(r.left + kThinWallRoom, r.top + kThinWallRoom, r.right - kThinWallRoom, r.bottom - kThinWallRoom)
                 .contains(_mouse);
        if (near && level().hasThinWall(c.x, c.y, side))
            return setBrush(kThinWall);
        const Thing t = level().thing(c.x, c.y);
        setBrush(t.kind != ThingKind::kNone ? Brush{true, {}, t, t.linkColor}
                                            : Brush{false, level().ground(c.x, c.y), {}, level().linkColor(c.x, c.y)});
    }

    // Keys and buttons

    void button(Context &ctx, int i) {
        Event ev;
        constexpr uint32_t kKeys[] = {key::kF1,     key::kF1 + 1, key::kF1 + 2, key::kF1 + 3, key::kF1 + 4,
                                      key::kF1 + 6, key::kF1 + 7, 'z',          'y',          's'};
        static_assert(std::size(kKeys) == std::size(kButtons));
        ev.key = kKeys[i];
        ev.mods = ev.key < 128 ? keymod::kCtrl : uint16_t(0);
        key(ctx, ev);
    }

    void key(Context &ctx, const Event &ev) {
        // A change in the middle of a stroke would end up inside it.
        if (_stroke != Stroke::kNone)
            return;
        for (Direction d : kDirections) {
            constexpr uint32_t kArrows[] = {key::kUp, key::kRight, key::kDown, key::kLeft};
            if (ev.key != kArrows[size_t(d)])
                continue;
            if (ev.mods & keymod::kCtrl)
                change(ctx, [d](LevelEdit &edit) { edit.shift(d); });
            else
                scroll(stepX(d) * 2, stepY(d) * 2);
            return;
        }
        if (ev.repeat && ev.key != 'z' && ev.key != 'y')
            return;
        say({});
        if (ev.mods & keymod::kCtrl)
            return controlKey(ctx, ev.key);
        switch (ev.key) {
        case key::kEscape:
            if (_listing) {
                _listing = false;
                return;
            }
            return leave(ctx);
        case key::kF1:
            return ctx.push(makeEditorHelp());
        case key::kF1 + 1:
            return ctx.push(isHub() ? hubForm(ctx) : setupForm(ctx));
        case key::kF1 + 2:
            return ctx.push(makeGameScreen(_index, {[this](Context &c, size_t index) { open(c, index); },
                                                    [this](Context &c) {
                                                        save(c);
                                                        return std::exchange(_message, {});
                                                    },
                                                    [this](const Context &c) { return unsaved(c); },
                                                    [this]() -> const Pack & { return _saved; },
                                                    [this](Context &c) {
                                                        c.pack.rereadTales();
                                                        _saved.rereadTales();
                                                    },
                                                    [this](const std::string &file) {
                                                        _worked.erase(file);
                                                        if (_file == file)
                                                            _file.clear();
                                                    }}));
        case key::kF1 + 3:
            return showProblems();
        case key::kF1 + 4:
            return test(ctx, false);
        case key::kF1 + 5:
            return test(ctx, true);
        case key::kF1 + 6:
            if (isHub())
                return say("A hub isn't won, so it has no solution to watch.");
            if (level().solution.empty())
                return say("There's no solution to watch yet: beat the level with F5, or look for one with F8.");
            return ctx.push(
                makeSolutionScreen(level(), level().solution, _breakage, ctx.pack.levelTune(_index), keeper()));
        case key::kF1 + 7:
            return solveLevel(ctx);
        case key::kF1 + 8:
            return paintTiles(ctx);
        case key::kPageUp:
            // The hub comes before the first level.
            return open(ctx, isHub() || (_index == 0 && ctx.pack.hasHub()) ? Pack::kHub : _index > 0 ? _index - 1 : 0);
        case key::kPageDown:
            return open(ctx, isHub() ? 0 : _index + 1);
        case key::kTab:
            _tab = (_tab + 1) % int(std::size(kTabs));
            return;
        case 'g':
            _grid = !_grid;
            return;
        case 't':
            return turn();
        case 'x':
            return mirror();
        case 'p':
            return ctx.push(
                makePiecesScreen(_piece ? std::optional(_placed) : std::nullopt, [this](const Level &piece) {
                    takeUp(piece);
                    say("Click where it goes. T turns it, X mirrors it, 1 to 6 change its colours.");
                }));
        default:
            if (ev.key >= '1' && ev.key < uint32_t('1' + kLinkColors))
                pickColor(int(ev.key - '1'));
            for (size_t i = 0; i < std::size(kTools); ++i)
                if (kTools[i].key == ev.key)
                    setTool(Tool(i));
        }
    }

    void controlKey(Context &ctx, uint32_t key) {
        if (key == 's') {
            save(ctx);
        } else if (key == 'z' || key == 'y') {
            if (key == 'z' ? _edit.undo() : _edit.redo()) {
                scroll(0, 0); // the size may have changed
                keep(ctx);
            } else {
                say(key == 'z' ? "There's nothing to undo." : "There's nothing to redo.");
            }
        }
    }

    template<typename Change>
    void change(Context &ctx, const Change &what) {
        _edit.begin();
        what(_edit);
        _edit.commit();
        scroll(0, 0);
        keep(ctx);
    }

    bool save(Context &ctx) {
        // The levels and stories first: a list never names one that isn't there.
        for (size_t i = 0; i < ctx.pack.levels.size(); ++i) {
            const Pack::Entry &e = ctx.pack.levels[i];
            const bool same = std::any_of(_saved.levels.begin(), _saved.levels.end(), [&e](const Pack::Entry &s) {
                return s.file == e.file && s.level == e.level;
            });
            if (same)
                continue;
            if (Error err = ctx.pack.saveLevel(i)) {
                say("Not saved: " + err.message + ".");
                return false;
            }
        }
        const Pack::Entry &hub = ctx.pack.hub;
        if (ctx.pack.hasHub() && (hub.file != _saved.hub.file || hub.level != _saved.hub.level))
            if (Error err = ctx.pack.saveLevel(Pack::kHub)) {
                say("Not saved: " + err.message + ".");
                return false;
            }
        const std::vector<const Tale *> saved = _saved.tales();
        for (const Tale *tale : ctx.pack.tales()) {
            // One that couldn't be read stays as it is: whoever wrote it can still put it right.
            if (!tale->problem.empty() ||
                std::any_of(saved.begin(), saved.end(), [tale](const Tale *s) { return *s == *tale; }))
                continue;
            if (Error err = ctx.pack.saveTale(*tale)) {
                say("Not saved: " + err.message + ".");
                return false;
            }
        }
        if (Error err = ctx.pack.saveList()) {
            say("Not saved: " + err.message + ".");
            return false;
        }
        _saved = ctx.pack;
        say("Saved.");
        return true;
    }

    void leave(Context &ctx) {
        if (!unsaved(ctx))
            return ctx.pop();
        ctx.push(makeQuestion("The game isn't saved.", {"Save and leave", "Leave without saving", "Go on editing"},
                              [this](Context &c, size_t answer) {
                                  if (answer == 2 || (answer == 0 && !save(c)))
                                      return;
                                  c.pack = _saved;
                                  c.pop();
                              }));
    }

    void test(Context &ctx, bool fromMouse) {
        Level played = level();
        if (fromMouse) {
            const Point c = cellAt(_mouse);
            if (!overCell())
                return say("Point at the cell to play from first.");
            LevelEdit moved(played);
            moved.paint(c.x, c.y, {true, {}, {ThingKind::kPlayer, Direction::kNone}});
            // Moves from another place prove nothing about the level.
            return play(ctx, moved.level(), nullptr);
        }
        if (level().count(ThingKind::kPlayer) != 1)
            return say("Put a player in the level first.");
        if (isHub())
            return play(ctx, played, nullptr);
        play(ctx, played, keeper());
    }

    // Keeps the moves that beat the level as its solution.
    std::function<void(const std::string &)> keeper() {
        return [this](const std::string &solution) {
            _solution = solution;
            _solutionNews = "Beaten: your moves are kept as the level's solution. Ctrl+S saves it.";
        };
    }

    void play(Context &ctx, const Level &played, std::function<void(const std::string &)> won) const {
        ctx.sounds.reload();
        const std::string tune = ctx.pack.levelTune(_index);
        ctx.push(isHub() ? makeHubTest(played, tune) : makeTestScreen(played, tune, std::move(won)));
    }

    void solveLevel(Context &ctx) {
        if (isHub())
            return say("A hub isn't won, so there's no solution to look for.");
        if (!_problems.empty() && _problems.front().fatal)
            return say("Put this right first: " + _problems.front().text);
        ctx.push(makeSolverScreen(level(), [this](Context &c, const std::string &found) { offer(c, found); }));
    }

    // Asks what to do with a solution the search has found.
    void offer(Context &ctx, const std::string &found) {
        std::string text = "Found one, in " + movesText(proveRun(level(), found).moves) + ".";
        if (_proof.solved)
            text += " The level's own takes " + std::to_string(_proof.moves) + ".";
        ctx.push(makeQuestion(text, {"Watch It", "Keep It", "Leave It"}, [this, found](Context &c, size_t answer) {
            if (answer == 0) {
                // The question is there again after it.
                offer(c, found);
                c.push(makeSolutionScreen(level(), found, {}, {}, nullptr));
            } else if (answer == 1) {
                _solution = found;
                _solutionNews = "The moves found are kept as the level's solution. Ctrl+S saves it.";
            }
        }));
    }

    void paintTiles(Context &ctx) const {
        const bool nothing = _brush.isThing && _brush.thing.kind == ThingKind::kNone;
        ctx.push(makeTilePainter(nothing             ? Tile::kFloor
                                 : _brush.isThinWall ? Tile::kThinUpright
                                 : _brush.isThing    ? Art::thingTile(_brush.thing)
                                                     : Art::groundTile(_brush.ground)));
    }

    std::unique_ptr<Screen> signForm(Point at) {
        std::vector<Field> fields = {
            {"This sign says", level().message(at.x, at.y), "Empty: the level's hint, which F2 has."}};
        return makeForm("Sign", std::move(fields), [this, at](Context &c, const std::vector<Field> &f) -> std::string {
            change(c, [&](LevelEdit &edit) { edit.setMessage(at.x, at.y, f[0].text); });
            return {};
        });
    }

    std::unique_ptr<Screen> gateForm(Point at) {
        const int own = level().ownGateGems(at.x, at.y);
        std::vector<Field> fields = {{"Gems it takes", own > 0 ? std::to_string(own) : std::string(),
                                      "The gems found by then, not spent. Empty: as many as the exit.",
                                      Field::Kind::kNumber}};
        return makeForm("Gem gate", std::move(fields),
                        [this, at](Context &c, const std::vector<Field> &f) -> std::string {
                            int gems = 0;
                            if (!f[0].text.empty() && (!parseNumber(f[0].text, gems) || gems > kMostGateGems))
                                return "A gem gate takes " + std::to_string(kMostGateGems) + " gems at most.";
                            change(c, [&](LevelEdit &edit) { edit.setGateGems(at.x, at.y, gems); });
                            return {};
                        });
    }

    std::unique_ptr<Screen> leverForm(Point at) {
        std::vector<Field> fields = {{"Its turn", std::to_string(level().leverTurn(at.x, at.y)),
                                      "1 to 9, the lowest first. Those with the same go in any order.",
                                      Field::Kind::kNumber}};
        return makeForm("Lever", std::move(fields), [this, at](Context &c, const std::vector<Field> &f) -> std::string {
            int turn = 1;
            if (!f[0].text.empty() && (!parseNumber(f[0].text, turn) || turn < 1 || turn > kLastTurn))
                return "A lever's turn is 1 to " + std::to_string(kLastTurn) + ".";
            change(c, [&](LevelEdit &edit) { edit.setLeverTurn(at.x, at.y, turn); });
            return {};
        });
    }

    std::unique_ptr<Screen> doorForm(const Context &ctx, Point at) {
        std::string file = level().door(at.x, at.y);
        // A new one is likely for a level that no door leads to yet.
        std::set<std::string> taken;
        for (int y = 0; y < level().height(); ++y)
            for (int x = 0; x < level().width(); ++x)
                taken.insert(level().door(x, y));
        for (size_t i = 0; i < ctx.pack.levels.size() && file.empty(); ++i)
            if (!taken.contains(ctx.pack.levels[i].file))
                file = ctx.pack.levels[i].file;
        std::vector<Field> fields = {{"It leads to", file, isHub() ? "One of the game's levels." : kOnlyInHub,
                                      Field::Kind::kLevel, "nowhere yet"}};
        return makeForm("Level door", std::move(fields),
                        [this, at](Context &c, const std::vector<Field> &f) -> std::string {
                            change(c, [&](LevelEdit &edit) { edit.setDoor(at.x, at.y, f[0].text); });
                            return {};
                        });
    }

    // The size's two fields, and what's wrong with what's in them.
    static Field sizeField(bool width, const Level &l) {
        return {width ? "Width" : "Height", std::to_string(width ? l.width() : l.height()),
                width ? "In cells, 3 to 128. They come or go at the right, inside its wall."
                      : "In cells, 3 to 128. They come or go at the bottom, inside its wall.",
                Field::Kind::kNumber};
    }
    static std::string readSize(const Field &width, const Field &height, int &w, int &h) {
        if (!parseNumber(width.text, w) || !parseNumber(height.text, h) || std::min(w, h) < kMinLevelSize ||
            std::max(w, h) > kMaxLevelSize)
            return "The width and height are 3 to 128.";
        return {};
    }

    static Field darkField(const Level &l) {
        return {"Dark", l.dark ? "yes" : "", "Then only what's near the player, or a light, is seen as it's played.",
                Field::Kind::kYes, "no"};
    }

    std::unique_ptr<Screen> hubForm(const Context &ctx) {
        const Level &l = level();
        std::vector<Field> fields = {
            {"Hub's title", l.title, "Shown below it."},
            {"Hint", l.hint, "What its signs say, but for those with a message of their own."},
            sizeField(true, l),
            sizeField(false, l),
            darkField(l),
            {"Music", ctx.pack.hub.music, kTuneHelp, Field::Kind::kTune, "the game's", ctx.pack.titleTune()},
        };
        return makeForm("The hub", std::move(fields), [this](Context &c, const std::vector<Field> &f) -> std::string {
            int w = 0;
            int h = 0;
            if (std::string problem = readSize(f[2], f[3], w, h); !problem.empty())
                return problem;
            change(c, [&](LevelEdit &edit) {
                const Level &now = edit.level();
                edit.setDetails(f[0].text, f[1].text, now.gemsNeeded, now.timeLimit, !f[4].text.empty(), now.medals);
                edit.setMusic(f[5].text);
                edit.resize(w, h);
            });
            return {};
        });
    }

    std::unique_ptr<Screen> setupForm(const Context &ctx) {
        const Level &l = level();
        const std::optional<size_t> chapter = ctx.pack.chapterOf(_index);
        const bool chapters = chapter && !ctx.pack.chapters[*chapter].music.empty();
        std::vector<Field> fields = {
            {"Level's title", l.title, "Shown as the level starts."},
            {"Hint", l.hint, "What the level's signs say, but for those with a message of their own."},
            {"Gems to open", l.gemsNeeded < 0 ? "" : std::to_string(l.gemsNeeded),
             "How many gems open the exit. Empty: every one in the level.", Field::Kind::kNumber},
            {"Time limit", l.timeLimit == 0 ? "" : std::to_string(l.timeLimit), "In seconds. Empty: none.",
             Field::Kind::kNumber},
            {"Medals", l.medals.gold == 0 ? "" : medalText(l.medals),
             "The most moves for gold, silver and bronze: 30 36 45. Empty: from its solution."},
            sizeField(true, l),
            sizeField(false, l),
            darkField(l),
            {"Music", ctx.pack.levels[_index].music, kTuneHelp, Field::Kind::kTune,
             chapters ? "the chapter's" : "the game's", ctx.pack.chapterTune(chapter)},
        };
        return makeForm("The level", std::move(fields), [this](Context &c, const std::vector<Field> &f) -> std::string {
            int gems = -1;
            int time = 0;
            int w = 0;
            int h = 0;
            if ((!f[2].text.empty() && !parseNumber(f[2].text, gems)) ||
                (!f[3].text.empty() && !parseNumber(f[3].text, time)))
                return "That number is too large.";
            MedalMoves medals;
            if (!f[4].text.empty() && !parseMedals(f[4].text, medals))
                return "The medals are three numbers of moves, the fewest first.";
            if (std::string problem = readSize(f[5], f[6], w, h); !problem.empty())
                return problem;
            change(c, [&](LevelEdit &edit) {
                edit.setDetails(f[0].text, f[1].text, gems, time, !f[7].text.empty(), medals);
                edit.setMusic(f[8].text);
                edit.resize(w, h);
            });
            return {};
        });
    }

    // Drawing

    void drawMap(const Context &ctx, Surface &out) const {
        const View v = view();
        drawLevel(out, ctx.art, level(), v);
        if (_grid) {
            for (int x = v.origin.x % kTileSize; x < kMap.right; x += kTileSize)
                draw::fillRect(out, x, kMap.top, 1, kMap.height(), ega::kDarkGrey);
            for (int y = kMap.top + (v.origin.y - kMap.top) % kTileSize; y < kMap.bottom; y += kTileSize)
                draw::fillRect(out, 0, y, kMap.width(), 1, ega::kDarkGrey);
        }
        if (_listing)
            drawPlaces(out);
        if (_stroke == Stroke::kPan || (!overCell() && _stroke != Stroke::kSelect))
            return;
        // What a click would touch.
        Point a = cellAt(_mouse);
        const bool pasting = _tool == Tool::kPaste && _stroke == Stroke::kNone;
        for (int color = 0; color < kLinkColors; ++color)
            if (!pasting && level().inside(a.x, a.y) && hasColor(a.x, a.y, color))
                drawLinks(out, color);
        Point b = a;
        if (_stroke == Stroke::kSelect)
            a = _from;
        else if (pasting)
            b = {a.x + _placed.width() - 1, a.y + _placed.height() - 1};
        if (pasting)
            drawLevel(out, ctx.art, _placed, {kMap, {cellArea({a.x, a.y}).left, cellArea({a.x, a.y}).top}});
        if (_brush.isThinWall && !pasting && _stroke == Stroke::kNone && _tool != Tool::kPick && _tool != Tool::kCopy) {
            const Direction side = sideAt(_mouse);
            const Rect c = cellArea({a.x, a.y});
            const int midX = side == Direction::kLeft ? c.left : side == Direction::kRight ? c.right : c.left + 8;
            const int midY = side == Direction::kUp ? c.top : side == Direction::kDown ? c.bottom : c.top + 8;
            const int w = stepX(side) != 0 ? 3 : 8;
            const int h = stepX(side) != 0 ? 8 : 3;
            draw::frameRect(out, midX - w, midY - h, 2 * w, 2 * h, ega::kWhite);
            return;
        }
        const Rect r(std::min(a.x, b.x) * kTileSize + v.origin.x, std::min(a.y, b.y) * kTileSize + v.origin.y,
                     (std::max(a.x, b.x) + 1) * kTileSize + v.origin.x,
                     (std::max(a.y, b.y) + 1) * kTileSize + v.origin.y);
        draw::frameRect(out, r.left - 1, r.top - 1, r.width() + 2, r.height() + 2, ega::kBlack);
        draw::frameRect(out, r.left, r.top, r.width(), r.height(), ega::kWhite);
    }

    // Frames every place of the problem picked, the one shown the most.
    void drawPlaces(Surface &out) const {
        const std::vector<Cell> &cells = _problems[_problem].cells;
        for (size_t i = 0; i < cells.size(); ++i) {
            const Rect r = cellArea(cells[i]);
            draw::frameRect(out, r.left, r.top, r.width(), r.height(), ega::kLightRed);
            if (i != _place)
                continue;
            draw::frameRect(out, r.left - 1, r.top - 1, r.width() + 2, r.height() + 2, ega::kYellow);
            draw::frameRect(out, r.left - 2, r.top - 2, r.width() + 4, r.height() + 4, ega::kLightRed);
        }
    }

    void drawList(Surface &out) const {
        const Rect area = listArea();
        draw::fillRect(out, area.left, area.top, area.width(), area.height(), ega::kBlue);
        draw::frameRect(out, area.left, area.top, area.width(), area.height(), ega::kLightBlue);
        const size_t first = firstListed();
        for (size_t i = first; i < std::min(_problems.size(), first + kMostListed); ++i) {
            const Problem &p = _problems[i];
            const int y = area.top + 3 + int(i - first) * kListRow;
            const bool picked = i == _problem;
            if (picked)
                draw::fillRect(out, area.left + 2, y, area.width() - 4, kListRow, ega::kCyan);
            std::string places;
            if (p.cells.size() > 1)
                places =
                    (picked ? std::to_string(_place + 1) + " of " : "") + std::to_string(p.cells.size()) + " places";
            text::draw(out, area.right - 6 - text::width(places), y + 2, places, picked ? ega::kWhite : ega::kGrey);
            draw::fillRect(out, area.left + 6, y + 4, 4, 4, p.fatal ? ega::kLightRed : ega::kYellow);
            text::draw(out, area.left + 16, y + 2, text::fitted(p.text, area.width() - 40 - text::width(places)),
                       ega::kWhite);
        }
    }

    bool hasColor(int x, int y, int color) const {
        const Thing t = level().thing(x, y);
        return (isLinked(level().ground(x, y)) && level().linkColor(x, y) == color) ||
               (isLinked(t.kind) && t.linkColor == color);
    }

    // Frames everything of a link colour that's in view.
    void drawLinks(Surface &out, int color) const {
        for (int y = 0; y < level().height(); ++y)
            for (int x = 0; x < level().width(); ++x) {
                const Rect r = cellArea({x, y});
                if (hasColor(x, y, color) && kMap.contains(r.left, r.top))
                    draw::frameRect(out, r.left, r.top, r.width(), r.height(), linkBright(color));
            }
    }

    // Pixels to a cell on the small map: as many as fit.
    int miniScale() const {
        return std::min(kMostMiniScale, kMaxLevelSize / std::max(level().width(), level().height()));
    }

    Rect miniArea() const {
        const int w = level().width() * miniScale();
        const int h = level().height() * miniScale();
        const int x = kPanelLeft + (kPanelWidth - w) / 2;
        const int y = kMiniTop + (kMaxLevelSize - h) / 2;
        return {x, y, x + w, y + h};
    }

    void drawPanel(const Context &ctx, Surface &out) const {
        draw::fillRect(out, kMap.right, kMap.top, kPanelWidth, kMap.height(), ega::kBlue);
        draw::fillRect(out, kMap.right, kMap.top, 1, kMap.height(), ega::kLightBlue);
        text::draw(out, kPanelLeft + 8, kTabsTop - 12, "Tiles", ega::kLightCyan);
        const Rect paint = paintArea();
        draw::fillRect(out, paint.left, paint.top, paint.width(), paint.height(), ega::kCyan);
        text::draw(out, paint.left + 3, paint.top + 2, kPaintLabel, ega::kWhite);
        Rect picked;
        const auto cell = [&](const Rect &r, bool chosen) {
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kBlack);
            if (chosen)
                picked = r;
        };
        const TileInfo *about = nullptr;
        for (int i = 0; i < int(std::size(kTabs)); ++i) {
            const Rect r = tabArea(i);
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), i == _tab ? ega::kYellow : ega::kCyan);
            text::draw(out, r.left + 3, r.top + 4, kTabs[i], i == _tab ? ega::kBlack : ega::kWhite);
        }
        const std::vector<Ground> grounds = groundsOf(_tab);
        for (int i = 0; i < int(grounds.size()); ++i) {
            const Ground ground = grounds[size_t(i)];
            const Rect r = paletteCell(kGroundsTop, i);
            cell(r, !_brush.isThing && !_brush.isThinWall && _brush.ground == ground);
            ctx.art.drawGround(out, ground, _brush.linkColor, r.left + 1, r.top + 1);
            if (r.contains(_mouse))
                about = &info(ground);
        }
        if (_tab == 0) {
            const Rect r = paletteCell(kGroundsTop, int(grounds.size()));
            cell(r, _brush.isThinWall);
            ctx.art.draw(out, Tile::kThinUpright, r.left + 1, r.top + 1);
            if (r.contains(_mouse))
                about = &thinWallInfo();
        }
        for (int i = 0; i < int(ThingKind::kCount); ++i) {
            const Rect r = paletteCell(kThingsTop, i);
            const bool chosen = _brush.isThing && _brush.thing.kind == ThingKind(i);
            cell(r, chosen);
            Thing thing = chosen ? _brush.thing : defaultThing(ThingKind(i));
            thing.linkColor = uint8_t(_brush.linkColor);
            if (i == 0)
                text::draw(out, r.left + 7, r.top + 5, "x", ega::kLightRed);
            else
                ctx.art.drawThing(out, thing, r.left + 1, r.top + 1);
            if (r.contains(_mouse))
                about = &info(ThingKind(i));
        }
        // Last, for its right and lower edges are on the tiles beside it.
        if (picked.width() > 0)
            draw::frameRect(out, picked.left, picked.top, kTileSize + 2, kTileSize + 2, ega::kYellow);
        for (int i = 0; i < kLinkColors; ++i) {
            const Rect r = colorArea(i);
            const bool chosen = _brush.linkColor == i;
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), chosen ? ega::kWhite : ega::kBlack);
            draw::fillRect(out, r.left + 2, r.top + 2, r.width() - 4, r.height() - 4, linkDark(i));
            const bool symbol = ctx.art.hasSymbols();
            text::draw(out, r.left + (symbol ? 4 : 7), r.top + 3, std::to_string(i + 1),
                       chosen ? ega::kWhite : linkBright(i));
            if (symbol)
                drawColorSymbol(out, i, r.left + 11, r.top + 3);
        }
        for (int i = 0; i < int(Tool::kCount); ++i) {
            const Rect r = toolArea(i);
            const bool chosen = _tool == Tool(i);
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), chosen ? ega::kYellow : ega::kCyan);
            text::draw(out, r.left + 3, r.top + 3, kTools[i].label, chosen ? ega::kBlack : ega::kWhite);
        }
        for (int i = 0; i < int(std::size(kPieceButtons)); ++i) {
            const Rect r = pieceButtonArea(i);
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kCyan);
            text::draw(out, r.left + (r.width() - text::width(kPieceButtons[i].label)) / 2, r.top + 3,
                       kPieceButtons[i].label, ega::kWhite);
        }
        if (about == nullptr)
            about = _brush.isThinWall ? &thinWallInfo()
                    : _brush.isThing  ? &info(_brush.thing.kind)
                                      : &info(_brush.ground);
        text::draw(out, kPanelLeft + 4, kHelpTop, about->name, ega::kYellow);
        int y = kHelpTop;
        for (const std::string &line : text::wrapped(about->help, 23))
            text::draw(out, kPanelLeft + 4, y += text::kLineHeight, line, ega::kWhite);
        drawMini(out);
    }

    void drawMini(Surface &out) const {
        const Rect r = miniArea();
        draw::frameRect(out, r.left - 1, r.top - 1, r.width() + 2, r.height() + 2, ega::kLightBlue);
        const int scale = miniScale();
        for (int y = 0; y < level().height(); ++y)
            for (int x = 0; x < level().width(); ++x)
                draw::fillRect(out, r.left + x * scale, r.top + y * scale, scale, scale,
                               mapColor(level().ground(x, y), level().thing(x, y).kind));
        Rect seen(_scroll.x * scale / kTileSize, _scroll.y * scale / kTileSize,
                  (_scroll.x + kMap.width()) * scale / kTileSize, (_scroll.y + kMap.height()) * scale / kTileSize);
        seen.clip({0, 0, r.width(), r.height()});
        draw::frameRect(out, r.left + seen.left, r.top + seen.top, seen.width(), seen.height(), ega::kWhite);
    }

    void drawBar(const Context &ctx, Surface &out) const {
        draw::fillRect(out, 0, 0, out.w, kBarHeight, ega::kCyan);
        const std::string where =
            (isHub() ? "Hub" : std::to_string(_index + 1) + "/" + std::to_string(ctx.pack.levels.size())) +
            (unsaved(ctx) ? " * " : "  ");
        text::draw(out, 5, 5, text::fitted(where + level().title, buttonArea(0).left - 12), ega::kWhite);
        for (int i = 0; i < int(std::size(kButtons)); ++i) {
            const Rect r = buttonArea(i);
            const bool over = r.contains(_mouse);
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), over ? ega::kYellow : ega::kBlue);
            text::draw(out, r.left + 4, r.top + 4, kButtons[i], over ? ega::kBlack : ega::kWhite);
        }
    }

    void drawStatus(const Context &ctx, Surface &out) const {
        const int top = kMap.bottom;
        draw::fillRect(out, 0, top, out.w, kStatusHeight, ega::kGrey);
        std::string where;
        if (overCell()) {
            const Point c = cellAt(_mouse);
            const Thing t = level().thing(c.x, c.y);
            const Ground g = level().ground(c.x, c.y);
            where = std::to_string(c.x) + "," + std::to_string(c.y) + " ";
            if (isLinked(g))
                where += std::string(kLinkNames[size_t(level().linkColor(c.x, c.y))]) + " ";
            where += info(g).name;
            if (t.kind != ThingKind::kNone)
                where += std::string(", ") + (isLinked(t.kind) ? std::string(kLinkNames[t.linkColor]) + " " : "") +
                         info(t.kind).name;
        }
        text::draw(out, out.w - 5 - text::width(where), top + 3, where, ega::kBlack);
        const int room = out.w - 20 - text::width(where);
        std::string text = _message;
        uint8_t color = ega::kBlue;
        if (text.empty() && overCell()) {
            const Point c = cellAt(_mouse);
            if (level().ground(c.x, c.y) == Ground::kSign)
                text = "The sign says: " + level().signText(c.x, c.y);
            else if (level().ground(c.x, c.y) == Ground::kGemGate)
                text = "Gems the gate takes: " + std::to_string(level().gateGems(c.x, c.y));
            else if (level().ground(c.x, c.y) == Ground::kLever)
                text = "The lever's turn, among those of its colour: " + std::to_string(level().leverTurn(c.x, c.y));
            else if (const std::optional<size_t> to = ctx.pack.levelIn(level().door(c.x, c.y)))
                text = "The door leads to " + std::to_string(*to + 1) + ". " + ctx.pack.levels[*to].level.title;
        }
        if (text.empty() && !_problems.empty()) {
            text = _problems.front().text;
            if (_problems.size() > 1)
                text += " (and " + std::to_string(_problems.size() - 1) + " more: F4)";
            color = _problems.front().fatal ? ega::kRed : ega::kBrown;
        } else if (text.empty() && isHub()) {
            text = "The game's hub: every level has a door. F5 walks around in it.";
            color = ega::kGreen;
        } else if (text.empty() && _proof.solved) {
            text = "Can be beaten: its solution takes " + movesText(_proof.moves) + ", " + timeText(_proof.ticks) + ".";
            color = ega::kGreen;
        } else if (text.empty()) {
            text = "Not beaten yet: play it with F5, or let F8 look for a way.";
            color = ega::kDarkGrey;
        }
        text::draw(out, 5, top + 3, text::fitted(text, room), color);
    }

    Pack _saved; // the game as its files have it
    size_t _index;
    std::string _file; // the level's
    LevelEdit _edit;
    std::vector<Problem> _problems;
    bool _listing = false; // they're listed over the map
    bool _listOnTop = false;
    size_t _problem = 0; // the one picked in the list,
    size_t _place = 0;   // and which of its cells is shown
    Proof _proof;
    Breakage _breakage;
    // Each level as it last was when its solution beat it, by its file.
    std::map<std::string, Level> _worked;
    std::string _message;
    std::string _solution;     // from a test or a search, until the next update
    std::string _solutionNews; // what's said of it then
    Brush _brush;
    Brush _eraser;
    Direction _side = Direction::kUp; // of the cell a stroke started in, for a thin wall
    int _tab = 0;                     // of the palette's grounds
    Tool _tool = Tool::kDraw;
    std::optional<Level> _piece; // to be pasted
    Placing _placing;
    Level _placed{1, 1}; // the piece so placed
    Stroke _stroke = Stroke::kNone;
    Point _mouse{-1, -1};
    Point _from; // the cell a stroke started in, and the last it came to
    Point _last;
    bool _dragged = false; // since the stroke started
    Point _grab;           // the point of the level under the mouse, while the view is dragged
    Point _scroll;
    bool _grid = false;
};

} // namespace

std::unique_ptr<Screen> makeEditorScreen(const Context &ctx) {
    return std::make_unique<EditorScreen>(ctx);
}

} // namespace reluva::tilepuzzle
