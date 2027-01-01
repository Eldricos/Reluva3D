// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/saved_games.h"

#include "common/stream.h"
#include "common/text.h"
#include "engines/director/battlegammon/save.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <system_error>

namespace reluva::director::battlegammon {

std::vector<SavedGameInfo> savedGames(const std::filesystem::path &folder) {
    namespace chrono = std::chrono;
    std::vector<SavedGameInfo> found;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::filesystem::path &file = it->path();
        std::error_code unread;
        std::vector<uint8_t> bytes;
        Save save;
        if (!text::equalsIgnoreCase(file.extension().string(), ".bbg") || !it->is_regular_file(unread) ||
            !readFile(file, bytes) || readSave(bytes, save))
            continue;
        const auto time = it->last_write_time(unread);
        const auto ago = time - std::filesystem::file_time_type::clock::now();
        const auto modified = chrono::system_clock::now().time_since_epoch() + ago;
        found.push_back({file.filename().string(), file.stem().string(),
                         unread ? 0 : chrono::duration_cast<chrono::seconds>(modified).count()});
    }
    std::stable_sort(found.begin(), found.end(), [](const SavedGameInfo &a, const SavedGameInfo &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.id < b.id;
    });
    return found;
}

Beginning continueFrom(const std::string &file) {
    // The opening film's frame runs Init, and the button gameLoad runs loadGame.
    return {"Option", {"Init", "loadGame"}, file};
}

} // namespace reluva::director::battlegammon
