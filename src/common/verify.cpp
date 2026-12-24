// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/verify.h"
#include "common/fs.h"

#include <algorithm>
#include <optional>
#include <set>

namespace reluva {

Error verifyFiles(const std::filesystem::path &dir, const std::vector<FileCheck> &files) {
    std::vector<std::string> problems;
    std::set<std::string> seen;
    for (const auto &check : files) {
        const auto path = fs::findFile(dir, check.name);
        if (!path) {
            // Two checks on one file (a release's, an archive's) report it missing once.
            if (seen.insert(fs::normalizeDosPath(check.name)).second)
                problems.push_back(check.name + " is missing");
            continue;
        }
        if (!check.test)
            continue;
        if (auto problem = check.test(*path); !problem.empty())
            problems.push_back(check.name + ": " + problem);
    }
    if (problems.empty())
        return Error::success();
    std::string message = problems.size() == 1
                              ? "A file the game needs is missing or damaged:"
                              : std::to_string(problems.size()) + " files the game needs are missing or damaged:";
    for (const auto &problem : problems)
        message += "\n" + problem;
    return Error::fail(message);
}

std::vector<FileCheck> releaseChecks(const std::vector<GameVariant> &table, const std::string &gameId,
                                     const std::filesystem::path &dir) {
    const auto testFor = [](const GameVariant &variant, const FileSignature &sig) -> FileTest {
        if (sig.size < 0 && sig.md5.empty())
            return {};
        return [sig, release = variant.description](const std::filesystem::path &file) -> std::string {
            std::error_code ec;
            const auto size = std::filesystem::file_size(file, ec);
            if (ec)
                return "can't be read";
            if (sig.size >= 0 && static_cast<int64_t>(size) != sig.size)
                return std::to_string(size) + " bytes, not the " + std::to_string(sig.size) + " of " + release;
            if (!sig.md5.empty() && fs::md5File(file, kDetectionHashBytes) != sig.md5)
                return "its contents aren't " + release + "'s";
            return {};
        };
    };

    const GameVariant *closest = nullptr;
    size_t fewest = 0;
    for (const auto &variant : table) {
        if (variant.gameId != gameId)
            continue;
        size_t failures = 0;
        for (const auto &sig : variant.files) {
            const auto path = fs::findFile(dir, sig.name);
            const auto test = testFor(variant, sig);
            failures += !path || (test && !test(*path).empty());
        }
        if (!closest || failures < fewest) {
            closest = &variant;
            fewest = failures;
        }
    }
    std::vector<FileCheck> checks;
    if (closest)
        for (const auto &sig : closest->files)
            checks.push_back({sig.name, testFor(*closest, sig)});
    return checks;
}

std::vector<FileCheck> releaseChecks(const std::vector<GameVariant> &table, const std::vector<GameVariant> &fallback,
                                     const std::string &gameId, const std::filesystem::path &dir) {
    for (const auto &found : detectFromTable("", table, dir))
        if (found.gameId == gameId)
            return releaseChecks(table, gameId, dir);
    return releaseChecks(fallback, gameId, dir);
}

std::vector<FileCheck> filesIn(const std::filesystem::path &dir, const std::string &folder,
                               const std::vector<std::string> &extensions, const FileTest &test, bool recursive) {
    std::vector<FileCheck> checks;
    const auto root = folder.empty() ? std::optional(dir) : fs::findDirectory(dir, folder);
    if (!root)
        return checks;
    const auto add = [&](const std::filesystem::directory_entry &entry) {
        if (!entry.is_regular_file())
            return;
        const auto extension = fs::toLower(entry.path().extension().string());
        for (const auto &wanted : extensions)
            if (extension == fs::toLower(wanted)) {
                // Lexically: relative() follows a linked file to where it lies, out of the install.
                checks.push_back({entry.path().lexically_relative(dir).generic_string(), test});
                return;
            }
    };
    std::error_code ec;
    if (recursive) {
        for (const auto &entry : std::filesystem::recursive_directory_iterator(*root, ec))
            add(entry);
    } else {
        for (const auto &entry : std::filesystem::directory_iterator(*root, ec))
            add(entry);
    }
    std::sort(checks.begin(), checks.end(), [](const auto &a, const auto &b) { return a.name < b.name; });
    return checks;
}

FileTest archiveTest(const std::function<Error(const std::filesystem::path &, std::unique_ptr<Archive> &)> &open) {
    return [open](const std::filesystem::path &file) -> std::string {
        std::unique_ptr<Archive> archive;
        if (Error err = open(file, archive); err || !archive)
            return err.message.empty() ? "can't be opened" : err.message;
        std::vector<uint8_t> bytes;
        for (const auto &name : archive->list())
            if (Error err = archive->read(name, bytes))
                return "its file " + name + " can't be read: " + err.message;
        return {};
    };
}

} // namespace reluva
