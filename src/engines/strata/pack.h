// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::strata {

struct Project;

/** A packed game's file: a project in one zip archive (docs/engines/strata/formats/pack.md). */
constexpr const char *kPackExtension = ".spak";
/** The most a pack may hold, packed or unpacked: well under the 4 GiB a zip archive without Zip64 can. */
constexpr uint64_t kMaxPackBytes = uint64_t(1) << 30;
/** The most files a pack may hold: under the 65,535 a zip archive without Zip64 can. */
constexpr size_t kMaxPackFiles = 20000;

/** A file to go in a zip archive: its name there, '/' between folders, and its bytes. */
struct PackFile {
    std::string name;
    std::vector<uint8_t> bytes;
};

/**
 * Writes `files` to `out` as a zip archive, each stored as it is, in the
 * order given, dated 1 January 1980 so the same files make the same
 * archive. `out` is replaced only once the whole archive is written.
 */
Error writeZip(const std::filesystem::path &out, const std::vector<PackFile> &files);

/**
 * The files of the project in `dir` that a pack holds, sorted by name:
 * every file but those in prefabs/, which only the editor uses, hidden
 * ones (a name starting with '.'), and packs.
 */
Error packFiles(const std::filesystem::path &dir, std::vector<PackFile> &out);

/**
 * Packs the project in `dir` into `out`, as packFiles() chooses.
 * @param count Set to how many files went in, when given.
 */
Error writePack(const std::filesystem::path &dir, const std::filesystem::path &out, size_t *count = nullptr);

/**
 * The pack a game folder holds, if it holds no strata.ini: its one file
 * ending .spak, in any case, or empty if it has none.
 * @return An error naming them if it holds more than one.
 */
Error findPack(const std::filesystem::path &dir, std::filesystem::path &pack);

/**
 * Unpacks `pack` into the folder `into`, which is made and mustn't be there
 * yet. Each file's CRC-32 is checked. A pack whose names would leave `into`
 * (an absolute one, "..", a drive or a backslash), that holds no strata.ini,
 * or that is over kMaxPackFiles or kMaxPackBytes is refused, and what was
 * unpacked of it taken away again.
 */
Error unpack(const std::filesystem::path &pack, const std::filesystem::path &into);

/**
 * A pack unpacked to be played: into a folder of its own, made new in the
 * system's temporary folder for only this user to read, and taken away
 * again when this is.
 */
class UnpackedPack {
public:
    UnpackedPack() = default;
    UnpackedPack(const UnpackedPack &) = delete;
    UnpackedPack &operator=(const UnpackedPack &) = delete;
    ~UnpackedPack();

    /** Unpacks `pack`; what an earlier call unpacked is taken away first. */
    Error open(const std::filesystem::path &pack);
    /** The folder it's unpacked in; empty until open() succeeds. */
    const std::filesystem::path &dir() const { return _dir; }

private:
    void close();

    std::filesystem::path _root; // what's taken away: the folder made, with the game in it
    std::filesystem::path _dir;
};

/**
 * Reads the project in `dir` (Project::load) to play or check: one in a
 * pack is unpacked into `unpacked` first and read from there, its files to
 * be read as a folder's for as long as `unpacked` lasts, its `pack` still
 * naming the pack.
 */
Error loadProject(const std::filesystem::path &dir, Project &project, UnpackedPack &unpacked);

} // namespace reluva::strata
