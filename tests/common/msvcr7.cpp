// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Visual C++ .NET's C runtimes in the x86 emulator, MSVCR70.dll and
// MSVCR71.dll, called as a program would.
//
//   reluva-tests common.unit.msvcr7

#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kNone = 0xffffffffu;

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    const char *dll;
    std::string output;

    explicit Harness(bool first = false) : dll(first ? "MSVCR70.dll" : "MSVCR71.dll") {
        process.setProgram("game.exe", "C:\\Game\\");
        process.output = [this](const std::string &text) { output += text; };
        if (first)
            x86::addMsvcr70(process);
        else
            x86::addMsvcr71(process);
    }
    uint32_t function(const char *name) const {
        CHECK(process.provides(dll, name));
        return process.provided(dll, name);
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(function(name), args, r));
        return r;
    }
    // A result in EDX:EAX.
    uint64_t large(const char *name, const std::vector<uint32_t> &args) {
        const uint32_t low = call(name, args);
        return uint64_t(cpu.reg[x86::Cpu::EDX]) << 32 | low;
    }
    double real(const char *name, const std::vector<uint32_t> &args) {
        call(name, args);
        return cpu.fpuPop();
    }
    uint32_t method(uint32_t self, const char *name, const std::vector<uint32_t> &args) {
        cpu.reg[x86::Cpu::ECX] = self;
        return call(name, args);
    }
    // Why a call ends the run.
    std::string failure(uint32_t address, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        const Error e = cpu.call(address, args, r);
        CHECK(e);
        return e.message;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t words(const std::vector<uint32_t> &v) {
        const uint32_t a = block(uint32_t(4 * v.size() + 4));
        for (uint32_t i = 0; i < v.size(); ++i)
            cpu.write32(a + 4 * i, v[i]);
        return a;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = block(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t wide(const std::string &s) {
        const uint32_t a = block(uint32_t(2 * s.size() + 2));
        x86::writeWide(cpu, a, s, uint32_t(s.size() + 1));
        return a;
    }
    std::string wideAt(uint32_t a) const { return x86::wideString(cpu, a); }
    // A folder of the host's as C:\Game.
    void useFolder(const std::filesystem::path &folder) {
        std::filesystem::create_directories(folder);
        process.mapPath = [folder](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            return path.rfind("C:\\Game\\", 0) == 0 ? std::optional(folder / path.substr(8)) : std::nullopt;
        };
    }
};

uint32_t low(double v) {
    return uint32_t(std::bit_cast<uint64_t>(v));
}
uint32_t high(double v) {
    return uint32_t(std::bit_cast<uint64_t>(v) >> 32);
}

// Everything of MSVCRT's under each name, and nothing under another's.
void testAdding() {
    for (const bool first : {true, false}) {
        Harness h(first);
        CHECK(h.call("strlen", {h.text("four")}) == 4);
        h.call("srand", {1});
        CHECK(h.call("rand", {}) == 41);
        CHECK(!h.process.provides("MSVCRT.dll", "strlen"));
        CHECK(!h.process.provides(first ? "MSVCR71.dll" : "MSVCR70.dll", "strlen"));
    }
    // A runtime of its own for each DLL.
    Harness h;
    x86::addMsvcrt(h.process);
    CHECK(!h.process.provides("MSVCRT.dll", "_wfopen"));
    h.call("srand", {1});
    uint32_t r = 0;
    CHECK(!h.cpu.call(h.process.provided("MSVCRT.dll", "srand"), {99}, r));
    CHECK(h.call("rand", {}) == 41);
}

void testArguments() {
    Harness h;
    // Set after the runtime's there: read as the program starts.
    h.process.setCommandLine(R"("C:\Game\game.exe"  "-a b" c\\d e\"f "g\\" "h""i" )");
    const uint32_t out = h.block(12);
    h.call("__getmainargs", {out, out + 4, out + 8, 0, 0});
    const std::vector<std::string> expected{R"(C:\Game\game.exe)", "-a b", R"(c\\d)", "e\"f", R"(g\)", "h\"i"};
    CHECK(h.cpu.read32(out) == expected.size());
    const uint32_t argv = h.cpu.read32(out + 4);
    for (uint32_t i = 0; i < expected.size(); ++i)
        CHECK(h.cpu.string(h.cpu.read32(argv + 4 * i)) == expected[i]);
    CHECK(h.cpu.read32(argv + 4 * uint32_t(expected.size())) == 0);
    h.call("__wgetmainargs", {out, out + 4, out + 8, 0, 0});
    CHECK(h.wideAt(h.cpu.read32(h.cpu.read32(out + 4) + 4)) == "-a b");
    CHECK(h.cpu.read32(h.call("__p___argc", {})) == expected.size());
    CHECK(h.cpu.string(h.cpu.read32(h.call("__p__acmdln", {}))).find("\"-a b\"") != std::string::npos);
}

// Machine code that fills a jmp_buf and leaves by it: once from the same
// call, then from a function the host calls.
void testJumps() {
    Harness h;
    const uint32_t buffer = h.block(64);
    const auto code = [&h](const std::vector<uint8_t> &bytes) {
        const uint32_t a = h.block(uint32_t(bytes.size()));
        for (uint32_t i = 0; i < bytes.size(); ++i)
            h.cpu.write8(a + i, bytes[i]);
        return a;
    };
    const auto with = [](std::vector<uint8_t> &to, uint8_t op, uint32_t value) {
        to.push_back(op);
        for (int i = 0; i < 4; ++i)
            to.push_back(uint8_t(value >> (8 * i)));
    };
    std::vector<uint8_t> leave{0x6a, 7}; // push 7; push buffer; mov eax, longjmp; call eax
    with(leave, 0x68, buffer);
    with(leave, 0xb8, h.function("longjmp"));
    leave.insert(leave.end(), {0xff, 0xd0});
    std::vector<uint8_t> both{0x53, 0xbb, 0x0d, 0, 0, 0}; // push ebx; mov ebx, 13
    with(both, 0x68, buffer);                             // push buffer; mov eax, _setjmp3; call eax
    with(both, 0xb8, h.function("_setjmp3"));
    both.insert(both.end(), {0xff, 0xd0, 0x83, 0xc4, 4, 0x85, 0xc0});       // add esp, 4; test eax, eax
    both.insert(both.end(), {0x75, uint8_t(leave.size() + 2), 0x33, 0xdb}); // jnz past; xor ebx, ebx
    both.insert(both.end(), leave.begin(), leave.end());
    both.insert(both.end(), {0x03, 0xc3, 0x5b, 0xc3}); // add eax, ebx; pop ebx; ret
    h.cpu.reg[x86::Cpu::EBX] = 99;
    uint32_t r = 0;
    CHECK(!h.cpu.call(code(both), {}, r) && r == 20 && h.cpu.reg[x86::Cpu::EBX] == 99);
    // From a function the host called: its calls are given up.
    const uint32_t compare = code(leave);
    const uint32_t pair = h.words({1, 2});
    std::vector<uint8_t> sorts;
    with(sorts, 0x68, buffer);
    with(sorts, 0xb8, h.function("_setjmp3"));
    sorts.insert(sorts.end(), {0xff, 0xd0, 0x83, 0xc4, 4, 0x85, 0xc0, 0x75, 24}); // ...; jnz past
    with(sorts, 0x68, compare);
    sorts.insert(sorts.end(), {0x6a, 4, 0x6a, 2}); // push 4; push 2
    with(sorts, 0x68, pair);
    with(sorts, 0xb8, h.function("qsort"));
    sorts.insert(sorts.end(), {0xff, 0xd0, 0x83, 0xc4, 16, 0xc3}); // call eax; add esp, 16; ret
    CHECK(!h.cpu.call(code(sorts), {}, r) && r == 7);
}

// Type information as the compiler writes it.
void testTypes() {
    Harness h;
    const auto type = [&h](const std::string &name) {
        const uint32_t a = h.block(uint32_t(9 + name.size()));
        h.cpu.writeString(a + 8, name, uint32_t(name.size() + 1));
        return a;
    };
    const uint32_t top = type(".?AVTop@@");       // at 0, with First; Second at 8, Shared a virtual base
    const uint32_t first = type(".?AUFirst@@");   // Top's, public
    const uint32_t second = type(".?AVSecond@@"); // Top's, public
    const uint32_t hidden = type(".?AVHidden@@"); // Second's, private, at 8
    const uint32_t shared = type(".?AVShared@Inner@Outer@@");
    const uint32_t other = type(".?AVOther@@");
    const uint32_t firstAgain = type(".?AUFirst@@"); // another module's
    // Type, bases of its own, offset, virtual table's offset and place, attributes.
    const uint32_t bases = h.words({h.words({top, 4, 0, kNone, 0, 0}), h.words({first, 0, 0, kNone, 0, 0}),
                                    h.words({second, 1, 8, kNone, 0, 0}), h.words({hidden, 0, 8, kNone, 0, 9}),
                                    h.words({shared, 0, 0, 4, 4, 16})});
    const uint32_t hierarchy = h.words({0, 0, 5, bases});
    const auto vftable = [&](uint32_t offset) {
        return h.words({h.words({0, offset, 0, top, hierarchy}), 0}) + 4; // the locator just before it
    };
    // The virtual bases' table, at 4: Shared 16 bytes on, at 20.
    const uint32_t object = h.words({vftable(0), h.words({0, 16}), vftable(8), 0, 0, vftable(20)});
    const auto cast = [&](uint32_t from, uint32_t source, uint32_t target, uint32_t reference = 0) {
        return h.call("__RTDynamicCast", {from, 0, source, target, reference});
    };
    CHECK(cast(object, first, top) == object);
    CHECK(cast(object + 8, second, top) == object);
    CHECK(cast(object + 20, shared, top) == object);
    CHECK(cast(object, firstAgain, second) == object + 8);
    CHECK(cast(object + 8, second, shared) == object + 20);
    CHECK(cast(object, first, other) == 0);
    CHECK(cast(object, first, hidden) == 0);
    CHECK(cast(object + 8, hidden, top) == 0);
    CHECK(cast(0, first, top) == 0);
    CHECK(h.failure(h.function("__RTDynamicCast"), {object, 0, first, other, 1}).find("bad_cast") != std::string::npos);
    CHECK(h.call("__RTCastToVoid", {object + 20}) == object);
    CHECK(h.call("__RTtypeid", {object + 8}) == top);

    CHECK(h.method(first, "??8type_info@@QBEHABV0@@Z", {firstAgain}) == 1);
    CHECK(h.method(first, "??9type_info@@QBEHABV0@@Z", {second}) == 1);
    CHECK(h.method(first, "?before@type_info@@QBEHABV1@@Z", {second}) == 1);
    CHECK(h.cpu.string(h.method(first, "?name@type_info@@QBEPBDXZ", {})) == "struct First");
    CHECK(h.cpu.string(h.method(shared, "?name@type_info@@QBEPBDXZ", {})) == "class Outer::Inner::Shared");
    CHECK(h.cpu.string(h.method(type(".?AV?$List@H@@"), "?name@type_info@@QBEPBDXZ", {})) == ".?AV?$List@H@@");

    // bad_cast: exception's layout, with a copy of its message.
    const uint32_t thrown = h.block(12);
    h.method(thrown, "??0bad_cast@@QAE@PBD@Z", {h.text("wrong")});
    CHECK(h.cpu.string(h.cpu.read32(thrown + 4)) == "wrong" && h.cpu.read32(thrown + 8) == 1);
    CHECK(h.cpu.read32(thrown) == h.process.provided(h.dll, "??_7bad_cast@@6B@"));
    const uint32_t copy = h.block(12);
    h.method(copy, "??0bad_cast@@QAE@ABV0@@Z", {thrown});
    h.method(thrown, "??1bad_cast@@UAE@XZ", {});
    CHECK(h.cpu.string(h.cpu.read32(copy + 4)) == "wrong");
}

void testText() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t out = h.block(256);
    const auto printed = [&](const char *name, std::vector<uint32_t> args) {
        args.insert(args.begin(), out);
        return h.call(name, args);
    };
    CHECK(printed("swprintf", {h.wide("%s %S %hs %d %.2f"), h.wide("one"), h.text("two"), h.text("three"), 4, low(5.5),
                               high(5.5)}) == 20);
    CHECK(h.wideAt(out) == "one two three 4 5.50");
    CHECK(printed("sprintf", {h.text("%s %S %ls %c%C"), h.text("one"), h.wide("two"), h.wide("three"), 'a', 'b'}) ==
          16);
    CHECK(cpu.string(out) == "one two three ab");
    // Cut to fit: -1, but not when all but the NUL does.
    cpu.write8(out + 4, '!');
    CHECK(printed("_snprintf", {4, h.text("%d"), 1234}) == 4 && cpu.string(out) == "1234!wo three ab");
    CHECK(printed("_snprintf", {3, h.text("%d"), 5678}) == kNone && cpu.string(out, 4) == "5674");
    CHECK(h.call("_scwprintf", {h.wide("%05d"), 42}) == 5);
    // swscanf, as Star Trek: Legacy's network library reads an address
    // (NetworkManager.dll 0x10002971); its strings are UTF-16 but with h.
    const uint32_t parts = h.block(16);
    CHECK(h.call("swscanf", {h.wide("192.168.0.7"), h.wide("%d.%d.%d.%d"), parts, parts + 4, parts + 8, parts + 12}) ==
          4);
    CHECK(cpu.read32(parts) == 192 && cpu.read32(parts + 4) == 168 && cpu.read32(parts + 12) == 7);
    CHECK(h.call("swscanf", {h.wide("caf\xe9 bar"), h.wide("%s %hs"), out, out + 64}) == 2);
    CHECK(h.wideAt(out) == "caf\xe9" && cpu.read16(out + 6) == 0xe9 && cpu.string(out + 64) == "bar");
    CHECK(int32_t(h.call("swscanf", {h.wide(""), h.wide("%d"), parts})) == -1);

    const uint32_t line = h.wide("one, two");
    CHECK(h.wideAt(h.call("wcstok", {line, h.wide(", ")})) == "one");
    CHECK(h.wideAt(h.call("wcstok", {0, h.wide(", ")})) == "two");
    CHECK(h.call("wcstok", {0, h.wide(", ")}) == 0);
    CHECK(h.call("_wcsicmp", {h.wide("Abc"), h.wide("aBC")}) == 0);
    CHECK(int32_t(h.call("wcscmp", {h.wide("Abc"), h.wide("aBC")})) < 0);
    const uint32_t word = h.wide("banana");
    CHECK(h.call("wcsrchr", {word, 'n'}) == word + 8 && h.call("wcschr", {word, 0}) == word + 12);
    CHECK(h.call("wcsstr", {word, h.wide("nan")}) == word + 4 && h.call("wcsstr", {word, h.wide("x")}) == 0);
    const uint32_t end = h.block(4);
    const uint32_t number = h.wide(" -12x");
    CHECK(int32_t(h.call("wcstol", {number, end, 10})) == -12 && cpu.read32(end) == number + 8);
    CHECK(h.wideAt(h.call("_itow", {uint32_t(-255), out, 10})) == "-255");
    CHECK(h.wideAt(h.call("_itow", {uint32_t(-255), out, 16})) == "ffffff01");

    CHECK(h.call("mbstowcs", {out, h.text("caf\xe9"), 10}) == 4 && cpu.read16(out + 6) == 0xe9);
    CHECK(h.call("wcstombs", {out + 100, out, 10}) == 4 && cpu.string(out + 100) == "caf\xe9");
    cpu.write16(out, 0x20ac);
    CHECK(h.call("wcstombs", {out + 100, out, 10}) == kNone);

    CHECK(h.large("_atoi64", {h.text("-5000000000")}) == uint64_t(-5000000000));
    CHECK(cpu.string(h.call("_i64toa", {uint32_t(-5000000000), uint32_t(uint64_t(-5000000000) >> 32), out, 10})) ==
          "-5000000000");
    CHECK(cpu.string(h.call("_strrev", {h.text("abc")})) == "cba");
    const uint32_t bytes = h.text("banana");
    CHECK(h.call("_mbschr", {bytes, 'a'}) == bytes + 1);
    CHECK(h.call("_memicmp", {h.text("ABCx"), h.text("abcY"), 3}) == 0);
    CHECK(cpu.string(h.call("strerror", {2})) == "No such file or directory");
    // The macros' table: 'A' is upper case and a hexadecimal digit, EOF nothing.
    const uint32_t classes = cpu.read32(h.process.provided(h.dll, "_pctype"));
    CHECK(cpu.read16(classes + 2 * 'A') == 0x81 && cpu.read16(classes - 2) == 0);
}

// No other program is run, and the program is told so as Microsoft
// documents it: no command interpreter, and ENOENT.
void testPrograms() {
    Harness h;
    const uint32_t errnoAt = h.call("_errno", {});
    CHECK(h.call("system", {0}) == 0 && h.cpu.read32(errnoAt) == 2);
    h.cpu.write32(errnoAt, 0);
    CHECK(h.call("system", {h.text("del *.*")}) == kNone && h.cpu.read32(errnoAt) == 2);
    h.cpu.write32(errnoAt, 0);
    CHECK(h.call("_execv", {h.text("C:\\Game\\update.exe"), h.words({h.text("update.exe"), 0})}) == kNone &&
          h.cpu.read32(errnoAt) == 2);
    CHECK(h.output == "system(\"del *.*\"): other programs aren't run\n"
                      "_execv(\"C:\\Game\\update.exe\"): other programs aren't run\n");
}

void testFiles(const std::filesystem::path &folder) {
    Harness h;
    h.useFolder(folder);
    x86::Cpu &cpu = h.cpu;
    const uint32_t name = h.text("Out.txt");
    const uint32_t errnoAt = h.call("_errno", {});
    CHECK(h.call("_open", {name, 0}) == kNone && cpu.read32(errnoAt) == 2);
    const uint32_t f = h.call("_open", {name, 0x4000 | 0x100 | 2, 0x180}); // text, created, read and written
    CHECK(f == 3);
    CHECK(h.call("_open", {name, 0x100 | 0x400 | 2, 0x180}) == kNone && cpu.read32(errnoAt) == 17);
    CHECK(h.call("_write", {f, h.text("7 up\n-3.5"), 9}) == 9);
    CHECK(h.call("_filelength", {f}) == 10); // the line's end is two bytes
    CHECK(h.call("_eof", {f}) == 1 && h.call("_lseek", {f, 0, 0}) == 0 && h.call("_eof", {f}) == 0);
    const uint32_t out = h.block(300);
    CHECK(h.call("_read", {f, out, 100}) == 9 && cpu.string(out) == "7 up\n-3.5");
    CHECK(h.call("_fstat", {f, out}) == 0 && cpu.read32(out + 20) == 10);
    CHECK(h.call("_stat64", {name, out}) == 0 && cpu.read32(out + 24) == 10 && cpu.read32(out + 40) > 1500000000);
    CHECK(h.call("_close", {f}) == 0 && h.call("_close", {f}) == kNone && cpu.read32(errnoAt) == 9);
    // Added at the end, wherever it was.
    const uint32_t more = h.call("_open", {name, 0x8000 | 8 | 1});
    CHECK(h.call("_write", {more, h.text("!"), 1}) == 1 && h.call("_tell", {more}) == 11);
    h.call("_close", {more});

    const uint32_t file = h.call("_wfopen", {h.wide("Out.txt"), h.wide("r")});
    CHECK(file && h.call("_fileno", {file}) == 3);
    // Its number is in the FILE too (_file), where stdio.h's _fileno macro
    // reads it, as Star Trek: Legacy does for _filelength (0x6280df).
    CHECK(cpu.read32(file + 16) == 3 && h.call("_filelength", {3}) == 11);
    const uint32_t again = h.call("fopen", {name, h.text("rb")});
    CHECK(again && cpu.read32(again + 16) == 4 && h.call("_fileno", {again}) == 4);
    CHECK(h.call("fclose", {again}) == 0 && h.call("_filelength", {4}) == kNone); // its number gone with it
    const uint32_t opened = h.call("_open", {name, 0x8000});
    const uint32_t adopted = h.call("_fdopen", {opened, h.text("rb")});
    CHECK(adopted && cpu.read32(adopted + 16) == opened && h.call("fclose", {adopted}) == 0);
    CHECK(h.call("fscanf", {file, h.text("%d %s"), out, out + 4}) == 2);
    CHECK(cpu.read32(out) == 7 && cpu.string(out + 4) == "up");
    CHECK(h.call("fscanf", {file, h.text("%f"), out}) == 1 && cpu.read32(out) == std::bit_cast<uint32_t>(-3.5f));
    CHECK(h.call("getc", {file}) == '!' && h.call("fscanf", {file, h.text("%d"), out}) == kNone);
    CHECK(h.call("fgetpos", {file, out}) == 0 && cpu.read32(out) == 11);
    h.call("rewind", {file});
    CHECK(h.call("fgetws", {out, 20, file}) == out && h.wideAt(out) == "7 up\n");
    CHECK(h.call("fclose", {file}) == 0 && h.call("_close", {3}) == kNone);

    // 280 bytes: attributes, three times, the size, the name.
    const uint32_t search = h.call("_findfirst", {h.text("*.txt"), out});
    CHECK(search != kNone && cpu.read32(out) == 0 && cpu.read32(out + 12) > 1500000000);
    CHECK(cpu.read32(out + 16) == 11 && cpu.string(out + 20) == "Out.txt");
    CHECK(h.call("_findnext", {search, out}) == kNone && h.call("_findclose", {search}) == 0);
    CHECK(h.call("_findfirst", {h.text("*.exe"), out}) == kNone);
    CHECK(h.call("rename", {name, h.text("New.txt")}) == 0 && std::filesystem::exists(folder / "New.txt"));
    CHECK(h.call("_waccess", {h.wide("New.txt"), 0}) == 0 && h.call("_waccess", {h.wide("Out.txt"), 0}) == kNone);
    CHECK(h.cpu.string(h.call("_fullpath", {0, h.text("New.txt"), 0})) == "C:\\Game\\New.txt");
    CHECK(h.call("_unlink", {h.text("New.txt")}) == 0 && !std::filesystem::exists(folder / "New.txt"));

    h.call("puts", {h.text("said")});
    h.call("_write", {1, h.text(" and written"), 12});
    CHECK(h.output == "said\n and written");
    CHECK(h.call("getenv", {h.text("Path to")}) == 0);
    h.call("_putenv", {h.text("Path to=nowhere")});
    CHECK(cpu.string(h.call("getenv", {h.text("PATH TO")})) == "nowhere");
    h.call("_putenv", {h.text("Path to=")});
    CHECK(h.call("getenv", {h.text("Path to")}) == 0);
}

// Dated by the process where it has a date of its own, in UTC wherever it's run.
void testFixedDate() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.fixedDate = x86::Win32Process::kTestDate; // 1 November 1997
    uint32_t ms = 90500;
    h.process.milliseconds = [&ms] { return ms; };
    const uint32_t out = h.block(64);
    CHECK(h.large("_time64", {0}) == uint64_t(x86::Win32Process::kTestDate) + 90);
    CHECK(cpu.string(h.call("_strdate", {out})) == "11/01/97" && cpu.string(h.call("_strtime", {out})) == "00:01:30");
    h.call("_ftime64", {out});
    CHECK(cpu.read32(out) == uint32_t(x86::Win32Process::kTestDate) + 90 && cpu.read16(out + 8) == 500);
    CHECK(h.large("_mktime64", {h.call("_localtime64", {h.words({uint32_t(x86::Win32Process::kTestDate), 0})})}) ==
          uint64_t(x86::Win32Process::kTestDate));
    // Fields past their ranges: the 15th month of 1997, its day -1, and 61 seconds.
    const uint32_t tm = h.words({61, 59, 23, uint32_t(-1), 14, 97, 0, 0, 0});
    CHECK(h.large("_mktime64", {tm}) == 888624001); // 28 February 1998, 0:00:01
    CHECK(cpu.read32(tm) == 1 && cpu.read32(tm + 12) == 28 && cpu.read32(tm + 16) == 1 && cpu.read32(tm + 20) == 98);
}

void testNumbersAndTime() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t out = h.block(64);
    CHECK(h.large("div", {uint32_t(-17), 5}) == (uint64_t(uint32_t(-2)) << 32 | uint32_t(-3)));
    CHECK(h.real("ldexp", {low(0.75), high(0.75), 4}) == 12);
    CHECK(h.real("frexp", {low(12), high(12), out}) == 0.75 && cpu.read32(out) == 4);
    CHECK(h.call("_isnan", {0, 0x7ff80000}) == 1 && h.call("_finite", {0, 0x7ff00000}) == 0);
    CHECK(h.call("_fpclass", {low(-1), high(-1)}) == 8);
    CHECK(h.call("_rotl", {0x80000001, 4}) == 0x18 && h.call("_rotr", {0x18, 4}) == 0x80000001);

    // 10^9 seconds, within the zone of the host's.
    const uint32_t when = h.words({1000000000, 0});
    const uint32_t tm = h.call("_gmtime64", {when});
    CHECK(cpu.read32(tm) == 40 && cpu.read32(tm + 4) == 46 && cpu.read32(tm + 8) == 1 && cpu.read32(tm + 12) == 9);
    CHECK(cpu.read32(tm + 16) == 8 && cpu.read32(tm + 20) == 101 && cpu.read32(tm + 24) == 0);
    CHECK(h.call("strftime", {out, 64, h.text("%Y-%m-%d %#H"), tm}) == 13 && cpu.string(out) == "2001-09-09 01");
    CHECK(h.call("strftime", {out, 4, h.text("%Y"), tm}) == 0);
    CHECK(cpu.string(h.call("asctime", {tm})) == "Sun Sep 09 01:46:40 2001\n");
    CHECK(h.large("_mktime64", {h.call("_localtime64", {when})}) == 1000000000);
    CHECK(h.large("_time64", {out}) > 1500000000 && cpu.read32(out + 4) == 0);

    // Found, and its neighbour not, by a comparison of machine code: *a - *b.
    const std::vector<uint8_t> subtract{0x8b, 0x44, 0x24, 4, 0x8b, 0, 0x8b, 0x4c, 0x24, 8, 0x2b, 1, 0xc3};
    const uint32_t compare = h.block(uint32_t(subtract.size()));
    for (uint32_t i = 0; i < subtract.size(); ++i)
        cpu.write8(compare + i, subtract[i]);
    const uint32_t table = h.words({1, 3, 5, 7, 9});
    CHECK(h.call("bsearch", {h.words({7}), table, 5, 4, compare}) == table + 12);
    CHECK(h.call("bsearch", {h.words({4}), table, 5, 4, compare}) == 0);
    CHECK(h.call("_lfind", {h.words({9}), table, h.words({5}), 4, compare}) == table + 16);

    const uint32_t aligned = h.call("_aligned_malloc", {100, 256});
    CHECK(aligned && aligned % 256 == 0);
    const uint32_t before = h.process.memory().freeBytes();
    h.call("_aligned_free", {aligned});
    CHECK(h.process.memory().freeBytes() > before);
}

const test::Suite kSuite("common.unit.msvcr7",
                         {
                             {"adding", [](const std::filesystem::path &) { testAdding(); }},
                             {"arguments", [](const std::filesystem::path &) { testArguments(); }},
                             {"jumps", [](const std::filesystem::path &) { testJumps(); }},
                             {"types", [](const std::filesystem::path &) { testTypes(); }},
                             {"text", [](const std::filesystem::path &) { testText(); }},
                             {"programs", [](const std::filesystem::path &) { testPrograms(); }},
                             {"files", [](const std::filesystem::path &tmp) { testFiles(tmp / "msvcr7"); }},
                             {"numbers", [](const std::filesystem::path &) { testNumbersAndTime(); }},
                             {"fixed date", [](const std::filesystem::path &) { testFixedDate(); }},
                         });

} // namespace
