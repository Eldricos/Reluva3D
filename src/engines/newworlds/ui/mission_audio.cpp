// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/mission_ui.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/newworlds/ui/mission.h"

#include "audio/decode.h"
#include "engines/newworlds/formats/paths.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace reluva::newworlds {

namespace {} // namespace

// The game's music slider (Game Options; 80 of 127 at start, under the
// speech): the map's music and the danger sting at twice it.
void Mission::setMusicVolume(int level) {
    _musicVolume = std::clamp(level, 0, 127) * 2;
    if (_mixer)
        _mixer->setVolume(_musicHandle, _musicVolume), _mixer->setVolume(_stingHandle, _musicVolume);
}

std::shared_ptr<const audio::Sound> Mission::loadSound(const std::string &stem) {
    // The game folder's (Media/), else the archives' (the actors' voices:
    // stnwsfx/fapc003a.wav).
    std::vector<uint8_t> data;
    if (const auto it = _mediaFiles.find(upperCase(stem)); it != _mediaFiles.end()) {
        std::ifstream in(it->second, std::ios::binary);
        data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    } else {
        const CatEntry *entry = nullptr;
        for (const auto &a : _archives)
            if ((entry = a->find("stnwsfx/" + fs::toLower(stem) + ".wav")) && !a->read(*entry, data))
                break;
        if (data.empty()) {
            _soundStatus = "no " + stem + " in the game folder";
            return nullptr;
        }
    }
    auto sound = std::make_shared<audio::Sound>();
    if (Error err = audio::decodeSound(data, *sound)) {
        _soundStatus = stem + ": " + err.message;
        return nullptr;
    }
    return sound;
}

// The colony's voices (docs/engines/newworlds/systems/sound.md#sounds): an officer's report by number,
// in the player's race's recording (FED002c, KLI002a, ...), each at most
// once in 600 ms, on the officers' channel (1), and none over a clip
// already playing there. "attack" the colony-in-danger alert (0x4df380):
// its sting on the music channel, started whatever plays there, and its
// voice (fatckvoc, ...) on the buildings' channel (0) unless that's busy;
// its 30 s gap is the sim's. Anything else is a finished building's clip
// (B_fcycom, a hub's FED004b), on the buildings' channel, dropped if one
// is still playing there.
void Mission::speak(const std::string &what) {
    static const std::map<std::string, std::array<char, 3>> kLetters = {
        {"001", {'c', 'a', 'b'}}, {"002", {'c', 'a', 'a'}}, {"003", {'b', 'a', 'a'}}, {"004", {'b', 'b', 'a'}},
        {"005", {'b', 'a', 'a'}}, {"006", {'c', 'd', 'd'}}, {"007", {'a', 'b', 'a'}}, {"008", {'a', 'b', 'b'}}};
    if (!_mixer)
        return;
    if (what != "attack" && !kLetters.count(what)) {
        if (!what.empty() && !_mixer->isPlaying(_buildingClipHandle))
            playOnChannel(*_mixer, _buildingClipHandle, loadSound(what));
        return;
    }
    if (clipPlaying() && what != "attack")
        return;
    const char side = this->side();
    const int race = side == 'K' ? 1 : side == 'R' ? 2 : 0;
    std::string clip;
    if (what == "attack") {
        // The colony's danger sting (Media/Music) with it, over the map's
        // music.
        const char *sting = side == 'K' ? "klinColonydan" : side == 'R' ? "RomColonyInDangr" : "fedcoldanger";
        if (auto sound = loadSound(sting)) {
            _mixer->stop(_stingHandle);
            _stingHandle = _mixer->play(std::move(sound), audio::SoundType::kMusic, _musicVolume);
        }
        if (!_mixer->isPlaying(_buildingClipHandle))
            playOnChannel(*_mixer, _buildingClipHandle,
                          loadSound(std::string(side == 'K'   ? "k"
                                                : side == 'R' ? "r"
                                                              : "f") +
                                    "atckvoc"));
        return;
    } else if (auto it = kLetters.find(what); it != kLetters.end()) {
        clip = std::string(race == 1 ? "KLI" : race == 2 ? "ROM" : "FED") + what + it->second[size_t(race)];
    }
    if (clip.empty() || clipPlaying() || _nowMs - _spokenAt[clip] < 600)
        return;
    _spokenAt[clip] = _nowMs;
    playOnChannel(*_mixer, _clipHandle, loadSound(clip));
}

// One of the player's vehicles speaking (docs/engines/newworlds/systems/sound.md#sounds): group 0
// selected, 1 ordered, 2 refusing; in its own voice (one of its type's
// two, picked at random the first time), over no other clip.
void Mission::unitSpeaks(int unit, int group) {
    const Unit *u = _world ? _world->unit(unit) : nullptr;
    if (!_mixer || !u || u->slot != _playerSlot || u->building || clipPlaying())
        return;
    const auto [it, fresh] = _play.unitVoices.try_emplace(unit, 0);
    if (fresh)
        it->second = int(_rng() & 1);
    const std::string clip = unitLine(u->type, group, it->second, int(_rng() & 1));
    if (clip.empty())
        return;
    if (auto sound = loadSound(clip))
        _clipHandle = _mixer->play(std::move(sound), audio::SoundType::kSpeech);
}

// A sound from the game's archives played from a spot on the map, as the
// game's positional sounds (docs/engines/newworlds/systems/sound.md#sounds): its volume (65536 - distance /
// gain) x 127 / 65536 of 127, heard from the camera's spot on the ground,
// panned by how far to the side it lies; none if it would start below 1.
audio::SoundHandle Mission::playAt(const std::string &archive, const std::string &stem, float x, float y, float gain) {
    if (!_mixer)
        return audio::kNoSound;
    float cx = 0;
    float cy = 0;
    _view.cameraTarget(cx, cy);
    const float dx = x - cx;
    const float dy = y - cy;
    const float d = maths::hypot(dx, dy);
    const int volume = std::clamp(int((65536 - d / gain) * 127 / 65536), 0, 127);
    if (volume < 1)
        return audio::kNoSound;
    auto &cache = _archiveSounds[archive + "/" + stem];
    if (!cache) {
        std::vector<uint8_t> data;
        for (const auto &a : _archives)
            if (fs::toLower(fs::toUtf8(a->path().filename())) == archive)
                if (const CatEntry *e = a->find("stnwsfx/" + stem + ".wav"); e && !a->read(*e, data))
                    break;
        auto sound = std::make_shared<audio::Sound>();
        if (data.empty() || audio::decodeSound(data, *sound))
            return audio::kNoSound;
        cache = std::move(sound);
    }
    const float side = d > 0 ? (dx * maths::cos(_view.yaw()) + dy * maths::sin(_view.yaw())) / d : 0;
    return _mixer->play(cache, audio::SoundType::kEffects, volume * 2, int(std::lround(side * audio::kMaxPan)));
}

// The planet's ambient sounds (its record's four, planet_data.h), as
// STNW.exe plays them (0x52d803, in the play screen's per-tick update):
// each tick, one time in a hundred, one of the four slots at random; if
// the planet has a sound there and it isn't still playing, it plays once,
// at full volume, from a random point up to 16000 across and along from
// the camera's target.
void Mission::ambientTick() {
    const PlanetInfo *planet = _view.planet();
    if (!_mixer || !planet || !*planet->soundArchive)
        return;
    if (random::unit(_ambientRng) >= 0.01f)
        return;
    const size_t slot = std::min<size_t>(3, size_t(random::unit(_ambientRng) * 4));
    const char *stem = planet->sounds[slot];
    if (!stem || _mixer->isPlaying(_ambientHandles[slot]))
        return;
    float cx = 0;
    float cy = 0;
    _view.cameraTarget(cx, cy);
    const float x = cx + (random::unit(_ambientRng) - 0.5f) * 32000;
    const float y = cy + (random::unit(_ambientRng) - 0.5f) * 32000;
    _ambientHandles[slot] = playAt(planet->soundArchive, stem, x, y, 1);
}

// An order given to the selection: its first vehicle takes it, or, if it
// can't get there, refuses.
void Mission::orderSpoken(bool moving) {
    const std::vector<int> &chosen = _world->selection();
    if (chosen.empty())
        return;
    const Unit *u = _world->unit(chosen[0]);
    unitSpeaks(chosen[0], moving && u && !u->moving() ? 2 : 1);
}

bool Mission::clipPlaying() const {
    return _mixer && _mixer->isPlaying(_clipHandle);
}

void Mission::playClip(int index) {
    stopClip();
    _clip = index;
    _soundStatus.clear();
    if (_clips.empty())
        return;
    if (!_mixer) {
        _soundStatus = "no audio output";
        return;
    }
    if (auto sound = loadSound(_clips[size_t(_clip)]))
        _clipHandle = _mixer->play(std::move(sound), audio::SoundType::kSpeech);
}

void Mission::stopClip() {
    if (_mixer)
        _mixer->stop(_clipHandle);
    _clipHandle = audio::kNoSound;
}

void Mission::startMusic() {
    const std::string theme = _hasMap ? planetTheme(_view.mapArchive()) : std::string();
    if (_mixer && _musicHandle != audio::kNoSound && _mixer->isPlaying(_musicHandle) && theme == _musicName)
        return; // already playing it
    stopMusic();
    _musicName.clear();
    if (theme.empty()) {
        _soundStatus = "no music known for this map";
        return;
    }
    if (!_mixer) {
        _soundStatus = "no audio output";
        return;
    }
    if (auto sound = loadSound(theme)) {
        _musicName = theme;
        _musicHandle = _mixer->play(std::move(sound), audio::SoundType::kMusic, _musicVolume, 0, true);
    }
}

void Mission::stopMusic() {
    if (_mixer)
        _mixer->stop(_musicHandle);
    _musicHandle = audio::kNoSound;
}

} // namespace reluva::newworlds
