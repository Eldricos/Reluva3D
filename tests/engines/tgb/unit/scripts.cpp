// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Compiled scripts: reading them, taking their code apart, and the objects
// they write.

#include "engines/tgb/formats/room.h"
#include "engines/tgb/formats/script.h"

#include "tests/engines/tgb/game_writer.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::tgb;
using tgb::test::ScriptWriter;

namespace {

std::vector<std::string> list(const std::vector<uint8_t> &file) {
    CompiledScript script;
    std::vector<Instruction> code;
    if (Error err = script.read(file))
        return {err.message};
    if (Error err = script.takeApart(code))
        return {err.message};
    return listScript(code);
}

void testListing() {
    ScriptWriter writer;
    writer.text("outside\n").op(Op::kDropText).number(0.5).op(Op::kDropNumber);
    writer.function("Greet", "Ghost", {"%who", ""}).text("inside").op(Op::kNextTextAfterCharacter, {' '});
    writer.number(2).op(Op::kGo, {0}).endFunction();
    writer.op(Op::kInteger, {300});
    CHECK((list(writer.build()) == std::vector<std::string>{
                                       "     0  text \"outside\\n\"",
                                       "     2  drop text",
                                       "     3  number 0.5",
                                       "     5  drop number",
                                       "     6  function Greet Ghost - 1 @24 2 %who -",
                                       "    15    text \"inside\"",
                                       "    17    next text after \" \"",
                                       "    19    number 2",
                                       "    21    go @0",
                                       "    23    return",
                                       "    24  integer 300",
                                       "    26  return",
                                   }));
}

void testLineMarks() {
    CompiledScript script;
    CHECK(!script.read(ScriptWriter().build()));
    CHECK(script.lineMarks().size() == 1 && script.lineMarks()[0].place == 0 && script.lineMarks()[0].line == 1);
}

void testWrongCode() {
    CHECK(list(ScriptWriter().op(Op::kGo, {1}).build()).front() == "The code goes to 1, where no operation starts");
    CHECK(list(ScriptWriter().op(Op::kGo, {3}).build()).size() == 2); // to the end
    CHECK(list(ScriptWriter().op(Op(kOpCount)).build()).front() == "No operation has the code 80 at 0");
    CHECK(list(ScriptWriter().op(Op::kNumber, {0}).build()).front() == "The number isn't in the script at 0");
    CHECK(list(ScriptWriter().op(Op::kCall).build()).front() == "The code ends within the operation at 0");
    // Only an argument may have a name that isn't there.
    CHECK(list(ScriptWriter().op(Op::kVariable).missingName().build()).front() == "The name isn't in the script at 0");
}

void testDamage() {
    ScriptWriter writer;
    writer.function("f", "", {"%a"}).call("echo", "text").number(3).endFunction();
    writer.object("ScriptObject", "thing", {{"a", "1"}, {"b", "2"}});
    const std::vector<uint8_t> file = writer.build();
    CHECK(list(file).size() > 20);
    for (size_t size = 0; size < file.size(); size++)
        CHECK(list({file.begin(), file.begin() + ptrdiff_t(size)}).size() == 1);
    std::vector<uint8_t> longer = file;
    longer.push_back(0);
    CHECK(list(longer).front() == "The script goes on for 1 bytes past its end");
    std::vector<uint8_t> other = file;
    other[0] = 0x25;
    CHECK(list(other).front() == "Not a compiled script of version 36");
    reluva::test::eachDamaged(file, 20000, [](const std::vector<uint8_t> &damaged) {
        CompiledScript script;
        std::vector<Instruction> code;
        if (!script.read(damaged) && !script.takeApart(code)) {
            listScript(code);
            writtenObjects(code);
        }
    });
}

void testObjects() {
    ScriptWriter writer;
    writer.object("SimGroup", "Rooms", {{"canSave", "1"}});
    // A field worked out as the script runs has no written value.
    writer.op(Op::kStartCall).op(Op::kName).name("ScriptObject").op(Op::kEndArgument).text("").op(Op::kEndArgument);
    writer.op(Op::kCreateObject).name("").code(0).code(0);
    writer.op(Op::kVariable).name("$x").op(Op::kVariableToText).op(Op::kNextText).op(Op::kNewObject);
    writer.op(Op::kField).name("worked").op(Op::kPreviousText).op(Op::kTextToField).op(Op::kDropText);
    writer.text("plain").op(Op::kNextText).op(Op::kNewObject).op(Op::kField).name("Written").op(Op::kPreviousText);
    writer.op(Op::kTextToField).op(Op::kDropText).op(Op::kFinishObject, {1});
    CompiledScript script;
    std::vector<Instruction> code;
    CHECK(!script.read(writer.build()) && !script.takeApart(code));
    const std::vector<WrittenObject> objects = writtenObjects(code);
    CHECK(objects.size() == 2);
    if (objects.size() != 2)
        return;
    CHECK(objects[0].className == "SimGroup" && objects[0].name == "Rooms");
    CHECK(objects[0].field("cansave") == "1" && objects[0].field("none", "x") == "x");
    CHECK(objects[1].className == "ScriptObject" && objects[1].name.empty());
    CHECK(objects[1].fields.size() == 1 && objects[1].field("written") == "plain");
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.scripts",
                                        {
                                            {"listing", [](const std::filesystem::path &) { testListing(); }},
                                            {"line marks", [](const std::filesystem::path &) { testLineMarks(); }},
                                            {"wrong code", [](const std::filesystem::path &) { testWrongCode(); }},
                                            {"damage", [](const std::filesystem::path &) { testDamage(); }},
                                            {"objects", [](const std::filesystem::path &) { testObjects(); }},
                                        });
