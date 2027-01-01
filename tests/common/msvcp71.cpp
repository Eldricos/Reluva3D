// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reluva's MSVCP71.dll in the x86 emulator, called as Star Trek: Legacy's
// code calls it: building its objects in its own memory, reading their
// fields inline, and making its own streams from the library's parts.
//
//   reluva-tests common.unit.msvcp71

#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcp71.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "common/fs.h"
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

// The mangled names, as the game imports them.
const char *const kStringChars = "??0?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@PBD@Z";
const char *const kStringAppendChars = "??Y?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV01@PBD@Z";
const char *const kStringAppendChar = "??Y?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV01@D@Z";
const char *const kStringFind = "?find@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBEIPBDI@Z";
const char *const kStringSubstr = "?substr@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBE?AV12@II@Z";
const char *const kStringCStr = "?c_str@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBEPBDXZ";
const char *const kStringEqChars = "??$?8DU?$char_traits@D@std@@V?$allocator@D@1@@std@@YA_NABV?$basic_string@DU?$"
                                   "char_traits@D@std@@V?$allocator@D@2@@0@PBD@Z";
const char *const kStringDestroy = "??1?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@XZ";
const char *const kPutChars =
    "??$?6U?$char_traits@D@std@@@std@@YAAAV?$basic_ostream@DU?$char_traits@D@std@@@0@AAV10@PBD@Z";
const char *const kPutInt = "??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QAEAAV01@H@Z";
const char *const kPutFloat = "??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QAEAAV01@M@Z";
const char *const kGetInt = "??5?$basic_istream@DU?$char_traits@D@std@@@std@@QAEAAV01@AAH@Z";
const char *const kGetFloat = "??5?$basic_istream@DU?$char_traits@D@std@@@std@@QAEAAV01@AAM@Z";
const char *const kGetline = "?getline@?$basic_istream@DU?$char_traits@D@std@@@std@@QAEAAV12@PADH@Z";
const char *const kSetf = "?setf@ios_base@std@@QAEHHH@Z";
const char *const kIosDestroy = "??1?$basic_ios@DU?$char_traits@D@std@@@std@@UAE@XZ";
const char *const kStreambuf = "??0?$basic_streambuf@DU?$char_traits@D@std@@@std@@IAE@XZ";
const char *const kIstream = "??0?$basic_istream@DU?$char_traits@D@std@@@std@@QAE@PAV?$basic_streambuf@DU?$"
                             "char_traits@D@std@@@1@_N1@Z";
const char *const kIos = "??0?$basic_ios@DU?$char_traits@D@std@@@std@@IAE@XZ";

// The emulated process with the library loaded, and ways to call it.
struct Harness {
    x86::Cpu cpu{64u << 20};
    x86::Win32Process process{cpu};
    const x86::Win32Process::Module *lib = nullptr;
    std::filesystem::path folder;
    uint32_t r = 0;

    explicit Harness(const std::filesystem::path &tmp = {}) : folder(tmp / "Game") {
        if (!tmp.empty())
            std::filesystem::create_directories(folder);
        process.setProgram("Legacy.exe", "C:\\Game\\");
        process.mapPath = [this](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            if (folder.empty() || path.rfind("C:\\Game\\", 0) != 0)
                return std::nullopt;
            return fs::findFile(folder, path.substr(8)).value_or(folder / path.substr(8));
        };
        x86::addMsvcr71(process);
        CHECK(!x86::loadMsvcp71(process, lib));
        if (lib) {
            CHECK(!process.attach(*lib));
            CHECK(process.missingImports().empty());
        }
    }

    uint32_t fn(const char *name) const {
        const uint32_t a = lib ? lib->exportAddress(name) : 0;
        CHECK(a != 0);
        return a;
    }
    uint32_t alloc(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0xcc); // as stack memory would be: not zero
        return a;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t method(uint32_t self, const char *name, const std::vector<uint32_t> &args) {
        cpu.reg[x86::Cpu::ECX] = self;
        CHECK(!cpu.call(fn(name), args, r));
        return r;
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(fn(name), args, r));
        return r;
    }
    uint32_t callAt(uint32_t address, const std::vector<uint32_t> &args) {
        CHECK(!cpu.call(address, args, r));
        return r;
    }
    // A string's characters, read as the game's inline c_str() does.
    std::string chars(uint32_t s) const {
        const uint32_t at = cpu.read32(s + 0x18) < 16 ? s + 4 : cpu.read32(s + 4);
        return cpu.string(at, cpu.read32(s + 0x14));
    }
};

uint32_t bits(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}
float real(uint32_t b) {
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

void testStrings() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    // 0x1c bytes, in place up to 15 characters.
    const uint32_t s = h.alloc(0x1c);
    h.method(s, kStringChars, {h.text("short")});
    CHECK(cpu.read32(s + 0x14) == 5 && cpu.read32(s + 0x18) == 15 && cpu.string(s + 4) == "short");
    h.method(s, kStringAppendChars, {h.text(" and then longer")});
    CHECK(cpu.read32(s + 0x14) == 21 && cpu.read32(s + 0x18) >= 21 && h.chars(s) == "short and then longer");
    CHECK(h.method(s, kStringCStr, {}) == cpu.read32(s + 4));
    h.method(s, kStringAppendChar, {'!'});
    CHECK(h.chars(s) == "short and then longer!");
    CHECK(h.method(s, kStringFind, {h.text("then"), 0}) == 10);
    CHECK(h.method(s, kStringFind, {h.text("absent"), 0}) == 0xffffffffu);
    const uint32_t part = h.alloc(0x1c);
    CHECK(h.method(s, kStringSubstr, {part, 6, 3}) == part && h.chars(part) == "and");
    CHECK((h.call(kStringEqChars, {part, h.text("and")}) & 0xff) == 1);
    CHECK((h.call(kStringEqChars, {part, h.text("an")}) & 0xff) == 0);
    // Strings are moved by copying their bytes, as the game's containers do.
    const uint32_t moved = h.alloc(0x1c);
    for (uint32_t i = 0; i < 0x1c; ++i)
        cpu.write8(moved + i, cpu.read8(part + i));
    CHECK(h.chars(moved) == "and");
    h.method(s, kStringDestroy, {});
    h.method(moved, kStringDestroy, {});
    CHECK(cpu.read32(s + 0x14) == 0 && cpu.read32(s + 0x18) == 15);
    CHECK(cpu.read32(h.lib->exportAddress("?npos@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@2IB")) ==
          0xffffffffu);
}

void testStringStreams() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    // stringstream: 0x88 bytes, the ostream at +8, the ios at +0x54.
    const uint32_t ss = h.alloc(0x88);
    h.method(ss, "??0?$basic_stringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@H@Z", {3, 1});
    const uint32_t ios = ss + 0x54;
    CHECK(ss + cpu.read32(cpu.read32(ss) + 4) == ios && ss + 8 + cpu.read32(cpu.read32(ss + 8) + 4) == ios);
    CHECK(cpu.read32(ios + 0x28) == ss + 0xc && cpu.read32(ios + 8) == 0 && cpu.read8(ios + 0x30) == ' ');
    const uint32_t out = ss + 8;
    CHECK(h.call(kPutChars, {out, h.text("n = ")}) == out);
    h.method(out, kPutInt, {42});
    h.call(kPutChars, {out, h.text(" x = ")});
    h.method(out, kPutFloat, {bits(1.5f)});
    // setw as the game uses it: the manipulator's function called with the
    // stream's ios_base.
    const uint32_t manip = h.alloc(8);
    CHECK(h.call("?setw@std@@YA?AU?$_Smanip@H@1@H@Z", {manip, 5}) == manip && cpu.read32(manip + 4) == 5);
    h.callAt(cpu.read32(manip), {ios, cpu.read32(manip + 4)});
    CHECK(cpu.read32(ios + 0x18) == 5);
    h.method(out, kPutInt, {7});
    CHECK(cpu.read32(ios + 0x18) == 0);
    // Hex, as the game sets it: setf(hex, basefield).
    h.method(ios, kSetf, {0x800, 0xe00});
    h.call(kPutChars, {out, h.text(" ")});
    h.method(out, kPutInt, {255});
    const uint32_t str = h.alloc(0x1c);
    h.method(ss,
             "?str@?$basic_stringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBE?AV?$basic_string@DU?$"
             "char_traits@D@std@@V?$allocator@D@2@@2@XZ",
             {str});
    CHECK(h.chars(str) == "n = 42 x = 1.5    7 ff");
    // Read back from the start: it's open both ways.
    h.method(ios, kSetf, {0x200, 0xe00});
    const uint32_t word = h.alloc(16);
    h.method(ss, kGetline, {word, 5});
    CHECK(cpu.string(word) == "n = " && cpu.read32(ios + 8) == 2); // full before the end of the line
    h.method(ss, "??_D?$basic_stringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEXXZ", {});

    // istringstream: 0x84 bytes, the ios at +0x50.
    const uint32_t from = h.alloc(0x1c);
    h.method(from, kStringChars, {h.text("12 3.25 x")});
    const uint32_t is = h.alloc(0x84);
    h.method(is,
             "??0?$basic_istringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@ABV?$basic_string@DU?$char_"
             "traits@D@std@@V?$allocator@D@2@@1@H@Z",
             {from, 1, 1});
    const uint32_t isIos = is + 0x50;
    CHECK(is + cpu.read32(cpu.read32(is) + 4) == isIos && cpu.read32(isIos + 0x28) == is + 8);
    const uint32_t value = h.alloc(4);
    h.method(is, kGetInt, {value});
    CHECK(cpu.read32(value) == 12 && cpu.read32(isIos + 8) == 0);
    h.method(is, kGetFloat, {value});
    CHECK(real(cpu.read32(value)) == 3.25f && cpu.read32(isIos + 8) == 0);
    h.method(is, kGetInt, {value});
    CHECK(cpu.read32(value) == bits(3.25f) && cpu.read32(isIos + 8) == 2);
    h.method(is, "??_D?$basic_istringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEXXZ", {});

    // ostringstream: the buffer at +4, the ios at +0x4c.
    const uint32_t os = h.alloc(0x80);
    h.method(os, "??0?$basic_ostringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@H@Z", {2, 1});
    CHECK(os + cpu.read32(cpu.read32(os) + 4) == os + 0x4c);
    h.call(kPutChars, {os, h.text("a long line, longer than the first block the buffer takes")});
    h.method(os,
             "?str@?$basic_ostringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QBE?AV?$basic_string@DU?$char_"
             "traits@D@std@@V?$allocator@D@2@@2@XZ",
             {str});
    CHECK(h.chars(str) == "a long line, longer than the first block the buffer takes");
    h.method(os, "??_D?$basic_ostringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEXXZ", {});
}

// An istrstream as the game builds one (0x469dd0): its vbtable, the ios,
// the istream's part, then the strstreambuf at +8 with the game's own
// vftable of the library's functions, and _Init over its text.
void testGameStrstream() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t is = h.alloc(0x5c + 0x34);
    const uint32_t vbtable = h.alloc(8);
    cpu.write32(vbtable, 0);
    cpu.write32(vbtable + 4, 0x5c);
    cpu.write32(is, vbtable);
    const uint32_t ios = is + 0x5c;
    h.method(ios, kIos, {});
    const uint32_t buffer = is + 8;
    h.method(is, kIstream, {buffer, 0, 0, 0});
    h.method(buffer, kStreambuf, {});
    const uint32_t vft = h.alloc(13 * 4);
    const uint32_t ours = cpu.read32(buffer);
    for (int i = 0; i < 13; ++i)
        cpu.write32(vft + 4 * i, cpu.read32(ours + 4 * i));
    cpu.write32(vft + 4 * 1, h.fn("?overflow@strstreambuf@std@@MAEHH@Z"));
    cpu.write32(vft + 4 * 2, h.fn("?pbackfail@strstreambuf@std@@MAEHH@Z"));
    cpu.write32(vft + 4 * 4, h.fn("?underflow@strstreambuf@std@@MAEHXZ"));
    cpu.write32(vft + 4 * 8, h.fn("?seekoff@strstreambuf@std@@MAE?AV?$fpos@H@2@JHH@Z"));
    cpu.write32(vft + 4 * 9, h.fn("?seekpos@strstreambuf@std@@MAE?AV?$fpos@H@2@V32@H@Z"));
    cpu.write32(buffer, vft);
    const std::string line = "640 480 0.75";
    h.method(buffer, "?_Init@strstreambuf@std@@IAEXHPAD0H@Z", {uint32_t(line.size()), h.text(line), 0, 2});
    CHECK(cpu.read32(ios + 0x28) == buffer);
    const uint32_t value = h.alloc(4);
    h.method(is, kGetInt, {value});
    CHECK(cpu.read32(value) == 640);
    h.method(is, kGetInt, {value});
    CHECK(cpu.read32(value) == 480);
    h.method(is, kGetFloat, {value});
    CHECK(real(cpu.read32(value)) == 0.75f && cpu.read32(ios + 8) == 1); // read to the end
    // Its destructors as the game calls them: both with the ios.
    h.method(ios, "??1istrstream@std@@UAE@XZ", {});
    h.method(ios, kIosDestroy, {});

    // A strstreambuf growing as it's written (0x4dbc20: _Init(n, 0, 0, 0)).
    const uint32_t sb = h.alloc(0x54);
    h.method(sb, kStreambuf, {});
    cpu.write32(sb, vft);
    h.method(sb, "?_Init@strstreambuf@std@@IAEXHPAD0H@Z", {0, 0, 0, 0});
    const std::string longText = "0123456789abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    CHECK(h.method(sb, "?xsputn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@MAEHPBDH@Z",
                   {h.text(longText), uint32_t(longText.size())}) == longText.size());
    const uint32_t back = h.alloc(128);
    CHECK(h.method(sb, "?xsgetn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@MAEHPADH@Z", {back, 128}) ==
              longText.size() &&
          cpu.string(back, uint32_t(longText.size())) == longText);
    const uint32_t pos = h.alloc(24);
    h.method(sb, "?seekoff@strstreambuf@std@@MAE?AV?$fpos@H@2@JHH@Z", {pos, 10, 0, 1});
    CHECK(cpu.read32(pos) == 10);
    CHECK(h.method(sb, "?xsgetn@?$basic_streambuf@DU?$char_traits@D@std@@@std@@MAEHPADH@Z", {back, 3}) == 3 &&
          cpu.string(back, 3) == "abc");
    h.method(sb, "??1strstreambuf@std@@UAE@XZ", {});
}

void testFiles(const std::filesystem::path &tmp) {
    Harness h(tmp);
    x86::Cpu &cpu = h.cpu;
    // ofstream: 0x94 bytes, the filebuf at +4 with its FILE at +0x5c.
    const uint32_t out = h.alloc(0x94);
    h.method(out, "??0?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAE@PBDHH@Z",
             {h.text("C:\\Game\\Scores.txt"), 2, 0x1b6, 1});
    CHECK(out + cpu.read32(cpu.read32(out) + 4) == out + 0x60);
    CHECK(cpu.read32(out + 0x5c) != 0 && cpu.read32(out + 0x60 + 8) == 0);
    h.call(kPutChars, {out, h.text("score ")});
    h.method(out, kPutInt, {7});
    h.call(kPutChars, {out, h.text("\nsecond line\n")});
    h.method(out, "??_D?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAEXXZ", {});
    std::ifstream written(tmp / "Game" / "Scores.txt", std::ios::binary);
    // Opened without ios::binary, so in text mode: each line ends in CR LF.
    CHECK(std::string(std::istreambuf_iterator<char>(written), {}) == "score 7\r\nsecond line\r\n");

    // ifstream: 0x98 bytes, the FILE at +0x60, the ios at +0x64.
    const uint32_t in = h.alloc(0x98);
    h.method(in, "??0?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAE@PBDHH@Z",
             {h.text("C:\\Game\\Scores.txt"), 1, 0x1b6, 1});
    const uint32_t ios = in + 0x64;
    CHECK(in + cpu.read32(cpu.read32(in) + 4) == ios && cpu.read32(in + 0x60) != 0);
    const uint32_t line = h.alloc(64);
    h.method(in, kGetline, {line, 64});
    CHECK(cpu.string(line) == "score 7" && cpu.read32(in + 4) == 8 && cpu.read32(ios + 8) == 0);
    h.method(in, kGetline, {line, 64});
    CHECK(cpu.string(line) == "second line");
    h.method(in, kGetline, {line, 64});
    CHECK(cpu.read32(ios + 8) == 3); // at the end: eof and fail
    h.method(in, "??_D?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAEXXZ", {});

    const uint32_t missing = h.alloc(0x98);
    h.method(missing, "??0?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAE@PBDHH@Z",
             {h.text("C:\\Game\\None.txt"), 1, 0x1b6, 1});
    CHECK(cpu.read32(missing + 0x60) == 0 && cpu.read32(missing + 0x64 + 8) == 2);
    h.method(missing, "??_D?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAEXXZ", {});
}

// The game's inline use_facet<ctype<char>> (NetworkManager.dll 0x10003000)
// and the lock it's taken under, held twice over.
void testLocale() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t lock = h.alloc(4);
    const uint32_t inner = h.alloc(4);
    h.method(lock, "??0_Lockit@std@@QAE@H@Z", {0});
    h.method(inner, "??0_Lockit@std@@QAE@H@Z", {0});
    const uint32_t idAt = h.lib->exportAddress("?id@?$ctype@D@std@@2V0locale@2@A");
    const uint32_t count = h.lib->exportAddress("?_Id_cnt@id@locale@std@@0HA");
    CHECK(idAt != 0 && count != 0);
    const uint32_t id = cpu.read32(idAt);
    CHECK(id != 0 && id <= cpu.read32(count));
    h.method(inner, "??1_Lockit@std@@QAE@XZ", {});

    const uint32_t ss = h.alloc(0x88);
    h.method(ss, "??0?$basic_stringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@H@Z", {3, 1});
    const uint32_t locale = h.alloc(4);
    CHECK(h.method(ss + 0x54, "?getloc@ios_base@std@@QBE?AVlocale@2@XZ", {locale}) == locale);
    const uint32_t facet = h.method(locale, "?_Getfacet@locale@std@@QBEPBVfacet@12@I@Z", {id});
    CHECK(facet != 0);
    h.method(facet, "?_Incref@facet@locale@std@@QAEXXZ", {});
    h.method(facet, "?_Register@facet@locale@std@@QAEXXZ", {});
    // The classification table, 16 bits to a character: space and blank
    // for ' ', as the game tests it (0x48).
    const uint32_t table = cpu.read32(facet + 0x10);
    CHECK((cpu.read16(table + 2 * ' ') & 0x48) == 0x48 && (cpu.read16(table + 2 * 'a') & 0x48) == 0);
    CHECK((cpu.read16(table + 2 * '7') & 4) != 0 && (cpu.read16(table + 2 * 'Q') & 1) != 0);
    // _Getcat makes a facet when the cache is empty; only -1 is failure.
    const uint32_t cache = h.alloc(4);
    cpu.write32(cache, 0);
    CHECK(h.call("?_Getcat@?$ctype@D@std@@SAIPAPBVfacet@locale@2@@Z", {cache}) != 0xffffffffu);
    CHECK(cpu.read32(cache) != 0 && cpu.read32(cpu.read32(cache) + 0x10) == table);
    h.method(locale, "??1locale@std@@QAE@XZ", {});
    h.method(lock, "??1_Lockit@std@@QAE@XZ", {});

    // The stream buffer's own lock, as the game's inline sentry takes it.
    const uint32_t mutex = ss + 0xc + 4;
    h.method(mutex, "?_Lock@_Mutex@std@@QAEXXZ", {});
    h.method(mutex, "?_Lock@_Mutex@std@@QAEXXZ", {});
    h.call(kPutChars, {ss + 8, h.text("held")});
    h.method(mutex, "?_Unlock@_Mutex@std@@QAEXXZ", {});
    h.method(mutex, "?_Unlock@_Mutex@std@@QAEXXZ", {});
    h.method(ss, "??_D?$basic_stringstream@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEXXZ", {});
}

const test::Suite kSuite("common.unit.msvcp71",
                         {
                             {"strings", [](const std::filesystem::path &) { testStrings(); }},
                             {"string streams", [](const std::filesystem::path &) { testStringStreams(); }},
                             {"the game's strstreams", [](const std::filesystem::path &) { testGameStrstream(); }},
                             {"files", [](const std::filesystem::path &tmp) { testFiles(tmp / "msvcp71"); }},
                             {"locale and locks", [](const std::filesystem::path &) { testLocale(); }},
                         });

} // namespace
