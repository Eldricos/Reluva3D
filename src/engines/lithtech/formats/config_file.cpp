// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/formats/config_file.h"

#include "engines/lithtech/detection.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <system_error>
#include <vector>

namespace reluva::lithtech {

namespace {

constexpr const char *kProfile = "game.cfg";
constexpr const char *kUnlock = "unlockallcourses";

// Where a value is in the text, without its quotes.
struct Place {
    size_t at = 0;
    size_t size = 0;
};

bool sameName(const std::string &a, const std::string &b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

// The value on the line of `text` from `at` to `end`, if it's `name`'s:
// "name" "value" and nothing before it.
std::optional<Place> valueOn(const std::string &text, size_t at, size_t end, const std::string &name) {
    size_t quotes[4];
    size_t from = at;
    for (size_t &quote : quotes) {
        quote = text.find('"', from);
        if (quote >= end)
            return std::nullopt;
        from = quote + 1;
    }
    if (quotes[0] != at || !sameName(text.substr(at + 1, quotes[1] - at - 1), name))
        return std::nullopt;
    return Place{quotes[2] + 1, quotes[3] - quotes[2] - 1};
}

// The last line counts, as each is a command that sets it.
std::optional<Place> find(const std::string &text, const std::string &name) {
    std::optional<Place> found;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        if (const auto place = valueOn(text, at, end, name))
            found = place;
        at = end + 1;
    }
    return found;
}

} // namespace

std::optional<std::string> variable(const std::string &text, const std::string &name) {
    const auto place = find(text, name);
    return place ? std::optional(text.substr(place->at, place->size)) : std::nullopt;
}

void setVariable(std::string &text, const std::string &name, const std::string &value) {
    if (const auto place = find(text, name)) {
        text.replace(place->at, place->size, value);
        return;
    }
    if (!text.empty() && text.back() != '\n')
        text += "\r\n";
    text += '"' + name + "\" \"" + value + "\"\r\n";
}

Error unlockCourses(const std::filesystem::path &gameDir, const std::filesystem::path &saveDir, bool unlock) {
    const std::filesystem::path to = saveDir.empty() ? gameFolder(gameDir) : saveDir;
    auto file = fs::findFile(to, kProfile);
    const std::filesystem::path written = file.value_or(to / kProfile);
    if (!file)
        file = fs::findFile(gameFolder(gameDir), kProfile);
    std::vector<uint8_t> bytes;
    if (file && !readFile(*file, bytes))
        return Error::fail("Cannot read " + file->string());
    std::string text(bytes.begin(), bytes.end());
    const auto now = variable(text, kUnlock);
    if ((now && std::strtod(now->c_str(), nullptr) != 0) == unlock)
        return Error::success();
    setVariable(text, kUnlock, unlock ? "1.0" : "0.0");
    std::error_code ec;
    std::filesystem::create_directories(to, ec);
    if (!writeFile(written, {text.begin(), text.end()}))
        return Error::fail("Cannot write " + written.string());
    return Error::success();
}

} // namespace reluva::lithtech
