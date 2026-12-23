// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WINMM's MIDI functions as Microsoft documents them on a machine with no
// MIDI device: none to list or open, so no stream or header handle is ever
// valid. A program then plays its music some other way, or without it.
// MidiOut (midi_out.h) puts an output device's in their place.

#include "emulation/x86/multimedia_device.h"
#include "emulation/x86/win32.h"

#include <initializer_list>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kBadDeviceId = 2;   // MMSYSERR_BADDEVICEID
constexpr uint32_t kInvalidHandle = 5; // MMSYSERR_INVALHANDLE
constexpr uint32_t kInvalidParameter = 11;

using Function = std::pair<const char *, int>; // its name and its arguments

constexpr std::initializer_list<Function> kOfDevice = {
    {"midiOutGetDevCapsA", 3}, {"midiOutOpen", 5}, {"midiInGetDevCapsA", 3}, {"midiInOpen", 5}};

constexpr std::initializer_list<Function> kOfHandle = {{"midiStreamClose", 1},     {"midiStreamOut", 3},
                                                       {"midiStreamRestart", 1},   {"midiStreamPause", 1},
                                                       {"midiStreamStop", 1},      {"midiStreamProperty", 3},
                                                       {"midiStreamPosition", 3},  {"midiOutClose", 1},
                                                       {"midiOutReset", 1},        {"midiOutShortMsg", 2},
                                                       {"midiOutLongMsg", 3},      {"midiOutPrepareHeader", 3},
                                                       {"midiOutSetVolume", 2},    {"midiOutUnprepareHeader", 3},
                                                       {"midiOutGetVolume", 2},    {"midiOutGetID", 2},
                                                       {"midiOutCachePatches", 4}, {"midiOutCacheDrumPatches", 4},
                                                       {"midiOutMessage", 4},      {"midiConnect", 3},
                                                       {"midiDisconnect", 3},      {"midiInClose", 1},
                                                       {"midiInPrepareHeader", 3}, {"midiInUnprepareHeader", 3},
                                                       {"midiInAddBuffer", 3},     {"midiInStart", 1},
                                                       {"midiInStop", 1},          {"midiInReset", 1},
                                                       {"midiInGetID", 2},         {"midiInMessage", 4}};

} // namespace

void Win32Process::addMidiStandIns() {
    const char *w = "WINMM.dll";
    stdcall(w, "midiOutGetNumDevs", 0, [](Cpu &) { return 0u; });
    stdcall(w, "midiInGetNumDevs", 0, [](Cpu &) { return 0u; });
    for (const auto &[name, arguments] : kOfDevice)
        stdcall(w, name, arguments, [](Cpu &) { return kBadDeviceId; });
    stdcall(w, "midiStreamOpen", 6, [](Cpu &c) {
        if (c.valid(c.arg(0), 4))
            c.write32(c.arg(0), 0);
        return kBadDeviceId;
    });
    for (const auto &[name, arguments] : kOfHandle)
        stdcall(w, name, arguments, [](Cpu &) { return kInvalidHandle; });
    for (const char *name :
         {"midiOutGetErrorTextA", "midiInGetErrorTextA", "waveInGetErrorTextA", "waveOutGetErrorTextA"})
        stdcall(w, name, 3, [](Cpu &c) {
            if (!c.arg(1) || !c.arg(2) || !c.valid(c.arg(1), c.arg(2)))
                return kInvalidParameter;
            c.writeString(c.arg(1), multimediaErrorText(c.arg(0)), c.arg(2));
            return 0u;
        });
}

} // namespace reluva::x86
