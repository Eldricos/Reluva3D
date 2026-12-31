// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/script.h"

#include "engines/factor5/formats/read.h"

namespace reluva::factor5 {

namespace {

constexpr size_t kFileHeader = 16;
constexpr size_t kNameSize = 16;
constexpr size_t kScriptHeader = 48;
constexpr uint32_t kNoSymbol = 0xffffffff;

} // namespace

Error parseMissionScript(std::span<const uint8_t> data, MissionScript &out) {
    out = {};
    const Error damaged = Error::fail("The mission's script is damaged");
    if (data.size() < kFileHeader + kNameSize)
        return damaged;
    const size_t start = readLE32(&data[8]);
    const size_t size = readLE32(&data[12]);
    if (!inside(data, start, size) || size < kScriptHeader || start + size != data.size())
        return damaged;
    out.name = readName(data, kFileHeader, kNameSize);
    const auto script = data.subspan(start, size);
    const size_t program = readLE32(&script[4]);
    const size_t symbols = readLE32(&script[8]);
    if (readLE32(script.data()) != kMissionScriptMagic || program != kScriptHeader || symbols < program ||
        symbols > size)
        return damaged;
    out.program.assign(script.begin() + std::ptrdiff_t(program), script.begin() + std::ptrdiff_t(symbols));

    // A list of places, from its own start, and at each a place in the
    // program and a name.
    const auto table = script.subspan(symbols);
    for (size_t at = 0;; at += 4) {
        if (!inside(table, at, 4))
            return damaged;
        const uint32_t place = readLE32(&table[at]);
        if (place == kNoSymbol)
            return Error::success();
        if (!inside(table, place, 5))
            return damaged;
        out.symbols.push_back({readName(table, place + 4, table.size() - place - 4), readLE32(&table[place])});
    }
}

} // namespace reluva::factor5
