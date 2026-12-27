// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that shows a page of the data viewer with
// no one at the keys: keys given in turn, then its picture written out.
// The 3D pages draw in a window's renderer, so they need a display, real
// or virtual (xvfb-run).

#include "backends/platform/sdl3/sdl_system.h"
#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/pages/viewers.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;

// No window of its own: the last 2D frame is kept, its clock moves only as
// it's told, and 3D is a window's, when there's one.
class ViewSystem : public System {
public:
    Surface last;
    uint64_t now = 0;
    System *window = nullptr;
    gfx::Renderer3D *renderer = nullptr;
    bool used3D = false;

    Error initGraphics(int, int, PixelFormat) override {
        used3D = false;
        return Error::success();
    }
    Error init3D(int width, int height, gfx::Renderer3D *&out) override {
        if (!window) {
            out = nullptr;
            return Error::fail("no window: pass -3d, under a display");
        }
        Error err = window->init3D(width, height, out);
        renderer = err ? nullptr : out;
        used3D = !err;
        return err;
    }
    void setPalette(const Color *, int, int) override {}
    void updateScreen(const Surface &s) override { last = s; }
    void setWindowTitle(const std::string &t) override { title = t; }
    bool pollEvent(Event &) override { return false; }
    uint64_t getMillis() const override { return now; }
    void delayMillis(uint32_t) override {}
    Error startAudio(AudioCallback) override { return Error::fail("no audio"); }
    void stopAudio() override {}
    int audioRate() const override { return 44100; }
    std::string title;
};

uint32_t keyOf(const std::string &k) {
    return k == "left"    ? key::kLeft
           : k == "right" ? key::kRight
           : k == "up"    ? key::kUp
           : k == "down"  ? key::kDown
           : k == "pgup"  ? key::kPageUp
           : k == "pgdn"  ? key::kPageDown
           : k == "home"  ? key::kHome
           : k == "end"   ? key::kEnd
           : k == "enter" ? key::kReturn
           : k == "space" ? key::kSpace
           : k == "tab"   ? key::kTab
                          : uint32_t(uint8_t(k[0]));
}

bool writePng(const char *path, const image::Image &img) {
    const std::vector<uint8_t> png = image::encodePng(img);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    return bool(out);
}

int cmdView(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool odyssey view <game folder> <page number> <out.png> [-3d] "
                             "[select:<name> | key | ms:<n> | drag:<dx>,<dy> | wheel:<n> | hold:<key>:<ms>]...\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    const int pageNumber = std::atoi(argv[3]);
    ViewSystem sys;
    std::unique_ptr<SdlSystem> window;
    for (int i = 5; i < argc; ++i)
        if (std::strcmp(argv[i], "-3d") == 0 && !window) {
            window = std::make_unique<SdlSystem>();
            if (Error err = window->init()) {
                std::fprintf(stderr, "-3d: %s\n", err.message.c_str());
                return 1;
            }
            sys.window = window.get();
        }
    std::string ini;
    if (const std::optional<std::filesystem::path> p = fs::findFile(root, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    odyssey::kotor::Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    odyssey::TalkTable talk;
    const std::optional<std::filesystem::path> tlk = fs::findFile(root, "dialog.tlk");
    const bool haveTalk = tlk && !talk.open(*tlk);
    Surface screen;
    screen.create(odyssey::kScreenW, odyssey::kScreenH, PixelFormat::kRGBA32);
    odyssey::ViewerContext ctx{
        sys, screen, "Knights of the Old Republic", root, resources, haveTalk ? &talk : nullptr, nullptr};
    std::vector<std::unique_ptr<odyssey::Page>> pages = odyssey::makePages(ctx);
    if (pageNumber < 1 || size_t(pageNumber) > pages.size()) {
        std::fprintf(stderr, "pages are 1 to %zu\n", pages.size());
        return 2;
    }
    odyssey::Page &page = *pages[size_t(pageNumber - 1)];
    if (page.empty()) {
        std::fprintf(stderr, "page %d has nothing to show\n", pageNumber);
        return 1;
    }
    page.activate();
    for (int i = 5; i < argc; ++i) {
        const std::string k = argv[i];
        if (k == "-3d")
            continue;
        if (k.rfind("select:", 0) == 0) {
            if (!page.select(k.substr(7))) {
                std::fprintf(stderr, "the page has no %s\n", k.c_str() + 7);
                return 1;
            }
            continue;
        }
        if (k.rfind("ms:", 0) == 0) {
            // Time passing, a frame each 20 ms.
            const uint64_t until = sys.now + std::strtoull(k.c_str() + 3, nullptr, 10);
            while (sys.now < until) {
                sys.now += 20;
                page.update(sys.now);
            }
            continue;
        }
        Event ev;
        if (k.rfind("drag:", 0) == 0) {
            char *end = nullptr;
            const int dx = int(std::strtol(k.c_str() + 5, &end, 10));
            const int dy = end && *end == ',' ? int(std::strtol(end + 1, nullptr, 10)) : 0;
            ev.type = EventType::kMouseDown;
            ev.mouseX = 400;
            ev.mouseY = 300;
            ev.button = MouseButton::kLeft;
            page.handleEvent(ev);
            ev.type = EventType::kMouseMove;
            ev.mouseX += dx;
            ev.mouseY += dy;
            page.handleEvent(ev);
            ev.type = EventType::kMouseUp;
            page.handleEvent(ev);
            continue;
        }
        if (k.rfind("wheel:", 0) == 0) {
            ev.type = EventType::kMouseWheel;
            ev.wheelY = std::atoi(k.c_str() + 6);
            for (int n = std::abs(ev.wheelY); n > 0; --n)
                page.handleEvent(ev);
            continue;
        }
        if (k.rfind("hold:", 0) == 0) {
            // A key held down for a time: "hold:w:500".
            const size_t colon = k.find(':', 5);
            ev.type = EventType::kKeyDown;
            ev.key = keyOf(k.substr(5, colon - 5));
            page.handleEvent(ev);
            const uint64_t until =
                sys.now + (colon == std::string::npos ? 500 : std::strtoull(k.c_str() + colon + 1, nullptr, 10));
            while (sys.now < until) {
                sys.now += 20;
                page.update(sys.now);
            }
            ev.type = EventType::kKeyUp;
            page.handleEvent(ev);
            continue;
        }
        ev.type = EventType::kKeyDown;
        ev.key = keyOf(k);
        page.handleEvent(ev);
        ev.type = EventType::kKeyUp;
        page.handleEvent(ev);
    }
    image::Image img;
    if (sys.used3D && sys.renderer) {
        sys.renderer->captureNextFrame();
        sys.now += 20;
        page.update(sys.now);
        img.w = sys.renderer->width();
        img.h = sys.renderer->height();
        if (!sys.renderer->takeCapture(img.rgba)) {
            std::fprintf(stderr, "the frame couldn't be read back\n");
            return 1;
        }
    } else {
        sys.now += 20;
        page.update(sys.now);
        img.w = sys.last.w;
        img.h = sys.last.h;
        img.rgba = sys.last.pixels;
    }
    std::printf("%s\n", sys.title.c_str());
    page.deactivate();
    if (!writePng(argv[4], img)) {
        std::fprintf(stderr, "%s can't be written\n", argv[4]);
        return 1;
    }
    return 0;
}

const Commands kCommands(
    "odyssey",
    {
        {"view",
         "<game folder> <page number> <out.png> [-3d] [select:<name> | key | ms:<n> | drag:<dx>,<dy> | wheel:<n> | hold:<key>:<ms>]...",
         "show a page of the data viewer (1 containers, 2 textures, 3 fonts, 4 menus, 5 models, 6 walkmeshes, 7 areas, 8 text, "
         "9 sounds, 10 films) with the keys given in turn (select: shows an item by name), then write its picture; -3d draws the 3D pages in a window's "
         "renderer, under a display (xvfb-run), without their text",
         cmdView},
    });

} // namespace
