// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/imuse.h"

#include <algorithm>
#include <utility>

namespace reluva::audio {

namespace {

constexpr double kStep = 1.0 / ImuseFade::kRate;

} // namespace

void ImuseSequencer::start(std::shared_ptr<const MidiTracks> music) {
    stop();
    main().start(std::move(music));
}

void ImuseSequencer::handOver(std::shared_ptr<const MidiTracks> music, int steps) {
    if (steps > 0)
        main().stopIn(steps);
    else
        main().stop();
    _main = 1 - _main;
    main().start(std::move(music));
}

void ImuseSequencer::stop() {
    for (ImusePiece *piece : _pieces)
        piece->stop();
}

void ImuseSequencer::tell(const ImusePiece &piece, const std::string &text) {
    if (&piece == &main() && _told)
        _told(text);
}

void ImuseSequencer::setVolume(int volume) {
    if (std::exchange(_out.volume, volume) == volume)
        return;
    for (ImusePiece *piece : _pieces)
        piece->sendVolumes();
}

void ImuseSequencer::setSpeed(double speed) {
    if (speed > 0)
        _speed = speed;
}

void ImuseSequencer::advance(double seconds) {
    double left = seconds * _speed;
    playDue();
    while (left > 0) {
        const double pass = std::min(left, untilDue());
        for (ImusePiece *piece : _pieces)
            if (piece->playing())
                piece->pass(pass);
        left -= pass;
        // Set rather than added to: a sum may come out just short.
        const bool steps = pass >= kStep - _clock;
        _clock = steps ? 0 : _clock + pass;
        for (ImusePiece *piece : _pieces)
            if (steps && piece->playing())
                piece->step();
        playDue();
    }
}

void ImuseSequencer::playDue() {
    for (ImusePiece *piece : _pieces)
        piece->playDue();
    main().playDue(); // another one may have handed over to it
}

double ImuseSequencer::untilDue() const {
    double next = kStep - _clock;
    for (const ImusePiece *piece : _pieces)
        if (piece->playing())
            next = std::min(next, piece->untilNext());
    return next;
}

double ImuseSequencer::untilNext() const {
    return untilDue() / _speed;
}

void ImuseSequencer::restate() {
    for (ImusePiece *piece : _pieces)
        piece->endNotes();
    _out.setUp();
    for (ImusePiece *piece : _pieces)
        if (piece->playing())
            piece->sendSettings();
}

ImusePlayer::ImusePlayer(MidiPlayer::MakeSynth makeSynth)
    : _makeSynth(std::move(makeSynth)), _sequencer([this](uint8_t status, uint8_t data1, uint8_t data2) {
          if (_synth)
              _synth->send(status, data1, data2);
      }) {
}

void ImusePlayer::start(std::shared_ptr<const MidiTracks> music) {
    const std::scoped_lock lock(_mutex);
    _sequencer.start(std::move(music));
}

void ImusePlayer::stop() {
    const std::scoped_lock lock(_mutex);
    _sequencer.stop();
}

bool ImusePlayer::playing() const {
    const std::scoped_lock lock(_mutex);
    return _sequencer.playing();
}

ImusePlayer::Place ImusePlayer::place() const {
    const std::scoped_lock lock(_mutex);
    return _sequencer.place();
}

bool ImusePlayer::jump(const Place &to, bool sustain) {
    const std::scoped_lock lock(_mutex);
    return _sequencer.jump(to, sustain);
}

void ImusePlayer::setHook(int id) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setHook(id);
}

void ImusePlayer::fade(int volume, int steps) {
    const std::scoped_lock lock(_mutex);
    _sequencer.fade(volume, steps);
}

void ImusePlayer::setVolume(int volume) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setVolume(volume);
}

void ImusePlayer::setSpeed(double speed) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setSpeed(speed);
}

void ImusePlayer::pause(bool on) {
    const std::scoped_lock lock(_mutex);
    _paused = on;
}

void ImusePlayer::conduct(const std::function<void(ImuseSequencer &)> &work) {
    const std::scoped_lock lock(_mutex);
    work(_sequencer);
}

void ImusePlayer::read(int16_t *out, int frames, int rate) {
    const std::scoped_lock lock(_mutex);
    if (!_synth || _synth->rate() != rate) {
        _synth = _makeSynth(rate);
        _sequencer.restate();
    }
    renderInTime(
        _synth.get(), out, frames, rate, _mix, [this] { return _sequencer.untilNext(); },
        [this](double seconds) {
            if (!_paused)
                _sequencer.advance(seconds);
        });
}

} // namespace reluva::audio
