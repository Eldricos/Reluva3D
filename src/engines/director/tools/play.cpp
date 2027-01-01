// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Director command that plays a movie's score without a
// window, faster than real time.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/director/stage/score_player.h"
#include "image/image.h"

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::director;

/** A checksum of the screens shown in a frame (FNV-1a, 64 bits), and how many there were. */
struct Shown {
    uint64_t sum = 0xcbf29ce484222325ull;
    int screens = 0;

    void add(const Surface &screen) {
        for (const uint8_t byte : screen.pixels)
            sum = (sum ^ byte) * 0x100000001b3ull;
        ++screens;
    }
};

std::string labelOf(const Movie &movie, int frame) {
    for (const Label &label : movie.labels())
        if (label.frame == frame)
            return "  \"" + label.name + "\"";
    return {};
}

bool writeScreen(const std::filesystem::path &file, const Surface &screen) {
    const std::vector<uint8_t> png = image::encodePng({screen.w, screen.h, screen.pixels});
    return writeFile(file, png);
}

int cmdPlay(int argc, char **argv) {
    if (argc < 4 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool director play <file.dxr> <label> [screens folder]\n");
        return 2;
    }
    const std::filesystem::path file = argv[2];
    const std::filesystem::path screens = argc > 4 ? argv[4] : "";
    ScorePlayer player;
    const std::filesystem::path films = fs::findDirectory(file.parent_path(), "AVI").value_or(file.parent_path());
    if (Error err = player.open(file, films)) {
        std::fprintf(stderr, "%s %s\n", argv[2], err.message.c_str());
        return 1;
    }
    const std::optional<int> last = player.labelled(argv[3]);
    if (!last) {
        std::fprintf(stderr, "%s has no frame labelled %s\n", argv[2], argv[3]);
        return 1;
    }
    constexpr uint64_t kStep = 10;
    constexpr uint64_t kLongest = 30 * 60 * 1000;
    player.start(0);
    uint64_t began = 0;
    int frame = 1;
    Shown shown;
    Surface before = player.screen();
    shown.add(before);
    const auto finish = [&] {
        std::printf("%4d  at %6llu ms, %4d screens, %016llx%s\n", frame, static_cast<unsigned long long>(began),
                    shown.screens, static_cast<unsigned long long>(shown.sum), labelOf(player.movie(), frame).c_str());
        if (!screens.empty() && !writeScreen(screens / (std::to_string(frame) + ".png"), before))
            std::fprintf(stderr, "can't write into %s\n", argv[4]);
    };
    for (uint64_t now = 0; now <= kLongest && !player.ended() && frame != *last; now += kStep) {
        player.goOn(now);
        if (player.frame() != frame) {
            finish();
            frame = player.frame();
            began = now;
            shown = {};
            before = player.screen();
            shown.add(before);
        } else if (player.screen().pixels != before.pixels) {
            before = player.screen();
            shown.add(before);
        }
    }
    finish();
    for (const std::string &text : player.takeReports())
        std::printf("! %s\n", text.c_str());
    return frame == *last ? 0 : 1;
}

const tool::Commands kCommands(
    "director",
    {
        {"play", "<file.dxr> <label> [screens folder]",
         "play a movie's score without its scripts up to the frame of a label, and list the frames it went through "
         "with their times and a checksum of what each showed; or also write the last screen of each into a folder",
         cmdPlay},
    });

} // namespace
