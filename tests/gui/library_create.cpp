// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Create Game, but for its window: the folder a title gets, and the game
// made in it by each engine whose games can be made in Reluva.

#include "engines/registry.h"
#include "gui/library_maintenance.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <fstream>
#include <string>

namespace {
using namespace reluva;
namespace fs = std::filesystem;

void testFolderNames(const fs::path &) {
    const struct {
        const char *title;
        const char *folder;
    } cases[] = {
        {"The Sunken Temple", "the-sunken-temple"},
        {"Don't Look Down!", "dont-look-down"},
        {"  Level 9: ../../etc  ", "level-9-etc"},
        {"C:\\Games\\Mine", "c-games-mine"},
        {"a/b", "a-b"},
        {"Caf\xc3\xa9 Noir", "caf-noir"},
        // Nothing left of it, or a name Windows keeps for itself.
        {"", "new-game"},
        {"...", "new-game"},
        {"\xe8\xbf\xb7\xe5\xae\xab", "new-game"},
        {"Con", "con-game"},
    };
    for (const auto &c : cases)
        if (const std::string name = maintenance::folderNameFor(c.title); name != c.folder)
            test::fail(std::string(c.title) + " gives " + name);
    const std::string longest = maintenance::folderNameFor(std::string(47, 'a') + " " + std::string(200, 'b'));
    CHECK(longest == std::string(47, 'a'));
}

// An engine that makes what the test says.
class Maker : public MetaEngine {
public:
    const char *id() const override { return "maker"; }
    const char *name() const override { return "Maker"; }
    std::vector<DetectedGame> detect(const fs::path &dir) const override {
        return fs::exists(dir / "game") ? std::vector<DetectedGame>{{id(), "made", "Made", "", ""}}
                                        : std::vector<DetectedGame>{};
    }
    Error makeNewGame(const fs::path &dir, const std::string &) const override {
        fs::create_directories(dir / "levels");
        std::ofstream(dir / "levels" / "one") << "x";
        if (whole)
            std::ofstream(dir / "game") << "x";
        return problem.empty() ? Error::success() : Error::fail(problem);
    }
    std::vector<IncludedGame> includedGames() const override { return {{"First", ""}, {"Second", ""}}; }
    Error copyIncludedGame(size_t which, const fs::path &dir, const std::string &title) const override {
        std::ofstream(dir / "copy") << which << title;
        return makeNewGame(dir, title);
    }
    std::unique_ptr<Engine> create(System &, const GameTarget &) const override { return nullptr; }

    bool whole = true; // detect() will find it
    std::string problem;
};

void testCreating(const fs::path &tmp) {
    Maker engine;
    DetectedGame made;
    CHECK(engine.newGameNote().empty());
    CHECK(!maintenance::createGame(engine, tmp / "library" / "one", "One", made));
    CHECK(made.gameId == "made" && fs::exists(tmp / "library" / "one" / "game"));
    CHECK(!fs::exists(tmp / "library" / "one" / "copy"));
    CHECK(!maintenance::createGame(engine, tmp / "library" / "copy", "Mine", made, 1));
    std::string which;
    std::ifstream(tmp / "library" / "copy" / "copy") >> which;
    CHECK(which == "1Mine");
    // An empty folder will do; one with something in it is left as it is.
    fs::create_directories(tmp / "empty");
    CHECK(!maintenance::createGame(engine, tmp / "empty", "Two", made));
    fs::create_directories(tmp / "full");
    std::ofstream(tmp / "full" / "letter") << "x";
    CHECK(maintenance::createGame(engine, tmp / "full", "Three", made));
    CHECK(fs::exists(tmp / "full" / "letter") && !fs::exists(tmp / "full" / "game"));
    CHECK(maintenance::createGame(engine, tmp / "full" / "letter", "Three", made));

    // A failure leaves nothing, but for an empty folder that was there.
    engine.problem = "the disk is full";
    CHECK(maintenance::createGame(engine, tmp / "failed", "Four", made).message == engine.problem);
    CHECK(!fs::exists(tmp / "failed"));
    engine.problem.clear();
    engine.whole = false;
    fs::create_directories(tmp / "was there");
    CHECK(maintenance::createGame(engine, tmp / "was there", "Five", made));
    CHECK(fs::exists(tmp / "was there") && fs::is_empty(tmp / "was there"));
}

// Each engine that says its games can be made here makes one that's found
// under its title and passes Verify Game Files, whatever the title.
void testEngines(const fs::path &tmp) {
    int folder = 0;
    for (const MetaEngine *engine : allEngines()) {
        DetectedGame made;
        if (engine->newGameNote().empty()) {
            const fs::path dir = tmp / engine->id();
            CHECK(maintenance::createGame(*engine, dir, "Mine", made) && !fs::exists(dir));
            continue;
        }
        const std::vector<IncludedGame> included = engine->includedGames();
        for (size_t i = 0; i < included.size(); ++i) {
            const fs::path dir = tmp / std::to_string(folder++);
            CHECK(!included[i].title.empty() && !included[i].note.empty());
            CHECK(!maintenance::createGame(*engine, dir, included[i].title, made, i));
            CHECK(made.engineId == engine->id() && made.description == included[i].title);
            CHECK(!engine->verifyGameFiles(made.gameId, dir) && engine->missingContent(made.gameId, dir).empty());
        }
        for (const std::string title : {"Mine", "title: # \"x\"", "Caf\xc3\xa9", "9"}) {
            const fs::path dir = tmp / std::to_string(folder++);
            if (Error err = maintenance::createGame(*engine, dir, title, made)) {
                test::fail(std::string(engine->id()) + ", " + title + ": " + err.message);
                continue;
            }
            CHECK(made.engineId == engine->id() && made.description == title);
            CHECK(!engine->verifyGameFiles(made.gameId, dir) && engine->missingParts(made.gameId, dir, {}).empty());
            // What a designer adds to it may have a name that isn't in Windows' code page: every engine is
            // asked about the folder.
            fs::create_directories(dir / u8"\u041c\u0443\u0437\u044b\u043a\u0430" / u8"1. \u041d\u043e\u0447\u044c");
            std::ofstream(dir / u8"\u041d\u043e\u0447\u044c.mid") << "x";
            CHECK(detectGames(dir).size() == 1);
        }
    }
}

// A game sent in one file, and one that isn't.
void testGameFiles(const fs::path &tmp) {
    DetectedGame made;
    test::writeFile(tmp / "letter.zip", test::toBytes("hello"));
    CHECK(maintenance::openGameFile(tmp / "letter.zip", tmp / "letter", made) && !fs::exists(tmp / "letter"));
    CHECK(maintenance::openGameFile(tmp / "nowhere.zip", tmp / "letter", made) && !fs::exists(tmp / "letter"));
    for (const MetaEngine *engine : allEngines())
        if (!engine->gameFileType().empty())
            CHECK(engine->openGameFile(tmp / "letter.zip", tmp / engine->id()) && !engine->newGameNote().empty());
    if (!findEngine("tilepuzzle"))
        return;
    const fs::path file = tmp / "Sent.tilepuzzle";
    test::writeFile(file,
                    test::buildZip({{"game.pack", test::toBytes("tilepuzzle pack 1\ntitle: Sent\nlevel: a.txt\n"), {}},
                                    {"a.txt", test::toBytes("tilepuzzle level 1\n"), {}}}));
    const std::string why = maintenance::openGameFile(file, tmp / "bad", made).message;
    CHECK(why.starts_with("a.txt: ") && !fs::exists(tmp / "bad"));
    fs::create_directories(tmp / "full");
    std::ofstream(tmp / "full" / "letter") << "x";
    CHECK(maintenance::openGameFile(file, tmp / "full", made) && fs::exists(tmp / "full" / "letter"));
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.library_create", {
                                                                       {"folder names", testFolderNames},
                                                                       {"creating", testCreating},
                                                                       {"engines", testEngines},
                                                                       {"game files", testGameFiles},
                                                                   });
