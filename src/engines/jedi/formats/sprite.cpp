// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/sprite.h"

#include "common/bytes.h"

#include <map>
#include <string>

namespace reluva::jedi {

namespace {

constexpr size_t kFrameSize = 32;
constexpr size_t kCellHeaderSize = 24;
constexpr size_t kSpriteHeaderSize = 32;
constexpr size_t kActionHeaderSize = 28;
constexpr size_t kSequenceHeaderSize = 16;
constexpr size_t kSlots = 32;
constexpr int kLargestSide = 4096; // well past any of the game's

bool hasBytes(const std::vector<uint8_t> &data, size_t at, size_t size) {
    return at <= data.size() && size <= data.size() - at;
}

// A part of a sprite is somewhere after the file's header.
bool hasPart(const std::vector<uint8_t> &data, size_t at, size_t size) {
    return at >= kSpriteHeaderSize && hasBytes(data, at, size);
}

int readInt(const std::vector<uint8_t> &data, size_t at) {
    return int(readLE32(&data[at]));
}

Error parseCell(const std::vector<uint8_t> &data, size_t at, Picture &out) {
    if (!hasPart(data, at, kCellHeaderSize))
        return Error::fail("a picture is past the end");
    out.w = readInt(data, at);
    out.h = readInt(data, at + 4);
    if (out.w < 1 || out.h < 1 || out.w > kLargestSide || out.h > kLargestSide)
        return Error::fail("a picture of " + std::to_string(out.w) + " by " + std::to_string(out.h));
    const size_t pixels = at + kCellHeaderSize;
    if (readInt(data, at + 8) != 0)
        return unpackColumns(data, at, pixels, Packing::kSeeThrough, out);
    const size_t size = size_t(out.w) * size_t(out.h);
    if (!hasBytes(data, pixels, size))
        return Error::fail("a picture runs past the end");
    out.pixels.assign(data.begin() + std::ptrdiff_t(pixels), data.begin() + std::ptrdiff_t(pixels + size));
    return Error::success();
}

/** Reads a sprite's parts, each once however often it is pointed to. */
class SpriteReader {
public:
    SpriteReader(const std::vector<uint8_t> &data, Sprite &out) : _data(data), _out(out) {}

    Error readActions() {
        // The actions there are come first, then zeros.
        for (size_t i = 0; i < kSlots; ++i) {
            const size_t at = readLE32(&_data[kSpriteHeaderSize + i * 4]);
            if (at == 0)
                break;
            if (Error err = readAction(at))
                return err;
        }
        return _out.actions.empty() ? Error::fail("no actions") : Error::success();
    }

private:
    Error readAction(size_t at) {
        if (!hasPart(_data, at, kActionHeaderSize + kSlots * 4))
            return Error::fail("an action is past the end");
        Sprite::Action action;
        action.width = readInt(_data, at);
        action.height = readInt(_data, at + 4);
        action.rate = readInt(_data, at + 8);
        for (size_t view = 0; view < kSlots; ++view)
            if (Error err = readSequence(readLE32(&_data[at + kActionHeaderSize + view * 4]), action.views[view]))
                return err;
        _out.actions.push_back(action);
        return Error::success();
    }

    Error readSequence(size_t at, int &index) {
        const auto [known, isNew] = _sequences.emplace(at, int(_out.sequences.size()));
        index = known->second;
        if (!isNew)
            return Error::success();
        if (!hasPart(_data, at, kSequenceHeaderSize + kSlots * 4))
            return Error::fail("a sequence is past the end");
        std::vector<int> frames;
        for (size_t i = 0; i < kSlots; ++i) {
            const size_t frameAt = readLE32(&_data[at + kSequenceHeaderSize + i * 4]);
            if (frameAt == 0)
                break;
            int frame = 0;
            if (Error err = readFrame(frameAt, frame))
                return err;
            frames.push_back(frame);
        }
        if (frames.empty())
            return Error::fail("a sequence has no frames");
        _out.sequences.push_back(std::move(frames));
        return Error::success();
    }

    Error readFrame(size_t at, int &index) {
        const auto [known, isNew] = _frames.emplace(at, int(_out.frames.size()));
        index = known->second;
        if (!isNew)
            return Error::success();
        if (!hasPart(_data, at, kFrameSize))
            return Error::fail("a frame is past the end");
        SpriteFrame frame{readInt(_data, at), readInt(_data, at + 4), readInt(_data, at + 8) != 0, 0};
        if (Error err = readCell(readLE32(&_data[at + 12]), frame.cell))
            return err;
        _out.frames.push_back(frame);
        return Error::success();
    }

    Error readCell(size_t at, int &index) {
        const auto [known, isNew] = _cells.emplace(at, int(_out.cells.size()));
        index = known->second;
        if (!isNew)
            return Error::success();
        Picture cell;
        if (Error err = parseCell(_data, at, cell))
            return err;
        _out.cells.push_back(std::move(cell));
        return Error::success();
    }

    const std::vector<uint8_t> &_data;
    Sprite &_out;
    // Where each part read is in the file, and its index in _out.
    std::map<size_t, int> _sequences;
    std::map<size_t, int> _frames;
    std::map<size_t, int> _cells;
};

} // namespace

Error parseStillSprite(const std::vector<uint8_t> &data, StillSprite &out) {
    out = {};
    if (!hasBytes(data, 0, kFrameSize))
        return Error::fail("too short");
    out.frame = {readInt(data, 0), readInt(data, 4), readInt(data, 8) != 0, 0};
    return parseCell(data, readLE32(&data[12]), out.cell);
}

Error parseSprite(const std::vector<uint8_t> &data, Sprite &out) {
    out = {};
    if (!hasBytes(data, 0, kSpriteHeaderSize + kSlots * 4))
        return Error::fail("too short");
    const uint32_t version = readLE32(data.data());
    if (version != 0x10000 && version != 0x11000)
        return Error::fail("version " + std::to_string(version) + " isn't known");
    return SpriteReader(data, out).readActions();
}

} // namespace reluva::jedi
