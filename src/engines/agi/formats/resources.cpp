// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reading the directories and volumes a game's resources are in
// (docs/engines/agi/games/mumg/formats/resources.md).

#include "engines/agi/formats/resources.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr size_t kEntrySize = 3;
constexpr size_t kMaxEntries = 256; // scripts give a resource's number in one byte
constexpr int kNoVolume = 15;       // an entry that lists nothing (0x434c)
constexpr size_t kHeaderSize = 5;

Error readGameFile(const std::filesystem::path &dir, const std::string &name, std::vector<uint8_t> &out) {
    const auto path = fs::findFile(dir, name);
    if (!path)
        return Error::fail(name + " is missing");
    if (!readFile(*path, out))
        return Error::fail(name + " can't be read");
    return Error::success();
}

} // namespace

const char *resourceTypeName(ResourceType type) {
    switch (type) {
    case ResourceType::kLogic:
        return "logic";
    case ResourceType::kPicture:
        return "picture";
    case ResourceType::kView:
        return "view";
    case ResourceType::kSound:
        return "sound";
    }
    return "";
}

const char *directoryName(ResourceType type) {
    switch (type) {
    case ResourceType::kLogic:
        return "logdir";
    case ResourceType::kPicture:
        return "picdir";
    case ResourceType::kView:
        return "viewdir";
    case ResourceType::kSound:
        return "snddir";
    }
    return "";
}

std::string volumeName(int volume) {
    return "vol." + std::to_string(volume);
}

std::vector<ResourcePlace> parseDirectory(std::span<const uint8_t> directory) {
    std::vector<ResourcePlace> places;
    const size_t count = std::min(directory.size() / kEntrySize, kMaxEntries);
    for (size_t i = 0; i < count; ++i) {
        const auto entry = directory.subspan(i * kEntrySize, kEntrySize);
        const int volume = entry[0] >> 4;
        if (volume == kNoVolume)
            continue;
        places.push_back({int(i), volume, uint32_t(entry[0] & 0xf) << 16 | uint32_t(entry[1]) << 8 | entry[2]});
    }
    return places;
}

Error findResource(std::span<const uint8_t> volume, const ResourcePlace &place, std::span<const uint8_t> &out) {
    if (place.offset > volume.size() || volume.size() - place.offset < kHeaderSize)
        return Error::fail("starts past the end of " + volumeName(place.volume));
    const auto header = volume.subspan(place.offset, kHeaderSize);
    // The interpreter takes a header that isn't these for the wrong disk (0x2f38).
    if (header[0] != 0x12 || header[1] != 0x34 || header[2] != place.volume)
        return Error::fail("isn't where " + volumeName(place.volume) + " should have it");
    const size_t size = readLE16(&header[3]);
    const auto rest = volume.subspan(place.offset + kHeaderSize);
    if (rest.size() < size)
        return Error::fail("runs past the end of " + volumeName(place.volume));
    out = rest.first(size);
    return Error::success();
}

Error Resources::open(const std::filesystem::path &dir) {
    _volumes.clear();
    for (const ResourceType type : kResourceTypes) {
        std::vector<uint8_t> directory;
        if (Error err = readGameFile(dir, directoryName(type), directory))
            return err;
        _places[size_t(type)] = parseDirectory(directory);
    }
    for (const auto &places : _places)
        for (const ResourcePlace &place : places)
            if (!_volumes.contains(place.volume))
                if (Error err = readGameFile(dir, volumeName(place.volume), _volumes[place.volume]))
                    return err;
    return Error::success();
}

Error Resources::find(ResourceType type, int number, std::span<const uint8_t> &out) const {
    const std::string name = std::string(resourceTypeName(type)) + " " + std::to_string(number);
    const auto &places = _places[size_t(type)];
    const auto place = std::ranges::find(places, number, &ResourcePlace::number);
    if (place == places.end())
        return Error::fail(name + " isn't in " + directoryName(type));
    const auto volume = _volumes.find(place->volume);
    if (volume == _volumes.end())
        return Error::fail(volumeName(place->volume) + " is missing");
    if (Error err = findResource(volume->second, *place, out))
        return Error::fail(name + " " + err.message);
    return Error::success();
}

} // namespace reluva::agi
