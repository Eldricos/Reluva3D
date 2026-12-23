// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo's unit tests: an animation's parts played over time, on
// animations built here.
//
//   reluva-tests scoobydoo.unit.animation

#include "engines/scoobydoo/game/animation_player.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::scoobydoo;

namespace {

namespace stdfs = std::filesystem;

AnimationFrame frame(uint16_t mark, uint16_t duration, int picture = -1, std::vector<AnimationEvent> events = {}) {
    AnimationFrame f;
    f.mark = mark;
    f.duration = duration;
    if (picture >= 0)
        f.layers.push_back({0, true, 0, 0, true, {uint16_t(picture), 10000}});
    f.events = std::move(events);
    return f;
}

// Like a character's: part 1 shows 10 and 11, then empties its layer;
// part 2 loops on 20 and 21; part 3 waits on 30 until let go.
ScriptAnimation character() {
    ScriptAnimation a;
    a.name = "Test_A";
    a.layers = 1;
    a.frames = {frame(1, 100, 10),
                frame(0, 100, 11),
                frame(0, 50),
                frame(2, 100, 20),
                frame(0, 100, 21, {{11, 2, 0}}),
                frame(0, 100, 22),
                frame(3, kAnimationHold, 30),
                frame(0, 100, 31),
                frame(kAnimationEnd, 100)};
    a.frames[2].layers.push_back({0, false, 0, 0, false, {}});
    return a;
}

uint16_t shownPicture(const AnimationPlayer &p) {
    const std::vector<ShownLayer> shown = p.shown();
    return shown.size() == 1 ? shown[0].picture.index : 0;
}

void testPart(const stdfs::path &) {
    const ScriptAnimation a = character();
    AnimationPlayer p(a);
    CHECK(p.finished());
    CHECK(!p.play(1) && !p.finished() && shownPicture(p) == 10);
    p.advance(99);
    CHECK(shownPicture(p) == 10 && p.frame() == 0);
    p.advance(1);
    CHECK(shownPicture(p) == 11);
    // On to the emptied frame, then the next part's first: the end.
    p.advance(149);
    CHECK(p.shown().empty() && !p.finished());
    p.advance(1);
    CHECK(p.finished() && p.frame() == 2 && p.shown().empty());
    CHECK(p.play(9));
}

void testLoop(const stdfs::path &) {
    const ScriptAnimation a = character();
    AnimationPlayer p(a);
    CHECK(!p.play(2));
    // 20, 21, then back to 20 by frame 4's event: 22 is never shown.
    for (int round = 0; round < 50; ++round) {
        CHECK(shownPicture(p) == 20);
        p.advance(100);
        CHECK(shownPicture(p) == 21);
        p.advance(100);
    }
    CHECK(!p.finished() && p.mark() == 2);
    // A long step goes round the loop in one.
    p.advance(1000 * 1000 + 100);
    CHECK(shownPicture(p) == 21);
}

void testHold(const stdfs::path &) {
    const ScriptAnimation a = character();
    AnimationPlayer p(a);
    CHECK(!p.play(3) && p.held());
    p.advance(100000);
    CHECK(p.held() && shownPicture(p) == 30);
    p.release();
    p.advance(0);
    CHECK(!p.held() && shownPicture(p) == 31);
    p.advance(100);
    CHECK(p.finished());
}

void testFirstFrame(const stdfs::path &) {
    const ScriptAnimation a = character();
    AnimationPlayer p(a);
    // Mark 0 is the first frame; from there the next part's mark ends it.
    CHECK(!p.play(0) && shownPicture(p) == 10);
    p.advance(250);
    CHECK(p.finished());
    ScriptAnimation empty;
    AnimationPlayer none(empty);
    CHECK(none.play(0) && none.finished());
}

} // namespace

static const reluva::test::Suite kSuite("scoobydoo.unit.animation",
                                        {
                                            {"part", [](const stdfs::path &tmp) { testPart(tmp); }},
                                            {"loop", [](const stdfs::path &tmp) { testLoop(tmp); }},
                                            {"hold", [](const stdfs::path &tmp) { testHold(tmp); }},
                                            {"first frame", [](const stdfs::path &tmp) { testFirstFrame(tmp); }},
                                        });
