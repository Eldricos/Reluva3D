// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Registration entries (.reg) files (docs/common/x86/reg-file.md): both
// forms read and written, every kind of data, deletions, and a file put in
// a process's registry and taken out again.
//
//   reluva-tests common.unit.reg_file

#include "emulation/x86/cpu.h"
#include "emulation/x86/reg_file.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using x86::RegFile;
using x86::RegFileKey;
using x86::RegFileValue;

std::vector<uint8_t> bytes(const std::string &s) {
    return std::vector<uint8_t>(s.begin(), s.end());
}

std::vector<uint8_t> utf16(const std::string &s) {
    std::vector<uint8_t> out = {0xff, 0xfe};
    for (const char c : s) {
        out.push_back(uint8_t(c));
        out.push_back(0);
    }
    return out;
}

std::vector<uint8_t> text(const std::string &s) {
    std::vector<uint8_t> data(s.begin(), s.end());
    data.push_back(0);
    return data;
}

// A file of every kind, as Registry Editor lays one out.
const char *const kEveryKind = "REGEDIT4\r\n"
                               "\r\n"
                               "[HKEY_CURRENT_USER\\Software\\Studio\\Game]\r\n"
                               "@=\"The default\"\r\n"
                               "\"Path\"=\"C:\\\\GAME\\\\\"\r\n"
                               "\"Quote \\\"q\\\"\"=\"say \\\"hi\\\"\"\r\n"
                               "\"Count\"=dword:0000002a\r\n"
                               "\"Blob\"=hex:00,01,fe,ff\r\n"
                               "\"Empty\"=hex:\r\n"
                               "\"Expand\"=hex(2):25,54,45,4d,50,25,00\r\n"
                               "\"Multi\"=hex(7):61,00,62,63,00,00\r\n"
                               "\"Odd\"=hex(b):01,02,03,04,05,06,07,08\r\n"
                               "\"Long\"=hex:00,01,02,03,04,05,06,07,08,09,0a,0b,0c,0d,0e,0f,10,11,12,13,14,\\\r\n"
                               "  15,16,17\r\n"
                               "\"Gone\"=-\r\n"
                               "\r\n"
                               "[-HKEY_CURRENT_USER\\Software\\Studio\\Old]\r\n"
                               "\r\n";

void checkEveryKind(const RegFile &file) {
    CHECK(file.keys.size() == 2);
    if (file.keys.size() != 2)
        return;
    const RegFileKey &game = file.keys[0];
    CHECK(game.path == "HKEY_CURRENT_USER\\Software\\Studio\\Game" && !game.remove);
    CHECK(file.keys[1].path == "HKEY_CURRENT_USER\\Software\\Studio\\Old" && file.keys[1].remove);
    const std::vector<RegFileValue> want = {
        {"", 1, text("The default"), false},
        {"Path", 1, text("C:\\GAME\\"), false},
        {"Quote \"q\"", 1, text("say \"hi\""), false},
        {"Count", 4, {0x2a, 0, 0, 0}, false},
        {"Blob", 3, {0, 1, 0xfe, 0xff}, false},
        {"Empty", 3, {}, false},
        {"Expand", 2, text("%TEMP%"), false},
        {"Multi", 7, {'a', 0, 'b', 'c', 0, 0}, false},
        {"Odd", 0xb, {1, 2, 3, 4, 5, 6, 7, 8}, false},
        {"Long", 3, {}, false},
        {"Gone", 1, {}, true},
    };
    CHECK(game.values.size() == want.size());
    for (size_t i = 0; i < want.size() && i < game.values.size(); ++i) {
        const RegFileValue &v = game.values[i];
        CHECK(v.name == want[i].name && v.remove == want[i].remove);
        if (v.remove)
            continue;
        CHECK(v.type == want[i].type);
        if (v.name == "Long") {
            CHECK(v.data.size() == 24);
            for (size_t b = 0; b < v.data.size(); ++b)
                CHECK(v.data[b] == b);
        } else {
            CHECK(v.data == want[i].data);
        }
    }
}

void testReadRegedit4() {
    RegFile file;
    CHECK(!RegFile::read(bytes(kEveryKind), file));
    CHECK(file.form == RegFile::Form::kRegedit4);
    checkEveryKind(file);
    // Lines ending in LF alone, spaces about '=', comments, a key's
    // trailing backslash, and blank lines first.
    RegFile loose;
    CHECK(!RegFile::read(bytes("\n\nREGEDIT4\n; a note\n[HKEY_LOCAL_MACHINE\\Software\\A\\]\n\"x\" = \"1\"\n"), loose));
    CHECK(loose.keys.size() == 1 && loose.keys[0].path == "HKEY_LOCAL_MACHINE\\Software\\A");
    CHECK(loose.keys[0].values.size() == 1 && loose.keys[0].values[0].data == text("1"));
}

// Version 5's UTF-16, its text's data narrowed to Windows-1252.
void testReadVersion5() {
    const std::string file5 = "Windows Registry Editor Version 5.00\r\n\r\n"
                              "[HKEY_CURRENT_USER\\Software\\Studio]\r\n"
                              "\"Name\"=\"Caf\xe9\"\r\n"
                              "\"Expand\"=hex(2):25,00,41,00,25,00,00,00\r\n"
                              "\"Multi\"=hex(7):61,00,00,00,e9,00,00,00,00,00\r\n"
                              "\"Blob\"=hex:61,00\r\n";
    std::vector<uint8_t> encoded = {0xff, 0xfe};
    for (const char c : file5) {
        encoded.push_back(uint8_t(c));
        encoded.push_back(0);
    }
    RegFile file;
    CHECK(!RegFile::read(encoded, file));
    CHECK(file.form == RegFile::Form::kVersion5 && file.keys.size() == 1);
    if (file.keys.size() != 1 || file.keys[0].values.size() != 4)
        return;
    const std::vector<RegFileValue> &v = file.keys[0].values;
    CHECK(v[0].data == text("Caf\xe9"));
    CHECK(v[1].type == 2 && v[1].data == text("%A%"));
    CHECK(v[2].type == 7 && v[2].data == std::vector<uint8_t>({'a', 0, 0xe9, 0, 0}));
    CHECK(v[3].type == 3 && v[3].data == std::vector<uint8_t>({'a', 0}));
    // Text of an odd number of bytes isn't UTF-16.
    CHECK(RegFile::read(utf16("Windows Registry Editor Version 5.00\r\n[HKEY_USERS\\A]\r\n\"x\"=hex(2):41\r\n"), file));
}

void testErrors() {
    RegFile file;
    CHECK(RegFile::read(bytes(""), file));
    CHECK(RegFile::read(bytes("REGEDIT5\r\n"), file));
    // The ANSI header in UTF-16, and the other way round.
    CHECK(RegFile::read(utf16("REGEDIT4\r\n"), file));
    CHECK(RegFile::read(bytes("Windows Registry Editor Version 5.00\r\n"), file));
    for (const char *bad :
         {"\"x\"=\"1\"", "[HKEY_USERS\\A", "[]", "[HKEY_USERS\\A]\r\nx=\"1\"", "[HKEY_USERS\\A]\r\n\"x\"\"1\"",
          "[HKEY_USERS\\A]\r\n\"x\"=dword:123456789",
          "[HKEY_USERS\\A]\r\n\"x\"=dword:", "[HKEY_USERS\\A]\r\n\"x\"=hex:1,zz", "[HKEY_USERS\\A]\r\n\"x\"=hex(q):01",
          "[HKEY_USERS\\A]\r\n\"x\"=\"open", "[HKEY_USERS\\A]\r\n\"x\"=word:1", "[-HKEY_USERS\\A]\r\n\"x\"=\"1\""}) {
        const Error e = RegFile::read(bytes(std::string("REGEDIT4\r\n") + bad + "\r\n"), file);
        CHECK(e && e.message.find("line") != std::string::npos);
    }
}

// What's written reads back the same, in both forms; strings and dwords
// as Registry Editor writes them, long data over lines.
void testRoundTrip() {
    RegFile file;
    CHECK(!RegFile::read(bytes(kEveryKind), file));
    const std::vector<uint8_t> written = file.write();
    const std::string asText(written.begin(), written.end());
    CHECK(asText.starts_with("REGEDIT4\r\n\r\n[HKEY_CURRENT_USER\\Software\\Studio\\Game]\r\n"));
    CHECK(asText.find("@=\"The default\"\r\n") != std::string::npos);
    CHECK(asText.find("\"Quote \\\"q\\\"\"=\"say \\\"hi\\\"\"\r\n") != std::string::npos);
    CHECK(asText.find("\"Count\"=dword:0000002a\r\n") != std::string::npos);
    CHECK(asText.find("\"Odd\"=hex(b):01,02,03,04,05,06,07,08\r\n") != std::string::npos);
    CHECK(asText.find("\"Gone\"=-\r\n") != std::string::npos);
    CHECK(asText.find("[-HKEY_CURRENT_USER\\Software\\Studio\\Old]\r\n") != std::string::npos);
    size_t longest = 0;
    for (size_t at = 0, next = 0; at < asText.size(); at = next + 2) {
        next = asText.find("\r\n", at);
        longest = std::max(longest, next - at);
    }
    CHECK(longest <= 80);
    RegFile again;
    CHECK(!RegFile::read(written, again));
    checkEveryKind(again);
    RegFile wide = file;
    wide.form = RegFile::Form::kVersion5;
    const std::vector<uint8_t> written5 = wide.write();
    CHECK(written5.size() > 2 && written5[0] == 0xff && written5[1] == 0xfe);
    RegFile again5;
    CHECK(!RegFile::read(written5, again5));
    CHECK(again5.form == RegFile::Form::kVersion5);
    checkEveryKind(again5);
    // Version 5 writes text's data in UTF-16: %TEMP% is 14 bytes.
    std::string narrowed;
    for (size_t i = 2; i < written5.size(); i += 2)
        narrowed += char(written5[i]);
    CHECK(narrowed.find("\"Expand\"=hex(2):25,00,54,00,45,00,4d,00,50,00,25,00,00,00\r\n") != std::string::npos);
    // A string with a NUL inside, or none at its end, can't be quoted.
    RegFile odd;
    odd.keys.push_back({"HKEY_USERS\\A", false, {{"x", 1, {'a', 0, 'b', 0}, false}, {"y", 1, {'a'}, false}}});
    const std::vector<uint8_t> oddBytes = odd.write();
    const std::string oddText(oddBytes.begin(), oddBytes.end());
    CHECK(oddText.find("\"x\"=hex(1):61,00,62,00\r\n") != std::string::npos);
    CHECK(oddText.find("\"y\"=hex(1):61\r\n") != std::string::npos);
    RegFile oddAgain;
    CHECK(!RegFile::read(oddBytes, oddAgain) && oddAgain.keys[0].values[0].data == odd.keys[0].values[0].data);
}

// A file put in a process's registry, its deletions made, and the keys
// taken out again as a file.
void testInProcess() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.setRegistryString("HKEY_CURRENT_USER\\Software\\Studio\\Old\\Deep", "x", "1");
    process.setRegistryString("HKEY_CURRENT_USER\\Software\\Studio\\Game", "Gone", "1");
    process.setRegistryString("HKEY_CURRENT_USER\\Software\\Studio\\Game", "Kept", "1");
    RegFile file;
    CHECK(!RegFile::read(bytes(kEveryKind), file));
    process.applyRegFile(file);
    uint32_t type = 0;
    CHECK(process.registryValue("hkey_current_user\\software\\studio\\game", "COUNT", &type) ==
              std::vector<uint8_t>({0x2a, 0, 0, 0}) &&
          type == 4);
    CHECK(process.registryValue("HKEY_CURRENT_USER\\Software\\Studio\\Game", "") == text("The default"));
    CHECK(!process.registryValue("HKEY_CURRENT_USER\\Software\\Studio\\Game", "Gone"));
    CHECK(process.registryValue("HKEY_CURRENT_USER\\Software\\Studio\\Game", "Kept") == text("1"));
    CHECK(!process.registryValue("HKEY_CURRENT_USER\\Software\\Studio\\Old\\Deep", "x"));
    const RegFile out = process.registryFile("HKEY_CURRENT_USER\\Software\\Studio");
    CHECK(out.keys.size() == 2 && out.keys[0].path == "HKEY_CURRENT_USER\\Software\\Studio");
    CHECK(out.keys.size() == 2 && out.keys[1].values.size() == 11);
    CHECK(process.registryFile("HKEY_CURRENT_USER\\Software\\Nothing").keys.empty());
    // What's taken out goes back in the same.
    x86::Cpu other(16u << 20);
    x86::Win32Process copy(other);
    RegFile back;
    CHECK(!RegFile::read(out.write(), back));
    copy.applyRegFile(back);
    CHECK(copy.registryFile("HKEY_CURRENT_USER\\Software\\Studio").write() == out.write());
}

} // namespace

static const test::Suite kSuite("common.unit.reg_file",
                                {{"read regedit4", [](const std::filesystem::path &) { testReadRegedit4(); }},
                                 {"read version 5", [](const std::filesystem::path &) { testReadVersion5(); }},
                                 {"errors", [](const std::filesystem::path &) { testErrors(); }},
                                 {"round trip", [](const std::filesystem::path &) { testRoundTrip(); }},
                                 {"in a process", [](const std::filesystem::path &) { testInProcess(); }}});
