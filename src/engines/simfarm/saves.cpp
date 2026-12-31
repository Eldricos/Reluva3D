// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simfarm/saves.h"

#include "common/text.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <system_error>

namespace reluva::simfarm {

namespace {

// Every farm and scenario seen is this long (docs/engines/simfarm/systems/running.md).
constexpr uintmax_t kFarmSize = 139072;

int64_t modifiedTime(const std::filesystem::path &file) {
    std::error_code ec;
    const auto written = std::filesystem::last_write_time(file, ec);
    if (ec)
        return 0;
    const auto ago = written - std::filesystem::file_time_type::clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(ago + std::chrono::system_clock::now().time_since_epoch())
        .count();
}

// The program is given it on its command line, where a space or a long name wouldn't do.
bool isShortName(const std::string &name) {
    constexpr size_t kMostLetters = 8;
    const std::string stem = name.substr(0, name.find('.'));
    return !stem.empty() && stem.size() <= kMostLetters && name.size() == stem.size() + 4 &&
           std::ranges::all_of(name, [](char c) { return c > ' ' && c < 0x7f && c != '"'; });
}

} // namespace

std::vector<SavedGameInfo> savedFarms(const std::filesystem::path &folder) {
    std::vector<SavedGameInfo> farms;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();
        std::error_code bad;
        if (!text::toUpper(name).ends_with(".SFM") || !isShortName(name) || !it->is_regular_file(bad) ||
            it->file_size(bad) != kFarmSize || bad)
            continue;
        farms.push_back({name, name.substr(0, name.size() - 4), modifiedTime(it->path())});
    }
    std::ranges::stable_sort(farms, {}, &SavedGameInfo::id); // a folder's order isn't the same everywhere
    return farms;
}

} // namespace reluva::simfarm
