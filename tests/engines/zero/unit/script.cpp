// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: the scripts' host.

#include "engines/zero/script/host.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::zero;

namespace {

void testValues(const std::filesystem::path &) {
    ScriptHost host;
    std::vector<ScriptValue> given;
    host.add("Take", [&given](const ScriptArgs &args) -> ScriptResults {
        for (int i = 0; i < args.count(); ++i)
            given.push_back(args.value(i));
        return {};
    });
    CHECK(!host.runText("Take(2.5, 'two', nil, {10, 20; name = 'x', deep = {1}})"));
    CHECK(given.size() == 4);
    if (given.size() != 4)
        return;
    CHECK(given[0].kind == ScriptValue::Kind::kNumber && given[0].number == 2.5f);
    CHECK(given[1].text == "two");
    CHECK(given[2].kind == ScriptValue::Kind::kNothing);
    CHECK(given[3].items.size() == 2 && given[3].items[1].number == 20);
    CHECK(given[3].fields["name"].text == "x");
    CHECK(given[3].fields["deep"].items.size() == 1);
}

void testResults(const std::filesystem::path &) {
    ScriptHost host;
    host.add("Three", [](const ScriptArgs &) -> ScriptResults { return {1, true, false}; });
    CHECK(!host.runText("a, b, c = Three() d = c == nil"));
    CHECK(host.global("a").number == 1);
    CHECK(host.global("b").number == 1);
    CHECK(host.global("c").kind == ScriptValue::Kind::kNothing);
    CHECK(host.global("d").kind != ScriptValue::Kind::kNothing);
    // A wide text goes through a script as it is, its zeroes too.
    const std::u16string wide = u"R\u00e9n";
    host.setGlobal("w", ScriptValue(wide));
    CHECK(!host.runText("v = w"));
    CHECK(host.global("v").wideText() == wide);
}

void testCalls(const std::filesystem::path &) {
    ScriptHost host;
    CHECK(!host.runText("function add(a, b) sum = a + b end "
                        "screen = {n = 3} function screen.Enter(this, by) this.n = this.n + by end"));
    CHECK(host.call("add", {2, 3}));
    CHECK(host.global("sum").number == 5);
    CHECK(host.callIn("screen", "Enter", {4}));
    CHECK(host.global("screen").fields["n"].number == 7);
    CHECK(!host.call("nothing"));
    CHECK(!host.callIn("screen", "Exit"));
    CHECK(host.problems().empty());
}

void testErrors(const std::filesystem::path &) {
    ScriptHost host;
    CHECK(!host.runText("function bad() local x = nil x.y = 1 end"));
    CHECK(!host.call("bad"));
    CHECK(!host.call("bad"));
    CHECK(host.problems().size() == 1);
    CHECK(bool(host.runText("this isn't a script")));
    // It goes on after one.
    CHECK(!host.runText("fine = 1"));
    CHECK(host.global("fine").number == 1);
}

void testMerge(const std::filesystem::path &) {
    ScriptHost host;
    CHECK(!host.runText("t = {a = 1, b = 2}"));
    ScriptValue table = ScriptValue::table();
    table.fields["b"] = 5;
    host.mergeGlobal("t", table);
    host.mergeGlobal("new", table);
    CHECK(host.global("t").fields["a"].number == 1);
    CHECK(host.global("t").fields["b"].number == 5);
    CHECK(host.global("new").fields["b"].number == 5);
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.script", {
                                                                {"values", testValues},
                                                                {"results", testResults},
                                                                {"calls", testCalls},
                                                                {"errors", testErrors},
                                                                {"merge", testMerge},
                                                            });
