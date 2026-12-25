// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading a logic resource (docs/engines/agi/games/mumg/formats/logic.md).

#include "engines/agi/formats/logic.h"

#include "common/bytes.h"

#include <algorithm>
#include <string_view>

namespace reluva::agi {

namespace {

// What the messages' bytes are XORed with, over and over (0x7ab; the text is
// at 0x8e9 in agidata.ovl).
constexpr std::string_view kKey = "Avis Durgan";

} // namespace

Error parseLogic(std::span<const uint8_t> resource, Logic &out) {
    out = {};
    const Error cutShort = Error::fail("the logic is cut short");
    if (resource.size() < 2)
        return cutShort;
    const size_t codeSize = readLE16(resource.data());
    const auto afterSize = resource.subspan(2);
    if (afterSize.size() <= codeSize)
        return cutShort;
    out.code.assign(afterSize.begin(), afterSize.begin() + ptrdiff_t(codeSize));

    // The offsets count from the byte after the messages' number (0x21ee);
    // message 0's is where the text ends (0x122c).
    const size_t count = afterSize[codeSize];
    const auto area = afterSize.subspan(codeSize + 1);
    if (count == 0)
        return Error::success();
    const size_t textStart = (count + 1) * 2;
    if (area.size() < textStart)
        return cutShort;
    const size_t textEnd = readLE16(area.data());
    if (textEnd < textStart || textEnd > area.size())
        return cutShort;
    std::string text(area.begin() + ptrdiff_t(textStart), area.begin() + ptrdiff_t(textEnd));
    for (size_t i = 0; i < text.size(); ++i)
        text[i] = char(text[i] ^ kKey[i % kKey.size()]);

    out.messages.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const size_t offset = readLE16(&area[(i + 1) * 2]);
        if (offset == 0)
            continue;
        if (offset < textStart || offset >= textEnd)
            return Error::fail("message " + std::to_string(i + 1) + " is outside the logic's text");
        const size_t start = offset - textStart;
        out.messages[i] = text.substr(start, text.find('\0', start) - start);
    }
    return Error::success();
}

} // namespace reluva::agi
