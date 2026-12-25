// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero menus: walks the menus without a window, by the game's
// own scripts.

#include "common/fs.h"
#include "common/random.h"
#include "devtools/tool.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/shell.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

constexpr float kFrame = 1.0f / 30;
constexpr int kLongestWait = 30 * 60; // frames
constexpr int kRate = 44100;
constexpr int kWander = 400;      // things done
constexpr size_t kTold = 8;       // of them, that led to an error
constexpr int kLongestPause = 30; // frames between them

// Gives out ids and draws nothing.
class BlindRenderer : public gfx::Renderer3D {
public:
    Error createTexture(int, int, const uint8_t *, const gfx::TextureParams &, gfx::TextureId &out) override {
        out = gfx::TextureId(++_last);
        return Error::success();
    }
    Error updateTextures(const std::vector<gfx::TextureRegion> &) override { return Error::success(); }
    void destroyTexture(gfx::TextureId) override {}
    Error createMesh(const std::vector<gfx::Vertex> &, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = gfx::MeshId(++_last);
        return Error::success();
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = gfx::MeshId(++_last);
        return Error::success();
    }
    Error setMeshVertices(gfx::MeshId, const std::vector<gfx::Vertex> &) override { return Error::success(); }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return Error::success(); }
    void destroyMesh(gfx::MeshId) override {}
    int width() const override { return swbf::kShellWidth; }
    int height() const override { return swbf::kShellHeight; }
    std::string deviceName() const override { return "none"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override {}
    void draw(const gfx::DrawCall &) override {}
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *) override {}
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }

private:
    uint32_t _last = 0;
};

// The menus, and what's been done to them from the command line.
class Walk {
public:
    Walk(swbf::Shell &shell) : _shell(shell) {}

    // A step: "enter", "esc", "up" and so on; "x,y" a click there; "=text"
    // typed; "~screen" waits for one; "!code" runs a script; a number waits
    // so many seconds; "?" lists the texts shown; "*seed" does kWander things
    // by chance, to find the scripts' errors.
    bool step(const std::string &step) {
        if (step == "?") {
            list();
            return true;
        }
        if (step[0] == '~')
            return waitFor(step.substr(1));
        if (step[0] == '*') {
            wander(uint32_t(std::strtoul(step.c_str() + 1, nullptr, 10)));
            return true;
        }
        if (step[0] == '!') {
            _shell.host().runText(step.substr(1));
        } else if (step[0] == '=') {
            for (const char c : step.substr(1)) {
                Event event;
                event.type = EventType::kTextInput;
                event.text[0] = c;
                _shell.handle(event);
            }
        } else if (const size_t comma = step.find(','); comma != std::string::npos) {
            click(std::atoi(step.c_str()), std::atoi(step.c_str() + comma + 1));
        } else if ((step[0] >= '0' && step[0] <= '9') || step[0] == '.') {
            for (int i = 0; i < int(std::atof(step.c_str()) / double(kFrame)); ++i)
                frame();
        } else if (const uint32_t key = keyNamed(step)) {
            press(key);
        } else {
            std::fprintf(stderr, "there's no step %s\n", step.c_str());
            return false;
        }
        frame();
        frame();
        return true;
    }

    void frame() {
        _shell.update(kFrame);
        _shell.draw();
    }

    // What shows: the screen, and a popup or an error over it.
    std::string shown() const {
        const InterfaceScreens &screens = _shell.screens();
        return screens.screen() + (screens.popup().empty() ? "" : " + " + screens.popup()) +
               (screens.error().empty() ? "" : " + " + screens.error());
    }

    // The texts on the screen and where: "x,y text".
    void list() const {
        for (const Shown &text : texts())
            std::printf("  %d,%d %s\n", text.x, text.y, text.text.c_str());
    }

private:
    struct Shown {
        int x = 0;
        int y = 0;
        std::string text;
    };

    std::vector<Shown> texts() const {
        std::vector<Shown> out;
        for (const InterfaceObject *top : _shell.screens().shown())
            listIn(*top, out);
        return out;
    }

    static void listIn(const InterfaceObject &object, std::vector<Shown> &out) {
        if (!object.visible)
            return;
        const auto *text = dynamic_cast<const InterfaceText *>(&object);
        if (text && !text->text.empty()) {
            const gfx::Mat4 place = placeOf(object, float(swbf::kShellWidth), float(swbf::kShellHeight));
            const InterfaceRect rect = object.displayRect();
            const gfx::Vec3 at =
                gfx::transformPoint(place, {(rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2, 0});
            out.push_back({int(at[0]), int(at[1]), swbf::toUtf8(text->text)});
        }
        for (const auto &child : object.children)
            listIn(*child, out);
    }

    // Clicks what's shown and presses keys, saying what led to each error.
    void wander(uint32_t seed) {
        std::mt19937 generator(seed);
        std::deque<std::string> steps;
        auto known = _shell.problems();
        for (int i = 0; i < kWander && !_shell.isEntering() && !_shell.isLeaving(); ++i) {
            const std::vector<Shown> on = texts();
            std::string did = shown() + ": ";
            if (const uint32_t what = random::below(generator, 10); what < 7 && !on.empty()) {
                const Shown &text = on[random::below(generator, uint32_t(on.size()))];
                click(text.x, text.y);
                did += "click " + text.text;
            } else {
                static constexpr std::array kKeys{"enter", "esc", "up", "down", "left", "right", "space", "back"};
                const std::string name = kKeys[random::below(generator, uint32_t(kKeys.size()))];
                press(keyNamed(name));
                did += name;
            }
            steps.push_back(did);
            if (steps.size() > kTold)
                steps.pop_front();
            const int wait = random::between(generator, 1, kLongestPause);
            for (int j = 0; j < wait; ++j)
                frame();
            const auto &problems = _shell.problems();
            if (problems.size() == known.size())
                continue;
            for (const std::string &problem : problems)
                if (known.insert(problem).second)
                    std::printf("%s, after:\n", problem.c_str());
            for (const std::string &step : steps)
                std::printf("  %s\n", step.c_str());
        }
    }

    static uint32_t keyNamed(const std::string &name) {
        static const std::map<std::string, uint32_t> kNames{
            {"enter", key::kReturn}, {"esc", key::kEscape},  {"up", key::kUp},       {"down", key::kDown},
            {"left", key::kLeft},    {"right", key::kRight}, {"space", key::kSpace}, {"back", key::kBackspace}};
        const auto it = kNames.find(name);
        return it == kNames.end() ? 0 : it->second;
    }

    void press(uint32_t key) {
        Event event;
        event.type = EventType::kKeyDown;
        event.key = key;
        _shell.handle(event);
        frame();
        event.type = EventType::kKeyUp;
        _shell.handle(event);
    }

    void click(int x, int y) {
        Event event;
        event.type = EventType::kMouseMove;
        event.mouseX = x;
        event.mouseY = y;
        _shell.handle(event);
        frame();
        frame();
        event.type = EventType::kMouseDown;
        event.button = MouseButton::kLeft;
        _shell.handle(event);
        frame();
        event.type = EventType::kMouseUp;
        _shell.handle(event);
    }

    bool waitFor(const std::string &screen) {
        for (int i = 0; i < kLongestWait && _shell.screens().screen() != screen; ++i)
            frame();
        return _shell.screens().screen() == screen;
    }

    swbf::Shell &_shell;
};

int cmdMenus(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool zero menus <game folder> <save folder> [step ...]\n"
                             "a step: enter esc up down left right space back, x,y (a click), =text, seconds,\n"
                             "~screen (waits for it), !code (a script), ? (lists the texts shown),\n"
                             "*seed (many by chance, to find errors)\n");
        return 2;
    }
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    BlindRenderer renderer;
    audio::Mixer mixer(kRate);
    std::unique_ptr<swbf::Shell> shell;
    if (!err) {
        shell = std::make_unique<swbf::Shell>(renderer, mixer, catalog, swbf::ShellState(*dir, argv[3]));
        err = shell->start();
    }
    bool ok = !err;
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    if (!shell)
        return 1;
    Walk walk(*shell);
    walk.frame();
    for (int i = 4; i < argc && ok; ++i) {
        ok = walk.step(argv[i]);
        std::printf("%s: %s\n", argv[i], walk.shown().c_str());
    }
    for (const swbf::Mission &mission : shell->missions())
        if (shell->isEntering())
            std::printf("to play: %s\n", mission.map.c_str());
    for (const std::string &problem : shell->problems())
        std::printf("problem: %s\n", problem.c_str());
    return ok && shell->problems().empty() ? 0 : 1;
}

const Commands kCommands("zero", {{"menus", "<game folder> <save folder> [step ...]",
                                   "walk the menus without a window, by the game's own scripts", cmdMenus}});

} // namespace
