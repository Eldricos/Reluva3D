// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows stand-ins Wheel of Fortune 2003 first needed: INI files, GDI's
// regions, WINMM's mmio files, PulseEvent between threads, and DirectX 6's
// IDirect3D3 and IDirect3DDevice3, with a DirectDraw clipper's clip list.
//
//   reluva-tests common.unit.windows_media

#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

// A process with drive C: on a folder of its own, and a way to call its
// stand-ins.
struct Host {
    x86::Cpu cpu{32u << 20};
    x86::Win32Process process{cpu};
    stdfs::path root;
    explicit Host(const char *name) : root(stdfs::temp_directory_path() / name) {
        stdfs::remove_all(root);
        stdfs::create_directories(root / "game");
        x86::Win32Process::Drive c;
        c.root = root / "game";
        c.writable = root / "save";
        process.addDrive(c);
    }
    ~Host() { stdfs::remove_all(root); }
    Host(const Host &) = delete;
    Host &operator=(const Host &) = delete;
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.standIn(dll, name), args, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(at, s, s.size() + 1);
        return at;
    }
};

void testProfiles() {
    Host h("reluva_win32_profiles");
    std::ofstream(h.root / "game" / "wheel.ini") << "; settings\r\n[Paths]\r\nPath0=D:\\\r\ncount = 12\r\n";
    const uint32_t file = h.text("C:\\wheel.ini");
    const uint32_t buffer = h.process.memory().alloc(64);
    const char *k = "KERNEL32.dll";
    // Sections and keys ignore case; a missing key gives the default.
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("paths"), h.text("PATH0"), h.text("x"), buffer, 64, file}) ==
          3);
    CHECK(h.cpu.string(buffer) == "D:\\");
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("Paths"), h.text("Path1"), h.text("none"), buffer, 64, file}) ==
          4);
    CHECK(h.cpu.string(buffer) == "none");
    CHECK(h.call(k, "GetPrivateProfileIntA", {h.text("Paths"), h.text("count"), 5, file}) == 12);
    CHECK(h.call(k, "GetPrivateProfileIntA", {h.text("Paths"), h.text("other"), 5, file}) == 5);
    // No key: the section's keys, each ended by a 0, then another.
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("Paths"), 0, h.text(""), buffer, 64, file}) == 12);
    CHECK(std::memcmp(h.cpu.memory().data() + buffer, "Path0\0count\0\0", 13) == 0);
    // A write goes to the save folder, keeping the other lines.
    CHECK(h.call(k, "WritePrivateProfileStringA", {h.text("Paths"), h.text("Path1"), h.text("E:\\"), file}) == 1);
    CHECK(h.call(k, "GetPrivateProfileStringA", {h.text("Paths"), h.text("Path1"), h.text(""), buffer, 64, file}) == 3);
    std::ifstream saved(h.root / "save" / "wheel.ini");
    const std::string all((std::istreambuf_iterator<char>(saved)), std::istreambuf_iterator<char>());
    CHECK(all.find("; settings") != std::string::npos && all.find("Path1=E:\\") != std::string::npos);
}

void testRegions() {
    Host h("reluva_win32_regions");
    const char *g = "GDI32.dll";
    const uint32_t a = h.call(g, "CreateRectRgn", {0, 0, 10, 10});
    const uint32_t b = h.call(g, "CreateRectRgn", {5, 5, 15, 15});
    const uint32_t out = h.call(g, "CreateRectRgn", {0, 0, 0, 0});
    const uint32_t box = h.process.memory().alloc(16);
    const auto edges = [&] {
        return std::array<uint32_t, 4>{h.cpu.read32(box), h.cpu.read32(box + 4), h.cpu.read32(box + 8),
                                       h.cpu.read32(box + 12)};
    };
    CHECK(h.call(g, "GetRgnBox", {out, box}) == 1);      // NULLREGION
    CHECK(h.call(g, "CombineRgn", {out, a, b, 1}) == 2); // AND: one rectangle
    CHECK(h.call(g, "GetRgnBox", {out, box}) == 2 && (edges() == std::array<uint32_t, 4>{5, 5, 10, 10}));
    CHECK(h.call(g, "CombineRgn", {out, a, b, 2}) == 3); // OR: three bands
    CHECK(h.call(g, "GetRgnBox", {out, box}) == 3 && (edges() == std::array<uint32_t, 4>{0, 0, 15, 15}));
    CHECK(h.call(g, "PtInRegion", {out, 12, 2}) == 0 && h.call(g, "PtInRegion", {out, 12, 12}) == 1);
    // GetRegionData: the header, then the bands from the top.
    const uint32_t needed = h.call(g, "GetRegionData", {out, 0, 0});
    CHECK(needed == 32 + 3 * 16);
    const uint32_t data = h.process.memory().alloc(needed);
    CHECK(h.call(g, "GetRegionData", {out, needed, data}) == needed && h.cpu.read32(data + 8) == 3);
    CHECK(h.cpu.read32(data + 32) == 0 && h.cpu.read32(data + 40) == 10 && h.cpu.read32(data + 44) == 5);
    CHECK(h.cpu.read32(data + 48) == 0 && h.cpu.read32(data + 56) == 15 && h.cpu.read32(data + 60) == 10);
    // ExtCreateRegion of it is the same region; less the overlap, not.
    const uint32_t copy = h.call(g, "ExtCreateRegion", {0, needed, data});
    CHECK(copy && h.call(g, "EqualRgn", {copy, out}) == 1);
    CHECK(h.call(g, "CombineRgn", {copy, copy, a, 4}) == 3); // DIFF
    CHECK(h.call(g, "EqualRgn", {copy, out}) == 0 && h.call(g, "PtInRegion", {copy, 7, 7}) == 0);
    // Moved, and set to a rectangle given the wrong way round.
    CHECK(h.call(g, "OffsetRgn", {a, 100, 0}) == 2 && h.call(g, "GetRgnBox", {a, box}) == 2 && edges()[0] == 100);
    CHECK(h.call(g, "SetRectRgn", {a, 20, 20, 10, 10}) == 1 && h.call(g, "GetRgnBox", {a, box}) == 2 &&
          (edges() == std::array<uint32_t, 4>{10, 10, 20, 20}));
    h.cpu.write32(box, 0), h.cpu.write32(box + 4, 0), h.cpu.write32(box + 8, 4), h.cpu.write32(box + 12, 4);
    CHECK(h.call(g, "RectInRegion", {a, box}) == 0 && h.call(g, "RectInRegion", {out, box}) == 1);
    CHECK(h.call(g, "DeleteObject", {a}) == 1 && h.call(g, "GetRgnBox", {a, box}) == 0);
}

void testMmio() {
    Host h("reluva_win32_mmio");
    // RIFF "AVI " { "hdrl" LIST { "avih" of 3 bytes, padded }, "data" of 4 }.
    std::vector<uint8_t> riff;
    const auto put = [&](const char *four, uint32_t value) {
        if (four)
            riff.insert(riff.end(), four, four + 4);
        for (int i = 0; i < 4; ++i)
            riff.push_back(uint8_t(value >> (8 * i)));
    };
    put("RIFF", 4 + 12 + 12 + 12);
    riff.insert(riff.end(), {'A', 'V', 'I', ' '});
    put("LIST", 4 + 12);
    riff.insert(riff.end(), {'h', 'd', 'r', 'l'});
    put("avih", 3);
    riff.insert(riff.end(), {1, 2, 3, 0});
    put("data", 4);
    put(nullptr, 0x04030201);
    std::ofstream(h.root / "game" / "movie.avi", std::ios::binary)
        .write(reinterpret_cast<const char *>(riff.data()), std::streamsize(riff.size()));
    const char *w = "WINMM.dll";
    const uint32_t file = h.call(w, "mmioOpenA", {h.text("C:\\movie.avi"), 0, 0});
    CHECK(file != 0);
    CHECK(h.call(w, "mmioOpenA", {h.text("C:\\none.avi"), 0, 0}) == 0);
    const auto chunk = [&] {
        const uint32_t at = h.process.memory().alloc(20);
        std::memset(h.cpu.memory().data() + at, 0, 20);
        return at;
    };
    // A RIFF with its form type left 0 is found, as Wheel of Fortune asks.
    const uint32_t form = chunk();
    CHECK(h.call(w, "mmioDescend", {file, form, 0, 0x20}) == 0); // MMIO_FINDRIFF
    CHECK(h.cpu.read32(form + 8) == 0x20495641 && h.cpu.read32(form + 12) == 8);
    const uint32_t list = chunk();
    h.cpu.write32(list + 8, 0x6c726468);                            // "hdrl"
    CHECK(h.call(w, "mmioDescend", {file, list, form, 0x40}) == 0); // MMIO_FINDLIST
    const uint32_t header = chunk();
    CHECK(h.call(w, "mmioDescend", {file, header, list, 0}) == 0 && h.cpu.read32(header + 4) == 3);
    const uint32_t buffer = h.process.memory().alloc(8);
    CHECK(h.call(w, "mmioRead", {file, buffer, 3}) == 3 && h.cpu.read8(buffer + 2) == 3);
    CHECK(h.call(w, "mmioDescend", {file, chunk(), list, 0}) == 265); // nothing more in the list
    CHECK(h.call(w, "mmioAscend", {file, header, 0}) == 0 && h.call(w, "mmioAscend", {file, list, 0}) == 0);
    const uint32_t data = chunk();
    h.cpu.write32(data, 0x61746164);                                // "data"
    CHECK(h.call(w, "mmioDescend", {file, data, form, 0x10}) == 0); // MMIO_FINDCHUNK
    CHECK(h.call(w, "mmioRead", {file, buffer, 8}) == 4 && h.cpu.read32(buffer) == 0x04030201);
    CHECK(h.call(w, "mmioSeek", {file, 0, 1}) == uint32_t(riff.size()));
    CHECK(h.call(w, "mmioSeek", {file, 4, 0}) == 4);
    CHECK(h.call(w, "mmioClose", {file, 0}) == 0);
}

void testPulseEvent() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    process.useHostThreads();
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", name), args, r));
        return r;
    };
    uint32_t event = 0;
    int freed = 0;
    process.provideStdcall("TEST.dll", "Waiter", 1, [&](x86::Cpu &) {
        if (call("WaitForSingleObject", {event, 0xffffffffu}) == 0)
            ++freed;
        return 0u;
    });
    // Another thread, always ready, which the pulse mustn't be lost to.
    bool stop = false;
    process.provideStdcall("TEST.dll", "Spinner", 1, [&](x86::Cpu &) {
        while (!stop)
            call("Sleep", {0});
        return 0u;
    });
    process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        event = call("CreateEventA", {0, 0, 0, 0}); // auto reset
        call("PulseEvent", {event});                // nobody waiting: nothing kept
        CHECK(call("WaitForSingleObject", {event, 0}) == 258);
        const uint32_t spinner = call("CreateThread", {0, 0, process.provided("TEST.dll", "Spinner"), 0, 0, 0});
        const uint32_t waiter = call("CreateThread", {0, 0, process.provided("TEST.dll", "Waiter"), 0, 0, 0});
        call("Sleep", {20});
        call("PulseEvent", {event});
        CHECK(call("WaitForSingleObject", {waiter, 2000}) == 0 && freed == 1);
        CHECK(call("WaitForSingleObject", {event, 0}) == 258);
        stop = true;
        call("WaitForSingleObject", {spinner, 2000});
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    process.run(exe, exitCode);
    CHECK(freed == 1);
}

void testDirect3D6() {
    x86::Cpu cpu(32u << 20);
    x86::Win32Process process(cpu);
    x86::DirectX dx(process);
    dx.modes.push_back({64, 48, 16});
    uint32_t r = 0;
    auto mem = [&](uint32_t size) {
        const uint32_t at = process.memory().alloc(size);
        std::memset(cpu.memory().data() + at, 0, size);
        return at;
    };
    auto guid = [&](const char *g) {
        const uint32_t a = mem(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    };
    auto call = [&](uint32_t self, int index, std::vector<uint32_t> args) {
        args.insert(args.begin(), self);
        CHECK(!cpu.call(cpu.read32(cpu.read32(self) + 4 * uint32_t(index)), args, r));
        return r;
    };
    const uint32_t out = mem(4);
    CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreate"), {0, out, 0}, r) && r == 0);
    const uint32_t dd = cpu.read32(out);
    CHECK(call(dd, 20, {0, 0x11}) == 0 && call(dd, 21, {64, 48, 16}) == 0);
    CHECK(call(dd, 0, {guid("{bb223240-e72b-11d0-a9b4-00aa00c0993e}"), out}) == 0); // IDirect3D3
    const uint32_t d3d = cpu.read32(out);

    // EnumDevices gives DirectX 6's 252-byte descriptions.
    int devices = 0;
    const uint32_t onDevice = cpu.addNative("test!EnumDevices6", [&](x86::Cpu &c) {
        CHECK(c.read32(c.arg(3)) == 252 && c.read32(c.arg(4)) == 252);
        ++devices;
        c.reg[x86::Cpu::EAX] = 1;
        return 24u;
    });
    CHECK(call(d3d, 3, {onDevice, 0}) == 0 && devices > 0);

    // A device: light states, AMBIENT kept as DirectX 7's render state.
    const uint32_t desc = mem(108);
    cpu.write32(desc, 108);
    cpu.write32(desc + 4, 0x1 | 0x2 | 0x4);
    cpu.write32(desc + 8, 48);
    cpu.write32(desc + 12, 64);
    cpu.write32(desc + 104, 0x40 | 0x2000); // OFFSCREENPLAIN, 3DDEVICE
    CHECK(call(dd, 6, {desc, out, 0}) == 0);
    const uint32_t surface = cpu.read32(out);
    CHECK(call(d3d, 8, {guid("{84e63de0-46aa-11cf-816f-0000c020156e}"), surface, out, 0}) == 0);
    const uint32_t device = cpu.read32(out);
    const uint32_t hal = mem(252);
    const uint32_t hel = mem(252);
    CHECK(call(device, 3, {hal, hel}) == 0 && cpu.read32(hal) == 252 && cpu.read32(hel) == 252);
    CHECK(call(device, 24, {2, 0xff102030}) == 0); // SetLightState(AMBIENT)
    CHECK(call(device, 23, {2, out}) == 0 && cpu.read32(out) == 0xff102030);
    CHECK(call(device, 21, {139, out}) == 0 && cpu.read32(out) == 0xff102030); // GetRenderState(AMBIENT)
    CHECK(call(device, 24, {9, 0}) != 0);                                      // no such light state
    CHECK(call(device, 11, {out}) == 0 && cpu.read32(out) == d3d);             // GetDirect3D

    // A clipper of no window clips to the screen; one with a list, to that.
    CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreateClipper"), {0, out, 0}, r) && r == 0);
    const uint32_t clipper = cpu.read32(out);
    const uint32_t size = mem(4);
    CHECK(call(clipper, 3, {0, 0, size}) == 0 && cpu.read32(size) == 48); // GetClipList: the size
    const uint32_t list = mem(64);
    CHECK(call(clipper, 3, {0, list, size}) == 0 && cpu.read32(list + 8) == 1);
    CHECK(cpu.read32(list + 40) == uint32_t(process.screenWidth) &&
          cpu.read32(list + 44) == uint32_t(process.screenHeight));
    cpu.write32(list + 32, 10), cpu.write32(list + 36, 10), cpu.write32(list + 40, 30), cpu.write32(list + 44, 20);
    CHECK(call(clipper, 7, {list, 0}) == 0); // SetClipList
    const uint32_t within = mem(16);
    cpu.write32(within, 20), cpu.write32(within + 4, 0), cpu.write32(within + 8, 100), cpu.write32(within + 12, 100);
    cpu.write32(size, 64);
    CHECK(call(clipper, 3, {within, list, size}) == 0 && cpu.read32(list + 32) == 20 && cpu.read32(list + 40) == 30);
    cpu.write32(size, 40);
    CHECK(call(clipper, 3, {0, list, size}) == 0x8876019a); // DDERR_REGIONTOOSMALL
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.windows_media",
                                        {
                                            {"INI files", [](const stdfs::path &) { testProfiles(); }},
                                            {"regions", [](const stdfs::path &) { testRegions(); }},
                                            {"mmio", [](const stdfs::path &) { testMmio(); }},
                                            {"PulseEvent", [](const stdfs::path &) { testPulseEvent(); }},
                                            {"Direct3D 6", [](const stdfs::path &) { testDirect3D6(); }},
                                        });
