// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/sounds.h"

#include "audio/decode.h"
#include "engines/gamepp/commands/settings.h"
#include "engines/gamepp/commands/values.h"
#include "engines/gamepp/formats/script_libraries.h"

#include <algorithm>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kSoundEffect = 0x307;
constexpr uint32_t kVoice = 0x308;
constexpr uint32_t kEnvironment = 0x38f;

constexpr const char *kEffectsFolder = "Sound Effects/";
constexpr const char *kSpeechFolder = "Voice Lines/";

constexpr float kSilent = 0.02f;       // not worth playing (0x7d2ce4)
constexpr uint32_t kSilentFrames = 32; // what one that isn't played counts as
constexpr uint32_t kNobody = 0xffffffff;

// Frames a sound lasts, as the program counts them from a file's header (0x67e51e).
uint32_t framesOf(const audio::Sound &sound) {
    const auto aFrame = size_t(sound.rate / ScriptMachine::kFramesASecond);
    return aFrame ? uint32_t((sound.samples.size() + aFrame - 1) / aFrame) : 0;
}

} // namespace

SoundCommands::SoundCommands(ScriptMachine &machine, const GameFiles &files, const SettingsCommands &settings)
    : _machine(machine), _files(files), _settings(settings), _subtitles(files.subtitles()) {
    addDirect();
    addEnvironment();
    addSpeech();
}

uint64_t SoundCommands::frame() const {
    return _machine.allSteps() / uint64_t(ScriptMachine::kStepsAFrame);
}

// A line gives one by its place in the script's names.
std::string SoundCommands::fileAt(const ScriptCall &call, size_t word) const {
    const std::vector<Script::Name> &names = call.frame.routine->owner->script().names;
    const size_t which = word < call.words.size() ? call.words[word] : names.size();
    return which < names.size() ? names[which].name : std::string();
}

std::shared_ptr<const audio::Sound> SoundCommands::effect(const std::string &file) {
    const auto [it, added] = _effects.try_emplace(file);
    if (added)
        it->second = _files.sound(_files.main(), kEffectsFolder + file);
    return it->second;
}

SoundCommands::Played SoundCommands::play(Kind kind, const std::string &file, bool loops, float volume, float pan) {
    const bool speech = kind == Kind::kSpeech;
    Played out;
    out.sound = speech ? _files.sound(_files.speech(), kSpeechFolder + file) : effect(file);
    volume *= _settings.volume(speech ? SettingsCommands::kSpeechVolume : SettingsCommands::kEffectsVolume);
    if (out.sound && _mixer && volume > kSilent)
        out.handle = _mixer->play(out.sound, speech ? audio::SoundType::kSpeech : audio::SoundType::kEffects,
                                  int(std::min(volume, 1.0f) * audio::kMaxVolume),
                                  int(std::clamp(pan, -1.0f, 1.0f) * audio::kMaxPan), loops);
    return out;
}

void SoundCommands::stopEffect(const std::string &file) {
    const auto [from, to] = _playing.equal_range(file);
    if (_mixer)
        for (auto it = from; it != to; ++it)
            _mixer->stop(it->second);
    _playing.erase(from, to);
}

void SoundCommands::addDirect() {
    enum : uint32_t { kPlay = 0, kPlayComplex = 1, kPlayAt = 2, kStop = 5, kSetFadeDistance = 0x14, kPlayOfSet = 0xa };
    const auto fileOf = [this](ScriptCall &c) {
        const ScriptResource *r = _machine.templates().resource(c.bits(0));
        return r ? r->file : std::string();
    };
    const auto start = [this](const std::string &file, bool loops, float volume, float pan) {
        if (_mixer)
            std::erase_if(_playing, [this](const auto &p) { return !_mixer->isPlaying(p.second); });
        if (const Played p = play(Kind::kEffects, file, loops, volume, pan); p.handle != audio::kNoSound)
            _playing.emplace(file, p.handle);
    };
    _machine.setCommand(kSoundEffect, kPlay, [=](ScriptCall &c) { start(fileOf(c), false, 1, 0); });
    // Its speed, volume and pan are in hundredths; every script gives a speed of 100.
    _machine.setCommand(kSoundEffect, kPlayComplex, [=](ScriptCall &c) {
        constexpr float kHundredth = 0.01f;
        start(fileOf(c), c.bits(kPart) != 0, c.number(3 * kPart) * kHundredth, c.number(4 * kPart) * kHundredth);
    });
    _machine.setCommand(kSoundEffect, kStop, [this, fileOf](ScriptCall &c) { stopEffect(fileOf(c)); });
    _machine.setCommand(kSoundEffect, kSetFadeDistance, [this](ScriptCall &c) { _fadeDistance = c.number(0); });
    _machine.setCommand(kSoundEffect, kPlayAt, [=, this](ScriptCall &c) {
        if (const float volume = SoundEnvironment::loudnessAt(vectorOf(c.at(kPart)), _fadeDistance); volume > 0)
            start(fileOf(c), false, volume, 0);
    });
    _machine.setCommand(kVoice, kPlayOfSet, [this](ScriptCall &c) { play(Kind::kSpeech, fileAt(c, 0), false, 1, 0); });
}

void SoundCommands::addEnvironment() {
    enum : uint32_t {
        kInitEffects = 0xa,
        kInitSpeech = 0xb,
        kAddEffect = 0x14,
        kAddSpeech = 0x15,
        kSetCamera = 0x19,
        kSetCameraYaw = 0x1a,
        kProcessEffects = 0x1e,
        kProcessSpeech = 0x1f,
        kPlayEffect = 0x23,
        kPlaySpeech = 0x24,
        kPlaySpeechDelayed = 0x25,
    };
    // A file takes one word of a line, not a part's three.
    constexpr size_t kFile = 2 * kPart;
    constexpr size_t kAfterFile = kFile + 1;
    _machine.setCommand(kEnvironment, kInitEffects, [this](ScriptCall &) { _environment.clear(Kind::kEffects); });
    _machine.setCommand(kEnvironment, kInitSpeech, [this](ScriptCall &) { _environment.clear(Kind::kSpeech); });
    for (const auto &[command, kind] : {std::pair(kAddEffect, Kind::kEffects), std::pair(kAddSpeech, Kind::kSpeech)})
        _machine.setCommand(kEnvironment, command, [this, kind = kind](ScriptCall &c) {
            SoundEnvironment::Sound s;
            s.situation = c.integer(0);
            s.whose = c.integer(kPart);
            s.file = fileAt(c, kFile);
            s.priority = c.integer(kAfterFile);
            s.volume = c.number(kAfterFile + kPart);
            if (kind == Kind::kEffects) {
                s.near = c.number(kAfterFile + 2 * kPart);
                s.far = c.number(kAfterFile + 3 * kPart);
            }
            _environment.add(kind, s);
        });
    // The program sorts what's been added with these; here it always is.
    for (const uint32_t command : {kProcessEffects, kProcessSpeech})
        _machine.setCommand(kEnvironment, command, [](ScriptCall &) {});
    _machine.setCommand(kEnvironment, kSetCamera, [this](ScriptCall &c) { _environment.setCamera(vectorOf(c.at(0))); });
    _machine.setCommand(kEnvironment, kSetCameraYaw,
                        [this](ScriptCall &c) { _environment.setCameraYaw(c.integer(0)); });
    for (const uint32_t command : {kPlayEffect, kPlaySpeech, kPlaySpeechDelayed})
        _machine.setCommand(kEnvironment, command, [this, command](ScriptCall &c) {
            if (!c.bits(2 * kPart))
                return;
            const bool effect = command == kPlayEffect;
            _environment.play(effect ? Kind::kEffects : Kind::kSpeech, c.integer(0), c.integer(kPart),
                              effect ? vectorOf(c.at(3 * kPart)) : Model::Vec3{},
                              command == kPlaySpeechDelayed ? c.bits(3 * kPart) : 0, _machine.ownGenerator());
        });
}

void SoundCommands::addSpeech() {
    enum : uint32_t {
        kOutputEffects = 0x28,
        kOutputSpeech = 0x29,
        kGetSubtitle = 0x32,
        kGetWhose = 0x34,
        kGetSituation = 0x37,
        kStop = 0x3c,
        kStopAndClear = 0x3e,
    };
    _machine.setCommand(kEnvironment, kOutputEffects, [this](ScriptCall &) {
        for (const SoundEnvironment::Playing &p : _environment.effects())
            play(Kind::kEffects, p.file, false, p.volume, p.pan);
    });
    _machine.setCommand(kEnvironment, kOutputSpeech, [this](ScriptCall &) {
        _environment.speak(frame(), [this](const SoundEnvironment::Playing &p) -> uint32_t {
            const Played played = play(Kind::kSpeech, p.file, false, p.volume, p.pan);
            _speech = played.handle;
            if (!played.sound)
                return 0;
            const float volume = p.volume * _settings.volume(SettingsCommands::kSpeechVolume);
            return volume > kSilent ? framesOf(*played.sound) : kSilentFrames;
        });
    });
    _machine.setCommand(kEnvironment, kGetSubtitle, [this](ScriptCall &c) { _machine.setString(c.at(0), subtitle()); });
    for (const uint32_t command : {kGetWhose, kGetSituation})
        _machine.setCommand(kEnvironment, command, [this, command](ScriptCall &c) {
            const SoundEnvironment::Playing *p = _environment.speaking();
            *c.at(0) = !p ? kNobody : uint32_t(command == kGetWhose ? p->whose : p->situation);
        });
    for (const uint32_t command : {kStop, kStopAndClear})
        _machine.setCommand(kEnvironment, command, [this, command](ScriptCall &) {
            if (_mixer)
                _mixer->stop(_speech);
            _environment.stopSpeech(command == kStopAndClear);
        });
}

std::string SoundCommands::subtitle() const {
    const SoundEnvironment::Playing *p = _environment.speaking();
    if (!p)
        return {};
    const auto it = _subtitles.find(subtitleName(p->file));
    return it != _subtitles.end() ? it->second : std::string();
}

} // namespace reluva::gamepp
