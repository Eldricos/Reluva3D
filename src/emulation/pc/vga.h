// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace reluva::pc {

/**
 * A VGA with VBE 2.0's 256-colour and direct-colour modes (docs/common/pc/vga.md): its
 * registers at 3C0h-3CFh and 3D4h, 3D5h and 3DAh, the DAC, the retrace a
 * program waits for, and the picture, from chained 256-colour memory at
 * A0000h (mode 13h) or a VBE mode's, banked through that window or
 * linear, from its four planes (Mode X and the 16-colour modes), or a
 * text mode's characters drawn with its font
 * (docs/common/pc/text-mode.md). Chained, its memory is the processor's: the window at
 * A0000h and the card's own at a linear address the machine keeps for
 * it. Planar, the window is the planes', which the processor reaches
 * through planarLoad and planarStore.
 */
class Vga : public PortDevice {
public:
    struct Settings {
        uint32_t linearAddress = 0xe00000; // the card's memory, in the processor's
        uint32_t memoryBytes = 2u << 20;
    };
    /** What the screen shows. */
    enum class Kind : uint8_t {
        kText,      // a text mode: characters and attributes at B8000h (B0000h in mode 7)
        kChained,   // 256 colours at A0000h, chain 4 (mode 13h and its kind)
        kUnchained, // 256 colours in planes (Mode X): mode 13h with chain 4 off
        kBanked,    // a VBE mode through the 64K window at A0000h
        kLinear,    // a VBE mode in the card's memory
        kPlanar,    // the EGA's and VGA's 16-colour modes (0Dh, 0Eh, 10h and 12h), and 11h's 2
        kCga,       // CGA's graphics modes (4-6), at B8000h
        kOther,     // mode 0Fh, monochrome graphics: not supported
    };
    /**
     * A picture: indices to its colours, row by row, or in a direct-colour
     * mode its red, green and blue bytes in `direct` and no indices.
     */
    struct Frame {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> pixels;
        std::array<std::array<uint8_t, 3>, 256> colours{}; // the DAC's, 8 bits each
        std::vector<uint8_t> direct;
        /** As red, green and blue bytes, row by row. */
        std::vector<uint8_t> rgb() const;
        /** Nothing shown: a mode not drawn, or the screen off. */
        bool empty() const { return pixels.empty() && direct.empty(); }
    };

    Vga(Scheduler &scheduler, const Settings &settings);
    Vga(const Vga &) = delete;
    Vga &operator=(const Vga &) = delete;

    /** The processor's memory (not owned), which holds the window and the card's memory. */
    void attach(std::span<uint8_t> memory) { _memory = memory; }
    /** Puts its ports on `bus`. */
    void map(PortBus &bus);

    /**
     * Sets a BIOS mode as the VGA BIOS programs it: 13h, the 16-colour
     * modes 0Dh, 0Eh, 10h and 12h, 11h, CGA's 4-6, the text modes 0-3 and
     * 7; the others are kOther. Memory is cleared unless `keep`.
     */
    void setMode(uint8_t mode, bool keep = false);
    /**
     * Sets a VBE mode of `width` by `height`, banked or linear, of 8 bits
     * a pixel (256 colours) or 15, 16 or 24 (direct colour).
     */
    void setVbeMode(int width, int height, int bits, bool linear, bool keep = false);
    /** A VBE mode's bits a pixel; 8 in the VGA's own modes. */
    int bits() const { return _bits; }
    /** kUnchained for a chained mode whose chain 4 a program turned off. */
    Kind kind() const;
    /**
     * Whether the window at A0000h is the planes' now: a graphics mode with
     * chain 4 off. The processor's loads and stores there are then
     * planarLoad's and planarStore's, through the latches.
     */
    bool planar() const { return _planar; }
    /** Called when planar() changes, for the machine to give the window to the planes or take it back. */
    std::function<void(bool planar)> onPlanar;
    /** A read of the window at `offset` (below 64K): the latches loaded, the read mode's byte. */
    uint8_t planarLoad(uint32_t offset);
    /** A write at `offset`: the write mode's bytes, to the planes the map mask enables. */
    void planarStore(uint32_t offset, uint8_t value);
    /** Plane `plane`'s 64K, as the display reads them. */
    std::span<const uint8_t> plane(int plane) const {
        return std::span<const uint8_t>(_planes).subspan(size_t(plane) * kPlaneBytes, kPlaneBytes);
    }
    static constexpr uint32_t kPlaneBytes = 0x10000;
    /**
     * Puts characters in the character generator's first block, as the
     * BIOS's 11h loads them: `glyphs` holds `height` bytes a character,
     * from `first` on. The cell's height is the CRTC's, apart.
     */
    void loadFont(int first, std::span<const uint8_t> glyphs, int height);
    /** The character generator's first block: 32 bytes a character. */
    std::span<const uint8_t> font() const { return _font; }

    /** The 64K bank at the window (VBE's 4F05h); false in a mode that has none. */
    bool setBank(uint32_t bank);
    uint32_t bank() const { return _bank; }
    /** A VBE mode's line in bytes (4F06h), and the first pixel shown (4F07h). */
    void setScanLine(uint32_t bytes);
    uint32_t scanLine() const { return _scanLine; }
    void setDisplayStart(uint32_t x, uint32_t y);
    uint32_t displayX() const;
    uint32_t displayY() const;
    /** The first byte shown, in the card's memory. */
    uint32_t displayAddress() const { return _start; }
    /** The DAC's colour `index`, 6 bits each, set and read as by its ports. */
    void setColour(uint8_t index, uint8_t red, uint8_t green, uint8_t blue);
    std::array<uint8_t, 3> colour(uint8_t index) const { return _dac[index]; }
    uint32_t memoryBytes() const { return _settings.memoryBytes; }
    uint32_t linearAddress() const { return _settings.linearAddress; }

    /** What the screen shows now; blank (no pixels) for a mode not drawn, or the screen off. */
    Frame frame() const;
    /** The shape of the screen it's shown on: a 4:3 tube, in every mode. */
    static constexpr int kAspectWidth = 4;
    static constexpr int kAspectHeight = 3;
    /** Frames a second at the mode's timing, as a ratio. */
    double refreshRate() const;
    /** Called at each vertical retrace's start: for the machine to show frame(). */
    std::function<void()> onFrame;
    /** Frames begun since the start. */
    uint64_t frames() const { return _frames; }

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** A mode's timing, in dots of its pixel clock. */
    struct Timing {
        uint32_t pixelClock;
        uint32_t horizontalTotal;
        uint32_t horizontalDisplay;
        uint32_t verticalTotal;
        uint32_t verticalDisplay;
        uint32_t retraceStart; // the vertical sync, in lines
        uint32_t retraceEnd;
    };

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    void setTiming(const Timing &timing);
    void scheduleFrame();
    void frameDue(); // the retrace's event
    uint64_t dots() const;
    void flushWindow();
    void loadWindow();
    void clear();
    std::span<uint8_t> window() const;
    std::span<uint8_t> cardMemory() const;

    Scheduler &_scheduler;
    Settings _settings;
    std::span<uint8_t> _memory;
    Kind _kind = Kind::kText;
    Timing _timing{};
    uint64_t _timingFrom = 0; // the cycle its timing started at
    std::optional<Scheduler::Id> _frameEvent;
    uint64_t _frames = 0;

    void textFrame(Frame &f) const;
    void planarFrame(Frame &f) const;
    void cgaFrame(Frame &f) const;
    uint8_t paletteIndex(int colour) const;
    void updatePlanar();

    std::vector<uint8_t> _planes = std::vector<uint8_t>(4 * kPlaneBytes); // plane 0's 64K, then 1's, 2's and 3's
    std::array<uint8_t, 4> _latch{};
    bool _planar = false;

    std::array<uint8_t, 256 * 32> _font{}; // plane 2's first block, as the VGA reads its characters
    std::array<uint8_t, 0x19> _crtc{};
    std::array<uint8_t, 5> _sequencer{};
    std::array<uint8_t, 9> _graphics{};
    std::array<uint8_t, 0x15> _attribute{};
    uint8_t _crtcIndex = 0;
    uint8_t _sequencerIndex = 0;
    uint8_t _graphicsIndex = 0;
    uint8_t _attributeIndex = 0; // with its bit 5, the palette's address source
    bool _attributeData = false; // the flip-flop: the next write to 3C0h is data
    uint8_t _misc = 0;

    std::array<std::array<uint8_t, 3>, 256> _dac{};
    uint8_t _writeIndex = 0;
    uint8_t _readIndex = 0;
    uint8_t _writePart = 0;
    uint8_t _readPart = 0;
    std::array<uint8_t, 3> _writing{};
    bool _reading = false; // the DAC's state, as 3C7h gives it
    uint8_t _pelMask = 0xff;

    int _width = 0; // a VBE mode's
    int _height = 0;
    int _bits = 8;
    uint32_t _bank = 0;
    uint32_t _scanLine = 0;
    uint32_t _start = 0;    // the first byte shown
    uint8_t _startHigh = 0; // the CRTC's register 19h, Reluva's own: the start's bits 18-25
    void startFromCrtc();
    void directFrame(Frame &f, std::span<const uint8_t> memory) const;
};

} // namespace reluva::pc
