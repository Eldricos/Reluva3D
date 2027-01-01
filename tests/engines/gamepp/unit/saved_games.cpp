// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Saved games: that what's kept goes on as it would have, and the files
// the scripts list them by.
//
//   reluva-tests gamepp.unit.saved_games

#include "common/stream.h"
#include "engines/gamepp/commands/saved_games.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/emitter.h"

#include "tests/engines/gamepp/scripts.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::gamepp;
using namespace reluva::test;

namespace {

template<typename... Values>
std::vector<uint8_t> keptOf(Values &...values) {
    MemoryWriteStream out;
    Serializer to(nullptr, &out);
    Snapshot s(to);
    s(values...);
    return out.data();
}

template<typename... Values>
bool putBack(const std::vector<uint8_t> &data, Values &...values) {
    MemoryReadStream in(data);
    Serializer from(&in, nullptr);
    Snapshot s(from);
    s(values...);
    return !s.failed() && in.pos() == in.size();
}

void testValues(const std::filesystem::path &) {
    enum class Side : uint8_t { kLeft, kRight };
    struct Thing {
        float much = 0;
        Side side = Side::kLeft;
        std::vector<std::string> names;
        void keep(Snapshot &s) { s(much, side, names); }
    };
    std::map<uint32_t, Thing> things = {{7, {-0.1f, Side::kRight, {"a", ""}}}, {9, {}}};
    std::optional<std::array<int32_t, 2>> some = {{-1, 2}};
    std::optional<std::array<int32_t, 2>> none;
    std::mt19937 generator(5);
    generator.discard(700);
    const std::vector<uint8_t> data = keptOf(things, some, none, generator);

    std::map<uint32_t, Thing> things2 = {{1, {}}};
    std::optional<std::array<int32_t, 2>> some2;
    std::optional<std::array<int32_t, 2>> none2 = {{3, 4}};
    std::mt19937 generator2;
    CHECK(putBack(data, things2, some2, none2, generator2));
    CHECK(things2.size() == 2 && things2[7].much == -0.1f && things2[7].side == Side::kRight);
    CHECK(things2[7].names == std::vector<std::string>({"a", ""}));
    CHECK(some2 == some && !none2 && generator2 == generator);

    // Cut short, it says so.
    std::vector<uint8_t> shorter(data.begin(), data.begin() + 20);
    CHECK(!putBack(shorter, things2, some2));
}

void testFiles(const std::filesystem::path &dir) {
    const auto command = [](uint32_t which, std::initializer_list<Words> words) {
        return MadeUpLine{0x382, join({operation(0, which), join(words)})};
    };
    MadeUpScript s;
    s.names = {{"Size", kVariable, kInt}, {"Name", kStructure, kString}};
    s.variables = {{"Size", kInt}};
    s.structures = {{"Name", kString}};
    s.messages = {
        {{}, {"List", {command(0xa, {}), command(0x14, {variable(0)}), command(0x1e, {structure(1), number(4)})}}},
        {{}, {"Save", {command(0x32, {structure(1), number(4), number(0), number(0)})}}},
        {{}, {"Load", {command(0x28, {number(4)})}}},
        {{}, {"None", {command(0x28, {number(30)}), command(0x3c, {number(-1)})}}},
        {{}, {"Delete", {command(0x3c, {number(4)})}}}};
    ScriptWorld w(dir, {{"One", property("id", "0 0 1"), s}});
    SavedGameCommands saved(*w.machine, dir / "Games");
    ScriptObject &o = w.machine->boot(*w.templates.find("One"));
    const auto name = [&] {
        const uint32_t word = w.value(o, "Name", kString, kStructure);
        return w.machine->string(&word);
    };
    CHECK(w.machine->call(o, "List") && w.value(o, "Size") == 30 && name().empty());
    CHECK(w.machine->call(o, "None") && !saved.takeLoad() && !saved.takeSave());

    const std::vector<uint8_t> game = {1, 2, 3, 4, 5};
    CHECK(!saved.write({4, "The hill"}, game));
    CHECK(w.machine->call(o, "List") && name() == "The hill");
    CHECK(w.machine->call(o, "Save"));
    const auto request = saved.takeSave();
    CHECK(request && request->slot == 4 && request->name == "The hill" && !saved.takeSave());
    CHECK(w.machine->call(o, "Load") && saved.takeLoad() == 4 && !saved.takeLoad());

    std::filesystem::create_directories(dir / "Saved Games");
    std::vector<uint8_t> again;
    CHECK(!saved.read(4, again) && again == game);
    const std::filesystem::path file = SavedGameCommands::fileOf(dir / "Games", 4);
    std::vector<uint8_t> bytes;
    CHECK(readFile(file, bytes));
    ++bytes.back();
    writeFile(file, bytes);
    CHECK(bool(saved.read(4, again)) && savedGameName(file) == "The hill");

    // As the launcher has them; one that isn't a saved game isn't there.
    std::filesystem::copy_file(file, dir / "Saved Games" / "save04.reluva");
    writeFile(dir / "Saved Games" / "save05.reluva", std::vector<uint8_t>(40, 7));
    const std::vector<SavedGameInfo> listed = savedGames(dir);
    CHECK(listed.size() == 1 && listed[0].id == "4" && listed[0].label == "The hill" && listed[0].modified > 0);

    CHECK(w.machine->call(o, "Delete") && !std::filesystem::exists(file));
    CHECK(w.machine->call(o, "List") && name().empty());
    CHECK(w.machine->unsupported().empty());
}

const reluva::test::Suite kSuite("gamepp.unit.saved_games", {{"values", testValues}, {"files", testFiles}});

} // namespace
