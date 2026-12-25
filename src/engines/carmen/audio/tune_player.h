// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_file.h"
#include "audio/mixer.h"
#include "audio/opl_chip.h"
#include "engines/carmen/audio/adlib.h"

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::carmen {

/**
 * The game's tunes as its own sequencer plays them: at the interrupts of
 * the PC's timer, on its driver for AdLib, which takes its time over each
 * thing it writes to the chip. Time goes by in the timer's counts.
 */
class TunePlayer {
public:
    static constexpr int kTimer = 1193182; ///< Counts in a second.

    /** @param write Has all that's written to the chip, when it is. */
    TunePlayer(const AdLib::Instruments &instruments, AdLib::Write write);

    /** Plays a tune in place of any other. */
    void play(const audio::MidiFile &tune, bool repeats);
    void stop();
    bool playing() const { return _tune.has_value(); }
    /** As AdLib::setVolume(). */
    void setVolume(int volume) { _driver.setVolume(volume); }

    /** Lets time go by. */
    void run(int64_t counts);

    /** How long a tune lasts, in seconds. */
    static double length(const audio::MidiFile &tune);

private:
    // A track's messages, exclusive ones apart, and which is next.
    struct Track {
        std::vector<audio::MidiEvent> events;
        std::vector<audio::MidiExclusive> exclusives;
        size_t nextEvent = 0;
        size_t nextExclusive = 0;
    };

    void start();
    void interrupt();
    void sendDue();

    AdLib::Write _write;
    std::deque<std::pair<uint8_t, uint8_t>> _writes; // still to be made, a register and its value each
    AdLib _driver;                                   // it writes to those

    std::optional<audio::MidiFile> _tune; // none when nothing plays
    bool _repeats = false;
    std::vector<Track> _tracks;
    uint64_t _at = 0;  // in the tune's ticks, with 16 bits of a tick's parts
    size_t _tempo = 0; // which of the tune's it's in

    int64_t _busy = 0;     // counts till the driver is done with the write it's at
    int64_t _nextTick = 0; // counts till the timer's next interrupt
    bool _ticking = false; // whether the timer has been set going for this tune
    bool _tickDue = false; // an interrupt that has to wait for the driver; the PC keeps no more than one
};

/**
 * A sound card with AdLib's chip on it. There's one as long as the game
 * runs, since a tune's last notes fade once it's over. The mixer reads it
 * on the audio thread; the rest is the game's.
 */
class FMCard : public audio::OutputStream {
public:
    /** @param rate The mixer's, in frames a second. */
    FMCard(const AdLib::Instruments &instruments, int rate);

    /** As TunePlayer's. */
    ///@{
    void play(const audio::MidiFile &tune, bool repeats);
    void stop();
    bool playing();
    void setVolume(int volume);
    ///@}

    void read(int16_t *out, int frames, int rate) override;

private:
    std::mutex _mutex;
    audio::OplChip _chip;
    TunePlayer _player;
    int64_t _counts = 0; // the timer's that haven't gone by yet, times the rate
    int _sinceTune = 0;  // frames
};

} // namespace reluva::carmen
