// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Director command that reads all there is in a title's
// movies and casts.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/director/formats/bitmap.h"
#include "engines/director/formats/field.h"
#include "engines/director/formats/movie.h"
#include "engines/director/formats/score.h"
#include "engines/director/formats/script.h"
#include "engines/director/formats/sound.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::director;

/** What was read: how much, and a checksum of it (FNV-1a, 64 bits). */
struct Contents {
    size_t members = 0;
    size_t pictures = 0;
    size_t sounds = 0;
    size_t fields = 0;
    size_t loops = 0;
    size_t frames = 0;
    size_t sprites = 0;
    size_t handlers = 0;
    size_t instructions = 0;
    uint64_t sum = 0xcbf29ce484222325ull;

    void add(const uint8_t *data, size_t size) {
        for (size_t n = 0; n < size; n++)
            sum = (sum ^ data[n]) * 0x100000001b3ull;
    }
    void add(const std::string &text) { add(reinterpret_cast<const uint8_t *>(text.data()), text.size()); }
    // A byte at a time, so that every machine gives the same.
    void add(int64_t number) {
        for (int shift = 0; shift < 32; shift += 8) {
            const uint8_t byte = uint8_t(uint64_t(number) >> shift);
            add(&byte, 1);
        }
    }
    void add(MemberRef what) {
        add(what.cast);
        add(what.member);
    }
};

/** A file as it's read, with what can't be, and what it names that isn't there. */
struct Reading {
    Contents contents;
    std::vector<std::string> problems;
    std::vector<std::string> missing;

    void problem(const std::string &where, const Error &err) { problems.push_back(where + " " + err.message); }
};

void addScore(const Score &score, Contents &out) {
    out.frames += score.frames().size();
    for (const Frame &frame : score.frames()) {
        for (const MemberRef what : {frame.script, frame.transition, frame.sounds[0], frame.sounds[1], frame.palette})
            out.add(what);
        out.add(frame.tempo);
        for (const int part : {int(frame.wait.what), frame.wait.seconds, frame.wait.channel, frame.wait.cue})
            out.add(part);
        for (const Sprite &sprite : frame.sprites) {
            if (sprite.empty())
                continue;
            ++out.sprites;
            out.add(sprite.what);
            for (const int number : {int(sprite.ink), int(sprite.foreground), int(sprite.background), sprite.x,
                                     sprite.y, sprite.width, sprite.height, int(sprite.blend), int(sprite.blends())})
                out.add(number);
        }
    }
    for (const auto &[number, span] : score.spans())
        for (const Behavior &behavior : span.behaviors) {
            out.add(behavior.script);
            out.add(behavior.settings);
        }
}

/** Whether all of a film loop's pictures are there, in its own cast or in one it links from the same folder. */
bool hasPictures(const Score &loop, const std::filesystem::path &file, const Cast &cast) {
    std::vector<Cast> linked(cast.linked().size());
    for (size_t i = 0; i < linked.size(); ++i) {
        const std::string &made = cast.linked()[i];
        const std::string name = made.substr(made.find_last_of("\\/:") + 1);
        const auto found = fs::findFile(file.parent_path(), name.substr(0, name.find_last_of('.')) + ".cxt");
        if (!found || linked[i].open(*found))
            return false;
    }
    for (const Frame &frame : loop.frames())
        for (const Sprite &sprite : frame.sprites) {
            const bool isOwn = sprite.what.cast == -1;
            const bool isLinked = sprite.what.cast >= 0 && size_t(sprite.what.cast) < linked.size();
            const Cast *in = isOwn ? &cast : isLinked ? &linked[size_t(sprite.what.cast)] : nullptr;
            if (!sprite.empty() && (!in || !in->find(sprite.what.member)))
                return false;
        }
    return true;
}

/** @param isWhole Whether a film loop's pictures are all there. */
Error readMember(const std::filesystem::path &file, const Cast &cast, const Member &member, Contents &out,
                 bool &isWhole) {
    switch (member.kind) {
    case MemberKind::kBitmap: {
        Bitmap bitmap;
        Surface picture;
        if (Error err = readBitmap(member.details, cast.media(member, "BITD"), bitmap))
            return err;
        if (!toFullColor(bitmap, picture))
            return Error::fail("has a palette that isn't known, " + std::to_string(bitmap.palette));
        ++out.pictures;
        out.add(picture.pixels.data(), picture.pixels.size());
        break;
    }
    case MemberKind::kFilmLoop: {
        Score loop;
        if (Error err = loop.read(cast.media(member, "SCVW")))
            return err;
        ++out.loops;
        addScore(loop, out);
        isWhole = hasPictures(loop, file, cast);
        break;
    }
    case MemberKind::kField: {
        Field field;
        if (Error err = readField(cast.media(member, "STXT"), field))
            return err;
        ++out.fields;
        out.add(field.text);
        break;
    }
    case MemberKind::kSound: {
        audio::Sound sound;
        if (Error err = readSound(cast.media(member, "sndH"), cast.media(member, "sndS"), sound))
            return err;
        ++out.sounds;
        for (const int16_t sample : sound.samples) {
            const uint8_t bytes[] = {uint8_t(sample), uint8_t(uint16_t(sample) >> 8)};
            out.add(bytes, sizeof bytes);
        }
        break;
    }
    case MemberKind::kDigitalVideo:
        if (member.outside.empty())
            return Error::fail("doesn't say which film it is");
        out.add(member.outside);
        break;
    case MemberKind::kScript:
    case MemberKind::kTransition:
        break;
    default:
        return Error::fail("isn't read: " + kindName(member.kind));
    }
    return Error::success();
}

void readScripts(const Cast &cast, Reading &out) {
    ScriptList list;
    if (Error err = list.read(cast.file())) {
        out.problem("it", err);
        return;
    }
    for (const Script &script : list.scripts())
        for (const Handler &handler : script.handlers) {
            ++out.contents.handlers;
            out.contents.instructions += handler.code.size();
            for (const std::string &line : disassemble(list, script, handler)) {
                out.contents.add(line);
                if (line.find("  unknown ") != std::string::npos)
                    out.problems.push_back(handler.name + " has an instruction that isn't known: " + line);
            }
        }
    for (const Member &member : cast.members())
        if (member.script != 0 && !list.find(member.script))
            out.problems.push_back("member " + std::to_string(member.number) + " has a script that isn't there");
}

/** What a movie has that a cast alone hasn't: its score, and the casts it links. */
void readMovie(const std::filesystem::path &file, Reading &out) {
    Movie movie;
    if (Error err = movie.open(file)) {
        out.problem("it", err);
        return;
    }
    addScore(movie.score(), out.contents);
    for (const Label &label : movie.labels()) {
        out.contents.add(label.frame);
        out.contents.add(label.name);
    }
    const auto need = [&](const std::string &where, MemberRef what, MemberKind kind) {
        const Movie::Found found = movie.find(what);
        if (what.member != 0 && (!found.member || found.member->kind != kind))
            out.missing.push_back(where + " names a " + kindName(kind) + " that isn't there, " +
                                  std::to_string(what.cast) + ":" + std::to_string(what.member));
    };
    for (size_t i = 0; i < movie.score().frames().size(); ++i) {
        const Frame &frame = movie.score().frames()[i];
        const std::string where = "frame " + std::to_string(i + 1);
        need(where, frame.script, MemberKind::kScript);
        need(where, frame.transition, MemberKind::kTransition);
        for (const MemberRef sound : frame.sounds)
            need(where, sound, MemberKind::kSound);
        for (const Sprite &sprite : frame.sprites)
            if (!sprite.empty() && !movie.find(sprite.what).member)
                out.missing.push_back(where + " has a sprite whose member isn't there, " +
                                      std::to_string(sprite.what.cast) + ":" + std::to_string(sprite.what.member));
    }
    for (const auto &[number, span] : movie.score().spans())
        for (const Behavior &behavior : span.behaviors)
            need("frame " + std::to_string(span.first), behavior.script, MemberKind::kScript);
}

Reading readAll(const std::filesystem::path &file) {
    Reading out;
    Cast cast;
    if (Error err = cast.open(file)) {
        out.problem("it", err);
        return out;
    }
    for (const Member &member : cast.members()) {
        ++out.contents.members;
        out.contents.add(member.name);
        out.contents.add(member.details.data(), member.details.size());
        bool isWhole = true;
        const std::string where = "member " + std::to_string(member.number);
        if (Error err = readMember(file, cast, member, out.contents, isWhole))
            out.problem(where, err);
        if (!isWhole)
            out.missing.push_back(where + ", film loop " + member.name + ", names pictures that aren't there");
    }
    readScripts(cast, out);
    std::map<int, std::string> fonts;
    if (const uint32_t chunk = cast.file().find("Fmap"))
        if (Error err = readFonts(cast.file().data(chunk), fonts))
            out.problem("it", err);
    for (const auto &[number, name] : fonts)
        out.contents.add(name);
    if (!cast.file().isCast())
        readMovie(file, out);
    return out;
}

void print(const Contents &c) {
    std::printf("%zu members, %zu pictures, %zu sounds, %zu fields, %zu film loops, %zu frames, %zu sprites, "
                "%zu handlers, %zu instructions\n",
                c.members, c.pictures, c.sounds, c.fields, c.loops, c.frames, c.sprites, c.handlers, c.instructions);
}

int cmdCheck(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: reluva-tool director check <game folder> [-v]\n");
        return 2;
    }
    const std::filesystem::path folder(argv[2]);
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        const std::string extension = fs::toLower(entry.path().extension().string());
        if (extension == ".dxr" || extension == ".cxt" || extension == ".dir" || extension == ".cst")
            files.push_back(entry.path().filename());
    }
    // In the same order on every system.
    std::stable_sort(files.begin(), files.end(),
                     [](const auto &a, const auto &b) { return fs::toLower(a.string()) < fs::toLower(b.string()); });
    Contents all;
    size_t problems = 0;
    size_t missing = 0;
    for (const std::filesystem::path &file : files) {
        const Reading reading = readAll(folder / file);
        const Contents &c = reading.contents;
        problems += reading.problems.size();
        missing += reading.missing.size();
        for (const std::string &problem : reading.problems)
            std::printf("! %s: %s\n", file.string().c_str(), problem.c_str());
        for (const std::string &name : reading.missing)
            std::printf("? %s: %s\n", file.string().c_str(), name.c_str());
        if (argc == 4) {
            std::printf("%016llx %s: ", static_cast<unsigned long long>(c.sum), file.string().c_str());
            print(c);
        }
        all.members += c.members;
        all.pictures += c.pictures;
        all.sounds += c.sounds;
        all.fields += c.fields;
        all.loops += c.loops;
        all.frames += c.frames;
        all.sprites += c.sprites;
        all.handlers += c.handlers;
        all.instructions += c.instructions;
    }
    std::printf("%zu files read, %zu problems, %zu names of what isn't there: ", files.size(), problems, missing);
    print(all);
    return files.empty() || problems ? 1 : 0;
}

const tool::Commands kCommands("director", {
                                               {"check", "<game folder> [-v]",
                                                "read all of every movie and cast, and say what can't be (!) and what "
                                                "they name that isn't there (?); -v lists each file with a checksum",
                                                cmdCheck},
                                           });

} // namespace
