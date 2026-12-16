// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Harbinger's content adapter (P7.6b): a mod profile's folders over the
// game's, as its resources find files and script archives; the layout;
// the settings a profile starts with.
//
//   reluva-tests stharbinger.unit.content

#include "engines/registry.h"
#include "engines/stharbinger/content.h"
#include "engines/stharbinger/formats/resources.h"

#include "tests/engines/stharbinger/fixtures.h"
#include "tests/support/content_fixture.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::stharbinger;
using namespace reluva::test;
using reluva::stharbinger::testing::putFile;

namespace {

namespace stdfs = std::filesystem;

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "stharbinger", "ds9harbinger", "Harbinger");
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The fixture's game as disc 1: a sound and a palette in DS9, CC.ALL ("ab")
// inside SSE/SSE.ALL; alpha replacing the sound and CC.ALL ("xyz", with its
// list), beta the sound again by other cases, and the palette.
void makeInstall(const ContentFixture &fixture) {
    const stdfs::path disc = fixture.game;
    putFile(disc / "DS9" / "SOUND" / "BEEP.RAW", reluva::stharbinger::testing::bytes("base"));
    putFile(disc / "DS9" / "PALETTES" / "X.PAL", std::vector<uint8_t>(768, 0));
    putFile(disc / "SSE" / "SSE.ALL", {'a', 'b', 0, 0, 0, 0, 2, 0, 0, 0});
    putFile(disc / "SSE" / "SSE.LST", {0, 0, 0, 0, 2, 0, 0, 0, 10, 0, 0, 0});
    putFile(disc / "SSE" / "SSE.CAT", reluva::stharbinger::testing::bytes("2\r\nCC.ALL\r\nCC.LST\r\n"));
    writeFile(fixture.mods / "alpha" / "SOUND" / "BEEP.RAW", "alpha");
    writeFile(fixture.mods / "alpha" / "CC.ALL", "xyz");
    putFile(fixture.mods / "alpha" / "CC.LST", {0, 0, 0, 0, 3, 0, 0, 0});
    writeFile(fixture.mods / "beta" / "sound" / "beep.raw", "beta");
    writeFile(fixture.mods / "beta" / "PALETTES" / "Y.PAL", "beta palette");
}

std::string read(const Resources &resources, const std::string &name) {
    auto stream = resources.openFile(name);
    if (!stream)
        return "(missing)";
    const std::vector<uint8_t> data = stream->readAll();
    return {data.begin(), data.end()};
}

// The game's folders with the session's layers over them, if any.
struct Game {
    Resources resources;
    std::vector<std::string> unmet;
    Error mounted;

    Game(const ContentFixture &fixture, const ContentSession *session) {
        resources.addGamePath(fixture.game.string());
        if (session)
            mounted = resources.mountContent(*session, &unmet);
    }
};

// Without a profile the game's own; with one, the mods' files over its
// folders and over the script archive inside SSE.ALL, the later mod's
// winning.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    {
        Game plain(fixture, nullptr);
        CHECK(read(plain.resources, "SOUND/BEEP.RAW") == "base");
        auto cc = plain.resources.getArchive("CC");
        CHECK(cc && cc->size() == 1 && cc->entrySize(0) == 2);
    }
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Game modded(fixture, session.get());
    CHECK(succeeded(modded.mounted) && modded.unmet.empty());
    CHECK(read(modded.resources, "SOUND/BEEP.RAW") == "beta");
    CHECK(read(modded.resources, "PALETTES/Y.PAL") == "beta palette");
    CHECK(modded.resources.hasFile("PALETTES/X.PAL"));
    auto cc = modded.resources.getArchive("CC");
    CHECK(cc && cc->size() == 1 && cc->entrySize(0) == 3);
    CHECK(read(modded.resources, "secret") == "(missing)");
}

// A choice of the release's file is met by it; one the release hasn't got
// is told.
void testChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "SOUND/BEEP.RAW", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "PALETTES/Y.PAL", "")));
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Game modded(fixture, session.get());
    CHECK(succeeded(modded.mounted));
    CHECK(modded.unmet.size() == 1 && modded.unmet.front().find("palettes/y.pal") == 0);
    CHECK(read(modded.resources, "SOUND/BEEP.RAW") == "base");
    CHECK(read(modded.resources, "PALETTES/Y.PAL") == "beta palette");
}

// The game has no mods of its own to switch between: a profile with a
// native mod doesn't start as the engine says what it supports.
void testNativeRefused(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    const MetaEngine *meta = findEngine("stharbinger");
    CHECK(meta != nullptr);
    if (!meta)
        return;
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    CHECK(!fixture.start(meta->contentSupport()));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, false)));
    CHECK(fixture.start(meta->contentSupport()) != nullptr);
}

// An empty profile reads what no profile does.
void testEmptyProfile(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.alpha, false)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.beta, false)));
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Game plain(fixture, nullptr);
    Game empty(fixture, session.get());
    CHECK(succeeded(empty.mounted));
    CHECK(empty.resources.getSearchSet().list() == plain.resources.getSearchSet().list());
    for (const char *name : {"SOUND/BEEP.RAW", "CC.ALL", "asset"})
        CHECK(read(empty.resources, name) == read(plain.resources, name));
}

void testLayout(const stdfs::path &) {
    const MetaEngine *meta = findEngine("stharbinger");
    CHECK(meta != nullptr && meta->contentSupport().overlays && !meta->contentSupport().nativeMods);
    const ContentLayout layout = contentLayoutFor();
    CHECK(layout.game == "Star Trek: Deep Space Nine - Harbinger");
    for (const char *folder : {"ART", "ANIMS", "SOUND", "DIALOGUE", "PHONEMES", "PALETTES", "MOVIES"})
        CHECK(std::count(layout.folders.begin(), layout.folders.end(), folder) == 1);
    for (const char *file : {"*.ALL", "*.LST", "DS9.LCC"})
        CHECK(std::count(layout.files.begin(), layout.files.end(), file) == 1);
    if (meta) {
        const auto viaEngine = meta->contentLayout(GameTarget{});
        CHECK(viaEngine && viaEngine->folders == layout.folders && viaEngine->files == layout.files);
    }
}

// A profile's first start takes the game's settings; later starts keep
// its own.
void testSettings(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    const stdfs::path profile = tmp / "profile";
    writeFile(game / "dlas.ds9", "game");
    startSettingsFrom(profile, {});
    CHECK(!stdfs::exists(profile / "dlas.ds9"));
    startSettingsFrom(profile, game);
    CHECK(fileText(profile / "dlas.ds9") == "game");
    writeFile(profile / "dlas.ds9", "profile");
    startSettingsFrom(profile, game);
    CHECK(fileText(profile / "dlas.ds9") == "profile");
    startSettingsFrom(game, game);
    CHECK(fileText(game / "dlas.ds9") == "game");
}

} // namespace

static const reluva::test::Suite kSuite("stharbinger.unit.content", {
                                                                        {"reads", testReads},
                                                                        {"choices", testChoices},
                                                                        {"native mods refused", testNativeRefused},
                                                                        {"empty profile", testEmptyProfile},
                                                                        {"layout", testLayout},
                                                                        {"settings", testSettings},
                                                                    });
