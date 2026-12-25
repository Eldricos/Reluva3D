// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/film.h"

#include "common/bytes.h"

#include <algorithm>
#include <span>
#include <string_view>

namespace reluva::jedi {

namespace {

constexpr size_t kHeaderSize = 6;
constexpr int kVersion = 4;
constexpr size_t kPartHeaderSize = 22;
constexpr size_t kTypeSize = 4;
constexpr size_t kNameSize = 8;
constexpr size_t kCommandHeaderSize = 4;
constexpr int kEnd = 2;
constexpr int kTime = 3;

// A name in the file, which ends at a 0 or fills its place.
std::string readName(const uint8_t *at, size_t size) {
    return {at, std::find(at, at + size, uint8_t(0))};
}

// How many values a command has to have.
size_t valuesOf(int code) {
    switch (code) {
    case Film::kMove:
    case Film::kSpeed:
    case Film::kPlayAt:
        return 4;
    case Film::kPlayPanned:
        return 7;
    case Film::kFrame:
    case Film::kAnimate:
    case Film::kFlip:
    case Film::kCut:
    case Film::kFade:
        return 2;
    case kTime:
    case Film::kLayer:
    case Film::kCue:
    case Film::kShow:
    case Film::kVolume:
    case Film::kLasting:
        return 1;
    default:
        return 0;
    }
}

bool kindOf(int number, std::string_view type, Film::Kind &out) {
    switch (number) {
    case 2:
        out = Film::Kind::kView;
        return true;
    case 3:
        out = type == "ANIM" ? Film::Kind::kAnimation : type == "CUST" ? Film::Kind::kCustom : Film::Kind::kPicture;
        return true;
    case 4:
        out = Film::Kind::kPalette;
        return true;
    case 5:
        out = Film::Kind::kSound;
        return true;
    default:
        return false;
    }
}

// `data` is the commands alone, to the end of the part.
Error readCommands(std::span<const uint8_t> data, std::vector<Film::Command> &out) {
    int frame = -1;
    for (size_t at = 0;;) {
        if (data.size() - at < kCommandHeaderSize)
            return Error::fail("it ends before its last command");
        const size_t size = readLE16(&data[at]);
        const int code = int16_t(readLE16(&data[at + 2]));
        if (size < kCommandHeaderSize || size > data.size() - at)
            return Error::fail("a command is cut short");
        if (code == kEnd)
            return Error::success();
        Film::Command command{frame, code, {}};
        for (size_t v = kCommandHeaderSize; v + 2 <= size; v += 2)
            command.values.push_back(int16_t(readLE16(&data[at + v])));
        at += size;
        if (command.values.size() < valuesOf(code))
            return Error::fail("command " + std::to_string(code) + " is missing a value");
        if (code == kTime) {
            // The original waits for each time in turn, and would for ever for one gone by.
            if (command.values[0] <= frame)
                return Error::fail("its times aren't in order");
            frame = command.values[0];
        } else if (frame < 0) {
            return Error::fail("a command comes before any time");
        } else {
            out.push_back(std::move(command));
        }
    }
}

} // namespace

Error parseFilm(const std::vector<uint8_t> &data, Film &out) {
    out = {};
    if (data.size() < kHeaderSize || readLE16(data.data()) != kVersion)
        return Error::fail("not a film");
    out.length = readLE16(&data[2]);
    const size_t count = readLE16(&data[4]);
    size_t at = kHeaderSize;
    for (size_t i = 0; i < count; ++i) {
        const std::string place = "part " + std::to_string(i);
        if (data.size() - at < kPartHeaderSize)
            return Error::fail(place + " is past the end");
        const std::string type = readName(&data[at], kTypeSize);
        Film::Part part;
        part.file = readName(&data[at + kTypeSize], kNameSize) + "." + type;
        const size_t size = readLE32(&data[at + kTypeSize + kNameSize]);
        if (size < kPartHeaderSize || size > data.size() - at)
            return Error::fail(place + " runs past the end");
        const int kind = readLE16(&data[at + 16]);
        if (!kindOf(kind, type, part.kind))
            return Error::fail(place + " is of a kind that isn't known, " + std::to_string(kind));
        if (Error err =
                readCommands(std::span(data).subspan(at + kPartHeaderSize, size - kPartHeaderSize), part.commands))
            return Error::fail(part.file + ": " + err.message);
        out.parts.push_back(std::move(part));
        at += size;
    }
    // One named "untitled", of the type "END" and with no commands, follows the last.
    if (data.size() - at < kTypeSize || readName(&data[at], kTypeSize) != "END")
        return Error::fail("it has no end");
    return Error::success();
}

} // namespace reluva::jedi
