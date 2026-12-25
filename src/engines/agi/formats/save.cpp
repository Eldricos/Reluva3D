// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading a saved game (docs/engines/agi/games/mumg/formats/save.md), as
// the interpreter loads one (0x2510).

#include "engines/agi/formats/save.h"

#include "common/bytes.h"

namespace reluva::agi {

namespace {

constexpr size_t kDescriptionSize = 31;

// The first part is the interpreter's memory from 2 to 0x5e3; the rest
// here are addresses in it.
constexpr size_t kStateStart = 0x2;
constexpr size_t kStateSize = 0x5e1;
constexpr size_t kGameId = 0x2;
constexpr size_t kGameIdSize = 7;
constexpr size_t kVariables = 0x9;
constexpr size_t kFlags = 0x109;
constexpr size_t kTicks = 0x129;
constexpr size_t kHorizon = 0x12d;
constexpr size_t kPlayerControl = 0x139;
constexpr size_t kPictureNumber = 0x13b;
constexpr size_t kEventsUsed = 0x143;
constexpr size_t kKeys = 0x145;
constexpr size_t kKeyCount = 39;
constexpr size_t kStrings = 0x20d;
constexpr size_t kStringSize = 40;

constexpr size_t kFigureSize = 43;
constexpr size_t kEventSize = 2;
constexpr size_t kStartSize = 4;
constexpr uint16_t kStartsEnd = 0xffff;

std::string textAt(std::span<const uint8_t> bytes) {
    std::string text;
    for (const uint8_t letter : bytes) {
        if (letter == 0)
            break;
        text += char(letter);
    }
    return text;
}

void readState(std::span<const uint8_t> part, SavedGame &out) {
    const auto at = [&](size_t address, size_t size) { return part.subspan(address - kStateStart, size); };
    const auto word = [&](size_t address) { return readLE16(at(address, 2).data()); };

    out.gameId = textAt(at(kGameId, kGameIdSize));
    for (size_t i = 0; i < out.variables.size(); ++i)
        out.variables[i] = at(kVariables, out.variables.size())[i];
    // Flag 0 is the highest bit of the first byte (0x7436).
    for (size_t i = 0; i < out.gameFlags.size(); ++i)
        out.gameFlags[i] = at(kFlags + i / 8, 1)[0] >> (7 - i % 8) & 1;
    out.ticks = readLE32(at(kTicks, 4).data());
    out.horizon = word(kHorizon);
    out.playerControl = word(kPlayerControl) != 0;
    out.picture = word(kPictureNumber);
    for (size_t i = 0; i < kKeyCount; ++i)
        if (const uint16_t key = word(kKeys + i * 4))
            out.keys.push_back({key, word(kKeys + i * 4 + 2)});
    for (size_t i = 0; i < out.strings.size(); ++i)
        out.strings[i] = textAt(at(kStrings + i * kStringSize, kStringSize));
}

SavedFigure readFigure(std::span<const uint8_t> record) {
    SavedFigure figure;
    figure.stepTime = record[0x0];
    figure.number = record[0x2];
    figure.x = readLE16(&record[0x3]);
    figure.y = readLE16(&record[0x5]);
    figure.view = record[0x7];
    figure.loop = record[0xa];
    figure.cel = record[0xe];
    figure.stepSize = record[0x1e];
    figure.cycleTime = record[0x1f];
    figure.direction = record[0x21];
    figure.motion = Motion(record[0x22]);
    figure.priority = record[0x24];
    figure.flags = readLE16(&record[0x25]);
    return figure;
}

Error readEvents(std::span<const uint8_t> part, size_t used, std::vector<SavedEvent> &out) {
    const Error cutShort = Error::fail("the saved game's list of events is cut short");
    if (used > part.size() / kEventSize)
        return cutShort;
    part = part.first(used * kEventSize);
    while (!part.empty()) {
        SavedEvent event;
        if (part[0] > uint8_t(SavedEvent::Kind::kOverlayPicture))
            return Error::fail("the saved game has an event of unknown kind " + std::to_string(part[0]));
        event.kind = SavedEvent::Kind(part[0]);
        event.number = part[1];
        part = part.subspan(kEventSize);
        // What add.to.pic was given is in the next three (0x2d50).
        if (event.kind == SavedEvent::Kind::kAddToPicture) {
            if (part.size() < event.added.size())
                return cutShort;
            for (size_t i = 0; i < event.added.size(); ++i)
                event.added[i] = part[i];
            part = part.subspan(event.added.size());
        }
        out.push_back(event);
    }
    return Error::success();
}

} // namespace

Error parseSave(std::span<const uint8_t> file, SavedGame &out) {
    out = {};
    const Error cutShort = Error::fail("the saved game is cut short");
    if (file.size() < kDescriptionSize)
        return cutShort;
    out.description = textAt(file.first(kDescriptionSize));
    out.size = kDescriptionSize;

    std::array<std::span<const uint8_t>, 5> parts;
    for (auto &part : parts) {
        if (file.size() - out.size < 2)
            return cutShort;
        const size_t size = readLE16(&file[out.size]);
        out.size += 2;
        if (file.size() - out.size < size)
            return cutShort;
        part = file.subspan(out.size, size);
        out.size += size;
    }
    const auto [state, figures, items, events, starts] = parts;

    if (state.size() != kStateSize || figures.size() % kFigureSize != 0)
        return Error::fail("this isn't a game saved by interpreter 2.915");
    readState(state, out);
    for (size_t at = 0; at < figures.size(); at += kFigureSize)
        out.figures.push_back(readFigure(figures.subspan(at, kFigureSize)));
    if (Error err = parseItems(items, out.items))
        return err;
    if (Error err = readEvents(events, readLE16(&state[kEventsUsed - kStateStart]), out.events))
        return err;
    for (size_t at = 0; at + kStartSize <= starts.size(); at += kStartSize) {
        const uint16_t logic = readLE16(&starts[at]);
        if (logic == kStartsEnd)
            break;
        out.starts.push_back({logic, readLE16(&starts[at + 2])});
    }
    return Error::success();
}

} // namespace reluva::agi
