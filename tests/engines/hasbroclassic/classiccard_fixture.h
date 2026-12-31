// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up copies of Parker Brothers Classic Card Games for tests: the
// names of its files, with contents of our own.

#pragma once

#include "engines/hasbroclassic/detection.h"
#include "tests/support/installshield_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::test {

/** The contents of a made-up file: its own name. */
inline std::vector<uint8_t> named(const std::string &name) {
    return {name.begin(), name.end()};
}

/** What the game's CD plays, as its folders have it: a movie, a tutorial of the board games' and a tune. */
inline const std::vector<std::string> kCdMedia = {"Classic.pal", "Ace Smacks/ClassicIntro.smk",
                                                  "Ace Smacks/Chess_Final.smk", "Wav/BoogieMan.wav"};

/** The CD: its media, and the setup's two cabinets, with the files the game doesn't use in them too. */
inline std::vector<IsoEntry> classicCardCd() {
    std::vector<IsoEntry> files;
    for (const std::string &name : kCdMedia)
        files.push_back({name, name == "Classic.pal" ? std::vector<uint8_t>{} : named(name)});
    std::vector<CabinetFile> card;
    std::vector<CabinetFile> shared;
    for (const FileSignature &f : hasbroclassic::classicCardFiles()) {
        const size_t slash = f.name.rfind('/');
        const CabinetFile file{slash == std::string::npos ? "" : f.name.substr(0, slash),
                               slash == std::string::npos ? f.name : f.name.substr(slash + 1), named(f.name)};
        const bool own = f.name == "ClassicCard.exe" || f.name.starts_with("Menu/");
        (own ? card : shared).push_back(file);
    }
    card.push_back({"", "ToggleDirectDraw.exe", named("a tool")});
    shared.push_back({"", "Msvcrt.dll", named("Windows' own")});
    files.push_back(
        {"Card/data1.cab", makeCabinet5(card, {{"Program Executable Files", 0, uint32_t(card.size() - 1)}})});
    files.push_back(
        {"Shared/data1.cab", makeCabinet5(shared, {{"Program Executable Files", 0, uint32_t(shared.size() - 2)}})});
    files.push_back({"Autorun.exe", named("the CD's menu")});
    return files;
}

/** Writes the CD's files to a folder. */
inline void writeClassicCardCd(const std::filesystem::path &folder) {
    for (const IsoEntry &f : classicCardCd())
        writeFile(folder / f.path, f.data);
}

/**
 * Writes an install, with the installer's own files. `sized`: each of the
 * game's files as long as the known release's, as Verify Game Files wants.
 */
inline void writeClassicCardInstall(const std::filesystem::path &folder, bool sized = false) {
    for (const FileSignature &f : hasbroclassic::classicCardFiles())
        writeFile(folder / f.name, sized ? std::vector<uint8_t>(size_t(f.size), 'x') : named(f.name));
    writeFile(folder / "CardUninst.isu", named("the installer's log"));
}

} // namespace reluva::test
