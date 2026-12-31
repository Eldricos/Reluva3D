// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's X-Wing commands for what the game's files hold.

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "engines/xwing/detection.h"
#include "engines/xwing/formats/fonts.h"
#include "engines/xwing/formats/mission.h"
#include "engines/xwing/formats/mission_words.h"
#include "engines/xwing/formats/model.h"
#include "engines/xwing/formats/music.h"
#include "engines/xwing/formats/pictures.h"
#include "engines/xwing/formats/text.h"
#include "engines/xwing/game_files.h"
#include "image/bmp.h"
#include "image/image.h"
#include "video/flic.h"
#include "video/sanm.h"

#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace xwing = reluva::xwing;

// A kind's decoded contents as a checksum (FNV-1a, 64 bits), its files in
// order: what changes when a reader does, with nothing of the game's own
// in it.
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
    void add(const std::string &text) { add(text.data(), text.size() + 1); }
};

using Bytes = std::vector<uint8_t>;

// What a file of one kind is, in a line, with what it decodes to beyond
// the line added to `sum`; an error if it can't be read.
using Describe = Error (*)(const Bytes &, std::string &, Checksum &sum);

std::string size(const reluva::image::Image &img) {
    return std::to_string(img.w) + "x" + std::to_string(img.h);
}

Error describeCbm(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<xwing::CbmFrame> frames;
    if (Error err = xwing::parseCbm(data, frames))
        return err;
    for (const xwing::CbmFrame &f : frames) {
        sum.add(f.picture.rgba);
        sum.add(size(f.picture) + " at " + std::to_string(f.left) + "," + std::to_string(f.top));
    }
    line = std::to_string(frames.size()) + " frames";
    if (!frames.empty())
        line += ", the first " + size(frames[0].picture);
    return Error::success();
}

Error describeDat(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<xwing::ResourcePicture> pictures;
    if (Error err = xwing::parseDat(data, pictures))
        return err;
    std::map<int, int> types;
    std::map<int, int> groups;
    for (const xwing::ResourcePicture &p : pictures) {
        sum.add(p.picture.rgba);
        sum.add(size(p.picture) + " " + std::to_string(p.group) + " " + std::to_string(p.number));
        ++types[p.type];
        ++groups[p.group];
    }
    line = std::to_string(pictures.size()) + " pictures in " + std::to_string(groups.size()) + " groups";
    for (const auto &[type, n] : types)
        line += ", " + std::to_string(n) + " of type " + std::to_string(type);
    return Error::success();
}

template<Error (*Parse)(const Bytes &, xwing::Font &)>
Error describeFont(const Bytes &data, std::string &line, Checksum &sum) {
    xwing::Font font;
    if (Error err = Parse(data, font))
        return err;
    int glyphs = 0;
    for (const xwing::Font::Glyph &g : font.glyphs) {
        sum.add(g.coverage);
        glyphs += g.w > 0;
    }
    line = std::to_string(glyphs) + " glyphs, " + std::to_string(font.height) + " high";
    return Error::success();
}

Error describeText(const Bytes &data, std::string &line, Checksum &sum) {
    xwing::TextFile text;
    if (Error err = xwing::parseText(data, text))
        return err;
    size_t named = 0;
    for (const xwing::TextFile::Line &l : text.lines) {
        sum.add(l.name);
        sum.add(l.text);
        named += !l.name.empty();
    }
    line = std::to_string(text.lines.size()) + " lines, " + std::to_string(named) + " of them named strings";
    return Error::success();
}

Error describeSubtitles(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<xwing::Subtitle> subtitles;
    if (Error err = xwing::parseSubtitles(data, subtitles))
        return err;
    for (const xwing::Subtitle &s : subtitles)
        sum.add(s.text);
    line = std::to_string(subtitles.size()) + " subtitles";
    return Error::success();
}

Error describeModel(const Bytes &data, std::string &line, Checksum &sum) {
    xwing::Model model;
    if (Error err = xwing::parseModel(data, model))
        return err;
    size_t faces = 0;
    size_t details = 0;
    for (const xwing::Model::Mesh &m : model.meshes) {
        sum.add(m.vertices);
        sum.add(m.texVertices);
        sum.add(m.normals);
        details += m.details.size();
        for (const xwing::Model::Detail &d : m.details)
            for (const xwing::Model::FaceGroup &g : d.groups) {
                sum.add(g.faces);
                sum.add(g.textures);
                faces += g.faces.size();
            }
    }
    for (const xwing::Model::Texture &t : model.textures) {
        sum.add(t.pixels);
        sum.add(t.alpha);
    }
    line = std::to_string(model.meshes.size()) + " meshes, " + std::to_string(details) + " shapes, " +
           std::to_string(faces) + " faces, " + std::to_string(model.textures.size()) + " textures";
    if (model.badFaces)
        line += ", " + std::to_string(model.badFaces) + " faces left out";
    if (model.missingTextures)
        line += ", " + std::to_string(model.missingTextures) + " textures missing";
    return Error::success();
}

Error describeMission(const Bytes &data, std::string &line, Checksum &sum) {
    xwing::Mission mission;
    if (Error err = xwing::parseMission(data, mission))
        return err;
    size_t orders = 0;
    size_t goals = 0;
    for (const xwing::Mission::Group &g : mission.groups) {
        sum.add(g.name + " " + std::to_string(g.craft) + " " + std::to_string(g.count));
        sum.add(describe(mission, g.arrival, g.eitherArrival, {}) + " " + std::to_string(g.arrivalDelay));
        sum.add(describe(mission, g.departure, {}) + " " + std::to_string(g.departureDelay));
        for (const xwing::Mission::Group::Goal &goal : g.goals)
            sum.add(describe(goal));
        for (const auto &region : g.orders)
            for (const xwing::Mission::Order &o : region) {
                sum.add(describe(mission, o, {}));
                orders += o.command != 0;
            }
        goals += g.goals.size();
    }
    for (const xwing::Mission::Message &m : mission.messages)
        sum.add(m.text + " " + describe(mission, m.when, m.either, {}) + " " + std::to_string(m.delay));
    for (const std::string &text : mission.briefings[0].texts)
        sum.add(text);
    sum.add(mission.description);
    sum.add(mission.debriefing);
    sum.add(mission.hints);
    for (const auto &team : mission.teamGoals) {
        for (const xwing::Mission::TeamGoal &goal : team)
            sum.add(describe(mission, goal.when, goal.either, {}) + " " + std::to_string(goal.points));
        goals += team.size();
    }
    for (const xwing::Mission::Briefing::Event &e : mission.briefings[0].events) {
        sum.add(std::to_string(e.time) + " " + std::to_string(e.what));
        sum.add(e.values);
    }
    line = std::to_string(mission.groups.size()) + " groups, " + std::to_string(orders) + " orders, " +
           std::to_string(goals) + " goals, " + std::to_string(mission.messages.size()) + " messages, " +
           std::to_string(mission.briefings[0].texts.size()) + " briefing texts, " +
           std::to_string(mission.briefings[0].events.size()) + " events";
    return Error::success();
}

Error describeSkirmish(const Bytes &data, std::string &line, Checksum &) {
    xwing::Skirmish skirmish;
    if (Error err = xwing::parseSkirmish(data, skirmish))
        return err;
    int used = 0;
    for (const xwing::Skirmish::Slot &s : skirmish.slots)
        used += s.craft != 0;
    line = "\"" + skirmish.name + "\", " + std::to_string(used) + " groups";
    return Error::success();
}

std::string describe(const reluva::audio::Sound &sound) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%d Hz, %d channel%s, %.2f s", sound.rate, sound.channels,
                  sound.channels == 1 ? "" : "s", double(sound.frames()) / sound.rate);
    return buf;
}

Error describeMusic(const Bytes &data, std::string &line, Checksum &sum) {
    xwing::Music music;
    if (Error err = xwing::parseMusic(data, music))
        return err;
    sum.add(music.sound.samples);
    line = describe(music.sound) + ", " + std::to_string(music.regions.size()) + " regions, " +
           std::to_string(music.jumps.size()) + " jumps";
    return Error::success();
}

Error describeWav(const Bytes &data, std::string &line, Checksum &sum) {
    reluva::audio::Sound sound;
    if (Error err = reluva::audio::decodeWav(data, sound))
        return err;
    sum.add(sound.samples);
    line = describe(sound);
    return Error::success();
}

Error describeBmp(const Bytes &data, std::string &line, Checksum &sum) {
    reluva::image::Bitmap bitmap;
    if (Error err = reluva::image::decodeBmp(data, bitmap))
        return err;
    sum.add(bitmap.surface.pixels);
    line = std::to_string(bitmap.surface.w) + "x" + std::to_string(bitmap.surface.h);
    return Error::success();
}

Error describeFlic(const Bytes &data, std::string &line, Checksum &sum) {
    // One file has the name of an animation, and Animator's settings in it.
    if (data.size() > 6 && data[4] == 0x01 && data[5] == 0x97) {
        line = "not an animation";
        return Error::success();
    }
    reluva::flic::Decoder flic;
    if (!flic.load(std::make_unique<reluva::MemoryReadStream>(data)))
        return Error::fail("not a FLIC animation");
    while (!flic.endOfVideo()) {
        if (!flic.decodeNextFrame())
            return Error::fail("frame " + std::to_string(flic.currentFrame() + 1) + " doesn't decode");
        sum.add(flic.surface().pixels);
    }
    line = std::to_string(flic.width()) + "x" + std::to_string(flic.height()) + ", " +
           std::to_string(flic.frameCount()) + " frames";
    return Error::success();
}

const std::map<std::string, Describe> kKinds = {
    {".abp", describeFont<xwing::parseAbp>},
    {".bmp", describeBmp},
    {".cbm", describeCbm},
    {".dat", describeDat},
    {".flc", describeFlic},
    {".fnt", describeFont<xwing::parseFnt>},
    {".imc", describeMusic},
    {".lst", describeText},
    {".opt", describeModel},
    {".skm", describeSkirmish},
    {".sub", describeSubtitles},
    {".tie", describeMission},
    {".txt", describeText},
    {".wav", describeWav},
};

// Every file of the kinds Reluva reads, in the install and on its CDs, a
// line each (-q: only the failures), and a count of each kind (-hash: with
// its checksum). `-only .opt` reads one kind.
int cmdFormats(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool xwing formats <install> [-q] [-hash] [-only .ext]\n");
        return 2;
    }
    bool quiet = false;
    bool hash = false;
    std::string only;
    for (int i = 3; i < argc; ++i) {
        const std::string arg = argv[i];
        quiet |= arg == "-q";
        hash |= arg == "-hash";
        if (arg == "-only" && i + 1 < argc)
            only = reluva::fs::toLower(argv[++i]);
    }
    const std::vector<xwing::GameFile> files = xwing::findGameFiles(argv[2]);
    int failures = 0;
    for (const auto &[extension, describe] : kKinds) {
        if (!only.empty() && only != extension)
            continue;
        Checksum sum;
        int read = 0;
        int failed = 0;
        for (const xwing::GameFile &file : xwing::filesEnding(files, extension)) {
            Bytes data;
            std::string line;
            const Error err = reluva::readFile(file.path, data) ? describe(data, line, sum)
                                                                : Error::fail("can't be read from the disk");
            ++(err ? failed : read);
            if (err)
                std::printf("%s: FAILED: %s\n", file.name.c_str(), err.message.c_str());
            else if (!quiet)
                std::printf("%s: %s\n", file.name.c_str(), line.c_str());
            sum.add(line);
        }
        std::printf("%s: %d read, %d failed", extension.c_str(), read, failed);
        if (hash)
            std::printf(", checksum %016llx", static_cast<unsigned long long>(sum.hash));
        std::printf("\n");
        failures += failed;
    }
    return failures ? 1 : 0;
}

// Every movie of the install and its CDs, a line each; with -all every
// frame decoded, and a checksum of its pictures and sound.
int cmdMovies(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool xwing movies <install> [-all] [-only name]\n");
        return 2;
    }
    bool all = false;
    std::string only;
    for (int i = 3; i < argc; ++i) {
        const std::string arg = argv[i];
        all |= arg == "-all";
        if (arg == "-only" && i + 1 < argc)
            only = reluva::fs::toLower(argv[++i]);
    }
    int failures = 0;
    for (const xwing::GameFile &file : xwing::filesEnding(xwing::findGameFiles(argv[2]), ".snm")) {
        if (reluva::fs::toLower(file.name).find(only) == std::string::npos)
            continue;
        reluva::sanm::Decoder movie;
        if (!movie.open(file.path)) {
            std::printf("%s: FAILED: not a movie, or cut short\n", file.name.c_str());
            ++failures;
            continue;
        }
        std::printf("%s: %dx%d, %d frames, %.1f s, %d Hz %s", file.name.c_str(), movie.width(), movie.height(),
                    movie.frameCount(), movie.frameCount() * double(movie.frameMicros()) / 1e6, movie.audioRate(),
                    movie.audioStereo() ? "stereo" : "mono");
        if (all) {
            Checksum sum;
            size_t samples = 0;
            bool good = true;
            while (good && !movie.endOfVideo()) {
                good = movie.decodeNextFrame();
                sum.add(movie.surface().pixels);
                const std::vector<int16_t> sound = movie.takeAudio();
                sum.add(sound);
                samples += sound.size();
            }
            if (good)
                std::printf(", %zu samples, checksum %016llx", samples, static_cast<unsigned long long>(sum.hash));
            else
                std::printf(": FAILED: frame %d doesn't decode", movie.currentFrame());
            failures += !good;
        }
        std::printf("\n");
    }
    return failures ? 1 : 0;
}

// The launcher's Verify Game Files.
int cmdVerify(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool xwing verify <install>\n");
        return 2;
    }
    if (const Error err = reluva::findEngine("xwing")->verifyGameFiles(xwing::kXwa, argv[2])) {
        std::printf("%s\n", err.message.c_str());
        return 1;
    }
    std::printf("every file is there and whole\n");
    return 0;
}

const Commands kCommands("xwing",
                         {
                             {"formats", "<install> [-q] [-hash] [-only .ext]",
                              "read every picture, font, text, model, mission, skirmish, piece of music, sound and "
                              "animation of the game's (-hash: each kind's decoded contents as a checksum)",
                              cmdFormats},
                             {"movies", "<install> [-all] [-only name]",
                              "the movies in the install and on its CDs (-all: every frame decoded, with a checksum)",
                              cmdMovies},
                             {"verify", "<install>", "the launcher's Verify Game Files", cmdVerify},
                         });

} // namespace
