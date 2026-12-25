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

/** A picture file with shapes of those names in it, each of 16 by 2 pixels. */
inline TdBytes makePictures(const std::vector<std::string> &names = {"one"}) {
    std::vector<TdPart> parts;
    for (const std::string &name : names)
        parts.push_back({name, makeShape(2, 2, {1, 2, 4, 8}, TdBytes(16, uint8_t(0x5a + parts.size())))});
    return makePacked(makeParts(parts));
}

/** Each of `names` with each of `ends` after it. */
inline std::vector<std::string> withEnds(const std::vector<std::string> &names, const std::string &ends,
                                         const std::string &last = "") {
    std::vector<std::string> out;
    for (const std::string &name : names)
        for (const char end : ends)
            out.push_back(name + end + last);
    return out;
}

/** The names of all the shapes the driving is drawn with, by file; `car` is a car's own. */
///@{
inline std::vector<std::string> roadShapes() {
    std::vector<std::string> out = {"clfo", "clfa", "mcfo", "mcfa", "tick", "govr", "gvrm", "deal", "note"};
    for (const auto &part :
         {withEnds({"pol", "pal", "pst", "wed", "oil", "pot", "gra"}, "0123"), withEnds({"rck"}, "abcdefgh"),
          withEnds({"lin"}, "abcdefghijkl"), withEnds({"rtn", "rta", "ltn", "sp5", "sp6", "gsn", "gsa"}, "234"),
          withEnds({"twt", "twa", "sp3", "sa3"}, "0234")})
        out.insert(out.end(), part.begin(), part.end());
    return out;
}
inline std::vector<std::string> trafficShapes(const std::vector<std::string> &shapes,
                                              const std::vector<std::string> &outlines) {
    std::vector<std::string> out = withEnds(shapes, "01234");
    const std::vector<std::string> others = withEnds(outlines, "01234", "m");
    out.insert(out.end(), others.begin(), others.end());
    return out;
}
inline std::vector<std::string> carShapes(bool needles) {
    std::vector<std::string> out = {"dash", "roof", "mirr", "whl1", "whl3", "dot", "dota",
                                    "inst", "gbox", "gbo0", "gnob", "gnab", "radb"};
    for (const auto &part : {withEnds({"inl", "ina"}, "123"), withEnds({"rad"}, "012345")})
        out.insert(out.end(), part.begin(), part.end());
    if (!needles)
        for (const auto &part :
             {withEnds({""}, "0123456789"), std::vector<std::string>{"spdo", "tach", "tac1", "tac2", "tac3"}})
            out.insert(out.end(), part.begin(), part.end());
    return out;
}
///@}

/** The same of those that the intro and a car's page are drawn with. */
///@{
inline std::vector<std::string> titleShapes() {
    std::vector<std::string> out = {"tdrv", "fob", "tmar", "car"};
    for (const auto &part : {withEnds({"frm", "rrm"}, "12345"), withEnds({"wnd"}, "123456789ABCDEFGHIJKLMNOPQR")})
        out.insert(out.end(), part.begin(), part.end());
    return out;
}
inline std::vector<std::string> pageShapes() {
    std::vector<std::string> out = {"car", "name", "stat", "gcar", "wndA", "wndB"};
    const std::vector<std::string> wheels = withEnds({"frm", "rrm"}, "ABC");
    out.insert(out.end(), wheels.begin(), wheels.end());
    return out;
}
///@}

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
    for (size_t gear = 0; gear <= size_t(gears); ++gear) {
        // The lever has to be a whole number of steps, of 6 pixels, from one to the next.
        word(32 + gear * 4, 264 + gear * 12);
        word(34 + gear * 4, 160);
        if (gear == 0)
            continue;
        word(18 + gear * 2, 50000 / gear);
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

/** Puts texts in a program's data, and code like the original's that says where they are in its code. */
class TdTexts {
public:
    TdTexts(TdBytes &code, TdBytes &data) : _code(code), _data(data) {}

    void addAll() {
        addCentred(99, "Leave?");
        addCentred(90, "The same");
        addCentred(100, "Another");
        addCentred(190, "Keys");
        addCentred(150, "Good");
        addCentred(160, "Well done");
        addCode({0xb8, 180, 0, 0x50, 0xb8, 20, 0, 0x50}, "Who?", {0x50, 0xe8, 0, 0, 0x83, 0xc4, 6, 0xb8, 0xff, 0xff});
        addCentred(0, "BEST");
        addCode({0xff, 0x36, 0, 0, 0xff, 0x36, 0, 0}, "You: %ld", {0x50, 0x8d, 0x46, 0xb0, 0x50, 0xe8, 0, 0});
        for (const int y : {0, 40, 80, 120})
            addCentred(y, "Heading");
        addCentred(10, "Somebody");
        for (const char *pace : {"slowest", "fastest", "fast", "neither", "slow"})
            addRemarks(pace);
        const TdBytes afterPrinted = {0x50, 0x8d, 0x46, 0xac, 0x50, 0xe8};
        addCode({}, "At %d,", afterPrinted);
        addCode({}, "%2d minutes %02d", afterPrinted);
        addCode({0x50}, "%2d minute %02d", {0xeb});
        addCode({}, "%2d seconds", afterPrinted);
        addCode({}, "makes", afterPrinted);
        addCode({}, "%ld points", afterPrinted);
        addTable({0xd1, 0xe3, 0xff, 0xb7}, {"mind", "mind out", "mind that"});
        addCode({0x83, 0xc4, 2}, "A key", {0x50, 0xe8});
        // At the end of a stage, and of the last.
        for (const char *arrival : {"GAS", "CARS"}) {
            addBytes(_code, {0xb8, 0, 0, 0x50, 0xb8, 3, 0, 0x50, 0xe8, 0, 0, 0x83, 0xc4, 4});
            addCentred(80, arrival);
        }
    }

private:
    size_t place(const std::string &text) {
        const size_t at = _data.size();
        _data.insert(_data.end(), text.begin(), text.end());
        _data.push_back(0);
        return at;
    }
    void addCode(const TdBytes &before, const std::string &text, const TdBytes &after) {
        addBytes(_code, before);
        _code.push_back(0xb8);
        addWord(_code, place(text));
        addBytes(_code, after);
    }
    void addCentred(int y, const std::string &text) {
        constexpr size_t kDraw = 0x18; // where the code that draws them would be
        addCode(y == 0 ? TdBytes{0x2b, 0xc0, 0x50} : TdBytes{0xb8, uint8_t(y), 0, 0x50}, text, {0x50, 0xe8});
        addWord(_code, kDraw - (_code.size() + 2));
    }
    void addTable(const TdBytes &before, const std::vector<std::string> &texts) {
        std::vector<size_t> places;
        for (const std::string &text : texts)
            places.push_back(place(text));
        addBytes(_code, before);
        addWord(_code, _data.size());
        for (const size_t at : places)
            addWord(_data, at);
    }
    void addRemarks(const std::string &pace) {
        addTable({0xd1, 0xe6, 0x8b, 0x84}, {pace + " 1", pace + " 2", pace + " 3"});
        addTable({0x89, 0x46, 0xfe, 0x8b, 0x84}, {"and more", "", "and more"});
    }

    TdBytes &_code;
    TdBytes &_data;
};

/** The program's image, its data at `segment`, from 0x38: roads of a few stretches, and the rest of its tables. */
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
    // A pair for each mark on the cliff; then the cracks, how many come at
    // each moment and where each moment's points are listed.
    const size_t marks = data.size();
    for (int i = 0; i < 16; ++i)
        addBytes(data, {uint8_t(i % 8), uint8_t(i * 2)});
    const size_t cracks = data.size();
    addBytes(data, {2, 1, 0, 1, 1, 1, 1});
    const size_t cracksAt = data.size();
    addBytes(data, {80, 60, 90, 50, 70, 100, 20, 30, 40, 50});
    const size_t lists = data.size();
    for (size_t i = 0; i < testdrive::Program::kCracks; ++i)
        addWord(data, i == 0 ? cracksAt : cracksAt + 6);

    DosProgram program;
    // The code that takes a random number, a mark and the cracks, with
    // where each one's table is.
    program.image = {0xff, 0x0e, 0, 0, 0x8b, 0x36, 0, 0, 0x81, 0xe6, 0xff, 0, 0x8a, 0x84};
    addWord(program.image, randoms);
    addBytes(program.image, {0x83, 0xe3, 0x1e, 0x8b, 0x87});
    addWord(program.image, marks);
    addBytes(program.image, {0x3c, 6, 0x73, 0x8a, 0x97});
    addWord(program.image, cracks);
    addBytes(program.image, {0x32, 0xf6, 0xd1, 0xe3, 0x8b, 0x9f});
    addWord(program.image, lists);
    addBytes(program.image, {0xbe, 0, 0});
    TdTexts(program.image, data).addAll();
    data.resize((data.size() + 15) / 16 * 16);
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
    write("ACCOLADE.PES", makePictures({"acc", "pres", "copy", "bull"}));
    write("TESTDRV.PES", makePictures(titleShapes()));
    write("GAS.PES", makePictures({"gas", "don", "john", "kevn", "tony"}));
    for (const char *name : {"SLOGO.PES", "LLOGO.PES"})
        write(name, makePictures({"alph", "beta"}));
    for (const char *name : {"ALPHASB.PES", "BETASB.PES"})
        write(name, makePictures(pageShapes()));
    write("XROADA.PES", makePictures(roadShapes()));
    write("XROADB.PES", makePictures(trafficShapes({"rig", "rx7", "vnf", "sed"}, {"rg", "rx", "vf", "sd"})));
    std::vector<std::string> away =
        trafficShapes({"trk", "x7r", "vnr", "sdr", "cop", "cpr", "clr"}, {"tk", "x7", "vr", "sr", "cp", "cr", "cl"});
    away.insert(away.end(), {"copb", "copm"});
    write("XROADC.PES", makePictures(away));
    write("ALPHA.PES", makePictures(carShapes(true)));
    write("BETA.PES", makePictures(carShapes(false)));
    write("ALPHA.BIN", makeCar(5, true));
    write("BETA.BIN", makeCar(4, false));
    for (const char *name : {"ALPHA.SS", "BETA.SS"})
        writeText(name, "2 1\r\nfrmAfrmBfrmC\r\nrrmArrmBrrmC\r\nwndAwndB\r\n\x1a");
}

} // namespace reluva::test
