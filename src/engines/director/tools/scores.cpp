// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Director command for scores: a movie's or a film loop's
// frames, with what is in each channel.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/director/formats/cast.h"
#include "engines/director/formats/score.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::director;

std::string named(MemberRef what) {
    return std::to_string(what.cast) + ":" + std::to_string(what.member);
}

void printBehaviors(const Score &score, uint32_t attached) {
    if (const Span *span = score.span(attached))
        for (const Behavior &behavior : span->behaviors)
            std::printf("        script %s %s\n", named(behavior.script).c_str(),
                        text::windows1252ToUtf8(behavior.settings).c_str());
}

/** One line for a frame, of its special channels. */
void printFrame(const Score &score, size_t index, const std::vector<Label> &labels) {
    const Frame &frame = score.frames()[index];
    size_t sprites = 0;
    for (const Sprite &sprite : frame.sprites)
        sprites += sprite.empty() ? 0 : 1;
    std::printf("%4zu  %3zu sprites", index + 1, sprites);
    if (frame.tempo > 0)
        std::printf(", tempo %d", frame.tempo);
    if (frame.wait.what != Wait::For::kNothing)
        std::printf(", waits for %s", describe(frame.wait).c_str());
    if (frame.script.member)
        std::printf(", script %s", named(frame.script).c_str());
    if (frame.transition.member)
        std::printf(", transition %s", named(frame.transition).c_str());
    for (size_t i = 0; i < 2; ++i)
        if (frame.sounds[i].member)
            std::printf(", sound %zu %s", i + 1, named(frame.sounds[i]).c_str());
    if (frame.palette.member)
        std::printf(", palette %s", named(frame.palette).c_str());
    for (const Label &label : labels)
        if (label.frame == int(index) + 1)
            std::printf("  \"%s\"", text::windows1252ToUtf8(label.name).c_str());
    std::printf("\n");
}

void printSprites(const Score &score, const Frame &frame) {
    printBehaviors(score, frame.scriptAttached);
    for (size_t i = 0; i < frame.sprites.size(); ++i) {
        const Sprite &sprite = frame.sprites[i];
        if (sprite.empty())
            continue;
        std::printf("%4zu  member %-8s ink %-2d %-9s colours %d,%d  at %d,%d  %dx%d\n", i + 1,
                    named(sprite.what).c_str(), int(sprite.ink),
                    sprite.blends() ? ("blend " + std::to_string(sprite.blend)).c_str() : "", int(sprite.foreground),
                    int(sprite.background), sprite.x, sprite.y, sprite.width, sprite.height);
        printBehaviors(score, sprite.attached);
    }
}

int cmdScore(int argc, char **argv) {
    // A film loop's number first, where the file is a cast, then a frame's.
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool director score <file.dxr> [frame]\n"
                             "       reluva-tool director score <file.cxt> <film loop> [frame]\n");
        return 2;
    }
    Cast cast;
    if (Error err = cast.open(argv[2])) {
        std::fprintf(stderr, "%s %s\n", argv[2], err.message.c_str());
        return 1;
    }
    const MovieFile &file = cast.file();
    Score score;
    std::vector<Label> labels;
    int next = 3;
    Error err;
    if (file.isCast()) {
        const Member *loop = argc > next ? cast.find(std::atoi(argv[next])) : nullptr;
        ++next;
        if (!loop || loop->kind != MemberKind::kFilmLoop) {
            std::fprintf(stderr, "%s is a cast: name one of its film loops (see members)\n", argv[2]);
            return 1;
        }
        err = score.read(cast.media(*loop, "SCVW"));
    } else {
        err = score.read(file.data(file.find("VWSC")));
        if (const uint32_t chunk = file.find("VWLB"); chunk && !err)
            err = readLabels(file.data(chunk), labels);
    }
    if (err) {
        std::fprintf(stderr, "%s %s\n", argv[2], err.message.c_str());
        return 1;
    }
    if (argc <= next) {
        for (size_t i = 0; i < score.frames().size(); ++i)
            printFrame(score, i, labels);
        return 0;
    }
    const int number = std::atoi(argv[next]);
    if (number < 1 || size_t(number) > score.frames().size()) {
        std::fprintf(stderr, "there are frames 1 to %zu\n", score.frames().size());
        return 1;
    }
    printFrame(score, size_t(number) - 1, labels);
    printSprites(score, score.frames()[size_t(number) - 1]);
    return 0;
}

const tool::Commands
    kCommands("director",
              {
                  {"score", "<file.dxr | file.cxt film loop> [frame]",
                   "list the frames of a movie's or a film loop's score, or what is in one frame's channels", cmdScore},
              });

} // namespace
