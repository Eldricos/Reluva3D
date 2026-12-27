// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Drafting a DOS game Reluva doesn't list (docs/engines/dos/drafting.md):
// its programs, its signatures, a short run and what's written out.

#include "common/detection.h"
#include "common/fs.h"
#include "engines/dos/draft.h"

#include "tests/support/le_writer.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

dos::DraftOptions options(double seconds, const std::string &program = {}, const stdfs::path &writes = {}) {
    dos::DraftOptions o;
    o.seconds = seconds;
    o.program = program;
    o.writes = writes;
    return o;
}

void put(const stdfs::path &path, const std::vector<uint8_t> &bytes) {
    stdfs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

// A 32-bit program that writes "hi" with 09h and ends with `code`.
std::vector<uint8_t> program(uint8_t code) {
    test::TestLe le;
    test::TestLeObject c;
    c.data = {0xba, 0,    0,    0, 0, // mov edx, the data's "hi$"
              0xb8, 0x00, 0x09, 0, 0, // mov eax, 0900h
              0xcd, 0x21,             // int 21h
              0xb8, code, 0x4c, 0, 0, // mov eax, 4Cxxh
              0xcd, 0x21};            // int 21h
    c.data.resize(0x1000, 0x90);
    c.base = 0x10000;
    test::TestLeObject d;
    d.data = {'h', 'i', '$'};
    d.data.resize(0x1000, 0);
    d.base = 0x20000;
    d.flags = 0x2003;
    test::TestLeObject stack;
    stack.data.assign(0x1000, 0);
    stack.base = 0x30000;
    stack.flags = 0x2003;
    le.objects = {c, d, stack};
    le.espObject = 3;
    le.esp = 0x1000;
    le.fixups = {test::leFixup(7, 1, 2, 0), {}, {}};
    return test::writeLe(le);
}

struct Game {
    stdfs::path root;
    explicit Game(const std::string &name) : root(stdfs::temp_directory_path() / ("reluva-draft-" + name)) {
        stdfs::remove_all(root);
        put(root / "game" / "ROBOTS.EXE", program(3));
        put(root / "game" / "SETUP.EXE", program(0));
        put(root / "game" / "TOOLS" / "EDITOR.EXE", program(0));
        put(root / "game" / "README.COM", {0xb4, 0x4c, 0xcd, 0x21}); // real mode: mov ah, 4Ch; int 21h
        put(root / "game" / "LEVELS.DAT", std::vector<uint8_t>(9000, 1));
        put(root / "game" / "SOUNDS.DAT", std::vector<uint8_t>(7000, 2));
        put(root / "game" / "CD" / "MOVIES.DAT", std::vector<uint8_t>(20000, 3));
        stdfs::create_directories(root / "writes");
    }
    ~Game() {
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    stdfs::path folder() const { return root / "game"; }
};

// The game's program is the one the machine runs at the top, not its
// setup's; its signatures, the program's and the install's largest files.
void testFound() {
    const Game g("found");
    dos::Draft d;
    CHECK(!dos::draftGame(g.folder(), options(0), d));
    CHECK(d.program == std::string("ROBOTS.EXE"));
    CHECK(d.id == std::string("robots"));
    CHECK(d.title == std::string("Robots"));
    CHECK(d.programs.size() == size_t(4));
    for (const dos::Draft::Program &p : d.programs)
        CHECK(p.runs == (p.path != "README.COM"));
    CHECK(d.cdFolder);
    CHECK(d.signatures.size() == size_t(3));
    CHECK(d.signatures[0].name == std::string("ROBOTS.EXE"));
    CHECK(d.signatures[1].name == std::string("LEVELS.DAT"));
    CHECK(d.signatures[2].name == std::string("SOUNDS.DAT"));
    CHECK(d.signatures[1].size == uint64_t(9000));
    CHECK(d.signatures[0].md5 == fs::md5File(g.folder() / "ROBOTS.EXE", kDetectionHashBytes).value_or("-"));
    CHECK(!d.run.ran);

    // A program named for it, in a folder, DOS's way.
    CHECK(!dos::draftGame(g.folder(), options(0, "tools/editor.exe"), d));
    CHECK(d.program == std::string("TOOLS\\EDITOR.EXE"));
    CHECK(d.signatures[0].name == std::string("TOOLS/EDITOR.EXE"));
    CHECK(dos::draftGame(g.folder(), options(10, "NONE.EXE"), d));
    CHECK(dos::draftGame(g.root / "none", {}, d));
}

// A short run: what it wrote, how it ended, and the draft's files from it.
void testRun() {
    const Game g("run");
    dos::Draft d;
    CHECK(!dos::draftGame(g.folder(), options(2, {}, g.root / "writes"), d));
    CHECK(d.run.ran);
    CHECK(d.run.error.empty());
    CHECK(d.run.code == std::optional<uint8_t>(3));
    CHECK(d.run.said == std::string("hi"));
    CHECK(d.run.asked.empty());
    CHECK(d.run.crashReport.empty());

    const std::string report = dos::draftReport(d);
    CHECK(report.find("| `ROBOTS.EXE` (the game?) | LE | yes |") != std::string::npos);
    CHECK(report.find("| `README.COM` | COM | no |") != std::string::npos);
    CHECK(report.find("Ended** with code 3") != std::string::npos);
    CHECK(report.find("no volume label") != std::string::npos);
    const std::string record = dos::draftRecord(d);
    CHECK(record.find("kGameId = \"robots\"") != std::string::npos);
    CHECK(record.find("{\"LEVELS.DAT\", \"" + d.signatures[1].md5 + "\", 9000}") != std::string::npos);
    CHECK(record.find("options.program = \"C:\\\\ROBOTS.EXE\";") != std::string::npos);
    CHECK(record.find("options.cdDrives = \"D\";") != std::string::npos);
    const std::string ini = dos::draftMetadata(d);
    CHECK(ini.find("[game]\ntitle=Robots\n") != std::string::npos);
    CHECK(ini.find("original_platforms=DOS\n") != std::string::npos);
    // Nothing written into the game's own folder.
    CHECK(!stdfs::exists(g.folder() / "writes"));
}

// With no program the machine runs, the draft says so and runs nothing.
void testNoProgram() {
    const Game g("none");
    for (const char *name : {"ROBOTS.EXE", "SETUP.EXE", "TOOLS/EDITOR.EXE"})
        stdfs::remove(g.folder() / name);
    dos::Draft d;
    CHECK(!dos::draftGame(g.folder(), options(2, {}, g.root / "writes"), d));
    CHECK(d.program.empty());
    CHECK(!d.run.ran);
    CHECK(dos::draftReport(d).find("No program here is one the DOS machine runs") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("dos.unit.draft",
                                        {
                                            {"found", [](const stdfs::path &) { testFound(); }},
                                            {"run", [](const stdfs::path &) { testRun(); }},
                                            {"no program", [](const stdfs::path &) { testNoProgram(); }},
                                        });
