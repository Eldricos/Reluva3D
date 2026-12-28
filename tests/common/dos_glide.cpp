// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS Glide on the 32-bit machine (docs/common/dos/glide.md): a program
// that imports from GLIDE2X, as one DOS/4GW loads GLIDE2X.OVL for,
// opens the Voodoo, clears to red and swaps, its stack as it was after
// calls in both conventions, and the monitor shows the Voodoo's picture
// until the window is closed; and what's refused: such a program on a
// machine without the Voodoo, a name in Watcom's register convention, an
// import by ordinal, and saving once Glide has been used.
//
//   reluva-tests common.unit.dos_glide

#include "emulation/dos/machine.h"
#include "emulation/x86/glide/glide2_x86.h"
#include "emulation/pc/clock.h"
#include "tests/support/le_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using Cpu = x86::Cpu;
using Bytes = std::vector<uint8_t>;

struct Folder {
    stdfs::path root;
    explicit Folder(const stdfs::path &at) : root(at) {
        stdfs::remove_all(root);
        stdfs::create_directories(root / "c");
    }
    ~Folder() {
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    void put(const stdfs::path &path, const Bytes &bytes) const {
        std::ofstream(root / path, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    }
};

// Where in the data object the program keeps things.
constexpr uint32_t kImports = 0x00; // each import's address, 4 bytes each
constexpr uint32_t kStackBefore = 0x40;
constexpr uint32_t kStackAfter = 0x44;
constexpr uint32_t kOpened = 0x48;

// The program: grGlideInit, grSstWinOpen at 640x480, grBufferClear to
// red by C's convention (popping its own arguments), grBufferSwap, ESP
// kept before and after; then, once a flag at 0x50 is set from outside,
// grSstWinClose; and a wait.
Bytes program(const std::vector<std::string> &names, bool byOrdinal = false) {
    Bytes code;
    std::vector<std::pair<uint16_t, uint32_t>> fixups; // where in the code, and the data's offset
    const auto bytes = [&](std::initializer_list<uint8_t> b) { code.insert(code.end(), b); };
    const auto imm32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
    };
    const auto data = [&](uint32_t offset) {
        fixups.emplace_back(uint16_t(code.size()), offset);
        imm32(0);
    };
    const auto push = [&](uint32_t v) {
        code.push_back(0x68);
        imm32(v);
    };
    const auto call = [&](size_t import) {
        bytes({0xff, 0x15}); // call [import]
        data(kImports + 4 * uint32_t(import));
    };
    bytes({0x89, 0x25}); // mov [before], esp
    data(kStackBefore);
    call(0);                                        // grGlideInit
    for (uint32_t v : {1u, 2u, 0u, 0u, 0u, 7u, 0u}) // aux, colour buffers, origin, ARGB, refresh, 640x480, window
        push(v);
    call(1);       // grSstWinOpen
    bytes({0xa3}); // mov [opened], eax
    data(kOpened);
    push(0xffff);
    push(0);
    push(0x00ff0000);
    call(2);                   // grBufferClear, by C's convention
    bytes({0x83, 0xc4, 0x0c}); // add esp, 12
    push(1);
    call(3);             // grBufferSwap
    bytes({0x89, 0x25}); // mov [after], esp
    data(kStackAfter);
    const size_t wait = code.size();
    bytes({0x83, 0x3d}); // cmp dword [0x50], 0
    data(0x50);
    bytes({0x00, 0x74, 0x00}); // je wait
    code.back() = uint8_t(int8_t(int(wait) - int(code.size())));
    call(4);             // grSstWinClose
    bytes({0xeb, 0xfe}); // jmp $

    test::TestLe le;
    le.imports = {"GLIDE2X"};
    le.procedures = names;
    test::TestLeObject c;
    c.data = code;
    c.data.resize(0x1000, 0x90);
    c.base = 0x10000;
    test::TestLeObject d;
    d.data.assign(0x1000, 0);
    d.base = 0x20000;
    d.flags = 0x2003;
    test::TestLeObject stack;
    stack.data.assign(0x2000, 0);
    stack.base = 0x30000;
    stack.flags = 0x2003;
    le.objects = {c, d, stack};
    le.espObject = 3;
    le.esp = 0x2000;
    le.fixups = {{}, {}, {}, {}};
    for (const auto &[at, offset] : fixups) {
        const Bytes r = test::leFixup(7, int16_t(at), 2, offset);
        le.fixups[0].insert(le.fixups[0].end(), r.begin(), r.end());
    }
    for (size_t i = 0; i < names.size(); ++i) {
        const int16_t at = int16_t(kImports + 4 * i);
        const Bytes r = byOrdinal ? test::leFixupImport(7, at, 1, uint8_t(i + 1))
                                  : test::leFixupImportName(7, at, 1, test::leProcedure(le, i));
        le.fixups[1].insert(le.fixups[1].end(), r.begin(), r.end());
    }
    return test::writeLe(le);
}

const std::vector<std::string> kNames = {"_grGlideInit@0", "_grSstWinOpen@28", "_grBufferClear", "_grBufferSwap@4",
                                         "_grSstWinClose@0"};

dos::Machine::Settings settings(const Folder &f, bool voodoo) {
    dos::Machine::Settings s;
    s.memoryBytes = 16u << 20;
    s.instructionsPerSecond = 10000000;
    s.drives['C'] = f.root / "c";
    s.writes = f.root / "writes";
    s.program = "C:\\GAME.EXE";
    if (voodoo) {
        glide::Board board;
        CHECK(glide::boardByName("voodoo1", board));
        s.glide = board;
    }
    return s;
}

void testProgram(const stdfs::path &tmp) {
    const Folder f(tmp / "glide");
    f.put("c/GAME.EXE", program(kNames));
    dos::Machine m(settings(f, true));
    CHECK(!m.load());
    CHECK(m.glide() != nullptr);
    CHECK(m.whyNotSaved().empty());
    CHECK(!m.run(pc::kClockRate / 20));
    CHECK(!m.ended());
    const uint32_t data = m.objects()[1];
    CHECK(m.cpu().read32(data + kOpened) == 1);
    CHECK(m.cpu().read32(data + kStackAfter) == m.cpu().read32(data + kStackBefore));
    CHECK(m.glide()->calls().at("grBufferClear") == 1 && m.glide()->calls().at("grBufferSwap") == 1);

    // The Voodoo's picture, red all over, in place of the VGA's.
    const pc::Vga::Frame shown = m.frame();
    CHECK(shown.width == 640 && shown.height == 480);
    CHECK(shown.direct.size() == 640u * 480u * 3u);
    CHECK(shown.direct[0] == 0xff && shown.direct[1] == 0 && shown.direct[2] == 0);
    CHECK(shown.direct[shown.direct.size() - 3] == 0xff);
    CHECK(m.whyNotSaved() == "it has used Glide");
    Bytes file;
    CHECK(m.save(file));

    // Closed, the monitor has the VGA's picture again.
    m.cpu().write32(data + 0x50, 1);
    CHECK(!m.run(pc::kClockRate / 20));
    CHECK(m.glide()->calls().at("grSstWinClose") == 1);
    const pc::Vga::Frame vga = m.frame();
    CHECK(vga.direct.empty() && vga.width == m.vga().frame().width);
}

void testRefused(const stdfs::path &tmp) {
    const Folder f(tmp / "glide-refused");
    // No Voodoo: no library to import from.
    f.put("c/GAME.EXE", program(kNames));
    dos::Machine without(settings(f, false));
    const Error none = without.load();
    CHECK(none && none.message.find("_grGlideInit@0 from GLIDE2X") != std::string::npos);
    CHECK(without.glide() == nullptr);

    // Watcom's register convention, a procedure the library hasn't, and an ordinal.
    for (const std::string &name : {std::string("grGlideInit_"), std::string("_grNoSuchThing@4")}) {
        std::vector<std::string> names = kNames;
        names[0] = name;
        f.put("c/GAME.EXE", program(names));
        dos::Machine m(settings(f, true));
        const Error e = m.load();
        CHECK(e && e.message.find(name + " from GLIDE2X") != std::string::npos);
    }
    f.put("c/GAME.EXE", program(kNames, true));
    dos::Machine ordinals(settings(f, true));
    const Error e = ordinals.load();
    CHECK(e && e.message.find("ordinal 1 from GLIDE2X") != std::string::npos);

    // Too little memory for the Voodoo's below the VGA's.
    dos::Machine::Settings small = settings(f, true);
    small.memoryBytes = 8u << 20;
    f.put("c/GAME.EXE", program(kNames));
    dos::Machine cramped(small);
    CHECK(cramped.load());
}

// A program that loads GLIDE2X itself, as GTA's demo does: DOS/4G's
// FF00h for the kernel's selector in GS, the package list walked to
// LINEXE_LOADER's procedures, and LINEXE_LOADMODULE and
// LINEXE_GETPROCADDR reached by a far jump with a 16:16 return into a
// 16-bit object (4), which jumps back to the flat code. The names are in
// 16-bit objects of their own (4 and 5), the result in another (6); the
// procedure found, grGlideInit, is then called.
Bytes loadingProgram() {
    Bytes code;
    std::vector<std::pair<size_t, Bytes>> fixups; // page, record
    const auto bytes = [&](std::initializer_list<uint8_t> b) { code.insert(code.end(), b); };
    const auto imm32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
    };
    const auto data = [&](uint32_t offset) { // a 32-bit offset into the data object
        fixups.emplace_back(0, test::leFixup(7, int16_t(code.size()), 2, offset));
        imm32(0);
    };
    const auto selector = [&](uint16_t object) { // a 16-bit selector, in a PUSH's immediate
        fixups.emplace_back(0, test::leFixup(2, int16_t(code.size()), object, 0));
        code.push_back(0);
        code.push_back(0);
    };
    bytes({0x89, 0x25}); // mov [before], esp
    data(0x20);
    bytes({0xb8, 0x00, 0xff, 0x00, 0x00, 0xba, 0x78, 0x00, 0x00, 0x00, 0xcd, 0x21}); // FF00h, DX 78h
    bytes({0xa3});
    data(0x00); // mov [0], eax
    bytes({0x8c, 0x2d});
    data(0x04);                                                          // mov [4], gs
    bytes({0x65, 0x8b, 0x1d, 0x42, 0, 0, 0});                            // mov ebx, gs:[42h]: the first package
    bytes({0x89, 0xd8, 0xc1, 0xe8, 0x10, 0x8e, 0xc0, 0x0f, 0xb7, 0xdb}); // es:bx
    bytes({0x26, 0x8b, 0x4b, 0x12});                                     // mov ecx, es:[ebx+12h]: its procedures
    bytes({0x89, 0xc8, 0xc1, 0xe8, 0x10, 0x8e, 0xe0, 0x0f, 0xb7, 0xc9}); // fs:cx
    bytes({0x64, 0x8b, 0x41, 0x04, 0xa3});                               // the first's, LINEXE_LOADMODULE
    data(0x08);
    bytes({0x64, 0x8b, 0x41, 0x1c, 0xa3}); // the fourth's, LINEXE_GETPROCADDR
    data(0x0c);
    // LINEXE_LOADMODULE(4:20h), returning to 4:0.
    bytes({0x66, 0x68});
    selector(4);
    bytes({0x66, 0x68, 0x20, 0x00, 0x66, 0x68});
    selector(4);
    bytes({0x66, 0x68, 0x00, 0x00, 0x66, 0xff, 0x2d});
    data(0x08);
    const size_t loaded = code.size();
    bytes({0x83, 0xc4, 0x04, 0xa3}); // add esp, 4; mov [10h], eax
    data(0x10);
    // LINEXE_GETPROCADDR(handle, 5, 6), returning to 4:8.
    bytes({0x68});
    selector(6);
    bytes({0x00, 0x00, 0x68});
    selector(5);
    bytes({0x00, 0x00, 0x0f, 0xb7, 0xc0, 0x50, 0x66, 0x68});
    selector(4);
    bytes({0x66, 0x68, 0x08, 0x00, 0x66, 0xff, 0x2d});
    data(0x0c);
    const size_t found = code.size();
    bytes({0x83, 0xc4, 0x0c, 0xa3}); // add esp, 12; mov [14h], eax
    data(0x14);
    bytes({0xff, 0x15}); // call [6:0], the procedure found
    fixups.emplace_back(0, test::leFixup(7, int16_t(code.size()), 6, 0));
    imm32(0);
    bytes({0x89, 0x25}); // mov [after], esp
    data(0x24);
    bytes({0xeb, 0xfe});

    // Object 4: at 0 and 8, a far jump back to the flat code; its name at 20h.
    Bytes thunk(0x1000, 0);
    for (const auto &[at, to] : {std::pair<int16_t, size_t>{0, loaded}, {8, found}}) {
        thunk[size_t(at)] = 0x66;
        thunk[size_t(at) + 1] = 0xea;
        fixups.emplace_back(4, test::leFixup(7, int16_t(at + 2), 1, uint32_t(to)));
        fixups.emplace_back(4, test::leFixup(2, int16_t(at + 6), 1, 0));
    }
    std::memcpy(thunk.data() + 0x20, "glide2x.ovl", 12);

    test::TestLe le;
    test::TestLeObject c;
    c.data = code;
    c.data.resize(0x1000, 0x90);
    c.base = 0x10000;
    test::TestLeObject d;
    d.data.assign(0x1000, 0);
    d.base = 0x20000;
    d.flags = 0x2003;
    test::TestLeObject stack;
    stack.data.assign(0x2000, 0);
    stack.base = 0x30000;
    stack.flags = 0x2003;
    test::TestLeObject sixteen;
    sixteen.data = thunk;
    sixteen.base = 0x40000;
    sixteen.flags = 0x0005; // readable, executable, 16-bit
    test::TestLeObject name;
    name.data.assign(0x1000, 0);
    std::memcpy(name.data.data(), "_GRGLIDEINIT@0", 15);
    name.base = 0x50000;
    name.flags = 0x0003;
    test::TestLeObject result;
    result.data.assign(0x1000, 0);
    result.base = 0x60000;
    result.flags = 0x0003;
    le.objects = {c, d, stack, sixteen, name, result};
    le.espObject = 3;
    le.esp = 0x2000;
    le.fixups.assign(8, {});
    for (const auto &[page, r] : fixups)
        le.fixups[page].insert(le.fixups[page].end(), r.begin(), r.end());
    return test::writeLe(le);
}

void testModuleLoader(const stdfs::path &tmp) {
    const Folder f(tmp / "glide-loader");
    f.put("c/GAME.EXE", loadingProgram());
    dos::Machine m(settings(f, true));
    std::vector<std::string> lines;
    m.log = [&](const std::string &line) { lines.push_back(line); };
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate / 20));
    CHECK(!m.ended());
    const uint32_t data = m.objects()[1];
    Cpu &cpu = m.cpu();
    CHECK((cpu.read32(data) & 0xff) == 0xff);
    const uint16_t kernel = cpu.read16(data + 4);
    const dos::Dpmi::Descriptor *k = m.dpmi().descriptor(kernel);
    CHECK(k != nullptr);
    CHECK(cpu.read16(data + 0x10) == 1);    // the module's handle
    CHECK(cpu.read16(data + 0x14) == 0);    // found
    const uint32_t result = m.objects()[5]; // a 16:32 pointer to the procedure, in the flat code segment
    CHECK(cpu.read32(result) == m.glide()->exports().at("_grGlideInit@0"));
    CHECK(cpu.read16(result + 4) == dos::Dpmi::kCode);
    CHECK(m.glide()->calls().at("grGlideInit") == 1);
    CHECK(cpu.read32(data + 0x24) == cpu.read32(data + 0x20));
    CHECK(lines.size() == 2 && lines[0] == "DOS/16M: LINEXE_LOADMODULE glide2x.ovl: 1");

    // The 16-bit object's segment starts at its first byte.
    const uint16_t thunk = cpu.read16(m.objects()[3] + 6); // its far jump's selector is object 1's
    CHECK(thunk == dos::Dpmi::kCode);

    // Without the Voodoo, there's no kernel: GS is as it was, the flat
    // data's, and the program walks that, as with an extender without
    // the package (its run may end in a fault).
    dos::Machine without(settings(f, false));
    CHECK(!without.load());
    (void)without.run(pc::kClockRate / 20);
    CHECK(without.cpu().read16(without.objects()[1] + 4) == dos::Dpmi::kData);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.dos_glide", {
                                                                     {"a program using Glide", testProgram},
                                                                     {"what's refused", testRefused},
                                                                     {"DOS/16M's module loader", testModuleLoader},
                                                                 });
