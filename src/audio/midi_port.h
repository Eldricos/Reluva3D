// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "audio/general_midi.h"
#include "common/types.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::audio {

/**
 * A MIDI output of the player's computer: a synthesizer on it, or a
 * device wired to it, an MT-32 or an SC-55 say
 * (docs/common/audio/midi-port.md). Thread-safe.
 */
class MidiPort {
public:
    virtual ~MidiPort() = default;
    /** A channel or system message: its status byte in bits 0-7, then its data bytes. */
    virtual void send(uint32_t message) = 0;
    /** A system exclusive message, from its 0xf0 to its 0xf7. */
    virtual void sendExclusive(const std::vector<uint8_t> &message) = 0;
    /** The output's name, as outputs() gives it. */
    virtual std::string name() const = 0;
};

/**
 * Instruments that are a port's: a synthesizer playing them sends its
 * messages there, at their times, and makes no sound of its own.
 */
std::shared_ptr<const MidiInstruments> portInstruments(std::shared_ptr<MidiPort> port);

/** The host's MIDI outputs, by the operating system's own API. */
namespace host_midi {

/** The API's name ("ALSA", "CoreMIDI", "Windows MIDI"); empty where there's none. */
std::string api();
/** The outputs there are now, by name; empty where there's no API or it can't be reached. */
std::vector<std::string> outputs();
/**
 * Opens the output of that name, or the first there is for an empty one.
 * Fails, saying why, where there's none by the name or it won't open.
 */
Error open(const std::string &name, std::shared_ptr<MidiPort> &out);

} // namespace host_midi

/** How many bytes a channel or system message has, its status byte among them; 0 for a status that starts none. */
int midiMessageLength(uint8_t status);

} // namespace reluva::audio
