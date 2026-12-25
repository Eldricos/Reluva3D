// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading a picture resource (docs/engines/agi/games/mumg/formats/picture.md).

#include "engines/agi/formats/picture.h"

#include <algorithm>
#include <optional>

namespace reluva::agi {

namespace {

constexpr uint8_t kFirstOp = 0xf0;
constexpr uint8_t kLastOp = 0xfa;
constexpr uint8_t kEnd = 0xff;

/** A picture's bytes; a step's data ends where the next byte is a step's own (0x65e9). */
class PictureReader {
public:
    explicit PictureReader(std::span<const uint8_t> data) : _data(data) {}

    size_t at() const { return _at; }
    std::optional<uint8_t> byte() {
        if (_at >= _data.size())
            return std::nullopt;
        return _data[_at++];
    }
    std::optional<uint8_t> dataByte() {
        if (_at >= _data.size() || _data[_at] >= kFirstOp)
            return std::nullopt;
        return _data[_at++];
    }
    std::optional<uint8_t> x() { return coordinate(kPictureWidth); }
    std::optional<uint8_t> y() { return coordinate(kPictureHeight); }
    std::optional<PicturePoint> point() {
        const auto px = x();
        const auto py = px ? y() : std::nullopt;
        if (!py)
            return std::nullopt;
        return PicturePoint{*px, *py};
    }

private:
    std::optional<uint8_t> coordinate(int size) {
        const auto value = dataByte();
        return value ? std::optional(uint8_t(std::min<int>(*value, size - 1))) : std::nullopt;
    }

    std::span<const uint8_t> _data;
    size_t _at = 0;
};

void readSteps(PictureReader &in, bool across, std::vector<PicturePoint> &points) {
    const auto first = in.point();
    if (!first)
        return;
    points.push_back(*first);
    for (;; across = !across) {
        PicturePoint next = points.back();
        const auto value = across ? in.x() : in.y();
        if (!value)
            return;
        (across ? next.x : next.y) = *value;
        points.push_back(next);
    }
}

// Moves a coordinate by a signed nibble. One that goes below 0 wraps round,
// and so ends at the far edge, as in the original (0x65a8).
uint8_t moved(uint8_t from, int nibble, int size) {
    const int distance = nibble & 7;
    return uint8_t(std::min<int>(uint8_t(nibble & 8 ? from - distance : from + distance), size - 1));
}

void readShortLines(PictureReader &in, std::vector<PicturePoint> &points) {
    const auto first = in.point();
    if (!first)
        return;
    points.push_back(*first);
    while (const auto move = in.dataByte()) {
        const PicturePoint last = points.back();
        points.push_back({moved(last.x, *move >> 4, kPictureWidth), moved(last.y, *move & 0xf, kPictureHeight)});
    }
}

void readPoints(PictureReader &in, bool textured, PictureStep &step) {
    for (;;) {
        const auto texture = textured ? in.dataByte() : std::nullopt;
        if (textured && !texture)
            return;
        const auto point = in.point();
        if (!point)
            return;
        step.points.push_back(*point);
        if (texture)
            step.textures.push_back(*texture);
    }
}

} // namespace

Error parsePicture(std::span<const uint8_t> resource, Picture &out) {
    out = {};
    PictureReader in(resource);
    uint8_t pen = 0;
    while (const auto next = in.byte()) {
        if (*next == kEnd) {
            out.size = in.at();
            return Error::success();
        }
        // Anything else that isn't a step's byte is passed over (0x63a3).
        if (*next < kFirstOp || *next > kLastOp)
            continue;
        PictureStep step;
        step.op = PictureOp(*next);
        switch (step.op) {
        case PictureOp::kColour:
        case PictureOp::kPriority:
        case PictureOp::kPen:
            step.value = in.byte().value_or(0);
            if (step.op == PictureOp::kPen)
                pen = step.value;
            break;
        case PictureOp::kNoColour:
        case PictureOp::kNoPriority:
            break;
        case PictureOp::kStepsDown:
        case PictureOp::kStepsAcross:
            readSteps(in, step.op == PictureOp::kStepsAcross, step.points);
            break;
        case PictureOp::kShortLines:
            readShortLines(in, step.points);
            break;
        case PictureOp::kLines:
        case PictureOp::kFill:
            readPoints(in, false, step);
            break;
        case PictureOp::kPlot:
            readPoints(in, pen & kTexturedPen, step);
            break;
        }
        out.steps.push_back(std::move(step));
    }
    return Error::fail("the picture has no end mark");
}

} // namespace reluva::agi
