// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool windows draft's draft (src/engines/windows/draft.cpp), of a
// game made up here: the game's program chosen over a larger setup and a
// DOS tool, its signatures, the scan's parts and the processor its code
// reaches, a short run to its end, the three files, and folders with no
// program to host or a program named that isn't there.

#include "engines/windows/draft.h"

#include "common/detection.h"
#include "common/fs.h"
#include "engines/windows/records.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;

namespace {

void put32(std::vector<uint8_t> &code, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        code.push_back(uint8_t(v >> (8 * i)));
}

void writeBytes(const std::filesystem::path &file, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), long(bytes.size()));
}

// A program that adds with SSE and ends itself; `padding` bytes of code
// more, to make it larger.
std::vector<uint8_t> program(size_t padding = 0) {
    test::TestPe pe;
    pe.dll = false;
    pe.base = 0x400000;
    pe.entry = 0;
    pe.imports = {{"KERNEL32.dll", {"ExitProcess"}}};
    // The import table: its two descriptors (40 bytes), the lookup table
    // (2 words), then the address table, at RVA 0x1030.
    const uint32_t iat = 0x401030;
    std::vector<uint8_t> &c = pe.code;
    c.insert(c.end(), {0x0f, 0x58, 0xc0}); // addps xmm0, xmm0
    c.insert(c.end(), {0x6a, 0x00});       // push 0
    c.insert(c.end(), {0xff, 0x15});       // call [ExitProcess]
    put32(c, iat);
    c.resize(c.size() + padding, 0xcc);
    return test::writePe(pe);
}

// A DOS program: its header alone.
std::vector<uint8_t> dosProgram() {
    std::vector<uint8_t> b(512, 0);
    b[0] = 'M';
    b[1] = 'Z';
    b[2] = 0;
    b[4] = 1; // a page
    b[8] = 4; // the header's paragraphs
    return b;
}

std::filesystem::path makeGame(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeBytes(game / "GAME.EXE", program());
    writeBytes(game / "SETUP.EXE", program(0x4000));
    writeBytes(game / "Tools" / "DOSTOOL.EXE", dosProgram());
    writeBytes(game / "Data" / "LEVELS.DAT", std::vector<uint8_t>(9000, 7));
    writeBytes(game / "Data" / "MUSIC.DAT", std::vector<uint8_t>(6000, 5));
    writeBytes(game / "Data" / "SOUND.DAT", std::vector<uint8_t>(6000, 3));
    writeBytes(game / "README.TXT", std::vector<uint8_t>(10, 'r'));
    return game;
}

// The game's program over a larger setup and a DOS tool; its file and the
// three largest others signed, in order; the scan's parts; a Pentium III
// for its SSE.
void testLook(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeGame(tmp);
    windows::Draft d;
    windows::DraftOptions options;
    options.seconds = 0;
    CHECK(!windows::draftGame(game, options, d));
    CHECK(d.program == "GAME.EXE" && d.id == "game" && d.title == "Game");
    CHECK(d.programs.size() == 3);
    for (const windows::Draft::Program &p : d.programs)
        CHECK(p.refusal.empty() == (p.path != "Tools\\DOSTOOL.EXE"));
    CHECK(d.needs.verdict() == x86::WindowsNeeds::Verdict::kNothingMissing);
    uint32_t parts = 0;
    for (const std::string &p : d.needs.parts)
        parts |= windows::partNamed(p);
    CHECK(d.parts == parts);
    CHECK(d.cpu == "pentium-iii");
    CHECK(d.signatures.size() == 4);
    if (d.signatures.size() == 4) {
        CHECK(d.signatures[0].name == "GAME.EXE");
        CHECK(d.signatures[0].md5 == fs::md5File(game / "GAME.EXE", kDetectionHashBytes).value_or("-"));
        // SETUP.EXE is listed as a program, not signed as data.
        CHECK(d.signatures[1].name == "Data/LEVELS.DAT" && d.signatures[1].size == 9000);
        CHECK(d.signatures[2].name == "Data/MUSIC.DAT" && d.signatures[3].name == "Data/SOUND.DAT");
    }
    CHECK(!d.run.ran);
    // Named, the setup is drafted instead.
    options.program = "SETUP.EXE";
    CHECK(!windows::draftGame(game, options, d) && d.program == "SETUP.EXE" && d.id == "setup");
    options.program = "MISSING.EXE";
    CHECK(bool(windows::draftGame(game, options, d)));
}

// A short run ends by itself, its writes kept out of the game's folder; the
// three files say what was found.
void testRunAndFiles(const std::filesystem::path &tmp) {
    const std::filesystem::path game = makeGame(tmp);
    windows::Draft d;
    windows::DraftOptions options;
    options.seconds = 20;
    options.writes = tmp / "writes";
    std::filesystem::create_directories(options.writes);
    CHECK(!windows::draftGame(game, options, d));
    CHECK(d.run.ran && d.run.ended && d.run.error.empty() && d.run.seconds < 20);

    const std::string record = windows::draftRecord(d);
    CHECK(record.find("GameRecord game() {") != std::string::npos);
    CHECK(record.find("{\"GAME.EXE\", \"" + d.signatures[0].md5 + "\", ") != std::string::npos);
    CHECK(record.find("r.program = \"GAME.EXE\";") != std::string::npos);
    CHECK(record.find("r.cpu = \"pentium-iii\";") != std::string::npos);
    const std::string ini = windows::draftMetadata(d);
    CHECK(ini.find("title=Game\n") != std::string::npos &&
          ini.find("original_platforms=Windows\n") != std::string::npos);
    const std::string report = windows::draftReport(d);
    CHECK(report.find("| `GAME.EXE` (the game?) | yes | nothing missing |") != std::string::npos);
    CHECK(report.find("`Tools\\DOSTOOL.EXE` | ") != std::string::npos);
    CHECK(report.find("- **Ended** by itself.") != std::string::npos);
    CHECK(report.find("pentium-iii") != std::string::npos);
}

// No program to host: nothing chosen, nothing run, and the report says so.
void testNothingHosted(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "dos";
    writeBytes(game / "GAME.EXE", dosProgram());
    windows::Draft d;
    windows::DraftOptions options;
    options.writes = tmp / "writes";
    CHECK(!windows::draftGame(game, options, d));
    CHECK(d.program.empty() && !d.run.ran && d.programs.size() == 1 && !d.programs[0].refusal.empty());
    CHECK(windows::draftReport(d).find("No program here is one Reluva hosts") != std::string::npos);
    CHECK(bool(windows::draftGame(tmp / "none", options, d)));
}

} // namespace

static const reluva::test::Suite kSuite("windows.unit.draft", {
                                                                  {"a first look", testLook},
                                                                  {"run and files", testRunAndFiles},
                                                                  {"nothing hosted", testNothingHosted},
                                                              });
