// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The picture and the figures on it (docs/engines/agi/games/mumg/systems/figures.md):
// how they're drawn and shown, and what commands do with them. How they move
// is in motion.cpp.

#include "engines/agi/game/stage.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::agi {

namespace {

constexpr uint16_t kStill = kDrawn | kAnimated;
constexpr uint16_t kMoving = kStill | kUpdated;

constexpr int kNewRoomHorizon = 36;
constexpr int kLowestRow = kPictureHeight - 1;

// The row a figure with a fixed priority is drawn as if in: the first of
// that priority's (0x4cb9).
int rowOfDepth(uint8_t priority) {
    return (int(priority) - 5) * 12 + 48;
}

Rect placeOf(const Cel &cel, int x, int y) {
    return {x, y - cel.height + 1, x + cel.width, y + 1};
}

Rect around(const Rect &a, const Rect &b) {
    return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom)};
}

std::string named(const Figure &figure) {
    return "Figure " + std::to_string(figure.number);
}

} // namespace

void Stage::setFigures(size_t count) {
    _figures.assign(count, {});
    for (size_t i = 0; i < count; ++i)
        _figures[i].number = uint8_t(i);
}

Figure &Stage::figure(uint8_t number) {
    if (number < _figures.size())
        return _figures[number];
    _state.fail("There's no figure " + std::to_string(number) + ".");
    return _nobody;
}

void Stage::clear() {
    for (Figure &figure : _figures) {
        figure.flags = uint16_t((figure.flags & ~kStill) | kUpdated);
        figure.drawings = nullptr;
        figure.drawn = nullptr;
        figure.lastDrawn = nullptr;
        figure.stepTime = figure.stepsLeft = 1;
        figure.celTime = figure.celsLeft = 1;
        figure.stepSize = 1;
    }
    _horizon = kNewRoomHorizon;
    _block = {};
}

// 0x6741: while the picture is drawn again there are no figures on it.
void Stage::startRestoring(const std::vector<SavedFigure> &figures) {
    _figures.assign(figures.size(), {});
    for (size_t i = 0; i < figures.size(); ++i) {
        static_cast<SavedFigure &>(_figures[i]) = figures[i];
        _figures[i].number = uint8_t(i);
        if (_figures[i].has(kAnimated))
            _figures[i].flags &= uint16_t(~kDrawn);
    }
    _shown = false;
}

void Stage::finishRestoring(const std::vector<SavedFigure> &figures,
                            const std::function<std::shared_ptr<const View>(uint8_t)> &viewOf) {
    // How far a figure that follows the child goes out of its way is worked out anew.
    constexpr uint8_t kNotYet = 0xff;
    for (size_t i = 0; i < figures.size(); ++i) {
        Figure &figure = _figures[i];
        const uint16_t flags = figures[i].flags;
        if (const std::shared_ptr<const View> view = viewOf(figure.view))
            setView(figure, figure.view, view);
        if (!(flags & kAnimated))
            continue;
        if (flags & kDrawn) {
            draw(figure);
            if (figure.motion == Motion::kFollowPlayer)
                figure.told[2] = kNotYet;
            if (!(flags & kUpdated))
                setUpdated(figure, false);
        }
        figure.flags = flags;
    }
}

void Stage::enter(uint8_t edgeLeft) {
    Figure &player = figure(0);
    switch (edgeLeft) {
    case edge::kTop:
        player.y = kLowestRow;
        break;
    case edge::kRight:
        player.x = 0;
        break;
    case edge::kBottom:
        player.y = kNewRoomHorizon + 1;
        break;
    case edge::kLeft:
        player.x = kPictureWidth - player.width;
        break;
    default:
        break;
    }
}

std::vector<Figure *> Stage::inOrder(uint16_t flags) {
    std::vector<Figure *> found;
    for (Figure &figure : _figures)
        if ((figure.flags & kMoving) == flags)
            found.push_back(&figure);
    const auto row = [](const Figure *f) { return f->has(kFixedPriority) ? rowOfDepth(f->priority) : f->y; };
    std::stable_sort(found.begin(), found.end(), [&](const Figure *a, const Figure *b) { return row(a) < row(b); });
    return found;
}

void Stage::drawAll(Canvas &canvas, uint16_t flags) {
    for (const Figure *figure : inOrder(flags)) {
        if (!figure->drawn)
            continue;
        const bool seen = canvas.drawCel(*figure->drawn, figure->x, figure->y, figure->priority);
        if (isPlayer(*figure))
            _state.flags[flag::kUnseen] = !seen;
    }
}

void Stage::redraw() {
    _still = _picture;
    drawAll(_still, kStill);
    drawUpdated();
}

void Stage::drawUpdated() {
    _canvas = _still;
    drawAll(_canvas, kMoving);
}

void Stage::show(const Rect &part) {
    if (_shown)
        _screen.showPart(_canvas, part);
}

void Stage::show(Figure &figure) {
    if (!figure.drawn)
        return;
    Rect part = placeOf(*figure.drawn, figure.x, figure.y);
    if (figure.lastDrawn)
        part = around(part, placeOf(*figure.lastDrawn, figure.lastX, figure.lastY));
    show(part);
    figure.lastDrawn = figure.drawn;
}

// 0x488
void Stage::showSteps(uint16_t flags) {
    for (Figure *figure : inOrder(flags)) {
        show(*figure);
        if (figure->stepsLeft != figure->stepTime)
            continue;
        if (figure->x == figure->lastX && figure->y == figure->lastY) {
            figure->flags |= kStuck;
            continue;
        }
        figure->lastX = figure->x;
        figure->lastY = figure->y;
        figure->flags &= uint16_t(~kStuck);
    }
}

void Stage::drawPicture(const Picture &picture) {
    _picture.clear();
    _picture.draw(picture);
    _shown = false;
    redraw();
}

void Stage::showPicture() {
    _screen.showPicture(_canvas);
    _shown = true;
}

void Stage::addToPicture(const Cel &cel, int x, int y, uint8_t priority, uint8_t margin) {
    _picture.addToPicture(cel, x, y, priority, margin);
    redraw();
    show(placeOf(cel, x, y));
}

void Stage::animate(Figure &figure) {
    if (figure.has(kAnimated))
        return;
    figure.flags = kAnimated | kUpdated | kCycling;
    figure.motion = Motion::kNormal;
    figure.cycling = Cycling::kForward;
    figure.direction = 0;
}

void Stage::unanimateAll() {
    for (Figure &figure : _figures)
        figure.flags &= uint16_t(~kStill);
    redraw();
}

void Stage::draw(Figure &figure) {
    if (!figure.drawn)
        return _state.fail(named(figure) + " is drawn, but has no view.");
    if (figure.has(kDrawn))
        return;
    figure.flags |= kUpdated;
    findPlace(figure);
    figure.lastDrawn = figure.drawn;
    figure.lastX = figure.x;
    figure.lastY = figure.y;
    figure.flags |= kDrawn;
    drawUpdated();
    show(figure);
    figure.flags &= uint16_t(~kKeepsCel);
}

void Stage::erase(Figure &figure) {
    if (!figure.has(kDrawn))
        return;
    figure.flags &= uint16_t(~kDrawn);
    if (figure.has(kUpdated))
        drawUpdated();
    else
        redraw();
    show(figure);
}

void Stage::position(Figure &figure, int x, int y) {
    figure.x = figure.lastX = x;
    figure.y = figure.lastY = y;
}

void Stage::reposition(Figure &figure, int x, int y) {
    figure.x = x;
    figure.y = y;
    figure.flags |= kPlaced;
    findPlace(figure);
}

void Stage::setView(Figure &figure, uint8_t number, const std::shared_ptr<const View> &view) {
    figure.view = number;
    figure.drawings = view;
    setLoop(figure, figure.loop < view->loops.size() ? figure.loop : uint8_t(0));
}

void Stage::setLoop(Figure &figure, uint8_t loop) {
    if (!figure.drawings)
        return _state.fail(named(figure) + " is given a loop, but has no view.");
    if (loop >= figure.drawings->loops.size())
        return _state.fail(named(figure) + " is given loop " + std::to_string(loop) + ", which view " +
                           std::to_string(figure.view) + " hasn't.");
    figure.loop = loop;
    setCel(figure, figure.cel < figure.drawings->loops[loop].cels.size() ? figure.cel : uint8_t(0));
}

// 0x3cc9
void Stage::setCel(Figure &figure, uint8_t cel) {
    if (!figure.drawings)
        return _state.fail(named(figure) + " is given a cel, but has no view.");
    const auto &cels = figure.drawings->loops[figure.loop].cels;
    if (cel >= cels.size())
        return _state.fail(named(figure) + " is given cel " + std::to_string(cel) + ", which loop " +
                           std::to_string(figure.loop) + " of view " + std::to_string(figure.view) + " hasn't.");
    figure.cel = cel;
    figure.drawn = std::shared_ptr<const Cel>(figure.drawings, &cels[cel]);
    figure.width = figure.drawn->width;
    figure.height = figure.drawn->height;
    if (figure.x + figure.width > kPictureWidth) {
        figure.flags |= kPlaced;
        figure.x = kPictureWidth - figure.width;
    }
    if (figure.y - figure.height < -1) {
        figure.flags |= kPlaced;
        figure.y = figure.height - 1;
        if (figure.y <= _horizon && !figure.has(kIgnoresHorizon))
            figure.y = _horizon + 1;
    }
}

void Stage::setUpdated(Figure &figure, bool on) {
    if (figure.has(kUpdated) == on)
        return;
    figure.flags ^= kUpdated;
    redraw();
}

void Stage::forceUpdate() {
    redraw();
    showSteps(kStill);
    showSteps(kMoving);
}

void Stage::playLoop(Figure &figure, Cycling end, uint8_t doneFlag) {
    figure.cycling = end;
    figure.flags |= kKeepsCel | kCycling | kUpdated;
    figure.told[0] = doneFlag;
    _state.flags[doneFlag] = false;
}

uint8_t Stage::distance(const Figure &a, const Figure &b) const {
    constexpr int kMost = 254;
    constexpr uint8_t kNone = 255;
    if (!a.has(kDrawn) || !b.has(kDrawn))
        return kNone;
    const int across = std::abs((a.x + a.width / 2) - (b.x + b.width / 2));
    return uint8_t(std::min(std::abs(a.y - b.y) + across, kMost));
}

// 0x563
void Stage::step() {
    std::vector<Figure *> moving;
    for (Figure &figure : _figures)
        if (figure.has(kMoving))
            moving.push_back(&figure);
    if (moving.empty())
        return;
    for (Figure *figure : moving) {
        chooseLoop(*figure);
        if (figure->has(kCycling) && figure->celsLeft != 0 && --figure->celsLeft == 0) {
            nextCel(*figure);
            figure->celsLeft = figure->celTime;
        }
    }
    _canvas = _still;
    _state.variables[variable::kPlayerEdge] = edge::kNone;
    _state.variables[variable::kEdgeFigure] = 0;
    _state.variables[variable::kFigureEdge] = edge::kNone;
    for (Figure *figure : moving)
        move(*figure);
    drawUpdated();
    showSteps(kMoving);
}

void Stage::chooseLoop(Figure &figure) {
    // The loops of a figure that turns as it goes: right, left, down and
    // up, or the first two only (0x8d5 and 0x8df in agidata.ovl).
    constexpr uint8_t kSame = 4;
    constexpr std::array<uint8_t, 9> kTwoWays = {kSame, kSame, 0, 0, 0, kSame, 1, 1, 1};
    constexpr std::array<uint8_t, 9> kFourWays = {kSame, 3, 0, 0, 0, 2, 1, 1, 1};
    if (figure.has(kFixedLoop) || figure.stepsLeft != 1 || !figure.drawings)
        return;
    const size_t loops = figure.drawings->loops.size();
    uint8_t loop = kSame;
    if (loops == 2 || loops == 3)
        loop = kTwoWays[figure.direction];
    else if (loops == 4)
        loop = kFourWays[figure.direction];
    if (loop != kSame && loop != figure.loop)
        setLoop(figure, loop);
}

// 0x48b1
void Stage::nextCel(Figure &figure) {
    if (figure.has(kKeepsCel)) {
        figure.flags &= uint16_t(~kKeepsCel);
        return;
    }
    if (!figure.drawings)
        return;
    const int last = int(figure.drawings->loops[figure.loop].cels.size()) - 1;
    int cel = figure.cel;
    bool ended = false;
    switch (figure.cycling) {
    case Cycling::kForward:
        cel = cel < last ? cel + 1 : 0;
        break;
    case Cycling::kToLast:
        cel = std::min(cel + 1, last);
        ended = cel == last;
        break;
    case Cycling::kToFirst:
        cel = std::max(cel - 1, 0);
        ended = cel == 0;
        break;
    case Cycling::kBackward:
        cel = cel > 0 ? cel - 1 : last;
        break;
    }
    if (ended) {
        _state.flags[figure.told[0]] = true;
        figure.flags &= uint16_t(~kCycling);
        figure.direction = 0;
        figure.cycling = Cycling::kForward;
    }
    setCel(figure, uint8_t(cel));
}

} // namespace reluva::agi
