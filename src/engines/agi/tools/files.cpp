// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's AGI commands for a game's files.

#include "common/stream.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/agi/formats/code.h"
#include "engines/agi/formats/objects.h"
#include "engines/agi/formats/picture.h"
#include "engines/agi/formats/resources.h"
#include "engines/agi/formats/save.h"
#include "engines/agi/formats/sound.h"
#include "engines/agi/formats/view.h"
#include "engines/agi/formats/words.h"
#include "engines/agi/graphics/canvas.h"
#include "engines/agi/graphics/screen.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <optional>

namespace {

using namespace reluva;
using namespace reluva::agi;

int usage(const char *arguments) {
    std::fprintf(stderr, "usage: reluva-tool agi %s\n", arguments);
    return 2;
}

int failed(const std::string &what, const Error &err) {
    std::fprintf(stderr, "%s: %s\n", what.c_str(), err.message.c_str());
    return 1;
}

int cmdResources(int argc, char **argv) {
    if (argc < 3)
        return usage("resources <game folder>");
    Resources resources;
    if (const Error err = resources.open(argv[2]))
        return failed(argv[2], err);
    int damaged = 0;
    for (const ResourceType type : kResourceTypes) {
        size_t whole = 0;
        size_t bytes = 0;
        for (const ResourcePlace &place : resources.places(type)) {
            std::span<const uint8_t> data;
            if (const Error err = resources.find(type, place.number, data)) {
                std::printf("%s\n", err.message.c_str());
                ++damaged;
                continue;
            }
            std::printf("%-7s %3d  %s at %6u, %5zu bytes\n", resourceTypeName(type), place.number,
                        volumeName(place.volume).c_str(), unsigned(place.offset), data.size());
            ++whole;
            bytes += data.size();
        }
        std::printf("%s: %zu whole, %zu bytes\n", directoryName(type), whole, bytes);
    }
    std::printf("%d damaged\n", damaged);
    return damaged ? 1 : 0;
}

/** What `check` found: the lines it printed about files that aren't as they should be. */
struct Findings {
    int damaged = 0;
    int withMore = 0;

    void damage(const std::string &what, const Error &err) {
        std::printf("%s: %s\n", what.c_str(), err.message.c_str());
        ++damaged;
    }
    void size(const std::string &what, size_t read, size_t whole) {
        if (read >= whole)
            return;
        std::printf("%s: %zu of its %zu bytes belong to nothing in it\n", what.c_str(), whole - read, whole);
        ++withMore;
    }
};

void count(size_t number, const char *what) {
    std::printf(", %zu %s", number, what);
}

/** What a kind's resources were read as, in one number: a change in how any is read changes it. */
class Checksum {
public:
    void add(const std::string &text) { add(std::span(reinterpret_cast<const uint8_t *>(text.data()), text.size())); }
    void add(std::span<const uint8_t> bytes) { _value = crc32(bytes.data(), bytes.size(), _value); }
    void add(std::initializer_list<int> numbers) {
        for (const int number : numbers)
            add(std::to_string(number) + ",");
    }
    void print() const { std::printf(", checksum %08x\n", unsigned(_value)); }

private:
    uint32_t _value = 0;
};

/** Reads every resource of a kind, giving each that's whole to `read`, which returns how much of it it read. */
template<typename Read>
size_t checkEach(const Resources &resources, ResourceType type, Findings &findings, Read read) {
    size_t good = 0;
    for (const ResourcePlace &place : resources.places(type)) {
        const std::string name = resourceTypeName(type) + (" " + std::to_string(place.number));
        std::span<const uint8_t> data;
        Error err = resources.find(type, place.number, data);
        size_t size = 0;
        if (!err)
            err = read(data, size);
        if (err) {
            findings.damage(name, err);
            continue;
        }
        findings.size(name, size, data.size());
        ++good;
    }
    std::printf("%s: %zu read", directoryName(type), good);
    return good;
}

void checkLogics(const Resources &resources, Findings &findings) {
    size_t instructions = 0;
    size_t messages = 0;
    Checksum sum;
    checkEach(resources, ResourceType::kLogic, findings, [&](std::span<const uint8_t> data, size_t &size) {
        Logic logic;
        std::vector<Instruction> code;
        if (Error err = parseLogic(data, logic))
            return err;
        if (Error err = parseCode(logic.code, code))
            return err;
        instructions += code.size();
        for (const Instruction &instruction : code)
            sum.add(describe(instruction, logic));
        for (const std::string &message : logic.messages) {
            messages += !message.empty();
            sum.add(message);
        }
        size = data.size();
        return Error::success();
    });
    count(instructions, "instructions");
    count(messages, "messages");
    sum.print();
}

void checkPictures(const Resources &resources, Findings &findings) {
    size_t steps = 0;
    size_t points = 0;
    Checksum sum;
    checkEach(resources, ResourceType::kPicture, findings, [&](std::span<const uint8_t> data, size_t &size) {
        Picture picture;
        if (Error err = parsePicture(data, picture))
            return err;
        steps += picture.steps.size();
        for (const PictureStep &step : picture.steps) {
            points += step.points.size();
            sum.add({int(step.op), step.value});
            for (const PicturePoint &point : step.points)
                sum.add({point.x, point.y});
            sum.add(step.textures);
        }
        size = picture.size;
        return Error::success();
    });
    count(steps, "steps");
    count(points, "points");
    sum.print();
}

void checkViews(const Resources &resources, Findings &findings) {
    size_t loops = 0;
    size_t cels = 0;
    size_t mirrored = 0;
    Checksum sum;
    checkEach(resources, ResourceType::kView, findings, [&](std::span<const uint8_t> data, size_t &size) {
        View view;
        if (Error err = parseView(data, view))
            return err;
        loops += view.loops.size();
        for (const Loop &loop : view.loops) {
            cels += loop.cels.size();
            for (const Cel &cel : loop.cels) {
                mirrored += cel.mirrored;
                sum.add({cel.width, cel.height, cel.transparent, cel.mirrored});
                sum.add(cel.pixels);
            }
        }
        sum.add(view.description);
        size = view.size;
        return Error::success();
    });
    count(loops, "loops");
    count(cels, "cels");
    count(mirrored, "of them mirrored");
    sum.print();
}

void checkSounds(const Resources &resources, Findings &findings) {
    size_t notes = 0;
    Checksum sum;
    checkEach(resources, ResourceType::kSound, findings, [&](std::span<const uint8_t> data, size_t &size) {
        Sound sound;
        if (Error err = parseSound(data, sound))
            return err;
        for (const auto &part : sound.parts) {
            notes += part.size();
            for (const Note &note : part)
                sum.add({note.duration, note.pitch, note.attenuation});
        }
        size = sound.size;
        return Error::success();
    });
    count(notes, "notes");
    sum.print();
}

/** Reads one of a game folder's own files. */
Error readGameFile(const std::filesystem::path &dir, const char *name, std::vector<uint8_t> &out) {
    return reluva::readFile(dir / name, out) ? Error::success() : Error::fail("it can't be read");
}

void checkLists(const std::filesystem::path &dir, Findings &findings) {
    std::vector<uint8_t> file;
    ObjectList objects;
    Error err = readGameFile(dir, kObjectsName, file);
    if (!err)
        err = parseObjects(file, objects);
    if (err) {
        findings.damage(kObjectsName, err);
    } else {
        findings.size(kObjectsName, objects.size, file.size());
        Checksum sum;
        for (const Item &item : objects.items) {
            sum.add(item.name);
            sum.add({item.room});
        }
        std::printf("%s: %zu items, %d figures", kObjectsName, objects.items.size(), objects.figures);
        sum.print();
    }

    std::vector<Word> words;
    size_t size = 0;
    err = readGameFile(dir, kWordsName, file);
    if (!err)
        err = parseWords(file, words, &size);
    if (err) {
        findings.damage(kWordsName, err);
    } else {
        findings.size(kWordsName, size, file.size());
        Checksum sum;
        for (const Word &word : words) {
            sum.add(word.text);
            sum.add({word.group});
        }
        std::printf("%s: %zu words", kWordsName, words.size());
        sum.print();
    }
}

int cmdCheck(int argc, char **argv) {
    if (argc < 3)
        return usage("check <game folder>");
    Resources resources;
    if (const Error err = resources.open(argv[2]))
        return failed(argv[2], err);
    Findings findings;
    checkLogics(resources, findings);
    checkPictures(resources, findings);
    checkViews(resources, findings);
    checkSounds(resources, findings);
    checkLists(argv[2], findings);
    std::printf("%d damaged, %d with bytes that belong to nothing\n", findings.damaged, findings.withMore);
    return findings.damaged ? 1 : 0;
}

/** Opens a command's game folder and finds the resource it's asked for. */
Error openResource(char **argv, ResourceType type, Resources &resources, std::span<const uint8_t> &out) {
    if (Error err = resources.open(argv[2]))
        return err;
    return resources.find(type, int(tool::parseNumber(argv[3])), out);
}

int cmdLogic(int argc, char **argv) {
    if (argc < 4)
        return usage("logic <game folder> <number>");
    Resources resources;
    std::span<const uint8_t> data;
    Logic logic;
    std::vector<Instruction> code;
    Error err = openResource(argv, ResourceType::kLogic, resources, data);
    if (!err)
        err = parseLogic(data, logic);
    if (!err)
        err = parseCode(logic.code, code);
    if (err)
        return failed(argv[2], err);
    for (const Instruction &instruction : code)
        std::printf("%04x  %s\n", unsigned(instruction.offset), describe(instruction, logic).c_str());
    for (size_t i = 0; i < logic.messages.size(); ++i)
        if (!logic.messages[i].empty())
            std::printf("message %zu: %s\n", i + 1, logic.messages[i].c_str());
    return 0;
}

const char *stepName(PictureOp op) {
    switch (op) {
    case PictureOp::kColour:
        return "colour";
    case PictureOp::kNoColour:
        return "no colour";
    case PictureOp::kPriority:
        return "priority";
    case PictureOp::kNoPriority:
        return "no priority";
    case PictureOp::kStepsDown:
        return "steps, down first";
    case PictureOp::kStepsAcross:
        return "steps, across first";
    case PictureOp::kLines:
        return "lines";
    case PictureOp::kShortLines:
        return "short lines";
    case PictureOp::kFill:
        return "fill";
    case PictureOp::kPen:
        return "pen";
    case PictureOp::kPlot:
        return "plot";
    }
    return "?";
}

/** A picture's or a cel's pixels as the screen shows them, each two wide; `colour` gives one's, or nothing for none. */
template<typename ColourAt>
image::Image imageOf(int width, int height, ColourAt colour) {
    image::Image out;
    out.w = width * 2;
    out.h = height;
    out.rgba.resize(size_t(out.w) * size_t(out.h) * 4);
    for (int y = 0; y < out.h; ++y) {
        for (int x = 0; x < out.w; ++x) {
            const std::optional<uint8_t> number = colour(x / 2, y);
            const Color shown = kColours[number.value_or(0)];
            const std::array<uint8_t, 4> rgba{shown.r, shown.g, shown.b, uint8_t(number ? 255 : 0)};
            std::ranges::copy(rgba, out.pixel(x, y));
        }
    }
    return out;
}

image::Image celImage(const Cel &cel) {
    return imageOf(cel.width, cel.height, [&cel](int x, int y) -> std::optional<uint8_t> {
        const uint8_t colour = cel.pixels[size_t(y) * size_t(cel.width) + size_t(x)];
        return colour == cel.transparent ? std::nullopt : std::optional(colour);
    });
}

/** Writes what's on a canvas as two PNGs, its colours and its priorities; a name left out isn't written. */
Error writeCanvas(const Canvas &canvas, const char *colours, const char *priorities) {
    for (const char *path : {colours, priorities}) {
        if (!path)
            continue;
        const image::Image image = imageOf(kPictureWidth, kPictureHeight, [&](int x, int y) -> std::optional<uint8_t> {
            return path == colours ? canvas.colour(x, y) : canvas.priority(x, y);
        });
        if (!writeFile(path, image::encodePng(image)))
            return Error::fail(std::string(path) + " can't be written");
    }
    return Error::success();
}

int cmdPicture(int argc, char **argv) {
    if (argc < 4)
        return usage("picture <game folder> <number> [colours.png [priorities.png]]");
    Resources resources;
    std::span<const uint8_t> data;
    Picture picture;
    Error err = openResource(argv, ResourceType::kPicture, resources, data);
    if (!err)
        err = parsePicture(data, picture);
    if (err)
        return failed(argv[2], err);
    for (const PictureStep &step : picture.steps) {
        std::printf("%s", stepName(step.op));
        if (step.op == PictureOp::kColour || step.op == PictureOp::kPriority || step.op == PictureOp::kPen)
            std::printf(" %d", step.value);
        for (size_t i = 0; i < step.points.size(); ++i) {
            std::printf(" %d,%d", step.points[i].x, step.points[i].y);
            if (i < step.textures.size())
                std::printf(" (texture %d)", step.textures[i]);
        }
        std::printf("\n");
    }
    Canvas canvas;
    canvas.draw(picture);
    if (Error written = writeCanvas(canvas, argc > 4 ? argv[4] : nullptr, argc > 5 ? argv[5] : nullptr))
        return failed(argv[2], written);
    return 0;
}

int cmdView(int argc, char **argv) {
    if (argc < 4)
        return usage("view <game folder> <number> [folder for the pictures]");
    Resources resources;
    std::span<const uint8_t> data;
    View view;
    Error err = openResource(argv, ResourceType::kView, resources, data);
    if (!err)
        err = parseView(data, view);
    if (err)
        return failed(argv[2], err);
    for (size_t i = 0; i < view.loops.size(); ++i) {
        for (size_t j = 0; j < view.loops[i].cels.size(); ++j) {
            const Cel &cel = view.loops[i].cels[j];
            std::printf("loop %zu cel %zu: %dx%d, colour %d see-through%s\n", i, j, cel.width, cel.height,
                        cel.transparent, cel.mirrored ? ", mirrored" : "");
            if (argc < 5)
                continue;
            const std::filesystem::path path =
                std::filesystem::path(argv[4]) / ("view" + std::to_string(tool::parseNumber(argv[3])) + "-" +
                                                  std::to_string(i) + "-" + std::to_string(j) + ".png");
            if (!writeFile(path, image::encodePng(celImage(cel))))
                return failed(path.string(), Error::fail("it can't be written"));
        }
    }
    if (!view.description.empty())
        std::printf("description: %s\n", view.description.c_str());
    return 0;
}

// Each picture's drawing in a number, and each view's cels, drawn one after
// the other in front of a blank picture.
int cmdDrawings(int argc, char **argv) {
    if (argc < 3)
        return usage("drawings <game folder>");
    Resources resources;
    if (const Error err = resources.open(argv[2]))
        return failed(argv[2], err);
    const auto print = [](const std::string &name, const Canvas &canvas) {
        std::vector<uint8_t> pixels;
        for (int y = 0; y < kPictureHeight; ++y)
            for (int x = 0; x < kPictureWidth; ++x)
                pixels.push_back(uint8_t(canvas.priority(x, y) << 4 | canvas.colour(x, y)));
        Checksum sum;
        sum.add(pixels);
        std::printf("%s", name.c_str());
        sum.print();
    };
    int damaged = 0;
    for (const ResourceType type : {ResourceType::kPicture, ResourceType::kView}) {
        for (const ResourcePlace &place : resources.places(type)) {
            const std::string name = resourceTypeName(type) + (" " + std::to_string(place.number));
            std::span<const uint8_t> data;
            Picture picture;
            View view;
            Error err = resources.find(type, place.number, data);
            if (!err)
                err = type == ResourceType::kPicture ? parsePicture(data, picture) : parseView(data, view);
            if (err) {
                failed(name, err);
                ++damaged;
                continue;
            }
            Canvas canvas;
            canvas.draw(picture);
            uint8_t priority = kFirstDepth;
            for (const Loop &loop : view.loops)
                for (const Cel &cel : loop.cels)
                    canvas.drawCel(cel, (kPictureWidth - cel.width) / 2, kPictureHeight - 1,
                                   priority = uint8_t(std::min(priority + 1, 15)));
            print(name, canvas);
        }
    }
    return damaged ? 1 : 0;
}

int cmdSound(int argc, char **argv) {
    if (argc < 4)
        return usage("sound <game folder> <number>");
    Resources resources;
    std::span<const uint8_t> data;
    Sound sound;
    Error err = openResource(argv, ResourceType::kSound, resources, data);
    if (!err)
        err = parseSound(data, sound);
    if (err)
        return failed(argv[2], err);
    std::printf("%.1f seconds\n", double(sound.duration()) / kSoundTicksPerSecond);
    for (size_t i = 0; i < sound.parts.size(); ++i) {
        for (const Note &note : sound.parts[i]) {
            std::printf("%s %zu: %5d ticks, ", i == kNoisePart ? "noise" : "tone", i + 1, note.duration);
            if (note.attenuation == kSilent)
                std::printf("silent\n");
            else if (i == kNoisePart)
                std::printf("kind %d, %d softer\n", note.pitch, note.attenuation);
            else
                std::printf("%7.1f Hz, %d softer\n", note.frequency(), note.attenuation);
        }
    }
    return 0;
}

int cmdWords(int argc, char **argv) {
    if (argc < 3)
        return usage("words <game folder>");
    std::vector<uint8_t> file;
    std::vector<Word> words;
    Error err = readGameFile(argv[2], kWordsName, file);
    if (!err)
        err = parseWords(file, words);
    if (err)
        return failed(kWordsName, err);
    for (const Word &word : words)
        std::printf("%5d  %s\n", word.group, word.text.c_str());
    return 0;
}

void printItems(const std::vector<Item> &items) {
    for (size_t i = 0; i < items.size(); ++i) {
        std::printf("item %zu: %s, ", i, items[i].name.c_str());
        if (items[i].room == kCarried)
            std::printf("carried\n");
        else
            std::printf("in room %d\n", items[i].room);
    }
}

int cmdObjects(int argc, char **argv) {
    if (argc < 3)
        return usage("objects <game folder>");
    std::vector<uint8_t> file;
    ObjectList objects;
    Error err = readGameFile(argv[2], kObjectsName, file);
    if (!err)
        err = parseObjects(file, objects);
    if (err)
        return failed(kObjectsName, err);
    std::printf("%d figures\n", objects.figures);
    printItems(objects.items);
    return 0;
}

const char *eventName(SavedEvent::Kind kind) {
    switch (kind) {
    case SavedEvent::Kind::kLoadLogic:
        return "load logic";
    case SavedEvent::Kind::kLoadView:
        return "load view";
    case SavedEvent::Kind::kLoadPicture:
        return "load picture";
    case SavedEvent::Kind::kLoadSound:
        return "load sound";
    case SavedEvent::Kind::kDrawPicture:
        return "draw picture";
    case SavedEvent::Kind::kAddToPicture:
        return "add to picture";
    case SavedEvent::Kind::kDiscardPicture:
        return "discard picture";
    case SavedEvent::Kind::kDiscardView:
        return "discard view";
    case SavedEvent::Kind::kOverlayPicture:
        return "overlay picture";
    }
    return "?";
}

int cmdSave(int argc, char **argv) {
    if (argc < 3)
        return usage("save <file>");
    std::vector<uint8_t> file;
    if (!tool::readFile(argv[2], file))
        return 1;
    SavedGame game;
    if (const Error err = parseSave(file, game))
        return failed(argv[2], err);
    std::printf("\"%s\", of game \"%s\"\n", game.description.c_str(), game.gameId.c_str());
    std::printf("%u ticks, picture %d, horizon %d, %s\n", unsigned(game.ticks), game.picture, game.horizon,
                game.playerControl ? "the player in control" : "the scripts in control");
    std::printf("variables:");
    for (size_t i = 0; i < game.variables.size(); ++i)
        if (game.variables[i])
            std::printf(" v%zu=%d", i, game.variables[i]);
    std::printf("\nflags:");
    for (size_t i = 0; i < game.gameFlags.size(); ++i)
        if (game.gameFlags[i])
            std::printf(" f%zu", i);
    std::printf("\n");
    for (size_t i = 0; i < game.strings.size(); ++i)
        if (!game.strings[i].empty())
            std::printf("string %zu: %s\n", i, game.strings[i].c_str());
    for (const SavedKey &key : game.keys)
        std::printf("key %04x: controller %d\n", key.key, key.controller);
    for (const SavedFigure &figure : game.figures)
        if (figure.flags & kDrawn)
            std::printf("figure %d: view %d loop %d cel %d at %d,%d, priority %d, flags %04x\n", figure.number,
                        figure.view, figure.loop, figure.cel, figure.x, figure.y, figure.priority, figure.flags);
    printItems(game.items);
    for (const SavedEvent &event : game.events) {
        const auto &added = event.added;
        if (event.kind == SavedEvent::Kind::kAddToPicture)
            std::printf("%s view %d loop %d cel %d at %d,%d, priority %d, margin %d\n", eventName(event.kind), added[0],
                        added[1], added[2], added[3], added[4], added[5] & 0xf, added[5] >> 4);
        else
            std::printf("%s %d\n", eventName(event.kind), event.number);
    }
    for (const SavedStart &start : game.starts)
        std::printf("logic %d starts at %04x\n", start.logic, start.offset);
    if (game.size < file.size())
        std::printf("%zu bytes after its end\n", file.size() - game.size);
    return 0;
}

const tool::Commands kCommands(
    "agi", {
               {"resources", "<game folder>", "list every logic, picture, view and sound, checking each is whole",
                cmdResources},
               {"check", "<game folder>", "read every resource, the words and the items to their ends", cmdCheck},
               {"logic", "<game folder> <number>", "print a script's code and messages", cmdLogic},
               {"picture", "<game folder> <number> [colours.png [priorities.png]]",
                "list the steps that draw a picture, and write it as a PNG", cmdPicture},
               {"view", "<game folder> <number> [folder for the pictures]",
                "list a view's loops and cels, and write each cel as a PNG", cmdView},
               {"drawings", "<game folder>", "draw every picture and view, and print a checksum of each", cmdDrawings},
               {"sound", "<game folder> <number>", "list a sound's notes", cmdSound},
               {"words", "<game folder>", "list the words the player can type, each with its group", cmdWords},
               {"objects", "<game folder>", "list the inventory", cmdObjects},
               {"save", "<file>", "print what's in a saved game", cmdSave},
           });

} // namespace
