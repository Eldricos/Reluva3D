// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/score.h"

#include "engines/director/formats/chunk_reader.h"

#include <algorithm>

namespace reluva::director {

namespace {

constexpr int kSpecialChannels = 6;
constexpr uint16_t kRecordSize = 24;
constexpr uint8_t kStretched = 0x80;
constexpr uint8_t kMixed = 0x10; // in the byte after a sprite's blend

MemberRef readMember(ChunkReader &reader) {
    MemberRef found;
    found.cast = reader.s16();
    found.member = reader.s16();
    return found;
}

Sprite readSprite(std::span<const uint8_t> record) {
    ChunkReader reader(record);
    Sprite sprite;
    sprite.kind = reader.byte();
    const uint8_t look = reader.byte();
    sprite.ink = look & 0x3f;
    sprite.stretched = look & kStretched; // (0x403a07)
    sprite.foreground = reader.byte();
    sprite.background = reader.byte();
    sprite.what = readMember(reader);
    sprite.attached = reader.u32();
    sprite.y = reader.s16();
    sprite.x = reader.s16();
    sprite.height = reader.s16();
    sprite.width = reader.s16();
    reader.skip(1);
    sprite.blend = reader.byte();
    sprite.mixed = reader.byte() & kMixed; // as the player tests it (0x401fb8)
    return sprite;
}

/** The tempo's record: what it is, or whose cue point to wait for, is in `kind` (0x4bec29). */
void readTempo(int number, int kind, Frame &frame) {
    constexpr int kFramesASecond = -10;
    constexpr int kSeconds = -9;
    constexpr int kClick = -8;
    if (kind == kFramesASecond)
        frame.tempo = number;
    else if (kind == kSeconds)
        frame.wait = {Wait::For::kSeconds, number, 0, 0};
    else if (kind == kClick)
        frame.wait = {Wait::For::kClick, 0, 0, 0};
    else if (kind != 0)
        frame.wait = {Wait::For::kCuePoint, 0, kind, number};
}

/** The frame whose channels' records are in `table`. */
Frame readFrame(std::span<const uint8_t> table) {
    const auto special = [&](size_t channel) { return ChunkReader(table.subspan(channel * kRecordSize, kRecordSize)); };
    Frame frame;
    ChunkReader script = special(0);
    frame.script = readMember(script);
    frame.scriptAttached = script.u32();
    ChunkReader tempo = special(1);
    tempo.skip(4); // its span
    const int number = tempo.s16();
    readTempo(number, int8_t(tempo.byte()), frame);
    ChunkReader transition = special(2);
    frame.transition = readMember(transition);
    for (size_t i = 0; i < 2; ++i) {
        ChunkReader sound = special(3 + i);
        frame.sounds[1 - i] = readMember(sound);
    }
    ChunkReader palette = special(5);
    frame.palette = readMember(palette);
    for (size_t at = size_t{kSpecialChannels} * kRecordSize; at < table.size(); at += kRecordSize)
        frame.sprites.push_back(readSprite(table.subspan(at, kRecordSize)));
    return frame;
}

} // namespace

std::string describe(const Wait &wait) {
    switch (wait.what) {
    case Wait::For::kNothing:
        break;
    case Wait::For::kSeconds:
        return std::to_string(wait.seconds) + " seconds";
    case Wait::For::kClick:
        return "a click or a key";
    case Wait::For::kCuePoint: {
        const std::string cue = wait.cue == kNextCue  ? "the next cue point"
                                : wait.cue == kEndCue ? "the end"
                                                      : "cue point " + std::to_string(wait.cue);
        return cue + (wait.channel < 0 ? " of sound " + std::to_string(-wait.channel)
                                       : " in channel " + std::to_string(wait.channel));
    }
    }
    return {};
}

Error Score::read(std::span<const uint8_t> data) {
    _frames.clear();
    _spans.clear();
    ChunkReader reader(data);
    const uint32_t size = reader.u32();
    reader.seek(12);
    const uint32_t count = reader.u32();
    const uint32_t room = reader.u32();
    reader.skip(4);
    if (reader.failed() || size > data.size() || count == 0 || count >= room || uint64_t(room) * 4 > reader.left())
        return Error::fail("has a damaged score");
    std::vector<uint32_t> starts(count + 1);
    for (uint32_t &start : starts)
        start = reader.u32();
    reader.skip((size_t(room) - starts.size()) * 4);
    const std::span<const uint8_t> pieces = data.subspan(reader.at());
    std::vector<std::span<const uint8_t>> items;
    for (size_t i = 0; i < count; ++i) {
        if (starts[i] > starts[i + 1] || starts[i + 1] > pieces.size())
            return Error::fail("has a damaged score");
        items.push_back(pieces.subspan(starts[i], starts[i + 1] - starts[i]));
    }
    if (Error err = readFrames(items[0]))
        return err;
    return readSpans(items);
}

Error Score::readFrames(std::span<const uint8_t> data) {
    ChunkReader reader(data);
    const uint32_t end = reader.u32();
    const uint32_t start = reader.u32();
    reader.skip(6);
    const uint16_t recordSize = reader.u16();
    const uint16_t channels = reader.u16();
    if (reader.failed() || end > data.size() || start > end)
        return Error::fail("has a damaged score");
    if (recordSize != kRecordSize)
        return Error::fail("has a score of another version of Director");
    std::vector<uint8_t> table(size_t(channels + kSpecialChannels) * kRecordSize);
    reader = ChunkReader(data.first(end));
    reader.seek(start);
    while (reader.left() > 0) {
        const size_t begins = reader.at();
        const size_t size = reader.u16();
        if (reader.failed() || size < 2 || size - 2 > reader.left())
            return Error::fail("has a damaged frame, number " + std::to_string(_frames.size() + 1));
        while (reader.at() < begins + size) {
            const size_t length = reader.u16();
            const size_t to = reader.u16();
            const std::span<const uint8_t> bytes = reader.bytes(length);
            if (reader.failed() || reader.at() > begins + size || to + length > table.size())
                return Error::fail("has a damaged frame, number " + std::to_string(_frames.size() + 1));
            std::copy(bytes.begin(), bytes.end(), table.begin() + ptrdiff_t(to));
        }
        _frames.push_back(readFrame(table));
    }
    return Error::success();
}

Error Score::readSpans(const std::vector<std::span<const uint8_t>> &items) {
    if (items.size() < 2 || items[1].empty())
        return Error::success();
    ChunkReader list(items[1]);
    for (uint32_t left = list.u32(); left > 0; --left) {
        const uint32_t number = list.u32();
        if (list.failed() || number >= items.size())
            return Error::fail("has a damaged list of sprites");
        ChunkReader reader(items[number]);
        Span span;
        span.first = reader.s32();
        span.last = reader.s32();
        reader.skip(8);
        span.channel = reader.s32();
        if (reader.failed())
            return Error::fail("has a damaged list of sprites");
        ChunkReader behaviors(number + 1 < items.size() ? items[number + 1] : std::span<const uint8_t>());
        while (behaviors.left() > 0) {
            Behavior behavior;
            behavior.script = readMember(behaviors);
            const uint32_t settings = behaviors.u32();
            if (behaviors.failed() || settings >= items.size())
                return Error::fail("has a damaged list of behaviours");
            if (settings != 0) {
                // One zero or more end it.
                const std::span<const uint8_t> text = items[settings];
                behavior.settings.assign(text.begin(), std::find(text.begin(), text.end(), uint8_t{0}));
            }
            span.behaviors.push_back(behavior);
        }
        _spans[number] = span;
    }
    return Error::success();
}

void Score::replace(int channel, MemberRef what, MemberRef with) {
    for (Frame &frame : _frames) {
        if (channel < 1 || size_t(channel) > frame.sprites.size())
            continue;
        MemberRef &has = frame.sprites[size_t(channel) - 1].what;
        if (has.cast == what.cast && has.member == what.member)
            has = with;
    }
}

const Span *Score::span(uint32_t number) const {
    const auto found = _spans.find(number);
    return found == _spans.end() ? nullptr : &found->second;
}

Error readLabels(std::span<const uint8_t> data, std::vector<Label> &out) {
    out.clear();
    ChunkReader reader(data);
    const size_t count = reader.u16();
    std::vector<size_t> starts(count + 1);
    for (size_t i = 0; i <= count; ++i) {
        const int frame = reader.s16();
        starts[i] = reader.u16();
        if (i < count)
            out.push_back({frame, {}});
    }
    const size_t text = reader.at();
    for (size_t i = 0; i < count && !reader.failed(); ++i) {
        if (starts[i] > starts[i + 1])
            return Error::fail("has damaged labels");
        reader.seek(text + starts[i]);
        out[i].name = reader.text(starts[i + 1] - starts[i]);
    }
    return reader.failed() ? Error::fail("has damaged labels") : Error::success();
}

Error readLoopArea(std::span<const uint8_t> details, LoopArea &out) {
    ChunkReader reader(details);
    out.top = reader.s16();
    out.left = reader.s16();
    out.height = reader.s16() - out.top;
    out.width = reader.s16() - out.left;
    return reader.failed() ? Error::fail("is damaged") : Error::success();
}

} // namespace reluva::director
