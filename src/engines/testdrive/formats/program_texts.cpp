// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/formats/program_texts.h"

#include "common/bytes.h"
#include "engines/testdrive/formats/code_search.h"

#include <algorithm>
#include <optional>

namespace reluva::testdrive {

namespace {

using Bytes = std::span<const uint8_t>;

constexpr size_t kLongest = 40; // the screen's width

std::optional<std::string> textAt(Bytes data, size_t at) {
    constexpr uint8_t kLetters = 128;
    if (at >= data.size())
        return {};
    const Bytes start = data.subspan(at);
    const auto end = std::ranges::find(start, 0);
    if (end == start.end() || end - start.begin() > ptrdiff_t(kLongest) ||
        std::any_of(start.begin(), end, [](uint8_t letter) { return letter >= kLetters; }))
        return {};
    return std::string(start.begin(), end);
}

/** A place in the code from which one text after another is looked for. */
class TextSearch {
public:
    TextSearch(Bytes image, Bytes data) : _image(image), _rest(image), _data(data) {}

    /** The next code like that, which has a text's place at `at`. */
    bool find(std::span<const int> like, size_t at, std::string &out) {
        _code = nextCode(_rest, like);
        const std::optional<std::string> text = _code.empty() ? std::nullopt : textAt(_data, readLE16(&_code[at]));
        out = text.value_or("");
        return text.has_value();
    }
    /** Three texts, whose places are in a table that the code last found has the place of at `at`. */
    template<class Take>
    bool takeTable(size_t at, const Take &take) const {
        const size_t table = readLE16(&_code[at]);
        for (size_t i = 0; i < ProgramTexts::kRemarks; ++i) {
            const size_t entry = table + i * 2;
            const std::optional<std::string> text =
                entry + 2 > _data.size() ? std::nullopt : textAt(_data, readLE16(&_data[entry]));
            if (!text)
                return false;
            take(i, *text);
        }
        return true;
    }
    Bytes code() const { return _code; }
    /** Where the call right after the code last found goes, from the image's start. */
    uint16_t callAfter() const { return callAt(size_t(_rest.data() - _image.data()) - 1); }
    /** Where the call at `at` goes; 0 if it's cut off. */
    uint16_t callAt(size_t at) const {
        constexpr size_t kCall = 3;
        return at + kCall <= _image.size() ? uint16_t(at + kCall + readLE16(&_image[at + 1])) : uint16_t(0);
    }

private:
    Bytes _image;
    Bytes _rest;
    Bytes _data;
    Bytes _code;
};

// By 0x34d9 and 0x34fd: each is put in the middle of a row of the road's
// picture, in colour 3 on 0. That gives away the routine that puts a text there.
bool findArrivals(Bytes image, Bytes data, ProgramTexts &out, uint16_t &drawCentred) {
    constexpr std::array kCode = {0xb8, 0, 0,    0x50, 0xb8, 3,    0,    0x50, 0xe8, kAny, kAny, 0x83,
                                  0xc4, 4, 0xb8, 0x50, 0,    0x50, 0xb8, kAny, kAny, 0x50, 0xe8};
    constexpr size_t kText = 19;
    TextSearch search(image, data);
    for (std::string *text : {&out.toGasStation, &out.toDealership}) {
        if (!search.find(kCode, kText, *text))
            return false;
        drawCentred = search.callAfter();
    }
    return true;
}

// Every text put in the middle of a row, in the code's order: its row and
// its place are given one after the other.
std::vector<CentredLine> centredLines(Bytes image, Bytes data, uint16_t drawCentred) {
    constexpr std::array kText = {0xb8, kAny, kAny, 0x50, 0xe8};
    constexpr std::array kRow = {0xb8, kAny, 0, 0x50};
    constexpr std::array kTopRow = {0x2b, 0xc0, 0x50};
    const auto isLike = [](Bytes code, std::span<const int> like) { return !nextCode(code, like).empty(); };
    const TextSearch calls(image, data);
    std::vector<CentredLine> out;
    for (size_t at = kRow.size(); at + kText.size() + 2 <= image.size(); ++at) {
        if (!isLike(image.subspan(at, kText.size()), kText) || calls.callAt(at + kText.size() - 1) != drawCentred)
            continue;
        const std::optional<std::string> text = textAt(data, readLE16(&image[at + 1]));
        const Bytes row = image.subspan(at - kRow.size(), kRow.size());
        if (!text)
            continue;
        if (isLike(row, kRow))
            out.push_back({row[1], *text});
        else if (isLike(row.subspan(1), kTopRow))
            out.push_back({0, *text});
    }
    return out;
}

bool takeCentredLines(const std::vector<CentredLine> &lines, ProgramTexts &out) {
    constexpr size_t kHeadings = 4;
    constexpr size_t kLeastCredits = 5;
    const std::array kBefore = {&out.leave,        &out.sameCar,      &out.newCar,    &out.joystickKeys,
                                &out.qualified[0], &out.qualified[1], &out.bestScores};
    const auto end = std::ranges::find(lines, out.toGasStation, &CentredLine::text);
    if (end - lines.begin() < ptrdiff_t(kBefore.size() + kLeastCredits))
        return false;
    for (size_t i = 0; i < kBefore.size(); ++i)
        *kBefore[i] = lines[i];
    const auto headings = lines.begin() + ptrdiff_t(kBefore.size());
    const auto names = headings + ptrdiff_t(kHeadings);
    out.creditHeadings.assign(headings, names);
    out.credits.assign(names, end);
    return true;
}

// By 0x1b36, from the slowest pace to it, the fastest, and on from there.
bool findRemarks(TextSearch &search, ProgramTexts &out) {
    constexpr std::array kTables = {0xd1, 0xe6, 0x8b, 0x84, kAny, kAny, 0x89, 0x46, 0xfe, 0x8b, 0x84, kAny, kAny};
    constexpr size_t kFirstLine = 4;
    constexpr size_t kSecondLine = 11;
    for (const size_t pace : {4, 0, 1, 2, 3}) {
        std::string first;
        auto &remarks = out.remarks[pace];
        search.find(kTables, kFirstLine, first);
        if (search.code().empty() ||
            !search.takeTable(kFirstLine, [&](size_t i, const std::string &text) { remarks[i][0] = text; }) ||
            !search.takeTable(kSecondLine, [&](size_t i, const std::string &text) { remarks[i][1] = text; }))
            return false;
    }
    return true;
}

// By 0x1c1a and what follows it: C's sprintf is given each.
bool findReport(TextSearch &search, ProgramTexts &out) {
    constexpr std::array kPrinted = {0xb8, kAny, kAny, 0x50, 0x8d, 0x46, 0xac, 0x50, 0xe8};
    constexpr std::array kOneMinute = {0x50, 0xb8, kAny, kAny, 0xeb};
    constexpr std::array kWarnings = {0xd1, 0xe3, 0xff, 0xb7, kAny, kAny};
    constexpr std::array kPressKey = {0x83, 0xc4, 2, 0xb8, kAny, kAny, 0x50, 0xe8};
    std::string first;
    if (!search.find(kPrinted, 1, out.average) || !search.find(kPrinted, 1, out.minutes) ||
        !search.find(kOneMinute, 2, out.oneMinute) || !search.find(kPrinted, 1, out.seconds) ||
        !search.find(kPrinted, 1, out.worth) || !search.find(kPrinted, 1, out.points))
        return false;
    search.find(kWarnings, 4, first);
    return !search.code().empty() &&
           search.takeTable(4, [&](size_t i, const std::string &text) { out.warnings[i] = text; }) &&
           search.find(kPressKey, 4, out.pressKey);
}

} // namespace

bool findTexts(std::span<const uint8_t> image, std::span<const uint8_t> data, ProgramTexts &out) {
    // By 0x150a and 0x1832.
    constexpr std::array kEnterName = {0xb8, kAny, 0,    0x50, 0xb8, kAny, 0, 0x50, 0xb8, kAny, kAny,
                                       0x50, 0xe8, kAny, kAny, 0x83, 0xc4, 6, 0xb8, 0xff, 0xff};
    constexpr std::array kYourScore = {0xff, 0x36, kAny, kAny, 0xff, 0x36, kAny, kAny, 0xb8,
                                       kAny, kAny, 0x50, 0x8d, 0x46, 0xb0, 0x50, 0xe8};
    constexpr size_t kText = 9;
    uint16_t drawCentred = 0;
    TextSearch search(image, data);
    return findArrivals(image, data, out, drawCentred) &&
           takeCentredLines(centredLines(image, data, drawCentred), out) &&
           search.find(kEnterName, kText, out.enterName) && search.find(kYourScore, kText, out.yourScore) &&
           findRemarks(search, out) && findReport(search, out);
}

std::string withNumbers(std::string_view text, std::initializer_list<int> numbers) {
    std::string out;
    const auto *number = numbers.begin();
    for (size_t at = 0; at < text.size(); ++at) {
        const size_t end = text[at] == '%' ? text.find('d', at) : std::string_view::npos;
        if (end == std::string_view::npos) {
            out += text[at];
            continue;
        }
        size_t width = 0;
        for (const char c : text.substr(at + 1, end - at - 1))
            if (c >= '0' && c <= '9')
                width = std::min(width * 10 + size_t(c - '0'), kLongest);
        const std::string digits = number == numbers.end() ? "" : std::to_string(*number++);
        out.append(width - std::min(width, digits.size()), text[at + 1] == '0' ? '0' : ' ');
        out += digits;
        at = end;
    }
    return out;
}

} // namespace reluva::testdrive
