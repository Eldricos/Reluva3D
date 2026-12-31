// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::newworlds {

// A .stb string table (tag 0x32). See docs/engines/newworlds/formats/stb.md.
class StringTable {
public:
    struct String {
        uint32_t id;
        std::string text; // UTF-8
    };

    Error parse(const std::vector<uint8_t> &data);

    const std::vector<String> &strings() const { return _strings; }
    // Text for an id, or nullptr if there's none.
    const std::string *find(uint32_t id) const;
    // Gives an id new text (UTF-8); false if the table hasn't the id.
    bool setText(uint32_t id, std::string text);
    // The table as a file again, its strings in their order: parse reads
    // back what it read. A code point past U+FFFF becomes a surrogate pair.
    std::vector<uint8_t> write() const;

private:
    std::vector<String> _strings;
};

} // namespace reluva::newworlds
