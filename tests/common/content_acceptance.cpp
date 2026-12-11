// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The adapter obligation checks (tests/support/content_acceptance.h): each
// must find what it is for, or an engine passing them proves nothing; then
// the shared launch path itself held to them.

#include "common/content_search.h"

#include "tests/support/content_acceptance.h"
#include "tests/support/content_fixture.h"

using namespace reluva;
using namespace reluva::test;

namespace {

// Lists a name it doesn't have: what an incoherent adapter would give.
class ListsMissing : public Archive {
public:
    std::vector<std::string> list() const override { return {"ghost.txt"}; }
    bool has(std::string_view) const override { return false; }
    Error read(std::string_view name, std::vector<uint8_t> &) const override {
        return Error::fail("Not found: " + std::string(name));
    }
    std::string describe() const override { return "ghost"; }
};

std::unique_ptr<Archive> folder(const std::filesystem::path &dir) {
    auto archive = std::make_unique<DirectoryArchive>();
    CHECK(!archive->open(dir));
    return archive;
}

// The number of problems a check reports, without failing the case.
size_t count(const std::vector<std::string> &problems) {
    return problems.size();
}

void testSnapshots(const std::filesystem::path &tmp) {
    writeFile(tmp / "source" / "kept", "same");
    writeFile(tmp / "source" / "changed", "before");
    writeFile(tmp / "source" / "removed", "gone");
    const auto before = snapshotFiles({tmp / "source", tmp / "saves"});
    CHECK(before.size() == 3);
    CHECK(count(checkUnchanged(before, snapshotFiles({tmp / "source", tmp / "saves"}))) == 0);
    writeFile(tmp / "source" / "changed", "after");
    std::filesystem::remove(tmp / "source" / "removed");
    writeFile(tmp / "source" / "added", "new");
    writeFile(tmp / "saves" / "game.sav", "saved");
    const auto after = snapshotFiles({tmp / "source", tmp / "saves"});
    CHECK(count(checkUnchanged(before, after)) == 4);
    CHECK(count(checkChangesWithin(before, after, {tmp / "saves"})) == 3);
    CHECK(count(checkChangesWithin(before, after, {tmp / "saves", tmp / "source"})) == 0);
    // A folder whose name starts like a writable one isn't inside it.
    CHECK(count(checkChangesWithin(before, after, {tmp / "sav"})) == 4);
}

void testFileChecks(const std::filesystem::path &tmp) {
    writeFile(tmp / "a" / "one.txt", "one");
    writeFile(tmp / "a" / "two.txt", "two");
    writeFile(tmp / "b" / "one.txt", "ONE");
    writeFile(tmp / "b" / "three.txt", "three");
    SearchSet first;
    first.add(folder(tmp / "a"), 0);
    SearchSet same;
    same.add(folder(tmp / "a"), 5);
    CHECK(count(checkSameFiles(first, same)) == 0);
    SearchSet other;
    other.add(folder(tmp / "a"), 0);
    other.add(folder(tmp / "b"), 1);
    // one.txt's bytes, and three.txt extra.
    CHECK(count(checkSameFiles(first, other)) == 2);
    CHECK(count(checkSameFiles(other, first)) == 2);

    CHECK(count(checkCoherentEnumeration(other)) == 0);
    other.add(std::make_unique<ListsMissing>(), 2);
    CHECK(count(checkCoherentEnumeration(other)) == 1);

    writeFile(tmp / "c" / "maps" / "marked.bsp", "nothing");
    writeFile(tmp / "c" / "inside.txt", "has MARKED-42 in it");
    SearchSet marked;
    marked.add(folder(tmp / "a"), 0);
    CHECK(count(checkMarkerAbsent(marked, "marked")) == 0);
    marked.add(folder(tmp / "c"), 1);
    CHECK(count(checkMarkerAbsent(marked, "MARKED")) == 2);
}

void testCodeOrigins(const std::filesystem::path &tmp) {
    writeFile(tmp / "game" / "vm" / "game.qvm", "trusted");
    writeFile(tmp / "mod" / "vm" / "ui.qvm", "mod code");
    writeFile(tmp / "mod" / "art.tga", "art");
    const auto isCode = [](const std::string &name) { return name.rfind("vm/", 0) == 0; };
    SearchSet set;
    set.add(folder(tmp / "game"), 0);
    CHECK(count(checkCodeOrigins(set, isCode, {tmp / "game"})) == 0);
    set.add(folder(tmp / "mod"), 1);
    CHECK(count(checkCodeOrigins(set, isCode, {tmp / "game"})) == 1);
    // A folder whose name starts like a trusted one isn't trusted.
    CHECK(count(checkCodeOrigins(set, isCode, {tmp / "ga"})) == 2);

    // Hidden, the mod's code can't be reached by any path; the rest can.
    SearchSet hidden;
    hidden.add(folder(tmp / "game"), 0);
    auto mod = hideContentNames(folder(tmp / "mod"), [](std::string_view name) { return name.rfind("vm/", 0) == 0; });
    std::vector<uint8_t> bytes;
    CHECK(!mod->has("VM/UI.QVM") && mod->read("vm/ui.qvm", bytes) && mod->readRange("vm/ui.qvm", 0, 1, 1, bytes));
    std::unique_ptr<ContentReader> reader;
    CHECK(mod->openReader("vm/ui.qvm", {16, 16}, reader) && !reader);
    CHECK(mod->has("art.tga") && !mod->read("art.tga", bytes));
    CHECK(mod->describe() == folder(tmp / "mod")->describe());
    hidden.add(std::move(mod), 1);
    CHECK(count(checkCodeOrigins(hidden, isCode, {tmp / "game"})) == 0);
    CHECK((hidden.list() == std::vector<std::string>{"art.tga", "vm/game.qvm"}));
    CHECK(count(checkCoherentEnumeration(hidden)) == 0);
}

// The shared path itself, with the default loose opener: a profile's
// overlays over the base game, nothing else.
void testSharedPath(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    writeFile(fixture.mods / "unused" / "marker-unused.txt", "MARKER");
    writeFile(fixture.mods / "Story" / "story.txt", "MARKER");
    const auto sources = snapshotFiles({fixture.game, fixture.mods});

    // An empty profile gives what no profile gives.
    std::string empty;
    CHECK(succeeded(fixture.manager.createProfile("Empty", empty)));
    CHECK(succeeded(fixture.manager.select(empty)));
    SearchSet vanilla;
    fixture.base(vanilla);
    SearchSet none;
    fixture.base(none);
    if (const auto session = fixture.start())
        CHECK(succeeded(mountContentSession(*session, none, 100, 10)));
    else
        fail("no session for an empty profile");
    expectNone(checkSameFiles(vanilla, none), "same as without RMS");

    CHECK(succeeded(fixture.manager.select(fixture.profile)));
    const auto session = fixture.start();
    if (!session)
        return;
    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountContentSession(*session, set, 100, 10)));
    expectNone(checkCoherentEnumeration(set), "coherent enumeration");
    expectNone(checkMarkerAbsent(set, "MARKER"), "disabled content absent");
    expectNone(checkUnchanged(sources, snapshotFiles({fixture.game, fixture.mods})), "sources unchanged");
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_acceptance", {
                                                                              {"snapshots", testSnapshots},
                                                                              {"file checks", testFileChecks},
                                                                              {"code origins", testCodeOrigins},
                                                                              {"shared path", testSharedPath},
                                                                          });
