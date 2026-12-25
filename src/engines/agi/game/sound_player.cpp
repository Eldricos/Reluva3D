// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sounds, note by note (docs/engines/agi/games/mumg/systems/sound.md). In
// `agi`: the start (0x7ebb), each sixtieth of a second (0x7f41), a note
// (0x8018), its loudness (0x8087) and the end (0x7fe6).

#include "engines/agi/game/sound_player.h"

#include <algorithm>
#include <utility>

namespace reluva::agi {

namespace {

constexpr int kSoftest = 15;

// How much softer than written a tone is at each sixtieth of a second: it
// swells, then dies away (`agidata.ovl` 0x17ae).
constexpr std::array<int8_t, 67> kFade = {-2, -3, -2, -1, 0,  0,  1,  1,  1,  1,  2,  2,  2,  2,  2,  2, 2,
                                          2,  3,  3,  3,  3,  3,  3,  3,  4,  4,  4,  4,  5,  5,  5,  5, 6,
                                          6,  6,  6,  6,  7,  7,  7,  7,  8,  8,  8,  8,  9,  9,  9,  9, 10,
                                          10, 10, 10, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12, 12, 12, 13};

uint8_t chipRegister(size_t part, bool attenuation) {
    return uint8_t(0x80 | part << 5 | (attenuation ? 0x10 : 0));
}

} // namespace

void SoundPlayer::start(std::shared_ptr<const Sound> sound) {
    _sound = std::move(sound);
    const size_t used = _device == SoundDevice::kSpeaker ? 1 : _parts.size();
    for (size_t i = 0; i < _parts.size(); ++i) {
        _parts[i] = {};
        _parts[i].going = i < used;
        _parts[i].left = 1;
    }
}

void SoundPlayer::stop(SoundPorts &ports) {
    _sound = nullptr;
    if (_device == SoundDevice::kSpeaker)
        return ports.speakerOff();
    for (size_t i = 0; i < _parts.size(); ++i)
        ports.chip(chipRegister(i, true) | kSoftest);
}

void SoundPlayer::step(uint8_t quieter, SoundPorts &ports) {
    if (!_sound)
        return;
    for (size_t i = 0; i < _parts.size(); ++i) {
        Part &part = _parts[i];
        if (!part.going)
            continue;
        if (--part.left == 0) {
            const std::vector<Note> &notes = _sound->parts[i];
            part.going = part.next < notes.size();
            part.attenuation = kSilent;
            if (part.going)
                begin(i, notes[part.next++], ports);
        }
        // The speaker has one loudness, but goes silent once a note has died away.
        if (_device == SoundDevice::kSpeaker && part.attenuation == kSilent)
            ports.speakerOff();
        const uint8_t sent = loudness(part, quieter);
        if (_device == SoundDevice::kTandy)
            ports.chip(chipRegister(i, true) | sent);
    }
    if (std::none_of(_parts.begin(), _parts.end(), [](const Part &part) { return part.going; }))
        stop(ports);
}

void SoundPlayer::begin(size_t number, const Note &note, SoundPorts &ports) {
    // By 12 and not 32 / 3, the timer's clock being a third of the chip's:
    // the speaker plays everything a whole tone lower (0x8101).
    constexpr int kTimerTicks = 12;
    Part &part = _parts[number];
    part.left = note.duration;
    part.attenuation = note.attenuation;
    part.fading = number != kNoisePart;
    part.fade = 0;
    if (_device == SoundDevice::kSpeaker) {
        if (note.attenuation != kSilent)
            ports.speaker(uint16_t(note.pitch * kTimerTicks));
        return;
    }
    ports.chip(chipRegister(number, false) | (note.pitch & 0xf));
    if (number != kNoisePart)
        ports.chip(uint8_t(note.pitch >> 4));
}

// The attenuation to send. Once a tone has died away the game's own
// volume no longer tells on it, and the noise never heeds it (0x80bf, 0x80aa).
uint8_t SoundPlayer::loudness(Part &part, uint8_t quieter) {
    // On a Tandy the loudest are sent softer (0x80e9).
    constexpr int kTandyLoudest = 8;
    constexpr int kTandySofter = 2;
    if (part.attenuation == kSilent)
        return kSoftest;
    int sent = part.attenuation;
    if (part.fading && part.fade < kFade.size()) {
        part.faded = uint8_t(std::clamp(sent + kFade[part.fade++], 0, kSoftest));
        sent = std::min(part.faded + quieter, kSoftest);
    } else if (part.fading) {
        part.fading = false;
        part.attenuation = part.faded;
        sent = part.faded;
    }
    return uint8_t(sent < kTandyLoudest ? sent + kTandySofter : sent);
}

} // namespace reluva::agi
