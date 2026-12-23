// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: puzzles done in order and in any order, the
// gauge filling, and the timers and their events.

#include "engines/phoenixvr/formats/script.h"
#include "engines/phoenixvr/game/interpreter.h"
#include "engines/phoenixvr/game/puzzles.h"
#include "engines/phoenixvr/game/timers.h"

#include "tests/support/test.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

Interpreter withVariables(const char *text) {
    Script s;
    const Error err = parseScript(text, s);
    CHECK(!err);
    Interpreter in;
    in.load(s);
    return in;
}

float value(const Interpreter &in, const char *name) {
    return in.variable(name).value_or(-99);
}

void testInOrder() {
    Interpreter in = withVariables("[var]:DONE = 0\n[var]:A = 0\n[var]:B = 0\n[var]:C = 0\n[warp]:a.vr\n");
    Puzzles p;
    p.create("DONE", Puzzles::kInOrder, {"A", "B", "C"});
    CHECK(value(in, "A") == 0); // made, nothing set
    // Out of order: nothing.
    CHECK(p.set(in, "B", 1));
    CHECK(value(in, "B") == 0);
    // The wrong value: nothing.
    CHECK(p.set(in, "A", 2) && value(in, "A") == 0);
    CHECK(p.set(in, "A", 1) && value(in, "A") == 1);
    CHECK(p.set(in, "B", 1) && value(in, "B") == 1 && value(in, "DONE") == 0);
    CHECK(p.set(in, "C", std::nullopt) && value(in, "C") == 1 && value(in, "DONE") == 1);
    // All done: each call counts once more.
    CHECK(p.set(in, "A", 1) && value(in, "DONE") == 2);
    CHECK(!p.set(in, "D", 1));

    // A step set while a later one isn't done waits; done later, the status follows.
    Interpreter j = withVariables("[var]:DONE = 0\n[var]:A = 0\n[var]:B = 0\n[warp]:a.vr\n");
    Puzzles q;
    q.create("DONE", Puzzles::kInOrder, {"A", "B"});
    CHECK(q.setSolution("DONE", {1, 3}) && !q.setSolution("NONE", {1}));
    CHECK(q.set(j, "A", 1) && value(j, "A") == 1 && value(j, "DONE") == 0);
    CHECK(q.set(j, "B", 1) && value(j, "B") == 0);
    CHECK(q.set(j, "B", std::nullopt) && value(j, "B") == 3 && value(j, "DONE") == 1);
    // Made afresh: the same one, its values back to 1.
    q.create("DONE", Puzzles::kInOrder, {"A", "B"});
    CHECK(q.saved().size() == 1 && (q.saved()[0].expected == std::vector<uint32_t>{1, 1}));
}

void testAnyOrder() {
    Interpreter in = withVariables("[var]:DONE = 5\n[var]:A = 0\n[var]:B = 0\n[warp]:a.vr\n");
    Puzzles p;
    p.create("DONE", Puzzles::kAnyOrder, {"A", "B"});
    p.create("OTHER", 7, {"X"});
    CHECK(p.set(in, "B", 1) && value(in, "B") == 1 && value(in, "DONE") == 5);
    CHECK(p.set(in, "A", 4) && value(in, "A") == 4 && value(in, "DONE") == 5);
    // At 1 or over, one more.
    CHECK(p.set(in, "A", 1) && value(in, "DONE") == 6);
    // A mode not known does nothing.
    CHECK(p.set(in, "X", 1) && !in.variable("X"));
    const std::vector<SavedPuzzle> kept = p.saved();
    p.clear();
    CHECK(!p.set(in, "A", 1));
    p.restore(kept);
    CHECK(p.set(in, "A", 1) && value(in, "DONE") == 7);
}

void testGauge() {
    Interpreter in = withVariables("[var]:BOMB = 0.5\n[warp]:a.vr\n");
    Gauge g;
    CHECK(g.step(in, 1, false).empty);
    g.show("BOMB", 8, "dead.vr");
    CHECK(g.shown() && g.event() == Gauge::kShowEvent && g.warp() == "dead.vr");
    // The times since it last moved are added up to 3 before it moves: 1, then 1 + 2 = 3.
    Gauge::Tick t = g.step(in, 1, false);
    CHECK(!t.empty && !t.frame && value(in, "BOMB") == 0.5f);
    t = g.step(in, 1, false);
    CHECK(t.frame && *t.frame == 7 && value(in, "BOMB") == 0.75f);
    // A menu over it: the time isn't counted.
    CHECK(g.step(in, 100, true).empty && value(in, "BOMB") == 0.75f);
    t = g.step(in, 1, false);
    CHECK(t.frame && *t.frame == 8 && !t.full && value(in, "BOMB") == 0.875f);
    t = g.step(in, 5, false);
    CHECK(t.full && *t.frame == 10 && value(in, "BOMB") == 1);
    // Full, it stays so.
    t = g.step(in, 1, false);
    CHECK(!t.full && !t.frame && !t.empty);

    SavedGauge kept = g.saved();
    CHECK(kept.shown && kept.progress == "BOMB" && kept.duration == 8 && kept.slot == 100 && kept.frames == 11);
    g.hide();
    CHECK(g.step(in, 1, false).empty);
    g.restore(kept);
    CHECK(g.shown());
}

void testTimers() {
    Interpreter in = withVariables("[var]:T = 0\n[var]:D = 1\n[var]:U = 1\n[warp]:a.vr\n");
    Timers timers;
    std::vector<int> events;
    const auto record = [&](int n) { events.push_back(n); };
    timers.start(in, Timer{"T", 2, 1, 10, 11});
    timers.start(in, Timer{"D", 1, 0, 20, 21}); // over its target: it goes down
    CHECK(timers.timers()[1].seconds == -1);
    timers.step(in, 0.5f, record);
    CHECK(value(in, "T") == 0.25f && value(in, "D") == 0.5f);
    CHECK((events == std::vector<int>{11, 21}));
    events.clear();
    // D passes 0: put at 0, its frame event and its end run, and T's frame event after.
    timers.step(in, 0.75f, record);
    CHECK(value(in, "D") == 0 && value(in, "T") == 0.625f);
    CHECK((events == std::vector<int>{21, 20, 11}));
    CHECK(timers.timers().size() == 1);
    // At its target already: taken out, its end run first.
    in.setVariable("T", 1);
    events.clear();
    timers.step(in, 0.1f, record);
    CHECK((events == std::vector<int>{10}) && timers.timers().empty());

    // Stop takes out the last one started for the variable, with no event.
    timers.start(in, Timer{"U", 1, 5, 1, 2});
    timers.start(in, Timer{"U", 4, 5, 3, 4});
    timers.stop("U");
    CHECK(timers.timers().size() == 1 && timers.timers()[0].endEvent == 1);
    // An event may start another.
    events.clear();
    timers.step(in, 1, [&](int n) {
        events.push_back(n);
        if (n == 2 && timers.timers().size() == 1)
            timers.start(in, Timer{"T", 1, 2, 5, 6});
    });
    CHECK((events == std::vector<int>{2, 6}) && timers.timers().size() == 2);
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.puzzles",
                                        {
                                            {"in order", [](const std::filesystem::path &) { testInOrder(); }},
                                            {"any order", [](const std::filesystem::path &) { testAnyOrder(); }},
                                            {"gauge", [](const std::filesystem::path &) { testGauge(); }},
                                            {"timers", [](const std::filesystem::path &) { testTimers(); }},
                                        });
