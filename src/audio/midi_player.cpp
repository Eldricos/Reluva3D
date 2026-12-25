// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi_player.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace reluva::audio {

namespace {

constexpr uint8_t kNoteOff = 0x80;
constexpr uint8_t kNoteOn = 0x90;
constexpr uint8_t kKeyPressure = 0xa0;
constexpr uint8_t kControl = 0xb0;
constexpr uint8_t kSustain = 64;
constexpr uint8_t kResetControllers = 121;
constexpr uint8_t kAllNotesOff = 123;
constexpr double kShortestLoop = 0.001; // seconds

} // namespace

MidiSequencer::MidiSequencer(std::shared_ptr<const MidiFile> file, Sink sink)
    : _file(std::move(file)), _sink(std::move(sink)) {
}

void MidiSequencer::advance(double seconds) {
    double left = seconds * _speed;
    while (!_finished) {
        const auto &events = _file->events;
        while (_next < events.size() && events[_next].seconds <= _position + left) {
            const MidiEvent &e = events[_next++];
            _sink(e.status, e.data1, e.data2);
        }
        if (_position + left < _file->seconds) {
            _position += left;
            return;
        }
        left -= _file->seconds - _position;
        // Next to nothing between the loop's ends would hardly let time pass.
        if (!_loop || _file->seconds - _loopStart < kShortestLoop) {
            _position = _file->seconds;
            _finished = true;
            releaseNotes();
            return;
        }
        seek(_loopStart);
    }
}

double MidiSequencer::untilNext() const {
    if (_finished)
        return 0;
    const double next = _next < _file->events.size() ? _file->events[_next].seconds : _file->seconds;
    return std::max(0.0, next - _position) / _speed;
}

void MidiSequencer::seek(double seconds) {
    _position = std::clamp(seconds, 0.0, _file->seconds);
    _finished = false;
    releaseNotes();
    for (int channel = 0; channel < 16; ++channel)
        _sink(uint8_t(kControl | channel), kResetControllers, 0);
    for (_next = 0; _next < _file->events.size() && _file->events[_next].seconds < _position; ++_next) {
        const MidiEvent &e = _file->events[_next];
        if (e.kind() != kNoteOff && e.kind() != kNoteOn && e.kind() != kKeyPressure)
            _sink(e.status, e.data1, e.data2);
    }
}

void MidiSequencer::releaseNotes() {
    for (int channel = 0; channel < 16; ++channel) {
        _sink(uint8_t(kControl | channel), kSustain, 0);
        _sink(uint8_t(kControl | channel), kAllNotesOff, 0);
    }
}

void MidiSequencer::setLoop(bool loop, double start) {
    _loop = loop;
    _loopStart = std::max(0.0, start);
}

void MidiSequencer::setSpeed(double speed) {
    if (speed > 0)
        _speed = speed;
}

MidiPlayer::MidiPlayer(std::shared_ptr<const MidiFile> file, MakeSynth makeSynth)
    : _makeSynth(std::move(makeSynth)),
      _sequencer(std::move(file), [this](uint8_t status, uint8_t data1, uint8_t data2) {
          if (_synth)
              _synth->send(status, data1, data2);
      }) {
}

void MidiPlayer::seek(double seconds) {
    const std::scoped_lock lock(_mutex);
    _sequencer.seek(seconds);
}

void MidiPlayer::setLoop(bool loop, double start) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setLoop(loop, start);
}

void MidiPlayer::setSpeed(double speed) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setSpeed(speed);
}

double MidiPlayer::position() const {
    const std::scoped_lock lock(_mutex);
    return _sequencer.position();
}

bool MidiPlayer::finished() const {
    const std::scoped_lock lock(_mutex);
    return _sequencer.finished();
}

void MidiPlayer::setPaused(bool paused) {
    const std::scoped_lock lock(_mutex);
    if (paused && !_paused)
        _sequencer.releaseNotes();
    _paused = paused;
}

void renderInTime(MidiSynth *synth, int16_t *out, int frames, int rate, std::vector<float> &mix,
                  const std::function<double()> &untilNext, const std::function<void(double seconds)> &advance) {
    mix.assign(size_t(frames) * 2, 0);
    for (int done = 0; synth && done < frames;) {
        advance(0); // what's due already
        const int piece = int(std::clamp(std::ceil(untilNext() * rate), 1.0, double(frames - done)));
        synth->render(mix.data() + size_t(done) * 2, size_t(piece));
        advance(double(piece) / rate);
        done += piece;
    }
    for (size_t i = 0; i < mix.size(); ++i)
        out[i] = int16_t(std::lround(std::clamp(mix[i], -1.0f, 1.0f) * 32767));
}

void MidiPlayer::read(int16_t *out, int frames, int rate) {
    const std::scoped_lock lock(_mutex);
    if (!_synth || _synth->rate() != rate) {
        _synth = _makeSynth(rate);
        // One made midway has to be told what the last one was.
        if (_synth && _sequencer.position() > 0 && !_sequencer.finished())
            _sequencer.seek(_sequencer.position());
    }
    const auto still = [this] { return _paused || _sequencer.finished(); };
    renderInTime(
        _synth.get(), out, frames, rate, _mix,
        [&] { return still() ? std::numeric_limits<double>::infinity() : _sequencer.untilNext(); },
        [&](double seconds) {
            if (!still())
                _sequencer.advance(seconds);
        });
}

} // namespace reluva::audio
