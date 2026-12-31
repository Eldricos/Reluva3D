// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests for mods: a mod's folders found before the
// game's, and an archive member's file read in place of the member, kept
// at its number.
//
//   reluva-tests newworlds.unit.content

#include "common/archive.h"
#include "engines/newworlds/game_files.h"
#include "engines/newworlds/ui/game_folder.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

namespace stdfs = std::filesystem;

void write(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string text(const std::vector<uint8_t> &bytes) {
    return std::string(bytes.begin(), bytes.end());
}

void testLayers(const stdfs::path &dir) {
    const stdfs::path game = dir / "game";
    const stdfs::path mod = dir / "mod";
    Builder b;
    b.add(sampleItems());
    writeArchive(game, b.build());
    write(game / "level.dat", "game's");
    write(game / "Media" / "Music" / "TUNE.wav", "game's tune");
    write(mod / "LEVEL.DAT", "mod's");
    write(mod / "media" / "music" / "tune.WAV", "mod's tune");
    // A member's file by its name in the archive, in any case; and a
    // container's member, inside a texture set.
    write(mod / "STR" / "eng" / "miss" / "ROM01.stb", "mod's strings");
    write(mod / "lbp" / "txr" / "rom" / "rb_muzzl.mp0", "mod's pixels");
    write(mod / "extra.cat", "not an archive");

    const GameFiles files(game, {{mod, {}}});
    CHECK(files.find("level.dat") == mod / "LEVEL.DAT");
    CHECK(files.find("media/music/tune.wav") && files.mediaFiles().at("TUNE") == mod / "media" / "music" / "tune.WAV");
    // The game's folder is never a member's.
    CHECK(!files.findMember("test.cat") && !GameFiles(game).findMember("str/eng/miss/rom01.stb"));
    // The mod's .cat is opened too, and left out as it isn't one.
    CHECK(files.archives().size() == 2);

    std::vector<stdfs::path> told;
    GameFiles watched(game, {{mod, {}}});
    watched.watch([&](const stdfs::path &file) { told.push_back(file); });
    Archives archives;
    CHECK(!openArchives(watched, archives) && archives.size() == 1);
    const CatArchive &cat = *archives[0];
    const CatEntry *stb = cat.find("str/eng/miss/rom01.stb");
    CHECK(stb != nullptr);
    std::vector<uint8_t> out;
    CHECK(!archives[0]->read(*stb, out) && text(out) == "mod's strings");
    // Found by its number as by its name, read the same.
    const CatEntry *byId = cat.findById(stb->id);
    CHECK(byId == stb && !archives[0]->read(*byId, out) && text(out) == "mod's strings");
    const CatEntry *pixels = cat.find("lbp/txr/rom/rb_muzzl.mp0");
    CHECK(pixels && !archives[0]->read(*pixels, out) && text(out) == "mod's pixels");
    const CatEntry *mmb = cat.find("lbp/txr/rom/rb_muzzl.mmb");
    CHECK(mmb && !archives[0]->read(*mmb, out) && text(out) == "8 bytes.");
    CHECK(told.size() == 3);

    // A mod's member hidden by a choice gives way to the archive's.
    GameFiles hidden(game, {{mod, {normalizeArchiveName("str/eng/miss/rom01.stb")}}});
    Archives again;
    CHECK(!openArchives(hidden, again));
    CHECK(!again[0]->read(*again[0]->find("str/eng/miss/rom01.stb"), out) && text(out) == "strings!");
    // Without layers, the archive's own.
    Archives plain;
    CHECK(!openArchives(game, plain));
    CHECK(!plain[0]->read(*plain[0]->find("str/eng/miss/rom01.stb"), out) && text(out) == "strings!");
}

} // namespace

static const reluva::test::Suite kSuite("newworlds.unit.content", {{"layers", testLayers}});
