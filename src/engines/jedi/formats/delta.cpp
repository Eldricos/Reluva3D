// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/delta.h"

#include "common/bytes.h"

#include <algorithm>
#include <string>

namespace reluva::jedi {

namespace {

constexpr size_t kHeaderSize = 8;
constexpr size_t kRunHeaderSize = 6;

int readShort(const std::vector<uint8_t> &data, size_t at) {
    return int16_t(readLE16(&data[at]));
}

// A run's pixels, packed as counts: an odd one is a colour to repeat half
// as many times, an even one half as many pixels as they are.
bool unpackRun(const std::vector<uint8_t> &data, size_t &at, size_t count, std::vector<uint8_t> &out) {
    while (count > 0) {
        if (at >= data.size())
            return false;
        const uint8_t code = data[at++];
        const size_t length = code >> 1;
        const size_t bytes = (code & 1) != 0 ? 1 : length;
        if (length == 0 || length > count || bytes > data.size() - at)
            return false;
        if ((code & 1) != 0)
            out.insert(out.end(), length, data[at]);
        else
            out.insert(out.end(), &data[at], &data[at] + length);
        at += bytes;
        count -= length;
    }
    return true;
}

} // namespace

void Delta::draw(std::vector<uint8_t> &screen, int w, int h, const DeltaPlacement &at) const {
    for (const Run &run : runs) {
        const int y = run.y + at.y;
        if (y < 0 || y >= h)
            continue;
        const int step = at.mirror ? -1 : 1;
        int x = (at.mirror ? *at.mirror - run.x : run.x) + at.x;
        for (size_t i = 0; i < run.count; ++i, x += step)
            if (x >= 0 && x < w)
                screen[size_t(y) * size_t(w) + size_t(x)] = pixels[run.first + i];
    }
}

Error parseDelta(const std::vector<uint8_t> &data, Delta &out) {
    out = {};
    if (data.size() < kHeaderSize)
        return Error::fail("too short");
    out.left = readShort(data, 0);
    out.top = readShort(data, 2);
    out.right = readShort(data, 4);
    out.bottom = readShort(data, 6);
    for (size_t at = kHeaderSize;;) {
        if (data.size() - at < 2)
            return Error::fail("it ends before its last run");
        const uint16_t sizeAndKind = readLE16(&data[at]);
        if (sizeAndKind == 0)
            return Error::success();
        if (data.size() - at < kRunHeaderSize)
            return Error::fail("a run is cut short");
        const Delta::Run run{readShort(data, at + 2), readShort(data, at + 4), out.pixels.size(),
                             size_t(sizeAndKind >> 1)};
        at += kRunHeaderSize;
        if ((sizeAndKind & 1) != 0) {
            if (!unpackRun(data, at, run.count, out.pixels))
                return Error::fail("run " + std::to_string(out.runs.size()) + " is damaged");
        } else {
            if (run.count > data.size() - at)
                return Error::fail("a run is cut short");
            out.pixels.insert(out.pixels.end(), data.begin() + std::ptrdiff_t(at),
                              data.begin() + std::ptrdiff_t(at + run.count));
            at += run.count;
        }
        out.runs.push_back(run);
    }
}

Error parseAnimation(const std::vector<uint8_t> &data, std::vector<Delta> &out) {
    out.clear();
    if (data.size() < 2)
        return Error::fail("too short");
    const size_t count = readLE16(data.data());
    size_t at = 2;
    for (size_t i = 0; i < count; ++i) {
        const std::string name = "picture " + std::to_string(i);
        if (data.size() - at < 4)
            return Error::fail(name + " is past the end");
        const size_t size = readLE32(&data[at]);
        at += 4;
        if (size > data.size() - at)
            return Error::fail(name + " runs past the end");
        const std::vector<uint8_t> part(data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + size));
        Delta picture;
        if (Error err = parseDelta(part, picture))
            return Error::fail(name + ": " + err.message);
        out.push_back(std::move(picture));
        at += size;
    }
    return Error::success();
}

} // namespace reluva::jedi
