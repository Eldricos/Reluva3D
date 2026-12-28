// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"
#include "emulation/pc/vga.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

namespace reluva::pc {

/**
 * The PCjr's and the Tandy 1000's video (docs/common/pc/tandy-video.md):
 * CGA's text and graphics modes and their own 16-colour ones, its
 * memory the processor's, in 16K pages at the top of conventional
 * memory. The page register at 3DFh picks the page the processor sees
 * at B8000h (32K) and the page shown; the video gate array's palette
 * gives each pixel one of CGA's 16 colours. The Tandy's gate array is at
 * 3DAh and 3DEh, with CGA's mode and colour registers at 3D8h and 3D9h;
 * the PCjr's takes its register and value in turn at 3DAh.
 */
class TandyVideo : public PortDevice {
public:
    struct Settings {
        bool pcjr = false;
        uint32_t pagesAt = 0x80000; // page 0, in the processor's memory; 8 pages of 16K
    };
    /** What the screen shows. */
    enum class Kind : uint8_t {
        kText,     // 40 or 80 characters, 8 by 8
        kFour,     // 320 by 200, 4 colours (CGA's modes 4 and 5)
        kTwo,      // 640 by 200, 2 colours (mode 6)
        kLow16,    // 160 by 200, 16 colours (mode 8)
        kMedium16, // 320 by 200, 16 colours (mode 9)
        kHigh4,    // 640 by 200, 4 colours (mode 0Ah)
    };
    static constexpr uint32_t kPageBytes = 0x4000;
    static constexpr uint32_t kWindow = 0xb8000;
    static constexpr uint32_t kWindowBytes = 0x8000;

    TandyVideo(Scheduler &scheduler, const Settings &settings);
    TandyVideo(const TandyVideo &) = delete;
    TandyVideo &operator=(const TandyVideo &) = delete;

    /** The processor's memory (not owned), which holds the pages. */
    void attach(std::span<uint8_t> memory) { _memory = memory; }
    void map(PortBus &bus);

    /** Sets a BIOS mode as the machine's BIOS programs it: 0-6, 8, 9, 0Ah; 7 is mode 3. The page is cleared unless `keep`. */
    void setMode(uint8_t mode, bool keep = false);
    Kind kind() const;

    /** The window at B8000h: where `offset` (below 32K) is in the processor's memory, by the processor's page. */
    uint32_t windowAddress(uint32_t offset) const;
    /** The page register's pages, 0-7. */
    int crtPage() const { return _pages & 7; }
    int cpuPage() const { return _pages >> 3 & 7; }
    void setPages(int crt, int cpu);
    /** A palette register (0-15) set to one of CGA's colours, and the border, as 10h's 10h sets them. */
    void setPalette(int index, uint8_t colour);
    void setBorder(uint8_t colour) { _gate[2] = colour & 0x0f; }
    uint8_t palette(int index) const { return _gate[size_t(0x10 + index)]; }
    /** 10h's 0Bh: BH 0, the background (mode 6: the foreground), its bit 4 the intensity; BH 1, the palette. */
    void cgaPalette(uint8_t bh, uint8_t bl);

    /** What the screen shows now, in CGA's 16 colours; blank with the video off. */
    Vga::Frame frame() const;
    /** At each vertical retrace's start. */
    std::function<void()> onFrame;
    uint64_t frames() const { return _frames; }
    /** 59.92 frames a second: 262 lines of 912 of the master clock's cycles *(inferred)*. */
    static constexpr uint32_t kLineCycles = 912;
    static constexpr uint32_t kLines = 262;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    void scheduleFrame();
    void frameDue(); // the retrace's event
    void colourSelect(uint8_t value);
    uint32_t pageAddress(int page, bool wide) const;
    bool wide() const;
    void textFrame(Vga::Frame &f, uint32_t base) const;

    Scheduler &_scheduler;
    Settings _settings;
    std::span<uint8_t> _memory;
    std::optional<Scheduler::Id> _frameEvent;
    uint64_t _frames = 0;

    std::array<uint8_t, 0x12> _crtc{};
    uint8_t _crtcIndex = 0;
    std::array<uint8_t, 0x20> _gate{}; // the gate array's registers; 10h-1Fh the palette
    uint8_t _gateIndex = 0;
    bool _gateData = false;    // the PCjr's flip-flop: the next write to 3DAh is a value
    uint8_t _modeSelect = 0;   // 3D8h, the Tandy's
    uint8_t _pages = 0x3f;     // 3DFh: bits 0-2 the page shown, 3-5 the processor's, 6-7 the address mode
    uint8_t _colourSelect = 0; // CGA's 3D9h, as the Tandy has it and the BIOS keeps it on both
};

} // namespace reluva::pc
