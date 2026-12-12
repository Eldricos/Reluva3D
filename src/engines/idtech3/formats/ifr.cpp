// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/formats/ifr.h"

#include <charconv>
#include <cstring>
#include <map>

namespace reluva::idtech3 {

namespace {

struct Record {
    std::string name;
    std::string type;
    std::map<std::string, std::string, std::less<>> values;
};

int32_t integer(const Record &r, std::string_view key, int32_t otherwise) {
    const auto it = r.values.find(key);
    if (it == r.values.end())
        return otherwise;
    int32_t v = otherwise;
    std::from_chars(it->second.data(), it->second.data() + it->second.size(), v);
    return v;
}

// With IFC22.dll's defaults where a value is left out (0x100111e0,
// 0x10011990, 0x10011b20, 0x10011c20, 0x100121e0).
IfrFile::Periodic periodic(const Record &r) {
    IfrFile::Periodic p;
    const int32_t wave = integer(r, "Waveform", 0);
    if (wave >= 0 && wave <= 4)
        p.wave = IfrFile::Periodic::Wave(wave);
    p.magnitude = integer(r, "Magnitude", 5000);
    p.offset = integer(r, "ValueOffset", 0);
    p.phase = integer(r, "Phase", 0);
    p.period = integer(r, "Period", 1000000);
    p.duration = integer(r, "InfiniteDuration", 0) != 0 ? -1 : integer(r, "Duration", -1);
    p.startDelay = integer(r, "StartDelay", 0);
    p.direction = integer(r, "Direction", 0);
    p.gain = integer(r, "Gain", 10000);
    p.iterations = integer(r, "Iterations", 1);
    p.attackLevel = integer(r, "AttackLevel", 0);
    p.attackTime = integer(r, "AttackDuration", 0);
    p.fadeLevel = integer(r, "FadeLevel", 0);
    p.fadeTime = integer(r, "FadeDuration", 0);
    return p;
}

} // namespace

const IfrFile::Effect *IfrFile::find(std::string_view name) const {
    for (const Effect &e : effects)
        if (e.name == name)
            return &e;
    return nullptr;
}

bool parseIfr(const std::vector<uint8_t> &data, IfrFile &out) {
    out = {};
    auto word = [&](size_t at) {
        uint32_t v = 0;
        std::memcpy(&v, data.data() + at, 4);
        return v;
    };
    if (data.size() < 8 || std::memcmp(data.data(), "ifpr", 4) != 0)
        return false;
    // The record count, then each record: its size (counting itself), name,
    // type, a byte, a size, and pairs of strings to its end.
    const uint32_t count = word(4);
    std::vector<Record> records;
    size_t at = 8;
    for (uint32_t i = 0; i < count; ++i) {
        if (at + 4 > data.size())
            return false;
        const size_t end = at + word(at);
        if (end <= at + 4 || end > data.size())
            return false;
        std::vector<std::string> strings;
        for (size_t p = at + 4; p < end;) {
            const auto *nul = static_cast<const uint8_t *>(std::memchr(data.data() + p, 0, end - p));
            if (!nul)
                return false;
            strings.emplace_back(reinterpret_cast<const char *>(data.data() + p), size_t(nul - (data.data() + p)));
            p = size_t(nul - data.data()) + 1;
            if (strings.size() == 2)
                p += 5;
        }
        if (strings.size() < 2 || strings.size() % 2 != 0)
            return false;
        Record r{strings[0], strings[1], {}};
        for (size_t k = 2; k + 1 < strings.size(); k += 2)
            r.values[strings[k]] = strings[k + 1];
        records.push_back(std::move(r));
        at = end;
    }
    // A compound's parts by their IDs; its sounds are for Immersion
    // Studio's preview, and IFC22.dll has no such effect (0x1000edc0).
    std::map<std::string, const Record *> byId;
    for (const Record &r : records)
        if (const auto it = r.values.find("ID"); it != r.values.end())
            byId[it->second] = &r;
    for (const Record &r : records) {
        if (r.type == "Periodic") {
            out.effects.push_back({r.name, {periodic(r)}});
        } else if (r.type == "Compound") {
            IfrFile::Effect e{r.name, {}};
            const auto it = r.values.find("ContainedObjects");
            std::string_view ids = it == r.values.end() ? std::string_view() : std::string_view(it->second);
            while (!ids.empty()) {
                const size_t semicolon = ids.find(';');
                const auto part = byId.find(std::string(ids.substr(0, semicolon)));
                if (part != byId.end() && part->second->type == "Periodic")
                    e.parts.push_back(periodic(*part->second));
                ids = semicolon == std::string_view::npos ? std::string_view() : ids.substr(semicolon + 1);
            }
            out.effects.push_back(std::move(e));
        }
    }
    return true;
}

} // namespace reluva::idtech3
