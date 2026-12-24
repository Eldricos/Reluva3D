// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for WSOCK32 (emulation/x86/winsock.h) on the machine's loopback,
// its functions found and called as a program does, by ordinal.

#include "backends/networking/sockets/socket_net.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"
#include "tests/support/test.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace reluva;

constexpr uint32_t kFailed = 0xffffffffu;
constexpr uint32_t kLoopback = 0x7f000001;
constexpr uint32_t kIpx = 6;
constexpr uint32_t kInternet = 2;
constexpr uint32_t kStream = 1;
constexpr uint32_t kDatagram = 2;
constexpr uint32_t kWouldBlock = 10035;
constexpr uint32_t kNoSuchFamily = 10047;
constexpr uint32_t kNetworkDown = 10091;

struct Program {
    x86::Cpu cpu{64u << 20};
    x86::Win32Process process{cpu};
    x86::Winsock winsock;
    uint32_t library = 0;
    uint32_t buffer = 0;

    explicit Program(x86::Winsock::Options options) : winsock(process, std::move(options)) {
        buffer = process.memory().alloc(1024);
        cpu.writeString(buffer, "wsock32.dll", 64);
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", "LoadLibraryA"), {buffer}, library) && library != 0);
    }
    uint32_t find(uint32_t ordinal) {
        uint32_t at = 0;
        CHECK(!cpu.call(process.standIn("KERNEL32.dll", "GetProcAddress"), {library, ordinal}, at));
        return at;
    }
    uint32_t call(uint32_t ordinal, std::initializer_list<uint32_t> args) {
        uint32_t result = 0;
        CHECK(!cpu.call(find(ordinal), args, result));
        return result;
    }
    uint32_t start() { return call(115, {0x101, buffer}); }
    uint32_t error() { return call(111, {}); }
    /** An IPX address at `at`: a node of 0 is any, 0xffffffff every one; the socket as it goes on the network. */
    void address(uint32_t at, uint32_t node, uint16_t socket) {
        for (uint32_t i = 0; i < 14; ++i)
            cpu.write8(at + i, node == 0xffffffffu && i >= 6 && i < 12 ? 0xff : 0);
        cpu.write16(at, kIpx);
        for (uint32_t i = 0; i < 4; ++i)
            cpu.write8(at + 6 + i, uint8_t(node >> (24 - 8 * i)));
        cpu.write16(at + 12, socket);
    }
};

void testIpx() {
    x86::Winsock::Options options;
    options.sockets = net::systemSockets();
    options.broadcastTo = {kLoopback};
    int sent = 0;
    options.traffic = [&](bool out, uint32_t, const net::Address &, const uint8_t *, size_t, bool) { sent += out; };
    Program program(std::move(options));
    x86::Cpu &cpu = program.cpu;
    const uint32_t name = program.buffer;
    const uint32_t length = program.buffer + 32;
    const uint32_t data = program.buffer + 64;
    CHECK(program.find(999) == 0);
    CHECK(program.start() == 0 && !program.winsock.inUse());

    const uint32_t a = program.call(23, {kIpx, kDatagram, 1000});
    const uint32_t b = program.call(23, {kIpx, kDatagram, 1000});
    CHECK(a != kFailed && b != kFailed && a != b && program.winsock.inUse());
    uint16_t sockets[2] = {};
    for (const uint32_t s : {a, b}) {
        program.address(name, kLoopback, 0);
        CHECK(program.call(2, {s, name, 14}) == 0);
        cpu.write32(length, 14);
        CHECK(program.call(6, {s, name, length}) == 0 && cpu.read16(name) == kIpx && cpu.read8(name + 6) == 127);
        sockets[s == b] = cpu.read16(name + 12);
        cpu.write32(length, 1);
        CHECK(program.call(12, {s, 0x8004667e, length}) == 0);
    }

    cpu.write32(length, 14);
    CHECK(program.call(17, {b, data, 100, 0, name, length}) == kFailed && program.error() == kWouldBlock);
    // To every machine, and so to those the broadcasts are sent to instead.
    cpu.writeString(data, "a game", 100);
    program.address(name, 0xffffffffu, sockets[1]);
    CHECK(program.call(20, {a, data, 7, 0, name, 14}) == 7 && sent == 1);
    cpu.writeString(data, "", 100);
    uint32_t got = kFailed;
    for (int i = 0; i < 2000 && got == kFailed; ++i) {
        got = program.call(17, {b, data, 100, 0, name, length});
        if (got == kFailed)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(got == 7 && cpu.string(data) == "a game");
    CHECK(cpu.read32(length) == 14 && cpu.read8(name + 6) == 127 && cpu.read16(name + 12) == sockets[0]);

    CHECK(program.call(3, {a}) == 0 && program.call(3, {a}) == kFailed);
    CHECK(program.call(116, {}) == 0 && !program.winsock.inUse());
}

void testRefused() {
    Program alone({});
    CHECK(alone.start() == kNetworkDown);

    x86::Winsock::Options options;
    options.sockets = net::systemSockets();
    options.ipxOnly = true;
    Program program(std::move(options));
    CHECK(program.start() == 0);
    for (const uint32_t type : {kStream, kDatagram})
        CHECK(program.call(23, {kInternet, type, 0}) == kFailed && program.error() == kNoSuchFamily);
    program.cpu.writeString(program.buffer, "127.0.0.1", 64);
    CHECK(program.call(52, {program.buffer}) == 0);
    CHECK(!program.winsock.inUse());
}

const test::Suite kSuite("common.unit.winsock", {
                                                    {"IPX", [](const std::filesystem::path &) { testIpx(); }},
                                                    {"refused", [](const std::filesystem::path &) { testRefused(); }},
                                                });

} // namespace
