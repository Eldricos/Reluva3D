// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Raw input among the XP-era calls (Win32Process::provideXpCalls): the
// mouse's motion and the keyboard's keys as WM_INPUT, for games that read
// the mouse unaccelerated or the keys without the window's messages. The
// structures and their layouts are winuser.h's, their meaning Microsoft's
// raw input pages. There's one mouse and one keyboard, the input the
// engine passes on (Win32Process::RawInput).

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kWmInput = 0x00ff;
constexpr uint32_t kWmKeyDown = 0x0100;
constexpr uint32_t kWmKeyUp = 0x0101;
constexpr uint32_t kTypeMouse = 0; // RIM_TYPEMOUSE
constexpr uint32_t kTypeKeyboard = 1;
constexpr uint32_t kMouseDevice = 0x00010041; // the devices' handles
constexpr uint32_t kKeyboardDevice = 0x00010043;
constexpr uint32_t kHeaderSize = 16;           // RAWINPUTHEADER
constexpr uint32_t kDeviceSize = 12;           // RAWINPUTDEVICE
constexpr uint32_t kRemove = 0x1;              // RIDEV_REMOVE
constexpr uint32_t kNoLegacy = 0x30;           // RIDEV_NOLEGACY
constexpr uint32_t kCommandInput = 0x10000003; // RID_INPUT
constexpr uint32_t kCommandHeader = 0x10000005;
constexpr uint32_t kDeviceName = 0x20000007; // RIDI_DEVICENAME
constexpr uint32_t kDeviceInfo = 0x2000000b;
constexpr uint32_t kFailed = 0xffffffffu;
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorInsufficientBuffer = 122;
// The input kept for GetRawInputData, the oldest let go past it.
constexpr size_t kKept = 1024;

void put16(std::vector<uint8_t> &v, size_t at, uint32_t x) {
    v[at] = uint8_t(x);
    v[at + 1] = uint8_t(x >> 8);
}
void put32(std::vector<uint8_t> &v, size_t at, uint32_t x) {
    put16(v, at, x);
    put16(v, at + 2, x >> 16);
}

// Device interface names as Windows gives them, by the published class
// GUIDs of mice and keyboards.
std::string deviceName(uint32_t device) {
    return device == kMouseDevice ? "\\\\?\\Root#Reluva_Mouse#0000#{378de44c-56ef-11d1-bc8c-00a0c91405dd}"
                                  : "\\\\?\\Root#Reluva_Keyboard#0000#{884b96c3-56ef-11d1-bc8c-00a0c91405dd}";
}

} // namespace

struct Win32Process::RawInputs {
    struct Registration {
        bool on = false;
        uint32_t flags = 0;
        uint32_t target = 0; // 0: the window with the focus
    };
    Registration mouse;
    Registration keyboard;
    std::map<uint32_t, std::vector<uint8_t>> inputs; // RAWINPUTs by handle
    std::deque<uint32_t> order;
    uint32_t next = 0x00c00004;
};

void Win32Process::addXpRawInputCalls() {
    if (_rawInputs)
        return;
    _rawInputs = std::make_shared<RawInputs>();
    RawInputs &raw = *_rawInputs;
    const char *u = "USER32.dll";

    // Each piece of input a registered device gives: a RAWINPUT kept, and
    // WM_INPUT (RIM_INPUT) with its handle to the window it's for.
    rawInput.push_back([this, &raw](const RawInput &r) {
        const bool key = r.kind == RawInput::Kind::kKey;
        const RawInputs::Registration &to = key ? raw.keyboard : raw.mouse;
        if (!to.on)
            return;
        const uint32_t window = to.target && this->window(to.target)
                                    ? to.target
                                    : (this->window(_focusWindow) ? _focusWindow : mainWindow());
        if (!window)
            return;
        std::vector<uint8_t> input(kHeaderSize + (key ? 16 : 24), 0);
        put32(input, 0, key ? kTypeKeyboard : kTypeMouse);
        put32(input, 4, uint32_t(input.size()));
        put32(input, 8, key ? kKeyboardDevice : kMouseDevice);
        if (key) { // RAWKEYBOARD: make code, flags (RI_KEY_BREAK 1, RI_KEY_E0 2), VKey, message
            put16(input, 16, uint32_t(r.a) & 0xff);
            put16(input, 18, (r.b ? 0u : 1u) | (r.a & 0x100 ? 2u : 0u));
            put16(input, 22, uint32_t(r.c));
            put32(input, 24, r.b ? kWmKeyDown : kWmKeyUp);
        } else if (r.kind == RawInput::Kind::kMotion) { // RAWMOUSE, MOUSE_MOVE_RELATIVE: lLastX, lLastY
            put32(input, 28, uint32_t(r.a));
            put32(input, 32, uint32_t(r.b));
        } else if (r.kind == RawInput::Kind::kButton) {
            // RI_MOUSE_LEFT_BUTTON_DOWN 1 and UP 2, the right's 4 and 8,
            // the middle's 0x10 and 0x20.
            put16(input, 20, (r.b ? 1u : 2u) << (2 * r.a));
        } else { // RI_MOUSE_WHEEL, the delta in usButtonData
            put16(input, 20, 0x400);
            put16(input, 22, uint32_t(uint16_t(int16_t(r.a))));
        }
        const uint32_t handle = raw.next;
        raw.next += 4;
        raw.inputs[handle] = std::move(input);
        raw.order.push_back(handle);
        if (raw.order.size() > kKept) {
            raw.inputs.erase(raw.order.front());
            raw.order.pop_front();
        }
        postMessage(window, kWmInput, 0, handle);
    });

    // RegisterRawInputDevices(RAWINPUTDEVICE*, count, size): usage page 1,
    // usage 2 the mouse, 6 the keyboard.
    addWhenImported(u, "RegisterRawInputDevices", 3, [this, &raw](Cpu &c) {
        const uint32_t count = c.arg(1);
        if (c.arg(2) != kDeviceSize || !count || !c.valid(c.arg(0), count * kDeviceSize)) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t at = c.arg(0) + i * kDeviceSize;
            const uint32_t page = c.read16(at);
            const uint32_t usage = c.read16(at + 2);
            const uint32_t flags = c.read32(at + 4);
            // A removal names no window.
            if (page != 1 || (usage != 2 && usage != 6) || ((flags & kRemove) && c.read32(at + 8))) {
                _lastError = kErrorInvalidParameter;
                return 0u;
            }
        }
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t at = c.arg(0) + i * kDeviceSize;
            const bool mouse = c.read16(at + 2) == 2;
            const uint32_t flags = c.read32(at + 4);
            RawInputs::Registration &r = mouse ? raw.mouse : raw.keyboard;
            r = {!(flags & kRemove), flags, c.read32(at + 8)};
            (mouse ? _noLegacyMouse : _noLegacyKeys) = r.on && (flags & kNoLegacy) == kNoLegacy;
        }
        return 1u;
    });
    // GetRegisteredRawInputDevices(RAWINPUTDEVICE*, count*, size): how many,
    // or -1 with the count needed.
    addWhenImported(u, "GetRegisteredRawInputDevices", 3, [this, &raw](Cpu &c) {
        if (c.arg(2) != kDeviceSize || !c.valid(c.arg(1), 4)) {
            _lastError = kErrorInvalidParameter;
            return kFailed;
        }
        std::vector<std::pair<uint32_t, const RawInputs::Registration *>> on;
        if (raw.mouse.on)
            on.emplace_back(2, &raw.mouse);
        if (raw.keyboard.on)
            on.emplace_back(6, &raw.keyboard);
        const uint32_t room = c.read32(c.arg(1));
        c.write32(c.arg(1), uint32_t(on.size()));
        if (!c.arg(0))
            return 0u;
        if (room < on.size() || !c.valid(c.arg(0), uint32_t(on.size()) * kDeviceSize)) {
            _lastError = kErrorInsufficientBuffer;
            return kFailed;
        }
        for (size_t i = 0; i < on.size(); ++i) {
            const uint32_t at = c.arg(0) + uint32_t(i) * kDeviceSize;
            c.write16(at, 1);
            c.write16(at + 2, uint16_t(on[i].first));
            c.write32(at + 4, on[i].second->flags);
            c.write32(at + 8, on[i].second->target);
        }
        return uint32_t(on.size());
    });
    // GetRawInputData(input, command, out, size*, header size): the whole
    // RAWINPUT or its header; with no `out`, the size it needs.
    addWhenImported(u, "GetRawInputData", 5, [this, &raw](Cpu &c) {
        const auto it = raw.inputs.find(c.arg(0));
        if (it == raw.inputs.end()) {
            _lastError = kErrorInvalidHandle;
            return kFailed;
        }
        if (c.arg(4) != kHeaderSize || (c.arg(1) != kCommandInput && c.arg(1) != kCommandHeader) ||
            !c.valid(c.arg(3), 4)) {
            _lastError = kErrorInvalidParameter;
            return kFailed;
        }
        const uint32_t size = c.arg(1) == kCommandHeader ? kHeaderSize : uint32_t(it->second.size());
        if (!c.arg(2)) {
            c.write32(c.arg(3), size);
            return 0u;
        }
        if (c.read32(c.arg(3)) < size || !c.valid(c.arg(2), size)) {
            _lastError = kErrorInsufficientBuffer;
            return kFailed;
        }
        for (uint32_t i = 0; i < size; ++i)
            c.write8(c.arg(2) + i, it->second[i]);
        return size;
    });
    // GetRawInputBuffer(out, size*, header size): the input waiting, each
    // RAWINPUT 8-aligned as NEXTRAWINPUTBLOCK steps, taken with its WM_INPUT.
    // With no `out`, the size of the first.
    addWhenImported(u, "GetRawInputBuffer", 3, [this, &raw](Cpu &c) {
        if (c.arg(2) != kHeaderSize || !c.valid(c.arg(1), 4)) {
            _lastError = kErrorInvalidParameter;
            return kFailed;
        }
        if (!c.arg(0)) {
            c.write32(c.arg(1), raw.order.empty() ? 0u : uint32_t(raw.inputs[raw.order.front()].size()));
            return 0u;
        }
        const uint32_t room = c.read32(c.arg(1));
        uint32_t used = 0;
        uint32_t count = 0;
        while (!raw.order.empty()) {
            const std::vector<uint8_t> &input = raw.inputs[raw.order.front()];
            const uint32_t size = uint32_t(input.size());
            if (used + size > room || !c.valid(c.arg(0) + used, size))
                break;
            for (uint32_t i = 0; i < size; ++i)
                c.write8(c.arg(0) + used + i, input[i]);
            used = (used + size + 7) & ~7u;
            ++count;
            const uint32_t handle = raw.order.front();
            std::erase_if(_messages,
                          [handle](const Message &m) { return m.message == kWmInput && m.lParam == handle; });
            raw.inputs.erase(handle);
            raw.order.pop_front();
        }
        if (!count && !raw.order.empty()) {
            _lastError = kErrorInsufficientBuffer;
            return kFailed;
        }
        return count;
    });
    // DefRawInputProc(inputs, count, header size): nothing to do with them.
    addWhenImported(u, "DefRawInputProc", 3, [](Cpu &c) { return c.arg(2) == kHeaderSize ? 0u : kFailed; });

    // GetRawInputDeviceList(RAWINPUTDEVICELIST*, count*, size 8): the mouse
    // and the keyboard.
    addWhenImported(u, "GetRawInputDeviceList", 3, [this](Cpu &c) {
        if (c.arg(2) != 8 || !c.valid(c.arg(1), 4)) {
            _lastError = kErrorInvalidParameter;
            return kFailed;
        }
        const uint32_t room = c.read32(c.arg(1));
        c.write32(c.arg(1), 2);
        if (!c.arg(0))
            return 0u;
        if (room < 2 || !c.valid(c.arg(0), 16)) {
            _lastError = kErrorInsufficientBuffer;
            return kFailed;
        }
        c.write32(c.arg(0), kMouseDevice);
        c.write32(c.arg(0) + 4, kTypeMouse);
        c.write32(c.arg(0) + 8, kKeyboardDevice);
        c.write32(c.arg(0) + 12, kTypeKeyboard);
        return 2u;
    });
    // GetRawInputDeviceInfo(device, command, out, size*): its name (the size
    // in characters, with the NUL) or its RID_DEVICE_INFO; with no `out`, or
    // too little room, the size it needs (-1 for too little).
    const auto deviceInfo = [this](Cpu &c, bool wide) {
        const uint32_t device = c.arg(0);
        if ((device != kMouseDevice && device != kKeyboardDevice) || !c.valid(c.arg(3), 4)) {
            _lastError =
                device != kMouseDevice && device != kKeyboardDevice ? kErrorInvalidHandle : kErrorInvalidParameter;
            return kFailed;
        }
        const uint32_t room = c.read32(c.arg(3));
        if (c.arg(1) == kDeviceName) {
            const std::string name = deviceName(device);
            const uint32_t size = uint32_t(name.size() + 1);
            if (!c.arg(2)) {
                c.write32(c.arg(3), size);
                return 0u;
            }
            if (room < size) {
                c.write32(c.arg(3), size);
                _lastError = kErrorInsufficientBuffer;
                return kFailed;
            }
            if (wide)
                writeWide(c, c.arg(2), name, size);
            else
                c.writeString(c.arg(2), name, size);
            return size;
        }
        if (c.arg(1) != kDeviceInfo) {
            _lastError = kErrorInvalidParameter;
            return kFailed;
        }
        constexpr uint32_t kInfoSize = 32;
        if (!c.arg(2)) {
            c.write32(c.arg(3), kInfoSize);
            return 0u;
        }
        if (room < kInfoSize || !c.valid(c.arg(2), kInfoSize)) {
            c.write32(c.arg(3), kInfoSize);
            _lastError = kErrorInsufficientBuffer;
            return kFailed;
        }
        // RID_DEVICE_INFO: its size, its type, then the mouse's id, buttons
        // and sample rate, or the keyboard's type (4, the enhanced 101 or
        // 102 key), subtype, mode, function keys, lights and keys.
        const std::vector<uint32_t> fields = device == kMouseDevice
                                                 ? std::vector<uint32_t>{kInfoSize, kTypeMouse, 256, 3, 100, 0, 0, 0}
                                                 : std::vector<uint32_t>{kInfoSize, kTypeKeyboard, 4, 0, 1, 12, 3, 101};
        for (size_t i = 0; i < fields.size(); ++i)
            c.write32(c.arg(2) + 4 * uint32_t(i), fields[i]);
        return kInfoSize;
    };
    addWhenImported(u, "GetRawInputDeviceInfoA", 4, [deviceInfo](Cpu &c) { return deviceInfo(c, false); });
    addWhenImported(u, "GetRawInputDeviceInfoW", 4, [deviceInfo](Cpu &c) { return deviceInfo(c, true); });
}

} // namespace reluva::x86
