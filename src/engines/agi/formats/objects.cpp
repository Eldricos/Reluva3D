// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading the inventory (docs/engines/agi/games/mumg/formats/objects.md).

#include "engines/agi/formats/objects.h"

#include "common/bytes.h"
#include "engines/agi/formats/scramble.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr size_t kHeaderSize = 3;
constexpr size_t kItemSize = 3;

Error cutShort() {
    return Error::fail("the object list is cut short");
}

} // namespace

Error parseItems(std::span<const uint8_t> list, std::vector<Item> &out, size_t *end) {
    out.clear();
    size_t last = 0;
    // The names come after the table, so the first one's place is its size.
    const size_t tableSize = list.size() < kItemSize ? 0 : readLE16(list.data());
    for (size_t at = 0; at + kItemSize <= tableSize; at += kItemSize) {
        if (list.size() - at < kItemSize)
            return cutShort();
        Item item;
        item.room = list[at + 2];
        size_t letter = readLE16(&list[at]);
        for (;; ++letter) {
            if (letter >= list.size())
                return cutShort();
            if (list[letter] == 0)
                break;
            item.name += char(list[letter]);
        }
        last = std::max(last, letter + 1);
        out.push_back(std::move(item));
    }
    if (end)
        *end = last;
    return Error::success();
}

Error parseObjects(std::span<const uint8_t> file, ObjectList &out) {
    out = {};
    if (file.size() < kHeaderSize)
        return cutShort();
    std::vector<uint8_t> data(file.begin(), file.end());
    scramble(data);
    // The third byte is the last figure's number (0x1001).
    out.figures = data[2] + 1;
    size_t end = 0;
    if (Error err = parseItems(std::span(data).subspan(kHeaderSize), out.items, &end))
        return err;
    out.size = kHeaderSize + end;
    return Error::success();
}

} // namespace reluva::agi
