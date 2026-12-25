// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "tests/engines/wof/install.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstddef>
#include <fstream>

namespace reluva::test {

namespace {

void put16(Bytes &to, size_t at, size_t value) {
    writeLE16(&to[at], uint16_t(value));
}

} // namespace

Bytes wofProgram() {
    constexpr size_t kGameEnd = 0x1182;
    Bytes file(kWofData + kGameEnd, 0);
    file[0] = 'M';
    file[1] = 'Z';
    put16(file, 2, file.size() % 512);
    put16(file, 4, (file.size() + 511) / 512);
    put16(file, 8, 2); // the header's size, in 16 bytes

    // The texts, one after another, and pointers to them.
    size_t next = 0x36;
    const auto text = [&](const std::string &words) {
        const size_t at = next;
        std::copy(words.begin(), words.end(), file.begin() + std::ptrdiff_t(kWofData + at));
        next += words.size() + 1;
        return at;
    };
    for (size_t i = 0; i < 10; ++i)
        put16(file, kWofData + 0x158 + i * 2, text(std::string("  CATEGORY ") + char('0' + i) + " "));
    for (size_t i = 0; i < 14; ++i)
        put16(file, kWofData + 0x170 + i * 2, text(std::string("P") + char('A' + i)));
    for (size_t i = 0; i < 4; ++i)
        put16(file, kWofData + 0x18c + i * 2, text(std::string("  TITLE ROW ") + char('1' + i)));
    std::copy(kWofKeys.begin(), kWofKeys.end(), file.begin() + kWofData + 0x16c);

    for (size_t i = 0; i < 20; ++i) {
        const size_t at = kWofData + 0x456 + i * 6;
        put16(file, at, i == 19 ? 2 : 1);
        put16(file, at + 2, i == 19 ? 1 : 2);
        put16(file, at + 4, i * 2);
    }
    for (size_t i = 0; i < size_t(3) * 24; ++i)
        put16(file, kWofData + 0x4ce + i * 2, i % 24 < 3 ? i % 24 + 1 : 100 + i * 50);
    next = 0x586;
    text("AEIOU");
    text("BCDFGHJKLMNPQRSTVWXYZ");
    // The first of those the screen always has.
    next = 0x6d9;
    text("LAP");
    next = 0x6f6;
    text("LAP ALL");
    next = 0x702;
    text("WHO");
    next = 0x8b2;
    text("  SORRY, %s");
    next = 0x8d0;
    text("A TOTAL OF $%ld");
    next = 0xbdc;
    text("NO %c");

    // Three notes each, the second silent; the last three repeat.
    const std::array<size_t, 6> tunes = {0xd7e, 0xd86, 0xd92, 0xda2, 0xe5a, 0xf92};
    for (size_t i = 0; i < tunes.size(); ++i) {
        size_t at = kWofData + tunes[i];
        if (i > 1) {
            put16(file, at, 1000 + i);
            put16(file, at + 2, 4);
            put16(file, at + 6, 2);
            at += 8;
        }
        put16(file, at, 2000);
        put16(file, at + 2, 1);
        put16(file, at + 6, i > 2 ? 0xffff : 0);
    }
    return file;
}

Bytes wofPictures(int count, int width, int height) {
    Bytes file;
    for (int i = 0; i < count; ++i) {
        const size_t at = file.size();
        const size_t size = 4 + size_t(width) / 4 * size_t(height);
        file.resize(at + size + size % 2, uint8_t(0x55 * (i % 4)));
        put16(file, at, size_t(width) * 2);
        put16(file, at + 2, size_t(height));
    }
    return file;
}

Bytes wofHostess() {
    Bytes file;
    for (int i = 0; i < 20; ++i) {
        file.insert(file.end(), 2, uint8_t((0x55 * (i % 4)) & 0xf0));
        file.insert(file.end(), 2, 0x0f);
    }
    return file;
}

Bytes wofPuzzles() {
    constexpr int kCount = 8;
    Bytes file(200, 0);
    file[0] = kCount;
    file[2] = 1 << 1;
    for (int i = 0; i < kCount; ++i) {
        const std::array<std::string, 4> rows = {std::string(1, char('A' + i)) + " PUZZLE     ",
                                                 std::string("   NUMBER ") + char('A' + i) + "  ", " IT'S MADE-UP",
                                                 std::string(13, ' ')};
        for (size_t row = 0; row < rows.size(); ++row)
            for (const char c : rows[row])
                file.push_back(uint8_t(uint8_t(c) ^ kWofKeys[row]));
    }
    return file;
}

void writeBytes(const std::filesystem::path &path, const Bytes &bytes) {
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

void makeWof(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    writeBytes(dir / "MENU.EXE", wofProgram());
    writeBytes(dir / "WHEELS.DAT", wofPictures(144, 72, 72));
    writeBytes(dir / "VALUES.DAT", wofPictures(72, 20, 75));
    writeBytes(dir / "CHAMPS.DAT", wofPictures(1, 320, 32));
    writeBytes(dir / "GIRL.DAT", wofHostess());
    writeBytes(dir / "ANSWERS.DAT", wofPuzzles());
}

wof::Sounds soundsTo(std::string &heard) {
    return {[&heard](wof::TuneId id) { heard += ".!x*?T"[size_t(id)]; }, [&heard] { heard += '-'; }};
}

} // namespace reluva::test
