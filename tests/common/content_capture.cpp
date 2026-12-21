// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_capture.h"
#include "common/content_manager.h"
#include "common/content_official.h"
#include "common/content_provenance.h"
#include "common/fs.h"

#include "tests/support/content_fixture.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

using namespace reluva;
using namespace reluva::test;

namespace {

void put(const std::filesystem::path &path, const std::string &text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string readFile(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

FileSignature signatureOf(const std::filesystem::path &file, std::string name) {
    return {std::move(name), fs::md5File(file, kDetectionHashBytes).value_or(""),
            static_cast<int64_t>(std::filesystem::file_size(file))};
}

std::vector<std::string> keptNames(const ContentCaptureSurvey &survey) {
    std::vector<std::string> out;
    for (const auto &file : survey.kept)
        out.push_back(file.name + (file.replaces ? "*" : ""));
    return out;
}

// The game's own folder and a patch's layer, then an install patched every way there is.
struct Setup {
    std::filesystem::path release;
    std::filesystem::path layer;
    std::filesystem::path install;
    std::vector<FileSignature> official;

    explicit Setup(const std::filesystem::path &tmp)
        : release(tmp / "release"), layer(tmp / "layer"), install(tmp / "install") {
        put(release / "a.txt", "a");
        put(release / "Data" / "b.bin", "b");
        put(release / "game.exe", "MZ the game");
        put(release / "readme.txt", "1.0");
        put(release / "gone.txt", "gone");
        put(layer / "readme.txt", "1.2");
        put(layer / "patch.txt", "patch");
        // Not the game's own folder's: never absent.
        put(layer / "layer-only.txt", "layer");
        put(tmp / "known" / "official.pak", "an official pak");

        put(install / "a.txt", "a");
        put(install / "DATA" / "B.BIN", "b, changed");
        put(install / "game.exe", "MZ the game, without its disc check");
        put(install / "readme.txt", "1.2");
        put(install / "patch.txt", "patch");
        put(install / "official.pak", "an official pak");
        put(install / "new.txt", "new");
        put(install / "maps" / "new.map", "a map");
        put(install / "loader.dll", "MZ a program of its own");
        official = {signatureOf(tmp / "known" / "official.pak", "Official.PAK"),
                    // Name-only signatures tell nothing of the bytes.
                    {"new.txt", "", -1},
                    {"a.txt", "", 1}};
    }
};

void testSurvey(const std::filesystem::path &tmp) {
    const Setup s(tmp);
    ContentCaptureSurvey survey;
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {s.official}, survey)));
    CHECK(survey.install == s.install);
    CHECK(survey.same == 3); // a.txt, readme.txt as 1.2 has it, patch.txt
    CHECK((keptNames(survey) == std::vector<std::string>{"DATA/B.BIN*", "loader.dll", "maps/new.map", "new.txt"}));
    CHECK((survey.missing == std::vector<std::string>{"official.pak"}));
    CHECK((survey.programs == std::vector<std::string>{"game.exe"}));
    CHECK((survey.absent == std::vector<std::string>{"gone.txt"}));
    for (const auto &file : survey.kept)
        if (file.name == "new.txt")
            CHECK(file.size == 3 && file.sha256 == "11507a0e2f5e69d5dfa40a62a1bd7b6ee57e6bcd85c67c9b8431b36fff21c437");
    // An official file with other bytes is the install's own.
    put(s.install / "official.pak", "an official pak, changed");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {s.official}, survey)));
    CHECK(survey.missing.empty() && survey.kept.size() == 5 && keptNames(survey).front() == "DATA/B.BIN*");
    // Both the size and the first bytes have to match.
    put(s.install / "official.pak", "AN OFFICIAL PAK");
    put(tmp / "known" / "big.pak", std::string(kDetectionHashBytes, 'x') + "1");
    put(s.install / "big.pak", std::string(kDetectionHashBytes, 'x') + "12");
    const std::vector<FileSignature> big{s.official[0], signatureOf(tmp / "known" / "big.pak", "big.pak")};
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {big}, survey)));
    CHECK(survey.missing.empty() && survey.kept.size() == 6);
    // Another release's file is missing beside an original of its name
    // that isn't it; one changed past its first bytes, signed as the
    // original is, is the install's own.
    put(s.install / "big.pak", std::string(kDetectionHashBytes, 'x') + "1");
    put(s.release / "big.pak", "another release's big.pak");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {big}, survey)));
    CHECK((survey.missing == std::vector<std::string>{"big.pak"}) && survey.kept.size() == 5);
    put(s.release / "big.pak", std::string(kDetectionHashBytes, 'x') + "22");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {big}, survey)));
    CHECK((survey.missing == std::vector<std::string>{"big.pak"}));
    put(s.release / "big.pak", std::string(kDetectionHashBytes, 'x') + "2");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {big}, survey)));
    CHECK(survey.missing.empty() && survey.kept.size() == 6 && keptNames(survey)[1] == "big.pak*");
    std::filesystem::remove(s.release / "big.pak");
    std::filesystem::remove(s.install / "big.pak");
    // Any original of its name: here the release's rather than the layer's.
    put(s.install / "readme.txt", "1.0");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {s.official}, survey)));
    CHECK(survey.same == 3 && survey.kept.size() == 5);
    // A program is a file that starts with MZ.
    put(s.install / "readme.txt", "Mostly");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {s.official}, survey)));
    CHECK(survey.programs.size() == 1 && !survey.kept.empty() && keptNames(survey).back() == "readme.txt*");
    put(s.install / "readme.txt", "1.2");
    // Without the layer, its files are the install's.
    CHECK(succeeded(surveyContentCapture(s.install, {s.release}, {}, survey)));
    CHECK(survey.same == 1 && survey.kept.size() == 7);
    // The player's own files the engine names are never kept, whatever
    // their bytes, nor counted the same.
    put(s.install / "Keys" / "CD.KEY", "the player's key");
    put(s.release / "keys" / "cd.key", "the player's key");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release}, {{}, {"KEYS/cd.key"}}, survey)));
    CHECK((survey.secret == std::vector<std::string>{"Keys/CD.KEY"}) && survey.same == 1 && survey.kept.size() == 7);
    std::filesystem::remove_all(s.install / "Keys");
    std::filesystem::remove_all(s.release / "keys");
    // A folder of them: its files but those the same as an original.
    put(s.install / "Saves" / "one.sav", "a game");
    put(s.install / "Saves" / "Deep" / "two.sav", "another");
    put(s.install / "Saves" / "readme.txt", "saves go here");
    put(s.release / "saves" / "readme.txt", "saves go here");
    put(s.install / "Savestate.txt", "not in the folder");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release}, {{}, {"SAVES/"}}, survey)));
    CHECK((survey.secret == std::vector<std::string>{"Saves/Deep/two.sav", "Saves/one.sav"}) && survey.same == 2 &&
          survey.kept.size() == 8);
    CHECK(namedPlayersOwn({"SAVES/", "key"}, "saves/Deep/x") && namedPlayersOwn({"SAVES/", "key"}, "KEY") &&
          !namedPlayersOwn({"SAVES/", "key"}, "Savestate.txt") && !namedPlayersOwn({"SAVES/", "key"}, "a/key") &&
          !namedPlayersOwn({"SAVES/", "key"}, "keys.txt"));
    std::filesystem::remove_all(s.install / "Saves");
    std::filesystem::remove_all(s.release / "saves");
    std::filesystem::remove(s.install / "Savestate.txt");
    // What Windows and macOS write in any folder is no game's: never kept,
    // nor missed when the release has it and the copy doesn't.
    put(s.install / "Thumbs.db", "thumbnails");
    put(s.install / "Data" / "DESKTOP.INI", "[.ShellClassInfo]");
    put(s.install / "maps" / ".DS_Store", "Finder");
    put(s.install / "maps" / "thumbs.dbx", "a mod's");
    put(s.release / "Data" / "Thumbs.db", "the release's thumbnails");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release}, {}, survey)));
    CHECK((survey.system == std::vector<std::string>{"Data/DESKTOP.INI", "Thumbs.db", "maps/.DS_Store"}) &&
          survey.kept.size() == 8 && survey.absent.size() == 1);
    CHECK(writtenBySystem("a/b/desktop.ini") && writtenBySystem("THUMBS.DB") && !writtenBySystem("thumbs.db/x") &&
          !writtenBySystem("mythumbs.db"));
    std::filesystem::remove(s.install / "Thumbs.db");
    std::filesystem::remove(s.install / "Data" / "DESKTOP.INI");
    std::filesystem::remove(s.install / "maps" / ".DS_Store");
    std::filesystem::remove(s.install / "maps" / "thumbs.dbx");
    std::filesystem::remove(s.release / "Data" / "Thumbs.db");
    // A file with another name on the disk is compared all the same: it's
    // copied, not linked, if kept.
    std::error_code ec;
    put(tmp / "elsewhere.txt", "new");
    std::filesystem::remove(s.install / "new.txt");
    std::filesystem::create_hard_link(tmp / "elsewhere.txt", s.install / "new.txt", ec);
    if (!ec) {
        CHECK(succeeded(surveyContentCapture(s.install, {s.release}, {}, survey)));
        CHECK(survey.kept.size() == 7);
        std::filesystem::path folder;
        CHECK(succeeded(takeContentCapture(tmp / "linked", survey, "Linked", folder)));
        CHECK(readFile(folder / "new.txt") == "new" && std::filesystem::hard_link_count(folder / "new.txt") == 1);
    }
    std::filesystem::remove(s.install / "new.txt");
    put(s.install / "new.txt", "new");
    // Nothing changed.
    CHECK(succeeded(surveyContentCapture(s.release, {s.release}, {}, survey)));
    CHECK(survey.kept.empty() && survey.same == 5 && survey.absent.empty());
}

void testRefused(const std::filesystem::path &tmp) {
    const Setup s(tmp);
    ContentCaptureSurvey survey;
    const auto refusal = [&](const ContentPackageLimits &limits = {}) {
        return surveyContentCapture(s.install, {s.release}, {}, survey, limits).message;
    };
    const std::string install = s.install.generic_string();
    ContentPackageLimits limits;
    limits.files = 8;
    CHECK(refusal(limits) == install + " has more than 8 files");
    limits = {};
    limits.fileBytes = 9;
    CHECK(refusal(limits) == install + ": DATA/B.BIN is too large to keep");
    limits = {};
    limits.totalBytes = 63; // one byte short of all seven
    CHECK(refusal(limits) == install + "'s changes are too large to keep");
    limits.totalBytes = 64;
    CHECK(refusal(limits).empty());
    limits = {};
    limits.depth = 1;
    CHECK(refusal(limits).empty());
    put(s.install / "deep" / "er" / "file", "x");
    CHECK(refusal(limits) == install + " has folders deeper than 1");
    std::filesystem::remove_all(s.install / "deep");
    CHECK(surveyContentCapture(tmp / "nowhere", {s.release}, {}, survey).message ==
          (tmp / "nowhere").generic_string() + " isn't a folder");
    CHECK(surveyContentCapture(s.install, {tmp / "nowhere"}, {}, survey).message ==
          (tmp / "nowhere").generic_string() + " isn't a folder");
    put(s.install / "Reluva.Mod.ini", "[mod]");
    CHECK(refusal() == install + " holds Reluva.Mod.ini, which a mod's folder can't");
    std::filesystem::remove(s.install / "Reluva.Mod.ini");
    // Only where the disk tells names apart by case.
    put(s.install / "NEW.TXT", "again");
    if (readFile(s.install / "new.txt") == "new") {
        CHECK(refusal() == install + " holds two files named new.txt but for their case");
        std::filesystem::remove(s.install / "NEW.TXT");
        // The originals' are only left out.
        put(s.release / "A.TXT", "A");
        CHECK(refusal().empty());
        std::filesystem::remove(s.release / "A.TXT");
    } else {
        put(s.install / "new.txt", "new");
    }
#if !defined(_WIN32)
    // Nor anything else that isn't a file or a folder.
    CHECK(mkfifo((s.install / "pipe").c_str(), 0600) == 0);
    CHECK(refusal() == install + " holds pipe, which a mod's folder can't");
    std::filesystem::remove(s.install / "pipe");
#endif
    std::error_code ec;
    std::filesystem::create_symlink(s.release / "a.txt", s.install / "link.txt", ec);
    if (!ec) {
        CHECK(refusal() == install + " holds a link, link.txt, which Reluva doesn't follow");
        std::filesystem::remove(s.install / "link.txt");
        // The originals' links are only left out.
        std::filesystem::create_symlink(s.install / "new.txt", s.release / "new.txt", ec);
        CHECK(refusal().empty() && survey.kept.size() == 7);
    }
}

void testTake(const std::filesystem::path &tmp) {
    const Setup s(tmp);
    const auto store = tmp / "store";
    ContentCaptureSurvey survey;
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {s.official}, survey)));
    std::filesystem::path folder;
    CHECK(succeeded(takeContentCapture(store, survey, "Patched Game!", folder)));
    CHECK(folder == store / "patched-game-");
    CHECK(readFile(folder / "reluva.mod.ini") == "[mod]\nschema=1\nname=Patched Game!\n");
    CHECK(readFile(folder / "DATA" / "B.BIN") == "b, changed" && readFile(folder / "maps" / "new.map") == "a map");
    CHECK(readFile(folder / "loader.dll") == "MZ a program of its own" && readFile(folder / "new.txt") == "new");
    CHECK(!std::filesystem::exists(folder / "game.exe") && !std::filesystem::exists(folder / "official.pak") &&
          !std::filesystem::exists(folder / "a.txt"));
    // The same changes again: the folder that holds them.
    std::filesystem::path again;
    CHECK(succeeded(takeContentCapture(store, survey, "Another name", again)));
    CHECK(again == folder);
    // More changes, or other ones: a folder of their own beside it.
    put(s.install / "extra.txt", "extra");
    ContentCaptureSurvey other;
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {s.official}, other)));
    CHECK(succeeded(takeContentCapture(store, other, "Patched Game!", again)));
    CHECK(again == store / "patched-game--2");
    std::filesystem::remove(s.install / "extra.txt");
    put(s.install / "new.txt", "newer");
    CHECK(succeeded(surveyContentCapture(s.install, {s.release, s.layer}, {s.official}, other)));
    CHECK(succeeded(takeContentCapture(store, other, "Patched Game!", again)));
    CHECK(again == store / "patched-game--3");
    put(s.install / "new.txt", "new");
    // A staging folder left behind is never taken for a mod.
    const auto staged = tmp / "staged";
    std::filesystem::create_directories(staged);
    std::filesystem::copy(folder, staged / ".rms-stage-left", std::filesystem::copy_options::recursive);
    CHECK(succeeded(takeContentCapture(staged, survey, "Patched", again)));
    CHECK(again == staged / "patched");
    // A folder's name never starts with a dot or a dash.
    CHECK(succeeded(takeContentCapture(tmp / "dots", survey, ".x", again)));
    CHECK(again == tmp / "dots" / "capture-x");
    // A file changed since the survey, even to as many bytes: nothing is kept.
    put(s.install / "maps" / "new.map", "A MAP");
    CHECK(takeContentCapture(tmp / "fresh", survey, "Patched", folder).message ==
          (s.install / "maps" / "new.map").generic_string() + " has changed since it was checked");
    CHECK(std::filesystem::is_empty(tmp / "fresh"));
    CHECK(takeContentCapture(store, survey, "", folder).message == "A mod needs a one-line name");
    CHECK(takeContentCapture(store, survey, "two\nlines", folder).message == "A mod needs a one-line name");
    ContentCaptureSurvey nothing;
    nothing.install = s.release;
    CHECK(takeContentCapture(store, nothing, "Nothing", folder).message ==
          s.release.generic_string() + " has no changes to keep");
}

void testManager(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    put(fixture.game / "data" / "b.bin", "b");
    const auto install = tmp / "patched";
    put(install / "asset", "base");
    put(install / "only-base", "base");
    put(install / "data" / "b.bin", "b, changed");
    put(install / "readme.txt", "1.2");
    ContentCaptureSurvey survey;
    CHECK(succeeded(fixture.manager.surveyInstall(install, {}, survey)));
    CHECK(survey.same == 2 && (keptNames(survey) == std::vector<std::string>{"data/b.bin*", "readme.txt"}));
    // A stored layer's files are originals too.
    OfficialLayerPlan plan;
    plan.id = "patch-1.2";
    plan.sourceRelease = "1.0";
    plan.resultRelease = "1.2";
    plan.files = {{"readme.txt", [](const std::filesystem::path &to) {
                       put(to, "1.2");
                       return Error::success();
                   }}};
    OfficialLayerManifest manifest;
    CHECK(succeeded(storeOfficialLayer(fixture.manager.officialStore(), plan, manifest)));
    CHECK(succeeded(fixture.manager.surveyInstall(install, {}, survey)));
    CHECK(survey.same == 3 && (keptNames(survey) == std::vector<std::string>{"data/b.bin*"}));

    // Never the game's own folder, one in it or holding it, or Reluva's stores.
    const std::string own = "That's the game's own folder, or holds it or is in it: choose a copy patched outside "
                            "Reluva";
    CHECK(fixture.manager.surveyInstall(fixture.game, {}, survey).message == own);
    CHECK(fixture.manager.surveyInstall(fixture.game / "data", {}, survey).message == own);
    CHECK(fixture.manager.surveyInstall(tmp, {}, survey).message == own);
    CHECK(fixture.manager.surveyInstall(fixture.manager.officialStore(), {}, survey).message ==
          "That folder holds, or is in, Reluva's own copies");
    CHECK(fixture.manager.surveyInstall(fixture.manager.packageStore().parent_path(), {}, survey).message ==
          "That folder holds, or is in, Reluva's own copies");

    // Kept, registered, with where it came from; no profile enables it.
    CHECK(succeeded(fixture.manager.surveyInstall(install, {}, survey)));
    std::string id;
    CHECK(succeeded(fixture.manager.captureInstall(survey, "Patched", id)));
    const RegisteredModObservation *mod = fixture.manager.findMod(id);
    CHECK(mod != nullptr);
    if (mod) {
        CHECK(std::filesystem::equivalent(mod->record.folder.parent_path(), fixture.manager.captureStore()));
        CHECK(readFile(mod->record.folder / "data" / "b.bin") == "b, changed");
    }
    ContentProvenance provenance;
    CHECK(succeeded(fixture.manager.provenance(id, provenance)));
    CHECK(provenance.capture && provenance.capture->folder == install.string() && provenance.capture->files == 1 &&
          provenance.capture->capturedAt > 0);
    CHECK(provenance.packages.empty());
    const StoredContentProfile *profile = fixture.manager.findProfile(fixture.profile);
    CHECK(profile && std::find(profile->choices.enabledMods.begin(), profile->choices.enabledMods.end(), id) ==
                         profile->choices.enabledMods.end());
    // The same changes again, from another copy, are the same mod, still from where they first came.
    std::filesystem::copy(install, tmp / "patched-too", std::filesystem::copy_options::recursive);
    CHECK(succeeded(fixture.manager.surveyInstall(tmp / "patched-too", {}, survey)));
    std::string again;
    CHECK(succeeded(fixture.manager.captureInstall(survey, "Patched again", again)));
    CHECK(again == id);
    ContentProvenance same;
    CHECK(succeeded(fixture.manager.provenance(id, same)) && same == provenance);
    const auto stores = fixture.manager.managedStores();
    CHECK(std::find(stores.begin(), stores.end(), fixture.manager.captureStore().parent_path()) != stores.end());
    CHECK(fixture.manager.surveyInstall(fixture.manager.captureStore(), {}, survey).message ==
          "That folder holds, or is in, Reluva's own copies");
}

void testProvenance(const std::filesystem::path &tmp) {
    const auto file = tmp / "provenance.txt";
    ContentProvenance provenance;
    provenance.capture = ContentCaptureSource{"C:\\Games\\Patched", 1765000000, 12};
    provenance.note = "from a friend";
    CHECK(succeeded(saveContentProvenance(file, provenance)));
    ContentProvenance read;
    CHECK(succeeded(loadContentProvenance(file, read)) && read == provenance);
    for (const std::string bad : {"capture 1 2\n", "capture x 2 41\n", "capture 1 -2 41\n", "capture 1 2 zz\n",
                                  "capture 1 2 41\ncapture 1 2 41\n", "capture 1 2 0a\n"}) {
        put(file, "reluva-provenance 1\n" + bad);
        CHECK(static_cast<bool>(loadContentProvenance(file, read)));
    }
    provenance.capture->folder = "two\nlines";
    CHECK(static_cast<bool>(saveContentProvenance(file, provenance)));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_capture", {
                                                                           {"survey", testSurvey},
                                                                           {"refused", testRefused},
                                                                           {"take", testTake},
                                                                           {"manager", testManager},
                                                                           {"provenance", testProvenance},
                                                                       });
