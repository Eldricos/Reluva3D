// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reluva::agi {

/** The four kinds of resource a game is made of. */
enum class ResourceType { kLogic, kPicture, kView, kSound };

/** Every kind of resource, for going through them all. */
constexpr std::array kResourceTypes = {ResourceType::kLogic, ResourceType::kPicture, ResourceType::kView,
                                       ResourceType::kSound};

/** A kind's name, as the interpreter's own messages have it: "logic", "picture", "view", "sound". */
const char *resourceTypeName(ResourceType type);
/** The file that says where a kind's resources are: "logdir", "picdir", "viewdir", "snddir". */
const char *directoryName(ResourceType type);
/** A volume's file name: "vol.0". */
std::string volumeName(int volume);

/** Where a resource is: in which volume, and how many bytes in. */
struct ResourcePlace {
    int number = 0; ///< 0-255, what scripts call it by.
    int volume = 0; ///< 0-14.
    uint32_t offset = 0;
};

/** The resources a directory file lists, by number; those it marks as not there are left out. */
std::vector<ResourcePlace> parseDirectory(std::span<const uint8_t> directory);

/**
 * Finds a resource's bytes in its volume, past its header.
 * @param out A part of `volume`.
 * @return An error if there's no header for it there, or it runs past the volume's end.
 */
Error findResource(std::span<const uint8_t> volume, const ResourcePlace &place, std::span<const uint8_t> &out);

/** A game's resources, read from its directories and volumes. */
class Resources {
public:
    /**
     * Reads the four directories and every volume they name into memory.
     * @return An error naming the first file that isn't there or can't be read.
     */
    Error open(const std::filesystem::path &dir);

    /** Where each resource of a kind is, by number. */
    const std::vector<ResourcePlace> &places(ResourceType type) const { return _places[size_t(type)]; }
    /**
     * A resource's bytes, good while this is.
     * @return An error if the game has none of that number, or it's damaged.
     */
    Error find(ResourceType type, int number, std::span<const uint8_t> &out) const;

private:
    std::array<std::vector<ResourcePlace>, kResourceTypes.size()> _places;
    std::map<int, std::vector<uint8_t>> _volumes;
};

} // namespace reluva::agi
