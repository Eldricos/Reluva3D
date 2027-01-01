// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/speaker.h"

#include "common/maths.h"
#include "common/text.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <utility>

namespace reluva::audio {

namespace {

// A whole number, all of `text`.
bool number(std::string_view text, int &out) {
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
    return ec == std::errc() && end == text.data() + text.size() && !text.empty() && text[0] != '-';
}

bool toneInRange(int hz) {
    return hz >= kSpeakerLowest && hz <= kSpeakerHighest;
}

} // namespace

std::vector<int> speakerTones(const std::vector<SpeakerStep> &steps) {
    std::vector<int> tones;
    for (const SpeakerStep &s : steps)
        for (int k = 0; k < s.ticks; ++k)
            tones.push_back(s.from <= 0 ? 0 : s.from + (s.to - s.from) * k / std::max(s.ticks - 1, 1));
    return tones;
}

Sound renderSpeaker(const std::vector<SpeakerStep> &steps, int rate, const SpeakerVoicing &voicing) {
    Sound sound;
    sound.rate = rate;
    sound.channels = 1;
    if (rate <= 0 || voicing.tickRate <= 0)
        return sound;
    const std::vector<int> tones = speakerTones(steps);
    sound.samples.reserve(size_t(uint64_t(tones.size()) * uint64_t(rate) / uint64_t(voicing.tickRate)));
    // The wave's place in its period, counted in the timer's clocks times the rate: a frame moves it on by the clock.
    uint64_t phase = 0;
    uint64_t period = 0;
    // The low-pass's share of the way a frame, in 65536ths, and where it is, in 65536ths of a sample.
    int64_t share = 65536;
    if (voicing.lowPassHz > 0 && voicing.lowPassHz < rate / 2)
        share = int64_t(65536 * (1 - maths::exp(-6.283185307179586 * voicing.lowPassHz / rate)) + 0.5);
    int64_t level = 0;
    size_t frame = 0;
    for (size_t tick = 0; tick < tones.size(); ++tick) {
        const size_t end = size_t((tick + 1) * uint64_t(rate) / uint64_t(voicing.tickRate));
        const int hz = tones[tick];
        if (hz > 0) {
            const uint64_t divisor =
                std::clamp<uint64_t>((uint64_t(kSpeakerClock) + uint64_t(hz) / 2) / uint64_t(hz), 1, 65535);
            // The same share of the new period, so the wave doesn't jump: exactly, as the periods differ by their
            // divisors alone, and phase (under 65535 × rate) times a divisor fits 64 bits for any int rate.
            phase = period ? phase * divisor / (period / uint64_t(rate)) : 0;
            period = divisor * uint64_t(rate);
        }
        for (; frame < end; ++frame) {
            int target = 0;
            if (hz > 0) {
                target = phase < period / 2 ? voicing.amplitude : -voicing.amplitude;
                phase = (phase + uint64_t(kSpeakerClock)) % period;
            }
            level += (int64_t(target) * 65536 - level) * share / 65536;
            sound.samples.push_back(int16_t(std::clamp<int64_t>(level / 65536, -32768, 32767)));
        }
    }
    return sound;
}

Error parseSpeakerSteps(std::string_view text, std::vector<SpeakerStep> &out) {
    std::vector<SpeakerStep> steps;
    int total = 0;
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] == ' ' || text[i] == '\t') {
            ++i;
            continue;
        }
        size_t end = i;
        while (end < text.size() && text[end] != ' ' && text[end] != '\t')
            ++end;
        const std::string_view word = text.substr(i, end - i);
        i = end;
        const std::string shown(word);
        const size_t x = word.find('x');
        if (x == std::string_view::npos)
            return Error::fail("\"" + shown + "\" isn't a step: <hz>x<ticks>, <from>-<to>x<ticks> or 0x<ticks>");
        SpeakerStep step;
        const std::string_view tones = word.substr(0, x);
        const size_t dash = tones.find('-');
        bool good = number(word.substr(x + 1), step.ticks);
        if (dash == std::string_view::npos) {
            good = good && number(tones, step.from);
            step.to = step.from;
        } else {
            good = good && number(tones.substr(0, dash), step.from) && number(tones.substr(dash + 1), step.to);
        }
        if (!good)
            return Error::fail("\"" + shown + "\" isn't a step: <hz>x<ticks>, <from>-<to>x<ticks> or 0x<ticks>");
        if (step.from == 0 ? step.to != 0 : !toneInRange(step.from) || !toneInRange(step.to))
            return Error::fail(text::format("\"%s\" has a tone out of %d to %d hertz (0 for none)", shown.c_str(),
                                            kSpeakerLowest, kSpeakerHighest));
        if (step.ticks < 1 || step.ticks > kSpeakerStepTicks)
            return Error::fail(text::format("\"%s\" isn't 1 to %d ticks", shown.c_str(), kSpeakerStepTicks));
        total += step.ticks;
        if (total > kSpeakerMostTicks)
            return Error::fail(text::format("the steps are more than %d ticks in all", kSpeakerMostTicks));
        steps.push_back(step);
    }
    if (steps.empty())
        return Error::fail("there are no steps");
    out = std::move(steps);
    return Error::success();
}

std::string formatSpeakerSteps(const std::vector<SpeakerStep> &steps) {
    std::string out;
    for (const SpeakerStep &s : steps) {
        if (!out.empty())
            out += ' ';
        out +=
            s.from == s.to ? text::format("%dx%d", s.from, s.ticks) : text::format("%d-%dx%d", s.from, s.to, s.ticks);
    }
    return out;
}

bool SpeakerVoice::play(std::shared_ptr<const Sound> sound, int priority, SoundType type) {
    if (!_mixer || !sound || sound->samples.empty() || (sounding() && priority < _priority))
        return false;
    _mixer->stop(_handle);
    _handle = _mixer->play(std::move(sound), type);
    _priority = priority;
    return _handle != kNoSound;
}

void SpeakerVoice::stop() {
    if (_mixer)
        _mixer->stop(_handle);
    _handle = kNoSound;
}

bool SpeakerVoice::sounding() const {
    return _mixer && _handle != kNoSound && _mixer->isPlaying(_handle);
}

} // namespace reluva::audio
