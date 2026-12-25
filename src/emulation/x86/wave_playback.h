// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/mp3.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <vector>

namespace reluva::x86 {

/**
 * An open waveOut device's sound, for 32- and 16-bit programs: the buffers
 * a program writes, played one after another. A buffer goes by its header's
 * address, which this only keeps.
 */
class WavePlayback {
public:
    /** What a WAVEFORMAT asks for. */
    struct Format {
        int tag = 0;
        int channels = 0;
        uint32_t rate = 0;
        int blockAlign = 0;
        int bits = 0;
        uint32_t bytesPerSecond = 0;
        std::vector<int16_t> coefficients; // Microsoft ADPCM's own, in pairs; none for the standard ones
        /** Whether it can be played: PCM of 8 or 16 bits, in one channel or two. */
        bool playable() const;
        /**
         * Whether it can be played once decoded, as the wave mapper does
         * through the Audio Compression Manager's codecs: Microsoft or IMA
         * ADPCM, or MP3 if `mp3`.
         */
        bool decodable(bool mp3) const;
    };
    /** The headers' flags that are the program's. */
    ///@{
    static constexpr uint32_t kBeginLoop = 4;
    static constexpr uint32_t kEndLoop = 8;
    ///@}

    /** At a volume (setVolume); the mixer has to outlive this. A format that isn't PCM is decoded as it's written. */
    WavePlayback(audio::Mixer &mixer, const Format &format, uint32_t volume);
    ~WavePlayback();
    WavePlayback(const WavePlayback &) = delete;
    WavePlayback &operator=(const WavePlayback &) = delete;

    /**
     * Queues a buffer. Those of a loop play when its last is written, and
     * are finished together, when it's done.
     * @param flags The header's.
     * @param loops How often a loop that begins here plays.
     * @return False if it isn't whole samples (of PCM).
     */
    bool write(uint32_t header, std::span<const uint8_t> data, uint32_t flags, uint32_t loops);
    /** Whether any have been played that finished() hasn't given. */
    bool hasFinished() const;
    /** The headers of those, in order. */
    std::vector<uint32_t> finished();
    /** Drops what's queued, and gives its headers. */
    std::vector<uint32_t> reset();
    /** Whether any are queued. */
    bool isBusy() const { return !_pending.empty(); }

    /** Left in the low half, right in the high one, each up to 0xffff. */
    ///@{
    void setVolume(uint32_t volume);
    uint32_t volume() const { return _volume; }
    ///@}
    /** Holds it where it is, or lets it go on. */
    void setPaused(bool paused) { _mixer.setPaused(_output, paused); }
    /** The loop playing ends when it next comes round. */
    void breakLoop() { _queue->breakLoop(); }
    /**
     * How far it has played, in the units of an MMTIME's kind: milliseconds
     * or samples, or bytes for any other, which then becomes bytes'. A
     * decoded format's bytes are its bytes a second's share of the time.
     */
    uint32_t position(uint32_t &kind) const;

private:
    void start();
    std::vector<int16_t> decode(std::span<const uint8_t> data);

    audio::Mixer &_mixer;
    Format _format;
    std::shared_ptr<audio::SoundQueue> _queue;
    std::deque<uint32_t> _pending; // the headers of the sounds queued, and of _held
    // A loop whose last buffer hasn't been written yet.
    struct Held {
        std::shared_ptr<const audio::Sound> sound;
        audio::SoundQueue::Loop loop;
    };
    std::vector<Held> _held;
    audio::SoundHandle _output = audio::kNoSound;
    std::unique_ptr<audio::Mp3Stream> _mp3; // MP3's frames carry on from one buffer to the next
    uint32_t _volume;
};

} // namespace reluva::x86
