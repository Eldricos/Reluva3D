// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A program's function run by a host function in its place
// (docs/common/x86/replaced-functions.md): called by the program on each
// of the processor's paths, the same bytes written as its own would, its
// own run where the host function declines or its bytes have changed, and
// the bytes found by their MD5 in a module relocated or not.
//
//   reluva-tests common.unit.replaced_functions

#include "common/md5.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/jit.h"
#include "emulation/x86/replaced_functions.h"
#include "emulation/x86/win32.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kCaller = 0x2000;
constexpr uint32_t kCopy = 0x3000;
constexpr uint32_t kSource = 0x5000;
constexpr uint32_t kDestination = 0x6000;

// copy(destination, source, count), cdecl: push esi; push edi; mov edi,
// [esp+12]; mov esi, [esp+16]; mov ecx, [esp+20]; cld; rep movsb; pop edi;
// pop esi; ret.
const std::vector<uint8_t> kCopyCode = {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0x74, 0x24, 0x10,
                                        0x8b, 0x4c, 0x24, 0x14, 0xfc, 0xf3, 0xa4, 0x5f, 0x5e, 0xc3};
constexpr uint32_t kCld = 14; // where its CLD is

// mov ebx, 5; again: push 16; push kSource; push kDestination; call kCopy;
// add esp, 12; dec ebx; jnz again; ret: five calls.
const std::vector<uint8_t> kCallerCode = {0xbb, 5, 0,    0,    0,    0x6a, 0x10, 0x68, 0x00, 0x50,
                                          0,    0, 0x68, 0x00, 0x60, 0,    0,    0xe8, 0xea, 0x0f,
                                          0,    0, 0x83, 0xc4, 0x0c, 0x4b, 0x75, 0xe9, 0xc3};

struct Machine {
    x86::Cpu cpu{16u << 20};
    enum class Path { kStepped, kLooped, kJitted };
    explicit Machine(Path path) {
        cpu.cacheOn = path != Path::kStepped;
        cpu.jitOn = path == Path::kJitted;
        cpu.setStack(0x100000);
        cpu.setCounting(true);
        std::copy(kCopyCode.begin(), kCopyCode.end(), cpu.memory().begin() + kCopy);
        std::copy(kCallerCode.begin(), kCallerCode.end(), cpu.memory().begin() + kCaller);
        for (uint32_t i = 0; i < 64; ++i)
            cpu.memory()[kSource + i] = uint8_t(0x40 + i);
    }
    bool replace() {
        const x86::HostFunction *f = x86::hostFunction("memcpy-forward");
        return f && cpu.replaceFunction(kCopy, uint32_t(kCopyCode.size()), "copy", f->fn, f->popBytes);
    }
    bool call(uint32_t address, const std::vector<uint32_t> &args = {}) {
        uint32_t result = 0;
        return !cpu.call(address, args, result);
    }
    uint64_t replacedCalls() const {
        for (const auto &[name, calls] : cpu.counts().natives)
            if (name == "copy (replaced)")
                return calls;
        return 0;
    }
};
using Path = Machine::Path;

std::vector<Path> paths() {
    std::vector<Path> p = {Path::kStepped, Path::kLooped};
    if (x86::Jit::supported())
        p.push_back(Path::kJitted);
    return p;
}

// Called by the program, the host function writes what its own would, and
// the registers its callers keep are the same, each call one instruction.
void testCalled() {
    for (Path path : paths()) {
        Machine own(path);
        Machine replaced(path);
        CHECK(replaced.replace());
        CHECK(own.call(kCaller) && replaced.call(kCaller));
        CHECK(std::equal(own.cpu.memory().begin() + kDestination, own.cpu.memory().begin() + kDestination + 16,
                         own.cpu.memory().begin() + kSource));
        CHECK(replaced.cpu.memory() == own.cpu.memory());
        for (int r : {x86::Cpu::EBX, x86::Cpu::ESP, x86::Cpu::EBP, x86::Cpu::ESI, x86::Cpu::EDI})
            CHECK(replaced.cpu.reg[size_t(r)] == own.cpu.reg[size_t(r)]);
        CHECK((replaced.cpu.flags() & 0x400) == 0);
        CHECK(replaced.replacedCalls() == 5 && own.replacedCalls() == 0);
        // The copy's 10 instructions (its REP MOVSB one) counted as one.
        CHECK(own.cpu.executed() - replaced.cpu.executed() == 5 * 9);
    }
}

// A copy into the source past its start, whose bytes depend on the order
// they're copied in, is the program's own; so is the function once its bytes
// have changed.
void testOwnCode() {
    for (Path path : paths()) {
        Machine own(path);
        Machine replaced(path);
        CHECK(replaced.replace());
        for (Machine *m : {&own, &replaced})
            CHECK(m->call(kCopy, {kSource + 1, kSource, 8}));
        CHECK(replaced.cpu.memory() == own.cpu.memory());
        CHECK(replaced.cpu.memory()[kSource + 8] == 0x40); // the first byte, carried along
        CHECK(replaced.replacedCalls() == 0);
        // Down into the source is copied in its place.
        CHECK(replaced.call(kCopy, {kSource, kSource + 2, 8}) && own.call(kCopy, {kSource, kSource + 2, 8}));
        CHECK(replaced.cpu.memory() == own.cpu.memory() && replaced.replacedCalls() == 1);
        // Its CLD made a NOP (DF is clear anyway): its own code runs, as changed.
        replaced.cpu.write8(kCopy + kCld, 0x90);
        CHECK(replaced.call(kCaller));
        CHECK(replaced.replacedCalls() == 1);
        CHECK(std::equal(replaced.cpu.memory().begin() + kDestination,
                         replaced.cpu.memory().begin() + kDestination + 16, replaced.cpu.memory().begin() + kSource));
        // And once they're as they were, the host function again.
        replaced.cpu.write8(kCopy + kCld, 0xfc);
        CHECK(replaced.call(kCaller) && replaced.replacedCalls() == 6);
    }
}

// Replaced after the program has run it: its blocks, and code made from
// them, don't run its own after.
void testReplacedLater() {
    for (Path path : paths()) {
        Machine m(path);
        CHECK(m.call(kCaller) && m.call(kCaller));
        CHECK(m.replace());
        CHECK(m.call(kCaller) && m.replacedCalls() == 5);
        // Bytes not all in memory replace nothing.
        CHECK(!m.cpu.replaceFunction(m.cpu.memorySize() - 4, 16, "past the end",
                                     x86::hostFunction("memcpy-forward")->fn));
        CHECK(!m.cpu.replaceFunction(kCopy, 0, "nothing", x86::hostFunction("memcpy-forward")->fn));
    }
}

// The MD5 of a function's bytes as in its file, wherever its module is
// loaded; and only the module named, with its bytes, is replaced.
void testFound() {
    test::TestPe pe;
    // mov eax, [base + 0x1100]; ret, and the copy after it; the address relocated.
    pe.code = {0xa1, 0x00, 0x11, 0x00, 0x10, 0xc3};
    pe.code.insert(pe.code.end(), kCopyCode.begin(), kCopyCode.end());
    pe.relocations = {1};
    pe.exports = {{"copy", 1, 6, ""}};
    const std::vector<uint8_t> file = test::writePe(pe);
    Md5 inFile;
    inFile.update(pe.code.data(), pe.code.size());
    const std::string md5 = inFile.hexDigest();

    x86::Cpu cpu(64u << 20);
    x86::Win32Process process(cpu, "test.exe");
    const x86::Win32Process::Module *first = nullptr;
    const x86::Win32Process::Module *second = nullptr;
    CHECK(!process.load("first.dll", file, first) && first);
    CHECK(!process.load("second.dll", file, second) && second);
    if (!first || !second)
        return;
    CHECK(second->base != first->base);
    CHECK(cpu.read32(second->base + 0x1001) == second->base + 0x1100);
    const auto length = uint32_t(pe.code.size());
    CHECK(x86::functionMd5(cpu, *first, 0x1000, length) == md5);
    CHECK(x86::functionMd5(cpu, *second, 0x1000, length) == md5);
    // From part way into the relocated value: its last byte, taken back.
    Md5 tail;
    tail.update(pe.code.data() + 4, pe.code.size() - 4);
    CHECK(x86::functionMd5(cpu, *second, 0x1004, length - 4) == tail.hexDigest());
    CHECK(x86::functionMd5(cpu, *second, 0x1000, second->size - 0x1000).size() == 32);
    CHECK(x86::functionMd5(cpu, *second, 0x1000, second->size - 0x1000 + 1).empty());

    Md5 copyBytes;
    copyBytes.update(kCopyCode.data(), kCopyCode.size());
    const std::string copyMd5 = copyBytes.hexDigest();
    const auto copyLength = uint32_t(kCopyCode.size());
    const std::vector<x86::FunctionReplacement> list = {
        {"SECOND.DLL", 0x1006, copyLength, copyMd5, "memcpy-forward"},
        {"second.dll", 0x1000, copyLength, copyMd5, "memcpy-forward"}, // not its bytes
        {"second.dll", 0x1006, copyLength, copyMd5, "no-such-function"},
    };
    CHECK(x86::replaceFunctions(cpu, *first, {}).empty());
    const std::vector<std::string> notes = x86::replaceFunctions(cpu, *second, list);
    CHECK(notes.size() == 2);
    CHECK(notes.size() == 2 && notes[0].find("second.dll+1000: its bytes aren't memcpy-forward's") == 0);
    CHECK(notes.size() == 2 && notes[1] == "second.dll+1006: no host function no-such-function");
    // Called through its export: replaced in the second module, not the first.
    cpu.setStack(0x100000);
    cpu.setCounting(true);
    for (uint32_t i = 0; i < 16; ++i)
        cpu.write8(kSource + i, uint8_t(i + 1));
    uint32_t result = 0;
    CHECK(!cpu.call(second->exportAddress("copy"), {kDestination, kSource, 16}, result));
    CHECK(!cpu.call(first->exportAddress("copy"), {kDestination + 16, kSource, 16}, result));
    CHECK(cpu.read8(kDestination + 15) == 16 && cpu.read8(kDestination + 31) == 16);
    const auto counts = cpu.counts();
    CHECK(std::count(counts.natives.begin(), counts.natives.end(),
                     std::pair<std::string, uint64_t>("memcpy-forward (replaced)", 1)) == 1);
    cpu.setCounting(false); // no report as the process ends
}

} // namespace

static const test::Suite kSuite("common.unit.replaced_functions",
                                {{"called", [](const std::filesystem::path &) { testCalled(); }},
                                 {"own code", [](const std::filesystem::path &) { testOwnCode(); }},
                                 {"replaced later", [](const std::filesystem::path &) { testReplacedLater(); }},
                                 {"found", [](const std::filesystem::path &) { testFound(); }}});
