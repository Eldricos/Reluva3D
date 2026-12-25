// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/basic_sound.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace reluva::audio {

namespace {

// BASIC divides a clock 2 Hz slower than the chip's by a note's frequency.
constexpr int kBasicClock = 1193180;
// While it plays, the timer interrupts every 2,048 clocks, 582.6 times a second.
constexpr int kInterruptClocks = 2048;
constexpr int kLowestFrequency = 37;
constexpr int kUnitsPerTick = 22;      // of a SOUND
constexpr int kUnitsPerMinute = 24000; // of a tune: 400 a second
constexpr int kTopOctave = 6;
constexpr int kSemitones = 12;

// The top octave in Hz, from C; each one below is half of the one above.
constexpr std::array<int, kSemitones> kTopFrequencies{4186, 4435, 4699, 4978, 5274, 5588,
                                                      5920, 6272, 6645, 7040, 7459, 7902};

int noteFrequency(int octave, int semitone) {
    const int down = kTopOctave - octave;
    const int top = kTopFrequencies.at(size_t(semitone));
    return down ? (top + (1 << (down - 1))) >> down : top;
}

SpeakerNote speakerNote(int frequency, int units) {
    // A unit is one and a half interrupts, a half left over dropped.
    return {frequency ? kBasicClock / frequency : 0, (units + units / 2) * kInterruptClocks};
}

/** Goes through a tune's characters as BASIC does: blanks don't count, nor whether a letter is small. */
class Scanner {
public:
    explicit Scanner(std::string_view text) : _text(text) {}

    /** The next character, a capital; 0 at the end. */
    char peek() {
        while (_at < _text.size() && (_text[_at] == ' ' || _text[_at] == '\t'))
            ++_at;
        if (_at == _text.size())
            return 0;
        const char c = _text[_at];
        return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    }
    char take() {
        const char c = peek();
        if (c)
            ++_at;
        return c;
    }
    bool skip(char c) {
        if (peek() != c)
            return false;
        ++_at;
        return true;
    }
    /** A number, with the ";" that may end it; none if there is no digit. */
    std::optional<int> number() {
        if (peek() < '0' || peek() > '9')
            return std::nullopt;
        int value = 0;
        while (peek() >= '0' && peek() <= '9')
            value = std::min(value * 10 + (take() - '0'), 99999);
        skip(';');
        return value;
    }
    int dots() {
        int count = 0;
        while (skip('.'))
            ++count;
        return count;
    }

private:
    std::string_view _text;
    size_t _at = 0;
};

/** The semitone (C is 0) of a letter and its sharp or flat; none for those BASIC won't play, such as E sharp. */
std::optional<int> semitoneOf(char letter, Scanner &scan) {
    constexpr std::array<int, 7> kNaturals{9, 11, 0, 2, 4, 5, 7}; // from A
    const int natural = kNaturals.at(size_t(letter - 'A'));
    if (scan.skip('#') || scan.skip('+'))
        return letter == 'B' || letter == 'E' ? std::nullopt : std::optional<int>(natural + 1);
    if (scan.skip('-'))
        return letter == 'C' || letter == 'F' ? std::nullopt : std::optional<int>(natural - 1);
    return natural;
}

} // namespace

Error BasicSound::sound(int frequency, float duration, std::vector<SpeakerNote> &out) const {
    if (frequency != 0 && (frequency < kLowestFrequency || frequency > 32767))
        return Error::fail("SOUND can't play " + std::to_string(frequency) + " Hz");
    if (!(duration >= 0) || duration > 65535)
        return Error::fail("SOUND can't play for that long");
    const int units = std::min(int(double(duration) * kUnitsPerTick + 0.5), 0xffff);
    if (units)
        out.push_back(speakerNote(frequency, units));
    return Error::success();
}

void BasicSound::addNote(int frequency, int length, int dots, std::vector<SpeakerNote> &out) const {
    int units = 4 * kUnitsPerMinute / (_tempo * length);
    for (int more = units / 2; dots > 0 && more > 0; --dots, more /= 2)
        units += more;
    int sounded = units;
    int rest = 0;
    if (frequency && _style != Style::kLegato) {
        const int part = _style == Style::kNormal ? 8 : 4; // that is silent, at the note's end
        sounded = std::max(units * (part - 1) / part, 1);
        rest = units / part;
    }
    out.push_back(speakerNote(frequency, sounded));
    if (rest)
        out.push_back(speakerNote(0, rest));
}

Error BasicSound::play(std::string_view tune, std::vector<SpeakerNote> &out) {
    Scanner scan(tune);
    while (const char command = scan.take()) {
        const auto bad = [&] { return Error::fail(std::string("PLAY can't make out its \"") + command + "\""); };
        // A number within a range, which these must have.
        const auto set = [&](int &value, int low, int high) {
            const std::optional<int> given = scan.number();
            if (!given || *given < low || *given > high)
                return false;
            value = *given;
            return true;
        };
        bool good = true;
        switch (command) {
        case 'A':
        case 'B':
        case 'C':
        case 'D':
        case 'E':
        case 'F':
        case 'G': {
            const std::optional<int> semitone = semitoneOf(command, scan);
            const int length = scan.number().value_or(0); // 0 is as good as none
            good = semitone && length <= 64;
            if (good)
                addNote(noteFrequency(_octave, *semitone), length ? length : _length, scan.dots(), out);
            break;
        }
        case 'N': {
            int note = 0;
            good = set(note, 0, 84);
            if (good)
                addNote(note ? noteFrequency((note - 1) / kSemitones, (note - 1) % kSemitones) : 0, _length,
                        scan.dots(), out);
            break;
        }
        case 'P': {
            int length = 0;
            good = set(length, 0, 64);
            if (good && length)
                addNote(0, length, scan.dots(), out);
            break;
        }
        case 'L':
            good = set(_length, 1, 64);
            break;
        case 'T':
            good = set(_tempo, 32, 255);
            break;
        case 'O':
            good = set(_octave, 0, kTopOctave);
            break;
        case '<':
            _octave = std::max(_octave - 1, 0);
            break;
        case '>':
            _octave = std::min(_octave + 1, kTopOctave);
            break;
        case 'M':
            switch (scan.take()) {
            case 'N':
                _style = Style::kNormal;
                break;
            case 'L':
                _style = Style::kLegato;
                break;
            case 'S':
                _style = Style::kStaccato;
                break;
            case 'F':
                _inBackground = false;
                break;
            case 'B':
                _inBackground = true;
                break;
            default:
                good = false;
            }
            break;
        default:
            good = false;
        }
        if (!good)
            return bad();
    }
    return Error::success();
}

} // namespace reluva::audio
