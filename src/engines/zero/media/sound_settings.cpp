// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/media/sound_settings.h"

namespace reluva::zero {

namespace {

uint32_t hashOf(const ConfigItem &item, std::string_view name) {
    const ConfigItem *found = item.find(name);
    return found && !found->values.empty() ? found->values[0] : 0;
}

void read(const ConfigItem &item, std::string_view name, float &out) {
    if (const ConfigItem *found = item.find(name); found && !found->values.empty())
        out = found->number(0);
}

void read(const ConfigItem &item, std::string_view name, bool &out) {
    if (const ConfigItem *found = item.find(name); found && !found->values.empty())
        out = found->number(0) != 0;
}

void read(const ConfigItem &item, std::string_view name, uint32_t &out) {
    if (const uint32_t hash = hashOf(item, name))
        out = hash;
}

void readParts(const ConfigItem &list, std::vector<SoundSettings::Part> &out) {
    for (const ConfigItem &part : list.items)
        if ((part.name == hashName("Segment") || part.name == hashName("Sample")) && !part.values.empty())
            out.push_back({part.values[0], part.values.size() > 1 ? part.number(1) : 1.0f});
}

void readLayers(const ConfigItem &item, SoundSettings::Sound &out) {
    for (const ConfigItem &layer : item.items)
        if (layer.name == hashName("Layer") && layer.values.size() >= 2)
            out.layers.push_back({layer.values[0], layer.values[1], layer.number(2), layer.number(3)});
}

void readLinks(const ConfigItem &item, SoundSettings::Sound &out) {
    for (const ConfigItem &layer : item.items) {
        if (layer.name != hashName("Layer"))
            continue;
        for (const ConfigItem &link : layer.items)
            if (link.name == hashName("ParameterGraph") && link.values.size() >= 3)
                out.links.push_back({hashOf(layer, "Name"), link.values[0], link.values[1], link.values[2]});
    }
}

} // namespace

void SoundSettings::learnSound(const ConfigItem &item, Sound::Kind kind) {
    Sound s;
    if (const uint32_t from = hashOf(item, "Inherit")) {
        if (const Sound *parent = sound(from))
            s = *parent;
        else
            _missingParents.push_back(from);
    }
    s.kind = kind;
    read(item, "Gain", s.gain);
    read(item, "GainDev", s.gainDev);
    read(item, "Pitch", s.pitch);
    read(item, "PitchDev", s.pitchDev);
    read(item, "Pan", s.pan);
    read(item, "RollInDistance", s.range.rollInDistance);
    read(item, "MinDistance", s.range.minimum);
    read(item, "MaxDistance", s.range.maximum);
    read(item, "MuteDistance", s.range.mute);
    read(item, "RollOff", s.range.rollOff);
    read(item, "Mode3D", s.placed);
    read(item, "DopplerMode", s.doppler);
    read(item, "Looping", s.looping);
    read(item, "CyclePlayback", s.inOrder);
    read(item, "RandomPlayPos", s.startsAnywhere);
    read(item, "PlayInterval", s.interval);
    read(item, "PlayIntervalDev", s.intervalDev);
    read(item, "PlayProbability", s.probability);
    read(item, "Priority", s.priority);
    read(item, "Bias", s.bias);
    read(item, "Bus", s.bus);
    read(item, "Stream", s.stream);
    if (const ConfigItem *list = item.find(kind == Sound::Kind::kStream ? "SegmentList" : "SampleList")) {
        s.parts.clear();
        readParts(*list, s.parts);
    }
    if (kind == Sound::Kind::kLayered)
        readLayers(item, s);
    if (kind == Sound::Kind::kParameterized) {
        read(item, "SoundLayered", s.layered);
        readLinks(item, s);
    }
    _sounds.try_emplace(hashOf(item, "Name"), std::move(s));
}

void SoundSettings::learn(const ConfigItem &settings) {
    for (const ConfigItem &item : settings.items) {
        const uint32_t name = hashOf(item, "Name");
        if (item.name == hashName("Bus")) {
            Bus bus;
            read(item, "Parent", bus.parent);
            read(item, "Gain", bus.gain);
            read(item, "AttenuateBus", bus.quietens);
            read(item, "Attenuation", bus.quieter);
            read(item, "AttenuationLeadIn", bus.leadIn);
            read(item, "AttenuationLeadOut", bus.leadOut);
            _buses.try_emplace(name, bus);
        } else if (item.name == hashName("Music")) {
            Music music;
            read(item, "SoundStream", music.sound);
            read(item, "Priority", music.priority);
            read(item, "FadeInTime", music.fadeIn);
            read(item, "FadeOutTime", music.fadeOut);
            read(item, "MinPlaybackTime", music.shortestPlay);
            read(item, "MinInactiveTime", music.shortestPause);
            _musics.try_emplace(name, music);
        } else if (item.name == hashName("ParameterGraph")) {
            Graph graph;
            for (const ConfigItem &point : item.items)
                if (point.name == hashName("ControlPoint") && point.values.size() >= 2)
                    graph.emplace_back(point.number(0), point.number(1));
            _graphs.try_emplace(name, std::move(graph));
        } else if (item.name == hashName("SoundProperties")) {
            learnSound(item, Sound::Kind::kSample);
        } else if (item.name == hashName("SoundStreamProperties") || item.name == hashName("SoundStream")) {
            learnSound(item, Sound::Kind::kStream);
        } else if (item.name == hashName("SoundLayered")) {
            learnSound(item, Sound::Kind::kLayered);
        } else if (item.name == hashName("SoundParameterized")) {
            learnSound(item, Sound::Kind::kParameterized);
        }
    }
}

const SoundSettings::Sound *SoundSettings::sound(uint32_t name) const {
    const auto it = _sounds.find(name);
    return it == _sounds.end() ? nullptr : &it->second;
}

const SoundSettings::Bus *SoundSettings::bus(uint32_t name) const {
    const auto it = _buses.find(name);
    return it == _buses.end() ? nullptr : &it->second;
}

const SoundSettings::Music *SoundSettings::music(uint32_t name) const {
    const auto it = _musics.find(name);
    return it == _musics.end() ? nullptr : &it->second;
}

const SoundSettings::Graph *SoundSettings::graph(uint32_t name) const {
    const auto it = _graphs.find(name);
    return it == _graphs.end() ? nullptr : &it->second;
}

SoundFactors SoundSettings::factors(const Sound &sound, uint32_t layer, const std::map<uint32_t, float> &inputs) const {
    SoundFactors out;
    const std::pair<uint32_t, float *> outputs[] = {
        {hashName("Gain"), &out.gain},
        {hashName("Pitch"), &out.pitch},
        {hashName("Pan"), &out.pan},
        {hashName("MinDistance"), &out.minimum},
        {hashName("MaxDistance"), &out.maximum},
        {hashName("MuteDistance"), &out.mute},
        {hashName("RollOff"), &out.rollOff},
        {hashName("RollInDistance"), &out.rollInDistance},
    };
    for (const Link &link : sound.links) {
        const auto input = inputs.find(link.input);
        const Graph *points = graph(link.graph);
        if (link.layer != layer || input == inputs.end() || !points)
            continue;
        for (const auto &[name, factor] : outputs)
            if (name == link.output)
                *factor *= graphAt(*points, input->second);
    }
    return out;
}

float graphAt(const SoundSettings::Graph &graph, float x) {
    if (graph.empty())
        return 1;
    if (x <= graph.front().first)
        return graph.front().second;
    for (size_t i = 1; i < graph.size(); ++i) {
        const auto &[x0, y0] = graph[i - 1];
        const auto &[x1, y1] = graph[i];
        if (x < x1)
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0);
    }
    return graph.back().second;
}

} // namespace reluva::zero
