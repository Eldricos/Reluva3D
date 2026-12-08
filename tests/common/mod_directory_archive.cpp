// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/mod_directory_archive.h"

#include "common/content_stack.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void testDirectory(const std::filesystem::path &tmp) {
    const auto root = tmp / "mod";
    std::filesystem::create_directories(root / "Data");
    std::ofstream(root / "Reluva.Mod.INI") << "[mod]\nschema=1\n";
    std::ofstream(root / "Data" / "Asset") << "mod";
    auto archive = std::make_unique<ModDirectoryArchive>();
    CHECK(!archive->open(root));
    CHECK(archive->list() == std::vector<std::string>{"Data/Asset"});
    CHECK(!archive->has("reluva.mod.ini"));
    CHECK(!archive->has("RELUVA.MOD.INI"));
    CHECK(!archive->has("/data/asset"));
    CHECK(!archive->has("data//asset"));
    std::vector<uint8_t> bytes;
    CHECK(archive->read("/data/asset", bytes));
    CHECK(archive->read("data//asset", bytes));
    CHECK(!archive->read("data/asset", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "mod");
    ModDirectoryArchive limited;
    CHECK(!limited.open(root, 2));
    CHECK(limited.read("data/asset", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "mod");
    ContentStack stack;
    CHECK(!stack.add({"mod", ContentKind::kCommunityOverlay, std::move(archive), {}}));
    CHECK(!stack.read("DATA\\ASSET", bytes));
    const auto previous = bytes;
    CHECK(stack.read("Reluva.Mod.INI", bytes));
    CHECK(bytes == previous);
    CHECK(stack.source("reluva.mod.ini").empty());
    CHECK(stack.read("../Data/Asset", bytes));
    std::ifstream original(root / "Data" / "Asset");
    std::string contents;
    original >> contents;
    CHECK(contents == "mod");
    original.close();

    std::ofstream(tmp / "outside") << "outside";
    std::error_code linkError;
    std::filesystem::create_hard_link(tmp / "outside", root / "linked", linkError);
    if (!linkError) {
        ModDirectoryArchive rejected;
        CHECK(rejected.open(root));
        std::filesystem::remove(root / "linked");
    }
    const auto moved = root / "Moved";
    std::filesystem::rename(root / "Data", moved);
    std::error_code dirError;
    std::filesystem::create_directory_symlink(moved, root / "Data", dirError);
    if (!dirError) {
        CHECK(stack.read("data/asset", bytes));
        CHECK(stack.readRange("data/asset", 0, 1, 1, bytes));
        std::filesystem::remove(root / "Data");
    }
    std::filesystem::rename(moved, root / "Data");
    CHECK(!stack.read("data/asset", bytes));
    std::filesystem::remove(root / "Data" / "Asset");
    std::error_code replacementError;
    std::filesystem::create_hard_link(tmp / "outside", root / "Data" / "Asset", replacementError);
    if (!replacementError) {
        CHECK(stack.read("data/asset", bytes));
        CHECK(stack.readRange("data/asset", 0, 1, 1, bytes));
        CHECK(std::string(bytes.begin(), bytes.end()) == "mod");
        std::filesystem::remove(root / "Data" / "Asset");
    }
    std::error_code ec;
    std::filesystem::create_symlink(tmp / "outside", root / "Data" / "Asset", ec);
    if (!ec) {
        CHECK(stack.read("data/asset", bytes));
        CHECK(stack.readRange("data/asset", 0, 1, 1, bytes));
        ModDirectoryArchive rejected;
        CHECK(rejected.open(root));
    }
}

void testRanges(const std::filesystem::path &tmp) {
    const auto root = tmp / "mod";
    std::filesystem::create_directories(root);
    std::ofstream(root / "asset") << "0123456789";
    {
        std::ofstream large(root / "large", std::ios::binary);
        large.seekp(1024 * 1024);
        large << "end";
    }
    auto archive = std::make_unique<ModDirectoryArchive>();
    CHECK(!archive->open(root, 3));
    ContentStack stack;
    CHECK(!stack.add({"mod", ContentKind::kCommunityOverlay, std::move(archive), {}}));
    std::vector<uint8_t> bytes;
    CHECK(!stack.readRange("ASSET", 4, 3, 3, bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "456");
    CHECK(!stack.readRange("large", 1024 * 1024, 3, 3, bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "end");
    const auto before = bytes;
    CHECK(stack.read("asset", bytes));
    CHECK(stack.readRange("asset", 0, 4, 4, bytes));
    CHECK(stack.readRange("asset", 0, 3, 2, bytes));
    CHECK(stack.readRange("asset", 9, 2, 3, bytes));
    CHECK(stack.readRange("asset", UINT64_MAX, 1, 3, bytes));
    CHECK(stack.readRange("asset", 1, UINT64_MAX, UINT64_MAX, bytes));
    CHECK(stack.readRange("../asset", 0, 1, 3, bytes));
    CHECK(bytes == before);
    CHECK(!stack.readRange("asset", 10, 0, 0, bytes) && bytes.empty());
    CHECK(stack.readRange("asset", 11, 0, 0, bytes));
    auto unsupported = std::make_unique<DirectoryArchive>();
    CHECK(!unsupported->open(root));
    CHECK(!stack.add({"higher", ContentKind::kCommunityOverlay, std::move(unsupported), {}}));
    CHECK(stack.readRange("asset", 0, 1, 3, bytes) && bytes.empty());
    CHECK(stack.source("asset") == "higher");
    CHECK(!stack.read("asset", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "0123456789");
}

void testMetadataNamespace(const std::filesystem::path &tmp) {
    const auto root = tmp / "mod";
    std::filesystem::create_directories(root / "Data");
    std::ofstream(root / "Reluva.Mod.INI") << "[mod]\nschema=1\n";
    std::ofstream(root / "Data" / "reluva.mod.ini") << "ordinary";
    std::ofstream(root / std::filesystem::path(u8"asset-\u00e9")) << "unicode";
    ModDirectoryArchive archive;
    CHECK(!archive.open(root));
    CHECK(!archive.has("reluva.mod.ini"));
    CHECK(archive.has("data/reluva.mod.ini"));
    CHECK(archive.has("asset-\xc3\xa9"));
    std::vector<uint8_t> bytes;
    CHECK(!archive.read("asset-\xc3\xa9", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "unicode");
    CHECK(!archive.read("data/reluva.mod.ini", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "ordinary");
    CHECK(archive.list().size() == 2);
    std::filesystem::remove(root / "Reluva.Mod.INI");
    std::filesystem::create_directory(root / "Reluva.Mod.INI");
    CHECK(archive.open(root));
    CHECK(archive.list().size() == 2);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.mod_directory_archive",
                                        {
                                            {"read-only resources and metadata", testDirectory},
                                            {"bounded resource ranges", testRanges},
                                            {"reserved manifest and Unicode resources", testMetadataNamespace},
                                        });
