// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Exceptions in the x86 emulator: raised and unwound by KERNEL32's calls,
// and by Visual C++'s C runtime for C++ functions and __try blocks, whose
// frames and tables are laid out here as its compiler does.
//
//   reluva-tests common.unit.exceptions

#include "emulation/x86/cpu.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kNone = 0xffffffffu;
constexpr uint32_t kAccess = 0xc0000005; // STATUS_ACCESS_VIOLATION
constexpr const char *kKernel = "KERNEL32.dll";

// Machine code, written with where it is known.
struct Code {
    std::vector<uint8_t> bytes;
    Code &op(std::initializer_list<uint8_t> v) {
        bytes.insert(bytes.end(), v);
        return *this;
    }
    Code &word(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            bytes.push_back(uint8_t(v >> (8 * i)));
        return *this;
    }
    Code &call(uint32_t to) { return op({0xb8}).word(to).op({0xff, 0xd0}); } // mov eax, to; call eax
};

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    std::string dll;
    std::string trace;
    std::vector<std::string> raised;

    explicit Harness(const char *runtime = "MSVCR71.dll") : dll(runtime) {
        if (dll == "MSVCRT.dll")
            x86::addMsvcrt(process);
        else
            x86::addMsvcr71(process);
        process.exceptionRaised = [this](const std::string &what) { raised.push_back(what); };
    }
    uint32_t crt(const char *name) const { return process.provided(dll, name); }
    uint32_t kernel(const char *name) const { return process.provided(kKernel, name); }
    uint32_t call(uint32_t address, const std::vector<uint32_t> &args = {}) {
        uint32_t r = 0;
        const uint32_t esp = cpu.reg[x86::Cpu::ESP];
        const Error e = cpu.call(address, args, r);
        if (e)
            std::fprintf(stderr, "%s\n", e.message.c_str());
        CHECK(!e);
        CHECK(cpu.reg[x86::Cpu::ESP] == esp && cpu.read32(cpu.fsBase) == kNone);
        return r;
    }
    std::string failure(uint32_t address, const std::vector<uint32_t> &args = {}) {
        uint32_t r = 0;
        const Error e = cpu.call(address, args, r);
        CHECK(e);
        cpu.write32(cpu.fsBase, kNone);
        return e.message;
    }
    uint32_t code(const Code &code) {
        const uint32_t a = process.memory().alloc(uint32_t(code.bytes.size()));
        for (uint32_t i = 0; i < code.bytes.size(); ++i)
            cpu.write8(a + i, code.bytes[i]);
        return a;
    }
    uint32_t words(const std::vector<uint32_t> &v) {
        const uint32_t a = process.memory().alloc(uint32_t(4 * v.size() + 4));
        for (uint32_t i = 0; i < v.size(); ++i)
            cpu.write32(a + 4 * i, v[i]);
        return a;
    }
    // A function of the program's, by the host.
    uint32_t native(std::function<uint32_t(x86::Cpu &)> fn, uint32_t pop = 0) {
        return cpu.addNative("test", [fn = std::move(fn), pop](x86::Cpu &c) {
            c.reg[x86::Cpu::EAX] = fn(c);
            return pop;
        });
    }
    uint32_t says(const char *what, uint32_t result = 0) {
        return native([this, what, result](x86::Cpu &) {
            trace += what;
            return result;
        });
    }
    std::string said() { return std::exchange(trace, {}); }

    // C++'s tables.

    uint32_t type(const std::string &name) {
        const uint32_t a = process.memory().alloc(uint32_t(9 + name.size()));
        cpu.write32(a, 0);
        cpu.write32(a + 4, 0);
        cpu.writeString(a + 8, name, uint32_t(name.size() + 1));
        return a;
    }
    // Of the types an object can be caught as.
    uint32_t throwInfo(const std::vector<uint32_t> &types, uint32_t destructor = 0, uint32_t attributes = 0) {
        std::vector<uint32_t> array{uint32_t(types.size())};
        array.insert(array.end(), types.begin(), types.end());
        return words({attributes, destructor, 0, words(array)});
    }
    // Throws the object it finds at `object`, through natives of the host's.
    uint32_t throws(uint32_t object, uint32_t info) {
        return native([this, object, info](x86::Cpu &c) {
            struct Left {
                std::string &trace;
                ~Left() { trace += "h"; } // the host's own objects go too
            } left{trace};
            uint32_t r = 0;
            CHECK(!c.call(crt("_CxxThrowException"), {object, info}, r));
            trace += "returned";
            return 0u;
        });
    }

    struct Catch {
        uint32_t qualities;
        uint32_t type; // 0: ...
        uint32_t offset;
        uint32_t block; // a catch block's code; it returns where to go on
    };
    static constexpr uint32_t kVariable = uint32_t(-20); // from EBP
    /**
     * A C++ function that calls `body` in a try block, with a variable whose
     * destructor is `inner` in it and one outside it with `outer`. It
     * returns 1, or 2 after a catch block (which gives back `after`).
     */
    uint32_t cppFunction(uint32_t body, const std::vector<Catch> &catches, uint32_t outer, uint32_t inner,
                         uint32_t &after) {
        std::vector<uint32_t> blocks;
        for (const Catch &c : catches)
            blocks.insert(blocks.end(), {c.qualities, c.type, c.offset, c.block});
        // States: 0 the outer variable's, 1 the try block's, 2 the inner
        // one's, 3 a catch block's.
        const uint32_t unwinding = words({kNone, outer, 0, 0, 1, inner, 0, 0});
        const uint32_t tries = words({1, 2, 3, uint32_t(catches.size()), words(blocks)});
        const uint32_t info = words({0x19930520, 4, unwinding, 1, tries, 0, 0, 0});
        const uint32_t handler =
            code(Code().op({0xb8}).word(info).op({0xb9}).word(crt("__CxxFrameHandler")).op({0xff, 0xe1}));
        Code c;
        c.op({0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68}).word(handler); // push ebp; mov ebp, esp; push -1; push handler
        c.op({0x64, 0xa1}).word(0).op({0x50});                    // mov eax, fs:[0]; push eax
        c.op({0x64, 0x89, 0x25}).word(0);                         // mov fs:[0], esp
        c.op({0x83, 0xec, 16, 0x89, 0x65, 0xf0});                 // sub esp, 16; mov [ebp-16], esp
        c.op({0xc7, 0x45, 0xfc}).word(2).call(body);              // mov dword [ebp-4], 2
        c.op({0xb8}).word(1).op({0xeb, 5});                       // mov eax, 1; jmp past the next
        const size_t second = c.bytes.size();
        c.op({0xb8}).word(2);                               // mov eax, 2
        c.op({0x8b, 0x4d, 0xf4, 0x64, 0x89, 0x0d}).word(0); // mov ecx, [ebp-12]; mov fs:[0], ecx
        c.op({0x8b, 0xe5, 0x5d, 0xc3});                     // mov esp, ebp; pop ebp; ret
        const uint32_t at = code(c);
        after = at + uint32_t(second);
        return at;
    }
    // One with a single catch block, which says `what` and its variable.
    uint32_t catching(uint32_t body, uint32_t qualities, uint32_t type, const char *what) {
        const uint32_t after = words({0});
        const uint32_t block = native([this, what, after](x86::Cpu &c) {
            const uint32_t v = c.read32(c.reg[x86::Cpu::EBP] + kVariable);
            trace += what + std::to_string(int32_t(v));
            return c.read32(after);
        });
        uint32_t next = 0;
        const uint32_t f =
            cppFunction(body, {{qualities, type, type ? kVariable : 0, block}}, says("o"), says("i"), next);
        cpu.write32(after, next);
        return f;
    }
};

// Thrown and caught by type, variables' destructors in between.
void testCpp(const char *runtime) {
    Harness h(runtime);
    x86::Cpu &cpu = h.cpu;
    const uint32_t integer = h.type(".H");
    // By another descriptor of int, as from another module.
    const uint32_t info = h.throwInfo({h.words({1, h.type(".H"), 0, kNone, 0, 4, 0})}, h.says("d"));
    const uint32_t body = h.throws(h.words({42}), info);
    for (int i = 0; i < 3; ++i) { // the later times as made native code
        CHECK(h.call(h.catching(h.says("b"), 0, integer, "c")) == 1 && h.said() == "b");
        CHECK(h.call(h.catching(body, 0, integer, "c")) == 2 && h.said() == "ihc42d");
    }
    CHECK(h.raised.size() == 3 && h.raised[0].find("(.H)") != std::string::npos);
    // Another type's block isn't it, but one further out is: ... here.
    const uint32_t inner = h.catching(body, 0, h.type(".M"), "no");
    CHECK(h.call(h.catching(inner, 0, 0, "c")) == 2);
    CHECK(h.said().substr(0, 3) == "ioi");
    // What was thrown const is only caught as const.
    const uint32_t constant = h.throws(h.words({5}), h.throwInfo({h.words({1, integer, 0, kNone, 0, 4, 0})}, 0, 1));
    CHECK(h.call(h.catching(h.catching(constant, 0, integer, "no"), 1, integer, "c")) == 2);
    CHECK(h.said().find("no") == std::string::npos);

    // An object as a base 4 bytes in, and as a virtual one by the table at 8.
    const uint32_t base = h.type(".?AUBase@@");
    const uint32_t shared = h.type(".?AUShared@@");
    const uint32_t copy = h.native(
        [&h](x86::Cpu &c) {
            h.trace += "copy" + std::to_string(c.arg(1)) + " ";
            c.write32(c.reg[x86::Cpu::ECX], c.read32(c.arg(0)) + 1);
            return 0u;
        },
        8);
    const uint32_t object = h.words({1, 20, h.words({0, 8}), 0, 40});
    const uint32_t objectInfo =
        h.throwInfo({h.words({0, base, 4, kNone, 0, 4, 0}), h.words({4, shared, 0, 8, 4, 4, copy})}); // 8 + 8: at 16
    CHECK(h.call(h.catching(h.throws(object, objectInfo), 0, base, "c")) == 2 && h.said() == "ihc20");
    CHECK(h.call(h.catching(h.throws(object, objectInfo), 0, shared, "c")) == 2);
    CHECK(h.said() == "copy1 ihc41");
    CHECK(h.call(h.catching(h.throws(object, objectInfo), 8, base, "c")) == 2);
    CHECK(h.said() == "ihc" + std::to_string(object + 4));
    // A pointer, to its base.
    const uint32_t pointer = h.throws(h.words({object}), h.throwInfo({h.words({1, base, 4, kNone, 0, 4, 0})}));
    CHECK(h.call(h.catching(pointer, 0, base, "c")) == 2 && h.said() == "ihc" + std::to_string(object + 4));

    // Not caught: the run ends, saying what it was, and can start again.
    CHECK(h.failure(body).find("C++ exception (.H), which it doesn't handle") != std::string::npos);
    CHECK(h.call(h.catching(body, 0, integer, "c")) == 2);
    CHECK(cpu.read32(cpu.fsBase) == kNone);
}

// throw; in a catch block, to the next function out: one object, destroyed
// once at the end.
void testThrowAgain() {
    Harness h;
    const uint32_t integer = h.type(".H");
    const uint32_t body = h.throws(h.words({7}), h.throwInfo({h.words({1, integer, 0, kNone, 0, 4, 0})}, h.says("d")));
    uint32_t next = 0;
    const uint32_t again = h.cppFunction(body, {{0, 0, 0, h.throws(0, 0)}}, h.says("o"), h.says("i"), next);
    CHECK(h.call(h.catching(again, 0, integer, "c")) == 2);
    CHECK(h.said() == "ihoihc7d");
    CHECK(h.failure(h.throws(0, 0)).find("throw;") != std::string::npos);

    // Another exception out of the catch block: the first's object goes.
    h.said();
    const uint32_t other = h.throws(h.words({8}), h.throwInfo({h.words({1, integer, 0, kNone, 0, 4, 0})}, h.says("D")));
    const uint32_t swap = h.cppFunction(body, {{0, 0, 0, other}}, h.says("o"), h.says("i"), next);
    CHECK(h.call(h.catching(swap, 0, integer, "c")) == 2);
    CHECK(h.said() == "ihdoihc8D");
}

// A try block in a catch block of the same function, and both in another
// try block: what's thrown in the inner one, caught there or further out.
void testTryInCatch() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t integer = h.type(".H");
    const uint32_t real = h.type(".M");
    const uint32_t first = h.throws(h.words({1}), h.throwInfo({h.words({1, integer, 0, kNone, 0, 4, 0})}, h.says("d")));
    const uint32_t second = h.throws(h.words({2}), h.throwInfo({h.words({1, real, 0, kNone, 0, 4, 0})}, h.says("D")));
    const auto run = [&](uint32_t inner, uint32_t innerType) {
        uint32_t next = 0;
        const uint32_t f = h.cppFunction(first, {{0, 0, 0, 0}}, h.says("o"), h.says("i"), next);
        const uint32_t outerBlock = h.native([&cpu, inner](x86::Cpu &) {
            const uint32_t ebp = cpu.reg[x86::Cpu::EBP];
            cpu.write32(ebp - 16, cpu.reg[x86::Cpu::ESP]); // as a try block keeps it
            cpu.write32(ebp - 4, 5);
            uint32_t r = 0;
            CHECK(!cpu.call(inner, {}, r));
            return 0u;
        });
        const uint32_t back = h.code(Code().op({0xb8}).word(next).op({0xc3})); // the outer block's end
        const uint32_t innerBlock = h.says("c", back);
        const uint32_t lastBlock = h.native([&h, next](x86::Cpu &c) {
            const uint32_t ebp = c.reg[x86::Cpu::EBP];
            CHECK(c.read32(ebp - 16) == ebp - 28); // the function's own again
            h.trace += "l";
            return next;
        });
        // States: 0 the outermost try block's, 1 the outer one's, 2 its
        // variable's, 3 the outer catch block's, 4 its variable's, 5 the
        // inner try block's, 6 its catch block's, 7 the last catch block's.
        const uint32_t info = cpu.read32(cpu.read32(f + 6) + 1); // by the handler's mov eax
        cpu.write32(info + 4, 8);
        const uint32_t variable = h.says("v");
        const uint32_t unwinding = h.words({kNone, 0, 0, 0, 1, h.says("i"), 0, 0, 3, variable, 4, 0, 4, 0, kNone, 0});
        cpu.write32(info + 8, unwinding);
        cpu.write32(info + 12, 3);
        cpu.write32(info + 16, h.words({5, 5, 6, 1, h.words({0, innerType, 0, innerBlock}), //
                                        1, 2, 6, 1, h.words({0, 0, 0, outerBlock}),         //
                                        0, 6, 7, 1, h.words({0, real, 0, lastBlock})}));
        CHECK(h.call(f) == 2);
        return h.said();
    };
    // The exception outside is still being handled when the one inside is over.
    CHECK(run(second, real) == "ihhcDd");
    // Thrown again and caught inside: one object, destroyed at the outer block's end.
    CHECK(run(h.throws(0, 0), 0) == "ihhcd");
    // Not caught inside: the block's variable goes, then what it handled.
    CHECK(run(second, integer) == "ihvdhlD");
}

/**
 * A C function of two __try blocks, one in the other, that calls `body` in
 * the inner; it returns 1, or 2 after its __except block, the outer's. The
 * inner's is a __finally block.
 */
uint32_t tryFunction(Harness &h, uint32_t body, uint32_t filter, uint32_t finally) {
    const uint32_t table = h.words({kNone, filter, 0, 0, 0, finally});
    Code c;
    c.op({0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68}).word(table); // push ebp; mov ebp, esp; push -1; push table
    c.op({0x68}).word(h.crt("_except_handler3"));           // push handler
    c.op({0x64, 0xa1}).word(0).op({0x50});                  // mov eax, fs:[0]; push eax
    c.op({0x64, 0x89, 0x25}).word(0);                       // mov fs:[0], esp
    c.op({0x83, 0xec, 16, 0x89, 0x65, 0xe8});               // sub esp, 16; mov [ebp-24], esp
    c.op({0xc7, 0x45, 0xfc}).word(1).call(body);            // mov dword [ebp-4], 1
    c.op({0xb8}).word(1).op({0xeb, 8});                     // mov eax, 1; jmp past the __except block
    const size_t block = c.bytes.size();
    c.op({0x8b, 0x65, 0xe8, 0xb8}).word(2);             // mov esp, [ebp-24]; mov eax, 2
    c.op({0x8b, 0x4d, 0xf0, 0x64, 0x89, 0x0d}).word(0); // mov ecx, [ebp-16]; mov fs:[0], ecx
    c.op({0x8b, 0xe5, 0x5d, 0xc3});                     // mov esp, ebp; pop ebp; ret
    const uint32_t at = h.code(c);
    h.cpu.write32(table + 8, at + uint32_t(block));
    return at;
}

void testTry() {
    Harness h;
    const auto raising = [&h](uint32_t code, uint32_t flags = 0) {
        return h.code(Code()
                          .op({0x68})
                          .word(h.words({11, 22}))
                          .op({0x6a, 2, 0x6a, uint8_t(flags), 0x68})
                          .word(code)
                          .call(h.kernel("RaiseException"))
                          .op({0xc3}));
    };
    // The filter sees the exception; the __finally block knows it's unwound.
    const uint32_t filter = h.native([&h](x86::Cpu &c) {
        const uint32_t record = c.read32(c.read32(c.reg[x86::Cpu::EBP] - 20));
        CHECK(c.read32(record) == 0xe0001234 && c.read32(record + 16) == 2 && c.read32(record + 24) == 22);
        h.trace += "?";
        return 1u;
    });
    const uint32_t finally = h.native([&h](x86::Cpu &c) {
        uint32_t r = 0;
        CHECK(!c.call(h.crt("_abnormal_termination"), {}, r));
        h.trace += r ? "f" : "-";
        return 0u;
    });
    CHECK(h.call(tryFunction(h, raising(0xe0001234), filter, finally)) == 2 && h.said() == "?f");
    CHECK(h.call(h.crt("_abnormal_termination")) == 0);
    // EXCEPTION_CONTINUE_EXECUTION: back from RaiseException.
    const uint32_t goOn = h.says("g", kNone);
    CHECK(h.call(tryFunction(h, raising(0xe0001234), goOn, finally)) == 1 && h.said() == "g");
    CHECK(h.failure(tryFunction(h, raising(0xe0001234, 1), goOn, finally)).find("can't") != std::string::npos);
    h.said();
    // EXCEPTION_CONTINUE_SEARCH: the next function's.
    const uint32_t inner = tryFunction(h, raising(0xe0001234), h.says("n", 0), finally);
    CHECK(h.call(tryFunction(h, inner, filter, h.says("F"))) == 2 && h.said() == "n?fF");
    // A C++ exception passes a __try block, whose filter may take it.
    const uint32_t thrown = h.throws(h.words({3}), h.throwInfo({h.words({1, h.type(".H"), 0, kNone, 0, 4, 0})}));
    CHECK(h.call(tryFunction(h, thrown, h.says("t", 1), finally)) == 2 && h.said() == "tfh");
    // And ... takes one of Windows'.
    CHECK(h.call(h.catching(raising(0xe0001234), 0, 0, "c")) == 2);
    CHECK(h.failure(h.catching(raising(0xe0001234), 0x40, 0, "no")).find("0xe0001234") != std::string::npos);
    h.said();
    // Out of a __finally block, in place of the first: the __except block
    // around it is asked again.
    CHECK(h.call(tryFunction(h, raising(0xe0000001), h.says("2", 1), raising(0xe0001234))) == 2 && h.said() == "22");
    // Or the one further out: this one's filter only takes the first.
    const uint32_t only = h.native([&h](x86::Cpu &c) {
        h.trace += "o";
        return c.read32(c.read32(c.read32(c.reg[x86::Cpu::EBP] - 20))) == 0xe0000001 ? 1u : 0u;
    });
    const uint32_t replaced = tryFunction(h, raising(0xe0000001), only, raising(0xe0001234));
    CHECK(h.call(tryFunction(h, replaced, filter, h.says("F"))) == 2 && h.said() == "oo?F");
}

// A handler of the program's own, as one linked with its C runtime has:
// it unwinds by RtlUnwind, then goes on in its function.
void testOwnHandler() {
    Harness h;
    const uint32_t deep = h.native([&h](x86::Cpu &c) { // raised inside a call of the host's
        uint32_t r = 0;
        CHECK(!c.call(h.kernel("RaiseException"), {0xe0000007, 0, 0, 0}, r));
        h.trace += "returned";
        return 0u;
    });
    const uint32_t passed = tryFunction(h, deep, h.says("n", 0), h.says("f"));
    Code handler;
    handler.op({0x8b, 0x44, 0x24, 4, 0x8b, 0x5c, 0x24, 8}); // mov eax, [esp+4]; mov ebx, [esp+8]: record, frame
    handler.op({0x6a, 9, 0x50, 0x6a, 0, 0x53}).op({0xb8}).word(h.kernel("RtlUnwind")); // push 9, record, 0, frame
    handler.op({0xff, 0xd0, 0x8b, 0xe3, 0x64, 0x8f, 0x05}).word(0);                    // call; mov esp, ebx; pop fs:[0]
    handler.op({0x59, 0x5b, 0xc3}); // pop ecx; pop ebx; ret, eax being 9
    Code c;
    c.op({0x53, 0x68}).word(h.code(handler));      // push ebx; push handler
    c.op({0x64, 0xff, 0x35}).word(0);              // push fs:[0]
    c.op({0x64, 0x89, 0x25}).word(0).call(passed); // mov fs:[0], esp
    c.op({0x33, 0xc0, 0x64, 0x8f, 0x05}).word(0);  // xor eax, eax; pop fs:[0]
    c.op({0x59, 0x5b, 0xc3});                      // pop ecx; pop ebx; ret
    const uint32_t f = h.code(c);
    for (int i = 0; i < 3; ++i)
        CHECK(h.call(f) == 9 && h.said() == "nf");
    // As deep in the host's calls as when it began: a function it calls returns to it.
    CHECK(h.call(h.crt("strlen"), {h.words({0x00636261})}) == 3);
}

// The program's own faults, once asked for, and what a handler changes.
void testFaults(bool cached, bool made) {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    cpu.cacheOn = cached;
    cpu.jitOn = made;
    const uint32_t value = h.words({99});
    // mov ecx, 16; mov eax, [ecx]; ret, and the same storing.
    const uint32_t load = h.code(Code().op({0xb9}).word(16).op({0x8b, 0x01, 0xc3}));
    const uint32_t store = h.code(Code().op({0xb9}).word(16).op({0x89, 0x01, 0xc3}));
    uint32_t record[8]{};
    const uint32_t filter = h.native([&record](x86::Cpu &c) {
        const uint32_t at = c.read32(c.read32(c.reg[x86::Cpu::EBP] - 20));
        for (uint32_t i = 0; i < 8; ++i)
            record[i] = c.read32(at + 4 * i);
        return 1u;
    });
    const auto fault = [&](uint32_t code) { return h.call(tryFunction(h, code, filter, h.says("f"))); };
    // Until then, the end.
    CHECK(h.failure(tryFunction(h, load, filter, h.says("f"))).find("memory access at 0x00000010") !=
          std::string::npos);
    h.process.raiseFaults();
    for (int i = 0; i < 3; ++i) {
        CHECK(fault(load) == 2 && record[0] == kAccess && record[3] == load + 5);
        CHECK(record[4] == 2 && record[5] == 0 && record[6] == 16);
        CHECK(fault(store) == 2 && record[0] == kAccess && record[5] == 1);
    }
    const uint32_t divide = h.code(Code().op({0x33, 0xc9, 0x99, 0xf7, 0xf9, 0xc3})); // xor ecx, ecx; cdq; idiv ecx
    CHECK(fault(divide) == 2 && record[0] == 0xc0000094);
    CHECK(fault(h.code(Code().op({0x0f, 0x0b}))) == 2 && record[0] == 0xc000001d); // ud2
    CHECK(fault(h.code(Code().op({0xcc}))) == 2 && record[0] == 0x80000003);
    CHECK(fault(8) == 2 && record[0] == kAccess && record[3] == 8); // a call to nowhere
    // A handler gives the instruction another address, and it's run again.
    const uint32_t mend = h.native([value](x86::Cpu &c) {
        const uint32_t context = c.read32(c.read32(c.reg[x86::Cpu::EBP] - 20) + 4);
        CHECK(c.read32(context + 0xac) == 16);
        c.write32(context + 0xac, value);
        return kNone;
    });
    const uint32_t keeps = h.code(Code().call(load).op({0xa3}).word(value + 4).op({0xc3})); // mov [value + 4], eax
    CHECK(h.call(tryFunction(h, keeps, mend, h.says("f"))) == 1 && cpu.read32(value + 4) == 99);
    // Not handled: the fault's own message, and where.
    CHECK(h.failure(load).find("memory access at 0x00000010") != std::string::npos);
    CHECK(cpu.faultEip == load + 5);
    // A stop isn't the program's fault.
    cpu.requestStop();
    CHECK(h.failure(tryFunction(h, load, filter, h.says("f"))).find("stopped") != std::string::npos);
    cpu.clearStop();
}

// SSE's faults on a Pentium III: an exception MXCSR doesn't mask, and a
// 16-byte operand not 16-aligned; the CONTEXT's ExtendedRegisters, in
// FXSAVE's layout, hold the SSE state at the fault.
void testSimdFaults() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.setCpuProfile(x86::findCpuProfile("pentium-iii"));
    h.process.raiseFaults();
    uint32_t record[8]{};
    uint32_t flags = 0;
    uint32_t mxcsr = 0;
    uint32_t xmm0 = 0;
    const uint32_t filter = h.native([&](x86::Cpu &c) {
        const uint32_t pointers = c.read32(c.reg[x86::Cpu::EBP] - 20);
        const uint32_t at = c.read32(pointers);
        const uint32_t context = c.read32(pointers + 4);
        for (uint32_t i = 0; i < 8; ++i)
            record[i] = c.read32(at + 4 * i);
        flags = c.read32(context);
        mxcsr = c.read32(context + 0xcc + 24);
        xmm0 = c.read32(context + 0xcc + 160);
        return 1u;
    });
    const auto fault = [&](uint32_t code) { return h.call(tryFunction(h, code, filter, h.says("f"))); };
    // 1.0, and MXCSR with division by zero unmasked (bit 9 clear).
    const uint32_t data = h.words({0x3f800000, 0x1d80});
    Code divide;
    divide.op({0xf3, 0x0f, 0x10, 0x05}).word(data);               // movss xmm0, [data]
    divide.op({0x0f, 0xae, 0x15}).word(data + 4);                 // ldmxcsr [data + 4]
    divide.op({0x0f, 0x57, 0xc9, 0xf3, 0x0f, 0x5e, 0xc1, 0xc3});  // xorps xmm1, xmm1; divss xmm0, xmm1
    CHECK(fault(h.code(divide)) == 2 && record[0] == 0xc00002b5); // STATUS_FLOAT_MULTIPLE_TRAPS
    CHECK((flags & 0x10027) == 0x10027);                          // CONTEXT_EXTENDED_REGISTERS among them
    CHECK(mxcsr == 0x1d84 && xmm0 == 0x3f800000);                 // ZE set; the destination as it was
    CHECK(cpu.sse.xmm[0][0] == 0x3f800000);
    cpu.sse.mxcsr = 0x1f80;
    // movaps xmm0, [data + 4]: an access violation at 0xffffffff, as Windows reports a #GP.
    const uint32_t misaligned = h.code(Code().op({0x0f, 0x28, 0x05}).word(data + 4).op({0xc3}));
    CHECK(fault(misaligned) == 2 && record[0] == kAccess && record[6] == 0xffffffffu);
    // Under Windows 95, which doesn't keep the SSE registers: an illegal instruction.
    h.process.setWindowsVersion(x86::findWindowsVersion("95"));
    CHECK(fault(h.code(Code().op({0x0f, 0x57, 0xc0, 0xc3}))) == 2 && record[0] == 0xc000001d);
}

// Going on from a SIMD fault: the state is the CONTEXT's, not what the handler's own code left.
void testSimdGoOn() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.setCpuProfile(x86::findCpuProfile("pentium-iii"));
    h.process.raiseFaults();
    const uint32_t filter = h.native([](x86::Cpu &c) {
        const uint32_t context = c.read32(c.arg(0) + 4);
        c.write32(context + 0xcc + 24, 0x1f80); // MXCSR: all masked, so divss goes on to infinity
        c.write32(context + 0x1c, 0xffff007f);  // FloatSave's control word: 24 bits
        c.sse.mxcsr = 0x0000;                   // what the handler did with its own
        c.sse.xmm[1][0] = 0x12345678;
        c.fpu.control = 0x0300;
        return 0xffffffffu; // EXCEPTION_CONTINUE_EXECUTION
    });
    h.call(h.kernel("SetUnhandledExceptionFilter"), {filter});
    const uint32_t data = h.words({0x3f800000, 0x1d80});
    Code divide;
    divide.op({0xf3, 0x0f, 0x10, 0x05}).word(data);
    divide.op({0x0f, 0xae, 0x15}).word(data + 4);
    divide.op({0x0f, 0x57, 0xc9, 0xf3, 0x0f, 0x5e, 0xc1, 0xc3});
    cpu.fpu.control = 0x027f;
    h.call(h.code(divide));
    CHECK(cpu.sse.xmm[0][0] == 0x7f800000 && cpu.sse.xmm[1][0] == 0); // +inf; xmm1 as at the fault
    CHECK(cpu.sse.mxcsr == 0x1f84 && cpu.fpu.control == 0x007f);
}

// The C runtimes' control words: over the x87's, and MXCSR's too where there's SSE2.
void testControlWords() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    cpu.fpu.control = 0x027f;
    cpu.fpu.status = 0x0024; // zero divide and inexact raised
    CHECK(h.call(h.crt("_controlfp"), {0, 0}) == 0x9001f);
    // _RC_DOWN, _PC_24, the zero divide unmasked.
    CHECK(h.call(h.crt("_controlfp"), {0x20100, 0x30308}) == 0xa0117 && cpu.fpu.control == 0x047b);
    CHECK(h.call(h.crt("_statusfp")) == 0x09);
    CHECK(h.call(h.crt("_clearfp")) == 0x09 && cpu.fpu.status == 0 && h.call(h.crt("_statusfp")) == 0);
    cpu.sse.mxcsr = 0x1f81;
    CHECK(h.call(h.crt("_statusfp")) == 0); // with no SSE2, MXCSR isn't the runtime's
    h.call(h.crt("_fpreset"));
    CHECK(cpu.fpu.control == 0x027f && cpu.sse.mxcsr == 0x1f81);
    // _MCW_EM cleared: _controlfp keeps the denormal masked, _control87 unmasks it.
    CHECK(h.call(h.crt("_controlfp"), {0, 0x8001f}) == 0x90000 && cpu.fpu.control == 0x0242);
    CHECK(h.call(h.crt("_control87"), {0, 0x8001f}) == 0x10000 && cpu.fpu.control == 0x0240);
    h.call(h.crt("_fpreset"));

    // With SSE2 (a made-up processor): both words, and _EM_AMBIGUOUS where they differ.
    const std::array leaves = {x86::CpuidLeaf{0, 1, 0x756e6547, 0x6c65746e, 0x49656e69},
                               x86::CpuidLeaf{1, 0x6b1, 0, 0, x86::kCpuidFxsr | x86::kCpuidSse | x86::kCpuidSse2}};
    const x86::CpuProfile sse2{"test", "test", 1000, leaves};
    h.process.setCpuProfile(&sse2);
    cpu.sse.mxcsr = 0x1f80;
    CHECK(h.call(h.crt("_controlfp"), {0x100, 0x308}) == 0x90117);
    CHECK(cpu.sse.mxcsr == 0x3d80 && cpu.fpu.control == 0x067b);
    cpu.sse.mxcsr = 0x1fa1; // invalid and inexact raised
    CHECK(h.call(h.crt("_statusfp")) == 0x11 && h.call(h.crt("_clearfp")) == 0x11 && cpu.sse.mxcsr == 0x1f80);
    cpu.sse.mxcsr = 0x1f00; // the invalid operation unmasked in MXCSR alone
    CHECK(h.call(h.crt("_controlfp"), {0, 0}) == (0x90117u | 0x80000000u));
    h.call(h.crt("_fpreset"));
    CHECK(cpu.sse.mxcsr == 0x1f80);
}

// The last resort: SetUnhandledExceptionFilter's, and terminate's handler.
void testUnhandled() {
    Harness h;
    std::string output;
    h.process.output = [&output](const std::string &text) { output += text; };
    h.call(h.crt("?set_terminate@@YAP6AXXZP6AXXZ@Z"), {h.says("t")});
    const uint32_t info = h.throwInfo({h.words({1, h.type(".H"), 0, kNone, 0, 4, 0})});
    CHECK(h.failure(h.throws(h.words({1}), info)).find("(.H)") != std::string::npos && h.said() == "th");
    h.call(h.kernel("SetUnhandledExceptionFilter"), {h.says("u", 1)});
    CHECK(h.failure(h.kernel("RaiseException"), {0xe0000001, 0, 0, 0}).find("0xe0000001") != std::string::npos);
    CHECK(h.said() == "u" && output.find("0xe0000001") != std::string::npos);
    h.call(h.kernel("SetUnhandledExceptionFilter"), {h.says("u", kNone)});
    h.call(h.kernel("RaiseException"), {0xe0000001, 0, 0, 0});
    // A chain that leads nowhere is noticed.
    h.cpu.write32(h.cpu.fsBase, 0x123);
    CHECK(h.failure(h.kernel("RaiseException"), {0xe0000001, 0, 0, 0}).find("broken") != std::string::npos);
}

// The runtime's own: dynamic_cast's bad_cast, and faults as C++ exceptions.
void testRuntimeThrows() {
    Harness h;
    const uint32_t thrown = h.native([&h](x86::Cpu &c) {
        uint32_t r = 0;
        CHECK(!c.call(h.crt("__RTtypeid"), {0}, r));
        return 0u;
    });
    const uint32_t exception = h.type(".?AVexception@@");
    CHECK(h.call(h.catching(thrown, 8, exception, "c")) == 2 && !h.said().empty());
    CHECK(h.raised.back().find("bad_typeid") != std::string::npos);

    const uint32_t info = h.throwInfo({h.words({1, h.type(".H"), 0, kNone, 0, 4, 0})});
    const uint32_t translator = h.native([&h, info](x86::Cpu &c) {
        const uint32_t object = h.words({c.arg(0) & 0xff});
        uint32_t r = 0;
        CHECK(!c.call(h.crt("_CxxThrowException"), {object, info}, r));
        return 0u;
    });
    h.call(h.crt("?_set_se_translator@@YAP6AXIPAU_EXCEPTION_POINTERS@@@ZP6AXI0@Z@Z"), {translator});
    const uint32_t raises = h.native([&h](x86::Cpu &c) {
        uint32_t r = 0;
        CHECK(!c.call(h.kernel("RaiseException"), {0xe0000011, 0, 0, 0}, r));
        return 0u;
    });
    CHECK(h.call(h.catching(raises, 0, h.type(".H"), "c")) == 2 && h.said() == "ic17");
}

// On two of the host's threads by turns, each with its own.
void testThreads() {
    Harness h;
    h.process.useHostThreads();
    const uint32_t integer = h.type(".H");
    const uint32_t sleep = h.kernel("Sleep");
    const uint32_t body = h.native([&h, sleep, integer](x86::Cpu &c) {
        const uint32_t info = h.throwInfo({h.words({1, integer, 0, kNone, 0, 4, 0})});
        uint32_t r = 0;
        CHECK(!c.call(sleep, {1}, r) && !c.call(h.crt("_CxxThrowException"), {h.words({6}), info}, r));
        return 0u;
    });
    const uint32_t f = h.catching(body, 0, integer, "c");
    const uint32_t start = h.code(Code().call(f).op({0xc2, 4, 0})); // ret 4
    uint32_t codes[2]{};
    x86::Win32Process::Module program;
    program.entry = h.native([&](x86::Cpu &c) {
        const uint32_t code = h.words({0});
        uint32_t r = 0;
        uint32_t thread = 0;
        CHECK(!c.call(h.kernel("CreateThread"), {0, 0, start, 0, 0, 0}, thread) && !c.call(f, {}, codes[0]));
        CHECK(!c.call(h.kernel("WaitForSingleObject"), {thread, 5000}, r) && r == 0);
        CHECK(!c.call(h.kernel("GetExitCodeThread"), {thread, code}, r));
        codes[1] = c.read32(code);
        return 0u;
    });
    uint32_t exitCode = 1;
    CHECK(!h.process.run(program, exitCode) && exitCode == 0);
    CHECK(codes[0] == 2 && codes[1] == 2);
}

// What a vectored handler was given: the record's code, address and first
// two parameters, and the context's Eip.
struct Given {
    uint32_t code = 0;
    uint32_t address = 0;
    uint32_t parameters[2]{};
    uint32_t eip = 0;
};

// The XP-era KERNEL32 with AddVectoredExceptionHandler and
// RemoveVectoredExceptionHandler imported, as a program has them.
void importVectored(Harness &h) {
    h.process.provideXpCalls();
    test::TestPe pe;
    pe.imports = {{kKernel, {"AddVectoredExceptionHandler", "RemoveVectoredExceptionHandler"}}};
    const x86::Win32Process::Module *importer = nullptr;
    CHECK(!h.process.load("IMPORTS.dll", test::writePe(pe), importer));
}

// Vectored handlers: asked before the frames' handlers, the one added first
// asked first (or last); one may go on from the exception; a handle removed
// once.
void testVectored() {
    Harness h;
    importVectored(h);
    h.process.raiseFaults();
    const uint32_t add = h.kernel("AddVectoredExceptionHandler");
    const uint32_t remove = h.kernel("RemoveVectoredExceptionHandler");
    CHECK(add && remove);
    const uint32_t one = h.native([&h](x86::Cpu &) { return h.trace += "1", 0u; }, 4);
    const uint32_t two = h.native([&h](x86::Cpu &) { return h.trace += "2", 0u; }, 4);
    const uint32_t first = h.call(add, {0, one});
    const uint32_t second = h.call(add, {1, two}); // first, ahead of `one`
    CHECK(first && second && first != second);
    const uint32_t load = h.code(Code().op({0xa1}).word(16).op({0xc3})); // mov eax, [16]
    const uint32_t filter = h.says("f", 1);
    CHECK(h.call(tryFunction(h, load, filter, h.says("h"))) == 2);
    CHECK(h.said().rfind("21f", 0) == 0);
    // One that goes on: past the INT3 it was given.
    const uint32_t past = h.native(
        [&h](x86::Cpu &c) {
            h.trace += "p";
            const uint32_t context = c.read32(c.arg(0) + 4);
            c.write32(context + 0xb8, c.read32(context + 0xb8) + 1);
            return kNone; // EXCEPTION_CONTINUE_EXECUTION
        },
        4);
    const uint32_t third = h.call(add, {0, past});
    const uint32_t breakpoint = h.code(Code().op({0xb8}).word(7).op({0xcc, 0xc3})); // mov eax, 7; int3; ret
    CHECK(h.call(breakpoint) == 7 && h.said() == "21p");
    CHECK(h.call(remove, {third}) == 1 && h.call(remove, {third}) == 0 && h.call(remove, {0x1234}) == 0);
    CHECK(h.call(remove, {first}) == 1 && h.call(remove, {second}) == 1);
    CHECK(h.failure(breakpoint).find("INT3") != std::string::npos && h.said().empty());
}

// INT n as Windows XP answers it: 2Ah the tick count, 2Dh and CD 03
// breakpoints with their own addresses, any other an access violation at
// the INT; without raiseFaults, the end of the run.
void testInterrupts() {
    Harness h;
    importVectored(h);
    const uint32_t debugService = h.code(Code().op({0xb8}).word(1).op({0xcd, 0x2d, 0x40, 0xc3})); // inc eax skipped
    CHECK(h.failure(debugService).find("software interrupt 45") != std::string::npos);
    h.process.raiseFaults();
    Given given;
    // Keeps what it's given; goes on from where the context says, or for
    // an access violation from past the INT.
    const uint32_t keep = h.native(
        [&given](x86::Cpu &c) {
            const uint32_t record = c.read32(c.arg(0));
            const uint32_t context = c.read32(c.arg(0) + 4);
            given = {c.read32(record),
                     c.read32(record + 12),
                     {c.read32(record + 20), c.read32(record + 24)},
                     c.read32(context + 0xb8)};
            if (given.code == kAccess)
                c.write32(context + 0xb8, given.eip + 2);
            return kNone;
        },
        4);
    CHECK(h.call(h.kernel("AddVectoredExceptionHandler"), {1, keep}) != 0);
    // mov eax, 1; int 2dh; (inc eax, skipped); ret: the address a byte on
    // for service 1, eip past the byte.
    CHECK(h.call(debugService) == 1);
    CHECK(given.code == 0x80000003 && given.address == debugService + 8 && given.eip == debugService + 8);
    const uint32_t print = h.code(Code().op({0xb8}).word(0).op({0xcd, 0x2d, 0x40, 0xc3}));
    CHECK(h.call(print) == 0 && given.address == print + 7 && given.eip == print + 8);
    // CD 03: said to be at its second byte, as CC is at itself.
    const uint32_t three = h.code(Code().op({0xb8}).word(7).op({0xcd, 0x03, 0xc3}));
    CHECK(h.call(three) == 7 && given.code == 0x80000003 && given.address == three + 6 && given.eip == three + 7);
    // INT 2Ah: no exception, the tick count in EAX.
    given = {};
    const uint32_t ticks = h.kernel("GetTickCount");
    const uint32_t before = h.call(ticks);
    const uint32_t got = h.call(h.code(Code().op({0x33, 0xc0, 0xcd, 0x2a, 0xc3}))); // xor eax, eax; int 2ah; ret
    CHECK(given.code == 0 && got >= before && got <= h.call(ticks));
    // INT 21h, and 2Eh (the system calls, not had): #GP's access violation at 0xffffffff.
    for (const uint8_t vector : {0x21, 0x2e}) {
        const uint32_t at = h.code(Code().op({0xb8}).word(3).op({0xcd, vector, 0xc3}));
        CHECK(h.call(at) == 3 && given.code == kAccess && given.address == at + 5 && given.eip == at + 5);
        CHECK(given.parameters[0] == 0 && given.parameters[1] == 0xffffffffu);
    }
}

const test::Suite kSuite("common.unit.exceptions",
                         {
                             {"c++ in msvcrt", [](const std::filesystem::path &) { testCpp("MSVCRT.dll"); }},
                             {"c++ in msvcr71", [](const std::filesystem::path &) { testCpp("MSVCR71.dll"); }},
                             {"throw again", [](const std::filesystem::path &) { testThrowAgain(); }},
                             {"try in catch", [](const std::filesystem::path &) { testTryInCatch(); }},
                             {"__try", [](const std::filesystem::path &) { testTry(); }},
                             {"own handler", [](const std::filesystem::path &) { testOwnHandler(); }},
                             {"faults", [](const std::filesystem::path &) { testFaults(true, true); }},
                             {"faults, no jit", [](const std::filesystem::path &) { testFaults(true, false); }},
                             {"faults, no cache", [](const std::filesystem::path &) { testFaults(false, false); }},
                             {"simd faults", [](const std::filesystem::path &) { testSimdFaults(); }},
                             {"simd go on", [](const std::filesystem::path &) { testSimdGoOn(); }},
                             {"control words", [](const std::filesystem::path &) { testControlWords(); }},
                             {"unhandled", [](const std::filesystem::path &) { testUnhandled(); }},
                             {"runtime's own", [](const std::filesystem::path &) { testRuntimeThrows(); }},
                             {"threads", [](const std::filesystem::path &) { testThreads(); }},
                             {"vectored", [](const std::filesystem::path &) { testVectored(); }},
                             {"interrupts", [](const std::filesystem::path &) { testInterrupts(); }},
                         });

} // namespace
