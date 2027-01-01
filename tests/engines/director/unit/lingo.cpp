// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: Lingo's values and texts, and its bytecode run.

#include "engines/director/lingo/built_in.h"
#include "engines/director/lingo/chunks.h"
#include "engines/director/lingo/interpreter.h"

#include "tests/engines/director/movie_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <climits>
#include <functional>
#include <stdexcept>

using namespace reluva;
using director::equal;
using director::Interpreter;
using director::less;
using director::List;
using director::MemberRef;
using director::PropertyList;
using director::StagePoint;
using director::Symbol;
using director::Value;
using director::test::Bytes;
using director::test::makeScript;

namespace {

void testValues(const std::filesystem::path &) {
    CHECK(equal(3, "3") && equal(" 3 ", 3) && !equal(3, "3a") && equal("Start", "START") && !equal("a", "b"));
    CHECK(equal(Symbol{"stop"}, Symbol{"Stop"}) && !equal(Symbol{"stop"}, "stop") && equal({}, {}) && !equal({}, 0));
    CHECK(equal(MemberRef{2, 3}, MemberRef{2, 3}) && !equal(MemberRef{2, 3}, MemberRef{1, 3}));
    CHECK(equal(StagePoint{1, 2}, StagePoint{1, 2}) && !equal(StagePoint{1, 2}, 1));
    CHECK(less("9", 10) && !less(10, 9) && less("abc", "ABD") && less({}, 1) && !less({}, 0));
    CHECK(Value("12").number() == 12 && Value("a12").number() == 0 && !Value("").isTrue() && Value(-1).isTrue());
    CHECK(Value(MemberRef{1, 66}).text() == "(member 66 of castLib 1)" && Value(Symbol{"a"}).text() == "a");
    CHECK(Value(StagePoint{1, -2}).text() == "point(1, -2)" && Value().text().empty());

    using director::calculate;
    using director::Operation;
    CHECK(equal(calculate(Operation::kAdd, "2", 3), 5) && equal(calculate(Operation::kMultiply, 4, -3), -12));
    CHECK(equal(calculate(Operation::kSubtract, StagePoint{5, 6}, StagePoint{1, 2}), StagePoint{4, 4}));
    CHECK(equal(calculate(Operation::kMultiply, 2, StagePoint{5, 6}), StagePoint{10, 12}));
    CHECK(equal(calculate(Operation::kAdd, INT_MAX, 1), INT_MIN));
}

void testParsing(const std::filesystem::path &) {
    using director::parseValue;
    CHECK(equal(parseValue(" 12 "), 12) && equal(parseValue("-3"), -3) && equal(parseValue("\"a b\""), "a b"));
    CHECK(equal(parseValue("#Up"), Symbol{"up"}));
    for (const char *text : {"", "a", "12a", "\"a", "#", "[1", "[1, #a: 2]", "(member 1)", "[1,]", "1 2", "-"})
        CHECK(parseValue(text).isVoid());
    const Value settings = parseValue("[#RollOverCM: (member 66 of castLib 2), #goLabel: \"Start\", #Flag: 1]");
    const auto *list = settings.as<std::shared_ptr<PropertyList>>();
    if (!list || (*list)->items.size() != 3)
        return test::fail("the settings aren't read");
    CHECK(equal(*(*list)->find("rollovercm"), MemberRef{2, 66}) && equal(*(*list)->find("goLabel"), "Start") &&
          !(*list)->find("other"));
    const Value numbers = parseValue("[1, [2, 3], []]");
    CHECK(numbers.as<std::shared_ptr<List>>() && (*numbers.as<std::shared_ptr<List>>())->items.size() == 3);
    CHECK(parseValue("[:]").as<std::shared_ptr<PropertyList>>());
    CHECK(parseValue(std::string(1000, '[')).isVoid());
}

void testChunks(const std::filesystem::path &) {
    using director::deleteChunk;
    using director::takeChunk;
    const std::string text = "one  two,three\rfour five";
    CHECK(takeChunk(text, {{}, {2, 0}, {}, {}}) == "two,three" &&
          takeChunk(text, {{}, {2, 3}, {}, {}}) == "two,three\rfour");
    CHECK(takeChunk(text, {{}, {}, {}, {2, 0}}) == "four five" && takeChunk(text, {{}, {}, {2, 0}, {1, 0}}) == "three");
    CHECK(takeChunk(text, {{2, 3}, {1, 0}, {}, {}}) == "ne" && takeChunk(text, {{2, 99}, {1, 0}, {}, {}}) == "ne");
    CHECK(takeChunk(text, {{}, {9, 0}, {}, {}}).empty() && takeChunk("", {{1, 1}, {}, {}, {}}).empty());
    CHECK(takeChunk(text, {{-1, 0}, {}, {}, {}}).empty());
    CHECK(takeChunk(text, {}) == text);
    CHECK(deleteChunk("B2KCAC03", {{1, 0}, {}, {}, {}}) == "2KCAC03" &&
          deleteChunk("ab", {{3, 0}, {}, {}, {}}) == "ab");
}

/** A player that writes down what it is asked. */
class Host : public director::ScriptHost {
public:
    std::vector<std::string> asked;
    std::function<void()> onCall;
    int turnsLeft = 1000;

    bool call(const std::string &name, std::vector<Value> &arguments, Value &result) override {
        if (name == "nothing")
            return false;
        std::string text = name;
        for (const Value &each : arguments)
            text += " " + each.text();
        asked.push_back(text);
        if (onCall)
            onCall();
        result = name == "member" ? Value(MemberRef{1, int(arguments.size())}) : Value(int32_t(asked.size()));
        return true;
    }
    bool get(const Value &of, const std::string &property, Value &out) override {
        asked.push_back("get " + of.text() + " " + property);
        out = 7;
        return property != "nothing";
    }
    bool set(const Value &of, const std::string &property, const Value &value) override {
        asked.push_back("set " + of.text() + " " + property + " " + value.text());
        return property != "nothing";
    }
    bool goOn() override { return --turnsLeft > 0; }
};

const std::vector<std::string> kNames = {"go", "a", "b", "total", "return", "other", "nothing", "loc", "me", "objectP"};
constexpr uint8_t kAsk = 0x43; // arguments for a function
constexpr uint8_t kTell = 0x42;

/** A cast's scripts, and an interpreter for them. The first script's first handler is `go`. */
struct Made {
    Host host;
    Interpreter lingo{host};
    director::LoadedScript script;

    Made(const std::filesystem::path &tmp, const Bytes &made) {
        const director::test::Chunks scripts =
            director::test::makeScripts(director::test::kFirstMade + 3, kNames, {made});
        const std::filesystem::path file = tmp / "a.dxr";
        director::test::Chunks more = scripts;
        more.emplace_back("VWSC", director::test::makeScore({{}}));
        test::writeFile(file, director::test::makeMovieFile("MV93", director::test::makeCast({}, more)));
        director::Movie movie;
        auto all = std::make_shared<director::MovieScripts>();
        Error err = movie.open(file);
        if (!err)
            err = all->read(movie);
        if (err)
            throw std::runtime_error("the made script " + err.message);
        lingo.setScripts(all);
        const director::MovieScripts::Found found = all->find("GO");
        script = found.from;
    }
    Value run(std::vector<Value> arguments = {}) {
        const director::Handler *handler = script.handler("go");
        return handler ? lingo.run(script, *handler, nullptr, std::move(arguments)) : Value("no handler");
    }
    std::string problem() {
        const std::vector<std::string> reports = lingo.takeReports();
        return reports.empty() ? "" : reports.front();
    }
};

/** The code, with what is left on the stack returned. */
Bytes returned(Bytes code) {
    code.insert(code.end(), {kTell, 1, 0x57, 4, 0x01});
    return code;
}

void testInstructions(const std::filesystem::path &tmp) {
    const auto result = [&](const Bytes &code, const std::vector<std::string> &literals = {}) {
        Made made(tmp, makeScript({{0, {1}, {2}, returned(code)}}, literals));
        const Value value = made.run({5});
        CHECK(made.problem().empty());
        return value;
    };
    CHECK(equal(result({0x4b, 0, 0x41, 3, 0x05}), 8) && equal(result({0x4b, 0, 0x41, 3, 0x06}), 2));
    CHECK(equal(result({0x4b, 0, 0x41, 3, 0x04}), 15) && equal(result({0x4b, 0, 0x09}), -5));
    CHECK(equal(result({0x4b, 0, 0x44, 0, 0x0a}, {"x"}), "5x"));
    // 5 beside 3: less, at most, differs, equals, greater, and, or.
    const std::vector<std::pair<uint8_t, int>> compared = {{0x0c, 0}, {0x0d, 0}, {0x0e, 1}, {0x0f, 0},
                                                           {0x10, 1}, {0x12, 1}, {0x13, 1}};
    for (const auto &[code, expected] : compared)
        CHECK(equal(result({0x4b, 0, 0x41, 3, code}), expected));
    CHECK(equal(result({0x4b, 0, 0x14}), 0) && equal(result({0x4c, 0, 0x14}), 1));
    CHECK(equal(result({0x4b, 0, 0x52, 0, 0x41, 9, 0x51, 0, 0x4c, 0, 0x4b, 0, 0x06}), -4)); // set a local, a parameter
    CHECK(equal(result({0x41, 1, 0x41, 2, 0x64, 1, 0x65, 2}), 1));                          // copy the second, drop two
    CHECK(equal(result({0x03, 0x03, 0x41, 2, 0x03, 0x03, 0x03, 0x03, 0x03, 0x44, 0, 0x17}, {"one two"}), "two"));
    // Delete the first character of the parameter, twice.
    const Bytes deleted = {0x41, 1, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x5b, 4};
    Made made(tmp, makeScript({{0, {1}, {}, returned(director::test::joined({deleted, deleted, {0x4b, 0}}))}}));
    CHECK(equal(made.run({"abcd"}), "cd"));
    // [5, 6] and [5: 6]
    const Value list = result({0x4b, 0, 0x41, 6, kAsk, 2, 0x1e});
    CHECK(list.as<std::shared_ptr<List>>() && (*list.as<std::shared_ptr<List>>())->items.size() == 2);
    const Value properties = result({0x4b, 0, 0x41, 6, kAsk, 2, 0x1f});
    CHECK(properties.as<std::shared_ptr<PropertyList>>() &&
          (*properties.as<std::shared_ptr<PropertyList>>())->items.size() == 1);
}

void testCalls(const std::filesystem::path &tmp) {
    // on go a: other(a + 1); on other b: total = b; return b
    const Bytes go = {0x4b, 0, 0x41, 1, 0x05, kAsk, 1, 0x56, 1};
    const Bytes other = {0x4b, 0, 0x4f, 3, 0x4b, 0};
    Made made(tmp, makeScript({{0, {1}, {}, returned(go)}, {5, {2}, {}, returned(other)}}));
    CHECK(equal(made.run({4}), 5) && equal(made.lingo.globals()["total"], 5) && made.problem().empty());
    // By name: a movie script's handler, then the host's, a built-in one, and a name on the stack.
    Made named(tmp,
               makeScript({{0, {}, {}, returned({0x41, 9, kAsk, 1, 0x57, 5})}, {5, {2}, {}, returned({0x4b, 0})}}));
    CHECK(equal(named.run(), 9) && named.host.asked.empty());
    Made hosts(tmp, makeScript({{0, {}, {}, returned({0x41, 9, kTell, 1, 0x57, 1, kAsk, 0, 0x57, 2})}}));
    CHECK(equal(hosts.run(), 2) && hosts.host.asked == std::vector<std::string>({"a 9", "b"}));
    Made object(tmp, makeScript({{0, {}, {}, returned({0x45, 1, kAsk, 1, 0x46, 9, 0x58, 1})}}));
    CHECK(equal(object.run(), 0) && object.problem().empty());

    // A behaviour's own property, set and got through itself, by its own handler called with it.
    const Bytes behavior = {0x4b, 0, kAsk, 1, 0x57, 5};
    const Bytes method = {0x41, 6, 0x50, 1, 0x4b, 0, 0x41, 2, 0x62, 2, 0x4a, 1, 0x4b, 0, 0x61, 2, 0x05};
    Made mine(tmp, makeScript({{0, {8}, {}, returned(behavior)}, {5, {8}, {}, returned(method)}}, {}, {1}));
    auto instance = std::make_shared<director::Instance>();
    instance->script = mine.script;
    const Value me = std::shared_ptr<director::Object>(instance);
    CHECK(equal(mine.lingo.run(mine.script, *mine.script.handler("go"), instance, {me}), 8));
    CHECK(equal(instance->properties["a"], 6) && equal(instance->properties["b"], 2) && mine.problem().empty());
}

void testProperties(const std::filesystem::path &tmp) {
    // the loc; the loc again; sprite 3's loc number 33, set and got; the soundLevel; member "x"'s foreColor
    const Bytes code = {0x5f, 7,  0x65, 1, kAsk, 0, 0x66, 7,    0x65, 1,    0x41, 3,    0x41, 9,
                        0x41, 33, 0x5d, 6, 0x41, 3, 0x41, 33,   0x5c, 6,    0x65, 1,    0x41, 26,
                        0x5c, 7,  0x65, 1, 0x44, 0, 0x03, 0x41, 53,   0x41, 17,   0x5d, 9};
    Made made(tmp, makeScript({{0, {}, {}, returned(director::test::joined({code, {0x03}}))}}, {"x"}));
    made.run();
    const std::vector<std::string> expected = {"get  loc",
                                               "get  loc",
                                               "set (sprite 3) loc 9",
                                               "get (sprite 3) loc",
                                               "get  soundlevel",
                                               "member x",
                                               "set (member 1 of castLib 1) forecolor 53"};
    CHECK(made.host.asked == expected && made.problem().empty());
}

void testFailures(const std::filesystem::path &tmp) {
    // Whatever a script can't have ends it, and nothing after it is done: here a call of the host.
    const Bytes after = {kTell, 0, 0x57, 1, 0x01};
    const auto problem = [&](const Bytes &code) {
        Made made(tmp, makeScript({{0, {}, {}, director::test::joined({code, after})}}));
        made.run();
        CHECK(made.host.asked.empty() || made.host.asked.back() != "a");
        return made.problem();
    };
    CHECK(problem({kTell, 0, 0x57, 6}) == "nothing isn't known, in go");
    CHECK(problem({0x5f, 6}) == "the property nothing isn't known, in go");
    CHECK(problem({0x4a, 1}) == "the property a is asked of a script that is no object, in go");
    CHECK(problem({0x2a}) == "an instruction isn't known, 42, in go");
    CHECK(problem({0x41, 1, 0x41, 99, 0x5c, 6}) == "a property isn't known, 6:99, in go");
    for (const Bytes &code :
         {Bytes{0x05}, Bytes{0x09}, Bytes{0x65, 1}, Bytes{0x64, 0}, Bytes{kTell, 1}, Bytes{0x0a}, Bytes{0x17},
          Bytes{0x5b, 4}, Bytes{0x5c, 6}, Bytes{0x5d, 9}, Bytes{0x61, 1}, Bytes{0x4f, 1}})
        CHECK(problem(code).find("damaged") != std::string::npos);
    Made endless(tmp, makeScript({{0, {}, {}, {kTell, 0, 0x57, 0, 0x01}}}));
    endless.run();
    CHECK(endless.problem() == "scripts call each other without end, at go");
    // A loop ends when the host says that all is over, and so does all that comes after.
    Made loop(tmp, makeScript({{0, {}, {}, {0x03, 0x65, 1, 0x54, 3, 0x01}}}));
    loop.run();
    CHECK(loop.host.turnsLeft == 0 && loop.lingo.ending() && loop.problem().empty());
    // What fails in a handler that the host runs in the middle of another doesn't end the other.
    Made nested(tmp, makeScript({{0, {}, {}, returned({kAsk, 0, 0x57, 1})}, {5, {}, {}, {kTell, 0, 0x57, 6, 0x01}}}));
    nested.host.onCall = [&nested] { nested.lingo.runMovies("other"); };
    CHECK(equal(nested.run(), 1) && nested.problem() == "nothing isn't known, in other");
    CHECK(!nested.lingo.runMovies("none"));
}

void testBuiltIns(const std::filesystem::path &) {
    const auto call = [&](const std::string &name, const std::vector<Value> &arguments,
                          std::string *problem = nullptr) {
        Host host;
        Interpreter lingo(host);
        Value result;
        CHECK(director::callBuiltIn(lingo, name, arguments, result));
        const std::vector<std::string> reports = lingo.takeReports();
        if (problem)
            *problem = reports.empty() ? "" : reports.front();
        return result;
    };
    CHECK(equal(call("value", {" 7 "}), 7) && equal(call("value", {7}), 7) && equal(call("abs", {-4}), 4));
    CHECK(equal(call("point", {1, 2}), StagePoint{1, 2}) && equal(call("chars", {"3dGothic", 3, 99}), "Gothic"));
    CHECK(equal(call("chars", {"abc", 2, 1}), "") && equal(call("offset", {"DES", "2dDesert"}), 3));
    CHECK(equal(call("offset", {"x", "abc"}), 0) && equal(call("voidp", {{}}), 1) && equal(call("voidp", {0}), 0));
    CHECK(equal(call("objectp", {Symbol{"a"}}), 0));
    const Value list = call("list", {"a", "b"});
    CHECK(equal(call("objectp", {list}), 1) && equal(call("getpos", {list, "B"}), 2));
    CHECK(equal(call("getpos", {list, "c"}), 0) && equal(call("getat", {list, 1}), "a"));
    std::string problem;
    call("getat", {list, 3}, &problem);
    CHECK(problem == "getAt is asked for item 3 of 2");
    call("getpos", {1, 3}, &problem);
    CHECK(problem == "getpos is asked of what is no list");
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.lingo", {
                                                                   {"values", testValues},
                                                                   {"parsing", testParsing},
                                                                   {"chunks", testChunks},
                                                                   {"instructions", testInstructions},
                                                                   {"calls", testCalls},
                                                                   {"properties", testProperties},
                                                                   {"failures", testFailures},
                                                                   {"built-ins", testBuiltIns},
                                                               });
