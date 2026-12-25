// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading a view resource (docs/engines/agi/games/mumg/formats/view.md).

#include "engines/agi/formats/view.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::agi {

namespace {

// Of a cel's third byte: its data is turned round for the loops other than
// the one it's stored for (0x57a1).
constexpr uint8_t kMirrors = 0x80;

/** A view's bytes, with how far they've been read. */
struct ViewData {
    std::span<const uint8_t> bytes;
    size_t end = 0;

    /** `count` bytes at `at`, or none if they aren't all there. */
    std::span<const uint8_t> take(size_t at, size_t count) {
        if (at > bytes.size() || bytes.size() - at < count)
            return {};
        end = std::max(end, at + count);
        return bytes.subspan(at, count);
    }
};

Error cutShort() {
    return Error::fail("the view is cut short");
}

Error readPixels(ViewData &view, size_t at, Cel &cel) {
    cel.pixels.assign(size_t(cel.width) * size_t(cel.height), cel.transparent);
    for (int y = 0; y < cel.height; ++y) {
        const auto row = std::span(cel.pixels).subspan(size_t(y) * size_t(cel.width), size_t(cel.width));
        size_t x = 0;
        for (;;) {
            const auto run = view.take(at++, 1);
            if (run.empty())
                return cutShort();
            // A row ends early where the rest of it is transparent.
            if (run[0] == 0)
                break;
            const size_t count = run[0] & 0xf;
            if (count > row.size() - x)
                return Error::fail("a row is wider than its cel");
            std::ranges::fill(row.subspan(x, count), uint8_t(run[0] >> 4));
            x += count;
        }
        if (cel.mirrored)
            std::ranges::reverse(row);
    }
    return Error::success();
}

Error readLoop(ViewData &view, size_t start, int number, Loop &out) {
    const auto count = view.take(start, 1);
    if (count.empty())
        return cutShort();
    for (size_t i = 0; i < count[0]; ++i) {
        const auto offset = view.take(start + 1 + i * 2, 2);
        if (offset.empty())
            return cutShort();
        const size_t celStart = start + readLE16(offset.data());
        const auto header = view.take(celStart, 3);
        if (header.empty())
            return cutShort();
        Cel cel;
        cel.width = header[0];
        cel.height = header[1];
        cel.transparent = header[2] & 0xf;
        cel.mirrored = (header[2] & kMirrors) && (header[2] >> 4 & 7) != number;
        if (Error err = readPixels(view, celStart + 3, cel))
            return err;
        out.cels.push_back(std::move(cel));
    }
    return Error::success();
}

} // namespace

Error parseView(std::span<const uint8_t> resource, View &out) {
    out = {};
    ViewData view{resource};
    const auto header = view.take(0, 5);
    if (header.empty())
        return cutShort();
    for (int i = 0; i < header[2]; ++i) {
        const auto offset = view.take(5 + size_t(i) * 2, 2);
        if (offset.empty())
            return cutShort();
        if (Error err = readLoop(view, readLE16(offset.data()), i, out.loops.emplace_back()))
            return err;
    }
    if (const size_t at = readLE16(&header[3])) {
        for (size_t i = at;; ++i) {
            const auto letter = view.take(i, 1);
            if (letter.empty())
                return cutShort();
            if (letter[0] == 0)
                break;
            out.description += char(letter[0]);
        }
    }
    out.size = view.end;
    return Error::success();
}

} // namespace reluva::agi
