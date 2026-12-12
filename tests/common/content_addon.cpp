// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_addon.h"

#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;
using reluva::test::ContentFixture;
using reluva::test::succeeded;
using reluva::test::writeFile;

namespace {

std::string fileText(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::vector<std::string> folders(const std::filesystem::path &store) {
    std::vector<std::string> names;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(store, ec), end; !ec && it != end; it.increment(ec))
        names.push_back(it->path().filename().string());
    std::sort(names.begin(), names.end());
    return names;
}

void testTake(const std::filesystem::path &tmp) {
    const auto game = tmp / "game";
    const auto store = tmp / "store";
    writeFile(game / "Ferrari F50.ar", "car");
    writeFile(game / "readme.txt", "how to drive it");
    const ContentAddOn addOn{"Ferrari F50.ar", {game / "Ferrari F50.ar", game / "readme.txt"}};
    CHECK(findContentAddOn(store, addOn).empty());

    std::filesystem::path folder;
    CHECK(succeeded(takeContentAddOn(store, addOn, folder)));
    CHECK(folder == store / "ferrari-f50.ar");
    CHECK(fileText(folder / "Ferrari F50.ar") == "car" && fileText(folder / "readme.txt") == "how to drive it");
    CHECK(fileText(folder / "reluva.mod.ini") == "[mod]\nschema=1\nname=Ferrari F50.ar\n");
    CHECK(fileText(game / "Ferrari F50.ar") == "car" && fileText(game / "readme.txt") == "how to drive it");
    CHECK(findContentAddOn(store, addOn) == folder);

    // Taken again, the copy there is used.
    std::filesystem::path again;
    CHECK(succeeded(takeContentAddOn(store, addOn, again)) && again == folder);
    CHECK(folders(store) == std::vector<std::string>{"ferrari-f50.ar"});

    // Changed, it's another add-on: a copy beside the first.
    writeFile(game / "Ferrari F50.ar", "faster car");
    CHECK(findContentAddOn(store, addOn).empty());
    CHECK(succeeded(takeContentAddOn(store, addOn, again)) && again == store / "ferrari-f50.ar-2");
    CHECK(fileText(again / "Ferrari F50.ar") == "faster car");
    CHECK(fileText(folder / "Ferrari F50.ar") == "car");

    // A folder holding more, or fewer, files isn't a copy of it.
    const ContentAddOn one{"Ferrari F50.ar", {game / "Ferrari F50.ar"}};
    CHECK(findContentAddOn(store, one).empty());
    writeFile(game / "extra", "more");
    const ContentAddOn three{"Ferrari F50.ar", {game / "Ferrari F50.ar", game / "readme.txt", game / "extra"}};
    CHECK(findContentAddOn(store, three).empty());
    writeFile(again / "extra", "more");
    CHECK(findContentAddOn(store, addOn).empty());
    // A staging folder is never a copy, even one holding its files.
    std::filesystem::remove(again / "extra");
    std::filesystem::rename(again, store / ".rms-stage-left");
    CHECK(findContentAddOn(store, addOn).empty());
}

void testRefused(const std::filesystem::path &tmp) {
    const auto game = tmp / "game";
    const auto store = tmp / "store";
    writeFile(game / "car.ar", "car");
    writeFile(game / "other" / "CAR.AR", "car");
    writeFile(game / "reluva.mod.ini", "[mod]\nschema=1\n");
    std::filesystem::path folder;
    CHECK(takeContentAddOn(store, {"", {game / "car.ar"}}, folder));
    CHECK(takeContentAddOn(store, {"car\nname=other", {game / "car.ar"}}, folder));
    CHECK(takeContentAddOn(store, {"car.ar", {}}, folder));
    CHECK(takeContentAddOn(store, {"car.ar", {game / "car.ar", game / "missing.ar"}}, folder));
    CHECK(takeContentAddOn(store, {"car.ar", {game / "car.ar", game / "other" / "CAR.AR"}}, folder));
    CHECK(takeContentAddOn(store, {"car.ar", {game / "reluva.mod.ini"}}, folder));
    CHECK(findContentAddOn(store, {"car.ar", {game / "missing.ar"}}).empty());
    // Nothing is left behind, not even a staging folder.
    CHECK(folders(store).empty());
}

void testFolderNames(const std::filesystem::path &tmp) {
    const auto store = tmp / "store";
    writeFile(tmp / ".Hidden.ar", "a");
    writeFile(tmp / "! !RV6_Dev.ar", "b");
    std::filesystem::path folder;
    CHECK(succeeded(takeContentAddOn(store, {".Hidden.ar", {tmp / ".Hidden.ar"}}, folder)));
    CHECK(folder.filename() == "add-on-hidden.ar");
    CHECK(succeeded(takeContentAddOn(store, {"! !RV6_Dev.ar", {tmp / "! !RV6_Dev.ar"}}, folder)));
    CHECK(folder.filename() == "add-on---rv6_dev.ar");
}

void testManager(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    std::string other;
    CHECK(succeeded(fixture.manager.createProfile("Other", other)));
    writeFile(fixture.game / "a.ar", "first");
    writeFile(fixture.game / "b.ar", "second");
    const std::vector<ContentAddOn> found = {{"a.ar", {fixture.game / "a.ar"}}, {"b.ar", {fixture.game / "b.ar"}}};
    CHECK(fixture.manager.untakenAddOns(found) == found);
    // A copy that isn't a registered mod is untaken, and used when taken.
    std::filesystem::path copy;
    CHECK(succeeded(takeContentAddOn(fixture.manager.addOnStore(), found[1], copy)));
    CHECK(fixture.manager.untakenAddOns(found) == found);

    CHECK(succeeded(fixture.manager.takeAddOns(found)));
    CHECK(fixture.manager.untakenAddOns(found).empty());
    const auto store = fixture.manager.addOnStore();
    CHECK(!store.empty() && store.parent_path() == fixture.data / "rms" / "addons");
    CHECK(folders(store) == (std::vector<std::string>{"a.ar", "b.ar"}));
    const auto idOf = [&](const std::string &name) {
        for (const auto &mod : fixture.manager.mods())
            if (std::error_code ec; std::filesystem::equivalent(mod.record.folder, store / name, ec))
                return mod.record.id;
        return std::string();
    };
    const std::string a = idOf("a.ar");
    const std::string b = idOf("b.ar");
    CHECK(!a.empty() && !b.empty());
    // Under the mods each profile had, in the order the game read them.
    const auto enabled = [&](const std::string &id) { return fixture.manager.findProfile(id)->choices.enabledMods; };
    CHECK(enabled(fixture.profile) == (std::vector<std::string>{a, b, fixture.alpha, fixture.beta}));
    CHECK(enabled(other) == (std::vector<std::string>{a, b}));

    // Taken again, nothing new, and a profile's own order stands.
    CHECK(succeeded(fixture.manager.move(other, a, 1)));
    CHECK(succeeded(fixture.manager.takeAddOns(found)));
    CHECK(folders(store) == (std::vector<std::string>{"a.ar", "b.ar"}));
    CHECK(enabled(other) == (std::vector<std::string>{b, a}));
    CHECK(enabled(fixture.profile) == (std::vector<std::string>{a, b, fixture.alpha, fixture.beta}));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_addon", {
                                                                         {"take", testTake},
                                                                         {"refused", testRefused},
                                                                         {"folder names", testFolderNames},
                                                                         {"manager", testManager},
                                                                     });
