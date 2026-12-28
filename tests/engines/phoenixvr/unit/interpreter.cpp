// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: running scripts (variables, conditions, the
// core commands, and which of a test's lines run when).

#include "engines/phoenixvr/game/interpreter.h"

#include "tests/support/test.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

Script parsed(const char *text) {
    Script s;
    const Error err = parseScript(text, s);
    CHECK(!err);
    return s;
}

// An interpreter for `script` that records the commands `said` runs: `say(x)`.
struct Recorder {
    Interpreter in;
    std::vector<std::string> said;

    explicit Recorder(const Script &script) {
        in.load(script);
        defineCoreCommands(in);
        in.define("say", [this](Interpreter &, const Statement &st) {
            said.push_back(st.args.empty() ? "" : st.args[0]);
            return Flow::kGoOn;
        });
        in.define("goto", [](Interpreter &, const Statement &) { return Flow::kStop; });
    }
};

void testValues() {
    const Script s = parsed("[var]:A = 2.5\n[var]:B\n[var]:A = 4\n");
    Interpreter in;
    in.load(s);
    CHECK(in.variable("A") == 4.0f && in.variable("B") == 0.0f);
    CHECK(!in.variable("a"));
    CHECK(in.evaluate("_ON_TEST") == 1.0f && in.evaluate("_CURSOR_FOLLOW") == 3.0f);
    CHECK(in.evaluate("_KEY_ESCAPE") == 27.0f && in.evaluate("_KEY_Q") == 81.0f && in.evaluate("_KEY_7") == 55.0f);
    CHECK(in.evaluate("_KEY_NUM3") == 99.0f && in.evaluate("_KEY_F8") == 119.0f && !in.evaluate("_KEY_F9"));
    CHECK(in.evaluate("A") == 4.0f && in.evaluate("-1.5") == -1.5f && in.evaluate("3x") == 3.0f);
    CHECK(!in.evaluate("C") && !in.evaluate(""));
    CHECK(in.setVariable("B", 7.0f) && in.variable("B") == 7.0f && !in.setVariable("C", 1.0f));
}

void testLines() {
    const Script s = parsed("[var]:N = 1\n[var]:M = 3\n"
                            "[warp]:a.vr\n"
                            "[test]:0\n"
                            "N = M\n"
                            "add(N, N, 2)\n"          // 5
                            "[ifand]:N>=5, M<=3, M\n" // holds
                            "  say(and)\n"
                            "  [ifor]:N=0, M!=3\n"
                            "    say(wrong)\n"
                            "  [else]\n"
                            "    say(else)\n"
                            "  [endif]\n"
                            "[endif]\n"
                            "sub(M, M, 1)\n"   // 2
                            "mul(M, M, 10)\n"  // 20
                            "div(M, M, 8)\n"   // 2.5
                            "and(N, 7, 6.9)\n" // 7 & 6
                            "or(N, N, 1)\n"    // 7
                            "not(N)\n"         // 0
                            "unknown(1)\n"
                            "X = 1\n"
                            "say(end)\n"
                            "goto(b)\n"
                            "say(never)\n");
    Recorder r(s);
    CHECK(r.in.run(s.warps[0].tests[0].lines) == Flow::kStop);
    CHECK(r.said == std::vector<std::string>({"and", "else", "end"}));
    CHECK(r.in.variable("M") == 2.5f && r.in.variable("N") == 0.0f);
    const std::vector<std::string> reports = r.in.takeReports();
    CHECK(reports.size() == 2 && reports[0].find("line 21") == 0 && reports[1].find("'X'") != std::string::npos);
    CHECK(r.in.takeReports().empty());
}

void testConditions() {
    const Script s = parsed("[var]:N = 2\n[warp]:a.vr\n[test]:0\n"
                            "[ifand]:N=2, Q=1, N=3\n[endif]\n" // stops at Q, the answer still yes
                            "[ifor]:N=1, Q=1, N=2\n[endif]\n"  // stops at Q, the answer still no
                            "[ifor]:N=1, N>1\n[endif]\n");
    Recorder r(s);
    const std::vector<Statement> &lines = s.warps[0].tests[0].lines;
    CHECK(r.in.holds(lines[0]) && !r.in.holds(lines[1]) && r.in.holds(lines[2]));
    CHECK(r.in.takeReports().size() == 2);
}

void testEnd() {
    const Script s = parsed("[warp]:a.vr\n[test]:0\nend(1)\nsay(on)\nend_script()\nsay(never)\n");
    Recorder r(s);
    CHECK(r.in.run(s.warps[0].tests[0].lines) == Flow::kStop && r.in.ended());
    CHECK(r.said == std::vector<std::string>({"on"}));
    r.in.load(s);
    CHECK(!r.in.ended());
}

void testParts() {
    const Script s = parsed("[warp]:a.vr\n"
                            "[test]:-1\nsay(start)\n"
                            "[test]:0\nsay(plain)\n"
                            "[test]:1\nsay(unmarked)\n[in]\nsay(in1)\n[out]\nsay(out1)\n"
                            "[test]:2\nsay(unmarked2)\n[clic]\nsay(clic2)\n[in]\nsay(in2)\n"
                            "[warp]:b.vr\n[test]:-1\nsay(default)\n[in]\nsay(in)\n");
    Recorder r(s);
    const Warp &a = s.warps[0];
    CHECK(r.in.enter(a) == Flow::kGoOn && r.in.enter(s.warps[1]) == Flow::kGoOn);
    CHECK(r.said == std::vector<std::string>({"start", "in"}));
    r.said.clear();
    r.in.click(*a.test(0));
    r.in.click(*a.test(1));
    r.in.click(*a.test(2));
    CHECK(r.said == std::vector<std::string>({"plain", "clic2"}));

    r.in.enter(a);
    r.said.clear();
    r.in.hover(a, {false, true, false}, false);
    r.in.hover(a, {false, true, false}, false);
    r.in.hover(a, {false, false, true}, true);
    CHECK(r.said == std::vector<std::string>({"in1", "out1", "in2", "clic2"}));
    r.said.clear();
    r.in.resetHover();
    r.in.hover(a, {true, false, true}, true);
    CHECK(r.said == std::vector<std::string>({"in2", "plain", "clic2"}));
}

void testEvents() {
    const Script s = parsed("[warp]:a.vr\n"
                            "[test]:7\nsay(unmarked)\n[out]\nsay(out)\n"
                            "[test]:7\n[in]\nsay(in)\n"
                            "[test]:8\nsay(eight)\n[clic]\nsay(clic)\n"
                            "[stest]:0\ngoto(x)\n[stest]:1\nsay(sprite)\n");
    Recorder r(s);
    const Warp &w = s.warps[0];
    r.in.event(w, 7, 2); // a click's, whatever [out] there is
    r.in.event(w, 7, 0); // the first numbered 7 with an [in]
    r.in.event(w, 7, 1);
    r.in.event(w, 8, 2);
    r.in.event(w, 9, 2);
    r.in.event(w, 0, 2); // not an [stest]
    CHECK(r.said == std::vector<std::string>({"unmarked", "in", "out", "clic"}));
    r.said.clear();
    // A sprite's click that ends its lines doesn't stop the next sprite's.
    const Interpreter::Hovered h = r.in.hover(w, {true, true}, true, true);
    CHECK(h.flow == Flow::kGoOn && h.clickTaken && r.said == std::vector<std::string>({"sprite"}));
    CHECK(!r.in.hover(w, {false, false, true}, true, true).clickTaken);
}

void testStopsClicks() {
    const Script s = parsed("[warp]:a.vr\n[test]:0\ngoto(x)\n[test]:1\nsay(never)\n");
    Recorder r(s);
    const Interpreter::Hovered h = r.in.hover(s.warps[0], {true, true}, true);
    CHECK(h.flow == Flow::kStop && h.clickTaken && r.said.empty());
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.interpreter",
                                        {
                                            {"values", [](const std::filesystem::path &) { testValues(); }},
                                            {"lines", [](const std::filesystem::path &) { testLines(); }},
                                            {"conditions", [](const std::filesystem::path &) { testConditions(); }},
                                            {"end", [](const std::filesystem::path &) { testEnd(); }},
                                            {"parts", [](const std::filesystem::path &) { testParts(); }},
                                            {"events", [](const std::filesystem::path &) { testEvents(); }},
                                            {"stops clicks", [](const std::filesystem::path &) { testStopsClicks(); }},
                                        });
