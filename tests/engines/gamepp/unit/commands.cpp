// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commands of the game's libraries: what's saved, games between players, an angle.
//
//   reluva-tests gamepp.unit.commands

#include "engines/gamepp/commands/session.h"
#include "engines/gamepp/commands/settings.h"
#include "engines/gamepp/game_files.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

#include <bit>
#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

void testSaved(const std::filesystem::path &dir) {
    const std::filesystem::path file = dir / "new" / "one.sfe";
    SavedValues out;
    out.create(file, "Ann");
    out.writeBool(true);
    out.writeNumber(0xfffffffe);
    out.writeString("");
    CHECK(!out.close());
    std::vector<uint8_t> data;
    CHECK(readFile(file, data));
    CHECK(data == (std::vector<uint8_t>{3, 0, 0, 0, 'A', 'n', 'n', 1, 0xfe, 0xff, 0xff, 0xff, 0, 0, 0, 0}));
    SavedValues in;
    in.open(file);
    CHECK(in.readBool() && in.readNumber() == 0xfffffffe && in.readString().empty());
    // Past its end, and in a file there isn't, all's 0; and nothing's written.
    CHECK(!in.readBool() && in.readNumber() == 0 && in.readString().empty() && !in.close());
    in.open(dir / "none");
    CHECK(in.readNumber() == 0 && in.readString().empty());
    // A length past the end is as much as there is.
    writeFile(file, {0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 'x'});
    in.open(file);
    CHECK(in.readString() == "x");
}

MadeUpLine command(uint32_t number, std::initializer_list<Words> parts) {
    return {kNetwork, join({{number}, join(parts)})};
}

void testSession(const std::filesystem::path &dir) {
    MadeUpScript s;
    // The events' order, a digit each: starting 1, a player 2, a request 3, a change 4, the end 5.
    s.names = {{"Order", kVariable, kInt},    {"Value", kVariable, kInt}, {"Player", kVariable, kInt},
               {"Name", kStructure, kString}, {"Is", kVariable, kBool},   {"Slot", kVariable, kInt}};
    s.variables = {{"Order", kInt, 0}, {"Value", kInt, 0}, {"Player", kInt, 0}, {"Is", kBool, 0}, {"Slot", kInt, 0}};
    s.structures = {{"Name", kString}};
    const auto note = [](int32_t digit) {
        return std::vector<MadeUpLine>{setInt(variable(0), 0x46, number(10)), setInt(variable(0), 0x32, number(digit))};
    };
    const Words sentName = part(kEventFunction, 20);
    const Words sentValue = part(kEventFunction, 30);
    auto request = note(3);
    // The scripts answer a request by approving it.
    request.push_back(command(0x6400c9, {sentName, sentValue}));
    auto change = note(4);
    change.push_back(command(0x6400c5, {structure(3), variable(1)}));
    s.events = {{16, {"Starting", note(1)}},
                {18, {"Player", note(2)}},
                {21, {"Request", request}},
                {32, {"Change", change}},
                {27, {"End", note(5)}}};
    s.messages = {{{}, {"Begin", {command(0xa000d, {structure(3), structure(3), number(4)})}}},
                  {{}, {"Ask", {command(0x6400c3, {structure(3), number(77)})}}},
                  {{},
                   {"Slots",
                    {command(0x2800cb, {number(3), variable(4), variable(2)}),
                     command(0x2800cb, {number(4), variable(5), variable(2)}), command(0x280098, {variable(2)})}}},
                  {{}, {"Start", {command(0x23000a, {}), command(0x23000a, {})}}},
                  {{}, {"End", {command(0x23001e, {}), command(0x23001e, {}), command(0xa000e, {variable(4)})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptMachine &m = *w.machine;
    SessionCommands session(m);
    ScriptObject &o = m.boot(*w.templates.find("One"));
    m.setString(&o.data[o.is->slot(kStructure, kString, "Name")->offset], "map");
    const auto call = [&](const char *message) {
        CHECK(m.call(o, message));
        session.update();
    };
    call("Ask"); // without a session, nothing
    CHECK(w.value(o, "Order") == 0);
    call("Begin");
    call("Ask");
    CHECK(w.value(o, "Order") == 234 && w.value(o, "Value") == 77);
    call("Slots");
    CHECK(w.value(o, "Is", kBool) == 1 && w.value(o, "Slot") == 0 && w.value(o, "Player") == 1);
    call("Start");
    CHECK(w.value(o, "Order") == 234);
    m.step(); // it starts with a frame
    CHECK(w.value(o, "Order") == 2341);
    call("End");
    CHECK(w.value(o, "Order") == 23415 && w.value(o, "Is", kBool) == 0 && m.unsupported().empty());
}

void testSine(const std::filesystem::path &dir) {
    MadeUpScript s;
    s.names = {{"Angle", kVariable, kFloat}};
    s.variables = {{"Angle", kFloat, 0}};
    s.messages = {{{}, {"Half", {command(0x6e0028, {number(0.5f), variable(0)})}}},
                  {{}, {"Beyond", {command(0x6e0028, {number(-2.0f), variable(0)})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    const GameFiles files;
    const SettingsCommands settings(*w.machine, files, dir / "save");
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    const auto angle = [&](const char *message) {
        CHECK(w.machine->call(o, message));
        return std::bit_cast<float>(w.value(o, "Angle", kFloat));
    };
    CHECK(std::abs(angle("Half") - 0.5235988f) < 1e-6f);
    CHECK(std::abs(angle("Beyond") + 1.5707964f) < 1e-6f && w.machine->unsupported().empty());
}

// Two PCs, by the commands alone: one hosts, the other finds it, and they talk and play.
void testBetweenPeople(const std::filesystem::path &dir) {
    MadeUpScript s;
    s.names = {{"Found", kVariable, kInt},  {"Chats", kVariable, kInt},    {"Who", kVariable, kInt},
               {"Is", kVariable, kBool},    {"Text", kStructure, kString}, {"Name", kStructure, kString},
               {"Players", kVariable, kInt}};
    s.variables = {{"Found", kInt, 0}, {"Chats", kInt, 0}, {"Who", kInt, 0}, {"Is", kBool, 0}, {"Players", kInt, 0}};
    s.structures = {{"Text", kString}, {"Name", kString}};
    s.events = {{24, {"Found", {setInt(variable(0), 0x5, part(kEventFunction, 10))}}}};
    s.messages = {
        {{}, {"Host", {command(0xa001e, {structure(4), structure(4), number(4)})}}},
        {{}, {"Look", {command(0xa001f, {structure(4), structure(5)})}}},
        {{}, {"Join", {command(0xa0034, {variable(0)})}}},
        {{}, {"Say", {command(0x2800b0, {number(1), structure(4)})}}},
        {{},
         {"Read",
          {command(0x2800b1, {variable(1)}), command(0x2800b2, {number(0), variable(2), structure(5), structure(4)}),
           command(0x280096, {variable(6)}), command(0xa000f, {variable(3)})}}},
        {{}, {"Start", {command(0x23000a, {})}}},
        {{}, {"Quit", {command(0x280019, {})}}},
        {{}, {"Started", {command(0x230014, {variable(3)})}}},
        {{}, {"Fill", {command(0x5a0005, {structure(5), structure(4), structure(5), number(0), number(0)})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    ScriptMachine &a = *w.machine;
    ScriptMachine b(w.templates);
    SessionCommands hosts(a);
    SessionCommands joins(b);
    ScriptObject &one = a.boot(*w.templates.find("One"));
    ScriptObject &two = b.boot(*w.templates.find("One"));
    const auto string = [&](ScriptObject &o, const char *name) -> uint32_t * {
        return &o.data[o.is->slot(kStructure, kString, name)->offset];
    };
    const auto run = [&](int steps) {
        for (int i = 0; i < steps; ++i) {
            hosts.update();
            a.step();
            joins.update();
            b.step();
        }
    };
    // There's no TCP/IP without a network.
    CHECK(a.call(one, "Read") && w.value(one, "Is", kBool) == 0);
    a.setString(string(one, "Text"), "Ann");
    CHECK(a.call(one, "Host"));
    run(4);
    CHECK(!hosts.game().isIn());
    const auto network = net::LoopbackNetwork::create();
    const NetAccess access{[&](uint16_t port) { return network->open(port); }, nullptr};
    hosts.setAccess(access, 1);
    joins.setAccess(access, 1);
    CHECK(a.call(one, "Read") && w.value(one, "Is", kBool) == 1);
    CHECK(a.call(one, "Host"));
    b.setString(string(two, "Text"), "Bob");
    b.setString(string(two, "Name"), "127.0.0.1");
    CHECK(b.call(two, "Look"));
    run(40);
    CHECK(w.value(two, "Found") != 0 && b.call(two, "Join"));
    run(40);
    CHECK(joins.isBetweenPeople() && b.call(two, "Say"));
    run(20);
    CHECK(a.call(one, "Read") && w.value(one, "Chats") == 1 && w.value(one, "Who") == 2 &&
          w.value(one, "Players") == 2);
    CHECK(a.string(string(one, "Name")) == "Bob" && a.string(string(one, "Text")) == "Bob");
    CHECK(a.call(one, "Start"));
    run(40);
    CHECK(b.call(two, "Started") && w.value(two, "Is", kBool) == 1 && b.isSharing() && joins.game().frame() > 4);
    CHECK(hosts.game().framesApart() == 0 && b.call(two, "Quit"));
    run(40);
    CHECK(b.call(two, "Started") && w.value(two, "Is", kBool) == 0 && hosts.game().agreed().players.size() == 1);
    // What's put in a text goes where its "$" and number are.
    a.setString(string(one, "Text"), "$0's $x$5game$");
    a.setString(string(one, "Name"), "Ann");
    CHECK(a.call(one, "Fill") && a.string(string(one, "Name")) == "Ann's x5game");
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.commands", {{"saved", testSaved},
                                                                 {"arcsine", testSine},
                                                                 {"session", testSession},
                                                                 {"between people", testBetweenPeople}});
