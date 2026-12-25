// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Wheel of Fortune commands for what the game's files hold
// (docs/engines/wof/formats/). What they save is the game's: keep it out of
// the repository.

#include "audio/pc_speaker.h"
#include "audio/sound.h"
#include "audio/wav.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/wof/game_data.h"
#include "engines/wof/tools/replay.h"
#include "graphics/cga.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

bool open(const char *folder, wof::GameData &data) {
    if (const Error e = data.open(folder)) {
        std::fprintf(stderr, "%s: %s\n", folder, e.message.c_str());
        return false;
    }
    return true;
}

std::string wedgeName(int wedge) {
    switch (wedge) {
    case wof::kBankrupt:
        return "bankrupt";
    case wof::kLoseATurn:
        return "lose a turn";
    case wof::kFreeSpin:
        return "free spin";
    default:
        return std::to_string(wedge);
    }
}

int cmdProgram(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool wof program <game folder>\n");
        return 2;
    }
    wof::GameData data;
    if (!open(argv[2], data))
        return 1;
    const wof::Program &program = data.program;
    for (size_t round = 0; round < program.wheels.size(); ++round) {
        std::printf("round %zu's wheel:", round + 1);
        for (const int wedge : program.wheels[round])
            std::printf(" %s,", wedgeName(wedge).c_str());
        std::printf("\n");
    }
    std::printf("letters the computer tries: %s, then %s\n", program.vowels.c_str(), program.consonants.c_str());
    for (size_t i = 0; i < program.tunes.size(); ++i) {
        uint32_t ticks = 0;
        for (const audio::PCSpeaker::Note &note : program.tunes[i].notes)
            ticks += note.length / wof::kTickCounts;
        std::printf("tune %zu: %zu notes, %u ticks%s\n", i, program.tunes[i].notes.size(), ticks,
                    program.tunes[i].repeat ? ", repeats" : "");
    }
    for (const auto &[offset, text] : program.texts())
        std::printf("%04zx  \"%s\"\n", offset, text.c_str());
    return 0;
}

int cmdPuzzles(int argc, char **argv) {
    const bool marks = argc == 3;
    if (!marks && (argc != 4 || std::string_view(argv[3]) != "--no-marks")) {
        std::fprintf(stderr, "usage: reluva-tool wof puzzles <game folder> [--no-marks]\n");
        return 2;
    }
    wof::GameData data;
    if (!open(argv[2], data))
        return 1;
    wof::Puzzle puzzle;
    for (int i = 0; i < data.puzzles.count(); ++i) {
        const int game = i / wof::Puzzles::kInGame;
        data.puzzles.read(i, data.program.rowKeys, puzzle);
        std::printf("%4d  game %3d.%d %s  %s", i, game, i % wof::Puzzles::kInGame + 1,
                    marks && data.puzzles.used(game) ? "used" : "    ",
                    data.program.categories[size_t(puzzle.category)].c_str());
        for (const std::string &row : puzzle.rows)
            std::printf("|%s", row.c_str());
        std::printf("|\n");
    }
    return 0;
}

int cmdChampions(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool wof champions <game folder>\n");
        return 2;
    }
    wof::GameData data;
    if (!open(argv[2], data))
        return 1;
    for (const wof::Champion &champion : data.champions)
        std::printf("%-10s  %5d won  $%d\n", champion.name.c_str(), champion.visits, int(champion.winnings));
    std::printf("%zu champions\n", data.champions.size());
    return 0;
}

// A picture in the game's colours, clear where the mask, if there's one, keeps what's behind.
image::Image inColour(const Surface &picture, const Surface *mask = nullptr) {
    const auto palette = cga::palette(cga::ColorSet::kGreenRedBrown, true);
    image::Image out;
    out.w = picture.w;
    out.h = picture.h;
    for (size_t i = 0; i < picture.pixels.size(); ++i) {
        const Color color = palette[picture.pixels[i]];
        const bool clear = mask && mask->pixels[i] == 3 && picture.pixels[i] == 0;
        out.rgba.insert(out.rgba.end(), {color.r, color.g, color.b, uint8_t(clear ? 0 : 255)});
    }
    return out;
}

int cmdPictures(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool wof pictures <game folder> <output folder>\n");
        return 2;
    }
    wof::GameData data;
    if (!open(argv[2], data))
        return 1;
    const std::filesystem::path folder = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    int saved = 0;
    int failed = 0;
    const auto save = [&](const char *kind, size_t round, size_t number, const image::Image &picture) {
        char name[64];
        std::snprintf(name, sizeof name, "%s-%zu-%02zu.png", kind, round, number);
        std::printf("%-20s %3dx%-3d  %s\n", name, picture.w, picture.h, wof::checksum(picture.rgba).c_str());
        ++(writeFile(folder / name, image::encodePng(picture)) ? saved : failed);
    };
    for (size_t round = 0; round < data.wheels.size(); ++round) {
        for (size_t i = 0; i < data.wheels[round].size(); ++i)
            save("wheel", round + 1, i, inColour(data.wheels[round][i]));
        for (size_t i = 0; i < data.wedges[round].size(); ++i)
            save("wedge", round + 1, i, inColour(data.wedges[round][i]));
    }
    for (size_t i = 0; i < data.hostess.size(); ++i)
        save("hostess", 0, i, inColour(data.hostess[i].picture, &data.hostess[i].mask));
    save("champions", 0, 0, inColour(data.championsHeading));
    std::printf("%d pictures saved, %d couldn't be\n", saved, failed);
    return failed ? 1 : 0;
}

int cmdTune(int argc, char **argv) {
    const long long number = argc == 5 ? parseNumber(argv[3]) : -1;
    if (number < 0 || number >= (long long)(wof::kTuneCount)) {
        std::fprintf(stderr, "usage: reluva-tool wof tune <game folder> <0 to 5> <file.wav>\n");
        return 2;
    }
    wof::GameData data;
    if (!open(argv[2], data))
        return 1;
    audio::PCSpeaker speaker;
    speaker.play(data.program.tunes[size_t(number)].notes);
    audio::Sound sound;
    sound.rate = 44100;
    sound.channels = 2;
    constexpr int kFrames = 1024;
    while (speaker.playing()) {
        const size_t had = sound.samples.size();
        sound.samples.resize(had + size_t(kFrames) * 2);
        speaker.read(&sound.samples[had], kFrames, sound.rate);
    }
    if (!writeFile(argv[4], audio::encodePcmWav(sound))) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    return 0;
}

const Commands kCommands(
    "wof",
    {
        {"program", "<game folder>", "what's read from the program: the wheels, tunes and every text", cmdProgram},
        {"puzzles", "<game folder> [--no-marks]", "every puzzle, and whether it's been played, unless told not to",
         cmdPuzzles},
        {"champions", "<game folder>", "the champions list", cmdChampions},
        {"pictures", "<game folder> <output folder>",
         "save the wheel, wedges, hostess and heading as PNG files, with a checksum of each", cmdPictures},
        {"tune", "<game folder> <0 to 5> <file.wav>", "save a tune, once through, as the PC's speaker plays it",
         cmdTune},
    });

} // namespace
