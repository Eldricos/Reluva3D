// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/port_bus.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reluva::pc {

/**
 * The AT's two 8237A DMA controllers and their page registers
 * (docs/common/pc/sound-blaster.md#the-dma): channels 0 to 3 move bytes, at 00h-0Fh; 4 to 7
 * move words, at C0h-DEh, 4 the cascade from the first; the pages at
 * 80h-8Fh.
 *
 * A device moves its data when it wants it (read() or write()), as much as
 * it asks for at once: the transfer's time is the device's to keep. The
 * addresses and counts a program reads back are where the transfers have
 * got to. On the processor's thread only.
 */
class Dma : public PortDevice {
public:
    /** Puts it on the bus: 00h-0Fh, C0h-DEh and 80h-8Fh. */
    void map(PortBus &bus);
    /** The memory it moves data to and from (not owned): the processor's. */
    void setMemory(std::span<uint8_t> memory) { _memory = memory; }

    /**
     * Up to `bytes` from memory, for `channel`'s device, as a read
     * transfer: none while the channel is masked or set for another kind of
     * transfer; it stops at the terminal count, unless the channel
     * auto-initialises, when it starts again from its base. A word
     * channel moves whole words: `bytes` is rounded down to them.
     * @return the bytes moved
     */
    size_t read(int channel, uint8_t *to, size_t bytes);
    /** Up to `bytes` into memory, as a write transfer, as read() moves them. */
    size_t write(int channel, const uint8_t *from, size_t bytes);
    /** Whether `channel` is masked: its device can't move anything. */
    bool masked(int channel) const;
    /** Bytes left before `channel`'s terminal count; 0 once it's reached and not auto-initialising. */
    size_t remaining(int channel) const;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    struct Channel {
        uint16_t baseAddress = 0;
        uint16_t baseCount = 0;
        uint16_t address = 0;
        uint16_t count = 0;
        uint8_t mode = 0; // bits 2-3 the transfer, 4 auto-initialise, 5 the address down, 6-7 the mode
        bool masked = true;
        bool ended = false; // the terminal count reached, not auto-initialising
    };
    struct Controller {
        std::array<Channel, 4> channels{};
        bool flipFlop = false; // the high byte next
        uint8_t command = 0;
        uint8_t status = 0; // bits 0-3 each channel's terminal count since the status was read
        uint8_t temporary = 0;
    };

    // A read transfer to `to`, or a write transfer from `from`: one of them null.
    size_t move(int channel, uint8_t *to, const uint8_t *from, size_t bytes);
    void controllerOut(Controller &c, int index, uint8_t value);
    uint8_t controllerIn(Controller &c, int index);

    std::array<Controller, 2> _controllers{};
    std::array<uint8_t, 16> _pages{}; // 80h-8Fh, each a latch: the channels' pages among them
    std::span<uint8_t> _memory;
};

} // namespace reluva::pc
