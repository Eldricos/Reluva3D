// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/detection.h"
#include "engines/carmen/formats/picture.h"
#include "engines/carmen/formats/program.h"
#include "engines/carmen/formats/resources.h"
#include "engines/carmen/formats/text.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::carmen {

/** The game's resource files, by what they hold; dataFileName() gives the file. */
enum class DataFile { kInterface, kPlaces, kSuspects, kBubbles, kSpeaker, kDigitised1, kDigitised2, kTunes };
constexpr size_t kDataFiles = 8;
const char *dataFileName(DataFile file);

/** What a resource is, which its file and id say and its bytes don't. */
enum class ResourceKind {
    kInstruments,
    kPictureSet,
    kPalettes,
    kPicture,
    kDictionary,
    kTexts,
    kPlace, ///< A place's first resource (readPlaceHeader).
    kSpeakerSound,
    kDigitisedSound,
    kTune,
};

/** A resource of the game's. */
struct Resource {
    DataFile file{};
    uint16_t id = 0;
    ResourceKind kind{};
    uint16_t set = 0; // the id of the set a picture is in; 0 if it's in none
};

/** The game's files, read from the player's folder: its program's data and every resource. */
class GameData {
public:
    /** Opens the release that's in `folder`, of those given. */
    Error open(const std::vector<Release> &releases, const std::filesystem::path &folder);

    const Program &program() const { return _program; }
    const ResourceFile &file(DataFile file) const { return _files[size_t(file)]; }
    /** Every resource, file by file, in order of id. */
    const std::vector<Resource> &resources() const { return _resources; }
    std::span<const uint8_t> bytes(const Resource &resource) const { return file(resource.file).get(resource.id); }

    /** The colours the game shows a picture in. */
    Colors colorsOf(const Resource &picture) const;
    /** A set's pictures, each a pixel to a byte, and its colours: none if they're the program's. */
    Error loadSet(DataFile file, uint16_t id, std::vector<Picture> &pictures, std::optional<Colors> &colors) const;
    /** A picture, a pixel to a byte. */
    Error loadPicture(DataFile file, uint16_t id, Picture &picture) const;
    /** A list of texts, each still to be written out. */
    Error loadTexts(uint16_t id, TextList &texts) const;
    /** A text in full, with the game's dictionary (carmen::writeOut). */
    std::string writeOut(std::string_view text, const Names &names = {}) const;
    /** What an agent's rank is called. */
    std::string rankName(int rank) const { return writeOut(_ranks.strings.at(size_t(rank))); }

private:
    Error listResources();

    Program _program;
    std::array<ResourceFile, kDataFiles> _files;
    std::vector<Resource> _resources;
    TextList _dictionary;
    TextList _ranks;
    std::vector<Colors> _peopleColors; // Acme's staff's, one each, then the suspects'
    std::vector<Colors> _objectColors; // the places' objects'
};

} // namespace reluva::carmen
