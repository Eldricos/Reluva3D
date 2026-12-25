// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Carmen Sandiego commands for the game's resource files:
// what's in them, all of it read, and its pictures, texts and sounds
// written out.

#include "audio/wav.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/carmen/formats/place.h"
#include "engines/carmen/formats/sound.h"
#include "engines/carmen/game_data.h"
#include "image/image.h"

#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::carmen;
using namespace reluva::tool;

constexpr int kSpeakerRate = 44100;

const char *kindName(ResourceKind kind) {
    switch (kind) {
    case ResourceKind::kInstruments:
        return "instruments";
    case ResourceKind::kPictureSet:
        return "set of pictures";
    case ResourceKind::kPalettes:
        return "palettes";
    case ResourceKind::kPicture:
        return "picture";
    case ResourceKind::kDictionary:
        return "dictionary";
    case ResourceKind::kTexts:
        return "texts";
    case ResourceKind::kPlace:
        return "place";
    case ResourceKind::kSpeakerSound:
        return "speaker sound";
    case ResourceKind::kDigitisedSound:
        return "digitised sound";
    case ResourceKind::kTune:
        return "tune";
    }
    return "?";
}

bool openGame(const char *folder, GameData &data) {
    if (Error err = data.open(releases(), folder)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

// A resource read: what to say of it, and a file of it any program can open, if it's of a kind that has one.
struct Read {
    std::string what;
    std::string extension;
    Bytes file;
};

void addText(Bytes &out, const std::string &text) {
    out.insert(out.end(), text.begin(), text.end());
}

Error readTextLists(const GameData &data, const Resource &resource, Read &out) {
    TextList list;
    if (Error err = readTexts(data.bytes(resource), list))
        return err;
    // The dictionary's count is of what it has room for.
    if (resource.kind != ResourceKind::kDictionary && list.count > int(list.strings.size()))
        return Error::fail("The texts are fewer than their count");
    out.what = std::to_string(list.strings.size()) + " strings, counted as " + std::to_string(list.count);
    out.extension = ".txt";
    for (const std::string &text : list.strings)
        addText(out.file, data.writeOut(text) + "\n");
    return Error::success();
}

Error readSound(const GameData &data, const Resource &resource, Read &out) {
    audio::Sound sound;
    bool repeats = false;
    if (resource.kind == ResourceKind::kSpeakerSound) {
        SpeakerSound speaker;
        if (Error err = readSpeakerSound(data.bytes(resource), speaker))
            return err;
        out.what = std::to_string(speaker.notes.size()) + " notes, ";
        repeats = speaker.repeats;
        sound = playOnSpeaker(speaker, kSpeakerRate);
    } else {
        DigitisedSound digitised;
        if (Error err = readDigitisedSound(data.bytes(resource), digitised))
            return err;
        out.what = std::to_string(digitised.sound.rate) + " Hz, ";
        repeats = digitised.repeats;
        sound = std::move(digitised.sound);
    }
    char length[32] = "no known length";
    if (sound.rate)
        std::snprintf(length, sizeof length, "%.2f s", double(sound.frames()) / sound.rate);
    out.what += std::string(length) + (repeats ? ", repeats" : "");
    out.extension = ".wav";
    out.file = audio::encodePcmWav(sound);
    return Error::success();
}

Error read(const GameData &data, const Resource &resource, Read &out) {
    const auto bytes = data.bytes(resource);
    switch (resource.kind) {
    case ResourceKind::kInstruments: {
        // Only AdLib's are read; the other two cards' are checked for their size.
        constexpr size_t kSizes[] = {16, 6, 5};
        std::array<audio::FMInstrument, kInstruments> instruments{};
        if (Error err = resource.id == 1 ? readFmInstruments(bytes, instruments) : Error::success())
            return err;
        const size_t size = resource.id ? kSizes[resource.id - 1] : 0;
        if (bytes.size() != 1 + kInstruments * size || bytes[0] != kInstruments || !size)
            return Error::fail("The instruments are damaged");
        out.what = std::to_string(kInstruments) + " of " + std::to_string(size) + " bytes";
        return Error::success();
    }
    case ResourceKind::kPictureSet: {
        PictureSet set;
        if (Error err = readPictureSet(bytes, set))
            return err;
        out.what = std::to_string(set.count) + " pictures" + (set.colors ? "" : ", in the program's colours");
        return Error::success();
    }
    case ResourceKind::kPalettes: {
        std::vector<Colors> palettes;
        if (Error err = readPalettes(bytes, palettes))
            return err;
        out.what = std::to_string(palettes.size());
        return Error::success();
    }
    case ResourceKind::kPicture: {
        Picture picture;
        if (Error err = readPicture(bytes, picture))
            return err;
        out.what = std::to_string(picture.width) + " x " + std::to_string(picture.height) +
                   (picture.bits == 1 ? ", a shape" : "") + ", packing " + std::to_string(picture.packing);
        out.extension = ".png";
        out.file = image::encodePng(toImage(picture, data.colorsOf(resource), false));
        return Error::success();
    }
    case ResourceKind::kDictionary:
    case ResourceKind::kTexts:
        return readTextLists(data, resource, out);
    case ResourceKind::kPlace: {
        Place place;
        if (Error err = readPlace(data.file(resource.file), (resource.id - placeId(0)) / 100, place))
            return err;
        out.what = place.country + ", era " + std::to_string(place.era);
        return Error::success();
    }
    case ResourceKind::kSpeakerSound:
    case ResourceKind::kDigitisedSound:
        return readSound(data, resource, out);
    case ResourceKind::kTune: {
        audio::MidiFile tune;
        if (Error err = readTune(bytes, tune))
            return err;
        char length[32];
        std::snprintf(length, sizeof length, "%.2f s", tune.seconds);
        out.what = length;
        out.extension = ".mid";
        out.file.assign(bytes.begin() + 1, bytes.end());
        return Error::success();
    }
    }
    return Error::success();
}

int cmdList(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool carmen list <game folder>\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    for (const Resource &resource : data.resources()) {
        Read found;
        const Error err = read(data, resource, found);
        std::printf("%-13s %5u %6zu  %-16s %s\n", dataFileName(resource.file), unsigned(resource.id),
                    data.bytes(resource).size(), kindName(resource.kind),
                    err ? err.message.c_str() : found.what.c_str());
    }
    return 0;
}

// Reads every resource, and gives for each kind how many there are and a
// checksum of what was read of them all.
int cmdCheck(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool carmen check <game folder>\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    int bad = 0;
    for (size_t i = 0; i < kDataFiles; ++i) {
        // The header, a checksum with each resource, and the index are all
        // that the resources should leave of a file.
        const auto &entries = data.file(DataFile(i)).entries();
        uint64_t used = 6 + 2;
        for (const ResourceFile::Entry &entry : entries)
            used += 1 + entry.size + 8;
        std::error_code ec;
        const auto path = fs::findFile(argv[2], dataFileName(DataFile(i)));
        const uint64_t size = path ? uint64_t(std::filesystem::file_size(*path, ec)) : 0;
        std::printf("%-13s %3zu resources%s\n", dataFileName(DataFile(i)), entries.size(),
                    size == used ? "" : ", with bytes that are in none");
        bad += size != used;
    }
    std::map<ResourceKind, std::pair<int, Md5>> kinds;
    for (const Resource &resource : data.resources()) {
        Read found;
        if (Error err = read(data, resource, found)) {
            std::printf("%s %u: %s\n", dataFileName(resource.file), unsigned(resource.id), err.message.c_str());
            ++bad;
            continue;
        }
        auto &[count, all] = kinds[resource.kind];
        ++count;
        all.update(found.what.data(), found.what.size());
        all.update(found.file.data(), found.file.size());
    }
    for (auto &[kind, found] : kinds)
        std::printf("%4d %-16s %s\n", found.first, kindName(kind), found.second.hexDigest().c_str());
    std::printf("%zu resources, %d problems\n", data.resources().size(), bad);
    return bad ? 1 : 0;
}

int cmdExtract(int argc, char **argv) {
    if (argc < 4 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool carmen extract <game folder> <output folder> [file.dat]\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    const std::filesystem::path folder = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    int written = 0;
    int bad = 0;
    for (const Resource &resource : data.resources()) {
        const std::string name = dataFileName(resource.file);
        if (argc > 4 && fs::toLower(argv[4]) != fs::toLower(name))
            continue;
        Read found;
        const std::string path =
            (folder / (name.substr(0, name.find('.')) + "-" + std::to_string(resource.id))).string();
        if (Error err = read(data, resource, found)) {
            std::fprintf(stderr, "%s: %s\n", path.c_str(), err.message.c_str());
            ++bad;
        } else if (!found.extension.empty()) {
            if (!writeFile(path + found.extension, found.file)) {
                std::fprintf(stderr, "cannot write %s%s\n", path.c_str(), found.extension.c_str());
                return 1;
            }
            ++written;
        }
    }
    std::printf("%d files written\n", written);
    return bad ? 1 : 0;
}

const Commands kCommands("carmen",
                         {
                             {"list", "<game folder>", "every resource of the game's files, and what it is", cmdList},
                             {"check", "<game folder>",
                              "read every resource, and give how many there are of each kind, with a checksum",
                              cmdCheck},
                             {"extract", "<game folder> <output folder> [file.dat]",
                              "write out the pictures (PNG), texts (TXT), sounds (WAV) and tunes (MIDI)", cmdExtract},
                         });

} // namespace
