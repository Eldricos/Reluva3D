// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/formats/buildings.h"

#include "common/bytes.h"
#include "common/text.h"

#include <string>

namespace reluva::botf {

namespace {

constexpr size_t kRecordSize = 176;

std::string field(const uint8_t *at, size_t size) {
    size_t n = 0;
    while (n < size && at[n] != 0)
        ++n;
    return text::windows1252ToUtf8(std::string_view(reinterpret_cast<const char *>(at), n));
}

} // namespace

Error Buildings::load(const std::vector<uint8_t> &data) {
    _kinds.clear();
    if (data.size() < 8)
        return Error::fail("edifice.bst is too short");
    // The count, then where the records end: a table of each building's
    // record by number follows them.
    const size_t count = readLE32(&data[0]);
    const size_t table = readLE32(&data[4]);
    if (table > data.size() || (data.size() - table) / 4 < count)
        return Error::fail("edifice.bst's table of buildings doesn't fit");
    _kinds.resize(count);
    for (size_t n = 0; n < count; ++n) {
        const size_t at = readLE32(&data[table + n * 4]);
        if (at > data.size() || data.size() - at < kRecordSize)
            return Error::fail("edifice.bst's building " + std::to_string(n) + " doesn't fit");
        const uint8_t *r = &data[at];
        BuildingKind &k = _kinds[n];
        k.number = readLE16(r + 80);
        k.name = field(r, 40);
        k.plural = field(r + 40, 40);
        k.picture = field(r + 88, 8);
        k.outputType = r[114];
        k.energyCost = readLE16(r + 124);
        k.category = r[117];
        const int upgradeOf = readLE16(r + 82);
        k.upgradeOf = upgradeOf == 0x7FFF ? -1 : upgradeOf;
        k.level = r[102];
        k.raceBarred = r[103];
        k.residents = readLE64(r + 104);
        k.status = r[112];
        k.planet = r[113];
        k.buildLimit = r[115];
        k.group = r[116];
        k.buildCost = readLE16(r + 120);
        k.populationCost = readLE16(r + 128);
        for (size_t i = 0; i < k.output.size(); ++i)
            k.output[i] = int16_t(readLE16(r + 134 + i * 2));
    }
    return Error::success();
}

const BuildingKind *Buildings::find(int number) const {
    if (number < 0 || size_t(number) >= _kinds.size())
        return nullptr;
    return &_kinds[size_t(number)];
}

Error Buildings::loadBenefits(const std::vector<uint8_t> &data) {
    _benefits.clear();
    if (data.size() < 4)
        return Error::fail("edifbnft.bst is too short");
    // Where the strings' offsets start, after the strings, to the end.
    const size_t table = readLE32(&data[0]);
    if (table > data.size())
        return Error::fail("edifbnft.bst's offsets don't fit");
    std::vector<std::string> benefits;
    for (size_t at = table; data.size() - at >= 4; at += 4) {
        const size_t text = readLE32(&data[at]);
        if (text >= table)
            return Error::fail("edifbnft.bst's wording " + std::to_string(benefits.size()) + " doesn't fit");
        benefits.push_back(field(&data[text], table - text));
    }
    _benefits = std::move(benefits);
    return Error::success();
}

std::string Buildings::benefit(int outputType) const {
    if (outputType < 0 || size_t(outputType) >= _benefits.size())
        return {};
    return _benefits[size_t(outputType)];
}

} // namespace reluva::botf
