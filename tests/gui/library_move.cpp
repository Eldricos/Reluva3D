// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/library_maintenance.h"
#include "tests/support/test.h"

#include <chrono>
#include <fstream>

namespace {
using namespace reluva;
namespace fs = std::filesystem;

void writeText(const fs::path &file, const std::string &text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

bool leftAside(const fs::path &parent) {
    std::error_code ec;
    for (const auto &entry : fs::directory_iterator(parent, ec))
        if (entry.path().filename().string().rfind(".reluva-moved-", 0) == 0)
            return true;
    return false;
}

// Reluva deletes an installation only when the game's settings and the
// folder's marker both say it made it, and the folder holds nothing else
// it must keep. A copy Move makes becomes Reluva's by its marker.
void testOwnership(const fs::path &tmp) {
    const auto library = tmp / "data" / "library";
    const std::vector<std::string> folders = {library.string()};
    const auto game = library / "jk";
    writeText(game / "JK.EXE", "x");
    Config config;
    config.set("jk", "path", game.string());

    // A folder the player installed: neither record.
    CHECK(!maintenance::ownedInstall(config, "jk", game, library, folders));
    // The setting alone, or the marker alone, isn't enough.
    config.set("jk", "import_owned", "1");
    CHECK(!maintenance::ownedInstall(config, "jk", game, library, folders));
    config.unset("jk", "import_owned");
    CHECK(!maintenance::markInstallOwner(game, "jk"));
    CHECK(!maintenance::ownedInstall(config, "jk", game, library, folders));
    config.set("jk", "import_owned", "1");
    CHECK(maintenance::ownedInstall(config, "jk", game, library, folders));

    // A marker naming another game.
    CHECK(!maintenance::markInstallOwner(game, "mots"));
    CHECK(!maintenance::ownedInstall(config, "jk", game, library, folders));
    CHECK(!maintenance::markInstallOwner(game, "jk"));

    // An import made outside the library folders is Reluva's too; a library
    // folder, or a folder holding one, never is.
    const auto elsewhere = tmp / "Games" / "jk";
    writeText(elsewhere / "JK.EXE", "x");
    CHECK(!maintenance::markInstallOwner(elsewhere, "jk"));
    CHECK(maintenance::ownedInstall(config, "jk", elsewhere, library, folders));
    CHECK(!maintenance::markInstallOwner(library, "jk"));
    CHECK(!maintenance::ownedInstall(config, "jk", library, library, folders));
    CHECK(!maintenance::markInstallOwner(library.parent_path(), "jk"));
    CHECK(!maintenance::ownedInstall(config, "jk", library.parent_path(), library, folders));

    // Another game in the same folder.
    config.set("jk-copy", "path", (game / "Episode").string());
    CHECK(!maintenance::ownedInstall(config, "jk", game, library, folders));
    config.removeSection("jk-copy");

    // A link inside: deleting through it could reach outside.
    std::error_code ec;
    fs::create_directory_symlink(tmp / "Games", game / "link", ec);
    if (!ec) {
        CHECK(!maintenance::ownedInstall(config, "jk", game, library, folders));
        fs::remove(game / "link");
    }
    CHECK(maintenance::ownedInstall(config, "jk", game, library, folders));
}

// What's in a folder, compared before and after copying: any file or
// folder added, removed, resized or rewritten shows.
void testFolderState(const fs::path &tmp) {
    const auto dir = tmp / "game";
    writeText(dir / "JK.EXE", "program");
    writeText(dir / "Episode" / "JK1.GOB", "episode");
    const auto before = maintenance::folderState(dir);
    CHECK(before && !before->empty());
    CHECK(maintenance::folderState(dir) == before);

    // Rewritten at the same size: only its time tells. Set by hand, as a
    // file system may not move the time on for a quick rewrite.
    const auto when = fs::last_write_time(dir / "Episode" / "JK1.GOB");
    writeText(dir / "Episode" / "JK1.GOB", "episodE");
    fs::last_write_time(dir / "Episode" / "JK1.GOB", when + std::chrono::seconds(10));
    CHECK(maintenance::folderState(dir) != before);

    auto state = maintenance::folderState(dir);
    writeText(dir / "Episode" / "JK1.GOB", "a longer episode");
    CHECK(maintenance::folderState(dir) != state);
    state = maintenance::folderState(dir);
    writeText(dir / "SAVE" / "game1.jks", "saved");
    CHECK(maintenance::folderState(dir) != state);
    state = maintenance::folderState(dir);
    fs::create_directory(dir / "Empty");
    CHECK(maintenance::folderState(dir) != state);
    state = maintenance::folderState(dir);
    writeText(dir / u8"\u041d\u043e\u0447\u044c.mid", "not in every Windows' code page");
    CHECK(maintenance::folderState(dir) != state);
    state = maintenance::folderState(dir);
    fs::remove(dir / "JK.EXE");
    CHECK(maintenance::folderState(dir) != state);

    CHECK(!maintenance::folderState(tmp / "missing"));
    std::error_code ec;
    fs::create_symlink(dir / "Episode" / "JK1.GOB", dir / "link.gob", ec);
    if (!ec)
        CHECK(!maintenance::folderState(dir));
}

// The old copy goes only if it's as it was when copying began; one that
// changed is put back whole.
void testRemoveUnchanged(const fs::path &tmp) {
    const auto library = tmp / "library";
    const auto old = library / "jk";
    writeText(old / "JK.EXE", "program");
    writeText(old / "Episode" / "JK1.GOB", "episode");
    auto state = maintenance::folderState(old);
    CHECK(state.has_value());
    auto removed = maintenance::removeUnchangedFolder(old, *state);
    CHECK(removed.outcome == maintenance::RemovedFolder::Outcome::kRemoved);
    CHECK(!fs::exists(old));
    CHECK(!leftAside(library));

    writeText(old / "JK.EXE", "program");
    state = maintenance::folderState(old);
    writeText(old / "SAVE" / "game1.jks", "saved while copying");
    removed = maintenance::removeUnchangedFolder(old, *state);
    CHECK(removed.outcome == maintenance::RemovedFolder::Outcome::kKept && !removed.detail.empty());
    CHECK(fs::exists(old / "JK.EXE") && fs::exists(old / "SAVE" / "game1.jks"));
    CHECK(!leftAside(library));

    removed = maintenance::removeUnchangedFolder(library / "missing", *state);
    CHECK(removed.outcome == maintenance::RemovedFolder::Outcome::kKept);
    CHECK(fs::exists(old / "JK.EXE"));
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.library_move", {
                                                                     {"ownership", testOwnership},
                                                                     {"folder state", testFolderState},
                                                                     {"remove if unchanged", testRemoveUnchanged},
                                                                 });
