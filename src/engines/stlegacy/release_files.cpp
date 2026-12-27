// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Verify Game Files by every file of each release
// (docs/engines/stlegacy/systems/game-files.md, Verify Game Files).

#include "engines/stlegacy/release_files.h"

#include "common/fs.h"
#include "common/md5.h"
#include "common/verify.h"
#include "engines/stlegacy/detection.h"
#include "engines/stlegacy/embedded_files.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <optional>
#include <system_error>

namespace reluva::stlegacy {

namespace {

// The setup's DirectX folder, which an import leaves out.
const char *const kDirectX = "directx";
// A release that isn't found is checked against the closest one when at
// least this share of its files is there as it has them.
constexpr size_t kCloseEnoughPercent = 90;

uint32_t firstWord(const std::array<uint8_t, 16> &digest) {
    return uint32_t(digest[0]) << 24 | uint32_t(digest[1]) << 16 | uint32_t(digest[2]) << 8 | digest[3];
}

std::optional<uint32_t> contentsKey(const std::filesystem::path &file) {
    const std::optional<std::string> md5 = fs::md5File(file, 0);
    if (!md5 || md5->size() < 8)
        return std::nullopt;
    return uint32_t(std::stoul(md5->substr(0, 8), nullptr, 16));
}

struct Found {
    std::string relative;
    std::filesystem::path path;
};

// A file by its folder, in lower case, and its key: 32 bits of key don't
// tell every file of a release apart (two of 1.0's have one key), but
// they do within a folder.
using Place = std::pair<std::string, uint32_t>;

std::string folderOf(const std::string &relative) {
    const size_t slash = relative.rfind('/');
    return slash == std::string::npos ? std::string() : relative.substr(0, slash);
}

// Every file under `dir` but the DirectX folder's; `count` counts them,
// two in one place too.
std::map<Place, Found> filesIn(const std::filesystem::path &dir, size_t *count = nullptr) {
    std::map<Place, Found> out;
    size_t n = 0;
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string relative = it->path().lexically_relative(dir).generic_string();
        if (it.depth() == 0 && it->is_directory(ec) && fs::toLower(relative) == kDirectX) {
            it.disable_recursion_pending();
            continue;
        }
        if (it->is_regular_file(ec)) {
            out.emplace(Place{fs::toLower(folderOf(relative)), pathKey(relative)}, Found{relative, it->path()});
            ++n;
        }
    }
    if (count)
        *count = n;
    return out;
}

std::string hex8(uint32_t v) {
    std::array<char, 9> out{};
    std::snprintf(out.data(), out.size(), "%08x", v);
    return out.data();
}

// Eight hex digits, as the table writes a key.
bool readHex8(std::string_view text, uint32_t &out) {
    out = 0;
    if (text.size() != 8)
        return false;
    for (const char c : text) {
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (digit < 0)
            return false;
        out = out << 4 | uint32_t(digit);
    }
    return true;
}

} // namespace

uint32_t pathKey(std::string_view path) {
    const std::string lower = fs::toLower(std::string(path));
    Md5 md5;
    md5.update(lower.data(), lower.size());
    return firstWord(md5.digest());
}

Error parseReleaseFiles(std::string_view text, std::vector<ReleaseFiles> &out) {
    out.clear();
    ReleaseFiles *release = nullptr;
    // The release's files by folder and key, by index: a later line for one replaces it.
    std::map<std::pair<size_t, uint32_t>, size_t> index;
    size_t folder = SIZE_MAX; // the folder named last, by index
    size_t lineNumber = 0;
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string line(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        ++lineNumber;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const auto bad = [&] {
            return Error::fail("The release table's line " + std::to_string(lineNumber) + " is damaged");
        };
        if (line.empty() || line[0] == '#')
            continue;
        if (line.starts_with("release ")) {
            // "release 1.1 from 1.0": 1.0's files, these laid over them.
            const std::string rest = line.substr(8);
            const size_t from = rest.find(" from ");
            ReleaseFiles next;
            next.version = rest.substr(0, from);
            if (from != std::string::npos) {
                const std::string base = rest.substr(from + 6);
                const auto it =
                    std::find_if(out.begin(), out.end(), [&](const ReleaseFiles &r) { return r.version == base; });
                if (it == out.end())
                    return bad();
                next.folders = it->folders;
                next.files = it->files;
            }
            out.push_back(std::move(next));
            release = &out.back();
            folder = SIZE_MAX;
            index.clear();
            for (size_t i = 0; i < release->files.size(); ++i)
                index[{release->files[i].folder, release->files[i].path}] = i;
        } else if (line.starts_with("folder ") && release) {
            const std::string name = line.substr(7) == "." ? "" : line.substr(7);
            const auto it = std::find(release->folders.begin(), release->folders.end(), name);
            folder = size_t(it - release->folders.begin());
            if (it == release->folders.end())
                release->folders.push_back(name);
        } else if (line.size() == 17 && line[8] == ' ' && release && folder != SIZE_MAX) {
            ReleaseFiles::File f;
            if (!readHex8(std::string_view(line).substr(0, 8), f.path) ||
                !readHex8(std::string_view(line).substr(9), f.contents))
                return bad();
            f.folder = folder;
            const auto [at, added] = index.emplace(std::pair{folder, f.path}, release->files.size());
            if (added)
                release->files.push_back(f);
            else
                release->files[at->second] = f;
        } else {
            return bad();
        }
    }
    return Error::success();
}

Error verifyGame(const std::filesystem::path &dir, const std::vector<ReleaseFiles> &releases) {
    const std::map<Place, Found> found = filesIn(dir);
    // Each file read once, though every release may ask.
    std::map<Place, std::optional<uint32_t>> contents;
    const auto contentsOf = [&](const std::map<Place, Found>::const_iterator &f) {
        auto it = contents.find(f->first);
        if (it == contents.end())
            it = contents.emplace(f->first, contentsKey(f->second.path)).first;
        return it->second;
    };
    const auto placeOf = [](const ReleaseFiles &r, const ReleaseFiles::File &f) {
        return Place{fs::toLower(r.folders[f.folder]), f.path};
    };

    const std::string version = knownVersion(folderLookup(dir));
    const ReleaseFiles *release = nullptr;
    for (const ReleaseFiles &r : releases)
        if (r.version == version)
            release = &r;
    if (!release) {
        // The release most of whose files are there as it has them.
        size_t best = 0;
        for (const ReleaseFiles &r : releases) {
            size_t same = 0;
            for (const ReleaseFiles::File &f : r.files)
                if (const auto it = found.find(placeOf(r, f)); it != found.end() && contentsOf(it) == f.contents)
                    ++same;
            if (same > best && same * 100 >= r.files.size() * kCloseEnoughPercent) {
                best = same;
                release = &r;
            }
        }
        if (!release)
            return verifyFiles(dir, gameFileChecks(dir));
    }

    const std::string name = "English " + release->version;
    // The files detection knows, which can be named though the table
    // names none.
    std::map<Place, std::string> known;
    for (const FileSignature &f : variants().front().files)
        known.emplace(Place{folderOf(fs::toLower(f.name)), pathKey(f.name)}, f.name);
    std::vector<std::string> problems;
    std::vector<size_t> missing(release->folders.size(), 0);
    for (const ReleaseFiles::File &f : release->files) {
        const auto it = found.find(placeOf(*release, f));
        if (it == found.end()) {
            if (const auto k = known.find(placeOf(*release, f)); k != known.end())
                problems.push_back(k->second + " is missing");
            else
                ++missing[f.folder];
            continue;
        }
        const std::optional<uint32_t> key = contentsOf(it);
        if (!key)
            problems.push_back(it->second.relative + ": can't be read");
        else if (*key != f.contents)
            problems.push_back(it->second.relative + ": its contents aren't " + name + "'s");
    }
    std::stable_sort(problems.begin(), problems.end());
    for (size_t i = 0; i < missing.size(); ++i)
        if (missing[i])
            problems.push_back("In " +
                               (release->folders[i].empty() ? std::string("the game's folder") : release->folders[i]) +
                               ": " + std::to_string(missing[i]) + (missing[i] == 1 ? " file " : " files ") + "of " +
                               name + (missing[i] == 1 ? " is" : " are") + " missing");
    if (problems.empty())
        return Error::success();
    std::string message = "Some of " + name + "'s files are missing or damaged:";
    for (const std::string &p : problems)
        message += "\n" + p;
    return Error::fail(message);
}

Error releaseFilesText(const std::vector<std::pair<std::string, std::filesystem::path>> &releases, std::string &out) {
    out.clear();
    // The first release's files' contents: what the others are given as changes from.
    std::map<Place, uint32_t> first;
    for (size_t r = 0; r < releases.size(); ++r) {
        const auto &[version, dir] = releases[r];
        size_t count = 0;
        const std::map<Place, Found> found = filesIn(dir, &count);
        if (found.empty())
            return Error::fail("No files in " + dir.string());
        if (count != found.size())
            return Error::fail("Two of the files in a folder of " + dir.string() + " have the same key");
        // By folder, then by key.
        std::map<std::string, std::vector<std::pair<uint32_t, uint32_t>>> byFolder;
        for (const auto &[place, f] : found) {
            const std::optional<uint32_t> contents = contentsKey(f.path);
            if (!contents)
                return Error::fail(f.relative + " can't be read");
            if (r > 0) {
                const auto same = first.find(place);
                if (same != first.end() && same->second == *contents)
                    continue;
            } else {
                first[place] = *contents;
            }
            const std::string folder = folderOf(f.relative);
            byFolder[folder.empty() ? "." : folder].emplace_back(place.second, *contents);
        }
        out += r == 0 ? "release " + version + "\n" : "release " + version + " from " + releases[0].first + "\n";
        for (const auto &[folder, files] : byFolder) {
            out += "folder " + folder + "\n";
            for (const auto &[key, contents] : files)
                out += hex8(key) + " " + hex8(contents) + "\n";
        }
    }
    return Error::success();
}

const std::vector<ReleaseFiles> &releaseFiles() {
    static const std::vector<ReleaseFiles> kReleases = [] {
        std::vector<ReleaseFiles> out;
        for (size_t i = 0; i < kEmbeddedFileCount; ++i)
            if (std::string_view(kEmbeddedFiles[i].name).ends_with("release-files.txt")) {
                const std::string_view text(reinterpret_cast<const char *>(kEmbeddedFiles[i].data),
                                            kEmbeddedFiles[i].size);
                if (Error e = parseReleaseFiles(text, out))
                    out.clear();
            }
        return out;
    }();
    return kReleases;
}

} // namespace reluva::stlegacy
