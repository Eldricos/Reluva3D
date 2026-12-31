// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/force_effects.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <utility>

namespace reluva::factor5 {

namespace {

constexpr std::string_view kMagic = "ifpr";
constexpr const char *kDamaged = "Damaged force feedback effects";
constexpr const char *kCompound = "Compound";
constexpr const char *kId = "ID";
constexpr const char *kContained = "ContainedObjects";

// The zero-ended text at the start of `data`, which is moved past it.
std::optional<std::string> takeText(std::span<const uint8_t> &data) {
    const auto end = std::find(data.begin(), data.end(), uint8_t(0));
    if (end == data.end())
        return std::nullopt;
    std::string text(data.begin(), end);
    data = data.subspan(text.size() + 1);
    return text;
}

bool takeSettings(std::span<const uint8_t> data, ForceDesign &effect) {
    while (!data.empty()) {
        auto name = takeText(data);
        auto value = takeText(data);
        if (!name || !value)
            return false;
        effect.settings[std::move(*name)] = std::move(*value);
    }
    return true;
}

// An effect's record, without its size.
bool readEffect(std::span<const uint8_t> data, ForceDesign &effect) {
    auto name = takeText(data);
    auto type = takeText(data);
    const auto parent = takeText(data);
    if (!name || !type || !parent || data.size() < 4)
        return false;
    effect.name = std::move(*name);
    effect.type = std::move(*type);
    // The settings by which effects know each other, then the rest.
    const uint32_t size = readLE32(data.data());
    return size >= 4 && inside(data, 0, size) && takeSettings(data.subspan(4, size - 4), effect) &&
           takeSettings(data.subspan(size), effect);
}

} // namespace

int32_t ForceDesign::number(const std::string &setting, int32_t otherwise) const {
    const auto found = settings.find(setting);
    if (found == settings.end())
        return otherwise;
    int32_t value = 0; // for text that isn't a number, as the C library's atoi
    std::from_chars(found->second.data(), found->second.data() + found->second.size(), value);
    return value;
}

std::vector<const ForceDesign *> ForceProject::parts(std::string_view name) const {
    const auto named = std::find_if(effects.begin(), effects.end(), [&](const auto &e) { return e.name == name; });
    if (named == effects.end())
        return {};
    if (named->type != kCompound)
        return {&*named};
    const auto contained = named->settings.find(kContained);
    if (contained == named->settings.end())
        return {};
    std::vector<const ForceDesign *> found;
    std::string_view ids = contained->second;
    while (!ids.empty()) {
        const std::string_view id = ids.substr(0, ids.find(';'));
        ids.remove_prefix(std::min(ids.size(), id.size() + 1));
        const auto part = std::find_if(effects.begin(), effects.end(), [&](const ForceDesign &e) {
            const auto own = e.settings.find(kId);
            return own != e.settings.end() && own->second == id;
        });
        if (part == effects.end() || part->type == kCompound)
            return {};
        found.push_back(&*part);
    }
    return found;
}

Error parseForceProject(std::span<const uint8_t> data, ForceProject &out) {
    out = {};
    if (data.size() < 8 || !std::equal(kMagic.begin(), kMagic.end(), data.begin()))
        return Error::fail("Not force feedback effects");
    const uint32_t count = readLE32(&data[4]);
    size_t at = 8;
    for (uint32_t i = 0; i < count; ++i) {
        if (!inside(data, at, 4))
            return Error::fail(kDamaged);
        const uint32_t size = readLE32(&data[at]);
        ForceDesign effect;
        if (size < 4 || !inside(data, at, size) || !readEffect(data.subspan(at + 4, size - 4), effect))
            return Error::fail(kDamaged);
        out.effects.push_back(std::move(effect));
        at += size;
    }
    return at == data.size() ? Error::success() : Error::fail(kDamaged);
}

} // namespace reluva::factor5
