// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_capture.h"

#include "common/archive.h"
#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/content_read.h"
#include "common/fs.h"
#include "common/sha256.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <map>
#include <optional>
#include <set>

namespace reluva {

namespace {

std::string text(const std::filesystem::path &path) {
    const auto name = path.generic_u8string();
    return {name.begin(), name.end()};
}

// A folder's regular files by their names ('/' between folders). With
// `limits`, links and names a mod's folder can't hold are refused, and the
// limits kept; without, they're left out.
struct Found {
    std::string name;
    std::filesystem::path path;
    uint64_t size = 0;
};

Error walk(const std::filesystem::path &root, const ContentPackageLimits *limits, std::vector<Found> &out) {
    std::error_code ec;
    if (!std::filesystem::is_directory(std::filesystem::symlink_status(contentLongPath(root), ec)))
        return Error::fail(text(root) + " isn't a folder");
    std::vector<Found> found;
    for (std::filesystem::recursive_directory_iterator it(contentLongPath(root), ec), end; !ec && it != end;
         it.increment(ec)) {
        const auto status = it->symlink_status(ec);
        if (ec)
            break;
        // Lexically: relative() would follow a link to name where it leads.
        const auto relative = it->path().lexically_relative(contentLongPath(root));
        const std::string name = text(relative);
        if (!plainContentEntry(it->path(), status)) {
            if (!limits) {
                // Not needed to skip a link; there for Windows' junctions.
                it.disable_recursion_pending();
                continue;
            }
            return Error::fail(text(root) + " holds a link, " + name + ", which Reluva doesn't follow");
        }
        if (limits && it.depth() > limits->depth)
            return Error::fail(text(root) + " has folders deeper than " + std::to_string(limits->depth));
        if (std::filesystem::is_directory(status))
            continue;
        const bool usable = std::filesystem::is_regular_file(status) && validContentName(name) &&
                            !isContentManagementName(normalizeArchiveName(name));
        if (!usable) {
            if (!limits)
                continue;
            return Error::fail(text(root) + " holds " + name + ", which a mod's folder can't");
        }
        if (limits && found.size() == limits->files)
            return Error::fail(text(root) + " has more than " + std::to_string(limits->files) + " files");
        const uint64_t size = std::filesystem::file_size(it->path(), ec);
        if (ec)
            break;
        // Not the long form, whose root hashContentFile can't open on Windows.
        found.push_back({name, root / relative, size});
    }
    if (ec)
        return Error::fail("Can't read " + text(root) + ": " + ec.message());
    // In name order, so neither the survey's lists nor which of two names
    // by case is refused depends on the disk's order.
    std::stable_sort(found.begin(), found.end(), [](const Found &a, const Found &b) { return a.name < b.name; });
    std::set<std::string> folded;
    std::vector<Found> unique;
    for (Found &file : found) {
        if (folded.insert(normalizeArchiveName(file.name)).second)
            unique.push_back(std::move(file));
        else if (limits)
            return Error::fail(text(root) + " holds two files named " + file.name + " but for their case");
    }
    out = std::move(unique);
    return Error::success();
}

// A file's SHA-256 whatever other names it has on the disk (a hard link,
// which the content readers refuse): only compared here, never read as a
// mod's, as takeContentCapture copies what it keeps into a file of its own.
Error hashFile(const std::filesystem::path &path, uint64_t &size, std::string &sha256) {
    std::ifstream in(contentLongPath(path), std::ios::binary);
    std::vector<char> chunk(1 << 20);
    Sha256 hash;
    size = 0;
    while (in.read(chunk.data(), static_cast<std::streamsize>(chunk.size())) || in.gcount() > 0) {
        hash.update(chunk.data(), static_cast<size_t>(in.gcount()));
        size += static_cast<uint64_t>(in.gcount());
    }
    if (in.bad() || !in.eof())
        return Error::fail("Can't read " + text(path));
    sha256 = hash.hexDigest();
    return Error::success();
}

bool isProgram(const std::filesystem::path &path) {
    std::ifstream in(contentLongPath(path), std::ios::binary);
    std::array<char, 2> head{};
    return in.read(head.data(), head.size()) && head[0] == 'M' && head[1] == 'Z';
}

// The originals of one name, each hashed when first asked for.
struct Original {
    std::filesystem::path path;
    uint64_t size = 0;
    std::optional<std::string> sha256;
};

// A folder name from the mod's: lower case, letters, digits, '.', '-' and '_'.
std::string folderName(std::string_view name) {
    std::string out;
    for (const char c : name) {
        const char lower = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        const bool plain = (lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9') || lower == '-' ||
                           lower == '_' || (lower == '.' && !out.empty());
        out += plain ? lower : '-';
    }
    return out.empty() || out.front() == '-' ? "capture" + out : out;
}

// Whether `dir` holds exactly `kept` beside its manifest.
bool holds(const std::filesystem::path &dir, const std::vector<ContentCaptureSurvey::File> &kept) {
    // Its manifest is one of RMS's own names, which walk() leaves out.
    std::vector<Found> found;
    if (walk(dir, nullptr, found))
        return false;
    std::map<std::string, const ContentCaptureSurvey::File *> wanted;
    for (const auto &file : kept)
        wanted.emplace(file.name, &file);
    size_t matched = 0;
    for (const Found &file : found) {
        const auto it = wanted.find(file.name);
        uint64_t size = 0;
        std::string sha256;
        if (it == wanted.end() || hashContentFile(file.path, size, sha256) || size != it->second->size ||
            sha256 != it->second->sha256)
            return false;
        ++matched;
    }
    return matched == kept.size();
}

} // namespace

bool namedPlayersOwn(const std::vector<std::string> &secret, std::string_view name) {
    const std::string key = normalizeArchiveName(name);
    return std::any_of(secret.begin(), secret.end(), [&](const std::string &entry) {
        const std::string named = normalizeArchiveName(entry);
        return named.ends_with('/') ? key.starts_with(named) : key == named;
    });
}

bool writtenBySystem(std::string_view name) {
    // Explorer's thumbnails and a folder's look, and Finder's.
    static const std::array<std::string_view, 3> kNames = {"thumbs.db", "desktop.ini", ".ds_store"};
    const std::string key = normalizeArchiveName(name);
    const size_t slash = key.rfind('/');
    const std::string_view last = slash == std::string::npos ? key : std::string_view(key).substr(slash + 1);
    return std::find(kNames.begin(), kNames.end(), last) != kNames.end();
}

Error surveyContentCapture(const std::filesystem::path &install, const std::vector<std::filesystem::path> &originals,
                           const ContentCaptureRules &rules, ContentCaptureSurvey &out,
                           const ContentPackageLimits &limits) {
    std::vector<Found> files;
    if (Error e = walk(install, &limits, files))
        return e;
    std::map<std::string, std::vector<Original>> byName;
    std::vector<std::string> release; // the game's own folder's names, as it has them
    for (size_t i = 0; i < originals.size(); ++i) {
        std::vector<Found> found;
        if (Error e = walk(originals[i], nullptr, found))
            return e;
        for (Found &file : found) {
            if (i == 0)
                release.push_back(file.name);
            byName[normalizeArchiveName(file.name)].push_back({std::move(file.path), file.size, {}});
        }
    }
    // A signature with no md5 or size (-1) never matches: a file always has both.
    std::map<std::string, std::vector<const FileSignature *>> known;
    for (const FileSignature &signature : rules.official)
        known[normalizeArchiveName(signature.name)].push_back(&signature);
    std::set<std::string> secret;
    std::vector<std::string> secretFolders; // their files the same as an original are left to it
    for (const std::string &name : rules.secret) {
        std::string key = normalizeArchiveName(name);
        if (key.ends_with('/'))
            secretFolders.push_back(std::move(key));
        else
            secret.insert(std::move(key));
    }

    ContentCaptureSurvey survey;
    survey.install = install;
    std::set<std::string> present;
    uint64_t total = 0;
    for (const Found &file : files) {
        const std::string key = normalizeArchiveName(file.name);
        present.insert(key);
        if (writtenBySystem(key)) {
            survey.system.push_back(file.name);
            continue;
        }
        if (secret.contains(key)) {
            survey.secret.push_back(file.name);
            continue;
        }
        ContentCaptureSurvey::File kept{file.name, 0, {}, false};
        if (Error e = hashFile(file.path, kept.size, kept.sha256))
            return e;
        bool same = false;
        if (const auto it = byName.find(key); it != byName.end()) {
            kept.replaces = true;
            for (Original &original : it->second) {
                if (original.size != kept.size)
                    continue; // so as not to hash it
                if (!original.sha256) {
                    uint64_t size = 0;
                    std::string sha256;
                    if (Error e = hashFile(original.path, size, sha256))
                        return e;
                    original.sha256 = std::move(sha256);
                }
                same = same || *original.sha256 == kept.sha256;
            }
        }
        if (same) {
            ++survey.same;
            continue;
        }
        if (std::any_of(secretFolders.begin(), secretFolders.end(),
                        [&](const std::string &folder) { return key.starts_with(folder); })) {
            survey.secret.push_back(file.name);
            continue;
        }
        if (const auto it = known.find(key); it != known.end()) {
            const auto md5 = fs::md5File(contentLongPath(file.path), kDetectionHashBytes);
            const auto signedAs =
                std::find_if(it->second.begin(), it->second.end(), [&](const FileSignature *signature) {
                    return static_cast<uint64_t>(signature->size) == kept.size && md5 && signature->md5 == *md5;
                });
            // Another release's file, unless an original has the same
            // signature: then it's that file changed past its first bytes.
            const auto changed = [&] {
                const auto originals = byName.find(key);
                return originals != byName.end() &&
                       std::any_of(originals->second.begin(), originals->second.end(), [&](const Original &original) {
                           return original.size == kept.size &&
                                  fs::md5File(contentLongPath(original.path), kDetectionHashBytes) == md5;
                       });
            };
            if (signedAs != it->second.end() && !changed()) {
                survey.missing.push_back(file.name);
                continue;
            }
        }
        if (kept.replaces && isProgram(file.path)) {
            survey.programs.push_back(file.name);
            continue;
        }
        if (kept.size > limits.fileBytes)
            return Error::fail(text(install) + ": " + file.name + " is too large to keep");
        if (kept.size > limits.totalBytes - total)
            return Error::fail(text(install) + "'s changes are too large to keep");
        total += kept.size;
        survey.kept.push_back(std::move(kept));
    }
    for (const std::string &name : release)
        if (!present.contains(normalizeArchiveName(name)) && !writtenBySystem(name))
            survey.absent.push_back(name);
    out = std::move(survey);
    return Error::success();
}

Error takeContentCapture(const std::filesystem::path &store, const ContentCaptureSurvey &survey, std::string_view name,
                         std::filesystem::path &folder) {
    if (name.empty() ||
        std::any_of(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; }))
        return Error::fail("A mod needs a one-line name");
    if (survey.kept.empty())
        return Error::fail(text(survey.install) + " has no changes to keep");
    std::error_code ec;
    for (std::filesystem::directory_iterator it(contentLongPath(store), ec), end; !ec && it != end; it.increment(ec)) {
        // Not the long form, which holds() can't hash from.
        const auto dir = store / it->path().filename();
        // Staging folders start with a dot; links are never followed.
        if (!text(dir.filename()).starts_with('.') && std::filesystem::is_directory(it->symlink_status(ec)) &&
            holds(dir, survey.kept)) {
            folder = dir;
            return Error::success();
        }
    }
    std::filesystem::create_directories(contentLongPath(store), ec);
    if (ec)
        return Error::fail("Can't make " + text(store) + ": " + ec.message());
    std::string stageId;
    if (Error e = newContentIdentity(stageId))
        return e;
    const auto stage = store / (".rms-stage-" + stageId);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(contentLongPath(path), ignored);
        }
    } cleanup{stage};
    if (!std::filesystem::create_directory(contentLongPath(stage), ec) || ec)
        return Error::fail("Can't make " + text(stage));
    for (const auto &file : survey.kept) {
        const std::filesystem::path name8(std::u8string(file.name.begin(), file.name.end()));
        const auto from = survey.install / name8;
        const auto to = stage / name8;
        std::filesystem::create_directories(contentLongPath(to.parent_path()), ec);
        if (ec || !std::filesystem::copy_file(contentLongPath(from), contentLongPath(to), ec) || ec)
            return Error::fail("Can't copy " + text(from) + ": " + ec.message());
        uint64_t size = 0;
        std::string sha256;
        if (Error e = hashContentFile(to, size, sha256))
            return e;
        if (size != file.size || sha256 != file.sha256)
            return Error::fail(text(from) + " has changed since it was checked");
    }
    {
        std::ofstream manifest(contentLongPath(stage / "reluva.mod.ini"), std::ios::binary);
        manifest << "[mod]\nschema=1\nname=" << name << "\n";
        if (!manifest.flush())
            return Error::fail("Can't write the manifest of " + std::string(name));
    }
    const std::string base = folderName(name);
    auto final = store / base;
    for (int n = 2; std::filesystem::exists(std::filesystem::symlink_status(contentLongPath(final), ec)); ++n)
        final = store / (base + "-" + std::to_string(n));
    std::filesystem::rename(contentLongPath(stage), contentLongPath(final), ec);
    if (ec)
        return Error::fail("Can't put " + std::string(name) + " in place: " + ec.message());
    folder = std::move(final);
    return Error::success();
}

} // namespace reluva
