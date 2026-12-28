// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/multimedia_device.h"

#include "emulation/x86/win32.h"

#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kCallbackMask = 0x70000;
constexpr uint32_t kCallbackWindow = 0x10000;
constexpr uint32_t kCallbackFunction = 0x30000;
constexpr uint32_t kCallbackEvent = 0x50000;

} // namespace

bool DeviceCallback::set(uint32_t flags, uint32_t callback, uint32_t user) {
    kind = flags & kCallbackMask;
    target = callback;
    instance = user;
    return !kind || (callback && (kind == kCallbackWindow || kind == kCallbackFunction || kind == kCallbackEvent));
}

void DeviceMessages::post(Cpu &cpu, const DeviceCallback &callback, uint32_t device, uint32_t message,
                          uint32_t header) {
    if (!callback.kind)
        return;
    _messages.push_back({callback, device, message, header});
    if (!_process.hostThreads())
        deliver(cpu);
}

void DeviceMessages::deliver(Cpu &cpu) {
    while (!_messages.empty()) {
        const Message m = std::exchange(_messages.front(), {});
        _messages.pop_front();
        if (m.callback.kind == kCallbackFunction) {
            uint32_t ignored = 0;
            if (Error error =
                    cpu.call(m.callback.target, {m.device, m.message, m.callback.instance, m.header, 0}, ignored))
                cpu.abort(error.message);
        } else if (m.callback.kind == kCallbackWindow) {
            _process.postMessage(m.callback.target, m.message, m.device, m.header);
        } else {
            _process.setEvent(m.callback.target);
        }
    }
}

void DeviceMessages::start(Cpu &cpu) {
    if (_started || !_process.hostThreads())
        return;
    _started = true;
    _process.createThread(
        [this, &cpu] {
            const auto ready = [this] { return !_messages.empty() || (due && due()); };
            while (_process.wait(ready, 0xffffffff) && !_process.ending()) {
                if (work)
                    work(cpu);
                deliver(cpu);
            }
            return 0u;
        },
        false, _name);
}

const char *multimediaErrorText(uint32_t error) {
    switch (error) {
    case 0:
        return "There was no error.";
    case 2:
        return "There is no such device.";
    case 4:
        return "The device is in use.";
    case 5:
        return "The device handle isn't valid.";
    case 6:
        return "There is no driver for the device.";
    case 8:
        return "The device doesn't support this.";
    case 10:
        return "A flag isn't valid.";
    case 11:
        return "A parameter isn't valid.";
    case 32:
        return "The device can't play this wave format.";
    case 33:
    case 65:
        return "The device is still playing.";
    case 34:
    case 64:
        return "The buffer's header hasn't been prepared.";
    default:
        return "There was an error.";
    }
}

} // namespace reluva::x86
