// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::pc {

/** A device at some of the bus's ports, as an 8-bit ISA card is: a byte at a time. */
class PortDevice {
public:
    virtual ~PortDevice() = default;
    virtual uint8_t in(uint16_t port) = 0;
    virtual void out(uint16_t port, uint8_t value) = 0;
};

/**
 * The PC's 64K I/O ports, each given to a device or to none
 * (docs/common/pc/devices.md#the-port-bus). A 16- or 32-bit access is
 * taken as bytes at the port and the ones after it, lowest first, as the
 * ISA bus splits one for an 8-bit card; a port no device has reads 0xff
 * and takes writes to nowhere, as an empty bus does.
 */
class PortBus : public x86::Cpu::PortBus {
public:
    /** Gives ports `first` to `first + count - 1` to `device` (not owned), over whatever had them. */
    void map(uint16_t first, uint32_t count, PortDevice *device);
    /** Takes ports `first` to `first + count - 1` from whatever had them. */
    void unmap(uint16_t first, uint32_t count);
    PortDevice *deviceAt(uint16_t port) const { return _devices[port]; }
    /**
     * Called before each access, with its port: for the machine to bring
     * its devices' time up to the processor's first.
     */
    std::function<void(uint16_t port)> beforeAccess;
    /** Called after each write, with its port. */
    std::function<void(uint16_t port)> afterWrite;

    uint32_t in(uint16_t port, int size) override;
    void out(uint16_t port, uint32_t value, int size) override;

private:
    // On the heap: 512 KB in place put half a Windows thread's stack under
    // every machine made in a function.
    std::vector<PortDevice *> _devices = std::vector<PortDevice *>(0x10000);
};

} // namespace reluva::pc
