// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's iShell command that plays a title without a window, from a list of moves: to walk through it and
// see what it reports.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/ishell/game/panorama.h"
#include "engines/ishell/game/runtime.h"
#include "engines/ishell/translation.h"
#include "image/image.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {

using namespace reluva;
using namespace reluva::ishell;
using namespace reluva::tool;

/** A machine whose clock only moves as it's told to. */
class ToolHost : public Host {
public:
    void present(const Surface & /*screen*/) override {}
    double now() override { return _now; }
    void wait(int milliseconds) override { _now += milliseconds; }
    bool leaving() override { return false; }

private:
    double _now = 0;
};

constexpr int kStepMs = 10;

void report(Runtime &runtime, std::string &document) {
    for (const std::string &text : runtime.takeReports())
        std::printf("  ! %s\n", text.c_str());
    if (runtime.document() != document) {
        document = runtime.document();
        std::printf("  -> %s\n", document.c_str());
    }
}

bool save(const Surface &screen, const std::string &file) {
    const image::Image picture{screen.w, screen.h, screen.pixels};
    const std::vector<uint8_t> data = image::encodePng(picture);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    return bool(out);
}

const char *const kStatus[] = {"none", "ready", "offscreen", "onscreen"};

void tree(const Element &element, int depth, bool hidden) {
    if ((!hidden && !element.shown) || element.kind == ElementKind::kList)
        return;
    std::printf("%*s%s %s (%d, %d) %dx%d %s%s%s%s %s\n", depth * 2, "", element.object->type.c_str(),
                element.object->name.c_str(), element.x, element.y, element.width, element.height,
                kStatus[size_t(element.status)], element.shown ? "" : " hidden", element.enabled ? "" : " disabled",
                element.clock.running ? " running" : "", element.url.c_str());
    for (const auto &child : element.children)
        tree(*child, depth + 1, hidden);
}

// What each field shown says, as it's drawn: in the title's code page.
void fields(const Element &element, text::CodePage codePage) {
    if (!element.shown)
        return;
    if (element.kind == ElementKind::kField && !element.text.empty())
        std::printf("  %s: %s\n", element.object->name.c_str(), text::codePageToUtf8(element.text, codePage).c_str());
    for (const auto &child : element.children)
        fields(*child, codePage);
}

// The scene shown, if one is.
const Element *findPanorama(const Element &element) {
    if (!element.shown)
        return nullptr;
    if (element.panorama)
        return &element;
    for (const auto &child : element.children)
        if (const Element *found = findPanorama(*child))
            return found;
    return nullptr;
}

void listSpots(const Panorama &panorama) {
    std::printf("  node %d at %.2f %.2f %.2f\n", panorama.node(), panorama.view().pan, panorama.view().tilt,
                panorama.view().fov);
    for (const SceneHotSpot &spot : panorama.hotSpots()) {
        View view;
        if (panorama.viewOf(spot.id, view))
            std::printf("  %d to %s, at pan %.1f tilt %.1f\n", spot.id, spot.name.c_str(), view.pan, view.tilt);
        else
            std::printf("  %d to %s, not in the picture\n", spot.id, spot.name.c_str());
    }
}

// A point of the hot spot on the screen, once the view is turned to its middle, as a player would.
bool turnTo(const Element &element, int spot, int &x, int &y) {
    Panorama &panorama = *element.panorama;
    View view;
    if (!panorama.viewOf(spot, view))
        return false;
    panorama.setAngle(0, view.pan, false);
    panorama.setAngle(1, view.tilt, false);
    // Long after any swing that hasn't ended.
    constexpr double kLater = 1e12;
    panorama.idle(kLater);
    // The nearest to the middle, as one with a hole doesn't cover its own.
    int nearest = INT_MAX;
    for (int py = 0; py < panorama.height(); py += 3)
        for (int px = 0; px < panorama.width(); px += 3) {
            const int away = std::abs(px - panorama.width() / 2) + std::abs(py - panorama.height() / 2);
            if (away < nearest && panorama.hotSpotAt(px, py) == spot) {
                nearest = away;
                x = px;
                y = py;
            }
        }
    for (const Element *e = &element; e; e = e->parent) {
        x += e->x;
        y += e->y;
    }
    return nearest != INT_MAX;
}

// The enabled element of the name, or whose name begins with it.
const Element *findNamed(const Element &element, const std::string &name) {
    if (element.enabled && element.alive && element.object->name.rfind(name, 0) == 0)
        return &element;
    for (const auto &child : element.children)
        if (const Element *found = findNamed(*child, name))
            return found;
    return nullptr;
}

// Moves the pointer to the point nearest the element's middle where it, and nothing over it, is under it.
bool pointAt(Runtime &runtime, const Element &element, int &x, int &y) {
    constexpr int kApart = 3;
    std::vector<std::pair<int, std::pair<int, int>>> points;
    for (int py = 0; py < element.height; py += kApart)
        for (int px = 0; px < element.width; px += kApart)
            if (!element.hasRegion || element.region.contains(px, py))
                points.push_back({std::abs(px - element.width / 2) + std::abs(py - element.height / 2), {px, py}});
    std::sort(points.begin(), points.end());
    int left = 0;
    int top = 0;
    for (const Element *e = &element; e; e = e->parent) {
        left += e->x;
        top += e->y;
    }
    const std::string name = element.object->name;
    for (const auto &[away, point] : points) {
        x = left + point.first;
        y = top + point.second;
        runtime.mouseOver(x, y);
        const auto under = runtime.underMouse();
        if (under && under->object->name == name)
            return true;
    }
    return false;
}

int play(const std::vector<std::string> &args, const std::filesystem::path &pack) {
    ToolHost host;
    Runtime runtime(host);
    std::vector<ContentFolderLayer> layers;
    TranslatedLetters letters;
    if (!pack.empty()) {
        std::vector<std::string> told;
        const std::filesystem::path written = std::filesystem::temp_directory_path() / "reluva-ishell-play-translation";
        if (Error err = translateFiles(args[0], layers, nullptr, pack, written, letters, &told)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        std::printf("translated: %zu folder(s), in %s\n", layers.size(), text::codePageName(letters.codePage));
    }
    if (Error err = runtime.open(args[0], args.size() > 2 ? args[2] : "", std::move(layers))) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    runtime.setLetters(letters.codePage, letters.font);
    std::ifstream file;
    if (args.size() > 1 && args[1] != "-") {
        file.open(args[1]);
        if (!file) {
            std::fprintf(stderr, "%s can't be read\n", args[1].c_str());
            return 1;
        }
    }
    std::istream &in = file.is_open() ? file : std::cin;
    std::string document;
    runtime.start("Content/001_Main.k");
    const auto run = [&](int milliseconds) {
        for (int t = 0; t < milliseconds && !runtime.ended(); t += kStepMs) {
            runtime.idle();
            host.wait(kStepMs);
        }
        report(runtime, document);
    };
    // Held down, the pointer can move across and down so many times.
    const auto click = [&](int x, int y, int across, int down, int times) {
        runtime.mouseOver(x, y);
        runtime.idle();
        runtime.mouseDown(x, y);
        run(kStepMs * 5);
        for (int i = 0; i < times; i++) {
            x += across;
            y += down;
            runtime.mouseDragged(x, y);
            run(kStepMs);
        }
        runtime.mouseUp(x, y);
        run(kStepMs * 10);
    };
    for (std::string line; std::getline(in, line) && !runtime.ended();) {
        std::istringstream words(line);
        std::string what;
        if (!(words >> what) || what[0] == '#')
            continue;
        std::printf("%s\n", line.c_str());
        int x = 0;
        int y = 0;
        std::string name;
        if (what == "wait") {
            double seconds = 0;
            words >> seconds;
            run(int(seconds * 1000));
        } else if (what == "arrive") {
            // Until a scene has been shown again for a while, or for so many seconds without.
            constexpr double kSettled = 1;
            double seconds = 0;
            words >> seconds;
            double shown = 0;
            for (double t = 0; t < seconds && shown < kSettled; t += 0.1) {
                run(100);
                shown = runtime.root() && findPanorama(*runtime.root()) ? shown + 0.1 : 0;
            }
        } else if (what == "over") {
            words >> x >> y;
            runtime.mouseOver(x, y);
            run(kStepMs * 2);
        } else if (what == "click") {
            words >> x >> y;
            click(x, y, 0, 0, 0);
        } else if (what == "press" || what == "pull") {
            int across = 0;
            int down = 0;
            int times = 0;
            words >> name >> across >> down >> times;
            const Element *found = runtime.root() ? findNamed(*runtime.root(), name) : nullptr;
            if (found && pointAt(runtime, *found, x, y))
                click(x, y, across, down, times);
            else
                std::printf("  ! no %s to press\n", name.c_str());
        } else if (what == "down") {
            words >> x >> y;
            runtime.mouseDown(x, y);
            run(kStepMs);
        } else if (what == "drag") {
            words >> x >> y;
            runtime.mouseDragged(x, y);
            run(kStepMs);
        } else if (what == "up") {
            words >> x >> y;
            runtime.mouseUp(x, y);
            run(kStepMs * 10);
        } else if (what == "key") {
            words >> name;
            runtime.keyDown(name == "escape" ? 27 : name == "return" ? 13 : name == "backspace" ? 8 : name[0]);
            run(kStepMs * 10);
        } else if (what == "shot") {
            words >> name;
            if (!save(runtime.screen(), name))
                std::printf("  ! %s can't be written\n", name.c_str());
        } else if (what == "fields") {
            if (const Element *root = runtime.root())
                fields(*root, runtime.codePage());
        } else if (what == "cookies") {
            while (words >> name)
                std::printf("  %s = %s\n", name.c_str(), runtime.cookies().get(name).c_str());
        } else if (what == "set") {
            std::string value;
            words >> name >> value;
            runtime.cookies().set(name, value);
        } else if (what == "tree") {
            words >> name;
            if (runtime.root())
                tree(*runtime.root(), 1, name == "all");
        } else if (what == "spots" || what == "spot") {
            const Element *found = runtime.root() ? findPanorama(*runtime.root()) : nullptr;
            int spot = 0;
            words >> spot;
            if (!found)
                std::printf("  ! no scene shown\n");
            else if (what == "spots")
                listSpots(*found->panorama);
            else if (!turnTo(*found, spot, x, y))
                std::printf("  ! no hot spot %d in node %d\n", spot, found->panorama->node());
            else
                click(x, y, 0, 0, 0);
        } else if (what == "node") {
            const Element *found = runtime.root() ? findPanorama(*runtime.root()) : nullptr;
            words >> x;
            if (!found || !found->panorama->hasNode(x) || found->panorama->goToNode(x))
                std::printf("  ! no node %d\n", x);
        } else if (what == "open") {
            words >> name;
            runtime.start(name);
        } else if (what == "cursor") {
            const auto under = runtime.underMouse();
            std::printf("  %s over %s\n", runtime.cursor().c_str(), under ? under->object->name.c_str() : "nothing");
        } else if (what == "trace") {
            words >> name;
            if (name == "off")
                runtime.setTrace({});
            else
                runtime.setTrace([](const Element &element, const Object &command) {
                    std::printf("    %s: %s line %d\n", element.object->name.c_str(), command.type.c_str(),
                                command.line);
                });
        } else {
            std::printf("  ! no move %s\n", what.c_str());
        }
    }
    if (runtime.ended())
        std::printf("ended\n");
    return 0;
}

int cmdPlay(int argc, char **argv) {
    // -translation <pack>: its documents over the game's, as the engine lays them.
    std::filesystem::path pack;
    if (argc >= 4 && std::string_view(argv[2]) == "-translation") {
        pack = argv[3];
        argv += 2;
        argc -= 2;
    }
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool ishell play [-translation <pack>] <game folder> [moves file, or -] "
                             "[saves folder]\n");
        return 2;
    }
    return play({argv + 2, argv + argc}, pack);
}

const Commands kCommands("ishell",
                         {{"play", "[-translation <pack>] <game folder> [moves file, or -] [saves folder]",
                           "play a title without a window (a translation pack's text over the game's), from a list of "
                           "moves; fields prints what the fields shown say",
                           cmdPlay}});

} // namespace
