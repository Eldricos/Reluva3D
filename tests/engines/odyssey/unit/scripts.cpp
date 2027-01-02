// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: compiled scripts and nwscript.nss, built here as
// docs/engines/odyssey/games/kotor/formats/ncs.md lays them out.

#include "common/bytes.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/nwscript.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/script/machine.h"
#include "engines/odyssey/world/module_save.h"
#include "engines/odyssey/world/objects.h"
#include "engines/odyssey/world/animations.h"
#include "engines/odyssey/world/world.h"

#include "tests/engines/odyssey/code.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <bit>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;
using namespace reluva::odyssey::testing;

namespace {

using Bytes = std::vector<uint8_t>;

// What `void main() { DelayCommand(1.5, ...); }` might compile to, with
// one of every operand layout.
Bytes sample() {
    Code c;
    c.op(NCSOp::kJumpSubroutine, 0).u32(8);                // 0x0d, to 0x15
    c.op(NCSOp::kReturn, 0);                               // 0x13
    c.op(NCSOp::kReserve, ncs_type::kInt);                 // 0x15
    c.op(NCSOp::kConst, ncs_type::kInt).u32(uint32_t(-7)); // 0x17
    c.op(NCSOp::kConst, ncs_type::kFloat).u32(std::bit_cast<uint32_t>(1.5f));
    c.op(NCSOp::kConst, ncs_type::kString).text("say \"hi\"");
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    c.op(NCSOp::kAction, 0).u16(1).bytes.push_back(2);
    c.op(NCSOp::kCopyDownSP, 1).u32(uint32_t(-8)).u16(4);
    c.op(NCSOp::kDestruct, 1).u16(12).u16(4).u16(4);
    c.op(NCSOp::kEqual, ncs_type::kStructures).u16(12);
    c.op(NCSOp::kStoreState, 0x10).u32(0).u32(8);
    c.op(NCSOp::kJump, 0).u32(6 + 2); // over the RETN after it
    c.op(NCSOp::kReturn, 0);
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    c.op(NCSOp::kReturn, 0);
    return c.script();
}

void testParse() {
    NCSScript s;
    CHECK(!s.parse(sample()));
    const std::vector<NCSInstruction> &in = s.instructions();
    CHECK(in.size() == 16);
    CHECK(s.sizeField() == sample().size());
    CHECK(in[0].op == NCSOp::kJumpSubroutine && in[0].at == 0x0d && in[0].value == 8 && in[0].size == 6);
    CHECK(s.indexAt(0x15) == 2 && s.indexAt(0x16) == -1);
    CHECK(in[3].value == -7 && in[3].size == 6);
    CHECK(in[4].real == 1.5f);
    CHECK(in[5].text == "say \"hi\"" && in[5].size == 4 + 8);
    CHECK(in[7].op == NCSOp::kAction && in[7].value == 1 && in[7].count == 2 && in[7].size == 5);
    CHECK(in[8].value == -8 && in[8].count == 4 && in[8].size == 8);
    CHECK(in[9].value == 12 && in[9].count == 4 && in[9].kept == 4);
    CHECK(in[10].count == 12 && in[10].size == 4);
    CHECK(in[11].type == 0x10 && in[11].value == 0 && in[11].count == 8 && in[11].size == 10);
    CHECK(in[14].value == -4);
}

void testDisassemble() {
    NCSScript s;
    CHECK(!s.parse(sample()));
    NWScript routines;
    CHECK(!routines.parse("int Random(int nMaxInteger);\nvoid PrintString(string sString);\n"));
    const std::string text = disassemble(s, &routines);
    CHECK(text.find("0000000d  JSR            00  8 -> 00000015\n") == 0);
    CHECK(text.find("CONST          05  \"say \\\"hi\\\"\"\n") != std::string::npos);
    CHECK(text.find("CONST          04  1.5\n") != std::string::npos);
    CHECK(text.find("ACTION         00  1 PrintString, 2 arguments\n") != std::string::npos);
    CHECK(text.find("DESTRUCT       01  12, 4, 4\n") != std::string::npos);
    CHECK(text.find("STORE_STATE    10  0, 8\n") != std::string::npos);
    CHECK(disassemble(s).find("ACTION         00  1, 2 arguments\n") != std::string::npos);
}

void fails(const Bytes &data, std::string_view why) {
    NCSScript s;
    const Error err = s.parse(data);
    CHECK(err && err.message.find(why) != std::string::npos);
    CHECK(s.instructions().empty());
}

void testRejects() {
    Bytes bad = sample();
    bad[4] = 'X';
    fails(bad, "no NCS V1.0 signature");
    fails(Code().op(NCSOp(0x2e), 0).script(), "opcode 46 type 0 at 0000000d isn't known");
    fails(Code().op(NCSOp::kConst, 0x20).u32(0).script(), "isn't known");
    fails(Code().op(NCSOp::kAdd, 0x07).script(), "type 7 at 0000000d isn't known");
    fails(Code().op(NCSOp::kMoveSP, 0).u16(0).script(), "MOVSP at 0000000d runs past the end");
    fails(Code().op(NCSOp::kConst, ncs_type::kString).u16(5).script(), "the string at 0000000d runs past the end");
    fails(Code().op(NCSOp::kJump, 0).u32(3).op(NCSOp::kReturn, 0).op(NCSOp::kReturn, 0).script(),
          "the jump at 0000000d doesn't land on an instruction");
    Bytes odd = Code().op(NCSOp::kReturn, 0).script();
    odd.push_back(0x20);
    fails(odd, "runs past the end");

    // The size field isn't checked, nor byte 8.
    Bytes sized = Code().op(NCSOp::kReturn, 0).script();
    writeBE32(&sized[9], 99);
    sized[8] = 0;
    NCSScript s;
    CHECK(!s.parse(sized) && s.sizeField() == 99 && s.instructions().size() == 1);
}

void testNWScript() {
    const char *text = "////\r\n"
                       "#define ENGINE_STRUCTURE_0 effect\r\n"
                       "int TRUE = 1; // yes\r\n"
                       "float PI   = 3.141592;\r\n"
                       "string SEMICOLON = \";//\";\r\n"
                       "/* a block\r\n int NOT_ONE = 2; */\r\n"
                       "// 0: Random\r\n"
                       "int Random(int nMaxInteger);\r\n"
                       "void RevealMap(vector vPoint=[0.0,0.0,0.0],int nRadius=-1);\r\n"
                       "object  GetFirstObjectInShape( int nShape, location lTarget, int bLOS=FALSE );\r\n"
                       "void Nothing();\r\n";
    NWScript n;
    CHECK(!n.parse(text));
    CHECK(n.constants().size() == 3);
    CHECK(n.constants()[0].type == "int" && n.constants()[0].name == "TRUE" && n.constants()[0].value == "1");
    CHECK(n.constants()[1].type == "float" && n.constants()[1].value == "3.141592");
    CHECK(n.constants()[2].value == "\";//\"");
    CHECK(n.routines().size() == 4);
    CHECK(n.routine(0)->name == "Random" && n.routine(0)->returnType == "int");
    CHECK(n.routine(0)->parameters.size() == 1 && n.routine(0)->required() == 1);
    const NWScriptRoutine &reveal = *n.routine(1);
    CHECK(reveal.parameters.size() == 2 && reveal.required() == 0);
    CHECK(reveal.parameters[0].type == "vector" && reveal.parameters[0].defaultValue == "[0.0,0.0,0.0]");
    CHECK(reveal.parameters[1].name == "nRadius" && reveal.parameters[1].defaultValue == "-1");
    CHECK(n.routine(2)->name == "GetFirstObjectInShape" && n.routine(2)->required() == 2);
    CHECK(n.routine(3)->parameters.empty());
    CHECK(n.routine(4) == nullptr);

    NWScript bad;
    const Error err = bad.parse("int TRUE = 1;\nsomething odd;\n");
    CHECK(err && err.message.find("\"something odd\" is neither") != std::string::npos);
    CHECK(bad.constants().empty());
}

// The routines the machine's tests call, by these numbers.
const char *const kRoutines = "int TRUE = 1;\n"
                              "int OBJECT_TYPE_CREATURE = 1;\n"
                              "int Random(int nMaxInteger);\n"                              // 0
                              "void PrintString(string sString);\n"                         // 1
                              "void DelayCommand(float fSeconds, action aActionToDelay);\n" // 2
                              "object GetFirst(int nType=OBJECT_TYPE_CREATURE, object o=OBJECT_SELF, "
                              "vector v=[1.0,2.0,3.0], string s=\"x\", float f=0.5);\n" // 3
                              "vector Vector(float x=0.0, float y=0.0, float z=0.0);\n" // 4
                              "location Location(vector v);\n"                          // 5
                              "void Bark(int nStrRef);\n"                               // 6
                              "void Join(int nNPC, object oCreature);\n";               // 7

struct Place : EngineValue {
    explicit Place(float x) : x(x) {}
    bool equals(const EngineValue &other) const override {
        const auto *p = dynamic_cast<const Place *>(&other);
        return p && p->x == x;
    }
    float x;
};

// Keeps each call, answers Random with its argument less one, Vector and
// Location with what they're given.
struct Recorder : ScriptHost {
    void callRoutine(ScriptCall &call) override {
        calls.push_back(call);
        if (call.routine == 0)
            call.returnInt(call.intArgument(0) - 1);
        else if (call.routine == 4)
            call.returnVector({call.floatArgument(0), call.floatArgument(1), call.floatArgument(2)});
        else if (call.routine == 5)
            call.returnEngine(std::make_shared<Place>(call.vectorArgument(0)[0]));
        else if (call.routine == 1 && call.stringArgument(0) == "stop")
            call.abort("told to");
    }
    std::vector<ScriptCall> calls;
};

struct Machine {
    NWScript routines;
    Recorder host;
    std::unique_ptr<ScriptMachine> machine;
    Machine() {
        CHECK(!routines.parse(kRoutines));
        machine = std::make_unique<ScriptMachine>(routines, host);
    }
    ScriptMachine::Result run(const Code &c, ObjectId self = 7) const {
        auto script = std::make_shared<NCSScript>();
        CHECK(!script->parse(c.script()));
        return machine->run(script, "test", self);
    }
};

void testArithmetic() {
    // int StartingConditional() { return (7 - 2) * 3 / 2 % 4 == 3 && -1 < 0; }
    Machine m;
    Code c;
    c.op(NCSOp::kReserve, ncs_type::kInt);
    constInt(c, 7);
    constInt(c, 2);
    c.op(NCSOp::kSubtract, 0x20);
    constInt(c, 3);
    c.op(NCSOp::kMultiply, 0x20);
    constInt(c, 2);
    c.op(NCSOp::kDivide, 0x20);
    constInt(c, 4);
    c.op(NCSOp::kModulus, 0x20);
    constInt(c, 3);
    c.op(NCSOp::kEqual, 0x20);
    constInt(c, 1);
    c.op(NCSOp::kNegate, ncs_type::kInt);
    constInt(c, 0);
    c.op(NCSOp::kLess, 0x20);
    c.op(NCSOp::kLogicalAnd, 0x20);
    const ScriptMachine::Result r = m.run(giveBack(c));
    CHECK(r.finished && r.error.empty());
    CHECK(r.value && *r.value == 1);
    CHECK(r.instructions == 20);

    // Floats, mixed with ints, and strings.
    Code f;
    f.op(NCSOp::kReserve, ncs_type::kInt);
    constInt(f, 3);
    constFloat(f, 0.5f);
    f.op(NCSOp::kMultiply, 0x25);
    constFloat(f, 1.0f);
    f.op(NCSOp::kGreater, 0x21);
    constString(f, "ab");
    constString(f, "c");
    f.op(NCSOp::kAdd, 0x23);
    constString(f, "abc");
    f.op(NCSOp::kEqual, 0x23);
    f.op(NCSOp::kBitwiseAnd, 0x20);
    const ScriptMachine::Result fr = m.run(giveBack(f));
    CHECK(fr.finished && fr.value && *fr.value == 1);

    // Two structures of two elements compared whole.
    Code st;
    st.op(NCSOp::kReserve, ncs_type::kInt);
    constInt(st, 1);
    constString(st, "a");
    constInt(st, 1);
    constString(st, "b");
    st.op(NCSOp::kNotEqual, ncs_type::kStructures).u16(8);
    const ScriptMachine::Result sr = m.run(giveBack(st));
    CHECK(sr.finished && sr.value && *sr.value == 1);
}

void testStackAndCalls() {
    // A global, SAVEBP, a subroutine reading it from BP and calling
    // Random(global), the result written below it; then DESTRUCT keeping
    // one of three.
    Machine m;
    Code c;
    c.op(NCSOp::kReserve, ncs_type::kInt); // the result
    constInt(c, 10);                       // the global
    c.op(NCSOp::kSaveBP, 0);
    c.op(NCSOp::kJumpSubroutine, 0).u32(6 + 2 + 6 + 2);
    c.op(NCSOp::kRestoreBP, 0);
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    c.op(NCSOp::kReturn, 0);
    // The subroutine.
    c.op(NCSOp::kCopyTopBP, 1).u32(uint32_t(-4)).u16(4);
    action(c, 0, 1);                                      // Random(10) gives 9 here
    c.op(NCSOp::kIncrementSP, 3).u32(uint32_t(-4));       // 10
    c.op(NCSOp::kCopyDownBP, 1).u32(uint32_t(-8)).u16(4); // into the result, below the global
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    constInt(c, 1);
    constInt(c, 2);
    constInt(c, 3);
    c.op(NCSOp::kDestruct, 1).u16(12).u16(4).u16(4); // keeps the 2
    c.op(NCSOp::kJumpIfNotZero, 0).u32(6 + 2);
    c.op(NCSOp::kReturn, 0);
    c.op(NCSOp::kReturn, 0);
    const ScriptMachine::Result r = m.run(c);
    CHECK(r.finished && r.error.empty());
    CHECK(r.value && *r.value == 10);
    CHECK(m.host.calls.size() == 1 && m.host.calls[0].intArgument(0) == 10);
}

void testArguments() {
    // GetFirst() with one given, the others their defaults, OBJECT_SELF as
    // the caller; a vector given back and passed on; an object where an
    // int should be; a call leaving out one with no default.
    Machine m;
    Code c;
    constInt(c, 4);
    action(c, 3, 1);
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    constFloat(c, 1.0f);
    constFloat(c, 2.0f);
    constFloat(c, 3.0f);
    action(c, 4, 3); // Vector(3, 2, 1): its first argument on top
    action(c, 5, 1);
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    c.op(NCSOp::kConst, ncs_type::kObject).u32(1);
    action(c, 6, 1);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 7, 1);
    c.op(NCSOp::kReturn, 0);
    const ScriptMachine::Result r = m.run(c, 42);
    CHECK(r.finished && r.error.empty());
    const std::vector<ScriptCall> &calls = m.host.calls;
    CHECK(calls.size() == 5);
    CHECK(calls[0].arguments.size() == 5 && calls[0].intArgument(0) == 4);
    CHECK(calls[0].objectArgument(1) == 42);
    CHECK((calls[0].vectorArgument(2) == std::array<float, 3>{1, 2, 3}));
    CHECK(calls[0].stringArgument(3) == "x" && calls[0].floatArgument(4) == 0.5f);
    CHECK(calls[1].floatArgument(0) == 3.0f && calls[1].floatArgument(2) == 1.0f);
    CHECK(calls[2].vectorArgument(0)[0] == 3.0f);
    CHECK(calls[3].arguments[0].value.type == ncs_type::kInt && ObjectId(calls[3].intArgument(0)) == kInvalidObject);
    CHECK(calls[4].arguments.size() == 2 && calls[4].objectArgument(0) == 42 &&
          calls[4].objectArgument(1) == kInvalidObject);
}

// DelayCommand(1.5, PrintString("later")) with a global: held, saved and
// read back, then run.
Code heldSample() {
    Code c;
    constInt(c, 5);
    c.op(NCSOp::kSaveBP, 0);
    constFloat(c, 1.5f);
    c.op(NCSOp::kStoreState, 0x10).u32(4).u32(0);
    c.op(NCSOp::kJump, 0).u32(6 + 4 + 5 + 5 + 2);
    constString(c, "later"); // run later
    action(c, 1, 1);
    c.op(NCSOp::kReturn, 0);
    action(c, 2, 2);
    c.op(NCSOp::kRestoreBP, 0);
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    c.op(NCSOp::kReturn, 0);
    return c;
}

struct PlaceSaver : EngineValueSaver {
    void save(int structure, const EngineValue *value, GFFStruct &element) const override {
        element.addInt("Structure", structure);
        if (const auto *p = dynamic_cast<const Place *>(value))
            element.addFloat("X", p->x);
    }
    std::shared_ptr<const EngineValue> load(int structure, const GFFStruct &element) const override {
        return structure == 2 ? std::make_shared<Place>(element.getFloat("X")) : nullptr;
    }
};

void testHeld() {
    Machine m;
    const Code c = heldSample();
    const ScriptMachine::Result r = m.run(c, 9);
    CHECK(r.finished && r.error.empty());
    CHECK(m.host.calls.size() == 1 && m.host.calls[0].floatArgument(0) == 1.5f);
    CHECK(m.host.calls[0].arguments.size() == 2 && m.host.calls[0].action);
    ScriptSituation held = *m.host.calls[0].action;
    CHECK(held.basePointer == 1 && held.stack.size() == 1 && held.stack[0].integer == 5 && held.self == 9);
    held.stack.push_back(ScriptValue::ofEngine(2, std::make_shared<Place>(4.0f)));
    held.stack.push_back(ScriptValue::ofString("s"));
    held.stack.push_back(ScriptValue::ofObject(77));
    held.stack.push_back(ScriptValue::ofFloat(0.25f));

    GFFStruct saved;
    const PlaceSaver saver;
    saveSituation(held, saved, &saver);
    CHECK(saved.getInt("CodeSize") == int64_t(c.script().size()));
    CHECK(saved.getInt("InstructionPtr") == held.resumeAt && saved.getString("Name") == "test");
    CHECK(saved.find("CRC") && saved.find("CRC")->type() == GFFType::kDword && saved.getInt("CRC") == 0);
    const GFFStruct *stack = saved.getStruct("Stack");
    CHECK(stack && stack->getInt("StackPointer") == 5 && stack->getInt("BasePointer") == 1);
    CHECK(stack->getList("Stack")[0].find("Type")->type() == GFFType::kChar);
    CHECK(stack->getList("Stack")[3].find("Value")->type() == GFFType::kDword);

    ScriptSituation back;
    CHECK(!loadSituation(saved, back, &saver, {}));
    CHECK(back.resumeAt == held.resumeAt && back.basePointer == 1 && back.stack.size() == 5);
    CHECK(back.stack[1].engine && back.stack[1].engine->equals(Place(4.0f)));
    CHECK(back.stack[2].text == "s" && ObjectId(back.stack[3].integer) == 77 && back.stack[4].real == 0.25f);
    back.stack.resize(1);
    back.self = 9;
    const ScriptMachine::Result later = m.machine->resume(back);
    CHECK(later.finished && later.error.empty());
    CHECK(m.host.calls.size() == 2 && m.host.calls[1].stringArgument(0) == "later");

    // With no code saved, the script by its name.
    GFFStruct named;
    saveSituation(held, named, &saver);
    named.fields().erase(named.fields().begin() + 1); // Code
    ScriptSituation byName;
    CHECK(loadSituation(named, byName, &saver, {}));
    CHECK(!loadSituation(named, byName, &saver,
                         [&](const std::string &name) { return name == "test" ? held.script : nullptr; }));
}

void testFaults() {
    Machine m;
    Code zero;
    constInt(zero, 1);
    constInt(zero, 0);
    zero.op(NCSOp::kDivide, 0x20);
    zero.op(NCSOp::kReturn, 0);
    ScriptMachine::Result r = m.run(zero);
    CHECK(!r.finished && r.error == "test: DIV at 00000019: division by zero");

    Code empty;
    empty.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4)).op(NCSOp::kReturn, 0);
    CHECK(m.run(empty).error.find("takes off more than the stack holds") != std::string::npos);

    Code wrong;
    constString(wrong, "a");
    wrong.op(NCSOp::kJumpIfZero, 0).u32(6).op(NCSOp::kReturn, 0);
    CHECK(m.run(wrong).error.find("found type 5 where 3 was wanted") != std::string::npos);

    Code forever;
    forever.op(NCSOp::kJump, 0).u32(0);
    m.machine->setInstructionLimit(100);
    r = m.run(forever);
    CHECK(!r.finished && r.instructions == 100 && r.error.find("past 100 instructions") != std::string::npos);

    Code stop;
    constString(stop, "stop");
    action(stop, 1, 1).op(NCSOp::kReturn, 0);
    CHECK(m.run(stop).error.find("PrintString: told to") != std::string::npos);

    Code past;
    constInt(past, 1);
    CHECK(m.run(past).error == "test: ran past its last instruction");
}

// The routines the world's test calls, by these numbers; the world finds
// them by name.
const char *const kWorldRoutines = "void SetLocalBoolean(object oObject, int nIndex, int nValue);\n" // 0
                                   "void SetLocalNumber(object oObject, int nIndex, int nValue);\n"  // 1
                                   "int GetUserDefinedEventNumber();\n"                              // 2
                                   "void SignalEvent(object oObject, event evToRun);\n"              // 3
                                   "event EventUserDefined(int nUserDefinedEventNumber);\n"          // 4
                                   "void DelayCommand(float fSeconds, action aActionToDelay);\n"     // 5
                                   "void SetGlobalNumber(string sIdentifier, int nValue);\n"         // 6
                                   "void SetGlobalBoolean(string sIdentifier, int nValue);\n"        // 7
                                   "int GetIsPC(object oCreature);\n"                                // 8
                                   "object GetEnteringObject();\n"                                   // 9
                                   "void ActionDoCommand(action aActionToDo);\n"                     // 10
                                   "void PrintString(string sString);\n"                             // 11
                                   "void SpeakString(string sStringToSpeak);\n"                      // 12
                                   "void ActionPlayAnimation(int nAnimation, float fSpeed=1.0, "
                                   "float fDurationSeconds=0.0);\n"; // 13

// A creature's spawn script: it sets its local boolean 3, sends itself
// user-defined event 7, holds code setting global number G to 300 for a
// second, and queues two animations.
Code spawnScript() {
    Code c;
    constInt(c, 1);
    constInt(c, 3);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 0, 3);
    constInt(c, 7);
    action(c, 4, 1);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 3, 2);
    constFloat(c, 1.0f);
    c.op(NCSOp::kStoreState, 0x10).u32(0).u32(0);
    c.op(NCSOp::kJump, 0).u32(6 + 6 + 5 + 5 + 2);
    constInt(c, 300);
    constString(c, "G");
    action(c, 6, 2).op(NCSOp::kReturn, 0);
    action(c, 5, 2);
    for (int i = 0; i < 2; ++i) {
        constInt(c, 5);
        action(c, 13, 1);
    }
    return c.op(NCSOp::kReturn, 0);
}

// Its user-defined script: SetLocalNumber(OBJECT_SELF, 0, GetUserDefinedEventNumber()).
Code userDefinedScript() {
    Code c;
    action(c, 2, 0);
    constInt(c, 0);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 1, 3);
    return c.op(NCSOp::kReturn, 0);
}

// The area's OnEnter: SetGlobalBoolean("B", GetIsPC(GetEnteringObject()));
// ActionDoCommand(PrintString("queued")); SpeakString("m").
Code enterScript() {
    Code c;
    action(c, 9, 0);
    action(c, 8, 1);
    constString(c, "B");
    action(c, 7, 2);
    c.op(NCSOp::kStoreState, 0x10).u32(0).u32(0);
    c.op(NCSOp::kJump, 0).u32(6 + 10 + 5 + 2);
    constString(c, "queued");
    action(c, 11, 1).op(NCSOp::kReturn, 0);
    action(c, 10, 1);
    constString(c, "m");
    action(c, 12, 1);
    return c.op(NCSOp::kReturn, 0);
}

void testWorld() {
    NWScript routines;
    CHECK(!routines.parse(kWorldRoutines));
    std::map<std::string, std::shared_ptr<const NCSScript>> scripts;
    for (const auto &[name, code] :
         {std::pair{"spawn", spawnScript()}, {"ud", userDefinedScript()}, {"enter", enterScript()}}) {
        auto s = std::make_shared<NCSScript>();
        CHECK(!s->parse(code.script()));
        scripts[name] = s;
    }
    World world(routines, [&](const std::string &resref) -> std::shared_ptr<const NCSScript> {
        const auto it = scripts.find(resref);
        return it == scripts.end() ? nullptr : it->second;
    });
    TwoDA globals;
    const std::string_view table = "2DA V2.0\n\nname type\n0 G Number\n1 B Boolean\n2 L Location\n";
    CHECK(!globals.parse(Bytes(table.begin(), table.end())));
    world.setGlobals(globals);

    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF are("ARE ");
    are.root().addResRef("OnEnter", "enter");
    GFF git("GIT ");
    git.root().addList("Creature List").emplace_back(4).addResRef("TemplateResRef", "c");
    GFF utc("UTC ");
    utc.root().addString("Tag", "c1");
    utc.root().addResRef("ScriptSpawn", "spawn");
    utc.root().addResRef("ScriptUserDefine", "ud");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, are, git, [&](const std::string &, uint16_t, GFF &out) {
        out = utc;
        return true;
    }));
    world.load(objects);
    const ObjectId player = world.addPlayer({1, 2, 3}, {0, 1, 0});
    CHECK(player == 4 && world.player() == 4);

    world.start();
    const GameObject *c = world.find(3);
    CHECK(c && c->info.tag == "c1");
    CHECK(c->booleans[3] && !c->booleans[2]);
    CHECK(c->numbers.at(0) == 7);
    CHECK(world.global("b") == 1 && world.global("G") == 0 && world.global("L") == 0);
    CHECK(world.notWritten().at("SpeakString") == 1);
    // One animation taken at once, the other waiting a tick; with no
    // lengths given, each lasts no time.
    std::vector<World::AnimationPlay> played = world.takeAnimations();
    CHECK(played.size() == 1 && played[0].object == 3 && played[0].number == 5 && played[0].seconds == 0);
    CHECK(c->actions.size() == 1 && !world.notWritten().count("ActionPlayAnimation"));
    const std::vector<std::string> &log = world.log();
    CHECK(std::find(log.begin(), log.end(), "  print: queued") != log.end());
    CHECK(log[0] == "spawn as creature c1 (3)");

    world.advance(0.5f);
    played = world.takeAnimations();
    CHECK(played.size() == 1 && played[0].number == 5 && c->actions.empty());
    CHECK(world.global("G") == 0);
    world.advance(0.5f);
    CHECK(world.global("G") == 300 - 256); // a signed byte
    CHECK(world.time() > 0.99 && world.time() < 1.01);
    CHECK(world.calls().at("SignalEvent") == 1);
}

// A creature moved into a square trigger and out again: its
// ScriptOnEnter and ScriptOnExit each run once, as the trigger, the
// creature the one crossing.
void testTriggers() {
    NWScript routines;
    CHECK(!routines.parse(kWorldRoutines));
    auto ud = std::make_shared<NCSScript>();
    CHECK(!ud->parse(userDefinedScript().script()));
    World world(routines, [&](const std::string &resref) -> std::shared_ptr<const NCSScript> {
        return resref == "in" || resref == "out" ? ud : nullptr;
    });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF are("ARE ");
    GFF git("GIT ");
    GFFStruct &t = git.root().addList("TriggerList").emplace_back(1);
    t.addResRef("TemplateResRef", "t");
    t.addFloat("XPosition", 10);
    t.addFloat("YPosition", 20);
    std::vector<GFFStruct> &outline = t.addList("Geometry");
    for (const auto &[x, y] : {std::pair{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 2.0f}, {0.0f, 2.0f}}) {
        GFFStruct &p = outline.emplace_back(3);
        p.addFloat("PointX", x);
        p.addFloat("PointY", y);
        p.addFloat("PointZ", 0);
    }
    GFF utt("UTT ");
    utt.root().addString("Tag", "t1");
    utt.root().addResRef("ScriptOnEnter", "in");
    utt.root().addResRef("ScriptOnExit", "out");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, are, git, [&](const std::string &, uint16_t, GFF &out) {
        out = utt;
        return true;
    }));
    world.load(objects);
    const ObjectId player = world.addPlayer({0, 0, 0}, {1, 0, 0});
    world.start();
    const auto runs = [&](const std::string &line) { return std::count(world.log().begin(), world.log().end(), line); };
    world.moveTo(player, {9, 21, 0});
    CHECK(runs("in as trigger t1 (3)") == 0);
    world.moveTo(player, {11, 21, 0});
    world.moveTo(player, {11.5f, 21.5f, 0});
    CHECK(runs("in as trigger t1 (3)") == 1 && runs("out as trigger t1 (3)") == 0);
    CHECK(world.find(3)->inside == std::vector<ObjectId>{player});
    world.moveTo(player, {13, 21, 0});
    CHECK(runs("out as trigger t1 (3)") == 1 && world.find(3)->inside.empty());
    const std::array<float, 3> at{13, 21, 0};
    CHECK(world.find(player)->info.position == at);
}

// Trask's joining, as k_pend_traskdl29 has it: made available as NPC 0 by
// his template, the party screen asked for with him forced, and the
// creature placed destroyed; then he joins behind the player.
void testParty() {
    NWScript routines;
    CHECK(!routines.parse("int AddAvailableNPCByTemplate(int nNPC, string sTemplate);\n"
                          "void ShowPartySelectionGUI(string sExitScript, int nForceNPC1, int nForceNPC2);\n"
                          "void DestroyObject(object oDestroy, float fDelay, int bNoFade, float fDelayUntilFade);\n"));
    Code c;
    constString(c, "end_trask");
    constInt(c, 0);
    action(c, 0, 2);
    constInt(c, -1);
    constInt(c, 0);
    constString(c, "k_pend_reset");
    action(c, 1, 3);
    constFloat(c, 0);
    constInt(c, 1);
    constFloat(c, 0);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 2, 4);
    c.op(NCSOp::kReturn, 0);
    auto join = std::make_shared<NCSScript>();
    CHECK(!join->parse(c.script()));
    World world(routines, [&](const std::string &resref) -> std::shared_ptr<const NCSScript> {
        return resref == "join" ? join : nullptr;
    });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF are("ARE ");
    GFF git("GIT ");
    GFFStruct &t = git.root().addList("Creature List").emplace_back(4);
    t.addResRef("TemplateResRef", "end_trask");
    t.addFloat("XPosition", 5);
    GFF utc("UTC ");
    utc.root().addString("Tag", "end_trask");
    const BlueprintReader read = [&](const std::string &resref, uint16_t, GFF &out) {
        out = utc;
        return resref == "end_trask";
    };
    ModuleObjects objects;
    CHECK(!objects.load(ifo, are, git, read));
    world.load(objects);
    world.setBlueprints(read);
    const ObjectId player = world.addPlayer({10, 20, 0}, {0, 2, 0});
    CHECK(!world.available(0) && !world.takePartySelection());
    CHECK(world.addPartyMember(0) == kInvalidObject);
    CHECK(world.runScript("join", 3));
    CHECK(world.available(0) && !world.available(1) && world.find(3) == nullptr);
    const std::optional<World::PartySelection> pick = world.takePartySelection();
    CHECK(pick && pick->exitScript == "k_pend_reset" && pick->forced[0] == 0 && pick->forced[1] == -1);
    CHECK(!world.takePartySelection());
    const ObjectId trask = world.addPartyMember(0);
    CHECK(trask != kInvalidObject && trask != player && world.addPartyMember(0) == trask);
    // Chosen, as on the party screen, not announced as a script's is.
    CHECK(world.takeFeedback().empty());
    CHECK(world.party().size() == 1 && world.party()[0].first == 0);
    const GameObject *o = world.find(trask);
    const std::array<float, 3> behind{10, 19, 0};
    CHECK(o && o->info.tag == "end_trask" && o->info.position == behind);

    // The next module has no end_trask of its own: the template kept makes him.
    World::Kept kept = world.kept();
    kept.globals["end_bool"] = 1;
    CHECK(kept.party.size() == 1 && kept.party[0] == 0 && kept.available[0] == "end_trask" && kept.templates[0]);
    World next(routines, [](const std::string &) { return std::shared_ptr<const NCSScript>(); });
    ModuleObjects none;
    CHECK(!none.load(ifo, are, GFF("GIT "), read));
    next.load(none);
    next.setBlueprints([](const std::string &, uint16_t, GFF &) { return false; });
    const ObjectId leader = next.addPlayer({1, 2, 0}, {0, 2, 0});
    next.restore(kept);
    CHECK(next.party().size() == 1 && next.global("end_bool") == 1);
    o = next.find(next.party()[0].second);
    CHECK(o && o->info.tag == "end_trask" && o->info.id != leader);
    // No longer one who can join, though still in the party until taken out.
    CHECK(next.removeAvailable(0) && !next.available(0) && !next.removeAvailable(0) && next.party().size() == 1);
    CHECK(next.removePartyMember(0) && next.party().empty() && next.addPartyMember(0) == kInvalidObject);
}

// A footlocker's items, taken once into the party's and kept for the next module.
void testContainer() {
    NWScript routines;
    CHECK(!routines.parse("void SetGlobalNumber(string sIdentifier, int nValue);\n"));
    World world(routines, [](const std::string &) { return std::shared_ptr<const NCSScript>(); });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF are("ARE ");
    GFF git("GIT ");
    GFFStruct &entry = git.root().addList("Placeable List").emplace_back(9);
    entry.addResRef("TemplateResRef", "footlker001");
    entry.addFloat("X", 10.8f);
    GFF utp("UTP ");
    utp.root().addString("Tag", "end_locker01");
    utp.root().addByte("HasInventory", 1);
    utp.root().addByte("Useable", 1);
    std::vector<GFFStruct> &items = utp.root().addList("ItemList");
    for (const char *item : {"g_i_medeqpmnt01", "g_w_shortswrd01"})
        items.emplace_back(0).addResRef("InventoryRes", item);
    ModuleObjects objects;
    CHECK(!objects.load(ifo, are, git, [&](const std::string &, uint16_t, GFF &out) {
        out = utp;
        return true;
    }));
    const WorldObject *placed = objects.findTag("end_locker01");
    CHECK(placed && placed->hasInventory && placed->useable && placed->items.size() == 2);
    world.load(objects);
    world.addPlayer({0, 0, 0}, {1, 0, 0});
    const ObjectId locker = placed ? placed->id : kInvalidObject;
    CHECK(world.inventory().empty() && world.takeItems(locker) == 2 && world.takeItems(locker) == 0);
    CHECK(world.inventory() == std::vector<std::string>({"g_i_medeqpmnt01", "g_w_shortswrd01"}));
    CHECK(world.find(locker)->info.items.empty() && world.takeItems(kInvalidObject) == 0);
    const std::vector<World::Feedback> told = world.takeFeedback();
    CHECK(told.size() == 2 && told[0].kind == 50 && told[0].item == "g_i_medeqpmnt01" && told[1].kind == 50 &&
          told[1].item == "g_w_shortswrd01" && world.takeFeedback().empty());
    World next(routines, [](const std::string &) { return std::shared_ptr<const NCSScript>(); });
    next.restore(world.kept());
    CHECK(next.inventory().size() == 2);
    // Put on, the sword leaves the inventory; another in its slot puts it back.
    CHECK(world.equip(4, 1) && world.equipped().at(4) == "g_w_shortswrd01");
    CHECK(world.inventory() == std::vector<std::string>({"g_i_medeqpmnt01"}));
    CHECK(world.equip(4, 0) && world.equipped().at(4) == "g_i_medeqpmnt01");
    CHECK(world.inventory() == std::vector<std::string>({"g_w_shortswrd01"}));
    CHECK(!world.equip(1, 5) && world.equipped().size() == 1);
    World after(routines, [](const std::string &) { return std::shared_ptr<const NCSScript>(); });
    after.restore(world.kept());
    CHECK(after.equipped() == world.equipped() && after.inventory() == world.inventory());
}

// modulesave.2da's rows: kept by default, and a group dropped by its names.
void testModuleSave() {
    TwoDA table;
    const std::string text = "2DA V2.0\n\nmodulename includeinsave savegroup deletesavegrouponenter\n"
                             "end_m01aa end_m01aa 1 1 ****\nend_m01ab END_M01AB 1 1 ****\n"
                             "tar_m02aa tar_m02aa 0 **** 1\nebo_m12aa ebo_m12aa 1 2 ****\n";
    CHECK(!table.parse(std::vector<uint8_t>(text.begin(), text.end())));
    const ModuleSaveRow first = moduleSaveRow(table, "END_M01AA");
    CHECK(first.include && first.group == 1 && !first.dropsGroup);
    const ModuleSaveRow taris = moduleSaveRow(table, "tar_m02aa");
    CHECK(!taris.include && !taris.group && taris.dropsGroup == 1);
    const ModuleSaveRow none = moduleSaveRow(table, "danm13");
    CHECK(none.include && !none.group && !none.dropsGroup);
    std::map<std::string, World::ModuleState> kept{
        {"end_m01aa", {}}, {"end_m01ab", {}}, {"ebo_m12aa", {}}, {"tar_m02aa", {}}};
    dropSaveGroup(table, 1, kept);
    CHECK(kept.size() == 2 && kept.count("ebo_m12aa") == 1 && kept.count("tar_m02aa") == 1);
}

// A module's own objects as they were left, and its start-up scripts not
// run again on coming back: each script here asks for a tutorial window.
void testModuleKept() {
    NWScript routines;
    CHECK(!routines.parse("void ShowTutorialWindow(int nWindow);\n"));
    Code c;
    constInt(c, 2);
    action(c, 0, 1);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    const auto load = [&](World &world) {
        GFF ifo("IFO ");
        ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
        ifo.root().addResRef("Mod_OnModLoad", "load");
        ModuleObjects objects;
        CHECK(!objects.load(ifo, GFF("ARE "), GFF("GIT "), [](const std::string &, uint16_t, GFF &) { return false; }));
        world.load(objects);
        world.addPlayer({0, 0, 0}, {1, 0, 0});
    };
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    load(world);
    world.start();
    CHECK(world.takeTutorials().size() == 1);
    world.find(world.module())->numbers[3] = 7;
    world.find(world.module())->booleans[5] = true;
    world.setOpen(world.area(), world.player());
    const World::ModuleState left = world.moduleState();
    // The module's and the area's; the player isn't the module's own.
    CHECK(left.objects.size() == 2);
    World back(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    load(back);
    back.restoreModule(left);
    back.start(true);
    CHECK(back.takeTutorials().empty());
    CHECK(back.find(back.module())->numbers[3] == 7 && back.find(back.module())->booleans[5]);
    CHECK(back.find(back.area())->open && !back.find(back.player())->open);
}

// ShowTutorialWindow's numbers as tutorial.2da's rows, and the switch.
void testTutorialRoutines() {
    CHECK(tutorialRowOf(0) == 9 && tutorialRowOf(1) == 40 && tutorialRowOf(2) == 42 && tutorialRowOf(3) == -1);
    NWScript routines;
    CHECK(!routines.parse("void SetTutorialWindowsEnabled(int bEnabled);\n"
                          "void ShowTutorialWindow(int nWindow);\n"));
    Code c;
    constInt(c, 2);
    action(c, 1, 1);
    constInt(c, 7);
    action(c, 1, 1);
    constInt(c, 0);
    action(c, 0, 1);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), GFF("GIT "), [](const std::string &, uint16_t, GFF &) { return false; }));
    world.load(objects);
    const ObjectId player = world.addPlayer({0, 0, 0}, {1, 0, 0});
    CHECK(world.tutorialsEnabled() && world.runScript("tut", player));
    CHECK(world.takeTutorials() == std::vector<int>({42}) && world.takeTutorials().empty());
    CHECK(!world.tutorialsEnabled() && !world.kept().tutorialsEnabled);
}

// The player, a scoundrel with stealth, made a belt that they equip once
// the world goes on, and find by its tag, case ignored; another template
// that can't be read makes nothing.
// Each number the script finds is kept as one of the player's own.
void testItemRoutines() {
    NWScript routines;
    CHECK(!routines.parse("object CreateItemOnObject(string sItemTemplate, object oTarget, int nStackSize);\n"
                          "void ActionEquipItem(object oItem, int nInventorySlot, int bInstant);\n"
                          "int GetClassByPosition(int nClassPosition, object oCreature);\n"
                          "int GetHitDice(object oCreature);\n"
                          "int GetHasSkill(int nSkill, object oCreature);\n"
                          "void SetLocalNumber(object oObject, int nIndex, int nValue);\n"
                          "object GetItemPossessedBy(object oCreature, string sItemTag);\n"
                          "int GetIsObjectValid(object oObject);\n"));
    Code c;
    const auto self = [&c] { c.op(NCSOp::kConst, ncs_type::kObject).u32(0); };
    const auto keep = [&](int index) {
        constInt(c, index);
        self();
        action(c, 5, 3);
    };
    constInt(c, 1);
    self();
    constString(c, "g_i_belt010");
    action(c, 0, 3);
    constInt(c, 0);
    constInt(c, 10);
    c.op(NCSOp::kCopyTopSP, 1).u32(uint32_t(-12)).u16(4);
    action(c, 1, 3);
    c.op(NCSOp::kMoveSP, 0).u32(uint32_t(-4));
    constInt(c, 1);
    self();
    constString(c, "nothing");
    action(c, 0, 3);
    action(c, 7, 1);
    keep(0);
    self();
    constInt(c, 1);
    action(c, 2, 2);
    keep(1);
    self();
    action(c, 3, 1);
    keep(2);
    self();
    constInt(c, 2);
    action(c, 4, 2);
    keep(3);
    constString(c, "g_i_Belt010");
    self();
    action(c, 6, 2);
    action(c, 7, 1);
    keep(4);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    world.setBlueprints([](const std::string &resref, uint16_t, GFF &out) {
        if (resref != "g_i_belt010")
            return false;
        out = GFF("UTI ");
        out.root().addString("Tag", "G_I_BELT010");
        return true;
    });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), GFF("GIT "), [](const std::string &, uint16_t, GFF &) { return false; }));
    world.load(objects);
    const ObjectId player = world.addPlayer({0, 0, 0}, {1, 0, 0});
    world.describePlayer(2, {0, 0, 3, 0, 0, 0, 0, 0});
    CHECK(world.runScript("give", player));
    const GameObject *p = world.find(player);
    CHECK(p && p->numbers.at(0) == 0 && p->numbers.at(1) == 2 && p->numbers.at(2) == 1 && p->numbers.at(3) == 1 &&
          p->numbers.at(4) == 1);
    CHECK(world.inventory() == std::vector<std::string>({"g_i_belt010"}) && world.equipped().empty());
    CHECK(!world.takeWornChanged());
    const std::vector<World::Feedback> told = world.takeFeedback();
    CHECK(told.size() == 1 && told[0].kind == 50 && told[0].item == "g_i_belt010");
    world.advance(0.5f);
    CHECK(world.inventory().empty() && world.equipped().at(10) == "g_i_belt010");
    CHECK(world.takeWornChanged() && !world.takeWornChanged());
}

// As the Endar Spire's reinforcements come in: a Sith made at a place,
// facing north, its spawn script run as it.
void testCreateCreature() {
    NWScript routines;
    CHECK(!routines.parse("void PrintString(string sString);\n"));
    Code c;
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    world.setBlueprints([](const std::string &resref, uint16_t, GFF &out) {
        if (resref != "end_reinforce1")
            return false;
        out = GFF("UTC ");
        out.root().addString("Tag", "end_reinforce1");
        out.root().addResRef("ScriptSpawn", "spawned");
        return true;
    });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), GFF("GIT "), [](const std::string &, uint16_t, GFF &) { return false; }));
    world.load(objects);
    Location at;
    at.position = {5, 6, 0};
    at.facing = 90;
    CHECK(world.createCreature("missing", at) == kInvalidObject);
    const ObjectId id = world.createCreature("end_reinforce1", at);
    const GameObject *o = world.find(id);
    CHECK(o && o->info.kind == ObjectKind::kCreature && o->info.tag == "end_reinforce1");
    CHECK(o && o->info.position[0] == 5 && o->info.position[1] == 6 && o->info.orientation[1] == 1);
    CHECK(world.takeCreated() == std::vector<ObjectId>({id}) && world.takeCreated().empty());
    CHECK(std::find(world.log().begin(), world.log().end(),
                    "spawned as creature end_reinforce1 (" + std::to_string(id) + ")") != world.log().end());
}

// As the level-up talk's k_pend_xpboost gives the player 1000 and turns
// the party: experience set and added to, and a facing north.
void testExperienceRoutines() {
    NWScript routines;
    CHECK(!routines.parse("void SetXP(object oCreature, int nXpAmount);\n"
                          "void GiveXPToCreature(object oCreature, int nXpAmount);\n"
                          "void SetFacing(float fDirection);\n"));
    Code c;
    const auto self = [&c] { c.op(NCSOp::kConst, ncs_type::kObject).u32(0); };
    constInt(c, 1000);
    self();
    action(c, 0, 2);
    constInt(c, 50);
    self();
    action(c, 1, 2);
    constFloat(c, 90);
    action(c, 2, 1);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    world.setBlueprints([](const std::string &, uint16_t, GFF &out) {
        out = GFF("UTC ");
        out.root().addString("Tag", "tester");
        return true;
    });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), GFF("GIT "), [](const std::string &, uint16_t, GFF &) { return false; }));
    world.load(objects);
    const ObjectId id = world.createCreature("tester", Location{});
    CHECK(world.find(id) && world.find(id)->info.experience == 0);
    CHECK(world.runScript("boost", id));
    const GameObject *o = world.find(id);
    CHECK(o && o->info.experience == 1050);
    CHECK(o && std::abs(o->info.orientation[0]) < 1e-6f && std::abs(o->info.orientation[1] - 1) < 1e-6f);
}

// As the Endar Spire's entry starts: cut to black, film 01A asked for, the
// return offered, and the fade in, from dark red, after 3 seconds over 1.5.
void testFadeRoutines() {
    NWScript routines;
    CHECK(!routines.parse("void SetGlobalFadeIn(float fWait, float fLength, float fR, float fG, float fB);\n"
                          "void SetGlobalFadeOut(float fWait, float fLength, float fR, float fG, float fB);\n"
                          "void PlayMovie(string sMovie);\n"
                          "void SetReturnStrref(int bShow, int srStringRef, int srReturnQueryStrRef);\n"));
    Code c;
    for (int i = 0; i < 5; ++i)
        constFloat(c, 0);
    action(c, 1, 5);
    constString(c, "01A");
    action(c, 2, 1);
    constInt(c, 0);
    constInt(c, 32228);
    constInt(c, 1);
    action(c, 3, 3);
    for (const float v : {0.0f, 0.0f, 0.5f, 1.5f, 3.0f})
        constFloat(c, v);
    action(c, 0, 5);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), GFF("GIT "), [](const std::string &, uint16_t, GFF &) { return false; }));
    world.load(objects);
    CHECK(world.fade().amount == 0);
    CHECK(world.runScript("enter", kInvalidObject));
    CHECK(world.fade().amount == 1 && world.fade().colour[0] == 0.5f);
    CHECK(world.takeFilms() == std::vector<std::string>({"01A"}) && world.takeFilms().empty());
    CHECK(world.returnOffer().shown && world.returnOffer().text == 32228 && world.returnOffer().query == 0);
    world.advance(3.75f);
    CHECK(std::abs(world.fade().amount - 0.5f) < 0.05f);
    world.advance(1);
    CHECK(world.fade().amount == 0);
}

// A creature sent running to a waypoint 10 metres east, to within 2: with
// the area walking it, one order, and its next action waits until it's
// there; without, it's put 2 metres short at once.
void testMoveRoutines() {
    NWScript routines;
    CHECK(!routines.parse("void ActionMoveToObject(object oMoveTo, int bRun, float fRange);\n"
                          "object GetObjectByTag(string sTag, int nNth);\n"
                          "void ActionDoCommand(action aActionToDo);\n"
                          "void SetLocalNumber(object oObject, int nIndex, int nValue);\n"));
    Code c;
    constFloat(c, 2);
    constInt(c, 1);
    constInt(c, 0);
    constString(c, "wp");
    action(c, 1, 2);
    action(c, 0, 3);
    c.op(NCSOp::kStoreState, 0x10).u32(0).u32(0);
    c.op(NCSOp::kJump, 0).u32(6 + 6 + 6 + 6 + 5 + 2);
    constInt(c, 1); // run when it's there
    constInt(c, 0);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 3, 3);
    c.op(NCSOp::kReturn, 0);
    action(c, 2, 1);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF git("GIT ");
    GFFStruct &wp = git.root().addList("WaypointList").emplace_back(5);
    wp.addString("Tag", "wp");
    wp.addFloat("XPosition", 10);
    git.root().addList("Creature List").emplace_back(4).addResRef("TemplateResRef", "c");
    GFF utc("UTC ");
    utc.root().addString("Tag", "c");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), git, [&](const std::string &, uint16_t, GFF &out) {
        out = utc;
        return true;
    }));
    for (const bool shown : {true, false}) {
        World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
        world.load(objects);
        world.addPlayer({0, 0, 0}, {1, 0, 0});
        world.setMovesShown(shown);
        const WorldObject *creature = objects.findTag("c");
        const ObjectId id = creature ? creature->id : kInvalidObject;
        CHECK(world.runScript("go", id));
        world.advance(0.5f);
        const GameObject *o = world.find(id);
        const std::vector<World::MoveOrder> moves = world.takeMoves();
        if (shown) {
            CHECK(moves.size() == 1 && moves[0].object == id && moves[0].to[0] == 10 && moves[0].run &&
                  moves[0].range == 2 && moves[0].timeout < 0);
            CHECK(o->moving && !o->numbers.count(0));
            world.arrived(id);
            world.advance(0.5f);
        } else {
            CHECK(moves.empty() && o->info.position[0] == 8);
        }
        CHECK(!o->moving && o->numbers.at(0) == 1);
    }
}

// A Sith apprentice from its template: its race, faction and Force
// powers kept as numbers, changed to another faction, listening and kept
// at one hit point; turned to a point due north of it, once.
void testCreatureRoutines() {
    NWScript routines;
    CHECK(!routines.parse("int GetRacialType(object oCreature);\n"
                          "int GetStandardFaction(object oObject);\n"
                          "int GetHasSpell(int nSpell, object oCreature);\n"
                          "void ChangeToStandardFaction(object oCreatureToChange, int nStandardFaction);\n"
                          "void SetFacingPoint(vector vTarget);\n"
                          "void SetLocalNumber(object oObject, int nIndex, int nValue);\n"
                          "void SetListening(object oObject, int bValue);\n"
                          "void SetMinOneHP(object oObject, int nMinOneHP);\n"
                          "void SetListenPattern(object oObject, string sPattern, int nNumber);\n"));
    Code c;
    const auto self = [&c] { c.op(NCSOp::kConst, ncs_type::kObject).u32(0); };
    const auto keep = [&](int index) {
        constInt(c, index);
        self();
        action(c, 5, 3);
    };
    self();
    action(c, 0, 1);
    keep(0);
    self();
    action(c, 1, 1);
    keep(1);
    self();
    constInt(c, 43);
    action(c, 2, 2);
    keep(2);
    constInt(c, 2);
    self();
    action(c, 3, 2);
    self();
    action(c, 1, 1);
    keep(3);
    constFloat(c, 10);
    constFloat(c, 15);
    constFloat(c, 0);
    action(c, 4, 1);
    constFloat(c, 10);
    constFloat(c, 15);
    constFloat(c, 0);
    action(c, 4, 1);
    constInt(c, 1);
    self();
    action(c, 6, 2);
    constInt(c, 1);
    self();
    action(c, 7, 2);
    constInt(c, 3);
    constString(c, "GEN_*");
    self();
    action(c, 8, 3);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF git("GIT ");
    GFFStruct &placed = git.root().addList("Creature List").emplace_back(4);
    placed.addResRef("TemplateResRef", "n_sithappren001");
    placed.addFloat("XPosition", 10);
    placed.addFloat("YPosition", 5);
    GFF utc("UTC ");
    utc.root().addString("Tag", "sith");
    utc.root().addByte("Race", 6);
    utc.root().addWord("FactionID", 1);
    GFFStruct &cls = utc.root().addList("ClassList").emplace_back(2);
    cls.addInt("Class", 3);
    cls.addShort("ClassLevel", 4);
    std::vector<GFFStruct> &known = cls.addList("KnownList0");
    known.emplace_back(3).addWord("Spell", 16);
    known.emplace_back(3).addWord("Spell", 43);
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), git, [&](const std::string &, uint16_t, GFF &out) {
        out = utc;
        return true;
    }));
    world.load(objects);
    world.addPlayer({0, 0, 0}, {1, 0, 0});
    const WorldObject *sith = objects.findTag("sith");
    CHECK(sith && sith->race == 6 && sith->faction == 1 && sith->spells == std::vector<int>({16, 43}));
    const ObjectId id = sith ? sith->id : kInvalidObject;
    CHECK(world.runScript("look", id));
    const GameObject *o = world.find(id);
    CHECK(o && o->numbers.at(0) == 6 && o->numbers.at(1) == 1 && o->numbers.at(2) == 1 && o->numbers.at(3) == 2);
    CHECK(o->info.orientation[0] == 0 && o->info.orientation[1] == 1);
    CHECK(world.takeTurned() == std::vector<ObjectId>({id}) && world.takeTurned().empty());
    CHECK(o->listening && o->minOneHP && o->listenPatterns.at(3) == "GEN_*");
}

// A Sith shoots a soldier of one hit point twice, as a cut-scene does:
// the miss leaves him standing, and the hit, a round later, kills him,
// lays him down and runs his OnDeath.
void testCutsceneAttack() {
    NWScript routines;
    CHECK(!routines.parse("void CutsceneAttack(object oTarget, int nAnimation, int nAttackResult, int nDamage);\n"
                          "object GetObjectByTag(string sTag, int nNth);\n"
                          "void SetLocalNumber(object oObject, int nIndex, int nValue);\n"
                          "int GetCurrentHitPoints(object oObject);\n"
                          "effect EffectDeath(int nSpectacularDeath, int nDisplayFeedback);\n"
                          "void ApplyEffectToObject(int nDurationType, effect eEffect, object oTarget, "
                          "float fDuration);\n"));
    Code shoot;
    for (const int result : {4, 1}) {
        constInt(shoot, 40);
        constInt(shoot, result);
        constInt(shoot, 239);
        constInt(shoot, 0);
        constString(shoot, "soldier");
        action(shoot, 1, 2);
        action(shoot, 0, 4);
    }
    shoot.op(NCSOp::kReturn, 0);
    Code dies;
    dies.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(dies, 3, 1);
    constInt(dies, 0);
    dies.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(dies, 2, 3);
    dies.op(NCSOp::kReturn, 0);
    // The Sith struck down by an instant death.
    Code strike;
    constFloat(strike, 0);
    constInt(strike, 0);
    constString(strike, "sith");
    action(strike, 1, 2);
    constInt(strike, 1);
    constInt(strike, 0);
    action(strike, 4, 2);
    constInt(strike, 0);
    action(strike, 5, 4);
    strike.op(NCSOp::kReturn, 0);
    auto shooting = std::make_shared<NCSScript>();
    auto dying = std::make_shared<NCSScript>();
    auto striking = std::make_shared<NCSScript>();
    CHECK(!shooting->parse(shoot.script()) && !dying->parse(dies.script()) && !striking->parse(strike.script()));
    World world(routines, [&](const std::string &name) -> std::shared_ptr<const NCSScript> {
        return name == "dies" ? dying : name == "strike" ? striking : shooting;
    });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF git("GIT ");
    std::vector<GFFStruct> &placed = git.root().addList("Creature List");
    placed.emplace_back(4).addResRef("TemplateResRef", "sith");
    GFFStruct &soldier = placed.emplace_back(4);
    soldier.addResRef("TemplateResRef", "soldier");
    soldier.addFloat("YPosition", 5);
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), git, [&](const std::string &resref, uint16_t, GFF &out) {
        out = GFF("UTC ");
        out.root().addString("Tag", resref);
        out.root().addShort("CurrentHitPoints", 1);
        out.root().addShort("HitPoints", 1);
        out.root().addResRef("ScriptDeath", "dies");
        return true;
    }));
    world.load(objects);
    const WorldObject *sith = objects.findTag("sith");
    const WorldObject *target = objects.findTag("soldier");
    CHECK(sith && target && target->hitPoints == 1 && target->maxHitPoints == 1);
    CHECK(world.runScript("shoot", sith ? sith->id : kInvalidObject));
    world.advance(2);
    const GameObject *o = world.find(target ? target->id : kInvalidObject);
    const GameObject *attacker = world.find(sith ? sith->id : kInvalidObject);
    CHECK(o && !o->dead && o->info.hitPoints == 1 && !o->numbers.count(0));
    CHECK(attacker && attacker->info.orientation[0] == 0 && attacker->info.orientation[1] == 1);
    world.takeAnimations();
    world.advance(3);
    CHECK(o->dead && o->info.hitPoints == -39 && o->numbers.count(0) && o->numbers.at(0) == -39);
    const std::vector<World::AnimationPlay> played = world.takeAnimations();
    CHECK(played.size() == 1 && played[0].object == o->info.id && played[0].number == 26 && played[0].seconds < 0);

    // Jumped, the Sith stands there at once, facing north, and is struck down.
    Location there;
    there.position = {3, 4, 0};
    there.facing = 90;
    world.jump(attacker->info.id, there);
    CHECK(attacker->info.position[0] == 3 && attacker->info.position[1] == 4);
    CHECK(std::abs(attacker->info.orientation[0]) < 1e-6f && attacker->info.orientation[1] == 1);
    CHECK(world.takeJumped() == std::vector<ObjectId>({attacker->info.id}));
    CHECK(world.runScript("strike", kInvalidObject));
    CHECK(attacker->dead && attacker->numbers.count(0));

    // Trask's template: 30 of 36, with Con 12 at level 3, is 33 of 33.
    GFF trask("UTC ");
    trask.root().addShort("HitPoints", 30);
    trask.root().addShort("CurrentHitPoints", 30);
    trask.root().addShort("MaxHitPoints", 36);
    trask.root().addByte("Con", 12);
    GFFStruct &soldierClass = trask.root().addList("ClassList").emplace_back(2);
    soldierClass.addInt("Class", 0);
    soldierClass.addShort("ClassLevel", 3);
    const WorldObject made = creatureOf(trask, "end_trask");
    CHECK(made.hitPoints == 33 && made.maxHitPoints == 33);
}

// The program's names for the scripts' and cut-scenes' numbers, and a creature whose
// animations last 2 seconds: a fire-and-forget one at twice its speed
// keeps it busy a second, a loop for 3 seconds three, and a loop for -1
// a tick, playing on. Each starts with the world's next tick.
void testAnimationRoutines() {
    CHECK(std::string(scriptAnimation(25)->humanoid) == "weld" && std::string(scriptAnimation(25)->creature) == "weld");
    CHECK(std::string(scriptAnimation(100)->humanoid) == "hturnl" &&
          std::string(scriptAnimation(100)->creature) == "chturnl");
    CHECK(!scriptAnimation(3)->creature && !scriptAnimation(33) && !scriptAnimation(202));
    CHECK(loopingAnimation(25) && !loopingAnimation(103) && !loopingAnimation(116));
    CHECK(std::string(placeableAnimation(202)) == "open" && std::string(placeableAnimation(207)) == "animloop04");
    CHECK(!placeableAnimation(25) && !placeableAnimation(214));
    // The cut-scenes' names, cut039 for the 29th of each range.
    CHECK(cutAnimation(1000) == "cut001" && cutAnimation(1127) == "cut128" && cutAnimation(1214) == "cut015w");
    CHECK(cutAnimation(1400) == "cut001l" && cutAnimation(1727) == "cut128wl" && cutAnimation(1228) == "cut039w");
    CHECK(cutAnimation(999).empty() && cutAnimation(1128).empty() && cutAnimation(1728).empty() &&
          cutAnimation(10040).empty());
    NWScript routines;
    CHECK(!routines.parse("void ActionPlayAnimation(int nAnimation, float fSpeed, float fDurationSeconds);\n"));
    Code c;
    const auto play = [&c](int number, float speed, float seconds) {
        constFloat(c, seconds);
        constFloat(c, speed);
        constInt(c, number);
        action(c, 0, 3);
    };
    play(103, 2, 0);
    play(25, 1, 3);
    play(19, 1, -1);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    world.setAnimationLength(
        [](ObjectId, int number) { return number == 19 || number == 25 || number == 103 ? 2.0f : -1.0f; });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), GFF("GIT "), [](const std::string &, uint16_t, GFF &) { return false; }));
    world.load(objects);
    const ObjectId player = world.addPlayer({0, 0, 0}, {1, 0, 0});
    CHECK(world.runScript("play", player) && world.takeAnimations().empty());
    world.advance(0.01f);
    std::vector<World::AnimationPlay> played = world.takeAnimations();
    CHECK(played.size() == 1 && played[0].number == 103 && played[0].speed == 2 && played[0].seconds == 1);
    world.advance(0.9f);
    CHECK(world.takeAnimations().empty());
    world.advance(0.2f);
    played = world.takeAnimations();
    CHECK(played.size() == 1 && played[0].number == 25 && played[0].seconds == 3);
    world.advance(2.8f);
    CHECK(world.takeAnimations().empty());
    world.advance(0.3f);
    played = world.takeAnimations();
    CHECK(played.size() == 1 && played[0].number == 19 && played[0].seconds < 0);
    CHECK(world.find(player)->actions.empty());
}

// A door locked and open in its template: unlocked by SetLocked, and
// closed by its queued ActionCloseDoor once the world goes on, each given
// to the area once; closing a shut door gives nothing.
void testDoorRoutines() {
    NWScript routines;
    CHECK(!routines.parse("void SetLocked(object oTarget, int bLocked);\n"
                          "int GetLocked(object oTarget);\n"
                          "void ActionCloseDoor(object oDoor);\n"));
    Code c;
    constInt(c, 0);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 0, 2);
    c.op(NCSOp::kConst, ncs_type::kObject).u32(0);
    action(c, 2, 1);
    c.op(NCSOp::kReturn, 0);
    auto script = std::make_shared<NCSScript>();
    CHECK(!script->parse(c.script()));
    World world(routines, [&](const std::string &) -> std::shared_ptr<const NCSScript> { return script; });
    GFF ifo("IFO ");
    ifo.root().addList("Mod_Area_list").emplace_back(6).addResRef("Area_Name", "a");
    GFF git("GIT ");
    git.root().addList("Door List").emplace_back(8).addResRef("TemplateResRef", "end_door02");
    GFF utd("UTD ");
    utd.root().addString("Tag", "end_door02");
    utd.root().addByte("Locked", 1);
    utd.root().addByte("OpenState", 1);
    ModuleObjects objects;
    CHECK(!objects.load(ifo, GFF("ARE "), git, [&](const std::string &, uint16_t, GFF &out) {
        out = utd;
        return true;
    }));
    world.load(objects);
    world.addPlayer({0, 0, 0}, {1, 0, 0});
    const WorldObject *door = objects.findTag("end_door02");
    CHECK(door && door->locked && door->openState);
    const ObjectId id = door ? door->id : kInvalidObject;
    CHECK(world.find(id) && world.find(id)->open && world.find(id)->info.locked);
    CHECK(world.runScript("unlock", id));
    using Kind = World::DoorChange::Kind;
    std::vector<World::DoorChange> changes = world.takeDoorChanges();
    CHECK(changes.size() == 1 && changes[0].door == id && changes[0].kind == Kind::kUnlock);
    CHECK(!world.find(id)->info.locked);
    world.advance(0.5f);
    changes = world.takeDoorChanges();
    CHECK(changes.size() == 1 && changes[0].kind == Kind::kClose && !world.find(id)->open);
    CHECK(world.runScript("unlock", id));
    world.advance(0.5f);
    CHECK(world.takeDoorChanges().empty());
    // Opened by a click, the one played is GetLastOpenedBy's.
    world.setOpen(id, world.player());
    CHECK(world.find(id)->open && world.find(id)->openedBy == world.player());
}

} // namespace

static const reluva::test::Suite kSuite(
    "odyssey.unit.scripts",
    {
        {"ncs", [](const std::filesystem::path &) { testParse(); }},
        {"ncs disassembly", [](const std::filesystem::path &) { testDisassemble(); }},
        {"ncs rejects", [](const std::filesystem::path &) { testRejects(); }},
        {"nwscript.nss", [](const std::filesystem::path &) { testNWScript(); }},
        {"machine arithmetic", [](const std::filesystem::path &) { testArithmetic(); }},
        {"machine stack and calls", [](const std::filesystem::path &) { testStackAndCalls(); }},
        {"machine arguments", [](const std::filesystem::path &) { testArguments(); }},
        {"machine held code", [](const std::filesystem::path &) { testHeld(); }},
        {"machine faults", [](const std::filesystem::path &) { testFaults(); }},
        {"world", [](const std::filesystem::path &) { testWorld(); }},
        {"world triggers", [](const std::filesystem::path &) { testTriggers(); }},
        {"world party", [](const std::filesystem::path &) { testParty(); }},
        {"world containers and equipment", [](const std::filesystem::path &) { testContainer(); }},
        {"world tutorial windows", [](const std::filesystem::path &) { testTutorialRoutines(); }},
        {"world doors", [](const std::filesystem::path &) { testDoorRoutines(); }},
        {"world animations", [](const std::filesystem::path &) { testAnimationRoutines(); }},
        {"world moves", [](const std::filesystem::path &) { testMoveRoutines(); }},
        {"world cut-scene attacks", [](const std::filesystem::path &) { testCutsceneAttack(); }},
        {"world creatures made", [](const std::filesystem::path &) { testCreateCreature(); }},
        {"world experience and facing", [](const std::filesystem::path &) { testExperienceRoutines(); }},
        {"world fades and films", [](const std::filesystem::path &) { testFadeRoutines(); }},
        {"world creatures' races, factions and powers", [](const std::filesystem::path &) { testCreatureRoutines(); }},
        {"world items, classes and skills", [](const std::filesystem::path &) { testItemRoutines(); }},
        {"module save", [](const std::filesystem::path &) { testModuleSave(); }},
        {"world module kept", [](const std::filesystem::path &) { testModuleKept(); }},
    });
