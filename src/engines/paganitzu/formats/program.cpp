// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/formats/program.h"

#include "common/bytes.h"
#include "common/lzexe.h"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <tuple>
#include <utility>

namespace reluva::paganitzu {

namespace {

/** Where a line's text is, from kLandmark, and where the program writes it. */
struct Line {
    ProgramText text;
    size_t offset;
    size_t length;
    int x = 0;
    int y = 0;
};

// The first of the numbered files' names in a program's data: its texts are as far from it in both releases.
constexpr std::string_view kLandmark = "PAGA1.003";
constexpr size_t kLengthBefore = 4; // each text follows its length and its address, two bytes each

constexpr std::array<Line, 14> kLines{{{ProgramText::kTrapSpiders, 0xea, 29, 87, 14},
                                       {ProgramText::kTrapSpiders, 0x118, 21, 123, 23},
                                       {ProgramText::kUseBoulders, 0x140, 27, 95, 14},
                                       {ProgramText::kUseBoulders, 0x16c, 15, 131, 23},
                                       {ProgramText::kDoorShut, 0x322, 29, 82, 10},
                                       {ProgramText::kDoorShut, 0x350, 28, 82, 18},
                                       {ProgramText::kDoorShut, 0x37c, 19, 82, 26},
                                       {ProgramText::kHairGrows, 0x3a8, 29, 85, 10},
                                       {ProgramText::kHairGrows, 0x3d6, 27, 85, 18},
                                       {ProgramText::kHairGrows, 0x402, 19, 85, 26},
                                       {ProgramText::kPaused, 0x63c, 11, 145, 10},
                                       {ProgramText::kBonusPoints, 0x678, 12, 144, 95},
                                       {ProgramText::kFile, 0x7b8, 4},
                                       {ProgramText::kUsed, 0x80a, 4}}};

constexpr int kWhite = 15;
constexpr int kCgaWhite = 3;

bool isText(uint8_t character) {
    return character >= ' ' && character < 0x7f;
}

/** A program's texts, from kLandmark on. */
class Data {
public:
    Error open(std::span<const uint8_t> file) {
        _program.assign(file.begin(), file.end());
        if (isLzexe(file))
            if (Error err = unpackLzexe(file, _program))
                return err;
        const auto landmark = std::ranges::search(_program, kLandmark);
        if (landmark.empty())
            return Error::fail("isn't the game's program");
        _start = size_t(landmark.begin() - _program.begin());
        return Error::success();
    }

    Error read(size_t offset, size_t length, std::string &out) const {
        const std::span<const uint8_t> data = std::span(_program).subspan(_start);
        if (offset + length > data.size() || readLE16(&data[offset - kLengthBefore]) != length)
            return Error::fail("has its texts elsewhere");
        const std::span<const uint8_t> text = data.subspan(offset, length);
        if (!std::ranges::all_of(text, isText))
            return Error::fail("has something else where its texts are");
        out.assign(text.begin(), text.end());
        return Error::success();
    }

private:
    std::vector<uint8_t> _program;
    size_t _start = 0;
};

} // namespace

Error ProgramTexts::read(std::span<const uint8_t> file) {
    _texts = {};
    Data data;
    if (Error err = data.open(file))
        return err;
    decltype(_texts) texts;
    for (const Line &line : kLines) {
        std::string text;
        if (Error err = data.read(line.offset, line.length, text))
            return err;
        std::vector<MessageLine> &lines = texts.at(size_t(line.text));
        if (!lines.empty())
            lines.back().last = false;
        lines.push_back({std::move(text), line.x, line.y, kWhite, kCgaWhite, true});
    }
    _texts = std::move(texts);
    return Error::success();
}

Error TitleTexts::read(std::span<const uint8_t> file) {
    *this = {};
    Data data;
    if (Error err = data.open(file))
        return err;
    TitleTexts texts;
    const std::array<std::tuple<size_t, size_t, std::string *>, 7> places{{{0x220, 13, &texts.pressEnter},
                                                                           {0x6de, 15, &texts.yourScore},
                                                                           {0x696, 13, &texts.bestPlayers[0]},
                                                                           {0x6a8, 14, &texts.bestPlayers[1]},
                                                                           {0x6ba, 10, &texts.bestPlayers[2]},
                                                                           {0x6c8, 7, &texts.bestPlayers[3]},
                                                                           {0x6d4, 5, &texts.bestPlayers[4]}}};
    for (const auto &[offset, length, text] : places)
        if (Error err = data.read(offset, length, *text))
            return err;
    *this = std::move(texts);
    return Error::success();
}

} // namespace reluva::paganitzu
