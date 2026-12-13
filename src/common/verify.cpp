// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/verify.h"
#include "common/fs.h"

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
