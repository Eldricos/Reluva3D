// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The script machine, on made-up objects.
//
//   reluva-tests gamepp.unit.machine

#include "common/stream.h"
#include "engines/gamepp/script/angles.h"
#include "engines/gamepp/snapshot.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

using Lines = std::vector<MadeUpLine>;

// The Int operators the tests use.
constexpr uint32_t kHasPoint = 0x165;
constexpr int32_t kExpectedDraws = 41099072;
enum : uint32_t { kPut = 0x5, kPlus = 0x32, kTimes = 0x46, kEquals = 0xdc, kMore = 0xe6 };

MadeUpLine command(uint32_t library, std::initializer_list<Words> words) {
    return {library, join(words)};
}

Words isInt(const Words &a, uint32_t which, const Words &b) {
    return join({a, operation(kInt, which), b});
}

/** Names 0 to 3 are the Ints A to D, and "Go" does the lines. */
MadeUpScript withGo(const Lines &lines) {
    MadeUpScript s;
    for (const char *name : {"A", "B", "C", "D"}) {
        s.names.push_back({name, kVariable, kInt});
        s.variables.push_back({name, kInt, 0});
    }
    s.messages.push_back({{{"First", kInt, 0}, {"Second", kInt, 7}}, {"Go", lines}});
    return s;
}

/** What A to D are after "Go" with 3 and 4, in one number: A's thousands first. */
int32_t gone(const std::filesystem::path &dir, const Lines &lines) {
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), withGo(lines)}});
    const ScriptTemplate *is = w.templates.find("One");
    if (w.failed || !is)
        return -1;
    ScriptObject &o = w.machine->boot(*is);
    uint32_t first = 3;
    uint32_t second = 4;
    if (!w.machine->call(o, "Go", {&first, &second}) || !w.machine->unsupported().empty())
        return -2;
    int64_t out = 0;
    for (const char *name : {"A", "B", "C", "D"})
        out = out * 1000 + int32_t(w.value(o, name));
    return int32_t(out % 1000000000);
}

void testBranches(const std::filesystem::path &dir) {
    const auto put = [](uint32_t name, int32_t n) { return setInt(variable(name), kPut, number(n)); };
    // Arguments go by their numbers, not their places.
    CHECK(gone(dir, {setInt(variable(2), kPut, argument(7)), setInt(variable(3), kPut, argument(0))}) == 4003);
    // If, Else If, Else, End If: each says where to go when it's false, and
    // the later ones where the end is.
    const auto branches = [&](int32_t n) {
        return Lines{put(0, n),
                     command(kIf, {{3, 7}, isInt(variable(0), kEquals, number(1))}),
                     put(1, 1),
                     command(kElseIf, {{5, 7}, isInt(variable(0), kEquals, number(2))}),
                     put(1, 2),
                     command(kElse, {{7, 7}}),
                     put(1, 3),
                     command(kEndIf, {{0, 0}}),
                     setInt(variable(2), kPut, variable(1))};
    };
    CHECK(gone(dir, branches(1)) == 1001000 && gone(dir, branches(2)) == 2002000 && gone(dir, branches(9)) == 3003000);
    // And and Or are worked out one after another.
    const auto both = [&](int32_t a, int32_t b, int32_t c) {
        return Lines{put(0, a),
                     put(1, b),
                     put(2, c),
                     command(kIf, {{7, 7}, isInt(variable(0), kEquals, number(1))}),
                     command(kAnd, {isInt(variable(1), kEquals, number(1))}),
                     command(kOr, {isInt(variable(2), kEquals, number(1))}),
                     put(3, 5),
                     command(kEndIf, {{0, 0}})};
    };
    CHECK(gone(dir, both(1, 1, 0)) % 1000 == 5 && gone(dir, both(1, 0, 0)) % 1000 == 0);
    CHECK(gone(dir, both(0, 0, 1)) % 1000 == 5 && gone(dir, both(0, 1, 0)) % 1000 == 0);
}

void testLoops(const std::filesystem::path &dir) {
    const MadeUpLine addOne = setInt(variable(1), kPlus, number(1));
    const MadeUpLine addCounter = setInt(variable(2), kPlus, variable(0));
    CHECK(gone(dir, {command(kLoopVar, {{4}, variable(0), number(4)}), addOne, addCounter, command(kEndLoop, {{0}})}) ==
          4006000);
    // Setting what it counts in ends it.
    CHECK(gone(dir, {command(kLoopVar, {{4}, variable(0), number(4)}), addOne, setInt(variable(0), kPut, number(4)),
                     command(kEndLoop, {{0}})}) == 1000000);
    CHECK(gone(dir, {command(kLoop, {{3}, number(5)}), addOne, command(kEndLoop, {{0}})}) == 5000000);
    // From 10 down to 4 by 3; a For goes round once whatever its end.
    CHECK(gone(dir, {command(kFor, {{4}, variable(0), number(10), number(4), number(-3)}), addOne, addCounter,
                     command(kEndFor, {{0}})}) == 3021000);
    CHECK(gone(dir, {command(kFor, {{4}, variable(0), number(9), number(4), number(1)}), addOne, addCounter,
                     command(kEndFor, {{0}})}) == 1009000);
    CHECK(gone(dir, {command(kWhile, {{3}, isInt(number(6), kMore, variable(1))}), addOne,
                     command(kEndWhile, {{0}})}) == 6000000);
}

void testSwitch(const std::filesystem::path &dir) {
    const auto choose = [](int32_t n) {
        const auto put = [](int32_t to) { return setInt(variable(1), kPut, number(to)); };
        // A case's first word has the next case above, and its body below.
        return Lines{command(kSwitch, {{7u << 16 | 1}, number(n)}),
                     command(kCase, {{3u << 16 | 2, 7}, number(1)}),
                     put(1),
                     command(kCaseRange, {{5u << 16 | 4, 7}, number(9), number(5)}),
                     put(2),
                     command(kDefaultCase, {{7u << 16 | 6, 7}}),
                     put(3),
                     command(kEndSwitch, {{0}})};
    };
    CHECK(gone(dir, choose(1)) == 1000000 && gone(dir, choose(5)) == 2000000 && gone(dir, choose(9)) == 2000000 &&
          gone(dir, choose(4)) == 3000000);
}

void testArguments(const std::filesystem::path &dir) {
    // "Outer" calls "Inner" with a variable and a number of its own; the
    // number has to last however many values are worked out since.
    MadeUpScript s = withGo({});
    s.names.push_back({"Inner", kMessageArgument, 0});
    s.names.push_back({"Later", kMessageArgument, 0});
    const Lines inner = {command(kLoop, {{3}, number(3000)}), setInt(variable(1), kPut, number(1)),
                         command(kEndLoop, {{0}}), setInt(argument(0), kPlus, argument(1)),
                         setInt(argument(1), kPut, number(0))};
    s.messages = {{{{"To", kInt, 0}, {"By", kInt, 1}}, {"Inner", inner}},
                  {{{"By", kInt, 0}}, {"Later", {setInt(variable(3), kPut, argument(0))}}},
                  {{},
                   {"Outer",
                    {command(kMessageArgument, {{0xf, 4}, variable(0), number(5)}),
                     command(kMessageArgument, {{0xf, 4}, variable(0), number(5)}),
                     command(kMessageArgument, {{0x7, 5}, variable(0)}), setInt(variable(0), kPlus, number(1)),
                     command(kMessageArgument, {{0xf, 4}, variable(2), part(0, 0)})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Outer") && !w.machine->call(o, "Missing"));
    CHECK(w.value(o, "A") == 11 && w.value(o, "C") == 0);
    // One sent comes at the next step, with what it was sent then.
    CHECK(w.value(o, "D") == 0);
    w.machine->step();
    CHECK(w.value(o, "D") == 10);
    CHECK(w.machine->unsupported().empty());
}

void testThreads(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.names.push_back({"Main", kRun, 0, 5});    // 4: a thread, and its first state's name
    s.names.push_back({"Begin", kState, 0, 4}); // 5: a state, and its thread's
    s.names.push_back({"Again", kState, 0, 4});
    s.threads = {
        {"Main",
         {{"Begin",
           {setInt(variable(0), kPlus, number(1)), command(kWait, {number(2)}), setInt(variable(1), kPlus, number(1)),
            command(kRun, {{0xa, 6}}), setInt(variable(3), kPut, number(9))}},
          {"Again", {setInt(variable(2), kPlus, number(1)), command(kWaitForever, {})}}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1") + property("bootThread", "4"), s}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    const auto frame = [&] {
        for (int i = 0; i < ScriptMachine::kStepsAFrame; ++i)
            w.machine->step();
    };
    CHECK(w.value(o, "A") == 0);
    frame();
    CHECK(w.value(o, "A") == 1 && w.value(o, "B") == 0);
    frame();
    CHECK(w.value(o, "B") == 0);
    // The new state starts at once, and nothing of the old one goes on.
    frame();
    CHECK(w.value(o, "A") == 1 && w.value(o, "B") == 1 && w.value(o, "C") == 1 && w.value(o, "D") == 0);
    frame();
    CHECK(w.value(o, "C") == 1);
}

// A thread past its end can change its state but not be run; one that's stopped, the other way round.
void testEndedThreads(const std::filesystem::path &dir) {
    const auto world = [&](const Lines &first) {
        MadeUpScript s = withGo({command(kRun, {{0, 5}})});
        s.names.push_back({"Main", kRun, 0, 5});    // 4: a thread, and its first state's name
        s.names.push_back({"Begin", kState, 0, 4}); // 5: a state, and its thread's
        s.names.push_back({"Again", kState, 0, 4});
        s.messages.push_back({{}, {"Change", {command(kRun, {{0xa, 6}})}}});
        s.threads = {{"Main", {{"Begin", first}, {"Again", {setInt(variable(1), kPlus, number(1))}}}}};
        return ScriptWorld(dir, {{"One", property("id", "0 0 1") + property("bootThread", "4"), s}});
    };
    const auto after = [](ScriptWorld &w, ScriptObject &o, const char *message) {
        w.machine->call(o, message, {});
        for (int i = 0; i < ScriptMachine::kStepsAFrame; ++i)
            w.machine->step();
        return int(w.value(o, "A") * 100 + w.value(o, "B") * 10 + w.value(o, "C"));
    };
    const MadeUpLine addOne = setInt(variable(0), kPlus, number(1));
    {
        ScriptWorld w = world({addOne});
        ScriptObject &o = w.machine->boot(*w.templates.find("One"));
        CHECK(after(w, o, "") == 100 && after(w, o, "Go") == 100);
        CHECK(after(w, o, "Change") == 110 && after(w, o, "Change") == 120);
    }
    {
        // It stops itself, and does no more lines.
        ScriptWorld w =
            world({addOne, command(kRun, {{5, 4}}), command(kRun, {{0xa, 6}}), setInt(variable(2), kPlus, number(1))});
        ScriptObject &o = w.machine->boot(*w.templates.find("One"));
        CHECK(after(w, o, "") == 100 && after(w, o, "Change") == 100);
        CHECK(after(w, o, "Go") == 200);
    }
}

// A machine put back in the middle of a wait goes on from there, without the objects that aren't saved.
void testKept(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({{kObjectID, join({{0x43}, number(2)})}});
    s.names.push_back({"Main", kRun, 0, 5}); // 4: a thread, and its first state's name
    s.names.push_back({"Begin", kState, 0, 4});
    s.threads = {{"Main",
                  {{"Begin",
                    {setInt(variable(0), kPlus, number(1)), command(kWait, {number(2)}),
                     setInt(variable(1), kPlus, number(1)), command(kWaitForever, {})}}}}};
    const std::vector<MadeUpObject> objects = {{"One", property("id", "0 0 1") + property("bootThread", "4"), s}};
    ScriptWorld w(dir, objects);
    const uint32_t one = w.machine->boot(*w.templates.find("One")).id;
    ScriptObject &two = w.machine->boot(*w.templates.find("One"));
    const uint32_t unsaved = two.id;
    CHECK(unsaved == 2 && w.machine->call(two, "Go") && two.unsaved);
    for (int i = 0; i < ScriptMachine::kStepsAFrame; ++i)
        w.machine->step();

    const auto kept = [](ScriptWorld &of) {
        MemoryWriteStream out;
        Serializer to(nullptr, &out);
        Snapshot s(to);
        s(of.templates, *of.machine);
        return out.data();
    };
    ScriptWorld again(dir, objects);
    MemoryReadStream in(kept(w));
    Serializer from(&in, nullptr);
    Snapshot back(from);
    back(again.templates, *again.machine);
    CHECK(!back.failed() && again.machine->object(one) && !again.machine->object(unsaved));
    CHECK(again.machine->steps() == w.machine->steps());
    for (int i = 0; i < 2 * ScriptMachine::kStepsAFrame; ++i) {
        w.machine->step();
        again.machine->step();
        CHECK(again.value(*again.machine->object(one), "B") == w.value(*w.machine->object(one), "B"));
    }
    CHECK(again.value(*again.machine->object(one), "A") == 1 && again.value(*again.machine->object(one), "B") == 1);
}

void testInherited(const std::filesystem::path &dir) {
    MadeUpScript parent = withGo({setInt(variable(0), kPlus, number(1)), setInt(variable(1), kPut, number(6))});
    parent.variables[2].value = 20;
    MadeUpScript child;
    child.names = {{"C", kVariable, kInt}, {"E", kVariable, kInt}};
    child.variables = {{"C", kInt, 30}, {"E", kInt, 40}};
    child.messages = {
        {{}, {"Go", {command(kCallParent, {}), command(kCallParent, {}), setInt(variable(0), kPlus, number(1))}}}};
    // Its parent's id is short: the numbers left out are its own.
    ScriptWorld w(dir, {{"Kinds/Parent", property("id", "3 0 1"), parent},
                        {"Kinds/Child", property("id", "3 0 2") + property("inheritID", "0 0 1"), child}});
    const ScriptTemplate *is = w.templates.find("Kinds/Child");
    CHECK(is && is->parent() == w.templates.find("Kinds/Parent") && is->isA(*is->parent()));
    CHECK(!is->parent()->isA(*is) && is->name() == "Child");
    ScriptObject &o = w.machine->boot(*is);
    CHECK(w.value(o, "C") == 30 && w.value(o, "E") == 40);
    CHECK(w.machine->call(o, "Go"));
    CHECK(w.value(o, "A") == 2 && w.value(o, "B") == 6 && w.value(o, "C") == 31);
}

void testObjects(const std::filesystem::path &dir) {
    MadeUpScript other = withGo({setInt(variable(0), kPut, argument(0))});
    MadeUpScript s = withGo({});
    s.references = {5, 2};
    s.names.push_back({"Made", kVariable, kObjectID}); // 4
    s.names.push_back({"Go", kMessageArgument, 0});    // 5
    // An ObjectID's value is which of the references it's for.
    s.variables.push_back({"Made", kObjectID, 1});
    s.messages = {{{}, {"Make", {command(kRun, {{0x11}, variable(4), {5}, number(8), number(0)})}}},
                  {{}, {"Unmake", {command(kRun, {{0x19}, variable(4)})}}},
                  {{},
                   {"Ask",
                    {command(kIf, {{2, 2}, variable(4), operation(kObjectID, 0x10f)}),
                     setInt(variable(0), kPlus, number(1)), command(kEndIf, {{0, 0}})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}, {"Two", property("id", "0 0 2"), other}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Ask") && w.value(o, "A") == 0);
    CHECK(w.machine->call(o, "Make") && w.machine->call(o, "Ask") && w.value(o, "A") == 1);
    ScriptObject *made = w.machine->object(w.value(o, "Made", kObjectID));
    CHECK(made && made->is->name() == "Two" && w.value(*made, "A") == 8 && w.machine->objects().size() == 2);
    CHECK(w.machine->call(o, "Unmake") && w.machine->call(o, "Ask") && w.value(o, "A") == 1);
    // It isn't stopped by that line of its own.
    o.data[o.is->slot(kVariable, kObjectID, "Made")->offset] = o.id;
    CHECK(w.machine->call(o, "Unmake") && w.machine->objects().size() == 1 && !o.stopped);
    CHECK(w.machine->unsupported().empty());
}

// What every PC in a game between players has, on two machines.
void testShared(const std::filesystem::path &dir) {
    constexpr int32_t kMost = 1 << 20;
    // The mark's own draw, one without it, and each frame counted.
    MadeUpLine marked = setInt(variable(0), 0x82, number(kMost));
    marked.inStep = true;
    MadeUpScript other = withGo({setInt(variable(3), kPut, argument(0))});
    other.names.push_back({"Main", kRun, 0, 5});
    other.names.push_back({"Begin", kState, 0, 4});
    other.threads = {
        {"Main",
         {{"Begin",
           {command(kLoopForever, {}), marked, setInt(variable(1), 0x82, number(kMost)),
            setInt(variable(2), kPlus, number(1)), command(kWait, {number(1)}), command(kEndLoop, {{0}})}}}}};
    MadeUpScript s = withGo({});
    s.references = {5, 2};
    s.names.push_back({"Made", kVariable, kObjectID}); // 4
    s.names.push_back({"Go", kMessageArgument, 0});    // 5
    s.variables.push_back({"Made", kObjectID, 1});
    s.messages = {{{}, {"Make", {command(kRun, {{0x28}, variable(4)})}}},
                  {{}, {"Tell", {command(kMessageArgument, {{0x14}, variable(4), {5}, number(8), number(0)})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s},
                        {"Two", property("id", "0 0 2") + property("bootThread", "4"), other}});
    ScriptMachine &a = *w.machine;
    ScriptMachine b(w.templates, 99);
    std::vector<ScriptOrder> orders;
    const auto frame = [&](ScriptMachine &m) {
        for (int i = 0; i < ScriptMachine::kStepsAFrame; ++i)
            m.step();
    };
    const auto made = [&](ScriptMachine &m, const ScriptObject &from) {
        ScriptObject *o = m.object(w.value(from, "Made", kObjectID));
        CHECK(o != nullptr);
        return o;
    };
    ScriptObject &inA = a.boot(*w.templates.find("One"));
    // Something only this PC has, so that their own objects' numbers aren't the same.
    b.boot(*w.templates.find("One"));
    ScriptObject &inB = b.boot(*w.templates.find("One"));
    // With no game between players it's one like the others, and told at once.
    CHECK(a.call(inA, "Make") && !made(a, inA)->isShared() && a.call(inA, "Tell"));
    frame(a);
    CHECK(w.value(*made(a, inA), "D") == 8);
    for (ScriptMachine *m : {&a, &b}) {
        m->startSharing(7);
        m->sendOrder = [&](const ScriptOrder &order) { orders.push_back(order); };
    }
    CHECK(a.call(inA, "Make") && b.call(inB, "Make"));
    ScriptObject &one = *made(a, inA);
    ScriptObject &two = *made(b, inB);
    CHECK(one.isShared() && one.id == two.id && a.objects().back() == &one);
    for (int i = 0; i < 3; ++i) {
        frame(a);
        frame(b);
        CHECK(w.value(one, "A") == w.value(two, "A") && w.value(one, "B") != w.value(two, "B"));
    }
    CHECK(a.sharedSum() == b.sharedSum());
    // A message to it waits to be given to all.
    CHECK(a.call(inA, "Tell") && orders.size() == 1);
    frame(a);
    CHECK(w.value(one, "D") == 0);
    a.giveOrder(orders[0]);
    b.giveOrder(orders[0]);
    b.giveOrder({two.id, "None such", {}});
    frame(a);
    frame(b);
    CHECK(w.value(one, "D") == 8 && w.value(two, "D") == 8);
    // While another PC is waited for it stands still, and so does the clock.
    ScriptObject &own = a.boot(*w.templates.find("Two"));
    bool goes = false;
    a.beforeFrame = [&] { return goes; };
    const uint32_t count = w.value(one, "C");
    const uint64_t steps = a.steps();
    a.giveOrder(orders[0]);
    one.data[one.is->slot(kVariable, kInt, "D")->offset] = 0;
    frame(a);
    frame(a);
    CHECK(w.value(one, "C") == count && w.value(own, "C") == 2 && a.steps() == steps && w.value(one, "D") == 0);
    goes = true;
    frame(a);
    CHECK(w.value(one, "C") == count + 1 && w.value(own, "C") == 3 && w.value(one, "D") == 8);
    // The next game's are numbered from the first again.
    const uint32_t id = one.id;
    a.startSharing(7);
    CHECK(!a.object(id) && a.call(inA, "Make") && made(a, inA)->id == id);
    a.stopSharing();
    CHECK(a.object(id) && a.call(inA, "Make") && !made(a, inA)->isShared());
}

void testEvents(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.names.push_back({"Word", kStructure, kString}); // 4
    s.structures = {{"Word", kString}};
    // A key's character is a Char by the event's own word, so it joins as one.
    s.events = {{kEventKeyAscii,
                 {"Typed",
                  {command(kSet, {structure(4),
                                  operation(kString, 0x119),
                                  {1},
                                  part(kEventFunction, 10),
                                  {0},
                                  number(0),
                                  operation(kString, 0xa)})}}},
                {kEventUpdate, {"Each", {setInt(variable(0), kPlus, number(1))}}},
                // After the updates, whatever their order in the file.
                {kEventFire, {"Shoot", {setInt(variable(1), kPut, variable(0))}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    for (const char c : {'H', 'i'})
        w.machine->event(kEventKeyAscii, {{10, {kChar, {uint32_t(c)}}}});
    const ScriptSlot *slot = o.is->slot(kStructure, kString, "Word");
    CHECK(slot && w.machine->string(&o.data[slot->offset]) == "Hi");
    for (int i = 0; i < 2 * ScriptMachine::kStepsAFrame; ++i)
        w.machine->step();
    CHECK(w.value(o, "A") == 2 && w.value(o, "B") == 2);
}

void testCommands(const std::filesystem::path &dir) {
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"),
                         withGo({command(0x3e0, {{0x10002}, variable(0), number(6)}), command(0x3e0, {{0x3}}),
                                 command(0x3e0, {{0x3}})})}});
    w.machine->setCommand(0x3e0, 0x10002, [](ScriptCall &c) { *c.at(0) = c.bits(3) * 7; });
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Go"));
    CHECK(w.value(o, "A") == 42);
    // What nobody does is counted, and passed over.
    CHECK(w.machine->unsupported().size() == 1 && w.machine->unsupported().begin()->second == 2);
}

void testNumbers(const std::filesystem::path &dir) {
    const auto after = [&](int32_t from, uint32_t which, int32_t with) {
        return gone(dir, {setInt(variable(1), kPut, number(from)), setInt(variable(1), which, number(with))}) / 1000000;
    };
    CHECK(after(7, 0x3c, 2) == 5 && after(7, kTimes, 3) == 21 && after(7, 0x50, 2) == 3 && after(7, 0x5a, 4) == 3);
    // By 0 gives 0.
    CHECK(after(7, 0x50, 0) == 0 && after(7, 0x5a, 0) == 0);
    // Towards 20 by 6, then by no more than half of what's left.
    const auto towards = [&](int32_t from, uint32_t which) {
        return gone(dir, {setInt(variable(1), kPut, number(from)),
                          command(kSet, {variable(1), operation(kInt, which), number(20), number(6),
                                         operation(kInt, 0xa)})}) /
               1000000;
    };
    CHECK(towards(10, 0x96) == 16 && towards(18, 0x96) == 20 && towards(30, 0x96) == 24);
    CHECK(towards(10, 0x9b) == 15 && towards(0, 0x9b) == 6);
    // The same numbers by chance, on every system.
    CHECK(gone(dir, {setInt(variable(1), 0x82, number(100)), setInt(variable(2), 0x82, number(100)),
                     setInt(variable(3), 0x82, number(100))}) == kExpectedDraws);
}

// The ObjectID commands that the tests use.
enum : uint32_t { kNewContext = 0x28, kEndContext = 0x32, kOnPauseClock = 0x3c, kSleepNow = 0x46, kWake = 0x4b };

void testContexts(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.references = {5, 2};
    s.names.push_back({"Me", kVariable, kObjectID});   // 4
    s.names.push_back({"Made", kVariable, kObjectID}); // 5
    s.variables.push_back({"Me", kObjectID, 0});
    s.variables.push_back({"Made", kObjectID, 1});
    const auto tell = [](uint32_t which) { return MadeUpLine{kObjectID, join({{which}, variable(4)})}; };
    s.messages = {{{}, {"New", {tell(kNewContext)}}},   {{}, {"Make", {command(kRun, {{0x11}, variable(5), {0}})}}},
                  {{}, {"End", {tell(kEndContext)}}},   {{}, {"Clock", {tell(kOnPauseClock)}}},
                  {{}, {"Sleep", {tell(kSleepNow)}}},   {{}, {"Wake", {tell(kWake)}}},
                  {{}, {"Pause", {{kSystem, {0x19}}}}}, {{}, {"Resume", {{kSystem, {0x1a}}}}}};
    s.events = {{kEventUpdate, {"Each", {setInt(variable(0), kPlus, number(1))}}}};
    MadeUpScript other = withGo({});
    other.events = s.events;
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}, {"Two", property("id", "0 0 2"), other}});
    ScriptMachine &m = *w.machine;
    const auto frames = [&m](int n) {
        for (int i = 0; i < n * ScriptMachine::kStepsAFrame; ++i)
            m.step();
    };
    const auto boot = [&] {
        ScriptObject &o = m.boot(*w.templates.find("One"));
        o.data[o.is->slot(kVariable, kObjectID, "Me")->offset] = o.id;
        return &o;
    };
    ScriptObject *o = boot();
    frames(1);
    CHECK(m.call(*o, "Sleep"));
    frames(2);
    CHECK(w.value(*o, "A") == 1 && m.call(*o, "Wake"));
    // Paused, only what's made for it goes on, and it no longer does after.
    ScriptObject *menu = boot();
    CHECK(m.call(*menu, "Clock") && m.call(*o, "Pause"));
    frames(3);
    const uint32_t whilePaused = w.value(*menu, "A");
    CHECK(w.value(*o, "A") <= 2 && whilePaused >= 2 && m.call(*o, "Resume"));
    frames(3);
    CHECK(w.value(*o, "A") >= 3 && w.value(*menu, "A") <= whilePaused + 1);
    // What one makes is in its context, and ends with it.
    CHECK(m.call(*o, "New") && m.call(*o, "Make") && m.objects().size() == 3 && m.call(*o, "End"));
    frames(1);
    CHECK(m.objects().size() == 1 && m.objects()[0] == menu && m.unsupported().empty());
}

void testFlags(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.flags = {{"Kind", {"None", "Tank", "Plane"}}, {"Side", {"Ours", "Theirs"}}};
    s.names.push_back({"Marks", kStructure, kTemplateFlags}); // 4
    s.names.push_back({"Side", kTemplateFlag, 0});            // 5
    s.names.push_back({"Kind", kTemplateFlag, 0});            // 6
    s.structures = {{"Marks", kTemplateFlags}};
    const auto mark = [](uint32_t which, const Words &with) {
        return MadeUpLine{kSet,
                          join({structure(4), operation(kTemplateFlags, which), with, operation(kTemplateFlags, 0xa)})};
    };
    s.messages = {{{},
                   {"Go",
                    {mark(0x114, part(kTemplateFlag, 6, 3)),
                     mark(0x115, part(kTemplateFlag, 5, 2)),
                     {kSet, join({structure(4), operation(kTemplateFlags, 0x104)})}}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    const ScriptTemplate *is = w.templates.find("One");
    CHECK(is && is->flag("Side") && !is->flag("Other"));
    const ScriptFlag kind = *is->flag("Kind");
    const ScriptFlag side = *is->flag("Side");
    CHECK((kind.mask & side.mask) == 0 && kind.word == 0 && side.word == 0);
    ScriptObject &o = w.machine->boot(*is);
    CHECK(w.machine->call(o, "Go") && w.machine->unsupported().empty());
    CHECK((o.flags[0] & kind.mask) == 2u << kind.shift && (o.flags[0] & side.mask) == 1u << side.shift);
}

void testFindMarked(const std::filesystem::path &dir) {
    constexpr uint32_t kFindMarked = 0xc;
    MadeUpScript s = withGo({});
    s.flags = {{"Kind", {"None", "Tank", "Plane"}}};
    s.names.push_back({"Marks", kStructure, kTemplateFlags}); // 4
    s.names.push_back({"Kind", kTemplateFlag, 0});            // 5
    s.names.push_back({"Found", kVariable, kObjectID});       // 6
    s.variables.push_back({"Found", kObjectID, 0});
    s.structures = {{"Marks", kTemplateFlags}};
    s.references = {1};
    const auto find = [](uint32_t way) {
        return MadeUpLine{kObjectID, join({{kFindMarked}, {0}, variable(6), structure(4), {way}})};
    };
    s.messages = {{{},
                   {"Mark",
                    {{kSet, join({structure(4), operation(kTemplateFlags, 0x114), part(kTemplateFlag, 5, 3),
                                  operation(kTemplateFlags, 0xa)})},
                     {kSet, join({structure(4), operation(kTemplateFlags, 0x104)})}}}},
                  {{}, {"First", {find(0)}}},
                  {{}, {"Next", {find(2)}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptMachine &m = *w.machine;
    const ScriptTemplate *is = w.templates.find("One");
    CHECK(is && is->flag("Kind"));
    ScriptObject &o = m.boot(*is);
    CHECK(m.call(o, "Mark"));
    const std::array<uint32_t, 2> kinds = {o.flags[0], o.flags[1]};
    const uint32_t *marks = &o.data[o.is->slot(kStructure, kTemplateFlags, "Marks")->offset];
    CHECK(isMarked(o, marks));
    // Only the two marked as tanks are found, the one that asks among them.
    ScriptObject &other = m.boot(*is);
    ScriptObject &last = m.boot(*is);
    CHECK(!isMarked(other, marks));
    last.flags = o.flags;
    CHECK(o.flags[0] == kinds[0] && m.call(o, "First") && w.value(o, "Found", kObjectID) == o.id);
    CHECK(m.call(o, "Next") && w.value(o, "Found", kObjectID) == last.id);
    CHECK(m.call(o, "Next") && w.value(o, "Found", kObjectID) == 0 && m.unsupported().empty());
}

void testPositions(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.names.push_back({"Where", kStructure, kPosition}); // 4
    s.names.push_back({"From", kStructure, kVector});    // 5
    s.structures = {{"Where", kPosition}, {"From", kVector}};
    const auto work = [](uint32_t which) {
        return MadeUpLine{kSet, join({structure(4), operation(kPosition, which)})};
    };
    s.messages = {
        {{},
         {"Go", {{kSet, join({structure(4), operation(kPosition, 0x10a), structure(5), operation(kPosition, 0xa)})}}}},
        {{}, {"Next", {work(0x110)}}}};
    s.events = {{kEventDraw, {"Each", {work(0x111)}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    uint32_t *from = &o.data[o.is->slot(kStructure, kVector, "From")->offset];
    uint32_t *at = &o.data[o.is->slot(kStructure, kPosition, "Where")->offset];
    from[0] = std::bit_cast<uint32_t>(4.0f);
    CHECK(w.machine->call(o, "Go"));
    // Its first angle goes from just under a turn to just over none, the short way.
    at[9] = at[10] = uint32_t(-0x100);
    at[0] = std::bit_cast<uint32_t>(8.0f);
    CHECK(w.machine->call(o, "Next"));
    at[9] = 0x100;
    CHECK(w.machine->call(o, "Next"));
    at[3] = std::bit_cast<uint32_t>(8.0f);
    at[6] = std::bit_cast<uint32_t>(4.0f);
    w.machine->draw(0.5f);
    CHECK(std::bit_cast<float>(at[39]) == 6 && at[12] == 0 && w.machine->unsupported().empty());
}

void testScaledPoints(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.names.push_back({"Spot", kStructure, kPoint}); // 4
    s.names.push_back({"Half", kStructure, kPoint}); // 5
    s.names.push_back({"Speed", kVariable, kFloat}); // 6
    s.structures = {{"Spot", kPoint}, {"Half", kPoint}};
    s.variables.push_back({"Speed", kFloat, std::bit_cast<uint32_t>(-31.5f)});
    s.messages = {
        {{},
         {"Go",
          {{kSet, join({structure(4), operation(kPoint, 0x11e), number(7), number(-7), operation(kPoint, 0xa)})},
           {kSet, join({structure(5), operation(kPoint, 0x5), structure(4), operation(kPoint, 0x65), number(0.5f)})},
           {kSet, join({structure(4), operation(kPoint, 0x6e), number(0.25f)})},
           // Between two limits, the higher of them first.
           {kSet, join({variable(6), operation(kFloat, 0x114), number(20.0f), number(-20.0f)})}}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Go") && w.machine->unsupported().empty());
    const auto at = [&](const char *name, uint32_t word) {
        return int32_t(w.value(o, name, kPoint, kStructure, word));
    };
    CHECK(at("Spot", 0) == 28 && at("Spot", 1) == -28 && at("Half", 0) == 3 && at("Half", 1) == -3);
    CHECK(std::bit_cast<float>(w.value(o, "Speed", kFloat)) == -20);
}

void testFirstValues(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.names.push_back({"Turned", kStructure, kTransformation}); // 4
    s.names.push_back({"After", kStructure, kVector});          // 5
    s.names.push_back({"Least", kVariable, kFloat});            // 6
    s.names.push_back({"Some", kVariable, kInt});               // 7
    s.names.push_back({"Shares", kArray, kFloat});              // 8
    s.structures = {{"Turned", kTransformation}, {"After", kVector}};
    s.variables.push_back({"Least", kFloat, std::bit_cast<uint32_t>(5.0f)});
    s.variables.push_back({"Some", kInt, 3});
    s.arrays = {{"Shares", kFloat, 7, std::bit_cast<uint32_t>(0.5f)}};
    s.messages = {{{},
                   {"Go",
                    {{kSet, join({structure(5), operation(kVector, 0x10b), number(1.0f), number(2.0f), number(3.0f)})},
                     // Only as long as it is: what comes after it stays.
                     {kSet, join({structure(4), operation(kTransformation, 0x10a)})},
                     // A limit below 0 is as 0.
                     {kSet, join({variable(6), operation(kFloat, 0x94), number(-2.0f)})}}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Go") && w.machine->unsupported().empty());
    const auto at = [&](const char *name, uint32_t type, uint32_t kind, uint32_t word) {
        return std::bit_cast<float>(w.value(o, name, type, kind, word));
    };
    CHECK(at("Turned", kTransformation, kStructure, 0) == 1 && at("Turned", kTransformation, kStructure, 1) == 0);
    CHECK(at("After", kVector, kStructure, 0) == 1 && at("After", kVector, kStructure, 2) == 3);
    CHECK(at("Least", kFloat, kVariable, 0) == 0);
    CHECK(w.value(o, "Shares", kFloat, kArray, 0) == 3 && at("Shares", kFloat, kArray, 1) == 0.5f &&
          at("Shares", kFloat, kArray, 3) == 0.5f);
}

void testText(const std::filesystem::path &dir) {
    MadeUpScript s = withGo({});
    s.names.push_back({"Word", kStructure, kString}); // 4
    s.names.push_back({"Spot", kStructure, kPoint});  // 5
    s.names.push_back({"Box", kStructure, kRect});    // 6
    s.structures = {{"Word", kString}, {"Spot", kPoint}, {"Box", kRect}};
    s.messages = {{{},
                   {"Join",
                    {command(kSet, {structure(4),
                                    operation(kString, 0x114),
                                    {1},
                                    number(3),
                                    {3},
                                    number(4),
                                    {5},
                                    number(-1),
                                    {0},
                                    number(0),
                                    operation(kString, 0xa)})}}},
                  // The point goes before the operator, the rectangle after it; its
                  // right and bottom edges aren't in it.
                  {{},
                   {"Ask",
                    {command(kIf, {{2, 2}, structure(5), operation(kRect, kHasPoint), structure(6)}),
                     setInt(variable(0), kPlus, number(1)), command(kEndIf, {{0, 0}})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    CHECK(w.machine->call(o, "Join"));
    CHECK(w.machine->string(&o.data[o.is->slot(kStructure, kString, "Word")->offset]) == "3, 4:  -1");
    uint32_t *spot = &o.data[o.is->slot(kStructure, kPoint, "Spot")->offset];
    uint32_t *box = &o.data[o.is->slot(kStructure, kRect, "Box")->offset];
    for (const uint32_t side : {10u, 10u, 20u, 20u})
        *box++ = side;
    for (const uint32_t at : {9u, 10u, 19u, 20u}) {
        spot[0] = at;
        spot[1] = 15;
        CHECK(w.machine->call(o, "Ask"));
    }
    CHECK(w.value(o, "A") == 2 && w.machine->unsupported().empty());
}

void testAngles(const std::filesystem::path &) {
    CHECK(std::abs(sineOf(0x4000) - 1) < 1e-4f && std::abs(cosineOf(0x8000) + 1) < 1e-4f);
    CHECK(sineOf(-0x4000) == sineOf(0xc000) && std::abs(sineOf(0x10000)) < 1e-4f);
    CHECK(std::abs(angleOf(1, 0) - 0x4000) <= 16 && std::abs(angleOf(0, 1)) <= 16);
    const std::array<float, 9> still = turned(0, 0, 0);
    for (size_t i = 0; i < still.size(); ++i)
        CHECK(std::abs(still[i] - (i % 4 == 0 ? 1.0f : 0.0f)) < 1e-4f);
}

void testDamaged(const std::filesystem::path &dir) {
    // Whatever a script says, running it ends, and touches nothing it shouldn't.
    MadeUpScript s = withGo({command(kLoopVar, {{3}, variable(0), number(3)}), setInt(variable(1), kPlus, argument(7)),
                             command(kEndLoop, {{0}}), command(kSwitch, {{6u << 16 | 4}, variable(1)}),
                             command(kCase, {{6u << 16 | 5, 6}, number(12)}), setInt(variable(2), kPut, number(1)),
                             command(kEndSwitch, {{0}}), command(kMessageArgument, {{0xf, 4}, number(1), number(2)})});
    s.names.push_back({"Go", kMessageArgument, 0});
    const Bytes whole = makeScript(s);
    const std::string id = property("id", "0 0 1");
    int run = 0;
    eachDamaged(whole, 400, [&](const std::vector<uint8_t> &data) {
        Script script;
        if (readScript(data, script))
            return;
        const std::filesystem::path file = dir / "damaged.rpk";
        writeFile(file, makeRpk({{"One/info.pro", id}, {"One/code.bin", std::string(data.begin(), data.end())}}));
        RpkArchive archive;
        ScriptTemplates templates;
        if (archive.open(file) || templates.open(archive))
            return;
        const ScriptTemplate *is = templates.find("One");
        if (!is)
            return;
        ScriptMachine machine(templates);
        ScriptObject &o = machine.boot(*is);
        uint32_t first = 3;
        uint32_t second = 4;
        machine.call(o, "Go", {&first, &second});
        machine.step();
        ++run;
    });
    CHECK(run > 0);
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.machine", {{"branches", testBranches},
                                                                {"loops", testLoops},
                                                                {"switch", testSwitch},
                                                                {"arguments", testArguments},
                                                                {"threads", testThreads},
                                                                {"ended_threads", testEndedThreads},
                                                                {"kept", testKept},
                                                                {"inherited", testInherited},
                                                                {"objects", testObjects},
                                                                {"shared", testShared},
                                                                {"events", testEvents},
                                                                {"commands", testCommands},
                                                                {"numbers", testNumbers},
                                                                {"contexts", testContexts},
                                                                {"flags", testFlags},
                                                                {"find marked", testFindMarked},
                                                                {"positions", testPositions},
                                                                {"first values", testFirstValues},
                                                                {"scaled points", testScaledPoints},
                                                                {"text", testText},
                                                                {"angles", testAngles},
                                                                {"damaged", testDamaged}});
