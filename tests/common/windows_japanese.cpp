// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A Japanese PC in the x86 emulator (Win32Process::setLanguage): text by
// code page 932, the locale, and files whose names have characters with a
// backslash for a second byte. The text is made up here.
//
//   reluva-tests common.unit.windows_japanese

#include "common/code_page.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kKernel = "KERNEL32.dll";
constexpr const char *kUser = "USER32.dll";
constexpr const char *kRegistry = "ADVAPI32.dll";
constexpr const char *kGdi = "GDI32.dll";
constexpr uint32_t kNone = 0xffffffffu;

std::string shiftJis(std::string_view utf8) {
    return text::fromUtf8(text::CodePage::kJapanese, utf8);
}

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};

    explicit Harness(bool japanese = true) {
        if (japanese)
            process.setLanguage(x86::Win32Process::Language::kJapanese);
    }
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(process.provides(dll, name));
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    /** Text as the program keeps it, from UTF-8. */
    uint32_t text(std::string_view utf8) {
        const std::string s = shiftJis(utf8);
        const uint32_t a = block(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t wide(std::string_view utf8) {
        const uint32_t a = block(1024);
        x86::writeWide(cpu, a, shiftJis(utf8), 512);
        return a;
    }
    std::string at(uint32_t address) const { return text::toUtf8(cpu.codePage, cpu.string(address)); }
    std::string wideAt(uint32_t address) const { return text::toUtf8(cpu.codePage, x86::wideString(cpu, address)); }
};

// Without the setting nothing changes: the PC is a Western one.
void testWestern() {
    Harness h(false);
    h.process.provideXpCalls();
    CHECK(h.process.codePage() == text::CodePage::kWestern && h.process.localeId() == 0x409);
    CHECK(h.call(kKernel, "GetACP", {}) == 1252 && h.call(kKernel, "GetOEMCP", {}) == 437);
    CHECK(h.call(kKernel, "IsDBCSLeadByte", {0x83}) == 0 && h.call(kKernel, "IsValidLocale", {0x411, 1}) == 0);
    CHECK(h.call(kKernel, "GetUserDefaultLCID", {}) == 0x409 && h.call(kUser, "GetSystemMetrics", {42}) == 0);
}

void testCodePage() {
    Harness h;
    h.process.provideXpCalls();
    CHECK(h.call(kKernel, "GetACP", {}) == 932 && h.call(kKernel, "GetOEMCP", {}) == 932);
    CHECK(h.call(kKernel, "IsValidCodePage", {932}) == 1 && h.call(kKernel, "IsValidCodePage", {1252}) == 1);
    CHECK(h.call(kKernel, "IsValidCodePage", {936}) == 0 && h.call(kKernel, "IsValidCodePage", {0}) == 0);
    CHECK(h.call(kKernel, "IsDBCSLeadByte", {0x83}) == 1 && h.call(kKernel, "IsDBCSLeadByte", {0xb1}) == 0);
    CHECK(h.call(kKernel, "IsDBCSLeadByteEx", {932, 0xfc}) == 1);
    CHECK(h.call(kKernel, "IsDBCSLeadByteEx", {1252, 0xfc}) == 0);
    CHECK(h.call(kUser, "GetSystemMetrics", {42}) == 1);
    const uint32_t info = h.block(20);
    CHECK(h.call(kKernel, "GetCPInfo", {932, info}) == 1);
    CHECK(h.cpu.read32(info) == 2 && h.cpu.read16(info + 4) == '?' && h.cpu.read32(info + 6) == 0xfce09f81 &&
          h.cpu.read16(info + 10) == 0);
    CHECK(h.call(kKernel, "GetCPInfo", {1252, info}) == 1 && h.cpu.read32(info) == 1 && h.cpu.read8(info + 6) == 0);

    // To UTF-16: a character each, however many bytes; by length or to the NUL.
    const uint32_t out = h.block(64);
    const uint32_t mixed = h.text("aソｱ表"); // 1, 2, 1 and 2 bytes
    CHECK(h.call(kKernel, "MultiByteToWideChar", {0, 0, mixed, kNone, 0, 0}) == 5);
    CHECK(h.call(kKernel, "MultiByteToWideChar", {932, 0, mixed, kNone, out, 5}) == 5);
    CHECK(h.cpu.read16(out) == 'a' && h.cpu.read16(out + 2) == 0x30bd && h.cpu.read16(out + 4) == 0xff71 &&
          h.cpu.read16(out + 6) == 0x8868 && h.cpu.read16(out + 8) == 0);
    CHECK(h.call(kKernel, "MultiByteToWideChar", {0, 0, mixed + 1, 2, out, 1}) == 1 && h.cpu.read16(out) == 0x30bd);
    CHECK(h.call(kKernel, "MultiByteToWideChar", {0, 0, mixed, kNone, out, 4}) == 0 && h.process.lastError() == 122);
    CHECK(h.call(kKernel, "MultiByteToWideChar", {936, 0, mixed, kNone, out, 5}) == 0 && h.process.lastError() == 87);
    // Bytes that stand for nothing: a middle dot, or refused if asked.
    const uint32_t bad = h.block(4);
    h.cpu.writeString(bad, "\x81\xad", 3);
    CHECK(h.call(kKernel, "MultiByteToWideChar", {0, 0, bad, 2, out, 1}) == 1 && h.cpu.read16(out) == 0x30fb);
    CHECK(h.call(kKernel, "MultiByteToWideChar", {0, 8, bad, 2, out, 1}) == 0 && h.process.lastError() == 1113);

    // And back, with what the code page lacks replaced and told of.
    const uint32_t units = h.wide("能x");
    const uint32_t replaced = h.block(4);
    CHECK(h.call(kKernel, "WideCharToMultiByte", {0, 0, units, kNone, 0, 0, 0, 0}) == 4);
    CHECK(h.call(kKernel, "WideCharToMultiByte", {0, 0, units, kNone, out, 4, 0, replaced}) == 4);
    CHECK(h.at(out) == "能x" && h.cpu.read8(out + 1) == '\\' && h.cpu.read32(replaced) == 0);
    h.cpu.write16(units, 0x00e9);
    CHECK(h.call(kKernel, "WideCharToMultiByte", {0, 0, units, 1, out, 4, 0, replaced}) == 1);
    CHECK(h.cpu.read8(out) == '?' && h.cpu.read32(replaced) == 1);
    CHECK(h.call(kKernel, "WideCharToMultiByte", {0, 0, units, 1, out, 4, h.text("〓"), 0}) == 2);
    CHECK(h.cpu.read8(out) == 0x81 && h.cpu.read8(out + 1) == 0xac);
}

void testCharacters() {
    Harness h;
    h.process.provideXpCalls();
    x86::Cpu &cpu = h.cpu;
    const uint32_t types = h.block(64);
    CHECK(h.call(kKernel, "GetStringTypeA", {0x411, 1, h.text("Aａ３　かカ漢ｱ。"), kNone, types}) == 1);
    const uint16_t wanted[] = {0x181, 0x102, 0x4, 0x48, 0x100, 0x100, 0x100, 0x100, 0x10, 0x20};
    for (uint32_t i = 0; i < 10; ++i)
        CHECK(cpu.read16(types + 2 * i) == wanted[i]);
    CHECK(h.call(kKernel, "GetStringTypeW", {1, h.wide("か。"), 2, types}) == 1);
    CHECK(cpu.read16(types) == 0x100 && cpu.read16(types + 2) == 0x10);

    // Case, where a second byte that looks like a letter isn't one: ア is 0x83 0x41.
    const uint32_t letters = h.text("アAＢДΣz");
    CHECK(h.call(kUser, "CharLowerA", {letters}) == letters && h.at(letters) == "アaｂдσz");
    CHECK(h.call(kUser, "CharUpperA", {letters}) == letters && h.at(letters) == "アAＢДΣZ");
    CHECK(h.call(kUser, "CharLowerA", {'Q'}) == 'q');
    CHECK(h.call(kUser, "CharLowerBuffA", {letters, 3}) == 3 && h.at(letters) == "アaＢДΣZ");
    const uint32_t wide = h.wide("アＢc");
    CHECK(h.call(kUser, "CharUpperBuffW", {wide, 3}) == 3 && h.wideAt(wide) == "アＢC");
    CHECK(h.call(kUser, "CharLowerW", {wide}) == wide && h.wideAt(wide) == "アｂc");
    const uint32_t out = h.block(64);
    CHECK(h.call(kKernel, "LCMapStringA", {0x411, 0x100, h.text("アＡB"), kNone, out, 64}) == 6);
    CHECK(h.at(out) == "アａb");
    CHECK(h.call(kKernel, "LCMapStringW", {0x411, 0x200, h.wide("アａb"), 3, out, 3}) == 3);
    CHECK(cpu.read16(out + 2) == 0xff21 && cpu.read16(out + 4) == 'B');
    // Hiragana to katakana isn't done, and says so.
    CHECK(h.call(kKernel, "LCMapStringA", {0x411, 0x200000, h.text("あ"), kNone, out, 64}) == 0);
    CHECK(h.process.lastError() == 1004);

    CHECK(h.call(kKernel, "lstrcmpiA", {h.text("アＡb"), h.text("アａB")}) == 0);
    CHECK(h.call(kKernel, "lstrcmpiA", {h.text("ア"), h.text("ヂ")}) != 0); // 0x8341 and 0x8361
    CHECK(h.call(kKernel, "CompareStringA", {0x411, 1, h.text("Ｋ1"), kNone, h.text("ｋ1"), kNone}) == 2);
    CHECK(h.call(kKernel, "CompareStringA", {0x411, 0, h.text("Ｋ"), 2, h.text("ｋ"), 2}) == 1);
    CHECK(h.call(kKernel, "CompareStringW", {0x411, 0, h.wide("い"), kNone, h.wide("あ"), kNone}) == 3);

    // Steps. ソ is 0x83 0x5c and ァ 0x83 0x40: a lead byte's own value can be a second byte's too.
    const uint32_t text = h.text("aソ表b");
    const std::vector<uint32_t> places = {text, text + 1, text + 3, text + 5, text + 6};
    for (size_t i = 0; i + 1 < places.size(); ++i) {
        CHECK(h.call(kUser, "CharNextA", {places[i]}) == places[i + 1]);
        CHECK(h.call(kUser, "CharNextExA", {932, places[i], 0}) == places[i + 1]);
        CHECK(h.call(kUser, "CharPrevA", {text, places[i + 1]}) == places[i]);
        CHECK(h.call(kUser, "CharPrevExA", {932, text, places[i + 1], 0}) == places[i]);
    }
    CHECK(h.call(kUser, "CharNextA", {text + 6}) == text + 6 && h.call(kUser, "CharPrevA", {text, text}) == text);
    CHECK(h.call(kUser, "CharNextExA", {1252, text + 1, 0}) == text + 2);
    const uint32_t leads = h.block(8); // 0x8181 0x8181 0x81ac: all the bytes but the last could be leads
    cpu.writeString(leads, "\x81\x81\x81\x81\x81\xac", 7);
    CHECK(h.call(kUser, "CharPrevA", {leads, leads + 6}) == leads + 4);
    CHECK(h.call(kUser, "CharPrevA", {leads, leads + 4}) == leads + 2);
}

void testLocale() {
    Harness h;
    h.process.provideXpCalls();
    const uint32_t out = h.block(128);
    const auto info = [&](uint32_t locale, uint32_t type) {
        const uint32_t length = h.call(kKernel, "GetLocaleInfoA", {locale, type, out, 128});
        CHECK(length == h.call(kKernel, "GetLocaleInfoA", {locale, type, 0, 0}));
        CHECK(length == h.cpu.string(out).size() + 1);
        return h.at(out);
    };
    CHECK(h.call(kKernel, "GetUserDefaultLCID", {}) == 0x411 && h.call(kKernel, "GetSystemDefaultLangID", {}) == 0x411);
    CHECK(info(0x400, 0x1) == "0411" && info(0x800, 0x1004) == "932" && info(0x411, 0xb) == "932");
    CHECK(info(0x411, 0x1f) == "yyyy/MM/dd" && info(0x411, 0x20) == "yyyy'年'M'月'd'日'");
    CHECK(info(0x411, 0x28) == "午前" && info(0x411, 0x2a) == "月曜日" && info(0x411, 0x37) == "日");
    CHECK(info(0x411, 0x38) == "1月" && info(0x411, 0x4f) == "12");
    CHECK(info(0x409, 0x1) == "0409" && info(0x409, 0x2a) == "Monday"); // English is there too
    CHECK(h.call(kKernel, "GetLocaleInfoW", {0x411, 0x29, out, 64}) == 3 && h.wideAt(out) == "午後");
    CHECK(h.call(kKernel, "GetLocaleInfoA", {0x407, 0x1, out, 128}) == 0);
    CHECK(h.call(kKernel, "IsValidLocale", {0x411, 1}) == 1 && h.call(kKernel, "IsValidLocale", {0x409, 1}) == 1);
    CHECK(h.call(kKernel, "IsValidLocale", {0x400, 1}) == 0);

    // 5 March 2001, a Monday, 15:04:09.
    const uint32_t time = h.block(16);
    const uint16_t fields[] = {2001, 3, 1, 5, 15, 4, 9, 0};
    for (uint32_t i = 0; i < 8; ++i)
        h.cpu.write16(time + 2 * i, fields[i]);
    CHECK(h.call(kKernel, "GetDateFormatA", {0x411, 0, time, 0, out, 128}) == 11 && h.at(out) == "2001/03/05");
    CHECK(h.call(kKernel, "GetDateFormatA", {0x400, 2, time, 0, out, 128}) && h.at(out) == "2001年3月5日");
    CHECK(h.call(kKernel, "GetDateFormatA", {0x411, 0, time, h.text("M月d日(ddd) dddd"), out, 128}) &&
          h.at(out) == "3月5日(月) 月曜日");
    CHECK(h.call(kKernel, "GetTimeFormatA", {0x411, 0, time, 0, out, 128}) && h.at(out) == "15:04:09");
    CHECK(h.call(kKernel, "GetTimeFormatA", {0x411, 0, time, h.text("tth時 t"), out, 128}) &&
          h.at(out) == "午後3時 午");
    CHECK(h.call(kKernel, "GetTimeFormatA", {0x409, 0, time, 0, out, 128}) && h.at(out) == "3:04:09 PM");

    std::vector<std::string> locales;
    const uint32_t each = h.cpu.addNative("each locale", [&](x86::Cpu &c) {
        locales.push_back(c.string(c.arg(0)));
        c.reg[x86::Cpu::EAX] = 1;
        return 4u;
    });
    CHECK(h.call(kKernel, "EnumSystemLocalesA", {each, 1}) == 1);
    CHECK(locales == std::vector<std::string>({"00000409", "00000411"}));
}

// Text in the UTF-16 calls, whose lengths are in characters.
void testWideForms() {
    Harness h;
    h.process.provideXpCalls();
    x86::Cpu &cpu = h.cpu;
    const uint32_t out = h.block(256);
    CHECK(h.call(kUser, "wsprintfW", {out, h.wide("%s-%c-%d"), h.wide("表示"), 0x30bd, 7}) == 6);
    CHECK(h.wideAt(out) == "表示-ソ-7");

    const uint32_t key = h.block(4);
    constexpr uint32_t kCurrentUser = 0x80000001u;
    CHECK(h.call(kRegistry, "RegCreateKeyExA", {kCurrentUser, h.text("Software\\表\\ソフト"), 0, 0, 0, 0, 0, key, 0}) ==
          0);
    const uint32_t handle = cpu.read32(key);
    CHECK(h.call(kRegistry, "RegSetValueExW", {handle, h.wide("名前"), 0, 1, h.wide("能力"), 6}) == 0);
    const auto kept =
        h.process.registryValue("HKEY_CURRENT_USER\\Software\\" + shiftJis("表\\ソフト"), shiftJis("名前"));
    CHECK(kept && std::string(kept->begin(), kept->end()) == shiftJis("能力") + '\0');
    const uint32_t size = h.block(4);
    cpu.write32(size, 256);
    CHECK(h.call(kRegistry, "RegQueryValueExW", {handle, h.wide("名前"), 0, 0, out, size}) == 0);
    CHECK(cpu.read32(size) == 6 && h.wideAt(out) == "能力");
    // The keys above it: 表 ends in a backslash's byte, and is still one key.
    CHECK(h.call(kRegistry, "RegOpenKeyExA", {kCurrentUser, h.text("Software"), 0, 0, key}) == 0);
    cpu.write32(size, 128);
    CHECK(h.call(kRegistry, "RegEnumKeyExW", {cpu.read32(key), 0, out, size, 0, 0, 0, 0}) == 0);
    CHECK(cpu.read32(size) == 1 && h.wideAt(out) == "表");
}

void testPaths() {
    Harness h;
    h.process.provideXpCalls();
    h.process.setProgram("game.exe", shiftJis("C:\\表\\"));
    CHECK(h.process.fullPath(shiftJis("ソ\\..\\能.txt")) == shiftJis("C:\\表\\能.txt"));
    CHECK(h.process.fullPath(shiftJis("..\\ソ")) == shiftJis("C:\\ソ"));
    // A folder's name that ends in the byte still gets its backslash.
    h.process.setCurrentFolder(shiftJis("C:\\ソ"));
    CHECK(h.process.fullPath("a") == shiftJis("C:\\ソ\\a"));
    CHECK(h.call("SHLWAPI.dll", "PathFindFileNameA", {h.text("表.b")}) != 0);
    const uint32_t path = h.text("C:\\表\\ソ.dat");
    CHECK(h.at(h.call("SHLWAPI.dll", "PathFindFileNameA", {path})) == "ソ.dat");
    const uint32_t wide = h.wide("C:\\表\\ソ.dat");
    CHECK(h.call("SHLWAPI.dll", "PathFindExtensionW", {wide}) == wide + 2 * 6);
    CHECK(h.call("SHLWAPI.dll", "PathRemoveFileSpecA", {path}) == 1 && h.at(path) == "C:\\表");
}

// The drives name the host's files in Unicode.
void testDrives(const std::filesystem::path &tmp) {
    const std::filesystem::path root = tmp / "c";
    std::filesystem::create_directories(root / u8"表");
    std::ofstream(root / u8"表" / u8"ソート.TXT") << "sorted";
    std::ofstream(root / u8"表" / u8"予定.dat") << "plan";
    std::ofstream(root / u8"表" / u8"Ａ.dat") << "wide";

    Harness h;
    h.process.setProgram("game.exe", "C:\\");
    h.process.addDrive({'C', root, tmp / "w", 3, "", 1});
    h.process.provideXpCalls();
    const auto attributes = [&](const char *name) { return h.call(kKernel, "GetFileAttributesA", {h.text(name)}); };
    CHECK(attributes("C:\\表\\ソート.txt") != kNone && attributes("表\\ａ.DAT") != kNone); // whatever the case
    CHECK(attributes("C:\\表\\予.dat") == kNone);

    CHECK(h.call(kKernel, "SetCurrentDirectoryA", {h.text("表")}) == 1);
    const uint32_t out = h.block(1024);
    CHECK(h.call(kKernel, "GetCurrentDirectoryA", {1024, out}) == 5 && h.at(out) == "C:\\表");
    CHECK(h.call(kKernel, "GetCurrentDirectoryW", {5, out}) == 4 && h.wideAt(out) == "C:\\表");
    CHECK(h.call(kKernel, "GetCurrentDirectoryW", {4, out}) > 4); // the room it needs
    const uint32_t part = h.block(4);
    CHECK(h.call(kKernel, "GetFullPathNameA", {h.text("能"), 1024, out, part}) == 8 && h.at(out) == "C:\\表\\能");
    CHECK(h.cpu.read32(part) == out + 6);
    CHECK(h.call(kKernel, "GetFullPathNameW", {h.wide("能"), 512, out, part}) == 6);
    CHECK(h.cpu.read32(part) == out + 10);

    // One '?' stands for a character of two bytes.
    const uint32_t found = h.block(320);
    const uint32_t search = h.call(kKernel, "FindFirstFileA", {h.text("??.dat"), found});
    CHECK(search != kNone && h.at(found + 44) == "予定.dat");
    CHECK(h.call(kKernel, "FindNextFileA", {search, found}) == 0);
    CHECK(h.call(kKernel, "FindFirstFileA", {h.text("ソ*"), found}) != kNone && h.at(found + 44) == "ソート.TXT");

    // A file written has its name on the host in Unicode, beside the drive's own.
    const uint32_t file = h.call(kKernel, "CreateFileA", {h.text("記録表"), 0x40000000, 0, 0, 2, 0, 0});
    CHECK(file != kNone && h.call(kKernel, "CloseHandle", {file}) == 1);
    CHECK(std::filesystem::exists(tmp / "w" / u8"表" / u8"記録表"));
}

// GDI's text, in the stand-in for MS Gothic: half an em or a whole one a character.
void testGdiText() {
    Harness h;
    h.process.provideXpCalls();
    h.process.useEraGdi();
    x86::Cpu &cpu = h.cpu;
    const uint32_t out = h.block(128);
    // A 64 by 24 top-down DIB section of 32 bits.
    const uint32_t info = h.block(48);
    cpu.write32(info, 40);
    cpu.write32(info + 4, 64);
    cpu.write32(info + 8, uint32_t(-24));
    cpu.write16(info + 12, 1);
    cpu.write16(info + 14, 32);
    const uint32_t dc = h.call(kGdi, "CreateCompatibleDC", {0});
    h.call(kGdi, "SelectObject", {dc, h.call(kGdi, "CreateDIBSection", {dc, info, 0, out, 0, 0})});
    const uint32_t pixels = cpu.read32(out);

    const uint32_t face = h.text("ＭＳ ゴシック");
    const uint32_t font = h.call(kGdi, "CreateFontA",
                                 {uint32_t(-20), 0, 0, 0, 400, 0, 0, 0, 0x80 /* SHIFTJIS_CHARSET */, 0, 0, 0, 0, face});
    h.call(kGdi, "SelectObject", {dc, font});
    CHECK(h.call(kGdi, "GetObjectA", {font, 60, out}) == 60);
    CHECK(int32_t(cpu.read32(out)) == -20 && cpu.read8(out + 23) == 0x80 && h.at(out + 28) == "ＭＳ ゴシック");
    // The same made again from what it gave.
    h.call(kGdi, "SelectObject", {dc, h.call(kGdi, "CreateFontIndirectA", {out})});

    const uint32_t mixed = h.text("aソｱ表"); // 1, 2, 1 and 2 bytes
    CHECK(h.call(kGdi, "GetTextExtentPoint32A", {dc, mixed, 6, out}) == 1);
    CHECK(cpu.read32(out) == 60 && cpu.read32(out + 4) == 20);
    CHECK(h.call(kGdi, "GetTextExtentPoint32W", {dc, h.wide("aソ"), 2, out}) == 1 && cpu.read32(out) == 30);
    CHECK(h.call(kGdi, "GetCharWidthA", {dc, 'A', 'B', out}) == 1 && cpu.read32(out + 4) == 10);
    CHECK(h.call(kGdi, "GetCharWidthA", {dc, 0x835c, 0x835c, out}) == 1 && cpu.read32(out) == 20);
    CHECK(h.call(kGdi, "GetTextMetricsA", {dc, out}) == 1 && cpu.read32(out) == 20);
    CHECK(cpu.read32(out + 4) + cpu.read32(out + 8) == 20 && cpu.read32(out + 20) == 10 && cpu.read32(out + 24) == 20);
    CHECK(cpu.read8(out + 52) == 0x80);

    // Drawn in whole pixels of the text's colour, a character in its own cell.
    const auto drawn = [&](const char *name, uint32_t text, uint32_t count) {
        h.call(kGdi, "PatBlt", {dc, 0, 0, 64, 24, 0x42 /* BLACKNESS */});
        CHECK(h.call(kGdi, name, {dc, 20, 2, text, count}) == 1);
        std::vector<uint32_t> all;
        for (uint32_t i = 0; i < 64 * 24; ++i)
            all.push_back(cpu.read32(pixels + i * 4) & 0xffffff);
        return all;
    };
    h.call(kGdi, "SetBkMode", {dc, 1});
    h.call(kGdi, "SetTextColor", {dc, 0x0000ff});
    const auto so = drawn("TextOutA", h.text("ソ"), 2);
    int ink = 0;
    for (size_t i = 0; i < so.size(); ++i) {
        CHECK(so[i] == 0 || (so[i] == 0xff0000 && i % 64 >= 20 && i % 64 < 40 && i / 64 >= 2 && i / 64 < 22));
        ink += so[i] != 0;
    }
    CHECK(ink > 20);
    CHECK(drawn("TextOutA", h.text("表"), 2) != so);
    CHECK(drawn("TextOutW", h.wide("ソ"), 1) == so);

    // Lines broken between two characters as well as at spaces, never inside one.
    const auto rect = [&](uint32_t right) {
        const uint32_t at = h.block(16);
        cpu.write32(at + 8, right);
        return at;
    };
    const auto lines = [&](const char *utf8, uint32_t right) {
        const uint32_t at = rect(right);
        CHECK(h.call(kUser, "DrawTextA", {dc, h.text(utf8), kNone, at, 0x410}) == cpu.read32(at + 12));
        return std::pair(cpu.read32(at + 12) / 20, cpu.read32(at + 8));
    };
    CHECK(lines("予定表", 60) == std::pair(1u, 60u));
    CHECK(lines("予定表", 59) == std::pair(2u, 40u));
    CHECK(lines("予定表", 5) == std::pair(3u, 20u));
    CHECK(lines("ab cd表", 55) == std::pair(2u, 50u));
    CHECK(lines("ab cd", 45) == std::pair(2u, 20u));
}

// Characters' pictures, as a program that draws its own text asks for them.
void testGlyphOutlines() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.useEraGdi();
    const uint32_t dc = h.call(kGdi, "CreateCompatibleDC", {0});
    const uint32_t font =
        h.call(kGdi, "CreateFontA", {20, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, h.text("ＭＳ ゴシック")});
    h.call(kGdi, "SelectObject", {dc, font});
    CHECK(h.call(kGdi, "GetObjectType", {font}) == 6 && h.call(kGdi, "GetObjectType", {dc}) == 10);
    CHECK(h.call(kGdi, "GetObjectType", {0x1234567}) == 0 && h.process.lastError() == 6);
    const uint32_t metrics = h.block(20);
    const uint32_t matrix = h.block(16);
    cpu.write32(matrix, 0x10000);
    cpu.write32(matrix + 12, 0x10001);
    constexpr uint32_t kBitmap = 1;
    constexpr uint32_t kGrey65 = 6;
    const auto ask = [&](uint32_t character, uint32_t format, uint32_t room, uint32_t out) {
        return h.call(kGdi, "GetGlyphOutlineA", {dc, character, format, metrics, room, out, matrix});
    };
    // Two bytes: the first is the code's high one.
    constexpr uint32_t kSo = 0x835c; // ソ
    const uint32_t size = ask(kSo, kGrey65, 0, 0);
    const uint32_t width = cpu.read32(metrics);
    const uint32_t height = cpu.read32(metrics + 4);
    CHECK(width > 8 && width <= 20 && height > 8 && height <= 20);
    CHECK(size == (width + 3) / 4 * 4 * height && cpu.read16(metrics + 16) == 20 && cpu.read16(metrics + 18) == 0);
    CHECK(int32_t(cpu.read32(metrics + 12)) > 8 && int32_t(cpu.read32(metrics + 12)) <= 20); // its top above the line
    const uint32_t grey = h.block(size);
    CHECK(ask(kSo, kGrey65, size - 1, grey) == kNone && ask(kSo, kGrey65, size, grey) == size);
    const uint32_t bitsSize = ask(kSo, kBitmap, 0, 0);
    CHECK(bitsSize == (width + 31) / 32 * 4 * height);
    const uint32_t bits = h.block(bitsSize);
    CHECK(ask(kSo, kBitmap, bitsSize, bits) == bitsSize);
    bool full = false;
    bool between = false;
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x) {
            const uint32_t level = cpu.read8(grey + y * ((width + 3) / 4 * 4) + x);
            const bool set = cpu.read8(bits + y * ((width + 31) / 32 * 4) + x / 8) & 0x80 >> x % 8;
            CHECK(level <= 64 && (level <= 32 || set) && (level >= 32 || !set));
            full = full || level == 64;
            between = between || (level > 0 && level < 64);
        }
    CHECK(full && between);
    CHECK(ask('a', 0, 0, 0) == 0 && cpu.read16(metrics + 16) == 10);          // GGO_METRICS; half the width
    CHECK(ask(0x8140, kGrey65, 0, 0) == 0 && cpu.read16(metrics + 16) == 20); // a space: nothing to draw
    CHECK(ask('a', 2, 0, 0) == kNone);                                        // GGO_NATIVE, its curves
    cpu.write32(matrix, 0x20000);
    CHECK(ask('a', kGrey65, 0, 0) == kNone); // stretched
}

} // namespace

static const test::Suite kSuite("common.unit.windows_japanese",
                                {
                                    {"western", [](const std::filesystem::path &) { testWestern(); }},
                                    {"code_page", [](const std::filesystem::path &) { testCodePage(); }},
                                    {"characters", [](const std::filesystem::path &) { testCharacters(); }},
                                    {"locale", [](const std::filesystem::path &) { testLocale(); }},
                                    {"wide_forms", [](const std::filesystem::path &) { testWideForms(); }},
                                    {"paths", [](const std::filesystem::path &) { testPaths(); }},
                                    {"drives", [](const std::filesystem::path &tmp) { testDrives(tmp); }},
                                    {"glyph_outlines", [](const std::filesystem::path &) { testGlyphOutlines(); }},
                                    {"gdi_text", [](const std::filesystem::path &) { testGdiText(); }},
                                });
