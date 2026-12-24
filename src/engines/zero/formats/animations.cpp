// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/animations.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

namespace {

constexpr size_t kAnimationSize = 16;
constexpr size_t kBoneSize = 48;
constexpr float kTurnScale = 1.0f / 2047;
constexpr uint8_t kHold = 0x80;
constexpr uint8_t kSet = 0x81;

// The blocks' tags, spelt backwards in the file.
constexpr uint32_t kAnimations = tag("MINA");
constexpr uint32_t kBones = tag("TNJA");
constexpr uint32_t kData = tag("TADA");

// One number over the frames: 16 bits, then a byte for each frame to add
// to it; or kHold and how many frames it stays, or kSet and 16 new bits.
bool readTrack(const UcfbChunk &data, size_t at, size_t frames, std::vector<int16_t> &out) {
    const auto next16 = [&] {
        const uint16_t v = at + 2 <= data.size ? readLE16(data.data + at) : 0;
        at += 2;
        return int16_t(v);
    };
    int16_t value = next16();
    out.assign(1, value);
    while (out.size() < frames) {
        if (at >= data.size)
            return false;
        const uint8_t b = data.data[at++];
        if (b == kHold) {
            if (at >= data.size)
                return false;
            const size_t held = data.data[at++];
            out.insert(out.end(), std::min(held, frames - out.size()), value);
            continue;
        }
        value = b == kSet ? next16() : int16_t(value + int8_t(b));
        out.push_back(value);
    }
    return at <= data.size;
}

// The blocks of a set, each a tag and a size with nothing between them. The
// last one's size is a multiple of 4 even where its last byte isn't there.
bool findBlock(const UcfbChunk &chunk, uint32_t wanted, UcfbChunk &out) {
    // A first block: its tag, a version, and the set's sizes.
    constexpr size_t kFirst = 24;
    for (size_t at = kFirst; at + 8 <= chunk.size;) {
        const size_t size = std::min<size_t>(chunk.u32(at + 4), chunk.size - at - 8);
        out = {chunk.u32(at), chunk.data + at + 8, size};
        if (out.tag == wanted)
            return true;
        at += 8 + size;
    }
    return false;
}

gfx::Mat4 toMatrix(std::array<float, 4> q, const gfx::Vec3 &move) {
    float length = 0;
    for (const float v : q)
        length += v * v;
    length = std::sqrt(length);
    if (length > 0)
        for (float &v : q)
            v /= length;
    const auto [x, y, z, w] = q;
    return {1 - 2 * (y * y + z * z),
            2 * (x * y + z * w),
            2 * (x * z - y * w),
            0,
            2 * (x * y - z * w),
            1 - 2 * (x * x + z * z),
            2 * (y * z + x * w),
            0,
            2 * (x * z + y * w),
            2 * (y * z - x * w),
            1 - 2 * (x * x + y * y),
            0,
            move[0],
            move[1],
            move[2],
            1};
}

} // namespace

uint32_t hashAnimationName(std::string_view name) {
    uint32_t crc = 0xffffffff;
    for (const char c : name) {
        crc ^= uint32_t(uint8_t(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c)) << 24;
        for (int bit = 0; bit < 8; ++bit)
            crc = crc << 1 ^ (crc & 0x80000000 ? 0x04c11db7 : 0);
    }
    return ~crc;
}

Error readAnimations(const UcfbChunk &chunk, AnimationSet &out) {
    out = {};
    UcfbChunk name;
    UcfbChunk binary;
    if (findChunk(chunk, tag("NAME"), name))
        out.name = name.text();
    UcfbChunk list;
    UcfbChunk bones;
    UcfbChunk data;
    if (!findChunk(chunk, tag("BIN_"), binary) || !findBlock(binary, kAnimations, list) ||
        !findBlock(binary, kBones, bones) || !findBlock(binary, kData, data))
        return Error::fail(out.name + ": not a set of animations");
    size_t bone = 0;
    for (size_t at = 0; at + kAnimationSize <= list.size; at += kAnimationSize) {
        Animation animation;
        animation.name = list.u32(at + 8);
        animation.frames = readLE16(list.data + at + 12);
        const size_t count = readLE16(list.data + at + 14);
        if (animation.frames == 0 || bone + count * kBoneSize > bones.size)
            return Error::fail(out.name + ": an animation without its bones");
        for (size_t i = 0; i < count; ++i, bone += kBoneSize) {
            BoneTrack track;
            track.bone = bones.u32(bone);
            track.turns.resize(animation.frames);
            track.moves.resize(animation.frames);
            const float scale = bones.f32(bone + 44);
            std::vector<int16_t> values;
            for (size_t part = 0; part < 7; ++part) {
                if (!readTrack(data, bones.u32(bone + 4 + part * 4), animation.frames, values))
                    return Error::fail(out.name + ": an animation cut short");
                for (size_t f = 0; f < animation.frames; ++f)
                    if (part < 4)
                        track.turns[f][part] = float(values[f]) * kTurnScale;
                    else
                        track.moves[f][part - 4] = bones.f32(bone + 32 + (part - 4) * 4) + float(values[f]) * scale;
            }
            animation.tracks.push_back(std::move(track));
        }
        out.animations.push_back(std::move(animation));
    }
    return Error::success();
}

size_t Animation::bonesIn(const Skeleton &skeleton) const {
    return size_t(std::count_if(skeleton.bones.begin(), skeleton.bones.end(), [&](const Bone &b) {
        const uint32_t hash = hashAnimationName(b.name);
        return std::any_of(tracks.begin(), tracks.end(), [&](const BoneTrack &t) { return t.bone == hash; });
    }));
}

std::vector<gfx::Mat4> Animation::locals(const Skeleton &skeleton, float frame) const {
    const float at = std::clamp(frame, 0.0f, float(frames - 1));
    const size_t first = size_t(at);
    const size_t second = std::min(first + 1, frames - 1);
    const float part = at - float(first);
    std::vector<gfx::Mat4> out;
    for (const Bone &bone : skeleton.bones) {
        const uint32_t hash = hashAnimationName(bone.name);
        const auto track =
            std::find_if(tracks.begin(), tracks.end(), [&](const BoneTrack &t) { return t.bone == hash; });
        if (track == tracks.end()) {
            out.push_back(bone.local);
            continue;
        }
        std::array<float, 4> turn = track->turns[first];
        const std::array<float, 4> &to = track->turns[second];
        // A turn and its negative are the same: take the nearer.
        float dot = 0;
        for (size_t i = 0; i < 4; ++i)
            dot += turn[i] * to[i];
        gfx::Vec3 move{};
        for (size_t i = 0; i < 4; ++i)
            turn[i] += ((dot < 0 ? -to[i] : to[i]) - turn[i]) * part;
        for (size_t i = 0; i < 3; ++i)
            move[i] = track->moves[first][i] + (track->moves[second][i] - track->moves[first][i]) * part;
        out.push_back(toMatrix(turn, move));
    }
    return out;
}

} // namespace reluva::zero
