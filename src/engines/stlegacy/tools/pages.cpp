// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for the data viewer's pages:
// every page's every item drawn, a line each with the status the page
// shows, then a summary that names nothing of the game's; or one page
// drawn after the keys given, as a PNG. With -gpu, the pages that draw on
// the GPU draw there, by SDL's offscreen video driver where there's no
// display, at the Graphics Detail -detail names; `bench` times them there
// at every level.

#include "common/events.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "engines/stlegacy/render/model_gpu.h"
#include "engines/stlegacy/pages/pages.h"
#include "image/image.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <memory>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace stl = reluva::stlegacy;
namespace text = reluva::text;

// A key as written on the command line: a name, or a character.
bool parseKey(const std::string &arg, uint32_t &out) {
    namespace key = reluva::key;
    static const std::map<std::string, uint32_t> kNames = {
        {"left", key::kLeft}, {"right", key::kRight}, {"up", key::kUp},
        {"down", key::kDown}, {"pgup", key::kPageUp}, {"pgdn", key::kPageDown},
        {"home", key::kHome}, {"end", key::kEnd},     {"space", key::kSpace},
    };
    auto it = kNames.find(text::toLower(arg));
    if (it != kNames.end()) {
        out = it->second;
        return true;
    }
    if (arg.size() == 1) {
        out = uint8_t(arg[0]);
        return true;
    }
    return false;
}

stl::Page *findPage(std::vector<std::unique_ptr<stl::Page>> &pages, const std::string &name) {
    for (auto &p : pages)
        if (text::equalsIgnoreCase(p->name(), name))
            return p.get();
    return nullptr;
}

// The GPU, for -gpu: SDL's offscreen driver unless one is asked for.
struct Gpu {
    std::unique_ptr<reluva::SdlSystem> system;
    reluva::gfx::Renderer3D *renderer = nullptr;

    Error open() {
        if (!std::getenv("SDL_VIDEODRIVER"))
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
        system = std::make_unique<reluva::SdlSystem>();
        if (Error err = system->init())
            return err;
        return system->init3D(stl::kViewerW, stl::kViewerH, renderer);
    }
};

// Takes -gpu out of the arguments; whether it was there.
bool takeGpu(int &argc, char **argv) {
    bool found = false;
    int out = 0;
    for (int i = 0; i < argc; ++i) {
        if (i >= 3 && std::strcmp(argv[i], "-gpu") == 0) {
            found = true;
            continue;
        }
        argv[out++] = argv[i];
    }
    argc = out;
    return found;
}

// Takes -detail <level> out of the arguments (low, medium, high or
// veryhigh); false for a level not known.
bool takeDetail(int &argc, char **argv, stl::GraphicsDetail &detail) {
    bool ok = true;
    int out = 0;
    for (int i = 0; i < argc; ++i) {
        if (i >= 3 && std::strcmp(argv[i], "-detail") == 0 && i + 1 < argc) {
            const std::string name = text::toLower(argv[++i]);
            ok = false;
            for (size_t l = 0; l < stl::kGraphicsDetailCount; ++l) {
                std::string known = text::toLower(stl::graphicsDetailName(stl::GraphicsDetail(l)));
                known.erase(std::remove(known.begin(), known.end(), ' '), known.end());
                if (name == known) {
                    detail = stl::GraphicsDetail(l);
                    ok = true;
                }
            }
            continue;
        }
        argv[out++] = argv[i];
    }
    argc = out;
    return ok;
}

// Takes -shaders <card> out of the arguments (ps2b, ps20 or ps11); false
// for one not known.
bool takeShaders(int &argc, char **argv, stl::PixelShaders &shaders) {
    bool ok = true;
    int out = 0;
    for (int i = 0; i < argc; ++i) {
        if (i >= 3 && std::strcmp(argv[i], "-shaders") == 0 && i + 1 < argc) {
            ok = stl::parsePixelShaders(argv[++i], shaders);
            continue;
        }
        argv[out++] = argv[i];
    }
    argc = out;
    return ok;
}

std::string pageNames(const std::vector<std::unique_ptr<stl::Page>> &pages) {
    std::string out;
    for (const auto &p : pages)
        out += (out.empty() ? "" : ", ") + std::string(p->name());
    return out;
}

// Every item of the pages named (all without), each drawn as the viewer
// would draw it on stepping to it.
int cmdPages(int argc, char **argv) {
    const bool gpu = takeGpu(argc, argv);
    stl::GraphicsDetail detail = stl::GraphicsDetail::kLow;
    stl::PixelShaders shaders = stl::PixelShaders::kPs2b;
    if (!takeDetail(argc, argv, detail) || !takeShaders(argc, argv, shaders) || argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy pages <game folder> [page...] [-gpu] [-detail <level>] "
                             "[-shaders ps2b|ps20|ps11]\n");
        return 2;
    }
    Gpu device;
    if (gpu)
        if (Error err = device.open()) {
            std::fprintf(stderr, "-gpu: %s\n", err.message.c_str());
            return 1;
        }
    stl::ViewerData data;
    if (Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    auto pages = stl::makePages(data);
    std::vector<stl::Page *> chosen;
    for (int i = 3; i < argc; ++i) {
        stl::Page *p = findPage(pages, argv[i]);
        if (!p) {
            std::fprintf(stderr, "no page %s: the pages are %s\n", argv[i], pageNames(pages).c_str());
            return 2;
        }
        chosen.push_back(p);
    }
    if (chosen.empty())
        for (auto &p : pages)
            chosen.push_back(p.get());
    for (stl::Page *p : chosen) {
        p->setDetail(detail);
        p->setShaders(shaders);
    }
    reluva::Surface screen;
    screen.create(stl::kViewerW, stl::kViewerH, reluva::PixelFormat::kRGBA32);
    size_t items = 0;
    size_t shown = 0;
    for (stl::Page *p : chosen) {
        size_t pageShown = 0;
        for (size_t i = 0; i < p->count(); ++i) {
            p->select(i);
            if (!gpu || !p->drawGpu(*device.renderer, screen))
                p->draw(screen);
            pageShown += p->shown();
            std::printf("%s %s\n", p->shown() ? "shown" : "not shown", p->status().c_str());
        }
        std::printf("%s: %zu items, %zu shown, %zu not\n", p->name(), p->count(), pageShown, p->count() - pageShown);
        p->leave();
        items += p->count();
        shown += pageShown;
    }
    std::printf("pages: %zu pages, %zu items, %zu shown, %zu not\n", chosen.size(), items, shown, items - shown);
    return 0;
}

// One page drawn as the viewer would after the keys given, saved as a PNG:
// for checking pages without a window.
int cmdPage(int argc, char **argv) {
    const bool gpu = takeGpu(argc, argv);
    stl::GraphicsDetail detail = stl::GraphicsDetail::kLow;
    stl::PixelShaders shaders = stl::PixelShaders::kPs2b;
    if (!takeDetail(argc, argv, detail) || !takeShaders(argc, argv, shaders) || argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy page <game folder> <page> [keys...] <out.png> [-gpu] "
                             "[-detail <level>] [-shaders ps2b|ps20|ps11]\n"
                             "  keys: left right up down pgup pgdn home end space, a character, or #<n>: item n\n");
        return 2;
    }
    stl::ViewerData data;
    if (Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    auto pages = stl::makePages(data);
    stl::Page *page = findPage(pages, argv[3]);
    if (!page || page->count() == 0) {
        std::fprintf(stderr, "no page %s, or nothing on it: the pages are %s\n", argv[3], pageNames(pages).c_str());
        return 1;
    }
    page->setDetail(detail);
    page->setShaders(shaders);
    for (int i = 4; i < argc - 1; ++i) {
        if (argv[i][0] == '#' && argv[i][1]) {
            page->select(size_t(std::max(1, std::atoi(argv[i] + 1)) - 1));
            continue;
        }
        uint32_t key = 0;
        if (!parseKey(argv[i], key)) {
            std::fprintf(stderr, "not a key: %s\n", argv[i]);
            return 2;
        }
        page->handleKey(key);
    }
    reluva::Surface screen;
    screen.create(stl::kViewerW, stl::kViewerH, reluva::PixelFormat::kRGBA32);
    reluva::image::Image img;
    img.w = screen.w;
    img.h = screen.h;
    Gpu device;
    if (gpu)
        if (Error err = device.open()) {
            std::fprintf(stderr, "-gpu: %s\n", err.message.c_str());
            return 1;
        }
    bool drawn = false;
    if (gpu) {
        device.renderer->captureNextFrame();
        drawn = page->drawGpu(*device.renderer, screen) && device.renderer->takeCapture(img.rgba) &&
                img.rgba.size() == screen.pixels.size();
        // The capture is the frame alone: the overlay laid over it as
        // presenting does, by its alpha.
        for (size_t i = 0; drawn && i < img.rgba.size(); i += 4) {
            const int a = screen.pixels[i + 3];
            for (size_t k = 0; k < 3; ++k)
                img.rgba[i + k] = uint8_t((screen.pixels[i + k] * a + img.rgba[i + k] * (255 - a)) / 255);
            img.rgba[i + 3] = 255;
        }
    }
    if (!drawn) {
        page->draw(screen);
        img.rgba.assign(screen.pixels.begin(), screen.pixels.end());
    }
    page->leave();
    if (!reluva::writeFile(argv[argc - 1], reluva::image::encodePng(img))) {
        std::fprintf(stderr, "can't write %s\n", argv[argc - 1]);
        return 1;
    }
    std::printf("%s\n", page->status().c_str());
    return 0;
}

// Every item of a page drawn on the GPU at each Graphics Detail, a frame
// to make what it needs and then `frames` timed: the draws, passes,
// shadow maps and targets of a frame, then the frame times. The counts
// don't change from run to run; the times do, with the machine and what
// else it runs.
int cmdBench(int argc, char **argv) {
    int frames = 4;
    size_t limit = 0;
    int out = 0;
    for (int i = 0; i < argc; ++i) {
        if (i >= 3 && i + 1 < argc && (std::strcmp(argv[i], "-frames") == 0 || std::strcmp(argv[i], "-items") == 0)) {
            const int n = std::max(1, std::atoi(argv[i + 1]));
            if (argv[i][1] == 'f')
                frames = n;
            else
                limit = size_t(n);
            ++i;
            continue;
        }
        argv[out++] = argv[i];
    }
    argc = out;
    stl::PixelShaders shaders = stl::PixelShaders::kPs2b;
    if (!takeShaders(argc, argv, shaders) || argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy bench <game folder> [page] [-frames n] [-items n] "
                             "[-shaders ps2b|ps20|ps11]\n");
        return 2;
    }
    Gpu device;
    if (Error err = device.open()) {
        std::fprintf(stderr, "bench: %s\n", err.message.c_str());
        return 1;
    }
    stl::ViewerData data;
    if (Error err = data.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    auto pages = stl::makePages(data);
    stl::Page *page = findPage(pages, argc > 3 ? argv[3] : "models");
    if (!page) {
        std::fprintf(stderr, "no page %s: the pages are %s\n", argv[3], pageNames(pages).c_str());
        return 2;
    }
    page->setShaders(shaders);
    reluva::Surface screen;
    screen.create(stl::kViewerW, stl::kViewerH, reluva::PixelFormat::kRGBA32);
    const size_t items = limit ? std::min(limit, page->count()) : page->count();
    std::printf("bench: %s, %zu items, %d frames each, on %s\n", page->name(), items, frames,
                device.renderer->deviceName().c_str());
    for (size_t l = 0; l < stl::kGraphicsDetailCount; ++l) {
        page->setDetail(stl::GraphicsDetail(l));
        stl::GpuStats sum;
        size_t drawn = 0;
        size_t shadowed = 0;
        std::vector<double> times;
        for (size_t i = 0; i < items; ++i) {
            page->select(i);
            if (!page->drawGpu(*device.renderer, screen) || !page->gpuStats())
                continue;
            ++drawn;
            for (int f = 0; f < frames; ++f) {
                const auto t0 = std::chrono::steady_clock::now();
                page->drawGpu(*device.renderer, screen);
                const auto t1 = std::chrono::steady_clock::now();
                times.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
            }
            const stl::GpuStats &s = *page->gpuStats();
            sum.draws += s.draws;
            sum.passes += s.passes;
            sum.shadowDraws += s.shadowDraws;
            shadowed += s.shadowSize > 0;
            sum.targets = std::max(sum.targets, s.targets);
        }
        page->leave();
        std::stable_sort(times.begin(), times.end(), [](double a, double b) { return a < b; });
        double total = 0;
        for (const double t : times)
            total += t;
        const double median = times.empty() ? 0 : times[times.size() / 2];
        std::printf("bench %s: %zu drawn; a frame of each: %zu draws, %zu passes, %zu into %zu shadow maps; at most "
                    "%zu targets\n",
                    stl::graphicsDetailName(stl::GraphicsDetail(l)), drawn, sum.draws, sum.passes, sum.shadowDraws,
                    shadowed, sum.targets);
        std::printf("bench %s: frame times %.2f ms median, %.2f ms mean, %.2f ms longest (not repeatable)\n",
                    stl::graphicsDetailName(stl::GraphicsDetail(l)), median,
                    times.empty() ? 0 : total / double(times.size()), times.empty() ? 0 : times.back());
    }
    return 0;
}

const Commands kCommands("stlegacy",
                         {
                             {"pages", "<game folder> [page...] [-gpu] [-detail <level>]",
                              "every item of the data viewer's pages (or those named) drawn, a line each with what "
                              "the page shows of it, then counts of those shown and not; -gpu: on the GPU where a "
                              "page can, at the Graphics Detail named (low, medium, high or veryhigh; low without)",
                              cmdPages},
                             {"bench", "<game folder> [page] [-frames n] [-items n]",
                              "a page's items (the models without one) drawn on the GPU at each Graphics Detail: what "
                              "a frame draws, then how long frames take",
                              cmdBench},
                             {"page", "<game folder> <page> [keys...] <out.png> [-gpu] [-detail <level>]",
                              "one of the data viewer's pages drawn after the keys given (#<n> for its item n), as a "
                              "PNG; -gpu: on the GPU where the page can, at the Graphics Detail named",
                              cmdPage},
                         });

} // namespace
