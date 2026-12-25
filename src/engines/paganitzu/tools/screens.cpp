// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Paganitzu commands that draw and play everything a part has.

#include "devtools/tool.h"
#include "engines/paganitzu/formats/font.h"
#include "engines/paganitzu/formats/messages.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/sounds.h"
#include "engines/paganitzu/tools/support.h"

#include <cinttypes>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::tool;

uint64_t sumOf(const Surface &picture) {
    Checksum sum;
    sum.add(picture);
    return sum.sum;
}

// Every room as it starts and every message, for EGA and CGA, each with a checksum of its pixels.
int cmdScreens(int argc, char **argv) {
    if (argc != 3)
        return usage("screens <game folder>");
    const Folder folder(argv[2]);
    Rooms rooms;
    Messages messages;
    Font font;
    std::vector<Surface> egaTiles;
    std::vector<Surface> cgaTiles;
    using File = std::vector<uint8_t>;
    if (!folder.part || !folder.read(".003", [&](const File &file) { return font.read(file); }) ||
        !folder.read(".005", [&](const File &file) { return messages.read(file); }) ||
        !folder.read(".007", [&](const File &file) { return rooms.read(file); }) ||
        !folder.read(".012", [&](const File &file) { return readPictures(file, Display::kEga, egaTiles); }) ||
        !folder.read(".013", [&](const File &file) { return readPictures(file, Display::kCga, cgaTiles); }))
        return 1;
    int roomCount = 0;
    for (size_t number = 0; number < rooms.size(); ++number)
        if (const Room *room = rooms.room(number)) {
            ++roomCount;
            std::printf("room %zu  EGA %016" PRIx64 ", CGA %016" PRIx64 "\n", number,
                        sumOf(drawRoom(folder.part->number, *room, egaTiles)),
                        sumOf(drawRoom(folder.part->number, *room, cgaTiles)));
        }
    int messageCount = 0;
    for (size_t number = 1; number <= messages.lines().size(); number += messages.message(number).size()) {
        ++messageCount;
        std::printf("message %zu  EGA %016" PRIx64 ", CGA %016" PRIx64 "\n", number,
                    sumOf(drawMessage(font, messages.message(number), Display::kEga)),
                    sumOf(drawMessage(font, messages.message(number), Display::kCga)));
    }
    std::printf("%d rooms and %d messages drawn\n", roomCount, messageCount);
    return 0;
}

// Every sound, with its length and a checksum of its samples.
int cmdSounds(int argc, char **argv) {
    if (argc != 3)
        return usage("sounds <game folder>");
    const Folder folder(argv[2]);
    if (!folder.part)
        return 1;
    int made = 0;
    for (int number = 1; number <= soundCount(folder.part->number); ++number) {
        const audio::Sound sound = makeSound(folder.part->number, number);
        Checksum sum;
        for (const int16_t sample : sound.samples)
            sum.add16(sample);
        made += !sound.samples.empty();
        std::printf("sound %d  %zu samples, sum %016" PRIx64 "\n", number, sound.samples.size(), sum.sum);
    }
    std::printf("%d sounds made\n", made);
    return 0;
}

const Commands kCommands("paganitzu",
                         {
                             {"screens", "<game folder>",
                              "draw every room and message for EGA and CGA, with a checksum of each", cmdScreens},
                             {"sounds", "<game folder>",
                              "make every sound the part has, with its length and a checksum", cmdSounds},
                         });

} // namespace
