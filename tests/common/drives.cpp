// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Windows emulator's drives (Win32Process::addDrive): folders of this
// machine as drive letters, with writes kept apart, and a serial port the
// host provides, read plainly and overlapped; the fibers threads run on, and
// snapshots by fork().
//
//   reluva-tests common.unit.drives

#include "emulation/x86/cpu.h"
#include "emulation/x86/fiber.h"
#include "emulation/x86/snapshot.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#ifndef _WIN32
#include <chrono>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#endif

using namespace reluva;

namespace {

void testWin32Files() {
    // Drives on folders: names matched ignoring case, writes kept apart.
    namespace stdfs = std::filesystem;
    const stdfs::path root = stdfs::temp_directory_path() / "reluva_win32_files";
    stdfs::remove_all(root);
    stdfs::create_directories(root / "game" / "GameData");
    std::ofstream(root / "game" / "GameData" / "Config.TXT") << "x";
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Win32Process::Drive c;
    c.root = root / "game";
    c.writable = root / "save";
    process.addDrive(c);
    process.setCurrentFolder("C:\\GameData");
    CHECK(process.fullPath("..\\x\\.\\y") == "C:\\x\\y");
    CHECK(process.fullPath("a/b") == "C:\\GameData\\a\\b");
    CHECK(process.fullPath("\\top") == "C:\\top");
    CHECK(process.hostPath("config.txt", false) == root / "game" / "GameData" / "Config.TXT");
    CHECK(process.hostPath("C:\\GAMEDATA\\CONFIG.TXT", true) == root / "save" / "GameData" / "Config.TXT");
    CHECK(process.hostPath("D:\\x", false).empty());
    // A new file goes into a folder only if the folder is there, in the
    // game's files or in the writes (NFS III tests folders so).
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", name), args, r));
        return r;
    };
    const uint32_t mem = process.memory().alloc(256);
    cpu.writeString(mem, "C:\\NoSuchDir\\exist.nam", 64);
    CHECK(call("CreateFileA", {mem, 0xc0000000u, 0, 0, 2, 0x80, 0}) == 0xffffffffu);
    CHECK(call("GetLastError", {}) == 3); // ERROR_PATH_NOT_FOUND
    CHECK(!stdfs::exists(root / "save" / "NoSuchDir"));
    cpu.writeString(mem, "C:\\GameData\\exist.nam", 64);
    const uint32_t h = call("CreateFileA", {mem, 0xc0000000u, 0, 0, 2, 0x80, 0});
    CHECK(h != 0xffffffffu);
    call("CloseHandle", {h});
    CHECK(stdfs::exists(root / "save" / "GameData" / "exist.nam"));
    stdfs::remove_all(root);
}
// A serial port the host provides (Win32Process::openSerialPort): plain
// reads, and overlapped ones left pending until there are bytes.
void testWin32SerialPort() {
    struct Port : x86::DeviceObject {
        std::string incoming;
        std::string written;
        bool read(x86::Cpu &c, uint32_t buffer, uint32_t size, bool, uint32_t &done, uint32_t &) override {
            done = uint32_t(std::min<size_t>(size, incoming.size()));
            for (uint32_t i = 0; i < done; ++i)
                c.write8(buffer + i, uint8_t(incoming[i]));
            incoming.erase(0, done);
            return true;
        }
        bool write(x86::Cpu &c, uint32_t buffer, uint32_t size, uint32_t &done, uint32_t &) override {
            for (uint32_t i = 0; i < size; ++i)
                written += char(c.read8(buffer + i));
            done = size;
            return true;
        }
        bool readable() override { return !incoming.empty(); }
    };
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    // A drive, as devices are opened by the drives' stand-ins (CreateFileA),
    // and fibers, which signal the overlapped reads' events.
    x86::Win32Process::Drive c;
    c.root = std::filesystem::temp_directory_path();
    process.addDrive(c);
    process.useFibers();
    auto port = std::make_shared<Port>();
    int opened = 0;
    process.openSerialPort = [&](int n) -> std::shared_ptr<x86::DeviceObject> {
        opened = n;
        return n == 2 ? port : nullptr;
    };
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", name), args, r));
        return r;
    };
    const uint32_t mem = process.memory().alloc(256);
    cpu.writeString(mem, "\\\\.\\COM2", 16);
    const uint32_t h = call("CreateFileA", {mem, 0xc0000000u, 0, 0, 3, 0x40000080u, 0});
    CHECK(opened == 2 && h != 0xffffffffu && call("GetFileType", {h}) == 2);
    cpu.writeString(mem, "COM1", 16);
    CHECK(call("CreateFileA", {mem, 0xc0000000u, 0, 0, 3, 0, 0}) == 0xffffffffu && opened == 1);
    // Written and read plainly.
    cpu.writeString(mem + 16, "hi", 3);
    const uint32_t done = mem + 32;
    const uint32_t buffer = mem + 64;
    const uint32_t overlapped = mem + 128;
    CHECK(call("WriteFile", {h, mem + 16, 2, done, 0}) == 1 && port->written == "hi" && cpu.read32(done) == 2);
    port->incoming = "abc";
    CHECK(call("ReadFile", {h, buffer, 2, done, 0}) == 1 && cpu.read32(done) == 2 && cpu.read8(buffer + 1) == 'b');
    // Overlapped: what's there at once; then nothing, pending, its event
    // signalled when bytes come, which GetOverlappedResult takes.
    const uint32_t event = call("CreateEventA", {0, 1, 0, 0});
    cpu.write32(overlapped + 16, event);
    CHECK(call("ReadFile", {h, buffer, 8, done, overlapped}) == 1 && cpu.read32(done) == 1 && cpu.read8(buffer) == 'c');
    CHECK(call("ReadFile", {h, buffer, 8, done, overlapped}) == 0 && process.lastError() == 997);
    CHECK(call("WaitForSingleObject", {event, 0}) == 0x102); // WAIT_TIMEOUT
    CHECK(call("GetOverlappedResult", {h, overlapped, done, 0}) == 0 && process.lastError() == 996);
    port->incoming = "xyz";
    CHECK(call("WaitForSingleObject", {event, 0}) == 0);
    CHECK(call("GetOverlappedResult", {h, overlapped, done, 0}) == 1 && cpu.read32(done) == 3 &&
          cpu.read8(buffer + 2) == 'z');
    CHECK(call("CloseHandle", {h}) == 1);
}

// Semaphores, with fibers: signalled while their count is above 0,
// each wait taking one, released up to their maximum.
void testWin32Semaphores() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    process.useFibers();
    auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", name), args, r));
        return r;
    };
    CHECK(call("CreateSemaphoreA", {0, 3, 2, 0}) == 0 && process.lastError() == 87);
    const uint32_t s = call("CreateSemaphoreA", {0, 1, 2, 0});
    CHECK(s != 0);
    CHECK(call("WaitForSingleObject", {s, 0}) == 0);
    CHECK(call("WaitForSingleObject", {s, 0}) == 0x102); // WAIT_TIMEOUT
    const uint32_t previous = process.memory().alloc(4);
    CHECK(call("ReleaseSemaphore", {s, 2, previous}) == 1 && cpu.read32(previous) == 0);
    CHECK(call("ReleaseSemaphore", {s, 1, 0}) == 0 && process.lastError() == 298);
    CHECK(call("WaitForSingleObject", {s, 0}) == 0 && call("WaitForSingleObject", {s, 0}) == 0);
    CHECK(call("WaitForSingleObject", {s, 0}) == 0x102);
}

// Fibers: each runs from where it last switched away, on its own stack.
void testFibers() {
    auto main = x86::Fiber::ofThisThread();
    std::vector<int> order;
    std::unique_ptr<x86::Fiber> a;
    std::unique_ptr<x86::Fiber> b;
    a = x86::Fiber::make(
        [&] {
            int onStack = 1; // must keep its value across switches
            order.push_back(onStack);
            a->switchTo(*b);
            order.push_back(onStack + 2);
            a->switchTo(*main);
            std::abort();
        },
        size_t(256) << 10);
    b = x86::Fiber::make(
        [&] {
            order.push_back(2);
            b->switchTo(*a);
            std::abort();
        },
        size_t(256) << 10);
    main->switchTo(*a);
    CHECK(order == std::vector<int>({1, 2, 3}));
}

// A snapshot's child goes on reading a file where the program was, and
// writes to its own copy of the write folder, not the program's.
void testSnapshot() {
#ifdef _WIN32
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    CHECK(!x86::serveSnapshot(process, nullptr, "requests", "writes"));
#else
    namespace stdfs = std::filesystem;
    const stdfs::path root = stdfs::temp_directory_path() / "reluva_snapshot";
    stdfs::remove_all(root);
    stdfs::create_directories(root / "writes");
    std::ofstream(root / "writes" / "a.txt", std::ios::binary) << "hello world";
    std::fflush(nullptr);
    const pid_t server = fork();
    if (server == 0) {
        x86::Cpu cpu(16u << 20);
        x86::Win32Process process(cpu);
        process.mapPath = [&](const std::string &, bool) -> std::optional<stdfs::path> {
            return root / "writes" / "a.txt";
        };
        const uint32_t handle = process.openFile("C:\\A.TXT", "r+b");
        char hello[6];
        const size_t before = std::fread(hello, 1, 6, process.file(handle)->file);
        // Its output to a file, not the tests'.
        if (!std::freopen((root / "server.txt").string().c_str(), "w", stdout))
            std::_Exit(1);
        const auto request = x86::serveSnapshot(process, nullptr, root / "requests", root / "writes");
        std::FILE *f = process.file(handle)->file;
        char word[6] = {};
        const size_t after = std::fread(word, 1, 5, f);
        std::fseek(f, 0, SEEK_CUR);
        std::fputs("!", f);
        std::fflush(f);
        std::printf("%s %s %zu %zu %zu\n", request->name.c_str(), word, request->args.size(), before, after);
        std::fflush(stdout);
        std::_Exit(0);
    }
    CHECK(server > 0);
    const auto waitFor = [](const stdfs::path &path) {
        std::error_code ec;
        for (int i = 0; i < 400 && !stdfs::exists(path, ec); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        return stdfs::exists(path, ec);
    };
    CHECK(waitFor(root / "requests"));
    std::ofstream(root / "requests" / "r1.tmp") << "-one\n-two\n";
    stdfs::rename(root / "requests" / "r1.tmp", root / "requests" / "r1.request");
    CHECK(waitFor(root / "requests" / "r1.done"));
    std::ofstream(root / "requests" / "quit").flush();
    int status = 0;
    CHECK(waitpid(server, &status, 0) == server && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::string line;
    std::getline(std::ifstream(root / "requests" / "r1.out"), line);
    CHECK(line == "r1 world 2 6 5");
    std::string kept;
    std::string own;
    std::getline(std::ifstream(root / "writes" / "a.txt"), kept);
    std::getline(std::ifstream(root / "requests" / "r1.save" / "a.txt"), own);
    CHECK(kept == "hello world");
    CHECK(own == "hello world!");
    stdfs::remove_all(root);
#endif
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.drives", {
                                     {"files", [](const std::filesystem::path &) { testWin32Files(); }},
                                     {"serial port", [](const std::filesystem::path &) { testWin32SerialPort(); }},
                                     {"semaphores", [](const std::filesystem::path &) { testWin32Semaphores(); }},
                                     {"fibers", [](const std::filesystem::path &) { testFibers(); }},
                                     {"snapshot", [](const std::filesystem::path &) { testSnapshot(); }},
                                 });
