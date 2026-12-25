// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/detection.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/lzexe.h"
#include "common/stream.h"

#include <algorithm>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::keen {

namespace stdfs = std::filesystem;

namespace {

const char *const kPlatform = "dos";

// Its program alone tells the release, so that a game lacking another file can still be added, and Verify Game Files
// says which.
GameVariant knownRelease(const Game &game) {
    return {game.id,
            std::string(game.title) + " (English, " + game.version + ")",
            "en",
            kPlatform,
            {{game.program(), game.programMd5, int64_t(game.files.front().size)}}};
}

GameVariant anyRelease(const Game &game) {
    GameVariant release{game.id, std::string(game.title) + " (unknown release)", "", kPlatform, {}};
    for (size_t i = 0; i < kMainFiles; ++i)
        release.files.push_back({game.files[i].name, "", -1});
    return release;
}

bool hasExtension(const std::string &name, const char *extension) {
    return fs::toLower(stdfs::path(name).extension().string()) == extension;
}

// The program and every file with the game's ending: those it needs, and any it wrote (saved games, scores, settings).
void addFiles(ImportPlan &plan, const Game &game, const stdfs::path &dir) {
    std::error_code ec;
    for (stdfs::directory_iterator it(dir, ec); !ec && it != stdfs::directory_iterator(); it.increment(ec)) {
        std::error_code unreadable;
        if (!it->is_regular_file(unreadable))
            continue;
        const std::string name(fs::withoutIsoVersion(it->path().filename().string()));
        if (fs::toLower(name) == fs::toLower(game.program()) || hasExtension(name, game.extension))
            plan.files.emplace_back(it->path(), name, it->file_size(unreadable));
    }
    std::ranges::stable_sort(plan.files, {}, &ImportPlan::File::to);
}

std::string missingFiles(const Game &game, const stdfs::path &dir) {
    std::string names;
    for (const ReleaseFile &file : game.files)
        if (!fs::findFile(dir, file.name))
            names += (names.empty() ? "" : ", ") + std::string(file.name);
    return names;
}

std::string testProgram(const stdfs::path &file) {
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return "can't be read";
    constexpr size_t kHeader = 0x1c;
    if (data.size() < kHeader || data[0] != 'M' || data[1] != 'Z')
        return "isn't a DOS program";
    // Its size, as its header has it: in pages of 512 bytes, and how much of the last is used, or 0 for all.
    const size_t last = readLE16(&data[2]);
    const size_t size = size_t(readLE16(&data[4])) * 512 - (last ? 512 - last : 0);
    if (size > data.size())
        return "is cut short";
    DosProgram program;
    if (isLzexe(data))
        if (const Error err = unpackLzexe(data, program))
            return err.message;
    return {};
}

} // namespace

std::vector<DetectedGame> detectGames(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found;
    for (const Game &game : games()) {
        std::vector<DetectedGame> release = detectFromTable(engineId, {knownRelease(game)}, dir);
        if (release.empty())
            release = detectFromTable(engineId, {anyRelease(game)}, dir);
        found.insert(found.end(), release.begin(), release.end());
    }
    return found;
}

bool isKnownRelease(const Game &game, const stdfs::path &dir) {
    return !detectFromTable("", {knownRelease(game)}, dir).empty();
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    // The CD keeps the games in two folders.
    std::vector<stdfs::path> folders;
    std::error_code ec;
    for (stdfs::directory_iterator it(source, ec); !ec && it != stdfs::directory_iterator(); it.increment(ec)) {
        std::error_code unreadable;
        if (it->is_directory(unreadable))
            folders.push_back(it->path());
    }
    std::ranges::stable_sort(folders);
    folders.insert(folders.begin(), source);

    std::vector<ImportPlan> plans;
    std::set<std::string> planned;
    for (const stdfs::path &dir : folders)
        for (DetectedGame &found : detectGames(engineId, dir)) {
            const Game *game = findGame(found.gameId);
            if (!game || !planned.insert(found.gameId).second)
                continue;
            ImportPlan plan;
            plan.game = std::move(found);
            addFiles(plan, *game, dir);
            plan.notes.push_back("The game's files, with any games saved among them");
            if (const std::string missing = missingFiles(*game, dir); isKnownRelease(*game, dir) && !missing.empty())
                plan.incomplete = "The game can't be played without files this folder lacks: " + missing + ".";
            plan.addPatchLabel.clear();
            plan.addFolderLabel.clear();
            plans.push_back(std::move(plan));
        }
    std::ranges::stable_sort(plans, {}, [](const ImportPlan &plan) { return plan.game.gameId; });
    return plans;
}

FileTest wholeFileTest(const ReleaseFile &file) {
    return [file](const stdfs::path &path) -> std::string {
        std::error_code ec;
        const uint64_t size = stdfs::file_size(path, ec);
        if (ec)
            return "can't be read";
        if (size != file.size)
            return "is " + std::to_string(size) + " bytes long, not " + std::to_string(file.size);
        const auto md5 = fs::md5File(path, 0);
        if (!md5)
            return "can't be read";
        return *md5 == file.md5 ? std::string() : "has been changed or damaged";
    };
}

Error verifyGameFiles(const std::string &gameId, const stdfs::path &dir) {
    const Game *game = findGame(gameId);
    if (!game)
        return Error::fail("Reluva knows no Commander Keen game called " + gameId);
    // By the program's size, not its start: one damaged is still held to the release it's from.
    const auto program = fs::findFile(dir, game->program());
    std::error_code ec;
    const bool known = program && stdfs::file_size(*program, ec) == game->files.front().size && !ec;
    std::vector<FileCheck> checks;
    if (known) {
        for (const ReleaseFile &file : game->files)
            checks.push_back({file.name, wholeFileTest(file)});
    } else {
        for (size_t i = 0; i < kMainFiles; ++i)
            checks.push_back({game->files[i].name, i == 0 ? FileTest(testProgram) : FileTest()});
    }
    return verifyFiles(dir, checks);
}

} // namespace reluva::keen
