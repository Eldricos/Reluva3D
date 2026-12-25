// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's own music: pieces composed as they're asked for, by rules of
// thumb and a seed from their names, for the General MIDI synthesizer.
// Each is a chord progression with a bass line, drums, a pad, and a tune
// or an arpeggio in its later sections (docs/engines/strata/systems/content.md).

#include "engines/strata/content/sounds.h"

#include "common/random.h"

#include <algorithm>
#include <array>

namespace reluva::strata {

namespace {

constexpr int kTicksPerQuarter = 96;
constexpr int kSixteenth = kTicksPerQuarter / 4;
constexpr int kBar = kTicksPerQuarter * 4;

struct Style {
    const char *name;
    int bpm;
    int root; // the bass's key note
    std::array<int, 7> scale;
    std::array<int, 4> progression; // scale degrees, a bar each
    int bassProgram;                // General MIDI, from 0
    int padProgram;
    int leadProgram;
    const char *bass; // sixteen steps a bar: 'R' root, 'O' its octave, 'F' fifth, '.' rest
    const char *kick;
    const char *snare;
    const char *hat;
};

constexpr std::array<int, 7> kMinor = {0, 2, 3, 5, 7, 8, 10};
constexpr std::array<int, 7> kPhrygian = {0, 1, 3, 5, 7, 8, 10};
constexpr std::array<int, 7> kDorian = {0, 2, 3, 5, 7, 9, 10};
constexpr std::array<int, 7> kMajor = {0, 2, 4, 5, 7, 9, 11};

constexpr Style kStyles[] = {
    {"@pulse",
     128,
     33,
     kMinor,
     {0, 5, 3, 6},
     38,
     89,
     81,
     "R.RO.RR.R.RO.RF.",
     "X...X...X...X.X.",
     "....X.......X...",
     "..X...X...X...X."},
    {"@drift",
     84,
     38,
     kDorian,
     {0, 3, 0, 4},
     33,
     88,
     73,
     "R.......F.......",
     "X.........X.....",
     "........X.......",
     "X.X.X.X.X.X.X.X."},
    {"@siege",
     150,
     28,
     kPhrygian,
     {0, 1, 0, 6},
     34,
     90,
     30,
     "RRRRORRRRRFRRROR",
     "X.X.X.X.X.X.X.X.",
     "....X.......X...",
     "X.X.X.X.X.X.X.X."},
    {"@depths",
     96,
     31,
     kMinor,
     {0, 6, 5, 4},
     39,
     94,
     87,
     "R..R..R.O..R..F.",
     "X......X..X.....",
     "....X.......X..X",
     "X...X...X...X..."},
    {"@victory",
     118,
     36,
     kMajor,
     {0, 4, 5, 3},
     38,
     48,
     61,
     "R.O.R.O.F.O.R.O.",
     "X...X...X...X...",
     "....X.......X...",
     "X.X.X.X.X.X.X.X."},
};

class Score {
public:
    explicit Score(int bpm) : _secondsPerTick(60.0 / bpm / kTicksPerQuarter) {}

    void note(int channel, int tick, int length, int key, int velocity) {
        if (key < 0 || key > 127)
            return;
        _events.push_back({uint32_t(tick), 0, uint8_t(0x90 | channel), uint8_t(key), uint8_t(velocity)});
        _events.push_back({uint32_t(tick + length), 0, uint8_t(0x80 | channel), uint8_t(key), 0});
    }
    void program(int channel, int program) { _events.push_back({0, 0, uint8_t(0xc0 | channel), uint8_t(program), 0}); }
    void volume(int channel, int volume) { _events.push_back({0, 0, uint8_t(0xb0 | channel), 7, uint8_t(volume)}); }

    std::shared_ptr<audio::MidiFile> finish(int ticks) {
        // In time order; at one tick, notes end before others start.
        std::stable_sort(_events.begin(), _events.end(), [](const audio::MidiEvent &a, const audio::MidiEvent &b) {
            if (a.tick != b.tick)
                return a.tick < b.tick;
            return (a.kind() == 0x80) > (b.kind() == 0x80);
        });
        auto file = std::make_shared<audio::MidiFile>();
        file->ticksPerQuarter = kTicksPerQuarter;
        file->tempos.push_back({0, 0, _secondsPerTick});
        for (audio::MidiEvent &e : _events)
            e.seconds = double(e.tick) * _secondsPerTick;
        file->events = std::move(_events);
        file->ticks = uint32_t(ticks);
        file->seconds = double(ticks) * _secondsPerTick;
        return file;
    }

private:
    double _secondsPerTick;
    std::vector<audio::MidiEvent> _events;
};

uint32_t seedOf(std::string_view name) {
    uint32_t h = 2166136261u;
    for (char c : name)
        h = (h ^ uint8_t(c)) * 16777619u;
    return h ? h : 1;
}

struct Xorshift {
    uint32_t state;
    static constexpr uint32_t min() { return 0; }
    static constexpr uint32_t max() { return 0xffffffffu; }
    uint32_t operator()() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
};

} // namespace

std::vector<std::string> builtInMusic() {
    std::vector<std::string> out;
    for (const Style &s : kStyles)
        out.emplace_back(s.name);
    return out;
}

std::shared_ptr<audio::MidiFile> composeMusic(std::string_view name) {
    const Style *style = nullptr;
    for (const Style &s : kStyles)
        if (name == s.name)
            style = &s;
    if (!style)
        return nullptr;
    Xorshift rng{seedOf(name)};
    Score score(style->bpm);
    constexpr int kBass = 0;
    constexpr int kPad = 1;
    constexpr int kLead = 2;
    constexpr int kArp = 3;
    constexpr int kDrums = 9;
    score.program(kBass, style->bassProgram);
    score.program(kPad, style->padProgram);
    score.program(kLead, style->leadProgram);
    score.program(kArp, 81);
    score.volume(kBass, 100);
    score.volume(kPad, 70);
    score.volume(kLead, 85);
    score.volume(kArp, 55);
    score.volume(kDrums, 95);

    // Sections of eight bars: the groove, the tune over it, the tune with an arpeggio, a quieter one, the groove.
    enum Part { kGroove, kTune, kFull, kBreak };
    const Part form[] = {kGroove, kTune, kFull, kBreak, kTune};
    const auto degree = [&](int d) { return style->scale[size_t(((d % 7) + 7) % 7)] + 12 * (d < 0 ? -1 : d / 7); };
    // The tune: a phrase of two bars, made once, played with its last bar changed each time.
    std::array<int, 32> phrase{};
    int walk = 7;
    for (int &step : phrase) {
        const uint32_t r = random::below(rng, 10);
        if (r < 4) {
            step = -1;
            continue;
        }
        const int move = int(random::below(rng, 5)) - 2;
        walk = std::clamp(walk + move, 2, 12);
        step = walk;
    }

    int bar = 0;
    for (Part part : form) {
        for (int b = 0; b < 8; ++b, ++bar) {
            const int start = bar * kBar;
            const int chord = style->progression[size_t(b % 4)];
            const int rootKey = style->root + degree(chord);
            // The pad: the chord, the whole bar.
            if (part != kGroove || b >= 4)
                for (int third = 0; third < 3; ++third)
                    score.note(kPad, start, kBar - 4, style->root + 24 + degree(chord + third * 2), 60);
            // The bass.
            for (int step = 0; step < 16; ++step) {
                const char c = style->bass[step];
                const int key = c == 'R' ? rootKey : c == 'O' ? rootKey + 12 : c == 'F' ? rootKey + 7 : -1;
                if (key >= 0 && (part != kBreak || step % 8 == 0))
                    score.note(kBass, start + step * kSixteenth, kSixteenth * (part == kBreak ? 6 : 1) - 2, key,
                               step % 4 == 0 ? 110 : 90);
            }
            // Drums: lighter in the break, a crash at each section's start.
            if (b == 0)
                score.note(kDrums, start, kSixteenth, 49, 100);
            for (int step = 0; step < 16; ++step) {
                const int at = start + step * kSixteenth;
                if (style->kick[step] == 'X' && (part != kBreak || step == 0))
                    score.note(kDrums, at, kSixteenth, 36, 110);
                if (style->snare[step] == 'X' && part != kBreak)
                    score.note(kDrums, at, kSixteenth, 38, 100);
                if (style->hat[step] == 'X')
                    score.note(kDrums, at, kSixteenth, b % 4 == 3 && step == 14 ? 46 : 42, part == kBreak ? 50 : 70);
            }
            if (b == 7 && part != kBreak)
                for (int step = 12; step < 16; ++step)
                    score.note(kDrums, start + step * kSixteenth, kSixteenth, step % 2 ? 45 : 47, 90); // a fill
            // The tune, on the tune's sections.
            if (part == kTune || part == kFull) {
                for (int step = 0; step < 16; ++step) {
                    int d = phrase[size_t((b % 2) * 16 + step)];
                    if (d < 0)
                        continue;
                    if (b % 4 == 3 && step >= 8)
                        d = chord + 7 + (step % 3) * 2; // the phrase ends on the chord
                    score.note(kLead, start + step * kSixteenth, kSixteenth * 2 - 4, style->root + 24 + degree(d), 92);
                }
            }
            // The arpeggio, on the fullest.
            if (part == kFull)
                for (int step = 0; step < 16; ++step) {
                    const int tone = (step % 4 == 3 ? 1 : step % 4) * 2;
                    score.note(kArp, start + step * kSixteenth, kSixteenth - 4, style->root + 36 + degree(chord + tone),
                               70);
                }
        }
    }
    return score.finish(bar * kBar);
}

} // namespace reluva::strata
