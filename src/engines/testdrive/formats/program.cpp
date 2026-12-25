// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/formats/program.h"

#include "common/bytes.h"
#include "common/dos_exe.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <optional>

namespace reluva::testdrive {

namespace {

using Bytes = std::span<const uint8_t>;

constexpr uint8_t kRoadEnd = 0xff;
constexpr size_t kKindSize = 4;

// Where the five roads and their kinds are, from the data segment's start.
struct RoadTables {
    Bytes data; // the data segment
    std::array<size_t, Program::kStages> start{};
    std::array<size_t, Program::kStages> length{};
    size_t kinds = 0;
};

// The words at `at`, if they could be where the five roads start: the roads
// are one after another, each ended by 0xff, and these words follow the last.
// That tells where the data segment starts, which the words count from.
std::optional<RoadTables> roadsBefore(Bytes image, size_t at) {
    constexpr size_t kParagraph = 16;
    RoadTables tables;
    for (size_t i = 0; i < Program::kStages; ++i)
        tables.start[i] = readLE16(&image[at + i * 2]);
    if (std::ranges::adjacent_find(tables.start, std::greater_equal()) != tables.start.end())
        return {};
    size_t last = at - 1;
    while (last > 0 && image[last - 1] != kRoadEnd)
        last--;
    if (last < tables.start.back() || (last - tables.start.back()) % kParagraph != 0)
        return {};
    tables.data = image.subspan(last - tables.start.back());
    for (size_t i = 0; i < Program::kStages; ++i) {
        const size_t end = i + 1 < Program::kStages ? tables.start[i + 1] : at - (image.size() - tables.data.size());
        tables.length[i] = end - 1 - tables.start[i];
        const Bytes road = tables.data.subspan(tables.start[i], tables.length[i]);
        if (road.empty() || tables.data[end - 1] != kRoadEnd ||
            std::ranges::any_of(road, [](uint8_t kind) { return kind >= Program::kRoadKinds; }))
            return {};
    }
    // The kinds end where the first road starts.
    if (tables.start[0] < Program::kRoadKinds * kKindSize)
        return {};
    tables.kinds = tables.start[0] - Program::kRoadKinds * kKindSize;
    return tables;
}

bool readKinds(const RoadTables &tables, Program &out) {
    constexpr int kSharpest = 20;
    constexpr std::array kSlopes = {0, 8, 16, 32, 64};
    for (size_t i = 0; i < Program::kRoadKinds; ++i) {
        const auto field = [&](size_t n) { return int(int8_t(tables.data[tables.kinds + i * kKindSize + n])); };
        out.roadKinds[i] = {field(0), field(1), field(2), field(3)};
        if (std::abs(out.roadKinds[i].curve) > kSharpest ||
            std::ranges::find(kSlopes, std::abs(out.roadKinds[i].slope)) == kSlopes.end())
            return false;
    }
    return true;
}

bool findRoads(Bytes image, Program &out, Bytes &data) {
    constexpr size_t kStarts = Program::kStages * 2;
    for (size_t at = 1; at + kStarts <= image.size(); ++at) {
        if (image[at - 1] != kRoadEnd)
            continue;
        const std::optional<RoadTables> tables = roadsBefore(image, at);
        if (!tables || !readKinds(*tables, out))
            continue;
        for (size_t i = 0; i < Program::kStages; ++i) {
            const Bytes road = tables->data.subspan(tables->start[i], tables->length[i]);
            out.roads[i].assign(road.begin(), road.end());
        }
        data = tables->data;
        return true;
    }
    return false;
}

// Where each letter is, by ASCII: nothing for the 32 control codes, then one
// letter after another from the space on.
bool findLetters(Bytes data, Program &out) {
    constexpr size_t kControls = 32;
    constexpr size_t kLetter = 8;
    constexpr size_t kLeast = 'z' - ' ' + 1;
    size_t none = 0; // words of 0 before
    for (size_t at = 0; at + out.letters.size() * 2 <= data.size(); at += 2) {
        const auto word = [&](size_t i) { return size_t(readLE16(&data[at + i * 2])); };
        const size_t first = word(0);
        if (first == 0) {
            none++;
            continue;
        }
        size_t count = 0;
        if (none >= kControls)
            while (kControls + count < out.letters.size() && word(count) == first + count * kLetter)
                count++;
        none = 0;
        if (count < kLeast || first + count * kLetter > data.size())
            continue;
        for (size_t i = 0; i < count; ++i)
            std::copy_n(&data[first + i * kLetter], kLetter, out.letters[kControls + i].begin());
        return true;
    }
    return false;
}

// Sixteen colours and a black border. The EGA's usual ones, which the
// program sets up the screen with, are there too.
bool findPalette(Bytes data, Program &out) {
    constexpr size_t kBorder = 16;
    constexpr uint8_t kNotColour = 0xe8;
    constexpr size_t kMostDifferent = 14; // at least so many
    constexpr std::array<uint8_t, 16> kUsual = {0, 1, 2, 3, 4, 5, 6, 7, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17};
    for (size_t at = 0; at + kBorder < data.size(); ++at) {
        const Bytes colours = data.subspan(at, kBorder);
        if (colours[0] != 0 || data[at + kBorder] != 0 ||
            std::ranges::any_of(colours, [](uint8_t c) { return (c & kNotColour) != 0; }) ||
            std::ranges::equal(colours, kUsual))
            continue;
        std::ranges::copy(colours, out.palette.begin());
        std::array<uint8_t, 16> sorted = out.palette;
        std::ranges::sort(sorted);
        if (size_t(std::ranges::unique(sorted).begin() - sorted.begin()) >= kMostDifferent)
            return true;
    }
    return false;
}

// Silence, then notes that each fall short of the one before by about a
// semitone, for six octaves and more; the highest are all alike.
bool findNotes(Bytes data, Program &out) {
    constexpr size_t kLeast = 72;
    constexpr size_t kMost = 128; // a note is a byte below that
    constexpr double kSemitone = 1.0594630943592953;
    constexpr double kNear = 0.01;
    const auto word = [&](size_t at) { return readLE16(&data[at]); };
    for (size_t at = 0; at + kMost * 2 <= data.size(); ++at) {
        if (word(at) != 0)
            continue;
        size_t count = 1;
        while (count < kMost) {
            const double ratio = word(at + count * 2) / std::max(1.0, double(word(at + count * 2 + 2)));
            if (ratio < kSemitone - kNear || ratio > kSemitone + kNear)
                break;
            count++;
        }
        if (count < kLeast)
            continue;
        out.noteDivisors = {0};
        for (size_t i = 1; i < kMost && word(at + i * 2) != 0; ++i)
            out.noteDivisors.push_back(word(at + i * 2));
        return true;
    }
    return false;
}

// Some tables look like nothing else, so they're found by the code that
// reads them, in which kAny is a byte that could be anything.
constexpr int kAny = -1;

// The next code in `image` like that, and what's after it is left there; empty if there's none.
Bytes nextCode(Bytes &image, std::span<const int> like) {
    for (; image.size() >= like.size(); image = image.subspan(1)) {
        const Bytes code = image.first(like.size());
        if (std::ranges::equal(code, like, [](uint8_t byte, int as) { return as == kAny || byte == as; })) {
            image = image.subspan(like.size());
            return code;
        }
    }
    return {};
}

// The driving's random numbers (0x8bb0): it counts a word down, keeps the
// low byte of that, and takes the number there from a table.
bool findRandoms(Bytes image, Bytes data, Program &out) {
    constexpr std::array kCode = {0xff, 0x0e, kAny, kAny, 0x8b, 0x36, kAny, kAny,
                                  0x81, 0xe6, 0xff, 0x00, 0x8a, 0x84, kAny, kAny};
    constexpr size_t kPlace = 2;
    constexpr size_t kPlaceAgain = 6;
    constexpr size_t kTable = 14;
    for (Bytes code = nextCode(image, kCode); !code.empty(); code = nextCode(image, kCode)) {
        const size_t table = readLE16(&code[kTable]);
        if (readLE16(&code[kPlace]) != readLE16(&code[kPlaceAgain]) || table + out.randoms.size() > data.size())
            continue;
        std::copy_n(&data[table], out.randoms.size(), out.randoms.begin());
        return true;
    }
    return false;
}

// By 0x29fc: it takes one of 16 pairs of bytes, and goes on if the first is below 6.
bool findCliffMarks(Bytes image, Bytes data, Program &out) {
    constexpr std::array kCode = {0x83, 0xe3, 0x1e, 0x8b, 0x87, kAny, kAny, 0x3c, CliffMark::kKinds, 0x73};
    constexpr size_t kTable = 5;
    const Bytes code = nextCode(image, kCode);
    if (code.empty() || readLE16(&code[kTable]) + out.cliffMarks.size() * 2 > data.size())
        return false;
    const Bytes table = data.subspan(readLE16(&code[kTable]));
    for (size_t i = 0; i < out.cliffMarks.size(); ++i)
        out.cliffMarks[i] = {table[i * 2], table[i * 2 + 1]};
    return true;
}

// By 0x3991: how many lines there are at each moment, and a list of where
// each list of points is. A point is a byte across, in twos, and a byte
// down. The first list is a middle and what its lines go out to (0x3942),
// and the others two points to a line.
bool findCracks(Bytes image, Bytes data, Program &out) {
    constexpr std::array kCode = {0x8a, 0x97, kAny, kAny, 0x32, 0xf6, 0xd1, 0xe3, 0x8b, 0x9f, kAny, kAny, 0xbe, 0, 0};
    constexpr size_t kCounts = 2;
    constexpr size_t kLists = 10;
    const Bytes code = nextCode(image, kCode);
    if (code.empty())
        return false;
    const size_t counts = readLE16(&code[kCounts]);
    const size_t lists = readLE16(&code[kLists]);
    if (counts + Program::kCracks > data.size() || lists + Program::kCracks * 2 > data.size())
        return false;
    for (size_t i = 0; i < Program::kCracks; ++i) {
        const size_t list = readLE16(&data[lists + i * 2]);
        const size_t points = i == 0 ? data[counts] + 1U : data[counts + i] * 2U;
        if (list + points * 2 > data.size())
            return false;
        const auto point = [&](size_t n) { return Point(data[list + n * 2] * 2, data[list + n * 2 + 1]); };
        out.cracks[i].clear();
        for (size_t line = 0; line < data[counts + i]; ++line)
            out.cracks[i].push_back(i == 0 ? Line{point(0), point(line + 1)}
                                           : Line{point(line * 2), point(line * 2 + 1)});
    }
    return true;
}

// By 0x34d9 and 0x34fd: each is put in the middle of a row of the road's
// picture, in colour 3 on 0.
bool findArrivals(Bytes image, Bytes data, Program &out) {
    constexpr std::array kCode = {0xb8, 0, 0,    0x50, 0xb8, 3,    0,    0x50, 0xe8, kAny, kAny, 0x83,
                                  0xc4, 4, 0xb8, 0x50, 0,    0x50, 0xb8, kAny, kAny, 0x50, 0xe8};
    constexpr size_t kText = 19;
    constexpr size_t kLongest = 40; // the screen's width
    for (std::string *text : {&out.toGasStation, &out.toDealership}) {
        const Bytes code = nextCode(image, kCode);
        if (code.empty() || readLE16(&code[kText]) >= data.size())
            return false;
        const Bytes start = data.subspan(readLE16(&code[kText]));
        const auto end = std::ranges::find(start, 0);
        if (end == start.end() || end - start.begin() > ptrdiff_t(kLongest) ||
            std::any_of(start.begin(), end, [&](uint8_t letter) { return letter >= out.letters.size(); }))
            return false;
        text->assign(start.begin(), end);
    }
    return true;
}

} // namespace

Error readProgram(std::span<const uint8_t> file, Program &out) {
    out = {};
    DosProgram program;
    if (Error err = readDosProgram(file, program))
        return err;
    Bytes data;
    if (!findRoads(program.image, out, data))
        return Error::fail("the roads aren't in the program");
    if (!findLetters(data, out) || !findPalette(data, out) || !findNotes(data, out) ||
        !findRandoms(program.image, data, out))
        return Error::fail("the letters, colours, notes or random numbers aren't in the program");
    if (!findCliffMarks(program.image, data, out) || !findCracks(program.image, data, out) ||
        !findArrivals(program.image, data, out))
        return Error::fail("what's drawn along the road isn't in the program");
    return Error::success();
}

Color egaColor(uint8_t bits) {
    constexpr uint8_t kBrown = 6;
    // The screens of the time showed dark yellow as brown.
    if ((bits & 0x17) == kBrown)
        return {0xaa, 0x55, 0};
    const auto level = [&](int bit) { return uint8_t((bits >> bit & 1 ? 0xaa : 0) + (bits & 0x10 ? 0x55 : 0)); };
    return {level(2), level(1), level(0)};
}

} // namespace reluva::testdrive
