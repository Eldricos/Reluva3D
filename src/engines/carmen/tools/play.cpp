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
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::carmen;
using namespace reluva::tool;

constexpr std::string_view kWhenStill = "still"; // or "still+", as a number's sign can go before it
constexpr std::string_view kThen = "then";       // likewise
constexpr uint64_t kLongest = 3600000;           // that a run goes on, if a screen is waited for that's never still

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
    GameData data;
    std::filesystem::path folder; // where it writes to
    Player player;
    Session session;
    std::optional<Sounds> sounds;
    uint64_t last = 0;                           // of the times that a step so far is at
    bool written = true;                         // whether all it wrote was
    using Todo = std::function<void(uint64_t)>;  // given the time to do it at
    std::shared_ptr<std::vector<Todo>> together; // what's done from the last time that nothing changes on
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
    const size_t colon = step.find(':');
    if (colon == std::string::npos)
        return false;
    // Does it at a time, or when the game waits for it.
    std::function<void(Run::Todo)> in;
    const bool still = step.starts_with(kWhenStill);
    const bool then = step.starts_with(kThen);
    const char *time = step.c_str() + (still ? kWhenStill.size() : then ? kThen.size() : 0);
    char *rest = nullptr;
    const uint64_t when = std::strtoull(time, &rest, 10);
    if (rest != step.c_str() + colon || (rest == time && !still) || (then && !run.together))
        return false;
    if (still) {
        run.together = std::make_shared<std::vector<Run::Todo>>();
        run.player.whenStill(
            [together = run.together](uint64_t now) {
                for (const Run::Todo &todo : *together)
                    todo(now);
            },
            run.last);
    }
    if (still || then) {
        in = [&run, when](Run::Todo todo) {
            run.together->push_back([todo = std::move(todo), when](uint64_t now) { todo(now + when); });
        };
    } else {
        run.last = std::max(run.last, when);
        in = [when](const Run::Todo &todo) { todo(when); };
    }
    const std::string what = step.substr(colon + 1);
    const size_t equals = what.find('=');
    const std::string verb = what.substr(0, equals);
    const std::string object = equals == std::string::npos ? "" : what.substr(equals + 1);
    int x = 0;
    int y = 0;
    if (verb == "key") {
        const bool ctrl = object.starts_with("ctrl+");
        const uint32_t key = keyNamed(ctrl ? object.substr(5) : object);
        in([&player, key, ctrl](uint64_t when) { player.press(when, key, ctrl ? keymod::kCtrl : 0); });
        return key != key::kUnknown;
    }
    if (verb == "type" && !object.empty()) {
        in([&player, object](uint64_t when) { player.type(when, object); });
        return true;
    }
    if (verb == "text") {
        // From the player's own files, so that nothing of theirs has to be in a script.
        TextList list;
        int which = 0;
        if (std::sscanf(object.c_str(), "%d,%d", &x, &which) != 2 || run.data.loadTexts(uint16_t(x), list) ||
            which < 1 || which > int(list.strings.size()))
            return false;
        in([&player, words = run.data.writeOut(list.strings[size_t(which) - 1])](uint64_t when) {
            player.type(when, words);
        });
        return true;
    }
    if ((verb == "click" || verb == "move") && std::sscanf(object.c_str(), "%d,%d", &x, &y) == 2) {
        in([&player, verb, x, y](uint64_t when) {
            if (verb == "click")
                player.click(when, x, y);
            else
                player.move(when, x, y);
        });
        return true;
    }
    if (verb == "shot" && !object.empty()) {
        in([&run, file = run.folder / (object + ".png")](uint64_t when) {
            run.player.at(when, [&run, file] { run.written = writeShot(run.player, file) && run.written; });
        });
        return true;
    }
    if (verb == "sound" && !object.empty()) {
        player.keepSound();
        in([&run, file = run.folder / (object + ".wav")](uint64_t when) {
            run.player.at(when, [&run, file] {
                audio::Sound sound;
                sound.rate = Player::kRate;
                sound.channels = 2;
                sound.samples = run.player.sound();
                run.written = writeFile(file.string().c_str(), audio::encodePcmWav(sound)) && run.written;
            });
        });
        return true;
    }
    if (verb == "playing") {
        in([&run](uint64_t when) {
            run.player.at(when, [&run, when] {
                std::printf("%.1f s:", double(when) / 1000);
                for (const uint16_t id : run.sounds->playing())
                    std::printf(" %d", int(id));
                std::printf("\n");
            });
        });
        return true;
    }
    if (verb == "leave") {
        in([&player](uint64_t when) { player.leave(when); });
        return true;
    }
    return false;
}

int cmdPlay(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(
            stderr,
            "usage: reluva-tool carmen play <game folder> <output folder> <seed> <step>...\n"
            "  a step: how many milliseconds after the start, or \"still\" for once nothing has changed on the screen\n"
            "  for %d ms after the steps before, or \"still+<ms>\" for so long after that, or \"then+<ms>\"\n"
            "  for so long after the last screen that was still; a colon; and one of\n"
            "    key=<name>, or key=ctrl+<name>: %s\n"
            "    click=<x>,<y>  move=<x>,<y>  type=<words>  shot=<name>  leave\n"
            "    text=<list>,<number>: types a text of CAR4.DAT, counted from 1\n"
            "    sound=<name>: writes all that has been heard till then\n"
            "    playing: says which sounds are\n"
            "  or, from the start:\n"
            "    device=%s, %s or %s: what sounds play on\n"
            "    saves=<folder>: where its agents are kept, which is nowhere without it\n"
            "    year=<year>: today's, 1990 without it\n",
            int(Player::kStill), kKeyNames, kSoundBlasterWord, kAdLibWord, kSpeakerWord);
        return 2;
    }
    Run run;
    GameData &data = run.data;
    if (Error err = data.open(releases(), argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    run.folder = argv[3];
    bool waits = false;
    for (int i = 5; i < argc; ++i) {
        if (!plan(run, argv[i])) {
            std::fprintf(stderr, "no step %s\n", argv[i]);
            return 2;
        }
        waits = waits || std::string_view(argv[i]).starts_with(kWhenStill);
    }
    // So that a run without one ends too.
    Player &player = run.player;
    player.leave(waits ? kLongest : run.last + 1000);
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
