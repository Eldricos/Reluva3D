// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/formats/program.h"

#include "common/bytes.h"
#include "common/mz.h"

#include <algorithm>

namespace reluva::wof {

namespace {

// Where the data segment is in the unpacked program, by the start-up code (0x97ae).
constexpr size_t kDataStart = 0x1ef30;

// Offsets in it, from the code that uses each (docs/engines/wof/formats/menu-exe.md).
constexpr size_t kTextStart = 0x36;
constexpr size_t kCategoryNames = 0x158;
constexpr size_t kRowKeys = 0x16c;
constexpr size_t kComputerNames = 0x170;
constexpr size_t kTitleBoard = 0x18c;
constexpr size_t kHostess = 0x456;
constexpr size_t kWheels = 0x4ce;
constexpr size_t kVowels = 0x586;
constexpr size_t kConsonants = 0x58c;
constexpr std::array<size_t, kTuneCount> kTunes = {0xd7e, 0xd86, 0xd92, 0xda2, 0xe5a, 0xf92};
constexpr size_t kGameEnd = 0x1182; // the libraries' data from here

constexpr int kLongestName = 10;
constexpr int kSmallestSum = 100; // less is a special wedge (0x02eb)

bool isCapital(char c) {
    return c >= 'A' && c <= 'Z';
}

bool printable(uint8_t c) {
    return c >= ' ' && c <= '~';
}

bool capitalsOnly(const std::string &text) {
    return !text.empty() && std::all_of(text.begin(), text.end(), isCapital);
}

// Reads the tables one after another, and keeps whether each is what it should be.
class Tables {
public:
    explicit Tables(Program &program) : _program(program) {}

    bool read() {
        const std::vector<uint8_t> &data = _program.data;
        std::copy_n(data.begin() + kRowKeys, _program.rowKeys.size(), _program.rowKeys.begin());
        return boardTexts(kCategoryNames, _program.categories) && boardTexts(kTitleBoard, _program.titleBoard) &&
               names() && hostess() && wheels() && letters() && tunes();
    }

private:
    int word(size_t offset) const { return readLE16(&_program.data[offset]); }

    // Pointers to texts as wide as the board.
    template<size_t Count>
    bool boardTexts(size_t table, std::array<std::string, Count> &out) const {
        for (size_t i = 0; i < Count; ++i) {
            out[i] = _program.text(size_t(word(table + i * 2)));
            if (out[i].size() != size_t(kBoardColumns) || !std::all_of(out[i].begin(), out[i].end(), printable))
                return false;
        }
        return true;
    }

    bool names() const {
        for (size_t i = 0; i < _program.computerNames.size(); ++i) {
            std::string &name = _program.computerNames[i];
            name = _program.text(size_t(word(kComputerNames + i * 2)));
            if (!capitalsOnly(name) || name.size() > size_t(kLongestName))
                return false;
        }
        return true;
    }

    bool hostess() const {
        size_t next = 0;
        for (size_t i = 0; i < _program.hostess.size(); ++i) {
            const size_t at = kHostess + i * 6;
            const int bytes = word(at);
            HostessShape &shape = _program.hostess[i];
            shape = {bytes * 4, word(at + 2), size_t(word(at + 4))};
            if (bytes == 0 || bytes > 80 || shape.height == 0 || shape.height > 200 || shape.offset != next)
                return false;
            next += size_t(bytes) * size_t(shape.height);
        }
        return true;
    }

    bool wheels() const {
        size_t at = kWheels;
        for (auto &wheel : _program.wheels)
            for (int &wedge : wheel) {
                wedge = word(at);
                at += 2;
                if (wedge < kBankrupt || (wedge > kFreeSpin && wedge < kSmallestSum))
                    return false;
            }
        return true;
    }

    // Together the two orders are the alphabet, each letter once.
    bool letters() const {
        _program.vowels = _program.text(kVowels);
        _program.consonants = _program.text(kConsonants);
        std::string all = _program.vowels + _program.consonants;
        std::stable_sort(all.begin(), all.end());
        return _program.vowels.size() == 5 && all == "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    }

    bool tunes() const {
        constexpr int kEnd = 0;
        constexpr int kAgain = 0xffff;
        for (size_t i = 0; i < kTuneCount; ++i) {
            Tune &tune = _program.tunes[i];
            for (size_t at = kTunes[i];; at += 4) {
                if (at + 4 > kGameEnd)
                    return false;
                const int length = word(at + 2);
                if (length == kEnd || length == kAgain) {
                    tune.repeat = length == kAgain;
                    break;
                }
                tune.notes.push_back({uint16_t(word(at)), uint32_t(length) * kTickCounts});
            }
            if (tune.notes.empty())
                return false;
        }
        return true;
    }

    Program &_program;
};

} // namespace

std::string Program::text(size_t offset) const {
    if (offset >= data.size())
        return {};
    const auto from = data.begin() + std::ptrdiff_t(offset);
    return {from, std::find(from, data.end(), uint8_t(0))};
}

std::string Program::text(size_t offset, std::initializer_list<std::string> values) const {
    std::string words = text(offset);
    size_t at = 0;
    for (const std::string &value : values) {
        at = words.find('%', at);
        const size_t end = at == std::string::npos ? at : words.find_first_of("cds", at);
        if (end == std::string::npos)
            break;
        words.replace(at, end + 1 - at, value);
        at += value.size();
    }
    return words;
}

std::vector<std::pair<size_t, std::string>> Program::texts() const {
    constexpr size_t kShortest = 2; // of a number's bytes, some look like a letter
    std::vector<std::pair<size_t, std::string>> found;
    for (size_t at = kTextStart; at < std::min(kGameEnd, data.size());) {
        const std::string here = text(at);
        if (here.size() >= kShortest && std::all_of(here.begin(), here.end(), printable)) {
            found.emplace_back(at, here);
            at += here.size();
        }
        ++at;
    }
    return found;
}

Error readProgram(std::span<const uint8_t> file, Program &out) {
    MzImage mz;
    if (Error e = parseMz(file, mz))
        return e;
    if (isExepacked(mz))
        if (Error e = unpackExepack(mz))
            return e;
    Program program;
    if (mz.image.size() >= kDataStart + kGameEnd)
        program.data.assign(mz.image.begin() + kDataStart, mz.image.end());
    if (program.data.empty() || !Tables(program).read())
        return Error::fail("This isn't the 1987 release's program, the only one Reluva can read");
    out = std::move(program);
    return Error::success();
}

} // namespace reluva::wof
