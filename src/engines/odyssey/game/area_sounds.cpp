// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/area_sounds.h"

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/sound.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/kotor/resources.h"

#include "audio/sound.h"
#include "common/fs.h"
#include "common/random.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

namespace reluva::odyssey {

namespace {

// A row's cell of a table the install has; empty if not.
std::string cell(const kotor::Resources &resources, const char *table, int row, const char *column) {
    std::vector<uint8_t> bytes;
    TwoDA t;
    if (row < 0 || resources.read(table, resourceTypeOf("2da"), bytes) || t.parse(bytes) || size_t(row) >= t.rows())
        return {};
    return std::string(t.cell(size_t(row), column));
}

} // namespace

// As the program reads them, at 0x5c6276 to 0x5c63c7.
AreaAudio readAreaAudio(const GFF &git) {
    AreaAudio a;
    if (const GFFStruct *p = git.root().getStruct("AreaProperties")) {
        a.musicDay = int(p->getInt("MusicDay", -1));
        a.ambientDay = int(p->getInt("AmbientSndDay", -1));
        a.ambientDayVolume = int(p->getInt("AmbientSndDayVol", 127));
        a.musicDelay = uint32_t(p->getInt("MusicDelay", 0));
    }
    return a;
}

// The UTS's fields as the program reads them, at 0x5c5396 to 0x5c5f91.
std::vector<PlacedSound> readSounds(const GFF &git, const BlueprintReader &blueprints) {
    std::vector<PlacedSound> out;
    for (const GFFStruct &g : git.root().getList("SoundList")) {
        GFF uts;
        if (!blueprints || !blueprints(g.getString("TemplateResRef"), resourceTypeOf("uts"), uts))
            continue;
        const GFFStruct &u = uts.root();
        PlacedSound s;
        s.tag = u.getString("Tag");
        s.position = {g.getFloat("XPosition"), g.getFloat("YPosition"), g.getFloat("ZPosition")};
        s.active = u.getBool("Active", true);
        s.looping = u.getBool("Looping");
        s.continuous = u.getBool("Continuous");
        s.positional = u.getBool("Positional", true);
        s.random = u.getBool("Random");
        s.randomPosition = u.getBool("RandomPosition");
        s.elevation = u.getFloat("Elevation");
        s.minDistance = u.getFloat("MinDistance", 1);
        s.maxDistance = u.getFloat("MaxDistance", 10);
        s.rangeX = u.getFloat("RandomRangeX");
        s.rangeY = u.getFloat("RandomRangeY");
        s.interval = uint32_t(u.getInt("Interval"));
        s.intervalVariation = uint32_t(u.getInt("IntervalVrtn"));
        s.volume = int(u.getInt("Volume", 127));
        s.volumeVariation = int(u.getInt("VolumeVrtn"));
        for (const GFFStruct &e : u.getList("Sounds"))
            if (std::string name = e.getString("Sound"); !name.empty())
                s.sounds.push_back(std::move(name));
        out.push_back(std::move(s));
    }
    return out;
}

// Evenly, as the program's own fall isn't traced (guessed).
float loudness(const PlacedSound &sound, float distance) {
    if (!sound.positional || distance <= sound.minDistance)
        return 1;
    if (distance >= sound.maxDistance || sound.maxDistance <= sound.minDistance)
        return 0;
    return (sound.maxDistance - distance) / (sound.maxDistance - sound.minDistance);
}

AreaSounds::AreaSounds() = default;

AreaSounds::~AreaSounds() {
    stop();
}

std::shared_ptr<const audio::Sound> AreaSounds::load(const std::string &resref) {
    const std::string name = fs::toLower(resref);
    const auto it = _loaded.find(name);
    if (it != _loaded.end())
        return it->second;
    std::vector<uint8_t> bytes;
    auto sound = std::make_shared<audio::Sound>();
    std::shared_ptr<const audio::Sound> got;
    // Through the containers, else as the program opens a sound's stream,
    // by its path in STREAMSOUNDS (0x5d95e0), where the loops are.
    bool read = !_resources->read(name, resourceTypeOf("wav"), bytes);
    if (!read) {
        if (const std::optional<std::filesystem::path> file =
                _resources->streamFile(kotor::Resources::Stream::kSound, name)) {
            std::ifstream in(*file, std::ios::binary);
            bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            read = !bytes.empty();
        }
    }
    if (read && !decodeGameSound(bytes, *sound))
        got = std::move(sound);
    _loaded[name] = got;
    return got;
}

// Volume 0 to 127 taken as the mixer's 0 to its most (guessed), and the
// pan by how far the sound lies across the view, as a door's.
std::array<int, 2> AreaSounds::heard(const PlacedSound &s, const std::array<float, 3> &at, int volume,
                                     const std::array<float, 3> &eye, const std::array<float, 3> &forward) const {
    const std::array<float, 3> to{at[0] - eye[0], at[1] - eye[1], at[2] + s.elevation - eye[2]};
    const float away = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    const float loud = loudness(s, away) * float(std::clamp(volume, 0, 127)) / 127;
    const float r = std::sqrt(forward[0] * forward[0] + forward[1] * forward[1]);
    const float across = s.positional && away > 0 && r > 0 ? (to[0] * forward[1] - to[1] * forward[0]) / (r * away) : 0;
    return {int(loud * float(audio::kMaxVolume)), int(across * float(audio::kMaxPan))};
}

// The interval, give or take its variation, at random (guessed).
double AreaSounds::gap(const PlacedSound &s) {
    const int spread = int(s.intervalVariation);
    const int vary = spread > 0 ? random::between(_random, -spread, spread) : 0;
    return double(std::max(0, int(s.interval) + vary)) / 1000.0;
}

// One of its sounds, at random or in turn, at its place or at random
// within its range, its volume less up to its variation (guessed).
double AreaSounds::playOne(Placed &p, const std::array<float, 3> &eye, const std::array<float, 3> &forward) {
    const PlacedSound &s = p.sound;
    size_t which = p.turn % s.sounds.size();
    if (s.random)
        which = random::below(_random, uint32_t(s.sounds.size()));
    else
        ++p.turn;
    std::array<float, 3> at = s.position;
    if (s.randomPosition) {
        at[0] += random::between(_random, -s.rangeX, s.rangeX);
        at[1] += random::between(_random, -s.rangeY, s.rangeY);
    }
    int volume = s.volume;
    if (s.volumeVariation > 0)
        volume -= random::between(_random, 0, s.volumeVariation);
    const std::shared_ptr<const audio::Sound> sound = load(s.sounds[which]);
    if (!sound || sound->rate <= 0)
        return 0;
    const std::array<int, 2> h = heard(s, at, volume, eye, forward);
    const audio::SoundHandle handle = _mixer->play(sound, audio::SoundType::kEffects, h[0], h[1]);
    if (handle != audio::kNoSound) {
        _handles.push_back(handle);
        ++_started;
    }
    return double(sound->frames()) / double(sound->rate);
}

// The music loops from the start, MusicDelay not taken (guessed); the
// ambient loop at AmbientSndDayVol, as the day's (guessed: the program's
// hour isn't kept yet).
void AreaSounds::start(audio::Mixer &mixer, const kotor::Resources &resources, const GFF &git,
                       const std::array<float, 3> &eye, const std::array<float, 3> &forward) {
    stop();
    _mixer = &mixer;
    _resources = &resources;
    _time = 0;
    _started = 0;
    _random.seed(0);
    const AreaAudio a = readAreaAudio(git);
    const auto loop = [&](const std::string &name, audio::SoundType type, int volume) {
        if (name.empty())
            return;
        if (const std::shared_ptr<const audio::Sound> sound = load(name)) {
            const audio::SoundHandle h = _mixer->play(sound, type, volume, 0, true);
            if (h != audio::kNoSound) {
                _handles.push_back(h);
                ++_started;
            }
        }
    };
    loop(cell(resources, "ambientmusic", a.musicDay, "resource"), audio::SoundType::kMusic, audio::kMaxVolume);
    loop(cell(resources, "ambientsound", a.ambientDay, "resource"), audio::SoundType::kEffects,
         std::clamp(a.ambientDayVolume, 0, 127) * audio::kMaxVolume / 127);
    const BlueprintReader read = [&resources](const std::string &resref, uint16_t type, GFF &out) {
        std::vector<uint8_t> bytes;
        return !resources.read(resref, type, bytes) && !out.read(bytes);
    };
    for (PlacedSound &s : readSounds(git, read)) {
        if (!s.active || s.sounds.empty())
            continue;
        Placed p;
        p.sound = std::move(s);
        _placed.push_back(std::move(p));
    }
    for (Placed &p : _placed) {
        if (p.sound.looping) {
            const std::shared_ptr<const audio::Sound> sound = load(p.sound.sounds[0]);
            if (!sound)
                continue;
            const std::array<int, 2> h = heard(p.sound, p.sound.position, p.sound.volume, eye, forward);
            p.loop = _mixer->play(sound, audio::SoundType::kEffects, h[0], h[1], true);
            if (p.loop != audio::kNoSound) {
                _handles.push_back(p.loop);
                ++_started;
            }
        } else {
            // The first after a gap too, so that they don't all start at once (guessed).
            p.next = gap(p.sound);
        }
    }
}

void AreaSounds::update(float seconds, const std::array<float, 3> &eye, const std::array<float, 3> &forward) {
    if (!_mixer)
        return;
    _time += seconds;
    for (Placed &p : _placed) {
        if (p.loop != audio::kNoSound) {
            const std::array<int, 2> h = heard(p.sound, p.sound.position, p.sound.volume, eye, forward);
            _mixer->setVolume(p.loop, h[0]);
            _mixer->setPan(p.loop, h[1]);
            continue;
        }
        if (p.sound.looping || p.done || _time < p.next)
            continue;
        const double length = playOne(p, eye, forward);
        // The interval from the end of the one before (guessed: a broken
        // door's half-second spark, every half second, would else overlap).
        if (p.sound.continuous)
            p.next = _time + length + std::max(0.05, gap(p.sound));
        else
            p.done = true;
    }
    _handles.erase(
        std::remove_if(_handles.begin(), _handles.end(), [&](audio::SoundHandle h) { return !_mixer->isPlaying(h); }),
        _handles.end());
}

void AreaSounds::stop() {
    if (_mixer)
        for (const audio::SoundHandle h : _handles)
            _mixer->stop(h);
    _handles.clear();
    _placed.clear();
}

size_t AreaSounds::playing() const {
    return _handles.size();
}

} // namespace reluva::odyssey
