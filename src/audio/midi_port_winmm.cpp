// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The host's MIDI outputs on Windows: the multimedia API's MIDI out
// devices, Windows' own GS synthesizer among them, and whatever a
// device's or a program's driver adds.

#include "audio/midi_port.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <mmsystem.h>

#include <mutex>
#include <utility>

namespace reluva::audio {

namespace {

std::string utf8(const wchar_t *text) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1)
        return {};
    std::string out(size_t(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr);
    out.resize(size_t(size - 1));
    return out;
}

std::string deviceName(UINT id) {
    MIDIOUTCAPSW caps{};
    if (midiOutGetDevCapsW(id, &caps, sizeof caps) != MMSYSERR_NOERROR)
        return {};
    return utf8(caps.szPname);
}

class WinMmPort final : public MidiPort {
public:
    WinMmPort(HMIDIOUT out, std::string name) : _out(out), _name(std::move(name)) {}
    ~WinMmPort() override {
        midiOutReset(_out);
        midiOutClose(_out);
    }

    void send(uint32_t message) override {
        if (!midiMessageLength(uint8_t(message)))
            return;
        const std::lock_guard<std::mutex> lock(_mutex);
        midiOutShortMsg(_out, DWORD(message));
    }
    void sendExclusive(const std::vector<uint8_t> &message) override {
        if (message.empty())
            return;
        const std::lock_guard<std::mutex> lock(_mutex);
        std::vector<char> bytes(message.begin(), message.end());
        MIDIHDR header{};
        header.lpData = bytes.data();
        header.dwBufferLength = DWORD(bytes.size());
        if (midiOutPrepareHeader(_out, &header, sizeof header) != MMSYSERR_NOERROR)
            return;
        if (midiOutLongMsg(_out, &header, sizeof header) == MMSYSERR_NOERROR) {
            // The buffer's the driver's until it's done; two seconds are more
            // than a few kilobytes take at MIDI's 3,125 bytes a second.
            for (int waited = 0; !(header.dwFlags & MHDR_DONE) && waited < 2000; ++waited)
                Sleep(1);
        }
        midiOutUnprepareHeader(_out, &header, sizeof header);
    }
    std::string name() const override { return _name; }

private:
    HMIDIOUT _out;
    std::string _name;
    std::mutex _mutex;
};

} // namespace

std::string host_midi::api() {
    return "Windows MIDI";
}

std::vector<std::string> host_midi::outputs() {
    std::vector<std::string> names;
    const UINT count = midiOutGetNumDevs();
    for (UINT i = 0; i < count; ++i)
        names.push_back(deviceName(i));
    return names;
}

Error host_midi::open(const std::string &name, std::shared_ptr<MidiPort> &out) {
    const UINT count = midiOutGetNumDevs();
    for (UINT i = 0; i < count; ++i) {
        const std::string n = deviceName(i);
        if (!name.empty() && n != name)
            continue;
        HMIDIOUT handle = nullptr;
        if (midiOutOpen(&handle, i, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
            return Error::fail("Cannot open the MIDI output " + n + ": another program may have it");
        out = std::make_shared<WinMmPort>(handle, n);
        return Error::success();
    }
    return Error::fail(name.empty() ? "Windows has no MIDI outputs" : "No MIDI output is named " + name);
}

} // namespace reluva::audio
