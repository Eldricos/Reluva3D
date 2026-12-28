// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/dciman.h"

#include "emulation/x86/com_values.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

// dciddi.h's results.
constexpr uint32_t kOk = 0;
constexpr uint32_t kFailGeneric = uint32_t(-1);
constexpr uint32_t kFailInvalidSurface = uint32_t(-3);
constexpr uint32_t kFailUnsupported = uint32_t(-4);
constexpr uint32_t kErrInvalidRect = uint32_t(-6);
constexpr uint32_t kErrOutOfMemory = uint32_t(-12);
constexpr uint32_t kPrimaryVisible = 0x10; // DCI_PRIMARY | DCI_VISIBLE

constexpr uint32_t kSurfaceInfoSize = 72; // DCISURFACEINFO
// DirectDraw's methods, by their places.
constexpr uint32_t kRelease = 2;
constexpr uint32_t kCreatePalette = 5;
constexpr uint32_t kCreateSurface = 6;
constexpr uint32_t kSetCooperativeLevel = 20;
constexpr uint32_t kLock = 25;
constexpr uint32_t kSetPalette = 31;
constexpr uint32_t kUnlock = 32;
constexpr uint32_t kSetEntries = 6;
constexpr uint32_t kDescSize = 108; // DDSURFACEDESC

struct Primary {
    uint32_t directDraw = 0;
    uint32_t surface = 0;
    uint32_t palette = 0; // on a screen of 8 bits
    int width = 0;        // the screen's when it was made, as the next two
    int height = 0;
    int bits = 0;
    uint32_t window = 0;          // whose part of the screen is shown
    std::vector<uint32_t> colors; // the palette's, when last set
};

} // namespace

struct DciMan::State {
    Win32Process &process;
    std::map<uint32_t, Primary> primaries; // by their DCISURFACEINFOs
    struct Watch {
        uint32_t window = 0;
        std::optional<std::array<int, 4>> area; // when last asked about
    };
    std::map<uint32_t, Watch> watches;
    uint32_t nextWatch = 0x5c000;

    explicit State(Win32Process &p) : process(p) {}

    uint32_t call(Cpu &c, uint32_t function, const std::vector<uint32_t> &arguments) const {
        uint32_t result = 0;
        if (Error error = c.call(function, arguments, result))
            c.abort(error.message);
        return result;
    }
    uint32_t function(Cpu &c, const char *dll, const char *name, const std::vector<uint32_t> &arguments) const {
        return call(c, process.standIn(dll, name), arguments);
    }
    uint32_t method(Cpu &c, uint32_t object, uint32_t index, std::vector<uint32_t> arguments) const {
        arguments.insert(arguments.begin(), object);
        return call(c, c.read32(c.read32(object) + 4 * index), arguments);
    }

    void release(Cpu &c, const Primary &p) const {
        for (const uint32_t each : {p.palette, p.surface, p.directDraw})
            if (each)
                method(c, each, kRelease, {});
    }
    // The colours the program last realized, for an 8-bit screen's values.
    void takePalette(Cpu &c, Primary &p) const {
        const std::vector<uint32_t> &entries = process.systemPalette();
        const uint32_t count = std::min<uint32_t>(uint32_t(entries.size()), 256);
        if (!p.palette || !count || entries == p.colors)
            return;
        p.colors = entries;
        const uint32_t at = process.memory().alloc(4 * count);
        if (!at)
            return;
        for (uint32_t i = 0; i < count; ++i)
            c.write32(at + 4 * i, entries[i]);
        method(c, p.palette, kSetEntries, {0, 0, count, at});
        process.memory().free(at);
    }

    uint32_t createPrimary(Cpu &c, uint32_t out) {
        if (!c.valid(out, 4))
            return kFailGeneric;
        c.write32(out, 0);
        if (!process.provides("DDRAW.dll", "DirectDrawCreate"))
            return kFailUnsupported;
        const uint32_t block = process.memory().alloc(kDescSize + 4 + 4 * 256);
        const uint32_t info = process.memory().alloc(kSurfaceInfoSize);
        Primary p;
        const uint32_t result = block && info ? makePrimary(c, p, info, block, block + kDescSize) : kErrOutOfMemory;
        if (block)
            process.memory().free(block);
        if (result != kOk) {
            release(c, p);
            if (info)
                process.memory().free(info);
            return result;
        }
        primaries[info] = p;
        c.write32(out, info);
        return kOk;
    }
    // Fills `p` and its DCISURFACEINFO. At `desc` there's room for a
    // DDSURFACEDESC, and at `scratch` for a pointer and 256 entries.
    uint32_t makePrimary(Cpu &c, Primary &p, uint32_t info, uint32_t desc, uint32_t scratch) const {
        const auto clear = [&c, desc] {
            for (uint32_t i = 0; i < kDescSize; i += 4)
                c.write32(desc + i, 0);
            c.write32(desc, kDescSize);
        };
        if (function(c, "DDRAW.dll", "DirectDrawCreate", {0, scratch, 0}))
            return kFailGeneric;
        p.directDraw = c.read32(scratch);
        clear();
        c.write32(desc + 4, 0x1);     // DDSD_CAPS
        c.write32(desc + 104, 0x200); // DDSCAPS_PRIMARYSURFACE
        if (method(c, p.directDraw, kCreateSurface, {desc, scratch, 0}))
            return kErrOutOfMemory;
        p.surface = c.read32(scratch);
        clear();
        if (method(c, p.surface, kLock, {0, desc, 0, 0}))
            return kFailGeneric;
        method(c, p.surface, kUnlock, {0});
        p.width = process.screenWidth;
        p.height = process.screenHeight;
        p.bits = process.screenBits;
        const uint32_t bits = c.read32(desc + 84); // the pixel format's
        if (bits == 8) {
            for (uint32_t i = 0; i < 256; ++i)
                c.write32(scratch + 4 + 4 * i, i * 0x010101);
            if (!method(c, p.directDraw, kCreatePalette, {0x44, scratch + 4, scratch, 0})) { // 8 bits, all of them
                p.palette = c.read32(scratch);
                method(c, p.surface, kSetPalette, {p.palette});
            }
        }
        const std::array<uint32_t, 3> masks{c.read32(desc + 88), c.read32(desc + 92), c.read32(desc + 96)};
        const bool usual = bits != 16 || masks[1] == 0x3e0; // BI_RGB's 16 bits are 5-5-5
        const std::array<uint32_t, 18> fields{
            kSurfaceInfoSize,
            kPrimaryVisible,
            usual ? 0u : 3u, // BI_RGB, BI_BITFIELDS
            bits == 8 ? 0 : masks[0],
            bits == 8 ? 0 : masks[1],
            bits == 8 ? 0 : masks[2],
            c.read32(desc + 12),
            c.read32(desc + 8),
            c.read32(desc + 16), // the bytes from a row to the one below
            bits,
            c.read32(desc + 36), // the pixels
            0,                   // the selector: none, as they're in the program's own memory
            0,
            0,
            0,
            process.standIn("DCIMAN32.dll", kBeginAccess),
            process.standIn("DCIMAN32.dll", "DCIEndAccess"),
            process.standIn("DCIMAN32.dll", "DCIDestroy"),
        };
        for (uint32_t i = 0; i < fields.size(); ++i)
            c.write32(info + 4 * i, fields[i]);
        return kOk;
    }

    uint32_t beginAccess(Cpu &c, uint32_t info, int64_t left, int64_t top, int64_t right, int64_t bottom) {
        const auto it = primaries.find(info);
        if (it == primaries.end())
            return kFailInvalidSurface;
        Primary &p = it->second;
        // A display mode changed since: the program is to make another.
        if (p.width != process.screenWidth || p.height != process.screenHeight || p.bits != process.screenBits)
            return kFailInvalidSurface;
        if (left < 0 || top < 0 || right < left || bottom < top || right > p.width || bottom > p.height)
            return kErrInvalidRect;
        // DirectDraw shows a window's part of the screen, and nothing says
        // which window a program with DCI draws in but which is in front.
        if (const uint32_t window = function(c, "USER32.dll", "GetForegroundWindow", {}); window != p.window) {
            p.window = window;
            method(c, p.directDraw, kSetCooperativeLevel, {window, 0x8}); // DDSCL_NORMAL
        }
        return kOk;
    }
    // What was drawn shown.
    void endAccess(Cpu &c, uint32_t info) {
        const auto it = primaries.find(info);
        if (it == primaries.end())
            return;
        takePalette(c, it->second);
        method(c, it->second.surface, kUnlock, {0});
    }
    void destroy(Cpu &c, uint32_t info) {
        const auto it = primaries.find(info);
        if (it == primaries.end())
            return;
        const Primary p = it->second;
        primaries.erase(it);
        release(c, p);
        process.memory().free(info);
    }

    // An RGNDATA of one rectangle, or none: the bytes written, or needed if there's no `out`.
    static uint32_t region(Cpu &c, const std::optional<std::array<int, 4>> &area, uint32_t size, uint32_t out) {
        const uint32_t count = area && (*area)[2] > 0 && (*area)[3] > 0 ? 1 : 0;
        const uint32_t needed = 32 + 16 * count;
        if (!out)
            return needed;
        if (size < needed || !c.valid(out, needed))
            return 0;
        std::array<uint32_t, 4> rect{};
        if (count)
            rect = {uint32_t((*area)[0]), uint32_t((*area)[1]), uint32_t((*area)[0] + (*area)[2]),
                    uint32_t((*area)[1] + (*area)[3])};
        const std::array<uint32_t, 4> header{32, 1, count, 16 * count}; // RDH_RECTANGLES
        for (uint32_t i = 0; i < 4; ++i) {
            c.write32(out + 4 * i, header[i]);
            c.write32(out + 16 + 4 * i, rect[i]);
            if (count)
                c.write32(out + 32 + 4 * i, rect[i]);
        }
        return needed;
    }

    // DCISURFACEINFO's BeginAccess, which the library itself has under no name.
    static constexpr const char *kBeginAccess = "(BeginAccess)";
};

DciMan::~DciMan() = default;

DciMan::DciMan(Win32Process &process) : _s(std::make_unique<State>(process)) {
    State *s = _s.get();
    const auto provide = [&process](const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
        process.provideStdcall("DCIMAN32.dll", name, args, std::move(fn));
    };
    provide("DCIOpenProvider", 0, [s](Cpu &c) { return s->function(c, "USER32.dll", "GetDC", {0}); });
    provide("DCICloseProvider", 1, [s](Cpu &c) { return s->function(c, "USER32.dll", "ReleaseDC", {0, c.arg(0)}); });
    provide("DCICreatePrimary", 2,
            [s](Cpu &c) { return c.arg(0) ? s->createPrimary(c, c.arg(1)) : uint32_t(kFailGeneric); });
    provide("DCIBeginAccess", 5, [s](Cpu &c) { // (surface, x, y, width, height)
        const int64_t x = int32_t(c.arg(1));
        const int64_t y = int32_t(c.arg(2));
        return s->beginAccess(c, c.arg(0), x, y, x + int32_t(c.arg(3)), y + int32_t(c.arg(4)));
    });
    provide(State::kBeginAccess, 2, [s](Cpu &c) { // (surface, RECT*)
        const uint32_t r = c.arg(1);
        if (!c.valid(r, 16))
            return uint32_t(kErrInvalidRect);
        return s->beginAccess(c, c.arg(0), int32_t(c.read32(r)), int32_t(c.read32(r + 4)), int32_t(c.read32(r + 8)),
                              int32_t(c.read32(r + 12)));
    });
    provide("DCIEndAccess", 1, [s](Cpu &c) {
        s->endAccess(c, c.arg(0));
        return 0u;
    });
    provide("DCIDestroy", 1, [s](Cpu &c) {
        s->destroy(c, c.arg(0));
        return 0u;
    });
    // The card has the primary surface alone, as DirectDraw's has no
    // overlays: the rest fails, and a program does without. The last
    // argument is where the surface would go.
    for (const auto &[name, args] : {std::pair("DCICreateOffscreen", 10), std::pair("DCICreateOverlay", 3)})
        provide(name, args, [out = args - 1](Cpu &c) {
            put32(c, c.arg(out), 0);
            return uint32_t(kFailUnsupported);
        });
    for (const auto &[name, args] :
         {std::pair("DCIEnum", 5), std::pair("DCISetSrcDestClip", 4), std::pair("DCIDraw", 1),
          std::pair("DCISetClipList", 2), std::pair("DCISetDestination", 3)})
        provide(name, args, [](Cpu &) { return uint32_t(kFailUnsupported); });

    provide("GetWindowRegionData", 3, [s](Cpu &c) { // (window, size, RGNDATA*)
        return State::region(c, s->process.clientArea(c.arg(0)), c.arg(1), c.arg(2));
    });
    provide("GetDCRegionData", 3, [s](Cpu &c) { // (dc, size, RGNDATA*)
        const uint32_t window = s->function(c, "USER32.dll", "WindowFromDC", {c.arg(0)});
        const std::array<int, 4> screen{0, 0, s->process.screenWidth, s->process.screenHeight};
        return State::region(c, window ? s->process.clientArea(window) : screen, c.arg(1), c.arg(2));
    });
    provide("WinWatchOpen", 1, [s](Cpu &c) {
        const auto area = s->process.clientArea(c.arg(0));
        if (!area)
            return 0u;
        const uint32_t handle = s->nextWatch++;
        s->watches[handle] = {c.arg(0), area};
        return handle;
    });
    provide("WinWatchClose", 1, [s](Cpu &c) {
        s->watches.erase(c.arg(0));
        return 0u;
    });
    provide("WinWatchGetClipList", 4, [s](Cpu &c) { // (watch, RECT*, size, RGNDATA*)
        const auto it = s->watches.find(c.arg(0));
        if (it == s->watches.end())
            return 0u;
        const auto area = s->process.clientArea(it->second.window);
        it->second.area = area;
        if (area && c.valid(c.arg(1), 16))
            for (uint32_t i = 0; i < 4; ++i)
                c.write32(c.arg(1) + 4 * i, uint32_t((*area)[i % 2] + (i > 1 ? (*area)[i] : 0)));
        return State::region(c, area, c.arg(2), c.arg(3));
    });
    provide("WinWatchDidStatusChange", 1, [s](Cpu &c) {
        const auto it = s->watches.find(c.arg(0));
        return it != s->watches.end() && s->process.clientArea(it->second.window) != it->second.area ? 1u : 0u;
    });
    provide("WinWatchNotify", 3, [](Cpu &) { return 0u; }); // it can still ask
}

} // namespace reluva::x86
