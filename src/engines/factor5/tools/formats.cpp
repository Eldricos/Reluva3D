// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Factor 5 commands for the files in the game's archives.

#include "audio/wav.h"
#include "common/archive.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/factor5/formats/bitmap.h"
#include "engines/factor5/formats/landscape.h"
#include "engines/factor5/formats/level.h"
#include "engines/factor5/formats/materials.h"
#include "engines/factor5/formats/model.h"
#include "engines/factor5/formats/motion.h"
#include "engines/factor5/formats/picture.h"
#include "engines/factor5/formats/recording.h"
#include "engines/factor5/formats/script.h"
#include "engines/factor5/formats/song.h"
#include "engines/factor5/formats/sound.h"
#include "engines/factor5/formats/text.h"
#include "engines/factor5/game_files.h"
#include "image/image.h"
#include "video/sanm.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace factor5 = reluva::factor5;
using factor5::FileKind;

// A kind's decoded contents as a checksum (FNV-1a, 64 bits), its files in
// the archives' order: what changes when a reader does, with nothing of the
// game's own in it.
struct Checksum {
    uint64_t hash = 0xcbf29ce484222325ull;
    void add(const void *data, size_t size) {
        const auto *b = static_cast<const uint8_t *>(data);
        for (size_t i = 0; i < size; ++i)
            hash = (hash ^ b[i]) * 0x100000001b3ull;
    }
    template<typename T>
    void add(const std::vector<T> &v) {
        add(v.data(), v.size() * sizeof(T));
    }
    void add(const std::string &text) { add(text.data(), text.size()); }
};

using Bytes = std::vector<uint8_t>;

// What a file of one kind is, in a line, with what it decodes to beyond
// the line (pixels, samples) added to `sum`; an error if it can't be read.
using Describe = Error (*)(const Bytes &, std::string &, Checksum &sum);

template<typename... Args>
std::string format(const char *text, Args... args) {
    char buf[200];
    std::snprintf(buf, sizeof(buf), text, args...);
    return buf;
}

std::string sizeText(const reluva::image::Image &image) {
    return format("%dx%d", image.w, image.h);
}

Error describeText(const Bytes &data, std::string &line, Checksum &sum) {
    factor5::TextTable table;
    if (Error err = factor5::parseText(data, table))
        return err;
    for (const auto &language : table.languages)
        for (const auto &entry : language) {
            sum.add(entry.tag);
            sum.add(entry.text);
        }
    line = format("%zu languages of %zu strings", table.languages.size(), table.languages[0].size());
    return Error::success();
}

Error describeImage(const Bytes &data, std::string &line, Checksum &sum) {
    reluva::image::Image image;
    if (Error err = reluva::image::decode(data, image))
        return err;
    sum.add(image.rgba);
    line = sizeText(image);
    return Error::success();
}

Error describePicture(const Bytes &data, std::string &line, Checksum &sum) {
    if (data.size() > 1 && data[0] == 0xff && data[1] == 0xd8) {
        // Two decoders of a JPEG may differ in a pixel's last bits: only its
        // size is recorded.
        Checksum unused;
        const Error err = describeImage(data, line, unused);
        line += ", JPEG";
        return err;
    }
    reluva::image::Image image;
    factor5::PixelLayout layout;
    if (Error err = factor5::parsePicture(data, image, layout))
        return err;
    sum.add(image.rgba);
    line = sizeText(image) + format(", format %d, flags %02x", int(layout.code), layout.flags);
    return Error::success();
}

Error describeSprites(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<factor5::NamedPicture> sprites;
    if (Error err = factor5::parseSprites(data, sprites))
        return err;
    for (const auto &sprite : sprites) {
        sum.add(sprite.image.rgba);
        sum.add(sprite.name);
    }
    line = format("%zu of %dx%d, format %d, flags %02x", sprites.size(), sprites[0].image.w, sprites[0].image.h,
                  int(sprites[0].layout.code), sprites[0].layout.flags);
    return Error::success();
}

Error describeBitmap(const Bytes &data, std::string &line, Checksum &sum) {
    reluva::image::Image image;
    if (Error err = factor5::parseBitmap(data, image))
        return err;
    sum.add(image.rgba);
    line = sizeText(image);
    return Error::success();
}

Error describePalette(const Bytes &data, std::string &line, Checksum &sum) {
    if (data.empty() || data.size() % 4 != 0)
        return Error::fail("Not a palette");
    sum.add(data);
    line = format("%zu colours", data.size() / 4);
    return Error::success();
}

Error describeMaterials(const Bytes &data, std::string &line, Checksum &sum) {
    factor5::MaterialSet set;
    if (Error err = factor5::parseMaterials(data, set))
        return err;
    for (const auto &material : set.materials) {
        sum.add(material.name);
        sum.add(&material.texture, sizeof(material.texture));
    }
    for (const auto &texture : set.textures) {
        sum.add(texture.name);
        sum.add(texture.image.rgba);
    }
    line = format("%zu materials, %zu textures", set.materials.size(), set.textures.size());
    return Error::success();
}

Error describeModels(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<factor5::Model> models;
    if (Error err = factor5::parseModels(data, models))
        return err;
    size_t nodes = 0;
    size_t meshes = 0;
    size_t vertices = 0;
    size_t faces = 0;
    size_t points = 0;
    for (const auto &model : models) {
        sum.add(model.name);
        nodes += model.nodes.size();
        points += model.points.size();
        for (const auto &node : model.nodes) {
            sum.add(node.name);
            sum.add(node.pivot.data(), sizeof(node.pivot));
            sum.add(node.shift.data(), sizeof(node.shift));
            sum.add(node.rotation.data(), sizeof(node.rotation));
            meshes += node.meshes.size();
            for (const auto &mesh : node.meshes) {
                sum.add(mesh.vertices);
                sum.add(mesh.normals);
                vertices += mesh.vertices.size();
                faces += mesh.faces.size();
                for (const auto &face : mesh.faces) {
                    sum.add(&face.flags, sizeof(face.flags));
                    sum.add(&face.material, sizeof(face.material));
                    sum.add(face.vertices.data(), sizeof(face.vertices));
                    sum.add(face.normals.data(), sizeof(face.normals));
                    sum.add(face.colors.data(), sizeof(face.colors));
                    sum.add(face.uv.data(), sizeof(face.uv));
                }
            }
        }
    }
    line = format("%zu models, %zu nodes, %zu meshes, %zu vertices, %zu faces, %zu points", models.size(), nodes,
                  meshes, vertices, faces, points);
    return Error::success();
}

Error describeLandscape(const Bytes &data, std::string &line, Checksum &sum) {
    factor5::Landscape land;
    if (Error err = factor5::parseLandscape(data, land))
        return err;
    sum.add(land.map);
    size_t wrong = 0;
    for (const auto &tile : land.tiles) {
        sum.add(&tile.texture, sizeof(tile.texture));
        sum.add(tile.heights.data(), tile.heights.size());
        const auto [low, high] = std::minmax_element(tile.heights.begin(), tile.heights.end());
        wrong += *low != tile.low || *high != tile.high;
    }
    line = format("%dx%d tiles, %zu different, %d textures, %zu lights", land.w, land.h, land.tiles.size(),
                  land.textures, land.lights.size());
    return wrong ? Error::fail("The lowest and highest heights don't match the tiles'") : Error::success();
}

Error describeTextureList(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<uint32_t> list;
    if (Error err = factor5::parseTextureList(data, list))
        return err;
    sum.add(list);
    line = format("%zu textures", list.size());
    return Error::success();
}

Error describeLandscapeTextures(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<reluva::image::Image> textures;
    if (Error err = factor5::parseLandscapeTextures(data, textures))
        return err;
    for (const auto &texture : textures)
        sum.add(texture.rgba);
    line = format("%zu of %s", textures.size(), sizeText(textures[0]).c_str());
    return Error::success();
}

Error describeSampleList(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<factor5::Sample> samples;
    if (Error err = factor5::parseSampleList(data, samples))
        return err;
    size_t looped = 0;
    for (const auto &sample : samples) {
        sum.add(&sample.offset, sizeof(sample.offset));
        sum.add(&sample.rate, sizeof(sample.rate));
        looped += sample.loopFrames != 0;
    }
    line = format("%zu samples, %zu looped", samples.size(), looped);
    return Error::success();
}

Error describeSong(const Bytes &data, std::string &line, Checksum &sum) {
    factor5::Song song;
    if (Error err = factor5::parseSong(data, song))
        return err;
    size_t notes = 0;
    size_t controls = 0;
    size_t others = 0;
    for (const auto &pattern : song.patterns)
        for (const auto &event : pattern) {
            sum.add(&event.tick, sizeof(event.tick));
            sum.add(&event.length, sizeof(event.length));
            sum.add(&event.number, sizeof(event.number));
            sum.add(&event.value, sizeof(event.value));
            notes += event.kind == factor5::Song::Event::Kind::kNote;
            controls += event.kind == factor5::Song::Event::Kind::kControl;
            others += event.kind == factor5::Song::Event::Kind::kOther;
        }
    line = format("%zu tracks, %zu patterns, %zu notes, %zu controls, %zu others, %u beats a minute",
                  song.tracks.size(), song.patterns.size(), notes, controls, others, song.tempos[0].beats);
    return Error::success();
}

Error describeFrontEndSound(const Bytes &data, std::string &line, Checksum &sum) {
    reluva::audio::Sound sound;
    if (Error err = factor5::parseFrontEndSound(data, sound))
        return err;
    sum.add(sound.samples);
    line = format("%d Hz, %.2f s", sound.rate, double(sound.frames()) / sound.rate);
    return Error::success();
}

Error describeSpeech(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<factor5::SpeechClip> clips;
    if (Error err = factor5::parseSpeech(data, clips))
        return err;
    size_t empty = 0;
    size_t flagged = 0;
    double seconds = 0;
    for (const auto &clip : clips) {
        reluva::audio::Sound sound;
        if (Error err = factor5::readSpeech(clip, data, sound))
            return err;
        sum.add(sound.samples);
        seconds += double(sound.frames()) / std::max(1, sound.rate);
        empty += clip.size == 0;
        flagged += clip.flagged;
    }
    line = format("%zu clips, %zu of them empty, %zu flagged, %.0f s", clips.size(), empty, flagged, seconds);
    return Error::success();
}

Error describeRecording(const Bytes &data, std::string &line, Checksum &) {
    std::vector<factor5::RecordedFrame> frames;
    if (Error err = factor5::parseRecording(data, frames))
        return err;
    double seconds = 0;
    for (const auto &frame : frames)
        seconds += double(frame.seconds);
    line = format("%zu frames, %.1f s", frames.size(), seconds);
    return Error::success();
}

Error describeLevel(const Bytes &data, std::string &line, Checksum &sum) {
    factor5::Level level;
    if (Error err = factor5::parseLevel(data, level))
        return err;
    for (const auto &list : level.lists)
        for (const auto &record : list) {
            sum.add(&record.kind, sizeof(record.kind));
            sum.add(record.name);
            sum.add(record.position.data(), sizeof(record.position));
            sum.add(record.rotation.data(), sizeof(record.rotation));
            sum.add(record.scale.data(), sizeof(record.scale));
        }
    for (const auto &path : level.paths) {
        sum.add(path.points);
        sum.add(path.knots);
    }
    using List = factor5::Level::List;
    line = format("%zu objects, %zu places, %zu paths, %zu boxes, %zu spheres", level.of(List::kObjects).size(),
                  level.of(List::kPlaces).size(), level.of(List::kPaths).size(), level.of(List::kBoxes).size(),
                  level.of(List::kSpheres).size());
    return Error::success();
}

Error describeMotion(const Bytes &data, std::string &line, Checksum &sum) {
    factor5::Motion motion;
    if (Error err = factor5::parseMotion(data, motion))
        return err;
    size_t keys = 0;
    size_t still = 0;
    for (const auto &part : motion.parts) {
        sum.add(part.times);
        sum.add(part.turns);
        sum.add(part.positions);
        keys += part.times.size();
        still += part.times.empty();
    }
    line = format("%zu parts, %zu still, %zu keys", motion.parts.size(), still, keys);
    return Error::success();
}

Error describeScript(const Bytes &data, std::string &line, Checksum &sum) {
    factor5::MissionScript script;
    if (Error err = factor5::parseMissionScript(data, script))
        return err;
    sum.add(script.name);
    for (const auto &symbol : script.symbols) {
        sum.add(symbol.name);
        sum.add(&symbol.offset, sizeof(symbol.offset));
    }
    line =
        format("%zu bytes of program, %zu names; the program isn't read", script.program.size(), script.symbols.size());
    return Error::success();
}

Error describeMovie(const Bytes &data, std::string &line, Checksum &sum) {
    reluva::sanm::Decoder movie;
    if (!movie.load(data))
        return Error::fail("Not a movie Reluva reads");
    while (movie.decodeNextFrame())
        for (int y = 0; y < movie.height(); ++y)
            sum.add(movie.surface().row(y), size_t(movie.width()) * 4);
    line = format("%dx%d, %d pictures, %.1f a second", movie.width(), movie.height(), movie.frameCount(),
                  1e6 / movie.frameMicros());
    return movie.endOfVideo() ? Error::success() : Error::fail("A picture is damaged");
}

const std::map<FileKind, Describe> kReaders = {
    {FileKind::kText, describeText},
    {FileKind::kPicture, describePicture},
    {FileKind::kImage, describeImage},
    {FileKind::kSprites, describeSprites},
    {FileKind::kBitmap, describeBitmap},
    {FileKind::kPalette, describePalette},
    {FileKind::kMaterials, describeMaterials},
    {FileKind::kModels, describeModels},
    {FileKind::kLandscape, describeLandscape},
    {FileKind::kTextureList, describeTextureList},
    {FileKind::kLandscapeTextures, describeLandscapeTextures},
    {FileKind::kSampleList, describeSampleList},
    {FileKind::kSong, describeSong},
    {FileKind::kFrontEndSound, describeFrontEndSound},
    {FileKind::kSpeech, describeSpeech},
    {FileKind::kRecording, describeRecording},
    {FileKind::kLevelObjects, describeLevel},
    {FileKind::kMotion, describeMotion},
    {FileKind::kMissionScript, describeScript},
    {FileKind::kMovie, describeMovie},
};

// The samples need the list beside them to be read.
Error describeSamples(const factor5::GameFiles &files, const Bytes &data, std::string &line, Checksum &sum) {
    Bytes list;
    std::vector<factor5::Sample> samples;
    if (Error err = files.read("data/sound/sdir_SND", list))
        return err;
    if (Error err = factor5::parseSampleList(list, samples))
        return err;
    size_t frames = 0;
    for (const auto &sample : samples) {
        reluva::audio::Sound sound;
        if (Error err = factor5::readSample(sample, data, sound))
            return err;
        sum.add(sound.samples);
        frames += sound.frames();
    }
    line = format("%zu samples, %zu frames", samples.size(), frames);
    return Error::success();
}

bool openFiles(const char *install, factor5::GameFiles &files) {
    if (Error err = files.open(install)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

// Every file in the archives, a line each (-q: only the failures), and a
// count of each kind (-hash: with its checksum).
int cmdFormats(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool factor5 formats <install> [-q] [-hash]\n");
        return 2;
    }
    bool quiet = false;
    bool hash = false;
    for (int i = 3; i < argc; ++i) {
        quiet |= std::string(argv[i]) == "-q";
        hash |= std::string(argv[i]) == "-hash";
    }
    factor5::GameFiles files;
    if (!openFiles(argv[2], files))
        return 1;
    struct Count {
        int read = 0;
        int failed = 0;
        int left = 0;
        Checksum sum;
    };
    std::map<FileKind, Count> counts;
    for (const factor5::GameFile &file : files.files()) {
        Count &count = counts[file.kind];
        const auto reader = kReaders.find(file.kind);
        if (reader == kReaders.end() && file.kind != FileKind::kSamples) {
            ++count.left;
            if (!quiet)
                std::printf("%s: %s, not read\n", file.name.c_str(), kindName(file.kind));
            continue;
        }
        Bytes data;
        std::string line;
        Error err = file.archive->read(file.name, data);
        if (!err)
            err = file.kind == FileKind::kSamples ? describeSamples(files, data, line, count.sum)
                                                  : reader->second(data, line, count.sum);
        count.sum.add(line);
        ++(err ? count.failed : count.read);
        if (err)
            std::printf("%s: %s, FAILED: %s\n", file.name.c_str(), kindName(file.kind), err.message.c_str());
        else if (!quiet)
            std::printf("%s: %s, %s\n", file.name.c_str(), kindName(file.kind), line.c_str());
    }
    int read = 0;
    int failed = 0;
    int left = 0;
    for (const auto &[kind, count] : counts) {
        read += count.read;
        failed += count.failed;
        left += count.left;
        if (count.left)
            std::printf("%s: %d not read\n", kindName(kind), count.left);
        else if (hash)
            std::printf("%s: %d read, %d failed, checksum %016llx\n", kindName(kind), count.read, count.failed,
                        static_cast<unsigned long long>(count.sum.hash));
        else
            std::printf("%s: %d read, %d failed\n", kindName(kind), count.read, count.failed);
    }
    std::printf("all: %d read, %d failed, %d of kinds not read\n", read, failed, left);
    return failed ? 1 : 0;
}

// A file as it's stored.
int cmdExtract(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool factor5 extract <install> <file> <out>\n");
        return 2;
    }
    factor5::GameFiles files;
    if (!openFiles(argv[2], files))
        return 1;
    Bytes data;
    if (Error err = files.read(argv[3], data)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (!reluva::writeFile(argv[4], data)) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    std::printf("%s: %zu bytes\n", argv[4], data.size());
    return 0;
}

const Commands
    kCommands("factor5",
              {
                  {"formats", "<install> [-q] [-hash]",
                   "read every file in the archives of a kind Reluva reads, and count the others (-hash: each kind's "
                   "decoded contents as a checksum)",
                   cmdFormats},
                  {"extract", "<install> <file> <out>", "copy a file out of the archives", cmdExtract},
              });

} // namespace
