// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Carmen Sandiego command that plays the game without a
// window, on a clock that moves only as the game waits, so that a run is
// the same on every machine.

#include "audio/wav.h"
#include "common/events.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/carmen/game/game.h"
#include "engines/carmen/tools/keys.h"
#include "engines/carmen/tools/player.h"
#include "graphics/draw.h"
#include "image/image.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::carmen;
using namespace reluva::tool;

bool writeShot(const Player &player, const std::filesystem::path &file) {
    const Surface &screen = player.screen();
    image::Image image;
    image.w = screen.w;
    image.h = screen.h;
    for (int y = 0; y < screen.h; ++y)
        for (int x = 0; x < screen.w; ++x) {
            const Color color = player.colors()[*draw::at(screen, x, y)];
            image.rgba.insert(image.rgba.end(), {color.r, color.g, color.b, 255});
        }
    if (writeFile(file.string().c_str(), image::encodePng(image)))
        return true;
    std::fprintf(stderr, "cannot write %s\n", file.string().c_str());
    return false;
}

/** The game being played, with what the command's steps need of it. */
struct Run {
    std::filesystem::path folder; // where it writes to
    Player player;
    Session session;
    std::optional<Sounds> sounds;
    bool written = true; // whether all it wrote was
};

// Plans one of the command's steps, such as 1500:click=10,20; false if it isn't one.
bool plan(Run &run, const std::string &step) {
    Player &player = run.player;
    if (step.starts_with("device=")) {
        run.session.settings[kSoundDevice] = step.substr(step.find('=') + 1);
        return true;
    }
    if (step.starts_with("saves=")) {
        run.session.saves = step.substr(step.find('=') + 1);
        return true;
    }
    if (step.starts_with("year=")) {
        run.session.year = int(parseNumber(step.c_str() + step.find('=') + 1));
        return true;
    }
    char *rest = nullptr;
    const uint64_t when = std::strtoull(step.c_str(), &rest, 10);
    if (rest == step.c_str() || *rest != ':')
        return false;
    const std::string what = rest + 1;
    const size_t equals = what.find('=');
    const std::string verb = what.substr(0, equals);
    const std::string object = equals == std::string::npos ? "" : what.substr(equals + 1);
    int x = 0;
    int y = 0;
    if (verb == "key") {
        const bool ctrl = object.starts_with("ctrl+");
        const uint32_t key = keyNamed(ctrl ? object.substr(5) : object);
        player.press(when, key, ctrl ? keymod::kCtrl : 0);
        return key != key::kUnknown;
    }
    if (verb == "type" && !object.empty()) {
        player.type(when, object);
        return true;
    }
    if ((verb == "click" || verb == "move") && std::sscanf(object.c_str(), "%d,%d", &x, &y) == 2) {
        if (verb == "click")
            player.click(when, x, y);
        else
            player.move(when, x, y);
        return true;
    }
    if (verb == "shot" && !object.empty()) {
        player.at(when, [&run, file = run.folder / (object + ".png")] {
            run.written = writeShot(run.player, file) && run.written;
        });
        return true;
    }
    if (verb == "sound" && !object.empty()) {
        player.keepSound();
        player.at(when, [&run, file = run.folder / (object + ".wav")] {
            audio::Sound sound;
            sound.rate = Player::kRate;
            sound.channels = 2;
            sound.samples = run.player.sound();
            run.written = writeFile(file.string().c_str(), audio::encodePcmWav(sound)) && run.written;
        });
        return true;
    }
    if (verb == "playing") {
        player.at(when, [&run, when] {
            std::printf("%.1f s:", double(when) / 1000);
            for (const uint16_t id : run.sounds->playing())
                std::printf(" %d", int(id));
            std::printf("\n");
        });
        return true;
    }
    if (verb == "leave") {
        player.leave(when);
        return true;
    }
    return false;
}

int cmdPlay(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(stderr,
                     "usage: reluva-tool carmen play <game folder> <output folder> <seed> <step>...\n"
                     "  a step: how many milliseconds after the start, a colon, and one of\n"
                     "    key=<name>, or key=ctrl+<name>: %s\n"
                     "    click=<x>,<y>  move=<x>,<y>  type=<words>  shot=<name>  leave\n"
                     "    sound=<name>: writes all that has been heard till then\n"
                     "    playing: says which sounds are\n"
                     "  or, from the start:\n"
                     "    device=%s, %s or %s: what sounds play on\n"
                     "    saves=<folder>: where its agents are kept, which is nowhere without it\n"
                     "    year=<year>: today's, 1990 without it\n",
                     kKeyNames, kSoundBlasterWord, kAdLibWord, kSpeakerWord);
        return 2;
    }
    GameData data;
    if (Error err = data.open(releases(), argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    Run run;
    run.folder = argv[3];
    uint64_t last = 0;
    for (int i = 5; i < argc; ++i) {
        if (!plan(run, argv[i])) {
            std::fprintf(stderr, "no step %s\n", argv[i]);
            return 2;
        }
        last = std::max(last, uint64_t(std::strtoull(argv[i], nullptr, 10)));
    }
    // So that a run without one ends too.
    Player &player = run.player;
    player.leave(last + 1000);
    run.sounds.emplace(player, data, run.session.settings);
    run.session.seed = uint32_t(parseNumber(argv[4]));
    const Error err = play(player, data, *run.sounds, run.session);
    std::printf("%s\n", err ? err.message.c_str() : "left");
    std::printf("%d screens, %.1f seconds, checksum %016" PRIx64 "\n", player.frames(),
                double(player.getMillis()) / 1000, player.checksum());
    return err || !run.written ? 1 : 0;
}

const Commands kCommands(
    "carmen",
    {
        {"play", "<game folder> <output folder> <seed> <step>...",
         "the game played without a window: keys, clicks and typing at the times given, the screen (PNG) and the sound (WAV)",
         cmdPlay},
    });

} // namespace
