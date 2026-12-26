// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/automap.h"

#include "engines/jedi/world/view.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr Fixed kLeastScale = 0x666;
constexpr Fixed kMostScale = 0x200000;
// In a second.
constexpr Fixed kScroll = 60 * kOne;
// With each press of the data pad's buttons.
constexpr Fixed kShiftPixels = 20 * kOne;
constexpr Fixed kZoomStep = 0xcccc;

// The pixel that the map's middle is at (0x1bfbf).
constexpr int kMiddleX = 159;
constexpr int kMiddleY = 99;

// A wall's, in the first of its flags.
constexpr int kNeverShown = 0x400;
constexpr int kShownAsWall = 0x800;
constexpr int kShownAsLedge = 0x4000;
constexpr int kShownAsDoor = 0x8000;

constexpr uint8_t kWall = 0xa;
constexpr uint8_t kLedge = 0xc;
constexpr uint8_t kDoor = 0x13;
constexpr uint8_t kNoLedge = 0xd; // what's only shown by a cheat
constexpr uint8_t kMiddle = 6;
constexpr uint8_t kPlayerSize = 7;
constexpr uint8_t kPlayerWay = 8;

// An object's, by the first of these that it is.
constexpr std::pair<uint32_t, uint8_t> kThings[] = {{SceneObject::kShot, 6},
                                                    {SceneObject::kRemains, 0x30},
                                                    {SceneObject::kMineOnly, 1},
                                                    {SceneObject::kItem, 0x98},
                                                    {SceneObject::kScenery, 0x15}};
constexpr uint8_t kThing = 0x13;

// The least step in a floor that's a ledge.
constexpr Fixed kLeastStep = kOne / 4;
constexpr Fixed kWayLength = 4 * kOne;
// The smallest circle that's drawn for the player, in pixels.
constexpr Fixed kLeastRadius = kOne + kHalf;
// From one corner to the next of what's drawn for a circle: a 36th of it.
constexpr int kCorner = 0x1c7;

// Messages in TEXT.MSG.
constexpr int kAllLayers = 0x11;
constexpr int kOneLayer = 0x12;
constexpr int kLayerNames = 0x261;
constexpr int kLastLayerName = 0x26a;

} // namespace

void Automap::begin(const Mission &mission) {
    _isShown = false;
    _seen.clear();
    _leastLayer = _mostLayer = 0;
    for (const SceneSector &sector : mission.scene().sectors) {
        _seen.emplace_back(sector.walls.size());
        _leastLayer = std::min(_leastLayer, sector.layer);
        _mostLayer = std::max(_mostLayer, sector.layer);
    }
    goTo(mission);
    _playersLayer = _layer;
}

void Automap::goTo(const Mission &mission) {
    const Camera eyes = mission.camera();
    _layer = mission.scene().sectors[size_t(eyes.sector)].layer;
    _middle = {eyes.place.x, eyes.place.z};
}

// 0x12650
void Automap::toggle(const Mission &mission) {
    _isShown = !_isShown;
    if (_isShown) {
        _follows = true;
        goTo(mission);
    }
}

int Automap::changeLayer(int by) {
    _layer = std::clamp(_layer + by, _leastLayer, _mostLayer);
    return std::min(kLayerNames + _layer, kLastLayerName);
}

int Automap::toggleLayers() {
    _showsAll = !_showsAll;
    return _showsAll ? kAllLayers : kOneLayer;
}

// 0x127c2, 0x1c2b3
void Automap::run(const Mission &mission, const Controls &controls, const std::vector<WallPlace> &seen) {
    for (const WallPlace &wall : seen)
        _seen[size_t(wall.sector)][size_t(wall.wall)] = true;

    const SceneObject &player = mission.scene().objects[size_t(mission.state().object)];
    const int layer = mission.scene().sectors[size_t(player.sector)].layer;
    if (layer != _playersLayer)
        _layer = _playersLayer = layer;
    if (!_isShown)
        return;

    if (controls.isLoose)
        _follows = false;
    const auto atPace = [&](Fixed by, int runs) {
        return multiply((controls.run ? by << runs : by) >> (controls.slow ? 1 : 0), mission.seconds());
    };
    if (controls.zoomIn)
        _scale = std::min(add(_scale, atPace(_scale, 1)), kMostScale);
    if (controls.zoomOut)
        _scale = std::max(subtract(_scale, atPace(_scale, 1)), kLeastScale);
    if (controls.isLoose) {
        const Fixed by = atPace(kScroll, 2);
        if (controls.up)
            _middle.y = add(_middle.y, by);
        if (controls.down)
            _middle.y = subtract(_middle.y, by);
        if (controls.left)
            _middle.x = subtract(_middle.x, by);
        if (controls.right)
            _middle.x = add(_middle.x, by);
    }
    if (_follows) {
        const Camera eyes = mission.camera();
        _middle = {eyes.place.x, eyes.place.z};
        return;
    }
    // The map goes back to them once they move, from the next frame on.
    if (player.place.x != _playerAt.x || player.place.z != _playerAt.y)
        _follows = true;
    _playerAt = {player.place.x, player.place.z};
}

void Automap::shift(int right, int up) {
    const Fixed step = divide(kShiftPixels, _scale);
    _middle.x = add(_middle.x, right * step);
    _middle.y = add(_middle.y, up * step);
}

void Automap::zoom(bool in) {
    _scale = std::clamp(in ? divide(_scale, kZoomStep) : multiply(_scale, kZoomStep), kLeastScale, kMostScale);
}

Automap::Point Automap::onPaper(const Paper &paper, Point place) const {
    if (paper.scale == 1)
        return {(multiply(subtract(place.x, _middle.x), _scale) >> 16) + paper.middle.x,
                (multiply(subtract(place.y, _middle.y), -_scale) >> 16) + paper.middle.y};
    const Fine scale = toDouble(_scale) * paper.scale;
    return {wholePart(toDouble(subtract(place.x, _middle.x)) * scale) + paper.middle.x,
            wholePart(toDouble(subtract(place.y, _middle.y)) * -scale) + paper.middle.y};
}

// 0x1d093
Automap::Bounds Automap::shownPart(const Paper &paper) const {
    const auto far = [&paper](int pixels, Fixed scale) { return divide(fromWhole(pixels) / paper.scale, scale); };
    const Bounds &within = paper.within;
    return {{add(far(within.least.x - paper.middle.x, _scale), _middle.x),
             add(far(within.most.y - paper.cutRow, -_scale), _middle.y)},
            {add(far(within.most.x - paper.middle.x, _scale), _middle.x),
             add(far(within.least.y - paper.cutRow, -_scale), _middle.y)}};
}

// 0x1c943
uint8_t Automap::colorOf(const Mission &mission, const WallPlace &place) {
    const Scene &scene = mission.scene();
    const SceneSector &sector = scene.sectors[size_t(place.sector)];
    const SceneWall &wall = sector.walls[size_t(place.wall)];
    const int flags = wall.flags[0];
    if (flags & kNeverShown)
        return 0;
    if (flags & kShownAsLedge)
        return kLedge;
    if (flags & kShownAsDoor)
        return kDoor;
    if ((flags & kShownAsWall) || wall.next < 0)
        return kWall;
    if (mission.machinery().canMove(place.sector) || mission.machinery().canMove(wall.next))
        return kDoor;
    if (mission.state().cheats.map == Cheats::Map::kAllLines)
        return kNoLedge;
    const Fixed step = subtract(sector.floorHeight, scene.sectors[size_t(wall.next)].floorHeight);
    return std::abs(step) >= kLeastStep ? kLedge : 0;
}

// 0x1bfbf
void Automap::draw(const Mission &mission, const Frame &frame, Surface &screen) const {
    if (!_isShown)
        return;
    const int scale = frame.screen.scale;
    const Point middle{frame.screen.left() + kMiddleX * scale, kMiddleY * scale};
    drawOn({screen, {{frame.left(), frame.top()}, {frame.right(), frame.bottom()}}, middle, middle.y, scale}, mission);
}

// 0x1bff7
void Automap::drawAlone(const Mission &mission, Surface &picture) const {
    // The walls are cut a row off, and a pixel past the last ones.
    drawOn({picture, {{0, 0}, {picture.w, picture.h}}, {picture.w / 2, picture.h / 2}, picture.h / 2 - 1}, mission);
}

// 0x1c0cf
void Automap::drawOn(const Paper &paper, const Mission &mission) const {
    drawWalls(paper, mission);
    if (!_follows || _layer != _playersLayer)
        drawDot(paper, onPaper(paper, _middle), kMiddle);
    if (_layer == _playersLayer)
        drawPlayer(paper, mission);
}

void Automap::drawWalls(const Paper &paper, const Mission &mission) const {
    const Bounds part = shownPart(paper);
    const std::vector<SceneSector> &sectors = mission.scene().sectors;
    const bool showsMore = mission.state().cheats.map != Cheats::Map::kSeen;
    for (size_t i = 0; i < sectors.size(); ++i) {
        const SceneSector &sector = sectors[i];
        if (!_showsAll && sector.layer != _layer)
            continue;
        for (size_t w = 0; w < sector.walls.size(); ++w) {
            const uint8_t color = _seen[i][w] || showsMore ? colorOf(mission, {int(i), int(w)}) : uint8_t(0);
            if (color == 0)
                continue;
            const Level::Vertex &left = sector.vertices[size_t(sector.walls[w].left)];
            const Level::Vertex &right = sector.vertices[size_t(sector.walls[w].right)];
            Point a{left.x, left.z};
            Point b{right.x, right.z};
            if (cut(a, b, part, false))
                drawLine(paper, onPaper(paper, a), onPaper(paper, b), color);
        }
        if (!showsMore)
            continue;
        for (const int object : sector.objects)
            if (object >= 0)
                drawObject(paper, mission.scene().objects[size_t(object)]);
    }
}

// 0x1cb79, 0x1cd00
void Automap::drawObject(const Paper &paper, const SceneObject &object) const {
    if (object.isHidden || object.kind == SceneObject::Kind::kUnseen)
        return;
    uint8_t color = kThing;
    for (const auto &[type, itsColor] : kThings) {
        if (object.type & type) {
            color = itsColor;
            break;
        }
    }
    const Point at{object.place.x, object.place.z};
    if (object.kind != SceneObject::Kind::kSprite) {
        if (object.radius == 0)
            drawDot(paper, onPaper(paper, at), color);
        else
            drawCircle(paper, onPaper(paper, at), multiply(object.radius, _scale) * paper.scale, color);
        return;
    }
    // A triangle that points where it looks.
    const Point ahead{sine(object.yaw) * 2, cosine(object.yaw) * 2};
    const Point aside{sine(object.yaw + kQuarterTurn - 1) * 2, cosine(object.yaw + kQuarterTurn - 1) * 2};
    const Point base{subtract(at.x, ahead.x >> 2), subtract(at.y, ahead.y >> 2)};
    const Point tip = onPaper(paper, {add(base.x, ahead.x), add(base.y, ahead.y)});
    const Point right = onPaper(paper, {add(base.x, aside.x), add(base.y, aside.y)});
    const Point left = onPaper(paper, {subtract(base.x, aside.x), subtract(base.y, aside.y)});
    drawLine(paper, tip, right, color);
    drawLine(paper, tip, left, color);
    drawLine(paper, right, left, color);
}

// 0x1cf79
void Automap::drawPlayer(const Paper &paper, const Mission &mission) const {
    const SceneObject &player = mission.scene().objects[size_t(mission.state().object)];
    const Point at{player.place.x, player.place.z};
    const Point ahead{add(at.x, multiply(sine(player.yaw), kWayLength)),
                      add(at.y, multiply(cosine(player.yaw), kWayLength))};
    drawLine(paper, onPaper(paper, at), onPaper(paper, ahead), kPlayerWay);
    if (const Fixed radius = multiply(player.radius, _scale); radius >= kLeastRadius)
        drawCircle(paper, onPaper(paper, at), radius * paper.scale, kPlayerSize);
    drawDot(paper, onPaper(paper, at), kMiddle);
}

// Cuts a line to what's within bounds; false if that's nothing (0x1d1bc,
// 0x4f93c). A pixel's is within up to the next one.
bool Automap::cut(Point &a, Point &b, const Bounds &to, bool isWhole) {
    enum : unsigned { kLeast = 1, kMost = 2, kLeastRow = 4, kMostRow = 8 };
    const auto isPast = [isWhole](Fixed value, Fixed most) {
        return isWhole ? value >> 16 > most >> 16 : value > most;
    };
    const auto sidesOf = [&](const Point &p) {
        return (p.x < to.least.x         ? kLeast
                : isPast(p.x, to.most.x) ? kMost
                                         : 0U) |
               (p.y < to.least.y         ? kLeastRow
                : isPast(p.y, to.most.y) ? kMostRow
                                         : 0U);
    };
    unsigned ofA = sidesOf(a);
    unsigned ofB = sidesOf(b);
    const bool isUpright = a.x == b.x;
    const bool isLevel = a.y == b.y;
    while (ofA | ofB) {
        if (ofA & ofB)
            return false;
        const unsigned sides = ofA ? ofA : ofB;
        const Fixed dx = subtract(b.x, a.x);
        const Fixed dy = subtract(b.y, a.y);
        Point p;
        if (sides & (kLeastRow | kMostRow)) {
            p.y = sides & kLeastRow ? to.least.y : to.most.y;
            p.x = isUpright ? a.x : add(a.x, multiply(divide(dx, dy), subtract(p.y, a.y)));
        } else {
            p.x = sides & kMost ? to.most.x : to.least.x;
            p.y = isLevel ? a.y : add(a.y, multiply(divide(dy, dx), subtract(p.x, a.x)));
        }
        if (sides == ofA) {
            a = p;
            ofA = sidesOf(a);
        } else {
            b = p;
            ofB = sidesOf(b);
        }
    }
    return true;
}

// 0x4f690
void Automap::drawLine(const Paper &paper, Point a, Point b, uint8_t color) {
    const int right = std::min(paper.within.most.x, paper.picture.w - 1);
    const int bottom = std::min(paper.within.most.y, paper.picture.h - 1);
    const Bounds view{{0, fromWhole(paper.within.least.y)}, {fromWhole(right), fromWhole(bottom)}};
    a = {fromWhole(a.x), fromWhole(a.y)};
    b = {fromWhole(b.x), fromWhole(b.y)};
    if (!cut(a, b, view, true))
        return;
    int x = a.x >> 16;
    int y = a.y >> 16;
    const int toX = b.x >> 16;
    const int toY = b.y >> 16;
    const int stepX = toX > x ? 1 : -1;
    const int stepY = toY > y ? 1 : -1;
    const int width = std::abs(toX - x);
    const int height = std::abs(toY - y);
    int off = 0;
    drawLargeDot(paper, x, y, color);
    while (x != toX || y != toY) {
        const int ifAcross = off + height;
        const int ifDown = off - width;
        if (std::abs(ifAcross) < std::abs(ifDown)) {
            off = ifAcross;
            x += stepX;
        } else {
            off = ifDown;
            y += stepY;
        }
        drawLargeDot(paper, x, y, color);
    }
}

// 0x4fc68
void Automap::drawCircle(const Paper &paper, Point middle, Fixed radius, uint8_t color) {
    const auto corner = [&](int angle) {
        return Point{middle.x + toWhole(multiply(radius, cosine(angle))),
                     middle.y + toWhole(multiply(radius, sine(angle)))};
    };
    Point last = corner(0);
    for (int angle = kCorner; angle < kFullTurn; angle += kCorner) {
        const Point next = corner(angle);
        drawLine(paper, last, next, color);
        last = next;
    }
}

void Automap::drawDot(const Paper &paper, Point at, uint8_t color) {
    const Bounds &within = paper.within;
    if (at.x >= 0 && at.x < paper.picture.w && at.y >= within.least.y && at.y <= within.most.y &&
        at.y < paper.picture.h)
        drawLargeDot(paper, at.x, at.y, color);
}

void Automap::drawLargeDot(const Paper &paper, int x, int y, uint8_t color) {
    const int right = std::min(x + paper.scale, paper.picture.w);
    const int bottom = std::min({y + paper.scale, paper.within.most.y + 1, paper.picture.h});
    for (int row = y; row < bottom; ++row)
        std::fill(paper.picture.row(row) + x, paper.picture.row(row) + right, color);
}

} // namespace reluva::jedi
