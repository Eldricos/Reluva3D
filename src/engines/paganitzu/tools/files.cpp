// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Paganitzu commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/formats/files.h"
#include "engines/paganitzu/formats/font.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/picture_library.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/formats/saves.h"
#include "engines/paganitzu/tools/support.h"
#include "image/image.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::tool;

bool writePng(const char *path, const Surface &picture, Display display) {
    const Surface colored = toRgba(picture, display);
    const std::vector<uint8_t> data = image::encodePng({colored.w, colored.h, colored.pixels});
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    out.close();
    if (!out)
        fail(std::string(path) + " can't be written");
    return bool(out);
}

std::string readPictureFile(const std::vector<uint8_t> &file, Display display, Checksum &sum) {
    std::vector<Surface> pictures;
    if (readPictures(file, display, pictures))
        return {};
    std::ranges::for_each(pictures, [&](const Surface &picture) { sum.add(picture); });
    return std::to_string(pictures.size()) + " pictures for " + (display == Display::kEga ? "EGA" : "CGA");
}

/** What a file that checkFile passed holds, in a few words, with its checksum. */
std::string describe(int part, Content content, const std::vector<uint8_t> &file, Checksum &sum) {
    switch (content) {
    case Content::kProgram:
        return "a program, not read";
    case Content::kFont: {
        Font font;
        font.read(file);
        for (char c = 'A'; c <= 'Z'; ++c) {
            sum.add(font.glyph(c));
            sum.add(font.outlineGlyph(c));
        }
        for (char c = '0'; c <= '9'; ++c) {
            sum.add(font.glyph(c));
            sum.add(font.outlineGlyph(c));
        }
        return "the font";
    }
    case Content::kMessages: {
        Messages messages;
        messages.read(file);
        for (const MessageLine &line : messages.lines()) {
            sum.add(line.text);
            for (const int value : {line.x, line.y, line.egaColor, line.cgaColor, int(line.last)})
                sum.add16(value);
        }
        return std::to_string(messages.lines().size()) + " lines of text";
    }
    case Content::kRooms: {
        Rooms rooms;
        rooms.read(file);
        int count = 0;
        int strange = 0;
        for (size_t number = 0; number < rooms.size(); ++number)
            if (const Room *room = rooms.room(number)) {
                ++count;
                sum.add(*room);
                strange += int(std::ranges::count_if(*room, [&](uint16_t kind) { return !tileOf(part, kind); }));
            }
        sum.add(rooms.drawOrder());
        return std::to_string(count) + " rooms, " + std::to_string(strange) + " cells with nothing to draw";
    }
    case Content::kEgaPictures:
        return readPictureFile(file, Display::kEga, sum);
    case Content::kCgaPictures:
        return readPictureFile(file, Display::kCga, sum);
    case Content::kPictureLibrary: {
        PictureLibrary library;
        library.open(file);
        for (const PictureLibrary::Entry &entry : library.entries()) {
            Surface picture;
            library.read(entry, picture);
            sum.add(entry.name);
            sum.add(picture);
        }
        return "a library of " + std::to_string(library.entries().size()) + " pictures";
    }
    }
    return {};
}

// Every numbered file of the part, read whole with its format's reader.
int cmdFiles(int argc, char **argv) {
    if (argc != 3)
        return usage("files <game folder>");
    const Folder folder(argv[2]);
    if (!folder.part)
        return 1;
    int count = 0;
    int bad = 0;
    for (int number = 1;; ++number) {
        std::string extension = std::to_string(number);
        extension = "." + std::string(3 - extension.size(), '0') + extension;
        const auto content = contentOf(folder.part->number, extension);
        if (!content)
            break;
        ++count;
        const std::string name = folder.part->prefix + extension;
        std::vector<uint8_t> file;
        if (Error err = folder.read(extension, file) ? checkFile(*content, file) : Error::fail("is missing")) {
            std::printf("%s  %s\n", name.c_str(), err.message.c_str());
            ++bad;
            continue;
        }
        Checksum sum;
        const std::string what = describe(folder.part->number, *content, file, sum);
        if (*content == Content::kProgram)
            std::printf("%s  %s\n", name.c_str(), what.c_str());
        else
            std::printf("%s  %s, sum %016" PRIx64 "\n", name.c_str(), what.c_str(), sum.sum);
    }
    std::printf("%d files read, %d of them bad\n", count, bad);
    return bad ? 1 : 0;
}

// The tiles rooms are drawn with; the two displays' files follow one another.
bool readRoomTiles(const Folder &folder, Display display, std::vector<Surface> &out) {
    return folder.read(display == Display::kEga ? ".012" : ".013",
                       [&](const std::vector<uint8_t> &file) { return readPictures(file, display, out); });
}

/** Whether an optional last argument asks for CGA. */
bool readDisplay(int argc, char **argv, int at, Display &out) {
    out = argc > at ? Display::kCga : Display::kEga;
    return argc <= at || (argc == at + 1 && std::string(argv[at]) == "cga");
}

// A room as it starts, or as a saved game has it.
int cmdRoom(int argc, char **argv) {
    Display display = Display::kEga;
    if (argc < 5 || !readDisplay(argc, argv, 5, display))
        return usage("room <game folder> <number or saved game> <out.png> [cga]");
    const Folder folder(argv[2]);
    Rooms rooms;
    std::vector<Surface> tiles;
    if (!folder.part || !readRoomTiles(folder, display, tiles) ||
        !folder.read(".007", [&](const std::vector<uint8_t> &file) { return rooms.read(file); }))
        return 1;
    const std::string wanted = argv[3];
    SavedGame saved;
    const Room *room = nullptr;
    if (wanted.find_first_not_of("0123456789") == std::string::npos) {
        room = rooms.room(size_t(parseNumber(argv[3])));
        if (!room)
            return fail("there's no room " + wanted);
    } else {
        std::vector<uint8_t> file;
        if (Error err = reluva::readFile(std::filesystem::path(wanted), file)
                            ? readSavedGame(file, folder.part->number, saved)
                            : Error::fail("can't be read"))
            return fail(wanted + ": " + err.message);
        room = &saved.room;
        std::printf("room %d, score %d, Al in cell %d, the exit in cell %d\n", saved.roomNumber, saved.score,
                    saved.player, saved.exit);
    }
    for (int row = 0; row < kRoomRows; ++row)
        for (int column = 0; column < kRoomColumns; ++column)
            std::printf("%4d%s", room->at(size_t(row * kRoomColumns + column)), column + 1 < kRoomColumns ? "" : "\n");
    return writePng(argv[4], drawRoom(folder.part->number, *room, tiles), display) ? 0 : 1;
}

// A file of pictures on one sheet, or one picture of a library.
int cmdPicture(int argc, char **argv) {
    if (argc != 5 && argc != 6)
        return usage("picture <game folder> <.number> [<name>] <out.png>");
    const Folder folder(argv[2]);
    if (!folder.part)
        return 1;
    const std::string extension = argv[3];
    const char *out = argv[argc - 1];
    const auto content = contentOf(folder.part->number, extension);
    if (content == Content::kEgaPictures || content == Content::kCgaPictures) {
        constexpr int kAcross = 10;
        const Display display = content == Content::kEgaPictures ? Display::kEga : Display::kCga;
        std::vector<Surface> pictures;
        if (!folder.read(extension,
                         [&](const std::vector<uint8_t> &file) { return readPictures(file, display, pictures); }))
            return 1;
        return writePng(out, pictureSheet(pictures, kAcross), display) ? 0 : 1;
    }
    if (content != Content::kPictureLibrary)
        return fail(extension + " holds no pictures");
    PictureLibrary library;
    if (!folder.read(extension, [&](std::vector<uint8_t> &file) { return library.open(std::move(file)); }))
        return 1;
    const PictureLibrary::Entry *entry = argc == 6 ? library.find(argv[4]) : nullptr;
    if (!entry) {
        for (const PictureLibrary::Entry &each : library.entries())
            std::printf("%s\n", each.name.c_str());
        return argc == 6 ? fail(std::string("there's no picture ") + argv[4] + " in it") : 0;
    }
    Surface picture;
    if (Error err = library.read(*entry, picture))
        return fail(err.message);
    return writePng(out, picture, library.isCga(*entry) ? Display::kCga : Display::kEga) ? 0 : 1;
}

// Every message, a line of it to a line, or one drawn on an empty screen.
int cmdText(int argc, char **argv) {
    if (argc != 3 && argc != 5)
        return usage("text <game folder> [<number> <out.png>]");
    const Folder folder(argv[2]);
    Messages messages;
    if (!folder.part || !folder.read(".005", [&](const std::vector<uint8_t> &file) { return messages.read(file); }))
        return 1;
    if (argc == 3) {
        size_t number = 1;
        bool begins = true;
        for (const MessageLine &line : messages.lines()) {
            std::printf("%s%4zu  %3d,%3d  %2d %d  %s\n", begins ? "\n" : "", number++, line.x, line.y, line.egaColor,
                        line.cgaColor, line.text.c_str());
            begins = line.last;
        }
        return 0;
    }
    Font font;
    if (!folder.read(".003", [&](const std::vector<uint8_t> &file) { return font.read(file); }))
        return 1;
    const std::span<const MessageLine> message = messages.message(size_t(parseNumber(argv[3])));
    return writePng(argv[4], drawMessage(font, message, Display::kEga), Display::kEga) ? 0 : 1;
}

const Commands kCommands(
    "paganitzu",
    {
        {"files", "<game folder>", "read every numbered file of a part, with what it holds and a checksum", cmdFiles},
        {"room", "<game folder> <number or saved game> <out.png> [cga]",
         "draw a room as it starts, or as a saved game has it, and print its cells", cmdRoom},
        {"picture", "<game folder> <.number> [<name>] <out.png>",
         "draw a file's tiles on one sheet, or a library's picture; a library's names are listed without one",
         cmdPicture},
        {"text", "<game folder> [<number> <out.png>]", "print every message, or draw one on an empty screen", cmdText},
    });

} // namespace
