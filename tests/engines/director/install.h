// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battlegammon's CD as made up for the tests: every file the game reads,
// by its name and in its format, with next to nothing in it.

#pragma once

#include "common/bytes.h"
#include "engines/director/formats/score.h"
#include "tests/engines/director/movie_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/setup_factory_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::director::test {

/** An AVI of one uncompressed frame, 2 by 2. */
inline Bytes makeFilm() {
    const auto chunk = [](const std::string &name, const Bytes &data) {
        Bytes out(name.begin(), name.end());
        put32(out, uint32_t(data.size()));
        out.insert(out.end(), data.begin(), data.end());
        return out;
    };
    const auto list = [&chunk](const std::string &name, const std::string &type, const Bytes &data) {
        Bytes body(type.begin(), type.end());
        body.insert(body.end(), data.begin(), data.end());
        return chunk(name, body);
    };
    Bytes stream{'v', 'i', 'd', 's', 'D', 'I', 'B', ' '};
    stream.resize(56);
    Bytes format;
    for (const uint32_t v : {40U, 2U, 2U, 1U | 24U << 16, 0U, 16U, 0U, 0U, 0U, 0U})
        put32(format, v);
    Bytes streams = chunk("strh", stream);
    const Bytes picture = chunk("strf", format);
    streams.insert(streams.end(), picture.begin(), picture.end());
    Bytes body = list("LIST", "hdrl", list("LIST", "strl", streams));
    const Bytes frames = list("LIST", "movi", chunk("00db", Bytes(16, 0x40)));
    body.insert(body.end(), frames.begin(), frames.end());
    return list("RIFF", "AVI ", body);
}

/**
 * The places of the pieces: piece 2 of line 3 at 300,2, the pieces borne off and those on the bar after line 24.
 * No piece is near two lines.
 */
inline Bytes makePlaces() {
    const char *const others[] = {"hBlack", "hWhite", "bBlack", "bWhite"};
    std::string text;
    for (int line = 1; line <= 28; ++line) {
        text += line <= 24 ? "Line" + std::to_string(line) + (line < 10 ? " " : "") : others[line - 25];
        text += " : ";
        for (int piece = 1; piece <= 15; ++piece)
            text += "p" + std::to_string(piece) + "( " + std::to_string(line * 100) + ",  " + std::to_string(piece) +
                    ")" + (piece < 15 ? ", " : ";\r\n");
    }
    return {text.begin(), text.end()};
}

/** The installer's archive with one file in it, `name` of `data`, in a folder. */
inline Bytes makeSetupArchive(const std::string &name, const Bytes &data) {
    constexpr uint32_t kData = 0xff;
    const std::string folder = "Group1";
    const Bytes packed = reluva::test::packLiterals(data);
    const uint32_t folders = kData + uint32_t(packed.size());
    const uint32_t files = folders + 6 + uint32_t(folder.size());
    const uint32_t length = 30 + uint32_t(name.size());
    Bytes out(files + length);
    writeLE32(out.data(), 0x8c655d13);
    writeLE16(out.data() + 0x0c, 1);
    writeLE32(out.data() + 0x29, folders);
    writeLE32(out.data() + 0x2d, files - folders);
    writeLE16(out.data() + 0x31, 1);
    writeLE32(out.data() + 0x33, files);
    writeLE32(out.data() + 0x37, length);
    std::copy(packed.begin(), packed.end(), out.begin() + kData);
    writeLE16(out.data() + folders + 2, uint16_t(files - folders));
    writeLE16(out.data() + folders + 4, uint16_t(folder.size()));
    std::copy(folder.begin(), folder.end(), out.begin() + folders + 6);
    writeLE32(out.data() + files + 3, uint32_t(data.size()));
    writeLE32(out.data() + files + 7, uint32_t(packed.size()));
    writeLE32(out.data() + files + 11, kData);
    writeLE16(out.data() + files + 23, uint16_t(length));
    out[files + 29] = uint8_t(name.size());
    std::copy(name.begin(), name.end(), out.begin() + files + 30);
    return out;
}

/** The manual in the made-up installer. */
inline const Bytes kManualBytes = {'%', 'P', 'D', 'F'};
/** How many files of cdFiles() the game reads as it plays. */
constexpr size_t kGameFiles = 34;

/** A cast of one bitmap, 4 by 2 in 8 bits, and a film loop of it, two frames long. */
inline Chunks makeSmallCast() {
    const Bytes bits = {3, 6, 6, 255, 255, 253, 9}; // packed: four as they are, and four of the same
    const Bytes loop = makeScore({{{spriteAt(1), makeSprite(-1, 1, 8, 8, 4, 2)}}, {{spriteAt(1) + 14, words({20})}}});
    return makeCast({{1, 1, "piece", bitmapDetails(4, 2, 8, 4), {{"BITD", bits}}},
                     {2, 2, "moves", words({7, 6, 9, 22, 0, 14, 0}), {{"SCVW", loop}}}});
}

/**
 * The game's movie, small: its own cast of a picture in 32 bits, a field, a
 * sound, a film and a script; the casts it links; and three frames, the second
 * labelled, where the movie stays until the sprite in it is clicked.
 */
inline Bytes makeMainMovie() {
    const Bytes picture = {253, 0, 3, 250, 0, 0, 90, 3, 0, 250, 0, 60, 3, 0, 0, 250, 30}; // a row of four pixels
    const std::vector<std::string> names = {"mouseUp", "me", "goLabel", "go", "exitFrame", "frame"};
    // on mouseUp me: go goLabel
    const Bytes script = makeScript({{0, {1}, {}, {0x4a, 2, 0x42, 1, 0x57, 3, 0x01}}}, {}, {2});
    // on exitFrame: go the frame
    const Bytes stay = makeScript({{4, {}, {}, {0x5f, 5, 0x42, 1, 0x57, 3, 0x01}}});
    const std::vector<MadeMember> members = {
        {1, 1, "board", bitmapDetails(4, 1, 32, 16), {{"BITD", picture}}},
        {2, 3, "Message", {}, {{"STXT", makeText("Your move")}}},
        {3, 6, "click", {}, {{"sndH", soundHeader(11025, 8, 1, 4)}, {"sndS", {0, 128, 255, 128}}}},
        {4, 10, "gothic", {}, {}, 0, "gothic.avi"},
        {6, 11, "button", words({1}), {}, 2},
        {7, 11, "stay", words({1}), {}, 3}};
    const Bytes score = makeScore(
        {{{spriteAt(1), makeSprite(1, 1, 32, 24, 64, 48)}, {24, makeTempo(15)}},
         {{0, words({1, 7})},
          {spriteAt(2), makeSprite(10, 1, 20, 20, 8, 8, kInkMatte, 0, 2)},
          {spriteAt(3), makeSprite(1, 2, 2, 40, 30, 6)}},
         {{0, words({0, 0})}, {spriteAt(2), makeSprite(1, 99, 30, 30, 5, 5)}}},
        {2}, {longs({2, 2, 0, 0, 7}), joined({words({1, 6}), longs({4})}), reluva::test::toBytes("[#goLabel: 3]")});
    const Chunks before = makeCast(members);
    Chunks more = makeScripts(kFirstMade + uint32_t(before.size()), names, {makeAttached(script), makeAttached(stay)});
    more.emplace_back("VWSC", score);
    more.emplace_back("VWLB", makeLabels({{2, "Start"}}));
    more.emplace_back("MCsL", makeCastList({"backGammonAPI", "All AVI", "dCAC", "dFUT", "dGOL", "dMAR", "dSKU",
                                            "Victory", "Dice", "dCRY"}));
    return makeMovieFile("MV93", makeCast(members, more));
}

/** The CD's files: those the game reads, its help and icon, and others an import leaves behind. */
inline std::vector<reluva::test::IsoEntry> cdFiles() {
    std::vector<reluva::test::IsoEntry> files;
    files.push_back({"Battlegammon.dxr", makeMainMovie()});
    for (const char *movie : {"Start", "Purge", "End"})
        files.push_back(
            {std::string(movie) + ".dxr", makeMovieFile("MV93", makeCast({}, {{"VWSC", makeScore({{}})}}))});
    for (const char *cast :
         {"backGammonAPI", "All AVI", "dCAC", "dCRY", "dFUT", "dGOL", "dMAR", "dSKU", "Dice", "Victory"})
        files.push_back({std::string(cast) + ".cxt", makeMovieFile("MC95", makeSmallCast())});
    for (const char *film : {"mainmovie", "gothic", "gotback", "canyon", "canback", "Sci_fi", "sciback"})
        files.push_back({std::string("AVI/") + film + ".avi", makeFilm()});
    for (const char *view : {"2d", "2dr", "3d", "3dr"})
        for (const char *board : {"Canyon", "Desert", "Gothic"})
            files.push_back({std::string(view) + board + ".cfg", makePlaces()});
    files.push_back({"Xtras/Notify.x32", {'M', 'Z', 0}});
    files.push_back({"BG HELP.HLP", {1}});
    files.push_back({"BG01.ICO", {1}});
    files.push_back({"Battlegammon.exe", {'M', 'Z', 0}});
    files.push_back({"Xtras/FILEIO.X32", {'M', 'Z', 0}});
    files.push_back({"Aread32.exe", {'M', 'Z', 0}});
    files.push_back({"_SETUP.1", makeSetupArchive("Battlegammonmanual.PDF", kManualBytes)});
    return files;
}

/** A copy of the CD in `dir`. */
inline void writeCd(const std::filesystem::path &dir) {
    for (const reluva::test::IsoEntry &file : cdFiles())
        reluva::test::writeFile(dir / file.path, file.data);
}

} // namespace reluva::director::test
