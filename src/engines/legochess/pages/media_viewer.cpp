// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's page of pictures, sounds, music and films.

#include "audio/decode.h"
#include "audio/general_midi.h"
#include "audio/midi.h"
#include "common/stream.h"
#include "engines/legochess/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <utility>

namespace reluva::legochess {

using namespace page;

namespace {

// A film's sound as the mixer takes it; null for none, or in a form it doesn't.
std::shared_ptr<audio::Sound> filmSound(const avi::Decoder &film) {
    const bool wide = film.audioBits() == 16;
    if (!film.hasAudio() || (!wide && film.audioBits() != 8) || film.audioChannels() < 1 || film.audioChannels() > 2)
        return nullptr;
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = film.audioRate();
    sound->channels = film.audioChannels();
    const std::vector<uint8_t> &bytes = film.audio();
    sound->samples.resize(bytes.size() / (wide ? 2 : 1));
    for (size_t i = 0; i < sound->samples.size(); i++)
        sound->samples[i] = wide ? int16_t(bytes[i * 2] | bytes[i * 2 + 1] << 8) : int16_t((int(bytes[i]) - 128) * 256);
    return sound;
}

} // namespace

MediaPage::MediaPage(Surface &screen, const GameData &data, audio::Mixer *mixer)
    : _screen(screen), _data(data), _mixer(mixer) {
    constexpr std::array kEndings = {".bmp", ".tga", ".wav", ".mid", ".avi"};
    for (const std::string &name : data.names())
        if (std::find(kEndings.begin(), kEndings.end(), endingOf(name)) != kEndings.end())
            _names.push_back(name);
}

void MediaPage::activate() {
    show(_current);
}

void MediaPage::show(size_t index) {
    stop();
    _current = index;
    _error.clear();
    _info.clear();
    _picture = {};
    _sound.reset();
    _tune.reset();
    _film.reset();
    _frames.reset();
    std::vector<uint8_t> data;
    const std::string ending = endingOf(_names[index]);
    Error e = _data.read(_names[index], data);
    char text[120];
    if (!e && (ending == ".bmp" || ending == ".tga")) {
        e = image::decode(data, _picture);
        std::snprintf(text, sizeof text, "%d x %d", _picture.w, _picture.h);
    } else if (!e && ending == ".wav") {
        _sound = std::make_shared<audio::Sound>();
        e = audio::decodeSound(data, *_sound);
        std::snprintf(text, sizeof text, "%s, %d Hz, %s, %.2f seconds", audio::formatName(_sound->format), _sound->rate,
                      _sound->channels == 2 ? "stereo" : "mono",
                      _sound->rate ? double(_sound->frames()) / _sound->rate : 0);
    } else if (!e && ending == ".mid") {
        auto tune = std::make_shared<audio::MidiSequence>();
        e = audio::readMidiFile(data, *tune);
        std::snprintf(text, sizeof text, "%zu events, %.0f seconds", tune->events.size(), tune->lengthMs / 1000);
        _tune = std::move(tune);
    } else if (!e) {
        _film = std::make_unique<avi::Decoder>();
        if (!_film->load(std::make_unique<MemoryReadStream>(std::move(data))))
            e = Error::fail("not a film");
        else if (_frames = video::makeWindowsDecoder(_film->frameFormat()); !_frames)
            e = Error::fail("a film in a codec that isn't read");
        std::snprintf(text, sizeof text, "%d x %d, %d frames, %.0f seconds", _film->width(), _film->height(),
                      _film->frameCount(), double(_film->frameCount()) * _film->frameMicros() / 1e6);
        if (!e)
            _sound = filmSound(*_film);
    }
    if (e)
        _error = e.message;
    else
        _info = text;
    play();
    redraw();
}

void MediaPage::play() {
    stop();
    if (_frames) {
        _filmPlays = true;
        _filmFrame = 0;
        _filmStart = 0;
    }
    if (_mixer && _error.empty() && _tune)
        _playing =
            _mixer->playOutput(std::make_shared<audio::MidiSong>(_tune, audio::generalMidi(), 0, _tune->lengthMs),
                               audio::SoundType::kMusic);
    else if (_mixer && _error.empty() && _sound)
        _playing = _mixer->play(_sound, audio::SoundType::kEffects);
}

void MediaPage::stop() {
    if (_mixer && _playing != audio::kNoSound)
        _mixer->stop(_playing);
    _playing = audio::kNoSound;
    _filmPlays = false;
}

void MediaPage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown)
        return;
    size_t next = step(_current, _names.size(), ev.key);
    const std::string folder = folderOf(_names[_current]);
    if (ev.key == key::kRight) {
        while (next + 1 < _names.size() && folderOf(_names[next]) == folder)
            next++;
    } else if (ev.key == key::kLeft && _current > 0) {
        // To the first of the folder before this one.
        while (next > 0 && folderOf(_names[next]) == folder)
            next--;
        const std::string before = folderOf(_names[next]);
        while (next > 0 && folderOf(_names[next - 1]) == before)
            next--;
    }
    if (next != _current) {
        show(next);
    } else if (ev.key == ' ') {
        const bool plays = _filmPlays || (_mixer && _playing != audio::kNoSound && _mixer->isPlaying(_playing));
        if (plays)
            stop();
        else
            play();
    }
}

void MediaPage::update(uint64_t nowMs) {
    if (!_filmPlays)
        return;
    if (!_filmStart)
        _filmStart = nowMs;
    // Every frame up to the one for now: each is made from the one before.
    const auto due = int((nowMs - _filmStart) * 1000 / _film->frameMicros());
    bool drawn = false;
    std::vector<uint8_t> data;
    while (_filmFrame <= due && _filmFrame < _film->frameCount()) {
        if (_film->readFrame(_filmFrame++, data))
            _frames->decode(data.data(), uint32_t(data.size()));
        drawn = true;
    }
    if (_filmFrame >= _film->frameCount())
        _filmPlays = false;
    if (!drawn)
        return;
    const Surface &from = _frames->surface();
    _picture.w = from.w;
    _picture.h = from.h;
    _picture.rgba.resize(size_t(from.w) * size_t(from.h) * 4);
    for (int y = 0; y < from.h; y++)
        std::copy_n(from.row(y), size_t(from.w) * 4, _picture.pixel(0, y));
    redraw();
}

void MediaPage::redraw() {
    fillRect(_screen, 0, 0, _screen.w, _screen.h, kBackground);
    font::drawText(
        _screen, 4, 3,
        _names[_current] + "  (" + std::to_string(_current + 1) + " of " + std::to_string(_names.size()) + ")", kText);
    drawList(_screen, _names, _current);
    const int x = kListW + 8;
    font::drawText(_screen, x, 20, _error.empty() ? _info : _error, _error.empty() ? kText : kError);
    if (!_picture.rgba.empty())
        image::blit(_screen, _picture, x, 36);
    drawKeys(_screen,
             std::string("Up/Down: file  Left/Right: folder  Space: play/stop") + (_mixer ? "" : " (no audio device)"));
}

} // namespace reluva::legochess
