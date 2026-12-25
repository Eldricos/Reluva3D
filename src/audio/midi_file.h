// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::audio {

/** The channel General MIDI keeps for drums, counted from 0. */
constexpr int kDrumChannel = 9;

/** A message to a synthesizer, and when. */
struct MidiEvent {
    uint32_t tick = 0;
    double seconds = 0;
    uint8_t status = 0; // its kind in the high half (0x90 a note), the channel in the low
    uint8_t data1 = 0;
    uint8_t data2 = 0;  // 0 for kinds with one byte
    uint16_t track = 0; // which of the file's it's in
    /** The channel, 0 to 15. */
    int channel() const { return status & 15; }
    /** The status without its channel. */
    int kind() const { return status & 0xf0; }
};

/** A system exclusive message: for one maker's device, which alone knows what it says. */
struct MidiExclusive {
    uint32_t tick = 0;
    uint16_t track = 0;
    std::vector<uint8_t> data; ///< After its status byte: the maker's id first, and 0xf7 last.
};

/** A Standard MIDI File's music, its tracks as one list in the order they play. */
struct MidiFile {
    /** A tempo, from its tick until the next one's. */
    struct Tempo {
        uint32_t tick = 0;
        double seconds = 0;
        double secondsPerTick = 0;
    };
    int ticksPerQuarter = 0;   // 0: its time is in seconds, not beats
    std::vector<Tempo> tempos; // one at least, the first at 0
    std::vector<MidiEvent> events;
    std::vector<MidiExclusive> exclusives; // as events are, for a driver that takes them
    uint32_t ticks = 0;                    // to the end of the longest track
    double seconds = 0;

    /** A place in the music in seconds or in ticks, from the other; past the end too. */
    ///@{
    double secondsAt(double tick) const;
    double tickAt(double seconds) const;
    ///@}
};

/**
 * Reads a MIDI file of format 0 or 1, or one in a RIFF file (.rmi)
 * (docs/common/audio/midi.md). Texts are left out. Fails for format 2, and
 * where a track is damaged.
 */
Error readMidi(std::span<const uint8_t> data, MidiFile &out);

/**
 * Which part of a file made for Windows 3.1's MIDI Mapper to play: it may
 * hold its music twice, for "extended" synthesizers on channels 1 to 10 and
 * for "base-level" ones on 13 to 16.
 */
enum class MidiPart {
    kAll,      // every channel
    kExtended, // channels 1 to 10
    kBase,     // channels 13 to 16, the last the drums'
};
/** Whether it holds its music twice so: notes for both sorts, and none on channels 11 and 12. */
bool hasTwoParts(const MidiFile &file);
/** Takes out the other part's channels; the base part's drums move to kDrumChannel. */
void keepPart(MidiFile &file, MidiPart part);

} // namespace reluva::audio
