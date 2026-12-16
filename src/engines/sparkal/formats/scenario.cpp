// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The scenarios and cars, Maxis MIFF files
// (docs/engines/sparkal/games/streets/formats/miff.md).

#include "engines/sparkal/formats/scenario.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <utility>

namespace reluva::sparkal {

namespace {

// The bytes of an event before its texts' length, by its kind.
constexpr size_t kEventFixed[] = {32, 44, 44, 28, 28};

// x and y packed into one number, x low (CHCK).
CityTile packedTile(uint32_t v) {
    return {int(v & 0xffff), int(v >> 16)};
}

// A text of an event, up to its 0, from `at`; false if it has none.
bool eventText(const std::vector<uint8_t> &b, size_t &at, size_t end, std::string &out) {
    const auto first = b.begin() + std::ptrdiff_t(at);
    const auto zero = std::find(first, b.begin() + std::ptrdiff_t(end), uint8_t(0));
    if (zero == b.begin() + std::ptrdiff_t(end))
        return false;
    out = text::windows1252ToUtf8(std::string(first, zero));
    at = size_t(zero - b.begin()) + 1;
    return true;
}

Error readEvent(const std::vector<uint8_t> &b, ScenarioEvent &e) {
    if (b.size() < 8)
        return Error::fail("shorter than its number and kind");
    e.number = int32_t(readLE32(b.data()));
    e.kind = int32_t(readLE32(b.data() + 4));
    if (e.kind < 0 || e.kind >= int32_t(std::size(kEventFixed)))
        return Error::fail("of kind " + std::to_string(e.kind));
    const size_t fixed = kEventFixed[e.kind];
    if (b.size() < fixed + 4)
        return Error::fail("shorter than its kind's numbers");
    for (size_t at = 8; at < fixed; at += 4)
        e.fields.push_back(int32_t(readLE32(b.data() + at)));
    // The message and the label, in the length given; then the sound.
    const size_t texts = readLE32(b.data() + fixed);
    size_t at = fixed + 4;
    if (texts > b.size() - at)
        return Error::fail("its texts run past its end");
    const size_t textsEnd = at + texts;
    if (!eventText(b, at, textsEnd, e.message) || !eventText(b, at, textsEnd, e.label) || at != textsEnd)
        return Error::fail("its texts aren't two in their length");
    if (!eventText(b, at, b.size(), e.sound))
        return Error::fail("its sound's name runs past its end");
    return Error::success();
}

} // namespace

std::optional<std::pair<CityTile, CityTile>> ScenarioEvent::area() const {
    if ((kind != 1 && kind != 2) || fields.size() < 8)
        return std::nullopt;
    const CityTile a{fields[4], fields[5]};
    const CityTile b{fields[6], fields[7]};
    return std::pair{CityTile{std::min(a.row, b.row), std::min(a.column, b.column)},
                     CityTile{std::max(a.row, b.row), std::max(a.column, b.column)}};
}

Error Scenario::open(const std::filesystem::path &path) {
    MiffFile file;
    if (Error e = file.open(path))
        return e;
    return read(std::move(file));
}

Error Scenario::read(MiffFile file) {
    *this = Scenario();
    if (file.kind() != "STSC")
        return Error::fail("a MIFF file of kind " + file.kind() + ", not a scenario's STSC");
    _start = {file.number("LOCX").value_or(0), file.number("LOCY").value_or(0)};
    for (const MiffChunk &c : file.chunks()) {
        if (c.tag == "CHCK") {
            if (c.data.size() != 4)
                return Error::fail("a checkpoint of " + std::to_string(c.data.size()) + " bytes");
            _checkpoints.push_back(packedTile(readLE32(c.data.data())));
        } else if (c.tag == "EVNT") {
            ScenarioEvent e;
            if (Error err = readEvent(c.data, e))
                return Error::fail("event " + std::to_string(_events.size()) + " is " + err.message);
            _events.push_back(std::move(e));
        }
    }
    _file = std::move(file);
    return Error::success();
}

Error CarFile::open(const std::filesystem::path &path) {
    MiffFile file;
    if (Error e = file.open(path))
        return e;
    return read(std::move(file));
}

Error CarFile::read(MiffFile file) {
    *this = CarFile();
    if (file.kind() != "SCAR")
        return Error::fail("a MIFF file of kind " + file.kind() + ", not a car's SCAR");
    _file = std::move(file);
    return Error::success();
}

int CarFile::weapons() const {
    return int(std::count_if(_file.chunks().begin(), _file.chunks().end(),
                             [](const MiffChunk &c) { return c.tag == "W_ID"; }));
}

} // namespace reluva::sparkal
