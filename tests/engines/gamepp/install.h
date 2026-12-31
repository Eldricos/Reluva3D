// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Force Commander install and its CDs made up for tests: the files
// they're recognised by, with archives of our own.

#include "common/bytes.h"
#include "common/stream.h"
#include "engines/gamepp/detection.h"
#include "engines/gamepp/formats/rpk.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A file of a made-up game: its path, '/' between folders, and its contents. */
using MadeUpFile = std::pair<std::string, std::string>;

/** An archive of `files`, laid out as docs/engines/gamepp/formats/rpk.md says. */
inline std::vector<uint8_t> makeRpk(const std::vector<MadeUpFile> &files) {
    std::map<std::string, uint32_t> names;                                // to their ids
    std::map<std::string, uint32_t> folders{{"", gamepp::kRpkTopFolder}}; // by path, to their numbers
    MemoryWriteStream nameTable;
    MemoryWriteStream folderTable;
    MemoryWriteStream fileTable;
    std::string contents;
    const auto nameId = [&](const std::string &name) {
        const auto [it, added] = names.emplace(name, uint32_t(names.size() + 1));
        if (added) {
            nameTable.writeUint32LE(it->second);
            nameTable.writeUint32LE(uint32_t(name.size()));
            nameTable.writeString(name);
        }
        return it->second;
    };
    for (const auto &[path, data] : files) {
        size_t start = 0;
        for (size_t slash = path.find('/'); slash != std::string::npos; slash = path.find('/', start)) {
            const uint32_t parent = folders.at(start ? path.substr(0, start - 1) : "");
            const auto [it, added] = folders.emplace(path.substr(0, slash), uint32_t(folders.size() + 1));
            if (added) {
                folderTable.writeUint32LE(it->second);
                folderTable.writeFixedString("", 8);
                folderTable.writeUint32LE(nameId(path.substr(start, slash - start)));
                folderTable.writeUint32LE(parent);
                folderTable.writeFixedString("", gamepp::kRpkDateSize);
            }
            start = slash + 1;
        }
        fileTable.writeFixedString("", 8);
        fileTable.writeUint32LE(nameId(path.substr(start)));
        fileTable.writeUint32LE(folders.at(start ? path.substr(0, start - 1) : ""));
        fileTable.writeFixedString("", gamepp::kRpkDateSize);
        fileTable.writeUint32LE(uint32_t(gamepp::kRpkHeaderSize + contents.size()));
        fileTable.writeUint32LE(uint32_t(data.size()));
        contents += data;
    }

    MemoryWriteStream out;
    const auto append = [&](const MemoryWriteStream &table) { out.write(table.data().data(), table.size()); };
    out.write(gamepp::kRpkMark, sizeof(gamepp::kRpkMark));
    out.writeUint32LE(uint32_t(contents.size()));
    out.writeString(contents);
    const uint32_t directory = out.size();
    out.writeUint32LE(0);
    out.writeUint32LE(uint32_t(names.size()));
    append(nameTable);
    out.writeFixedString("", 16 + gamepp::kRpkDateSize);
    out.writeUint32LE(uint32_t(folders.size() - 1));
    append(folderTable);
    out.writeUint32LE(uint32_t(files.size()));
    append(fileTable);
    // Each counted back from the byte after it.
    out.writeUint32LE(uint32_t(sizeof(gamepp::kRpkMark)) - (out.size() + 4));
    out.writeUint32LE(directory - (out.size() + 4));
    out.write(gamepp::kRpkMark, sizeof(gamepp::kRpkMark));
    return out.data();
}

/** What an install takes from the first CD, and the setup files beside it there. */
///@{
inline std::vector<MadeUpFile> firstCdInstalled() {
    const std::vector<uint8_t> data = makeRpk({{"Fonts/info.pro", "made up"}, {"project.gam", "x"}});
    return {{gamepp::kProgram, "made up"},
            {gamepp::kMainArchive, std::string(data.begin(), data.end())},
            {"Resource/Music/1202 - MasterScreen.imu", "music"},
            {"Install/Focom.rtf", "guide"},
            {"Force.exe", "launcher"},
            {"Readme.txt", "readme"}};
}
inline std::vector<MadeUpFile> firstCdSetup() {
    return {{"AUTORUN.INF", "setup"},
            {"DIRECTX/dsetup.dll", "setup"},
            {"Install/SETUP.EXE", "setup"},
            {"Install/_ISDEL.EXE", "setup"}};
}
///@}

/** The speech, which the second CD has alone. */
inline MadeUpFile speechArchive() {
    const std::vector<uint8_t> data = makeRpk({{"Voice Lines/a.wav", "speech"}});
    return {gamepp::kSpeechArchive, std::string(data.begin(), data.end())};
}

/** Writes each file under `dir`. */
inline void writeMadeUp(const std::filesystem::path &dir, const std::vector<MadeUpFile> &files) {
    for (const auto &[path, data] : files) {
        const std::filesystem::path file = dir / path;
        std::filesystem::create_directories(file.parent_path());
        writeFile(file, {data.begin(), data.end()});
    }
}

/** An install, in `dir`: without the cut scenes, as setup makes it. */
inline void makeForceCommander(const std::filesystem::path &dir) {
    writeMadeUp(dir, firstCdInstalled());
    writeMadeUp(dir, {speechArchive()});
}

} // namespace reluva::test
