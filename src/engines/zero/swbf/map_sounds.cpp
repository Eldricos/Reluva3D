// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/map_sounds.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/maths.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <sstream>

namespace reluva::zero::swbf {

namespace {

constexpr size_t kPlanetName = 3;    // "nab" of "nab1"
constexpr size_t kMapName = 4;       // without "_h" and the like
constexpr size_t kStreamsAtOnce = 2; // how often each mission opens its map's stream
// What the ambience classes have when neither they nor the thing says (0x56e200).
constexpr float kMinimum = 1;
constexpr float kMaximum = 10;

// A thing's own property, else its class's.
std::string propertyOf(const WorldObject &object, const ObjectClass &type, std::string_view name) {
    ObjectClass own;
    own.properties = object.properties;
    const std::string value = own.value(name);
    return value.empty() ? type.value(name) : value;
}

float numberOr(const std::string &text, float other) {
    return text.empty() ? other : std::strtof(text.c_str(), nullptr);
}

std::string soundFile(const std::string &map) {
    return "sound/" + fs::toLower(map.substr(0, kPlanetName)) + ".lvl";
}

// The part of the file a mission loads.
uint32_t levelOf(const std::string &map, Era era) {
    return hashName(map.substr(0, kMapName) + (era == Era::kCivilWar ? "gcw" : "cw"));
}

} // namespace

Foley foleyOf(const Catalog &catalog, const std::string &map, Era era) {
    Foley out;
    const std::string file = soundFile(map);
    const uint32_t level = levelOf(map, era);
    for (const CatalogEntry &entry : catalog.entries()) {
        LoadedChunk chunk;
        ConfigItem settings;
        if (entry.tag == tag("ffx_") && entry.level == level && fs::toLower(catalog.files()[entry.file]) == file &&
            !catalog.load(entry, chunk) && !readConfig(chunk.chunk(), settings))
            out.learn(settings);
    }
    return out;
}

bool learnMapSounds(SoundPlayer &sounds, const Catalog &catalog, const std::filesystem::path &data,
                    const std::string &map, Era era) {
    const std::string file = soundFile(map);
    const uint32_t level = levelOf(map, era);
    bool found = false;
    for (const CatalogEntry &entry : catalog.entries()) {
        const std::string name = fs::toLower(catalog.files()[entry.file]);
        const bool own = name == file && entry.level == level;
        if ((entry.tag != tag("snd_") && entry.tag != tag("mus_")) || (!own && name != "core.lvl"))
            continue;
        LoadedChunk chunk;
        ConfigItem settings;
        if (catalog.load(entry, chunk) || readConfig(chunk.chunk(), settings))
            continue;
        sounds.learn(settings);
        found |= own;
    }
    if (!found)
        return false;
    const std::string voices = era == Era::kCivilWar ? "sound/gcw.lvl" : "sound/cw.lvl";
    for (const std::string &name : {file, voices, std::string("sound/common.bnk")}) {
        const auto path = fs::findFile(data, name);
        if (Error err = path ? sounds.addPacks(*path) : Error::fail("There's no file " + name))
            log::warning("%s", err.message.c_str());
    }
    return true;
}

std::vector<MapSound> mapSoundsOf(const World &world, const Catalog &catalog, size_t file) {
    std::vector<MapSound> out;
    for (const WorldRegion &region : world.regions) {
        std::istringstream words(region.name);
        std::string kind;
        std::string name;
        float ratio = 0;
        words >> kind >> name >> ratio;
        if (fs::toLower(kind) != "soundstream" || name.empty())
            continue;
        // By 0x56e300.
        MapSound sound{hashName(name), true, {}};
        const float radius = region.radius();
        sound.place.position = {region.place[12], region.place[13], region.place[14]};
        sound.place.maximum = radius;
        sound.place.mute = radius;
        if (ratio > 0)
            sound.place.minimum = radius / ratio;
        out.push_back(sound);
    }
    std::map<std::string, ObjectClass> classes;
    for (const WorldObject &object : world.objects) {
        const auto [it, isNew] = classes.try_emplace(object.type);
        ObjectClass &type = it->second;
        if (isNew) {
            const CatalogEntry *entry = catalog.find(tag("entc"), object.type, file);
            LoadedChunk chunk;
            if (!entry || catalog.load(*entry, chunk) || readClass(chunk.chunk(), type))
                type = {};
        }
        const std::string base = fs::toLower(type.base);
        const bool stream = base == "soundambiencestreaming";
        if (!stream && base != "soundambiencestatic")
            continue;
        std::string name = propertyOf(object, type, "Sound");
        if (name.empty())
            name = propertyOf(object, type, "SoundStream");
        if (name.empty())
            continue;
        MapSound sound{hashName(name), stream, {}};
        sound.place.position = {object.place[12], object.place[13], object.place[14]};
        sound.place.minimum = numberOr(propertyOf(object, type, "MinDistance"), kMinimum);
        sound.place.maximum = numberOr(propertyOf(object, type, "MaxDistance"), kMaximum);
        sound.place.mute = sound.place.maximum;
        out.push_back(sound);
    }
    return out;
}

MapSounds::MapSounds(SoundPlayer &player, const std::vector<MapSound> &sounds) : _player(player) {
    for (const MapSound &sound : sounds)
        _sources.push_back({sound, kNotPlayed, 0});
}

MapSounds::~MapSounds() {
    for (const Source &source : _sources)
        _player.stop(source.playing);
}

size_t MapSounds::heard() const {
    return size_t(std::count_if(_sources.begin(), _sources.end(), [this](const Source &source) {
        return source.gain > 0 && source.playing != kNotPlayed && _player.isPlaying(source.playing);
    }));
}

void MapSounds::update(const SoundListener &listener) {
    _player.setListener(listener);
    for (Source &source : _sources) {
        const SoundSettings::Sound *sound = _player.settings().sound(source.sound.sound);
        const gfx::Vec3 &at = source.sound.place.position;
        const float distance =
            maths::hypot(at[0] - listener.position[0], at[1] - listener.position[1], at[2] - listener.position[2]);
        source.gain = sound ? gainAt(source.sound.place.rangeOf(sound->range), distance) : 0;
        if (source.playing != kNotPlayed && !_player.isPlaying(source.playing))
            source.playing = kNotPlayed;
        if (source.playing != kNotPlayed && source.gain <= 0) {
            _player.stop(source.playing);
            source.playing = kNotPlayed;
        }
        if (!source.sound.stream && source.playing == kNotPlayed && source.gain > 0)
            source.playing = _player.play(source.sound.sound, source.sound.place);
    }
    playStreams();
}

// A stream plays so many pieces at a time, so of those that would be heard
// the loudest are.
void MapSounds::playStreams() {
    std::map<uint32_t, size_t> playing;
    std::vector<Source *> silent;
    const auto streamOf = [this](const Source &source) { return _player.settings().sound(source.sound.sound)->stream; };
    for (Source &source : _sources) {
        if (!source.sound.stream || source.gain <= 0)
            continue;
        if (source.playing != kNotPlayed)
            ++playing[streamOf(source)];
        else
            silent.push_back(&source);
    }
    std::stable_sort(silent.begin(), silent.end(), [](const Source *a, const Source *b) { return a->gain > b->gain; });
    for (Source *source : silent) {
        size_t &count = playing[streamOf(*source)];
        if (count >= kStreamsAtOnce)
            continue;
        _player.setStreamsOpen(streamOf(*source), kStreamsAtOnce);
        source->playing = _player.play(source->sound.sound, source->sound.place);
        if (source->playing != kNotPlayed)
            ++count;
    }
}

} // namespace reluva::zero::swbf
