// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Loading 16-bit Windows programs and DLLs, built here: their entry points,
// relocations and segments as read, and then a program and its DLL run on
// the 16-bit processor.
//
//   reluva-tests common.unit.ne_loader

#include "common/ne.h"
#include "emulation/x86/cpu16.h"
#include "emulation/x86/ne_loader.h"
#include "emulation/x86/segment_memory.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using x86::Cpu16;
using x86::farPointer;
using x86::NeLoader;
using x86::SegmentMemory;
using Bytes = std::vector<uint8_t>;
using Source = NeRelocation::Source;
using Target = NeRelocation::Target;

void add16(Bytes &b, uint32_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}
void set16(Bytes &b, size_t at, size_t v) {
    b[at] = uint8_t(v);
    b[at + 1] = uint8_t(v >> 8);
}
void addName(Bytes &b, std::string_view s) {
    b.push_back(uint8_t(s.size()));
    b.insert(b.end(), s.begin(), s.end());
}

struct Fixup {
    int source = 0;
    int target = 0; // with 4 for additive
    uint16_t offset = 0;
    uint16_t first = 0;
    uint16_t second = 0;
};
struct TestSegment {
    Bytes data;
    uint16_t flags = 0; // 1: data, 8: iterated
    std::vector<Fixup> fixups;
    uint16_t memorySize = 0; // 0: the data's
};
struct TestModule {
    std::string name;
    uint16_t flags = 0;
    std::vector<TestSegment> segments;
    std::vector<std::string> imports; // modules
    std::string importedName;         // at 1 in the names
    Bytes entries;                    // the entry table
    std::vector<std::pair<std::string, uint16_t>> exports;
    uint16_t autoData = 0;
    uint16_t heap = 0;
    uint16_t stack = 0;
    uint16_t start = 0; // in segment 1
};

Bytes build(const TestModule &m) {
    constexpr size_t kNe = 0x40;
    constexpr size_t kUnit = 16;
    Bytes f(kNe + 0x40);
    f[0] = 'M';
    f[1] = 'Z';
    f[0x3c] = kNe;
    f[kNe] = 'N';
    f[kNe + 1] = 'E';
    f[kNe + 0x36] = 2;
    const auto here = [&](size_t field) { set16(f, kNe + field, f.size() - kNe); };
    set16(f, kNe + 0x0c, m.flags);
    set16(f, kNe + 0x0e, m.autoData);
    set16(f, kNe + 0x10, m.heap);
    set16(f, kNe + 0x12, m.stack);
    set16(f, kNe + 0x14, m.start);
    set16(f, kNe + 0x16, 1);
    set16(f, kNe + 0x1a, m.flags & 0x8000 ? 0 : m.autoData);
    set16(f, kNe + 0x1c, m.segments.size());
    set16(f, kNe + 0x1e, m.imports.size());
    set16(f, kNe + 0x32, 4);
    here(0x22);
    const size_t table = f.size();
    f.resize(table + m.segments.size() * 8);
    here(0x24);
    here(0x26);
    addName(f, m.name);
    add16(f, 0);
    for (const auto &[name, ordinal] : m.exports) {
        addName(f, name);
        add16(f, ordinal);
    }
    f.push_back(0);
    Bytes names = {0};
    if (!m.importedName.empty())
        addName(names, m.importedName);
    here(0x28);
    for (const std::string &module : m.imports) {
        add16(f, uint32_t(names.size()));
        addName(names, module);
    }
    here(0x2a);
    f.insert(f.end(), names.begin(), names.end());
    here(0x04);
    set16(f, kNe + 0x06, m.entries.size());
    f.insert(f.end(), m.entries.begin(), m.entries.end());
    for (size_t i = 0; i < m.segments.size(); ++i) {
        const TestSegment &s = m.segments[i];
        f.resize((f.size() + kUnit - 1) / kUnit * kUnit);
        set16(f, table + i * 8, f.size() / kUnit);
        set16(f, table + i * 8 + 2, s.data.size());
        set16(f, table + i * 8 + 4, s.flags | (s.fixups.empty() ? 0u : 0x100u));
        set16(f, table + i * 8 + 6, s.memorySize ? s.memorySize : s.data.size());
        f.insert(f.end(), s.data.begin(), s.data.end());
        if (s.fixups.empty())
            continue;
        add16(f, uint32_t(s.fixups.size()));
        for (const Fixup &x : s.fixups) {
            f.push_back(uint8_t(x.source));
            f.push_back(uint8_t(x.target));
            add16(f, x.offset);
            add16(f, x.first);
            add16(f, x.second);
        }
    }
    return f;
}

constexpr uint16_t kLibraryFlags = 0x8001;
constexpr uint16_t kProgramFlags = 0x0002;

// A DLL with a counter in its data: its start puts the heap's size there, and
// Next (ordinal 3, exported) adds its argument and gives the sum.
TestModule library() {
    TestModule m;
    m.name = "COUNTER";
    m.flags = kLibraryFlags;
    m.autoData = 2;
    m.heap = 0x100;
    // Start: mov [0], cx; mov ax, 1; retf
    TestSegment code;
    code.data = {0x89, 0x0e, 0, 0, 0xb8, 1, 0, 0xcb};
    code.data.resize(0x10, 0x90);
    // Next: push ds; pop ax; nop; push bp; mov bp, sp; push ds; mov ds, ax;
    // mov ax, [bp+6]; add [0], ax; mov ax, [0]; pop ds; pop bp; retf 2
    const Bytes next = {0x1e, 0x58, 0x90, 0x55, 0x8b, 0xec, 0x1e, 0x8e, 0xd8, 0x8b, 0x46, 0x06,
                        0x01, 0x06, 0,    0,    0xa1, 0,    0,    0x1f, 0x5d, 0xca, 2,    0};
    code.data.insert(code.data.end(), next.begin(), next.end());
    TestSegment data;
    data.data = {0, 0};
    data.flags = 1;
    m.segments = {code, data};
    // Two ordinals nothing has, then one movable entry.
    m.entries = {2, 0, 1, 0xff, 3, 0xcd, 0x3f, 1, 0x10, 0, 0};
    m.exports = {{"NEXT", 3}};
    return m;
}

// A program that calls its import and leaves the sum in its data. Its
// callback (ordinal 1, exported) gives the word at DS:2.
TestModule program(const Fixup &import) {
    TestModule m;
    m.name = "Main";
    m.flags = kProgramFlags;
    m.autoData = 2;
    m.heap = 0x200;
    m.stack = 0x401;
    // push 5; call far import; push 6; call far import; mov [0], ax; int 20h
    TestSegment code;
    code.data = {0x6a, 5, 0x9a, 8, 0, 0, 0, 0x6a, 6, 0x9a, 0xff, 0xff, 0, 0, 0xa3, 0, 0, 0xcd, 0x20};
    code.data[3] = 10; // the first place leads to the second
    code.data.resize(0x20, 0x90);
    // mov ax, ds; nop; push ds; mov ds, ax; mov ax, [2]; pop ds; retf
    const Bytes callback = {0x8c, 0xd8, 0x90, 0x1e, 0x8e, 0xd8, 0xa1, 2, 0, 0x1f, 0xcb};
    code.data.insert(code.data.end(), callback.begin(), callback.end());
    code.fixups = {import};
    TestSegment data;
    data.data = {0, 0, 0x77, 0x07, 0};
    data.flags = 1;
    m.segments = {code, data};
    m.imports = {"KERNEL", "Counter"};
    m.importedName = "NEXT";
    m.entries = {1, 1, 1, 0x20, 0, 0};
    m.exports = {{"CALLBACK", 1}};
    return m;
}
constexpr Fixup kByOrdinal = {.source = 3, .target = 1, .offset = 3, .first = 2, .second = 3};
constexpr Fixup kByName = {.source = 3, .target = 2, .offset = 3, .first = 2, .second = 1};

struct Machine {
    Cpu16 cpu{0x80000};
    SegmentMemory memory{cpu};
    NeLoader loader{cpu, memory};
};

bool has(const std::string &text, const char *part) {
    return text.find(part) != std::string::npos;
}

void testFormat() {
    TestModule m = program(kByName);
    m.segments[0].fixups.push_back({.source = 5, .target = 7, .offset = 0, .first = 5});
    m.segments[0].fixups.push_back({.source = 2, .target = 4, .offset = 1, .first = 0xff, .second = 1});
    // Three of 1, 2 and then two of 9.
    m.segments.push_back({.data = {3, 0, 2, 0, 1, 2, 2, 0, 1, 0, 9}, .flags = 9, .fixups = {}});
    const Bytes file = build(m);
    NeImage ne;
    CHECK(!parseNe(file, ne));
    CHECK(ne.autoData == 2 && ne.heapSize == 0x200 && ne.stackSize == 0x401 && ne.codeSegment == 1);
    CHECK(ne.entries.size() == 1 && ne.entry(1) && ne.entry(1)->offset == 0x20 && ne.entry(1)->isExported());
    CHECK(!ne.entry(0) && !ne.entry(2) && ne.exportedAs.size() == 1 && ne.exportedAs.contains("CALLBACK"));
    std::vector<NeRelocation> r;
    CHECK(!readNeRelocations(file, ne, 1, r) && r.size() == 3);
    if (r.size() == 3) {
        CHECK(r[0].target == Target::kName && r[0].name == "NEXT" && r[0].module == "Counter" && !r[0].additive);
        CHECK(r[0].source == Source::kPointer && r[0].offset == 3 && r[1].target == Target::kFloatingPoint);
        CHECK(r[2].segment == 1 && r[2].segmentOffset == 0x20 && r[2].additive && r[2].source == Source::kSegment);
    }
    Bytes data;
    CHECK(!readNeSegment(file, ne, 3, data) && data == Bytes({1, 2, 1, 2, 1, 2, 9, 9}));
    CHECK(readNeSegment(file, ne, 4, data) && readNeSegment(file, ne, 0, data) && readNeRelocations(file, ne, 4, r));

    NeImage lib;
    CHECK(!parseNe(build(library()), lib) && lib.entries.size() == 1 && lib.entry(3) && lib.entry(3)->segment == 1);

    // Cut anywhere, it reads nothing past its end and fails or gives less.
    for (size_t size = 0; size < file.size(); ++size) {
        const Bytes cut(file.begin(), file.begin() + ptrdiff_t(size));
        if (parseNe(cut, ne))
            continue;
        bool less = false;
        for (uint16_t i = 1; i <= 3; ++i)
            less |= bool(readNeSegment(cut, ne, i, data)) | bool(readNeRelocations(cut, ne, i, r));
        CHECK(less);
    }
    // Relocations that lead nowhere.
    for (const Fixup &x : {Fixup{.source = 1}, Fixup{.source = 5, .first = 7}, Fixup{.source = 5, .first = 0xff},
                           Fixup{.source = 3, .target = 1, .first = 3}, Fixup{.source = 3, .target = 2, .first = 1}}) {
        TestModule bad = program(x);
        const Bytes b = build(bad);
        CHECK(!parseNe(b, ne) && readNeRelocations(b, ne, 1, r));
    }
}

void testMemory() {
    Cpu16 cpu(0x50000);
    SegmentMemory memory(cpu);
    const uint16_t a = memory.allocate(100);
    const uint16_t huge = memory.allocate(0x20001);
    const uint16_t c = memory.allocate(0, true);
    CHECK(memory.size(a) == 128 && memory.size(huge) == 0x20020 && memory.size(c) == 32 && c == huge + 24);
    CHECK(memory.size(uint16_t(huge + 8)) == 0 && !memory.free(uint16_t(huge + 8)) && !memory.free(0));
    // Its tiles follow each other, and the first reaches all of it with 32-bit offsets.
    CHECK(cpu.descriptor(uint16_t(huge + 16)).base == cpu.descriptor(huge).base + 0x20000);
    CHECK(cpu.descriptor(huge).limit == 0x2001f && cpu.descriptor(uint16_t(huge + 16)).limit == 0x1f);
    CHECK(cpu.descriptor(c).code && !cpu.descriptor(c).writable);
    CHECK(!memory.allocate(0x40000) && !memory.allocate(0xffffffff));
    // A block takes the place of one freed, as zeros.
    cpu.write32(farPointer(huge, 0), 0xffffffff);
    CHECK(memory.free(huge) && !memory.free(huge));
    const uint16_t again = memory.allocate(0x10000);
    CHECK(cpu.descriptor(again).base == 128 && cpu.read32(farPointer(again, 0)) == 0);
}

void testRun() {
    for (const Fixup &import : {kByOrdinal, kByName}) {
        Machine m;
        m.loader.readLibrary = [](const std::string &name, Bytes &file) {
            file = build(library());
            return name == "COUNTER";
        };
        NeLoader::Module *main = nullptr;
        const Error loaded = m.loader.load(build(program(import)), main);
        CHECK(!loaded && main && m.loader.missing().empty());
        if (!main)
            return;
        const NeLoader::Module *counter = m.loader.module("Counter");
        CHECK(counter && m.loader.module("MAIN") == main && m.loader.moduleOf(main->instance) == main);
        CHECK(m.loader.moduleOf(counter->handle) == counter && !m.loader.moduleOf(0));

        // Its data of 5 bytes, a stack and a heap, each at an even place.
        CHECK(!m.loader.enter(*main, 0));
        CHECK(m.cpu.get16(Cpu16::SP) == 6 + 0x402 && m.cpu.segment(Cpu16::SS) == main->instance);
        CHECK(m.cpu.get16(Cpu16::DI) == main->instance && m.cpu.get16(Cpu16::CX) == 0x200);
        CHECK(!m.loader.initializeLibraries() && !m.loader.initializeLibraries());
        CHECK(m.cpu.get16(Cpu16::SP) == 6 + 0x402 && m.cpu.segment(Cpu16::DS) == main->instance);
        CHECK(m.cpu.read16(farPointer(counter->instance, 0)) == 0x100);
        m.cpu.interrupt = [](Cpu16 &cpu, uint8_t) {
            cpu.abort("ended");
            return true;
        };
        CHECK(has(m.cpu.run().message, "ended"));
        CHECK(m.cpu.read16(farPointer(main->instance, 0)) == 0x100 + 5 + 6);

        // A program's exports take their data segment from a thunk.
        const x86::FarPointer callback = m.loader.procedure("main", "callback");
        CHECK(callback == farPointer(main->selectors[0], 0x20) && callback == m.loader.procedure("main", "", 1));
        CHECK(!m.loader.procedure("main", "NONE") && !m.loader.procedure("NONE", "NEXT"));
        const x86::FarPointer thunk = m.loader.makeThunk(callback, main->instance);
        m.cpu.setSegment(Cpu16::DS, 0);
        uint32_t result = 0;
        CHECK(!m.cpu.call(thunk, {}, result) && uint16_t(result) == 0x777);
        CHECK(m.loader.freeThunk(thunk) && !m.loader.freeThunk(thunk) && !m.loader.freeThunk(callback));
        CHECK(m.loader.makeThunk(callback, main->instance) == thunk);
    }
}

void testNative() {
    Machine m;
    uint16_t sum = 0;
    m.loader.addFunction("counter", 3, "Next", [&](Cpu16 &cpu) {
        sum = uint16_t(sum + cpu.arg16(0));
        cpu.set16(Cpu16::AX, sum);
        return uint16_t(2);
    });
    m.loader.addValue("KERNEL", 114, "__AHINCR", 8);
    // C++ goes before a file, and numbers are imported as offsets.
    m.loader.readLibrary = [](const std::string &, Bytes &) {
        CHECK(false);
        return false;
    };
    TestModule p = program(kByName);
    p.segments[1].data.resize(12, 0xff);
    p.segments[1].data[10] = 1;
    p.segments[1].data[11] = 0;
    p.segments[1].fixups = {{.source = 5, .target = 1, .offset = 6, .first = 1, .second = 114},
                            {.source = 5, .target = 5, .offset = 10, .first = 1, .second = 114},
                            {.source = 0, .target = 4, .offset = 4, .first = 2, .second = 0x1203}};
    NeLoader::Module *main = nullptr;
    CHECK(!m.loader.load(build(p), main) && main);
    if (!main)
        return;
    CHECK(m.cpu.read16(farPointer(main->instance, 6)) == 8 && m.cpu.read16(farPointer(main->instance, 10)) == 9);
    CHECK(m.cpu.read16(farPointer(main->instance, 4)) == 0xff03);
    CHECK(!m.loader.enter(*main, 0) && has(m.cpu.run().message, "interrupt 20") && sum == 11);
    CHECK(m.loader.procedure("COUNTER", "NEXT") == m.loader.procedure("COUNTER", "", 3));
}

void testFailures() {
    Machine m;
    // Nothing gives its import: it loads, and fails at the call.
    NeLoader::Module *main = nullptr;
    CHECK(!m.loader.load(build(program(kByOrdinal)), main) && main);
    CHECK(m.loader.missing() == std::vector<std::string>{"COUNTER.3"});
    CHECK(!m.loader.enter(*main, 0) && has(m.cpu.run().message, "COUNTER.3 isn't supported"));
    NeLoader::Module *other = nullptr;
    CHECK(has(m.loader.load(build(program(kByOrdinal)), other).message, "loaded already") && !other);

    const auto failure = [](const Bytes &file, const Bytes &dll = {}) {
        Machine n;
        n.loader.readLibrary = [&](const std::string &name, Bytes &out) {
            out = dll;
            return name == "COUNTER" && !dll.empty();
        };
        const uint16_t next = n.memory.allocate(16);
        n.memory.free(next);
        NeLoader::Module *module = nullptr;
        Error e = n.loader.load(file, module);
        // A module that failed leaves nothing behind.
        CHECK(!e || (!n.loader.module("MAIN") && n.memory.allocate(16) == next));
        if (!e && !(e = n.loader.enter(*module, 0)))
            e = n.loader.initializeLibraries();
        return e.message;
    };
    TestModule p = program(kByOrdinal);
    p.stack = 0xfffc;
    CHECK(has(failure(build(p)), "more than a segment"));
    p = program(kByOrdinal);
    p.segments[0].data[3] = 3;
    failure(build(p)); // a place that leads to itself, which has to end
    p.segments[0].data[3] = 0xf0;
    CHECK(has(failure(build(p)), "past its end"));
    p = program(kByOrdinal);
    p.flags |= 0x800;
    CHECK(has(failure(build(p)), "loads itself"));
    p.flags = kProgramFlags | 0x2000;
    CHECK(has(failure(build(p)), "linked with errors"));
    CHECK(has(failure(build(library())), "is a library"));
    CHECK(has(failure(build(program(kByOrdinal)), {1, 2, 3}), "COUNTER: Not an executable"));
    // A DLL that says it can't start.
    TestModule dll = library();
    dll.segments[0].data[5] = 0;
    CHECK(has(failure(build(program(kByOrdinal)), build(dll)), "COUNTER couldn't start"));
    // DLLs that import from each other.
    dll = library();
    dll.imports = {"MAIN"};
    CHECK(failure(build(program(kByOrdinal)), build(dll)).empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.ne_loader",
                                        {
                                            {"format", [](const std::filesystem::path &) { testFormat(); }},
                                            {"memory", [](const std::filesystem::path &) { testMemory(); }},
                                            {"run", [](const std::filesystem::path &) { testRun(); }},
                                            {"native", [](const std::filesystem::path &) { testNative(); }},
                                            {"failures", [](const std::filesystem::path &) { testFailures(); }},
                                        });
