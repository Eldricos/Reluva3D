// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The engine's host (src/engines/windows/host.cpp), with programs made up
// here run on the shared runner as the engine runs a game's: its folder as
// drive C:, its writes kept in the saves, and the exit list's guard.

#include "engines/windows/host.h"

#include "emulation/x86/hosted_program.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

using namespace reluva;

namespace {

void put32(std::vector<uint8_t> &code, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        code.push_back(uint8_t(v >> (8 * i)));
}

void writeProgram(const std::filesystem::path &file, const test::TestPe &pe) {
    std::filesystem::create_directories(file.parent_path());
    const std::vector<uint8_t> image = test::writePe(pe);
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char *>(image.data()), long(image.size()));
}

/** Runs `setup` until its program finishes; false if it hasn't in 20 seconds. */
bool runToEnd(const windows::HostSetup &setup, bool &ended, std::string &error) {
    x86::HostedProgram runner(windows::runnerOptions());
    runner.start([&runner, &setup] { return windows::runHosted(runner, setup); });
    for (int i = 0; i < 2000; ++i) {
        if (runner.finished(ended, error))
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

std::string readText(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// A program that writes C:\OUT.TXT and ends itself: the file is in the
// saves, the game's folder as it was; with threads of its own, run() ends
// it as ExitProcess asks.
void testDriveAndWrites(const std::filesystem::path &tmp) {
    for (const bool threads : {false, true}) {
        const std::filesystem::path game = tmp / (threads ? "threads" : "one") / "game";
        const std::filesystem::path saves = tmp / (threads ? "threads" : "one") / "saves";
        test::TestPe pe;
        pe.dll = false;
        pe.base = 0x400000;
        pe.entry = 0;
        pe.imports = {{"KERNEL32.dll", {"CreateFileA", "WriteFile", "CloseHandle", "ExitProcess"}}};
        // The import table: its two descriptors (40 bytes), the lookup
        // table (5 words), then the address table, at RVA 0x103c.
        const uint32_t iat = 0x40103c;
        const uint32_t text = 0x402000;
        const uint32_t data = text + 0x80;
        std::vector<uint8_t> &c = pe.code;
        auto push = [&](uint32_t v) {
            c.push_back(0x68);
            put32(c, v);
        };
        auto callImport = [&](int k) {
            c.insert(c.end(), {0xff, 0x15});
            put32(c, iat + 4 * uint32_t(k));
        };
        for (uint32_t v : {0u, 0x80u, 2u, 0u, 0u, 0x40000000u}) // CREATE_ALWAYS, GENERIC_WRITE
            push(v);
        push(data); // the name
        callImport(0);
        c.insert(c.end(), {0x89, 0xc3}); // mov ebx, eax
        push(0);
        push(data + 0x20); // the count written
        push(2);
        push(data + 0x10); // the text
        c.push_back(0x53); // push ebx
        callImport(1);
        c.push_back(0x53);
        callImport(2);
        push(5);
        callImport(3);
        c.resize(0x80);
        const std::string name = "C:\\OUT.TXT";
        c.insert(c.end(), name.begin(), name.end());
        c.resize(0x90);
        c.insert(c.end(), {'o', 'k'});
        c.resize(0xa4);
        writeProgram(game / "TEST.EXE", pe);

        windows::HostSetup setup;
        setup.game = game;
        setup.saves = saves;
        setup.program = "TEST.EXE";
        setup.parts = threads ? uint32_t(windows::kHostThreads) : 0;
        bool ended = false;
        std::string error;
        CHECK(runToEnd(setup, ended, error));
        CHECK(ended);
        CHECK(error.empty());
        CHECK(readText(saves / "OUT.TXT") == "ok");
        CHECK(!std::filesystem::exists(game / "OUT.TXT"));
    }
}

// An exit function whose list calls it again: guarded, the second call ends
// the program; unguarded, it calls itself until its stack runs out.
void testExitGuard(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "exit";
    test::TestPe pe;
    pe.dll = false;
    pe.base = 0x400000;
    pe.entry = 0;
    const uint32_t text = 0x401000;
    std::vector<uint8_t> &c = pe.code;
    const uint32_t exitFn = text + 12;
    const uint32_t listFn = text + 23;
    const uint32_t listPtr = text + 40;
    c.insert(c.end(), {0xb8, 3, 0, 0, 0}); // mov eax, 3
    c.push_back(0xe8);                     // call exitFn
    put32(c, exitFn - (text + 10));
    c.insert(c.end(), {0xeb, 0xfe});                   // jmp $
    c.insert(c.end(), {0x52, 0x89, 0xc2, 0xff, 0x15}); // push edx; mov edx, eax; call [listPtr]
    put32(c, listPtr);
    c.insert(c.end(), {0x5a, 0xc3});       // pop edx; ret
    c.insert(c.end(), {0xb8, 9, 0, 0, 0}); // listFn: mov eax, 9
    c.push_back(0xe8);
    put32(c, exitFn - (listFn + 10));
    c.push_back(0xc3);
    c.resize(listPtr - text);
    put32(c, listFn);
    writeProgram(game / "TEST.EXE", pe);

    windows::HostSetup setup;
    setup.game = game;
    setup.program = "TEST.EXE";
    setup.parts = windows::kHostThreads;
    setup.exitListCall = exitFn + 3;
    bool ended = false;
    std::string error;
    CHECK(runToEnd(setup, ended, error));
    CHECK(ended);
    CHECK(error.empty());

    setup.exitListCall = 0;
    CHECK(runToEnd(setup, ended, error));
    CHECK(!ended);
    CHECK(!error.empty());

    // A record whose address isn't such a call is refused, naming it.
    setup.exitListCall = text;
    CHECK(runToEnd(setup, ended, error));
    CHECK(!ended);
    CHECK(error.find("exit list") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("windows.unit.host", {
                                                                 {"drive and writes", testDriveAndWrites},
                                                                 {"exit guard", testExitGuard},
                                                             });
