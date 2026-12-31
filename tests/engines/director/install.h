// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battlegammon's CD as made up for the tests: every file the game reads,
// by its name and in its format, with next to nothing in it.

#pragma once

#include "common/bytes.h"
#include "tests/support/iso_writer.h"
#include "tests/support/setup_factory_writer.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::director::test {

using Bytes = std::vector<uint8_t>;

inline void put32(Bytes &out, uint32_t v) {
    out.resize(out.size() + 4);
    writeLE32(out.data() + out.size() - 4, v);
}

/** A name as a Director file made on Windows has it: backwards. */
inline void putName(Bytes &out, const std::string &name) {
    out.insert(out.end(), name.rbegin(), name.rend());
}

/**
 * A movie ("MV93") or a cast ("MC95") with `chunks`, a name and its bytes
 * each, after the two of the map; the last record of the map is an unused one.
 */
inline Bytes makeMovieFile(const std::string &kind, const std::vector<std::pair<std::string, Bytes>> &chunks) {
    constexpr uint32_t kMap = 44; // after the file's header and `imap`
    const uint32_t records = uint32_t(chunks.size()) + 4;
    const uint32_t mapSize = 24 + 20 * records;
    Bytes body;
    Bytes map;
    const auto record = [&map](const std::string &name, uint32_t size, uint32_t at) {
        putName(map, name);
        for (const uint32_t v : {size, at, 0U, 0U})
            put32(map, v);
    };
    for (const auto &[name, data] : chunks) {
        record(name, uint32_t(data.size()), kMap + 8 + mapSize + uint32_t(body.size()));
        putName(body, name);
        put32(body, uint32_t(data.size()));
        body.insert(body.end(), data.begin(), data.end());
        body.resize((body.size() + 1) & ~size_t{1});
    }
    const uint32_t whole = kMap + 8 + mapSize + uint32_t(body.size()) - 8;
    const Bytes theirs = std::move(map);
    map.clear();
    record("RIFX", whole, 0);
    record("imap", 24, 12);
    record("mmap", mapSize, kMap);
    map.insert(map.end(), theirs.begin(), theirs.end());
    record("free", 0, 0);

    Bytes out;
    putName(out, "RIFX");
    put32(out, whole);
    putName(out, kind);
    putName(out, "imap");
    put32(out, 24);
    for (const uint32_t v : {1U, kMap, 0x4c7U, 0U, 0U, 0U})
        put32(out, v);
    putName(out, "mmap");
    put32(out, mapSize);
    out.resize(out.size() + 24);
    uint8_t *header = out.data() + kMap + 8;
    writeLE16(header, 24);
    writeLE16(header + 2, 20);
    writeLE32(header + 4, records);
    writeLE32(header + 8, records);
    out.insert(out.end(), map.begin(), map.end());
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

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

/** The places of the pieces: every one at the stage's corner. */
inline Bytes makePlaces() {
    std::string text;
    for (int line = 0; line < 28; ++line) {
        text += "Line : ";
        for (int piece = 1; piece <= 15; ++piece)
            text += "p" + std::to_string(piece) + "(  0,  0)" + (piece < 15 ? ", " : ";\r\n");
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

/** The CD's files: those the game reads, its help and icon, and others an import leaves behind. */
inline std::vector<reluva::test::IsoEntry> cdFiles() {
    std::vector<reluva::test::IsoEntry> files;
    for (const char *movie : {"Battlegammon", "Start", "Purge", "End"})
        files.push_back({std::string(movie) + ".dxr", makeMovieFile("MV93", {{"VWSC", {1, 2, 3}}})});
    for (const char *cast :
         {"backGammonAPI", "All AVI", "dCAC", "dCRY", "dFUT", "dGOL", "dMAR", "dSKU", "Dice", "Victory"})
        files.push_back({std::string(cast) + ".cxt", makeMovieFile("MC95", {{"CASt", {4}}, {"BITD", {5, 6}}})});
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
