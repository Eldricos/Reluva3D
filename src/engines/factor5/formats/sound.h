// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::factor5 {

/** Reads one of the front end's `.SAD` sounds (docs/engines/factor5/games/rogue/formats/sad.md). */
Error parseFrontEndSound(std::span<const uint8_t> data, audio::Sound &out);

/** A sample of the game's sound library, by `sdir_SND` (docs/engines/factor5/games/rogue/formats/snd.md). */
struct Sample {
    int id = 0;
    uint32_t offset = 0; // in `samp_SND`
    int rate = 0;
    int key = 0; // the note it's at `rate` for
    uint32_t frames = 0;
    uint32_t loopStart = 0;
    uint32_t loopFrames = 0; // 0 when it doesn't loop
};

/** Reads the list of samples, `sdir_SND`. */
Error parseSampleList(std::span<const uint8_t> data, std::vector<Sample> &out);

/** A sample's sound out of `samp_SND`. */
Error readSample(const Sample &sample, std::span<const uint8_t> samples, audio::Sound &out);

/** A clip of `speech`; packed as GSM 06.10, at 8000 or 16000 samples a second. */
struct SpeechClip {
    uint32_t offset = 0;
    uint32_t size = 0; // 0 for one that isn't there
    int frames = 0;
    int rate = 0;
    bool flagged = false; // bit 24 of its place in the index: the clips at 16000
};

/** Reads `speech`'s index and each clip's header. */
Error parseSpeech(std::span<const uint8_t> data, std::vector<SpeechClip> &out);

/** A clip's sound out of `speech`; empty for one that isn't there. */
Error readSpeech(const SpeechClip &clip, std::span<const uint8_t> data, audio::Sound &out);

/** The size of a sample in `sdir_SND`, for the tests that build one. */
constexpr size_t kSampleEntrySize = 24;

} // namespace reluva::factor5
