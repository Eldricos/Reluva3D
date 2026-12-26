// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/road_picture.h"

#include "engines/testdrive/game/moment.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <ranges>
#include <string_view>
#include <tuple>

namespace reluva::testdrive {

namespace {

constexpr int kWidth = 320;
constexpr int kColumn = 8; // the original works in bytes of 8 pixels

// The colours that aren't in shapes, a plane each.
constexpr uint8_t kNoPlanes = 0;
constexpr uint8_t kShoulder = 1;
constexpr uint8_t kLand = 2;
constexpr uint8_t kSky = 4;
constexpr uint8_t kLineColor = kShoulder | kLand | kSky;

// The mirror's view, in the road's.
constexpr int kMirrorTop = 27;
constexpr Rect kMirrorView(RoadSight::kMirrorLeft, kMirrorTop, kWidth, kMirrorTop + 17);

// Things on the road, from the nearest slice.
constexpr int kLargest = 31;
constexpr int kSizeStep = 8; // to each of a shape's four sizes
constexpr std::array<int, 5> kCarSizeUntil = {5, 10, 14, 27, RoadSight::kSlices};
constexpr std::array<int, 3> kMirrorSizeUntil = {5, 14, RoadSight::kSlices};
constexpr int kLightsBlink = 8; // steps on, and as many off
constexpr int kNearestRow = 118;

// As a file has them: each kind of car's smallest first.
constexpr std::array<std::string_view, 5> kCarSizeNames = {"0", "4", "1", "2", "3"};

// How large something is drawn, of 32, by how wide the road is there.
int sizeAt(const RoadSight &ahead, int slice) {
    return std::min(ahead.halfWidth(slice) >> 4, kLargest);
}

// A thing behind is as large as one two slices further on is ahead, halved.
int mirrorSizeAt(const RoadSight &behind, int slice) {
    constexpr int kFurther = 2;
    return std::min(behind.halfWidth(slice + kFurther) >> 5, kLargest);
}

// Cars have five sizes of their own, the smallest 0.
size_t carSizeAt(int slice) {
    const auto until = std::ranges::upper_bound(kCarSizeUntil, slice);
    return size_t(kCarSizeUntil.end() - until) - 1;
}

size_t mirrorCarSizeAt(int slice) {
    const auto until = std::ranges::upper_bound(kMirrorSizeUntil, slice);
    return size_t(kMirrorSizeUntil.end() - until) - 1;
}

// Where the cliff hides what's drawn after it, as the edge of a byte of
// 8 pixels past where it starts.
int hiddenFrom(int cliff, int past) {
    return std::clamp((cliff + past) >> 3, 0, kWidth / kColumn) * kColumn;
}

/** Colours a row of the ground from left to right, as the original does: byte by byte, so it can start before 0. */
class RowPainter {
public:
    RowPainter(Canvas &canvas, int row, int from) : _canvas(canvas), _row(row), _least(from), _x(from) {}

    /** Up to `end`. Returns false once the row is full. */
    bool paintTo(int end, uint8_t color) {
        end = std::min(end, kWidth);
        // Where that's back by a byte or more, it stays where it is.
        if (end <= _least || (end - 1) >> 3 < _x >> 3)
            return true;
        _canvas.addRun(_x, _row, end - _x, color);
        _x = end;
        return _x < kWidth;
    }
    void goTo(int x) { _x = x; }

private:
    Canvas &_canvas;
    int _row;
    int _least;
    int _x;
};

// By 0x2dee and 0x3306. On the left of the road is the drop, or the ground
// inside a bend that goes out over it, and on the right the foot of the cliff.
void paintGround(Canvas &canvas, RoadSight &sight, int rows, int left, int down) {
    // The row where the bend is is doubled each time, in a byte (0x2df1): a
    // wreck draws the same view again and again.
    sight.bendRow = sight.bendRow * 2 & 0xff;
    for (int row = sight.horizon; row < rows; ++row) {
        const RoadEdges &edges = sight.rows[size_t(row)];
        RowPainter painter(canvas, row + down, left);
        uint8_t besideRoad = kSky;
        if (row * 2 > sight.bendRow && sight.bend < edges.outerLeft) {
            if (!painter.paintTo(sight.bend, kSky))
                continue;
            besideRoad = kLand;
        }
        if (!painter.paintTo(edges.outerLeft, besideRoad) || !painter.paintTo(edges.left, kShoulder) ||
            edges.right >= kWidth)
            continue;
        painter.goTo(edges.right);
        if (painter.paintTo(edges.outerRight, kShoulder))
            painter.paintTo(kWidth, kLand);
    }
}

// Where the police car is between the middle and the edge of its lane, of 16. In 16 bits without a sign.
int policeAt(const RoadSlice &slice, int across, bool isSmooth) {
    constexpr int kLane = 16;
    if (isSmooth)
        return (slice.edges.right + slice.centre) / 2 - across * (slice.edges.right - slice.centre) / kMomentLane;
    const int half = uint16_t(slice.edges.right + slice.centre) / 2;
    return half - uint16_t(across * (slice.edges.right - slice.centre)) / kLane;
}

bool isPoliceThere(const DrivingState &state) {
    return state.police != Police::kNone && state.police != Police::kAlerted;
}

} // namespace

RoadPicture::RoadPicture(const GameData &data, bool isSmooth)
    : _data(data), _isSmooth(isSmooth), _canvas(kWidth, kBottom + 1, kLineColor),
      _ahead(data.program, RoadSight::Way::kAhead), _behind(data.program, RoadSight::Way::kBehind) {
}

// By 0x4792, whose names are at DS:0xb16, 0xceb and 0xdb4.
Error RoadPicture::load(size_t car) {
    ShapeFinder finder(_data);
    const auto along = [&](const std::string &name) { return finder.find("XROADA.PES", name); };
    const auto letter = [](size_t i) { return std::string(1, char('a' + i)); };

    _cliff = {along("clfo"), along("clfa")};
    _mirrorCliff = {along("mcfo"), along("mcfa")};
    _ticket = along("tick");
    for (size_t i = 0; i < kSizes; ++i) {
        const std::string size = std::to_string(i);
        _poles[i] = {along("pol" + size), along("pal" + size)};
        _posts[i] = along("pst" + size);
        // Rocks of two kinds, weeds, and three kinds of crack.
        constexpr size_t kWeeds = 2;
        for (size_t kind = 0; kind < CliffMark::kKinds; ++kind)
            _cliffMarks[kind][i] = kind < kWeeds    ? along("rck" + letter(kind * kSizes + i))
                                   : kind == kWeeds ? along("wed" + size)
                                                    : along("lin" + letter((kind - kWeeds - 1) * kSizes + i));
        _obstacles[0][i] = along("rck" + letter(i));
        _obstacles[1][i] = along("oil" + size);
        _obstacles[2][i] = along("pot" + size);
        _obstacles[3][i] = along("gra" + size);
        // A bend to the right and one to the left, a winding road, the three
        // speed limits, and a gas station. The smallest are alike but for one.
        constexpr std::array<std::array<const char *, 2>, kSigns> kNames = {{{"rtn", "rta"},
                                                                             {"ltn", "rta"},
                                                                             {"twt", "twa"},
                                                                             {"sp3", "sa3"},
                                                                             {"sp5", "sa3"},
                                                                             {"sp6", "sa3"},
                                                                             {"gsn", "gsa"}}};
        constexpr size_t kWinding = 2;
        constexpr size_t kLimit = 3;
        for (size_t sign = 0; sign < kSigns; ++sign) {
            const auto &[shape, outline] = kNames[i == 0 && sign != kWinding ? kLimit : sign];
            const std::string number = std::to_string(i == 0 ? 0 : i + 1);
            _signs[sign][i] = {along(shape + number), along(outline + number)};
        }
    }

    // Those that come towards us, and as many that go our way: of each five kinds, the last two are alike.
    constexpr std::array<std::array<const char *, 2>, kCarKinds> kCarNames = {{{"rig", "rg"},
                                                                               {"rx7", "rx"},
                                                                               {"vnf", "vf"},
                                                                               {"sed", "sd"},
                                                                               {"sed", "sd"},
                                                                               {"trk", "tk"},
                                                                               {"x7r", "x7"},
                                                                               {"vnr", "vr"},
                                                                               {"sdr", "sr"},
                                                                               {"sdr", "sr"}}};
    for (size_t i = 0; i < kCarSizes; ++i) {
        const auto named = [&](const std::string &file, const std::string &shape, const std::string &outline,
                               std::string_view size) {
            return OutlinedShape{finder.find(file, shape + std::string(size)),
                                 finder.find(file, outline + std::string(size) + "m")};
        };
        for (size_t kind = 0; kind < kCarKinds; ++kind)
            _cars[kind][i] = named(kind < kCarKinds / 2 ? "XROADB.PES" : "XROADC.PES", kCarNames[kind][0],
                                   kCarNames[kind][1], kCarSizeNames[i]);
        constexpr std::array<std::string_view, kCarSizes> kFrontSizes = {"0", "1", "2", "2", "2"};
        _policeBehind[i] = named("XROADC.PES", "cop", "cp", kFrontSizes[i]);
        _policeAhead[i] = named("XROADC.PES", "cpr", "cr", kCarSizeNames[i]);
        _policeLights[i] = named("XROADC.PES", "clr", "cl", kCarSizeNames[i]);
    }
    _policeNearest = {finder.find("XROADC.PES", "copb"), finder.find("XROADC.PES", "copm")};
    _mirror = finder.find(_data.cars[car].name + ".PES", "mirr");
    return finder.error();
}

void RoadPicture::reset() {
    _ahead.reset();
    _behind.reset();
}

// By 0x465b.
void RoadPicture::sendPolice() {
    constexpr int kSentTo = 5;
    _policeSlice = kSentTo;
}

void RoadPicture::look(const DrivingState &state) {
    for (RoadSight *sight : {&_ahead, &_behind})
        if (_isSmooth)
            sight->lookBetween(state);
        else
            sight->look(state);
}

// Which slice a car is drawn at, by the original; the police by another
// rule than the rest. Between steps it's where it is, between that slice and
// the nearer one.
std::optional<RoadPicture::Spot> RoadPicture::spotAt(const RoadSight &sight, const DrivingState &state, Point place,
                                                     int n, bool isPolice) const {
    const bool isBehind = &sight == &_behind;
    const int away = isBehind ? state.place - place.x : place.x - state.place;
    if (!_isSmooth) {
        const int further = (state.into - place.y) * (isBehind != isPolice ? -1 : 1);
        if (!(away == n ? further <= 0 : away + 1 == n && further > 0))
            return {};
        const RoadSlice &road = sight.slices[size_t(n)];
        const bool isNearest = !isBehind && n == 1;
        return Spot{road, n, isNearest ? kNearestRow : road.row, isNearest};
    }
    constexpr int kStretch = Driving::kStretch;
    const int at = away * kStretch + (isBehind ? place.y : kStretch - place.y);
    if (at <= (n - 1) * kStretch || at > n * kStretch)
        return {};
    const int near = at - (isBehind ? state.into : kStretch - state.into); // from us
    Spot spot{sight.between(n, double(n * kStretch - at) / kStretch), 0, 0, !isBehind && n == 1};
    spot.size = std::clamp((near + kStretch / 2) / kStretch, 1, RoadSight::kSlices - 1);
    spot.row = spot.road.row;
    // The original has the nearest lower than the road is there.
    constexpr int kLower = 4;
    if (!isBehind && near < 2 * kStretch)
        spot.row += kLower * (2 * kStretch - near) / kStretch;
    return spot;
}

// By the loop's 0x1e25 to 0x1e44.
void RoadPicture::draw(const DrivingState &state) {
    look(state);
    drawView(state);
    drawMirror(state);
    drawFrame(state);
}

// By 0x392c.
void RoadPicture::drawCracks(const DrivingState &state, size_t moment) {
    if (moment == 0 && _isSmooth)
        look(state);
    if (moment == 0)
        drawView(state);
    _canvas.setWindow({0, kTop, kWidth, kBottom});
    for (const Line &crack : _data.program.cracks[moment])
        _canvas.drawLine(crack);
    drawMirror(state);
    drawFrame(state);
}

void RoadPicture::drawView(const DrivingState &state) {
    _canvas.setWindow({0, kTop, kWidth, kBottom});
    _canvas.fill(kNoPlanes);
    drawSky();
    drawGround();
    drawThings(state);
}

// By 0x2edc: the sky, and the cliff in front of it, by 16 pixels. The part
// that the mirror's glass covers is left out.
void RoadPicture::drawSky() {
    constexpr int kPast = 32;
    constexpr int kWord = 16;
    const int cliff = std::clamp((_ahead.cliff + kPast) >> 4, 0, kWidth / kWord) * kWord;
    for (int row = kTop; row < _ahead.horizon; ++row) {
        const int end = row >= kMirrorView.top && row <= kMirrorView.bottom ? kMirrorView.left : kWidth;
        const int sky = std::min(cliff, end);
        _canvas.addRun(0, row, sky, kSky);
        _canvas.addRun(sky, row, end - sky, kLand);
    }
}

void RoadPicture::drawGround() {
    paintGround(_canvas, _ahead, kBottom, 0, 0);
}

// Down to where a car is seen: to its wheels, or to the hill before it, whose row is `hill`.
int RoadPicture::bottomOf(const Spot &spot, int hill) {
    if (spot.isNearest)
        return kBottom;
    return spot.road.row < hill ? spot.row : hill;
}

// By 0x28c5.
void RoadPicture::drawThings(const DrivingState &state) {
    constexpr int kCliffPast = 32;
    constexpr int kMarksUntil = 16;
    constexpr int kCliffLowest = 117;
    _sprites.clear();
    int bottom = kBottom;
    int right = kWidth;
    int stretch = state.stretchCount;
    const auto isSeen = [&](int x) { return x >= 0 && x < right; };
    for (int n = 1; n < _ahead.end; ++n, ++stretch) {
        const RoadSlice &slice = _ahead.slices[size_t(n)];
        const int size = sizeAt(_ahead, n);
        const size_t step = size_t(size / kSizeStep);
        const auto add = [&](const OutlinedShape &what, Point at) {
            _sprites.push_back({what, nullptr, at, right, bottom});
        };
        const int hill = bottom;
        if (n == _ahead.cliffSlice)
            right = hiddenFrom(_ahead.cliff, kCliffPast);
        if (slice.row < bottom) {
            bottom = slice.row;
            // The line along the road's middle: four stretches on, four off.
            if ((stretch & 4) == 0 && isSeen(slice.centre))
                _canvas.addRun(slice.centre, slice.row, 1, kLineColor);
        }
        if (stretch % 16 == 0 && isSeen(slice.edges.outerLeft))
            add(_poles[step], {slice.edges.outerLeft, slice.row - size});

        const Rect window(0, kTop, kWidth, bottom);
        _canvas.setWindow(window);
        const CliffMark &mark = _data.program.cliffMarks[size_t(stretch) % _data.program.cliffMarks.size()];
        if (n < kMarksUntil && n <= _ahead.cliffSlice && mark.kind < CliffMark::kKinds && slice.edges.outerRight >= 0 &&
            slice.edges.outerRight < kWidth)
            _canvas.draw(*_cliffMarks[size_t(mark.kind)][step],
                         {slice.edges.outerRight, slice.row - size / 2 * mark.up}, Canvas::Way::kXor);

        // The object's top bit puts a sign on the other side of the road (0x2a5e).
        constexpr int kFirstSign = 2;
        constexpr int kOnLeft = 0x80;
        const size_t sign = size_t((slice.object & 0x3f) - kFirstSign);
        const int beside = slice.object & kOnLeft ? slice.edges.left : slice.edges.right;
        if (sign < kSigns && isSeen(beside)) {
            add(_signs[sign][step], {beside, slice.row - size});
            _sprites.back().post = _posts[step];
        }

        for (size_t i = 0; i < kCarKinds; ++i) {
            const RoadThing &car = state.things[i];
            const std::optional<Spot> spot = spotAt(_ahead, state, {car.place, car.into}, n, false);
            if (car.place == 0 || !spot)
                continue;
            const int lane = i < DrivingState::kSameWay ? spot->road.edges.left : spot->road.edges.right;
            const int x = (spot->road.centre + lane) >> 1;
            if (!isSeen(x))
                continue;
            add(_cars[size_t(car.kind) % kCarKinds][carSizeAt(spot->size)], {x, spot->row});
            _sprites.back().bottom = bottomOf(*spot, hill);
        }
        if (const std::optional<Spot> spot = spotAt(_ahead, state, {state.policePlace, state.policeInto}, n, true);
            spot && isPoliceThere(state))
            addPolice(state, *spot, {0, 0, right, bottomOf(*spot, hill)}, false);

        // One that's part of the way into its stretch is a car, moved there by mistake (Driving::dropFirstCar).
        const RoadThing &obstacle = state.things[DrivingState::kObstacle];
        if (obstacle.place - state.place == n && obstacle.into == 0 && obstacle.kind < int(kObstacles)) {
            const int quarter = uint16_t(slice.edges.right - slice.centre) / 4;
            const int x = slice.centre + quarter / 2 + quarter * obstacle.across;
            if (isSeen(x))
                _canvas.draw(*_obstacles[size_t(obstacle.kind)][step], {x, slice.row}, Canvas::Way::kOr);
        }
        if (n == _ahead.cliffSlice && _ahead.cliff >= 0 && _ahead.cliff < kWidth)
            add(_cliff, {_ahead.cliff, std::min(_ahead.cliffRow, kCliffLowest)});
    }
    if (_ahead.end == RoadSight::kSlices)
        drawCarsOnHorizon(state, right, bottom);
    drawSprites({0, kTop, kWidth, kBottom}, 0);
}

// By 0x2d00: when nothing hides the road, the nearest car that's too far to
// be on it is at its end, one from each lane.
void RoadPicture::drawCarsOnHorizon(const DrivingState &state, int right, int bottom) {
    const RoadSlice &furthest = _ahead.slices[size_t(_ahead.horizonSlice)];
    const int row = _ahead.slices.back().row;
    for (const auto &[first, count, edge] :
         {std::tuple{DrivingState::kOncoming, state.oncomingCars, furthest.edges.left},
          {DrivingState::kSameWay, state.sameWayCars, furthest.edges.right}})
        for (int i = count - 1; i >= 0; --i) {
            const RoadThing &car = state.things[first + size_t(i)];
            if (car.place - state.place < RoadSight::kSlices - 1)
                continue;
            const int x = (furthest.centre + edge) >> 1;
            if (x >= 0 && x < right)
                _sprites.push_back({_cars[size_t(car.kind) % kCarKinds][0], nullptr, {x, row}, right, bottom});
            break;
        }
}

// By 0x2b9e and 0x3200. While it's within a slice of where it last changed
// its size, it keeps that, so that it doesn't flicker between two.
void RoadPicture::addPolice(const DrivingState &state, const Spot &spot, const Rect &window, bool mirror) {
    const int x = policeAt(spot.road, state.policeAcross, _isSmooth);
    if (x > window.right)
        return;
    if (state.police == Police::kPassing || std::abs(_policeSlice - spot.size) > 1)
        _policeSlice = spot.size;
    const size_t size = mirror ? mirrorCarSizeAt(_policeSlice) : carSizeAt(_policeSlice);
    const Point at(x, spot.row);
    const auto add = [&](const OutlinedShape &what) {
        _sprites.push_back({what, nullptr, at, window.right, window.bottom});
    };
    if (!mirror && size == kCarSizes - 1)
        add(_policeNearest);
    if (state.time % (kLightsBlink * 2) < kLightsBlink)
        add(_policeLights[size]);
    add(mirror ? _policeBehind[size] : _policeAhead[size]);
}

// The furthest first, each within what the hills and the cliff leave of it.
// `down` is from a view's own rows to the window's.
void RoadPicture::drawSprites(const Rect &window, int down) {
    for (const Sprite &sprite : _sprites | std::views::reverse) {
        _canvas.setWindow({window.left, window.top, sprite.right, sprite.bottom + down});
        const Point at(sprite.at.x, sprite.at.y + down);
        _canvas.draw(*sprite.what.outline, at, Canvas::Way::kAnd);
        if (sprite.what.shape != nullptr)
            _canvas.draw(*sprite.what.shape, at, Canvas::Way::kOr);
        if (sprite.post != nullptr)
            _canvas.draw(*sprite.post, at, Canvas::Way::kOr);
    }
}

// By 0x33fb and 0x2f7a.
void RoadPicture::drawMirror(const DrivingState &state) {
    constexpr int kPast = 16;
    _canvas.setWindow(kMirrorView);
    _canvas.fill(kNoPlanes);
    const int cliff = std::max(hiddenFrom(_behind.cliff, kPast), kMirrorView.left);
    for (int row = 0; row < _behind.horizon; ++row) {
        _canvas.addRun(kMirrorView.left, row + kMirrorTop, cliff - kMirrorView.left, kSky);
        _canvas.addRun(cliff, row + kMirrorTop, kWidth - cliff, kLand);
    }
    paintGround(_canvas, _behind, kMirrorView.height(), kMirrorView.left, kMirrorTop);
    drawMirrorThings(state);
}

// The same as drawThings, with less to see: signs from behind, and none of
// what's on the cliff or the road's surface. What came towards us goes away,
// and what goes our way comes after us.
void RoadPicture::drawMirrorThings(const DrivingState &state) {
    constexpr int kCliffPast = 16;
    constexpr int kCliffLowest = 15;
    constexpr int kBehindUs = 2;
    _sprites.clear();
    int bottom = kMirrorView.height();
    int right = kWidth;
    int stretch = state.stretchCount - kBehindUs;
    const auto isSeen = [&](int x) { return x >= kMirrorView.left && x < right; };
    for (int n = 1; n < _behind.end; ++n, --stretch) {
        const RoadSlice &slice = _behind.slices[size_t(n)];
        const int size = mirrorSizeAt(_behind, n);
        const size_t step = size_t(size / kSizeStep);
        const auto add = [&](const OutlinedShape &what, Point at) {
            _sprites.push_back({what, nullptr, at, right, bottom});
        };
        const int hill = bottom;
        if (n == _behind.cliffSlice)
            right = hiddenFrom(_behind.cliff, kCliffPast);
        if (slice.row < bottom) {
            bottom = slice.row;
            if ((stretch & 4) == 0 && slice.centre >= kMirrorView.left && slice.centre <= right)
                _canvas.addRun(slice.centre, slice.row + kMirrorTop, 1, kLineColor);
        }
        if (stretch % 16 == 0 && isSeen(slice.edges.outerLeft))
            add(_poles[step], {slice.edges.outerLeft, slice.row - size});

        constexpr int kFirstSign = 2;
        constexpr int kOnLeft = 0x80;
        const size_t sign = size_t((slice.object & 0x3f) - kFirstSign);
        const int beside = slice.object & kOnLeft ? slice.edges.left : slice.edges.right;
        if (sign < kSigns && isSeen(beside)) {
            add({nullptr, _signs[0][step].outline}, {beside, slice.row - size});
            _sprites.back().post = _posts[step];
        }

        for (size_t i = 0; i < kCarKinds; ++i) {
            const RoadThing &car = state.things[i];
            const std::optional<Spot> spot = spotAt(_behind, state, {car.place, car.into}, n, false);
            if (car.place == 0 || !spot)
                continue;
            const bool wasOncoming = i < DrivingState::kSameWay;
            const int lane = wasOncoming ? spot->road.edges.left : spot->road.edges.right;
            const int x = (spot->road.centre + lane) >> 1;
            if (x < 0 || x >= right)
                continue;
            add(_cars[size_t(car.kind + (wasOncoming ? 5 : -5)) % kCarKinds][mirrorCarSizeAt(spot->size)],
                {x, spot->row});
            _sprites.back().bottom = bottomOf(*spot, hill);
        }
        if (const std::optional<Spot> spot = spotAt(_behind, state, {state.policePlace, state.policeInto}, n, true);
            spot && isPoliceThere(state))
            addPolice(state, *spot, {0, 0, right, bottomOf(*spot, hill)}, true);
        if (n == _behind.cliffSlice && _behind.cliff >= kMirrorView.left && _behind.cliff < kWidth)
            add(_mirrorCliff, {_behind.cliff, std::min(_behind.cliffRow, kCliffLowest)});
    }
    drawSprites(kMirrorView, kMirrorTop);
}

// By 0x349d: the mirror's frame, and what's said over the view.
void RoadPicture::drawFrame(const DrivingState &state) {
    constexpr int kTextRow = 80;
    constexpr uint8_t kTextColor = 3;
    _canvas.openWindow();
    _canvas.drawInPlace(*_mirror, Canvas::Way::kAnd);
    if (state.police == Police::kTicket && state.policeTimer == 0)
        _canvas.drawInPlace(*_ticket, Canvas::Way::kCopy);
    if (state.outcome != Outcome::kRoadEnd)
        return;
    const Program &program = _data.program;
    const std::string &text =
        state.stage + 1 < Program::kStages ? program.texts.toGasStation : program.texts.toDealership;
    _canvas.drawCentred(program, text, kTextRow, kTextColor, kNoPlanes);
}

} // namespace reluva::testdrive
