// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A whole game packed into one file, and made into a folder again: what goes
// along, zips made by other programs, and files that are damaged or meant to
// do harm.

#include "common/zip.h"
#include "engines/registry.h"
#include "engines/tilepuzzle/audio/sounds.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/packed_game.h"
#include "engines/tilepuzzle/formats/starter.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <random>
#include <set>

using namespace reluva;
using namespace reluva::tilepuzzle;
namespace fs = std::filesystem;
using test::toBytes;

namespace {

std::set<std::string> filesUnder(const fs::path &folder) {
    std::set<std::string> files;
    for (const auto &entry : fs::recursive_directory_iterator(folder))
        if (entry.is_regular_file())
            files.insert(entry.path().lexically_relative(folder).generic_string());
    return files;
}

std::vector<uint8_t> contents(const fs::path &file) {
    std::vector<uint8_t> data;
    CHECK(!readGameFile(file, uint64_t(1) << 30, data));
    return data;
}

// The starter game comes out as it went in, and is packed the same each time.
void testStarter(const fs::path &tmp) {
    CHECK(!copyStarter(tmp / "game", starterTitle()));
    const fs::path file = tmp / "game.tilepuzzle";
    CHECK(!packGame(tmp / "game", file) && !fs::exists(tmp / "game.tilepuzzle.part"));
    CHECK(!findEngine("tilepuzzle")->openGameFile(file, tmp / "new" / "folder"));
    const std::set<std::string> files = filesUnder(tmp / "game");
    CHECK(files.size() > 30 && filesUnder(tmp / "new" / "folder") == files);
    for (const std::string &name : files)
        if (contents(tmp / "game" / name) != contents(tmp / "new" / "folder" / name))
            test::fail(name + " isn't the same");
    CHECK(!packGame(tmp / "new" / "folder", tmp / "again.tilepuzzle"));
    CHECK(contents(file) == contents(tmp / "again.tilepuzzle"));
}

// Everything a game can use goes along, and nothing else that's in its folder.
void testWhatGoes(const fs::path &tmp) {
    const fs::path game = tmp / "game";
    CHECK(!createPack(game, "Mine"));
    Pack pack;
    CHECK(!Pack::load(game, pack));
    pack.hub = {"levels/hub.txt", startingLevel(), "music/hub.ogg", {}, {}};
    pack.music = "title.mid";
    pack.levels[0].before.file = "stories/first.txt";
    pack.levels[0].before.story = {"music/told.mid", {{"pictures/a.png", {"Once."}}, {"", {"Upon."}}}};
    pack.levels[0].music = "gone.mid";
    pack.ending.file = "stories/broken.txt";
    pack.chapters = {{"One", {}, "music/\xc3\xa9t\xc3\xa9.mid", 0}};
    CHECK(!pack.saveList() && !pack.saveLevel(Pack::kHub) && !pack.saveTale(pack.levels[0].before));
    const std::set<std::string> used = {"game.pack",
                                        "icon.png",
                                        "levels/01.txt",
                                        "levels/hub.txt",
                                        "music/hub.ogg",
                                        "music/told.mid",
                                        "music/\xc3\xa9t\xc3\xa9.mid",
                                        "pictures/a.png",
                                        "sounds/Push.WAV",
                                        "stories/broken.txt",
                                        "stories/first.txt",
                                        "tiles.png",
                                        "title.mid"};
    std::set<std::string> there = used;
    there.insert({"game.tilepuzzle", "letter.txt", "levels/02.txt", "pieces/a.txt", "sounds/shout.wav",
                  "sounds/more/push.wav", "music/unused.mid"});
    for (const std::string &name : there)
        if (!isThere(game, name))
            test::writeFile(pathOf(game, name), toBytes(name));
    CHECK(!packGame(game, game / "game.tilepuzzle"));
    ZipArchive zip;
    CHECK(!zip.open(game / "game.tilepuzzle"));
    const std::vector<std::string> names = zip.list();
    std::set<std::string> packed(names.begin(), names.end());
    packed.erase(pack.levels[0].file);
    packed.insert("levels/01.txt");
    if (packed != used)
        for (const std::string &name : packed)
            test::fail("packed: " + name);
    CHECK(!unpackGame(game / "game.tilepuzzle", tmp / "there"));
    for (const std::string &name : names)
        CHECK(isThere(tmp / "there", name));

    // One that can't be played isn't packed, and leaves what was there.
    const std::vector<uint8_t> before = contents(game / "game.tilepuzzle");
    CHECK(!writeTextFile(game / pack.levels[0].file, "not a level"));
    CHECK(packGame(game, game / "game.tilepuzzle").message.starts_with(pack.levels[0].file));
    CHECK(contents(game / "game.tilepuzzle") == before);
    CHECK(packGame(tmp / "nowhere", tmp / "x.tilepuzzle") && !fs::exists(tmp / "x.tilepuzzle"));
    CHECK(packGame(tmp / "there", tmp / "no folder" / "x.tilepuzzle"));
}

const std::string kList = "tilepuzzle pack 1\ntitle: Sent\nlevel: levels/one.txt\n";

// A zip of a game's folder, as other programs make one.
void testOtherZips(const fs::path &tmp) {
    const std::vector<uint8_t> level = toBytes(writeLevel(startingLevel()));
    test::writeFile(tmp / "a.zip", test::buildZip({{"My Game/", {}, {}},
                                                   {"My Game/read me.txt", toBytes("hello"), {}},
                                                   {"My Game/Game.Pack", toBytes(kList), {}},
                                                   {"My Game\\Levels\\ONE.txt", level, {}},
                                                   {"My Game/sounds/PUSH.wav", toBytes("x"), {}},
                                                   {"My Game/sounds/hat.wav", toBytes("x"), {}},
                                                   {"Other/sounds/gem.wav", toBytes("x"), {}}}));
    CHECK(!unpackGame(tmp / "a.zip", tmp / "a"));
    CHECK(filesUnder(tmp / "a") == std::set<std::string>({"game.pack", "levels/one.txt", "sounds/push.wav"}));
    CHECK(Pack::readTitle(tmp / "a") == "Sent");
}

// Files that aren't games, or want to be written where they shouldn't.
void testBadFiles(const fs::path &tmp) {
    const std::vector<uint8_t> level = toBytes(writeLevel(startingLevel()));
    auto why = [&tmp, n = 0](const std::vector<uint8_t> &file) mutable {
        const std::string name = std::to_string(n++);
        test::writeFile(tmp / (name + ".tilepuzzle"), file);
        return unpackGame(tmp / (name + ".tilepuzzle"), tmp / "in" / name).message;
    };
    CHECK(why(toBytes("hello")) == "0.tilepuzzle isn't a game packed into a file, or it's damaged");
    CHECK(why(test::buildZip({{"a.txt", toBytes("x"), {}}})) == "there's no game in 1.tilepuzzle");
    CHECK(why(test::buildZip({{"game.pack", toBytes("hello"), {}}})).starts_with("game.pack: "));
    CHECK(why(test::buildZip({{"game.pack", toBytes(kList), {}}})).starts_with("levels/one.txt: "));
    for (const std::string outside : {"../out.txt", "/out.txt", "C:/out.txt", "a/../../out.txt"}) {
        const std::string list = "tilepuzzle pack 1\nlevel: " + outside + "\n";
        CHECK(!why(test::buildZip({{"game.pack", toBytes(list), {}}, {outside, level, {}}})).empty());
    }
    CHECK(why(test::buildZip({{"game.pack", toBytes(kList), {}},
                              {"levels/one.txt", level, {}},
                              {"../out.txt", level, {}},
                              {"sounds/../../out/push.wav", level, {}}}))
              .empty());
    CHECK(!fs::exists(tmp / "out.txt") && !fs::exists(tmp / "in" / "out.txt") && !fs::exists(tmp / "in" / "out"));

    std::vector<uint8_t> damaged = test::buildZip({{"game.pack", toBytes(kList), {}}, {"levels/one.txt", level, {}}});
    damaged[damaged.size() / 2] ^= 1;
    CHECK(!why(damaged).empty());

    // A few bytes that say they come to 100 MB.
    std::vector<uint8_t> bomb =
        test::buildZip({{"game.pack", toBytes(kList), {}}, {"levels/one.txt", level, {0x63, 0x00}}});
    const size_t entry = std::search(bomb.begin(), bomb.end(), kList.begin(), kList.end()) - bomb.begin();
    std::vector<uint8_t> signature = {'P', 'K', 1, 2};
    const auto second =
        std::find_end(bomb.begin() + std::ptrdiff_t(entry), bomb.end(), signature.begin(), signature.end());
    for (int i = 0; i < 4; ++i)
        second[24 + i] = uint8_t((100u << 20) >> (8 * i));
    CHECK(why(bomb) == "levels/one.txt: it's too large: 64 MB at most");

    // Whatever's changed in one, nothing worse happens than an error.
    std::mt19937 random(7);
    const std::vector<uint8_t> whole = test::buildZip(
        {{"game.pack", toBytes(kList), {}}, {"levels/one.txt", level, {}}, {"sounds/gem.wav", toBytes("x"), {}}});
    for (int i = 0; i < 300; ++i) {
        std::vector<uint8_t> file = whole;
        for (int n = 0; n < 3; ++n)
            file[random() % file.size()] = uint8_t(random());
        test::writeFile(tmp / "changed.zip", file);
        const Error err = unpackGame(tmp / "changed.zip", tmp / "changed");
        CHECK(err.ok || !err.message.empty());
        fs::remove_all(tmp / "changed");
    }
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.packed_game",
                                        {
                                            {"starter game", [](const auto &tmp) { testStarter(tmp); }},
                                            {"what goes", [](const auto &tmp) { testWhatGoes(tmp); }},
                                            {"other zips", [](const auto &tmp) { testOtherZips(tmp); }},
                                            {"bad files", [](const auto &tmp) { testBadFiles(tmp); }},
                                        });
