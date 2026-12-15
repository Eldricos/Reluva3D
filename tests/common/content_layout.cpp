// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_layout.h"

#include "tests/support/content_fixture.h"

#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

using Names = std::vector<std::string>;
using Placed = std::map<std::string, std::string>;

ContentLayout layout() {
    ContentLayout out;
    out.game = "Racer";
    out.folders = {"GameData", "FeData"};
    out.slots.push_back({"car", "GameData/CarModel", "car.viv", {"Amd7", "Corv"}, {"Traffic"}, true});
    out.slots.push_back({"track", "GameData/Tracks", "*.frd", {"trk000", "trk003"}, {}, false});
    return out;
}

Placed place(const ContentLayoutCheck &check, const std::vector<ContentLayoutChoice> &choices = {}) {
    Placed out;
    CHECK(succeeded(placeContentPackage(layout(), check, choices, out)));
    return out;
}

// The message placing `check` with `choices` fails with; empty if it doesn't.
std::string refusal(const ContentLayoutCheck &check, const std::vector<ContentLayoutChoice> &choices) {
    Placed out{{"kept", "kept"}};
    const Error e = placeContentPackage(layout(), check, choices, out);
    CHECK(!e || (out == Placed{{"kept", "kept"}}));
    return e ? e.message : "";
}

void testAsIs(const std::filesystem::path &) {
    auto check =
        checkContentLayout(layout(), {"GameData/CarModel/Amd7/car.viv", "FeData/art/x.qfs", "readme.txt", "notes.ini"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs && !check.alternatives && check.reasons.empty());
    CHECK((check.groups == std::vector<ContentLayoutGroup>{
                               {"", -1, "", {"GameData/CarModel/Amd7/car.viv", "FeData/art/x.qfs", "notes.ini"}}}));
    CHECK((check.readmes == Names{"readme.txt"}));
    CHECK((place(check) == Placed{{"GameData/CarModel/Amd7/car.viv", "GameData/CarModel/Amd7/car.viv"},
                                  {"FeData/art/x.qfs", "FeData/art/x.qfs"},
                                  {"notes.ini", "notes.ini"},
                                  {"readme.txt", "Readme/readme.txt"}}));

    // Under a folder of its own, spelt either way, which goes; readmes in it or above.
    check = checkContentLayout(layout(),
                               {"Files/gamedata/x", "files/FEDATA/y", "Files/notes.ini", "Files/info.htm", "shot.JPG"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs);
    CHECK((check.groups == std::vector<ContentLayoutGroup>{
                               {"Files", -1, "", {"Files/gamedata/x", "files/FEDATA/y", "Files/notes.ini"}}}));
    CHECK((check.readmes == Names{"Files/info.htm", "shot.JPG"}));
    CHECK((place(check) == Placed{{"Files/gamedata/x", "gamedata/x"},
                                  {"files/FEDATA/y", "FEDATA/y"},
                                  {"Files/notes.ini", "notes.ini"},
                                  {"Files/info.htm", "Readme/Files/info.htm"},
                                  {"shot.JPG", "Readme/shot.JPG"}}));
    // A loose file in the folder, spelt otherwise, is in it.
    check = checkContentLayout(layout(), {"Mod/GameData/x", "MOD/notes.ini"});
    CHECK((check.groups == std::vector<ContentLayoutGroup>{{"Mod", -1, "", {"Mod/GameData/x", "MOD/notes.ini"}}}));
    CHECK((place(check) == Placed{{"Mod/GameData/x", "GameData/x"}, {"MOD/notes.ini", "notes.ini"}}));
    // A file named as a game folder isn't one; a readme in a game folder stays there.
    check = checkContentLayout(layout(), {"GameData", "x/GameData/readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kManual);
    check = checkContentLayout(layout(), {"GameData/readme.txt"});
    CHECK((place(check) == Placed{{"GameData/readme.txt", "GameData/readme.txt"}}));
}

void testAlternatives(const std::filesystem::path &) {
    const auto check = checkContentLayout(layout(), {"Option B/GameData/x", "Option A/GameData/x", "Option A/extra.ini",
                                                     "Option A/readme.txt", "Option A/Deeper/FeData/y",
                                                     "Option A/Deeper/z.ini", "readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kChoose && check.alternatives);
    CHECK((check.groups == std::vector<ContentLayoutGroup>{
                               {"Option A", -1, "", {"Option A/GameData/x", "Option A/extra.ini"}},
                               {"Option A/Deeper", -1, "", {"Option A/Deeper/FeData/y", "Option A/Deeper/z.ini"}},
                               {"Option B", -1, "", {"Option B/GameData/x"}},
                           }));
    CHECK((check.readmes == Names{"Option A/readme.txt", "readme.txt"}));
    CHECK(refusal(check, {}) == "Each part of it needs a choice");
    CHECK(refusal(check, {{}, {}, {}}) == "None of it is chosen to go in");
    CHECK(refusal(check, {{true, ""}, {false, ""}, {true, ""}}) == "Only one of the ways to lay it out can be chosen");
    CHECK((place(check, {{false, ""}, {false, ""}, {true, "ignored"}}) ==
           Placed{{"Option B/GameData/x", "GameData/x"},
                  {"Option A/readme.txt", "Readme/Option A/readme.txt"},
                  {"readme.txt", "Readme/readme.txt"}}));
}

void testSlots(const std::filesystem::path &) {
    // A car's folder, named as one of the game's; a readme in it stays.
    auto check = checkContentLayout(
        layout(), {"amd7/car.viv", "amd7/readme.txt", "amd7/sub/x.fsh", "readme.txt", "viper/CAR.VIV"});
    CHECK(check.verdict == ContentLayoutVerdict::kChoose && !check.alternatives);
    CHECK((check.groups == std::vector<ContentLayoutGroup>{
                               {"amd7", 0, "Amd7", {"amd7/car.viv", "amd7/readme.txt", "amd7/sub/x.fsh"}},
                               {"viper", 0, "viper", {"viper/CAR.VIV"}},
                           }));
    CHECK((check.readmes == Names{"readme.txt"}));
    CHECK((place(check, {{true, "corv"}, {true, "Viper"}}) ==
           Placed{{"amd7/car.viv", "GameData/CarModel/Corv/car.viv"},
                  {"amd7/readme.txt", "GameData/CarModel/Corv/readme.txt"},
                  {"amd7/sub/x.fsh", "GameData/CarModel/Corv/sub/x.fsh"},
                  {"viper/CAR.VIV", "GameData/CarModel/Viper/CAR.VIV"},
                  {"readme.txt", "Readme/readme.txt"}}));
    // One left out.
    CHECK((place(check, {{false, ""}, {true, "Viper"}}) ==
           Placed{{"viper/CAR.VIV", "GameData/CarModel/Viper/CAR.VIV"}, {"readme.txt", "Readme/readme.txt"}}));
    CHECK(refusal(check, {{true, "Viper"}, {true, "VIPER"}}) == "Two cars can't both be VIPER");
    CHECK(refusal(check, {{true, "Viper"}, {true, ""}}) == "Each car taken needs a name");
    CHECK(refusal(check, {{true, "Viper"}, {true, "traffic"}}) ==
          "\"traffic\" can't be a car: use up to 32 letters, digits, - and _");
    CHECK(refusal(check, {{true, "a b"}, {false, ""}}) ==
          "\"a b\" can't be a car: use up to 32 letters, digits, - and _");
    CHECK(refusal(check, {{true, std::string(33, 'a')}, {false, ""}}) ==
          "\"" + std::string(33, 'a') + "\" can't be a car: use up to 32 letters, digits, - and _");
    CHECK(refusal(check, {{true, "x.y"}, {false, ""}}) ==
          "\"x.y\" can't be a car: use up to 32 letters, digits, - and _");
    CHECK(refusal(check, {{true, std::string(32, 'a')}, {true, "A-z_09"}}).empty());

    // A car at the package's top has no name of its own; its readme isn't the car's.
    check = checkContentLayout(layout(), {"car.viv", "car.fsh", "readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kChoose && !check.alternatives);
    CHECK((check.groups == std::vector<ContentLayoutGroup>{{"", 0, "", {"car.viv", "car.fsh"}}}));
    CHECK((check.readmes == Names{"readme.txt"}));
    CHECK((place(check, {{true, "Mine"}}) == Placed{{"car.viv", "GameData/CarModel/Mine/car.viv"},
                                                    {"car.fsh", "GameData/CarModel/Mine/car.fsh"},
                                                    {"readme.txt", "Readme/readme.txt"}}));
    // A folder named as what isn't a car isn't offered as its name.
    check = checkContentLayout(layout(), {"Traffic/car.viv", "a b/car.viv"});
    CHECK(check.groups.size() == 2 && check.groups[0].named.empty() && check.groups[1].named.empty());

    // A track replaces one of the game's, never a new one.
    check = checkContentLayout(layout(), {"Pack/TRK003/tr03.frd", "Pack/mine/tr.frd", "Pack/mine/sky.fsh"});
    CHECK((check.groups == std::vector<ContentLayoutGroup>{
                               {"Pack/mine", 1, "", {"Pack/mine/tr.frd", "Pack/mine/sky.fsh"}},
                               {"Pack/TRK003", 1, "trk003", {"Pack/TRK003/tr03.frd"}},
                           }));
    CHECK(refusal(check, {{true, "trk009"}, {false, ""}}) ==
          "\"trk009\" isn't one of the game's tracks, which only these can replace");
    CHECK((place(check, {{true, "TRK000"}, {true, "trk003"}}) ==
           Placed{{"Pack/mine/tr.frd", "GameData/Tracks/trk000/tr.frd"},
                  {"Pack/mine/sky.fsh", "GameData/Tracks/trk000/sky.fsh"},
                  {"Pack/TRK003/tr03.frd", "GameData/Tracks/trk003/tr03.frd"}}));
    CHECK(refusal(check, {{true, "trk003"}, {true, "TRK003"}}) == "Two tracks can't both be trk003");

    // A car in a car's folder is a car of its own.
    check = checkContentLayout(layout(), {"A/car.viv", "A/B/car.viv", "A/B/x"});
    CHECK((check.groups ==
           std::vector<ContentLayoutGroup>{{"A", 0, "A", {"A/car.viv"}}, {"A/B", 0, "B", {"A/B/car.viv", "A/B/x"}}}));
}

void testManual(const std::filesystem::path &) {
    const auto manual = [](const Names &names) {
        const auto check = checkContentLayout(layout(), names);
        CHECK(check.verdict == ContentLayoutVerdict::kManual && check.groups.empty() && check.readmes.empty() &&
              !check.alternatives);
        return check.reasons;
    };
    CHECK((manual({}) == Names{"It has no files."}));
    CHECK((manual({"GameData/x", "setup.EXE", "a.dll", "b.com", "c.bat", "d.scr"}) ==
           Names{"It has programs in it (setup.EXE, a.dll, b.com and 2 more). Reluva never runs a mod's programs, so "
                 "what they would do to the game isn't done."}));
    for (const char *program : {"x.cmd", "x.pif", "x.msi", "x.vxd", "x.drv", "x.sys", "x.ocx", "x.cpl"})
        CHECK(manual({"GameData/x", program}).size() == 1);
    CHECK((manual({"GameData/x", "cars.zip", "GameData/y.exe"}) ==
           Names{"It has programs in it (GameData/y.exe). Reluva never runs a mod's programs, so what they would do "
                 "to the game isn't done.",
                 "It has other packages in it (cars.zip), whose files aren't where the game can read them until "
                 "they're unpacked."}));
    for (const char *package :
         {"x.rar", "x.7z", "x.cab", "x.arj", "x.lzh", "x.lha", "x.ace", "x.gz", "x.tgz", "x.bz2", "x.xz", "x.tar"})
        CHECK(manual({"GameData/x", package}).size() == 1);
    // Data with an extension like a program's isn't one.
    CHECK(checkContentLayout(layout(), {"GameData/speedsf.bin", "GameData/exe"}).verdict ==
          ContentLayoutVerdict::kAsIs);
    CHECK((manual({"foo/bar.dat", "readme.txt"}) ==
           Names{"None of its files is in Racer's folders (GameData, FeData), and none of them is a car (a folder "
                 "with car.viv) or a track (a folder with *.frd)."}));
    CHECK((manual({"Mod/GameData/x", "Extras/tool.ini", "Extras/readme.txt"}) ==
           Names{"Where some of its files go can't be told (Extras/tool.ini)."}));
    // A folder whose name begins as another's isn't in it.
    CHECK((manual({"Mod/GameData/x", "Modded/tool.ini"}) ==
           Names{"Where some of its files go can't be told (Modded/tool.ini)."}));
    CHECK((manual({"Viper/car.viv", "Vipers/x.dat"}) ==
           Names{"Where some of its files go can't be told (Vipers/x.dat)."}));
    CHECK((manual({"Amd7/car.viv", "a", "b", "c", "d"}) ==
           Names{"Where some of its files go can't be told (a, b, c and 1 more)."}));
    CHECK((manual({"x/car.viv", "X/t.frd", "x/u.frd"}) == Names{"X is both a car and a track."}));
    CHECK((manual({"t.frd", "car.viv"}) == Names{"Its top is both a track and a car."}));

    ContentLayout bare = layout();
    bare.slots.clear();
    bare.folders = {"Data"};
    const auto check = checkContentLayout(bare, {"x"});
    CHECK((check.reasons == Names{"None of its files is in Racer's folders (Data)."}));
    CHECK(refusal(check, {}) == "It can't be installed automatically. None of its files is in Racer's folders "
                                "(Data).");
}

// A game whose own files are archives at its top, as Midtown Madness 2's.
void testTopFiles(const std::filesystem::path &) {
    ContentLayout top;
    top.game = "City";
    top.folders = {"tune", "geometry"};
    top.files = {"*.ar"};
    const auto placed = [&](const ContentLayoutCheck &check) {
        Placed out;
        CHECK(succeeded(placeContentPackage(top, check, {}, out)));
        return out;
    };
    auto check = checkContentLayout(top, {"vpcar.AR", "tune/vpcar.info", "readme.txt"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs);
    CHECK((check.groups == std::vector<ContentLayoutGroup>{{"", -1, "", {"vpcar.AR", "tune/vpcar.info"}}}));
    CHECK((placed(check) == Placed{{"vpcar.AR", "vpcar.AR"},
                                   {"tune/vpcar.info", "tune/vpcar.info"},
                                   {"readme.txt", "Readme/readme.txt"}}));

    // From a folder of its own, which goes, with what's beside it.
    check = checkContentLayout(top, {"MyCar/vpcar.ar", "MyCar/notes.ini"});
    CHECK(check.verdict == ContentLayoutVerdict::kAsIs);
    CHECK((placed(check) == Placed{{"MyCar/vpcar.ar", "vpcar.ar"}, {"MyCar/notes.ini", "notes.ini"}}));
    // One in a game folder stays there.
    check = checkContentLayout(top, {"Pack/tune/x.ar"});
    CHECK((placed(check) == Placed{{"Pack/tune/x.ar", "tune/x.ar"}}));
    // Archives in two folders are two ways to lay it out.
    check = checkContentLayout(top, {"A/x.ar", "B/y.ar"});
    CHECK(check.verdict == ContentLayoutVerdict::kChoose && check.alternatives && check.groups.size() == 2);

    check = checkContentLayout(top, {"foo/bar.dat", "car.ar2"});
    CHECK((check.reasons == Names{"None of its files is in City's folders (tune, geometry) or one of its own at its "
                                  "top (*.ar)."}));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_layout", {
                                                                          {"as is", testAsIs},
                                                                          {"alternatives", testAlternatives},
                                                                          {"slots", testSlots},
                                                                          {"manual", testManual},
                                                                          {"top files", testTopFiles},
                                                                      });
