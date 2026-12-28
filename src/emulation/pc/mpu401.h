// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <vector>

namespace reluva::pc {

/**
 * Roland's MPU-401 as a program sees it in UART mode
 * (docs/common/pc/mpu401.md): its data port at the base and its status
 * and command port at base+1. The bytes a program writes in UART mode go
 * out as MIDI messages, each at the scheduler's cycle it was written at;
 * the intelligent mode's commands are acknowledged and do nothing else.
 * On the processor's thread only.
 */
class Mpu401 : public PortDevice {
public:
    struct Settings {
        uint16_t base = 0x330;
    };

    Mpu401(Scheduler &scheduler, const Settings &settings);
    Mpu401(const Mpu401 &) = delete;
    Mpu401 &operator=(const Mpu401 &) = delete;

    /** Puts its two ports on the bus. */
    void map(PortBus &bus);
    const Settings &settings() const { return _settings; }
    bool uart() const { return _uart; }

    /** A channel message: its status byte in bits 0-7, then its data bytes. */
    std::function<void(uint64_t cycle, uint32_t message)> onMessage;
    /** A system exclusive message, from its F0h to its F7h. */
    std::function<void(uint64_t cycle, std::vector<uint8_t> message)> onExclusive;
    /** Called with an intelligent mode command it only acknowledges, once each. */
    std::function<void(uint8_t command)> onUnsupported;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    void command(uint8_t value);
    void midi(uint8_t value);

    Scheduler &_scheduler;
    Settings _settings;
    bool _uart = false;
    std::deque<uint8_t> _replies; // what the program reads from the data port
    uint8_t _last = 0xfe;         // read again when there's nothing new
    std::vector<uint8_t> _told;   // commands named already

    // The MIDI stream: the message being put together.
    uint8_t _status = 0; // running status; 0 for none
    std::vector<uint8_t> _data;
    bool _exclusive = false;
    std::vector<uint8_t> _exclusiveBytes;
};

} // namespace reluva::pc
