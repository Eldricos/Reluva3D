// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/config.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr int kDeepest = 32;

bool readItems(UcfbReader reader, std::vector<ConfigItem> &out, int depth) {
    if (depth > kDeepest)
        return false;
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("DATA")) {
            if (c.size < 9 || c.size - 9 < size_t(c.data[4]) * 4)
                return false;
            ConfigItem item;
            item.name = c.u32(0);
            const size_t count = c.data[4];
            for (size_t i = 0; i < count; ++i)
                item.values.push_back(c.u32(5 + i * 4));
            // A text's place counts from the end of the first value; the
            // texts' size comes before them.
            constexpr size_t kTexts = 9;
            item.texts = {c.tag, c.data + kTexts, c.size - kTexts};
            out.push_back(std::move(item));
        } else if (c.tag == tag("SCOP")) {
            // What's within the setting before it.
            if (out.empty() || !readItems(UcfbReader(c), out.back().items, depth + 1))
                return false;
        }
    }
    return !reader.err();
}

} // namespace

const ConfigItem *ConfigItem::find(std::string_view wanted) const {
    const uint32_t hash = hashName(wanted);
    const auto it = std::find_if(items.begin(), items.end(), [&](const ConfigItem &i) { return i.name == hash; });
    return it == items.end() ? nullptr : &*it;
}

Error readConfig(const UcfbChunk &chunk, ConfigItem &out) {
    out = {};
    UcfbChunk name;
    if (findChunk(chunk, tag("NAME"), name))
        out.name = name.u32(0);
    return readItems(UcfbReader(chunk), out.items, 0) ? Error::success() : Error::fail("settings that can't be read");
}

} // namespace reluva::zero
