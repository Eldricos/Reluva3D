// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game_data.h"

#include "common/fs.h"
#include "engines/carmen/formats/place.h"

#include <utility>

namespace reluva::carmen {

namespace {

// CAR4.DAT's resources that aren't sets of pictures or in one.
constexpr uint16_t kLastInstruments = 3;
constexpr uint16_t kFirstStaff = 71;
constexpr uint16_t kLastStaff = 75;
constexpr uint16_t kPeoplePalettes = 800;
constexpr uint16_t kObjectPalettes = 6500;
constexpr uint16_t kDictionaryId = 7001;
constexpr uint16_t kRankNames = 8003;

// Of the people's palettes, the one in every suspect's record (DS:1154).
constexpr size_t kSuspectsPalette = 5;

constexpr int kPlacePicture = 2;
constexpr int kPlaceObject = 3;

// What a resource is; one that's in a set of pictures is taken for a set.
ResourceKind kindOf(DataFile file, uint16_t id) {
    switch (file) {
    case DataFile::kInterface:
        if (id <= kLastInstruments)
            return ResourceKind::kInstruments;
        if (id == kPeoplePalettes || id == kObjectPalettes)
            return ResourceKind::kPalettes;
        if (id == kDictionaryId)
            return ResourceKind::kDictionary;
        if (id > kDictionaryId)
            return ResourceKind::kTexts;
        return id >= kFirstStaff && id <= kLastStaff ? ResourceKind::kPicture : ResourceKind::kPictureSet;
    case DataFile::kPlaces:
        switch (id % 100) {
        case 0:
            return ResourceKind::kPlace;
        case 1:
            return ResourceKind::kPalettes;
        case kPlacePicture:
        case kPlaceObject:
            return ResourceKind::kPicture;
        default:
            return ResourceKind::kTexts;
        }
    case DataFile::kSuspects:
        return ResourceKind::kPicture;
    case DataFile::kBubbles:
        return ResourceKind::kPictureSet;
    case DataFile::kSpeaker:
        return ResourceKind::kSpeakerSound;
    case DataFile::kDigitised1:
    case DataFile::kDigitised2:
        return ResourceKind::kDigitisedSound;
    case DataFile::kTunes:
        break;
    }
    return ResourceKind::kTune;
}

Error inFile(DataFile file, const Error &err) {
    return Error::fail(std::string(dataFileName(file)) + ": " + err.message);
}

} // namespace

const char *dataFileName(DataFile file) {
    static constexpr std::array<const char *, kDataFiles> kNames = {"CAR4.DAT",     "COUNTRY.DAT", "DOSSIERS.DAT",
                                                                    "BUBBLE.DAT",   "IBM_SND.DAT", "DIGISND1.DAT",
                                                                    "DIGISND2.DAT", "MIDISND.DAT"};
    return kNames[size_t(file)];
}

Error GameData::open(const std::vector<Release> &releases, const std::filesystem::path &folder) {
    const Release *release = findRelease(releases, folder);
    const auto program = fs::findFile(folder, kProgram);
    if (!release || !program)
        return Error::fail("The game's files in " + folder.string() +
                           " are missing, damaged or of a release Reluva doesn't know. Verify Game Files, in the "
                           "launcher, says which.");
    if (Error err = _program.open(*program, release->program))
        return Error::fail(std::string(kProgram) + ": " + err.message);
    for (size_t i = 0; i < kDataFiles; ++i) {
        const auto file = DataFile(i);
        const auto path = fs::findFile(folder, dataFileName(file));
        if (Error err = path ? _files[i].open(*path) : Error::fail("It's missing"))
            return inFile(file, err);
    }

    const ResourceFile &main = file(DataFile::kInterface);
    if (Error err = readTexts(main.get(kDictionaryId), _dictionary))
        return inFile(DataFile::kInterface, err);
    if (Error err = loadTexts(kRankNames, _ranks))
        return err;
    if (_ranks.strings.size() < size_t(kRanks))
        return Error::fail("CAR4.DAT: it lacks some of the ranks' names");
    if (Error err = readPalettes(main.get(kPeoplePalettes), _peopleColors))
        return inFile(DataFile::kInterface, err);
    if (Error err = readPalettes(main.get(kObjectPalettes), _objectColors))
        return inFile(DataFile::kInterface, err);
    if (_peopleColors.size() <= kSuspectsPalette)
        return Error::fail("CAR4.DAT: it lacks some of the people's palettes");
    return listResources();
}

Error GameData::listResources() {
    _resources.clear();
    for (size_t i = 0; i < kDataFiles; ++i) {
        const auto file = DataFile(i);
        uint16_t set = 0;
        int left = 0; // of the set's pictures, which follow it
        for (const ResourceFile::Entry &entry : _files[i].entries()) {
            Resource resource{file, entry.id, kindOf(file, entry.id), 0};
            if (left) {
                if (resource.kind != ResourceKind::kPictureSet || entry.id != _resources.back().id + 1)
                    break;
                resource.kind = ResourceKind::kPicture;
                resource.set = set;
                --left;
            } else if (resource.kind == ResourceKind::kPictureSet) {
                PictureSet read;
                if (Error err = readPictureSet(bytes(resource), read))
                    return inFile(file, err);
                set = entry.id;
                left = read.count;
            }
            _resources.push_back(resource);
        }
        if (left)
            return inFile(file, Error::fail("The set of pictures " + std::to_string(set) + " lacks some"));
    }
    return Error::success();
}

Colors GameData::colorsOf(const Resource &picture) const {
    switch (picture.file) {
    case DataFile::kSuspects:
        return _peopleColors[kSuspectsPalette];
    case DataFile::kPlaces: {
        const int part = picture.id % 100;
        const auto id = uint16_t(picture.id - part);
        if (Colors colors; part == kPlacePicture && !readPalette(file(picture.file).get(uint16_t(id + 1)), colors))
            return colors;
        // The palette of its object is by the place's record, not in the place (0166:166f).
        if (Place place; part == kPlaceObject && !readPlaceHeader(file(picture.file).get(id), place) &&
                         size_t(place.objectPalette) < _objectColors.size())
            return _objectColors[size_t(place.objectPalette)];
        break;
    }
    default:
        // Each of the staff has their own (07cf:0011, and the bytes at DS:2068).
        if (picture.file == DataFile::kInterface && picture.id >= kFirstStaff && picture.id <= kLastStaff)
            return _peopleColors[size_t(picture.id - kFirstStaff)];
        if (PictureSet set; picture.set && !readPictureSet(file(picture.file).get(picture.set), set) && set.colors)
            return *set.colors;
        break;
    }
    return _program.colors();
}

Error GameData::loadSet(DataFile file, uint16_t id, std::vector<Picture> &pictures,
                        std::optional<Colors> &colors) const {
    PictureSet set;
    if (Error err = readPictureSet(this->file(file).get(id), set))
        return inFile(file, err);
    pictures.assign(size_t(set.count), {});
    for (size_t i = 0; i < pictures.size(); ++i)
        if (Error err = loadPicture(file, uint16_t(id + 1 + i), pictures[i]))
            return err;
    colors = set.colors;
    return Error::success();
}

Error GameData::loadPicture(DataFile file, uint16_t id, Picture &picture) const {
    if (Error err = readPicture(this->file(file).get(id), picture))
        return inFile(file, err);
    return Error::success();
}

Error GameData::loadTexts(uint16_t id, TextList &texts) const {
    if (Error err = readTexts(file(DataFile::kInterface).get(id), texts))
        return inFile(DataFile::kInterface, err);
    return Error::success();
}

std::string GameData::writeOut(std::string_view text, const Names &names) const {
    return carmen::writeOut(text, _dictionary, names);
}

} // namespace reluva::carmen
