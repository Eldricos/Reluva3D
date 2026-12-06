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
        std::filesystem::remove(root / "Data");
    }
    std::filesystem::rename(moved, root / "Data");
    CHECK(!stack.read("data/asset", bytes));
    std::filesystem::remove(root / "Data" / "Asset");
    std::error_code replacementError;
    std::filesystem::create_hard_link(tmp / "outside", root / "Data" / "Asset", replacementError);
    if (!replacementError) {
        CHECK(stack.read("data/asset", bytes));
        CHECK(std::string(bytes.begin(), bytes.end()) == "mod");
        std::filesystem::remove(root / "Data" / "Asset");
    }
    std::error_code ec;
    std::filesystem::create_symlink(tmp / "outside", root / "Data" / "Asset", ec);
    if (!ec) {
        CHECK(stack.read("data/asset", bytes));
        ModDirectoryArchive rejected;
        CHECK(rejected.open(root));
    }
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.mod_directory_archive",
                                        {
                                            {"read-only resources and metadata", testDirectory},
                                        });
