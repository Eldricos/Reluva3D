// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/paganitzu/formats/files.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace reluva::paganitzu {

namespace stdfs = std::filesystem;

namespace {

constexpr std::array<Part, 3> kParts = {{
    {1, "paganitzu1", "Paganitzu Part 1: Romancing the Rose", "paga1"},
    {2, "paganitzu2", "Paganitzu Part 2: Quest for the Silver Dagger", "paga2"},
    {3, "paganitzu3", "Paganitzu Part 3: Jewel of the Yucatan", "paga3"},
}};

// The files that tell one release of a part from another: its two programs and its rooms.
constexpr std::array<std::string_view, 3> kTelling = {".001", ".002", ".007"};
// The game and its rooms: enough to know a part by, whatever its release.
constexpr std::array<const char *, 2> kFallback = {".002", ".007"};

// `files` are named by their extension alone, as every part's have its own prefix.
Release release(const Part &part, const char *version, std::vector<FileSignature> files,
                const std::vector<FileSignature> &shared = {}) {
    files.insert(files.end(), shared.begin(), shared.end());
    for (FileSignature &file : files)
        file.name = std::string(part.prefix) + "." + file.name;
    return {version, {part.gameId, std::string(part.name) + " (" + version + ")", "en", "dos", std::move(files)}};
}

bool tellsRelease(const FileSignature &file) {
    return std::any_of(kTelling.begin(), kTelling.end(),
                       [&](std::string_view extension) { return file.name.ends_with(extension); });
}

// Detection takes the telling files alone, so that a release with another file damaged is still known for
// what it is, and Verify Game Files can name the file.
const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = [] {
        std::vector<GameVariant> out;
        for (const Release &known : releases()) {
            GameVariant variant = known.variant;
            std::erase_if(variant.files, [](const FileSignature &file) { return !tellsRelease(file); });
            out.push_back(std::move(variant));
        }
        return out;
    }();
    return kVariants;
}

// Every release's files by name alone.
const std::vector<GameVariant> &names() {
    static const std::vector<GameVariant> kNames = [] {
        std::vector<GameVariant> out;
        for (const Release &known : releases()) {
            GameVariant variant = known.variant;
            for (FileSignature &file : variant.files) {
                file.md5.clear();
                file.size = -1;
            }
            out.push_back(std::move(variant));
        }
        return out;
    }();
    return kNames;
}

const Release *knownRelease(const std::string &gameId, const stdfs::path &dir) {
    for (const DetectedGame &found : detectFromTable("", variants(), dir))
        for (const Release &known : releases())
            if (found.gameId == gameId && found.description == known.variant.description)
                return &known;
    return nullptr;
}

} // namespace

const Part *findPart(const std::string &gameId) {
    const auto part = std::find_if(kParts.begin(), kParts.end(), [&](const Part &p) { return gameId == p.gameId; });
    return part == kParts.end() ? nullptr : &*part;
}

bool readPartFile(const Part &part, const stdfs::path &dir, const std::string &extension, std::vector<uint8_t> &out) {
    const auto file = fs::findFile(dir, part.prefix + extension);
    return file && readFile(*file, out);
}

const std::vector<Release> &releases() {
    // Part 1's two releases differ in their programs, their rooms and a few letters of a message, past what's
    // hashed here.
    static const std::vector<FileSignature> kPart1 = {
        {"003", "0b0c15d6d50e498e21bd3aa93bee9f09", 2097},  {"004", "f5fc0d1f0862506f291c8e524e38474b", 32672},
        {"005", "454b7f5ac791d517dd86566f8398fc0b", 23591}, {"006", "475116b1caee5aa0e9feaa91df455d78", 73260},
        {"008", "ef8bf7c32a008af5b294f533c105ec33", 13255}, {"009", "2efe238bcac052bbe6a4dc443feea68c", 43139},
        {"010", "68492bafc0cd7402febd08836d5cdcb5", 13807}, {"011", "8d04cc8915069ca82e8ea959429176a5", 13807},
        {"012", "3338dd711edecbe0ff1128a1afc33c4d", 13807}, {"013", "6246b7288a9f74f46a4c5045f24cab7e", 13807},
        {"014", "5056e73564d0beb37cb9f7c97ec6b5f9", 347},   {"015", "e10fc1f7ce220b2c11f25c64425f9384", 347},
        {"016", "a6e852acb90e18b530848e13e837dec2", 13255}};
    static const std::vector<Release> kReleases = {
        release(kParts[0], "1.01",
                {{"001", "6f6097f564e50e5ae33d2bd4a9490fdc", 75090},
                 {"002", "ef20bbdbc8595d0aa8806b5b249e0c64", 80032},
                 {"007", "063153df5d35bde8065b2563dc7759ad", 9271}},
                kPart1),
        release(kParts[0], "1.02",
                {{"001", "b41eb8658e71c809ff470bf329ae0893", 75033},
                 {"002", "1c9d9461d4caa5b89c879cdf3eea6024", 80032},
                 {"007", "55ecc1dfabef7e21f0c4302eef67401c", 9271}},
                kPart1),
        release(
            kParts[1], "1.02",
            {{"001", "ce772be5703726190db816a5cafe6e5f", 78174}, {"002", "fc1355d1358d64d6dc6d60e0e97c721d", 87834},
             {"003", "0b0c15d6d50e498e21bd3aa93bee9f09", 2097},  {"004", "f5fc0d1f0862506f291c8e524e38474b", 69544},
             {"005", "829344c4c9c4bf58fc6762b4b7bf6c06", 35471}, {"006", "efbbd617c39f80b112f496854871e1f0", 90211},
             {"007", "aa83f07319a157d0e28fb4da2f009628", 9271},  {"008", "127fdce43b2bde7f33976ceb0928a3a9", 104802},
             {"009", "e79cd401743ef4e4cadcaf8e26bf0013", 1735},  {"010", "0893f695e70013529945632cb0d2651d", 13807},
             {"011", "188b2d5d8cc3af147fbf32298483af7e", 13807}, {"012", "1633bee4c2c66ad95ef8311862bcf748", 13807},
             {"013", "71deb4ffc39145c1bcf8038adeed7e73", 13807}, {"014", "5056e73564d0beb37cb9f7c97ec6b5f9", 347},
             {"015", "e10fc1f7ce220b2c11f25c64425f9384", 347},   {"016", "894c351d54a71e8a0b4fe1dc1b87f93a", 13807},
             {"017", "c4ab17b08dcfbb10a6ba689c09d6cbe2", 13807}, {"018", "4eeb0863519d585df7534ac563ab9e9a", 13807},
             {"019", "5f6a9adf62ee42baf11e06125269f995", 13807}, {"020", "de9ed7d9a55a75a8808577f5dcd96dd9", 13807},
             {"021", "35c0d7f86b37b1b0c8171d08fe766810", 13807}}),
        release(kParts[2], "1.02",
                {{"001", "f2bb8431df21758cdb88db519ed7e1a6", 71421},
                 {"002", "9dc82fc791e467954f39ae5bb2c86b46", 84565},
                 {"003", "0b0c15d6d50e498e21bd3aa93bee9f09", 2097},
                 {"004", "7dd62bdb77f5d1afb063e34348f9b44e", 91098},
                 {"005", "80d7cc8ed7cc515a79a4c35659bb3274", 53295},
                 {"006", "5d1dce478998f0a20cd791cba75dc55a", 56927},
                 {"007", "ed2c7c6fc8a9eef3aa0a94d4208ac9f8", 11587},
                 {"008", "ba9d9d4bf0220b032f2b5733fdc8441d", 191973},
                 {"009", "274e7afc563a2756ab06d0d3065d81ce", 62494},
                 {"010", "ded409df6b37bb46a17ed38071294411", 13807},
                 {"011", "474e57fc381e21880b65de5a6bff2017", 13807},
                 {"012", "73faff71e1da18d910e0f9872f1ebed4", 13807},
                 {"013", "e508d63319721d88d0773ce17a188aad", 13807},
                 {"014", "5056e73564d0beb37cb9f7c97ec6b5f9", 347},
                 {"015", "e10fc1f7ce220b2c11f25c64425f9384", 347},
                 {"016", "3733af4e972b8738e39ec5bf65172a44", 13807},
                 {"017", "4bab854dccd59ca203ed94a91e93a10b", 13807},
                 {"018", "b02fefb7c402419e53340af993be0d90", 74438}}),
    };
    return kReleases;
}

std::vector<DetectedGame> detectGames(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found;
    for (const Part &part : kParts) {
        if (const Release *known = knownRelease(part.gameId, dir)) {
            const GameVariant &variant = known->variant;
            found.push_back({engineId, variant.gameId, variant.description, variant.language, variant.platform});
        } else if (std::all_of(kFallback.begin(), kFallback.end(), [&](const char *extension) {
                       return fs::findFile(dir, std::string(part.prefix) + extension).has_value();
                   })) {
            found.push_back({engineId, part.gameId, std::string(part.name) + " (unknown release)", "en", "dos"});
        }
    }
    return found;
}

std::string installedVersion(const std::string &gameId, const stdfs::path &dir) {
    const Release *known = knownRelease(gameId, dir);
    return known ? known->version : std::string();
}

Error verifyGameFiles(const std::string &gameId, const stdfs::path &dir) {
    if (const Release *known = knownRelease(gameId, dir))
        return verifyFiles(dir, releaseChecks({known->variant}, gameId, dir));
    // A release that isn't known has no hashes to go by, but its files can be read.
    std::vector<FileCheck> checks = releaseChecks(names(), gameId, dir);
    const Part *part = findPart(gameId);
    for (FileCheck &check : checks)
        if (const auto content = contentOf(part->number, stdfs::path(check.name).extension().string()))
            check.test = [content = *content](const stdfs::path &file) -> std::string {
                std::vector<uint8_t> data;
                return readFile(file, data) ? checkFile(content, data).message : "can't be read";
            };
    return verifyFiles(dir, checks);
}

} // namespace reluva::paganitzu
