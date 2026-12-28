// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The ports and commands as Roland's MPU-401 technical reference
// describes them, and MIDI's messages as the MIDI 1.0 specification does.

#include "emulation/pc/mpu401.h"

#include <algorithm>

namespace reluva::pc {

namespace {

constexpr uint8_t kAck = 0xfe;
constexpr uint8_t kReset = 0xff;
constexpr uint8_t kUartMode = 0x3f;
// The status port's bits, each set when the MPU isn't ready.
constexpr uint8_t kNothingToRead = 0x80;
// A system exclusive message longer than this is dropped *(guessed: no
// synthesizer Reluva plays takes one so long)*.
constexpr size_t kLongestExclusive = 0x10000;

// The data bytes of a message by its status byte, F0h's and F7h's aside.
size_t dataBytes(uint8_t status) {
    switch (status & 0xf0) {
    case 0xc0:
    case 0xd0:
        return 1;
    case 0xf0:
        return status == 0xf1 || status == 0xf3 ? 1 : status == 0xf2 ? 2 : 0;
    default:
        return 2;
    }
}

} // namespace

Mpu401::Mpu401(Scheduler &scheduler, const Settings &settings) : _scheduler(scheduler), _settings(settings) {
}

void Mpu401::map(PortBus &bus) {
    bus.map(_settings.base, 2, this);
}

uint8_t Mpu401::in(uint16_t port) {
    if (port == _settings.base) {
        if (!_replies.empty()) {
            _last = _replies.front();
            _replies.pop_front();
        }
        return _last;
    }
    // Always ready to take a byte, as MIDI's output is never waited for
    // here; bits 0 to 5 read as 1 *(guessed)*.
    return uint8_t(0x3f | (_replies.empty() ? kNothingToRead : 0));
}

void Mpu401::out(uint16_t port, uint8_t value) {
    if (port == _settings.base) {
        if (_uart)
            midi(value);
        return;
    }
    command(value);
}

void Mpu401::command(uint8_t value) {
    if (value == kReset) {
        // From UART mode a reset isn't acknowledged *(published)*.
        if (!std::exchange(_uart, false))
            _replies.push_back(kAck);
        _status = 0;
        _data.clear();
        _exclusive = false;
        return;
    }
    // In UART mode, reset is the only command.
    if (_uart)
        return;
    _replies.push_back(kAck);
    if (value == kUartMode) {
        _uart = true;
        return;
    }
    if (std::find(_told.begin(), _told.end(), value) == _told.end()) {
        _told.push_back(value);
        if (onUnsupported)
            onUnsupported(value);
    }
}

void Mpu401::midi(uint8_t value) {
    // Real-time messages come between any others' bytes and change nothing.
    if (value >= 0xf8)
        return;
    if (_exclusive) {
        if (value < 0x80) {
            if (_exclusiveBytes.size() < kLongestExclusive)
                _exclusiveBytes.push_back(value);
            else
                _exclusive = false;
            return;
        }
        // F7h ends it; any other status byte ends it too, and starts its own.
        _exclusive = false;
        _exclusiveBytes.push_back(0xf7);
        if (onExclusive)
            onExclusive(_scheduler.now(), std::move(_exclusiveBytes));
        _exclusiveBytes.clear();
        if (value == 0xf7)
            return;
    }
    if (value >= 0x80) {
        if (value == 0xf0) {
            _exclusive = true;
            _exclusiveBytes = {0xf0};
            _status = 0;
            return;
        }
        // A system common message ends running status; its data is
        // dropped, and F7h alone is nothing.
        _data.clear();
        _status = value == 0xf7 || (value > 0xf0 && dataBytes(value) == 0) ? 0 : value;
        return;
    }
    // A data byte with no status before it is dropped.
    if (_status == 0)
        return;
    _data.push_back(value);
    if (_data.size() < dataBytes(_status))
        return;
    const uint32_t message = _status | uint32_t(_data[0]) << 8 | (_data.size() > 1 ? uint32_t(_data[1]) << 16 : 0);
    _data.clear();
    if (_status >= 0xf0) {
        // A system common message is played by no synthesizer here.
        _status = 0;
        return;
    }
    if (onMessage)
        onMessage(_scheduler.now(), message);
}

void Mpu401::sync(SavedState &s) {
    s.part("mpu-401");
    s.io(_uart);
    std::vector<uint8_t> replies(_replies.begin(), _replies.end());
    s.io(replies);
    if (s.isLoading())
        _replies.assign(replies.begin(), replies.end());
    s.io(_last);
    s.io(_told);
    s.io(_status);
    s.io(_data);
    s.io(_exclusive);
    s.io(_exclusiveBytes);
}

} // namespace reluva::pc
