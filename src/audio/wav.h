// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::audio {

/** WAV format tags (WAVEFORMATEX::wFormatTag) that are read. */
///@{
constexpr int kWavePCM = 1;
constexpr int kWaveMSADPCM = 2;
constexpr int kWaveALaw = 6;
constexpr int kWaveMuLaw = 7;
constexpr int kWaveIMAADPCM = 0x11;
constexpr int kWaveMpegLayer3 = 0x55; // MP3 frames, as one stream (mp3.h)
///@}

/** How sound data is stored: a WAVE file's "fmt " chunk, or an AVI sound stream's format. */
struct WavFormat {
    int tag = 0;
    int channels = 0;
    int rate = 0;
    size_t blockAlign = 0;
    int bits = 0;
    std::vector<int16_t> coefficients; // Microsoft ADPCM's, in pairs; empty for the standard ones
};
/** Reads a format as stored (a WAVEFORMAT, or longer); fails for one that's too short, or not mono or stereo. */
Error readWavFormat(std::span<const uint8_t> data, WavFormat &out);
/**
 * Decodes sound data of that format.
 * @param frameLimit Frames to keep at most, of a compressed format; 0 keeps them all.
 */
Error decodeWavData(const WavFormat &format, std::span<const uint8_t> data, size_t frameLimit, Sound &out);

/** One 8-bit sample of the telephone formats (ITU-T G.711) as 16 bits. */
///@{
int16_t decodeALaw(uint8_t value);
int16_t decodeMuLaw(uint8_t value);
///@}

/** The format tag of a RIFF WAVE file's "fmt " chunk; 0 if it isn't one, or has none. */
int wavFormatTag(std::span<const uint8_t> data);

/**
 * A RIFF WAVE file: 8- and 16-bit PCM, IMA and Microsoft ADPCM (adpcm.h),
 * A-law and mu-law, and MP3 (docs/common/audio/wav.md), mono or stereo. A "smpl"
 * chunk's first loop becomes the Sound's loop; one that
 * doesn't fit the sound is dropped.
 */
Error decodeWav(const std::vector<uint8_t> &data, Sound &out);

/** Apple's IMA ADPCM ("ima4"): packets for each channel in turn, each its own start. */
///@{
constexpr size_t kAppleImaFrames = 64; // to a packet
constexpr size_t kAppleImaBytes = 34;
std::vector<int16_t> decodeAppleIma(std::span<const uint8_t> data, int channels);
///@}

/** A 16-bit PCM WAV file of the sound, for checking it elsewhere. */
std::vector<uint8_t> encodePcmWav(const Sound &sound);

} // namespace reluva::audio
