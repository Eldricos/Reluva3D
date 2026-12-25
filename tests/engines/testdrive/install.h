// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Test Drive's files made up for tests: each kind of file, and an install
// of them. Nothing in them is the game's.

#include "common/arc.h"
#include "common/bytes.h"
#include "common/dos_exe.h"
#include "engines/testdrive/formats/program.h"
#include "tests/support/dos_writer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace reluva::test {

using TdBytes = std::vector<uint8_t>;

/** A named part of a picture or a tune file. */
struct TdPart {
    std::string name; // four letters
    TdBytes bytes;
};

/** What a picture file unpacks to, and what a tune file is: a size, names, where each part is, and the parts. */
inline TdBytes makeParts(const std::vector<TdPart> &parts) {
    TdBytes out(4);
    addWord(out, parts.size());
    for (const TdPart &part : parts)
        for (size_t i = 0; i < 4; ++i)
            out.push_back(i < part.name.size() ? uint8_t(part.name[i]) : ' ');
    size_t at = 0;
    for (const TdPart &part : parts) {
        addWord(out, at);
        addWord(out, at >> 16);
        at += part.bytes.size();
    }
    for (const TdPart &part : parts)
        addBytes(out, part.bytes);
    writeLE32(out.data(), uint32_t(out.size()));
    return out;
}

/** A shape's bytes: `stored` are its planes one after another, which `planes` says where to draw. */
inline TdBytes makeShape(size_t rowBytes, size_t height, const TdBytes &planes, const TdBytes &stored) {
    TdBytes out;
    for (const size_t word : {rowBytes, height, size_t(0xfffe), size_t(3), size_t(40), size_t(50)})
        addWord(out, word);
    addBytes(out, planes);
    out.resize(16);
    addBytes(out, stored);
    return out;
}

/** A picture file holding `bytes`, packed by ARC's method 4 or 8. */
inline TdBytes makePacked(const TdBytes &bytes, int method = 8) {
    const TdBytes packed = method == 4 ? writeSqueezed(bytes) : writeCrunched(bytes);
    TdBytes out = {'P', 'c', 'k', 'd'};
    out.resize(8);
    writeLE32(&out[4], uint32_t(packed.size()));
    addWord(out, bytes.size());
    addWord(out, bytes.size() >> 16);
    addWord(out, size_t(method));
    addWord(out, arcCrc(bytes));
    addBytes(out, packed);
    return out;
}

/** A picture file with one shape in it, of 16 by 2 pixels. */
inline TdBytes makePictures() {
    return makePacked(makeParts({{"one", makeShape(2, 2, {1, 2, 4, 8}, TdBytes(16, 0x5a))}}));
}

/** Tunes: a note three times over, one short of its length, and a silence. */
inline TdBytes makeTunes() {
    const TdBytes tune = {0xfe, 2, 0xfd, 2, 0, 20, 100, 0, 0xf7, 0, 50, 0, 0xfa, 0xff};
    return makeParts({{"sng1", tune}, {"sng2", {12, 1, 0, 0xff}}});
}

/** A car's figures, of `gears` gears, with needles or digits. */
inline TdBytes makeCar(int gears, bool needles) {
    TdBytes out(needles ? 1238 : 816);
    const auto word = [&](size_t at, size_t value) { writeLE16(&out[at], uint16_t(value)); };
    word(0, size_t(gears));
    word(4, 8000);
    word(8, 5000);
    out[10] = 20;
    word(12, 128);
    word(14, 200);
    for (size_t gear = 1; gear <= size_t(gears); ++gear) {
        word(18 + gear * 2, 50000 / gear);
        word(32 + gear * 4, 270 + gear);
        word(34 + gear * 4, 160);
        out[268 + gear] = uint8_t(gear);
        out[124 + 16 + gear] = uint8_t(gear - 1); // the first direction, on to the place before
    }
    std::fill_n(out.begin() + 284, 80, uint8_t(100));
    if (needles) {
        word(364, 1);
        const TdBytes pivots = {80, 150, 170, 151};
        std::copy(pivots.begin(), pivots.end(), out.begin() + 366);
        for (size_t i = 0; i < 215; ++i) {
            out[378 + i * 2] = uint8_t(i);
            out[808 + i * 2] = uint8_t(255 - i);
        }
    }
    return out;
}

/** The program's image and where its data starts, at `segment`: roads of a few stretches, and the rest of its tables. */
inline DosProgram makeProgramImage(uint16_t segment = 0x40) {
    constexpr size_t kLetters = 93;
    TdBytes data(0x31, 1);
    addBytes(data, {0, 1, 2, 3, 4, 5, 7, 0x16, 0, 0x10, 6, 0x12, 0x13, 0x14, 0x11, 0x17, 0});
    data.push_back(1);
    for (size_t kind = 0; kind < testdrive::Program::kRoadKinds; ++kind)
        addBytes(data, {0xff, uint8_t(kind % 41 - 20), uint8_t(kind % 2 ? 8 : 0xf8), uint8_t(kind)});
    TdBytes starts;
    for (size_t stage = 0; stage < testdrive::Program::kStages; ++stage) {
        addWord(starts, data.size());
        for (size_t i = 0; i < 60 + stage; ++i)
            data.push_back(uint8_t(i < 40 ? 98 : i - 40 + stage));
        data.push_back(0xff);
    }
    addBytes(data, starts);
    addWord(data, 0);
    double divisor = 61000;
    for (int note = 1; note <= 80; ++note, divisor /= 1.0594631) // a semitone
        addWord(data, size_t(divisor));
    addWord(data, 600);
    data.resize((data.size() + 1) / 2 * 2 + 2);
    const size_t letters = data.size();
    for (size_t i = 0; i < kLetters; ++i)
        data.insert(data.end(), 8, uint8_t(i));
    data.resize(data.size() + 32 * 2);
    for (size_t i = 0; i < kLetters; ++i)
        addWord(data, letters + i * 8);
    const size_t randoms = data.size();
    for (int i = 0; i < 256; ++i)
        data.push_back(uint8_t(i * 7));
    data.resize((data.size() + 15) / 16 * 16);

    DosProgram program;
    // The code that takes a random number: its table's place is the last word.
    program.image = {0xff, 0x0e, 0, 0, 0x8b, 0x36, 0, 0, 0x81, 0xe6, 0xff, 0, 0x8a, 0x84};
    addWord(program.image, randoms);
    program.image.resize(size_t(segment) * 16, 0x90);
    program.relocations = {{0, 0x20}};
    program.entry = {0, 0x10};
    program.stack = {uint16_t(segment + data.size() / 16), 0x200};
    addBytes(program.image, data);
    return program;
}

/**
 * An install of two cars: Alpha, whose dashboard has needles, and Beta,
 * whose hasn't.
 */
inline void makeTestDrive(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    const auto write = [&](const std::string &name, const TdBytes &data) {
        std::ofstream(dir / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    };
    const auto writeText = [&](const std::string &name, const std::string &text) {
        write(name, TdBytes(text.begin(), text.end()));
    };
    write("TDEGA.EXE", writePackedDosProgram(makeProgramImage(), 0x20));
    write("TDSND.SND", makeTunes());
    writeText("CARS.TXT", "alpha\r\nbeta\r\n\x1a");
    for (const char *name : {"ACCOLADE.PES", "SLOGO.PES", "LLOGO.PES", "TESTDRV.PES", "GAS.PES", "XROADA.PES",
                             "XROADB.PES", "XROADC.PES", "ALPHA.PES", "ALPHASB.PES", "BETA.PES", "BETASB.PES"})
        write(name, makePictures());
    write("ALPHA.BIN", makeCar(5, true));
    write("BETA.BIN", makeCar(4, false));
    for (const char *name : {"ALPHA.SS", "BETA.SS"})
        writeText(name, "2 1\r\nfrmAfrmBfrmC\r\nrrmArrmBrrmC\r\nwndAwndB\r\n\x1a");
}

} // namespace reluva::test
