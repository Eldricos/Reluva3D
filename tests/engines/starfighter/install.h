// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A made-up Star Wars: Starfighter, for its tests: an install, and its CD.

#pragma once

#include "tests/support/installshield_writer.h"
#include "tests/support/iso_writer.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A Europa packfile of `files` (name, contents), as docs/engines/starfighter/formats/pak.md lays it out. */
inline std::vector<uint8_t> makePackfile(const std::vector<std::pair<std::string, std::string>> &files) {
    std::vector<uint8_t> out(41, 0);
    const std::string mark("Europa Packfile\0\x1a\0\4", 19);
    std::copy(mark.begin(), mark.end(), out.begin());
    const auto put32 = [](std::vector<uint8_t> &v, uint32_t x) {
        for (int i = 0; i < 4; ++i)
            v.push_back(uint8_t(x >> (8 * i)));
    };
    std::vector<uint8_t> directory;
    for (const auto &[name, data] : files) {
        directory.push_back(uint8_t(name.size() + 1));
        directory.insert(directory.end(), name.begin(), name.end());
        directory.push_back(0);
        put32(directory, uint32_t(out.size()));
        put32(directory, uint32_t(data.size()));
        put32(directory, 1000000000);
        out.insert(out.end(), data.begin(), data.end());
    }
    directory.push_back(0);
    std::vector<uint8_t> header;
    put32(header, uint32_t(out.size()));
    put32(header, uint32_t(directory.size()));
    put32(header, uint32_t(files.size()));
    std::copy(header.begin(), header.end(), out.begin() + 21);
    out.insert(out.end(), directory.begin(), directory.end());
    return out;
}

/** Writes a binary file's fields, little-endian. */
struct Bytes {
    std::string data;
    Bytes &text(const std::string &s) {
        data += s;
        return *this;
    }
    Bytes &nul(const std::string &s) { return text(s).byte(0); }
    Bytes &byte(int v) {
        data += char(v);
        return *this;
    }
    Bytes &word(int v) { return byte(v).byte(v >> 8); }
    Bytes &dword(uint32_t v) { return word(int(v & 0xffff)).word(int(v >> 16)); }
    Bytes &number(float v) {
        uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        return dword(bits);
    }
    Bytes &numbers(std::initializer_list<float> values) {
        for (const float v : values)
            number(v);
        return *this;
    }
    std::vector<uint8_t> bytes() const { return {data.begin(), data.end()}; }
};

/** A square one unit wide, facing up, with `material`; coloured `red` if not negative. */
inline std::string makeMesh(const std::string &material, int red = -1) {
    Bytes out;
    out.text("MESH\r\n2.0\r\n").word(1).text(material + "\r\n");
    out.word(4).numbers({0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0});
    out.word(red < 0 ? 0 : 4);
    for (int i = 0; i < 4 && red >= 0; ++i)
        out.byte(red).byte(0).byte(0).byte(255);
    out.word(4).numbers({0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1});
    out.word(1).numbers({0, 0, 1, 0, 1, 1, 0, 1});
    out.word(2).word(0).word(1).word(2).word(0).word(2).word(3);
    return out.data;
}

/** The made-up game's files, by their paths in an install. */
inline std::vector<std::pair<std::string, std::vector<uint8_t>>> starfighterFiles() {
    return {{"Game/LECCore.dll", toBytes("the engine's core")},
            {"Game/LECGame.dll", toBytes("the game's library")},
            {"Game/common.pak", makePackfile({{"lib\\a.c3po", "class"}})},
            {"Game/resource.pak", makePackfile({{"mission\\r01.wrl", "LoadScene"}, {"cat\\r01.catalog", "ItemID"}})},
            {"Starfighter.exe", toBytes("the launcher")},
            {"Game/english.pak", makePackfile({{"ostext.catalog", "text"}})},
            {"Game/Streams/Dialog/Default.mp3", toBytes("speech")},
            {"Game/Europa.exe", toBytes("the program")}};
}

inline void writeStarfighterInstall(const std::filesystem::path &dir) {
    for (const auto &[name, data] : starfighterFiles())
        writeFile(dir / name, data);
}

/** A copy of the CD: its cabinet in GAMEDATA, the program loose beside it, and setup's own files. */
inline void writeStarfighterCd(const std::filesystem::path &dir) {
    std::vector<CabinetFile> files = {{"", "setup.inx", toBytes("setup's script")}};
    for (const auto &[name, data] : starfighterFiles()) {
        const size_t slash = name.find_last_of('/');
        CabinetFile f{slash == std::string::npos ? "" : name.substr(0, slash), name.substr(slash + 1), data};
        std::replace(f.folder.begin(), f.folder.end(), '/', '\\');
        f.loose = name == "Game/Europa.exe";
        f.compressed = !f.loose;
        files.push_back(f);
    }
    writeCabinet({dir / "GAMEDATA"}, files,
                 {{"<Support>Script", 0, 0},
                  {"Game Files", 1, 4},
                  {"Launcher Files", 5, 5},
                  {"English Files", 6, 7},
                  {"Game Exe", 8, 8}},
                 0x0100600c);
    writeFile(dir / "GAMEDATA" / "GAME" / "EUROPA.EXE", files.back().data);
}

/** The same CD as an image, a cue sheet and its track. */
inline void writeStarfighterImage(const std::filesystem::path &cue) {
    const std::filesystem::path cd = cue.parent_path().parent_path() / "image-files";
    writeStarfighterCd(cd);
    std::vector<IsoEntry> entries;
    for (const auto &[from, to] : {std::pair{"GAMEDATA/data1.hdr", "GAMEDATA/DATA1.HDR"},
                                   {"GAMEDATA/data1.cab", "GAMEDATA/DATA1.CAB"},
                                   {"GAMEDATA/GAME/EUROPA.EXE", "GAMEDATA/GAME/EUROPA.EXE"}}) {
        std::ifstream in(cd / from, std::ios::binary);
        entries.push_back({to, {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()}});
    }
    std::filesystem::path bin = cue;
    bin.replace_extension(".bin");
    writeFile(bin, makeIsoImage(entries, "SFTR_CD1", true));
    writeFile(cue, toBytes("FILE \"" + bin.filename().string() +
                           "\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"));
}

} // namespace reluva::test
