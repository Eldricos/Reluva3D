// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5's sounds and music (AUDIO). See
// docs/engines/keen/formats/galaxy-audio.md.

#include "audio/adlib.h"
#include "audio/sound.h"
#include "audio/stream.h"
#include "common/types.h"
#include "engines/keen/galaxy/program.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reluva::keen::galaxy {

/**
 * How long a song's tick is, in clocks of the PC's timer, and a step of a
 * sound: some 560 and 140 to a second.
 */
///@{
constexpr uint32_t kSongClocks = 2128;
constexpr uint32_t kSoundClocks = kSongClocks * 4;
///@}

/** A sound for the PC speaker. */
struct SpeakerSound {
    uint16_t priority = 0; ///< It isn't played over one with a higher one.
    std::vector<uint8_t>
        notes; ///< At each step a 60th of what the timer divides by; 0 for silence. The last isn't heard.
};

/** The same sound for an AdLib. */
struct AdLibSound {
    uint16_t priority = 0;
    std::array<uint8_t, 10> instrument{}; ///< Registers 20h, 40h, 60h, 80h and E0h, for its two operators in turn.
    uint8_t block = 0;                    ///< Its octave.
    std::vector<uint8_t> notes; ///< At each step the low byte of its frequency; 0 for silence. The last isn't heard.
};

/** A song: registers written, and how many ticks go by after each. */
struct Song {
    /** A register written, and how long until the next. */
    struct Write {
        uint8_t reg = 0;
        uint8_t value = 0;
        uint16_t ticks = 0;
    };
    std::vector<Write> writes;
};

/** All that's in the file. */
struct Audio {
    std::vector<SpeakerSound> speaker;
    std::vector<AdLibSound> adLib; ///< The same sounds, in the same order.
    std::vector<Song> songs;
};

/** Reads the file, and checks that it's as long as the program says. */
Error readAudio(std::span<const uint8_t> file, const Program &program, Audio &out);

/** What the games write to an AdLib before anything is played on it. */
void startAdLib(audio::AdLib &chip);

/** A sound as each card plays it, with nothing else playing. */
///@{
audio::Sound toSound(const SpeakerSound &sound, int rate = 44100);
audio::Sound toSound(const AdLibSound &sound, int rate = 44100);
///@}

/** A song as an AdLib plays it, over and over until stopped. */
class SongStream : public audio::Stream {
public:
    /** Plays it `times` over; 0 for ever. */
    SongStream(std::shared_ptr<const Song> song, int rate, int times = 0);

    int read(int16_t *out, int samples) override;
    bool stereo() const override { return false; }
    int rate() const override { return _chip.rate(); }
    bool ended() const override { return _times > 0 && _played >= _times; }

private:
    void tick();

    std::shared_ptr<const Song> _song;
    audio::AdLib _chip;
    int _times;
    int _played = 0;
    size_t _next = 0;    // the write that's due next
    uint32_t _clock = 0; // ticks since the song began
    uint32_t _due = 0;   // when _next is, by _clock
    int64_t _left = 0;   // to the next tick, in samples times the timer's clock
};

/** How many ticks a song takes, once through. */
uint32_t songTicks(const Song &song);

} // namespace reluva::keen::galaxy
