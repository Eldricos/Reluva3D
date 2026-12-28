// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/library_maintenance.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/winwrite.h"
#include "engines/registry.h"
#include "common/content_names.h"
#include "gui/desktop_integration.h"
#include "image/write_html.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <limits>
#include <optional>

namespace reluva::maintenance {
namespace fs = std::filesystem;

std::string saveDateLabel(int64_t modified) {
    if (modified <= 0 ||
        static_cast<long double>(modified) > static_cast<long double>(std::numeric_limits<std::time_t>::max()))
        return "Unknown date";
    const auto time = static_cast<std::time_t>(modified);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &time) != 0)
        return "Unknown date";
#else
    if (!localtime_r(&time, &local))
        return "Unknown date";
#endif
    char buffer[64] = {};
    if (!std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &local))
        return "Unknown date";
    return buffer;
}

bool sameSaveContext(const GameTarget &a, const GameTarget &b) {
    return a.target == b.target && a.engineId == b.engineId && a.gameId == b.gameId && a.path == b.path &&
           a.savePath == b.savePath && a.settings == b.settings;
}

std::vector<SavedGameInfo> normalizeSaves(std::vector<SavedGameInfo> saves) {
    std::map<std::string, size_t> counts;
    for (const auto &save : saves)
        ++counts[save.id];
    std::erase_if(saves, [&](const auto &save) {
        return save.id.empty() || save.id == "." || save.id == ".." ||
               save.id.find_first_of("/\\\\:") != std::string::npos ||
               std::any_of(save.id.begin(), save.id.end(), [](unsigned char c) { return c < 32 || c == 127; }) ||
               counts[save.id] != 1;
    });
    std::stable_sort(saves.begin(), saves.end(), [](const auto &a, const auto &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.id < b.id;
    });
    return saves;
}

namespace {
Error failure(const char *what, const fs::path &path, const std::error_code &ec) {
    return Error::fail(std::string(what) + ": " + path.string() + (ec ? " (" + ec.message() + ")" : ""));
}

bool containsPath(const fs::path &parent, const fs::path &child) {
    std::error_code ec;
    const auto p = fs::weakly_canonical(parent, ec);
    if (ec)
        return true;
    const auto c = fs::weakly_canonical(child, ec);
    if (ec)
        return true;
    auto i = p.begin();
    auto j = c.begin();
    for (; i != p.end() && j != c.end() && *i == *j; ++i, ++j) {}
    if (i == p.end())
        return true;
    // Existing ancestors may have different spellings on case-insensitive filesystems.
    for (auto ancestor = c; !ancestor.empty(); ancestor = ancestor.parent_path()) {
        ec.clear();
        if (fs::equivalent(p, ancestor, ec) && !ec)
            return true;
        if (ancestor == ancestor.root_path())
            break;
    }
    return false;
}

// Backup data gets the same exclusive destination and verification as installations.
Error copyTree(const fs::path &from, const fs::path &to) {
    const std::atomic<bool> cancel{false};
    return copyVerifiedInstall(from, to, cancel);
}

// What a backup neither keeps nor restores: the entry's identity and
// install on this computer, its history, and the shortcuts made here, which
// a backup from elsewhere could otherwise point at any file.
bool identityKey(const std::string &key) {
    return key == "engine" || key == "gameid" || key == "path" || key == "description" || key == "language" ||
           key == "platform" || key == "import_owned" || key == "portable_path" || key == "last_played" ||
           key == "play_seconds" || key == "launch_count" || key == "date_added" || key == "desktop_shortcut" ||
           key == "menu_entry";
}

Error readRecord(const fs::path &file, Config &record) {
    std::error_code ec;
    if (!fs::is_regular_file(fs::symlink_status(file, ec)) || ec)
        return failure("Cannot read record", file, ec);
    return record.load(file);
}

void removeStaging(const fs::path &path) {
    std::error_code ec;
    fs::remove_all(path, ec);
}
} // namespace

bool overlaps(const fs::path &a, const fs::path &b) {
    if (a.empty() || b.empty())
        return true;
    if (sameFolder(a, b))
        return true;
    return containsPath(a, b) || containsPath(b, a);
}

Error copyVerifiedInstall(const fs::path &source, const fs::path &destination, const std::atomic<bool> &cancel,
                          bool skipActiveLogs) {
    std::error_code ec;
    if (source.empty() || destination.empty())
        return Error::fail("Source and destination must not be empty");
    if (cancel)
        return Error::fail("Move cancelled");
    if (overlaps(source, destination))
        return Error::fail("Source and destination overlap");
    if (!fs::is_directory(fs::symlink_status(source, ec)) || ec)
        return failure("Invalid source directory", source, ec);
    if (!fs::create_directory(destination, ec))
        return failure("Destination must be a new directory", destination, ec);
    auto fail = [&](Error err) {
        removeStaging(destination);
        return err;
    };
    std::array<char, 65536> left{};
    std::array<char, 65536> right{};
    for (fs::recursive_directory_iterator it(source, ec), end; !ec && it != end; it.increment(ec)) {
        if (cancel)
            return fail(Error::fail("Move cancelled"));
        const auto st = it->symlink_status(ec);
        if (ec)
            break;
        const auto relative = it->path().lexically_relative(source);
        if (skipActiveLogs && fs::is_regular_file(st) && (relative == "reluva.log" || relative == "reluva-viewer.log"))
            continue;
        const auto dest = destination / relative;
        if (fs::is_directory(st)) {
            if (!fs::create_directory(dest, ec))
                return fail(failure("Cannot reserve copied directory", dest, ec));
        } else if (fs::is_regular_file(st)) {
            if (!fs::copy_file(it->path(), dest, fs::copy_options::none, ec))
                return fail(failure("Cannot copy file", dest, ec));
            std::ifstream a(it->path(), std::ios::binary);
            std::ifstream b(dest, std::ios::binary);
            if (!a || !b)
                return fail(Error::fail("Cannot verify copied file: " + dest.string()));
            do {
                if (cancel)
                    return fail(Error::fail("Move cancelled"));
                a.read(left.data(), left.size());
                b.read(right.data(), right.size());
                if (a.gcount() != b.gcount() || !std::equal(left.begin(), left.begin() + a.gcount(), right.begin()) ||
                    a.bad() || b.bad())
                    return fail(Error::fail("Copied file differs: " + dest.string()));
            } while (!a.eof() && !b.eof());
            if (!a.eof() || !b.eof())
                return fail(Error::fail("Cannot verify copied file: " + dest.string()));
        } else {
            return fail(Error::fail("Unsupported file or symbolic link: " + it->path().string()));
        }
    }
    if (ec)
        return fail(failure("Copy failed", source, ec));
    if (cancel)
        return fail(Error::fail("Move cancelled"));
    return Error::success();
}

bool safeTarget(const std::string &name) {
    if (name.empty() || name == "." || name == ".." || name == Config::kGlobalSection)
        return false;
    for (unsigned char c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return false;
    std::string upper = name;
    for (char &c : upper)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
    // Windows reserves these names even when they are directory components.
    if (upper == "RELUVA" || upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL")
        return false;
    if (upper.size() == 4 && (upper.starts_with("COM") || upper.starts_with("LPT")) && upper[3] >= '0' &&
        upper[3] <= '9')
        return false;
    return true;
}

bool targetTaken(const Config &config, const std::string &name, bool includeRemoved) {
    auto fold = [](std::string value) {
        for (char &c : value)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        return value;
    };
    const auto key = fold(name);
    for (const auto &target : config.targets())
        if (fold(target) == key)
            return true;
    if (includeRemoved)
        for (const auto &[target, record] : config.values(Config::engineSection("removed-targets")))
            if (fold(target) == key)
                return true;
    return config.hasSection(name);
}

namespace {

constexpr std::array kPlayStats{"last_played", "play_seconds", "launch_count"};

std::string historySection() {
    return Config::engineSection("play-history");
}

long long statNumber(const std::string &text) {
    long long value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() && value > 0 ? value : 0;
}

// Two sets of one game's statistics as one: the later date, the sums.
void mergeStats(Config &config, const std::string &fromSection, const std::string &fromPrefix,
                const std::string &toSection, const std::string &toPrefix) {
    for (const std::string stat : kPlayStats) {
        const auto from = statNumber(config.get(fromSection, fromPrefix + stat));
        if (from == 0)
            continue;
        const auto to = statNumber(config.get(toSection, toPrefix + stat));
        const auto merged = stat == "last_played" ? std::max(from, to) : from + to;
        config.set(toSection, toPrefix + stat, std::to_string(merged));
    }
}

} // namespace

std::vector<std::string> resetGameSettings(Config &config, const std::string &target) {
    std::vector<std::string> removed;
    for (const auto &[key, value] : config.values(target))
        if (!identityKey(key) && key != "favourite" && key != "collections")
            removed.push_back(key);
    for (const auto &key : removed)
        config.unset(target, key);
    return removed;
}

void keepPlayHistory(Config &config, const std::string &target) {
    const auto engine = config.get(target, "engine");
    const auto game = config.get(target, "gameid");
    if (engine.empty() || game.empty())
        return;
    mergeStats(config, target, "", historySection(), engine + "/" + game + "/");
}

void restorePlayHistory(Config &config, const std::string &target) {
    const auto prefix = config.get(target, "engine") + "/" + config.get(target, "gameid") + "/";
    mergeStats(config, historySection(), prefix, target, "");
    for (const std::string stat : kPlayStats)
        config.unset(historySection(), prefix + stat);
    if (config.values(historySection()).empty())
        config.removeSection(historySection());
}

fs::path uniqueChild(const fs::path &parent, const std::string &prefix) {
    const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
    return parent / (prefix + std::to_string(stamp));
}

bool overlapsPersonalData(const fs::path &path, const fs::path &dataDir) {
    return overlaps(path, dataDir / "games") || overlaps(path, dataDir / "icons") ||
           overlaps(path, dataDir / "reluva.ini");
}

bool ownedInstall(const Config &config, const std::string &target, const fs::path &path, const fs::path &libraryDir,
                  const std::vector<std::string> &libraryFolders) {
    std::error_code ec;
    bool owned = !libraryDir.empty() && config.get(target, "import_owned") == "1" && safeTarget(target) &&
                 !path.empty() && fs::is_directory(fs::symlink_status(path, ec)) && !ec;
    if (owned) {
        const auto marker = path / kOwnerMarker;
        std::string recorded;
        if (fs::is_regular_file(fs::symlink_status(marker, ec)) && !ec) {
            std::ifstream in(marker);
            std::getline(in, recorded);
        }
        owned = recorded == target;
    }
    if (owned) {
        const auto canonical = fs::weakly_canonical(path, ec);
        owned = !ec && canonical != canonical.root_path() && !overlapsPersonalData(path, libraryDir.parent_path()) &&
                !sameFolder(path, libraryDir);
        for (const auto &folder : libraryFolders) {
            auto root = fs::weakly_canonical(folder, ec);
            if (ec) {
                owned = false;
                break;
            }
            while (!root.empty()) {
                if (sameFolder(path, root)) {
                    owned = false;
                    break;
                }
                if (root == root.root_path())
                    break;
                root = root.parent_path();
            }
        }
        for (const auto &other : config.targets())
            if (other != target && overlaps(path, config.get(other, "path")))
                owned = false;
        // Reject links and special files rather than risk deleting outside the installation.
        if (owned) {
            for (fs::recursive_directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
                const auto st = it->symlink_status(ec);
                if (ec || (!fs::is_regular_file(st) && !fs::is_directory(st))) {
                    owned = false;
                    break;
                }
            }
            if (ec)
                owned = false;
        }
    }
    return owned;
}

Error markInstallOwner(const fs::path &dir, const std::string &target) {
    std::ofstream out(dir / kOwnerMarker, std::ios::binary | std::ios::trunc);
    out << target << '\n';
    out.close();
    if (!out)
        return Error::fail("Cannot record the installation as Reluva's");
    return Error::success();
}

std::optional<std::string> folderState(const fs::path &dir) {
    std::vector<std::string> entries;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const auto st = it->symlink_status(ec);
        if (ec)
            break;
        const auto name = fs::relative(it->path(), dir, ec).generic_string();
        if (ec)
            break;
        if (fs::is_directory(st)) {
            entries.push_back(name + "/");
        } else if (fs::is_regular_file(st)) {
            const auto size = it->file_size(ec);
            const auto time = ec ? fs::file_time_type() : it->last_write_time(ec);
            if (ec)
                break;
            // int64_t: libc++ counts in 128 bits, which to_string hasn't.
            entries.push_back(name + "\t" + std::to_string(size) + "\t" +
                              std::to_string(int64_t(time.time_since_epoch().count())));
        } else {
            return std::nullopt; // a link or a device: not something a copy can stand for
        }
    }
    if (ec)
        return std::nullopt;
    std::sort(entries.begin(), entries.end());
    std::string state;
    for (const auto &entry : entries)
        state += entry + "\n";
    return state;
}

RemovedFolder removeUnchangedFolder(const fs::path &dir, const std::string &state) {
    std::error_code ec;
    const auto aside = uniqueChild(dir.parent_path(), ".reluva-moved-");
    // Set aside first, so nothing can write to it between the comparison
    // and the deletion through the path it had.
    fs::rename(dir, aside, ec);
    if (ec)
        return {RemovedFolder::Outcome::kKept, "it can't be set aside: " + ec.message()};
    if (folderState(aside) != state) {
        fs::rename(aside, dir, ec);
        if (ec)
            return {RemovedFolder::Outcome::kKept, "it changed while it was copied; it is at " + aside.string()};
        return {RemovedFolder::Outcome::kKept, "it changed while it was copied"};
    }
    fs::remove_all(aside, ec);
    if (ec)
        return {RemovedFolder::Outcome::kPartly, "what's left is at " + aside.string()};
    return {RemovedFolder::Outcome::kRemoved, {}};
}

bool sameFolder(const fs::path &a, const fs::path &b) {
    if (a.empty() || b.empty())
        return false;
    std::error_code ec;
    if (fs::equivalent(a, b, ec) && !ec)
        return true;
    ec.clear();
    const auto left = fs::weakly_canonical(a, ec);
    if (ec)
        return false;
    const auto right = fs::weakly_canonical(b, ec);
    return !ec && left == right;
}

namespace {

// The file:// URL for `path`, which is there, its bytes past ASCII's
// letters and marks escaped.
Error urlFor(const fs::path &path, std::string &url) {
    std::error_code ec;
    const auto absolute = fs::absolute(path, ec);
    if (ec)
        return failure("Cannot resolve path", path, ec);
    const auto utf8 = absolute.generic_u8string();
    url = "file://";
    if (!utf8.empty() && utf8.front() != '/')
        url += '/';
    constexpr char kHex[] = "0123456789ABCDEF";
    for (unsigned char c : utf8) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == ':' ||
            c == '-' || c == '_' || c == '.' || c == '~')
            url += static_cast<char>(c);
        else {
            url += '%';
            url += kHex[c >> 4];
            url += kHex[c & 15];
        }
    }
    return Error::success();
}

} // namespace

Error folderUrl(const fs::path &path, std::string &url) {
    std::error_code ec;
    if (!fs::is_directory(path, ec))
        return failure("Folder not found", path, ec);
    return urlFor(path, url);
}

Error fileUrl(const fs::path &path, std::string &url) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec))
        return failure("File not found", path, ec);
    return urlFor(path, url);
}

Error documentToOpen(const fs::path &document, const std::string &title, const fs::path &pages, fs::path &out) {
    out = document;
    std::vector<uint8_t> data;
    if (!text::hasSuffixIgnoreCase(document.extension().string(), ".wri") || !readFile(document, data) ||
        !winwrite::isWriteFile(data))
        return Error::success();
    winwrite::Document read;
    if (Error err = winwrite::readDocument(data, read))
        return err;
    const std::string html = image::writeDocumentHtml(read, title);
    std::error_code ec;
    fs::create_directories(pages, ec);
    fs::path page = pages / document.stem();
    page += ".html";
    if (!writeFile(page, {html.begin(), html.end()}))
        return failure("Cannot write", page, ec);
    out = page;
    return Error::success();
}

namespace {

// The game's mod profiles' folder in `profiles`, by the content ID in its
// settings; none without either.
fs::path profilesOf(const fs::path &profiles, const std::string &contentId) {
    if (profiles.empty() || !validLocalContentId(contentId))
        return {};
    return profiles / ("target-" + contentId);
}

} // namespace

std::string freeContentId(const Config &config, const std::string &contentId) {
    if (!validLocalContentId(contentId))
        return {};
    for (const auto &target : config.targets())
        if (config.get(target, "content.target_id") == contentId)
            return {};
    return contentId;
}

Error backupGame(const Config &config, const std::string &target, const fs::path &saveRoot, const fs::path &destination,
                 const fs::path &profiles) {
    if (!safeTarget(target) || !config.hasSection(target) || saveRoot.empty())
        return Error::fail("Invalid game target");
    std::error_code ec;
    if (destination.empty() || !fs::is_directory(destination, ec))
        return failure("Choose an existing backup parent folder", destination, ec);
    if (containsPath(saveRoot, destination))
        return Error::fail("Choose a folder outside Reluva's saves");
    if (config.get(target, "engine").empty() || config.get(target, "gameid").empty())
        return Error::fail("Game identity is incomplete");
    const auto folder = uniqueChild(destination, "reluva-" + target + "-");
    if (!fs::create_directory(folder, ec))
        return failure("Cannot create backup", folder, ec);
    Config record;
    if (Error err = record.load(folder / "backup.ini")) {
        removeStaging(folder);
        return err;
    }
    record.set("backup", "format", "reluva-game-backup-2");
    record.set("backup", "engine", config.get(target, "engine"));
    record.set("backup", "gameid", config.get(target, "gameid"));
    for (const auto &[key, value] : config.values(target))
        if (!identityKey(key))
            record.set("settings", key, value);
    const auto saves = saveRoot / target;
    Error err;
    const auto status = fs::symlink_status(saves, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        err = failure("Cannot read saves", saves, ec);
    else if (fs::exists(status))
        err = copyTree(saves, folder / "saves");
    bool hasProfiles = false;
    if (const auto from = profilesOf(profiles, config.get(target, "content.target_id")); !err && !from.empty()) {
        const auto found = fs::symlink_status(from, ec);
        if (ec && ec != std::errc::no_such_file_or_directory)
            err = failure("Cannot read mod profiles", from, ec);
        else if (fs::is_directory(found))
            err = copyTree(from, folder / "profiles");
        hasProfiles = !err && fs::is_directory(found);
    }
    if (!err) {
        record.set("backup", "has_saves", fs::exists(status) ? "1" : "0");
        record.set("backup", "has_profiles", hasProfiles ? "1" : "0");
        err = record.save();
    }
    if (err)
        removeStaging(folder);
    return err;
}

Error restoreGame(Config &config, const std::string &target, const fs::path &saveRoot, const fs::path &source,
                  const fs::path &profiles) {
    if (!safeTarget(target) || !config.hasSection(target) || saveRoot.empty())
        return Error::fail("Invalid game target");
    std::error_code sourceError;
    if (!fs::is_directory(fs::symlink_status(source, sourceError)) || sourceError)
        return failure("Invalid backup directory", source, sourceError);
    Config record;
    if (Error err = readRecord(source / "backup.ini", record))
        return err;
    const auto format = record.get("backup", "format");
    if (config.get(target, "engine").empty() || config.get(target, "gameid").empty())
        return Error::fail("Game identity is incomplete");
    if ((format != "reluva-game-backup-1" && format != "reluva-game-backup-2") ||
        record.get("backup", "engine") != config.get(target, "engine") ||
        record.get("backup", "gameid") != config.get(target, "gameid"))
        return Error::fail("Backup belongs to a different game or has an unsupported format");
    std::error_code ec;
    if (overlaps(saveRoot, source))
        return Error::fail("Choose a backup outside Reluva's saves directory");
    const auto current = saveRoot / target;
    const auto workspace = uniqueChild(saveRoot, ".restore-");
    const auto staged = workspace / "saves";
    // A dot no target name can have, so no game ever takes these for its own.
    const auto previous = uniqueChild(saveRoot, "." + target + "-before-restore-");
    const auto backupSaves = source / "saves";
    const auto backupStatus = fs::symlink_status(backupSaves, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return failure("Cannot read backup", backupSaves, ec);
    ec.clear();
    const bool hasSaves = fs::exists(backupStatus);
    if (format == "reluva-game-backup-2" && record.get("backup", "has_saves") != (hasSaves ? "1" : "0"))
        return Error::fail("Backup saves do not match the completion record");
    if (hasSaves && !fs::is_directory(backupStatus))
        return Error::fail("Backup saves must be an ordinary directory");
    bool hadCurrent = false;
    if (hasSaves) {
        const auto currentStatus = fs::symlink_status(current, ec);
        if (ec && ec != std::errc::no_such_file_or_directory)
            return failure("Cannot read current saves", current, ec);
        ec.clear();
        hadCurrent = fs::exists(currentStatus);
        if (hadCurrent && !fs::is_directory(currentStatus))
            return Error::fail("Current saves must be an ordinary directory");
        fs::create_directories(saveRoot, ec);
        if (ec)
            return failure("Cannot create saves root", saveRoot, ec);
        if (!fs::create_directory(workspace, ec))
            return failure("Cannot reserve restore workspace", workspace, ec);
        if (Error err = copyTree(backupSaves, staged)) {
            removeStaging(workspace);
            return err;
        }
    }
    const auto oldValues = config.values(target);
    if (hadCurrent) {
        if (!fs::create_directory(previous, ec)) {
            removeStaging(workspace);
            return failure("Cannot reserve recovery directory", previous, ec);
        }
        fs::rename(current, previous / "saves", ec);
        if (ec) {
            removeStaging(workspace);
            std::error_code cleanup;
            fs::remove(previous, cleanup);
            return failure("Cannot preserve current saves", current, ec);
        }
    }
    if (hasSaves) {
        fs::rename(staged, current, ec);
        if (ec) {
            if (hadCurrent) {
                std::error_code rollback;
                fs::rename(previous / "saves", current, rollback);
                if (rollback)
                    return Error::fail("Restore failed; recover original saves from " + (previous / "saves").string() +
                                       "; staged backup: " + staged.string());
            }
            removeStaging(workspace);
            if (hadCurrent) {
                std::error_code cleanup;
                fs::remove(previous, cleanup);
            }
            return failure("Cannot activate restored saves; old saves preserved", current, ec);
        }
    }
    const auto oldContentId = config.get(target, "content.target_id");
    for (const auto &[key, value] : oldValues)
        if (!identityKey(key))
            config.unset(target, key);
    for (const auto &[key, value] : record.values("settings"))
        if (!identityKey(key))
            config.set(target, key, value);
    // A content ID another game has since would share its profiles.
    if (const auto restored = config.get(target, "content.target_id"); !restored.empty() && restored != oldContentId) {
        config.unset(target, "content.target_id");
        const auto kept = freeContentId(config, restored).empty() ? oldContentId : restored;
        if (!kept.empty())
            config.set(target, "content.target_id", kept);
    }
    if (Error err = config.save()) {
        config.removeSection(target);
        for (const auto &[key, value] : oldValues)
            config.set(target, key, value);
        const Error configRollback = config.save();
        if (hasSaves) {
            // Keep the restored copy too if recovery fails.
            fs::rename(current, staged, ec);
            if (ec)
                return failure("Cannot withdraw restored saves; recovery directory", hadCurrent ? previous : current,
                               ec);
            if (hadCurrent) {
                fs::rename(previous / "saves", current, ec);
                if (ec)
                    return Error::fail(failure("Cannot recover original saves", previous / "saves", ec).message +
                                       "; staged backup: " + staged.string());
            }
            removeStaging(workspace);
            if (hadCurrent)
                fs::remove(previous, ec);
        }
        if (configRollback)
            return Error::fail(err.message + "; settings rollback failed: " + configRollback.message);
        return err;
    }
    if (hasSaves)
        removeStaging(workspace);
    // The settings are back, the profiles' ID with them: the profiles go
    // where it finds them, unless the game has its own there already, or
    // another game has that ID now.
    const auto backupProfiles = source / "profiles";
    const auto backupId = record.get("settings", "content.target_id");
    const auto into = profilesOf(profiles, backupId);
    if (record.get("backup", "has_profiles") == "1" && !into.empty() &&
        config.get(target, "content.target_id") == backupId &&
        fs::is_directory(fs::symlink_status(backupProfiles, ec)) && !fs::exists(fs::symlink_status(into, ec))) {
        fs::create_directories(profiles, ec);
        if (Error err = copyTree(backupProfiles, into))
            return Error::fail("Saves and settings restored, but not the mod profiles: " + err.message);
    }
    return Error::success();
}

Error exportLibrary(const Config &config, const fs::path &destination) {
    std::error_code ec;
    if (destination.empty() || !fs::is_directory(destination, ec))
        return failure("Choose an existing export folder", destination, ec);
    const auto folder = uniqueChild(destination, "reluva-library-");
    if (!fs::create_directory(folder, ec))
        return failure("Cannot create export folder", folder, ec);
    Config record;
    if (Error err = record.load(folder / "library.ini")) {
        removeStaging(folder);
        return err;
    }
    record.set(Config::kGlobalSection, "export_format", "reluva-library-1");
    for (const auto &target : config.targets())
        if (safeTarget(target))
            for (const auto &[key, value] : config.values(target))
                record.set(target, key, value);
    if (Error err = record.save()) {
        removeStaging(folder);
        return err;
    }
    return Error::success();
}

Error importLibrary(Config &config, const fs::path &source, size_t &added, size_t &skipped) {
    added = skipped = 0;
    std::error_code sourceError;
    if (!fs::is_directory(fs::symlink_status(source, sourceError)) || sourceError)
        return failure("Invalid library export directory", source, sourceError);
    Config record;
    if (Error err = readRecord(source / "library.ini", record))
        return err;
    if (record.get(Config::kGlobalSection, "export_format") != "reluva-library-1")
        return Error::fail("Not a Reluva library export");
    std::vector<std::string> inserted;
    for (const auto &target : record.targets()) {
        const auto engine = record.get(target, "engine");
        const auto game = record.get(target, "gameid");
        const auto path = record.get(target, "path");
        bool duplicate = false;
        for (const auto &existing : config.targets())
            if (config.get(existing, "engine") == engine && config.get(existing, "gameid") == game &&
                sameFolder(config.get(existing, "path"), path)) {
                duplicate = true;
                break;
            }
        if (!safeTarget(target) || engine.empty() || game.empty() || path.empty() || duplicate) {
            ++skipped;
            continue;
        }
        std::string name = target;
        for (int i = 2; targetTaken(config, name); ++i)
            name = target + "-" + std::to_string(i);
        for (const auto &[key, value] : record.values(target))
            // Shortcuts are files on the exporting computer, not this one.
            if (key != "import_owned" && key != "portable_path" && key != "desktop_shortcut" && key != "menu_entry")
                config.set(name, key, value);
        inserted.push_back(name);
        ++added;
    }
    if (inserted.empty())
        return Error::success();
    if (Error err = config.save()) {
        for (const auto &name : inserted)
            config.removeSection(name);
        added = skipped = 0;
        return err;
    }
    return Error::success();
}
std::string duplicateTarget(const Config &config, const DetectedGame &game, const std::string &path) {
    for (const auto &name : config.targets())
        if (config.get(name, "engine") == game.engineId && config.get(name, "gameid") == game.gameId &&
            sameFolder(config.get(name, "path"), path))
            return name;
    return {};
}

LocateResult locateGame(Config &config, const std::string &target, const fs::path &path, const fs::path &dataDir,
                        bool requireParts) {
    const auto engine = config.get(target, "engine");
    const auto id = config.get(target, "gameid");
    for (const auto &game : detectGames(path)) {
        if (game.engineId != engine || game.gameId != id)
            continue;
        const auto existing = duplicateTarget(config, game, path.string());
        if (!existing.empty() && existing != target)
            return {LocateResult::Outcome::kOtherTarget, existing, {}, {}};
        if (const MetaEngine *meta = findEngine(engine); meta && requireParts)
            if (auto missing = meta->missingParts(id, path, config.values(target)); !missing.empty())
                return {LocateResult::Outcome::kPartsMissing, {}, game, std::move(missing)};
        if (!sameFolder(config.get(target, "path"), path))
            config.unset(target, "import_owned");
        desktop::setInstallPath(config, target, path, dataDir);
        config.set(target, "description", game.description);
        config.set(target, "language", game.language);
        config.set(target, "platform", game.platform);
        return {LocateResult::Outcome::kLocated, {}, {}, {}};
    }
    return {};
}

std::vector<std::pair<DetectedGame, std::string>> scanForGames(const fs::path &root, const std::atomic<bool> &cancel,
                                                               std::string &problem) {
    std::vector<std::pair<DetectedGame, std::string>> found;
    problem.clear();
    auto check = [&](const fs::path &dir) {
        for (const auto &game : detectGames(dir)) {
            if (cancel)
                break;
            found.emplace_back(game, dir.string());
        }
    };
    std::error_code ec;
    check(root);
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
    for (; !ec && it != fs::recursive_directory_iterator() && !cancel; it.increment(ec)) {
        const auto st = it->symlink_status(ec);
        if (ec)
            break;
        if (fs::is_directory(st))
            check(it->path());
    }
    if (ec)
        problem = "Scan ended early: " + ec.message();
    return found;
}

} // namespace reluva::maintenance
