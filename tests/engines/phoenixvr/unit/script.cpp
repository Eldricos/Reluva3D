// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: reading scripts (script.lst) and hot spots (.tst).

#include "engines/phoenixvr/formats/hotspots.h"
#include "engines/phoenixvr/formats/script.h"

#include "tests/support/test.h"

#include <cmath>
#include <cstring>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

// Written as the game's are: CR LF, tabs, keywords in either case, both
// kinds of comment.
const char *const kScript = ";** a comment\r\n"
                            "[VAR]:LOCK = 1 \r\n"
                            "[var]:SEEN\r\n"
                            "[warp]:warpAA.vr, warpaa.tst\r\n"
                            "\t[test]:-1\r\n"
                            "\t\tSet_View_Clip(360,80)   // the view\r\n"
                            "\t[test]:0\r\n"
                            "\t\t[IFAND]:LOCK=0,SEEN!=2\r\n"
                            "\t\t\tsh_goto_warp (warpab.vr)\r\n"
                            "\t\t[ELSE]\r\n"
                            "\t\t\t[ifor]:SEEN<=1,SEEN>=3, LOCK\r\n"
                            "\t\t\t\tSEEN = 1.5\r\n"
                            "\t\t\t[endif]\r\n"
                            "\t\t[ENDIF]\r\n"
                            "\t[test]:1\r\n"
                            "\t[in]\r\n"
                            "\t\tsh_cursor_set(_ON_TEST,3)\r\n"
                            "\t[OUT]\r\n"
                            "\t\tsh_cursor_set(_ON_TEST,1)\r\n"
                            "\t[CLIC]:\r\n"
                            "\t\tEnd_Script();****\r\n"
                            "\t[stest]:1\r\n"
                            "\t\tEvent(99)\r\n";

void testScript() {
    Script s;
    const Error err = parseScript(kScript, s);
    CHECK(!err);
    if (err)
        return;
    CHECK(s.variables.size() == 2 && s.variables[0].name == "LOCK" && s.variables[0].value == "1" &&
          s.variables[1].value.empty());
    const Warp *w = s.warp("WARPAA.VR");
    CHECK(w && w->hotSpots == "warpaa.tst" && w->tests.size() == 4);
    if (!w || w->tests.size() != 4)
        return;
    const Test *enter = w->test(-1);
    CHECK(enter && enter->lines.size() == 1 && enter->lines[0].name == "Set_View_Clip" && !enter->hasClick &&
          enter->lines[0].args == std::vector<std::string>({"360", "80"}));

    const Test *t0 = w->test(0);
    CHECK(t0 && t0->lines.size() == 1 && t0->click.empty());
    if (t0 && t0->lines.size() == 1) {
        const Statement &cond = t0->lines[0];
        CHECK(cond.kind == Statement::Kind::kIf && !cond.any && cond.conditions.size() == 2);
        CHECK(cond.conditions[1].left == "SEEN" && cond.conditions[1].op == "!=" && cond.conditions[1].right == "2");
        CHECK(cond.then.size() == 1 && cond.then[0].args == std::vector<std::string>({"warpab.vr"}));
        CHECK(cond.otherwise.size() == 1 && cond.otherwise[0].any && cond.otherwise[0].then.size() == 1);
        if (cond.otherwise.size() == 1 && cond.otherwise[0].conditions.size() == 3) {
            const std::vector<Condition> &any = cond.otherwise[0].conditions;
            CHECK(any[0].op == "<=" && any[0].right == "1" && any[1].op == ">=" && any[1].right == "3");
            CHECK(any[2].left == "LOCK" && any[2].op.empty() && any[2].right.empty());
        }
        if (cond.otherwise.size() == 1 && cond.otherwise[0].then.size() == 1) {
            const Statement &assign = cond.otherwise[0].then[0];
            CHECK(assign.kind == Statement::Kind::kAssign && assign.name == "SEEN" && assign.args[0] == "1.5");
        }
    }
    const Test *t1 = w->test(1);
    CHECK(t1 && t1->enter.size() == 1 && t1->leave.size() == 1 && t1->click.size() == 1 && t1->hasClick &&
          t1->hasEnter && t1->hasLeave && t1->lines.empty() && t1->click[0].name == "End_Script" &&
          t1->click[0].args.empty());
    const Test *sub = w->test(1, true);
    CHECK(sub && sub->sub && sub->lines.size() == 1 && sub->lines[0].name == "Event");
}

void testErrors() {
    Script s;
    CHECK(parseScript("[warp]:a.vr\n[test]:0\n[endif]\n", s));
    CHECK(parseScript("[warp]:a.vr\n[test]:0\n[ifand]:A=1\n[else]\n[else]\n[endif]\n", s));
    CHECK(parseScript("[warp]:a.vr\n[test]:0\n[goto]\n", s));
    CHECK(parseScript("[warp]:a.vr\n[test]:x\n", s));
    CHECK(parseScript("[warp]:a.vr\n[test]:0\n[ifand]:A=<1\n[endif]\n", s));
    CHECK(parseScript("[warp]:a.vr\n[test]:0\n[ifand]:A=\n[endif]\n", s));
    const Error err = parseScript("[warp]:a.vr\n[test]:0\n\nnot a line\n", s);
    CHECK(err && err.message.find("line 4") != std::string::npos);
}

void testPassedOver() {
    // As the game: a line in no test is passed over, and an [ifand] left open goes with the lines after it.
    Script s;
    CHECK(!parseScript("Display(0)\n[warp]:a.vr\nDisplay(1)\n[test]:0\nA=1\n[ifand]:A=1\nB=1\n[ifand]:B=1\n[endif]\n"
                       "C=1\n[test]:1\nD=1\n",
                       s));
    CHECK(s.warps.size() == 1 && s.warps[0].tests.size() == 2);
    if (s.warps.size() != 1 || s.warps[0].tests.size() != 2)
        return;
    const std::vector<Statement> &first = s.warps[0].tests[0].lines;
    CHECK(first.size() == 1 && first[0].name == "A");
    const std::vector<Statement> &second = s.warps[0].tests[1].lines;
    CHECK(second.size() == 1 && second[0].name == "D");
}

std::vector<uint8_t> floats(std::initializer_list<float> values) {
    std::vector<uint8_t> out;
    for (float f : values) {
        uint8_t b[4];
        std::memcpy(b, &f, 4);
        out.insert(out.end(), b, b + 4);
    }
    return out;
}

void testHotSpots() {
    std::vector<HotSpot> spots;
    CHECK(!parseHotSpots(floats({5.9f, 0.4f, 1.9f, 1.3f, 1.0f, 2.0f, 1.0f, 2.0f}), spots));
    CHECK(spots.size() == 2);
    if (spots.size() != 2)
        return;
    // The first goes past 2π back to 0; its pitches are given bottom first.
    CHECK(spots[0].contains(6.1f, 1.5f) && spots[0].contains(0.2f, 1.5f) && !spots[0].contains(3.0f, 1.5f));
    CHECK(!spots[0].contains(0.2f, 2.0f));
    CHECK(spots[1].contains(1.5f, 1.5f) && !spots[1].contains(2.5f, 1.5f));
    // Bounds less than π apart, the greater first, are the short way between them, as level 5's warpAi has.
    const HotSpot back = {6.13f, 5.83f, 1.0f, 2.0f};
    CHECK(back.contains(6.0f, 1.5f) && !back.contains(0.5f, 1.5f) && !back.contains(3.0f, 1.5f));
    float from = 0;
    float to = 0;
    spots[0].yawSpan(from, to);
    CHECK(from == 5.9f && std::abs(to - (0.4f + 2 * 3.14159265f)) < 1e-5f);
    CHECK(parseHotSpots(std::vector<uint8_t>(20), spots));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.script",
                                        {
                                            {"script", [](const std::filesystem::path &) { testScript(); }},
                                            {"errors", [](const std::filesystem::path &) { testErrors(); }},
                                            {"passed over", [](const std::filesystem::path &) { testPassedOver(); }},
                                            {"hot spots", [](const std::filesystem::path &) { testHotSpots(); }},
                                        });
