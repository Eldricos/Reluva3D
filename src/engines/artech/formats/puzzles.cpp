// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/artech/formats/puzzles.h"

#include "common/bytes.h"

#include <cstring>

namespace reluva::artech {

namespace {

// The program's category names, by number (0x47e3f8).
constexpr std::array kCategories{"Phrase",
                                 "Person",
                                 "People",
                                 "Title",
                                 "Landmark",
                                 "Place",
                                 "Thing",
                                 "Quotation",
                                 "Event",
                                 "Fictional character",
                                 "Fictional place",
                                 "Places",
                                 "Star & role",
                                 "Person/title",
                                 "Occupation",
                                 "Husband & wife",
                                 "Same name",
                                 "Before & after",
                                 "Family",
                                 "Clue",
                                 "Foreign word",
                                 "Artist/song",
                                 "Title/author",
                                 "Slang",
                                 "The 60's",
                                 "Nickname",
                                 "Classic TV",
                                 "Fictional characters",
                                 "Fill in the blank",
                                 "Next line please",
                                 "Proper name",
                                 "Proper names",
                                 "Show biz",
                                 "Slogan",
                                 "The 70's",
                                 "The 80's",
                                 "The 90's",
                                 "Things",
                                 "Where are we?",
                                 "Who is it?",
                                 "Who said it?",
                                 "Author/title",
                                 "Song/artist",
                                 "Around the house",
                                 "Fill in the number",
                                 "On the map",
                                 "Rhyme time",
                                 "Events",
                                 "Headline",
                                 "Where are they?",
                                 "Puzzler",
                                 "Surprise question",
                                 "Person or People"};

// The header is 42 bytes, as its note says ("h/l records +reclen+37+2
// BYTES") and the program reads it (0x41d016); the record length is its
// third byte (0x41d02d). Each record ends in 2 bytes no one reads, which
// Regular.bin's last lacks.
constexpr size_t kFirstRecord = 42;
constexpr size_t kRecordLength = 2;
constexpr size_t kRecordUsed = 173;
constexpr std::array kRowLengths{12, 14, 14, 12};
constexpr size_t kCategory = 52;
constexpr size_t kChoices = 53;

Puzzle readPuzzle(const uint8_t *record) {
    Puzzle puzzle;
    size_t cell = 0;
    for (size_t row = 0; row < kRowLengths.size(); ++row)
        for (int i = 0; i < kRowLengths[row]; ++i, ++cell)
            puzzle.rows[row] += record[cell] ? char(record[cell]) : ' ';
    puzzle.category = record[kCategory];
    const char *text = reinterpret_cast<const char *>(record + kChoices);
    const std::string choices(text, strnlen(text, kRecordUsed - kChoices));
    if (choices.empty())
        return puzzle;
    for (size_t start = 0;;) {
        const size_t end = choices.find('/', start);
        std::string choice = choices.substr(start, end == std::string::npos ? end : end - start);
        if (!choice.empty() && choice[0] == '*') {
            puzzle.answer = int(puzzle.choices.size());
            choice.erase(0, 1);
        }
        puzzle.choices.push_back(std::move(choice));
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return puzzle;
}

} // namespace

std::string Puzzle::solution() const {
    std::string line;
    for (const auto &row : rows) {
        size_t start = 0;
        while ((start = row.find_first_not_of(' ', start)) != std::string::npos) {
            const size_t end = row.find(' ', start);
            if (!line.empty())
                line += ' ';
            line += row.substr(start, end - start);
            start = end;
        }
    }
    return line;
}

const char *puzzleCategoryName(uint8_t category) {
    return category < kCategories.size() ? kCategories[category] : "?";
}

Error parsePuzzles(const std::vector<uint8_t> &data, std::vector<Puzzle> &out) {
    out.clear();
    if (data.size() < kFirstRecord)
        return Error::fail("not a puzzle file: cut short");
    // Big-endian, as the header's "h/l" says: high byte first.
    const size_t count = readBE16(data.data());
    const size_t length = data[kRecordLength];
    if (length < kRecordUsed)
        return Error::fail("the puzzle file's records are " + std::to_string(length) + " bytes, too few");
    if (count && data.size() < kFirstRecord + (count - 1) * length + kRecordUsed)
        return Error::fail("the puzzle file holds fewer than its " + std::to_string(count) + " puzzles");
    out.reserve(count);
    for (size_t i = 0; i < count; ++i)
        out.push_back(readPuzzle(data.data() + kFirstRecord + i * length));
    return Error::success();
}

} // namespace reluva::artech
