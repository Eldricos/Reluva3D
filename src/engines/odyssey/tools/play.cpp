// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that runs the game with no window and no
// one at the keys: the inputs given in turn, at the times given, its
// frames counted and its overlays and sound as checksums.

#include "common/headless_system.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/engine.h"
#include "engines/odyssey/game/game.h"
#include "engines/odyssey/tools/checks.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// Inputs given at their times; the clock moving as the game waits, the
// sound pulled as it does; the game's frames through a counting renderer.
class PlaySystem : public HeadlessSystem {
public:
    std::deque<std::pair<uint64_t, Event>> inputs;
    uint64_t quitAt = 0;
    bool timedOut = false;
    odyssey::tools::CountingRenderer renderer;
    int64_t soundFrames = 0;
    int64_t soundPeak = 0;
    Md5 sound;
    std::vector<std::string> notes;

    Error init3D(int width, int height, gfx::Renderer3D *&out) override {
        renderer.frameW = width;
        renderer.frameH = height;
        notes.push_back("window " + std::to_string(width) + "x" + std::to_string(height));
        out = &renderer;
        return Error::success();
    }
    bool pollEvent(Event &ev) override {
        if (!inputs.empty() && getMillis() >= inputs.front().first) {
            ev = inputs.front().second;
            inputs.pop_front();
            notes.push_back("at " + std::to_string(getMillis()) + " ms: " + std::to_string(renderer.frames) +
                            " frames, " + std::to_string(renderer.draws) + " draws");
            return true;
        }
        if (inputs.empty() && getMillis() >= quitAt) {
            timedOut = true;
            ev = Event{};
            ev.type = EventType::kQuit;
            return true;
        }
        return false;
    }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!_audio)
            return;
        _pending += int64_t(ms) * audioRate();
        const int frames = int(_pending / 1000);
        _pending %= 1000;
        std::vector<int16_t> buf(size_t(frames) * 2);
        _audio(buf.data(), frames);
        sound.update(buf.data(), buf.size() * sizeof(int16_t));
        soundFrames += frames;
        for (int16_t v : buf)
            soundPeak = std::max<int64_t>(soundPeak, v < 0 ? -int64_t(v) : v);
    }
    Error startAudio(AudioCallback cb) override {
        _audio = std::move(cb);
        return Error::success();
    }
    void stopAudio() override { _audio = nullptr; }

private:
    AudioCallback _audio;
    int64_t _pending = 0;
};

Event mouse(EventType type, const std::string &at) {
    Event ev;
    ev.type = type;
    ev.button = MouseButton::kLeft;
    std::sscanf(at.c_str(), "%d,%d", &ev.mouseX, &ev.mouseY);
    return ev;
}

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey play <game folder> [ms:<n> | key | hold:<key>:<ms> | "
                             "type:<text> | move:<x>,<y> | click:<x>,<y> | quit]...\n");
        return 2;
    }
    PlaySystem sys;
    uint64_t at = 0;
    for (int i = 3; i < argc; ++i) {
        const std::string step = argv[i];
        if (step.rfind("ms:", 0) == 0) {
            at += std::strtoull(step.c_str() + 3, nullptr, 10);
        } else if (step == "key") {
            Event ev;
            ev.type = EventType::kKeyDown;
            ev.key = key::kSpace;
            sys.inputs.emplace_back(at, ev);
            ev.type = EventType::kKeyUp;
            sys.inputs.emplace_back(at, ev);
        } else if (step.rfind("hold:", 0) == 0 && step.size() > 7 && step[6] == ':') {
            Event ev;
            ev.type = EventType::kKeyDown;
            ev.key = uint32_t(uint8_t(step[5]));
            sys.inputs.emplace_back(at, ev);
            at += std::strtoull(step.c_str() + 7, nullptr, 10);
            ev.type = EventType::kKeyUp;
            sys.inputs.emplace_back(at, ev);
        } else if (step == "quit") {
            Event ev;
            ev.type = EventType::kQuit;
            sys.inputs.emplace_back(at, ev);
        } else if (step.rfind("type:", 0) == 0) {
            Event ev;
            ev.type = EventType::kTextInput;
            std::snprintf(ev.text, sizeof(ev.text), "%s", step.c_str() + 5);
            sys.inputs.emplace_back(at, ev);
        } else if (step.rfind("move:", 0) == 0) {
            sys.inputs.emplace_back(at, mouse(EventType::kMouseMove, step.substr(5)));
        } else if (step.rfind("click:", 0) == 0) {
            sys.inputs.emplace_back(at, mouse(EventType::kMouseMove, step.substr(6)));
            sys.inputs.emplace_back(at, mouse(EventType::kMouseDown, step.substr(6)));
            sys.inputs.emplace_back(at + 100, mouse(EventType::kMouseUp, step.substr(6)));
        } else {
            std::fprintf(stderr, "%s isn't a step\n", step.c_str());
            return 2;
        }
    }
    // A minute after the last step, if the game's still running.
    sys.quitAt = at + 60000;
    GameTarget target;
    target.path = argv[2];
    target.engineId = "odyssey";
    target.gameId = "kotor";
    const Error err = odyssey::runGame(sys, target);
    for (const std::string &n : sys.notes)
        std::printf("%s\n", n.c_str());
    std::printf("pointer: %s, %d changes, last %dx%d\n", sys.cursorVisible() ? "shown" : "hidden", sys.cursorChanges(),
                sys.cursor().w, sys.cursor().h);
    std::printf("sound: %lld frames, peak %lld, %s\n", static_cast<long long>(sys.soundFrames),
                static_cast<long long>(sys.soundPeak), sys.sound.hexDigest().c_str());
    std::printf("frames: %zu, %zu draws, %zu meshes, %zu textures, overlays %s\n", sys.renderer.frames,
                sys.renderer.draws, sys.renderer.meshes, sys.renderer.textures,
                sys.renderer.overlays.hexDigest().c_str());
    std::printf("play: ended at %llu ms, %s%s\n", static_cast<unsigned long long>(sys.getMillis()),
                err ? ("error: " + err.message).c_str() : "returned", sys.timedOut ? ", timed out" : ", by the game");
    return err ? 1 : 0;
}

const Commands kCommands("odyssey", {
                                        {"play",
                                         "<game folder> [ms:<n> | key | hold:<key>:<ms> | type:<text> | "
                                         "move:<x>,<y> | click:<x>,<y> | quit]...",
                                         "run the game with no window: the inputs given at the times the ms: steps "
                                         "make, a key held as long as given, the frames counted, their overlays and "
                                         "the sound as checksums; quit closes the window",
                                         cmdPlay},
                                    });

} // namespace
