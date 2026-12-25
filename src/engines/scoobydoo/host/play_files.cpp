// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/play_files.h"

#include "common/fs.h"
#include "common/md5.h"

#include <optional>

namespace reluva::scoobydoo {

std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::filesystem::path &save) {
    const auto digested = [](const char *what, const std::optional<std::filesystem::path> &file) {
        // One that can't be read has no digest, and is no release's.
        return PlayFiles{what, file ? 1u : 0u, file ? fs::md5File(*file, 0).value_or("") : ""};
    };
    auto scripts = save.empty() ? std::nullopt : fs::findFile(save, "Mummy.mms");
    if (!scripts)
        scripts = fs::findFile(game, "Mummy.mms");
    // Reluva loads the program itself, from the game's folder alone.
    return {digested("program", fs::findFile(game, "Scooby.exe")), digested("scripts", scripts)};
}

const std::vector<PlayRelease> &playReleases() {
    static const std::vector<PlayRelease> kReleases = {
        {"English", {"642e6c8d492e452d3a9f536c59676775", "70d4fa79608a4ef53c82f81eabbce144"}},
    };
    return kReleases;
}

} // namespace reluva::scoobydoo
