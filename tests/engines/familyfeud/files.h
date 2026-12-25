// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Family Feud's files made up for tests, laid out as the game's are and
// holding nothing of them: a program with the tables the engine reads, and
// questions (docs/engines/familyfeud/formats/).

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

constexpr int kMadeUpFrames = 5;          // of each of the ten people
constexpr size_t kMadeUpPerson = 8 * 2;   // bytes of a frame: 8 rows of 8 pixels
constexpr size_t kMadeUpHalf = 5 * 4 * 1; // of a face-off's file: five pieces of 4 rows of 4 pixels

/** A menu.exe with the engine's tables in their places, and the rest of it 0. */
class MadeUpProgram {
public:
    MadeUpProgram() : file(kDataAt + 0x4000) {
        file[0] = 'M', file[1] = 'Z', file[8] = kHeaderSize / 16;
        for (int i = 0; i < 10; ++i) {
            words(0x14FA + size_t(i) * 10, {kMadeUpFrames, 10 + i * 2, i * 2, 8, 2});
            words(0x155E + size_t(i) * 2, {int(size_t(i) * kMadeUpFrames * kMadeUpPerson)});
        }
        for (int i = 0; i < 16; ++i)
            words(0x1586 + size_t(i) * 2, {i});
        for (int i = 0; i < 14; ++i) {
            words(0x15A6 + size_t(i) * 2, {i + 1});
            words(0x15C2 + size_t(i) * 2, {i + 2});
        }
        // Three pieces each and four for the last; then two moves each, the
        // second one from the other family's half.
        int move = 0;
        for (int member = 0; member < 4; ++member) {
            words(0x15DE + size_t(member) * 2, {int(kMadeUpHalf) * 2});
            words(0x15E6 + size_t(member) * 2, {2});
            words(0x15EE + size_t(member) * 2, {move});
            for (int piece = 0; piece < (member == 3 ? 4 : 3); ++piece)
                words(0x15F6 + size_t(member * 3 + piece) * 12, {40 + piece * 4, 5, 4, 1, piece * 4, 60});
            for (int i = 0; i < 2; ++i, ++move)
                for (const int family : {0, 1})
                    words(0x1692 + size_t(family * 22 + move) * 14, {60, 7 + family, 4, 1, 16, i ^ family, 1});
        }
        pointers(0x479, {"MA", "PA", "BRO", "SIS", "AUNT"});
        for (size_t i = 0; i < kMessagesAt.size(); ++i) {
            const std::string text = madeUpMessage(i);
            for (size_t j = 0; j < text.size(); ++j)
                file[kDataAt + kMessagesAt[i] + j] = uint8_t(text[j]);
        }
        pointers(0x4A2, {"ONES", "TWOS", "THREES", "FOURS", "FIVES"});
        const std::array<const char *, 6> openers = {"", "PICK A ", "SAY ", "GUESS A ", "GUESS AN ", "SHOW ME "};
        for (size_t i = 0; i < openers.size(); ++i)
            pointer(0x4E0 + i * 2, openers[i]);
        pointers(0x516, {"XY", "VW", ""});
        pointers(0x58E, {"XXYY", "QQKW", "ZZSS", ""});
        // Each tune is one note, but for these two: one with a rest, and one that loops.
        for (const size_t at : {0x878, 0x9F0, 0x93C, 0x900, 0xE32, 0xA50, 0x27C8, 0x1C5A, 0x1CA6, 0xA0C})
            words(at, {1000, 7, 0, 0});
        words(0x114, {4000, 42, 0, 20, 2000, 85, 0, 0});
        words(0x84, {3000, 39, 0, 0xFFFF});
    }

    /** Puts words into the data segment, from `at` on. */
    void words(size_t at, std::initializer_list<int> values) {
        for (const int value : values) {
            file[kDataAt + at] = uint8_t(value);
            file[kDataAt + at + 1] = uint8_t(value >> 8);
            at += 2;
        }
    }
    /** Puts a pointer at `at` to a text, or a table of them. */
    ///@{
    void pointer(size_t at, const std::string &text) {
        words(at, {int(_texts)});
        for (const char c : text)
            file[kDataAt + _texts++] = uint8_t(c);
        file[kDataAt + _texts++] = 0;
    }
    void pointers(size_t at, const std::vector<std::string> &texts) {
        for (const std::string &text : texts) {
            pointer(at, text);
            at += 2;
        }
    }
    ///@}

    /** What the program's messages are, in the order Message has them: two letters each, none alike. */
    static std::string madeUpMessage(size_t index) { return {char('A' + index % 26), char('A' + index / 26)}; }

    static constexpr size_t kHeaderSize = 0x200;
    static constexpr size_t kDataAt = kHeaderSize + 0xDB70;
    std::vector<uint8_t> file;

private:
    static constexpr std::array<size_t, 55> kMessagesAt = {
        0x2536, 0x2545, 0x254E, 0x255A, 0x255D, 0x2579, 0x258F, 0x1CB5, 0x5BF, 0x5C9,  0x2090, 0x20B3, 0x20E5, 0x20F6,
        0x2109, 0x213C, 0x2122, 0x5D3,  0x5FD,  0x5DA,  0x5E3,  0x618,  0x62A, 0x635,  0x63C,  0xA68,  0x261A, 0x262B,
        0x263E, 0xA6B,  0xA80,  0xA96,  0xAA0,  0x25A7, 0x643,  0x658,  0x66E, 0x683,  0xE56,  0xE63,  0xE6E,  0xE82,
        0xE99,  0xE73,  0xEB6,  0xEE3,  0xED4,  0xF00,  0xF2A,  0xF19,  0xF44, 0x25C3, 0x25E2, 0x25F6, 0x698};
    size_t _texts = 0x3000; // where the next one goes
};

/** A question for a made-up file. */
struct MadeUpQuestion {
    std::string text;
    int opener = 1;
    std::vector<std::pair<int, std::string>> answers{};
};

/** A question file, every character 33 up, its lines ended as DOS does. */
inline std::vector<uint8_t> makeQuestions(const std::vector<MadeUpQuestion> &questions) {
    std::vector<uint8_t> file;
    const auto line = [&](const std::string &text) {
        for (const char c : text)
            file.push_back(uint8_t(c + 33));
        file.insert(file.end(), {'\r', '\n'});
    };
    for (const MadeUpQuestion &question : questions) {
        line(question.text);
        file.push_back(uint8_t(question.opener + 33));
        file.push_back(uint8_t(question.answers.size() + 33));
        for (const auto &[points, answer] : question.answers) {
            file.push_back(uint8_t(points + 33));
            line(answer);
        }
    }
    return file;
}

/** The ten questions a whole file has, each telling its number and its file's. */
inline std::vector<MadeUpQuestion> tenQuestions(int file) {
    std::vector<MadeUpQuestion> questions;
    for (int i = 0; i < 10; ++i)
        questions.push_back({"THING " + std::to_string(file) + " " + std::to_string(i),
                             i % 6,
                             {{40 + i, "FIRST~ONe"}, {20, "+SECOND"}, {i, "THIRD"}}});
    return questions;
}

} // namespace reluva::test
