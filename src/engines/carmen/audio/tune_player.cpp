// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's sequencer (0857:9990, and at each interrupt 0857:9a98).

#include "engines/carmen/audio/tune_player.h"

#include <algorithm>
#include <cmath>

namespace reluva::carmen {

namespace {

constexpr int kFraction = 16; // bits

// Against digitised sounds, as DOSBox has it: the chip leaves room for more voices than the tunes use.
constexpr int kLoudness = 2;

// The timer's counts between interrupts: 240 a second, or nearly.
constexpr int kTickCounts = 4971;

// The driver measures a loop of its own against 5,042 of the timer's counts, and waits a thirtieth of those after it
// has given the chip a register's number and a sixtieth after its value (0857:804c): the same on any computer.
constexpr int kWriteCounts = 5042 / 30 + 5042 / 60;

// The tune's ticks to an interrupt, by 0857:9b2c, which takes there to be exactly 240 interrupts a second.
uint64_t ticksEach(const audio::MidiFile &tune, const audio::MidiFile::Tempo &tempo) {
    constexpr uint64_t kPrecision = 256;
    constexpr uint64_t kMicrosecondsEach = 1000000 * kPrecision / 240;
    const auto written = uint32_t(std::lround(tempo.secondsPerTick * 1e6 * tune.ticksPerQuarter));
    // The program takes a tempo's last two bytes the wrong way round (0857:9be1), so its tunes play slower or faster
    // than they're written.
    const uint64_t quarter = (written & 0xff0000) | (written & 0xff) << 8 | (written >> 8 & 0xff);
    const uint64_t tick = std::max<uint64_t>(quarter * kPrecision / uint64_t(tune.ticksPerQuarter), 1);
    return (kMicrosecondsEach << kFraction) / tick;
}

} // namespace

TunePlayer::TunePlayer(const AdLib::Instruments &instruments, AdLib::Write write)
    : _write(std::move(write)),
      _driver(instruments, [this](uint8_t reg, uint8_t value) { _writes.emplace_back(reg, value); }) {
}

void TunePlayer::play(const audio::MidiFile &tune, bool repeats) {
    _tune = tune;
    _repeats = repeats;
    _tracks.clear();
    const auto track = [this](uint16_t number) -> Track & {
        _tracks.resize(std::max(_tracks.size(), size_t(number) + 1));
        return _tracks[number];
    };
    for (const audio::MidiEvent &event : tune.events)
        track(event.track).events.push_back(event);
    for (const audio::MidiExclusive &exclusive : tune.exclusives)
        track(exclusive.track).exclusives.push_back(exclusive);
    start();
}

void TunePlayer::start() {
    for (Track &track : _tracks)
        track.nextEvent = track.nextExclusive = 0;
    _at = 0;
    _tempo = 0;
    _ticking = false;
    _tickDue = false;
    _driver.reset();
    sendDue();
}

void TunePlayer::stop() {
    if (!_tune)
        return;
    _tune.reset();
    _tickDue = false;
    _driver.reset();
}

void TunePlayer::run(int64_t counts) {
    for (;;) {
        while (!_busy && (!_writes.empty() || _tickDue)) {
            if (_writes.empty()) {
                _tickDue = false;
                interrupt();
                continue;
            }
            const auto [reg, value] = _writes.front();
            _writes.pop_front();
            _write(reg, value);
            _busy = kWriteCounts;
        }
        // The timer is set going once the tune's first notes have been written.
        if (_tune && !_ticking && !_busy) {
            _ticking = true;
            _nextTick = kTickCounts;
        }
        if (!counts)
            return;
        const bool ticking = _tune && _ticking;
        const int64_t step = std::min({counts, _busy ? _busy : counts, ticking ? _nextTick : counts});
        counts -= step;
        _busy -= _busy ? step : 0;
        if (!ticking)
            continue;
        _nextTick -= step;
        if (!_nextTick) {
            _nextTick = kTickCounts;
            _tickDue = true;
        }
    }
}

void TunePlayer::interrupt() {
    if (!_tune)
        return;
    _at += ticksEach(*_tune, _tune->tempos[_tempo]);
    while (_tempo + 1 < _tune->tempos.size() && _tune->tempos[_tempo + 1].tick <= _at >> kFraction)
        ++_tempo;
    if (_at >> kFraction < _tune->ticks) {
        sendDue();
        return;
    }
    _driver.reset();
    if (_repeats)
        start();
    else
        _tune.reset();
}

// One track after another, so messages a tick or two apart can change places (0857:9aca).
void TunePlayer::sendDue() {
    const uint64_t now = _at >> kFraction;
    for (Track &track : _tracks) {
        // The game's tunes have theirs at the very start, before their track's notes.
        while (track.nextExclusive < track.exclusives.size() && track.exclusives[track.nextExclusive].tick <= now)
            _driver.message(track.exclusives[track.nextExclusive++]);
        while (track.nextEvent < track.events.size() && track.events[track.nextEvent].tick <= now)
            _driver.message(track.events[track.nextEvent++]);
    }
}

double TunePlayer::length(const audio::MidiFile &tune) {
    TunePlayer player({}, [](uint8_t, uint8_t) {});
    player.play(tune, false);
    int64_t counts = 0;
    for (; player.playing(); counts += kTickCounts)
        player.run(kTickCounts);
    return double(counts) / kTimer;
}

FMCard::FMCard(const AdLib::Instruments &instruments, int rate)
    : _chip(audio::OplChip::Model::kOpl2, rate),
      _player(instruments, [this](uint8_t reg, uint8_t value) { _chip.write(reg, value); }) {
}

void FMCard::play(const audio::MidiFile &tune, bool repeats) {
    const std::lock_guard lock(_mutex);
    _player.play(tune, repeats);
    _sinceTune = 0;
}

void FMCard::stop() {
    const std::lock_guard lock(_mutex);
    _player.stop();
}

bool FMCard::playing() {
    const std::lock_guard lock(_mutex);
    return _player.playing();
}

void FMCard::setVolume(int volume) {
    const std::lock_guard lock(_mutex);
    _player.setVolume(volume);
    _sinceTune = 0;
}

void FMCard::read(int16_t *out, int frames, int rate) {
    const std::lock_guard lock(_mutex);
    for (int i = 0; i < frames; ++i) {
        _sinceTune = _player.playing() ? 0 : _sinceTune + 1;
        // Once a tune's last notes have faded there's nothing to work out.
        constexpr int kFading = 5; // seconds
        if (_sinceTune > rate * kFading) {
            std::fill(out + size_t(i) * 2, out + size_t(frames) * 2, int16_t(0));
            return;
        }
        _counts += TunePlayer::kTimer;
        _player.run(_counts / rate);
        _counts %= rate;
        const std::array<int16_t, 2> frame = _chip.frame();
        for (size_t side = 0; side < frame.size(); ++side)
            out[size_t(i) * 2 + side] = int16_t(std::clamp(frame[side] * kLoudness, -32768, 32767));
    }
}

} // namespace reluva::carmen
