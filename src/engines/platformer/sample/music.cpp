// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/sample/music.h"

#include "common/text.h"

#include <algorithm>
#include <charconv>

namespace reluva::platformer {

namespace {

// 96 MIDI ticks to a quarter note: 24 to the notation's sixteenth.
constexpr int kDivision = 96;
constexpr int kSixteenth = kDivision / 4;

struct Event {
    uint32_t time;
    int order; // note offs before note ons at the same time
    std::vector<uint8_t> bytes;
};

// A note's name, as C4 (60), F#5 or Bb3, or a number, as n42.
bool parsePitch(std::string_view name, int &out) {
    if (name.size() > 1 && name[0] == 'n') {
        const auto [end, error] = std::from_chars(name.data() + 1, name.data() + name.size(), out);
        return error == std::errc() && end == name.data() + name.size() && out >= 0 && out < 128;
    }
    static const int kSteps[] = {9, 11, 0, 2, 4, 5, 7}; // A to G
    if (name.empty() || name[0] < 'A' || name[0] > 'G')
        return false;
    int semitone = kSteps[name[0] - 'A'];
    size_t i = 1;
    if (i < name.size() && (name[i] == '#' || name[i] == 'b')) {
        semitone += name[i] == '#' ? 1 : -1;
        ++i;
    }
    int octave = 0;
    const auto [end, error] = std::from_chars(name.data() + i, name.data() + name.size(), octave);
    if (error != std::errc() || end != name.data() + name.size())
        return false;
    out = 12 * (octave + 1) + semitone;
    return out >= 0 && out < 128;
}

void writeLength(std::vector<uint8_t> &out, uint32_t value) {
    uint8_t bytes[5];
    int n = 0;
    do {
        bytes[n++] = uint8_t(value & 0x7f);
        value >>= 7;
    } while (value != 0);
    while (n > 0) {
        --n;
        out.push_back(uint8_t(bytes[n] | (n > 0 ? 0x80 : 0)));
    }
}

void writeWord(std::vector<uint8_t> &out, uint32_t value, int bytes) {
    for (int i = bytes - 1; i >= 0; --i)
        out.push_back(uint8_t(value >> (8 * i)));
}

struct Chord {
    int root; // a semitone, 0 for C
    bool minor;
};

// A progression of one-bar chords, as "C Am F G".
std::vector<Chord> parseChords(const std::string &progression) {
    std::vector<Chord> chords;
    for (const std::string &word : text::split(progression, ' ')) {
        if (word.empty())
            continue;
        int pitch = 0;
        std::string name = word;
        const bool minor = name.size() > 1 && name.back() == 'm';
        if (minor)
            name.pop_back();
        parsePitch(name + "0", pitch);
        chords.push_back({pitch % 12, minor});
    }
    return chords;
}

std::string noteName(int pitch) {
    return "n" + std::to_string(pitch);
}

// Each chord's notes in eighths, in the order the pattern gives (0 root, 1 third, 2 fifth, 3 octave).
std::string arpeggio(const std::vector<Chord> &chords, int octave, const std::vector<int> &pattern) {
    std::string out;
    for (const Chord &c : chords) {
        const int base = 12 * (octave + 1) + c.root;
        const int tones[] = {base, base + (c.minor ? 3 : 4), base + 7, base + 12};
        for (const int step : pattern)
            out += noteName(tones[step]) + ".2 ";
    }
    return out;
}

std::string pads(const std::vector<Chord> &chords, int octave) {
    std::string out;
    for (const Chord &c : chords) {
        const int base = 12 * (octave + 1) + c.root;
        out += noteName(base) + "+" + noteName(base + (c.minor ? 3 : 4)) + "+" + noteName(base + 7) + ".16 ";
    }
    return out;
}

std::string bass(const std::vector<Chord> &chords, int octave, bool walking) {
    std::string out;
    for (const Chord &c : chords) {
        const int root = 12 * (octave + 1) + c.root;
        if (walking)
            out += noteName(root) + ".4 " + noteName(root + 7) + ".4 " + noteName(root + 12) + ".4 " +
                   noteName(root + 7) + ".4 ";
        else
            out += noteName(root) + ".6 " + noteName(root) + ".2 " + noteName(root + 7) + ".8 ";
    }
    return out;
}

// One bar of drums repeated: each pattern 16 steps, x for a hit.
std::string drums(int bars, const char *kick, const char *snare, const char *hat) {
    std::string bar;
    for (int step = 0; step < 16; ++step) {
        std::string hits;
        const auto hit = [&](const char *pattern, int key) {
            if (pattern[step] == 'x')
                hits += (hits.empty() ? "" : "+") + noteName(key);
        };
        hit(kick, 36);
        hit(snare, 38);
        hit(hat, 42);
        bar += (hits.empty() ? std::string("-") : hits) + ".1 ";
    }
    std::string out;
    for (int i = 0; i < bars; ++i)
        out += bar;
    return out;
}

} // namespace

std::vector<uint8_t> writeMidi(const Tune &tune, std::string *error) {
    std::vector<Event> events;
    int order = 0;
    for (const MusicPart &part : tune.parts) {
        const uint8_t channel = uint8_t(std::clamp(part.channel, 0, 15));
        if (channel != 9)
            events.push_back({0, order++, {uint8_t(0xc0 | channel), uint8_t(std::clamp(part.program, 0, 127))}});
        uint32_t time = 0;
        for (const std::string &token : text::split(part.notes, ' ')) {
            if (token.empty())
                continue;
            const size_t dot = token.rfind('.');
            int length = 0;
            if (dot == std::string::npos ||
                std::from_chars(token.data() + dot + 1, token.data() + token.size(), length).ec != std::errc() ||
                length <= 0) {
                if (error)
                    *error = "the note " + token + " has no length";
                return {};
            }
            const uint32_t ticks = uint32_t(length * kSixteenth);
            const std::string pitches = token.substr(0, dot);
            if (pitches != "-") {
                for (const std::string &name : text::split(pitches, '+')) {
                    int pitch = 0;
                    if (!parsePitch(name, pitch)) {
                        if (error)
                            *error = "the note " + token + " isn't one";
                        return {};
                    }
                    // A little short of its length, so that repeated notes are heard as two.
                    const uint32_t off = time + std::max<uint32_t>(ticks - ticks / 8, 1);
                    events.push_back({time, 1, {uint8_t(0x90 | channel), uint8_t(pitch), uint8_t(part.velocity)}});
                    events.push_back({off, 0, {uint8_t(0x80 | channel), uint8_t(pitch), 0}});
                }
            }
            time += ticks;
        }
    }
    std::stable_sort(events.begin(), events.end(), [](const Event &a, const Event &b) {
        return a.time != b.time ? a.time < b.time : a.order < b.order;
    });

    std::vector<uint8_t> track;
    const uint32_t microseconds = uint32_t(60000000 / std::max(tune.tempo, 1));
    track.insert(track.end(), {0x00, 0xff, 0x51, 0x03});
    writeWord(track, microseconds, 3);
    uint32_t now = 0;
    for (const Event &e : events) {
        writeLength(track, e.time - now);
        now = e.time;
        track.insert(track.end(), e.bytes.begin(), e.bytes.end());
    }
    track.insert(track.end(), {0x00, 0xff, 0x2f, 0x00});

    std::vector<uint8_t> file = {'M', 'T', 'h', 'd'};
    writeWord(file, 6, 4);
    writeWord(file, 0, 2);
    writeWord(file, 1, 2);
    writeWord(file, kDivision, 2);
    file.insert(file.end(), {'M', 'T', 'r', 'k'});
    writeWord(file, uint32_t(track.size()), 4);
    file.insert(file.end(), track.begin(), track.end());
    return file;
}

Tune sampleTune(const std::string &name) {
    // The melodies are the engine's own, written for the sample game; each
    // eight bars, played twice over its chords.
    Tune tune;
    std::string melody;
    std::vector<Chord> chords;
    if (name == "title") {
        tune.tempo = 132;
        chords = parseChords("C G Am F C G F G");
        melody = "E5.4 G5.4 C6.6 B5.2 D6.4 B5.4 G5.8 A5.4 C6.4 E6.6 D6.2 C6.4 A5.4 F5.8 "
                 "G5.2 A5.2 G5.2 E5.2 C5.4 E5.4 D5.4 G5.4 B5.4 D6.4 C6.4 A5.2 C6.2 F6.4 E6.4 D6.8 -.4 G5.4 ";
        tune.parts = {
            {0, 80, 100, melody + melody},
            {1, 4, 70, arpeggio(chords, 4, {0, 1, 2, 1, 3, 1, 2, 1}) + arpeggio(chords, 4, {0, 1, 2, 1, 3, 1, 2, 1})},
            {2, 38, 96, bass(chords, 2, false) + bass(chords, 2, false)},
            {9, 0, 90, drums(16, "x.......x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.")}};
    } else if (name == "map") {
        tune.tempo = 112;
        chords = parseChords("F C Dm Bb F C Bb C");
        melody = "A4.6 C5.2 F5.4 E5.4 G5.6 E5.2 C5.8 D5.4 F5.4 A5.4 G5.4 F5.6 D5.2 Bb4.8 "
                 "C5.4 F5.4 A5.4 C6.4 Bb5.4 G5.4 E5.4 G5.4 F5.4 D5.4 Bb4.4 D5.4 C5.12 -.4 ";
        tune.parts = {
            {0, 73, 96, melody + melody},
            {1, 0, 64, arpeggio(chords, 4, {0, 2, 3, 2, 1, 2, 3, 2}) + arpeggio(chords, 4, {0, 2, 3, 2, 1, 2, 3, 2})},
            {2, 33, 90, bass(chords, 2, false) + bass(chords, 2, false)},
            {9, 0, 70, drums(16, "x.......x.......", "....x.......x...", "x...x...x...x...")}};
    } else if (name == "meadow") {
        tune.tempo = 150;
        chords = parseChords("G Em C D G Em C D");
        melody = "B4.2 D5.2 G5.2 D5.2 B5.4 A5.4 G5.2 E5.2 B4.2 E5.2 G5.4 F#5.4 "
                 "E5.2 G5.2 C6.2 G5.2 E6.4 D6.4 C6.2 A5.2 F#5.2 A5.2 D6.8 "
                 "D6.2 B5.2 G5.2 B5.2 D6.4 G6.4 F#6.2 E6.2 B5.2 G5.2 E5.8 "
                 "G5.2 A5.2 B5.2 C6.2 E6.4 C6.4 A5.4 F#5.4 D5.8 ";
        tune.parts = {
            {0, 80, 100, melody + melody},
            {1, 81, 60, arpeggio(chords, 4, {0, 1, 2, 3, 2, 1, 2, 1}) + arpeggio(chords, 4, {0, 1, 2, 3, 2, 1, 2, 1})},
            {2, 38, 96, bass(chords, 2, true) + bass(chords, 2, true)},
            {9, 0, 90, drums(16, "x...x...x...x...", "....x.......x..x", "x.x.x.x.x.x.x.x.")}};
    } else {
        tune.tempo = 100;
        chords = parseChords("Am F G Em Am Dm E Am");
        melody = "A4.4 -.2 E5.2 C5.4 B4.4 A4.4 -.2 F5.2 E5.4 C5.4 D5.4 -.2 G5.2 B4.4 D5.4 E5.12 -.4 "
                 "C5.2 D5.2 E5.4 A5.4 G5.4 F5.2 E5.2 D5.4 A4.4 F5.4 E5.2 F5.2 E5.2 D5.2 B4.4 G#4.4 A4.12 -.4 ";
        tune.parts = {{0, 11, 96, melody + melody},
                      {1, 88, 56, pads(chords, 3) + pads(chords, 3)},
                      {2, 33, 90, bass(chords, 2, false) + bass(chords, 2, false)},
                      {9, 0, 60, drums(16, "x.........x.....", "................", "....x.......x...")}};
    }
    return tune;
}

} // namespace reluva::platformer
