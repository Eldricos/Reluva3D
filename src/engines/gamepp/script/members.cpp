// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/script/members.h"

#include "engines/gamepp/formats/script_libraries.h"

#include <algorithm>
#include <bit>
#include <vector>

namespace reluva::gamepp {

namespace {

struct Row {
    uint32_t type;
    uint32_t member;
    ScriptMember is;
};
// As the types' own lists have them (from 0x5f3c00, 0x5f8370,
// 0x5fdb00 and 0x60a600 on; a unit's 0x58d150);
// the offsets are those the scripts' own lines give.
struct Range {
    uint32_t type;
    uint32_t first; ///< Members one after another,
    uint32_t last;
    uint32_t of;     ///< all of a type,
    uint32_t offset; ///< whose places are one after another too.
};
constexpr Range kRanges[] = {
    {kPosition, 0xa, 0xd, kAngle, 9},        {kPosition, 0xf, 0x12, kAngle, 13},  {kPosition, 0x14, 0x17, kAngle, 17},
    {kPosition, 0x19, 0x1c, kFloat, 21},     {kPosition, 0x1e, 0x21, kFloat, 25}, {kUnitMove, 2, 4, kFloat, 36},
    {kUnitMove, 6, 8, kFloat, 42},           {kUnitMove, 0xa, 0xc, kFloat, 45},   {kUnitMove, 0x1f, 0x37, kBool, 55},
    {kUnitMove, 0x3d, 0x4a, kInt, 80},       {kUnitMove, 0x51, 0x5a, kAngle, 94}, {kUnitMove, 0x65, 0x78, kFloat, 104},
    {kUnitMove, 0x83, 0x84, kObjectID, 124}, {kUnitMove, 0x97, 0x9f, kBool, 126},
};
constexpr Row kMembers[] = {
    {kVector, 1, {kFloat, 0}},
    {kVector, 2, {kFloat, 1}},
    {kVector, 3, {kFloat, 2}},
    {kPoint, 1, {kInt, 0}},
    {kPoint, 2, {kInt, 1}},
    {kSize, 1, {kInt, 0}},
    {kSize, 2, {kInt, 1}},
    {kTransformation, 1, {kMatrix, 0}},
    {kTransformation, 2, {kVector, 9}},
    {kTransformation, 5, {kVector, 0}},
    {kTransformation, 6, {kVector, 3}},
    {kTransformation, 7, {kVector, 6}},
    {kTransformation, 0x14, {kFloat, 9}},
    {kTransformation, 0x15, {kFloat, 10}},
    {kTransformation, 0x16, {kFloat, 11}},
    {kRect, 1, {kPoint, 0}},
    {kRect, 2, {kPoint, 2}},
    {kRect, 3, {kPoint, 0, true}},
    {kRect, 4, {kPoint, 0, true}},
    {kRect, 5, {kInt, 0}},
    {kRect, 6, {kInt, 1}},
    {kRect, 0xa, {kInt, 2}},
    {kRect, 0xb, {kInt, 3}},
    {kRect, 0x14, {kInt, 0, true}},
    {kRect, 0x15, {kInt, 0, true}},
    {kRect, 0x19, {kPoint, 0, true}},
    {kColor, 1, {kFloat, 0, true}},
    {kColor, 2, {kFloat, 0, true}},
    {kColor, 3, {kFloat, 0, true}},
    {kPosition, 1, {kVector, 0}},
    {kPosition, 2, {kVector, 3}},
    {kPosition, 3, {kVector, 6}},
    {kPosition, 0x28, {kFloat, 0}},
    {kPosition, 0x29, {kFloat, 1}},
    {kPosition, 0x2a, {kFloat, 2}},
    {kPosition, 0x2d, {kTransformation, 30}},
    {kPosition, 0x2e, {kMatrix, 30}},
    {kPosition, 0x2f, {kVector, 39}},
    {kSky, 1, {kFloat, 0}},
    {kSky, 5, {kFloat, 3}},
    {kSky, 0xa, {kFloat, 6}},
    {kSky, 0xf, {kColor, 9}},
    {kSky, 0x14, {kColor, 12}},
    {kSky, 0x19, {kInt, 15}},
    {kLand, 1, {kInt, 0}},
    {kUnitMove, 1, {kVector, 36}},
    {kUnitMove, 5, {kVector, 42}},
    {kUnitMove, 9, {kVector, 45}},
    {kUnitMove, 0xd, {kVector, 48}},
    {kUnitMove, 0x1d, {kVector, 51}},
};

// The Angles' constants, by their names (0x64a000).
constexpr int32_t kDegrees[] = {0, 30, 45, 60, 90, 120, 180, 270, 360, -120, -90, -60, -45, -30};

} // namespace

uint32_t wordsOf(uint32_t type) {
    switch (type) {
    case kString:
    case kPoint:
    case kSize:
        return 2;
    case kVector:
        return 3;
    case kRect:
        return 4;
    case kMatrix:
        return 9;
    case kTransformation:
        return 12;
    case kPosition:
        return 42;
    case kTemplateFlags:
    case kObjectList:
    case kUnitList:
        return 4;
    case kSky:
        return 25;
    case kWeather:
        return 32;
    case kMovement:
        return 42;
    case kUnitMove:
        return 184;
    case kTreeList:
        return 11;
    case kEmitter:
        return 17;
    default:
        return 1;
    }
}

std::optional<ScriptMember> memberOf(uint32_t type, uint32_t member) {
    if (!member)
        return ScriptMember{type, 0};
    if (type == kMatrix && member >= 0xa && member < 0xa + 9)
        return ScriptMember{kFloat, member - 0xa};
    for (const Range &r : kRanges)
        if (r.type == type && member >= r.first && member <= r.last)
            return ScriptMember{r.of, r.offset + member - r.first};
    const auto *it = std::find_if(std::begin(kMembers), std::end(kMembers),
                                  [&](const Row &r) { return r.type == type && r.member == member; });
    return it != std::end(kMembers) ? std::optional(it->is) : std::nullopt;
}

ScriptValue computeMember(uint32_t type, uint32_t member, std::span<const uint32_t> s) {
    ScriptValue out{};
    if (type == kRect && s.size() >= 4) {
        const uint32_t left = s[0];
        const uint32_t top = s[1];
        const uint32_t right = s[2];
        const uint32_t bottom = s[3];
        switch (member) {
        case 3:
            out = {right, top};
            break;
        case 4:
            out = {left, bottom};
            break;
        case 0x14:
            out[0] = right - left;
            break;
        case 0x15:
            out[0] = bottom - top;
            break;
        case 0x19:
            out = {uint32_t(int32_t(left + right) / 2), uint32_t(int32_t(top + bottom) / 2)};
            break;
        default:
            break;
        }
    } else if (type == kColor && !s.empty()) {
        const uint32_t channel = s[0] >> (member * 8) & 0xff;
        out[0] = std::bit_cast<uint32_t>(float(channel) * 100 / (member == 3 ? 255 : 127));
    }
    return out;
}

std::optional<ScriptValue> constantOf(uint32_t type, uint32_t which) {
    const uint32_t one = std::bit_cast<uint32_t>(1.0f);
    switch (type) {
    case kVector: {
        // Zero, ones, then a unit along each axis (0x605f98).
        const ScriptValue vectors[] = {{}, {one, one, one}, {one}, {0, one}, {0, 0, one}};
        return which < std::size(vectors) ? std::optional(vectors[which]) : std::nullopt;
    }
    case kMatrix:
    case kTransformation:
        if (which > 1)
            return std::nullopt;
        return which ? ScriptValue{one, 0, 0, 0, one, 0, 0, 0, one} : ScriptValue{};
    case kPoint:
    case kSize:
    case kRect:
        return which ? std::nullopt : std::optional(ScriptValue{});
    case kColor: {
        // Black, white, red, green, blue, yellow, cyan, magenta (0x8703f0 and
        // the like): red lowest, half bright, alpha at the top.
        constexpr uint32_t kColors[] = {0xff000000, 0xff7f7f7f, 0xff00007f, 0xff007f00,
                                        0xff7f0000, 0xff007f7f, 0xff7f7f00, 0xff7f007f};
        return which < std::size(kColors) ? std::optional(ScriptValue{kColors[which]}) : std::nullopt;
    }
    case kAngle:
        return which < std::size(kDegrees) ? std::optional(ScriptValue{uint32_t(kDegrees[which] * 65536 / 360)})
                                           : std::nullopt;
    default:
        return std::nullopt;
    }
}

} // namespace reluva::gamepp
