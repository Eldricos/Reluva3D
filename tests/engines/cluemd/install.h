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
#include <utility>
#include <vector>

namespace reluva::test {

/**
 * A made-up EGACLUE.EXE: strings named after their table ("suspect 3"), and
 * a board of places at positions 0 to 191, each with a way to the next.
 */
struct CluemdProgram {
    std::vector<uint8_t> file;
    size_t menusAt = 0; // in the file
    size_t boardAt = 0;
};

inline CluemdProgram cluemdProgram() {
    using Bytes = std::vector<uint8_t>;
    const auto add16 = [](Bytes &to, size_t v) {
        to.push_back(uint8_t(v));
        to.push_back(uint8_t(v >> 8));
    };
    const auto addString = [](Bytes &to, const std::string &s) {
        to.insert(to.end(), s.begin(), s.end());
        to.push_back(0);
    };

    constexpr size_t kDataSegment = 0x20;
    Bytes code = {0xfa, 0xb8, uint8_t(kDataSegment), 0, 0x8e, 0xd8};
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
    code.resize(kDataSegment * 16);

    Bytes data = {3, 0};
    std::vector<size_t> relocated; // in the data
    const std::pair<const char *, int> tables[] = {{"about", 19}, {"player", 5}, {"screen", 4},
                                                   {"prompt", 7}, {"intro", 10}, {"suspect", 10},
                                                   {"room", 13},  {"weapon", 8}, {"remark", 8}};
    size_t boardAt = 0;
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
        addString(data, std::string("message after ") + name);
        if (std::string(name) != "prompt")
            continue;
        boardAt = data.size();
        for (size_t i = 0; i < 192; ++i) {
            add16(data, i);
            data.insert(data.end(), {1, uint8_t((i + 1) % 192), 0, 0, 0, 0, 0});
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

/** Writes the game's files into `dir`, but for those of its set-up. */
inline void makeCluemd(const std::filesystem::path &dir) {
    const std::vector<uint8_t> program = cluemdProgram().file;
    for (const char *name : {"CLUE.EXE", "EGACLUE.EXE", "CGACLUE.EXE", "TDYCLUE.EXE"})
        writeFile(dir / name, program);
    for (const char *name : {"TITLE.EGA", "ALIVE.EGA", "DEAD.EGA", "BOARD.EGA"})
        writeFile(dir / name, cluemdScreen());
    const std::pair<const char *, size_t> filled[] = {
        {"CARDS.EGA", 34720}, {"SPRITES.EGA", 46592}, {"CHARSET", 1016},    {"TITLE.CGA", 16000},  {"ALIVE.CGA", 16000},
        {"DEAD.CGA", 16000},  {"BOARD.CGA", 16000},   {"CARDS.CGA", 17360}, {"SPRITES.CGA", 46592}};
    for (const auto &[name, size] : filled) {
        std::vector<uint8_t> bytes(size);
        for (size_t i = 0; i < size; ++i)
            bytes[i] = uint8_t(i * 7);
        writeFile(dir / name, bytes);
    }
}

} // namespace reluva::test
