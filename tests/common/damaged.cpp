// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a damaged file, another machine or a program in the emulator may
// give that would do harm if it were believed: paths that lead out of a
// folder, trees that aren't, sizes that wrap round. (Damaged pictures and
// movies are tested with the good ones, by eachDamaged.)
//
//   reluva-tests common.unit.damaged

#include "common/fs.h"
#include "common/portmap.h"
#include "common/tree.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

void testPaths(const stdfs::path &tmp) {
    test::writeFile(tmp / "outside.txt", {1});
    test::writeFile(tmp / "in" / "Sub" / "File.txt", {1});
    const stdfs::path in = tmp / "in";
    CHECK(fs::findFile(in, "sub/file.TXT") && !fs::findFile(in, "../outside.txt"));
    CHECK(!fs::findFile(in, "sub/../../outside.txt") && !fs::findFile(in, "sub/./file.txt"));
    CHECK(fs::pathInside(in, "a/b.sav") == in / "a" / "b.sav" && fs::pathInside(in, "a..b") == in / "a..b");
    for (const char *name : {"", "..", "../x", "a/../../x", "a/..", ".", "c:x", "c:/x", "a\\..\\x"})
        CHECK(!fs::pathInside(in, name));
    // One that starts at the root goes under the folder.
    const auto rooted = fs::pathInside(in, "/etc/x");
    CHECK(!rooted || *rooted == in / "etc" / "x");
}

void testDrives(const stdfs::path &tmp) {
    test::writeFile(tmp / "outside.txt", {1});
    stdfs::create_directories(tmp / "game");
    stdfs::create_directories(tmp / "save");
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::Win32Process::Drive c;
    c.root = tmp / "game";
    c.writable = tmp / "save";
    process.addDrive(c);
    process.setCurrentFolder("C:\\");
    CHECK(process.fullPath("C:\\a\\..\\..\\..\\x") == "C:\\x" && process.fullPath("\\..\\x") == "C:\\x");
    CHECK(process.fullPath("C:\\a\\.\\b\\\\c") == "C:\\a\\b\\c");
    CHECK(!stdfs::exists(process.hostPath("C:\\..\\outside.txt", false)));
    CHECK(process.hostPath("C:\\..\\outside.txt", true) == tmp / "save" / "outside.txt");
}

void testTrees() {
    using Nodes = std::vector<std::array<int32_t, 2>>;
    const auto good = [](const Nodes &nodes) { return isTree(nodes.size(), [&](size_t i) { return nodes[i]; }); };
    CHECK(good({}) && good({{-1, -2}}) && good({{1, 2}, {-1, -2}, {-3, 3}, {-4, -5}}));
    CHECK(good({{2, -1}, {2, -1}, {-1, -1}})); // one shared by two
    CHECK(good({{99, 1}, {-1, -1}}));          // past the end: the reader's to see to
    CHECK(!good({{0, -1}}) && !good({{1, -1}, {-1, 2}, {-1, 0}}) && !good({{-1, -1}, {2, -1}, {1, -1}}));
    Nodes chain;
    for (int32_t i = 1; i < 100000; ++i)
        chain.push_back({i, -1});
    CHECK(!good(chain)); // deeper than recursion has room for
    chain.resize(1000);
    CHECK(good(chain));
}

void testHttp() {
    int status = 0;
    const std::string head = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    CHECK(net::httpBody(head + "3\r\nabc\r\n0\r\n\r\n", status) == "abc" && status == 200);
    CHECK(net::httpBody(head + "3\r\nabc\r\nfffffffffffffff8\r\nabc\r\n", status) == "abc");
    net::Url url;
    CHECK(net::parseUrl("http://192.168.1.1/a", url) && !net::parseUrl("http://192.168.1.1/a\r\nX: y", url));
}

// Sizes that a program multiplies past 32 bits, and strings from nowhere.
void testMsvcrtSizes() {
    x86::Cpu cpu(16u << 20);
    x86::Win32Process process(cpu);
    x86::addMsvcrt(process);
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("MSVCRT.dll", name), args, r));
        return r;
    };
    const uint32_t room = process.memory().alloc(64);
    const uint32_t compare = cpu.addNative("compare", [](x86::Cpu &) { return 0u; });
    call("qsort", {room, 0x10000001, 16, compare});
    constexpr uint32_t kNowhere = 0xfffffff0;
    cpu.writeString(room, "abc", 64);
    CHECK(call("strcpy", {room, kNowhere}) == room && cpu.read8(room) == 0);
    cpu.writeString(room, "abc", 64);
    CHECK(call("strcat", {room, kNowhere}) == room && cpu.string(room) == "abc");
    CHECK(call("strrchr", {kNowhere, 'a'}) == 0);
    CHECK(call("strrchr", {room, 'b'}) == room + 1 && call("strrchr", {room, 0}) == room + 3);
}

const test::Suite kSuite("common.unit.damaged",
                         {
                             {"paths", [](const stdfs::path &tmp) { testPaths(tmp / "paths"); }},
                             {"drives", [](const stdfs::path &tmp) { testDrives(tmp / "drives"); }},
                             {"trees", [](const stdfs::path &) { testTrees(); }},
                             {"http", [](const stdfs::path &) { testHttp(); }},
                             {"c library sizes", [](const stdfs::path &) { testMsvcrtSizes(); }},
                         });

} // namespace
