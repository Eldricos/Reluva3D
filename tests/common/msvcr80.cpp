// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Visual C++ 2005's C runtime in the x86 emulator, MSVCR80.dll, called as
// a program would: what it shares with MSVCR71.dll, and the secure
// functions with the invalid parameter handler.
//
//   reluva-tests common.unit.msvcr80

#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kTruncate = 0xffffffffu;
constexpr uint32_t kEinval = 22;
constexpr uint32_t kErange = 34;
constexpr uint32_t kStruncate = 80;

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    uint32_t handlerCalls = 0;
    uint32_t handler = 0;

    Harness() {
        process.setProgram("game.exe", "C:\\Game\\");
        process.output = [](const std::string &) {};
        x86::addMsvcr80(process);
        // An invalid parameter handler that counts its calls and returns,
        // so the function goes on to give its error back.
        handler = cpu.addNative("handler", [this](x86::Cpu &) {
            ++handlerCalls;
            return 0u;
        });
    }
    uint32_t function(const char *name) const {
        CHECK(process.provides("MSVCR80.dll", name));
        return process.provided("MSVCR80.dll", name);
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(function(name), args, r));
        return r;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0xcc);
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
    std::string at(uint32_t a) const { return cpu.string(a); }
    uint32_t errnoValue() {
        const uint32_t out = block(4);
        call("_get_errno", {out});
        return cpu.read32(out);
    }
};

// All of MSVCR71's under its own name, with state of its own; a bad
// parameter with no handler set ends the run, naming the function.
void testAdding() {
    Harness h;
    CHECK(h.call("strlen", {h.text("four")}) == 4);
    h.call("srand", {1});
    CHECK(h.call("rand", {}) == 41);
    CHECK(!h.process.provides("MSVCR71.dll", "strlen"));
    uint32_t r = 0;
    const Error e = h.cpu.call(h.function("strcpy_s"), {0, 4, h.text("x")}, r);
    CHECK(e && e.message.find("strcpy_s") != std::string::npos);

    CHECK(h.call("_set_invalid_parameter_handler", {h.handler}) == 0);
    CHECK(h.call("_set_invalid_parameter_handler", {h.handler}) == h.handler);
    h.call("_invalid_parameter_noinfo", {});
    CHECK(h.handlerCalls == 1 && h.errnoValue() == kEinval);
    const uint32_t encoded = h.call("_encode_pointer", {0x401000});
    CHECK(encoded != 0x401000 && h.call("_decode_pointer", {encoded}) == 0x401000);
    CHECK(h.call("_decode_pointer", {h.call("_encoded_null", {})}) == 0);
    CHECK(h.call("_configthreadlocale", {1}) == 2 && h.call("_configthreadlocale", {0}) == 1);
}

// The string functions: all of it, or nothing and an error, the handler
// told; _TRUNCATE cuts to fit.
void testStrings() {
    Harness h;
    h.call("_set_invalid_parameter_handler", {h.handler});
    const uint32_t buffer = h.block(8);
    CHECK(h.call("strcpy_s", {buffer, 8, h.text("seven")}) == 0 && h.at(buffer) == "seven");
    CHECK(h.call("strcat_s", {buffer, 8, h.text("ab")}) == 0 && h.at(buffer) == "sevenab");
    CHECK(h.call("strcat_s", {buffer, 8, h.text("c")}) == kErange && h.at(buffer).empty());
    CHECK(h.handlerCalls == 1 && h.errnoValue() == kErange);
    CHECK(h.call("strcpy_s", {buffer, 8, 0}) == kEinval && h.handlerCalls == 2);
    CHECK(h.call("strncpy_s", {buffer, 8, h.text("abcdef"), 3}) == 0 && h.at(buffer) == "abc");
    CHECK(h.call("strncpy_s", {buffer, 4, h.text("abcdef"), kTruncate}) == kStruncate && h.at(buffer) == "abc");
    CHECK(h.call("strncpy_s", {buffer, 4, h.text("abcdef"), 5}) == kErange && h.handlerCalls == 3);
    CHECK(h.call("strncpy_s", {0, 0, 0, 0}) == 0);
    CHECK(h.call("strcpy_s", {buffer, 8, h.text("ab")}) == 0);
    CHECK(h.call("strncat_s", {buffer, 8, h.text("cdefgh"), kTruncate}) == kStruncate && h.at(buffer) == "abcdefg");
    CHECK(h.call("strnlen", {h.text("four"), 2}) == 2 && h.call("strnlen", {h.text("four"), 9}) == 4);

    const uint32_t wide = h.block(16);
    CHECK(h.call("wcscpy_s", {wide, 8, h.wide("wide")}) == 0 && h.call("wcscat_s", {wide, 8, h.wide("!")}) == 0);
    CHECK(x86::wideString(h.cpu, wide) == "wide!");
    CHECK(h.call("wcscat_s", {wide, 8, h.wide("abc")}) == kErange && x86::wideString(h.cpu, wide).empty());
    CHECK(h.call("wcsnlen", {h.wide("four"), 9}) == 4);

    const uint32_t context = h.block(4);
    const uint32_t line = h.text(" one, two");
    CHECK(h.at(h.call("strtok_s", {line, h.text(" ,"), context})) == "one");
    CHECK(h.at(h.call("strtok_s", {0, h.text(" ,"), context})) == "two");
    CHECK(h.call("strtok_s", {0, h.text(" ,"), context}) == 0);
    const uint32_t upper = h.text("MiXeD");
    CHECK(h.call("_strlwr_s", {upper, 6}) == 0 && h.at(upper) == "mixed");
    CHECK(h.call("_strupr_s", {upper, 5}) == kEinval && h.at(upper).empty());

    const uint32_t bytes = h.block(4);
    CHECK(h.call("memcpy_s", {bytes, 4, h.text("xyz"), 4}) == 0 && h.at(bytes) == "xyz");
    CHECK(h.call("memcpy_s", {bytes, 4, h.text("toolong"), 5}) == kErange && h.cpu.read32(bytes) == 0);
    h.cpu.write32(bytes, 0x00636261);
    CHECK(h.call("memmove_s", {bytes, 4, h.text("toolong"), 5}) == kErange && h.at(bytes) == "abc");
}

// Formatted text: sprintf_s gives -1 and empties the buffer if it won't
// fit; _snprintf_s takes a count, or cuts with _TRUNCATE; the numbers'.
void testFormatted() {
    Harness h;
    h.call("_set_invalid_parameter_handler", {h.handler});
    const uint32_t buffer = h.block(8);
    CHECK(h.call("sprintf_s", {buffer, 8, h.text("%d-%s"), 42, h.text("ok")}) == 5 && h.at(buffer) == "42-ok");
    CHECK(h.call("sprintf_s", {buffer, 4, h.text("%d"), 12345}) == kTruncate && h.at(buffer).empty());
    CHECK(h.handlerCalls == 1);
    CHECK(h.call("_snprintf_s", {buffer, 8, kTruncate, h.text("%s"), h.text("too long")}) == kTruncate);
    CHECK(h.at(buffer) == "too lon" && h.handlerCalls == 1);
    CHECK(h.call("_snprintf_s", {buffer, 8, 3, h.text("%s"), h.text("abcdef")}) == kTruncate && h.at(buffer) == "abc");
    CHECK(h.call("_snprintf_s", {buffer, 8, 6, h.text("%d"), 7}) == 1 && h.at(buffer) == "7");
    CHECK(h.call("_snprintf_s", {buffer, 4, 6, h.text("%s"), h.text("abcdef")}) == kTruncate && h.handlerCalls == 2);
    const uint32_t wide = h.block(16);
    CHECK(h.call("swprintf_s", {wide, 8, h.wide("%s=%d"), h.wide("n"), 3}) == 3 &&
          x86::wideString(h.cpu, wide) == "n=3");

    CHECK(h.call("_itoa_s", {255, buffer, 8, 16}) == 0 && h.at(buffer) == "ff");
    CHECK(h.call("_itoa_s", {123456, buffer, 4, 10}) == kErange && h.at(buffer).empty());
    CHECK(h.call("_i64toa_s", {0, 1, buffer, 8, 10}) == kErange);
    const uint32_t large = h.block(24);
    CHECK(h.call("_i64toa_s", {0, 1, large, 24, 10}) == 0 && h.at(large) == "4294967296");
    CHECK(h.call("_itoa_s", {1, buffer, 8, 1}) == kEinval);
}

// Files, the environment, paths and time through the plain functions.
void testFilesAndTime(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::ofstream(tmp / "data.txt") << "hello";
    Harness h;
    h.call("_set_invalid_parameter_handler", {h.handler});
    h.process.mapPath = [tmp](const std::string &path, bool) -> std::optional<std::filesystem::path> {
        return path.rfind("C:\\Game\\", 0) == 0 ? std::optional(tmp / path.substr(8)) : std::nullopt;
    };
    const uint32_t file = h.block(4);
    CHECK(h.call("fopen_s", {file, h.text("C:\\Game\\data.txt"), h.text("r")}) == 0 && h.cpu.read32(file));
    CHECK(h.call("fgetc", {h.cpu.read32(file)}) == 'h');
    CHECK(h.call("fopen_s", {file, h.text("C:\\Game\\none.txt"), h.text("r")}) == 2 && h.cpu.read32(file) == 0);

    h.call("_putenv", {h.text("RELUVA=yes")});
    const uint32_t length = h.block(4);
    const uint32_t value = h.block(8);
    CHECK(h.call("getenv_s", {length, value, 8, h.text("RELUVA")}) == 0 && h.at(value) == "yes");
    CHECK(h.cpu.read32(length) == 4);
    CHECK(h.call("getenv_s", {length, value, 2, h.text("RELUVA")}) == kErange && h.cpu.read32(length) == 4);
    CHECK(h.call("getenv_s", {length, value, 8, h.text("NOT_SET")}) == 0 && h.cpu.read32(length) == 0);
    const uint32_t copy = h.block(4);
    CHECK(h.call("_dupenv_s", {copy, length, h.text("RELUVA")}) == 0 && h.at(h.cpu.read32(copy)) == "yes");

    const uint32_t drive = h.block(4);
    const uint32_t dir = h.block(64);
    const uint32_t name = h.block(8);
    const uint32_t ext = h.block(8);
    CHECK(h.call("_splitpath_s", {h.text("C:\\Game\\maps\\one.map"), drive, 4, dir, 64, name, 8, ext, 8}) == 0);
    CHECK(h.at(drive) == "C:" && h.at(dir) == "\\Game\\maps\\" && h.at(name) == "one" && h.at(ext) == ".map");
    CHECK(h.call("_splitpath_s", {h.text("C:\\longname.map"), drive, 4, dir, 64, name, 4, ext, 8}) == kErange);
    CHECK(h.at(drive).empty() && h.at(name).empty());
    const uint32_t path = h.block(32);
    CHECK(h.call("_makepath_s", {path, 32, h.text("D"), h.text("save"), h.text("one"), h.text("sav")}) == 0);
    CHECK(h.at(path) == "D:save\\one.sav");

    const uint32_t when = h.block(8);
    h.cpu.write32(when, 86400 * 2);
    h.cpu.write32(when + 4, 0);
    const uint32_t tm = h.block(36);
    CHECK(h.call("_gmtime64_s", {tm, when}) == 0 && h.cpu.read32(tm + 12) == 3 && h.cpu.read32(tm + 20) == 70);
    const uint32_t text = h.block(26);
    CHECK(h.call("asctime_s", {text, 26, tm}) == 0 && h.at(text) == "Sat Jan 03 00:00:00 1970\n");
    CHECK(h.call("asctime_s", {text, 25, tm}) == kErange && h.at(text).empty());
    const uint32_t date = h.block(9);
    CHECK(h.call("_strdate_s", {date, 9}) == 0 && h.at(date).size() == 8 && h.at(date)[2] == '/');

    const uint32_t converted = h.block(4);
    const uint32_t wide = h.block(16);
    CHECK(h.call("mbstowcs_s", {converted, wide, 8, h.text("abc"), kTruncate}) == 0);
    CHECK(h.cpu.read32(converted) == 4 && x86::wideString(h.cpu, wide) == "abc");
    const uint32_t narrow = h.block(4);
    CHECK(h.call("wcstombs_s", {converted, narrow, 4, h.wide("abcdef"), kTruncate}) == kStruncate);
    CHECK(h.at(narrow) == "abc");
}

const test::Suite
    kSuite("common.unit.msvcr80",
           {
               {"adding", [](const std::filesystem::path &) { testAdding(); }},
               {"strings", [](const std::filesystem::path &) { testStrings(); }},
               {"formatted", [](const std::filesystem::path &) { testFormatted(); }},
               {"files and time", [](const std::filesystem::path &tmp) { testFilesAndTime(tmp / "msvcr80"); }},
           });

} // namespace
