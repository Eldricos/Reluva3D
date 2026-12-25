// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Drawing pictures and cels (docs/engines/agi/games/mumg/systems/drawing.md).

#include "engines/agi/graphics/canvas.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

namespace reluva::agi {

namespace {

constexpr uint8_t kWhite = 15;
constexpr uint8_t kBlankPriority = 4;

constexpr uint8_t kSquarePen = 0x10;
constexpr uint8_t kPenSize = 0x07;

// How many pixels each row of a round pen is short of its width, at both
// ends: its upper half and its middle row, by size (0x160f in agidata.ovl).
constexpr std::array<std::array<uint8_t, 8>, 8> kRoundPens = {{
    {0},
    {0, 0},
    {1, 0, 0},
    {1, 1, 0, 0},
    {2, 1, 0, 0, 0},
    {2, 1, 1, 1, 0, 0},
    {2, 1, 1, 1, 0, 0, 0},
    {3, 2, 1, 1, 1, 0, 0, 0},
}};

} // namespace

/** Draws a picture's steps on a canvas: what it draws in, and with what pen, changes from step to step. */
class PictureArtist {
public:
    explicit PictureArtist(Canvas &canvas) : _pixels(canvas._pixels) {}

    void draw(const PictureStep &step) {
        const auto &points = step.points;
        switch (step.op) {
        case PictureOp::kColour:
            _inColour = true;
            _colour = step.value & 0xf;
            break;
        case PictureOp::kNoColour:
            _inColour = false;
            break;
        case PictureOp::kPriority:
            _inPriority = true;
            _priority = step.value & 0xf;
            break;
        case PictureOp::kNoPriority:
            _inPriority = false;
            break;
        case PictureOp::kStepsDown:
        case PictureOp::kStepsAcross:
        case PictureOp::kLines:
        case PictureOp::kShortLines:
            drawLines(points);
            break;
        case PictureOp::kFill:
            for (const PicturePoint &point : points)
                fill(point);
            break;
        case PictureOp::kPen:
            _pen = step.value;
            break;
        case PictureOp::kPlot:
            for (size_t i = 0; i < points.size(); ++i)
                plot(points[i], i < step.textures.size() ? step.textures[i] : uint8_t(0));
            break;
        }
    }

private:
    void dot(size_t offset) {
        if (offset >= _pixels.size())
            return;
        uint8_t &pixel = _pixels[offset];
        if (_inColour)
            pixel = uint8_t((pixel & 0xf0) | _colour);
        if (_inPriority)
            pixel = uint8_t((pixel & 0x0f) | _priority << 4);
    }
    void dot(int x, int y) { dot(Canvas::at(x, y)); }

    void drawLines(const std::vector<PicturePoint> &points) {
        if (points.empty())
            return;
        PicturePoint at = points[0];
        dot(at.x, at.y);
        for (size_t i = 1; i < points.size(); ++i)
            at = line(at, points[i]);
    }

    // One pixel for each step of the longer way (0x6606). The sums are kept
    // in a byte: on a line over 128 long they can wrap round, and then it
    // ends short of where it was to go. The next one starts from there.
    PicturePoint line(PicturePoint from, PicturePoint to) {
        const auto across = uint8_t(std::abs(to.x - from.x));
        const auto down = uint8_t(std::abs(to.y - from.y));
        PicturePoint at = from;
        const uint8_t length = std::max(across, down);
        uint8_t sumX = across < down ? length / 2 : 0;
        uint8_t sumY = across < down ? 0 : length / 2;
        const auto advance = [length](uint8_t &sum, uint8_t by) {
            sum = uint8_t(sum + by);
            if (sum < length)
                return false;
            sum = uint8_t(sum - length);
            return true;
        };
        for (int i = 0; i < length; ++i) {
            if (advance(sumY, down))
                at.y = uint8_t(to.y < from.y ? at.y - 1 : at.y + 1);
            if (advance(sumX, across))
                at.x = uint8_t(to.x < from.x ? at.x - 1 : at.x + 1);
            dot(at.x, at.y);
        }
        return at;
    }

    /** Whether a fill goes over a pixel: over white, or over the blank priority when only that is drawn. */
    bool canFill(size_t offset) const {
        return _inColour ? (_pixels[offset] & 0xf) == kWhite : _pixels[offset] >> 4 == kBlankPriority;
    }

    // Every pixel that can be filled and is reached from the first by going
    // across and down (0x5271).
    void fill(PicturePoint from) {
        if (!_inColour && !_inPriority)
            return;
        if (_inColour ? _colour == kWhite : _priority == kBlankPriority)
            return;
        std::vector<PicturePoint> left = {from};
        while (!left.empty()) {
            const PicturePoint point = left.back();
            left.pop_back();
            const size_t offset = Canvas::at(point.x, point.y);
            if (!canFill(offset))
                continue;
            dot(offset);
            if (point.x > 0)
                left.push_back({uint8_t(point.x - 1), point.y});
            if (point.x < kPictureWidth - 1)
                left.push_back({uint8_t(point.x + 1), point.y});
            if (point.y > 0)
                left.push_back({point.x, uint8_t(point.y - 1)});
            if (point.y < kPictureHeight - 1)
                left.push_back({point.x, uint8_t(point.y + 1)});
        }
    }

    // A mark is `size` + 1 pixels wide and twice `size` + 1 high, moved to
    // be inside the picture (0x644f). At the right edge it's still a pixel
    // over, which is the next row's first.
    void plot(PicturePoint point, uint8_t texture) {
        const int size = _pen & kPenSize;
        const int left = std::clamp(point.x * 2 - size, 0, (kPictureWidth - size) * 2) / 2;
        const int top = std::clamp(point.y - size, 0, kPictureHeight - 1 - size * 2);
        uint8_t pattern = texture | 1;
        for (int row = 0; row <= size * 2; ++row) {
            const size_t half = size_t(std::min(row, size * 2 - row));
            const int inset = _pen & kSquarePen ? 0 : kRoundPens[size_t(size)][half];
            for (int column = 0; column <= size; ++column) {
                if (column < inset || column > size - inset)
                    continue;
                if (!(_pen & kTexturedPen) || nextOfTexture(pattern))
                    dot(left + column, top + row);
            }
        }
    }

    /** Moves a texture on by a pixel; whether that one is marked. */
    static bool nextOfTexture(uint8_t &pattern) {
        const bool carry = pattern & 1;
        pattern = uint8_t(pattern >> 1 ^ (carry ? 0xb8 : 0));
        return (pattern & 3) == 2;
    }

    std::vector<uint8_t> &_pixels;
    bool _inColour = false;
    bool _inPriority = false;
    uint8_t _colour = 0;
    uint8_t _priority = 0;
    uint8_t _pen = 0;
};

Canvas::Canvas() {
    clear();
}

void Canvas::clear() {
    _pixels.assign(size_t(kPictureWidth) * kPictureHeight, uint8_t(kBlankPriority << 4 | kWhite));
}

void Canvas::draw(const Picture &picture) {
    PictureArtist artist(*this);
    for (const PictureStep &step : picture.steps)
        artist.draw(step);
}

uint8_t Canvas::depthOfRow(int y) {
    // 48 rows of the lowest, then 12 of each (0x55c6).
    y = std::min(y, kPictureHeight - 1);
    return uint8_t(y < 48 ? kBlankPriority : kBlankPriority + 1 + (y - 48) / 12);
}

void Canvas::setPriority(int x, int y, uint8_t priority) {
    if (x < 0 || x >= kPictureWidth || y < 0 || y >= kPictureHeight)
        return;
    uint8_t &pixel = _pixels[at(x, y)];
    pixel = uint8_t((pixel & 0xf) | priority << 4);
}

uint8_t Canvas::depthAt(int x, int y) const {
    uint8_t found = priority(x, y);
    if (found >= kFirstDepth)
        return found;
    while (++y < kPictureHeight) {
        found = priority(x, y);
        if (found >= kFirstDepth)
            return found;
    }
    // Nothing but marks, down to the last row (0x117 in ibm_objs.ovl).
    return 0;
}

bool Canvas::drawCel(const Cel &cel, int x, int y, uint8_t priority) {
    bool seen = false;
    const int top = y - cel.height + 1;
    for (int row = std::max(0, -top); row < cel.height && top + row < kPictureHeight; ++row) {
        for (int column = std::max(0, -x); column < cel.width && x + column < kPictureWidth; ++column) {
            const uint8_t colour = cel.pixels[size_t(row) * size_t(cel.width) + size_t(column)];
            const int px = x + column;
            const int py = top + row;
            if (colour == cel.transparent || depthAt(px, py) > priority)
                continue;
            // The marks on the ground stay, under what's drawn over them.
            uint8_t &pixel = _pixels[at(px, py)];
            const uint8_t under = pixel >> 4;
            pixel = uint8_t((under < kFirstDepth ? under : priority) << 4 | colour);
            seen = true;
        }
    }
    return seen;
}

void Canvas::addToPicture(const Cel &cel, int x, int y, uint8_t priority, uint8_t margin) {
    const uint8_t depth = depthOfRow(y);
    drawCel(cel, x, y, priority ? priority : depth);
    if (margin > 3)
        return;
    // An outline of the cel's width, and as high as the cel or the rows of
    // its feet's depth, whichever is less (0x5724).
    int height = 1;
    while (height < cel.height && y - height >= 0 && depthOfRow(y - height) == depth)
        ++height;
    const int right = x + cel.width - 1;
    const int top = y - height + 1;
    for (int px = x; px <= right; ++px) {
        setPriority(px, y, margin);
        setPriority(px, top, margin);
    }
    for (int py = top; py <= y; ++py) {
        setPriority(x, py, margin);
        setPriority(right, py, margin);
    }
}

} // namespace reluva::agi
