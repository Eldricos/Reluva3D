// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/port_bus.h"

namespace reluva::pc {

void PortBus::map(uint16_t first, uint32_t count, PortDevice *device) {
    for (uint32_t i = 0; i < count && first + i < _devices.size(); ++i)
        _devices[first + i] = device;
}

void PortBus::unmap(uint16_t first, uint32_t count) {
    map(first, count, nullptr);
}

uint32_t PortBus::in(uint16_t port, int size) {
    uint32_t value = 0;
    for (int i = 0; i < size; ++i) {
        const auto p = uint16_t(port + i); // a dword at FFFEh goes on to 0000h and 0001h
        if (beforeAccess)
            beforeAccess(p);
        PortDevice *d = _devices[p];
        value |= uint32_t(d ? d->in(p) : 0xff) << (8 * i);
    }
    return value;
}

void PortBus::out(uint16_t port, uint32_t value, int size) {
    for (int i = 0; i < size; ++i) {
        const auto p = uint16_t(port + i);
        if (beforeAccess)
            beforeAccess(p);
        if (PortDevice *d = _devices[p])
            d->out(p, uint8_t(value >> (8 * i)));
        if (afterWrite)
            afterWrite(p);
    }
}

} // namespace reluva::pc
