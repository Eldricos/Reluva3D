// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up files for LithTech's tests: a small .REZ archive, and an install
// of Mini Golf Master 2 with nothing of the game's in it.

#pragma once

#include "tests/support/zip_writer.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::test {

/** An archive holding NOTE.TXT, and FACE.DTX in the folder ART. */
inline std::vector<uint8_t> makeRez() {
    std::vector<uint8_t> out(168);
    const auto put32 = [](std::vector<uint8_t> &v, uint32_t x) {
        for (int i = 0; i < 4; ++i)
            v.push_back(uint8_t(x >> (8 * i)));
    };
    const auto set32 = [&](size_t at, uint32_t x) {
        for (int i = 0; i < 4; ++i)
            out[at + size_t(i)] = uint8_t(x >> (8 * i));
    };
    const auto text = [](std::vector<uint8_t> &v, const std::string &s) {
        v.insert(v.end(), s.begin(), s.end());
        v.push_back(0);
    };
    const auto file = [&](std::vector<uint8_t> &folder, const std::string &name, const std::string &reversed,
                          const std::string &contents, uint32_t keys) {
        for (const uint32_t v : {0u, uint32_t(out.size()), uint32_t(contents.size()), 1u, 10000000u})
            put32(folder, v);
        for (size_t i = 0; i < 4; ++i)
            folder.push_back(i < reversed.size() ? uint8_t(reversed[i]) : uint8_t(0));
        put32(folder, keys);
        text(folder, name);
        text(folder, "");
        for (uint32_t i = 0; i < keys; ++i)
            put32(folder, i);
        out.insert(out.end(), contents.begin(), contents.end());
    };
    const std::string signature = "\r\nRezMgr Version 1 ";
    std::copy(signature.begin(), signature.end(), out.begin());
    set32(127, 1);
    std::vector<uint8_t> root;
    std::vector<uint8_t> art;
    file(art, "FACE", "XTD", "a face", 2);
    file(root, "NOTE", "TXT", "a note", 0);
    const uint32_t artAt = uint32_t(out.size());
    out.insert(out.end(), art.begin(), art.end());
    for (const uint32_t v : {1u, artAt, uint32_t(art.size()), 1u})
        put32(root, v);
    text(root, "ART");
    set32(131, uint32_t(out.size()));
    set32(135, uint32_t(root.size()));
    out.insert(out.end(), root.begin(), root.end());
    return out;
}

/** The files the game needs, by name, as its folder has them. */
inline std::vector<ZipFile> makeGameFiles() {
    std::vector<ZipFile> files;
    for (const char *name : {"client.exe", "cshell.dll", "object.lto", "default.cfg", "d3d.ren", "mss32.dll",
                             "MP3DEC.ASI", "CRes.dll", "SRes.dll", "DE_Msg.dll", "MiniGolf.exe"})
        files.push_back({name, toBytes(std::string("made-up ") + name), {}});
    files.push_back({"MINIGOLF.REZ", makeRez(), {}});
    return files;
}

/** The game installed in `dir`, its files in Game. */
inline void makeInstall(const std::filesystem::path &dir) {
    for (const ZipFile &file : makeGameFiles())
        writeFile(dir / "Game" / file.name, file.data);
    writeFile(dir / "assets" / "instructions.htm", toBytes("how to play"));
}

} // namespace reluva::test
