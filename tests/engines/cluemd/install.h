// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Clue: Master Detective install made up for tests: its files by name, in
// the game's formats, with nothing of the game's in them.

#include "tests/support/zip_writer.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace reluva::test {

/** What the made-up program has for the messages Reluva asks for (cluemd::Message), and "message 0" and on for the rest. */
///@{
constexpr const char *kCluemdNewGame = "[3][|Once more ?|][Yes|No]";
constexpr const char *kCluemdQuit = "[3][|Enough ?|][Yes|No]";
constexpr const char *kCluemdExit = "[ Back ]";
constexpr const char *kCluemdStart = "[ Begin ]";
constexpr const char *kCluemdTooFew = "[3][|Not enough|of you.][Fine]";
constexpr const char *kCluemdAccuse = "[3][|Is it so ?|][Yes|No]";
constexpr const char *kCluemdStopBehind = "|Wait for ";
constexpr const char *kCluemdStopBehindEnd = " there?][Yes|No]";
constexpr const char *kCluemdStartsGame = "|goes first.][Ok]";
constexpr const char *kCluemdYourTurn = "|goes on.][Ok]";
constexpr const char *kCluemdWrong = "[0][|It is not.][Ok]";
constexpr const char *kCluemdReplyByHand = "|picks a card.][Ok]";
constexpr const char *kCluemdNobody = "Not one|";
constexpr const char *kCluemdPassedCard = "of you knows.][Ok]";
constexpr const char *kCluemdSnoops = " peeks|at ";
constexpr const char *kCluemdSuggests = "|blames ";
constexpr const char *kCluemdInThe = "|inside ";
constexpr const char *kCluemdWithThe = "|using ";
constexpr const char *kCluemdAccuses = "|knows: ";
constexpr const char *kCluemdSaid = "|remarks \"";
constexpr const char *kCluemdCongratulations = "[0][|Well done|";
constexpr const char *kCluemdSolved = "|It is indeed.][Ok]";
constexpr const char *kCluemdPrintGame = "[0][|On paper ?|][Yes|No]";
inline std::string cluemdMessage(int i) {
    switch (i) {
    case 1:
        return kCluemdNewGame;
    case 2:
        return kCluemdQuit;
    case 3:
        return kCluemdAccuse;
    case 4:
        return kCluemdExit;
    case 7:
        return kCluemdStart;
    case 14:
        return kCluemdTooFew;
    case 15:
        return kCluemdStopBehind;
    case 16:
        return kCluemdStopBehindEnd;
    case 17:
        return kCluemdStartsGame;
    case 18:
        return kCluemdYourTurn;
    case 19:
        return kCluemdWrong;
    case 21:
        return kCluemdReplyByHand;
    case 22:
        return kCluemdNobody;
    case 23:
        return kCluemdPassedCard;
    case 24:
        return kCluemdSnoops;
    case 25:
        return kCluemdSuggests;
    case 26:
        return kCluemdInThe;
    case 27:
        return kCluemdWithThe;
    case 28:
        return kCluemdAccuses;
    case 37:
        return kCluemdCongratulations;
    case 38:
        return kCluemdSolved;
    case 39:
        return kCluemdPrintGame;
    case 40:
        return kCluemdSaid;
    default:
        return "message " + std::to_string(i);
    }
}
///@}

/**
 * A made-up EGACLUE.EXE, or CGACLUE.EXE: strings named after their table ("suspect 3"), the
 * board's small pictures each all of colour cluemdPieceColour, and a board
 * of places at positions 0 to 191, each with a way to the next, but for
 * those of cluemdWays.
 */
inline uint8_t cluemdPieceColour(int piece, bool cga = false) {
    return uint8_t(cga ? (piece + 1) % 3 + 1 : piece % 15 + 1); // on CGA, never letters just before a zero
}
/** From the Cloak Room (187) along a line of squares, past a room (175) and a place to snoop (166). */
inline std::vector<uint8_t> cluemdWays(size_t place) {
    switch (place) {
    case 187:
        return {120};
    case 122:
        return {123, 175};
    case 123:
        return {122, 124, 166};
    case 166:
        return {123, 125};
    case 175:
        return {122, 126};
    default:
        return {uint8_t((place + 1) % 192)};
    }
}
struct CluemdProgram {
    std::vector<uint8_t> file;
    size_t menusAt = 0; // in the file
    size_t boardAt = 0;
};

inline CluemdProgram cluemdProgram(bool cga = false) {
    using Bytes = std::vector<uint8_t>;
    const auto add16 = [](Bytes &to, size_t v) {
        to.push_back(uint8_t(v));
        to.push_back(uint8_t(v >> 8));
    };
    const auto addString = [](Bytes &to, const std::string &s) {
        to.insert(to.end(), s.begin(), s.end());
        to.push_back(0);
    };

    constexpr size_t kDataSegment = 0x40;
    Bytes code = {0xfa, 0xb8, uint8_t(kDataSegment), 0, 0x8e, 0xd8};
    // The pointers: a glass all colour 6 that shows only its top left pixel,
    // and an arrow all of colour 9 that shows its top line. On CGA the glass
    // shows two, of colour 3, 16 apart, and the arrow is of colour 2.
    if (cga) {
        for (const auto &[line, stays] :
             {std::pair<Bytes, Bytes>{{0xc0, 0, 0, 0, 0xc0}, {0x3f, 0xff, 0xff, 0xff, 0x3f}},
              {{0xaa, 0xaa, 0xaa, 0xaa, 0xaa}, {0, 0, 0, 0, 0}}}) {
            code.insert(code.end(), line.begin(), line.end());
            code.resize(code.size() + 75);
            code.insert(code.end(), stays.begin(), stays.end());
            code.insert(code.end(), 75, 0xff);
        }
    } else {
        for (const auto &[planes, mask] :
             {std::pair<Bytes, Bytes>{{0, 1, 1, 0}, {0x80, 0}}, {{1, 0, 0, 1}, {0xff, 0xff}}}) {
            for (int y = 0; y < 16; ++y)
                for (const uint8_t plane : planes)
                    add16(code, plane ? 0xffff : 0);
            code.insert(code.end(), mask.begin(), mask.end());
            code.resize(code.size() + 30);
        }
    }
    const size_t menusAt = code.size();
    code.push_back(4);
    for (const char *title : {" Menu 0", " Menu 1", " Menu 2", " Menu 3"})
        addString(code, title);
    int item = 0;
    for (const int count : {1, 5, 6, 4}) {
        code.push_back(uint8_t(count));
        for (int i = 0; i < count; ++i)
            addString(code, "Item " + std::to_string(item++));
    }

    // The board's small pictures, but for the tokens: what loads each kind
    // has its size, or shifts by it, and then where it starts.
    Bytes data = {3, 0};
    const auto addPiece = [&](int piece, size_t bytes) {
        if (cga)
            data.insert(data.end(), bytes, uint8_t(cluemdPieceColour(piece, true) * 0x55));
        for (int plane = 0; plane < 4 && !cga; ++plane)
            data.insert(data.end(), bytes / 4, cluemdPieceColour(piece) >> plane & 1 ? 0xff : 0);
    };
    const std::vector<std::tuple<int, int, size_t>> sized =
        cga ? std::vector<std::tuple<int, int, size_t>>{{22, 7, 40}, {29, 2, 544}, {31, 5, 260}}
            : std::vector<std::tuple<int, int, size_t>>{{22, 7, 80}, {29, 2, 1088}, {31, 6, 624}};
    for (const auto &[first, count, size] : sized) {
        code.push_back(0xbb);
        add16(code, size);
        code.insert(code.end(), {0xf7, 0xeb, 0x8c, 0xdb, 0xb9});
        add16(code, data.size());
        for (int i = 0; i < count; ++i)
            addPiece(first + i, size);
    }
    if (cga)
        addPiece(36, 312);
    code.insert(code.end(), {0xb1, uint8_t(cga ? 4 : 3), 0xd3, 0xe0, 0x8c, 0xdb, 0xb9});
    add16(code, data.size());
    for (const bool left : {true, false}) { // black at the top left, and at the top right
        const size_t at = data.size();
        data.insert(data.end(), cga ? 16 : 8, 0xff);
        data[at + (cga && !left ? 1 : 0)] ^= uint8_t(cga ? (left ? 0xc0 : 3) : (left ? 0x80 : 1));
    }
    code.resize(kDataSegment * 16);

    std::vector<size_t> relocated; // in the data
    const std::pair<const char *, int> tables[] = {{"about", 19}, {"player", 5}, {"screen", 4},
                                                   {"prompt", 7}, {"intro", 10}, {"suspect", 10},
                                                   {"room", 13},  {"weapon", 8}, {"remark", 8}};
    size_t boardAt = 0;
    int message = 0;
    for (const auto &[name, count] : tables) {
        std::vector<size_t> strings;
        for (int i = 0; i < count; ++i) {
            strings.push_back(data.size());
            addString(data, std::string(name) + " " + std::to_string(i));
        }
        for (const size_t at : strings) {
            add16(data, at);
            relocated.push_back(data.size());
            add16(data, kDataSegment);
        }
        // What isn't in a table: some that's text and some that isn't.
        data.insert(data.end(), {0, '<', '<', '~', '<', 0});
        for (const int last = message + 5; message < last; ++message)
            addString(data, cluemdMessage(message));
        if (std::string(name) != "prompt")
            continue;
        for (int piece = 0; piece < 22; ++piece)
            addPiece(piece, cga ? 16 : 32);
        boardAt = data.size();
        for (size_t i = 0; i < 192; ++i) {
            const std::vector<uint8_t> ways = cluemdWays(i);
            add16(data, i);
            data.push_back(uint8_t(ways.size()));
            data.insert(data.end(), ways.begin(), ways.end());
            data.resize(data.size() + 6 - ways.size());
        }
        for (int i = 0; i < 13 * 10; ++i)
            data.push_back(uint8_t(i % 2 ? i % 10 : -(i % 10)));
        for (size_t i = 0; i < 17; ++i) {
            add16(data, 400 + i);
            add16(data, 480 + i);
        }
        for (size_t i = 0; i < 12; ++i)
            add16(data, 500 + i);
        for (size_t i = 0; i < 36; ++i) {
            add16(data, i);
            add16(data, 600 + i);
        }
    }

    Bytes image = code;
    image.insert(image.end(), data.begin(), data.end());
    const size_t header = (0x1c + relocated.size() * 4 + 15) / 16 * 16;
    const size_t size = header + image.size();
    CluemdProgram program;
    program.file = {'M', 'Z'};
    for (const size_t v : {size % 512, (size + 511) / 512, relocated.size(), header / 16, size_t(0), size_t(0xffff),
                           size_t(0), size_t(0), size_t(0), size_t(0), size_t(0), size_t(0x1c), size_t(0)})
        add16(program.file, v);
    for (const size_t at : relocated) {
        add16(program.file, at);
        add16(program.file, kDataSegment);
    }
    program.file.resize(header);
    program.file.insert(program.file.end(), image.begin(), image.end());
    program.menusAt = header + menusAt;
    program.boardAt = header + code.size() + boardAt;
    return program;
}

/** An EGA screen: every line's planes, end to end, in two runs of the line's own byte. */
inline std::vector<uint8_t> cluemdScreen() {
    std::vector<uint8_t> file;
    for (int y = 0; y < 200; ++y)
        file.insert(file.end(), {0x7f, uint8_t(y), 160 - 0x7f, uint8_t(y)});
    return file;
}

/** A font whose letters can be read back off the screen: each one's top line is its code in bits. */
inline std::vector<uint8_t> cluemdFont() {
    std::vector<uint8_t> file(size_t(127) * 8);
    for (size_t c = 0; c < 127; ++c)
        file[c * 8] = uint8_t(c);
    return file;
}

/** Writes the game's files into `dir`, but for those of its set-up. */
inline void makeCluemd(const std::filesystem::path &dir) {
    const std::vector<uint8_t> program = cluemdProgram().file;
    for (const char *name : {"CLUE.EXE", "EGACLUE.EXE", "TDYCLUE.EXE"})
        writeFile(dir / name, program);
    writeFile(dir / "CGACLUE.EXE", cluemdProgram(true).file);
    for (const char *name : {"TITLE.EGA", "ALIVE.EGA", "DEAD.EGA", "BOARD.EGA"})
        writeFile(dir / name, cluemdScreen());
    const std::pair<const char *, size_t> filled[] = {
        {"CARDS.EGA", 34720}, {"SPRITES.EGA", 46592}, {"TITLE.CGA", 16000}, {"ALIVE.CGA", 16000},
        {"DEAD.CGA", 16000},  {"BOARD.CGA", 16000},   {"CARDS.CGA", 17360}, {"SPRITES.CGA", 46592}};
    for (const auto &[name, size] : filled) {
        std::vector<uint8_t> bytes(size);
        for (size_t i = 0; i < size; ++i)
            bytes[i] = uint8_t(i * 7);
        writeFile(dir / name, bytes);
    }
    writeFile(dir / "CHARSET", cluemdFont());
}

} // namespace reluva::test
