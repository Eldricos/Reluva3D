// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The host's MIDI outputs on macOS: CoreMIDI's destinations, the
// devices wired to the Mac and programs that take MIDI (the IAC bus,
// synthesizers) alike.

#include "audio/midi_port.h"

#include <CoreMIDI/CoreMIDI.h>

#include <algorithm>
#include <mutex>
#include <utility>

// The packet list calls are the ones every macOS Reluva runs on has.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace reluva::audio {

namespace {

std::string utf8(CFStringRef s) {
    char buffer[512];
    if (!s || !CFStringGetCString(s, buffer, sizeof buffer, kCFStringEncodingUTF8))
        return {};
    return buffer;
}

std::string nameOf(MIDIEndpointRef endpoint) {
    CFStringRef s = nullptr;
    if (MIDIObjectGetStringProperty(endpoint, kMIDIPropertyDisplayName, &s) != noErr || !s)
        return {};
    std::string name = utf8(s);
    CFRelease(s);
    return name;
}

class CoreMidiPort final : public MidiPort {
public:
    CoreMidiPort(MIDIClientRef client, MIDIPortRef port, MIDIEndpointRef destination, std::string name)
        : _client(client), _port(port), _destination(destination), _name(std::move(name)) {}
    ~CoreMidiPort() override {
        MIDIPortDispose(_port);
        MIDIClientDispose(_client);
    }

    void send(uint32_t message) override {
        const Byte bytes[3] = {Byte(message), Byte(message >> 8), Byte(message >> 16)};
        const int length = midiMessageLength(bytes[0]);
        if (length)
            write(bytes, size_t(length));
    }
    void sendExclusive(const std::vector<uint8_t> &message) override {
        // In packets small enough for any list: a packet's length is 16 bits.
        constexpr size_t kPiece = 256;
        for (size_t at = 0; at < message.size(); at += kPiece)
            write(message.data() + at, std::min(kPiece, message.size() - at));
    }
    std::string name() const override { return _name; }

private:
    void write(const Byte *bytes, size_t size) {
        const std::lock_guard<std::mutex> lock(_mutex);
        alignas(8) Byte buffer[512]; // a packet list starts with 32-bit fields
        auto *list = reinterpret_cast<MIDIPacketList *>(buffer);
        MIDIPacket *packet = MIDIPacketListInit(list);
        packet = MIDIPacketListAdd(list, sizeof buffer, packet, 0, size, bytes); // time 0: now
        if (packet)
            MIDISend(_port, _destination, list);
    }

    MIDIClientRef _client;
    MIDIPortRef _port;
    MIDIEndpointRef _destination;
    std::string _name;
    std::mutex _mutex;
};

} // namespace

std::string host_midi::api() {
    return "CoreMIDI";
}

std::vector<std::string> host_midi::outputs() {
    std::vector<std::string> names;
    const ItemCount count = MIDIGetNumberOfDestinations();
    for (ItemCount i = 0; i < count; ++i)
        names.push_back(nameOf(MIDIGetDestination(i)));
    return names;
}

Error host_midi::open(const std::string &name, std::shared_ptr<MidiPort> &out) {
    const ItemCount count = MIDIGetNumberOfDestinations();
    MIDIEndpointRef destination = 0;
    std::string found;
    for (ItemCount i = 0; i < count && !destination; ++i) {
        const MIDIEndpointRef d = MIDIGetDestination(i);
        const std::string n = nameOf(d);
        if (name.empty() || n == name) {
            destination = d;
            found = n;
        }
    }
    if (!destination)
        return Error::fail(name.empty() ? "CoreMIDI has no destinations" : "No CoreMIDI destination is named " + name);
    MIDIClientRef client = 0;
    if (MIDIClientCreate(CFSTR("Reluva"), nullptr, nullptr, &client) != noErr)
        return Error::fail("CoreMIDI won't make a client");
    MIDIPortRef port = 0;
    if (MIDIOutputPortCreate(client, CFSTR("Reluva"), &port) != noErr) {
        MIDIClientDispose(client);
        return Error::fail("CoreMIDI won't make an output port");
    }
    out = std::make_shared<CoreMidiPort>(client, port, destination, found);
    return Error::success();
}

} // namespace reluva::audio
