// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/general_midi.h"

#include "common/maths.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <mutex>
#include <random>
#include <utility>
#include <vector>

namespace reluva::audio {

namespace {

std::complex<double> polar(double length, double angle) {
    return {length * maths::cos(angle), length * maths::sin(angle)};
}

constexpr double kTau = 6.283185307179586;

/** Which partials a tone has, and how loud each is before its slope. */
enum class Tone {
    kFull,     // every harmonic
    kOdd,      // the odd ones: a closed pipe, a square wave
    kPulse,    // a pulse `shape` of the period wide
    kPlucked,  // a string plucked at `shape` of its length
    kVoice,    // every harmonic, louder near a vowel's formants
    kTunedBar, // a bar cut so its partials are 1:4:10 (vibraphone, marimba)
    kFreeBar,  // a plain bar's, 1:2.76:5.40:8.93
    kBell,     // a church bell's: hum, prime, tierce, quint, nominal...
    kNoise,    // none: only breath
};

/**
 * How a program is made. Times in seconds; a `fall` is the time to fall
 * 60 dB at middle C (longer below it, shorter above), 0 a note held at
 * full until it's let go.
 */
struct Recipe {
    Tone tone = Tone::kFull;
    double slope = 1; // a harmonic n is n^-slope as loud
    double shape = 0.2;
    double cutoff = 5000; // Hz above which partials are weaker still
    double attack = 0.005;
    double fall = 0;
    double release = 0.3;
    double darken = 0.15; // how much sooner each higher harmonic dies; held, how much later it comes
    double detune = 0;    // cents either side, for more than one player
    double vibrato = 0;   // cents
    double breath = 0;    // noise, as a share of the tone
    double breathHz = 3000;
    double drive = 0;   // how hard an amplifier clips it
    double flutter = 0; // Hz it goes on and off at
    double level = 1;
};

// General MIDI's programs, in its order.
constexpr std::array<Recipe, 128> kPrograms = {{
    // Pianos.
    {.tone = Tone::kPlucked, .slope = 0.9, .shape = 0.12, .cutoff = 3500, .fall = 7, .darken = 0.35, .breath = 0.1},
    {.tone = Tone::kPlucked, .slope = 0.8, .shape = 0.12, .cutoff = 5000, .fall = 6.5, .darken = 0.3, .breath = 0.12},
    {.tone = Tone::kPlucked, .slope = 0.8, .shape = 0.12, .cutoff = 4000, .fall = 6, .darken = 0.25, .detune = 3},
    {.tone = Tone::kPlucked, .slope = 0.8, .shape = 0.12, .cutoff = 4500, .fall = 5, .darken = 0.3, .detune = 12},
    {.slope = 2.2, .cutoff = 2500, .fall = 6, .darken = 0.8, .breath = 0.03},
    {.slope = 1.7, .cutoff = 5000, .fall = 6, .darken = 0.9, .detune = 3},
    {.tone = Tone::kPlucked, .slope = 0.4, .shape = 0.1, .cutoff = 6000, .fall = 3, .darken = 0.1, .breath = 0.1},
    {.tone = Tone::kPulse, .slope = 0.1, .shape = 0.15, .cutoff = 4500, .fall = 2.5, .release = 0.1, .darken = 0.15},
    // Struck metal and wood.
    {.tone = Tone::kFreeBar, .slope = 1.2, .fall = 2.5, .release = 1.5, .darken = 1.5},
    {.tone = Tone::kFreeBar, .slope = 0.8, .cutoff = 8000, .fall = 3, .release = 2, .darken = 0.8, .level = 0.7},
    {.tone = Tone::kFreeBar, .slope = 1, .fall = 2, .release = 1.5, .darken = 0.6},
    {.tone = Tone::kTunedBar, .slope = 1.5, .fall = 6, .release = 1.5, .darken = 3},
    {.tone = Tone::kTunedBar, .slope = 1, .fall = 0.9, .release = 0.7, .darken = 3, .breath = 0.1},
    {.tone = Tone::kFreeBar, .slope = 0.6, .cutoff = 6000, .fall = 0.5, .release = 0.5, .darken = 1, .breath = 0.2},
    {.tone = Tone::kBell, .slope = 0.7, .fall = 7, .release = 4, .darken = 0.5},
    {.tone = Tone::kPlucked, .slope = 0.8, .shape = 0.3, .fall = 3, .release = 1.5, .darken = 0.2, .detune = 5},
    // Organs.
    {.slope = 0.9, .cutoff = 2500, .attack = 0.01, .release = 0.08, .darken = 0},
    {.slope = 0.8, .cutoff = 2500, .attack = 0.005, .release = 0.08, .darken = 0, .breath = 0.05},
    {.slope = 0.8, .cutoff = 3500, .attack = 0.005, .release = 0.08, .darken = 0, .vibrato = 12, .drive = 1.5},
    {.slope = 0.7, .cutoff = 4000, .attack = 0.06, .release = 0.7, .darken = 0, .detune = 4},
    {.slope = 0.8, .cutoff = 3000, .attack = 0.05, .release = 0.2, .detune = 3, .breath = 0.02},
    {.slope = 0.5, .cutoff = 4000, .attack = 0.04, .release = 0.15, .detune = 8},
    {.slope = 0.6, .cutoff = 3500, .attack = 0.03, .release = 0.1, .vibrato = 8, .breath = 0.03},
    {.slope = 0.5, .cutoff = 4000, .attack = 0.04, .release = 0.15, .detune = 12},
    // Guitars.
    {.tone = Tone::kPlucked, .slope = 1.1, .shape = 0.3, .cutoff = 2500, .fall = 3, .darken = 0.35, .breath = 0.05},
    {.tone = Tone::kPlucked, .slope = 0.7, .shape = 0.15, .cutoff = 5000, .fall = 4, .darken = 0.2, .breath = 0.05},
    {.tone = Tone::kPlucked, .slope = 1.4, .shape = 0.35, .cutoff = 2000, .fall = 4, .darken = 0.4},
    {.tone = Tone::kPlucked, .slope = 0.8, .shape = 0.2, .cutoff = 4000, .fall = 5, .darken = 0.2},
    {.tone = Tone::kPlucked, .slope = 1, .shape = 0.1, .cutoff = 2500, .fall = 0.35, .release = 0.1, .breath = 0.1},
    {.tone = Tone::kPlucked, .shape = 0.2, .cutoff = 4000, .fall = 14, .darken = 0.02, .drive = 3, .level = 0.9},
    {.tone = Tone::kPlucked, .shape = 0.2, .cutoff = 4500, .fall = 20, .darken = 0.01, .drive = 8, .level = 0.9},
    {.slope = 1.5, .cutoff = 4000, .attack = 0.01, .fall = 4, .release = 0.5, .darken = 0.3},
    // Basses.
    {.tone = Tone::kPlucked, .slope = 1.5, .shape = 0.3, .cutoff = 1200, .fall = 3, .darken = 0.4, .breath = 0.05},
    {.tone = Tone::kPlucked, .slope = 1.3, .shape = 0.25, .cutoff = 1500, .fall = 5, .darken = 0.3},
    {.tone = Tone::kPlucked, .slope = 0.9, .shape = 0.15, .cutoff = 2500, .fall = 5, .darken = 0.2, .breath = 0.05},
    {.tone = Tone::kPlucked, .slope = 1.4, .shape = 0.3, .cutoff = 1500, .attack = 0.02, .fall = 6, .darken = 0.2},
    {.tone = Tone::kPlucked, .slope = 0.5, .shape = 0.1, .cutoff = 4000, .fall = 3, .darken = 0.4, .breath = 0.1},
    {.tone = Tone::kPlucked, .slope = 0.5, .shape = 0.15, .cutoff = 4500, .fall = 2.5, .darken = 0.4, .breath = 0.1},
    {.slope = 1, .cutoff = 1800, .fall = 8, .release = 0.1, .darken = 0.25},
    {.tone = Tone::kPulse, .slope = 0.2, .shape = 0.3, .cutoff = 1500, .fall = 6, .release = 0.1, .darken = 0.3},
    // Strings, one player each and then the harp and drums.
    {.slope = 0.9, .cutoff = 4500, .attack = 0.06, .release = 0.2, .vibrato = 14, .breath = 0.03},
    {.slope = 1, .cutoff = 3500, .attack = 0.07, .release = 0.2, .vibrato = 12, .breath = 0.03},
    {.slope = 1, .cutoff = 2800, .attack = 0.08, .release = 0.25, .vibrato = 10, .breath = 0.03},
    {.slope = 1.1, .cutoff = 2000, .attack = 0.1, .release = 0.25, .vibrato = 6, .breath = 0.03},
    {.slope = 1, .cutoff = 4000, .attack = 0.05, .release = 0.4, .detune = 8, .flutter = 13},
    {.tone = Tone::kPlucked, .slope = 1.1, .shape = 0.25, .cutoff = 3000, .fall = 0.6, .release = 0.5, .detune = 5},
    {.tone = Tone::kPlucked, .slope = 1.3, .shape = 0.4, .cutoff = 3000, .fall = 4, .release = 1.5, .darken = 0.4},
    {.slope = 2, .cutoff = 500, .fall = 2, .release = 1.5, .darken = 0.8, .breath = 0.3, .breathHz = 300},
    // Ensembles.
    {.slope = 1, .cutoff = 3500, .attack = 0.09, .release = 0.5, .detune = 9, .vibrato = 4},
    {.slope = 1.1, .cutoff = 3000, .attack = 0.25, .release = 0.8, .detune = 9, .vibrato = 4},
    {.slope = 0.9, .cutoff = 3500, .attack = 0.08, .release = 0.6, .detune = 12},
    {.slope = 1, .cutoff = 2500, .attack = 0.2, .release = 0.9, .detune = 14},
    {.tone = Tone::kVoice, .slope = 0.9, .shape = 700, .attack = 0.12, .release = 0.5, .detune = 10, .breath = 0.05},
    {.tone = Tone::kVoice, .slope = 1, .shape = 450, .attack = 0.08, .release = 0.4, .detune = 7, .breath = 0.04},
    {.tone = Tone::kVoice, .slope = 1, .shape = 500, .attack = 0.05, .release = 0.4, .detune = 5, .vibrato = 5},
    {.slope = 0.6, .cutoff = 6000, .fall = 1, .release = 0.4, .detune = 10, .breath = 0.4, .level = 1.2},
    // Brass.
    {.slope = 0.7, .cutoff = 4500, .attack = 0.03, .release = 0.12, .darken = 0.35, .vibrato = 4},
    {.slope = 0.9, .cutoff = 3000, .attack = 0.04, .release = 0.15, .darken = 0.4, .vibrato = 3},
    {.slope = 1.3, .cutoff = 1500, .attack = 0.05, .release = 0.15, .darken = 0.4},
    {.tone = Tone::kPulse, .slope = 0, .shape = 0.1, .cutoff = 4500, .attack = 0.03, .release = 0.12, .vibrato = 5},
    {.slope = 1.4, .cutoff = 2000, .attack = 0.06, .release = 0.2, .darken = 0.4},
    {.slope = 0.7, .cutoff = 4500, .attack = 0.03, .release = 0.15, .darken = 0.35, .detune = 7},
    {.slope = 0.8, .cutoff = 4000, .attack = 0.02, .release = 0.25, .darken = 0.25, .detune = 8},
    {.slope = 1, .cutoff = 2800, .attack = 0.05, .release = 0.3, .darken = 0.4, .detune = 8},
    // Reeds.
    {.tone = Tone::kPulse, .slope = 0.4, .shape = 0.25, .cutoff = 3500, .attack = 0.03, .vibrato = 8, .breath = 0.05},
    {.tone = Tone::kPulse, .slope = 0.4, .shape = 0.22, .cutoff = 3000, .attack = 0.03, .vibrato = 7, .breath = 0.05},
    {.tone = Tone::kPulse, .slope = 0.5, .shape = 0.2, .cutoff = 2500, .attack = 0.04, .vibrato = 7, .breath = 0.06},
    {.tone = Tone::kPulse, .slope = 0.5, .shape = 0.18, .cutoff = 2000, .attack = 0.04, .vibrato = 4, .breath = 0.05},
    {.tone = Tone::kPulse, .slope = 0.1, .shape = 0.12, .cutoff = 4500, .attack = 0.04, .release = 0.15, .vibrato = 8},
    {.tone = Tone::kPulse, .slope = 0.4, .shape = 0.15, .cutoff = 3000, .attack = 0.04, .release = 0.15, .vibrato = 6},
    {.tone = Tone::kPulse, .slope = 0.6, .shape = 0.15, .cutoff = 1800, .attack = 0.04, .release = 0.15},
    {.tone = Tone::kOdd, .slope = 1.1, .cutoff = 3000, .attack = 0.04, .release = 0.15, .breath = 0.02},
    // Pipes.
    {.slope = 1.8, .cutoff = 5000, .attack = 0.03, .release = 0.15, .vibrato = 8, .breath = 0.06},
    {.slope = 2, .cutoff = 3500, .attack = 0.04, .release = 0.15, .vibrato = 10, .breath = 0.08},
    {.tone = Tone::kOdd, .slope = 2, .cutoff = 3500, .attack = 0.03, .release = 0.12, .breath = 0.05},
    {.tone = Tone::kOdd, .slope = 2.2, .cutoff = 3000, .attack = 0.05, .vibrato = 6, .breath = 0.25, .breathHz = 2000},
    {.slope = 2.5, .cutoff = 2500, .attack = 0.05, .breath = 0.35, .breathHz = 1500},
    {.slope = 1.6, .cutoff = 3000, .attack = 0.05, .vibrato = 15, .breath = 0.25, .breathHz = 2500},
    {.slope = 4, .attack = 0.04, .release = 0.15, .vibrato = 12, .breath = 0.04},
    {.slope = 2.8, .attack = 0.03, .release = 0.12, .vibrato = 6, .breath = 0.05},
    // Synthesizer leads.
    {.tone = Tone::kOdd, .slope = 1, .cutoff = 6000, .release = 0.12, .darken = 0},
    {.slope = 1, .cutoff = 6000, .release = 0.12, .darken = 0, .detune = 4},
    {.slope = 2.2, .cutoff = 4000, .attack = 0.02, .release = 0.15, .breath = 0.1},
    {.tone = Tone::kPulse, .slope = 0.2, .shape = 0.3, .cutoff = 5000, .attack = 0.01, .release = 0.12, .breath = 0.1},
    {.slope = 0.8, .cutoff = 5000, .release = 0.12, .darken = 0, .drive = 3},
    {.tone = Tone::kVoice, .slope = 0.8, .shape = 700, .attack = 0.02, .release = 0.15, .detune = 4},
    {.slope = 0.8, .cutoff = 5000, .release = 0.12, .darken = 0, .detune = 10},
    {.slope = 0.8, .cutoff = 4000, .release = 0.12, .darken = 0.1, .detune = 3, .drive = 1.5},
    // Synthesizer pads.
    {.slope = 1.2, .cutoff = 4000, .attack = 0.15, .release = 1.2, .detune = 8, .breath = 0.08},
    {.slope = 1.4, .cutoff = 2000, .attack = 0.3, .release = 1.2, .detune = 8},
    {.slope = 0.9, .cutoff = 4000, .attack = 0.05, .release = 0.8, .detune = 10},
    {.tone = Tone::kVoice, .slope = 1, .shape = 600, .attack = 0.3, .release = 1.2, .detune = 10},
    {.tone = Tone::kOdd, .slope = 1.2, .cutoff = 4000, .attack = 0.4, .release = 1.5, .detune = 6},
    {.tone = Tone::kFreeBar, .slope = 1, .attack = 0.2, .release = 1.5, .detune = 6},
    {.tone = Tone::kVoice, .slope = 1.1, .shape = 800, .attack = 0.5, .release = 1.5, .detune = 8},
    {.slope = 0.8, .cutoff = 4500, .attack = 0.8, .release = 1.5, .darken = 1, .detune = 9},
    // Synthesizer effects.
    {.tone = Tone::kFreeBar, .slope = 0.6, .cutoff = 6000, .fall = 5, .release = 1.5, .breath = 0.2, .flutter = 9},
    {.slope = 1.1, .cutoff = 3000, .attack = 0.6, .release = 1.5, .darken = 0.8, .detune = 12},
    {.tone = Tone::kBell, .slope = 0.6, .cutoff = 7000, .fall = 4, .release = 2, .darken = 0.4, .detune = 4},
    {.tone = Tone::kPlucked, .slope = 0.8, .fall = 5, .release = 1.5, .darken = 0.2, .detune = 7, .breath = 0.1},
    {.tone = Tone::kBell, .slope = 1, .cutoff = 6000, .attack = 0.05, .release = 1.5, .detune = 6},
    {.tone = Tone::kVoice, .slope = 1, .shape = 350, .attack = 0.4, .release = 1.5, .detune = 14, .breath = 0.15},
    {.slope = 1.3, .cutoff = 3500, .fall = 4, .release = 1.5, .darken = 0.3, .detune = 10},
    {.slope = 0.9, .cutoff = 4500, .attack = 0.05, .release = 1, .detune = 8, .vibrato = 10},
    // From around the world.
    {.tone = Tone::kPlucked, .slope = 0.3, .shape = 0.07, .cutoff = 5000, .fall = 4, .darken = 0.08, .detune = 4},
    {.tone = Tone::kPlucked, .slope = 0.6, .shape = 0.12, .cutoff = 5000, .fall = 1.2, .darken = 0.2, .breath = 0.1},
    {.tone = Tone::kPlucked, .slope = 0.6, .shape = 0.1, .cutoff = 4500, .fall = 1, .darken = 0.2, .breath = 0.25},
    {.tone = Tone::kPlucked, .slope = 0.7, .shape = 0.15, .cutoff = 4500, .fall = 2.5, .darken = 0.2, .breath = 0.05},
    {.tone = Tone::kTunedBar, .slope = 1.3, .fall = 1.5, .release = 0.8, .darken = 2, .breath = 0.05},
    {.tone = Tone::kPulse, .slope = 0.1, .shape = 0.12, .cutoff = 4500, .attack = 0.03, .release = 0.1, .detune = 3},
    {.slope = 0.8, .cutoff = 4500, .attack = 0.05, .release = 0.15, .vibrato = 14, .breath = 0.05},
    {.tone = Tone::kPulse, .slope = 0, .shape = 0.08, .cutoff = 5000, .attack = 0.03, .release = 0.12, .vibrato = 14},
    // Percussion with a pitch.
    {.tone = Tone::kBell, .slope = 1, .cutoff = 8000, .fall = 1.5, .release = 1, .darken = 0.3, .level = 0.8},
    {.tone = Tone::kFreeBar, .slope = 0.5, .cutoff = 6000, .fall = 0.6, .release = 0.4, .darken = 0.4},
    {.slope = 1.3, .cutoff = 4000, .fall = 2, .release = 0.8, .darken = 0.9, .detune = 3},
    {.tone = Tone::kFreeBar, .slope = 1.2, .fall = 0.2, .release = 0.2, .darken = 1, .breath = 0.3, .breathHz = 1500},
    {.slope = 2.5, .cutoff = 400, .fall = 1.2, .release = 1, .darken = 1, .breath = 0.4, .breathHz = 200},
    {.slope = 2, .cutoff = 900, .fall = 1, .release = 0.8, .darken = 0.8, .breath = 0.15, .breathHz = 600},
    {.slope = 2.5, .cutoff = 1500, .fall = 1, .release = 0.8, .darken = 0.8, .breath = 0.1},
    {.tone = Tone::kNoise, .attack = 1.5, .release = 0.1, .breath = 1, .breathHz = 6000, .level = 0.6},
    // Sound effects.
    {.tone = Tone::kNoise, .attack = 0.02, .fall = 0.25, .release = 0.1, .breath = 1, .breathHz = 3500, .level = 0.5},
    {.tone = Tone::kNoise, .attack = 0.1, .fall = 0.8, .release = 0.2, .breath = 1, .breathHz = 2000, .level = 0.5},
    {.tone = Tone::kNoise, .attack = 1.5, .release = 2, .breath = 1, .breathHz = 900, .level = 0.7},
    {.slope = 4, .attack = 0.02, .release = 0.1, .vibrato = 500, .flutter = 7, .level = 0.6},
    {.tone = Tone::kFreeBar, .slope = 0.5, .release = 0.2, .flutter = 20, .level = 0.6},
    {.tone = Tone::kNoise, .attack = 0.2, .release = 0.5, .breath = 1, .breathHz = 300, .flutter = 11},
    {.tone = Tone::kNoise, .attack = 0.4, .release = 1, .breath = 1, .breathHz = 1800, .flutter = 3, .level = 0.7},
    {.tone = Tone::kNoise, .fall = 1.2, .release = 1, .breath = 1, .breathHz = 500, .level = 1.5},
}};

/**
 * How a drum is made: a skin (or a block, or a bell) whose pitch drops
 * from `from` to `to` Hz as it's struck, noise around a pitch, and metal,
 * many partials with no common pitch from `metal` Hz up. Each has its
 * level and the seconds it takes to fall 60 dB.
 */
struct Drum {
    int key = 0;
    double from = 0;
    double to = 0;
    double tone = 0;
    double toneFall = 0.2;
    double noiseHz = 0;
    double noise = 0;
    double noiseFall = 0.2;
    double metalHz = 0;
    double metal = 0;
    double metalFall = 0.2;
    int bursts = 1; // times the noise starts, a hundredth of a second apart
    int group = 0;  // drums that silence each other
    double level = 1;
    double pan = 0; // -0.5 to 0.5
};

// General MIDI's drum keys.
constexpr Drum kDrumKeys[] = {
    // Bass drums, side stick, snares and clap.
    {.key = 35,
     .from = 110,
     .to = 45,
     .tone = 1,
     .toneFall = 0.5,
     .noiseHz = 200,
     .noise = 0.2,
     .noiseFall = 0.05,
     .level = 1.6},
    {.key = 36,
     .from = 140,
     .to = 52,
     .tone = 1,
     .toneFall = 0.4,
     .noiseHz = 1500,
     .noise = 0.15,
     .noiseFall = 0.03,
     .level = 1.6},
    {.key = 37,
     .from = 1700,
     .to = 1600,
     .tone = 0.7,
     .toneFall = 0.05,
     .noiseHz = 2500,
     .noise = 0.6,
     .noiseFall = 0.04,
     .level = 0.8},
    {.key = 38,
     .from = 230,
     .to = 180,
     .tone = 0.7,
     .toneFall = 0.18,
     .noiseHz = 3000,
     .noise = 1,
     .noiseFall = 0.25,
     .level = 1.2},
    {.key = 39, .noiseHz = 1300, .noise = 1, .noiseFall = 0.18, .bursts = 3},
    {.key = 40,
     .from = 300,
     .to = 220,
     .tone = 0.6,
     .toneFall = 0.15,
     .noiseHz = 4000,
     .noise = 1,
     .noiseFall = 0.22,
     .level = 1.2},
    // Toms, low to high, among the hi-hats.
    {.key = 41,
     .from = 110,
     .to = 75,
     .tone = 1,
     .toneFall = 0.8,
     .noiseHz = 500,
     .noise = 0.15,
     .noiseFall = 0.06,
     .level = 1.3,
     .pan = 0.25},
    {.key = 42,
     .noiseHz = 9000,
     .noise = 1,
     .noiseFall = 0.07,
     .metalHz = 3200,
     .metal = 0.3,
     .metalFall = 0.06,
     .group = 1,
     .level = 0.5,
     .pan = -0.15},
    {.key = 43,
     .from = 130,
     .to = 90,
     .tone = 1,
     .toneFall = 0.75,
     .noiseHz = 500,
     .noise = 0.15,
     .noiseFall = 0.06,
     .level = 1.3,
     .pan = 0.18},
    {.key = 44,
     .noiseHz = 8000,
     .noise = 1,
     .noiseFall = 0.09,
     .metalHz = 2900,
     .metal = 0.3,
     .metalFall = 0.08,
     .group = 1,
     .level = 0.4,
     .pan = -0.15},
    {.key = 45,
     .from = 155,
     .to = 110,
     .tone = 1,
     .toneFall = 0.7,
     .noiseHz = 600,
     .noise = 0.15,
     .noiseFall = 0.06,
     .level = 1.2,
     .pan = 0.1},
    {.key = 46,
     .noiseHz = 9000,
     .noise = 1,
     .noiseFall = 0.8,
     .metalHz = 3200,
     .metal = 0.3,
     .metalFall = 0.7,
     .group = 1,
     .level = 0.5,
     .pan = -0.15},
    {.key = 47,
     .from = 185,
     .to = 135,
     .tone = 1,
     .toneFall = 0.65,
     .noiseHz = 700,
     .noise = 0.15,
     .noiseFall = 0.06,
     .level = 1.2,
     .pan = 0.02},
    {.key = 48,
     .from = 220,
     .to = 160,
     .tone = 1,
     .toneFall = 0.6,
     .noiseHz = 700,
     .noise = 0.15,
     .noiseFall = 0.06,
     .level = 1.2,
     .pan = -0.08},
    {.key = 49,
     .noiseHz = 6500,
     .noise = 1,
     .noiseFall = 2.2,
     .metalHz = 2100,
     .metal = 0.35,
     .metalFall = 1.8,
     .level = 0.8,
     .pan = -0.2},
    {.key = 50,
     .from = 260,
     .to = 195,
     .tone = 1,
     .toneFall = 0.55,
     .noiseHz = 800,
     .noise = 0.15,
     .noiseFall = 0.06,
     .level = 1.2,
     .pan = -0.18},
    // Cymbals, tambourine, cowbell and the like.
    {.key = 51,
     .noiseHz = 8000,
     .noise = 0.4,
     .noiseFall = 1.2,
     .metalHz = 2700,
     .metal = 0.7,
     .metalFall = 1.6,
     .level = 0.5,
     .pan = 0.2},
    {.key = 52,
     .noiseHz = 4500,
     .noise = 1,
     .noiseFall = 1.4,
     .metalHz = 1300,
     .metal = 0.6,
     .metalFall = 1.2,
     .level = 0.8,
     .pan = 0.2},
    {.key = 53,
     .noiseHz = 7000,
     .noise = 0.1,
     .noiseFall = 0.5,
     .metalHz = 1900,
     .metal = 1,
     .metalFall = 1.5,
     .level = 0.5,
     .pan = 0.2},
    {.key = 54,
     .noiseHz = 9000,
     .noise = 0.8,
     .noiseFall = 0.25,
     .metalHz = 5200,
     .metal = 0.6,
     .metalFall = 0.2,
     .bursts = 2,
     .level = 0.5},
    {.key = 55,
     .noiseHz = 7500,
     .noise = 1,
     .noiseFall = 0.9,
     .metalHz = 2600,
     .metal = 0.3,
     .metalFall = 0.8,
     .level = 0.7,
     .pan = -0.1},
    {.key = 56,
     .from = 560,
     .to = 560,
     .tone = 0.6,
     .toneFall = 0.3,
     .metalHz = 830,
     .metal = 0.7,
     .metalFall = 0.25,
     .level = 0.7},
    {.key = 57,
     .noiseHz = 6000,
     .noise = 1,
     .noiseFall = 2,
     .metalHz = 1900,
     .metal = 0.35,
     .metalFall = 1.7,
     .level = 0.8,
     .pan = 0.2},
    {.key = 58,
     .from = 160,
     .to = 150,
     .tone = 0.4,
     .toneFall = 0.3,
     .noiseHz = 2500,
     .noise = 0.8,
     .noiseFall = 0.7,
     .bursts = 6,
     .level = 0.7},
    {.key = 59,
     .noiseHz = 8500,
     .noise = 0.5,
     .noiseFall = 1.1,
     .metalHz = 2900,
     .metal = 0.6,
     .metalFall = 1.5,
     .level = 0.5,
     .pan = 0.2},
    // Hand drums: bongos, congas, timbales.
    {.key = 60,
     .from = 420,
     .to = 390,
     .tone = 1,
     .toneFall = 0.18,
     .noiseHz = 2500,
     .noise = 0.15,
     .noiseFall = 0.02,
     .pan = 0.2},
    {.key = 61,
     .from = 300,
     .to = 270,
     .tone = 1,
     .toneFall = 0.22,
     .noiseHz = 2000,
     .noise = 0.15,
     .noiseFall = 0.02,
     .pan = 0.2},
    {.key = 62,
     .from = 340,
     .to = 320,
     .tone = 1,
     .toneFall = 0.08,
     .noiseHz = 2500,
     .noise = 0.3,
     .noiseFall = 0.03,
     .pan = -0.2},
    {.key = 63,
     .from = 330,
     .to = 290,
     .tone = 1,
     .toneFall = 0.35,
     .noiseHz = 2000,
     .noise = 0.12,
     .noiseFall = 0.02,
     .pan = -0.2},
    {.key = 64,
     .from = 230,
     .to = 195,
     .tone = 1,
     .toneFall = 0.4,
     .noiseHz = 1500,
     .noise = 0.12,
     .noiseFall = 0.02,
     .pan = -0.2},
    {.key = 65,
     .from = 420,
     .to = 380,
     .tone = 0.8,
     .toneFall = 0.4,
     .noiseHz = 3000,
     .noise = 0.3,
     .noiseFall = 0.06,
     .metalHz = 900,
     .metal = 0.2,
     .metalFall = 0.3,
     .pan = 0.1},
    {.key = 66,
     .from = 290,
     .to = 260,
     .tone = 0.8,
     .toneFall = 0.45,
     .noiseHz = 2500,
     .noise = 0.3,
     .noiseFall = 0.06,
     .metalHz = 700,
     .metal = 0.2,
     .metalFall = 0.3,
     .pan = 0.1},
    // Agogos, cabasa, maracas, whistles, guiros, claves and blocks.
    {.key = 67,
     .from = 1150,
     .to = 1150,
     .tone = 0.7,
     .toneFall = 0.4,
     .metalHz = 1720,
     .metal = 0.4,
     .metalFall = 0.3,
     .level = 0.6,
     .pan = -0.2},
    {.key = 68,
     .from = 800,
     .to = 800,
     .tone = 0.7,
     .toneFall = 0.4,
     .metalHz = 1200,
     .metal = 0.4,
     .metalFall = 0.3,
     .level = 0.6,
     .pan = -0.2},
    {.key = 69, .noiseHz = 8000, .noise = 1, .noiseFall = 0.12, .bursts = 2, .level = 0.4, .pan = -0.2},
    {.key = 70, .noiseHz = 7000, .noise = 1, .noiseFall = 0.08, .level = 0.4, .pan = -0.2},
    {.key = 71,
     .from = 2350,
     .to = 2350,
     .tone = 1,
     .toneFall = 0.35,
     .noiseHz = 2400,
     .noise = 0.25,
     .noiseFall = 0.3,
     .group = 2,
     .level = 0.4,
     .pan = 0.2},
    {.key = 72,
     .from = 2200,
     .to = 2200,
     .tone = 1,
     .toneFall = 1,
     .noiseHz = 2300,
     .noise = 0.25,
     .noiseFall = 0.9,
     .group = 2,
     .level = 0.4,
     .pan = 0.2},
    {.key = 73, .noiseHz = 3500, .noise = 1, .noiseFall = 0.08, .bursts = 6, .group = 3, .level = 0.6, .pan = 0.2},
    {.key = 74, .noiseHz = 3200, .noise = 1, .noiseFall = 0.12, .bursts = 24, .group = 3, .level = 0.6, .pan = 0.2},
    {.key = 75, .from = 2500, .to = 2500, .tone = 1, .toneFall = 0.08, .level = 0.7, .pan = 0.1},
    {.key = 76,
     .from = 1050,
     .to = 1000,
     .tone = 1,
     .toneFall = 0.1,
     .noiseHz = 2000,
     .noise = 0.1,
     .noiseFall = 0.02,
     .level = 0.8,
     .pan = 0.2},
    {.key = 77,
     .from = 790,
     .to = 750,
     .tone = 1,
     .toneFall = 0.12,
     .noiseHz = 1500,
     .noise = 0.1,
     .noiseFall = 0.02,
     .level = 0.8,
     .pan = 0.2},
    // Cuicas and triangles.
    {.key = 78,
     .from = 500,
     .to = 750,
     .tone = 1,
     .toneFall = 0.2,
     .noiseHz = 1500,
     .noise = 0.1,
     .noiseFall = 0.1,
     .group = 4,
     .level = 0.7,
     .pan = -0.1},
    {.key = 79,
     .from = 420,
     .to = 300,
     .tone = 1,
     .toneFall = 0.45,
     .noiseHz = 1200,
     .noise = 0.1,
     .noiseFall = 0.2,
     .group = 4,
     .level = 0.7,
     .pan = -0.1},
    {.key = 80,
     .from = 4300,
     .to = 4300,
     .tone = 0.3,
     .toneFall = 0.12,
     .metalHz = 5400,
     .metal = 0.7,
     .metalFall = 0.1,
     .group = 5,
     .level = 0.4,
     .pan = -0.2},
    {.key = 81,
     .from = 4300,
     .to = 4300,
     .tone = 0.3,
     .toneFall = 1.8,
     .metalHz = 5400,
     .metal = 0.7,
     .metalFall = 1.6,
     .group = 5,
     .level = 0.4,
     .pan = -0.2}};

// The waves' rate makes a C's period a power of two samples: 128 at middle C.
constexpr double kMiddleC = 261.6255653;
constexpr int kRate = 33488;
constexpr int kLongLoop = 32768; // about a second, and whole periods of every C down to MIDI's 0
constexpr double kDrumRate = 32000;
// Partials above this are left out, as a region plays up to 5 keys higher.
constexpr double kHighest = 10000;
constexpr size_t kMostPartials = 96;

struct Partial {
    int cycles; // in kLongLoop samples
    double level;
    double order; // which harmonic it is or is nearest: how soon it dies
};

// The Q of 4 suits a voice's formants, with vowels' next two above the first.
double formants(double hz, double first) {
    double sum = 0.08;
    for (const auto &[at, level] : {std::pair{first, 1.0}, {first * 1.7, 0.5}, {2700.0, 0.25}}) {
        const double off = (hz / at - at / hz) * 4;
        sum += level / (1 + off * off);
    }
    return sum;
}

std::vector<Partial> partialsOf(const Recipe &r, double hz) {
    std::vector<std::pair<double, double>> ratios; // of the note's pitch, and level
    switch (r.tone) {
    case Tone::kTunedBar:
        ratios = {{1, 1}, {4, 1}, {10, 1}};
        break;
    case Tone::kFreeBar: // a free bar's: Rossing, "Science of Percussion Instruments"
        ratios = {{1, 1}, {2.756, 1}, {5.404, 1}, {8.933, 1}};
        break;
    case Tone::kBell:
        ratios = {{0.5, 0.6}, {1, 1}, {1.2, 0.8}, {1.5, 0.4}, {2, 1}, {2.5, 0.5}, {3, 0.5}, {4, 0.5}, {5.4, 0.3}};
        break;
    case Tone::kNoise:
        break;
    default:
        for (size_t n = 1; n <= kMostPartials && (n == 1 || double(n) * hz < kHighest); ++n) {
            double level = 1;
            if (r.tone == Tone::kOdd && n % 2 == 0)
                continue;
            if (r.tone == Tone::kPulse || r.tone == Tone::kPlucked)
                level = std::abs(maths::sin(kTau / 2 * double(n) * r.shape));
            if (r.tone == Tone::kVoice)
                level = formants(double(n) * hz, r.shape);
            ratios.emplace_back(double(n), level);
        }
    }
    std::vector<Partial> partials;
    const double detune = maths::pow(2, r.detune / 1200) - 1;
    for (const auto &[ratio, share] : ratios) {
        const double f = ratio * hz;
        if (f >= kHighest && ratio > 1)
            continue;
        const double over = f / r.cutoff;
        const double level = share * maths::pow(ratio, -r.slope) / (1 + over * over);
        const int cycles = int(std::lround(f * kLongLoop / kRate));
        partials.push_back({cycles, level, ratio});
        if (r.detune > 0) {
            const int apart = std::max(1, int(std::lround(f * detune * kLongLoop / kRate)));
            partials.push_back({cycles + apart, level * 0.7, ratio});
            partials.push_back({std::max(1, cycles - apart), level * 0.7, ratio});
        }
    }
    return partials;
}

// White noise through a band-pass filter (Q 0.7), as long as asked, that
// goes round without a seam: the filter's gone round once already.
std::vector<double> bandNoise(size_t length, double hz, double rate, std::mt19937 &random) {
    std::vector<double> noise(length);
    // Not std::uniform_real_distribution, which each library does its own way.
    for (double &v : noise)
        v = double(random()) / 2147483648.0 - 1;
    const double w = kTau * std::min(hz, rate * 0.45) / rate;
    const double alpha = maths::sin(w) / 1.4;
    const double b = alpha / (1 + alpha);
    const double a1 = -2 * maths::cos(w) / (1 + alpha);
    const double a2 = (1 - alpha) / (1 + alpha);
    std::vector<double> out(length);
    double x1 = 0;
    double x2 = 0;
    double y1 = 0;
    double y2 = 0;
    double power = 0;
    for (int round = 0; round < 2; ++round)
        for (size_t i = 0; i < length; ++i) {
            const double y = b * (noise[i] - x2) - a1 * y1 - a2 * y2;
            x2 = std::exchange(x1, noise[i]);
            y2 = std::exchange(y1, y);
            out[i] = y;
            power += round * y * y;
        }
    const double scale = 1 / std::sqrt(std::max(power / double(length), 1e-12));
    for (double &v : out)
        v *= scale;
    return out;
}

// Scaled so the part counted for its loudness is at `level`, or its peak just fits.
std::vector<int16_t> toSamples(const std::vector<double> &wave, size_t from, size_t to, double level) {
    constexpr double kLoudness = 0.12; // of full scale, a program's root mean square
    double power = 0;
    double peak = 0;
    for (size_t i = 0; i < wave.size(); ++i) {
        if (i >= from && i < to)
            power += wave[i] * wave[i];
        peak = std::max(peak, std::abs(wave[i]));
    }
    const double rms = std::sqrt(power / double(std::max<size_t>(to - from, 1)));
    const double scale = std::min(kLoudness * level / std::max(rms, 1e-9), 0.95 / std::max(peak, 1e-9)) * 32767;
    std::vector<int16_t> samples(wave.size());
    for (size_t i = 0; i < wave.size(); ++i)
        samples[i] = int16_t(std::lround(wave[i] * scale));
    return samples;
}

// Sums waves of whole cycles a buffer (a power of two long): spectrum[n] is
// n cycles' level and phase, and the real and imaginary parts that come out
// are two buffers, for spectra added as a + i b.
void sumWaves(std::vector<std::complex<double>> &v) {
    const size_t size = v.size();
    for (size_t i = 1, j = 0; i < size; ++i) {
        size_t bit = size >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(v[i], v[j]);
    }
    std::vector<std::complex<double>> turns(size / 2);
    for (size_t i = 0; i < turns.size(); ++i)
        turns[i] = polar(1.0, kTau * double(i) / double(size));
    for (size_t half = 1; half < size; half *= 2)
        for (size_t at = 0; at < size; at += 2 * half)
            for (size_t i = 0; i < half; ++i) {
                const std::complex<double> &t = turns[i * (size / 2 / half)];
                const std::complex<double> &b = v[at + half + i];
                // Written out: std::complex's product looks for infinities.
                const std::complex<double> turned(b.real() * t.real() - b.imag() * t.imag(),
                                                  b.real() * t.imag() + b.imag() * t.real());
                v[at + half + i] = v[at + i] - turned;
                v[at + i] += turned;
            }
}

// One of a program's waves: a C, its start (where it's brightening or
// darkening) and then its loop.
DlsWave renderWave(const Recipe &r, int root, double fall) {
    const double hz = kMiddleC * maths::pow(2, (root - 60) / 12.0);
    const std::vector<Partial> partials = partialsOf(r, hz);
    const bool held = r.fall <= 0;
    // Harmonics alone repeat every period: a few of those are enough.
    const int period = int(std::lround(kRate / hz));
    const bool steady = r.detune <= 0 && (r.breath <= 0 || !held) && r.flutter <= 0 && r.tone != Tone::kTunedBar &&
                        r.tone != Tone::kFreeBar && r.tone != Tone::kBell && r.tone != Tone::kNoise;
    const size_t loop = size_t(steady ? std::max(period, 1024) : kLongLoop);
    const size_t start = size_t(held ? (r.darken > 0 ? kRate / 4 : 0) : int(std::min(fall / 3, 1.0) * kRate));
    std::vector<double> wave(start + loop);
    std::mt19937 random(uint32_t(root) + 1);
    const double rate = 6.9078 / std::max(fall, 0.01); // e-foldings a second: 60 dB in `fall`
    const auto levelAt = [&](const Partial &p, double at) {
        if (held) {
            const double comes = std::min(r.attack * r.darken * p.order, 0.24) * kRate;
            return at < comes ? at / comes : 1;
        }
        // The first partial falls by the note's envelope, the rest beyond it.
        return maths::exp(-rate * r.darken * std::max(p.order - 1, 0.0) / kRate * at);
    };
    // The loop as it is at some moments of the start, and between them a
    // blend of the two.
    constexpr std::array<double, 6> kMoments = {0, 0.06, 0.15, 0.35, 0.65, 1};
    double toneLevel = 0;
    std::vector<double> phases;
    for (const Partial &p : partials) {
        toneLevel += p.level * p.level / 2;
        phases.push_back(kTau * double(random()) / 4294967296.0);
    }
    std::vector<std::complex<double>> now(loop);
    for (size_t pair = start ? 0 : kMoments.size() - 2; !partials.empty() && pair + 1 < kMoments.size(); ++pair) {
        std::fill(now.begin(), now.end(), 0.0);
        for (size_t i = 0; i < partials.size(); ++i) {
            const Partial &p = partials[i];
            // The two moments' as one's real part and the other's: half of
            // each at the cycles and half at their mirror, conjugated.
            const std::complex<double> turn = polar(p.level / 2, phases[i]);
            const std::complex<double> both(levelAt(p, kMoments[pair] * double(start)),
                                            levelAt(p, kMoments[pair + 1] * double(start)));
            const size_t cycles = size_t(p.cycles) / (size_t(kLongLoop) / loop);
            now[cycles] += turn * both;
            now[loop - cycles] += std::conj(turn) * both;
        }
        sumWaves(now);
        const size_t from = size_t(kMoments[pair] * double(start));
        const size_t to = size_t(kMoments[pair + 1] * double(start));
        for (size_t i = from; i < to; ++i) {
            const double share = double(i - from) / double(to - from);
            const std::complex<double> &v = now[i % loop];
            wave[i] = v.real() + (v.imag() - v.real()) * share;
        }
        if (to == start)
            for (size_t i = start; i < wave.size(); ++i)
                wave[i] = now[i % loop].imag();
    }
    if (r.breath > 0) {
        // Of a note that's struck, only the blow, unless noise is all it is.
        const bool blow = !held && !partials.empty();
        const size_t length = blow ? 4096 : size_t(kLongLoop);
        const std::vector<double> noise = bandNoise(length, r.breathHz, kRate, random);
        const double level = r.breath * (partials.empty() ? 1 : std::sqrt(toneLevel) * 2);
        for (size_t i = 0; i < (blow ? std::min(length, wave.size()) : wave.size()); ++i)
            wave[i] += noise[i % length] * level * (blow ? maths::exp(-double(i) / (0.012 * kRate)) : 1);
    }
    if (r.drive > 0) {
        const double scale = r.drive / std::sqrt(std::max(toneLevel, 1e-9));
        for (double &v : wave)
            v = 1 - 2 / (maths::exp(2 * std::min(v * scale, 20.0)) + 1); // tanh
    }
    if (r.flutter > 0) {
        const double cycles = std::round(r.flutter * kLongLoop / kRate);
        for (size_t i = 0; i < wave.size(); ++i)
            wave[i] *= 0.55 + 0.45 * maths::cos(kTau * cycles * (double(i) - double(start)) / kLongLoop);
    }
    DlsWave out;
    out.rate = kRate;
    const size_t early = std::min<size_t>(wave.size(), kRate / 4);
    out.samples = held ? toSamples(wave, start, wave.size(), r.level) : toSamples(wave, 0, early, r.level);
    out.info.unityNote = root;
    out.info.looped = true;
    out.info.loopStart = uint32_t(start);
    out.info.loopLength = uint32_t(loop);
    return out;
}

// DLS's numbers for connections (dls.md).
constexpr uint16_t kLfo = 1;
constexpr uint16_t kModWheel = 0x81;
constexpr uint16_t kToPitch = 3;
constexpr uint16_t kToPan = 4;
constexpr uint16_t kToLfoDelay = 0x105;
constexpr uint16_t kToAttack = 0x206;
constexpr uint16_t kToDecay = 0x207;
constexpr uint16_t kToRelease = 0x209;
constexpr uint16_t kToSustain = 0x20a;

DlsConnection connect(uint16_t destination, double units, uint16_t source = 0, uint16_t control = 0) {
    return {source, control, destination, 0, int32_t(units * 65536)};
}
double timeCents(double seconds) {
    return 1200 * maths::log2(std::max(seconds, 0.001));
}
// DLS's envelopes fall 96 dB in the times they're given, the recipes' 60.
constexpr double kDlsFall = 96.0 / 60;

std::unique_ptr<DlsCollection> makeProgram(uint32_t program) {
    const Recipe &r = kPrograms[program];
    auto out = std::make_unique<DlsCollection>();
    DlsInstrument instrument;
    instrument.program = program;
    constexpr int kLowest = 24;
    constexpr int kTop = 108;
    for (int root = kLowest; root <= kTop; root += 12) {
        // Strings and bars ring twice as long two octaves down.
        const double fall = r.fall * maths::pow(2, (60 - root) / 24.0);
        DlsRegion region;
        region.keyLow = root == kLowest ? 0 : root - 6;
        region.keyHigh = root == kTop ? 127 : root + 5;
        region.wave = uint32_t(out->waves.size());
        out->waves.push_back(renderWave(r, root, fall));
        region.articulation = {connect(kToAttack, timeCents(r.attack)),   connect(kToSustain, r.fall > 0 ? 0 : 1000),
                               connect(kToRelease, timeCents(r.release)), connect(kToPitch, r.vibrato, kLfo),
                               connect(kToLfoDelay, timeCents(0.25)),     connect(kToPitch, 50, kLfo, kModWheel)};
        if (r.fall > 0)
            region.articulation.push_back(connect(kToDecay, timeCents(fall * kDlsFall)));
        instrument.regions.push_back(std::move(region));
    }
    out->instruments.push_back(std::move(instrument));
    return out;
}

DlsWave renderDrum(const Drum &d) {
    double longest = 0.01;
    for (const auto &[level, fall] : {std::pair{d.tone, d.toneFall}, {d.noise, d.noiseFall}, {d.metal, d.metalFall}})
        if (level > 0)
            longest = std::max(longest, fall);
    const double between = 0.01 * kDrumRate;
    std::vector<double> wave(size_t(longest * kDrumRate + between * (d.bursts - 1)));
    std::mt19937 random(uint32_t(d.key));
    const auto fallen = [](double samples, double fall) { return maths::exp(-6.9078 * samples / (fall * kDrumRate)); };
    if (d.tone > 0) {
        double phase = 0;
        for (size_t i = 0; i < wave.size(); ++i) {
            const double drop = maths::exp(-double(i) / (0.03 * kDrumRate));
            phase += kTau * (d.to + (d.from - d.to) * drop) / kDrumRate;
            wave[i] += d.tone * 1.4 * maths::sin(phase) * fallen(double(i), d.toneFall);
        }
    }
    if (d.noise > 0) {
        const std::vector<double> noise = bandNoise(wave.size(), d.noiseHz, kDrumRate, random);
        for (size_t i = 0; i < wave.size(); ++i) {
            const double burst = std::min(std::floor(double(i) / between), double(d.bursts - 1));
            // Every burst but the last dies away before the next.
            const double fall = burst < d.bursts - 1 ? 0.025 : d.noiseFall;
            wave[i] += d.noise * noise[i] * fallen(double(i) - burst * between, fall);
        }
    }
    if (d.metal > 0)
        for (const double ratio : {1.0, 1.342, 1.717, 2.118, 2.561, 3.077, 3.713, 4.439}) {
            const double hz = d.metalHz * ratio;
            if (hz > kDrumRate * 0.45)
                break;
            // Turned a sample at a time, falling as it goes.
            const std::complex<double> turn = polar(fallen(1, d.metalFall / std::sqrt(ratio)), kTau * hz / kDrumRate);
            std::complex<double> at = polar(d.metal * 0.6, kTau * double(random()) / 4294967296.0);
            for (double &v : wave) {
                v += at.imag();
                at = {at.real() * turn.real() - at.imag() * turn.imag(),
                      at.real() * turn.imag() + at.imag() * turn.real()};
            }
        }
    // From nothing and to nothing, so it has no click.
    constexpr size_t kEdge = 16;
    for (size_t i = 0; i < kEdge && i < wave.size(); ++i) {
        wave[i] *= double(i) / kEdge;
        wave[wave.size() - 1 - i] *= double(i) / kEdge;
    }
    DlsWave out;
    out.rate = int(kDrumRate);
    out.samples = toSamples(wave, 0, std::min<size_t>(wave.size(), size_t(kDrumRate / 20)), 1.6 * d.level);
    out.info.unityNote = d.key;
    return out;
}

std::unique_ptr<DlsCollection> makeDrums() {
    auto out = std::make_unique<DlsCollection>();
    DlsInstrument kit;
    kit.bank = DlsInstrument::kDrums;
    for (const Drum &d : kDrumKeys) {
        DlsRegion region;
        region.keyLow = region.keyHigh = d.key;
        region.keyGroup = uint16_t(d.group);
        region.wave = uint32_t(out->waves.size());
        out->waves.push_back(renderDrum(d));
        // A drum rings on when its key's let go.
        region.articulation = {connect(kToAttack, timeCents(0)), connect(kToSustain, 1000),
                               connect(kToRelease, timeCents(60)), connect(kToPan, d.pan * 1000)};
        kit.regions.push_back(std::move(region));
    }
    out->instruments.push_back(std::move(kit));
    return out;
}

class GeneralMidiSet : public MidiInstruments {
public:
    Patch patch(uint32_t bank, uint32_t program) const override {
        // General MIDI has the one bank and the one kit.
        const bool drums = bank & DlsInstrument::kDrums;
        const size_t index = drums ? kPrograms.size() : program & 127;
        Made &made = _made[index];
        std::call_once(made.once, [&] { made.collection = drums ? makeDrums() : makeProgram(uint32_t(index)); });
        return {made.collection.get(), &made.collection->instruments.front()};
    }

private:
    struct Made {
        std::once_flag once;
        std::unique_ptr<DlsCollection> collection;
    };
    mutable std::array<Made, kPrograms.size() + 1> _made;
};

class DlsSet : public MidiInstruments {
public:
    explicit DlsSet(DlsCollection collection) : _collection(std::move(collection)) {}
    Patch patch(uint32_t bank, uint32_t program) const override {
        const uint32_t drums = bank & DlsInstrument::kDrums;
        const DlsInstrument *found = _collection.find(bank, program);
        if (!found)
            found = _collection.find(drums, program);
        if (!found && drums)
            found = _collection.find(drums, 0);
        return found ? Patch{&_collection, found} : Patch{};
    }

private:
    DlsCollection _collection;
};

} // namespace

std::shared_ptr<const MidiInstruments> generalMidi() {
    static const auto kSet = std::make_shared<const GeneralMidiSet>();
    return kSet;
}

std::shared_ptr<const MidiInstruments> fmVoices() {
    class Fm : public MidiInstruments {
    public:
        Patch patch(uint32_t, uint32_t) const override { return {}; }
        bool frequencyModulation() const override { return true; }
    };
    static const auto kSet = std::make_shared<const Fm>();
    return kSet;
}

std::shared_ptr<const MidiInstruments> dlsInstruments(DlsCollection collection) {
    return std::make_shared<const DlsSet>(std::move(collection));
}

} // namespace reluva::audio
