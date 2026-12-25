// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::audio {

/**
 * A decoded sound: signed 16-bit samples, interleaved when stereo. Every
 * decoder in audio produces one.
 */
struct Sound {
    int rate = 0;        // samples per second
    int channels = 0;    // 1 or 2
    int format = 0;      // the source's format: a WAV format tag (kWave*, wav.h), or a kFormat* below
    int sourceBits = 16; // its samples' size as stored (8 for 8-bit PCM), before decoding
    std::vector<int16_t> samples;
    // The part played over and over when it loops, in frames: from
    // loopStart up to (not including) loopEnd; loopEnd 0 for the whole.
    size_t loopStart = 0;
    size_t loopEnd = 0;
    /** How many samples there are for each channel (0 with no channels). */
    size_t frames() const { return channels ? samples.size() / size_t(channels) : 0; }
};

/**
 * For a decoder's most frames: as many as there are. A limit is for files
 * from anyone: a small one can hold hours of silence.
 */
constexpr size_t kAnyLength = SIZE_MAX;
/** What a decoder says of a sound with more. */
constexpr const char *kTooLong = "it's too long";

/** Sound::format for MP3 sources (not a WAV tag in use: those are 16-bit). */
constexpr int kFormatMp3 = 0x10055;
/** Sound::format for Ogg Vorbis and FLAC sources (compressed.h). */
///@{
constexpr int kFormatVorbis = 0x10056;
constexpr int kFormatFlac = 0x10057;
///@}
/** Sound::format for Electronic Arts' codecs (ea_audio.h). */
///@{
constexpr int kFormatEaXa = 0x1ea07;
constexpr int kFormatMicroTalk = 0x1ea09;
///@}

} // namespace reluva::audio
