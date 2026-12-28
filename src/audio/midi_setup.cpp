// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi_setup.h"

namespace reluva::audio {

namespace {

// Controllers 120-127 are the channel's modes (all notes off and the
// like): something done, not a setting.
constexpr int kModes = 120;

} // namespace

std::array<std::array<int16_t, 128>, 16> MidiSetup::filled() {
    std::array<std::array<int16_t, 128>, 16> a{};
    for (auto &c : a)
        c.fill(-1);
    return a;
}

std::array<int16_t, 16> MidiSetup::filledChannels() {
    std::array<int16_t, 16> a{};
    a.fill(-1);
    return a;
}

std::array<int32_t, 16> MidiSetup::filledBends() {
    std::array<int32_t, 16> a{};
    a.fill(-1);
    return a;
}

void MidiSetup::note(uint32_t message) {
    const uint8_t status = uint8_t(message);
    const size_t channel = status & 0x0f;
    const uint8_t a = uint8_t(message >> 8) & 0x7f;
    const uint8_t b = uint8_t(message >> 16) & 0x7f;
    switch (status & 0xf0) {
    case 0xb0:
        if (a < kModes)
            _controls[channel][a] = b;
        break;
    case 0xc0:
        _programs[channel] = a;
        break;
    case 0xe0:
        _bends[channel] = a | b << 7;
        break;
    default:
        break;
    }
}

void MidiSetup::noteExclusive(const std::vector<uint8_t> &message) {
    _exclusives.push_back(message);
    if (_exclusives.size() > kKeptExclusives)
        _exclusives.erase(_exclusives.begin());
}

// Each channel's controllers before its program: bank select comes
// before the program change it picks from.
std::vector<uint32_t> MidiSetup::channelMessages() const {
    std::vector<uint32_t> out;
    for (uint32_t channel = 0; channel < 16; ++channel) {
        for (uint32_t c = 0; c < uint32_t(kModes); ++c)
            if (_controls[channel][c] >= 0)
                out.push_back((0xb0 | channel) | c << 8 | uint32_t(_controls[channel][c]) << 16);
        if (_programs[channel] >= 0)
            out.push_back((0xc0 | channel) | uint32_t(_programs[channel]) << 8);
        if (_bends[channel] >= 0)
            out.push_back((0xe0 | channel) | uint32_t(_bends[channel] & 0x7f) << 8 |
                          uint32_t(_bends[channel] >> 7 & 0x7f) << 16);
    }
    return out;
}

void MidiSetup::sync(SavedState &s) {
    s.part("midi setup");
    s.io(_controls);
    s.io(_programs);
    s.io(_bends);
    s.io(_exclusives);
    if (s.isLoading() && _exclusives.size() > kKeptExclusives)
        s.fail("more exclusive MIDI messages than are kept");
}

} // namespace reluva::audio
