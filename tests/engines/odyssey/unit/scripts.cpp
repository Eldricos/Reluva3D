// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: compiled scripts and nwscript.nss, built here as
// docs/engines/odyssey/games/kotor/formats/ncs.md lays them out.

#include "common/bytes.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/nwscript.h"

#include "tests/support/test.h"

#include <bit>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

using Bytes = std::vector<uint8_t>;

struct Code {
    Bytes bytes;

    Code &op(NCSOp o, uint8_t type) {
        bytes.push_back(uint8_t(o));
        bytes.push_back(type);
        return *this;
    }
    Code &u16(uint16_t v) {
        bytes.push_back(uint8_t(v >> 8));
        bytes.push_back(uint8_t(v));
        return *this;
    }
    Code &u32(uint32_t v) {
        uint8_t b[4];
        writeBE32(b, v);
        bytes.insert(bytes.end(), b, b + 4);
        return *this;
    }
    Code &text(std::string_view s) {
        u16(uint16_t(s.size()));
        bytes.insert(bytes.end(), s.begin(), s.end());
        return *this;
    }
    // The script: the header, its size field the whole file's.
    Bytes script() const {
        Bytes out{'N', 'C', 'S', ' ', 'V', '1', '.', '0', 0x42, 0, 0, 0, 0};
        out.insert(out.end(), bytes.begin(), bytes.end());
        writeBE32(&out[9], uint32_t(out.size()));
        return out;
    }
};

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

} // namespace

static const reluva::test::Suite
    kSuite("odyssey.unit.scripts", {
                                       {"ncs", [](const std::filesystem::path &) { testParse(); }},
                                       {"ncs disassembly", [](const std::filesystem::path &) { testDisassemble(); }},
                                       {"ncs rejects", [](const std::filesystem::path &) { testRejects(); }},
                                       {"nwscript.nss", [](const std::filesystem::path &) { testNWScript(); }},
                                   });
