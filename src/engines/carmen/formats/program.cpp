// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/program.h"

#include "common/bytes.h"
#include "common/mz.h"
#include "common/stream.h"

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

namespace reluva::carmen {

namespace {

Error readPointer(std::span<const uint8_t> data, Pointer &out) {
    constexpr size_t kRow = 2;
    constexpr size_t kRows = 4;
    if (data.size() < kRows + 2 * kRow * Pointer::kSize)
        return Error::fail("The mouse pointer isn't where it should be in the game's program");
    out.hotY = int16_t(readLE16(&data[0]));
    out.hotX = int16_t(readLE16(&data[2]));
    for (size_t row = 0; row < Pointer::kSize; ++row) {
        out.around[row] = readLE16(&data[kRows + row * kRow]);
        out.inside[row] = readLE16(&data[kRows + (Pointer::kSize + row) * kRow]);
    }
    return Error::success();
}

Error readGlow(std::span<const uint8_t> data, Glow &out) {
    if (data.size() < out.size() * 3 ||
        std::ranges::any_of(data.first(out.size() * 3), [](uint8_t level) { return level > kBrightest; }))
        return Error::fail("The title's colours aren't where they should be in the game's program");
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = vgaColor(data[i * 3], data[i * 3 + 1], data[i * 3 + 2]);
    return Error::success();
}

} // namespace

Error Program::open(const std::filesystem::path &file, const ProgramLayout &layout) {
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes))
        return Error::fail(file.string() + " can't be read");
    MzImage image;
    if (Error err = parseMz(bytes, image))
        return err;
    const std::span<const uint8_t> memory(image.memory);
    const auto at = [&](uint16_t segment, uint16_t offset) {
        return memory.subspan(std::min(size_t(segment) * 16 + offset, memory.size()));
    };
    const auto from = [&](uint16_t offset) { return at(layout.dataSegment, offset); };

    Font font;
    if (Error err = readFont(from(layout.font), font))
        return err;
    Colors colors;
    if (Error err = readPalette(from(layout.palette), colors))
        return err;
    Pointer pointer;
    if (Error err = readPointer(at(layout.pointerSegment, 0), pointer))
        return err;
    Glow glow{};
    if (Error err = readGlow(from(layout.titleGlow), glow))
        return err;
    Animation title;
    if (Error err = readAnimation(from(layout.titleAnimation), title))
        return err;
    std::map<Text, std::string> texts;
    for (const auto &[id, offset] : layout.texts) {
        const auto rest = from(offset);
        const auto end = std::ranges::find(rest, uint8_t(0));
        if (end == rest.begin() || end == rest.end())
            return Error::fail("One of the game's texts isn't where it should be in its program");
        texts[id].assign(rest.begin(), end);
    }
    _font = std::move(font);
    _colors = colors;
    _pointer = pointer;
    _titleGlow = glow;
    _titleAnimation = std::move(title);
    _texts = std::move(texts);
    return Error::success();
}

const std::string &Program::text(Text id) const {
    static const std::string kNone;
    const auto found = _texts.find(id);
    return found == _texts.end() ? kNone : found->second;
}

} // namespace reluva::carmen
