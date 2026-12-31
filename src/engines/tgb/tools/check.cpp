// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Torque Game Builder commands that read a game's data: every
// file of it, or one picture or effect.

#include "audio/decode.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/tgb/formats/effect.h"
#include "engines/tgb/formats/font.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/formats/room.h"
#include "engines/tgb/formats/script.h"
#include "engines/tgb/script/compiler.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tgb;
using namespace reluva::tool;

uint32_t checksum(const std::vector<std::string> &lines) {
    uint32_t crc = 0;
    for (const std::string &line : lines)
        crc = crc32(reinterpret_cast<const uint8_t *>(line.c_str()), line.size() + 1, crc);
    return crc;
}

uint32_t checksum(const image::Image &picture, uint32_t crc = 0) {
    return crc32(picture.rgba.data(), picture.rgba.size(), crc);
}

// What reading a file came to: what's in it, and a checksum of that.
struct Contents {
    std::string summary;
    uint32_t crc = 0;
};

using Key = std::optional<crypto::Key>;

Error checkScript(const std::vector<uint8_t> &file, const Key & /*key*/, Contents &out) {
    CompiledScript script;
    std::vector<Instruction> code;
    if (Error err = script.read(file))
        return err;
    if (Error err = script.takeApart(code))
        return err;
    out = {std::to_string(script.code().size()) + " codes, " + std::to_string(code.size()) + " operations",
           checksum(listScript(code))};
    return Error::success();
}

Error checkScriptText(const std::vector<uint8_t> &file, const Key & /*key*/, Contents &out) {
    const CompiledText compiled = compileScript({reinterpret_cast<const char *>(file.data()), file.size()});
    if (compiled.errorLine)
        return Error::fail("Not TorqueScript at line " + std::to_string(compiled.errorLine));
    std::vector<Instruction> code;
    if (Error err = compiled.script.takeApart(code))
        return err;
    out = {std::to_string(file.size()) + " bytes, " + std::to_string(code.size()) + " operations",
           checksum(listScript(code, compiled.script.lineMarks()))};
    return Error::success();
}

Error checkPicture(const std::vector<uint8_t> &file, const Key &key, Contents &out) {
    image::Image picture;
    if (Error err = decodePicture(file, key, picture))
        return err;
    out = {std::to_string(picture.w) + "x" + std::to_string(picture.h), checksum(picture)};
    return Error::success();
}

Error checkFont(const std::vector<uint8_t> &file, const Key & /*key*/, Contents &out) {
    Font font;
    if (Error err = font.read(file))
        return err;
    for (const image::Image &picture : font.pictures)
        out.crc = checksum(picture, out.crc);
    std::vector<std::string> letters;
    for (uint32_t n = 0; n < font.map.size(); n++)
        if (const Font::Letter *letter = font.letter(font.firstCharacter + n))
            letters.push_back(std::to_string(font.firstCharacter + n) + " " + std::to_string(letter->x) + " " +
                              std::to_string(letter->y) + " " + std::to_string(letter->width) + " " +
                              std::to_string(letter->height) + " " + std::to_string(letter->across) + " " +
                              std::to_string(letter->up) + " " + std::to_string(letter->advance));
    out.crc ^= checksum(letters);
    out.summary = font.name + " " + std::to_string(font.size) + ", " + std::to_string(letters.size()) + " letters";
    return Error::success();
}

Error checkEffect(const std::vector<uint8_t> &file, const Key & /*key*/, Contents &out) {
    Effect effect;
    if (Error err = effect.read(file))
        return err;
    out = {std::to_string(effect.emitters.size()) + " emitters", checksum(listEffect(effect))};
    return Error::success();
}

Error checkSound(const std::vector<uint8_t> &file, const Key & /*key*/, Contents &out) {
    audio::Sound sound;
    if (Error err = audio::decodeSound(file, sound))
        return err;
    for (const int16_t sample : sound.samples) {
        const uint8_t bytes[2] = {uint8_t(uint16_t(sample)), uint8_t(uint16_t(sample) >> 8)};
        out.crc = crc32(bytes, 2, out.crc);
    }
    out.summary = std::to_string(sound.rate) + " Hz, " + std::to_string(sound.channels) + " channels, " +
                  std::to_string(sound.frames()) + " samples";
    return Error::success();
}

Error checkText(const std::vector<uint8_t> &file, const Key & /*key*/, Contents &out) {
    if (std::find(file.begin(), file.end(), uint8_t(0)) != file.end())
        return Error::fail("Not text");
    out = {std::to_string(file.size()) + " bytes", crc32(file.data(), file.size())};
    return Error::success();
}

struct Kind {
    const char *name;
    std::vector<std::string> extensions;
    Error (*check)(const std::vector<uint8_t> &file, const Key &key, Contents &out);
};

const std::vector<Kind> &kinds() {
    static const std::vector<Kind> kKinds = {
        {"scripts", {".dso"}, checkScript},       {"pictures", {".xpng", ".png"}, checkPicture},
        {"fonts", {".uft"}, checkFont},           {"effects", {".eff"}, checkEffect},
        {"sounds", {".ogg", ".wav"}, checkSound}, {"script texts", {".cs"}, checkScriptText},
        {"texts", {".hfl", ".sav"}, checkText},
    };
    return kKinds;
}

const Kind *kindOf(const std::filesystem::path &path) {
    const std::string extension = fs::toLower(path.extension().string());
    for (const Kind &kind : kinds())
        if (std::count(kind.extensions.begin(), kind.extensions.end(), extension))
            return &kind;
    return nullptr;
}

// Every room, and that each sprite's picture is there; how many went wrong.
int checkRooms(const std::filesystem::path &game, bool all) {
    int failed = 0;
    size_t sprites = 0;
    const std::vector<std::string> names = roomNames(game);
    for (const std::string &name : names) {
        Room room;
        if (Error err = room.read(game, name)) {
            std::printf("room %s: %s\n", name.c_str(), err.message.c_str());
            failed++;
            continue;
        }
        if (all)
            std::printf("room %s: %zu sprites\n", name.c_str(), room.sprites.size());
        sprites += room.sprites.size();
        for (const Sprite &sprite : room.sprites)
            if (sprite.picture.empty() ||
                (!fs::findFile(game, sprite.picture + ".xpng") && !fs::findFile(game, sprite.picture + ".png"))) {
                std::printf("room %s: %s has no picture (%s)\n", name.c_str(), sprite.name.c_str(),
                            sprite.imageMap.c_str());
                failed++;
            }
    }
    std::printf("rooms: %zu read, with %zu sprites, %d wrong\n", names.size(), sprites, failed);
    return failed;
}

int cmdCheck(int argc, char **argv) {
    const bool all = argc == 4 && std::strcmp(argv[3], "-v") == 0;
    if (argc != 3 && !all) {
        std::fprintf(stderr, "usage: reluva-tool tgb check <game folder> [-v]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    crypto::Key found;
    Key key;
    if (Error err = findCipherKey(root, found))
        std::printf("%s\n", err.message.c_str());
    else
        key = found;

    std::vector<std::string> paths;
    std::error_code ec;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            paths.push_back(entry.path().lexically_relative(root).generic_string());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    std::stable_sort(paths.begin(), paths.end());

    int failed = 0;
    std::map<std::string, int> read;
    std::vector<std::string> unknown;
    for (const std::string &path : paths) {
        const Kind *kind = kindOf(path);
        if (!kind) {
            unknown.push_back(path);
            continue;
        }
        std::vector<uint8_t> file;
        Contents contents;
        const Error err =
            readFile(root / path, file) ? kind->check(file, key, contents) : Error::fail("The file can't be read");
        if (err) {
            std::printf("%s: %s\n", path.c_str(), err.message.c_str());
            failed++;
            continue;
        }
        read[kind->name]++;
        if (all)
            std::printf("%s: %s, %08x\n", path.c_str(), contents.summary.c_str(), unsigned(contents.crc));
    }
    failed += checkRooms(root, all);
    for (const Kind &kind : kinds())
        std::printf("%s: %d\n", kind.name, read[kind.name]);
    for (const std::string &path : unknown)
        std::printf("not a kind of file this reads: %s\n", path.c_str());
    std::printf("files read: %zu of %zu, %d wrong\n", paths.size() - unknown.size(), paths.size(), failed);
    return failed ? 1 : 0;
}

int cmdPicture(int argc, char **argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool tgb picture <game folder> <picture> <out.png>\n");
        return 2;
    }
    crypto::Key key;
    std::vector<uint8_t> file;
    image::Image picture;
    Error err = findCipherKey(argv[2], key);
    if (!err)
        err = readFile(argv[3], file) ? decodePicture(file, key, picture) : Error::fail("The picture can't be read");
    if (!err && !writeFile(argv[4], image::encodePng(picture)))
        err = Error::fail(std::string(argv[4]) + " can't be written");
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    return 0;
}

int cmdEffect(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool tgb effect <file.eff>\n");
        return 2;
    }
    std::vector<uint8_t> file;
    Effect effect;
    if (Error err = readFile(argv[2], file) ? effect.read(file) : Error::fail("The file can't be read")) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    for (const std::string &line : listEffect(effect))
        std::printf("%s\n", line.c_str());
    return 0;
}

const Commands kCommands("tgb",
                         {
                             {"check", "<game folder> [-v]",
                              "read every file of a game and every room, and name each that's wrong; -v prints what's "
                              "in each, with a checksum",
                              cmdCheck},
                             {"picture", "<game folder> <picture> <out.png>",
                              "write an encrypted picture as a PNG file", cmdPicture},
                             {"effect", "<file.eff>", "print a particle effect's emitters and graphs", cmdEffect},
                         });

} // namespace
