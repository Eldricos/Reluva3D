// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/game_files.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

// A folder with more in it isn't one game's.
constexpr int kDeepest = 6; // the file itself counted
constexpr size_t kMostFiles = 1000;
constexpr int kMostListed = 2000;    // for a name in another case, in all its folders
constexpr size_t kLongestName = 250; // Windows has 260 for the whole path

// Windows has no path for a name that isn't.
bool isUtf8(std::string_view s) {
    for (size_t i = 0; i < s.size();) {
        const size_t from = i;
        const uint32_t code = text::nextUtf8(s, i);
        const size_t fewest = code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
        // U+FFFD stands for a wrong one, too.
        const bool wrong = code == 0xfffd && s.substr(from, i - from) != "\xef\xbf\xbd";
        if (wrong || i - from != fewest || code > 0x10ffff || (code >= 0xd800 && code < 0xe000))
            return false;
    }
    return true;
}

// Whether a name is the same once it's been written in a line and read back.
bool canBeListed(std::string_view file) {
    return staysInFolder(file) && file.front() != ' ' && file.back() != ' ' &&
           std::none_of(file.begin(), file.end(), [](char c) { return uint8_t(c) < ' ' || c == 0x7f; });
}

} // namespace

bool staysInFolder(std::string_view file) {
    if (file.empty() || file.size() > kLongestName || file.find_first_of("\\:") != std::string_view::npos ||
        !isUtf8(file))
        return false;
    const std::filesystem::path path = fs::fromUtf8(file);
    return path.is_relative() && !path.has_root_path() && std::distance(path.begin(), path.end()) <= kDeepest &&
           std::none_of(path.begin(), path.end(), [](const auto &part) { return part == ".." || part.empty(); });
}

std::filesystem::path pathOf(const std::filesystem::path &folder, std::string_view file) {
    // A game made where case doesn't matter has to work where it does.
    std::filesystem::path path = folder;
    int listed = 0;
    for (const std::filesystem::path &part : fs::fromUtf8(file)) {
        std::error_code ec;
        std::filesystem::path next = path / part;
        if (!std::filesystem::exists(next, ec)) {
            const std::string name = fs::toLower(fs::toUtf8(part));
            for (std::filesystem::directory_iterator it(path, ec), end; !ec && it != end && listed < kMostListed;
                 it.increment(ec), ++listed)
                if (fs::toLower(fs::toUtf8(it->path().filename())) == name) {
                    next = it->path();
                    break;
                }
        }
        path = std::move(next);
    }
    return path;
}

Error readGameFile(const std::filesystem::path &file, std::uintmax_t most, std::vector<uint8_t> &out) {
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (!ec && size > most)
        return Error::fail("it's too large: " + std::to_string(most >> 20) + " MB at most");
    if (ec || !readFile(file, out))
        return Error::fail("it can't be read");
    return Error::success();
}

bool isThere(const std::filesystem::path &folder, std::string_view file) {
    std::error_code ec;
    return std::filesystem::is_regular_file(pathOf(folder, file), ec);
}

bool endsIn(std::string_view file, std::span<const std::string_view> endings) {
    return std::any_of(endings.begin(), endings.end(),
                       [file](std::string_view ending) { return text::hasSuffixIgnoreCase(file, ending); });
}

std::vector<std::string> filesIn(const std::filesystem::path &folder, std::span<const std::string_view> endings,
                                 std::string_view without) {
    std::vector<std::string> found;
    std::error_code ec;
    auto at = std::filesystem::recursive_directory_iterator(
        folder, std::filesystem::directory_options::skip_permission_denied, ec);
    for (; !ec && at != std::filesystem::recursive_directory_iterator() && found.size() < kMostFiles;
         at.increment(ec)) {
        const std::string name = fs::toUtf8(at->path().lexically_relative(folder).generic_u8string());
        std::error_code unknown;
        if (at->is_directory(unknown)) {
            if (at.depth() + 1 >= kDeepest || (!without.empty() && fs::toLower(name) == without))
                at.disable_recursion_pending();
        } else if (endsIn(name, endings) && canBeListed(name)) {
            found.push_back(name);
        }
    }
    std::stable_sort(found.begin(), found.end(), fs::windowsNameLess);
    return found;
}

} // namespace reluva::tilepuzzle
