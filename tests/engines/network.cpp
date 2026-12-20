// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What each engine's network play compares (P8.4b): the fingerprint of
// what it plays, and *same files* read with the values of the engine's
// own option, as the launcher writes and shows them.
//
//   reluva-tests engines.unit.network

#include "engines/content_network.h"
#include "engines/registry.h"

#include "tests/support/content_fixture.h"

#include <optional>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

// The engine's same_files option, as the launcher finds it: the game's, else the engine's.
std::optional<GameOption> sameFilesOf(const MetaEngine &meta, const std::string &gameId) {
    for (const GameOption &o : meta.options(gameId, {}))
        if (o.key == kSameFilesOption)
            return o;
    for (const GameOption &o : meta.engineOptions())
        if (o.key == kSameFilesOption)
            return o;
    return std::nullopt;
}

// Each game with network play compares files, off until set: on with the
// value its own option is set to, off with its off.
void testSameFiles(const std::filesystem::path &) {
    struct Game {
        const char *engine;
        const char *game;
        bool checkbox; // MM2's and Clue's; the others' are lists
    };
    for (const Game &g : std::vector<Game>{{"age", "mm2", true},
                                           {"nfs", "nfs3", false},
                                           {"nfs", "nfs2se", false},
                                           {"sith", "jk", false},
                                           {"sith", "mots", false},
                                           {"clue", "clue", true},
                                           {"clue", "clue-uk", true}}) {
        const MetaEngine *meta = findEngine(g.engine);
        // An engine left out of this build.
        if (!meta)
            continue;
        const auto option = sameFilesOf(*meta, g.game);
        CHECK(option.has_value());
        if (!option)
            continue;
        CHECK(option->choices.empty() == g.checkbox);
        const std::string on = g.checkbox ? "1" : "on";
        const std::string off = g.checkbox ? "0" : "off";
        if (!g.checkbox) {
            CHECK(option->choices.size() == 2);
            CHECK(option->choices.size() == 2 && option->choices[0].first == off && option->choices[1].first == on);
        } else {
            CHECK(!option->defaultOn);
        }
        GameTarget target;
        target.engineId = g.engine;
        target.gameId = g.game;
        CHECK(!contentNetwork(target, *option).sameFilesOnly);
        target.settings[kSameFilesOption] = on;
        CHECK(contentNetwork(target, *option).sameFilesOnly);
        target.settings[kSameFilesOption] = off;
        CHECK(!contentNetwork(target, *option).sameFilesOnly);
        // The other kind's value is not this one's.
        target.settings[kSameFilesOption] = g.checkbox ? "off" : "1";
        CHECK(contentNetwork(target, *option).sameFilesOnly == g.checkbox);
    }
}

// As the launcher shows them: a checkbox on unless "0", its default unset;
// a list only at "on", its first choice unset.
void testOptionOn(const std::filesystem::path &) {
    GameOption box{"x", "X", "", true, {}};
    CHECK(optionOn({}, box) && optionOn({{"x", "1"}}, box) && optionOn({{"x", "yes"}}, box));
    CHECK(!optionOn({{"x", "0"}}, box));
    box.defaultOn = false;
    CHECK(!optionOn({}, box) && !optionOn({{"y", "1"}}, box));
    GameOption list{"x", "X", "", false, {{"on", "On"}, {"off", "Off"}}};
    CHECK(optionOn({}, list) && !optionOn({{"x", "off"}}, list) && !optionOn({{"x", "1"}}, list));
    list.choices = {{"off", "Off"}, {"on", "On"}};
    CHECK(!optionOn({}, list) && optionOn({{"x", "on"}}, list));
}

// The fingerprint handed over: the profile's, or the release's without
// one; the same as the target's own after the target is gone.
void testFingerprint(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    const GameOption option{kSameFilesOption, "", "", false, {}};
    std::optional<GameTarget> target(std::in_place);
    target->engineId = "age";
    target->gameId = "mm2";
    target->path = fixture.game;
    ContentFingerprint release;
    CHECK(succeeded(fingerprintGameContent("age", "mm2", {}, {}, release)));
    CHECK(targetFingerprint(*target) == release.digest && release.digest.size() == 64);
    target->content = fixture.start();
    CHECK(target->content != nullptr);
    if (!target->content)
        return;
    ContentFingerprint profile;
    CHECK(succeeded(fingerprintContentSession(*target->content, profile)));
    CHECK(targetFingerprint(*target) == profile.digest && profile.digest != release.digest);
    const ContentNetwork network = contentNetwork(*target, option);
    target.reset();
    CHECK(network.fingerprint && network.fingerprint() == profile.digest);
}

} // namespace

static const reluva::test::Suite kSuite("engines.unit.network", {
                                                                    {"same files", testSameFiles},
                                                                    {"option on", testOptionOn},
                                                                    {"fingerprint", testFingerprint},
                                                                });
