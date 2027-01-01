// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's commands for Galaxy Angel's data: its archives' entries, and
// its scenes, movies and battles, and its movies decoded.

#include "audio/mp3.h"
#include "audio/wav.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/parallel.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/x_file.h"
#include "devtools/tool.h"
#include "engines/ikusa/galaxyangel/describe.h"
#include "engines/ikusa/galaxyangel/formats/movie.h"
#include "engines/ikusa/galaxyangel/formats/picture.h"
#include "engines/ikusa/galaxyangel/game_data.h"
#include "engines/ikusa/galaxyangel/release.h"
#include "image/image.h"
#include "video/mpeg1_film.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;
using namespace reluva::tool;

int failed(const Error &e) {
    std::fprintf(stderr, "%s\n", e.message.c_str());
    return 1;
}

int usage(const char *line) {
    std::fprintf(stderr, "usage: reluva-tool ikusa %s\n", line);
    return 2;
}

// Reads an entry as far as Reluva can: what's wrong with it, if anything.
Error check(const std::vector<uint8_t> &data) {
    switch (kindOf(data)) {
    case EntryKind::kTable: {
        Table table;
        return readTable(data, table);
    }
    case EntryKind::kScript:
        for (const Statement &s : readScript({reinterpret_cast<const char *>(data.data()), data.size()}))
            if (s.kind == Statement::Kind::kUnknown)
                return Error::fail(text::format("line %d isn't understood: ", s.line) + s.name);
        return Error::success();
    case EntryKind::kPicture: {
        Picture picture;
        return readPicture(data, picture);
    }
    case EntryKind::kAnimation: {
        Animation animation;
        return readAnimation(data, animation);
    }
    case EntryKind::kSound: {
        audio::Sound sound;
        return audio::decodeWav(data, sound);
    }
    case EntryKind::kBitmap: {
        image::Image image;
        return image::decode(data, image);
    }
    case EntryKind::kModel: {
        std::vector<std::shared_ptr<xfile::Object>> objects;
        return xfile::read(data.data(), data.size(), objects);
    }
    default:
        return Error::success();
    }
}

// Every entry of every archive, or one's, read and decoded.
int cmdArchives(int argc, char **argv) {
    if (argc < 3)
        return usage("archives <game folder> [archive]");
    GameData data;
    if (Error e = data.open(argv[2]))
        return failed(e);
    bool good = true;
    for (const GameData::Archive &archive : data.archives()) {
        if (argc > 3 && &archive != data.archive(argv[3]))
            continue;
        const std::vector<Pak::Entry> &entries = archive.pak.entries();
        std::vector<EntryKind> kinds(entries.size());
        std::vector<Error> errors(entries.size());
        parallelFor(entries.size(), [&](size_t i) {
            std::vector<uint8_t> bytes;
            errors[i] = archive.pak.read(entries[i], bytes);
            if (errors[i])
                return;
            kinds[i] = kindOf(bytes);
            errors[i] = check(bytes);
        });
        std::map<std::string, int> counts;
        size_t named = 0;
        for (size_t i = 0; i < entries.size(); ++i) {
            ++counts[kindName(kinds[i])];
            named += archive.names[i].empty() ? 0 : 1;
            if (errors[i]) {
                std::printf("%s+%s: %s\n", archive.name.c_str(), archive.label(i).c_str(), errors[i].message.c_str());
                good = false;
            }
        }
        std::printf("%s: %zu entries, %zu with a name:", archive.name.c_str(), entries.size(), named);
        const char *before = " ";
        for (const auto &[kind, count] : counts) {
            std::printf("%s%d %s", before, count, kind.c_str());
            before = ", ";
        }
        std::printf("\n");
    }
    std::printf("%s\n", good ? "every entry read whole" : "some entries weren't read");
    return good ? 0 : 1;
}

int cmdList(int argc, char **argv) {
    if (argc < 4)
        return usage("list <game folder> <archive>");
    GameData data;
    if (Error e = data.open(argv[2]))
        return failed(e);
    const GameData::Archive *archive = data.archive(argv[3]);
    if (!archive)
        return failed(Error::fail(std::string("no archive ") + argv[3]));
    for (size_t i = 0; i < archive->names.size(); ++i) {
        const Pak::Entry &entry = archive->pak.entries()[i];
        std::vector<uint8_t> bytes;
        if (Error e = archive->pak.read(entry, bytes))
            return failed(e);
        std::printf("%08x %9zu  %-11s %s\n", entry.id, bytes.size(), kindName(kindOf(bytes)),
                    archive->names[i].c_str());
    }
    return 0;
}

int cmdShow(int argc, char **argv) {
    if (argc < 4)
        return usage("show <game folder> <archive+entry>");
    GameData data;
    std::vector<uint8_t> bytes;
    if (Error e = data.open(argv[2]))
        return failed(e);
    if (Error e = data.read(argv[3], bytes))
        return failed(e);
    for (const std::string &line : describe(bytes))
        std::printf("%s\n", line.c_str());
    return 0;
}

int cmdExtract(int argc, char **argv) {
    if (argc < 5)
        return usage("extract <game folder> <archive+entry> <out>");
    GameData data;
    std::vector<uint8_t> bytes;
    if (Error e = data.open(argv[2]))
        return failed(e);
    if (Error e = data.read(argv[3], bytes))
        return failed(e);
    if (text::hasSuffixIgnoreCase(argv[4], ".png")) {
        Picture picture;
        if (kindOf(bytes) == EntryKind::kBitmap) {
            picture.frames.emplace_back();
            if (Error e = image::decode(bytes, picture.frames.front()))
                return failed(e);
        } else if (Error e = readPicture(bytes, picture)) {
            return failed(e);
        }
        if (picture.frames.empty())
            return failed(Error::fail("the picture has no frames"));
        bytes = image::encodePng(picture.frames.front());
    }
    if (!writeFile(argv[4], bytes))
        return failed(Error::fail(std::string("can't write ") + argv[4]));
    return 0;
}

int cmdScenes(int argc, char **argv) {
    if (argc < 3)
        return usage("scenes <game folder> [block]");
    GameData data;
    if (Error e = data.open(argv[2]))
        return failed(e);
    int texts = 0;
    int voices = 0;
    int lost = 0;
    for (const GameData::Scene &scene : data.scenes()) {
        if (argc > 3) {
            if (text::equalsIgnoreCase(scene.block, argv[3]))
                for (const std::string &line : describe(data, scene))
                    std::printf("%s\n", line.c_str());
            continue;
        }
        texts += scene.texts;
        voices += scene.voices;
        lost += scene.reached ? 0 : 1;
        std::printf("%s %s: %d texts, %d choices, %d voices", scene.block.c_str(),
                    data.scripts()[scene.script].name.c_str(), scene.texts, scene.choices, scene.voices);
        for (const int movie : scene.movies)
            std::printf(", movie %d", movie);
        for (const int battle : scene.battles)
            std::printf(", battle %x", unsigned(battle));
        if (!scene.places.empty())
            std::printf(", %zu places on the map", scene.places.size());
        std::printf("%s; to %s\n", scene.reached ? "" : ", nothing found leads to it", joined(scene.next).c_str());
    }
    if (argc <= 3)
        std::printf("%zu scenes, %zu scripts, %d texts, %d voices; nothing found leads to %d\n", data.scenes().size(),
                    data.scripts().size(), texts, voices, lost);
    return 0;
}

int cmdMovies(int argc, char **argv) {
    if (argc < 3)
        return usage("movies <game folder>");
    GameData data;
    if (Error e = data.open(argv[2]))
        return failed(e);
    for (const GameData::Movie &movie : data.movies())
        std::printf("%d %s%s: %s\n", movie.number, movie.file.c_str(), movie.there ? "" : ", missing",
                    joined(movie.scenes).c_str());
    std::printf("%zu movies\n", data.movies().size());
    return 0;
}

Error openMovie(const std::filesystem::path &game, const GameData::Movie &movie, mpeg1::Film &film) {
    const auto path = fs::findFile(game, std::string(kDataFolder) + movie.file);
    std::vector<uint8_t> file;
    if (!path || !readFile(*path, file))
        return Error::fail("it can't be read");
    restoreMovie(file);
    return film.open(std::move(file));
}

// A movie decoded whole: what it is, with checksums of its pictures and its sound.
Error decodeMovie(const std::filesystem::path &game, const GameData::Movie &movie, std::string &out) {
    mpeg1::Film film;
    if (Error e = openMovie(game, movie, film))
        return e;
    Md5 pictures;
    for (int i = 0; i < film.frames(); ++i) {
        if (!film.decode(i))
            return Error::fail(text::format("picture %d can't be decoded", i));
        for (const std::vector<uint8_t> &plane : film.planes().samples)
            pictures.update(plane.data(), plane.size());
    }
    out =
        text::format("%d x %d, %d pictures of %.2f ms, ", film.width(), film.height(), film.frames(), film.frameMs()) +
        pictures.hexDigest();
    if (!film.sound())
        return Error::fail("it has no sound");
    audio::Sound sound;
    if (Error e = audio::decodeMp3(*film.sound(), sound))
        return e;
    Md5 samples;
    samples.update(sound.samples.data(), sound.samples.size() * sizeof(int16_t));
    out += text::format("; sound %d Hz, %d channels, %.3f s, ", sound.rate, sound.channels,
                        double(sound.frames()) / sound.rate) +
           samples.hexDigest();
    return Error::success();
}

int cmdFilms(int argc, char **argv) {
    if (argc != 3 && argc != 6)
        return usage("films <game folder> [number picture out.png]");
    GameData data;
    if (Error e = data.open(argv[2]))
        return failed(e);
    const std::vector<GameData::Movie> &movies = data.movies();
    if (argc == 6) {
        const auto movie = std::find_if(movies.begin(), movies.end(),
                                        [&](const GameData::Movie &m) { return m.number == std::atoi(argv[3]); });
        if (movie == movies.end())
            return failed(Error::fail(std::string("no movie ") + argv[3]));
        mpeg1::Film film;
        if (Error e = openMovie(argv[2], *movie, film))
            return failed(e);
        if (!film.decode(std::atoi(argv[4])))
            return failed(Error::fail(std::string("no picture ") + argv[4]));
        Surface picture;
        mpeg1::toSurface(film.planes(), film.width(), film.height(), picture);
        image::Image image;
        image.w = picture.w;
        image.h = picture.h;
        for (int y = 0; y < picture.h; ++y)
            image.rgba.insert(image.rgba.end(), picture.row(y), picture.row(y) + size_t(picture.w) * 4);
        if (!writeFile(argv[5], image::encodePng(image)))
            return failed(Error::fail(std::string("can't write ") + argv[5]));
        return 0;
    }
    std::vector<std::string> lines(movies.size());
    std::vector<Error> errors(movies.size());
    parallelFor(movies.size(), [&](size_t i) { errors[i] = decodeMovie(argv[2], movies[i], lines[i]); });
    bool good = true;
    for (size_t i = 0; i < movies.size(); ++i) {
        std::printf("%d %s: %s\n", movies[i].number, movies[i].file.c_str(),
                    errors[i] ? errors[i].message.c_str() : lines[i].c_str());
        good = good && !errors[i];
    }
    std::printf("%s\n", good ? "every movie decoded whole" : "some movies weren't decoded");
    return good ? 0 : 1;
}

int cmdBattles(int argc, char **argv) {
    if (argc < 3)
        return usage("battles <game folder>");
    GameData data;
    if (Error e = data.open(argv[2]))
        return failed(e);
    for (const GameData::Battle &battle : data.battles())
        std::printf("%x %s: %d friends, %d enemies, %d others, %s; from %s; won by %s; lost by %s\n",
                    unsigned(battle.number), battle.table.c_str(), battle.friends, battle.enemies, battle.others,
                    battle.music.c_str(), joined(battle.scenes).c_str(), joined(battle.toWin).c_str(),
                    joined(battle.toLose).c_str());
    std::printf("%zu battles\n", data.battles().size());
    return 0;
}

const Commands kCommands(
    "ikusa",
    {
        {"archives", "<game folder> [archive]",
         "read and decode every entry of Galaxy Angel's archives, or of one, and count what's there", cmdArchives},
        {"list", "<game folder> <archive>", "list an archive's entries: id, size unpacked, kind and name", cmdList},
        {"show", "<game folder> <archive+entry>",
         "print an entry as text: a table or script whole, the rest by their parts (gadat000+title.tbl, or its id for "
         "its name)",
         cmdShow},
        {"extract", "<game folder> <archive+entry> <out>",
         "write an entry out, unpacked, or a picture as a PNG if <out> ends in .png", cmdExtract},
        {"scenes", "<game folder> [block]",
         "list the story's scenes, with what each shows and leads to, or print one's text", cmdScenes},
        {"movies", "<game folder>", "list the movies, and the scenes that show them", cmdMovies},
        {"films", "<game folder> [number picture out.png]",
         "decode every movie, with checksums of its pictures and sound, or write one picture of one as a PNG",
         cmdFilms},
        {"battles", "<game folder>", "list the battles, and the scenes that start them", cmdBattles},
    });

} // namespace
