// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <string>

namespace reluva::x86 {

class Cpu;
class Win32Process;

/** How WINMM's wave and MIDI devices tell the program what they've done, as it asked when opening one. */
struct DeviceCallback {
    uint32_t kind = 0; // CALLBACK_WINDOW, _FUNCTION or _EVENT; 0 for none
    uint32_t target = 0;
    uint32_t instance = 0; // the program's own value, for a function

    /** From the flags, callback and instance an open function was given; false if there's no such kind. */
    bool set(uint32_t flags, uint32_t callback, uint32_t user);
};

/**
 * The messages WINMM's devices have for the program (WOM_DONE, MOM_DONE
 * and the like), delivered on a thread of the process made for them, as a
 * callback may suspend the thread that it was asked for on (Miles does:
 * MSS32.DLL+0x98c0). Where the process has no host threads they're
 * delivered at once.
 */
class DeviceMessages {
public:
    /** `name` is the thread's, for logs. */
    DeviceMessages(Win32Process &process, std::string name) : _process(process), _name(std::move(name)) {}

    /**
     * What else the thread has to do: whether there's something, asked
     * often, and doing it, which may post. Both on threads of the process.
     */
    std::function<bool()> due;
    std::function<void(Cpu &cpu)> work; // see due
    /** Has the program told that `device` did `message`, with a buffer's header if it's about one. */
    void post(Cpu &cpu, const DeviceCallback &callback, uint32_t device, uint32_t message, uint32_t header = 0);

    /** Starts the thread, if it hasn't been: once a device is open. */
    void start(Cpu &cpu);

private:
    struct Message {
        DeviceCallback callback;
        uint32_t device;
        uint32_t message;
        uint32_t header;
    };
    void deliver(Cpu &cpu);

    Win32Process &_process;
    std::string _name;
    std::deque<Message> _messages;
    bool _started = false;
};

/** What an error of the wave, MIDI or auxiliary functions means (waveOutGetErrorText). */
const char *multimediaErrorText(uint32_t error);

} // namespace reluva::x86
