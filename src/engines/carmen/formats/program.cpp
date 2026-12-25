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

// A sound for the speaker, to its end.
Error readBeep(std::span<const uint8_t> data, std::vector<uint8_t> &out) {
    constexpr size_t kHeader = 3;
    constexpr size_t kNote = 3;
    constexpr uint8_t kEnd = 0x12;
    constexpr size_t kMostNotes = 16;
    for (size_t end = kHeader; end + 2 <= data.size() && end < kHeader + kMostNotes * kNote; end += kNote)
        if (readLE16(&data[end]) == kEnd) {
            out.assign(data.begin(), data.begin() + ptrdiff_t(end + 2));
            return Error::success();
        }
    return Error::fail("The error sound isn't where it should be in the game's program");
}

Error readText(std::span<const uint8_t> data, std::string &out) {
    const auto end = std::ranges::find(data, uint8_t(0));
    if (end == data.begin() || end == data.end())
        return Error::fail("One of the game's texts isn't where it should be in its program");
    out.assign(data.begin(), end);
    return Error::success();
}

const std::string kNoText;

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
    Animation lab;
    if (Error err = readAnimation(from(layout.labAnimation), lab))
        return err;
    std::array<Animation, 3> lounge;
    for (size_t i = 0; i < lounge.size(); ++i)
        if (Error err = readAnimation(from(layout.loungeAnimations[i]), lounge[i]))
            return err;
    std::vector<uint8_t> beep;
    if (Error err = readBeep(at(layout.beepSegment, layout.beep), beep))
        return err;
    std::array<uint8_t, kRanks> promotions{};
    const auto cases = from(layout.promotions);
    if (cases.size() < promotions.size() || !std::ranges::is_sorted(cases.first(promotions.size())) || !cases[0])
        return Error::fail("The ranks aren't where they should be in the game's program");
    std::ranges::copy(cases.first(promotions.size()), promotions.begin());

    std::map<Text, std::string> texts;
    for (const auto &[id, offset] : layout.texts)
        if (Error err = readText(from(offset), texts[id]))
            return err;
    std::map<TextGroup, std::vector<std::string>> groups;
    for (const auto &[id, group] : layout.textGroups)
        for (int i = 0; i < group.count; ++i) {
            const auto entry = from(uint16_t(group.at + i * group.step));
            if (Error err = entry.size() < 2 ? Error::fail("A list of the game's texts is outside its program")
                                             : readText(from(readLE16(entry.data())), groups[id].emplace_back()))
                return err;
        }
    _font = std::move(font);
    _colors = colors;
    _pointer = pointer;
    _titleGlow = glow;
    _titleAnimation = std::move(title);
    _labAnimation = std::move(lab);
    _loungeAnimations = std::move(lounge);
    _beep = std::move(beep);
    _promotions = promotions;
    _texts = std::move(texts);
    _textGroups = std::move(groups);
    return Error::success();
}

const std::string &Program::text(Text id) const {
    const auto found = _texts.find(id);
    return found == _texts.end() ? kNoText : found->second;
}

const std::string &Program::text(TextGroup group, int i) const {
    const std::vector<std::string> &all = texts(group);
    return i >= 0 && size_t(i) < all.size() ? all[size_t(i)] : kNoText;
}

const std::vector<std::string> &Program::texts(TextGroup group) const {
    static const std::vector<std::string> kNone;
    const auto found = _textGroups.find(group);
    return found == _textGroups.end() ? kNone : found->second;
}

} // namespace reluva::carmen
