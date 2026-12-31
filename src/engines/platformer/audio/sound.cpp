// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/audio/sound.h"

#include "audio/decode.h"
#include "audio/fm_synth.h"
#include "audio/midi_file.h"
#include "audio/midi_player.h"
#include "audio/tracker.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

namespace reluva::platformer {

namespace {

const char *const kNames[size_t(Sfx::kCount)] = {
    "jump",       "land",        "pogo",      "shoot",  "shot-hit",   "points",  "drop",     "life",
    "key",        "ammo",        "goal",      "door",   "switch",     "die",     "stun",     "ledge",
    "exit",       "menu-move",   "menu-pick", "enter",  "checkpoint", "no-ammo", "teleport", "bump",
    "tick",       "secret",      "break",     "spring", "splash",     "swim",    "hurt",     "health",
    "weapon",     "boost",       "boost-end", "item",   "bomb",       "blast",   "box-hit",  "box-open",
    "device-hit", "device-down", "letter",    "word",   "crush",      "rumble"};

// A stretch of a square wave, its pitch going from `from` to `to` hertz
// (0: silence) over `ms`.
struct Tone {
    int from;
    int to;
    int ms;
};

std::vector<Tone> tones(Sfx sfx) {
    switch (sfx) {
    case Sfx::kJump:
        return {{300, 700, 90}};
    case Sfx::kLand:
        return {{120, 120, 25}, {90, 90, 25}};
    case Sfx::kPogo:
        return {{200, 520, 70}};
    case Sfx::kShoot:
        return {{1200, 300, 120}};
    case Sfx::kShotHit:
        return {{400, 400, 15}, {200, 200, 15}, {350, 350, 15}, {150, 150, 20}};
    case Sfx::kPoints:
        return {{900, 900, 40}, {1200, 1200, 60}};
    case Sfx::kDrop:
        return {{1500, 1500, 30}, {2000, 2000, 40}};
    case Sfx::kLife:
        return {{523, 523, 70}, {659, 659, 70},   {784, 784, 70},   {1047, 1047, 70},
                {784, 784, 70}, {1047, 1047, 70}, {1319, 1319, 140}};
    case Sfx::kKey:
        return {{784, 784, 60}, {1047, 1047, 60}, {1319, 1319, 100}};
    case Sfx::kAmmo:
        return {{600, 600, 40}, {900, 900, 60}};
    case Sfx::kGoal:
        return {{523, 523, 90}, {659, 659, 90}, {784, 784, 90},   {1047, 1047, 90},
                {0, 0, 40},     {784, 784, 90}, {1047, 1047, 90}, {1319, 1319, 250}};
    case Sfx::kDoor:
        return {{220, 180, 80}, {180, 140, 80}, {140, 90, 140}};
    case Sfx::kSwitch:
        return {{1000, 1000, 20}, {500, 500, 30}};
    case Sfx::kDie:
        return {{800, 600, 120}, {700, 400, 120}, {500, 250, 150}, {300, 80, 250}};
    case Sfx::kStun:
        return {{1000, 400, 80}, {300, 300, 40}};
    case Sfx::kLedge:
        return {{300, 300, 20}};
    case Sfx::kExit:
        return {{392, 392, 100}, {523, 523, 100}, {659, 659, 100}, {784, 784, 200}};
    case Sfx::kMenuMove:
        return {{700, 700, 20}};
    case Sfx::kMenuPick:
        return {{900, 900, 30}, {1200, 1200, 40}};
    case Sfx::kEnter:
        return {{400, 900, 150}};
    case Sfx::kCheckpoint:
        return {{659, 659, 60}, {880, 880, 120}};
    case Sfx::kNoAmmo:
        return {{150, 150, 60}};
    case Sfx::kTeleport:
        return {{300, 900, 130}, {600, 1500, 130}, {900, 2000, 140}};
    case Sfx::kBump:
        return {{180, 180, 30}};
    case Sfx::kTick:
        return {{2400, 2400, 6}};
    case Sfx::kSecret:
        return {{587, 587, 80}, {740, 740, 80}, {880, 880, 80}, {1175, 1175, 80}, {0, 0, 30}, {1175, 1480, 160}};
    case Sfx::kBreak:
        return {{260, 260, 20}, {140, 140, 20}, {320, 320, 20}, {110, 110, 30}, {200, 60, 60}};
    case Sfx::kSpring:
        return {{150, 900, 110}, {900, 700, 40}};
    case Sfx::kSplash:
        return {{500, 200, 50}, {350, 150, 70}};
    case Sfx::kSwim:
        return {{250, 400, 60}};
    case Sfx::kHurt:
        return {{300, 120, 90}, {220, 100, 60}};
    case Sfx::kHealth:
        return {{660, 660, 50}, {990, 990, 80}};
    case Sfx::kWeapon:
        return {{400, 400, 30}, {800, 800, 30}, {600, 600, 50}};
    case Sfx::kBoost:
        return {{440, 880, 80}, {660, 1320, 80}, {880, 1760, 120}};
    case Sfx::kBoostEnd:
        return {{880, 440, 120}};
    case Sfx::kItem:
        return {{520, 520, 40}, {780, 780, 60}};
    case Sfx::kBombDown:
        return {{200, 160, 40}, {0, 0, 20}, {900, 900, 20}};
    case Sfx::kBlast:
        return {{160, 40, 260}};
    case Sfx::kBoxHit:
        return {{240, 200, 30}, {0, 0, 10}, {200, 170, 30}};
    case Sfx::kBoxOpen:
        return {{300, 300, 20}, {170, 170, 20}, {600, 900, 60}, {900, 1200, 60}};
    case Sfx::kDeviceHit:
        return {{1400, 1400, 15}, {700, 700, 15}, {1400, 1400, 15}};
    case Sfx::kDeviceDown:
        return {{900, 900, 30}, {0, 0, 10}, {700, 200, 120}, {300, 60, 200}};
    case Sfx::kLetter:
        return {{1047, 1047, 40}, {1568, 1568, 60}};
    case Sfx::kWord:
        return {{784, 784, 80}, {988, 988, 80}, {1175, 1175, 80}, {1568, 1568, 80}, {0, 0, 30}, {1568, 2093, 200}};
    case Sfx::kCrush:
        return {{120, 60, 40}, {0, 0, 10}, {90, 50, 120}};
    case Sfx::kRumble:
        return {{70, 55, 90}, {60, 45, 90}, {55, 40, 160}};
    default:
        return {};
    }
}

} // namespace

const char *sfxName(Sfx sfx) {
    return size_t(sfx) < size_t(Sfx::kCount) ? kNames[size_t(sfx)] : "";
}

std::filesystem::path ownSoundFile(const std::filesystem::path &gameDir, Sfx sfx) {
    for (const char *extension : kSoundExtensions)
        if (const auto file = fs::findFile(gameDir, std::string(kSoundsFolder) + "/" + sfxName(sfx) + extension))
            return *file;
    return {};
}

bool hasOwnSound(const std::filesystem::path &gameDir, Sfx sfx) {
    return !ownSoundFile(gameDir, sfx).empty();
}

std::vector<std::string> soundFileProblems(const std::filesystem::path &gameDir) {
    std::vector<std::string> problems;
    const std::vector<std::string> names(std::begin(kNames), std::end(kNames));
    // A folder's files, sorted, as `folder/name`.
    const auto files = [&gameDir](const char *folder) {
        std::vector<std::filesystem::path> found;
        const auto dir = fs::findDirectory(gameDir, folder);
        std::error_code ec;
        if (dir)
            for (const auto &entry : std::filesystem::directory_iterator(*dir, ec))
                if (entry.is_regular_file(ec) && entry.path().filename().string()[0] != '.')
                    found.push_back(entry.path());
        std::stable_sort(found.begin(), found.end());
        return found;
    };
    for (const std::filesystem::path &file : files(kSoundsFolder)) {
        const std::string shown = std::string(kSoundsFolder) + "/" + file.filename().string();
        if (!hasExtensionOf(file, kSoundExtensions)) {
            problems.push_back(shown + " isn't a sound the engine plays: .wav, .ogg, .flac, .mp3 or .voc");
            continue;
        }
        const std::string stem = text::toLower(file.stem().string());
        const auto named = std::find(names.begin(), names.end(), stem);
        if (named == names.end()) {
            const std::string near = nearestName(stem, names);
            problems.push_back(shown + " isn't named as one of the engine's sounds, so it's never played" +
                               (near.empty() ? std::string() : " (" + near + file.extension().string() + "?)"));
            continue;
        }
        const std::filesystem::path played = ownSoundFile(gameDir, Sfx(named - names.begin()));
        if (!played.empty() && played.filename() != file.filename()) {
            problems.push_back(shown + " is passed over: " + kSoundsFolder + "/" + played.filename().string() +
                               " is the one played");
            continue;
        }
        std::vector<uint8_t> bytes;
        audio::Sound sound;
        if (!readFile(file, bytes))
            problems.push_back(shown + " can't be read, so the engine's own sound is played");
        else if (const Error e = audio::decodeSound(bytes, sound))
            problems.push_back(shown + " can't be played (" + e.message + "), so the engine's own sound is");
    }
    for (const std::filesystem::path &file : files(kMusicFolder)) {
        const std::string shown = std::string(kMusicFolder) + "/" + file.filename().string();
        if (!hasExtensionOf(file, kMusicExtensions)) {
            problems.push_back(shown + " isn't music the engine plays: MIDI (.mid), a tracker module (.mod, .s3m, "
                                       ".xm, .it) or a recording (.ogg, .flac, .mp3, .wav, .voc)");
            continue;
        }
        std::vector<uint8_t> bytes;
        if (!readFile(file, bytes)) {
            problems.push_back(shown + " can't be read");
        } else if (hasExtensionOf(file, kMidiExtensions)) {
            audio::MidiFile midi;
            if (const Error e = audio::readMidi(bytes, midi))
                problems.push_back(shown + " can't be read as MIDI: " + e.message);
        } else if (hasExtensionOf(file, kTrackerExtensions)) {
            audio::TrackerModule module;
            if (const Error e = audio::loadTrackerModule(bytes, module))
                problems.push_back(shown + " can't be read as a tracker module: " + e.message);
        } else {
            audio::Sound sound;
            if (const Error e = audio::decodeSound(bytes, sound))
                problems.push_back(shown + " can't be played: " + e.message);
        }
    }
    return problems;
}

audio::Sound makeBuiltinSound(Sfx sfx, int rate) {
    audio::Sound sound;
    sound.rate = rate;
    sound.channels = 1;
    // Quiet beside the music: a full-scale square wave is very loud.
    constexpr int kAmplitude = 5000;
    double phase = 0;
    for (const Tone &t : tones(sfx)) {
        const int frames = t.ms * rate / 1000;
        for (int i = 0; i < frames; ++i) {
            const double hz = t.from + double(t.to - t.from) * i / (frames > 1 ? frames - 1 : 1);
            if (hz <= 0) {
                sound.samples.push_back(0);
                continue;
            }
            phase += hz / rate;
            phase -= int(phase);
            // A few frames' fade at each end of a tone, so it doesn't click.
            const int edge = std::min(i, frames - 1 - i);
            const int amp = edge < 32 ? kAmplitude * edge / 32 : kAmplitude;
            sound.samples.push_back(int16_t(phase < 0.5 ? amp : -amp));
        }
    }
    return sound;
}

SoundPlayer::SoundPlayer(audio::Mixer *mixer, const std::filesystem::path &gameDir,
                         audio::MidiPlayer::MakeSynth instruments)
    : _mixer(mixer), _dir(gameDir), _instruments(std::move(instruments)) {
    if (!_mixer)
        return;
    for (size_t i = 0; i < size_t(Sfx::kCount); ++i) {
        const Sfx sfx = Sfx(i);
        if (const std::filesystem::path file = ownSoundFile(_dir, sfx); !file.empty()) {
            std::vector<uint8_t> bytes;
            auto own = std::make_shared<audio::Sound>();
            if (readFile(file, bytes) && !audio::decodeSound(bytes, *own)) {
                _sounds[i] = std::move(own);
                continue;
            }
            log::warning("Platformer: %s can't be played, so the engine's own is", file.string().c_str());
        }
        _sounds[i] = std::make_shared<audio::Sound>(makeBuiltinSound(sfx, _mixer->outputRate()));
    }
    // The game and the editor share a mixer: each sets its volumes as it wants them, not as the other left them.
    setSoundVolume(_soundVolume);
    setMusicVolume(_musicVolume);
}

SoundPlayer::~SoundPlayer() {
    if (_mixer && _musicHandle != audio::kNoSound)
        _mixer->stop(_musicHandle);
}

void SoundPlayer::play(Sfx sfx) {
    const size_t i = size_t(sfx);
    if (i >= size_t(Sfx::kCount))
        return;
    ++_played[i];
    if (!_mixer || _soundVolume <= 0)
        return;
    // One of each at a time, as a speaker plays one: a sound again starts it over.
    _mixer->stop(_handles[i]);
    _handles[i] = _mixer->play(_sounds[i], audio::SoundType::kEffects);
}

void SoundPlayer::music(const std::string &file) {
    _wanted = file;
    startMusic();
}

void SoundPlayer::setSoundVolume(int percent) {
    _soundVolume = std::clamp(percent, 0, 100);
    if (_mixer)
        _mixer->setTypeVolume(audio::SoundType::kEffects, audio::kMaxVolume * _soundVolume / 100);
}

void SoundPlayer::setMusicVolume(int percent) {
    _musicVolume = std::clamp(percent, 0, 100);
    if (_mixer)
        _mixer->setTypeVolume(audio::SoundType::kMusic, audio::kMaxVolume * _musicVolume / 100);
    startMusic();
}

void SoundPlayer::startMusic() {
    const std::string wanted = _musicVolume > 0 ? _wanted : std::string();
    if (wanted == _musicFile)
        return;
    if (_mixer && _musicHandle != audio::kNoSound)
        _mixer->stop(_musicHandle);
    _musicHandle = audio::kNoSound;
    _music.reset();
    _musicFile = wanted;
    if (wanted.empty() || !plainFileName(wanted))
        return;
    const auto path = fs::findFile(_dir, std::string(kMusicFolder) + "/" + wanted);
    if (path && hasExtensionOf(*path, kTrackerExtensions)) {
        std::vector<uint8_t> bytes;
        audio::TrackerModule module;
        std::shared_ptr<audio::TrackerStream> stream;
        // Without a mixer, nothing is heard: that it reads is enough.
        if (!readFile(*path, bytes) || audio::loadTrackerModule(bytes, module) ||
            (_mixer && audio::TrackerStream::open(std::move(module), _mixer->outputRate(), 0, true, stream))) {
            log::warning("Platformer: the music %s can't be played", wanted.c_str());
            return;
        }
        if (_mixer)
            _musicHandle = _mixer->play(std::shared_ptr<audio::Stream>(std::move(stream)), audio::SoundType::kMusic);
        return;
    }
    if (path && hasExtensionOf(*path, kSoundExtensions)) {
        const std::shared_ptr<const audio::Sound> sound = tune(*path);
        if (!sound) {
            log::warning("Platformer: the music %s can't be played", wanted.c_str());
            return;
        }
        if (_mixer)
            _musicHandle = _mixer->play(sound, audio::SoundType::kMusic, audio::kMaxVolume, 0, true);
        return;
    }
    std::vector<uint8_t> bytes;
    auto midi = std::make_shared<audio::MidiFile>();
    if (!path || !hasExtensionOf(*path, kMidiExtensions) || !readFile(*path, bytes) || audio::readMidi(bytes, *midi)) {
        log::warning("Platformer: the music %s can't be played", wanted.c_str());
        return;
    }
    if (!_mixer)
        return;
    audio::MidiPlayer::MakeSynth synth = _instruments;
    if (!synth)
        synth = [](int rate) -> std::unique_ptr<audio::MidiSynth> { return std::make_unique<audio::FMSynth>(rate); };
    _music = std::make_shared<audio::MidiPlayer>(midi, std::move(synth));
    _music->setLoop(true);
    _musicHandle = _mixer->playOutput(_music, audio::SoundType::kMusic);
}

std::shared_ptr<const audio::Sound> SoundPlayer::tune(const std::filesystem::path &path) {
    constexpr size_t kTunesKept = 3;
    const std::string key = path.string();
    for (size_t i = 0; i < _tunes.size(); ++i)
        if (_tunes[i].first == key) {
            auto found = _tunes[i];
            _tunes.erase(_tunes.begin() + std::ptrdiff_t(i));
            _tunes.insert(_tunes.begin(), found);
            return found.second;
        }
    std::vector<uint8_t> bytes;
    auto sound = std::make_shared<audio::Sound>();
    if (!readFile(path, bytes) || audio::decodeSound(bytes, *sound))
        return nullptr;
    _tunes.insert(_tunes.begin(), {key, sound});
    if (_tunes.size() > kTunesKept)
        _tunes.pop_back();
    return sound;
}

void SoundPlayer::pauseMusic(bool paused) {
    if (_music)
        _music->setPaused(paused);
    else if (_mixer && _musicHandle != audio::kNoSound)
        _mixer->setPaused(_musicHandle, paused);
}

} // namespace reluva::platformer
