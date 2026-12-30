// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Small self-contained tests for common/.

#include "audio/aiff.h"
#include "audio/ima4.h"
#include "audio/decode.h"
#include "audio/mixer.h"
#include "audio/compressed.h"
#include "audio/mp3.h"
#include "audio/stream.h"
#include "audio/adpcm.h"
#include "audio/wav.h"
#include "tests/common/data/smacker_videos.h"
#include "tests/common/data/tone440_flac.h"
#include "tests/common/data/tone440_mp3.h"
#include "tests/common/data/tone440_ogg.h"
#include "tests/common/data/x86_testdll.h"
#include "common/archive.h"
#include "image/bmp.h"
#include "common/bytes.h"
#include "common/config.h"
#include "common/cue.h"
#include "common/iso9660.h"
#include "common/setup_factory.h"
#include "common/log.h"
#include "graphics/cursor.h"
#include "common/dcl.h"
#include "common/detection.h"
#include "graphics/draw.h"
#include "graphics/font.h"
#include "common/fs.h"
#include "common/headless_system.h"
#include "graphics/gfx3d.h"
#include "image/image.h"
#include "common/installshield_z.h"
#include "common/md4.h"
#include "common/md5.h"
#include "common/sha1.h"
#include "common/bzip2.h"
#include "common/lzma_raw.h"
#include "common/net.h"
#include "graphics/palette.h"
#include "common/serializer.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/verify.h"
#include "video/avi.h"
#include "video/bink.h"
#include "video/cinepak.h"
#include "video/msvideo1.h"
#include "video/flic.h"
#include "video/mov.h"
#include "video/movie.h"
#include "video/smacker.h"
#include "video/smush.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/disasm.h"
#include "emulation/x86/win32.h"
#include "common/zip.h"
#include "common/inflate.h"
#include "common/installshield.h"
#include "common/wise.h"
#include "tests/support/big_endian_writer.h"
#include "tests/support/damage.h"
#include "tests/support/installshield_writer.h"
#include "tests/support/iso_writer.h"
#include "tests/support/setup_factory_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <optional>
#include <cmath>
#include <cstring>
#include <array>
#include <cstdio>
#include <memory>
#include <numeric>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>

using namespace reluva;

static std::string md5Of(const std::string &s) {
    Md5 m;
    m.update(s.data(), s.size());
    return m.hexDigest();
}

static void testMd5() {
    CHECK(md5Of("") == "d41d8cd98f00b204e9800998ecf8427e");
    CHECK(md5Of("abc") == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(md5Of("The quick brown fox jumps over the lazy dog") == "9e107d9d372bb6826bd81d3542a419d6");
    // Crosses the 56-byte padding boundary.
    CHECK(md5Of(std::string(64, 'a')) == "014842d480b571495a4a0363793f7367");
    // HMAC-MD5: RFC 2104's test cases.
    auto hex = [](const std::array<uint8_t, 16> &d) {
        std::string out;
        for (const uint8_t b : d) {
            char s[3];
            std::snprintf(s, sizeof s, "%02x", b);
            out += s;
        }
        return out;
    };
    const std::string key(16, '\x0b');
    CHECK(hex(hmacMd5(key.data(), key.size(), "Hi There", 8)) == "9294727a3638bb1c13f48ef8158bfc9d");
    const std::string jefe = "what do ya want for nothing?";
    CHECK(hex(hmacMd5("Jefe", 4, jefe.data(), jefe.size())) == "750c783e6ab0b503eaa86e310a5db738");
}

static std::vector<uint8_t> fromHex(std::string_view hex) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2)
        out.push_back(static_cast<uint8_t>(std::stoi(std::string(hex.substr(i, 2)), nullptr, 16)));
    return out;
}

static std::string sha1Of(const std::string &s) {
    Sha1 h;
    h.update(s.data(), s.size());
    std::string out;
    for (const uint8_t byte : h.digest())
        out += text::format("%02x", byte);
    return out;
}

// SHA-1: FIPS 180-4's examples and the usual vectors (checked against Python's hashlib).
static void testSha1() {
    CHECK(sha1Of("") == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    CHECK(sha1Of("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(sha1Of("The quick brown fox jumps over the lazy dog") == "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12");
    // A block exactly, so the padding takes a block of its own.
    CHECK(sha1Of(std::string(64, 'a')) == "0098ba824b5c16427bd7a1122a5a442a25ec644d");
    // In pieces of every size against at once.
    const std::string million(1000000, 'a');
    Sha1 pieces;
    for (size_t at = 0, n = 1; at < million.size(); at += n, n = n % 97 + 1)
        pieces.update(million.data() + at, std::min(n, million.size() - at));
    std::string hex;
    for (const uint8_t byte : pieces.digest())
        hex += text::format("%02x", byte);
    CHECK(hex == "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    CHECK(sha1Of(million) == hex);
}

// bzip2 as bzip2 writes it, and raw LZMA2 (Python's bz2 and lzma made both).
static void testBzip2AndLzma2() {
    const std::vector<uint8_t> bz = fromHex(
        "425a6831314159265359f14b8b270061a30100300020003080291942505aa1282e6282b24ca6b35b83225400271902006000400041481064"
        "a151a285471772453850904f568765");
    std::string twice;
    for (int i = 0; i < 60000; ++i)
        twice += "ab";
    std::vector<uint8_t> out;
    // Level 1: two blocks of 100,000 bytes at most.
    CHECK(!decodeBzip2(bz.data(), bz.size(), out, 1 << 20));
    CHECK(std::string(out.begin(), out.end()) == twice);
    CHECK(decodeBzip2(bz.data(), bz.size(), out, 1000).message == "bzip2 data comes to more than 1000 bytes");
    // Each byte changed is found, by a CRC if by nothing else; and each length short of it.
    for (size_t i = 0; i < bz.size(); ++i) {
        std::vector<uint8_t> bad = bz;
        bad[i] ^= 0x10;
        CHECK(decodeBzip2(bad.data(), bad.size(), out, 1 << 20).message == "Damaged bzip2 data");
        CHECK(decodeBzip2(bz.data(), i, out, 1 << 20).message == "Damaged bzip2 data");
    }

    // Its dictionary size first (16: 1 MiB), then the stream.
    const std::vector<uint8_t> lz =
        fromHex("10e00167001c5d0029194987894195b40bf15be777fdce484b7901c7a0b9db817348000000");
    std::string text;
    for (int i = 0; i < 20; ++i)
        text += "Reluva LZMA2 test ";
    CHECK(!decodeLzma(LzmaKind::kLzma2, lz.data(), lz.size(), 1000, LzmaEnd::kMarker, out));
    CHECK(std::string(out.begin(), out.end()) == text);
    // Up to a limit, as Inno Setup reads: what's asked for and no more, or what there is.
    CHECK(!decodeLzma(LzmaKind::kLzma2, lz.data(), lz.size(), 10, LzmaEnd::kLimit, out));
    CHECK(std::string(out.begin(), out.end()) == text.substr(0, 10));
    CHECK(!decodeLzma(LzmaKind::kLzma2, lz.data(), lz.size(), 1000, LzmaEnd::kLimit, out));
    CHECK(out.size() == text.size());
    CHECK(decodeLzma(LzmaKind::kLzma2, lz.data(), lz.size(), 10, LzmaEnd::kMarker, out).message ==
          "LZMA data comes to more than 10 bytes");
    CHECK(decodeLzma(LzmaKind::kLzma2, lz.data(), 0, 10, LzmaEnd::kLimit, out).message == "Damaged LZMA data");
}

static void testFsAndDetection(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp / "Data");
    { std::ofstream(tmp / "Data" / "GAME.DAT", std::ios::binary) << "abc"; }

    auto found = fs::findFile(tmp, "data/game.dat");
    CHECK(found.has_value());
    CHECK(!fs::findFile(tmp, "data/missing.dat"));
    CHECK(fs::md5File(*found, kDetectionHashBytes) == "900150983cd24fb0d6963f7d28e17f72");

    std::vector<GameVariant> table = {
        {"good", "Good", "en", "windows", {{"DATA/game.dat", "900150983cd24fb0d6963f7d28e17f72", 3}}},
        {"badsize", "Bad size", "en", "windows", {{"data/game.dat", "", 4}}},
        {"badmd5", "Bad md5", "en", "windows", {{"data/game.dat", "00000000000000000000000000000000", -1}}},
    };
    auto results = detectFromTable("eng", table, tmp);
    CHECK(results.size() == 1);
    CHECK(!results.empty() && results[0].gameId == "good");

    std::filesystem::remove_all(tmp);
}

// An install and a copy of its CD joined in one import: the CD's folders
// take the install's spelling, a file both have is the install's, and the
// installer's own folder is left out.
static void testAddFolderToImport(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> bytes = {1, 2, 3};
    test::writeFile(tmp / "install" / "GameData" / "Cars" / "car.viv", bytes);
    test::writeFile(tmp / "install" / "game.exe", bytes);
    test::writeFile(tmp / "cd" / "GAME.EXE", bytes);
    test::writeFile(tmp / "cd" / "GAMEDATA" / "AUDIO" / "MUSIC.MUS;1", bytes);
    test::writeFile(tmp / "cd" / "GAMEDATA" / "CARS" / "CAR.VIV", bytes);
    test::writeFile(tmp / "cd" / "Setup" / "setup.exe", bytes);
    ImportPlan plan;
    CHECK(addFolderToImport(plan, tmp / "install") == 2);
    CHECK(addFolderToImport(plan, tmp / "cd", {}, {"SETUP"}) == 1);
    std::vector<std::string> to;
    for (const ImportPlan::File &f : plan.files)
        to.push_back(f.to);
    CHECK(to == std::vector<std::string>({"game.exe", "GameData/Cars/car.viv", "GameData/AUDIO/MUSIC.MUS"}));
    CHECK(plan.files.back().size == 3);
    // Into a folder of the import's own.
    CHECK(addFolderToImport(plan, tmp / "cd" / "Setup", "extras") == 1 && plan.files.back().to == "extras/setup.exe");
    CHECK(addFolderToImport(plan, tmp / "missing") == 0);
}

static void testImportLanguageChoices() {
    std::vector<ImportPlan> plans(6);
    plans[0].game = {"engine", "game", "English game", "en", "windows"};
    plans[1].game = {"engine", "expansion", "French expansion", "fr", "windows"};
    plans[2].game = {"other", "game", "Different engine", "fr", "windows"};
    plans[3].game = {"engine", "game", "DOS game", "fr", "dos"};
    plans[4].game = {"engine", "game", "Updated English game", "en", "windows"};
    plans[5].game = {"engine", "game", "German game", "de", "windows"};
    const std::vector<size_t> expected{0, 5};
    CHECK(importLanguageChoices(plans) == expected);
    plans.pop_back();
    CHECK(importLanguageChoices(plans).empty());
    CHECK(importLanguageChoices({}).empty());
    // Another game ID counts in the first one's group only.
    plans[1].game.language = "en-gb";
    CHECK(importLanguageChoices(plans).empty());
    plans[0].languageGroup = plans[1].languageGroup = "group";
    CHECK(importLanguageChoices(plans) == std::vector<size_t>({0, 1}));
}

static void testConfig(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    auto path = tmp / "test.ini";
    {
        Config c;
        CHECK(!c.load(path));
        c.set(Config::kGlobalSection, "last_target", "foo");
        c.set("foo", "path", "/games/foo bar");
        CHECK(!c.save());
    }
    Config c;
    CHECK(!c.load(path));
    CHECK(c.get("foo", "path") == "/games/foo bar");
    CHECK(c.targets().size() == 1);
    CHECK(c.get("foo", "missing", "dflt") == "dflt");

    // Settings at three levels: every game's, an engine's games', a game's
    // own; the most specific wins, and an engine's section is no game.
    c.set("foo", "engine", "eng");
    c.set("bar", "engine", "other");
    c.set(Config::kGlobalSection, settings::kVsync, "0");
    c.set(Config::kGlobalSection, settings::kSmooth, "1");
    c.set(Config::engineSection("eng"), settings::kSmooth, "0");
    c.set(Config::engineSection("eng"), settings::kWindowScale, "auto");
    c.set("foo", settings::kWindowScale, "3");
    CHECK(c.targets().size() == 2 && Config::isEngineSection(Config::engineSection("eng")));
    auto foo = c.settingsFor("foo");
    auto bar = c.settingsFor("bar");
    CHECK(foo[settings::kVsync] == "0" && foo[settings::kSmooth] == "0" && foo[settings::kWindowScale] == "3");
    CHECK(bar[settings::kSmooth] == "1" && bar.count(settings::kWindowScale) == 0);
    c.unset("foo", settings::kWindowScale);
    CHECK(!c.has("foo", settings::kWindowScale) && c.settingsFor("foo")[settings::kWindowScale] == "auto");

    // As the frontend and engines read them: unset is Reluva's default.
    CHECK(settings::display({}) == DisplayOptions{});
    const DisplayOptions d = settings::display(c.settingsFor("foo"));
    CHECK(!d.fullscreen && d.windowScale == DisplayOptions::kAutoScale && !d.integerScaling && !d.smooth && !d.vsync);
    CHECK(settings::display({{settings::kWindowScale, "2"}, {settings::kIntegerScaling, "1"}}).windowScale == 2);
    CHECK(settings::volume({}, settings::kMasterVolume) == audio::kMaxVolume);
    CHECK(settings::volume({{settings::kMasterVolume, "200"}}, settings::kMasterVolume) == audio::kMaxBoostVolume);
    CHECK(settings::volume({{settings::kMasterVolume, "50"}}, settings::kMasterVolume) == audio::kMaxVolume / 2);
    CHECK(settings::volume({{settings::kMasterVolume, "x"}}, settings::kMasterVolume, 30) ==
          audio::kMaxVolume * 30 / 100);
    std::filesystem::remove_all(tmp);
}

static void testUtf16() {
    const uint16_t hello[] = {'H', 'i', ' ', 0x00e9, 0x20ac, 0xd83d, 0xde80}; // e-acute, euro, rocket
    CHECK(text::utf16leToUtf8(hello, 7) == "Hi \xc3\xa9\xe2\x82\xac\xf0\x9f\x9a\x80");
    const uint16_t lone[] = {0xd800, 'x'};
    CHECK(text::utf16leToUtf8(lone, 2) == "\xef\xbf\xbdx");
    CHECK(text::utf16leToUtf8(nullptr, 0).empty());
}

static void testWindows1252() {
    CHECK(text::windows1252ToUtf8("plain") == "plain");
    // A bullet, as Clue's text files use, an e acute and the euro sign.
    CHECK(text::windows1252ToUtf8("\x95 caf\xe9 \x80") == "\xe2\x80\xa2 caf\xc3\xa9 \xe2\x82\xac");
    CHECK(text::windows1252ToUtf8("\x81") == "\xef\xbf\xbd");
    CHECK(text::toLatin1(0x2022) == 0xb7);
    CHECK(text::toLowerLettersUtf8("ÉTÉ GRÜẞE ŒUVRE") == "été grüße œuvre");
    // Central Europe's (T34), Greek's and Cyrillic's too, for the help's search.
    CHECK(text::toLowerLettersUtf8("ŁÓDŹ ČEŠTINA ŐRÜLT ĽAĎ ȘȚ ŸİI") == "łódź čeština őrült ľaď șț ÿii");
    CHECK(text::toLowerLettersUtf8("ΆΣΠΡΟ ΏΡΑ ЁЖИК ЏЂҐ") == "άσπρο ώρα ёжик џђґ");
    CHECK(text::toUpperWesternUtf8("été grüße œuvre ÿ ß ÷ þ") == "ÉTÉ GRÜßE ŒUVRE Ÿ ß ÷ Þ");
    CHECK(text::toUpperWesternUtf8("a\x97"
                                   "b") == "A\x97"
                                           "B"); // not UTF-8: kept
}

// A translation's text in a game's code page (T8): what it has, a byte
// each; what it hasn't, a '?' and named once.
static void testCodePages() {
    using text::CodePage;
    CHECK(text::codePageHas(CodePage::kAscii, 'z') && !text::codePageHas(CodePage::kAscii, 0xe9));
    CHECK(text::codePageHas(CodePage::kWindows1252, 0xe9) && text::codePageHas(CodePage::kWindows1252, 0x20ac));
    CHECK(text::codePageHas(CodePage::kWindows1252, 0x0160) && !text::codePageHas(CodePage::kWindows1252, 0x010d));
    CHECK(text::codePageHas(CodePage::kWindows1252, '?'));
    std::u32string missing;
    CHECK(text::toCodePage("Ça coûte 5 €, č et č, ł", CodePage::kWindows1252, &missing) == "\xc7"
                                                                                           "a co\xfb"
                                                                                           "te 5 \x80, ? et ?, ?");
    CHECK(missing == U"čł");
    missing.clear();
    CHECK(text::toCodePage("Ça", CodePage::kAscii, &missing) == "?a" && missing == U"Ç");
    CHECK(text::toCodePage("plain", CodePage::kAscii) == "plain");
}

// What's typed with a pack (T36): a letter its code page's byte, ș and ț
// as their cedilla twins where it lacks them, and none for a control, a
// letter it lacks or UTF-8 itself; fields cut by letters, never mid-letter.
static void testTypedLetters() {
    using text::CodePage;
    CHECK(text::typedByte("П", CodePage::kWindows1251) == 0xcf && text::typedByte("ř", CodePage::kWindows1250) == 0xf8);
    CHECK(text::typedByte("Ω", CodePage::kWindows1253) == 0xd9 && text::typedByte("€", CodePage::kWindows1252) == 0x80);
    CHECK(text::typedByte("a", CodePage::kAscii) == 'a' && text::typedByte("é", CodePage::kAscii) == 0);
    CHECK(text::typedByte("ș", CodePage::kWindows1250) == 0xba && text::typedByte("Ț", CodePage::kWindows1250) == 0xde);
    CHECK(text::typedByte("ș", CodePage::kWindows1252) == 0);
    CHECK(text::typedByte("é", CodePage::kWindows1251) == 0 && text::typedByte("П", CodePage::kWindows1250) == 0);
    CHECK(text::typedByte("\t", CodePage::kWindows1252) == 0 && text::typedByte("\x7f", CodePage::kWindows1252) == 0);
    CHECK(text::typedByte("\u0085", CodePage::kWindows1252) == 0 &&
          text::typedByte(" ", CodePage::kWindows1252) == ' ');
    CHECK(text::typedByte("ab", CodePage::kWindows1252) == 0 && text::typedByte("", CodePage::kWindows1252) == 0);
    CHECK(text::typedByte("a", CodePage::kUnicode) == 0);
    CHECK(text::typedLetters("Пé ж\n", CodePage::kWindows1251) == "\xcf \xe6");
    std::string field = "Ab";
    text::addTypedLetters(field, "жё\x01x", 4);
    CHECK(field == "Abжё");
    text::addTypedLetters(field, "y", 4);
    CHECK(field == "Abжё");
    field = "a";
    text::addTypedLetters(field, "жё", 9, 4); // 1 + 2 bytes; ё's two more would make 5
    CHECK(field == "aж");
    text::eraseLastLetter(field);
    CHECK(field == "a");
    // Cut by bytes on a whole letter: ж is 2, ё 2.
    CHECK(text::utf8CutBytes("aжё", 4) == "aж" && text::utf8CutBytes("aжё", 5) == "aжё" &&
          text::utf8CutBytes("ж", 1).empty() && text::utf8CutBytes("ab", 9) == "ab");
    text::eraseLastLetter(field);
    text::eraseLastLetter(field);
    CHECK(field.empty());
}

// Cyrillic and Greek packs' code pages (T22): each byte past ASCII the
// letter Windows gives it, and back; a letter of the other script none.
static void testOtherCodePages() {
    using text::CodePage;
    for (CodePage page : {CodePage::kWindows1252, CodePage::kWindows1251, CodePage::kWindows1253,
                          CodePage::kWindows1250, CodePage::kMacRoman}) {
        size_t assigned = 0;
        for (unsigned byte = 0; byte < 256; ++byte) {
            const uint32_t c = text::codePageCodePoint(page, uint8_t(byte));
            if (c == 0xfffd)
                continue;
            assigned++;
            CHECK(text::codePageByte(page, c) == byte && text::codePageHas(page, c));
        }
        // Unassigned: 1252's five, 1251's 0x98, 1253's seventeen, 1250's five,
        // Mac Roman's none.
        const unsigned expected = page == CodePage::kWindows1251   ? 255u
                                  : page == CodePage::kWindows1253 ? 239u
                                  : page == CodePage::kMacRoman    ? 256u
                                                                   : 251u;
        CHECK(assigned == expected);
    }
    // Mac Roman (T50): SimAnt's words; the euro where the currency sign was.
    CHECK(text::codePageCodePoint(CodePage::kMacRoman, 0x8e) == 0xe9); // é
    CHECK(text::codePageCodePoint(CodePage::kMacRoman, 0xd8) == 0xff); // ÿ
    CHECK(text::codePageCodePoint(CodePage::kMacRoman, 0xdb) == 0x20ac);
    CHECK(text::codePageName(CodePage::kMacRoman) == "Mac Roman");
    CHECK(text::codePageCodePoint(CodePage::kWindows1251, 0xc0) == 0x410);  // А
    CHECK(text::codePageCodePoint(CodePage::kWindows1251, 0xff) == 0x44f);  // я
    CHECK(text::codePageCodePoint(CodePage::kWindows1251, 0xb9) == 0x2116); // №
    CHECK(text::codePageCodePoint(CodePage::kWindows1251, 0x88) == 0x20ac); // €, not 1252's 0x80
    CHECK(text::codePageCodePoint(CodePage::kWindows1253, 0xc1) == 0x391);  // Α
    CHECK(text::codePageCodePoint(CodePage::kWindows1253, 0xa2) == 0x386);  // Ά
    CHECK(text::codePageCodePoint(CodePage::kWindows1253, 0xd2) == 0xfffd);
    CHECK(text::codePageCodePoint(CodePage::kAscii, 0x80) == 0xfffd &&
          text::codePageByte(CodePage::kAscii, 0xe9) == '?');
    CHECK(!text::codePageHas(CodePage::kWindows1251, 0x3b1) && !text::codePageHas(CodePage::kWindows1253, 0x430));
    CHECK(!text::codePageHas(CodePage::kWindows1251, 0xe9) && text::codePageHas(CodePage::kWindows1253, 0xa3));
    std::u32string missing;
    CHECK(text::toCodePage("Ёж № αé", CodePage::kWindows1251, &missing) == "\xa8\xe6 \xb9 ??" && missing == U"αé");
    missing.clear();
    CHECK(text::toCodePage("Ώρα ά", CodePage::kWindows1253, &missing) == "\xbf\xf1\xe1 \xdc" && missing.empty());
    CHECK(text::codePageToUtf8("\xa8\xe6\x98", CodePage::kWindows1251) == "Ёж\uFFFD");
    CHECK(text::codePageToUtf8("\xbf\xf1\xe1", CodePage::kWindows1253) == "Ώρα");
    // No code page: as it is, every letter had.
    CHECK(text::toCodePage("Ёж αé", CodePage::kUnicode, &missing) == "Ёж αé" &&
          text::codePageHas(CodePage::kUnicode, 0x4e2d));
    // Drawn as itself in a font of another code page only at the same byte.
    CHECK(text::codePageShows(CodePage::kWindows1251, CodePage::kWindows1252, 'a'));
    CHECK(text::codePageShows(CodePage::kWindows1251, CodePage::kWindows1252, 0xa9));    // © at 0xA9 in both
    CHECK(!text::codePageShows(CodePage::kWindows1251, CodePage::kWindows1252, 0x20ac)); // € at 0x88 and 0x80
    CHECK(!text::codePageShows(CodePage::kWindows1251, CodePage::kWindows1252, 0x414));  // Д: 1252's Ä there
    CHECK(text::codePageShows(CodePage::kWindows1251, CodePage::kWindows1251, 0x414));
    CHECK(text::codePageShows(CodePage::kUnicode, CodePage::kWindows1252, 0xe9) &&
          !text::codePageShows(CodePage::kUnicode, CodePage::kWindows1252, 0x414));
    CHECK(std::string(text::codePageName(CodePage::kWindows1253)) == "Windows-1253");
}

// Windows-1250 (T34): Central Europe's letters where Windows puts them,
// Romanian's comma-below ones not among them.
static void testCentralEuropean() {
    using text::CodePage;
    const CodePage page = CodePage::kWindows1250;
    CHECK(text::codePageCodePoint(page, 0x8a) == 0x160); // Š, as 1252's
    CHECK(text::codePageCodePoint(page, 0x8c) == 0x15a); // Ś
    CHECK(text::codePageCodePoint(page, 0x9f) == 0x17a); // ź
    CHECK(text::codePageCodePoint(page, 0xa3) == 0x141); // Ł
    CHECK(text::codePageCodePoint(page, 0xb3) == 0x142); // ł
    CHECK(text::codePageCodePoint(page, 0xd5) == 0x150); // Ő
    CHECK(text::codePageCodePoint(page, 0xf0) == 0x111); // đ
    CHECK(text::codePageCodePoint(page, 0xa1) == 0x2c7); // the caron
    CHECK(text::codePageCodePoint(page, 0x80) == 0x20ac && text::codePageCodePoint(page, 0x81) == 0xfffd);
    for (const unsigned byte : {0x81u, 0x83u, 0x88u, 0x90u, 0x98u})
        CHECK(text::codePageCodePoint(page, uint8_t(byte)) == 0xfffd);
    std::u32string missing;
    CHECK(text::toCodePage("Žluťoučký kůň, Łódź, ș", page, &missing) == "\x8elu\x9dou\xe8k\xfd k\xf9\xf2, \xa3\xf3"
                                                                        "d\x9f, ?");
    CHECK(missing == U"ș");
    CHECK(text::codePageHas(page, 0x15f) && !text::codePageHas(page, 0x219)); // ş, not ș
    CHECK(!text::codePageHas(page, 0xe0) && !text::codePageHas(page, 0x430)); // à, а
    CHECK(text::codePageToUtf8("\xe8\x9a\xbe", page) == "čšľ");
    CHECK(!text::codePageShows(page, CodePage::kWindows1252, 0x10d)); // č: 1252's è there
    CHECK(text::codePageShows(page, CodePage::kWindows1252, 0xe9));   // é at 0xE9 in both
    CHECK(std::string(text::codePageName(page)) == "Windows-1250");
}

// Capitals of Latin Extended-A (T34): pairs side by side, the capital
// even from Ā and from Ŋ, odd from Ĺ and from Ź; the uncased kept.
static void testExtendedACase() {
    CHECK(text::toUpperLettersUtf8("čřłőžźľśťňą ș ț ŷ") == "ČŘŁŐŽŹĽŚŤŇĄ Ș Ț Ŷ");
    CHECK(text::toUpperLettersUtf8("ĸ ŉ ſ ı") == "ĸ ŉ ſ I");
    // Every Extended-A small letter with a capital, ı aside: the capital's small one is the letter.
    unsigned pairs = 0;
    for (uint32_t c = 0x100; c < 0x180; c++) {
        const uint32_t upper = text::toUpperLetter(c);
        if (upper != c && c != 0x131) {
            CHECK(upper >= 0x100 && text::toLowerLetter(upper) == c);
            pairs++;
        }
    }
    CHECK(pairs == 61);
}

static void testFont() {
    using namespace reluva;
    CHECK(font::length("Caf\xc3\xa9 \xe2\x80\x99") == 6); // é and ’ are one character each
    // Broken at spaces, by characters, not bytes; a long word stays whole.
    CHECK((font::wrapWords("ab cd ef", 5) == std::vector<std::string>{"ab cd", "ef"}));
    CHECK((font::wrapWords("caf\xc3\xa9 ab", 7) == std::vector<std::string>{"caf\xc3\xa9 ab"}));
    CHECK((font::wrapWords("abcdefgh ab", 4) == std::vector<std::string>{"abcdefgh", "ab"}));
    CHECK(font::wrapWords("", 4).empty());
    Surface s;
    s.create(20, 12, PixelFormat::kRGBA32);
    const int end = font::drawText(s, 1, 1, "I|", {255, 0, 0});
    CHECK(end == 1 + 2 * font::kAdvance);
    // 'I' has its middle column set from row 1 to 5 and a bar on row 0.
    auto red = [&](int x, int y) { return s.row(y)[x * 4] == 255 && s.row(y)[x * 4 + 1] == 0; };
    CHECK(red(3, 1) && red(2, 1) && red(4, 1) && !red(1, 2) && red(3, 4) && !red(0, 0));
    CHECK(red(9, 7) && !red(9, 8));                 // '|' runs rows 0-6
    font::drawText(s, 15, 10, "W", {255, 0, 0}, 2); // clipped, not out of bounds

    s.create(24, 12, PixelFormat::kRGBA32);
    CHECK(font::drawText(s, 0, 0, "eéüç", {255, 0, 0}) == 4 * font::kAdvance);
    CHECK(!red(3, 0) && red(9, 0) && red(13, 1) && red(15, 1) && red(20, 7));

    Surface fitted;
    fitted.create(24, 18, PixelFormat::kRGBA32);
    constexpr font::RasterFont kDigits{6, 10, font::Spacing::kTabular};
    CHECK(kDigits.measure("18") == 12 && kDigits.measure("88") == 12);
    CHECK(kDigits.measure("I I") < kDigits.measure("WWW"));
    kDigits.draw(fitted, 0, 1, "88", {255, 255, 255}, {1, 2, 6, 12});
    CHECK(fitted.row(2)[4 * 4] == 255 && fitted.row(10)[2 * 4] == 255);
    CHECK(fitted.row(1)[2 * 4] == 0 && fitted.row(2)[0] == 0 && fitted.row(3)[7 * 4] == 0);
    constexpr font::RasterFont kCompact{5, 9, font::Spacing::kProportional};
    kCompact.draw(fitted, 12, 1, "N", {255, 255, 255}, {12, 1, 17, 13});
    CHECK(fitted.row(5)[13 * 4] == 255 && fitted.row(5)[15 * 4] == 255);

    // Measured with letters given for those it has none of (a narrow Ж),
    // as setExtraLetters's would be, without setting them for everything.
    const font::ExtraLetters narrow = [](uint32_t letter) -> std::optional<font::Glyph> {
        if (letter != 0x416)
            return std::nullopt;
        font::Glyph glyph{};
        glyph.fill(0b00100);
        return glyph;
    };
    CHECK(kCompact.measure("Ж", narrow) < kCompact.measure("Ж"));
    CHECK(kCompact.measure("Ж", narrow) == kCompact.measure("|"));
    CHECK(kCompact.measure("Ж", font::ExtraLetters{}) == kCompact.measure("Ж"));
    CHECK(kCompact.measure("NЯ", narrow) == kCompact.measure("NЯ"));
}

static void testWav() {
    using namespace reluva::audio;
    // One 8-byte IMA ADPCM block: header (sample 100, index 0), then nibbles
    // 4, 0, 0, ... (low nibble first); the fact chunk keeps 5 frames.
    std::vector<uint8_t> b;
    auto put32 = [](std::vector<uint8_t> &v, uint32_t x) {
        for (int i = 0; i < 4; ++i)
            v.push_back(uint8_t(x >> (8 * i)));
    };
    auto put16 = [&](uint16_t v) {
        b.push_back(uint8_t(v));
        b.push_back(uint8_t(v >> 8));
    };
    auto tag = [&](const char *t) { b.insert(b.end(), t, t + 4); };
    tag("RIFF");
    put32(b, 0);
    tag("WAVE");
    tag("fmt ");
    put32(b, 20);
    put16(0x11);
    put16(1);
    put32(b, 22050);
    put32(b, 22050);
    put16(8);
    put16(4);
    put16(2);
    put16(9);
    tag("fact");
    put32(b, 4);
    put32(b, 5);
    tag("data");
    put32(b, 8);
    for (uint8_t v : {100, 0, 0, 0, 0x04, 0, 0, 0})
        b.push_back(v);
    Sound s;
    CHECK(!decodeWav(b, s));
    CHECK(s.rate == 22050 && s.channels == 1 && s.format == 0x11);
    CHECK((s.samples == std::vector<int16_t>{100, 107, 108, 109, 109}));
    // Back through 16-bit PCM unchanged.
    Sound pcm;
    CHECK(!decodeWav(encodePcmWav(s), pcm));
    CHECK(pcm.format == 1 && pcm.rate == 22050 && pcm.samples == s.samples);
    b.resize(20);
    CHECK(bool(decodeWav(b, s))); // cut inside the fmt chunk
}

// IMA ADPCM blocks with no WAV file round them (as Birth of the Federation
// keeps them): decoded as the same blocks in a WAV file are.
static void testImaWithoutHeader() {
    using namespace reluva::audio;
    // Two 512-byte blocks: a header (first sample, step index 10), then codes.
    std::vector<uint8_t> blocks;
    for (const int first : {100, -300}) {
        blocks.push_back(uint8_t(first));
        blocks.push_back(uint8_t(first >> 8));
        blocks.push_back(10);
        blocks.push_back(0);
        for (size_t i = 4; i < 512; ++i)
            blocks.push_back(uint8_t(first + int(i) * 37));
    }
    std::vector<uint8_t> wav = {'R', 'I', 'F', 'F', 0, 0,    0,   0,   'W', 'A',  'V',  'E', 'f', 'm',  't',
                                ' ', 16,  0,   0,   0, 0x11, 0,   1,   0,   0x22, 0x56, 0,   0,   0x44, 0xac,
                                0,   0,   0,   2,   4, 0,    'd', 'a', 't', 'a',  0,    4,   0,   0};
    wav.insert(wav.end(), blocks.begin(), blocks.end());
    Sound bare;
    Sound wrapped;
    CHECK(!decodeImaAdpcm(blocks.data(), blocks.size(), 1, 22050, 512, 0, bare));
    CHECK(!decodeWav(wav, wrapped));
    CHECK(bare.samples == wrapped.samples);
    // A block's header sample, then 2 a byte of the 508 after it.
    CHECK(bare.frames() == 2 * 1017 && bare.rate == 22050 && bare.channels == 1 && bare.format == 0x11);
    CHECK(bare.samples[0] == 100 && bare.samples[1017] == -300);
    CHECK(!decodeImaAdpcm(blocks.data(), blocks.size(), 1, 11025, 512, 1500, bare));
    CHECK(bare.frames() == 1500 && bare.rate == 11025);
    CHECK(bool(decodeImaAdpcm(blocks.data(), blocks.size(), 3, 22050, 512, 0, bare)));
}

static void testMp3() {
    using namespace reluva::audio;
    const std::vector<uint8_t> tone(std::begin(kTone440Mp3), std::end(kTone440Mp3));
    Sound s;
    CHECK(!decodeMp3(tone, s));
    CHECK(s.format == kFormatMp3 && s.rate == 22050 && s.channels == 1);
    // About 0.2 s (whole frames of 576 samples, plus the encoder's delay).
    CHECK(s.frames() >= 4410 && s.frames() <= 4410 + 3 * 576);
    // 440 Hz: about 2 x 440 x 0.1 = 88 zero crossings in the middle 0.1 s.
    int crossings = 0;
    for (size_t i = 1102; i < 3307; ++i)
        crossings += (s.samples[i - 1] < 0) != (s.samples[i] < 0);
    CHECK(crossings >= 84 && crossings <= 92);
    // The same after an ID3v2 tag (header, 5 bytes of padding), and through decodeSound.
    std::vector<uint8_t> tagged = {'I', 'D', '3', 3, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0};
    tagged.insert(tagged.end(), tone.begin(), tone.end());
    Sound t;
    CHECK(!decodeSound(tagged, t) && t.samples == s.samples);
    CHECK(bool(decodeMp3(std::vector<uint8_t>(100, 0), t))); // no frames

    // Decoded as it's read: the same samples, from the start or a place
    // within it, a few at a time, and round again if it loops.
    const auto shared = std::make_shared<const std::vector<uint8_t>>(tagged);
    std::shared_ptr<Mp3Stream> stream;
    CHECK(!Mp3Stream::open(shared, false, 0, stream) && stream->rate() == 22050 && !stream->stereo());
    CHECK(readAll(*stream) == s.samples && stream->ended());
    CHECK(!Mp3Stream::open(shared, false, 0.1, stream));
    CHECK(readAll(*stream) == std::vector<int16_t>(s.samples.begin() + 2205, s.samples.end()));
    CHECK(!Mp3Stream::open(shared, false, 5, stream) && stream->ended() && readAll(*stream).empty());
    CHECK(!Mp3Stream::open(shared, true, 5, stream) && !stream->ended());
    std::vector<int16_t> twice(s.samples.size() * 2 + 10);
    for (size_t at = 0; at < twice.size(); at += 7)
        CHECK(stream->read(twice.data() + at, int(std::min<size_t>(7, twice.size() - at))) > 0);
    CHECK(std::equal(s.samples.begin(), s.samples.end(), twice.begin()) &&
          std::equal(s.samples.begin(), s.samples.end(), twice.begin() + long(s.samples.size())));
    CHECK(bool(Mp3Stream::open(std::make_shared<const std::vector<uint8_t>>(100, uint8_t(0)), true, 0, stream)));
}

// The same tone as Ogg Vorbis and as FLAC: their rate, length and
// pitch, through decodeSound too; and something that isn't either refused.
static void testVorbisAndFlac() {
    using namespace reluva::audio;
    auto crossings = [](const Sound &s) {
        int n = 0;
        for (size_t i = 1102; i < 3307 && i < s.samples.size(); ++i)
            n += (s.samples[i - 1] < 0) != (s.samples[i] < 0);
        return n;
    };
    const std::vector<uint8_t> ogg(std::begin(kTone440Ogg), std::end(kTone440Ogg));
    Sound v;
    CHECK(!decodeVorbis(ogg, v));
    CHECK(v.format == kFormatVorbis && v.rate == 22050 && v.channels == 1);
    CHECK(v.frames() >= 4410 && v.frames() <= 4410 + 2048);
    CHECK(crossings(v) >= 84 && crossings(v) <= 92); // 440 Hz in the middle 0.1 s
    Sound t;
    CHECK(!decodeSound(ogg, t) && t.samples == v.samples);

    const std::vector<uint8_t> flac(std::begin(kTone440Flac), std::end(kTone440Flac));
    Sound f;
    CHECK(!decodeFlac(flac, f));
    CHECK(f.format == kFormatFlac && f.rate == 22050 && f.channels == 1 && f.frames() == 4410); // lossless: exact
    CHECK(crossings(f) >= 84 && crossings(f) <= 92);
    CHECK(!decodeSound(flac, t) && t.samples == f.samples);

    const std::vector<uint8_t> junk(100, 7);
    CHECK(bool(decodeVorbis(junk, t)) && bool(decodeFlac(junk, t)));
}

using Packet = std::vector<uint8_t>;

// The Ogg Vorbis tone's packets: what it is, the comments and the set-up, then its sound's.
static std::vector<Packet> tonePackets() {
    const std::vector<uint8_t> ogg(std::begin(kTone440Ogg), std::end(kTone440Ogg));
    std::vector<Packet> packets(1);
    for (long at = 0; at < long(ogg.size());) {
        const long sizes = at + 27;
        at = sizes + ogg[size_t(at) + 26];
        for (long i = sizes, end = at; i < end; ++i) {
            const long size = ogg[size_t(i)];
            packets.back().insert(packets.back().end(), ogg.begin() + at, ogg.begin() + at + size);
            at += size;
            if (size < 255)
                packets.emplace_back();
        }
    }
    packets.pop_back();
    return packets;
}

// Adds packets to an Ogg file, on as many pages as they take: 255 lacing
// values a page, the position -1 on one where no packet ends. `flags`: 2 a
// stream's first page, 4 its last. The numbers of the stream, the page and
// its check are left 0: stb_vorbis reads none of them.
static void addPages(std::vector<uint8_t> &ogg, const std::vector<Packet> &packets, int64_t position, int flags = 0) {
    std::vector<uint8_t> body;
    std::vector<uint8_t> lacing;
    for (const Packet &p : packets) {
        body.insert(body.end(), p.begin(), p.end());
        lacing.insert(lacing.end(), p.size() / 255, uint8_t(255));
        lacing.push_back(uint8_t(p.size() % 255));
    }
    long at = 0;
    for (size_t i = 0; i < lacing.size(); i += 255) {
        const auto from = lacing.begin() + long(i);
        const auto to = lacing.begin() + long(std::min(i + 255, lacing.size()));
        const bool ends = std::any_of(from, to, [](uint8_t v) { return v < 255; });
        const bool goesOn = i > 0 && lacing[i - 1] == 255;
        ogg.insert(ogg.end(), {'O', 'g', 'g', 'S', 0, uint8_t(flags | (goesOn ? 1 : 0))});
        for (int byte = 0; byte < 8; ++byte)
            ogg.push_back(uint8_t(uint64_t(ends ? position : -1) >> (8 * byte)));
        ogg.insert(ogg.end(), 12, uint8_t(0));
        ogg.push_back(uint8_t(to - from));
        ogg.insert(ogg.end(), from, to);
        const long size = std::accumulate(from, to, 0L);
        ogg.insert(ogg.end(), body.begin() + at, body.begin() + at + size);
        at += size;
    }
}

static std::vector<uint8_t> toneWithComments(const Packet &comments) {
    const std::vector<Packet> tone = tonePackets();
    std::vector<uint8_t> ogg;
    addPages(ogg, {tone[0]}, 0, 2);
    addPages(ogg, {comments, tone[2]}, 0);
    addPages(ogg, {tone.begin() + 3, tone.end()}, 4410, 4);
    return ogg;
}

// Ogg Vorbis comments of any length, as a cover picture makes them, or with
// lengths that can't be, leave the sound as it is; a file damaged elsewhere
// is refused, or decoded to something, and never crashes.
static void testVorbisDamaged() {
    using namespace reluva::audio;
    const auto comments = [](uint32_t maker, uint32_t count, uint32_t length, size_t given) {
        std::vector<uint8_t> b = {3, 'v', 'o', 'r', 'b', 'i', 's'};
        const auto put = [&b](uint32_t v) {
            for (int i = 0; i < 4; ++i)
                b.push_back(uint8_t(v >> (8 * i)));
        };
        put(maker);
        put(count);
        put(length);
        b.insert(b.end(), given, uint8_t('A'));
        b.push_back(1);
        return b;
    };
    Sound tone;
    CHECK(!decodeVorbis(toneWithComments(comments(0, 1, 20, 20)), tone) && tone.frames() == 4410);
    Sound s;
    CHECK(!decodeVorbis(toneWithComments(comments(0, 1, 150000, 150000)), s) && s.samples == tone.samples);

    for (const uint32_t n : {0x7ffffff0u, 0x80000000u, 0xffffffffu}) {
        CHECK(!decodeVorbis(toneWithComments(comments(n, 1, 20, 20)), s) && s.samples == tone.samples);
        CHECK(!decodeVorbis(toneWithComments(comments(0, n, 20, 20)), s) && s.samples == tone.samples);
        CHECK(!decodeVorbis(toneWithComments(comments(0, 1000, n, 20)), s) && s.samples == tone.samples);
    }

    const std::vector<uint8_t> sound = toneWithComments(comments(0, 1, 20, 20));
    int refused = 0;
    for (size_t at = 28; at < sound.size(); at += 7) {
        std::vector<uint8_t> damaged = sound;
        damaged[at] ^= uint8_t(1u << (at % 8));
        refused += decodeVorbis(damaged, s) ? 1 : 0;
        damaged.resize(at);
        refused += decodeVorbis(damaged, s) ? 1 : 0;
    }
    CHECK(refused > 100);
    CHECK(!decodeVorbis(sound, s) && s.samples == tone.samples);
}

// Ogg Vorbis files cut out of others, and joined end to end.
static void testVorbisCutAndJoined() {
    using namespace reluva::audio;
    const std::vector<uint8_t> ogg(std::begin(kTone440Ogg), std::end(kTone440Ogg));
    std::vector<Packet> packets = tonePackets();
    Sound tone;
    CHECK(!decodeVorbis(ogg, tone) && tone.frames() == 4410);

    // Pages from before the cut have positions below 0.
    std::vector<uint8_t> cut;
    addPages(cut, {packets[0]}, 0, 2);
    addPages(cut, {packets[1], packets[2]}, 0);
    addPages(cut, {packets.begin() + 3, packets.begin() + 7}, -272);
    addPages(cut, {packets.begin() + 7, packets.end()}, 4410, 4);
    Sound s;
    CHECK(!decodeVorbis(cut, s) && s.frames() >= 4410);

    // A long block first and short ones after it: the first few give no
    // samples, which isn't the end. The tone has one size of block, 1,024, and
    // so one mode, the set-up's last 41 bits (whether it's long, two numbers
    // of 16 bits, a mapping of 8) but for a 1 after them; before it, 6 bits say
    // how many more there are.
    packets[0][28] = 0xa8; // short blocks of 256
    std::vector<bool> bits;
    for (const uint8_t byte : packets[2])
        for (int i = 0; i < 8; ++i)
            bits.push_back((byte >> i & 1) != 0);
    while (!bits.back())
        bits.pop_back();
    bits.resize(bits.size() - 48);
    bits.push_back(true); // one more
    bits.resize(bits.size() + 5 + 41);
    bits.push_back(true); // long
    bits.resize(bits.size() + 40);
    bits.push_back(true);
    packets[2].assign((bits.size() + 7) / 8, 0);
    for (size_t i = 0; i < bits.size(); ++i)
        packets[2][i / 8] |= uint8_t(int(bits[i]) << (i % 8));
    std::vector<uint8_t> blocks;
    addPages(blocks, {packets[0]}, 0, 2);
    addPages(blocks, {packets[1], packets[2]}, 0);
    std::vector<Packet> silence(21, Packet{0}); // bits: sound, the short mode, then nothing in it
    silence[0] = {2};                           // the long one, with short ones on both sides
    addPages(blocks, silence, -1);
    CHECK(!decodeVorbis(blocks, s) && s.frames() > 2000 && s.frames() <= 20 * 128);

    std::vector<uint8_t> joined = ogg;
    joined.insert(joined.end(), ogg.begin(), ogg.end());
    CHECK(!decodeVorbis(joined, s) && s.frames() == 2 * tone.frames());
    CHECK(std::equal(tone.samples.begin(), tone.samples.end(), s.samples.begin() + 4410));
    constexpr size_t kRate = 40; // in the file
    joined[ogg.size() + kRate] ^= 1;
    CHECK(!decodeVorbis(joined, s) && s.samples == tone.samples); // the other rate's left out

    std::vector<uint8_t> damaged = ogg;
    damaged[kRate + 3] |= 0x80; // below 0 as an int
    CHECK(decodeVorbis(damaged, s));
    damaged = ogg;
    damaged[3361] = 'X'; // its sound's page
    CHECK(decodeVorbis(damaged, s));
}

static void testMixer() {
    using namespace reluva::audio;
    auto make = [](int rate, int channels, std::vector<int16_t> samples) {
        auto s = std::make_shared<Sound>();
        s->rate = rate, s->channels = channels, s->samples = std::move(samples);
        return std::shared_ptr<const Sound>(s);
    };
    std::vector<int16_t> out(40);
    Mixer m(22050);
    // A sound at the output rate plays sample for sample, then stops and frees its channel.
    const SoundHandle a = m.play(make(22050, 1, std::vector<int16_t>(10, 1000)), SoundType::kEffects);
    CHECK(a != kNoSound && m.isPlaying(a));
    m.mix(out.data(), 12);
    CHECK(out[0] == 1000 && out[1] == 1000 && out[18] == 1000 && out[19] == 1000 && out[20] == 0 && out[23] == 0);
    CHECK(!m.isPlaying(a));
    m.mix(out.data(), 4);
    CHECK(out[0] == 0 && out[7] == 0); // silence with nothing playing
    // Two sounds add up, and clamp at 16 bits.
    m.play(make(22050, 1, {30000, 1000}), SoundType::kEffects);
    m.play(make(22050, 1, {30000, -3000}), SoundType::kMusic);
    m.mix(out.data(), 2);
    CHECK(out[0] == 32767 && out[2] == -2000 && out[3] == -2000);
    // Volumes: the sound's and its type's multiply.
    m.setTypeVolume(SoundType::kMusic, kMaxVolume / 2);
    m.play(make(22050, 1, {1000}), SoundType::kMusic, kMaxVolume / 2);
    m.mix(out.data(), 1);
    CHECK(out[0] == 250 && out[1] == 250 && m.typeVolume(SoundType::kMusic) == 128);
    m.setTypeVolume(SoundType::kMusic, kMaxVolume);
    // Pan: full right silences the left.
    m.play(make(22050, 1, {1000}), SoundType::kSpeech, kMaxVolume, kMaxPan);
    m.mix(out.data(), 1);
    CHECK(out[0] == 0 && out[1] == 1000);
    // Resampling: an 11025 Hz ramp at 22050 Hz gets a frame in between each.
    const SoundHandle r = m.play(make(11025, 1, {0, 100, 200, 300}), SoundType::kEffects);
    m.mix(out.data(), 4);
    CHECK(out[0] == 0 && out[2] == 50 && out[4] == 100 && out[6] == 150 && m.position(r) == 2.0);
    m.stopAll();
    // Stereo keeps its channels; a loop repeats until stopped.
    const SoundHandle l = m.play(make(22050, 2, {10, -10, 20, -20}), SoundType::kMusic, kMaxVolume, 0, true);
    m.mix(out.data(), 5);
    CHECK(out[0] == 10 && out[1] == -10 && out[2] == 20 && out[3] == -20 && out[4] == 10 && out[8] == 10);
    CHECK(m.isPlaying(l) && m.isTypePlaying(SoundType::kMusic) && !m.isTypePlaying(SoundType::kSpeech));
    m.stopType(SoundType::kMusic);
    m.mix(out.data(), 2);
    CHECK(!m.isPlaying(l) && out[0] == 0);
    // Nothing to play.
    CHECK(m.play(std::shared_ptr<const Sound>(), SoundType::kEffects) == kNoSound &&
          m.play(make(22050, 1, {}), SoundType::kEffects) == kNoSound);
}

// Raw deflate streams made with zlib (window bits -15): a stored block, one
// with the fixed codes, one with its own.
static const char kStored[] = "\x01\x0d\x00\xf2\xff\x73\x74\x6f\x72\x65\x64\x20\x62\x6c\x6f\x63\x6b\x21";
static const char kFixed[] =
    "\x0b\x2e\x49\x2c\x52\x08\x29\x4a\xcd\xb6\x52\x08\xcb\xaf\x4c\x4c\x4f\x2d\x52\xd0\x55\x70\xcd\xc9\x2c\x49\x55\x70"
    "\xcb\x2f\x4a\x4e\xd5\x53\x08\xa6\x82\x0a\x06\x46\x26\x66\x16\x56\x36\x76\x0e\x4e\x2e\x6e\x1e\x5e\x3e\x7e\x01\x41"
    "\x21\x61\x11\x51\x31\x71\x09\x49\x29\x69\x19\x59\x39\x79\x05\x45\x25\x65\x15\x55\x35\x75\x0d\x4d\x2d\x6d\x1d\x5d"
    "\x3d\x7d\x03\x43\x23\x63\x13\x53\x33\x73\x0b\x4b\x2b\x6b\x1b\x5b\x3b\x7b\x00";
static const char kDynamic[] =
    "\xdd\x90\xc9\x01\x80\x20\x10\xc4\x5a\x99\x0a\x6c\xc0\x36\x68\x00\x94\x4b\x85\x55\x4e\xb1\x7a\xb7\x09\x3f\xbe\x93"
    "\x7c\x22\x9c\xc6\x55\xfd\xb2\x43\x25\xea\x11\x86\x6e\x6c\x35\x9c\x19\xd4\x74\x42\x61\x7c\xc8\x67\x60\x25\x3b\x43"
    "\xfc\x5d\x3e\x25\x7b\x61\x40\xb1\xd4\x7d\x71\x30\xbe\x69\x46\x8f\x8e\x38\xfc\x55\x29\x71\x6b\xf3\xf4\xff\x13\xdf"
    "\x6c\x7b\x01";

static void testInflateAndWise(const std::filesystem::path &tmp) {
    struct Case {
        const char *data;
        size_t size;
        size_t outSize;
        uint32_t crc;
    };
    const Case cases[] = {{kStored, sizeof kStored - 1, 13, 0x69348c2d},
                          {kFixed, sizeof kFixed - 1, 166, 0x95b7009b},
                          {kDynamic, sizeof kDynamic - 1, 622, 0x2396af23}};
    for (const Case &c : cases) {
        // With bytes after it, as in a Wise installer: only the stream's taken.
        std::vector<uint8_t> in(c.data, c.data + c.size);
        in.insert(in.end(), {0xaa, 0xbb, 0xcc, 0xdd});
        std::vector<uint8_t> out;
        size_t used = 0;
        CHECK(!inflateStream(in.data(), in.size(), out, used));
        CHECK(used == c.size && out.size() == c.outSize && crc32(out.data(), out.size()) == c.crc);
        CHECK(inflateStream(in.data(), c.size - 2, out, used)); // cut short
    }
    std::vector<uint8_t> out;
    size_t used = 0;
    const uint8_t bad[] = {0x07, 0x00}; // block type 3
    CHECK(inflateStream(bad, sizeof bad, out, used));

    // A Wise installer: a Windows program naming WiseMain, a header, then
    // files, each a deflate stream and its CRC-32.
    std::vector<uint8_t> exe(0x200, 0);
    exe[0] = 'M';
    exe[1] = 'Z';
    exe[0x3c] = 0x40;
    std::memcpy(&exe[0x40], "PE\0\0", 4);
    exe[0x46] = 1;                                // one section
    exe[0x54] = 0;                                // no optional header: the section table at 0x58
    exe[0x58 + 16] = 0x00, exe[0x58 + 17] = 0x01; // its 0x100 bytes
    exe[0x58 + 20] = 0x00, exe[0x58 + 21] = 0x01; // at 0x100
    std::memcpy(&exe[0x120], "WiseMain", 8);
    exe.resize(0x200);
    const char header[] = "MS Sans Serif\0A patch Installation\0";
    exe.insert(exe.end(), header, header + sizeof header - 1);
    for (const Case &c : cases) {
        exe.insert(exe.end(), c.data, c.data + c.size);
        for (int i = 0; i < 4; ++i)
            exe.push_back(uint8_t(c.crc >> (8 * i)));
    }
    exe.insert(exe.end(), {1, 2, 3}); // trailing bytes that aren't a file
    test::writeFile(tmp / "patch.exe", exe);
    std::vector<WiseStream> streams;
    CHECK(!readWiseInstaller(tmp / "patch.exe", streams));
    CHECK(streams.size() == 3 && streams[1].size == 166 && streams[1].crc == 0x95b7009b &&
          streams[0].offset == 0x200 + sizeof header - 1);
    CHECK(streams.size() == 3 && !extractWiseStream(tmp / "patch.exe", streams[2], out) && out.size() == 622);
    exe[0x120] = 'X'; // not Wise's
    test::writeFile(tmp / "other.exe", exe);
    CHECK(readWiseInstaller(tmp / "other.exe", streams));
}

static void testInstallShield(const std::filesystem::path &tmp) {
    using test::CabinetFile;
    using test::toBytes;
    // Two CDs: a file split across their volumes, one sharing another's
    // data (with the wrong volume, as found), one stored, an entry for no
    // file.
    std::vector<uint8_t> big(0x8000 + 300);
    for (size_t i = 0; i < big.size(); ++i)
        big[i] = uint8_t(i * 7 + i / 251);
    std::vector<CabinetFile> files(6);
    files[0] = {"", "readme.txt", toBytes("Read me."), false};
    files[1] = {"Data", "a.bin", toBytes("the first file's bytes")};
    files[2] = {"Data", "", {}};
    files[3] = {"Data\\Sub", "big.bin", big, true, 1, -1, true};
    files[4] = {"Data", "same.bin", {}, true, 2, 1};
    files[5] = {"Data", "last.bin", toBytes("on the second CD"), true, 2};
    test::writeCabinet({tmp / "cd1", tmp / "cd2"}, files, {{"Game", 0, 5}, {"Other", 2, 2}});

    InstallShieldCabinet cab;
    CHECK(!readInstallShieldCabinet(tmp / "cd1" / "data1.hdr", cab));
    CHECK(cab.files.size() == 6 && cab.files[3].path == "Data/Sub/big.bin" && cab.files[0].path == "readme.txt" &&
          cab.files[2].path.empty());
    CHECK(cab.groups.size() == 2 && cab.groups[0].name == "Game" && cab.groups[0].last == 5);
    CHECK(cab.find(cab.groups[0], "DATA/sub/BIG.bin") == 3 && cab.find(cab.groups[1], "readme.txt") == -1);
    CHECK(cab.volumeName(2) == "data2.cab");
    // Only the first CD's volume so far: what's in it, and the shared file.
    CHECK(cab.reachable(0) && cab.reachable(1) && cab.reachable(4) && !cab.reachable(3) && !cab.reachable(5));
    std::vector<uint8_t> out;
    const Error missing = extractInstallShieldFile(cab, 3, out);
    CHECK(missing && missing.message.find("data2.cab") != std::string::npos);
    CHECK(!extractInstallShieldFile(cab, 4, out) && out == toBytes("the first file's bytes"));
    CHECK(extractInstallShieldFile(cab, 2, out)); // no file

    CHECK(findInstallShieldVolumes(cab, tmp / "cd2") == 1 && findInstallShieldVolumes(cab, tmp / "cd2") == 0);
    CHECK(!extractInstallShieldFile(cab, 0, out) && out == toBytes("Read me."));
    CHECK(!extractInstallShieldFile(cab, 3, out) && out == big);
    CHECK(!extractInstallShieldFile(cab, 5, out) && out == toBytes("on the second CD"));

    // A byte changed: its MD5 isn't the header's.
    std::vector<uint8_t> volume;
    {
        std::ifstream in(tmp / "cd1" / "data1.cab", std::ios::binary);
        volume.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    volume[0x200 + 3] ^= 1;
    test::writeFile(tmp / "cd1" / "data1.cab", volume);
    CHECK(extractInstallShieldFile(cab, 0, out));

    // Another cabinet's data2.cab isn't taken for this one's.
    InstallShieldCabinet other;
    test::writeCabinet({tmp / "lone"}, {files[0], files[1]}, {{"Game", 0, 1}});
    test::writeCabinet({tmp / "cd1b", tmp / "cd2b"}, files, {{"Game", 0, 5}});
    CHECK(!readInstallShieldCabinet(tmp / "lone" / "data1.hdr", other));
    other.volumes.resize(3);
    CHECK(findInstallShieldVolumes(other, tmp / "cd2b") == 0);

    test::writeFile(tmp / "bad" / "data1.hdr", toBytes("not a cabinet"));
    CHECK(readInstallShieldCabinet(tmp / "bad" / "data1.hdr", cab));
}

// A patch's one program carrying its cabinet (Orient Express's Patch 1's
// way): the header and both volumes read where they are in it.
static void testInstallShieldSetup(const std::filesystem::path &tmp) {
    using test::CabinetFile;
    using test::toBytes;
    std::vector<uint8_t> big(0x8000 + 300);
    for (size_t i = 0; i < big.size(); ++i)
        big[i] = uint8_t(i * 5 + i / 253);
    std::vector<CabinetFile> files(3);
    files[0] = {"", "game.exe", toBytes("the patched program")};
    files[1] = {"Text", "acts.txt", big, true, 1, -1, true};
    files[2] = {"", "readme.txt", toBytes("Read me."), false, 2};
    test::writeCabinet({tmp / "disk1", tmp / "disk1"}, files, {{"Game", 0, 2}});
    const auto bytes = [&](const char *name) {
        std::ifstream in(tmp / "disk1" / name, std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    test::writeSetupProgram(tmp / "patch.exe", {{"data1.cab", bytes("data1.cab")},
                                                {"data1.hdr", bytes("data1.hdr")},
                                                {"layout.bin", toBytes("not read")},
                                                {"data2.cab", bytes("data2.cab")}});

    InstallShieldCabinet cab;
    CHECK(!readInstallShieldSetup(tmp / "patch.exe", cab));
    CHECK(cab.header == tmp / "patch.exe" && cab.headerName == "data1.hdr" && cab.headerStart > 0x200);
    CHECK(cab.files.size() == 3 && cab.files[1].path == "Text/acts.txt" && cab.volumes.size() == 3);
    CHECK(cab.volumes[1].path == tmp / "patch.exe" && cab.volumes[2].start > cab.volumes[1].start);
    std::vector<uint8_t> out;
    CHECK(!extractInstallShieldFile(cab, 0, out) && out == toBytes("the patched program"));
    CHECK(!extractInstallShieldFile(cab, 1, out) && out == big);
    CHECK(!extractInstallShieldFile(cab, 2, out) && out == toBytes("Read me."));

    // Without its second volume: what's in the first is still there.
    test::writeSetupProgram(tmp / "short.exe", {{"data1.hdr", bytes("data1.hdr")}, {"data1.cab", bytes("data1.cab")}});
    CHECK(!readInstallShieldSetup(tmp / "short.exe", cab));
    CHECK(cab.reachable(0) && !cab.reachable(1) && !cab.reachable(2));

    // A program carrying no cabinet, a file cut short, and not a program.
    test::writeSetupProgram(tmp / "none.exe", {{"setup.ini", toBytes("[Startup]")}});
    const Error none = readInstallShieldSetup(tmp / "none.exe", cab);
    CHECK(none && none.message.find("carries no InstallShield cabinet") != std::string::npos);
    std::vector<uint8_t> cut = bytes("data1.hdr");
    test::writeSetupProgram(tmp / "cut.exe", {{"data1.hdr", cut}});
    {
        std::ifstream in(tmp / "cut.exe", std::ios::binary);
        cut.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    cut.resize(cut.size() - 10);
    test::writeFile(tmp / "cut.exe", cut);
    CHECK(readInstallShieldSetup(tmp / "cut.exe", cab));
    test::writeFile(tmp / "text.exe", toBytes("not a program at all"));
    const Error text = readInstallShieldSetup(tmp / "text.exe", cab);
    CHECK(text && text.message.find("isn't a Windows program") != std::string::npos);
}

static void testInstallShieldZ(const std::filesystem::path &tmp) {
    constexpr std::array<uint8_t, 8> kPacked{0x00, 0x04, 0x82, 0x24, 0x25, 0x8f, 0x80, 0x7f};
    const std::string folder = "Data\\Sub";
    const std::string name = "File.bin";
    constexpr uint32_t kData = 0xff;
    constexpr uint32_t kFolder = kData + uint32_t(kPacked.size());
    const uint32_t entry = kFolder + 6 + uint32_t(folder.size());
    const uint32_t length = 30 + uint32_t(name.size());
    std::vector<uint8_t> bytes(entry + length);
    writeLE32(bytes.data(), 0x8c655d13);
    writeLE16(bytes.data() + 0x0c, 1);
    writeLE32(bytes.data() + 0x29, kFolder);
    writeLE32(bytes.data() + 0x2d, entry - kFolder);
    writeLE16(bytes.data() + 0x31, 1);
    writeLE32(bytes.data() + 0x33, entry);
    writeLE32(bytes.data() + 0x37, length);
    std::copy(kPacked.begin(), kPacked.end(), bytes.begin() + kData);
    writeLE16(bytes.data() + kFolder, 1);
    writeLE16(bytes.data() + kFolder + 2, uint16_t(entry - kFolder));
    writeLE16(bytes.data() + kFolder + 4, uint16_t(folder.size()));
    std::copy(folder.begin(), folder.end(), bytes.begin() + kFolder + 6);
    writeLE32(bytes.data() + entry + 3, 13);
    writeLE32(bytes.data() + entry + 7, uint32_t(kPacked.size()));
    writeLE32(bytes.data() + entry + 11, kData);
    writeLE16(bytes.data() + entry + 23, uint16_t(length));
    bytes[entry + 29] = uint8_t(name.size());
    std::copy(name.begin(), name.end(), bytes.begin() + entry + 30);

    const auto archive = tmp / "data.z";
    test::writeFile(archive, bytes);
    std::vector<InstallShieldZFile> files;
    CHECK(!readInstallShieldZ(archive, files));
    CHECK(files.size() == 1 && files.front().path == "Data/Sub/File.bin");
    if (files.size() != 1)
        return;
    auto file = files.front();
    std::vector<uint8_t> out;
    CHECK(!extractInstallShieldZFile(archive, file, out) && test::toBytes("AIAIAIAIAIAIA") == out);
    --file.size;
    CHECK(extractInstallShieldZFile(archive, file, out) && out.empty());

    writeLE32(bytes.data() + entry + 11, kFolder);
    test::writeFile(archive, bytes);
    CHECK(readInstallShieldZ(archive, files) && files.empty());
    writeLE32(bytes.data() + entry + 11, kData);
    bytes[entry + 30] = '\\';
    test::writeFile(archive, bytes);
    CHECK(readInstallShieldZ(archive, files) && files.empty());
    bytes[entry + 30] = 'F';
    bytes[kFolder + 6] = '.';
    bytes[kFolder + 7] = '.';
    bytes[kFolder + 8] = '\\';
    test::writeFile(archive, bytes);
    CHECK(readInstallShieldZ(archive, files) && files.empty());
}

static void testZip(const std::filesystem::path &tmp) {
    using test::toBytes;
    CHECK(crc32(reinterpret_cast<const uint8_t *>("123456789"), 9) == 0xcbf43926);

    // "textures/borg/borgfloor1\n" 12 times, and the same raw-deflated by zlib.
    std::string text;
    for (int i = 0; i < 12; ++i)
        text += "textures/borg/borgfloor1\n";
    const std::vector<uint8_t> deflated = {0x2b, 0x49, 0xad, 0x28, 0x29, 0x2d, 0x4a, 0x2d, 0xd6, 0x4f,
                                           0xca, 0x2f, 0x4a, 0x07, 0x13, 0x69, 0x39, 0xf9, 0xf9, 0x45,
                                           0x86, 0x5c, 0x25, 0xa3, 0x12, 0xe8, 0x12, 0x00};
    std::filesystem::remove_all(tmp);
    const auto path = tmp / "pak0.pk3";
    test::writeFile(path, test::buildZip({{"Scripts/", {}, {}},
                                          {"Scripts/Borg.shader", toBytes("hello"), {}},
                                          {"maps/list.txt", toBytes(text), deflated},
                                          {"empty.cfg", {}, {}}},
                                         "a comment"));
    ZipArchive zip;
    CHECK(!zip.open(path));
    CHECK(zip.entries().size() == 3); // the folder entry is left out
    CHECK(zip.has("scripts\\BORG.shader") && !zip.has("scripts/"));
    std::vector<uint8_t> data;
    CHECK(!zip.read("scripts/borg.shader", data) && data == toBytes("hello"));
    CHECK(!zip.read("MAPS/LIST.TXT", data) && data == toBytes(text));
    CHECK(!zip.read("empty.cfg", data) && data.empty());
    CHECK(zip.read("missing.txt", data));

    // A reader over a deflated file: whole within the budget or refused.
    std::unique_ptr<ContentReader> reader;
    CHECK(!zip.openReader("maps/list.txt", {100, text.size()}, reader) && reader && reader->size() == text.size());
    if (reader) {
        CHECK(!reader->seek(25) && !reader->read(9, data) && data == toBytes("textures/") && reader->position() == 34);
        CHECK(reader->remainingBudget() == text.size() - 9);
        CHECK(reader->read(text.size(), data) && data == toBytes("textures/") && reader->position() == 34);
        CHECK(reader->seek(text.size() + 1) && !reader->seek(text.size()));
    }
    reader.reset();
    CHECK(zip.openReader("maps/list.txt", {100, text.size() - 1}, reader) && !reader);
    CHECK(zip.openReader("missing.txt", {100, 100}, reader) && !reader);
    CHECK(!zip.openReader("empty.cfg", {0, 0}, reader) && reader && reader->size() == 0);
    if (reader)
        CHECK(!reader->read(0, data) && data.empty());
    reader.reset();
    CHECK(!zip.openReader("scripts/borg.shader", {2, 5}, reader) && reader);
    if (reader)
        CHECK(reader->read(3, data) && !reader->read(2, data) && data == toBytes("he"));

    // A wrong CRC, and something that isn't a zip.
    auto damaged = test::buildZip({{"a.txt", toBytes("abc"), {}}});
    damaged[30 + 5] = 'X'; // the file's data, after the 30-byte header and name
    test::writeFile(path, damaged);
    CHECK(!zip.open(path) && zip.read("a.txt", data));
    reader.reset();
    CHECK(zip.openReader("a.txt", {100, 100}, reader) && !reader);
    // Unchecked, a stored entry is read as it is, saying its CRC is wrong.
    bool crcOk = true;
    CHECK(!zip.readUnchecked(*zip.entry("a.txt"), data, crcOk) && !crcOk && data == toBytes("Xbc"));
    test::writeFile(tmp / "good.zip", test::buildZip({{"a.txt", toBytes("abc"), {}}}));
    CHECK(!zip.open(tmp / "good.zip") && !zip.readUnchecked(*zip.entry("a.txt"), data, crcOk) && crcOk &&
          data == toBytes("abc"));
    test::writeFile(path, toBytes("definitely not a zip archive"));
    CHECK(zip.open(path));
    std::filesystem::remove_all(tmp);
}

// Verify Game Files names each file that's missing or damaged.
static void testVerify(const std::filesystem::path &tmp) {
    using test::toBytes;
    std::filesystem::remove_all(tmp);
    test::writeFile(tmp / "Data" / "GAME.DAT", toBytes("abc"));
    test::writeFile(tmp / "pak0.pk3", test::buildZip({{"a.txt", toBytes("abc"), {}}}));
    auto damaged = test::buildZip({{"a.txt", toBytes("abc"), {}}});
    damaged[30 + 5] = 'X'; // the file's data, after the 30-byte header and name
    test::writeFile(tmp / "pak1.pk3", damaged);

    const std::vector<GameVariant> table = {
        {"game", "Game 1.0", "en", "windows", {{"data/game.dat", "", 4}, {"game.exe", "", -1}}},
        {"game", "Game 1.1", "en", "windows", {{"data/game.dat", "900150983cd24fb0d6963f7d28e17f72", 3}}},
        {"other", "Other", "en", "windows", {{"other.dat", "", -1}}},
    };
    auto checks = releaseChecks(table, "game", tmp);
    CHECK(checks.size() == 1 && checks[0].name == "data/game.dat"); // 1.1 is closer
    CHECK(!verifyFiles(tmp, checks));

    checks = {{"data/game.dat", releaseChecks({table[0]}, "game", tmp)[0].test},
              {"game.exe", {}},
              {"GAME.EXE", {}},
              {"pak0.pk3", archiveTest<ZipArchive>()},
              {"pak1.pk3", archiveTest<ZipArchive>()}};
    const Error err = verifyFiles(tmp, checks);
    CHECK(err);
    CHECK(err.message.find("3 files") != std::string::npos);
    CHECK(err.message.find("data/game.dat: 3 bytes, not the 4 of Game 1.0") != std::string::npos);
    CHECK(err.message.find("game.exe is missing") != std::string::npos);
    CHECK(err.message.find("GAME.EXE") == std::string::npos); // reported once
    CHECK(err.message.find("pak1.pk3: its file a.txt can't be read") != std::string::npos);
    CHECK(err.message.find("pak0.pk3") == std::string::npos);

    // A release detection doesn't list is checked by its files' names alone.
    const std::vector<GameVariant> byName = {{"game", "Game", "en", "windows", {{"data/game.dat", "", -1}}}};
    CHECK(!verifyFiles(tmp, releaseChecks({table[0]}, byName, "game", tmp)));
    CHECK(releaseChecks(table, byName, "game", tmp)[0].test); // 1.1 matches, so its hash is checked

    const auto paks = filesIn(tmp, "", {".PK3"}, archiveTest<ZipArchive>());
    CHECK(paks.size() == 2 && paks[0].name == "pak0.pk3" && paks[1].name == "pak1.pk3");
    CHECK(filesIn(tmp, "DATA", {".dat"}, {}).size() == 1 && filesIn(tmp, "none", {".dat"}, {}).empty());
    CHECK(filesIn(tmp, "", {".dat"}, {}, true).size() == 1);

    test::writeFile(tmp / "pak1.pk3", toBytes("definitely not a zip archive"));
    CHECK(verifyFiles(tmp, {{"pak1.pk3", archiveTest<ZipArchive>()}}).message.find("pak1.pk3: ") != std::string::npos);
    std::filesystem::remove_all(tmp);
}

static void testSearchSet(const std::filesystem::path &tmp) {
    using test::toBytes;
    std::filesystem::remove_all(tmp);
    test::writeFile(tmp / "low.zip", test::buildZip({{"a.txt", toBytes("low"), {}}, {"b.txt", toBytes("b"), {}}}));
    test::writeFile(tmp / "high.zip", test::buildZip({{"A.TXT", toBytes("high"), {}}}));
    test::writeFile(tmp / "dir" / "Sub" / "C.txt", toBytes("loose"));

    SearchSet set;
    auto open = [](const std::filesystem::path &p) {
        auto z = std::make_unique<ZipArchive>();
        CHECK(!z->open(p));
        return z;
    };
    set.add(open(tmp / "low.zip"), 1);
    set.add(open(tmp / "high.zip"), 2);
    auto dir = std::make_unique<DirectoryArchive>();
    CHECK(!dir->open(tmp / "dir"));
    set.add(std::move(dir), 0);

    std::vector<uint8_t> data;
    CHECK(!set.read("a.txt", data) && data == toBytes("high"));
    CHECK(!set.read("b.txt", data) && data == toBytes("b"));
    CHECK(!set.read("sub/c.txt", data) && data == toBytes("loose"));
    CHECK(set.read("d.txt", data));
    const auto names = set.list();
    CHECK(names.size() == 3 && names[0] == "A.TXT" && names[2] == "Sub/C.txt");
    CHECK(set.archives().size() == 3 && set.archives()[0] == set.find("a.txt"));
    CHECK(normalizeArchiveName("\\\\Textures\\\\Base//Floor.TGA") == "textures/base/floor.tga");
    std::filesystem::remove_all(tmp);
}

// A disc's data track read as ISO 9660, raw through a cue sheet and bare
// as an .iso; its files taken off it by an import.
static void testIso(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::vector<uint8_t> big(5000);
    for (size_t i = 0; i < big.size(); ++i)
        big[i] = uint8_t(i * 7);
    const std::vector<test::IsoEntry> files = {{"README.TXT", test::toBytes("hello")},
                                               {"GAMEDATA/EXE/GAME.EXE", big},
                                               {"GAMEDATA/RESOURCE/VIDEO/A.SAN", {1, 2, 3}},
                                               {"GAMEDATA/RESOURCE/VIDEO/B.SAN", {4}},
                                               {"NOEXT", {9}}};
    test::writeFile(tmp / "Disc (Track 1).bin", test::makeIsoImage(files, "SITH", true));
    test::writeFile(tmp / "Disc (Track 2).bin", std::vector<uint8_t>(2352, 0));
    const std::string sheet = "FILE \"Disc (Track 1).bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"
                              "FILE \"Disc (Track 2).bin\" BINARY\n  TRACK 02 AUDIO\n    INDEX 01 00:00:00\n";
    test::writeFile(tmp / "Disc.cue", test::toBytes(sheet));
    test::writeFile(tmp / "bare.iso", test::makeIsoImage(files, "BARE"));
    CHECK(discImagesIn(tmp).size() == 2 && discImagesIn(tmp)[0].filename() == "bare.iso");

    for (const char *name : {"Disc.cue", "bare.iso"}) {
        IsoImage image;
        CHECK(!image.openFile(tmp / name));
        CHECK(image.volume() == (std::string(name) == "Disc.cue" ? "SITH" : "BARE"));
        CHECK(image.files().size() == 5);
        const IsoFile *exe = image.find("gamedata\\exe\\game.exe");
        CHECK(exe && exe->path == "GAMEDATA/EXE/GAME.EXE" && exe->size == big.size());
        CHECK(image.find("NOEXT") && !image.find("GAMEDATA/EXE") && !image.find("MISSING.TXT"));
        const auto videos = image.filesIn("gamedata/resource/video/");
        CHECK(videos.size() == 2 && videos[0]->path == "GAMEDATA/RESOURCE/VIDEO/A.SAN");
        CHECK(image.filesIn("GAMEDATA").empty());
        std::vector<uint8_t> bytes;
        CHECK(exe && !image.readAll(*exe, bytes) && bytes == big);
        CHECK(exe && image.readAll(*exe, bytes, 100));
        IsoTrack bounded = image.track();
        bounded.size = uint64_t(bounded.sectorSize) * 17;
        IsoTrackReader reader;
        uint8_t byte = 0;
        CHECK(!reader.open(bounded));
        CHECK(!reader.read(16, 2047, &byte, 1));
        CHECK(reader.read(17, 0, &byte, 1));

        // Copied off it whole by an import.
        ImportPlan plan;
        if (exe) {
            ImportPlan::File f{image.track().file, "out/game.exe", exe->size, std::nullopt, std::nullopt};
            f.disc = image.track();
            f.discSector = exe->sector;
            plan.files.push_back(f);
        }
        const std::filesystem::path dest = tmp / (std::string(name) + ".out");
        CHECK(!runImport(plan, dest, nullptr));
        std::ifstream in(dest / "out/game.exe", std::ios::binary);
        CHECK(std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {}) == big);
    }

    // Not an image, or a cue sheet without its data track.
    IsoImage image;
    CHECK(image.openFile(tmp / "Disc (Track 2).bin"));
    test::writeFile(tmp / "unsafe.iso", test::makeIsoImage({{"..\\OUT.TXT", {1}}}, "UNSAFE"));
    CHECK(image.openFile(tmp / "unsafe.iso"));
    test::writeFile(tmp / "lost.cue", test::toBytes("FILE \"gone.bin\" BINARY\n  TRACK 01 MODE1/2352\n"
                                                    "    INDEX 01 00:00:00\n"));
    CHECK(image.openFile(tmp / "lost.cue"));
}

// Joliet's tree beside the primary one, naming the same file.
static void testJoliet(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    constexpr size_t kSector = 2048;
    std::vector<uint8_t> image = test::makeIsoImage({{"LONGNA~1.TXT", {'h', 'i'}}}, "DISC");
    test::writeFile(tmp / "plain.iso", image);
    IsoImage disc;
    CHECK(!disc.openFile(tmp / "plain.iso", IsoImage::Names::kLong) && disc.find("LONGNA~1.TXT"));
    const uint32_t fileSector = disc.files()[0].sector;

    const uint32_t root = uint32_t(image.size() / kSector);
    image.resize(image.size() + kSector);
    const auto record = [&](uint8_t *p, uint32_t sector, uint32_t size, int flags, const std::vector<uint8_t> &name) {
        p[0] = uint8_t((33 + name.size() + 1) & ~size_t(1));
        writeLE32(p + 2, sector);
        writeBE32(p + 6, sector);
        writeLE32(p + 10, size);
        writeBE32(p + 14, size);
        p[25] = uint8_t(flags);
        p[32] = uint8_t(name.size());
        std::copy(name.begin(), name.end(), p + 33);
        return size_t(p[0]);
    };
    std::vector<uint8_t> name;
    for (const char c : std::string("Long Name \xe9.txt;1")) {
        name.push_back(0);
        name.push_back(uint8_t(c));
    }
    uint8_t *folder = &image[size_t(root) * kSector];
    folder += record(folder, root, kSector, 2, {0});
    folder += record(folder, root, kSector, 2, {1});
    record(folder, fileSector, 2, 0, name);
    uint8_t *joliet = &image[17 * kSector];
    std::copy_n(&image[16 * kSector], kSector, joliet);
    joliet[0] = 2;
    joliet[88] = '%';
    joliet[89] = '/';
    joliet[90] = 'E';
    record(joliet + 156, root, kSector, 2, {0});
    test::writeFile(tmp / "joliet.iso", image);
    CHECK(!disc.openFile(tmp / "joliet.iso") && disc.files().size() == 1 && disc.find("LONGNA~1.TXT"));
    CHECK(!disc.openFile(tmp / "joliet.iso", IsoImage::Names::kLong) && disc.files().size() == 1);
    const IsoFile *found = disc.find("Long Name \xc3\xa9.txt");
    std::vector<uint8_t> bytes;
    CHECK(found && !disc.readAll(*found, bytes) && bytes == std::vector<uint8_t>({'h', 'i'}) &&
          disc.volume() == "DISC");
}

// A patch that fails or is stopped leaves the game as it was.
static void testImportUndo(const std::filesystem::path &tmp) {
    const auto source = tmp / "patch";
    const auto game = tmp / "patched";
    test::writeFile(source / "a.dat", test::toBytes("new a"));
    test::writeFile(source / "b.dat", test::toBytes("new b"));
    test::writeFile(game / "a.dat", test::toBytes("old a"));
    const auto read = [](const std::filesystem::path &path) {
        std::ifstream in(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    ImportPlan plan;
    plan.files.emplace_back(source / "a.dat", "a.dat", 5);
    plan.files.emplace_back(source / "b.dat", "sub/b.dat", 5);

    // Stopped on the last file: a.dat is the old one again, b.dat gone.
    int calls = 0;
    CHECK(runImport(plan, game, [&](uint64_t done, uint64_t total) { return ++calls < 2 || done < total; }));
    CHECK(read(game / "a.dat") == "old a");
    CHECK(!std::filesystem::exists(game / "sub/b.dat"));
    size_t left = 0;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(game))
        left += entry.is_regular_file() ? 1 : 0;
    CHECK(left == 1);

    // A file that can't be read halfway through undoes the first.
    ImportPlan broken = plan;
    broken.files[1].from = source / "missing.dat";
    CHECK(runImport(broken, game, nullptr));
    CHECK(read(game / "a.dat") == "old a");

    // Whole: patched, with nothing set aside left over.
    CHECK(!runImport(plan, game, nullptr));
    CHECK(read(game / "a.dat") == "new a" && read(game / "sub/b.dat") == "new b");
    for (const auto &entry : std::filesystem::directory_iterator(game))
        CHECK(entry.path().filename().string().rfind(".reluva-", 0) != 0);

    // Names that would reach outside the game's folder.
    for (const char *name : {"../escape.dat", "sub/../../escape.dat", "/escape.dat"}) {
        ImportPlan bad;
        bad.files.emplace_back(source / "a.dat", name, 5);
        CHECK(runImport(bad, game, nullptr));
    }
    CHECK(!std::filesystem::exists(tmp / "escape.dat"));
}

static void testCue(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    // A data track of 3 sectors of 2048 bytes, then audio tracks of 2352:
    // track 2 with a 2-sector pregap (INDEX 00) before its 4 sectors, and
    // track 3 of 2 sectors. Track 4 is in a big-endian file of its own.
    std::vector<uint8_t> image(3 * 2048, 0xd1);
    image.insert(image.end(), 2 * 2352, 0);
    for (int i = 0; i < 4 * 2352; ++i)
        image.push_back(uint8_t(i));
    image.insert(image.end(), 2 * 2352, 0x33);
    test::writeFile(tmp / "Image.BIN", image);
    std::vector<uint8_t> motorola;
    for (int i = 0; i < 2352 / 2; ++i)
        motorola.insert(motorola.end(), {0x12, 0x34});
    test::writeFile(tmp / "b.bin", motorola);
    const std::string sheet = "REM a comment\r\n"
                              "FILE \"IMAGE.bin\" BINARY\r\n"
                              "  TRACK 01 MODE1/2048\r\n"
                              "    INDEX 01 00:00:00\r\n"
                              "  TRACK 02 AUDIO\r\n"
                              "    INDEX 00 00:00:03\r\n"
                              "    INDEX 01 00:00:05\r\n"
                              "  TRACK 03 AUDIO\r\n"
                              "    PREGAP 00:02:00\r\n"
                              "    INDEX 01 00:00:09\r\n"
                              "FILE b.bin MOTOROLA\r\n"
                              "  TRACK 04 AUDIO\r\n"
                              "    INDEX 01 00:00:00\r\n";
    std::vector<CueTrack> tracks;
    CHECK(!parseCueSheet(sheet, tmp, tracks));
    CHECK(tracks.size() == 4);
    if (tracks.size() == 4) {
        CHECK(tracks[0].number == 1 && !tracks[0].audio && tracks[0].offset == 0 && tracks[0].size == 3 * 2048);
        CHECK(tracks[1].audio && tracks[1].offset == 3 * 2048 + 2 * 2352 && tracks[1].size == 4 * 2352);
        CHECK(tracks[2].offset == 3 * 2048 + 6 * 2352 && tracks[2].size == 2 * 2352);
        CHECK(tracks[3].bigEndian && tracks[3].offset == 0 && tracks[3].size == 2352);
        CHECK(tracks[1].file.filename() == "Image.BIN");

        std::vector<uint8_t> wav;
        CHECK(!writeCueTrackWav(tracks[1], tmp / "track02.wav"));
        std::ifstream f(tmp / "track02.wav", std::ios::binary);
        wav.assign(std::istreambuf_iterator<char>(f), {});
        audio::Sound sound;
        CHECK(!audio::decodeWav(wav, sound) && sound.rate == 44100 && sound.channels == 2 &&
              sound.frames() == 4 * 2352 / 4);
        CHECK(wav.size() == 44 + 4 * 2352 && wav[44] == 0 && wav[45] == 1 && wav[44 + 300] == uint8_t(300));
        CHECK(!writeCueTrackWav(tracks[3], tmp / "track04.wav"));
        std::ifstream g(tmp / "track04.wav", std::ios::binary);
        wav.assign(std::istreambuf_iterator<char>(g), {});
        CHECK(wav.size() == 44 + 2352 && wav[44] == 0x34 && wav[45] == 0x12);
        CHECK(writeCueTrackWav(tracks[0], tmp / "track01.wav")); // data, not audio
    }
    CHECK(parseCueSheet("FILE missing.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:00\n", tmp, tracks));
    // A data track's image left out, as with a CD's files copied instead:
    // the audio tracks are still read.
    CHECK(!parseCueSheet("FILE data.bin BINARY\nTRACK 01 MODE1/2352\nINDEX 01 00:00:00\n"
                         "FILE b.bin BINARY\nTRACK 02 AUDIO\nINDEX 01 00:00:00\n",
                         tmp, tracks));
    CHECK(tracks.size() == 2 && tracks[0].size == 0 && tracks[1].audio && tracks[1].size == 2352);
    CHECK(parseCueSheet("FILE b.bin WAVE\nTRACK 01 AUDIO\nINDEX 01 00:00:00\n", tmp, tracks));
    CHECK(parseCueSheet("FILE b.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:75\n", tmp, tracks));
    std::filesystem::remove_all(tmp);
}

static void testCdImport(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    constexpr size_t kStride = 2352;
    constexpr size_t kDataSectors = 24;
    std::vector<uint8_t> image((kDataSectors + 1) * kStride, 0);
    const auto block = [&](size_t sector) { return image.data() + sector * kStride + 16; };
    const auto record = [](uint8_t *out, uint8_t length, uint32_t sector, uint32_t size, uint8_t flags,
                           std::string_view name) {
        out[0] = length;
        writeLE32(out + 2, sector);
        writeBE32(out + 6, sector);
        writeLE32(out + 10, size);
        writeBE32(out + 14, size);
        out[25] = flags;
        out[32] = uint8_t(name.size());
        std::copy(name.begin(), name.end(), out + 33);
    };
    auto *volume = block(16);
    volume[0] = 1;
    std::memcpy(volume + 1, "CD001", 5);
    writeLE16(volume + 128, 2048);
    auto *root = volume + 156;
    record(root, 34, 20, 2048, 2, std::string_view("\0", 1));
    // The Ultimate Yahtzee volume descriptor puts XA metadata in the root record.
    root[25] = 'U';
    root[26] = 'X';
    root[27] = 'A';
    record(block(20), 42, 21, 2050, 0, "CD.EXE;1");
    std::fill_n(block(21), 2048, 'a');
    std::fill_n(block(22), 2, 'b');
    std::fill_n(image.data() + kDataSectors * kStride, kStride, uint8_t(0x42));
    const auto bin = tmp / "test.bin";
    test::writeFile(bin, image);

    const auto cue = tmp / "test.cue";
    test::writeFile(cue, test::toBytes("FILE test.bin BINARY\nTRACK 01 MODE1/2352\nINDEX 01 00:00:00\n"
                                       "TRACK 02 AUDIO\nINDEX 01 00:00:24\n"));
    std::vector<CueTrack> tracks;
    CHECK(!readCueSheet(cue, tracks));
    if (tracks.size() != 2)
        return;
    IsoImage disc;
    CHECK(!disc.openFile(cue) && disc.files().size() == 1);
    const IsoFile *file = disc.find("CD.EXE");
    CHECK(file && file->size == 2050);
    if (!file)
        return;
    ImportPlan plan;
    ImportPlan::File dataFile{bin, "CD.EXE", file->size};
    dataFile.disc = disc.track();
    dataFile.discSector = file->sector;
    plan.files.push_back(std::move(dataFile));
    ImportPlan::File audioFile{bin, "track02.wav", 44 + kStride};
    audioFile.audioTrack = tracks[1];
    plan.files.push_back(std::move(audioFile));
    const auto dest = tmp / "import";
    // Cancelled in the audio track: the data file written before it is
    // taken back too, as for any import that doesn't finish.
    CHECK(runImport(plan, dest, [](uint64_t done, uint64_t) { return done <= 2050; }));
    CHECK(!std::filesystem::exists(dest / "CD.EXE"));
    CHECK(!std::filesystem::exists(dest / "track02.wav") && !std::filesystem::exists(dest / "track02.wav.part"));

    CHECK(!runImport(plan, tmp / "retry", {}));
    std::vector<uint8_t> bytes;
    auto data = std::vector<uint8_t>(2050, 'a');
    data[2048] = data[2049] = 'b';
    CHECK(readFile(tmp / "retry/CD.EXE", bytes) && bytes == data);
    CHECK(readFile(tmp / "retry/track02.wav", bytes) && bytes.size() == 44 + kStride && bytes.back() == 0x42);
    std::filesystem::remove_all(tmp);
}

static void testMd4() {
    // RFC 1320's test values.
    auto hex = [](const std::string &text) {
        const auto d = md4(text.data(), text.size());
        std::string out;
        char buf[3];
        for (uint8_t b : d) {
            std::snprintf(buf, sizeof buf, "%02x", b);
            out += buf;
        }
        return out;
    };
    CHECK(hex("") == "31d6cfe0d16ae931b73c59d7e0c089c0");
    CHECK(hex("abc") == "a448017aaf21d8525fc10ae87aa6729d");
    CHECK(hex("message digest") == "d9130a8164549fe818874806e1c7014b");
    CHECK(hex("12345678901234567890123456789012345678901234567890123456789012345678901234567890") ==
          "e33b4ddc9c38f2199c3e7b164fcc0536");
}

static void testNet() {
    net::Address a;
    CHECK(net::parseAddress("192.168.1.20:27961", 27960, a) && a.ip == 0xc0a80114u && a.port == 27961);
    CHECK(net::parseAddress("10.0.0.1", 27960, a) && a.port == 27960 && a.isLan());
    CHECK(a.toString() == "10.0.0.1:27960");
    CHECK(!net::parseAddress("256.0.0.1", 1, a) && !net::parseAddress("1.2.3", 1, a) &&
          !net::parseAddress("example.com", 1, a));
    const net::Address google{0x08080808u, 1};
    CHECK(!google.isLan());

    // Two sockets in memory: one to the other, and a broadcast.
    auto network = net::LoopbackNetwork::create();
    auto server = network->open(27960);
    auto other = network->open(27961);
    auto client = network->open(0);
    CHECK(server && client && other && client->port() == 27962 && !network->open(27960));
    CHECK(client->send({0x7f000001u, 27960}, {1, 2, 3}));
    net::Address from;
    std::vector<uint8_t> data;
    CHECK(server->receive(from, data) && data == std::vector<uint8_t>({1, 2, 3}) && from.port == 27962);
    CHECK(!server->receive(from, data));
    client->send(net::Address::broadcast(27960), {4});
    CHECK(server->receive(from, data) && data.size() == 1 && !other->receive(from, data));
}

static void testImage() {
    // 2x2 uncompressed 24-bit TGA, stored bottom row first (descriptor 0).
    std::vector<uint8_t> tga = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 24, 0};
    for (uint8_t v : {0, 0, 255, 0, 255, 0,      // bottom: red, green (stored B, G, R)
                      255, 0, 0, 255, 255, 255}) // top: blue, white
        tga.push_back(v);
    image::Image img;
    CHECK(!image::decode(tga, img));
    CHECK(img.w == 2 && img.h == 2);
    auto is = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        const uint8_t *p = img.pixel(x, y);
        return p[0] == r && p[1] == g && p[2] == b && p[3] == a;
    };
    CHECK(is(0, 0, 0, 0, 255, 255) && is(1, 0, 255, 255, 255, 255));
    CHECK(is(0, 1, 255, 0, 0, 255) && is(1, 1, 0, 255, 0, 255));

    // 3x1 RLE 32-bit TGA, top row first (descriptor 0x28): a run of 3.
    const std::vector<uint8_t> rle = {0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 1, 0, 32, 0x28, 0x82, 10, 20, 30, 128};
    CHECK(!image::decode(rle, img));
    CHECK(img.w == 3 && img.h == 1 && is(0, 0, 30, 20, 10, 128) && is(2, 0, 30, 20, 10, 128));
    CHECK(image::decode({1, 2, 3}, img));

    // Encoding a TGA and reading it back (alpha dropped).
    image::Image two;
    two.w = 2;
    two.h = 2;
    two.rgba = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    image::Image back;
    CHECK(!image::decode(image::encodeTga(two), back));
    CHECK(back.w == 2 && back.h == 2 &&
          back.rgba == std::vector<uint8_t>({1, 2, 3, 255, 5, 6, 7, 255, 9, 10, 11, 255, 13, 14, 15, 255}));
    // And with alpha kept.
    CHECK(!image::decode(image::encodeTga(two, true), back));
    CHECK(back.w == 2 && back.h == 2 && back.rgba == two.rgba);

    // Blending half-transparent red over black.
    Surface s;
    s.create(2, 1, PixelFormat::kRGBA32);
    img.w = 1;
    img.h = 1;
    img.rgba = {255, 0, 0, 128};
    image::blit(s, img, 1, 0);
    image::blit(s, img, 5, 5); // clipped away
    CHECK(s.row(0)[0] == 0 && s.row(0)[4] == 128 && s.row(0)[7] == 255);
    // And opaque red, half see-through, over black.
    s.create(1, 1, PixelFormat::kRGBA32);
    img.rgba = {255, 0, 0, 255};
    image::blit(s, img, 0, 0, 128);
    CHECK(s.row(0)[0] == 128 && s.row(0)[1] == 0);

    // PNG written (stored, uncompressed) and read back the same, alpha kept;
    // more than one deflate block.
    image::Image png;
    png.w = 200;
    png.h = 90;
    for (int y = 0; y < png.h; ++y)
        for (int x = 0; x < png.w; ++x)
            png.rgba.insert(png.rgba.end(), {uint8_t(x), uint8_t(y), uint8_t(x ^ y), uint8_t(x * 3 + y)});
    image::Image pngBack;
    CHECK(!image::decode(image::encodePng(png), pngBack) && pngBack.w == 200 && pngBack.h == 90 &&
          pngBack.rgba == png.rgba);
}

static void testGfxMath() {
    using namespace reluva::gfx;
    auto approx = [](float a, float b) { return std::fabs(a - b) < 1e-4f; };
    auto same = [&](const Vec3 &a, const Vec3 &b) {
        return approx(a[0], b[0]) && approx(a[1], b[1]) && approx(a[2], b[2]);
    };
    // Depth runs 0 at the near plane to 1 at the far one; +Y stays up.
    const Mat4 proj = perspective(3.14159265f / 2, 1, 4, 100);
    CHECK(same(transformPoint(proj, {0, 0, -4}), {0, 0, 0}));
    CHECK(same(transformPoint(proj, {0, 0, -100}), {0, 0, 1}));
    CHECK(same(transformPoint(proj, {4, 4, -4}), {1, 1, 0}));
    // Looking along +X from (10, 0, 0) with Z up: +X is ahead (-Z in view
    // space), +Y is to the left, +Z up.
    const Mat4 view = lookAlong({10, 0, 0}, {1, 0, 0}, {0, 0, 1});
    CHECK(same(transformPoint(view, {15, 0, 0}), {0, 0, -5}));
    CHECK(same(transformPoint(view, {10, 2, 0}), {-2, 0, 0}));
    CHECK(same(transformPoint(view, {10, 0, 3}), {0, 3, 0}));
    CHECK(multiply(identity(), view) == view && multiply(view, identity()) == view);
    const Mat4 both = multiply(proj, view);
    CHECK(same(transformPoint(both, {14, 0, 0}), transformPoint(proj, transformPoint(view, {14, 0, 0}))));
}

// Runs `code` (hand-encoded, ending in RET) as a function of no arguments.
static uint32_t runX86(x86::Cpu &cpu, std::vector<uint8_t> code, bool *ok = nullptr) {
    const uint32_t at = 0x2000;
    std::copy(code.begin(), code.end(), cpu.memory().begin() + at);
    uint32_t result = 0;
    const Error e = cpu.call(at, {}, result);
    if (ok)
        *ok = !e;
    else if (e)
        std::fprintf(stderr, "x86: %s\n", e.message.c_str());
    return result;
}

static void testX86Instructions() {
    x86::Cpu cpu(16u << 20);
    cpu.setStack(0x100000);
    // mov eax, 5; add eax, 0xfffffffb; setz al; movzx eax, al; ret
    CHECK(runX86(cpu, {0xb8, 5, 0, 0, 0, 0x83, 0xc0, 0xfb, 0x0f, 0x94, 0xc0, 0x0f, 0xb6, 0xc0, 0xc3}) == 1);
    // mov ecx, 10; xor eax, eax; loop: add eax, ecx; dec ecx; jnz loop; ret  (55)
    CHECK(runX86(cpu, {0xb9, 10, 0, 0, 0, 0x31, 0xc0, 0x01, 0xc8, 0x49, 0x75, 0xfb, 0xc3}) == 55);
    // mov eax, -7; cdq; mov ecx, 2; idiv ecx; imul eax, edx, 100; ret  (edx = -1, eax = -100)
    CHECK(runX86(cpu, {0xb8, 0xf9, 0xff, 0xff, 0xff, 0x99, 0xb9, 2, 0, 0, 0, 0xf7, 0xf9, 0x6b, 0xc2, 100, 0xc3}) ==
          uint32_t(-100));
    // mov eax, 0x80000000; sar eax, 31; shr eax, 28; ret  (0xf)
    CHECK(runX86(cpu, {0xb8, 0, 0, 0, 0x80, 0xc1, 0xf8, 31, 0xc1, 0xe8, 28, 0xc3}) == 0xf);
    // mov eax, 0x12345678; bswap eax; ret
    CHECK(runX86(cpu, {0xb8, 0x78, 0x56, 0x34, 0x12, 0x0f, 0xc8, 0xc3}) == 0x78563412);
    // rep stosb then repe cmpsb: mov edi, 0x3000; mov ecx, 8; mov al, 0x41; rep stosb;
    // mov esi, 0x3000; mov edi, 0x3004; mov ecx, 4; repe cmpsb; mov eax, ecx; ret  (0: all equal)
    CHECK(runX86(cpu, {0xbf, 0, 0x30, 0, 0,    0xb9, 8, 0,    0, 0, 0xb0, 0x41, 0xf3, 0xaa, 0xbe, 0,    0x30,
                       0,    0, 0xbf, 4, 0x30, 0,    0, 0xb9, 4, 0, 0,    0,    0xf3, 0xa6, 0x89, 0xc8, 0xc3}) == 0);
    CHECK(cpu.read32(0x3000) == 0x41414141);
    // x87: fld1; fld1; faddp; fsqrt; fstp dword [0x3000]; mov eax, [0x3000]; ret  (sqrt 2 as a float)
    runX86(cpu, {0xd9, 0xe8, 0xd9, 0xe8, 0xde, 0xc1, 0xd9, 0xfa, 0xd9, 0x1d, 0, 0x30, 0, 0, 0xa1, 0, 0x30, 0, 0, 0xc3});
    float f;
    const uint32_t bitsOfF = cpu.read32(0x3000);
    std::memcpy(&f, &bitsOfF, 4);
    CHECK(f == std::sqrt(2.0f));
    // fs: mov eax, fs:[4]; ret
    cpu.fsBase = 0x4000;
    cpu.write32(0x4004, 0xabcd);
    CHECK(runX86(cpu, {0x64, 0xa1, 4, 0, 0, 0, 0xc3}) == 0xabcd);
    // Faults: a null read, and division by zero, fail the call.
    bool ok = true;
    runX86(cpu, {0xa1, 0, 0, 0, 0, 0xc3}, &ok);
    CHECK(!ok);
    runX86(cpu, {0x31, 0xc9, 0xf7, 0xf1, 0xc3}, &ok);
    CHECK(!ok);
    // A native function, stdcall with one argument: push 20; call [native]; ret
    const uint32_t native = cpu.addNative("double", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = c.arg(0) * 2;
        return 4u;
    });
    cpu.write32(0x3100, native);
    CHECK(runX86(cpu, {0x6a, 20, 0xff, 0x15, 0, 0x31, 0, 0, 0xc3}) == 40);
}

static void testX86Dll() {
    x86::Cpu cpu(64u << 20);
    x86::Win32Process process(cpu);
    const x86::Win32Process::Module *m = nullptr;
    const std::vector<uint8_t> file(std::begin(kX86TestDll), std::end(kX86TestDll));
    CHECK(!process.load("testdll.dll", file, m));
    if (!m)
        return;
    CHECK(process.missingImports().empty());
    CHECK(!process.attach(*m));
    uint32_t r = 0;
    CHECK(!cpu.call(m->exportAddress("testdll_attached"), {}, r) && r == 0x0a280105);
    unsigned heapSum = 0;
    for (unsigned i = 0; i < 100; ++i)
        heapSum += uint8_t(i * 7);
    CHECK(!cpu.call(m->exportAddress("testdll_heap"), {100}, r) && r == heapSum);
    const uint32_t run = m->exportAddress("testdll_run");
    CHECK(run != 0);
    const int inputs = int(sizeof kX86TestInputs / sizeof kX86TestInputs[0]);
    for (int t = 0; t < int(sizeof kX86TestExpected / sizeof kX86TestExpected[0]); ++t)
        for (int i = 0; i < inputs; ++i) {
            const Error e = cpu.call(run, {uint32_t(t), kX86TestInputs[i][0], kX86TestInputs[i][1]}, r);
            if (e || r != kX86TestExpected[t][i]) {
                std::fprintf(stderr, "x86 test %d, input %d: %s (0x%08x, expected 0x%08x)\n", t, i,
                             e ? e.message.c_str() : "wrong result", r, kX86TestExpected[t][i]);
                ++test::failures();
            }
        }
    // Loaded again it goes elsewhere, relocated: its table of function
    // pointers (test 13) must still work.
    const x86::Win32Process::Module *again = nullptr;
    CHECK(!process.load("testdll2.dll", file, again));
    if (again) {
        CHECK(again->base != m->base);
        for (int i = 0; i < inputs; ++i)
            CHECK(!cpu.call(again->exportAddress("testdll_run"), {13, kX86TestInputs[i][0], kX86TestInputs[i][1]}, r) &&
                  r == kX86TestExpected[13][i]);
    }

    // Asking for the program's place (0x400000) before the program is
    // loaded, it's put elsewhere. (Its header is changed, not its code, so
    // it's only placed here, not run.)
    std::vector<uint8_t> atProgram = file;
    const uint32_t peHeader = uint32_t(atProgram[0x3c]) | uint32_t(atProgram[0x3d]) << 8;
    writeLE32(&atProgram[peHeader + 0x34], 0x400000);
    x86::Cpu cpu2(64u << 20);
    x86::Win32Process withProgram(cpu2, "game.exe", true);
    const x86::Win32Process::Module *moved = nullptr;
    CHECK(!withProgram.load("early.dll", atProgram, moved));
    CHECK(moved && (moved->base + moved->size <= 0x400000 || moved->base >= 0x1000000));

    // Told the program's real place (LEGO Alpha Team's: 60 KB at 0x400000),
    // a DLL that asks for somewhere past it keeps its place, as NiDirect3d.dll
    // does at 0x6f0000 on Windows; one asking for the program's is moved.
    std::vector<uint8_t> pastProgram = file;
    writeLE32(&pastProgram[peHeader + 0x34], 0x6f0000);
    x86::Cpu cpu3(64u << 20);
    x86::Win32Process small(cpu3, "game.exe", true);
    small.setProgramArea(0x400000, 0xf000);
    const x86::Win32Process::Module *kept = nullptr;
    CHECK(!small.load("past.dll", pastProgram, kept));
    CHECK(kept && kept->base == 0x6f0000);
    const x86::Win32Process::Module *movedAgain = nullptr;
    CHECK(!small.load("early.dll", atProgram, movedAgain));
    CHECK(movedAgain && (movedAgain->base + movedAgain->size <= 0x400000 || movedAgain->base >= 0x40f000));
}

static void testStreams(const std::filesystem::path &tmp) {
    MemoryReadStream s(std::vector<uint8_t>{0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 'h', 'i', 0, 9});
    CHECK(s.readUint16LE() == 0x1234);
    CHECK(s.readUint32LE() == 0x12345678u);
    CHECK(s.readCString() == "hi");
    CHECK(s.readByte() == 9);
    CHECK(!s.eos() && !s.err());
    s.readByte();
    CHECK(s.eos() && s.err());
    CHECK(s.seek(2) && s.readAll().size() == 8);
    // A part of a shared buffer.
    auto buffer = std::make_shared<const std::vector<uint8_t>>(std::vector<uint8_t>{1, 2, 3, 4, 5});
    MemoryReadStream part(buffer, 3, 10);
    CHECK(part.size() == 2 && part.readByte() == 4 && part.seek(-1, SEEK_END) && part.readByte() == 5);

    MemoryWriteStream w;
    w.writeUint16LE(0x0102);
    w.writeUint32LE(0x03040506);
    w.writeFixedString("abc", 5);
    w.writeFixedString("toolong", 2);
    CHECK(w.size() == 13 && w.data()[0] == 2 && w.data()[2] == 6 && w.data()[6] == 'a' && w.data()[9] == 0 &&
          w.data()[11] == 't' && w.data()[12] == 'o');
    std::filesystem::create_directories(tmp);
    std::vector<uint8_t> back;
    CHECK(writeFile(tmp / "out.bin", w.data()) && readFile(tmp / "out.bin", back) && back == w.data());
    CHECK(!readFile(tmp / "missing.bin", back));

    // Big-endian and signed values, fixed-length strings, lines.
    MemoryReadStream b(std::vector<uint8_t>{0x12, 0x34, 0x12, 0x34, 0x56, 0x78, 0xFE, 0xFF, 0xFF,
                                            0xFF, 'a',  'b',  0,    'z',  'o',  'n',  'e',  '\r',
                                            '\n', 't',  'w',  'o',  '\r', '3',  '\n', '4'});
    CHECK(b.readUint16BE() == 0x1234 && b.readUint32BE() == 0x12345678u && b.readSint32LE() == -2);
    CHECK(b.readFixedString(4) == "ab");
    CHECK(b.readLine() == "one" && b.readLine() == "two" && b.readLine() == "3" && b.readLine() == "4" && b.eos());
    CHECK(b.readLine().empty());
    MemoryWriteStream wbe;
    wbe.writeUint32BE(0x01020304);
    wbe.writeUint16BE(0x0506);
    wbe.writeString("ok");
    CHECK((wbe.data() == std::vector<uint8_t>{1, 2, 3, 4, 5, 6, 'o', 'k'}));
    MemoryReadStream shortBE(std::vector<uint8_t>{1});
    CHECK(shortBE.readUint32BE() == 0x01000000u && shortBE.err());
}

static void testTextHelpers() {
    CHECK(text::toUpper("Cc.All") == "CC.ALL" && text::equalsIgnoreCase("Cc.All", "CC.ALL") &&
          !text::equalsIgnoreCase("CC.AL", "CC.ALL"));
    CHECK((text::split("a,b,,c", ',') == std::vector<std::string>{"a", "b", "", "c"}));
    CHECK(text::trim("  x y \t\n") == "x y" && text::trim("   ").empty());
    // A translation's own order of what's put in, a missing one as nothing, any other % kept.
    CHECK(text::withArgs("%2 of %1", {"a", "b"}) == "b of a" && text::withArgs("%1%3", {"x"}) == "x");
    CHECK(text::withArgs("100% %d %1", {"y"}) == "100% %d y" && text::withArgs("%", {}) == "%");
    CHECK(text::format("%d-%s-%04x", 7, "z", 0xbeef) == "7-z-beef");
    CHECK(fs::normalizeDosPath("ds9\\art\\b\\r\\brdg0000.cmp") == "DS9/ART/B/R/BRDG0000.CMP");
    CHECK(fs::normalizeDosPath("/SOUND//tick.raw/") == "SOUND/TICK.RAW");
    CHECK(fs::normalizeDosPath("DEEP.EXE;1") == "DEEP.EXE");
    CHECK(text::toLower("Cc.ALL") == "cc.all" && text::hasSuffixIgnoreCase("COMMON.Dat", ".dat") &&
          !text::hasSuffixIgnoreCase("at", ".dat"));
    CHECK(text::matchGlob("MUSIC.1", "music.?") && !text::matchGlob("MUSIC.12", "MUSIC.?"));
    CHECK(text::matchGlob("view.ovr", "*.OVR") && text::matchGlob("a.b.c", "*.*.*") && text::matchGlob("", "*"));
    CHECK(!text::matchGlob("abc", "a*d") && text::matchGlob("abcbd", "a*b?") && !text::matchGlob("x", ""));
    // Bytes in a buffer, and the four-character codes they hold.
    const uint8_t bytes[8] = {'R', 'I', 'F', 'F', 0x10, 0x20, 0x30, 0x40};
    CHECK(readLE32(bytes) == tagLE('R', 'I', 'F', 'F') && readBE32(bytes) == tagBE('R', 'I', 'F', 'F'));
    CHECK(readLE64(bytes) == (uint64_t(0x40302010) << 32 | tagLE('R', 'I', 'F', 'F')));
    uint8_t out[4] = {};
    writeLE32(out, 0x04030201);
    writeLE16(out, 0x0605);
    CHECK(out[0] == 5 && out[1] == 6 && out[2] == 3 && out[3] == 4);
    // Rectangles.
    Rect r(0, 0, 10, 10);
    CHECK(r.contains(Point(9, 9)) && !r.contains(Point(10, 0)) && r.intersects(Rect(9, 9, 20, 20)) &&
          !r.intersects(Rect(10, 0, 20, 5)));
    r.clip(Rect(5, -5, 20, 8));
    CHECK(r == Rect(5, 0, 10, 8) && !r.isEmpty());
    r.translate(1, 2);
    CHECK(r == Rect(6, 2, 11, 10));
    r.clip(Rect(50, 50, 60, 60));
    CHECK(r == Rect() && r.isEmpty());
}

static void testDcl() {
    // The example from Mark Adler's blast.c: "AIAIAIAIAIAIA".
    const uint8_t packed[] = {0x00, 0x04, 0x82, 0x24, 0x25, 0x8f, 0x80, 0x7f};
    std::vector<uint8_t> out;
    CHECK(decompressDCL(packed, sizeof(packed), out));
    CHECK(std::string(out.begin(), out.end()) == "AIAIAIAIAIAIA");
    const uint8_t bad[] = {0x02, 0x09, 0xff};
    CHECK(!decompressDCL(bad, sizeof(bad), out));
}

static void testSetupFactory(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> first = test::toBytes("module oFirst is cBox");
    const std::vector<uint8_t> installer =
        test::makeSetupFactory({{"\\Scripts", "First.k", first}, {"", "Readme.txt", {7, 8, 9}}});
    std::vector<SetupFactoryFile> files;
    CHECK(!unpackSetupFactory(installer, files) && files.size() == 2);
    if (files.size() == 2) {
        CHECK(files[0].path == "Scripts/First.k" && files[0].data == first);
        CHECK(files[1].path == "Readme.txt" && files[1].data == std::vector<uint8_t>({7, 8, 9}));
        // As an import copies one.
        ImportPlan plan;
        plan.files.emplace_back(tmp / "Setup.exe", "Scripts/First.k", first.size());
        plan.files.back().contents = std::make_shared<const std::vector<uint8_t>>(files[0].data);
        CHECK(!runImport(plan, tmp / "out", nullptr));
        std::vector<uint8_t> copied;
        CHECK(readFile(tmp / "out/Scripts/First.k", copied) && copied == first);
    }
    std::vector<uint8_t> damaged = installer;
    damaged.back() ^= 1;
    CHECK(unpackSetupFactory(damaged, files));
    CHECK(unpackSetupFactory(std::vector<uint8_t>(installer.begin(), installer.end() - 1), files));
    CHECK(unpackSetupFactory(std::vector<uint8_t>(installer.begin(), installer.begin() + 0x80), files));
    CHECK(unpackSetupFactory(std::vector<uint8_t>(200), files) && unpackSetupFactory({}, files));
}

static void testDrawAndPalette() {
    Surface dst;
    Surface src;
    draw::create(dst, 4, 4);
    draw::create(src, 3, 3, 7);
    *draw::at(src, 1, 1) = 0;
    draw::blit(dst, src, 2, 2, 0);
    CHECK(*draw::at(dst, 2, 2) == 7 && *draw::at(dst, 3, 3) == 0 && *draw::at(dst, 1, 1) == 0);
    draw::blit(dst, src, -2, -2);
    CHECK(*draw::at(dst, 0, 0) == 7 && *draw::at(dst, 1, 0) == 0);
    draw::fill(dst, 1);
    draw::frameRect(dst, 0, 0, 4, 4, 9);
    CHECK(*draw::at(dst, 0, 0) == 9 && *draw::at(dst, 3, 2) == 9 && *draw::at(dst, 1, 1) == 1);
    draw::fillRect(dst, 2, 2, 10, 10, 5);
    CHECK(*draw::at(dst, 3, 3) == 5 && *draw::at(dst, 1, 3) == 9 && !draw::empty(dst) && draw::empty(Surface()));

    uint8_t vga[768] = {};
    vga[3] = 63;
    vga[4] = 32;
    Palette pal;
    pal.loadVga(vga);
    CHECK(pal.data()[3] == 255 && pal.data()[4] == 130 && pal.findBestColor(250, 0, 0) == 1);
    CHECK(pal.colors()[1].r == 255 && pal.colors()[1].g == 130 && pal.colors()[0].r == 0);
}

static void testAudioStreams() {
    using namespace reluva::audio;
    int16_t buf[5];
    RawStream u8(std::vector<uint8_t>{0x80, 0xff}, RawStream::Format::kU8, 22050);
    CHECK(u8.read(buf, 4) == 2 && buf[0] == 0 && buf[1] == 127 << 8 && u8.ended());
    RawStream s16(std::vector<uint8_t>{0x00, 0x80}, RawStream::Format::kS16LE, 22050);
    CHECK(s16.read(buf, 4) == 1 && buf[0] == -32768);
    RawStream be(std::vector<uint8_t>{0x12, 0x34}, RawStream::Format::kS16BE, 22050);
    CHECK(be.read(buf, 4) == 1 && buf[0] == 0x1234);
    RawStream s8(std::vector<uint8_t>{0xff}, RawStream::Format::kS8, 22050, false, 3);
    CHECK(s8.read(buf, 5) == 3 && buf[2] == -256 && s8.ended());
    RawStream forever(std::vector<uint8_t>{0x90}, RawStream::Format::kU8, 22050, false, 0);
    CHECK(forever.read(buf, 5) == 5 && !forever.ended());

    QueuingStream q(22050, false);
    q.queue({1, 2, 3});
    CHECK(q.queued() == 3 && q.read(buf, 5) == 5); // padded with silence until finished
    CHECK(buf[2] == 3 && buf[3] == 0);
    q.queue({4});
    q.finish();
    CHECK(!q.ended() && q.read(buf, 5) == 1 && buf[0] == 4 && q.ended());
    RawStream whole(std::vector<uint8_t>(5000, 0x80), RawStream::Format::kU8, 22050);
    CHECK(readAll(whole).size() == 5000);
}

static void testMixerStreams() {
    using namespace reluva::audio;
    std::vector<int16_t> out(2 * 64);
    Mixer m(22050);
    // A stream plays to its end, then frees its channel.
    const SoundHandle a =
        m.play(std::make_shared<RawStream>(std::vector<uint8_t>(100, 0xc0), RawStream::Format::kU8, 22050),
               SoundType::kEffects);
    CHECK(a != kNoSound && m.isPlaying(a));
    m.mix(out.data(), 64);
    CHECK(out[0] == 64 << 8 && out[0] == out[1] && m.position(a) == 64.0);
    m.mix(out.data(), 64);
    CHECK(!m.isPlaying(a) && out[2 * 63] == 0);
    // Type and master volumes, and twice as loud.
    m.setTypeVolume(SoundType::kSpeech, kMaxVolume / 2);
    m.play(std::make_shared<RawStream>(std::vector<uint8_t>(100, 0xc0), RawStream::Format::kU8, 22050),
           SoundType::kSpeech);
    m.mix(out.data(), 8);
    CHECK(out[0] == (64 << 8) / 2);
    m.stopAll();
    m.setMasterVolume(kMaxBoostVolume);
    m.play(std::make_shared<RawStream>(std::vector<uint8_t>(100, 0xa0), RawStream::Format::kU8, 22050),
           SoundType::kMusic);
    m.mix(out.data(), 8);
    CHECK(out[0] == (32 << 8) * 2 && m.masterVolume() == kMaxBoostVolume);
    m.stopAll();
    m.setMasterVolume(kMaxVolume);
    m.setTypeVolume(SoundType::kEffects, kMaxBoostVolume + 100);
    CHECK(m.typeVolume(SoundType::kEffects) == kMaxBoostVolume);
    // A decoded sound follows the master volume too.
    auto sound = std::make_shared<Sound>();
    sound->rate = 22050, sound->channels = 1, sound->samples = {1000, 1000};
    m.setMasterVolume(kMaxVolume / 2);
    m.play(std::shared_ptr<const Sound>(sound), SoundType::kMusic);
    m.mix(out.data(), 1);
    CHECK(out[0] == 500);
    m.stopAll();
    m.setMasterVolume(kMaxVolume);
    // A queue fed while it plays, kept by the engine too: half the rate,
    // so each sample is heard twice (interpolated).
    auto q = std::make_shared<QueuingStream>(11025, false);
    q->queue({0, 1000, 2000});
    const SoundHandle h = m.play(q, SoundType::kMusic);
    m.mix(out.data(), 4);
    CHECK(out[0] == 0 && out[2] == 500 && out[4] == 1000 && out[6] == 1500);
    q->finish();
    m.mix(out.data(), 8);
    CHECK(!m.isPlaying(h));
}

static void checkSmacker(const uint8_t *smk, size_t smkSize, const uint8_t *rgb, const uint8_t *pcm, size_t pcmSize,
                         bool stereo) {
    smacker::Decoder decoder;
    CHECK(decoder.load(std::make_unique<MemoryReadStream>(std::vector<uint8_t>(smk, smk + smkSize))));
    CHECK(decoder.width() == 32 && decoder.height() == 16 && decoder.frameCount() == 4);
    CHECK(decoder.frameMicros() == 100000u && decoder.hasAudio() && decoder.audioRate() == 22050);
    CHECK(decoder.audioStereo() == stereo);
    const size_t frameBytes = 32 * 16 * 3;
    int mismatched = 0;
    std::vector<int16_t> sound;
    for (int f = 0; f < 4; f++) {
        CHECK(decoder.decodeNextFrame());
        const Surface &s = decoder.surface();
        const uint8_t *pal = decoder.palette();
        for (int i = 0; i < 32 * 16; i++) {
            const uint8_t *c = pal + s.pixels[size_t(i)] * 3;
            const uint8_t *e = rgb + size_t(f) * frameBytes + size_t(i) * 3;
            if (c[0] != e[0] || c[1] != e[1] || c[2] != e[2])
                mismatched++;
        }
        std::vector<int16_t> a = decoder.takeAudio();
        sound.insert(sound.end(), a.begin(), a.end());
    }
    CHECK(!decoder.decodeNextFrame());
    CHECK(mismatched == 0);
    CHECK(sound.size() == pcmSize / 2);
    int soundMismatched = 0;
    for (size_t i = 0; i < sound.size() && i * 2 + 1 < pcmSize; i++)
        if (sound[i] != int16_t(pcm[i * 2] | (pcm[i * 2 + 1] << 8)))
            soundMismatched++;
    CHECK(soundMismatched == 0);
}

static void testSmacker() {
    // Compared with FFmpeg's decoding of the same files (smacker_videos.h).
    checkSmacker(kSmackerTest2, sizeof kSmackerTest2, kSmackerTest2Rgb, kSmackerTest2Pcm, sizeof kSmackerTest2Pcm,
                 false);
    checkSmacker(kSmackerTest4, sizeof kSmackerTest4, kSmackerTest4Rgb, kSmackerTest4Pcm, sizeof kSmackerTest4Pcm,
                 true);
    const std::vector<uint8_t> good(std::begin(kSmackerTest2), std::end(kSmackerTest2));
    test::eachDamaged(good, 300, [](const std::vector<uint8_t> &damaged) {
        smacker::Decoder d;
        for (int i = d.load(std::make_unique<MemoryReadStream>(damaged)) ? 0 : 8; i < 8; ++i)
            d.decodeNextFrame();
    });
    smacker::Decoder bad;
    CHECK(!bad.load(std::make_unique<MemoryReadStream>(std::vector<uint8_t>(200, 0x55))));
}

static void testX86Disassembler() {
    // Hand-checked against the Intel manuals' opcode maps; the text as
    // capstone writes it. Each at 0x10000.
    struct Case {
        std::vector<uint8_t> bytes;
        const char *text;
    };
    const Case cases[] = {
        {{0x55}, "push ebp"},
        {{0x89, 0xe5}, "mov ebp, esp"},
        {{0x83, 0xec, 0x10}, "sub esp, 0x10"},
        {{0x8b, 0x45, 0x08}, "mov eax, dword ptr [ebp + 8]"},
        {{0x89, 0x45, 0xf8}, "mov dword ptr [ebp - 8], eax"},
        {{0xe8, 0x00, 0x01, 0x00, 0x00}, "call 0x10105"},
        {{0x74, 0x05}, "je 0x10007"},
        {{0x0f, 0x85, 0x10, 0x00, 0x00, 0x00}, "jne 0x10016"},
        {{0xeb, 0xfe}, "jmp 0x10000"},
        {{0x8d, 0x04, 0x8d, 0x10, 0x00, 0x00, 0x00}, "lea eax, [ecx*4 + 0x10]"},
        {{0x8d, 0x44, 0x24, 0x04}, "lea eax, [esp + 4]"},
        {{0x8b, 0x04, 0x85, 0x00, 0x00, 0x05, 0x00}, "mov eax, dword ptr [eax*4 + 0x50000]"},
        {{0x8b, 0x4c, 0x9e, 0xfc}, "mov ecx, dword ptr [esi + ebx*4 - 4]"},
        {{0x0f, 0xb6, 0xc0}, "movzx eax, al"},
        {{0x0f, 0xbf, 0x46, 0x02}, "movsx eax, word ptr [esi + 2]"},
        {{0xd9, 0x45, 0xfc}, "fld dword ptr [ebp - 4]"},
        {{0xdd, 0x1d, 0x00, 0x00, 0x05, 0x00}, "fstp qword ptr [0x50000]"},
        {{0xdb, 0x2d, 0x00, 0x00, 0x05, 0x00}, "fld xword ptr [0x50000]"},
        {{0xde, 0xc9}, "fmulp st(1), st(0)"},
        {{0xd8, 0xc1}, "fadd st(0), st(1)"},
        {{0xdf, 0xe0}, "fnstsw ax"},
        {{0xd9, 0xe8}, "fld1"},
        {{0xd9, 0xc9}, "fxch st(1)"},
        {{0xf3, 0xa5}, "rep movsd dword ptr es:[edi], dword ptr [esi]"},
        {{0xf2, 0xae}, "repne scasb al, byte ptr es:[edi]"},
        {{0xaa}, "stosb byte ptr es:[edi], al"},
        {{0xc3}, "ret"},
        {{0xc2, 0x08, 0x00}, "ret 8"},
        {{0x6a, 0xff}, "push -1"},
        {{0x68, 0x00, 0x00, 0x05, 0x00}, "push 0x50000"},
        {{0x83, 0xe4, 0xf0}, "and esp, 0xfffffff0"},
        {{0x83, 0xc4, 0xf8}, "add esp, -8"},
        {{0xc7, 0x05, 0x10, 0x00, 0x05, 0x00, 0x01, 0x00, 0x00, 0x00}, "mov dword ptr [0x50010], 1"},
        {{0x66, 0x89, 0x03}, "mov word ptr [ebx], ax"},
        {{0x66, 0xc7, 0x45, 0xfe, 0x34, 0x12}, "mov word ptr [ebp - 2], 0x1234"},
        {{0xa1, 0x00, 0x00, 0x05, 0x00}, "mov eax, dword ptr [0x50000]"},
        {{0x64, 0x8b, 0x00}, "mov eax, dword ptr fs:[eax]"},
        {{0xff, 0x15, 0x00, 0x10, 0x05, 0x00}, "call dword ptr [0x51000]"},
        {{0xff, 0xe0}, "jmp eax"},
        {{0x0f, 0xaf, 0xc1}, "imul eax, ecx"},
        {{0x6b, 0xc0, 0x0c}, "imul eax, eax, 0xc"},
        {{0xc1, 0xe0, 0x04}, "shl eax, 4"},
        {{0xd1, 0xf8}, "sar eax, 1"},
        {{0x0f, 0xa4, 0xc2, 0x05}, "shld edx, eax, 5"},
        {{0x0f, 0xbc, 0xc8}, "bsf ecx, eax"},
        {{0x0f, 0x94, 0xc0}, "sete al"},
        {{0x0f, 0x44, 0xc1}, "cmove eax, ecx"},
        {{0x0f, 0xba, 0xe0, 0x03}, "bt eax, 3"},
        {{0xf0, 0x0f, 0xc1, 0x01}, "lock xadd dword ptr [ecx], eax"},
        {{0x3c, 0x20}, "cmp al, 0x20"},
        {{0xf7, 0xd8}, "neg eax"},
        {{0x99}, "cdq"},
        {{0x66, 0x98}, "cbw"},
        {{0x9b}, "wait"},
    };
    for (const Case &c : cases) {
        const x86::Instruction i = x86::disassemble(c.bytes.data(), c.bytes.size(), 0x10000);
        const std::string text = i.operands.empty() ? i.mnemonic : i.mnemonic + " " + i.operands;
        if (!i.valid || i.size != int(c.bytes.size()) || text != c.text) {
            std::printf("  disassembled \"%s\" (%d bytes), expected \"%s\" (%zu)\n", text.c_str(), i.size, c.text,
                        c.bytes.size());
            CHECK(false);
        }
    }
    // Direct jumps say where they go.
    const uint8_t call[] = {0xe8, 0xfb, 0xff, 0xff, 0xff};
    const x86::Instruction c = x86::disassemble(call, sizeof call, 0x10000);
    CHECK(c.hasTarget && c.target == 0x10000 && !x86::disassemble(cases[0].bytes.data(), 1, 0).hasTarget);
    // 16-bit code, with a prefix for what's 32-bit there; its jumps come round at 64 KB.
    const std::vector<Case> cases16 = {
        {{0x8b, 0x46, 0x08}, "mov ax, word ptr [bp + 8]"},
        {{0x66, 0x8b, 0x46, 0x08}, "mov eax, dword ptr [bp + 8]"},
        {{0x67, 0x8b, 0x04, 0x8b}, "mov ax, word ptr [ebx + ecx*4]"},
        {{0x9a, 0x34, 0x12, 0x07, 0x00}, "lcall 0x7:0x1234"},
        {{0xc8, 0x04, 0x00, 0x00}, "enter 4, 0"},
        {{0x99}, "cwd"},
        {{0xf3, 0xa5}, "rep movsw word ptr es:[di], word ptr [si]"},
        {{0xca, 0x04, 0x00}, "retf 4"},
        {{0xe8, 0xf0, 0xff}, "call 0x1fff3"},
        {{0x67, 0xe3, 0x02}, "jecxz 0x10005"},
    };
    for (const Case &k : cases16) {
        const x86::Instruction i = x86::disassemble(k.bytes.data(), k.bytes.size(), 0x10000, 16);
        const std::string text = i.operands.empty() ? i.mnemonic : i.mnemonic + " " + i.operands;
        if (!i.valid || i.size != int(k.bytes.size()) || text != k.text) {
            std::printf("  disassembled \"%s\" (%d bytes), expected \"%s\"\n", text.c_str(), i.size, k.text);
            CHECK(false);
        }
    }
    // Not instructions: one byte, to show as data; cut short too.
    const uint8_t bad[] = {0x0f, 0xff, 0x8f, 0xc8, 0xe8, 0x00};
    const x86::Instruction b0 = x86::disassemble(bad, 2, 0);
    const x86::Instruction b1 = x86::disassemble(bad + 2, 2, 0);
    const x86::Instruction b2 = x86::disassemble(bad + 4, 2, 0);
    CHECK(!b0.valid && b0.size == 1 && b0.mnemonic == "db" && b0.operands == "0xf");
    CHECK(!b1.valid && b1.size == 1 && !b2.valid && b2.size == 1);
}

static const reluva::test::Suite kHashesSuite("common.unit.hashes",
                                              {
                                                  {"md5", [](const std::filesystem::path &) { testMd5(); }},
                                                  {"md4", [](const std::filesystem::path &) { testMd4(); }},
                                                  {"sha1", [](const std::filesystem::path &) { testSha1(); }},
                                              });

// BMPs keeping their palette indices (image/bmp.h): 8-bit stored bottom
// up, RLE8, 4-bit, 24-bit, and a DIB without the file header.
static void testBmp() {
    using namespace reluva;
    using Bytes = std::vector<uint8_t>;
    auto le = [](Bytes &b, uint32_t v, int n) {
        for (int i = 0; i < n; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    // BITMAPINFOHEADER, a palette of `colors` (entry i: R i*10, G 1, B 2),
    // then `pixels`; with a BITMAPFILEHEADER first if `file`.
    auto make = [&](int w, int h, int bits, uint32_t compression, int colors, const Bytes &pixels, bool file) {
        Bytes info;
        le(info, 40, 4);
        le(info, uint32_t(w), 4);
        le(info, uint32_t(h), 4);
        le(info, 1, 2);
        le(info, uint32_t(bits), 2);
        le(info, compression, 4);
        le(info, uint32_t(pixels.size()), 4);
        le(info, 0, 4);
        le(info, 0, 4);
        le(info, uint32_t(colors), 4);
        le(info, 0, 4);
        for (int i = 0; i < colors; ++i)
            info.insert(info.end(), {2, 1, uint8_t(i * 10), 0});
        Bytes out;
        if (file) {
            out = {'B', 'M'};
            le(out, uint32_t(14 + info.size() + pixels.size()), 4);
            le(out, 0, 4);
            le(out, uint32_t(14 + info.size()), 4);
        }
        out.insert(out.end(), info.begin(), info.end());
        out.insert(out.end(), pixels.begin(), pixels.end());
        return out;
    };
    image::Bitmap bmp;
    // 3 x 2, 8-bit, bottom up: rows padded to 4 bytes, the last row first.
    CHECK(!image::decodeBmp(make(3, 2, 8, 0, 4, {3, 2, 1, 0, 0, 1, 2, 0}, true), bmp));
    CHECK(bmp.indexed() && bmp.surface.w == 3 && bmp.surface.h == 2 && bmp.paletteColors == 4);
    CHECK(bmp.surface.row(0)[0] == 0 && bmp.surface.row(0)[2] == 2 && bmp.surface.row(1)[0] == 3);
    CHECK(bmp.palette.data()[3 * 3] == 30 && bmp.palette.data()[3 * 3 + 1] == 1 && bmp.palette.data()[3 * 3 + 2] == 2);
    CHECK(bmp.palette.data()[4 * 3] == 0); // past the file's colours: black
    // RLE8 top down (negative height): a run, single pixels, end of line, a delta.
    const Bytes rle = {2, 7, 0, 3, 1, 2, 3, 0 /* padding */, 0, 0, 0, 2, 2, 0, 1, 9, 0, 1};
    CHECK(!image::decodeBmp(make(5, -2, 8, 1, 10, rle, true), bmp));
    CHECK(bmp.surface.row(0)[0] == 7 && bmp.surface.row(0)[1] == 7 && bmp.surface.row(0)[2] == 1 &&
          bmp.surface.row(0)[4] == 3 && bmp.surface.row(1)[0] == 0 && bmp.surface.row(1)[2] == 9);
    // 4-bit: two pixels a byte, the high nibble first.
    CHECK(!image::decodeBmp(make(3, 1, 4, 0, 16, {0x12, 0x30, 0, 0}, true), bmp));
    CHECK(bmp.surface.row(0)[0] == 1 && bmp.surface.row(0)[1] == 2 && bmp.surface.row(0)[2] == 3 &&
          bmp.paletteColors == 16);
    // RLE4: a run alternates between its two colours; single pixels are two
    // to a byte, padded to 16 bits.
    const Bytes rle4 = {5, 0x12, 0, 0, 0, 3, 0x34, 0x50, 2, 0x66, 0, 1};
    CHECK(!image::decodeBmp(make(5, 2, 4, 2, 16, rle4, true), bmp));
    CHECK(bmp.surface.row(1)[0] == 1 && bmp.surface.row(1)[1] == 2 && bmp.surface.row(1)[4] == 1);
    CHECK(bmp.surface.row(0)[0] == 3 && bmp.surface.row(0)[1] == 4 && bmp.surface.row(0)[2] == 5 &&
          bmp.surface.row(0)[4] == 6);
    // Single pixels cut short: those there are drawn.
    CHECK(!image::decodeBmp(make(5, 1, 4, 2, 16, {0, 5, 0x78}, true), bmp));
    CHECK(bmp.surface.row(0)[0] == 7 && bmp.surface.row(0)[1] == 8 && bmp.surface.row(0)[2] == 0);
    CHECK(image::decodeBmp(make(4, 1, 8, 2, 16, {0, 1}, true), bmp)); // RLE4 is of 4-bit pixels only
    // The 12-byte BITMAPCOREHEADER: 16-bit sizes, and 3 bytes a colour, always all of them.
    Bytes core;
    le(core, 12, 4);
    le(core, 2, 2);
    le(core, 1, 2);
    le(core, 1, 2);
    le(core, 1, 2);
    core.insert(core.end(), {1, 2, 3, 4, 5, 6});
    core.insert(core.end(), {0x40, 0, 0, 0});
    CHECK(!image::decodeDib(core.data(), core.size(), bmp) && bmp.paletteColors == 2);
    CHECK(bmp.surface.row(0)[0] == 0 && bmp.surface.row(0)[1] == 1);
    CHECK(bmp.palette.data()[0] == 3 && bmp.palette.data()[3] == 6 && bmp.palette.data()[5] == 4);
    CHECK(image::decodeDib(core.data(), 11, bmp));
    // A height that has no positive form.
    CHECK(image::decodeBmp(make(1, int(0x80000000u), 8, 0, 1, {0, 0, 0, 0}, true), bmp));
    // 24-bit: B, G, R as RGBA32.
    CHECK(!image::decodeBmp(make(1, 1, 24, 0, 0, {30, 20, 10, 0}, true), bmp));
    CHECK(!bmp.indexed() && bmp.surface.row(0)[0] == 10 && bmp.surface.row(0)[2] == 30 && bmp.surface.row(0)[3] == 255);
    // A DIB: the pixels right after the palette.
    const Bytes dib = make(2, 1, 8, 0, 2, {1, 0, 0, 0}, false);
    CHECK(!image::decodeDib(dib.data(), dib.size(), bmp) && bmp.surface.row(0)[0] == 1 && bmp.palette.data()[3] == 10);
    // Not BMPs, or cut short.
    CHECK(image::decodeBmp(Bytes{'X', 'Y'}, bmp) && bmp.surface.w == 0);
    Bytes cut = make(4, 4, 8, 0, 2, {1, 2, 3, 4}, true);
    CHECK(image::decodeBmp(cut, bmp));
    CHECK(image::decodeBmp(make(1, 1, 2, 0, 4, {0, 0, 0, 0}, true), bmp)); // 2 bits per pixel isn't a BMP depth
}

// The serializer writes what it reads: little-endian values of the size
// asked for, signed ones sign-extended, strings and vectors with their
// lengths; a short read fails.
static void testSerializer() {
    using namespace reluva;
    int32_t a = -2;
    uint16_t b = 0xBEEF;
    int16_t c = -300;
    bool d = true;
    double e = 1.5;
    std::string f = "Picard";
    std::vector<int> g = {1, -1, 70000};
    int64_t wide = -5;
    MemoryWriteStream out;
    {
        Serializer s(nullptr, &out);
        CHECK(s.isSaving() && !s.isLoading());
        s.syncAsSint32(a);
        s.syncAsUint16(b);
        s.syncAsSint16(c);
        s.syncAsBool(d);
        s.syncAsDouble(e);
        s.syncString(f);
        s.syncVector(g, [](Serializer &t, int &v) { t.syncAsInt(v, 3); });
        s.syncAsInt(wide, 2);
        s.syncCount(7);
        CHECK(!s.err());
    }
    const std::vector<uint8_t> expectStart = {0xFE, 0xFF, 0xFF, 0xFF, 0xEF, 0xBE, 0xD4, 0xFE, 1};
    CHECK(out.size() == 4 + 2 + 2 + 1 + 8 + 4 + 6 + 4 + 9 + 2 + 4);
    CHECK(std::equal(expectStart.begin(), expectStart.end(), out.data().begin()));
    // The vector's third element in three bytes: 70000 = 0x011170.
    CHECK(out.data()[4 + 2 + 2 + 1 + 8 + 4 + 6 + 4 + 6] == 0x70 &&
          out.data()[4 + 2 + 2 + 1 + 8 + 4 + 6 + 4 + 8] == 0x01);

    int32_t a2 = 0;
    uint16_t b2 = 0;
    int16_t c2 = 0;
    bool d2 = false;
    double e2 = 0;
    std::string f2;
    std::vector<int> g2;
    int64_t wide2 = 0;
    MemoryReadStream in(out.data());
    Serializer s(&in, nullptr);
    s.syncAsSint32(a2);
    s.syncAsUint16(b2);
    s.syncAsSint16(c2);
    s.syncAsBool(d2);
    s.syncAsDouble(e2);
    s.syncString(f2);
    s.syncVector(g2, [](Serializer &t, int &v) { t.syncAsInt(v, 3); });
    s.syncAsInt(wide2, 2);
    s.syncCount(7);
    CHECK(!s.err() && a2 == a && b2 == b && c2 == c && d2 && e2 == e && f2 == f && g2 == g && wide2 == -5);
    // Reading on past the end fails; so does a count that differs.
    uint32_t more = 0;
    s.syncAsUint32(more);
    CHECK(s.err());
    MemoryWriteStream counted;
    Serializer w(nullptr, &counted);
    w.syncCount(3);
    MemoryReadStream back(counted.data());
    Serializer r(&back, nullptr);
    r.syncCount(4);
    CHECK(r.err());
    // A vector's length is taken at its word only as far as its elements go.
    counted.writeUint32LE(0xFFFFFFFF);
    counted.writeUint32LE(5);
    MemoryReadStream cut(counted.data());
    Serializer endless(&cut, nullptr);
    endless.syncCount(3);
    endless.syncVector(g2, [](Serializer &t, int &v) { t.syncAsInt(v, 4); });
    CHECK(endless.err() && g2.size() == 2 && g2[0] == 5);
}

// A game's run log gets what's written while it's open, besides the main
// log; only the newest runs are kept, and nothing else in their folder is
// touched.
void testRunLogs(const std::filesystem::path &dir) {
    namespace fs = std::filesystem;
    const auto read = [](const fs::path &path) {
        std::ifstream in(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), {});
    };
    const auto runs = dir / "runs";
    {
        StderrLog log(dir / "main.log");
        std::fputs("before\n", stderr);
        CHECK(log.beginRun(runs / "one.log"));
        std::fputs("during\n", stderr);
        log.endRun();
        std::fputs("after\n", stderr);
    }
    const auto main = read(dir / "main.log");
    CHECK(main.find("before\nduring\nafter\n") != std::string::npos);
    CHECK(read(runs / "one.log") == "during\n");

    std::tm moment{};
    moment.tm_year = 126;
    moment.tm_mon = 11;
    moment.tm_mday = 13;
    moment.tm_hour = 20;
    moment.tm_min = 5;
    moment.tm_sec = 9;
    moment.tm_isdst = -1;
    const auto when = std::mktime(&moment);
    const auto first = runLogPath(runs, when);
    CHECK(first == runs / "2026-12-13_20-05-09.log");
    std::ofstream(first) << "1";
    const auto second = runLogPath(runs, when);
    CHECK(second == runs / "2026-12-13_20-05-09-2.log");
    std::ofstream(second) << "2";
    std::ofstream(runLogPath(runs, when + 60)) << "3";
    std::ofstream(runs / "notes.log") << "mine";
    auto listed = runLogs(runs);
    CHECK(listed.size() == 3 && listed[0].filename() == "2026-12-13_20-06-09.log" && listed[1] == second);
    pruneRunLogs(runs, 2);
    listed = runLogs(runs);
    CHECK(listed.size() == 2 && !fs::exists(first) && fs::exists(second));
    CHECK(fs::exists(runs / "notes.log") && fs::exists(runs / "one.log"));

    // The viewer's reading: whole when it fits, else the end from a line.
    std::ofstream(dir / "long.log", std::ios::binary) << "first line\nsecond\nthird\n";
    bool cut = true;
    CHECK(readLogTail(dir / "long.log", 100, &cut) == "first line\nsecond\nthird\n" && !cut);
    CHECK(readLogTail(dir / "long.log", 10, &cut) == "third\n" && cut);
    CHECK(readLogTail(dir / "missing.log", 10, &cut).empty() && !cut);
}

static const reluva::test::Suite kFilesSuite(
    "common.unit.files",
    {
        {"filesystem and detection", [](const std::filesystem::path &tmp) { testFsAndDetection(tmp / "fs"); }},
        {"import language choices", [](const std::filesystem::path &) { testImportLanguageChoices(); }},
        {"folder into an import", [](const std::filesystem::path &tmp) { testAddFolderToImport(tmp / "add"); }},
        {"config", [](const std::filesystem::path &tmp) { testConfig(tmp / "cfg"); }},
        {"search set", [](const std::filesystem::path &tmp) { testSearchSet(tmp / "search"); }},
        {"verify game files", [](const std::filesystem::path &tmp) { testVerify(tmp / "verify"); }},
        {"run logs", [](const std::filesystem::path &tmp) { testRunLogs(tmp / "logs"); }},
        {"streams", [](const std::filesystem::path &tmp) { testStreams(tmp / "streams"); }},
        {"serializer", [](const std::filesystem::path &) { testSerializer(); }},
        {"disc images", [](const std::filesystem::path &tmp) { testIso(tmp / "iso"); }},
        {"Joliet names", [](const std::filesystem::path &tmp) { testJoliet(tmp / "joliet"); }},
    });

static const reluva::test::Suite kArchivesSuite(
    "common.unit.archives",
    {
        {"zip", [](const std::filesystem::path &tmp) { testZip(tmp / "zip"); }},
        {"inflate and wise", [](const std::filesystem::path &tmp) { testInflateAndWise(tmp / "wise"); }},
        {"installshield", [](const std::filesystem::path &tmp) { testInstallShield(tmp / "is"); }},
        {"installshield setup", [](const std::filesystem::path &tmp) { testInstallShieldSetup(tmp / "iss"); }},
        {"InstallShield .Z", [](const std::filesystem::path &tmp) { testInstallShieldZ(tmp / "is-z"); }},
        {"dcl", [](const std::filesystem::path &) { testDcl(); }},
        {"bzip2 and lzma2", [](const std::filesystem::path &) { testBzip2AndLzma2(); }},
        {"setup factory", [](const std::filesystem::path &tmp) { testSetupFactory(tmp / "setup"); }},
        {"cd images", [](const std::filesystem::path &tmp) { testCue(tmp / "cue"); }},
        {"mixed-mode CD import", [](const std::filesystem::path &tmp) { testCdImport(tmp / "cd-import"); }},
        {"import undo", [](const std::filesystem::path &tmp) { testImportUndo(tmp / "undo"); }},
    });

static const reluva::test::Suite
    kTextSuite("common.unit.text",
               {
                   {"utf16", [](const std::filesystem::path &) { testUtf16(); }},
                   {"windows-1252", [](const std::filesystem::path &) { testWindows1252(); }},
                   {"code pages", [](const std::filesystem::path &) { testCodePages(); }},
                   {"other code pages", [](const std::filesystem::path &) { testOtherCodePages(); }},
                   {"typed letters", [](const std::filesystem::path &) { testTypedLetters(); }},
                   {"central european", [](const std::filesystem::path &) { testCentralEuropean(); }},
                   {"extended-a case", [](const std::filesystem::path &) { testExtendedACase(); }},
                   {"font", [](const std::filesystem::path &) { testFont(); }},
                   {"strings", [](const std::filesystem::path &) { testTextHelpers(); }},
               });

// A paused sound keeps its place and plays on from there; it still counts
// as playing, and can be stopped while paused.
static void testMixerPause() {
    using namespace reluva::audio;
    auto s = std::make_shared<Sound>();
    s->rate = 22050, s->channels = 1, s->samples = {1, 2, 3, 4};
    std::vector<int16_t> out(8);
    Mixer m(22050);
    const SoundHandle h = m.play(std::shared_ptr<const Sound>(s), SoundType::kEffects);
    m.mix(out.data(), 1);
    CHECK(out[0] == 1 && !m.isPaused(h));
    m.setPaused(h, true);
    m.mix(out.data(), 2);
    CHECK(out[0] == 0 && out[3] == 0 && m.isPlaying(h) && m.isPaused(h) && m.position(h) == 1.0);
    m.setPaused(h, false);
    m.mix(out.data(), 2);
    CHECK(out[0] == 2 && out[2] == 3 && !m.isPaused(h));
    m.setPaused(h, true);
    m.stop(h);
    CHECK(!m.isPlaying(h) && !m.isPaused(h));
    m.setPaused(kNoSound, true); // nothing to pause
    // Everything paused: silence, and the sound plays on afterwards.
    const SoundHandle g = m.play(std::shared_ptr<const Sound>(s), SoundType::kMusic);
    m.setAllPaused(true);
    m.mix(out.data(), 2);
    CHECK(out[0] == 0 && m.allPaused() && m.position(g) == 0.0);
    m.setAllPaused(false);
    m.mix(out.data(), 1);
    CHECK(out[0] == 1 && !m.allPaused());
}

static void testAiff() {
    using Bytes = std::vector<uint8_t>;
    using Writer = test::BigEndianWriter;
    const auto file = [](const char *form, const Bytes &format, const Bytes &sound) {
        const auto chunk = [](const char *name, const Bytes &contents) {
            return Writer().tag(name).u32(uint32_t(contents.size())).add(contents).data;
        };
        return chunk("FORM", Writer()
                                 .tag(form)
                                 .add(chunk("COMM", format))
                                 .add(chunk("SSND", Writer().u32(0).u32(0).add(sound).data))
                                 .data);
    };
    // 22050 as an 80-bit number: 0x5622 at 2 to the 14th.
    const auto format = [](int channels, uint32_t frames, int bits) {
        return Writer().u16(channels).u32(frames).u16(bits).u16(0x400d).u32(0xac440000).u32(0).data;
    };
    audio::Sound sound;
    CHECK(!audio::decodeSound(file("AIFF", format(2, 2, 16), Writer().u16(1).u16(-1).u16(300).u16(-300).data), sound));
    CHECK(sound.rate == 22050 && sound.channels == 2 && sound.samples == std::vector<int16_t>({1, -1, 300, -300}));
    CHECK(!audio::decodeAiff(file("AIFF", format(1, 2, 8), {1, 0xff}), sound));
    CHECK(sound.samples == std::vector<int16_t>({256, -256}));

    // A packet starting at 128, step index 0: code 7 adds 11, then nothing is added.
    Bytes packet(audio::kIma4PacketBytes);
    packet[1] = 0x80;
    packet[2] = 0x07;
    const Bytes compressed = Writer().add(format(1, 1, 16)).tag("ima4").u16(0).data;
    CHECK(!audio::decodeAiff(file("AIFC", compressed, packet), sound));
    CHECK(sound.frames() == audio::kIma4PacketSamples && sound.samples[0] == 128 + 11);
    // The next packet's header rounds where the first left off (139, step index 0) down to 128.
    Bytes second = packet;
    second[2] = 0;
    std::vector<int16_t> samples;
    packet.insert(packet.end(), second.begin(), second.end());
    audio::decodeIma4(packet.data(), packet.size(), 1, samples);
    CHECK(samples.size() == 128 && samples[64] == samples[63]);
    Bytes other = compressed;
    other[18] = 'x';
    CHECK(audio::decodeAiff(file("AIFC", other, packet), sound) && audio::decodeAiff(Bytes(50), sound));
}

static const reluva::test::Suite
    kAudioSuite("common.unit.audio",
                {
                    {"wav", [](const std::filesystem::path &) { testWav(); }},
                    {"ima without a header", [](const std::filesystem::path &) { testImaWithoutHeader(); }},
                    {"aiff", [](const std::filesystem::path &) { testAiff(); }},
                    {"mp3", [](const std::filesystem::path &) { testMp3(); }},
                    {"vorbis and flac", [](const std::filesystem::path &) { testVorbisAndFlac(); }},
                    {"vorbis damaged", [](const std::filesystem::path &) { testVorbisDamaged(); }},
                    {"vorbis cut and joined", [](const std::filesystem::path &) { testVorbisCutAndJoined(); }},
                    {"mixer", [](const std::filesystem::path &) { testMixer(); }},
                    {"streams", [](const std::filesystem::path &) { testAudioStreams(); }},
                    {"mixer streams", [](const std::filesystem::path &) { testMixerStreams(); }},
                    {"mixer pause", [](const std::filesystem::path &) { testMixerPause(); }},
                });

// Cursors (graphics/cursor.h): made from palette indices or a surface,
// scaled with their hotspot, and drawn by a backend that has to.
static void testCursors() {
    using namespace reluva;
    uint8_t palette[768] = {};
    palette[3] = 255, palette[4] = 0, palette[5] = 0; // 1: red
    palette[6] = 0, palette[7] = 0, palette[8] = 255; // 2: blue
    // 3 x 2, index 0 see-through, the hotspot at (1, 1); rows 4 bytes apart.
    const uint8_t pixels[8] = {0, 1, 2, 9, 1, 0, 1, 9};
    Cursor c = cursor::fromIndexed(pixels, 3, 2, 4, palette, 0, 1, 1);
    CHECK(c.w == 3 && c.h == 2 && c.hotX == 1 && c.hotY == 1 && !c.empty());
    CHECK(c.pixel(0, 0)[3] == 0 && c.pixel(1, 0)[0] == 255 && c.pixel(1, 0)[3] == 255);
    CHECK(c.pixel(2, 0)[2] == 255 && c.pixel(2, 0)[0] == 0 && c.pixel(1, 1)[3] == 0);
    CHECK(cursor::fromIndexed(nullptr, 3, 2, 4, palette, 0, 0, 0).empty() && Cursor{}.empty());

    // From a CLUT8 surface: the same.
    Surface s;
    s.create(3, 2, PixelFormat::kCLUT8);
    std::copy_n(pixels, 3, s.row(0));
    std::copy_n(pixels + 4, 3, s.row(1));
    Color colors[256] = {};
    colors[1] = {255, 0, 0};
    colors[2] = {0, 0, 255};
    CHECK(cursor::fromSurface(s, colors, 0, 1, 1) == c);
    // From RGBA32: as it is.
    Surface rgba;
    rgba.create(2, 1, PixelFormat::kRGBA32);
    rgba.row(0)[0] = 9, rgba.row(0)[3] = 128;
    const Cursor r = cursor::fromSurface(rgba, nullptr, -1, 0, 0);
    CHECK(r.w == 2 && r.pixel(0, 0)[0] == 9 && r.pixel(0, 0)[3] == 128 && r.pixel(1, 0)[3] == 0);

    // Twice the size, sharp: each pixel a 2 x 2 block, the hotspot with it.
    const Cursor big = cursor::scaled(c, 2);
    CHECK(big.w == 6 && big.h == 4 && big.hotX == 2 && big.hotY == 2);
    CHECK(big.pixel(2, 0)[0] == 255 && big.pixel(3, 1)[0] == 255 && big.pixel(0, 0)[3] == 0 &&
          big.pixel(5, 1)[2] == 255);
    CHECK(cursor::scaled(c, 1) == c);
    // Smoothed: a see-through neighbour fades the alpha, not the colour.
    const Cursor soft = cursor::scaled(c, 1.5f, true);
    CHECK(soft.w == 5 && soft.h == 3);
    bool faded = false;
    for (int y = 0; y < soft.h; ++y)
        for (int x = 0; x < soft.w; ++x) {
            const uint8_t *p = soft.pixel(x, y);
            if (p[3] > 0 && p[3] < 255 && p[1] == 0)
                faded = true;
        }
    CHECK(faded);

    // Drawn with the hotspot at (0, 0), so its top left is off the surface:
    // clipped, see-through pixels left as they were.
    Surface target;
    target.create(4, 4, PixelFormat::kRGBA32);
    for (auto &b : target.pixels)
        b = 50;
    cursor::draw(target, c, 0, 0);
    CHECK(target.row(0)[0] == 50 && target.row(0)[4] == 255 && target.row(0)[5] == 0 && target.row(0)[8] == 50);
    cursor::draw(target, c, 3, 3); // its red pixel at (3, 2), its blue at (4, 2): off the surface
    CHECK(target.row(2)[12] == 255 && target.row(2)[13] == 0);

    // The headless System keeps what it was given.
    HeadlessSystem sys;
    System &base = sys;
    base.setMouseCursor(&c);
    CHECK(sys.cursor() == c && sys.cursorChanges() == 1);
    base.setMouseCursorVisible(false);
    base.setMouseCursor(nullptr);
    CHECK(sys.cursor().empty() && !sys.cursorVisible() && sys.cursorChanges() == 2);
}

static void testTiff() {
    // Little-endian: two pixels across, two strips of one row.
    std::vector<uint8_t> file(200);
    const auto put16 = [&](size_t at, int v) { writeLE16(&file[at], uint16_t(v)); };
    writeLE32(file.data(), 0x002a4949);
    writeLE32(&file[4], 8);
    const std::vector<std::vector<uint32_t>> fields = {{256, 3, 1, 2}, {257, 3, 1, 2}, {258, 3, 3, 120},
                                                       {259, 3, 1, 1}, {262, 3, 1, 2}, {273, 4, 2, 130},
                                                       {277, 3, 1, 3}, {278, 3, 1, 1}};
    put16(8, int(fields.size()));
    for (size_t i = 0; i < fields.size(); ++i) {
        put16(10 + i * 12, int(fields[i][0]));
        put16(12 + i * 12, int(fields[i][1]));
        writeLE32(&file[14 + i * 12], fields[i][2]);
        writeLE32(&file[18 + i * 12], fields[i][3]);
    }
    for (size_t i = 0; i < 3; ++i)
        put16(120 + i * 2, 8);
    writeLE32(&file[130], 150);
    writeLE32(&file[134], 160);
    for (size_t i = 0; i < 6; ++i) {
        file[150 + i] = uint8_t(i);
        file[160 + i] = uint8_t(10 + i);
    }
    image::Image out;
    CHECK(!image::decode(file, out) && out.w == 2 && out.h == 2);
    CHECK(out.pixel(1, 0)[0] == 3 && out.pixel(1, 1)[2] == 15 && out.pixel(1, 1)[3] == 255);
    test::eachDamaged(file, 2000, [&](const std::vector<uint8_t> &damaged) { (void)image::decode(damaged, out); });
    writeLE32(&file[134], 198);
    CHECK(image::decode(file, out));
}

static const reluva::test::Suite
    kImageSuite("common.unit.image",
                {
                    {"image", [](const std::filesystem::path &) { testImage(); }},
                    {"3d math", [](const std::filesystem::path &) { testGfxMath(); }},
                    {"8-bit drawing and palettes", [](const std::filesystem::path &) { testDrawAndPalette(); }},
                    {"cursors", [](const std::filesystem::path &) { testCursors(); }},
                    {"bmp with its palette", [](const std::filesystem::path &) { testBmp(); }},
                    {"tiff", [](const std::filesystem::path &) { testTiff(); }},
                });

// Cinepak frames and an AVI holding them, built here: an 8 x 4 picture
// of two blocks, the first V1 (one 2x2 cell per quarter), the second V4.
namespace cinepak_test {
using Bytes = std::vector<uint8_t>;
void be(Bytes &b, uint32_t v, int n) {
    for (int i = n - 1; i >= 0; --i)
        b.push_back(uint8_t(v >> (8 * i)));
}
void le(Bytes &b, uint32_t v, int n) {
    for (int i = 0; i < n; ++i)
        b.push_back(uint8_t(v >> (8 * i)));
}
Bytes chunk(int id, const Bytes &body) {
    Bytes b{uint8_t(id)};
    be(b, uint32_t(body.size()) + 4, 3);
    b.insert(b.end(), body.begin(), body.end());
    return b;
}
// One strip holding `chunks`, in a frame of its own.
Bytes frame(const Bytes &chunks, bool intra) {
    Bytes strip{uint8_t(intra ? 0x10 : 0x11)};
    be(strip, 12 + uint32_t(chunks.size()), 3);
    be(strip, 0, 2); // y1
    be(strip, 0, 2); // x1
    be(strip, 4, 2); // y2
    be(strip, 8, 2); // x2
    strip.insert(strip.end(), chunks.begin(), chunks.end());
    Bytes f{0};
    be(f, 10 + uint32_t(strip.size()), 3);
    be(f, 8, 2);
    be(f, 4, 2);
    be(f, 1, 2);
    f.insert(f.end(), strip.begin(), strip.end());
    return f;
}
Bytes firstFrame() {
    const Bytes v1 = {10, 20, 30, 40, 0, 0, 100, 100, 100, 100, 10, uint8_t(-5)};
    const Bytes v4 = {200, 201, 202, 203, 0, 0};
    Bytes image;
    be(image, 0x40000000, 4); // block 0 V1, block 1 V4
    image.insert(image.end(), {0, 0, 0, 0, 0});
    Bytes chunks;
    for (const Bytes &c : {chunk(0x22, v1), chunk(0x20, v4), chunk(0x30, image)})
        chunks.insert(chunks.end(), c.begin(), c.end());
    return frame(chunks, true);
}
Bytes secondFrame() {
    Bytes image;
    be(image, 0x80000000, 4); // block 0 coded as V1 (entry 1), block 1 skipped
    image.push_back(1);
    return frame(chunk(0x31, image), false);
}
bool is(const reluva::Surface &s, int x, int y, int r, int g, int b) {
    const uint8_t *p = s.row(y) + x * 4;
    return p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
}
bool grey(const reluva::Surface &s, int x, int y, int v) {
    return is(s, x, y, v, v, v);
}
} // namespace cinepak_test

namespace flic_test {

using Bytes = std::vector<uint8_t>;

void put16(Bytes &b, uint16_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}

void put32(Bytes &b, uint32_t v) {
    put16(b, uint16_t(v));
    put16(b, uint16_t(v >> 16));
}

Bytes subchunk(uint16_t type, const Bytes &body) {
    Bytes b;
    put32(b, uint32_t(6 + body.size()));
    put16(b, type);
    b.insert(b.end(), body.begin(), body.end());
    return b;
}

Bytes frame(const std::vector<Bytes> &chunks) {
    Bytes body;
    for (const Bytes &c : chunks)
        body.insert(body.end(), c.begin(), c.end());
    Bytes b;
    put32(b, uint32_t(16 + body.size()));
    put16(b, reluva::flic::Decoder::kFrameType);
    put16(b, uint16_t(chunks.size()));
    b.resize(16, 0);
    b.insert(b.end(), body.begin(), body.end());
    return b;
}

// A 6 x 4 FLC of four frames, each using other chunks: 256-level colours
// and a run-length picture; word changes skipping a line and setting a
// line's last byte; byte changes and 64-level colours; black, then a copy.
Bytes buildFlc() {
    const Bytes colors = {1, 0, 0, 3, 10, 20, 30, 40, 50, 60, 70, 80, 90};
    const Bytes byteRun = {0, 6, 1, 0, 0xFD, 2, 3, 4, 3, 5, 0, 6, 0, 0, 6, 0};
    Bytes deltaFlc;
    put16(deltaFlc, 1);      // one line changed
    put16(deltaFlc, 0xFFFF); // skip a line
    put16(deltaFlc, 0x8077); // its last byte 0x77
    put16(deltaFlc, 2);      // two packets
    deltaFlc.insert(deltaFlc.end(), {0, 1, 0x11, 0x12, 0, 0xFF, 0x21, 0x22});
    Bytes deltaFli;
    put16(deltaFli, 2); // from line 2
    put16(deltaFli, 1); // one line
    deltaFli.insert(deltaFli.end(), {2, 1, 2, 5, 6, 1, 0xFE, 9});
    const Bytes colors64 = {1, 0, 3, 1, 63, 0, 32};
    Bytes raw(24);
    for (size_t i = 0; i < raw.size(); i++)
        raw[i] = uint8_t(100 + i);

    Bytes file(128, 0);
    const std::vector<Bytes> frames = {
        frame({subchunk(4, colors), subchunk(15, byteRun)}),
        frame({subchunk(7, deltaFlc)}),
        frame({subchunk(12, deltaFli), subchunk(11, colors64)}),
        frame({subchunk(13, {}), subchunk(16, raw)}),
    };
    for (const Bytes &f : frames)
        file.insert(file.end(), f.begin(), f.end());
    Bytes header;
    put32(header, uint32_t(file.size()));
    put16(header, reluva::flic::Decoder::kFlc);
    put16(header, uint16_t(frames.size()));
    put16(header, 6);
    put16(header, 4);
    put16(header, 8);
    put16(header, 3);
    put32(header, 70);
    std::copy(header.begin(), header.end(), file.begin());
    return file;
}

Bytes row(const reluva::Surface &s, int y) {
    return Bytes(s.row(y), s.row(y) + s.w);
}

} // namespace flic_test

static void testFlic() {
    using namespace flic_test;
    reluva::flic::Decoder flic;
    CHECK(flic.load(std::make_unique<reluva::MemoryReadStream>(buildFlc())));
    CHECK(flic.width() == 6 && flic.height() == 4 && flic.frameCount() == 4 && flic.frameMicros() == 70000);

    CHECK(flic.decodeNextFrame() && flic.paletteChanged());
    const reluva::Surface &s = flic.surface();
    CHECK(row(s, 0) == Bytes({1, 1, 1, 1, 1, 1}) && row(s, 1) == Bytes({2, 3, 4, 5, 5, 5}));
    CHECK(flic.palette()[0] == 10 && flic.palette()[5] == 60 && flic.palette()[8] == 90);

    // Line 0 skipped; line 1: a copied word, a repeated one, its last byte.
    CHECK(flic.decodeNextFrame() && !flic.paletteChanged());
    CHECK(row(s, 0) == Bytes({1, 1, 1, 1, 1, 1}) && row(s, 1) == Bytes({0x11, 0x12, 0x21, 0x22, 5, 0x77}));

    CHECK(flic.decodeNextFrame() && flic.paletteChanged());
    CHECK(row(s, 2) == Bytes({0, 5, 6, 0, 9, 9}));
    CHECK(flic.palette()[9] == 255 && flic.palette()[10] == 0 && flic.palette()[11] == 130);

    CHECK(flic.decodeNextFrame() && row(s, 3) == Bytes({118, 119, 120, 121, 122, 123}));
    CHECK(flic.endOfVideo() && !flic.decodeNextFrame());

    // Frames handed over one by one, as a game streaming them does.
    const Bytes file = buildFlc();
    reluva::flic::Decoder streamed;
    CHECK(streamed.loadHeader(file.data(), 128));
    CHECK(streamed.decodeFrame(file.data() + 128, file.size() - 128) && streamed.surface().row(1)[0] == 2);
    CHECK(!streamed.decodeFrame(file.data() + 130, 20)); // not a frame
    CHECK(!streamed.loadHeader(file.data() + 1, 128));

    reluva::test::eachDamaged(file, 1000, [](const Bytes &damaged) {
        reluva::flic::Decoder d;
        for (int i = d.load(std::make_unique<reluva::MemoryReadStream>(damaged)) ? 0 : 8; i < 8; ++i)
            d.decodeNextFrame();
    });
}

static void testCinepak() {
    using namespace cinepak_test;
    reluva::cinepak::Decoder decoder(8, 4);
    const Bytes f = firstFrame();
    CHECK(decoder.decode(f.data(), uint32_t(f.size())));
    const reluva::Surface &p = decoder.surface();
    CHECK(p.w == 8 && p.h == 4 && p.format == reluva::PixelFormat::kRGBA32);
    // V1: each luma sample covers 2 x 2 pixels.
    CHECK(grey(p, 0, 0, 10) && grey(p, 1, 1, 10) && grey(p, 2, 0, 20) && grey(p, 0, 2, 30) && grey(p, 3, 3, 40));
    // V4: four 2 x 2 cells, each pixel its own sample.
    CHECK(grey(p, 4, 0, 200) && grey(p, 5, 0, 201) && grey(p, 4, 1, 202) && grey(p, 5, 1, 203) && grey(p, 6, 0, 200));
    // An inter frame redraws the coded block only, from the kept codebook:
    // Y 100, U 10, V -5 is R 90, G 100, B 120.
    const Bytes g = secondFrame();
    CHECK(decoder.decode(g.data(), uint32_t(g.size())));
    CHECK(is(p, 0, 0, 90, 100, 120) && grey(p, 5, 0, 201));
    // A dropped frame keeps the picture; a stub isn't a frame.
    CHECK(decoder.decode(nullptr, 0) && is(p, 0, 0, 90, 100, 120));
    const uint8_t stub[4] = {};
    CHECK(!decoder.decode(stub, 4));
    reluva::test::eachDamaged(f, 2000,
                              [&](const Bytes &damaged) { decoder.decode(damaged.data(), uint32_t(damaged.size())); });
}

// Two frames in an AVI, with a PCM stereo soundtrack of two chunks. The
// picture is 8 x 4; `format` is strf's after its size, width and height.
static cinepak_test::Bytes testAviFile(const char *codec, const cinepak_test::Bytes &format,
                                       const cinepak_test::Bytes &video1, const cinepak_test::Bytes &video2) {
    using namespace cinepak_test;
    auto tag = [](Bytes &b, const char *t) { b.insert(b.end(), t, t + 4); };
    auto riff = [&](Bytes &b, const char *t, const Bytes &body) {
        tag(b, t);
        le(b, uint32_t(body.size()), 4);
        b.insert(b.end(), body.begin(), body.end());
        if (body.size() & 1)
            b.push_back(0);
    };
    auto list = [&](const char *type, const Bytes &body) {
        Bytes b;
        tag(b, type);
        b.insert(b.end(), body.begin(), body.end());
        return b;
    };
    Bytes avih;
    Bytes vstrh;
    Bytes vstrf;
    Bytes astrh;
    Bytes astrf;
    Bytes hdrl;
    Bytes vstrl;
    Bytes astrl;
    Bytes movi;
    Bytes avi;
    le(avih, 50000, 4);
    avih.resize(56);
    tag(vstrh, "vids");
    tag(vstrh, codec);
    vstrh.resize(56);
    le(vstrf, 40, 4);
    le(vstrf, 8, 4);
    le(vstrf, 4, 4);
    vstrf.insert(vstrf.end(), format.begin(), format.end());
    vstrf.resize(std::max<size_t>(vstrf.size(), 40));
    tag(astrh, "auds");
    astrh.resize(56);
    le(astrf, 1, 2);
    le(astrf, 2, 2);
    le(astrf, 22050, 4);
    le(astrf, 88200, 4);
    le(astrf, 4, 2);
    le(astrf, 16, 2);
    riff(vstrl, "strh", vstrh);
    riff(vstrl, "strf", vstrf);
    riff(astrl, "strh", astrh);
    riff(astrl, "strf", astrf);
    riff(hdrl, "avih", avih);
    riff(hdrl, "LIST", list("strl", vstrl));
    riff(hdrl, "LIST", list("strl", astrl));
    riff(movi, "00db", video1);
    riff(movi, "01wb", Bytes{1, 2, 3, 4});
    riff(movi, "00id", video2); // as Star Trek: Generations names its inter frames
    riff(movi, "01wb", Bytes{5, 6, 7, 8});
    riff(avi, "LIST", list("hdrl", hdrl));
    riff(avi, "LIST", list("movi", movi));
    Bytes file;
    riff(file, "RIFF", list("AVI ", avi));
    return file;
}

static cinepak_test::Bytes cinepakAvi() {
    using namespace cinepak_test;
    return testAviFile("cvid", {}, firstFrame(), secondFrame());
}

static void testAvi() {
    using namespace cinepak_test;
    const Bytes video2 = secondFrame();
    const Bytes file = cinepakAvi();
    reluva::avi::Decoder movie;
    CHECK(movie.load(std::make_unique<reluva::MemoryReadStream>(file)));
    CHECK(movie.width() == 8 && movie.height() == 4 && movie.frameCount() == 2 && movie.frameMicros() == 50000);
    CHECK(movie.videoCodec() == reluva::avi::fourcc("cvid") && movie.canDecode());
    CHECK(movie.hasAudio() && movie.audioRate() == 22050 && movie.audioChannels() == 2 && movie.audioBits() == 16);
    CHECK(movie.audio().size() == 8 && movie.audio()[4] == 5);
    CHECK(movie.decodeNextFrame() && grey(movie.surface(), 0, 0, 10) && movie.currentFrame() == 0);
    CHECK(movie.decodeNextFrame() && is(movie.surface(), 0, 0, 90, 100, 120) && movie.endOfVideo());
    CHECK(!movie.decodeNextFrame());
    std::vector<uint8_t> raw;
    CHECK(movie.readFrame(1, raw) && raw == video2 && !movie.readFrame(2, raw));
    // Not an AVI, or one in another codec.
    reluva::avi::Decoder other;
    CHECK(!other.load(std::make_unique<reluva::MemoryReadStream>(Bytes{'R', 'I', 'F', 'F', 0, 0, 0, 0})));
    Bytes indeo = file;
    const auto at = std::search(indeo.begin(), indeo.end(), std::begin("cvid"), std::begin("cvid") + 4);
    std::copy_n("XVID", 4, at);
    CHECK(other.load(std::make_unique<reluva::MemoryReadStream>(indeo)) && !other.canDecode() &&
          other.videoCodec() == reluva::avi::fourcc("XVID") && !other.decodeNextFrame() && other.surface().w == 0);
}

// Microsoft Video 1 frames of 8 x 4 pixels (two blocks), in RGB555: the
// first a block of two colours and one of one; the second skips the first
// block and gives the next a pair for each quarter. Colours are pure red,
// green, blue and white.
namespace msvideo1_test {
using cinepak_test::Bytes;
Bytes firstFrame16() {
    // Bit 0, the bottom left pixel, picks the first colour (red), the rest
    // the second (blue); then 0x83e0, which is a block of green.
    return {0x01, 0x00, 0x00, 0x7c, 0x1f, 0x00, 0xe0, 0x83};
}
Bytes secondFrame16() {
    // The bottom two rows take each pair's first colour, the top two its
    // second: white, red, (black, green), (black, blue).
    return {0x01, 0x84, 0xff, 0x00, 0xff, 0xff, 0x00, 0x00, 0x00, 0x7c,
            0x00, 0x00, 0x00, 0x00, 0xe0, 0x03, 0x00, 0x00, 0x1f, 0x00};
}
// In 8 bits: a block of index 5, then one of four pairs (1 2, 3 4, 5 6,
// 7 8) whose flags set the top row's corners.
Bytes frame8() {
    return {0x05, 0x80, 0x00, 0x90, 1, 2, 3, 4, 5, 6, 7, 8};
}
} // namespace msvideo1_test

static void testMsVideo1() {
    using namespace msvideo1_test;
    using cinepak_test::is;
    reluva::msvideo1::Decoder decoder(8, 4, 16);
    const reluva::Surface &p = decoder.surface();
    CHECK(p.w == 8 && p.h == 4 && is(p, 0, 0, 0, 0, 0));
    const Bytes f = firstFrame16();
    CHECK(decoder.decode(f.data(), uint32_t(f.size())));
    CHECK(is(p, 0, 3, 255, 0, 0) && is(p, 1, 3, 0, 0, 255) && is(p, 0, 0, 0, 0, 255) && is(p, 7, 0, 0, 255, 0));
    const Bytes g = secondFrame16();
    CHECK(decoder.decode(g.data(), uint32_t(g.size())));
    CHECK(is(p, 0, 3, 255, 0, 0) && is(p, 4, 3, 255, 255, 255) && is(p, 7, 2, 255, 0, 0) && is(p, 5, 0, 0, 255, 0) &&
          is(p, 6, 1, 0, 0, 255));
    // A dropped frame keeps the picture; one cut short draws what it has.
    CHECK(decoder.decode(nullptr, 0) && is(p, 4, 3, 255, 255, 255));
    const Bytes cut(g.begin(), g.begin() + 10);
    CHECK(!decoder.decode(f.data(), 3) && !decoder.decode(cut.data(), uint32_t(cut.size())));

    reluva::msvideo1::Decoder indexed(8, 4, 8);
    std::array<uint32_t, 256> palette{};
    for (uint32_t i = 0; i < 9; ++i)
        palette[i] = i * 0x010203;
    indexed.setPalette(palette);
    const Bytes h = frame8();
    CHECK(indexed.decode(h.data(), uint32_t(h.size())));
    const reluva::Surface &q = indexed.surface();
    CHECK(is(q, 3, 0, 5, 10, 15) && is(q, 4, 3, 2, 4, 6) && is(q, 4, 0, 5, 10, 15) && is(q, 7, 0, 7, 14, 21) &&
          is(q, 6, 0, 8, 16, 24));
}

// An AVI in Microsoft Video 1, named either way, at 16 bits and at 8 with
// its palette in strf.
static void testMsVideo1Avi() {
    using namespace msvideo1_test;
    using cinepak_test::Bytes;
    using cinepak_test::is;
    using cinepak_test::le;
    Bytes format16;
    le(format16, 1, 2);
    le(format16, 16, 2);
    format16.insert(format16.end(), {'C', 'R', 'A', 'M'});
    reluva::avi::Decoder movie;
    CHECK(movie.load(
        std::make_unique<reluva::MemoryReadStream>(testAviFile("MSVC", format16, firstFrame16(), secondFrame16()))));
    CHECK(movie.canDecode() && movie.decodeNextFrame() && is(movie.surface(), 0, 3, 255, 0, 0));
    CHECK(movie.decodeNextFrame() && is(movie.surface(), 4, 3, 255, 255, 255) && movie.endOfVideo());

    Bytes format8;
    le(format8, 1, 2);
    le(format8, 8, 2);
    format8.insert(format8.end(), {'m', 's', 'v', 'c'});
    format8.resize(28); // to the end of the header, with every colour used
    for (uint32_t i = 0; i < 256; ++i)
        le(format8, i * 0x030201, 4); // blue, green, red
    reluva::avi::Decoder indexed;
    CHECK(indexed.load(std::make_unique<reluva::MemoryReadStream>(testAviFile("\0\0\0\0", format8, frame8(), {}))));
    CHECK(indexed.canDecode() && indexed.decodeNextFrame() && is(indexed.surface(), 0, 0, 15, 10, 5));
    // Only 8 and 16 bits are coded.
    format16[2] = 24;
    reluva::avi::Decoder deep;
    CHECK(deep.load(std::make_unique<reluva::MemoryReadStream>(
              testAviFile("CRAM", format16, firstFrame16(), secondFrame16()))) &&
          !deep.canDecode());
}

// An AVI of 8 x 4 pixels, each chunk of its movi list given; `format` is
// strf's after its size, width and height, `sound` a sound stream's.
static cinepak_test::Bytes chunkedAvi(int height, const cinepak_test::Bytes &format,
                                      const std::vector<std::pair<const char *, cinepak_test::Bytes>> &chunks,
                                      const cinepak_test::Bytes &sound = {}) {
    using namespace cinepak_test;
    const auto riff = [](Bytes &b, std::string_view id, const Bytes &body) {
        b.insert(b.end(), id.begin(), id.begin() + 4);
        le(b, uint32_t(body.size() + id.size() - 4), 4);
        b.insert(b.end(), id.begin() + 4, id.end()); // a list's type
        b.insert(b.end(), body.begin(), body.end());
        if (body.size() & 1)
            b.push_back(0);
    };
    Bytes header = {'v', 'i', 'd', 's'};
    header.resize(56);
    Bytes video;
    le(video, 40, 4);
    le(video, 8, 4);
    le(video, uint32_t(height), 4);
    video.insert(video.end(), format.begin(), format.end());
    video.resize(std::max<size_t>(video.size(), 40));
    Bytes stream;
    riff(stream, "strh", header);
    riff(stream, "strf", video);
    Bytes streams;
    riff(streams, "LISTstrl", stream);
    if (!sound.empty()) {
        std::copy_n("auds", 4, header.begin());
        stream.clear();
        riff(stream, "strh", header);
        riff(stream, "strf", sound);
        riff(streams, "LISTstrl", stream);
    }
    Bytes movi;
    for (const auto &[id, body] : chunks)
        riff(movi, id, body);
    Bytes avi;
    riff(avi, "LISThdrl", streams);
    riff(avi, "LISTmovi", movi);
    Bytes file;
    riff(file, "RIFFAVI ", avi);
    return file;
}

// strf's planes, bits and compression, and a palette of i * 0x010203 (red
// the high byte) up to `colors`.
static cinepak_test::Bytes videoFormat(int bits, std::string_view compression, uint32_t colors) {
    using namespace cinepak_test;
    Bytes f;
    le(f, 1, 2);
    le(f, uint32_t(bits), 2);
    f.insert(f.end(), compression.begin(), compression.end());
    f.resize(28);
    for (uint32_t i = 0; i < colors; ++i)
        le(f, i * 0x010203, 4);
    return f;
}

static void testDibVideo() {
    using cinepak_test::Bytes;
    using cinepak_test::is;
    using namespace std::string_view_literals;
    const auto open = [](const Bytes &file) {
        reluva::avi::Decoder movie;
        CHECK(movie.load(std::make_unique<reluva::MemoryReadStream>(file)) && movie.canDecode());
        return movie;
    };
    // RLE8: a run and four pixels, then the next row up; the second frame
    // moves over what it keeps.
    const Bytes first = {4, 7, 0, 4, 1, 2, 3, 4, 0, 0, 8, 5, 0, 1};
    const Bytes second = {0, 2, 6, 1, 2, 9, 0, 1};
    const Bytes change = {7, 2, 0, 0, 255, 0, 0, 0, 0, 255, 0, 0}; // colours 7 and 8: red and green
    reluva::avi::Decoder movie =
        open(chunkedAvi(4, videoFormat(8, "\1\0\0\0"sv, 256),
                        {{"00dc", first}, {"00pc", change}, {"00dc", second}, {"00dc", {1, 1, 0, 3, 1}}}));
    const reluva::Surface &p = movie.surface();
    CHECK(movie.decodeNextFrame() && is(p, 0, 3, 7, 14, 21) && is(p, 5, 3, 2, 4, 6) && is(p, 7, 2, 5, 10, 15));
    CHECK(movie.decodeNextFrame() && is(p, 6, 2, 9, 18, 27) && is(p, 5, 2, 5, 10, 15) && is(p, 0, 3, 255, 0, 0));
    CHECK(movie.decodeNextFrame() && is(p, 0, 3, 1, 2, 3)); // cut short, keeping what it drew
    // An uncompressed frame among them, by its size.
    Bytes whole(32, 3);
    whole[0] = 1;
    movie = open(chunkedAvi(4, videoFormat(8, "MRLE", 256), {{"00db", whole}}));
    CHECK(movie.decodeNextFrame() && is(movie.surface(), 0, 3, 1, 2, 3) && is(movie.surface(), 7, 0, 3, 6, 9));
    // RLE4: two colours in turn, and three pixels in two bytes.
    movie = open(chunkedAvi(4, videoFormat(4, "\2\0\0\0"sv, 16), {{"00dc", {5, 0x12, 0, 3, 0x34, 0x50, 0, 1}}}));
    CHECK(movie.decodeNextFrame() && is(movie.surface(), 1, 3, 2, 4, 6) && is(movie.surface(), 4, 3, 1, 2, 3) &&
          is(movie.surface(), 7, 3, 5, 10, 15));

    // Uncompressed, bottom row first; and with a negative height, top first.
    Bytes rows(8 * 3 * 4, 0);
    rows[0] = 10;
    rows[1] = 20;
    rows[2] = 30;
    movie = open(chunkedAvi(4, videoFormat(24, "\0\0\0\0"sv, 0), {{"00db", rows}}));
    CHECK(movie.decodeNextFrame() && is(movie.surface(), 0, 3, 30, 20, 10));
    movie = open(chunkedAvi(-4, videoFormat(24, "\0\0\0\0"sv, 0), {{"00db", rows}}));
    CHECK(movie.height() == 4 && movie.decodeNextFrame() && is(movie.surface(), 0, 0, 30, 20, 10));
    movie = open(chunkedAvi(4, videoFormat(1, "DIB ", 2), {{"00db", {0x40, 0, 0, 0}}}));
    CHECK(movie.decodeNextFrame() && is(movie.surface(), 1, 3, 1, 2, 3) && is(movie.surface(), 0, 3, 0, 0, 0));
    // Cinepak named only as the frames' compression.
    movie = open(chunkedAvi(4, videoFormat(24, "cvid", 0), {{"00dc", cinepak_test::firstFrame()}}));
    CHECK(movie.decodeNextFrame() && cinepak_test::grey(movie.surface(), 0, 0, 10));
    // A picture too large to be one, or of no size.
    for (const int height : {0, 1 << 20}) {
        reluva::avi::Decoder bad;
        CHECK(!bad.load(std::make_unique<reluva::MemoryReadStream>(
                  chunkedAvi(height, videoFormat(24, "\0\0\0\0"sv, 0), {{"00db", rows}}))) ||
              !bad.canDecode());
    }

    // Sound in mu-law comes out as 16-bit PCM; in an unknown format, not at all.
    Bytes sound;
    for (const auto &[value, bytes] : {std::pair(7u, 2), {1u, 2}, {8000u, 4}, {8000u, 4}, {1u, 2}, {8u, 2}, {0u, 2}})
        cinepak_test::le(sound, value, bytes);
    const Bytes format = videoFormat(24, "\0\0\0\0"sv, 0);
    movie = open(chunkedAvi(4, format, {{"00db", rows}, {"01wb", {0xff, 0x80}}}, sound));
    CHECK(movie.hasAudio() && movie.audioBits() == 16 && movie.audioRate() == 8000 && movie.audio().size() == 4);
    CHECK(movie.audio().size() == 4 && reluva::readLE16(&movie.audio()[2]) == 32124);
    sound[0] = 0x55;
    movie = open(chunkedAvi(4, format, {{"00db", rows}, {"01wb", {0xff, 0x80}}}, sound));
    CHECK(!movie.hasAudio());
}

// A QuickTime movie: 8 x 2 pixels uncompressed in 1 bit, two frames of
// different sizes in one chunk; and mono sound in two chunks.
struct TestMov {
    cinepak_test::Bytes file;

    static void number(cinepak_test::Bytes &b, uint64_t v, int bytes) {
        for (int i = bytes - 1; i >= 0; --i)
            b.push_back(uint8_t(v >> (8 * i)));
    }
    static cinepak_test::Bytes atom(std::string_view type, const std::vector<cinepak_test::Bytes> &parts) {
        cinepak_test::Bytes b;
        number(b, 0, 4);
        b.insert(b.end(), type.begin(), type.end());
        for (const cinepak_test::Bytes &p : parts)
            b.insert(b.end(), p.begin(), p.end());
        reluva::writeBE32(b.data(), uint32_t(b.size()));
        return b;
    }
    // Zeroes, but for some numbers: where, how many bytes, and which.
    struct Field {
        size_t at;
        int bytes;
        uint64_t value;
    };
    static cinepak_test::Bytes record(size_t size, const std::vector<Field> &fields) {
        cinepak_test::Bytes b(size);
        for (const Field &f : fields) {
            cinepak_test::Bytes v;
            number(v, f.value, f.bytes);
            std::copy(v.begin(), v.end(), b.begin() + std::ptrdiff_t(f.at));
        }
        return b;
    }
    static cinepak_test::Bytes table(std::string_view type, const std::vector<uint32_t> &values) {
        cinepak_test::Bytes b(4);
        for (const uint32_t v : values)
            number(b, v, 4);
        return atom(type, {b});
    }
    static cinepak_test::Bytes track(uint32_t kind, uint32_t scale, const cinepak_test::Bytes &description,
                                     const std::vector<cinepak_test::Bytes> &tables) {
        std::vector<cinepak_test::Bytes> all = {atom("stsd", {record(8, {{4, 4, 1}}), description})};
        all.insert(all.end(), tables.begin(), tables.end());
        return atom("trak",
                    {atom("mdia", {atom("mdhd", {record(24, {{12, 4, scale}})}),
                                   atom("hdlr", {record(24, {{8, 4, kind}})}), atom("minf", {atom("stbl", all)})})});
    }
    TestMov(uint32_t soundFormat, int bits, int compressionId, const cinepak_test::Bytes &sound, uint32_t samples) {
        using cinepak_test::Bytes;
        // The data first, so that its place is known: frames of 4 and 0
        // bytes at 8, the sound in two halves after.
        const Bytes frame = {0x80, 0, 0x01, 0};
        const auto half = uint32_t(sound.size() / 2);
        file = atom("mdat", {frame, sound});
        const Bytes video =
            record(86, {{0, 4, 86}, {4, 4, 0x72617720}, {32, 2, 8}, {34, 2, 2}, {82, 2, 1}, {84, 2, 0xffff}});
        const Bytes audio = record(36, {{0, 4, 36},
                                        {4, 4, soundFormat},
                                        {24, 2, 1},
                                        {26, 2, uint64_t(bits)},
                                        {28, 2, uint64_t(uint16_t(compressionId))},
                                        {32, 2, 8000}});
        const Bytes movie = atom("moov", {track(0x76696465, 600, video,
                                                {table("stts", {2, 1, 60, 1, 30}), table("stsc", {1, 1, 2, 1}),
                                                 table("stsz", {0, 2, 4, 0}), table("stco", {1, 8})}),
                                          track(0x736f756e, 8000, audio,
                                                {table("stsc", {1, 1, samples / 2, 1}), table("stsz", {1, samples}),
                                                 table("stco", {2, 12, 12 + half})})});
        file.insert(file.end(), movie.begin(), movie.end());
    }
};

static void testMov() {
    using cinepak_test::Bytes;
    using cinepak_test::is;
    const auto load = [](reluva::mov::Decoder &movie, const Bytes &file) {
        return movie.load(std::make_unique<reluva::MemoryReadStream>(file));
    };
    constexpr uint32_t kTwos = 0x74776f73;
    const Bytes file = TestMov(kTwos, 16, 0, {0x01, 0x02, 0xff, 0xfe}, 2).file;
    reluva::mov::Decoder movie;
    CHECK(load(movie, file) && movie.canDecode() && movie.width() == 8 && movie.height() == 2);
    CHECK(movie.frameCount() == 2 && movie.videoCodec() == reluva::avi::fourcc("raw "));
    CHECK(std::abs(movie.frameStart(1) - 0.1) < 1e-9 && std::abs(movie.frameStart(2) - 0.15) < 1e-9);
    CHECK(movie.sound().rate == 8000 && movie.sound().samples == std::vector<int16_t>({0x0102, -2}));
    // With no colours of its own, 0 is white and 1 black.
    CHECK(movie.decodeNextFrame() && is(movie.surface(), 0, 0, 0, 0, 0) && is(movie.surface(), 1, 0, 255, 255, 255));
    CHECK(is(movie.surface(), 7, 1, 0, 0, 0) && movie.decodeNextFrame() && is(movie.surface(), 7, 1, 0, 0, 0));
    CHECK(movie.endOfVideo() && !movie.decodeNextFrame());
    std::vector<uint8_t> raw;
    CHECK(movie.readFrame(0, raw) && raw == Bytes({0x80, 0, 0x01, 0}) && !movie.readFrame(2, raw));
    for (size_t size = 0; size < file.size(); ++size)
        load(movie, {file.begin(), file.begin() + std::ptrdiff_t(size)});
    reluva::test::eachDamaged(file, 1000, [&](const Bytes &damaged) {
        reluva::mov::Decoder d;
        if (load(d, damaged))
            d.decodeNextFrame();
    });

    // Sound without a name is by its bits; 8-bit is unsigned.
    CHECK(load(movie, TestMov(0, 8, 0, {0x80, 0xff}, 2).file) && movie.sound().samples[1] == 0x7f00);
    CHECK(load(movie, TestMov(0x51444d32, 16, 0, {1, 2}, 2).file) && movie.sound().samples.empty());
    // IMA packets, counted by samples or by packets: from 0x1200, codes of 7
    // go up by 1 + 7 / 8 of the step, 7.
    Bytes packets(68, 0x77);
    packets[0] = packets[34] = 0x12;
    packets[1] = packets[35] = 0;
    for (const auto &[id, samples] : {std::pair(0, 128u), {-2, 2u}}) {
        CHECK(load(movie, TestMov(0x696d6134, 16, id, packets, samples).file));
        const std::vector<int16_t> &s = movie.sound().samples;
        CHECK(s.size() == 128 && s[0] == 0x1200 + 11 && s[64] == s[0] && s[1] > s[0]);
    }
    // The Macintosh's colours.
    const reluva::video::MoviePalette mac = reluva::video::macPalette(8, false);
    CHECK(mac[0] == 0xffffff && mac[1] == 0xffffcc && mac[214] == 0x000033 && mac[215] == 0xee0000);
    CHECK(mac[245] == 0xeeeeee && mac[254] == 0x111111 && mac[255] == 0);
}

// A Cinepak movie played: on a screen larger than it, in its middle on
// black; without sound, by the clock, to its end.
static void testCinepakMovie(const std::filesystem::path &tmp) {
    using namespace cinepak_test;
    const Bytes file = cinepakAvi();
    std::ofstream(tmp / "movie.avi", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    struct Screen : reluva::HeadlessSystem {
        reluva::Surface last;
        void updateScreen(const reluva::Surface &s) override {
            HeadlessSystem::updateScreen(s);
            last = s;
        }
    } sys;
    reluva::video::MovieOptions options;
    options.screenWidth = 16;
    options.screenHeight = 12;
    bool quit = true;
    CHECK(!reluva::video::playMovie(sys, nullptr, tmp / "movie.avi", quit, options) && !quit);
    CHECK(sys.width() == 16 && sys.height() == 12 && sys.last.w == 16);
    // The picture's corner at (4, 4): the second frame's first pixel there.
    auto black = [&](int x, int y) {
        const uint8_t *p = sys.last.row(y) + x * 4;
        return p[0] == 0 && p[1] == 0 && p[2] == 0;
    };
    CHECK(is(sys.last, 4, 4, 90, 100, 120) && grey(sys.last, 9, 4, 201) && black(3, 4) && black(4, 3) && black(12, 4) &&
          black(4, 8));
    CHECK(sys.getMillis() >= 50); // the second frame is due at 50 milliseconds
}

// A Bink file built here: two frames, one audio track of `packets` (each
// the size it says it decodes to, then its blocks) on the first frame.
static std::vector<uint8_t> makeBink(uint16_t audioFlags, uint16_t rate, const std::vector<uint8_t> &audio) {
    std::vector<uint8_t> f;
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; i++)
            f.push_back(uint8_t(v >> (8 * i)));
    };
    auto u16 = [&](uint16_t v) { f.push_back(uint8_t(v)), f.push_back(uint8_t(v >> 8)); };
    f = {'B', 'I', 'K', 'i'};
    u32(0), u32(2), u32(100), u32(2), u32(64), u32(32), u32(25), u32(1), u32(0), u32(1);
    u16(0), u16(2);             // the track's largest decoded size (unused)
    u16(rate), u16(audioFlags); // rate, flags
    u32(7);                     // its ID
    const size_t index = f.size();
    u32(0), u32(0), u32(0); // frame offsets, set below
    const uint32_t frame0 = uint32_t(f.size());
    // (Frames start at even offsets: bit 0 of an index entry marks keyframes.)
    u32(uint32_t(audio.size()));
    f.insert(f.end(), audio.begin(), audio.end());
    f.insert(f.end(), {9, 9}); // video
    if (f.size() & 1)
        f.push_back(0);
    const uint32_t frame1 = uint32_t(f.size());
    u32(0); // no audio
    f.insert(f.end(), {8, 8, 8, 8});
    const uint32_t end = uint32_t(f.size());
    for (int i = 0; i < 4; i++) {
        f[index + size_t(i)] = uint8_t((frame0 | 1) >> (8 * i));
        f[index + 4 + size_t(i)] = uint8_t(frame1 >> (8 * i));
        f[index + 8 + size_t(i)] = uint8_t(end >> (8 * i));
    }
    return f;
}

// The header and the frame index.
static void testBinkFile() {
    const std::vector<uint8_t> f = makeBink(1u << 13 | 1u << 12, 22050, {0xd2, 0x04, 0, 0, 1, 2, 3, 4});
    bink::Movie movie;
    CHECK(!movie.open(f));
    CHECK(movie.revision() == 'i' && movie.width() == 64 && movie.height() == 32 && movie.rateNumerator() == 25 &&
          movie.rateDenominator() == 1 && !movie.hasAlpha());
    const std::vector<bink::Movie::Track> tracks = movie.audioTracks();
    CHECK(tracks.size() == 1 && tracks[0].channels == 2 && tracks[0].dct && tracks[0].rate == 22050);
    CHECK(movie.audioRate() == 22050 && movie.audioChannels() == 2);
    CHECK(movie.frameCount() == 2 && movie.frameInfo(0).key && !movie.frameInfo(1).key);
    CHECK(movie.frameInfo(1).size == 8 && movie.largestFrame() == movie.frameInfo(0).size);
}

// A Bink audio block of nothing but zeros decodes to silence, of the
// block's length (1024 less its overlap of 64 at 22050 Hz); a packet that
// says it decodes to less is cut there.
static void testBinkAudio() {
    std::vector<uint8_t> bytes;
    size_t pos = 0;
    auto put = [&](uint32_t v, int n) {
        for (int i = 0; i < n; i++, pos++) {
            if (pos / 8 >= bytes.size())
                bytes.push_back(0);
            if (i < 32) // past the value: zeros
                bytes[pos / 8] |= uint8_t(((v >> i) & 1) << (pos % 8));
        }
    };
    put(0, 2);      // (skipped)
    put(0, 29 * 2); // the first two coefficients: zero floats
    put(0, 8 * 23); // 23 bands' quantisers
    for (int run = 0; run < 2; run++) {
        put(1, 1), put(15, 4); // a run of 64 x 8
        put(0, 4);             // of width 0: zeros
    }
    while (pos % 32)
        put(0, 1);
    for (uint32_t says : {1920u, 1000u}) {
        std::vector<uint8_t> packet = {uint8_t(says), uint8_t(says >> 8), 0, 0};
        packet.insert(packet.end(), bytes.begin(), bytes.end());
        bink::Movie movie;
        CHECK(!movie.open(makeBink(1u << 12, 22050, packet)));
        std::vector<int16_t> out;
        CHECK(!movie.decodeAllAudio(out));
        CHECK(out.size() == says / 2);
        CHECK(std::all_of(out.begin(), out.end(), [](int16_t s) { return s == 0; }));
    }
}

// A SMUSH file of two 16x16 frames: a keyframe of runs with a table of
// averages, then blocks of four kinds, a palette fade, sound split across
// two IACT chunks and a subtitle.
static void testSmush() {
    auto put16 = [](std::vector<uint8_t> &v, int x) { v.insert(v.end(), {uint8_t(x), uint8_t(x >> 8)}); };
    auto put32 = [](std::vector<uint8_t> &v, uint32_t x) {
        v.insert(v.end(), {uint8_t(x), uint8_t(x >> 8), uint8_t(x >> 16), uint8_t(x >> 24)});
    };
    auto chunk = [](const char *tag, const std::vector<uint8_t> &data) {
        std::vector<uint8_t> v(tag, tag + 4);
        const uint32_t n = uint32_t(data.size());
        v.insert(v.end(), {uint8_t(n >> 24), uint8_t(n >> 16), uint8_t(n >> 8), uint8_t(n)});
        v.insert(v.end(), data.begin(), data.end());
        if (n & 1)
            v.push_back(0);
        return v;
    };
    auto frameObject = [&](const std::vector<uint8_t> &codec) {
        std::vector<uint8_t> v{48, 0};
        for (int x : {0, 0, 16, 16, 0, 0})
            put16(v, x);
        v.insert(v.end(), codec.begin(), codec.end());
        return chunk("FOBJ", v);
    };
    std::vector<uint8_t> header;
    put16(header, 2);
    put16(header, 2);
    put16(header, 0);
    for (int i = 0; i < 256; ++i)
        header.insert(header.end(), {uint8_t(i), uint8_t(255 - i), uint8_t(i / 2)});
    for (uint32_t x : {10u, 0u, 11025u, 0u, 0u})
        put32(header, x);

    // Frame 0: runs of literals (y * 16 + x), with averages (a + b) / 2.
    std::vector<uint8_t> key{2, 1, 0, 0};
    put32(key, 256);
    key.insert(key.end(), {0, 0, 0, 0, 8, 0, 0, 0});
    for (int i = 0; i < 256; ++i)
        for (int j = i; j < 256; ++j)
            key.push_back(uint8_t((i + j) / 2));
    for (int half = 0; half < 2; ++half) {
        key.push_back(0xfe);
        for (int i = 0; i < 128; ++i)
            key.push_back(uint8_t(half * 128 + i));
    }
    // A packet of sound: shifts 2 (left) and 1 (right); 3 and -2, then a
    // whole sample and 1, the rest silent.
    std::vector<uint8_t> packet{0x08, 0x03, 0x21, 3, 0xfe, 0x80, 0x12, 0x34, 1};
    packet.resize(2 + 0x803, 0);
    std::vector<uint8_t> iact;
    for (int x : {8, 46, 0, 0, 1, 0, 0, 0, 0})
        put16(iact, x);
    std::vector<uint8_t> iact0 = iact;
    iact0.insert(iact0.end(), packet.begin(), packet.begin() + 1000);
    std::vector<uint8_t> iact1 = iact;
    iact1.insert(iact1.end(), packet.begin() + 1000, packet.end());
    std::vector<uint8_t> tres;
    for (int x : {160, 20, 0, 0, 0, 641, 481, 0, 166})
        put16(tres, x);
    std::vector<uint8_t> frame0 = frameObject(key);
    for (const auto &c : {chunk("IACT", iact0), chunk("TRES", tres)})
        frame0.insert(frame0.end(), c.begin(), c.end());

    // Frame 1: the palette set to black and faded by a step of 2; the
    // blocks copied in place, moved 8 left, sixteen 50s, and one colour
    // averaged with its neighbours.
    std::vector<uint8_t> xpal{0, 0, 0, 2};
    for (int i = 0; i < 768; ++i)
        put16(xpal, 256);
    xpal.resize(xpal.size() + 768, 0);
    std::vector<uint8_t> blocks{3, 1, 1, 0};
    put32(blocks, 0);
    blocks.insert(blocks.end(), {0, 0, 0, 0, 4, 0, 0, 0});
    blocks.insert(blocks.end(), {0x00, 0xfe, 0xf8, 0xff, 0xfa});
    blocks.insert(blocks.end(), 16, 50);
    blocks.insert(blocks.end(), {0xff, 100});
    std::vector<uint8_t> frame1;
    for (const auto &c :
         {chunk("XPAL", xpal), chunk("XPAL", {0, 0, 0, 1, 0, 0}), frameObject(blocks), chunk("IACT", iact1)})
        frame1.insert(frame1.end(), c.begin(), c.end());

    std::vector<uint8_t> anim = chunk("AHDR", header);
    for (const auto &c : {chunk("FRME", frame0), chunk("FRME", frame1)})
        anim.insert(anim.end(), c.begin(), c.end());
    const std::vector<uint8_t> file = chunk("ANIM", anim);

    smush::Decoder dec;
    CHECK(!dec.load({1, 2, 3}));
    CHECK(dec.load(file));
    CHECK(dec.width() == 16 && dec.height() == 16 && dec.frameCount() == 2 && dec.frameMicros() == 100000);
    CHECK(dec.audioRate() == 11025 && dec.palette()[3] == 1 && dec.palette()[4] == 254);
    CHECK(dec.decodeNextFrame());
    const Surface &s = dec.surface();
    CHECK(s.row(3)[5] == 53 && s.row(15)[15] == 255 && dec.subtitle() == 166);
    CHECK(dec.takeAudio().empty()); // the packet isn't whole yet
    CHECK(dec.decodeNextFrame() && dec.endOfVideo() && !dec.decodeNextFrame());
    CHECK(dec.palette()[0] == 2 && dec.palette()[767] == 2 && dec.subtitle() == -1);
    CHECK(s.row(3)[5] == 53 && s.row(3)[13] == 53 && s.row(9)[3] == 50);
    // 100 averaged: with 119 above (row 7, column 15) and 50 to the left.
    CHECK(s.row(14)[14] == 100 && s.row(8)[8] == 66 && s.row(8)[10] == 82 && s.row(10)[8] == 64);
    CHECK(s.row(12)[14] == 104 && s.row(14)[12] == 87);
    const std::vector<int16_t> sound = dec.takeAudio();
    CHECK(sound.size() == 2048 && sound[0] == 12 && sound[1] == -4 && sound[2] == 0x1234 && sound[3] == 2);
}

static const reluva::test::Suite
    kVideoSuite("common.unit.video",
                {
                    {"smacker", [](const std::filesystem::path &) { testSmacker(); }},
                    {"smush", [](const std::filesystem::path &) { testSmush(); }},
                    {"cinepak", [](const std::filesystem::path &) { testCinepak(); }},
                    {"flic", [](const std::filesystem::path &) { testFlic(); }},
                    {"cinepak movie", [](const std::filesystem::path &tmp) { testCinepakMovie(tmp); }},
                    {"avi", [](const std::filesystem::path &) { testAvi(); }},
                    {"msvideo1", [](const std::filesystem::path &) { testMsVideo1(); }},
                    {"msvideo1 avi", [](const std::filesystem::path &) { testMsVideo1Avi(); }},
                    {"dib video", [](const std::filesystem::path &) { testDibVideo(); }},
                    {"quicktime", [](const std::filesystem::path &) { testMov(); }},
                    {"bink file", [](const std::filesystem::path &) { testBinkFile(); }},
                    {"bink audio", [](const std::filesystem::path &) { testBinkAudio(); }},
                });

static const reluva::test::Suite kNetSuite("common.unit.net",
                                           {
                                               {"network", [](const std::filesystem::path &) { testNet(); }},
                                           });

static const reluva::test::Suite
    kX86Suite("common.unit.x86", {
                                     {"instructions", [](const std::filesystem::path &) { testX86Instructions(); }},
                                     {"test dll", [](const std::filesystem::path &) { testX86Dll(); }},
                                     {"disassembler", [](const std::filesystem::path &) { testX86Disassembler(); }},
                                 });
