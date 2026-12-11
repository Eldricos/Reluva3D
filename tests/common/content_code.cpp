// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_code.h"
#include "common/sha256.h"

#include "tests/support/content_fixture.h"

using namespace reluva;
using namespace reluva::test;

namespace {

bool isCode(std::string_view name) {
    return name.starts_with("vm/");
}

/** The fixture with a versioned mod "Coded" enabled on top, its code vm/game.qvm. */
struct CodeFixture : ContentFixture {
    std::string coded;

    explicit CodeFixture(const std::filesystem::path &tmp) : ContentFixture(tmp) {
        writeFile(mods / "coded" / "reluva.mod.ini", "[mod]\nschema=1\nname=Coded\nversion=1.2\n");
        writeFile(mods / "coded" / "vm" / "game.qvm", "approved code");
        writeFile(mods / "coded" / "maps" / "coded.map", "coded");
        CHECK(succeeded(manager.addModFolder(mods / "coded", coded)));
        CHECK(succeeded(manager.setEnabled(profile, coded, true)));
    }

    std::shared_ptr<const ContentSession> startWithCode() {
        return start({true, true}, {std::string(kContentCodeCapability)});
    }
};

/** The archive of `localId`'s layer in `session`, gated as an engine mounts it. */
std::unique_ptr<Archive> gated(const ContentSession &session, const std::string &localId) {
    for (const auto &layer : contentSearchLayers(session)) {
        if (!layer.mod || layer.mod->id != localId)
            continue;
        std::vector<ContentLayerArchive> archives;
        CHECK(succeeded(openLooseContentLayer(layer, archives)));
        if (archives.size() != 1)
            return nullptr;
        return gateContentCode(std::move(archives[0].archive), session, contentCodeContainer(layer, archives[0].rank),
                               isCode);
    }
    return nullptr;
}

std::string text(const std::vector<uint8_t> &bytes) {
    return {bytes.begin(), bytes.end()};
}

void testReview(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    const auto session = fixture.startWithCode();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentCode(*session, openLooseContentLayer, isCode, review)));
    CHECK(review.refused().empty());
    CHECK(review.items().size() == 1);
    if (review.items().size() == 1) {
        const auto &item = review.items()[0];
        CHECK(item.localId == fixture.coded && item.mod == "Coded" && item.version == "1.2" &&
              item.name == "vm/game.qvm" && item.size == 13 && item.digest.size() == 64);
    }
    CHECK(!session->hasApprovedCode());
}

void testUnapprovedHidden(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    const auto session = fixture.startWithCode();
    if (!session)
        return;
    const auto archive = gated(*session, fixture.coded);
    CHECK(archive != nullptr);
    if (!archive)
        return;
    std::vector<uint8_t> bytes;
    CHECK(!archive->has("vm/game.qvm") && archive->read("vm/game.qvm", bytes));
    CHECK(archive->readRange("vm/game.qvm", 0, 1, 1, bytes));
    CHECK((archive->list() == std::vector<std::string>{"maps/coded.map"}));
    CHECK(archive->has("maps/coded.map") && !archive->read("maps/coded.map", bytes) && text(bytes) == "coded");
}

void testApproved(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    const auto session = fixture.startWithCode();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentCode(*session, openLooseContentLayer, isCode, review)));
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    CHECK(approved.hasApprovedCode() && !session->hasApprovedCode());
    CHECK(review.items().empty());
    // Read from what was agreed to, whatever the file holds now.
    writeFile(fixture.mods / "coded" / "vm" / "game.qvm", "something else");
    const auto archive = gated(approved, fixture.coded);
    CHECK(archive != nullptr);
    if (!archive)
        return;
    std::vector<uint8_t> bytes;
    CHECK(archive->has("VM/Game.qvm") && !archive->read("vm/game.qvm", bytes) && text(bytes) == "approved code");
    CHECK(!archive->readRange("vm/game.qvm", 9, 4, 4, bytes) && text(bytes) == "code");
    CHECK(archive->readRange("vm/game.qvm", 10, 4, 4, bytes));
    CHECK(archive->readRange("vm/game.qvm", 0, 4, 3, bytes));
    std::unique_ptr<ContentReader> reader;
    CHECK(archive->openReader("vm/game.qvm", {64, 64}, reader) && !reader);
    CHECK((archive->list() == std::vector<std::string>{"maps/coded.map", "vm/game.qvm"}));
    // Only for the session it was approved in.
    const auto other = gated(*session, fixture.coded);
    CHECK(other && !other->has("vm/game.qvm"));
}

void testChangedSinceReview(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    const auto session = fixture.startWithCode();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentCode(*session, openLooseContentLayer, isCode, review)));
    writeFile(fixture.mods / "coded" / "vm" / "game.qvm", "changed code!");
    ContentSession approved;
    CHECK(approveContentCode(review, *session, approved));
    CHECK(!approved.hasApprovedCode());
}

void testRefused(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    // Alpha has no version, so its code can't be told apart from a changed copy.
    writeFile(fixture.mods / "alpha" / "vm" / "alpha.qvm", "alpha code");
    const auto session = fixture.startWithCode();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentCode(*session, openLooseContentLayer, isCode, review)));
    CHECK(review.items().size() == 1 && review.refused().size() == 1);
    if (!review.refused().empty())
        CHECK(review.refused()[0].starts_with("Alpha, vm/alpha.qvm: "));
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    const auto alpha = gated(approved, fixture.alpha);
    CHECK(alpha && !alpha->has("vm/alpha.qvm"));
    const auto coded = gated(approved, fixture.coded);
    CHECK(coded && coded->has("vm/game.qvm"));
}

void testWithoutCapability(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    const auto session = fixture.start();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentCode(*session, openLooseContentLayer, isCode, review)));
    CHECK(review.items().empty() && review.refused().size() == 1);
}

void testNoCode(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto session = fixture.start({true, true}, {std::string(kContentCodeCapability)});
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentCode(*session, openLooseContentLayer, isCode, review)));
    CHECK(review.items().empty() && review.refused().empty());
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    CHECK(!approved.hasApprovedCode());
    // An opener that fails fails the review.
    const auto failing = [](const ContentSearchLayer &, std::vector<ContentLayerArchive> &) {
        return Error::fail("unreadable");
    };
    CHECK(reviewContentCode(*session, failing, isCode, review));
}

// Code from no mod (downloads): read once, and those bytes are what runs.
void testLocalCode(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    const auto session = fixture.startWithCode();
    if (!session)
        return;
    writeFile(tmp / "saves" / "vm" / "ui.qvm", "local code");
    writeFile(tmp / "saves" / "vm" / "empty.qvm", "");
    writeFile(tmp / "saves" / "art.tga", "art");
    DirectoryArchive local;
    CHECK(!local.open(tmp / "saves"));
    ContentCodeReview review;
    CHECK(succeeded(reviewContentCode(*session, openLooseContentLayer, isCode, review)));
    reviewLocalCode(local, "home:saves", "Downloaded", isCode, review);
    CHECK(review.items().size() == 2 && review.refused().size() == 1);
    if (review.items().size() == 2) {
        const auto &item = review.items()[1];
        CHECK(item.mod == "Downloaded" && item.localId.empty() && item.version.empty() && item.name == "vm/ui.qvm" &&
              item.container == "home:saves" && item.size == 10 && item.digest.size() == 64);
        Sha256 hash;
        hash.update("local code", 10);
        CHECK(item.digest == hash.hexDigest());
    }
    if (!review.refused().empty())
        CHECK(review.refused()[0].starts_with("Downloaded, vm/empty.qvm: "));
    writeFile(tmp / "saves" / "vm" / "ui.qvm", "something else");
    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    auto archive = std::make_unique<DirectoryArchive>();
    CHECK(!archive->open(tmp / "saves"));
    const auto gated = gateContentCode(std::move(archive), approved, "home:saves", isCode);
    std::vector<uint8_t> bytes;
    CHECK(!gated->read("vm/ui.qvm", bytes) && text(bytes) == "local code" && !gated->has("vm/empty.qvm"));
    CHECK(gated->has("art.tga"));
    // Only in the container it was reviewed in.
    auto other = std::make_unique<DirectoryArchive>();
    CHECK(!other->open(tmp / "saves"));
    CHECK(!gateContentCode(std::move(other), approved, "home:elsewhere", isCode)->has("vm/ui.qvm"));
    // Local code alone makes a review to approve too.
    ContentCodeReview alone;
    reviewLocalCode(local, "home:saves", "Downloaded", isCode, alone);
    CHECK(alone.items().size() == 1);
    CHECK(succeeded(approveContentCode(alone, *session, approved)) && approved.approvedCode("home:saves", "vm/ui.qvm"));
}

// A wrapper still says what it wraps, for a game that checks its own kind of archive.
void testUnderlying(const std::filesystem::path &tmp) {
    CodeFixture fixture(tmp);
    const auto session = fixture.startWithCode();
    if (!session)
        return;
    auto inner = std::make_unique<DirectoryArchive>();
    CHECK(!inner->open(fixture.mods / "coded"));
    const Archive *raw = inner.get();
    CHECK(&raw->underlying() == raw);
    const auto both = hideContentNames(gateContentCode(std::move(inner), *session, "x", isCode), isCode);
    CHECK(&both->underlying() == raw);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_code",
                                        {
                                            {"review", testReview},
                                            {"unapproved hidden", testUnapprovedHidden},
                                            {"approved", testApproved},
                                            {"changed since review", testChangedSinceReview},
                                            {"refused", testRefused},
                                            {"without capability", testWithoutCapability},
                                            {"no code", testNoCode},
                                            {"local code", testLocalCode},
                                            {"underlying", testUnderlying},
                                        });
