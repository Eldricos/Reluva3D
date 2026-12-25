// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading and writing a saved game (docs/engines/agi/games/mumg/formats/save.md),
// as the interpreter does (0x2510, 0x2751).

#include "engines/agi/formats/save.h"

#include "common/bytes.h"

#include <algorithm>
#include <limits>
#include <string_view>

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
constexpr size_t kBlock = 0x131;
constexpr size_t kPlayerControl = 0x139;
constexpr size_t kPictureNumber = 0x13b;
constexpr size_t kBlockThere = 0x13d;
constexpr size_t kUnknown = 0x13f;
constexpr size_t kMostEvents = 0x141;
constexpr size_t kEventsUsed = 0x143;
constexpr size_t kKeys = 0x145;
constexpr size_t kKeyCount = 39;
constexpr size_t kStrings = 0x20d;
constexpr size_t kStringSize = 40;
constexpr size_t kForeground = 0x5cd;
constexpr size_t kBackground = 0x5cf;
constexpr size_t kBothColours = 0x5d1;
constexpr size_t kTyping = 0x5d3;
constexpr size_t kTypingRow = 0x5d5;
constexpr size_t kCursor = 0x5d7;
constexpr size_t kStatusShown = 0x5d9;
constexpr size_t kStatusRow = 0x5db;
constexpr size_t kPictureRow = 0x5dd;
constexpr size_t kPictureEnd = 0x5df;

// The colours of black letters on white: the background's, and both together (0x77d2, 0x7728).
constexpr uint16_t kWhiteBackground = 0xff;
constexpr uint16_t kBlackOnWhite = 0x8f;
// How many rows of letters are from the picture's first to the one after it (0x7815).
constexpr int kPictureRows = 21;
// What the word at 0x13f always is.
constexpr uint16_t kUnknownValue = 15;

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
    if (word(kBlockThere))
        out.block = {word(kBlock), word(kBlock + 2), word(kBlock + 4), word(kBlock + 6)};
    out.playerControl = word(kPlayerControl) != 0;
    out.picture = word(kPictureNumber);
    for (size_t i = 0; i < kKeyCount; ++i)
        if (const uint16_t key = word(kKeys + i * 4))
            out.keys.push_back({key, word(kKeys + i * 4 + 2)});
    out.mostEvents = word(kMostEvents);
    for (size_t i = 0; i < out.strings.size(); ++i)
        out.strings[i] = textAt(at(kStrings + i * kStringSize, kStringSize));
    out.text.foreground = word(kForeground);
    out.text.onWhite = word(kBackground) != 0;
    out.text.typing = word(kTyping) != 0;
    out.text.typingRow = word(kTypingRow);
    out.text.cursor = char(at(kCursor, 1)[0]);
    out.text.statusShown = word(kStatusShown) != 0;
    out.text.statusRow = word(kStatusRow);
    out.text.pictureRow = word(kPictureRow);
}

// Where a figure's fields are in its record.
constexpr size_t kLastPlace = 0x16;
constexpr size_t kSize = 0x1a;
constexpr size_t kFigureFlags = 0x25;
constexpr size_t kTold = 0x27;

SavedFigure readFigure(std::span<const uint8_t> record) {
    SavedFigure figure;
    figure.stepTime = record[0x0];
    figure.stepsLeft = record[0x1];
    figure.number = record[0x2];
    figure.x = readLE16(&record[0x3]);
    figure.y = readLE16(&record[0x5]);
    figure.view = record[0x7];
    figure.loop = record[0xa];
    figure.cel = record[0xe];
    figure.lastX = readLE16(&record[kLastPlace]);
    figure.lastY = readLE16(&record[kLastPlace + 2]);
    figure.width = readLE16(&record[kSize]);
    figure.height = readLE16(&record[kSize + 2]);
    figure.stepSize = record[0x1e];
    figure.celTime = record[0x1f];
    figure.celsLeft = record[0x20];
    figure.direction = record[0x21];
    figure.motion = Motion(record[0x22]);
    figure.cycling = Cycling(record[0x23]);
    figure.priority = record[0x24];
    figure.flags = readLE16(&record[kFigureFlags]);
    std::ranges::copy(record.subspan(kTold, figure.told.size()), figure.told.begin());
    return figure;
}

// False when the file is damaged there.
bool movesAsFiguresDo(const SavedFigure &figure) {
    constexpr uint8_t kMostDirection = 8;
    return figure.direction <= kMostDirection && figure.motion <= Motion::kMoveTo &&
           figure.cycling <= Cycling::kBackward;
}

void writeFigure(const SavedFigure &figure, std::span<uint8_t> record) {
    record[0x0] = figure.stepTime;
    record[0x1] = figure.stepsLeft;
    record[0x2] = figure.number;
    writeLE16(&record[0x3], uint16_t(figure.x));
    writeLE16(&record[0x5], uint16_t(figure.y));
    record[0x7] = figure.view;
    record[0xa] = figure.loop;
    record[0xe] = figure.cel;
    writeLE16(&record[kLastPlace], uint16_t(figure.lastX));
    writeLE16(&record[kLastPlace + 2], uint16_t(figure.lastY));
    writeLE16(&record[kSize], uint16_t(figure.width));
    writeLE16(&record[kSize + 2], uint16_t(figure.height));
    record[0x1e] = figure.stepSize;
    record[0x1f] = figure.celTime;
    record[0x20] = figure.celsLeft;
    record[0x21] = figure.direction;
    record[0x22] = uint8_t(figure.motion);
    record[0x23] = uint8_t(figure.cycling);
    record[0x24] = figure.priority;
    writeLE16(&record[kFigureFlags], figure.flags);
    std::ranges::copy(figure.told, record.begin() + kTold);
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

// Text in a field of its own, cut to leave a 0 after it.
void writeText(std::string_view text, std::span<uint8_t> field) {
    std::ranges::copy(text.substr(0, field.size() - 1), field.begin());
}

size_t lengthOf(const std::vector<SavedEvent> &events) {
    size_t length = 0;
    for (const SavedEvent &event : events)
        length += event.length();
    return length;
}

std::vector<uint8_t> stateOf(const SavedGame &game) {
    std::vector<uint8_t> state(kStateSize);
    const auto at = [&](size_t address, size_t size) { return std::span(state).subspan(address - kStateStart, size); };
    const auto put = [&](size_t address, int value) { writeLE16(at(address, 2).data(), uint16_t(value)); };

    writeText(game.gameId, at(kGameId, kGameIdSize));
    std::ranges::copy(game.variables, at(kVariables, game.variables.size()).begin());
    for (size_t i = 0; i < game.gameFlags.size(); ++i)
        if (game.gameFlags[i])
            at(kFlags + i / 8, 1)[0] |= uint8_t(0x80 >> i % 8);
    writeLE32(at(kTicks, 4).data(), game.ticks);
    put(kHorizon, game.horizon);
    put(kBlock, game.block.left);
    put(kBlock + 2, game.block.top);
    put(kBlock + 4, game.block.right);
    put(kBlock + 6, game.block.bottom);
    put(kBlockThere, !game.block.isEmpty());
    put(kPlayerControl, game.playerControl);
    put(kPictureNumber, game.picture);
    put(kUnknown, kUnknownValue);
    put(kMostEvents, game.mostEvents);
    put(kEventsUsed, int(lengthOf(game.events)));
    for (size_t i = 0; i < std::min(game.keys.size(), kKeyCount); ++i) {
        put(kKeys + i * 4, game.keys[i].key);
        put(kKeys + i * 4 + 2, game.keys[i].controller);
    }
    for (size_t i = 0; i < game.strings.size(); ++i)
        writeText(game.strings[i], at(kStrings + i * kStringSize, kStringSize));
    put(kForeground, game.text.foreground);
    put(kBackground, game.text.onWhite ? kWhiteBackground : 0);
    put(kBothColours, game.text.onWhite ? kBlackOnWhite : game.text.foreground);
    put(kTyping, game.text.typing);
    put(kTypingRow, game.text.typingRow);
    at(kCursor, 1)[0] = uint8_t(game.text.cursor);
    put(kStatusShown, game.text.statusShown);
    put(kStatusRow, game.text.statusRow);
    put(kPictureRow, game.text.pictureRow);
    put(kPictureEnd, game.text.pictureRow + kPictureRows);
    return state;
}

std::vector<uint8_t> itemsOf(const std::vector<Item> &items) {
    constexpr size_t kEntrySize = 3;
    std::vector<uint8_t> list(items.size() * kEntrySize);
    for (size_t i = 0; i < items.size(); ++i) {
        writeLE16(&list[i * kEntrySize], uint16_t(list.size()));
        list[i * kEntrySize + 2] = items[i].room;
        list.insert(list.end(), items[i].name.begin(), items[i].name.end());
        list.push_back(0);
    }
    return list;
}

std::vector<uint8_t> eventsOf(const SavedGame &game) {
    std::vector<uint8_t> list;
    for (const SavedEvent &event : game.events) {
        list.insert(list.end(), {uint8_t(event.kind), event.number});
        if (event.kind == SavedEvent::Kind::kAddToPicture)
            list.insert(list.end(), event.added.begin(), event.added.end());
    }
    list.resize(std::max(list.size(), size_t(game.mostEvents) * kEventSize));
    return list;
}

} // namespace

// 0x8ac4
SaveHeader readSaveHeader(std::span<const uint8_t> file) {
    constexpr size_t kState = kDescriptionSize + 2;
    if (file.size() < kState + kGameIdSize)
        return {};
    return {textAt(file.first(kDescriptionSize)), textAt(file.subspan(kState, kGameIdSize))};
}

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
    if (!std::ranges::all_of(out.figures, movesAsFiguresDo))
        return Error::fail("the saved game has a figure that moves as none does");
    if (Error err = parseItems(items, out.items))
        return err;
    if (events.size() < size_t(out.mostEvents) * kEventSize)
        return cutShort;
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

std::vector<uint8_t> writeSave(const SavedGame &game) {
    if (eventsOf(game).size() > std::numeric_limits<uint16_t>::max())
        return {};
    std::vector<uint8_t> file(kDescriptionSize);
    writeText(game.description, file);
    const auto addWord = [](std::vector<uint8_t> &to, uint16_t value) {
        to.insert(to.end(), {uint8_t(value), uint8_t(value >> 8)});
    };
    const auto addPart = [&](const std::vector<uint8_t> &part) {
        addWord(file, uint16_t(part.size()));
        file.insert(file.end(), part.begin(), part.end());
    };

    addPart(stateOf(game));
    std::vector<uint8_t> figures(game.figures.size() * kFigureSize);
    for (size_t i = 0; i < game.figures.size(); ++i)
        writeFigure(game.figures[i], std::span(figures).subspan(i * kFigureSize, kFigureSize));
    addPart(figures);
    addPart(itemsOf(game.items));
    addPart(eventsOf(game));
    std::vector<uint8_t> starts;
    for (const SavedStart &start : game.starts) {
        addWord(starts, start.logic);
        addWord(starts, start.offset);
    }
    addWord(starts, kStartsEnd);
    addWord(starts, 0);
    addPart(starts);
    return file;
}

} // namespace reluva::agi
