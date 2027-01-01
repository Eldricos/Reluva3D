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

// The speaker's sounds, as steps of 140 ticks a second, and each one's priority: 3 for what ends or turns the game (a
// life lost or won, a level left, a secret or a word found), 2 for what the player should hear happen, 1 for the
// ordinary, 0 for what comes again and again.
struct Beep {
    int priority;
    std::vector<audio::SpeakerStep> steps;
};

Beep beep(Sfx sfx) {
    switch (sfx) {
    case Sfx::kJump: // up
        return {1, {{200, 800, 9}}};
    case Sfx::kLand: // a low blip
        return {0, {{90, 90, 2}, {70, 70, 2}}};
    case Sfx::kPogo: // up, and a spring's wobble
        return {1, {{250, 1000, 7}, {0, 0, 1}, {700, 1000, 3}}};
    case Sfx::kShoot: // a zap, high to low
        return {1, {{1800, 400, 10}}};
    case Sfx::kShotHit:
        return {1, {{300, 300, 1}, {150, 150, 1}, {250, 250, 1}, {100, 100, 2}}};
    case Sfx::kPoints: // a quick arpeggio up
        return {1, {{1047, 1047, 2}, {1319, 1319, 2}, {1568, 1568, 2}, {2093, 2093, 3}}};
    case Sfx::kDrop:
        return {1, {{1760, 1760, 2}, {2637, 2637, 3}}};
    case Sfx::kLife: // the arpeggio twice, and held
        return {3,
                {{523, 523, 4},
                 {659, 659, 4},
                 {784, 784, 4},
                 {1047, 1047, 4},
                 {523, 523, 4},
                 {659, 659, 4},
                 {784, 784, 4},
                 {1047, 1047, 4},
                 {1568, 1568, 14}}};
    case Sfx::kKey:
        return {2, {{1175, 1175, 4}, {1568, 1568, 4}, {2349, 2349, 8}}};
    case Sfx::kAmmo:
        return {1, {{600, 900, 4}, {900, 900, 3}}};
    case Sfx::kGoal: // a fanfare
        return {3,
                {{392, 392, 8}, {523, 523, 8}, {659, 659, 8}, {784, 784, 8}, {0, 0, 3}, {659, 659, 6}, {784, 784, 20}}};
    case Sfx::kDoor: // a creak down
        return {2, {{160, 120, 8}, {0, 0, 2}, {140, 90, 12}}};
    case Sfx::kSwitch: // a click
        return {2, {{1500, 1500, 2}, {0, 0, 1}, {750, 750, 3}}};
    case Sfx::kDie: // falling, in pieces
        return {3, {{900, 700, 10}, {0, 0, 2}, {700, 500, 10}, {0, 0, 2}, {500, 300, 12}, {0, 0, 2}, {300, 60, 30}}};
    case Sfx::kStun:
        return {2, {{1400, 300, 8}, {250, 250, 4}}};
    case Sfx::kLedge:
        return {0, {{350, 350, 2}}};
    case Sfx::kExit:
        return {3, {{523, 523, 6}, {784, 784, 6}, {1047, 1047, 6}, {1568, 1568, 14}}};
    case Sfx::kMenuMove:
        return {0, {{880, 880, 2}}};
    case Sfx::kMenuPick:
        return {1, {{1047, 1047, 3}, {1568, 1568, 4}}};
    case Sfx::kEnter:
        return {3, {{300, 1200, 18}}};
    case Sfx::kCheckpoint:
        return {2, {{880, 880, 5}, {0, 0, 1}, {1175, 1175, 10}}};
    case Sfx::kNoAmmo:
        return {1, {{120, 120, 6}}};
    case Sfx::kTeleport: // three sweeps up, each higher
        return {3, {{400, 1600, 8}, {600, 2000, 8}, {800, 2400, 10}}};
    case Sfx::kBump:
        return {1, {{140, 140, 3}}};
    case Sfx::kTick:
        return {0, {{3000, 3000, 1}}};
    case Sfx::kSecret:
        return {3, {{659, 659, 5}, {831, 831, 5}, {988, 988, 5}, {1319, 1319, 5}, {0, 0, 2}, {1319, 1760, 16}}};
    case Sfx::kBreak: // the speaker has no noise: tones jumping about for it
        return {2,
                {{330, 330, 1}, {120, 120, 1}, {420, 420, 1}, {90, 90, 1}, {260, 260, 1}, {70, 70, 2}, {200, 50, 6}}};
    case Sfx::kSpring:
        return {2, {{120, 1100, 12}, {1100, 800, 4}}};
    case Sfx::kSplash:
        return {2, {{700, 200, 5}, {0, 0, 1}, {500, 150, 7}}};
    case Sfx::kSwim:
        return {0, {{300, 500, 5}}};
    case Sfx::kHurt:
        return {2, {{400, 150, 8}, {0, 0, 1}, {250, 100, 6}}};
    case Sfx::kHealth:
        return {2, {{784, 784, 4}, {1175, 1175, 8}}};
    case Sfx::kWeapon:
        return {2, {{500, 500, 3}, {1000, 1000, 3}, {750, 750, 5}}};
    case Sfx::kBoost:
        return {3, {{440, 1760, 8}, {660, 2200, 8}, {880, 2640, 10}}};
    case Sfx::kBoostEnd:
        return {2, {{1320, 440, 14}}};
    case Sfx::kItem:
        return {2, {{698, 698, 4}, {1047, 1047, 6}}};
    case Sfx::kBombDown: // a thud, and the fuse lit
        return {1, {{220, 160, 4}, {0, 0, 2}, {1200, 1200, 2}}};
    case Sfx::kBlast: // down low, chopped
        return {2, {{200, 60, 12}, {0, 0, 1}, {150, 40, 12}, {0, 0, 1}, {100, 30, 14}}};
    case Sfx::kBoxHit:
        return {1, {{260, 220, 3}, {0, 0, 1}, {220, 180, 3}}};
    case Sfx::kBoxOpen:
        return {2, {{300, 300, 2}, {170, 170, 2}, {700, 1100, 6}, {1100, 1500, 6}}};
    case Sfx::kDeviceHit:
        return {1, {{1800, 1800, 1}, {900, 900, 1}, {1800, 1800, 1}, {900, 900, 1}}};
    case Sfx::kDeviceDown:
        return {2, {{1200, 1200, 3}, {0, 0, 1}, {900, 250, 12}, {300, 50, 20}}};
    case Sfx::kLetter:
        return {2, {{1319, 1319, 3}, {1976, 1976, 5}}};
    case Sfx::kWord:
        return {3, {{988, 988, 6}, {1245, 1245, 6}, {1480, 1480, 6}, {1976, 1976, 6}, {0, 0, 2}, {1976, 2637, 20}}};
    case Sfx::kCrush:
        return {2, {{100, 50, 5}, {0, 0, 1}, {80, 40, 12}}};
    case Sfx::kRumble:
        return {1, {{60, 45, 12}, {0, 0, 1}, {55, 40, 12}, {0, 0, 1}, {50, 35, 20}}};
    default:
        return {0, {}};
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

std::vector<audio::SpeakerStep> builtinSpeakerSteps(Sfx sfx) {
    return beep(sfx).steps;
}

int speakerPriority(Sfx sfx) {
    return beep(sfx).priority;
}

std::array<std::vector<audio::SpeakerStep>, size_t(Sfx::kCount)> readSpeakerFile(const std::filesystem::path &gameDir,
                                                                                 std::vector<std::string> *problems) {
    std::array<std::vector<audio::SpeakerStep>, size_t(Sfx::kCount)> own;
    const auto say = [&](std::string problem) {
        if (problems)
            problems->push_back(std::string(kSpeakerFile) + ": " + std::move(problem));
    };
    const auto file = fs::findFile(gameDir, kSpeakerFile);
    std::string text;
    if (!file)
        return own;
    if (!readText(*file, text, 1u << 20)) {
        say("it can't be read, so the engine's own speaker sounds are played");
        return own;
    }
    // A byte-order mark, as Windows' editors may start UTF-8 with, isn't part of the first sound's name.
    if (text.starts_with("\xEF\xBB\xBF"))
        text.erase(0, 3);
    const std::vector<std::string> names(std::begin(kNames), std::end(kNames));
    std::array<int, size_t(Sfx::kCount)> givenOn{};
    int line = 0;
    size_t at = 0;
    while (at <= text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string_view raw(text.data() + at, end - at);
        at = end + 1;
        ++line;
        if (!raw.empty() && raw.back() == '\r')
            raw.remove_suffix(1);
        const std::string trimmed = text::trim(raw);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;
        const std::string where = text::format("line %d: ", line);
        std::string key;
        std::string value;
        if (!keyValue(trimmed, key, value)) {
            say(where + "it isn't <sound>=<steps>, so it's passed over");
            continue;
        }
        key = text::toLower(key);
        const auto named = std::find(names.begin(), names.end(), key);
        if (named == names.end()) {
            const std::string near = nearestName(key, names);
            say(where + key + " isn't one of the engine's sounds, so it's never played" +
                (near.empty() ? std::string() : " (" + near + "?)"));
            continue;
        }
        const size_t i = size_t(named - names.begin());
        if (givenOn[i]) {
            say(where + key + text::format(" is given already, on line %d, so this is passed over", givenOn[i]));
            continue;
        }
        std::vector<audio::SpeakerStep> steps;
        if (const Error e = audio::parseSpeakerSteps(value, steps)) {
            say(where + key + " can't be played (" + e.message + "), so the engine's own is");
            continue;
        }
        givenOn[i] = line;
        own[i] = std::move(steps);
    }
    return own;
}

std::vector<std::string> speakerFileProblems(const std::filesystem::path &gameDir) {
    std::vector<std::string> problems;
    readSpeakerFile(gameDir, &problems);
    return problems;
}

audio::Sound makeSpeakerSound(const std::vector<audio::SpeakerStep> &steps, int rate) {
    audio::SpeakerVoicing voicing;
    voicing.tickRate = kSpeakerTicks;
    // As loud as the engine's sound card sounds, which are square waves of the same height.
    voicing.amplitude = 5000;
    // Takes the edge off the speaker's hard square wave, and some of what it aliases into (at rates over 12000 Hz).
    voicing.lowPassHz = 6000;
    return audio::renderSpeaker(steps, rate, voicing);
}

SoundPlayer::SoundPlayer(audio::Mixer *mixer, const std::filesystem::path &gameDir,
                         audio::MidiPlayer::MakeSynth instruments)
    : _mixer(mixer), _dir(gameDir), _instruments(std::move(instruments)), _voice(mixer) {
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
    if (_speaker) {
        if (_voice.play(_beeps[i], speakerPriority(sfx)))
            _speaking = sfx;
        return;
    }
    // One of each at a time, as a speaker plays one: a sound again starts it over.
    _mixer->stop(_handles[i]);
    _handles[i] = _mixer->play(_sounds[i], audio::SoundType::kEffects);
}

void SoundPlayer::setSpeaker(bool on, bool reread) {
    if (on == _speaker && !(on && reread))
        return;
    _speaker = on;
    _voice.stop();
    if (!on)
        return;
    for (const audio::SoundHandle handle : _handles)
        if (_mixer)
            _mixer->stop(handle);
    const auto own = readSpeakerFile(_dir);
    for (size_t i = 0; i < size_t(Sfx::kCount); ++i) {
        _ownBeeps[i] = !own[i].empty();
        if (_mixer)
            _beeps[i] = std::make_shared<audio::Sound>(
                makeSpeakerSound(_ownBeeps[i] ? own[i] : builtinSpeakerSteps(Sfx(i)), _mixer->outputRate()));
    }
}

std::optional<Sfx> SoundPlayer::speaking() const {
    return _speaker && _voice.sounding() ? std::optional<Sfx>(_speaking) : std::nullopt;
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
