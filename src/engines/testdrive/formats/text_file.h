// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/text.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::testdrive {

/** A DOS text file's lines, without their ends; what follows DOS's mark for the text's end is left out. */
inline std::vector<std::string> textLines(std::span<const uint8_t> bytes) {
    constexpr char kEndOfText = 0x1a;
    std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    text = text.substr(0, text.find(kEndOfText));
    std::vector<std::string> lines = text::split(text, '\n');
    for (std::string &line : lines)
        if (line.ends_with('\r'))
            line.pop_back();
    if (!lines.empty() && lines.back().empty())
        lines.pop_back();
    return lines;
}

} // namespace reluva::testdrive
