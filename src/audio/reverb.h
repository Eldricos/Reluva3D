// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A room's reverberation, set by the values of Creative's EAX 3.0 listener
// (as its SDK documents them: no driver's or library's code), for games
// that gave them to a sound card that played them. Written from the
// textbook designs:
//
// - What reaches it: a mono sum of the sounds' reverb sends, through the
//   room's level and its two shelves (room HF above the HF reference,
//   room LF below the LF reference).
// - Early reflections: four taps of a delay line from the reflections'
//   delay, spread by the room's size, alternately left and right, at the
//   reflections' level.
// - Late reverberation: from the reflections' delay plus the reverb's, at
//   the reverb's level: diffused by two allpasses (more with diffusion),
//   then an 8-line feedback delay network (a Hadamard matrix) whose
//   lengths follow the room's size, each line damped to die away 60 dB in
//   the decay time, the HF ratio's times that at the HF reference, the LF
//   ratio's at 0 Hz. Its output is scaled so a longer decay doesn't make
//   it louder, only longer.
// - Left out: the echo and modulation (both nearly always at their
//   defaults, depth 0), the reflections' and reverb's pans (always 0 in
//   the games that use it), air absorption, and the room rolloff.

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::audio {

// EAX 3.0's listener values, in its units (levels in mB, times in
// seconds); the defaults are its own ("generic").
struct ReverbSettings {
    uint32_t environment = 0;     // the preset it was (0 generic; 26 none)
    float environmentSize = 7.5f; // m, 1..100
    float diffusion = 1.0f;       // 0..1
    int32_t room = -1000;         // the whole room effect's level
    int32_t roomHF = -100;        // at the HF reference, relative to room
    int32_t roomLF = 0;           // at the LF reference
    float decayTime = 1.49f;
    float decayHFRatio = 0.83f;
    float decayLFRatio = 1.0f;
    int32_t reflections = -2602; // relative to room
    float reflectionsDelay = 0.007f;
    std::array<float, 3> reflectionsPan{};
    int32_t reverb = 200; // relative to room
    float reverbDelay = 0.011f;
    std::array<float, 3> reverbPan{};
    float echoTime = 0.25f;
    float echoDepth = 0;
    float modulationTime = 0.25f;
    float modulationDepth = 0;
    float airAbsorptionHF = -5; // mB a metre
    float hfReference = 5000;   // Hz
    float lfReference = 250;
    float roomRolloffFactor = 0;
    uint32_t flags = 0x3f;
};

// A level in mB as a gain (0 mB is 1; -10000 is silence).
float millibelGain(float mB);

// A one-pole split of a signal into below and above `hz`: what's below
// times `low`, what's above times `high`.
struct TwoBand {
    float a = 0; // the low-pass's coefficient
    float state = 0;
    void setCutoff(float hz, int rate);
    float process(float in, float low, float high) {
        state += a * (in - state);
        return state * low + (in - state) * high;
    }
};

class Reverb {
public:
    explicit Reverb(int rate);

    void set(const ReverbSettings &settings);
    const ReverbSettings &settings() const { return _settings; }
    // Adds `frames` stereo frames of reverberation (interleaved) for the
    // mono `send`. Settings take effect at the next call.
    void process(const float *send, float *out, int frames);
    // Its delay lines emptied.
    void clear();

private:
    struct Line {
        std::vector<float> buffer;
        size_t pos = 0;
        size_t length = 1;
        float dampA = 0; // a one-pole low-pass: the trip's loss, more for the highs
        float dampB = 1;
        float dampState = 0;
        float read() const { return buffer[(pos + buffer.size() - length) % buffer.size()]; }
        void write(float v) {
            buffer[pos] = v;
            pos = (pos + 1) % buffer.size();
        }
    };
    struct Allpass {
        std::vector<float> buffer;
        size_t pos = 0;
        float gain = 0;
        float process(float in);
    };
    void configure();

    int _rate;
    ReverbSettings _settings;
    bool _changed = true;
    TwoBand _inHigh;         // room HF
    TwoBand _inLow;          // room LF
    std::vector<float> _pre; // the input's delay line: reflections and the late reverb's start
    size_t _prePos = 0;
    std::array<size_t, 4> _reflectionTaps{};
    size_t _lateTap = 0;
    float _roomGain = 0;
    float _reflectionsGain = 0;
    float _lateGain = 0;
    std::array<Allpass, 2> _diffusers;
    std::array<Line, 8> _lines;
};

} // namespace reluva::audio
