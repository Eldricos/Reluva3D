// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/game_files.h"

#include "common/fs.h"
#include "engines/nightfire/formats/assets.h"

#include <memory>

namespace reluva::nightfire {

namespace {

// engine.dll's file open asks its search paths before the archive
// (0x43040a15-0x43040ab7).
constexpr int kLoosePriority = 1;
constexpr int kArchivePriority = 0;

} // namespace

Error openGameFiles(const std::filesystem::path &install, SearchSet &files) {
    files.clear();
    const auto bond = fs::findDirectory(install, "bond");
    if (!bond)
        return Error::fail("No bond folder in " + install.string());
    // All of bond/, the archive and the DLLs too, as the game's own search
    // finds it; in a retail install no loose file has an archived one's name.
    auto loose = std::make_unique<DirectoryArchive>();
    if (Error err = loose->open(*bond))
        return err;
    if (const auto path = fs::findFile(*bond, "assets.007")) {
        auto archive = std::make_unique<AssetsArchive>();
        if (Error err = archive->open(*path))
            return err;
        files.add(std::move(archive), kArchivePriority);
    }
    files.add(std::move(loose), kLoosePriority);
    return Error::success();
}

} // namespace reluva::nightfire
