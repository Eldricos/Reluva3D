// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/messages.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::paganitzu {

namespace {

constexpr size_t kRecordSize = 56;
constexpr size_t kLengthSize = 2;
constexpr size_t kPlaceSize = 4; // the characters before the text: x, y and two for the colours

constexpr int kEgaBase = 50;  // "2" is black
constexpr int kCgaBase = 100; // "d" is black
constexpr int kMore = 10;     // added to CGA's colour when another line follows

} // namespace

Error Messages::read(std::span<const uint8_t> file) {
    _lines.clear();
    std::vector<MessageLine> lines;
    for (size_t at = 0; at < file.size(); at += kRecordSize) {
        const auto bad = [&](const char *why) {
            return Error::fail("line " + std::to_string(lines.size() + 1) + " " + why);
        };
        // The last record ends with its text.
        const std::span<const uint8_t> record = file.subspan(at, std::min(kRecordSize, file.size() - at));
        const size_t length = record.size() < kLengthSize ? 0 : readLE16(record.data());
        if (length < kPlaceSize || length > record.size() - kLengthSize)
            return bad("is cut short");
        const std::span<const uint8_t> stored = record.subspan(kLengthSize, length);
        MessageLine line;
        line.x = stored[0];
        line.y = stored[1];
        line.egaColor = stored[2] - kEgaBase;
        const int cga = stored[3] - kCgaBase;
        line.last = cga < kMore;
        line.cgaColor = line.last ? cga : cga - kMore;
        if (line.egaColor < 0 || line.egaColor > 15 || line.cgaColor < 0 || line.cgaColor > 3)
            return bad("has a colour there isn't");
        line.text.assign(stored.begin() + kPlaceSize, stored.end());
        lines.push_back(std::move(line));
    }
    if (lines.empty() || !lines.back().last)
        return Error::fail("ends inside a message");
    _lines = std::move(lines);
    return Error::success();
}

std::span<const MessageLine> Messages::message(size_t number) const {
    if (number < 1 || number > _lines.size())
        return {};
    const std::span<const MessageLine> rest = std::span(_lines).subspan(number - 1);
    size_t count = 1;
    while (!rest[count - 1].last)
        ++count;
    return rest.first(count);
}

} // namespace reluva::paganitzu
