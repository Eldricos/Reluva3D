// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Generations' content adapter (P7.6a): a mod profile's folders
// over the game's files and its archives' members, as the resource manager
// finds them; the layout; the settings a profile starts with.
//
//   reluva-tests stgenerations.unit.content

#include "engines/registry.h"
#include "engines/stgenerations/formats/resources.h"
#include "engines/stgenerations/stgenerations.h"

#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;
using namespace reluva::stgenerations;
using namespace reluva::test;

namespace {

namespace stdfs = std::filesystem;

ContentFixture makeFixture(const stdfs::path &tmp) {
    return ContentFixture(tmp, "stgenerations", "stgenerations", "Star Trek: Generations");
}

std::string fileText(const stdfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The fixture's game as an install: STELLAR.DAT and COMMON.DAT in DATA,
// a loose file there; alpha replacing a member of each, beta one of
// STELLAR.DAT's by other cases and slashes, and a loose file.
void makeInstall(const ContentFixture &fixture) {
    test::writeFile(fixture.game / "DATA" / "STELLAR.DAT", buildZip({{"DESIGN/STATES.INI", toBytes("stellar"), {}},
                                                                     {"DESIGN/OTHER.INI", toBytes("other"), {}}}));
    test::writeFile(fixture.game / "DATA" / "COMMON.DAT", buildZip({{"font.fnt", toBytes("common"), {}}}));
    writeFile(fixture.game / "DATA" / "loose.txt", "loose");
    writeFile(fixture.mods / "alpha" / "STELLAR.DAT" / "DESIGN" / "STATES.INI", "alpha");
    writeFile(fixture.mods / "alpha" / "COMMON.DAT" / "font.fnt", "alpha font");
    writeFile(fixture.mods / "beta" / "stellar.dat" / "design" / "other.ini", "beta");
    writeFile(fixture.mods / "beta" / "loose.txt", "beta loose");
}

std::string read(const ResourceManager &resources, const std::string &archive, const std::string &name) {
    const ResourceRef ref{archive, name};
    if (!resources.hasResource(ref))
        return "(missing)";
    auto stream = resources.open(ref);
    if (!stream)
        return "(unreadable)";
    std::string text(stream->size(), '\0');
    stream->read(text.data(), text.size());
    return text;
}

// The game's resources with the session's layers over them, if any.
struct Resources {
    ResourceManager resources;
    std::vector<std::string> unmet;
    Error mounted;

    Resources(const ContentFixture &fixture, const ContentSession *session) {
        resources.addSearchPaths(fixture.game, {}, {});
        resources.openArchives();
        if (session)
            mounted = resources.mountContent(*session, &unmet);
    }
};

void testMemberNames(const stdfs::path &) {
    CHECK(ResourceManager::memberName({"STELLAR.DAT", "DESIGN/STATES.INI"}) == "STELLAR.DAT/DESIGN/STATES.INI");
    CHECK(ResourceManager::memberName({"", "MOVIE/MOV_01.AVI"}) == "MOVIE/MOV_01.AVI");
}

// Without a profile the game's own; with one, the mods' over its members
// (by an archive's folder, whatever their cases and slashes) and its
// loose files, the later mod's winning.
void testReads(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    {
        Resources plain(fixture, nullptr);
        CHECK(read(plain.resources, "STELLAR.DAT", "DESIGN/STATES.INI") == "stellar");
        CHECK(read(plain.resources, "", "font.fnt") == "common");
        CHECK(read(plain.resources, "", "loose.txt") == "loose");
        CHECK(read(plain.resources, "", "STELLAR.DAT/DESIGN/OTHER.INI") == "other");
        CHECK(read(plain.resources, "STELLAR.DAT", "none") == "(missing)");
        CHECK(read(plain.resources, "", "stellar.dat\\DESIGN\\OTHER.INI") == "other");
        CHECK(read(plain.resources, "", "STELLAR.DAX/DESIGN/OTHER.INI") == "(missing)");
        CHECK(read(plain.resources, "", "STELLAR.DATxDESIGN/OTHER.INI") == "(missing)");
        CHECK(read(plain.resources, "", "STELLAR.DAT/") == "(missing)");
        const auto names = plain.resources.fileNames();
        CHECK(std::count(names.begin(), names.end(), "STELLAR.DAT/DESIGN/OTHER.INI") == 1);
    }
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Resources modded(fixture, session.get());
    CHECK(succeeded(modded.mounted) && modded.unmet.empty());
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/STATES.INI") == "alpha");
    CHECK(read(modded.resources, "stellar.dat", "design\\other.ini") == "beta");
    CHECK(read(modded.resources, "COMMON.DAT", "font.fnt") == "alpha font");
    // COMMON.DAT's members are found by their own names too, still the release's.
    CHECK(read(modded.resources, "", "font.fnt") == "common");
    CHECK(read(modded.resources, "", "loose.txt") == "beta loose");
    CHECK(read(modded.resources, "", "secret") == "(missing)");
    const auto names = modded.resources.fileNames();
    CHECK(std::count(names.begin(), names.end(), "loose.txt") >= 1);
}

// A choice of the release's member is met by its archive; one the release
// hasn't got is told.
void testChoices(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "STELLAR.DAT/DESIGN/STATES.INI", "")));
    CHECK(succeeded(fixture.manager.chooseResource(fixture.profile, "STELLAR.DAT/DESIGN/NONE.INI", "")));
    writeFile(fixture.mods / "alpha" / "STELLAR.DAT" / "DESIGN" / "NONE.INI", "alpha none");
    const auto session = fixture.start({true, false});
    CHECK(session != nullptr);
    if (!session)
        return;
    Resources modded(fixture, session.get());
    CHECK(succeeded(modded.mounted));
    CHECK(modded.unmet.size() == 1 && modded.unmet.front().find("stellar.dat/design/none.ini") == 0);
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/STATES.INI") == "stellar");
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/NONE.INI") == "alpha none");
    CHECK(read(modded.resources, "STELLAR.DAT", "DESIGN/OTHER.INI") == "beta");
}

// The game has no mods of its own to switch between: a profile with a
// native mod doesn't start as the engine says what it supports.
void testNativeRefused(const stdfs::path &tmp) {
    ContentFixture fixture = makeFixture(tmp);
    makeInstall(fixture);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const MetaEngine *meta = findEngine("stgenerations");
    CHECK(meta != nullptr);
    if (!meta)
        return;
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
    Resources plain(fixture, nullptr);
    Resources empty(fixture, session.get());
    CHECK(succeeded(empty.mounted));
    for (const auto &[archive, name] : std::vector<std::pair<std::string, std::string>>{
             {"STELLAR.DAT", "DESIGN/STATES.INI"}, {"", "font.fnt"}, {"", "loose.txt"}, {"", "asset"}})
        CHECK(read(empty.resources, archive, name) == read(plain.resources, archive, name));
}

void testLayout(const stdfs::path &) {
    const MetaEngine *meta = findEngine("stgenerations");
    CHECK(meta != nullptr && meta->contentSupport().overlays && !meta->contentSupport().nativeMods);
    const ContentLayout layout = contentLayoutFor();
    CHECK(layout.game == "Star Trek: Generations");
    for (const char *folder : {"STELLAR.DAT", "COMMON.DAT", "OPTIONS.DAT", "MUSIC.1", "MUSIC.2", "MOVIE"})
        CHECK(std::count(layout.folders.begin(), layout.folders.end(), folder) == 1);
    CHECK(std::none_of(layout.folders.begin(), layout.folders.end(),
                       [](const std::string &f) { return f.find('/') != std::string::npos; }));
    if (meta) {
        const auto viaEngine = meta->contentLayout(GameTarget{});
        CHECK(viaEngine && viaEngine->folders == layout.folders);
    }
}

// A profile's first start takes the game's settings; later starts keep
// the profile's own, and the game played without one takes nothing.
void testSettings(const stdfs::path &tmp) {
    GameTarget target;
    target.gameSavePath = tmp / "game";
    target.savePath = tmp / "profile";
    writeFile(target.gameSavePath / "settings.ini", "game");
    takeGameSettings(target);
    CHECK(!stdfs::exists(target.savePath / "settings.ini"));
    target.content = std::make_shared<ContentSession>();
    takeGameSettings(target);
    CHECK(fileText(target.savePath / "settings.ini") == "game");
    writeFile(target.savePath / "settings.ini", "profile");
    takeGameSettings(target);
    CHECK(fileText(target.savePath / "settings.ini") == "profile");
    GameTarget same = target;
    same.savePath = same.gameSavePath;
    takeGameSettings(same);
    CHECK(fileText(same.gameSavePath / "settings.ini") == "game");
}

} // namespace

static const reluva::test::Suite kSuite("stgenerations.unit.content", {
                                                                          {"member names", testMemberNames},
                                                                          {"reads", testReads},
                                                                          {"choices", testChoices},
                                                                          {"native mods refused", testNativeRefused},
                                                                          {"empty profile", testEmptyProfile},
                                                                          {"layout", testLayout},
                                                                          {"settings", testSettings},
                                                                      });
