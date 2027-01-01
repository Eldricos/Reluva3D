// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/audio/sounds.h"

#include "audio/decode.h"
#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/game/world.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <iterator>
#include <string_view>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kRate = 22050;
constexpr int kLoudness = 5000; // of 32767: a square wave is loud for its height

struct Note {
    int hz; // kRest for silence, kNoise for a hiss
    int ms;
};
constexpr int kRest = 0;
constexpr int kNoise = -1;

std::shared_ptr<const audio::Sound> made(std::initializer_list<Note> notes) {
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = kRate;
    sound->channels = 1;
    uint32_t noise = 1;
    for (const Note &n : notes)
        for (int i = 0; i < n.ms * kRate / 1000; ++i) {
            bool high = i * 2 * n.hz / kRate % 2 == 0;
            if (n.hz == kNoise) {
                if (i % 4 == 0) // a lower hiss than a new level each sample
                    noise = noise >> 1 ^ (noise & 1 ? 0xb400u : 0u);
                high = (noise & 1) != 0;
            }
            sound->samples.push_back(n.hz == kRest ? int16_t(0) : int16_t(high ? kLoudness : -kLoudness));
        }
    return sound;
}

// What the files of a game's own sounds are called, in Effect's order.
constexpr const char *kNames[] = {"died", "won",     "blast", "exit",  "teleport", "splash", "burn", "fuse",  "door",
                                  "snap", "gates",   "light", "thief", "treasure", "goal",   "pipe", "lever", "gem",
                                  "key",  "crumble", "spit",  "dart",  "dig",      "push",   "tick", "rewind"};
constexpr std::string_view kEndings[] = {".wav", ".ogg", ".flac", ".mp3", ".voc", ".aif", ".aiff"};
constexpr std::uintmax_t kLargestFile = std::uintmax_t(4) << 20;
constexpr size_t kMostFrames = size_t(10) * 48000; // ten seconds at the usual rates

Error loadSound(const std::filesystem::path &file, std::shared_ptr<const audio::Sound> &out) {
    std::vector<uint8_t> data;
    if (Error err = readGameFile(file, kLargestFile, data))
        return err;
    auto sound = std::make_shared<audio::Sound>();
    if (Error err = audio::decodeSound(data, *sound, kMostFrames))
        return err;
    if (sound->samples.empty() || sound->rate <= 0 || sound->channels > 2)
        return Error::fail("there's no sound in it, or it has more than two channels");
    out = std::move(sound);
    return Error::success();
}

// The files in the game's folder of sounds, in order. However many there are:
// one that was passed over would be written over, or not heard.
std::vector<std::filesystem::path> soundFiles(const std::filesystem::path &folder) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (std::filesystem::directory_iterator at(folder, ec), end; !ec && at != end; at.increment(ec))
        if (endsIn(fs::toUtf8(at->path().filename()), kEndings))
            files.push_back(at->path());
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) {
        return fs::windowsNameLess(fs::toUtf8(a.filename()), fs::toUtf8(b.filename()));
    });
    return files;
}

// Which of kNames a file is for, by its own; their number for none.
size_t soundOf(const std::filesystem::path &file) {
    const auto *const at = std::find(std::begin(kNames), std::end(kNames), fs::toLower(fs::toUtf8(file.stem())));
    return size_t(at - std::begin(kNames));
}

} // namespace

Sounds::Sounds(audio::Mixer &mixer, std::filesystem::path folder) : _mixer(mixer), _folder(std::move(folder)) {
    reload();
}

const Sounds::Effects &Sounds::engineEffects() {
    static const Effects kEffects = [] {
        Effects effects;
        const auto set = [&effects](Effect e, std::initializer_list<Note> notes) { effects[size_t(e)] = made(notes); };
        set(Effect::kDied, {{440, 60}, {392, 60}, {330, 60}, {262, 80}, {196, 100}, {131, 200}});
        set(Effect::kWon, {{523, 90}, {659, 90}, {784, 90}, {1047, 160}, {784, 80}, {1047, 260}});
        set(Effect::kExit, {{988, 60}, {1319, 60}, {1568, 60}, {1976, 120}});
        set(Effect::kSplash, {{kNoise, 90}, {180, 20}, {140, 20}, {110, 30}});
        set(Effect::kBurn, {{kNoise, 50}, {kRest, 15}, {kNoise, 30}, {kRest, 15}, {kNoise, 60}});
        set(Effect::kDoor, {{196, 40}, {kRest, 20}, {262, 40}, {330, 60}});
        set(Effect::kSnap, {{1400, 8}, {kNoise, 12}, {220, 20}, {kRest, 20}, {165, 30}});
        set(Effect::kGates, {{110, 30}, {98, 30}, {110, 30}, {82, 60}});
        set(Effect::kPlaced, {{392, 40}, {523, 40}, {784, 90}});
        set(Effect::kRobbed, {{740, 40}, {622, 40}, {494, 40}, {370, 90}});
        set(Effect::kPipe, {{1200, 12}, {kNoise, 30}, {900, 12}, {kNoise, 140}});
        set(Effect::kLever, {{220, 20}, {kRest, 15}, {294, 25}, {1100, 8}});
        set(Effect::kGem, {{1319, 40}, {1760, 70}});
        set(Effect::kTreasure, {{988, 40}, {1319, 40}, {1661, 40}, {1976, 90}});
        set(Effect::kLight, {{kNoise, 60}, {220, 40}, {330, 40}, {440, 40}, {660, 120}});
        set(Effect::kKey, {{880, 40}, {1109, 40}, {1319, 60}});
        set(Effect::kSpit, {{kNoise, 40}, {600, 15}, {400, 15}});
        set(Effect::kDart, {{1760, 8}, {1245, 8}, {kNoise, 25}});
        set(Effect::kDig, {{kNoise, 18}, {kRest, 12}, {kNoise, 25}});
        set(Effect::kPush, {{70, 25}, {60, 25}});
        set(Effect::kTeleport, {{330, 20}, {494, 20}, {740, 20}, {1109, 20}, {1661, 40}});
        set(Effect::kCrumble, {{kNoise, 30}, {90, 20}, {kNoise, 30}, {65, 40}});
        set(Effect::kFuse, {{1800, 10}, {kNoise, 120}});
        set(Effect::kBlast, {{60, 20}, {kNoise, 180}, {50, 30}, {kNoise, 90}, {40, 60}});
        set(Effect::kTick, {{660, 12}});
        set(Effect::kRewind, {{784, 12}, {587, 12}, {440, 12}, {330, 16}});
        return effects;
    }();
    return kEffects;
}

Sounds::Effects Sounds::ownEffects(const std::filesystem::path &folder, std::vector<std::string> *problems) {
    static_assert(std::size(kNames) == size_t(Effect::kCount));
    Effects own;
    const auto wrong = [problems](const std::string &file, const std::string &why) {
        if (problems)
            problems->push_back(std::string(kSoundsFolder) + "/" + file + ": " + why);
    };
    for (const std::filesystem::path &file : soundFiles(pathOf(folder, kSoundsFolder))) {
        const std::string name = fs::toUtf8(file.filename());
        const size_t at = soundOf(file);
        if (at == own.size()) {
            wrong(name, "no sound of the game has that name");
            continue;
        }
        std::shared_ptr<const audio::Sound> &sound = own[at];
        if (sound)
            wrong(name, "there's another file for the same sound");
        else if (Error err = loadSound(file, sound))
            wrong(name, err.message);
    }
    if (problems)
        for (const std::string &name : filesIn(pathOf(folder, kSoundsFolder), kEndings))
            if (name.find('/') != std::string::npos && soundOf(fs::fromUtf8(name)) != own.size())
                wrong(name, "it's heard only from the folder itself, not from one in it");
    return own;
}

void Sounds::reload() {
    _effects = ownEffects(_folder, nullptr);
    for (size_t i = 0; i < _effects.size(); ++i)
        if (!_effects[i])
            _effects[i] = engineEffects()[i];
}

Error Sounds::writeOwn(const std::filesystem::path &folder, int &written) {
    written = 0;
    const std::filesystem::path sounds = pathOf(folder, kSoundsFolder);
    std::error_code ec;
    std::filesystem::create_directories(sounds, ec);
    std::array<bool, std::size(kNames) + 1> there{};
    for (const std::filesystem::path &file : soundFiles(sounds))
        there[soundOf(file)] = true;
    for (size_t i = 0; i < std::size(kNames); ++i) {
        if (there[i])
            continue;
        const std::string name = std::string(kNames[i]) + ".wav";
        if (!writeFile(sounds / name, audio::encodePcmWav(*engineEffects()[i])))
            return Error::fail(std::string(kSoundsFolder) + "/" + name + " can't be written");
        ++written;
    }
    return Error::success();
}

bool Sounds::isOwn(std::string_view file) {
    const std::filesystem::path path = fs::fromUtf8(file);
    return endsIn(file, kEndings) && fs::toLower(fs::toUtf8(path.parent_path())) == kSoundsFolder &&
           soundOf(path) != std::size(kNames);
}

std::vector<std::string> Sounds::problems(const std::filesystem::path &folder) {
    std::vector<std::string> found;
    ownEffects(folder, &found);
    return found;
}

void Sounds::play(Effect effect) {
    // One voice, as the speaker had: a new sound cuts the last one short.
    _mixer.stop(_playing);
    _playing = _mixer.play(_effects[size_t(effect)], audio::SoundType::kEffects);
}

void Sounds::tick() {
    play(Effect::kTick);
}

void Sounds::rewind() {
    play(Effect::kRewind);
}

void Sounds::play(uint32_t happened) {
    constexpr std::pair<uint32_t, Effect> kFor[] = {
        {happening::kDied, Effect::kDied},         {happening::kWon, Effect::kWon},
        {happening::kBlast, Effect::kBlast},       {happening::kExitOpened, Effect::kExit},
        {happening::kTeleport, Effect::kTeleport}, {happening::kSplash, Effect::kSplash},
        {happening::kBurn, Effect::kBurn},         {happening::kFuse, Effect::kFuse},
        {happening::kDoor, Effect::kDoor},         {happening::kSnap, Effect::kSnap},
        {happening::kGates, Effect::kGates},       {happening::kLight, Effect::kLight},
        {happening::kTreasure, Effect::kTreasure}, {happening::kPlaced, Effect::kPlaced},
        {happening::kPipe, Effect::kPipe},         {happening::kLever, Effect::kLever},
        {happening::kSprungBack, Effect::kSnap},   {happening::kRobbed, Effect::kRobbed},
        {happening::kGem, Effect::kGem},           {happening::kKey, Effect::kKey},
        {happening::kCrumble, Effect::kCrumble},   {happening::kSpit, Effect::kSpit},
        {happening::kDart, Effect::kDart},         {happening::kDig, Effect::kDig},
        {happening::kPush, Effect::kPush},
    };
    for (const auto &[bit, effect] : kFor)
        if (happened & bit)
            return play(effect);
}

} // namespace reluva::tilepuzzle
