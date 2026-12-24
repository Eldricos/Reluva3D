// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's sweep of a Starfleet Academy game: every file read by its
// reader, and what came of it.

#include "audio/sound.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/stacademy/formats/definitions.h"
#include "engines/stacademy/formats/fonts.h"
#include "engines/stacademy/formats/masks.h"
#include "engines/stacademy/formats/palettes.h"
#include "engines/stacademy/formats/scripts.h"
#include "engines/stacademy/formats/sounds.h"
#include "engines/stacademy/formats/strings.h"
#include "engines/stacademy/formats/systems.h"
#include "engines/stacademy/game/object_model.h"
#include "image/image.h"
#include "image/pcx.h"
#include "video/flic.h"
#include "video/interplay_mve.h"

#include <atomic>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stacademy;
using namespace reluva::tool;

// What reading a kind of file came to, added up: numbers that change if
// anything is read otherwise.
struct Total {
    size_t files = 0;
    uint64_t parts = 0; // of whatever the kind has: samples, frames, triangles
    uint64_t sum = 0;   // over what was decoded
};

struct Result {
    Error error;
    std::string kind;
    uint64_t parts = 0;
    uint64_t sum = 0;
};

uint64_t sumOf(const void *data, size_t size, uint64_t sum = 0xcbf29ce484222325) {
    const auto *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; ++i)
        sum = (sum ^ p[i]) * 0x100000001b3; // FNV-1a
    return sum;
}

void addSamples(const std::vector<int16_t> &samples, Result &r) {
    r.sum = r.sum * 31 + sumOf(samples.data(), samples.size() * 2);
}

void checkFilm(const Bytes &data, Result &r) {
    mve::Decoder film;
    r.error = film.open(std::make_unique<MemoryReadStream>(data));
    while (!r.error && !film.endOfVideo()) {
        r.error = film.decodeNextFrame();
        if (r.error || film.endOfVideo())
            break;
        r.sum = r.sum * 31 + sumOf(film.picture().data(), film.picture().size());
        addSamples(film.takeAudio(), r);
    }
    r.parts = uint64_t(film.framesDecoded());
}

void checkFlic(const Bytes &data, Result &r) {
    flic::Decoder film;
    if (!film.load(std::make_unique<MemoryReadStream>(data))) {
        r.error = Error::fail("not a FLIC animation");
        return;
    }
    while (!film.endOfVideo()) {
        if (!film.decodeNextFrame()) {
            r.error = Error::fail("a frame that can't be read");
            break;
        }
        r.sum = r.sum * 31 + sumOf(film.surface().pixels.data(), film.surface().pixels.size());
    }
    r.parts = uint64_t(film.currentFrame() + 1);
}

void checkModel(const GameFiles &files, const std::string &name, Result &r) {
    ObjectModel model;
    r.error = loadObjectModel(files, name, 1, model);
    r.parts = model.triangles.size();
    r.sum = model.missing.size();
}

Result checkFile(const GameFiles &files, const std::string &name) {
    Result r;
    std::string extension = normalizeArchiveName(extensionOf(name));
    if (isFilmName(name))
        extension = "films (.mve)";
    r.kind = extension;
    Bytes data;
    if ((r.error = files.read(name, data)))
        return r;
    r.parts = data.size();
    if (extension == ".acm" || extension == ".scm") {
        audio::Sound sound;
        r.error = decodeGameSound(data.data(), data.size(), sound);
        r.parts = sound.samples.size();
        addSamples(sound.samples, r);
    } else if (extension == "films (.mve)") {
        checkFilm(data, r);
    } else if (extension == ".flc") {
        checkFlic(data, r);
    } else if (extension == ".pcx") {
        image::Image picture;
        r.error = image::decodePcx(data.data(), data.size(), picture);
        r.parts = uint64_t(picture.w) * uint64_t(picture.h);
        r.sum = sumOf(picture.rgba.data(), picture.rgba.size());
    } else if (extension == ".lws" || extension == ".lwo" || extension == ".lwb") {
        checkModel(files, name, r);
    } else if (extension == ".int" && isScript(data.data(), data.size())) {
        Script script;
        r.error = readScript(data.data(), data.size(), script);
        r.parts = script.ops.size();
        for (const std::string &line : disassemble(script))
            r.sum = r.sum * 31 + sumOf(line.data(), line.size());
    } else if (extension == ".sdb") {
        std::vector<std::string> strings;
        r.error = readStrings(data.data(), data.size(), strings);
        r.parts = strings.size();
        for (const std::string &text : strings)
            r.sum = r.sum * 31 + sumOf(text.data(), text.size());
    } else if (extension == ".sys") {
        StarSystem system;
        r.error = readSystem(data.data(), data.size(), system);
        r.parts = system.bodies.size();
    } else if (extension == ".aaf" || extension == ".fon") {
        Font font;
        r.error =
            extension == ".aaf" ? readAaf(data.data(), data.size(), font) : readFon(data.data(), data.size(), font);
        r.parts = font.glyphs.size();
        for (const Glyph &g : font.glyphs)
            r.sum = r.sum * 31 + sumOf(g.coverage.data(), g.coverage.size());
    } else if (extension == ".mra") {
        FilmMask mask;
        r.error = readMask(data.data(), data.size(), mask);
        r.parts = mask.frames.size();
        for (const std::vector<uint8_t> &frame : mask.frames)
            r.sum = r.sum * 31 + sumOf(frame.data(), frame.size());
    } else if (extension == ".pal") {
        std::array<Color, 256> colors;
        r.error = readPalette(data.data(), data.size(), colors);
        r.parts = colors.size();
    } else if (extension == ".shp" || extension == ".obj") {
        r.parts = readObjectDefinition(data.data(), data.size()).size();
    } else if (extension == ".sdf") {
        r.parts = readScreenDefinition(data.data(), data.size()).size();
    } else {
        r.sum = sumOf(data.data(), data.size());
        r.kind += " (unread)";
    }
    return r;
}

// The kinds of file with a reader, or all of them, read and counted.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stacademy check <game folder> [part]\n");
        return 2;
    }
    GameFiles files;
    if (Error e = files.open(argv[2])) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::vector<std::string> names;
    const std::string part = argc > 3 ? normalizeArchiveName(argv[3]) : "";
    for (const std::string &name : files.names())
        if (normalizeArchiveName(name).find(part) != std::string::npos)
            names.push_back(name);
    std::vector<Result> results(names.size());
    std::atomic<size_t> next{0};
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t)
        threads.emplace_back([&] {
            for (size_t i; (i = next++) < names.size();)
                results[i] = checkFile(files, names[i]);
        });
    for (std::thread &thread : threads)
        thread.join();
    std::map<std::string, Total> totals;
    int bad = 0;
    for (size_t i = 0; i < names.size(); ++i) {
        const Result &r = results[i];
        Total &total = totals[r.kind];
        ++total.files;
        total.parts += r.parts;
        total.sum = total.sum * 31 + r.sum;
        if (r.error) {
            std::printf("%s: %s\n", names[i].c_str(), r.error.message.c_str());
            ++bad;
        }
    }
    for (const auto &[kind, total] : totals)
        std::printf("%-14s %5zu files %10llu %016llx\n", kind.c_str(), total.files,
                    static_cast<unsigned long long>(total.parts), static_cast<unsigned long long>(total.sum));
    std::printf("%d can't be read\n", bad);
    return bad ? 1 : 0;
}

const Commands kCommands("stacademy",
                         {{"check", "<game folder> [part]",
                           "read every file, or those with `part` in their names, and count what's in them",
                           cmdCheck}});

} // namespace
