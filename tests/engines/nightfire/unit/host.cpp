// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire's host, without the game: the memory layout's
// placement rules on made-up DLLs (the emulator's test DLL at the bases
// the game's modules ask for), the registry seeded, what the game writes
// kept in the save folder, and Winsock with no network.
//
//   reluva-tests nightfire.unit.host

#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/time_split.h"
#include "emulation/x86/win32.h"
#include "engines/nightfire/host/game_host.h"
#include "engines/nightfire/host/gate.h"
#include "engines/nightfire/host/layout.h"
#include "engines/nightfire/host/offline_network.h"
#include "tests/common/data/x86_testdll.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using nightfire::GameHost;
using nightfire::Layout;

namespace {

// The bases the game's modules ask for, by their PE headers.
const std::map<std::string, uint32_t> kBases = {
    {"Platform.dll", 0x10000000}, {"RenderD3D.dll", 0x44000000}, {"Containers.dll", 0x10000000},
    {"GUI.dll", 0x45000000},      {"zlib.dll", 0x10000000},      {"Streams.dll", 0x10000000},
    {"engine.dll", 0x43000000},
};

std::vector<uint8_t> testDll(uint32_t base) {
    std::vector<uint8_t> file(std::begin(kX86TestDll), std::end(kX86TestDll));
    const uint32_t pe = uint32_t(file[0x3c]) | uint32_t(file[0x3d]) << 8;
    for (int i = 0; i < 4; ++i)
        file[pe + 0x34 + uint32_t(i)] = uint8_t(base >> (8 * i));
    return file;
}

// An install of made-up DLLs named as the launcher's modules, and a file in bond/.
std::filesystem::path makeInstall(const std::filesystem::path &tmp) {
    const std::filesystem::path install = tmp / "install";
    std::filesystem::create_directories(install / "bond");
    for (const auto &[name, base] : kBases) {
        const std::vector<uint8_t> file = testDll(base);
        std::ofstream(install / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    }
    std::ofstream(install / "bond" / "liblist.gam") << "the install's";
    return install;
}

GameHost::Options options(const std::filesystem::path &tmp) {
    GameHost::Options o;
    o.install = makeInstall(tmp);
    o.saveFolder = tmp / "save";
    // Obviously made up: never a real key, nor the demo's.
    o.cdKey = "AAAAAAAAAAAAAAAAAAAA";
    return o;
}

// A stand-in called as the game calls it.
uint32_t call(GameHost &host, const char *dll, const char *name, const std::vector<uint32_t> &args) {
    const uint32_t address = host.process().provided(dll, name);
    CHECK(address != 0);
    uint32_t result = 0;
    CHECK(!host.cpu().call(address, args, result));
    return result;
}

uint32_t text(GameHost &host, const std::string &s) {
    const uint32_t at = host.process().memory().alloc(uint32_t(s.size()) + 1);
    host.cpu().writeString(at, s, uint32_t(s.size()) + 1);
    return at;
}

uint32_t block(GameHost &host, uint32_t size) {
    return host.process().memory().alloc(size);
}

// placeAbove: the first room at or above the base asked for, in 64 KB
// steps, within the end given.
void testPlaceAbove() {
    x86::Cpu cpu(64u << 20);
    x86::Win32Process process(cpu);
    x86::Arena &arena = process.memory();
    CHECK(arena.claim(0x1000000, 0x25000));
    CHECK(nightfire::placeAbove(arena, 0x1000000, 0x5000, 0x2000000) == 0x1030000);
    CHECK(nightfire::placeAbove(arena, 0x1000000, 0x5000, 0x2000000) == 0x1040000);
    // Not on a 64 KB boundary: the next one.
    CHECK(nightfire::placeAbove(arena, 0x1201234, 0x1000, 0x2000000) == 0x1210000);
    // No room before the end.
    CHECK(nightfire::placeAbove(arena, 0x1ff0000, 0x20000, 0x2000000) == 0);
    CHECK(nightfire::placeAbove(arena, 0x1fe0000, 0x20000, 0x2000000) == 0x1fe0000);
}

// The launcher's modules, in its order: engine.dll at its own base, so
// RenderD3D.dll, which asks for a place inside it, goes after its image;
// the DLLs that share 0x10000000 one after another from there.
void testLayout(const std::filesystem::path &tmp) {
    GameHost::Options o = options(tmp);
    o.map = "made_up";
    o.frames = 1;
    GameHost host(o);
    CHECK(!host.load());
    const std::vector<std::pair<std::string, uint32_t>> want = {
        {"Platform.dll", 0x10000000}, {"RenderD3D.dll", 0x44bb0000}, {"Containers.dll", 0x10010000},
        {"GUI.dll", 0x45000000},      {"zlib.dll", 0x10020000},      {"Streams.dll", 0x10030000},
        {"engine.dll", 0x43000000},
    };
    CHECK(host.modules() == want);
    CHECK(host.cpu().memorySize() == Layout::kMemory);
    // Started, the memory bank's start is what's missing from a made-up
    // Platform.dll, before the renderer, the map or any frame.
    const GameHost::Stop stop = host.start();
    CHECK(stop.code == "api" && stop.detail.find("MembankInitialize") != std::string::npos);
    CHECK(host.framesPresented() == 0 && host.engineFrames() == 0);
    CHECK(host.heap() == std::make_pair(Layout::kHeapBase, Layout::kHeapMb << 20));
}

// The CD key: the game isn't started without one it can be given, and
// says why; whether it's valid is the engine's to say.
void testCdKey(const std::filesystem::path &tmp) {
    CHECK(nightfire::usableCdKey("AAAAAAAAAAAAAAAAAAAA"));
    CHECK(nightfire::usableCdKey("A") && nightfire::usableCdKey("AAAA-AAAA AAAA"));
    CHECK(nightfire::usableCdKey(std::string(255, 'A')) && !nightfire::usableCdKey(std::string(256, 'A')));
    CHECK(!nightfire::usableCdKey("") && !nightfire::usableCdKey(" AAAA") && !nightfire::usableCdKey("AAAA\n"));
    for (const char *key : {"", " "}) {
        GameHost::Options o = options(tmp);
        o.cdKey = key;
        GameHost host(o);
        CHECK(!host.load());
        const GameHost::Stop stop = host.start();
        CHECK(stop.code == "cdkey" && stop.detail == nightfire::kNoCdKey);
        CHECK(host.instructions() == 0 && host.framesPresented() == 0);
    }
}

// The gate's options: nothing measured unless asked for; asked for, the
// time split and Direct3D's counts, the sound's device started and ended
// with the run, and native code for the blocks off.
void testMeasured(const std::filesystem::path &tmp) {
    {
        GameHost host(options(tmp));
        CHECK(!host.direct3D() && !host.mapCommand() && host.cpu().jitOn);
        CHECK(!host.load());
        host.start();
        const nightfire::GateSnapshot now = host.snapshot();
        CHECK(now.instructions == host.instructions() && now.byModule == host.instructionsByModule());
        for (const uint64_t spent : now.split)
            CHECK(spent == 0);
    }
    GameHost::Options o = options(tmp);
    o.measure = true;
    o.sound = true;
    o.nativeBlocks = false;
    o.caps = x86::DirectX::Direct3D8Caps::kOneTexture;
    o.drawThreads = x86::DirectX::DrawThreads::kOne;
    GameHost host(o);
    CHECK(host.direct3D() && host.direct3D()->draws == 0 && !host.cpu().jitOn);
    CHECK(!host.load());
    const GameHost::Stop stop = host.start();
    CHECK(stop.code == "api");
    const nightfire::GateSnapshot now = host.snapshot();
    // The made-up DLLs' DllMains ran in the program's code.
    CHECK(now.split[x86::TimeSplit::kGuest] > 0 && now.instructions > 0);
    CHECK(now.underruns == 0 && !host.mapCommand());
}

// A module that isn't in the install: nothing is started.
void testModuleMissing(const std::filesystem::path &tmp) {
    GameHost::Options o = options(tmp);
    std::filesystem::remove(o.install / "GUI.dll");
    GameHost host(o);
    const Error e = host.load();
    CHECK(e && e.message.find("GUI.dll") != std::string::npos);
}

// The registry: the region on the local machine, the display as DWORDs on
// the user's key, as RegQueryValueExA gives them; vsync from Reluva's setting.
void testRegistry(const std::filesystem::path &tmp) {
    GameHost::Options o = options(tmp);
    o.display = nightfire::displayFrom({{"vsync", "0"}});
    o.display.width = 1024;
    o.display.height = 768;
    GameHost host(o);
    x86::Win32Process &p = host.process();
    uint32_t type = 0;
    const auto region = p.registryValue("HKEY_LOCAL_MACHINE\\SOFTWARE\\GEARBOX\\NIGHTFIRE", "region", &type);
    CHECK(region && type == 1 && std::string(region->begin(), region->end()).rfind("EN", 0) == 0);
    const std::string user = "HKEY_CURRENT_USER\\Software\\Gearbox Software\\Nightfire";
    const auto dword = [&](const char *name) {
        uint32_t t = 0;
        const auto v = p.registryValue(user, name, &t);
        return v && t == 4 && v->size() == 4 ? uint32_t((*v)[0] | (*v)[1] << 8 | (*v)[2] << 16 | (*v)[3] << 24)
                                             : 0xffffffffu;
    };
    CHECK(dword("DisplayWidth") == 1024 && dword("DisplayHeight") == 768 && dword("DisplayDepth") == 32);
    CHECK(dword("DisplayRefreshRate") == 60 && dword("DisplayMultisampleCount") == 0 && dword("DisplayVSYNC") == 0);
    CHECK(nightfire::displayFrom({}).vsync);
    // A desktop with room for the window, which the renderer makes windowed.
    CHECK(p.screenWidth >= 1024 && p.screenHeight >= 768);
    // As the engine reads the region (0x4309ffe0).
    const uint32_t key = block(host, 4);
    CHECK(call(host, "ADVAPI32.dll", "RegOpenKeyExA",
               {0x80000002u, text(host, "SOFTWARE\\GEARBOX\\NIGHTFIRE"), 0, 0xf003f, key}) == 0);
    const uint32_t data = block(host, 16);
    const uint32_t size = block(host, 4);
    host.cpu().write32(size, 16);
    const uint32_t typeOut = block(host, 4);
    CHECK(call(host, "ADVAPI32.dll", "RegQueryValueExA",
               {host.cpu().read32(key), text(host, "region"), 0, typeOut, data, size}) == 0);
    CHECK(host.cpu().read32(typeOut) == 1 && host.cpu().string(data, 16) == "EN");
}

// What the game writes goes to the save folder, the install as it was;
// reads find the install's files, and those written, from there first.
void testSaveFolder(const std::filesystem::path &tmp) {
    const GameHost::Options o = options(tmp);
    GameHost host(o);
    x86::Win32Process &p = host.process();
    CHECK(p.currentFolder() == "C:\\");
    const auto write = [&](const std::string &path, const std::string &contents) {
        const uint32_t handle = call(host, "KERNEL32.dll", "CreateFileA",
                                     {text(host, path), 0x40000000u, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0});
        CHECK(handle != 0xffffffffu);
        const uint32_t done = block(host, 4);
        CHECK(call(host, "KERNEL32.dll", "WriteFile",
                   {handle, text(host, contents), uint32_t(contents.size()), done, 0}) == 1);
        CHECK(call(host, "KERNEL32.dll", "CloseHandle", {handle}) == 1);
    };
    // The install's game folder (a console log), a relative path from the
    // current folder (a memory report) and the drive's root (a log).
    write("C:\\bond\\qconsole.log", "console");
    write("MemHunkReport.txt", "report");
    write("c:\\hllog.txt", "log");
    CHECK(std::filesystem::exists(o.saveFolder / "bond" / "qconsole.log"));
    CHECK(std::filesystem::exists(o.saveFolder / "MemHunkReport.txt"));
    CHECK(std::filesystem::exists(o.saveFolder / "hllog.txt"));
    CHECK(!std::filesystem::exists(o.install / "bond" / "qconsole.log"));
    CHECK(!std::filesystem::exists(o.install / "MemHunkReport.txt"));
    // The per-user folder (local application data, made if missing), where
    // the config and the saves go: in the save folder too.
    const uint32_t folder = block(host, 260);
    CHECK(call(host, "SHFOLDER.dll", "SHGetFolderPathA", {0, 0x801c, 0, 0, folder}) == 0);
    const std::string user = host.cpu().string(folder, 260);
    CHECK(user.rfind("C:\\", 0) == 0);
    write(user + "\\config.cfg", "settings");
    bool inSave = false;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(o.saveFolder))
        inSave = inSave || entry.path().filename() == "config.cfg";
    CHECK(inSave);
    for (const auto &entry : std::filesystem::recursive_directory_iterator(o.install))
        CHECK(entry.path().filename() != "config.cfg");
    // Read back: the install's own file, then a copy written over it.
    const auto read = [&](const std::string &path) {
        const uint32_t handle =
            call(host, "KERNEL32.dll", "CreateFileA", {text(host, path), 0x80000000u, 1, 0, 3, 0x80, 0});
        if (handle == 0xffffffffu)
            return std::string("(none)");
        const uint32_t buffer = block(host, 64);
        const uint32_t done = block(host, 4);
        call(host, "KERNEL32.dll", "ReadFile", {handle, buffer, 63, done, 0});
        call(host, "KERNEL32.dll", "CloseHandle", {handle});
        return host.cpu().string(buffer, host.cpu().read32(done));
    };
    CHECK(read("C:\\BOND\\LIBLIST.GAM") == "the install's");
    write("C:\\bond\\liblist.gam", "the player's");
    CHECK(read("C:\\bond\\liblist.gam") == "the player's");
    std::ifstream installed(o.install / "bond" / "liblist.gam");
    std::string kept;
    std::getline(installed, kept);
    CHECK(kept == "the install's");
}

// Winsock with no network: it starts, sockets are made and bound, a
// datagram sent is lost, nothing arrives, a connection is refused, and only
// the machine's own name is found.
void testWinsock(const std::filesystem::path &tmp) {
    GameHost host(options(tmp));
    const char *ws = "WSOCK32.dll";
    CHECK(call(host, ws, "WSAStartup", {0x0101, block(host, 400)}) == 0);
    const uint32_t udp = call(host, ws, "socket", {2, 2, 17});
    CHECK(udp != 0xffffffffu);
    const uint32_t address = block(host, 16);
    host.cpu().write16(address, 2); // AF_INET, any address, port 0x1996 in the network's order
    host.cpu().write8(address + 2, 0x19);
    host.cpu().write8(address + 3, 0x96);
    CHECK(call(host, ws, "bind", {udp, address, 16}) == 0);
    const uint32_t on = block(host, 4);
    host.cpu().write32(on, 1);
    CHECK(call(host, ws, "ioctlsocket", {udp, 0x8004667e /* FIONBIO */, on}) == 0);
    const uint32_t to = block(host, 16);
    host.cpu().write16(to, 2);
    host.cpu().write16(to + 2, 0x9719);
    host.cpu().write32(to + 4, 0x0100007f);
    CHECK(call(host, ws, "sendto", {udp, text(host, "hello"), 5, 0, to, 16}) == 5);
    CHECK(host.datagramsLost() == 1);
    const uint32_t buffer = block(host, 64);
    CHECK(call(host, ws, "recvfrom", {udp, buffer, 64, 0, 0, 0}) == 0xffffffffu);
    CHECK(call(host, ws, "WSAGetLastError", {}) == 10035); // WSAEWOULDBLOCK
    // A name: the machine's own, at 127.0.0.1; any other isn't found.
    const uint32_t name = block(host, 64);
    CHECK(call(host, ws, "gethostname", {name, 64}) == 0);
    const uint32_t entry = call(host, ws, "gethostbyname", {text(host, host.cpu().string(name, 64))});
    CHECK(entry != 0);
    const uint32_t first = entry ? host.cpu().read32(host.cpu().read32(entry + 12)) : 0;
    CHECK(first && host.cpu().read32(first) == 0x0100007f);
    CHECK(call(host, ws, "gethostbyname", {text(host, "master.example.com")}) == 0);
    // TCP: refused.
    const uint32_t tcp = call(host, ws, "socket", {2, 1, 6});
    const uint32_t peer = block(host, 16);
    host.cpu().write16(peer, 2);
    host.cpu().write32(peer + 4, 0x0100007f);
    host.cpu().write16(peer + 2, 0x5019);
    CHECK(call(host, ws, "connect", {tcp, peer, 16}) == 0xffffffffu);
    CHECK(call(host, ws, "WSAGetLastError", {}) == 10061); // WSAECONNREFUSED
    CHECK(call(host, ws, "closesocket", {udp}) == 0 && call(host, ws, "closesocket", {tcp}) == 0);
    CHECK(call(host, ws, "WSACleanup", {}) == 0);
}

// The network itself: ports taken, addresses no interface has.
void testOfflineNetwork() {
    nightfire::OfflineNetwork net;
    const int a = net.open(net::Sockets::kDatagram);
    const int b = net.open(net::Sockets::kDatagram);
    CHECK(net.bind(a, {0, 6550}) == net::Sockets::kOk);
    CHECK(net.bind(b, {0, 6550}) == net::Sockets::kAddressInUse);
    CHECK(net.bind(b, {0xc0a80001, 6551}) == net::Sockets::kAddressNotAvailable);
    CHECK(net.bind(b, {0, 0}) == net::Sockets::kOk);
    net::Address local;
    CHECK(net.localAddress(b, local) == net::Sockets::kOk && local.port != 0 && local.port != 6550);
    CHECK(net.sendTo(a, {0x7f000001, 6551}, nullptr, 12) == net::Sockets::kOk && net.bytesLost() == 12);
    size_t done = 1;
    net::Address from;
    uint8_t byte = 0;
    CHECK(net.receiveFrom(b, &byte, 1, done, from, false) == net::Sockets::kWouldBlock && done == 0);
    uint32_t ip = 0;
    CHECK(net.resolve("LocalHost", ip) && ip == 0x7f000001 && !net.resolve("example.com", ip));
    net.close(a);
    CHECK(net.bind(a, {0, 1}) == net::Sockets::kInvalid);
}

} // namespace

static const reluva::test::Suite
    kSuite("nightfire.unit.host",
           {
               {"place above", [](const std::filesystem::path &) { testPlaceAbove(); }},
               {"layout", [](const std::filesystem::path &tmp) { testLayout(tmp); }},
               {"cd key", [](const std::filesystem::path &tmp) { testCdKey(tmp); }},
               {"module missing", [](const std::filesystem::path &tmp) { testModuleMissing(tmp); }},
               {"measured", [](const std::filesystem::path &tmp) { testMeasured(tmp); }},
               {"registry", [](const std::filesystem::path &tmp) { testRegistry(tmp); }},
               {"save folder", [](const std::filesystem::path &tmp) { testSaveFolder(tmp); }},
               {"winsock", [](const std::filesystem::path &tmp) { testWinsock(tmp); }},
               {"offline network", [](const std::filesystem::path &) { testOfflineNetwork(); }},
           });
