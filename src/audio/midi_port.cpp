// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi_port.h"

#include <utility>

namespace reluva::audio {

namespace {

class PortInstruments final : public MidiInstruments {
public:
    explicit PortInstruments(std::shared_ptr<MidiPort> port) : _port(std::move(port)) {}
    Patch patch(uint32_t, uint32_t) const override { return {}; }
    std::shared_ptr<MidiPort> port() const override { return _port; }

private:
    std::shared_ptr<MidiPort> _port;
};

} // namespace

std::shared_ptr<const MidiInstruments> portInstruments(std::shared_ptr<MidiPort> port) {
    return std::make_shared<PortInstruments>(std::move(port));
}

int midiMessageLength(uint8_t status) {
    if (status < 0x80)
        return 0;
    if (status < 0xf0) {
        const uint8_t kind = status & 0xf0;
        return kind == 0xc0 || kind == 0xd0 ? 2 : 3;
    }
    switch (status) {
    case 0xf1: // time code quarter frame
    case 0xf3: // song select
        return 2;
    case 0xf2: // song position
        return 3;
    case 0xf0: // exclusive, sent apart
    case 0xf4:
    case 0xf5:
    case 0xf7:
    case 0xfd:
        return 0;
    default: // tune request and the real-time messages
        return 1;
    }
}

} // namespace reluva::audio
