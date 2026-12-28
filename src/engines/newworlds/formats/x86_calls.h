// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/formats/exe_image.h"

#include <cstdint>
#include <vector>

namespace reluva::newworlds {

// Reading the game's tables out of the code that builds them
// (docs/engines/newworlds/formats/exe-tables.md). STNW.exe fills its mission data
// with static initializers: each record is a constructor call, its
// arguments pushed as constants (`push imm`), `this` loaded into ecx, and
// any argument that is itself an object built in place on the stack first
// (`sub esp, n; mov ecx, esp; push ...; call ctor`). Walking that code with
// a small model of the registers and the stack gives every such call, its
// arguments and the object it builds, without running anything.

// The length of the x86-32 instruction at code[0..avail); 0 if it isn't
// one this decoder knows (or it runs past avail).
int x86Length(const uint8_t *code, size_t avail);

// A value the walk knows: a constant; the address of a stack cell (a
// pointer to a local, `object` the call that built it if one did); the
// first cell of an object passed by value, built in place by call
// `object`; a copy of the 4 bytes at offset v of the local object call
// `object` built; or nothing known.
struct X86Value {
    enum class Kind : uint8_t { kUnknown, kImm, kStack, kInPlace, kField };
    Kind kind = Kind::kUnknown;
    uint32_t v = 0;  // the constant, the stack cell's index, or the field's offset
    int object = -1; // index into the calls list

    static X86Value imm(uint32_t x) { return {Kind::kImm, x, -1}; }
    bool known() const { return kind == Kind::kImm; }
};

// One direct call the walk saw.
struct X86Call {
    uint32_t site = 0;   // address of the call instruction
    uint32_t target = 0; // the function called
    X86Value self;       // ecx at the call (the object a constructor builds)
    // Arguments, first (lowest address) first: as many as the callee takes
    // off the stack (its `ret n`), each a 4-byte cell. An object passed by
    // value is an InPlace cell followed by its other cells.
    std::vector<X86Value> args;
};

// The number of bytes of arguments the function at va removes (`ret n`):
// the first ret on a straight walk from its start, through `jmp`s; -1 if
// none is found.
int x86CalleeArgBytes(const ExeImage &exe, uint32_t va);

// A local object copied field by field to a fixed address (how the game
// fills some arrays: it builds the record on the stack, then copies it).
struct X86Copy {
    uint32_t address = 0; // where the copy starts
    int object = -1;      // the call that built the original
};

// A constant the code writes to a fixed address (how initializers set
// globals that live in uninitialized memory, such as the planets' colours).
struct X86Store {
    uint32_t address = 0;
    uint32_t value = 0;
    uint32_t site = 0; // the instruction
};

// Every direct call from begin to end (a straight walk; the state is
// dropped at every ret, jmp and instruction the decoder doesn't know), and
// optionally every copy of a local object to a fixed address and every
// 4-byte constant stored to a fixed address.
std::vector<X86Call> x86ScanCalls(const ExeImage &exe, uint32_t begin, uint32_t end,
                                  std::vector<X86Copy> *copies = nullptr, std::vector<X86Store> *stores = nullptr);

} // namespace reluva::newworlds
