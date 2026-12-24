// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MSVCRT.dll's rarer functions, which are there only once a program imports
// them, and its type information, which an engine asks for.
//
//   reluva-tests common.unit.msvcrt

#include "emulation/x86/cpu.h"
#include "emulation/x86/crt.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kRuntime = "MSVCRT.dll";
constexpr uint32_t kNone = 0xffffffffu;

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    std::string output;

    explicit Harness(const std::filesystem::path &folder = {}, bool classes = false) {
        process.output = [this](const std::string &text) { output += text; };
        if (!folder.empty())
            process.mapPath = [folder](const std::string &path, bool) -> std::optional<std::filesystem::path> {
                return folder / path.substr(path.rfind('\\') + 1);
            };
        x86::addMsvcrt(process, classes);
    }
    void import(const std::vector<std::string> &names) {
        const x86::Win32Process::Module *module = nullptr;
        CHECK(!process.load("test.dll", test::makePe({{{kRuntime, names}}}), module));
        CHECK(process.missingImports().empty());
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(process.provides(kRuntime, name));
        CHECK(!cpu.call(process.provided(kRuntime, name), args, r));
        return r;
    }
    double real(const char *name, double x, uint32_t more = 0) {
        uint32_t words[2];
        std::memcpy(words, &x, 8);
        call(name, {words[0], words[1], more});
        return cpu.fpuPop();
    }
    uint32_t words(const std::vector<uint32_t> &v) {
        const uint32_t a = process.memory().alloc(uint32_t(4 * v.size()));
        for (uint32_t i = 0; i < v.size(); ++i)
            cpu.write32(a + 4 * i, v[i]);
        return a;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
};

// Not there till a program imports them, so the addresses of the rest stay
// as they were.
void testNumbersAndText() {
    Harness h;
    for (const char *name : {"acos", "asin", "frexp", "puts", "rewind", "_chsize", "__RTDynamicCast"})
        CHECK(!h.process.provides(kRuntime, name));
    h.import({"acos", "asin", "frexp", "puts"});
    CHECK(h.real("acos", 1) == 0 && h.real("asin", 0) == 0);
    CHECK(h.real("acos", 0) == h.real("asin", 1)); // both half of pi
    const uint32_t exponent = h.words({0});
    CHECK(h.real("frexp", -12, exponent) == -0.75 && h.cpu.read32(exponent) == 4);
    CHECK(h.real("frexp", 0.25, exponent) == 0.5 && h.cpu.read32(exponent) == kNone);
    CHECK(h.real("frexp", 0, exponent) == 0 && h.cpu.read32(exponent) == 0);
    CHECK(h.call("puts", {h.text("a line")}) != kNone && h.output == "a line\n");
}

void testFiles(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::ofstream(tmp / "a.dat", std::ios::binary) << "0123456789";
    Harness h(tmp);
    h.import({"rewind", "_chsize"});
    const auto number = [&](uint32_t file) { return h.cpu.read32(file + 16); }; // _file

    const uint32_t file = h.call("fopen", {h.text("C:\\a.dat"), h.text("r+b")});
    CHECK(file != 0);
    CHECK(h.call("fgetc", {file}) == '0' && h.call("fgetc", {file}) == '1');
    h.call("ungetc", {'x', file});
    h.call("rewind", {file});
    CHECK(h.call("fgetc", {file}) == '0');
    // Read past the end, then rewound: no longer at it.
    h.call("fseek", {file, 0, 2});
    CHECK(h.call("fgetc", {file}) == kNone && h.call("feof", {file}) != 0);
    h.call("rewind", {file});
    CHECK(h.call("feof", {file}) == 0);
    // Cut, then made longer with zeros.
    CHECK(h.call("_chsize", {number(file), 4}) == 0 && std::filesystem::file_size(tmp / "a.dat") == 4);
    CHECK(h.call("_chsize", {number(file), 6}) == 0);
    h.call("fclose", {file});
    std::ifstream in(tmp / "a.dat", std::ios::binary);
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == std::string("0123\0\0", 6));

    // One opened to read stays whole; a number of no file is refused.
    const uint32_t read = h.call("fopen", {h.text("C:\\a.dat"), h.text("rb")});
    CHECK(h.call("_chsize", {number(read), 1}) == kNone && std::filesystem::file_size(tmp / "a.dat") == 6);
    CHECK(h.call("_chsize", {0x7777, 1}) == kNone);
    h.call("fclose", {read});
}

// dynamic_cast from a base at 8 to the whole object, to a class it isn't,
// and that to a reference, which throws.
void testTypes() {
    Harness h({}, true);
    const auto type = [&h](const std::string &name) {
        const uint32_t a = h.process.memory().alloc(uint32_t(9 + name.size()));
        h.cpu.write32(a, 0);
        h.cpu.write32(a + 4, 0);
        h.cpu.writeString(a + 8, name, uint32_t(name.size() + 1));
        return a;
    };
    const uint32_t whole = type(".?AVWhole@@");
    const uint32_t base = type(".?AVBase@@");
    const uint32_t other = type(".?AVOther@@");
    const uint32_t bases = h.words({h.words({whole, 1, 0, kNone, 0, 0}), h.words({base, 0, 8, kNone, 0, 0})});
    const uint32_t hierarchy = h.words({0, 0, 2, bases});
    const auto vftable = [&](uint32_t offset) { return h.words({h.words({0, offset, 0, whole, hierarchy}), 0}) + 4; };
    const uint32_t object = h.words({vftable(0), 0, vftable(8)});
    CHECK(h.call("__RTDynamicCast", {object + 8, 0, base, whole, 0}) == object);
    CHECK(h.call("__RTDynamicCast", {object + 8, 0, base, other, 0}) == 0);
    uint32_t r = 0;
    const Error thrown = h.cpu.call(h.process.provided(kRuntime, "__RTDynamicCast"), {object, 0, whole, other, 1}, r);
    CHECK(thrown && thrown.message.find("bad_cast") != std::string::npos);
}

const test::Suite kSuite("common.unit.msvcrt",
                         {
                             {"numbers and text", [](const std::filesystem::path &) { testNumbersAndText(); }},
                             {"files", [](const std::filesystem::path &tmp) { testFiles(tmp / "msvcrt"); }},
                             {"types", [](const std::filesystem::path &) { testTypes(); }},
                         });

} // namespace
