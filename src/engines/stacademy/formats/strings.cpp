// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/strings.h"

#include "common/bytes.h"

namespace reluva::stacademy {

Error readStrings(const uint8_t *data, size_t size, std::vector<std::string> &out) {
    out.clear();
    constexpr size_t kTable = 12;
    if (size < kTable || readBE32(data) != tagBE('S', 'D', 'B', 'A') || readBE32(data + 4) != 1)
        return Error::fail("not a table of strings");
    const uint32_t count = readBE32(data + 8);
    if (count > (size - kTable) / 4)
        return Error::fail("a table of strings cut short");
    out.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const size_t at = readBE32(data + kTable + size_t(i) * 4);
        if (at > size - 4 || readBE32(data + at) > size - 4 - at)
            return Error::fail("a table of strings cut short");
        std::string text(reinterpret_cast<const char *>(data) + at + 4, readBE32(data + at));
        out.push_back(text.substr(0, text.find('\0')));
    }
    return Error::success();
}

} // namespace reluva::stacademy
