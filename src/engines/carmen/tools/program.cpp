// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Carmen Sandiego commands for what's in the game's program:
// its texts and its font.

#include "common/fs.h"
#include "common/mz.h"
#include "devtools/tool.h"
#include "engines/carmen/detection.h"
#include "engines/carmen/formats/program.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;

// The release in a folder and its program's file; null, having said why, if there's none.
const carmen::Release *findProgram(const char *folder, std::filesystem::path &file) {
    const carmen::Release *release = carmen::findRelease(carmen::releases(), folder);
    if (const auto found = fs::findFile(folder, carmen::kProgram); release && found) {
        file = *found;
        return release;
    }
    std::fprintf(stderr, "%s: no release of the game that Reluva knows\n", folder);
    return nullptr;
}

bool isText(uint8_t c) {
    // The font's own characters too: 0x1f, and from 0x7f to 0x87.
    return c == '\t' || c == '\n' || c == '\r' || (c >= 0x1f && c <= 0x87);
}

// Every text there may be in the program's data segment, with its offset.
int cmdTexts(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool carmen texts <game folder>\n");
        return 2;
    }
    std::filesystem::path file;
    const carmen::Release *release = findProgram(argv[2], file);
    Bytes bytes;
    if (!release || !readFile(file.string().c_str(), bytes))
        return 1;
    MzImage image;
    if (Error err = parseMz(bytes, image)) {
        std::fprintf(stderr, "%s: %s\n", file.string().c_str(), err.message.c_str());
        return 1;
    }
    constexpr ptrdiff_t kShortest = 3;
    const auto data =
        image.memory.begin() + std::min(ptrdiff_t(release->program.dataSegment) * 16, ptrdiff_t(image.memory.size()));
    for (auto at = data; at != image.memory.end();) {
        const auto end = std::find_if_not(at, image.memory.end(), isText);
        if (end != image.memory.end() && !*end && end - at >= kShortest) {
            std::printf("%04zx  ", size_t(at - data));
            for (; at != end; ++at)
                if (*at >= 0x20 && *at < 0x7f)
                    std::putchar(*at);
                else
                    std::printf("\\x%02x", *at);
            std::putchar('\n');
        }
        at = end == image.memory.end() ? end : end + 1;
    }
    return 0;
}

// A line in the game's lettering, or what the font is.
int cmdFont(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool carmen font <game folder> [words]\n");
        return 2;
    }
    std::filesystem::path file;
    const carmen::Release *release = findProgram(argv[2], file);
    if (!release)
        return 1;
    carmen::Program program;
    if (Error err = program.open(file, release->program)) {
        std::fprintf(stderr, "%s: %s\n", file.string().c_str(), err.message.c_str());
        return 1;
    }
    const carmen::Font &font = program.font();
    std::printf(
        "%zu characters from 0x%02x; %d rows above the line, %d below, %d between lines; %d after a character\n",
        font.characters.size(), font.first, font.ascent, font.descent, font.lineGap, font.spacing);
    const std::string words = argc > 3 ? argv[3] : "";
    int height = 0;
    for (const char c : words)
        if (const auto *character = font.find(uint8_t(c)))
            height = std::max(height, character->height);
    for (int y = 0; y < height; ++y) {
        std::string row;
        for (const char c : words)
            if (const auto *character = font.find(uint8_t(c))) {
                for (int x = 0; x < character->width; ++x)
                    row += y < character->height && character->pixel(x, y) ? '#' : '.';
                row.append(size_t(font.spacing), '.');
            }
        std::printf("%s\n", row.c_str());
    }
    return 0;
}

const Commands kCommands(
    "carmen",
    {
        {"texts", "<game folder>", "every text in the game's program, with its offset in the data segment", cmdTexts},
        {"font", "<game folder> [words]", "what the game's font is, and words written in it", cmdFont},
    });

} // namespace
