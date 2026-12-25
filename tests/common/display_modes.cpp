// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The display modes a hosted program is offered (docs/common/x86/windows.md,
// Display modes): the lists kept in order, the more of later monitors up to
// the desktop's, and the same sizes through EnumDisplaySettings, DirectDraw
// and Direct3D 8; without asking, the lists of the program's time.

#include "emulation/x86/display_modes.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

using x86::DisplayMode;

bool sorted(const std::vector<DisplayMode> &modes) {
    return std::is_sorted(modes.begin(), modes.end(), [](const DisplayMode &a, const DisplayMode &b) {
        return std::tie(a.bits, a.width, a.height) < std::tie(b.bits, b.width, b.height);
    });
}

bool has(const std::vector<DisplayMode> &modes, DisplayMode mode) {
    return std::find(modes.begin(), modes.end(), mode) != modes.end();
}

void testAdding() {
    // Windows 95's nine with XP's larger sizes: XP's fifteen, a depth at a time.
    std::vector<DisplayMode> modes = test::ComProgram().process.displayModes;
    CHECK(modes.size() == 9 && sorted(modes));
    std::vector<DisplayMode> larger;
    for (const int bits : {8, 16, 32})
        for (const auto &[w, h] : {std::pair{1280, 1024}, std::pair{1600, 1200}})
            larger.push_back({w, h, bits});
    x86::addDisplayModes(modes, larger);
    CHECK(modes.size() == 15 && sorted(modes));
    const int sizes[5][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 1024}, {1600, 1200}};
    for (size_t n = 0; n < modes.size() && n < 15; ++n) {
        const int bits = n / 5 == 0 ? 8 : n / 5 == 1 ? 16 : 32;
        CHECK((modes[n] == DisplayMode{sizes[n % 5][0], sizes[n % 5][1], bits}));
    }
    // None twice; and a list out of order (a host's, its own modes put
    // last) keeps its order, each added before the first after it.
    x86::addDisplayModes(modes, larger);
    CHECK(modes.size() == 15);
    std::vector<DisplayMode> host = {{640, 480, 8}, {640, 480, 16}, {854, 480, 8}};
    x86::addDisplayModes(host, {{1280, 720, 8}});
    CHECK((host == std::vector<DisplayMode>{{640, 480, 8}, {1280, 720, 8}, {640, 480, 16}, {854, 480, 8}}));
}

void testMore() {
    const std::vector<DisplayMode> offered = {{640, 480, 16}, {800, 600, 16}, {1024, 768, 16},
                                              {640, 480, 32}, {800, 600, 32}, {1024, 768, 32}};
    // No desktop: to 1920x1200, at both depths, in order.
    const std::vector<DisplayMode> plain = x86::moreDisplayModes(offered, std::nullopt);
    CHECK(sorted(plain) && plain.size() == 36);
    CHECK(has(plain, {1920, 1200, 16}) && has(plain, {1280, 720, 32}) && !has(plain, {2560, 1440, 32}));
    for (const DisplayMode &m : plain)
        CHECK(m.width <= 1920 && m.height <= 1200 && (m.bits == 16 || m.bits == 32));
    // A laptop's panel: its own size, nothing larger either way.
    const std::vector<DisplayMode> laptop = x86::moreDisplayModes(offered, DisplayMode{1366, 768, 32});
    CHECK(has(laptop, {1366, 768, 16}) && has(laptop, {1360, 768, 32}) && has(laptop, {1280, 720, 16}));
    for (const DisplayMode &m : laptop)
        CHECK(m.width <= 1366 && m.height <= 768);
    // A desktop too large for Direct3D 8 isn't offered itself; one in a
    // size of the list isn't twice.
    const std::vector<DisplayMode> large = x86::moreDisplayModes(offered, DisplayMode{5120, 2880, 32});
    CHECK(has(large, {3840, 2160, 32}) && !has(large, {5120, 2880, 32}));
    const std::vector<DisplayMode> common = x86::moreDisplayModes(offered, DisplayMode{1920, 1080, 32});
    CHECK(std::count(common.begin(), common.end(), DisplayMode{1920, 1080, 32}) == 1);
    // A desktop smaller than the VGA's adds nothing; a host's own modes and
    // depths stay.
    CHECK(x86::moreDisplayModes(offered, DisplayMode{600, 400, 16}) == offered);
    const std::vector<DisplayMode> host =
        x86::moreDisplayModes({{640, 480, 8}, {640, 480, 16}, {854, 480, 16}}, std::nullopt);
    CHECK(has(host, {854, 480, 16}) && has(host, {1600, 1200, 8}) && !has(host, {640, 480, 32}));
}

// A program's view of the display, through each library.
struct Views : test::ComProgram {
    x86::MediaLibraries media;
    explicit Views(x86::DisplayModeChoice modes)
        : media(process, [&] {
              x86::MediaLibraries::Machine machine;
              machine.directX8 = true;
              machine.displayModes = std::move(modes);
              return machine;
          }()) {}

    uint32_t user(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("USER32.dll", name), args, r));
        return r;
    }
    // EnumDisplaySettingsA's, by number.
    std::vector<DisplayMode> settings() {
        std::vector<DisplayMode> out;
        const uint32_t mode = memory(156);
        for (uint32_t n = 0; user("EnumDisplaySettingsA", {0, n, mode}) == 1; ++n)
            out.push_back({int(cpu.read32(mode + 108)), int(cpu.read32(mode + 112)), int(cpu.read32(mode + 104))});
        return out;
    }
    // DirectDraw's EnumDisplayModes, with each mode's pitch.
    std::vector<std::pair<DisplayMode, uint32_t>> directDraw(uint32_t &dd) {
        std::vector<std::pair<DisplayMode, uint32_t>> out;
        process.provideStdcall("test", "Mode", 2, [&out](x86::Cpu &c) {
            const uint32_t d = c.arg(0);
            out.push_back({{int(c.read32(d + 12)), int(c.read32(d + 8)), int(c.read32(d + 84))}, c.read32(d + 16)});
            return 1u;
        });
        const uint32_t out4 = memory(4);
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("DDRAW.dll", "DirectDrawCreate"), {0, out4, 0}, r) && r == 0);
        dd = cpu.read32(out4);
        CHECK(call(dd, "EnumDisplayModes", {0, 0, 77, process.provided("test", "Mode")}) == 0);
        return out;
    }
    // Direct3D 8's EnumAdapterModes: R5G6B5 as 16 bits, X8R8G8B8 as 32.
    std::vector<DisplayMode> direct3D8() {
        std::vector<DisplayMode> out;
        uint32_t d3d = 0;
        CHECK(!cpu.call(process.provided("D3D8.dll", "Direct3DCreate8"), {220}, d3d) && d3d);
        const uint32_t count = call(d3d, "GetAdapterModeCount", {0});
        const uint32_t mode = memory(16);
        for (uint32_t n = 0; n < count && n < 1000; ++n) {
            CHECK(call(d3d, "EnumAdapterModes", {0, n, mode}) == 0);
            out.push_back({int(cpu.read32(mode)), int(cpu.read32(mode + 4)), cpu.read32(mode + 12) == 23 ? 16 : 32});
        }
        return out;
    }
};

std::set<std::pair<int, int>> sizesAt(const std::vector<DisplayMode> &modes, int bits) {
    std::set<std::pair<int, int>> out;
    for (const DisplayMode &m : modes)
        if (m.bits == bits)
            out.insert({m.width, m.height});
    return out;
}

void testThroughEach() {
    Views more(x86::DisplayModeChoice{true, DisplayMode{1366, 768, 32}});
    const std::vector<DisplayMode> settings = more.settings();
    uint32_t dd = 0;
    const auto listed = more.directDraw(dd);
    std::vector<DisplayMode> drawn;
    uint32_t wide = 0; // 1366x768x16's pitch, its row of 2732 bytes rounded up
    for (const auto &[mode, pitch] : listed) {
        drawn.push_back(mode);
        CHECK(pitch == ((uint32_t(mode.width) * uint32_t(mode.bits / 8) + 7) & ~7u));
        if (mode == DisplayMode{1366, 768, 16})
            wide = pitch;
    }
    CHECK(wide == 2736);
    const std::vector<DisplayMode> d3d8 = more.direct3D8();
    CHECK(sorted(settings) && sorted(drawn) && d3d8 == drawn);
    CHECK(has(settings, {1366, 768, 8}) && has(drawn, {1366, 768, 16}) && has(d3d8, {1366, 768, 32}));
    for (const int bits : {16, 32})
        CHECK(sizesAt(settings, bits) == sizesAt(drawn, bits) && sizesAt(drawn, bits).size() == 7);
    // Chosen, the desktop takes it, and the primary has the pitch listed.
    CHECK(more.call(dd, "SetDisplayMode", {1366, 768, 16}) == 0 && more.process.screenWidth == 1366);
    const uint32_t desc = more.memory(108);
    more.cpu.write32(desc, 108);
    more.cpu.write32(desc + 4, 1);       // DDSD_CAPS
    more.cpu.write32(desc + 104, 0x200); // DDSCAPS_PRIMARYSURFACE
    const uint32_t out = more.memory(4);
    CHECK(more.call(dd, "CreateSurface", {desc, out, 0}) == 0);
    CHECK(more.call(more.cpu.read32(out), "GetSurfaceDesc", {desc}) == 0 && more.cpu.read32(desc + 16) == wide);

    // Not asked for: the lists of the program's time, nine and six.
    Views plain(x86::DisplayModeChoice{});
    CHECK(plain.settings().size() == 9);
    uint32_t dd2 = 0;
    CHECK(plain.directDraw(dd2).size() == 6 && plain.direct3D8().size() == 6);
    CHECK(plain.call(dd2, "SetDisplayMode", {1280, 720, 16}) != 0);
}

} // namespace

static const test::Suite kSuite("common.unit.display_modes",
                                {{"adding", [](const std::filesystem::path &) { testAdding(); }},
                                 {"more", [](const std::filesystem::path &) { testMore(); }},
                                 {"through each", [](const std::filesystem::path &) { testThroughEach(); }}});
