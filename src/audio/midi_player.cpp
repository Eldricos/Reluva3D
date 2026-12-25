// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi_player.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace reluva::audio {

namespace {

constexpr uint8_t kNoteOff = 0x80;
constexpr uint8_t kNoteOn = 0x90;
constexpr uint8_t kKeyPressure = 0xa0;
constexpr uint8_t kControl = 0xb0;
constexpr uint8_t kModulation = 1;
constexpr uint8_t kVolume = 7;
constexpr uint8_t kPan = 10;
constexpr uint8_t kExpression = 11;
constexpr uint8_t kSustain = 64;
constexpr uint8_t kAllSoundOff = 120;
constexpr uint8_t kResetControllers = 121;
constexpr uint8_t kAllNotesOff = 123;
constexpr uint8_t kProgram = 0xc0;
constexpr uint8_t kBend = 0xe0;
constexpr double kShortestLoop = 0.001; // seconds
constexpr double kSettingUp = 0.1;      // what a tune may take to set its channels up

// How a channel's notes are heard, those still ringing too.
struct Mix {
    uint8_t volume = 100;
    uint8_t expression = 127;
    uint8_t pan = 64;
    int loudness() const { return volume * expression; }
};

// Each channel's after the first `count` of the events.
std::array<Mix, 16> mixAfter(const std::vector<MidiEvent> &events, size_t count) {
    std::array<Mix, 16> mixes;
    for (size_t i = 0; i < count; ++i) {
        const MidiEvent &e = events[i];
        if (e.kind() != kControl)
            continue;
        Mix &mix = mixes[e.status & 15];
        if (e.data1 == kVolume)
            mix.volume = e.data2;
        else if (e.data1 == kExpression)
            mix.expression = e.data2;
        else if (e.data1 == kPan)
            mix.pan = e.data2;
        else if (e.data1 == kResetControllers)
            mix.expression = 127;
    }
    return mixes;
}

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
    const std::vector<MidiEvent> &events = _file->events;
    const auto setUp = std::partition_point(events.begin(), events.end(),
                                            [this](const MidiEvent &e) { return e.seconds <= _position + kSettingUp; });
    const std::array<Mix, 16> before = mixAfter(events, _next);
    const std::array<Mix, 16> after = mixAfter(events, size_t(setUp - events.begin()));
    for (int channel = 0; channel < 16; ++channel) {
        const Mix &mix = after[size_t(channel)];
        // What still rings of a fade would come back far louder.
        if (before[size_t(channel)].loudness() * 2 < mix.loudness())
            _sink(uint8_t(kControl | channel), kAllSoundOff, 0);
        // As the tune is about to have it: the rest would ring at full volume until then.
        resetChannel(channel, mix.volume, mix.expression, mix.pan);
    }
    for (_next = 0; _next < events.size() && events[_next].seconds < _position; ++_next) {
        const MidiEvent &e = events[_next];
        if (e.kind() != kNoteOff && e.kind() != kNoteOn && e.kind() != kKeyPressure)
            _sink(e.status, e.data1, e.data2);
    }
}

void MidiSequencer::resetChannel(int channel, uint8_t volume, uint8_t expression, uint8_t pan) {
    // One by one: resetting all the controllers would put the expression at its highest for a moment,
    // which what still rings is heard at. It leaves how far the bend goes, too: two semitones, set by
    // parameter 0.
    _sink(uint8_t(kBend | channel), 0, 64);
    const std::pair<uint8_t, uint8_t> start[] = {{kModulation, 0},
                                                 {kExpression, expression},
                                                 {kVolume, volume},
                                                 {kPan, pan},
                                                 {0, 0},
                                                 {32, 0},
                                                 {101, 0},
                                                 {100, 0},
                                                 {6, 2},
                                                 {38, 0},
                                                 {101, 127},
                                                 {100, 127}};
    for (const auto &[control, value] : start)
        _sink(uint8_t(kControl | channel), control, value);
    _sink(uint8_t(kProgram | channel), 0, 0);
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

void MidiPlayer::read(int16_t *out, int frames, int rate) {
    const std::scoped_lock lock(_mutex);
    _mix.assign(size_t(frames) * 2, 0);
    if (!_synth || _synth->rate() != rate) {
        _synth = _makeSynth(rate);
        // One made midway has to be told what the last one was.
        if (_synth && _sequencer.position() > 0 && !_sequencer.finished())
            _sequencer.seek(_sequencer.position());
    }
    if (_synth) {
        // In pieces that end where the next message is due.
        for (int done = 0; done < frames;) {
            int piece = frames - done;
            if (!_paused && !_sequencer.finished()) {
                _sequencer.advance(0);
                const double due = std::ceil(_sequencer.untilNext() * rate);
                piece = int(std::clamp(due, 1.0, double(piece)));
            }
            _synth->render(_mix.data() + size_t(done) * 2, size_t(piece));
            if (!_paused)
                _sequencer.advance(double(piece) / rate);
            done += piece;
        }
    }
    for (size_t i = 0; i < _mix.size(); ++i)
        out[i] = int16_t(std::lround(std::clamp(_mix[i], -1.0f, 1.0f) * 32767));
}

} // namespace reluva::audio
