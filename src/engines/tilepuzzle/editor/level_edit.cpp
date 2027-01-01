// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/level_edit.h"

#include "engines/tilepuzzle/editor/strokes.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

// The largest level is some 50 KB.
constexpr size_t kMostUndo = 200;

Rect between(Point a, Point b) {
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x) + 1, std::max(a.y, b.y) + 1};
}

} // namespace

void LevelEdit::begin() {
    _before = _now;
}

void LevelEdit::restart() {
    _now = _before;
}

void LevelEdit::commit() {
    if (_now == _before)
        return;
    _undo.push_back(std::move(_before));
    if (_undo.size() > kMostUndo)
        _undo.erase(_undo.begin());
    _redo.clear();
    _before = _now;
}

bool LevelEdit::undo() {
    if (_undo.empty())
        return false;
    const std::string solution = _now.level.solution;
    _redo.push_back(std::exchange(_now, std::move(_undo.back())));
    _undo.pop_back();
    _now.level.solution = solution;
    return true;
}

bool LevelEdit::redo() {
    if (_redo.empty())
        return false;
    const std::string solution = _now.level.solution;
    _undo.push_back(std::exchange(_now, std::move(_redo.back())));
    _redo.pop_back();
    _now.level.solution = solution;
    return true;
}

void LevelEdit::paint(int x, int y, const Brush &brush) {
    if (!_now.level.inside(x, y))
        return;
    if (!brush.isThing) {
        _now.level.setGround(x, y, brush.ground, brush.linkColor);
        if (isWall(brush.ground))
            _now.level.setThing(x, y, {});
        return;
    }
    if (brush.thing.kind == ThingKind::kPlayer)
        for (int v = 0; v < _now.level.height(); ++v)
            for (int u = 0; u < _now.level.width(); ++u)
                if (_now.level.thing(u, v).kind == ThingKind::kPlayer)
                    _now.level.setThing(u, v, {});
    _now.level.setThing(x, y, brush.thing);
    if (brush.thing.kind != ThingKind::kNone && isWall(_now.level.ground(x, y)))
        _now.level.setGround(x, y, Ground::kFloor);
}

void LevelEdit::line(Point from, Point to, const Brush &brush) {
    eachOnLine(from, to, [&](Point p) { paint(p.x, p.y, brush); });
}

void LevelEdit::rectangle(Point from, Point to, const Brush &brush) {
    const Rect r = between(from, to);
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            paint(x, y, brush);
}

void LevelEdit::outline(Point from, Point to, const Brush &brush) {
    const Rect r = between(from, to);
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            if (y == r.top || y == r.bottom - 1 || x == r.left || x == r.right - 1)
                paint(x, y, brush);
}

void LevelEdit::divide(Point from, Point to, Direction side, bool there) {
    const bool upright = stepX(side) != 0;
    const Rect r = between(from, upright ? Point{from.x, to.y} : Point{to.x, from.y});
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            // Nothing could pass the level's own edge.
            if (_now.level.inside(x, y) && _now.level.inside(x + stepX(side), y + stepY(side)))
                _now.level.setThinWall(x, y, side, there);
}

void LevelEdit::enclose(Point from, Point to) {
    const Rect r = between(from, to);
    const Point first{r.left, r.top};
    const Point last{r.right - 1, r.bottom - 1};
    divide(first, last, Direction::kUp, true);
    divide(first, last, Direction::kLeft, true);
    divide(last, first, Direction::kDown, true);
    divide(last, first, Direction::kRight, true);
}

void LevelEdit::fill(int x, int y, const Brush &brush) {
    if (!_now.level.inside(x, y))
        return;
    const Ground ground = _now.level.ground(x, y);
    const int linkColor = _now.level.linkColor(x, y);
    const Thing thing = _now.level.thing(x, y);
    std::vector<bool> seen(size_t(_now.level.width()) * size_t(_now.level.height()));
    std::vector<Point> open{{x, y}};
    while (!open.empty()) {
        const Point p = open.back();
        open.pop_back();
        if (!_now.level.inside(p.x, p.y))
            continue;
        const size_t i = size_t(p.y) * size_t(_now.level.width()) + size_t(p.x);
        if (seen[i] || _now.level.ground(p.x, p.y) != ground || _now.level.linkColor(p.x, p.y) != linkColor ||
            (brush.isThing && _now.level.thing(p.x, p.y) != thing))
            continue;
        seen[i] = true;
        for (Direction d : kDirections)
            if (!_now.level.hasThinWall(p.x, p.y, d))
                open.push_back({p.x + stepX(d), p.y + stepY(d)});
    }
    for (size_t i = 0; i < seen.size(); ++i)
        if (seen[i])
            paint(int(i % size_t(_now.level.width())), int(i / size_t(_now.level.width())), brush);
}

void LevelEdit::turn(int x, int y) {
    if (_now.level.inside(x, y))
        _now.level.setThing(x, y, turnedThing(_now.level.thing(x, y)));
}

void LevelEdit::setMessage(int x, int y, const std::string &message) {
    if (_now.level.inside(x, y))
        _now.level.setMessage(x, y, message);
}

void LevelEdit::setGateGems(int x, int y, int gems) {
    if (_now.level.inside(x, y))
        _now.level.setGateGems(x, y, gems);
}

void LevelEdit::setLeverTurn(int x, int y, int turn) {
    if (_now.level.inside(x, y))
        _now.level.setLeverTurn(x, y, turn);
}

void LevelEdit::setDoor(int x, int y, const std::string &file) {
    if (_now.level.inside(x, y))
        _now.level.setDoor(x, y, file);
}

std::optional<Level> LevelEdit::copy(Point from, Point to) const {
    Rect r = between(from, to);
    r.clip({0, 0, _now.level.width(), _now.level.height()});
    if (r.width() <= 0 || r.height() <= 0)
        return std::nullopt;
    Level piece(r.width(), r.height());
    for (int y = r.top; y < r.bottom; ++y)
        for (int x = r.left; x < r.right; ++x)
            piece.copyCell(x - r.left, y - r.top, _now.level, x, y);
    return piece;
}

void LevelEdit::paste(int x, int y, const Level &piece) {
    for (int v = 0; v < piece.height(); ++v)
        for (int u = 0; u < piece.width(); ++u) {
            if (!_now.level.inside(x + u, y + v))
                continue;
            const Thing thing = piece.thing(u, v);
            // Painted, so that the player it had goes when the piece has one.
            if (thing.kind == ThingKind::kPlayer)
                paint(x + u, y + v, {true, {}, thing});
            _now.level.copyCell(x + u, y + v, piece, u, v);
        }
}

void LevelEdit::resize(int width, int height) {
    const Level from = _now.level;
    const int w = std::clamp(width, kMinLevelSize, kMaxLevelSize);
    const int h = std::clamp(height, kMinLevelSize, kMaxLevelSize);
    const int lastX = from.width() - 1;
    const int lastY = from.height() - 1;
    const auto column = [&from, lastY](int x) {
        for (int y = 0; y <= lastY; ++y)
            if (!isWall(from.ground(x, y)))
                return false;
        return true;
    };
    const auto row = [&from, lastX](int y) {
        for (int x = 0; x <= lastX; ++x)
            if (!isWall(from.ground(x, y)))
                return false;
        return true;
    };
    // Where a cell comes from along one axis, or -1 for a new one: a wall at
    // the far edge stays at the edge.
    const auto source = [](int at, int size, int last, bool walled) {
        if (walled && at == size - 1)
            return last;
        return at < last + (walled ? 0 : 1) ? at : -1;
    };
    const bool walledRight = column(lastX);
    const bool walledBottom = row(lastY);
    _now.level.rearrange(w, h, 0, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int fromX = source(x, w, lastX, walledRight);
            const int fromY = source(y, h, lastY, walledBottom);
            if (fromX >= 0 && fromY >= 0) {
                _now.level.copyCell(x, y, from, fromX, fromY);
                continue;
            }
            Ground ground = Ground::kFloor;
            if (fromX < 0 && fromY >= 0 && row(fromY))
                ground = from.ground(lastX, fromY);
            else if (fromX >= 0 && fromY < 0 && column(fromX))
                ground = from.ground(fromX, lastY);
            _now.level.setGround(x, y, ground);
            _now.level.setThing(x, y, {});
        }
}

void LevelEdit::shift(Direction d) {
    const Level from = _now.level;
    const int w = from.width();
    const int h = from.height();
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            _now.level.copyCell((x + stepX(d) + w) % w, (y + stepY(d) + h) % h, from, x, y);
}

void LevelEdit::setDetails(const std::string &title, const std::string &hint, int gemsNeeded, int timeLimit, bool dark,
                           const MedalMoves &medals) {
    _now.level.title = title;
    _now.level.hint = hint;
    _now.level.gemsNeeded = gemsNeeded;
    _now.level.timeLimit = timeLimit;
    _now.level.dark = dark;
    _now.level.medals = medals;
}

} // namespace reluva::tilepuzzle
