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

constexpr uint8_t kWhite = 15;
constexpr uint8_t kYellow = 14;
constexpr uint8_t kCyan = 3;
constexpr uint8_t kLightRed = 12;
constexpr uint8_t kCgaCyan = 1;
constexpr uint8_t kCgaWhite = 3;

/** Where a line's text is, from kLandmark, and where the program writes it. */
struct Line {
    ProgramText text;
    size_t offset;
    size_t length;
    int x = 0;
    int y = 0;
    uint8_t color = kWhite;
};

// The first of the numbered files' names in a program's data: its texts are as far from it in both releases.
constexpr std::string_view kLandmark = "PAGA?.003"; // with the part's number
constexpr size_t kLengthBefore = 4;                 // each text follows its length and its address, two bytes each

constexpr std::array<Line, 14> kLines1{{{ProgramText::kTrapSpiders, 0xea, 29, 87, 14},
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

constexpr std::array<Line, 29> kLines2{{{ProgramText::kAmulets, 0xbc, 35, 59, 13, kYellow},
                                        {ProgramText::kAmulets, 0xf0, 37, 59, 21, kYellow},
                                        {ProgramText::kAmulets, 0x126, 32, 59, 29, kYellow},
                                        {ProgramText::kAmulets, 0x156, 31, 59, 37, kYellow},
                                        {ProgramText::kAmulets, 0x186, 38, 59, 45, kYellow},
                                        {ProgramText::kAmulets, 0x1bc, 36, 59, 53, kYellow},
                                        {ProgramText::kDreamt, 0x35e, 39, 60, 15},
                                        {ProgramText::kDreamt, 0x396, 36, 60, 24},
                                        {ProgramText::kDreamt, 0x3ca, 35, 60, 33},
                                        {ProgramText::kDreamt, 0x3fe, 38, 60, 42},
                                        {ProgramText::kDreamt, 0x434, 14, 60, 51},
                                        {ProgramText::kDreamtOf, 0x476, 35, 62, 15},
                                        {ProgramText::kDreamtOf, 0x4aa, 34, 62, 24},
                                        {ProgramText::kDreamtOf, 0x4dc, 34, 62, 33},
                                        {ProgramText::kDreamtOf, 0x50e, 36, 62, 42},
                                        {ProgramText::kDreamtOf, 0x542, 31, 62, 51},
                                        {ProgramText::kOnlyADream, 0x572, 28, 80, 19},
                                        {ProgramText::kOnlyADream, 0x59e, 28, 80, 28},
                                        {ProgramText::kOnlyADream, 0x5ca, 30, 80, 37},
                                        {ProgramText::kOnlyADream, 0x5f8, 28, 80, 46},
                                        {ProgramText::kAwake, 0x62a, 33, 75, 33, kYellow},
                                        {ProgramText::kDoorShut, 0x7b6, 29, 82, 10, kYellow},
                                        {ProgramText::kDoorShut, 0x7e4, 28, 82, 18, kYellow},
                                        {ProgramText::kDoorShut, 0x810, 19, 82, 26, kYellow},
                                        {ProgramText::kAmuletDrawing, 0x9e6, 77},
                                        {ProgramText::kPaused, 0xb3e, 11, 145, 10},
                                        {ProgramText::kBonusPoints, 0xb90, 12, 144, 95},
                                        {ProgramText::kFile, 0xdb0, 4},
                                        {ProgramText::kUsed, 0xe02, 4}}};

constexpr std::array<Line, 21> kLines3{{{ProgramText::kRedBallDrawing, 0x2a4, 42},
                                        {ProgramText::kBlueBallDrawing, 0x300, 41},
                                        {ProgramText::kWoken, 0x34a, 38, 75, 29, kCyan},
                                        {ProgramText::kWoken, 0x380, 27, 75, 38, kCyan},
                                        {ProgramText::kPunished, 0x3ac, 34, 73, 29, kCyan},
                                        {ProgramText::kPunished, 0x3de, 24, 73, 38, kCyan},
                                        {ProgramText::kCursed, 0x406, 29, 87, 29, kCyan},
                                        {ProgramText::kCursed, 0x434, 26, 87, 38, kCyan},
                                        {ProgramText::kBecomesDevil, 0x45e, 32, 77, 29, kCyan},
                                        {ProgramText::kBecomesDevil, 0x48e, 32, 77, 38, kCyan},
                                        {ProgramText::kBegone, 0x4be, 32, 80, 29, kCyan},
                                        {ProgramText::kBegone, 0x4ee, 30, 80, 38, kCyan},
                                        {ProgramText::kSleeper, 0x51c, 7, 91, 42, kCyan},
                                        {ProgramText::kDoorShut, 0x534, 32, 76, 10, kCyan},
                                        {ProgramText::kDoorShut, 0x564, 31, 76, 18, kCyan},
                                        {ProgramText::kDoorShut, 0x594, 30, 76, 26, kCyan},
                                        {ProgramText::kPaused, 0x80c, 11, 145, 10},
                                        {ProgramText::kBonusPoints, 0x838, 12, 144, 95},
                                        {ProgramText::kWarpBonus, 0x848, 11, 148, 95},
                                        {ProgramText::kFile, 0xaa4, 4},
                                        {ProgramText::kUsed, 0xaf6, 4}}};

std::span<const Line> linesOf(int part) {
    if (part == 1)
        return kLines1;
    if (part == 2)
        return kLines2;
    return part == 3 ? std::span<const Line>(kLines3) : std::span<const Line>();
}

bool isText(uint8_t character) {
    return character >= ' ' && character < 0x7f;
}

/** A program's texts, from kLandmark on. */
class Data {
public:
    Error open(int part, std::span<const uint8_t> file) {
        _program.assign(file.begin(), file.end());
        if (isLzexe(file))
            if (Error err = unpackLzexe(file, _program))
                return err;
        std::string landmarkOfPart(kLandmark);
        std::ranges::replace(landmarkOfPart, '?', char('0' + part));
        const auto landmark = std::ranges::search(_program, landmarkOfPart);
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

Error ProgramTexts::read(int part, std::span<const uint8_t> file) {
    _texts = {};
    Data data;
    if (Error err = data.open(part, file))
        return err;
    decltype(_texts) texts;
    for (const Line &line : linesOf(part)) {
        std::string text;
        if (Error err = data.read(line.offset, line.length, text))
            return err;
        std::vector<MessageLine> &lines = texts.at(size_t(line.text));
        if (!lines.empty())
            lines.back().last = false;
        lines.push_back(
            {std::move(text), line.x, line.y, line.color, line.color == kWhite ? kCgaWhite : kCgaCyan, true});
    }
    _texts = std::move(texts);
    return Error::success();
}

Error TitleTexts::read(int part, std::span<const uint8_t> file) {
    *this = {};
    Data data;
    if (Error err = data.open(part, file))
        return err;
    TitleTexts texts;
    constexpr std::array<size_t, 3> kPressEnter{0x220, 0x230, 0x20e};
    constexpr std::array<size_t, 3> kScores{0x696, 0x668, 0x64e}; // the players, and then "your score"
    const size_t scores = kScores.at(size_t(part - 1));
    const std::array<std::tuple<size_t, size_t, std::string *>, 7> places{
        {{kPressEnter.at(size_t(part - 1)), 13, &texts.pressEnter},
         {scores + 0x48, 15, &texts.yourScore},
         {scores, 13, &texts.bestPlayers[0]},
         {scores + 0x12, 14, &texts.bestPlayers[1]},
         {scores + 0x24, 10, &texts.bestPlayers[2]},
         {scores + 0x32, 7, &texts.bestPlayers[3]},
         {scores + 0x3e, 5, &texts.bestPlayers[4]}}};
    for (const auto &[offset, length, text] : places)
        if (Error err = data.read(offset, length, *text))
            return err;
    *this = std::move(texts);
    return Error::success();
}

Error EndingTexts::read(std::span<const uint8_t> file) {
    *this = {};
    Data data;
    if (Error err = data.open(3, file))
        return err;
    EndingTexts texts;
    struct Place {
        size_t offset;
        size_t length;
        int x;
        int y;
        uint8_t color;
        MessageLine *line;
    };
    for (const Place &place :
         {Place{0xd6, 27, 85, 13, kYellow, &texts.silence}, Place{0xfe, 32, 66, 13, kYellow, &texts.moreSilence},
          Place{0x208, 21, 104, 13, kYellow, &texts.stunnedSilence}, Place{0x1f8, 11, 19, 98, kWhite, &texts.maria},
          Place{0x818, 16, 200, 133, kLightRed, &texts.scream}}) {
        *place.line = {"", place.x, place.y, place.color, kCgaWhite, true};
        if (Error err = data.read(place.offset, place.length, place.line->text))
            return err;
    }
    *this = std::move(texts);
    return Error::success();
}

} // namespace reluva::paganitzu
