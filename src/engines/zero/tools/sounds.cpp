// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero sounds: decodes every sound the game has, and looks up
// everything its settings and maps name.

#include "common/fs.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/packs.h"
#include "engines/zero/media/sound_settings.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/map_sounds.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

namespace stdfs = std::filesystem;

constexpr size_t kRounded = 65536;

/** What it has decoded and looked up, printed as it goes. */
class Checker {
public:
    explicit Checker(const Catalog &catalog, stdfs::path data) : _catalog(catalog), _data(std::move(data)) {}

    Error decodeAll();
    void lookUpSettings();
    void lookUpMaps();
    void printTotals() const;
    bool isRight() const { return _wrong == 0; }

private:
    void problem(const std::string &text) {
        ++_wrong;
        std::printf("%s\n", text.c_str());
    }
    void missing(const std::string &where, const char *what, uint32_t name);
    void decode(const std::string &file, const Pack &pack);
    void lookUp(const std::string &where, const SoundSettings &settings);
    void lookUpParts(const std::string &where, const SoundSettings &settings, const SoundSettings::Sound &sound);

    const Catalog &_catalog;
    stdfs::path _data;
    std::set<uint32_t> _samples;
    std::map<uint32_t, std::set<uint32_t>> _segments; // by stream
    std::vector<std::pair<std::string, Pack>> _lists;
    std::set<std::string> _missing; // told of once
    size_t _decoded[2] = {};        // samples, and pieces of streams
    double _seconds[2] = {};
    size_t _settings = 0;
    size_t _mapSounds = 0;
    size_t _bodies = 0; // that sound on each map's ground
    size_t _wrong = 0;
};

void Checker::missing(const std::string &where, const char *what, uint32_t name) {
    char text[64];
    std::snprintf(text, sizeof text, ": there's no %s 0x%08x", what, unsigned(name));
    if (_missing.insert(where + text).second)
        std::printf("%s%s\n", where.c_str(), text);
}

void Checker::decode(const std::string &file, const Pack &pack) {
    const size_t kind = pack.kind == Pack::Kind::kStream ? 1 : 0;
    Md5 sum;
    double seconds = 0;
    for (const PackItem &item : pack.items) {
        audio::Sound sound;
        char name[32];
        std::snprintf(name, sizeof name, ", 0x%08x: ", unsigned(item.name));
        if (Error err = loadPackSound(pack, item, sound)) {
            problem(file + name + err.message);
            continue;
        }
        // A stream's own length may be rounded up.
        if (item.frames >= sound.frames() + (kind ? kRounded : 1))
            problem(file + name + "it's " + std::to_string(sound.frames()) + " long, not " +
                    std::to_string(item.frames));
        if (std::all_of(sound.samples.begin(), sound.samples.end(), [](int16_t s) { return s == 0; }))
            std::printf("%s%sit's silent\n", file.c_str(), name);
        for (const int16_t s : sound.samples) {
            const uint8_t bytes[] = {uint8_t(s), uint8_t(uint16_t(s) >> 8)};
            sum.update(bytes, sizeof bytes);
        }
        seconds += double(sound.frames()) / double(sound.rate);
        ++_decoded[kind];
        if (kind)
            _segments[pack.name].insert(item.name);
        else
            _samples.insert(item.name);
    }
    _seconds[kind] += seconds;
    std::printf("%s: %s 0x%08x, %zu decoded, %.1f s, %s\n", file.c_str(), kind ? "stream" : "bank", unsigned(pack.name),
                pack.items.size(), seconds, sum.hexDigest().c_str());
}

Error Checker::decodeAll() {
    std::vector<std::string> files = _catalog.files();
    files.push_back("Sound/common.bnk");
    for (const std::string &file : files) {
        const auto path = fs::findFile(_data, file);
        std::vector<Pack> packs;
        if (Error err = path ? findPacks(*path, packs) : Error::fail("There's no file " + file))
            return err;
        for (Pack &pack : packs) {
            if (pack.kind == Pack::Kind::kFilms)
                continue;
            if (pack.hasData)
                decode(file, pack);
            else
                _lists.emplace_back(file, std::move(pack));
        }
    }
    for (const auto &[file, list] : _lists)
        for (const PackItem &item : list.items)
            if (!_samples.count(item.name))
                missing(file + "'s list", "sample", item.name);
    return Error::success();
}

void Checker::lookUpParts(const std::string &where, const SoundSettings &settings, const SoundSettings::Sound &sound) {
    using Kind = SoundSettings::Sound::Kind;
    for (const SoundSettings::Part &part : sound.parts) {
        if (sound.kind == Kind::kSample && !_samples.count(part.id))
            missing(where, "sample", part.id);
        const auto stream = _segments.find(sound.stream);
        if (sound.kind == Kind::kStream && (stream == _segments.end() || !stream->second.count(part.id)))
            missing(where, "piece of a stream", part.id);
    }
    for (const SoundSettings::Layer &layer : sound.layers)
        if (!settings.sound(layer.sound))
            missing(where, "sound for a layer", layer.sound);
    if (sound.kind == Kind::kParameterized && !settings.sound(sound.layered))
        missing(where, "layered sound", sound.layered);
    for (const SoundSettings::Link &link : sound.links)
        if (!settings.graph(link.graph))
            missing(where, "graph", link.graph);
}

void Checker::lookUp(const std::string &where, const SoundSettings &settings) {
    for (const uint32_t parent : settings.missingParents())
        missing(where, "sound to inherit from", parent);
    for (const auto &[name, sound] : settings.sounds()) {
        if (sound.bus && !settings.bus(sound.bus) && sound.bus != hashName("root"))
            missing(where, "bus", sound.bus);
        lookUpParts(where, settings, sound);
    }
    for (const auto &[name, music] : settings.musics())
        if (!settings.sound(music.sound))
            missing(where, "sound for music", music.sound);
}

void Checker::lookUpSettings() {
    // What the program has open with each file's level: core.lvl, always.
    std::map<std::pair<size_t, uint32_t>, std::vector<ConfigItem>> levels;
    std::vector<ConfigItem> core;
    for (const CatalogEntry &entry : _catalog.entries()) {
        if (entry.tag != tag("snd_") && entry.tag != tag("mus_"))
            continue;
        LoadedChunk chunk;
        ConfigItem settings;
        Error err = _catalog.load(entry, chunk);
        if (!err)
            err = readConfig(chunk.chunk(), settings);
        if (err) {
            problem(_catalog.files()[entry.file] + ": " + err.message);
            continue;
        }
        ++_settings;
        const bool shared = fs::toLower(_catalog.files()[entry.file]) == "core.lvl";
        (shared ? core : levels[{entry.file, entry.level}]).push_back(settings);
    }
    for (const auto &[from, chunks] : levels) {
        SoundSettings settings;
        for (const ConfigItem &chunk : core)
            settings.learn(chunk);
        for (const ConfigItem &chunk : chunks)
            settings.learn(chunk);
        char level[16];
        std::snprintf(level, sizeof level, ", 0x%08x", unsigned(from.second));
        const std::string where = _catalog.files()[from.first] + (from.second ? level : "");
        std::printf("%s: %zu sounds, %zu of music\n", where.c_str(), settings.sounds().size(),
                    settings.musics().size());
        lookUp(where, settings);
    }
}

void Checker::lookUpMaps() {
    audio::Mixer mixer(44100);
    for (const size_t file : mapFiles(_catalog)) {
        const std::string map = stdfs::path(_catalog.files()[file]).stem().string();
        World world;
        for (const CatalogEntry &entry : _catalog.entries()) {
            LoadedChunk chunk;
            if (entry.file == file && entry.tag == tag("wrld") && !_catalog.load(entry, chunk))
                if (Error err = readWorld(chunk.chunk(), world))
                    problem(map + ": " + err.message);
        }
        const std::vector<swbf::MapSound> sounds = swbf::mapSoundsOf(world, _catalog, file);
        for (const swbf::Era era : {swbf::Era::kCloneWars, swbf::Era::kCivilWar}) {
            SoundPlayer player(mixer);
            const std::string where = map + (era == swbf::Era::kCivilWar ? ", Civil War" : ", Clone Wars");
            if (!swbf::learnMapSounds(player, _catalog, _data, map, era)) {
                std::printf("%s: no such battles\n", where.c_str());
                continue;
            }
            std::printf("%s: %zu that sound by themselves\n", where.c_str(), sounds.size());
            _mapSounds += sounds.size();
            for (const swbf::MapSound &sound : sounds)
                if (!player.settings().sound(sound.sound))
                    missing(where, "sound", sound.sound);
            const Foley foley = swbf::foleyOf(_catalog, map, era);
            std::printf("%s: %zu kinds of body sound on the ground\n", where.c_str(), foley.size());
            _bodies += foley.size();
            for (const uint32_t sound : foley.sounds())
                if (!player.settings().sound(sound))
                    missing(where, "sound", sound);
        }
    }
}

void Checker::printTotals() const {
    std::printf("%zu samples decoded, %.0f s, and %zu pieces of streams, %.0f s; %zu couldn't be\n", _decoded[0],
                _seconds[0], _decoded[1], _seconds[1], _wrong);
    std::printf("%zu chunks of settings and %zu sounds of maps and %zu of bodies looked up; %zu names lead nowhere\n",
                _settings, _mapSounds, _bodies, _missing.size());
}

int cmdSounds(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero sounds <game folder>\n");
        return 2;
    }
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    Checker checker(catalog, dir.value_or(stdfs::path()));
    if (!err)
        err = checker.decodeAll();
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    checker.lookUpSettings();
    checker.lookUpMaps();
    checker.printTotals();
    return checker.isRight() ? 0 : 1;
}

const Commands kCommands("zero",
                         {{"sounds", "<game folder>",
                           "decode every sample and stream, and look up what the settings and maps name", cmdSounds}});

} // namespace
