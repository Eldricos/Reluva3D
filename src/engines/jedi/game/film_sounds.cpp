// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/film_sounds.h"

#include "common/maths.h"
#include "engines/jedi/formats/sound.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

namespace reluva::jedi {

namespace {

constexpr int kMiddle = 64;

// What a side gets of a sound, in sixteenths: 17 steps of volume by 17
// places from its own side to the other, as in iMUSE's table
// (IMUSE.ENG 0x186c0).
int gainOf(int level, int place) {
    return int(std::lround(level * maths::sin((8 + place) * std::numbers::pi / 32)));
}

} // namespace

Error FilmSounds::open(const Film &film, const std::vector<const Archive *> &archives) {
    for (const Film::Part &part : film.parts) {
        if (part.kind != Film::Kind::kSound)
            continue;
        auto sound = std::ranges::find(_sounds, part.file, &FilmSound::file);
        if (sound == _sounds.end()) {
            const auto has = std::ranges::find_if(archives, [&](const Archive *a) { return a->has(part.file); });
            if (has == archives.end())
                return Error::fail(part.file + " is in none of the archives");
            std::vector<uint8_t> data;
            auto read = std::make_shared<audio::Sound>();
            Error err = (*has)->read(part.file, data);
            if (!err)
                err = parseSound(data, *read);
            if (err)
                return Error::fail((*has)->describe() + ": " + part.file + ": " + err.message);
            _sounds.emplace_back();
            sound = std::prev(_sounds.end());
            sound->file = part.file;
            sound->sound = std::move(read);
        }
        stop(*sound);
        sound->voice = false;
        for (const Film::Command &command : part.commands)
            if (command.frame == 0 && command.code == Film::kLasting)
                sound->lasts = command.values[0] > 0;
    }
    return Error::success();
}

// 0xce105
void FilmSounds::obey(const FilmPlayer::SoundCommand &command) {
    const auto sound = std::ranges::find(_sounds, *command.file, &FilmSound::file);
    if (sound == _sounds.end())
        return;
    const auto &v = command.command->values;
    switch (command.command->code) {
    case Film::kPlay:
        play(*sound);
        break;
    case Film::kStop:
        stop(*sound);
        break;
    case Film::kVolume:
        setVolume(*sound, v[0]);
        break;
    case Film::kFade:
        fadeVolume(*sound, v[0], v[1]);
        break;
    case Film::kLasting:
        sound->voice = v[0] == 2;
        break;
    case Film::kPlayAt:
    case Film::kPlayPanned:
        if (v[0])
            play(*sound);
        if (v[1])
            setVolume(*sound, v[1]);
        if (v[2] || v[3])
            fadeVolume(*sound, v[2], v[3]);
        if (command.command->code == Film::kPlayAt)
            break;
        if (v[4])
            setPan(*sound, v[4]);
        if (v[5] || v[6])
            fadePan(*sound, v[5], v[6]);
        break;
    default:
        break;
    }
}

void FilmSounds::advance(double seconds) {
    _clock += seconds * kImuseSpeed * audio::ImuseFade::kRate;
    for (; _clock >= 1; --_clock)
        for (FilmSound &sound : _sounds) {
            if (sound.volume.step()) {
                if (sound.volume.value())
                    setVolume(sound, sound.volume.value());
                else
                    stop(sound);
            }
            if (sound.pan.step())
                setPan(sound, sound.pan.value());
        }
}

void FilmSounds::close() {
    std::erase_if(_sounds, [this](FilmSound &sound) {
        if (sound.lasts) {
            sound.lasts = false;
            return false;
        }
        stop(sound);
        return true;
    });
}

void FilmSounds::stop() {
    for (FilmSound &sound : _sounds)
        stop(sound);
    _sounds.clear();
}

void FilmSounds::play(FilmSound &sound) {
    if (!_mixer || sound.sound->samples.empty())
        return;
    Playing playing;
    playing.handle = _mixer->play(sound.sound, sound.voice ? audio::SoundType::kSpeech : audio::SoundType::kEffects, 0,
                                  0, sound.sound->loopEnd > 0);
    send(playing);
    sound.playing.insert(sound.playing.begin(), playing);
}

void FilmSounds::stop(FilmSound &sound) {
    for (const Playing &playing : sound.playing)
        _mixer->stop(playing.handle);
    sound.playing.clear();
    sound.volume.start(audio::kImuseMaxVolume, 0);
    sound.pan.start(kMiddle, 0);
}

// The one that all but a stop is meant for (0x15188 in IMUSE.ENG); null if none plays.
FilmSounds::Playing *FilmSounds::newest(FilmSound &sound) const {
    std::erase_if(sound.playing, [this](const Playing &p) { return !_mixer->isPlaying(p.handle); });
    return sound.playing.empty() ? nullptr : &sound.playing.front();
}

void FilmSounds::setVolume(FilmSound &sound, int volume) {
    if (Playing *playing = newest(sound)) {
        playing->volume = std::clamp(volume, 0, audio::kImuseMaxVolume);
        send(*playing);
    }
}

void FilmSounds::setPan(FilmSound &sound, int pan) {
    if (Playing *playing = newest(sound)) {
        playing->pan = std::clamp(pan, 0, audio::kImuseMaxVolume);
        send(*playing);
    }
}

// From where the newest is; at nothing they all stop.
void FilmSounds::fadeVolume(FilmSound &sound, int to, int steps) {
    const Playing *playing = newest(sound);
    if (!playing)
        return;
    sound.volume.start(playing->volume, 0);
    sound.volume.start(to, steps);
    if (!sound.volume.running())
        setVolume(sound, to);
}

void FilmSounds::fadePan(FilmSound &sound, int to, int steps) {
    const Playing *playing = newest(sound);
    if (!playing)
        return;
    sound.pan.start(playing->pan, 0);
    sound.pan.start(to, steps);
    if (!sound.pan.running())
        setPan(sound, to);
}

// The mixer keeps the louder side whole and makes the other quieter by the pan.
void FilmSounds::send(const Playing &playing) const {
    const int volume = _allVolume * (playing.volume + 1) >> 7;
    const int level = playing.volume && volume ? std::min((volume >> 3) + 1, 16) : 0;
    const int place = (playing.pan >> 3) - 8 + (playing.pan > kMiddle);
    const int left = gainOf(level, -place);
    const int right = gainOf(level, place);
    const int loud = std::max(left, right);
    _mixer->setVolume(playing.handle, loud * audio::kMaxVolume / 16);
    const int pan = loud ? audio::kMaxPan * (loud - std::min(left, right)) / loud : 0;
    _mixer->setPan(playing.handle, right < left ? -pan : pan);
}

} // namespace reluva::jedi
