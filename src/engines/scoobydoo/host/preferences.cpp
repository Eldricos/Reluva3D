// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/preferences.h"

#include "common/stream.h"

#include <system_error>
#include <vector>

namespace reluva::scoobydoo {

namespace {

// Beside the program, which is at C:\ (0x445690, by GetModuleFileNameA).
constexpr const char *kIniName = "Scooby.ini";

} // namespace

Error writePreferences(const std::filesystem::path &saveDir, const Preferences &preferences) {
    std::string text;
    for (const auto &[key, value] : preferences)
        if (!value.empty())
            text += key + "=" + value + "\r\n";
    const std::filesystem::path path = saveDir / kIniName;
    std::error_code ec;
    if (text.empty()) {
        std::filesystem::remove(path, ec);
        return ec ? Error::fail("Cannot remove " + path.string() + ": " + ec.message()) : Error::success();
    }
    std::filesystem::create_directories(saveDir, ec);
    // The section the program reads them from (0x4a7538).
    text = "[Preferences]\r\n" + text;
    if (!writeFile(path, std::vector<uint8_t>(text.begin(), text.end())))
        return Error::fail("Cannot write " + path.string());
    return Error::success();
}

} // namespace reluva::scoobydoo
