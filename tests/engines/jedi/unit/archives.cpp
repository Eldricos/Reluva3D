// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's .gob and .lfd archives, and the order the game looks
// for a file in.

#include "engines/jedi/formats/archives.h"
#include "engines/jedi/game_files.h"
#include "tests/engines/jedi/fixtures.h"
#include "tests/engines/jedi/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <string>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

std::string textOf(const Archive &archive, std::string_view name) {
    Bytes out;
    return archive.read(name, out) ? "not there" : std::string(out.begin(), out.end());
}

template<typename Opened>
bool opens(const std::filesystem::path &file, const Bytes &data) {
    writeBytes(file, data);
    Opened archive;
    const bool opened = !archive.open(file);
    // What can't be opened holds nothing.
    CHECK(opened || archive.entries().empty());
    return opened;
}

template<typename Opened>
void checkCutShort(const std::filesystem::path &file, const Bytes &whole) {
    CHECK(opens<Opened>(file, whole));
    for (size_t size = 0; size < whole.size(); ++size)
        CHECK(!opens<Opened>(file, Bytes(whole.begin(), whole.begin() + std::ptrdiff_t(size))));
    eachDamaged(whole, 200, [&](const Bytes &data) { opens<Opened>(file, data); });
}

void testGob(const std::filesystem::path &tmp) {
    const std::filesystem::path file = tmp / "TEST.GOB";
    const Bytes whole =
        makeGob({{"SECBASE.LEV", bytesOf("a level")}, {"EMPTY.VOC", {}}, {"WALL.BM", bytesOf("a wall")}});
    writeBytes(file, whole);
    GobArchive gob;
    CHECK(!gob.open(file));
    CHECK(gob.list() == std::vector<std::string>({"SECBASE.LEV", "EMPTY.VOC", "WALL.BM"}));
    CHECK(gob.describe() == "TEST.GOB");
    CHECK(gob.has("wall.bm") && !gob.has("floor.bm"));
    CHECK(textOf(gob, "secbase.lev") == "a level" && textOf(gob, "WALL.BM") == "a wall");
    CHECK(textOf(gob, "EMPTY.VOC").empty() && textOf(gob, "floor.bm") == "not there");

    checkCutShort<GobArchive>(file, whole);
    // The later Jedi Knight's archives have the same ending.
    CHECK(!opens<GobArchive>(file, bytesOf("GOB \x14 and what follows")));
    CHECK(opens<GobArchive>(file, makeGob({})));
}

void testLfd(const std::filesystem::path &tmp) {
    const std::filesystem::path file = tmp / "TEST.LFD";
    // Two of one name, told apart by their types; and a name with no room for an end.
    const Bytes whole =
        makeLfd({{"logo.FILM", bytesOf("a film")}, {"logo.PLTT", bytesOf("colours")}, {"eightlet.DELT", {}}});
    writeBytes(file, whole);
    LfdArchive lfd;
    CHECK(!lfd.open(file));
    CHECK(lfd.list() == std::vector<std::string>({"logo.FILM", "logo.PLTT", "eightlet.DELT"}));
    CHECK(textOf(lfd, "LOGO.film") == "a film" && textOf(lfd, "logo.pltt") == "colours");
    checkCutShort<LfdArchive>(file, whole);

    Bytes longer = whole;
    longer.push_back(0);
    CHECK(!opens<LfdArchive>(file, longer));
    // The index is a header for each of the files: here it has another size
    // for the first.
    Bytes disagrees = whole;
    ++disagrees[16 + 12];
    CHECK(!opens<LfdArchive>(file, disagrees));
}

std::string readText(const GameFiles &files, std::string_view name) {
    Bytes out;
    return files.read(name, out) ? "not there" : std::string(out.begin(), out.end());
}

// A file is found beside the program before the LFD folder, the CD's, the
// player's own archive and the game's.
void testSearchOrder(const std::filesystem::path &tmp) {
    const std::filesystem::path install = tmp / "install";
    const std::filesystem::path cd = tmp / "cd";
    const std::filesystem::path player = tmp / "MINE.GOB";
    makeDarkForces(install);
    writeBytes(install / "DARK.GOB", makeGob({{"A.TXT", bytesOf("game")}, {"BOTH.TXT", bytesOf("dark")}}));
    writeBytes(install / "SPRITES.GOB", makeGob({{"BOTH.TXT", bytesOf("sprites")}, {"LAST.TXT", bytesOf("last")}}));
    writeBytes(player, makeGob({{"A.TXT", bytesOf("player")}}));
    GameFiles files;
    CHECK(!files.open(install));
    CHECK(files.gobs().size() == 4);
    CHECK(readText(files, "a.txt") == "game" && readText(files, "both.txt") == "dark");
    CHECK(readText(files, "last.txt") == "last" && !files.find("none.txt"));
    CHECK(readText(files, "none.txt") == "not there");

    const auto found = [&] {
        GameFiles all;
        CHECK(!all.open(install, {cd, player}));
        return readText(all, "a.txt");
    };
    CHECK(found() == "player");
    writeBytes(cd / "DARK" / "LFD" / "A.TXT", bytesOf("the CD's LFD"));
    CHECK(found() == "the CD's LFD");
    writeBytes(cd / "DARK" / "A.TXT", bytesOf("the CD"));
    CHECK(found() == "the CD");
    writeBytes(install / "LFD" / "A.TXT", bytesOf("LFD"));
    CHECK(found() == "LFD");
    writeBytes(install / "A.TXT", bytesOf("beside"));
    CHECK(found() == "beside");
}

// A small install leaves archives on the CD.
void testArchivesOnCd(const std::filesystem::path &tmp) {
    const std::filesystem::path install = tmp / "install";
    makeDarkForces(install);
    std::filesystem::create_directories(tmp / "cd" / "DARK" / "LFD");
    std::filesystem::rename(install / "SOUNDS.GOB", tmp / "cd" / "DARK" / "SOUNDS.GOB");
    std::filesystem::rename(install / "LFD" / "MENU.LFD", tmp / "cd" / "DARK" / "LFD" / "MENU.LFD");
    GameFiles files;
    CHECK(files.open(install));
    CHECK(!files.open(install, {tmp / "cd", {}}));
    CHECK(files.gobs().size() == 4 && files.lfds().size() == std::size(kDarkForcesFilms));

    writeBytes(install / "DARK.GOB", bytesOf("GOB\ncut short"));
    CHECK(files.open(install, {tmp / "cd", {}}));
}

} // namespace

static const test::Suite kSuite("jedi.unit.archives", {{"gob", testGob},
                                                       {"lfd", testLfd},
                                                       {"search order", testSearchOrder},
                                                       {"archives on the CD", testArchivesOnCd}});
