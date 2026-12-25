// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Carmen Sandiego install made up for tests: a release of our own, its
// program packed as the game's is, and its resource files with one or two
// of every kind of resource.

#include "common/fs.h"
#include "common/stream.h"
#include "engines/carmen/detection.h"
#include "engines/carmen/formats/animation.h"
#include "engines/carmen/formats/place.h"
#include "tests/support/big_endian_writer.h"
#include "tests/support/mz_writer.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <numeric>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::test {

using CarmenBytes = std::vector<uint8_t>;

inline CarmenBytes joined(std::initializer_list<CarmenBytes> parts) {
    CarmenBytes out;
    for (const CarmenBytes &part : parts)
        out.insert(out.end(), part.begin(), part.end());
    return out;
}

/** Text as bytes, with its last 0; "\0" inside goes in as it is. */
inline CarmenBytes textBytes(std::string_view text) {
    CarmenBytes out(text.begin(), text.end());
    out.push_back(0);
    return out;
}

/** Characters 'A' (3 x 2), 'B' (9 x 1) and 'C' (a space, 2 wide). */
inline CarmenBytes makeCarmenFont() {
    CarmenBytes font = {'A', 'C'};
    const auto add16 = [&](int v) {
        font.push_back(uint8_t(v));
        font.push_back(uint8_t(v >> 8));
    };
    for (const int v : {7, 2, 1, 1, 16, 24, 32}) // the lines, then where each is
        add16(v);
    for (const int v : {2, 3, 1})
        add16(v);
    font.insert(font.end(), {0b101'00000, 0b010'00000});
    for (const int v : {1, 9, 2})
        add16(v);
    font.insert(font.end(), {0b1000'0000, 0b1000'0000});
    for (const int v : {0, 2, 0})
        add16(v);
    return font;
}

/** A resource file, its resources one after another in order of id. */
inline CarmenBytes makeResourceFile(const std::map<uint16_t, CarmenBytes> &resources) {
    MemoryWriteStream body;
    MemoryWriteStream index;
    index.writeUint16LE(uint16_t(resources.size()));
    for (const auto &[id, bytes] : resources) {
        index.writeUint16LE(id);
        index.writeUint32LE(6 + uint32_t(body.data().size()));
        index.writeUint16LE(uint16_t(bytes.size()));
        body.writeByte(uint8_t(~std::accumulate(bytes.begin(), bytes.end(), 0U)));
        body.write(bytes.data(), uint32_t(bytes.size()));
    }
    MemoryWriteStream header;
    header.writeUint32LE(6 + uint32_t(body.data().size()));
    header.writeUint16LE(uint16_t(index.data().size()));
    return joined({header.data(), body.data(), index.data()});
}

/** A palette whose colour n is (n, `green`, 63) on VGA. */
inline CarmenBytes makePalette(int green) {
    CarmenBytes out = {0, 0, 16};
    for (int i = 0; i < 16; ++i)
        out.insert(out.end(), {uint8_t(i), uint8_t(green), 63});
    out.resize(carmen::kPaletteSize);
    return out;
}

/** An unpacked picture, 4 x 2: colours 0 to 3, then 4 to 7. */
inline CarmenBytes makePicture() {
    return {2, 0, 4, 0, 0, 0xb0, 0x01, 0x23, 0x45, 0x67};
}

/** An unpacked picture, 8 x 4, all of one colour, 1 to 15. */
inline CarmenBytes makeBlock(int color) {
    CarmenBytes out = {4, 0, 8, 0, 0, 0xb0};
    out.resize(out.size() + size_t(4) * 4, uint8_t(color * 0x11));
    return out;
}

/** A shape, 9 x 1, of its first and last pixels. */
inline CarmenBytes makeShape() {
    return {1, 0, 9, 0, 0, 0, 0x80, 0x80};
}

/** Adds a set of pictures after `id`: blocks, each of its place's colour, but for the shapes from one place to the next. */
inline void addPictureSet(std::map<uint16_t, CarmenBytes> &resources, uint16_t id, int count, int shapesFrom = 0,
                          int shapesTo = 0) {
    resources[id] = joined({{uint8_t(count), 0}, makePalette(id % 64)});
    for (int i = 0; i < count; ++i)
        resources[uint16_t(id + 1 + i)] = i >= shapesFrom && i < shapesTo ? makeShape() : makeBlock(i % 15 + 1);
}

/** The mouse pointer: a pixel that points, one right and two down from its corner, in a square of nine. */
inline CarmenBytes makePointer() {
    MemoryWriteStream out;
    out.writeUint16LE(2);
    out.writeUint16LE(1);
    for (int row = 0; row < 16; ++row)
        out.writeUint16LE(row >= 1 && row <= 3 ? 0x1fff : 0xffff);
    for (int row = 0; row < 16; ++row)
        out.writeUint16LE(row == 2 ? 0x4000 : 0);
    return out.data();
}

/**
 * A sprite that goes through four pictures, nine ticks each, at the lower left of an area at (8, 58).
 * @param sound Played before that, and waited for, by the number a step gives it; 0 for none.
 */
inline CarmenBytes makeAnimation(int sound = 0) {
    using Op = carmen::Animation::Op;
    MemoryWriteStream out;
    for (const int edge : {58, 8, 117, 312}) // top, left, bottom, right
        out.writeUint16LE(uint16_t(edge));
    const auto step = [&](Op op, uint8_t a, uint8_t b, uint8_t c) {
        for (const uint8_t byte : {uint8_t(op), a, b, c})
            out.writeByte(byte);
    };
    out.writeByte(2); // see-through
    out.writeByte(0); // over what's on the screen
    if (sound)
        step(Op::kSound, uint8_t(sound), 1, 0);
    step(Op::kFrames, 0, 0, 3);
    step(Op::kX, 0, 0, 0);
    step(Op::kY, 0, 0, 0);
    step(Op::kPlay, 4, 9, 0);
    out.writeByte(uint8_t(Op::kEnd));
    return out.data();
}

/** A tune of one note, a quarter long, and as many quarters of nothing after it. */
inline CarmenBytes makeTune(int rest = 0) {
    const int ticks = rest * 480;
    BigEndianWriter midi;
    midi.u8(2).tag("MThd").u32(6).u16(1).u16(1).u16(480);
    midi.tag("MTrk").u32(15).add({0, 0x90, 60, 100, 0x83, 0x60, 0x80, 60, 0});
    midi.add({uint8_t(0x80 | ticks >> 14), uint8_t(0x80 | (ticks >> 7 & 0x7f)), uint8_t(ticks & 0x7f), 0xff, 0x2f, 0});
    return midi.data;
}

/** A sound for the speaker: a note of 440 Hz, as long as so many hundredths of a second. */
inline CarmenBytes makeBeep(int hundredths) {
    return {0, 100, 0, 0xb8, 0x01, uint8_t(hundredths), 0x12, 0};
}

/** A digitised sound, half a wave to a sample, as long as so many hundredths of a second. */
inline CarmenBytes makeRecording(int hundredths, bool repeats = false) {
    constexpr int kRate = 8000;
    const int samples = kRate / 100 * hundredths;
    CarmenBytes out = {
        uint8_t(repeats ? 0x81 : 1), kRate & 0xff, kRate >> 8, uint8_t(samples), uint8_t(samples >> 8), 0, 0, 8};
    for (int i = 0; i < samples; ++i)
        out.push_back(i / 8 % 2 ? 0xc0 : 0x40);
    return out;
}

/**
 * Makes the install, and gives the release it is: every file with its own
 * hashes, as the known releases have.
 * @param playable With every set of pictures the game loads as it's played, and every sound it plays.
 */
inline carmen::Release makeCarmen(const std::filesystem::path &dir, bool playable = false) {
    using namespace std::string_literals;
    using carmen::Text;
    using carmen::TextGroup;
    std::filesystem::create_directories(dir);
    carmen::Release release{"test",
                            "en",
                            {},
                            {.dataSegment = 2,
                             .pointerSegment = 0x42,
                             .beepSegment = 0x52,
                             .beep = 8,
                             .font = 0x10,
                             .palette = 0xa0,
                             .titleGlow = 0x180,
                             .titleAnimation = 0x1d0,
                             .labAnimation = 0x480,
                             .loungeAnimations = {0x4b0, 0x4b0, 0x4b0},
                             .promotions = 0x520,
                             .texts = {{Text::kAbout, 0x60}},
                             .textGroups = {}}};
    MzImage program;
    program.memory.resize(0x2000);
    const auto place = [&](size_t offset, const CarmenBytes &bytes) {
        std::copy(bytes.begin(), bytes.end(), program.memory.begin() + ptrdiff_t(0x20 + offset));
    };
    place(0x10, makeCarmenFont());
    place(0x60, textBytes("Made up\rVersion test"));
    place(0xa0, makePalette(1));
    CarmenBytes glow;
    for (int i = 0; i < 26; ++i)
        glow.insert(glow.end(), {uint8_t(i), 0, 0});
    place(0x180, glow);
    place(0x1d0, makeAnimation());
    place(0x400, makePointer());
    place(0x480, makeAnimation(12));
    place(0x4b0, makeAnimation());
    place(0x508, makeBeep(10));
    place(0x520, {1, 6, 15, 25, 35, 50, 80});
    // A text's length tells which it is, as the font has no more than two letters to show.
    uint16_t next = 0x540;
    for (const auto &[id, words] : std::map<Text, std::string>{{Text::kCopyright, "AAAAA"},
                                                               {Text::kWhere, "AAAA"},
                                                               {Text::kLeave, "AAA"},
                                                               {Text::kYes, "A"},
                                                               {Text::kNo, "AA"},
                                                               {Text::kPressAnyKey, "BBB"},
                                                               {Text::kMouseMode, "B"},
                                                               {Text::kKeyboardMode, "BB"},
                                                               {Text::kSoundOn, "BA"},
                                                               {Text::kSoundOff, "BAA"},
                                                               {Text::kWelcome, "AAB"},
                                                               {Text::kNoOpenings, "ABA"},
                                                               {Text::kAssignments, "ABB"},
                                                               {Text::kEnterName, "BAB"},
                                                               {Text::kCriminal, "BBA"},
                                                               {Text::kRetired, "BBAA"},
                                                               {Text::kOnFile, "A%s B%s A%s"},
                                                               {Text::kDownTheHall, "BB"},
                                                               {Text::kOnFloor, "A%sA"},
                                                               {Text::kHired, "BBAB"},
                                                               {Text::kCheckIn, "BB\xff\x06"},
                                                               {Text::kFormHeading, "A\rAA"},
                                                               {Text::kForm, "BBB BBB\r\r"},
                                                               {Text::kCrook, "Nick Nack"},
                                                               {Text::kOtherCrook, "Bud Getter"},
                                                               {Text::kShortcut, "dev"},
                                                               {Text::kNotOnRoster, "ABAB"},
                                                               {Text::kApplicants, "BABA"},
                                                               {Text::kCheckInByKeys, "ABBA"},
                                                               {Text::kCheckInByMouse, "BAAB"},
                                                               {Text::kNewAgent, "AABB"},
                                                               {Text::kDutyRoster, "%s BA"},
                                                               {Text::kFameEmpty, "AAAAB"},
                                                               {Text::kRosterTitle, "AAABB"},
                                                               {Text::kRosterPage, " A%dA"},
                                                               {Text::kNameColumn, "AB"},
                                                               {Text::kRankColumn, "BA"},
                                                               {Text::kCasesColumn, "AA"},
                                                               {Text::kFloorColumn, "BB"},
                                                               {Text::kHasCase, " A"},
                                                               {Text::kNoAgents, "AABBA"},
                                                               {Text::kHome, "ABABA"}}) {
        release.program.texts[id] = next;
        place(next, textBytes(words));
        next = uint16_t(next + words.size() + 1);
    }
    std::vector<std::string> suspects(16, "Somebody");
    suspects.back() = "Hugo Mann";
    for (const auto &[id, all] : std::map<TextGroup, std::vector<std::string>>{
             {TextGroup::kFloors, {"A", "B", "AB", "BA"}},
             {TextGroup::kNobodyHere, {"BBBA", "BBBAA", "BBBAB", "BBBBA"}},
             {TextGroup::kGreetings, {"AAAB", "AAABA", "AAABB", "AABAA"}},
             {TextGroup::kChronoskimmer,
              {"A\xff\x07\xff\x06", "B\xff\x07\xff\x06", "AA\xff\x07\xff\x06", "BB\xff\x07\xff\x06"}},
             {TextGroup::kFloorAgents, {"AAA", "BBB", "ABA", "BAB"}},
             {TextGroup::kRosterButtons, {"A", "B", "AA", "AB"}},
             {TextGroup::kSuspects, suspects}}) {
        // Every other word of the suspects' is something else.
        const int step = id == TextGroup::kSuspects ? 4 : 2;
        CarmenBytes table(all.size() * size_t(step));
        for (size_t i = 0; i < all.size(); ++i) {
            table[i * size_t(step)] = uint8_t(next);
            table[i * size_t(step) + 1] = uint8_t(next >> 8);
            place(next, textBytes(all[i]));
            next = uint16_t(next + all[i].size() + 1);
        }
        release.program.textGroups[id] = {next, int(all.size()), step};
        place(next, table);
        next = uint16_t(next + table.size());
    }

    const auto write = [&](const std::string &name, const CarmenBytes &bytes) {
        writeFile(dir / name, bytes);
        release.files.push_back({name, int64_t(bytes.size()), fs::md5File(dir / name, kDetectionHashBytes).value_or(""),
                                 fs::md5File(dir / name, 0).value_or("")});
    };
    write(carmen::kProgram, packMz(program));

    // All the same: a plain sine wave.
    CarmenBytes instruments = {12};
    for (int i = 0; i < 12; ++i)
        instruments = joined({instruments, {0, 0, 0, 0x21, 0x3f, 0xf0, 0x0f, 0, 0x21, 0, 0xf0, 0x0f, 0, 0, 0, 0}});
    CarmenBytes people;
    for (int i = 0; i < 6; ++i)
        people = joined({people, makePalette(10 + i)});
    std::map<uint16_t, CarmenBytes> main = {
        {1, instruments},
        {40, joined({{2, 0}, makePalette(2)})},
        {41, makePicture()},
        {42, makeShape()},
        {71, makePicture()},
        {72, makePicture()},
        {800, people},
        {6500, joined({makePalette(20), makePalette(21)})},
        // Pieces 1 and 2, bytes 255 - 1 and 255 - 2 but for one.
        {7001, joined({{3}, textBytes(""), textBytes(" the "), textBytes("ing")})},
        {7050, joined({{1},
                       textBytes("Look\xfd at\xfe"
                                 "door.")})},
        // Long enough for damage past what detection looks at.
        {8003, joined({{7}, textBytes("A\0B\0AB\0BA\0BB\0AAB"s), textBytes(std::string(6000, 'z'))})},
    };
    std::map<uint16_t, CarmenBytes> bubble = {{65476, {1, 1}}, {65477, makePicture()}};
    if (playable) {
        addPictureSet(main, 50, 6, 1, 6); // a crown, its makers, the sparkles
        addPictureSet(main, 30, 1);       // the title's name
        addPictureSet(main, 40, 5, 4, 5); // its letters, growing, and the credits
        addPictureSet(main, 65, 1);       // the building
        addPictureSet(main, 80, 17);      // the hall
        addPictureSet(main, 100, 20);     // the lift
        for (int floor = 0; floor < 6; ++floor)
            addPictureSet(main, uint16_t(140 + 5 * floor), floor < 2 ? 4 : 1);
        for (uint16_t id = 71; id <= 75; ++id) // Acme's staff
            main[id] = makeBlock(id - 70);
        addPictureSet(main, 200, 4); // the lab, the lounge and the Hall of Fame
        addPictureSet(main, 220, 4);
        addPictureSet(main, 240, 1);
        for (uint16_t id = 7050; id <= 7053; ++id)
            main[id] = joined({{2}, textBytes(std::string(size_t(id - 7049), 'B')), textBytes("AAAA")});
        addPictureSet(main, 67, 1); // the Chronoskimmer
        addPictureSet(main, 300, 34, 6, 9);
        addPictureSet(main, 350, 4);
        bubble[65476] = {7, 1};
        for (int i = 0; i < 7; ++i)
            bubble[uint16_t(65477 + i)] = makeBlock(i + 1);
    }
    write("CAR4.DAT", makeResourceFile(main));
    std::map<uint16_t, CarmenBytes> places;
    for (int i = 0; i < carmen::kPlaces; ++i) {
        const uint16_t id = carmen::placeId(i);
        const auto add = [&](int part, const CarmenBytes &bytes) { places[uint16_t(id + part)] = bytes; };
        add(0, joined({{uint8_t(i % 4), uint8_t(i % 2)}, textBytes("Country " + std::to_string(i))}));
        add(1, makePalette(i));
        add(2, makePicture());
        add(3, makePicture());
        add(4, joined({{1}, textBytes("All about\xfe\xff\x0b.")}));
        add(5, joined({{1}, textBytes("1500a crown")}));
        add(6, joined({{1}, textBytes("1501said\xff\x02left")}));
        add(7, joined({{2},
                       textBytes("1502was going\0"s
                                 "1503had gone"s)}));
        add(8, joined({{2},
                       textBytes("1504\0"s
                                 "1505a map\0"s
                                 "a lamp\0"s
                                 "Where\0"s
                                 "When"s)}));
    }
    write("COUNTRY.DAT", makeResourceFile(places));
    write("DOSSIERS.DAT", makeResourceFile({{850, makePicture()}}));
    write("BUBBLE.DAT", makeResourceFile(bubble));
    // Two notes and a rest, over and over: a tenth of a second at 100 ticks.
    std::map<uint16_t, CarmenBytes> speaker = {{10005, {0x80, 100, 0, 0xb8, 0x01, 5, 0, 0, 3, 0x70, 0x03, 2, 0x12, 0}}};
    std::map<uint16_t, CarmenBytes> digitised = {{10260, {0x81, 0, 0, 1, 0, 0, 0, 8, 0x80}}};
    std::map<uint16_t, CarmenBytes> tunes = {{11000, makeTune()}};
    if (playable) {
        speaker[10010] = makeBeep(20);  // the lift's bell
        speaker[10200] = makeBeep(100); // its doors, closing and opening
        speaker[10250] = makeBeep(50);
        speaker[10225] = {0, 100, 0, 0x12, 0}; // the lift on its way
        speaker[13000] = makeBeep(200);        // the title's tune, which lasts as long as the title or longer
        for (const int id : {10150, 10260, 10261, 10262, 10263, 10300})
            speaker[uint16_t(id)] = makeBeep(5);
        speaker[10302] = {0x80, 100, 0, 0xb8, 0x01, 5, 0x12, 0};
        tunes[12020] = makeTune(4);
        digitised[10260] = makeRecording(5);
        digitised[10010] = makeRecording(30);
        digitised[10200] = makeRecording(80);
        digitised[10225] = makeRecording(10, true);
        tunes[13000] = makeTune(64);
    }
    write("IBM_SND.DAT", makeResourceFile(speaker));
    write("DIGISND1.DAT", makeResourceFile({{10009, {1, 0xf8, 0x2a, 3, 0, 0, 0, 8, 0x80, 0xff, 0}}}));
    write("DIGISND2.DAT", makeResourceFile(digitised));
    write("MIDISND.DAT", makeResourceFile(tunes));
    return release;
}

} // namespace reluva::test
