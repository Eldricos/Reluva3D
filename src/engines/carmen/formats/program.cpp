// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/program.h"

#include "common/mz.h"
#include "common/stream.h"

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

namespace reluva::carmen {

Error Program::open(const std::filesystem::path &file, const ProgramLayout &layout) {
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes))
        return Error::fail(file.string() + " can't be read");
    MzImage image;
    if (Error err = parseMz(bytes, image))
        return err;
    const std::span<const uint8_t> memory(image.memory);
    const auto from = [&](uint16_t offset) {
        return memory.subspan(std::min(size_t(layout.dataSegment) * 16 + offset, memory.size()));
    };

    Font font;
    if (Error err = readFont(from(layout.font), font))
        return err;
    Colors colors;
    if (Error err = readPalette(from(layout.palette), colors))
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
    _texts = std::move(texts);
    return Error::success();
}

const std::string &Program::text(Text id) const {
    static const std::string kNone;
    const auto found = _texts.find(id);
    return found == _texts.end() ? kNone : found->second;
}

} // namespace reluva::carmen
