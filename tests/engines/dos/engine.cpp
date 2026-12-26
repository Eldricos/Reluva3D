// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS as a whole, without any game's files: the basic engine test, run
// by ctest and CI. An install of its own, with a DOS/4GW program built
// here as Fable's FABLE.EXE, played through the engine as the launcher
// plays it, on a headless system; what happens goes into a record
// (counts, checksums: tests/support/record.h), compared with
// tests/engines/dos/data/engine-record.txt.
//
//   reluva-tests dos.engine [--update]
//
// The program sets mode 13h, fills its screen with one colour it sets,
// says "done" and ends with error 3, which the engine tells the player
// with what it said.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/support/le_writer.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <fstream>
#include <string>
#include <initializer_list>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

std::vector<uint8_t> program() {
    std::vector<uint8_t> code;
    const auto bytes = [&](std::initializer_list<uint8_t> b) { code.insert(code.end(), b); };
    const auto imm32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
    };
    bytes({0xb8}), imm32(0x13), bytes({0xcd, 0x10});            // mode 13h
    bytes({0x1e, 0x07});                                        // push ds; pop es: flat
    bytes({0xbf}), imm32(0xa0000), bytes({0xb9}), imm32(64000); // the screen, all of it
    bytes({0xb0, 0x05, 0xf3, 0xaa});                            // rep stosb, colour 5
    bytes({0x66, 0xba, 0xc8, 0x03, 0xb0, 0x05, 0xee, 0x42});    // the DAC, from colour 5
    bytes({0xb0, 0x3f, 0xee, 0xb0, 0x00, 0xee, 0xee});          // red
    bytes({0xb8}), imm32(0x0900), bytes({0xba});                // "done", from the data
    const auto message = int16_t(code.size());
    imm32(0), bytes({0xcd, 0x21});
    bytes({0xb8}), imm32(0x4c03), bytes({0xcd, 0x21}); // error 3
    test::TestLe le;
    test::TestLeObject c;
    c.data = code;
    c.data.resize(0x1000, 0x90);
    c.base = 0x10000;
    test::TestLeObject d;
    d.data = {'d', 'o', 'n', 'e', '\r', '\n', '$'};
    d.data.resize(0x1000, 0);
    d.base = 0x20000;
    d.flags = 0x2003;
    test::TestLeObject stack;
    stack.data.assign(0x2000, 0);
    stack.base = 0x30000;
    stack.flags = 0x2003;
    le.objects = {c, d, stack};
    le.espObject = 3;
    le.esp = 0x2000;
    le.fixups = {test::leFixup(7, message, 2, 0), {}, {}, {}};
    return test::writeLe(le);
}

void engineTest(const stdfs::path &tmp) {
    const stdfs::path dir = tmp / "install";
    stdfs::create_directories(dir / "CD");
    test::Record rec;
    const MetaEngine *engine = findEngine("dos");
    if (!engine)
        return test::fail("dos isn't registered");
    const std::vector<uint8_t> file = program();
    std::ofstream(dir / "FABLE.EXE", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.description = "Fable (English, 1.00E)";
    target.engineId = "dos";
    target.gameId = "fable";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    const Error result = engine->create(system, target)->run();
    CHECK(result && result.message.find("It said: done") != std::string::npos);
    std::string said = result.message; // on one line, as the record keeps it
    for (size_t at = said.find("\n\n"); at != std::string::npos; at = said.find("\n\n"))
        said.replace(at, 2, " | ");
    rec.add("play.error", said);
    rec.add("screen.width", system.width());
    rec.add("screen.height", system.height());
    rec.add("screen.frames", system.frames() > 0 ? 1 : 0);
    rec.add("cursor.shown", system.cursorVisible() ? 1 : 0);
    rec.add("settings.written", stdfs::exists(tmp / "saves" / "C" / "FABLE.CFG") ? 1 : 0);

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/dos/data/engine-record.txt", "dos.engine",
              "tests/engines/dos/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("dos.engine",
                                        {
                                            {"play through", [](const stdfs::path &tmp) { engineTest(tmp); }},
                                        });
