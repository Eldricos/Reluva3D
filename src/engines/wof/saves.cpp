// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/saves.h"

#include "common/log.h"
#include "common/stream.h"

#include <string>
#include <system_error>

namespace reluva::wof {

namespace {

constexpr const char *kChampionsFile = "CLIST.DAT";
constexpr const char *kUsedFile = "USED.DAT";

} // namespace

Error Saves::load(GameData &data) const {
    // Reads a file for `use`, if there is one.
    const auto with = [&](const char *name, const auto &use) {
        const std::filesystem::path path = _folder / name;
        std::error_code ec;
        if (_folder.empty() || !std::filesystem::exists(path, ec))
            return Error::success();
        std::vector<uint8_t> bytes;
        const Error e = readFile(path, bytes) ? use(bytes) : Error::fail("It can't be read");
        return e ? Error::fail(path.string() + ": " + e.message +
                               ". Restore it from a backup, or delete it to start with the game's own")
                 : e;
    };
    if (Error e = with(kUsedFile, [&](const auto &bytes) { return data.puzzles.takeMarks(bytes); }))
        return e;
    return with(kChampionsFile, [&](const auto &bytes) { return readChampions(bytes, data.champions); });
}

void Saves::keep(const Puzzles &puzzles) const {
    write(kUsedFile, puzzles.marks());
}

void Saves::keep(std::span<const Champion> champions) const {
    write(kChampionsFile, writeChampions(champions));
}

void Saves::write(const char *name, const std::vector<uint8_t> &bytes) const {
    if (_folder.empty())
        return;
    const std::filesystem::path path = _folder / name;
    // Whole beside it first, so that a full disk or a crash leaves what was there.
    std::filesystem::path whole = path;
    whole += ".new";
    std::error_code ec;
    std::filesystem::create_directories(_folder, ec);
    const bool written = writeFile(whole, bytes);
    if (written)
        std::filesystem::rename(whole, path, ec);
    if (!written || ec) {
        log::warning("Wheel of Fortune: %s couldn't be saved", path.string().c_str());
        std::filesystem::remove(whole, ec);
    }
}

} // namespace reluva::wof
