// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's iShell command that plays a title without a window, from a list of moves: to walk through it and
// see what it reports.

#include "devtools/tool.h"
#include "engines/ishell/game/panorama.h"
#include "engines/ishell/game/runtime.h"
#include "image/image.h"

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
    if (!hidden && !element.shown)
        return;
    std::printf("%*s%s %s (%d, %d) %dx%d %s%s%s%s %s\n", depth * 2, "", element.object->type.c_str(),
                element.object->name.c_str(), element.x, element.y, element.width, element.height,
                kStatus[size_t(element.status)], element.shown ? "" : " hidden", element.enabled ? "" : " disabled",
                element.clock.running ? " running" : "", element.url.c_str());
    for (const auto &child : element.children)
        tree(*child, depth + 1, hidden);
}

int play(const std::vector<std::string> &args) {
    ToolHost host;
    Runtime runtime(host);
    if (Error err = runtime.open(args[0], args.size() > 2 ? args[2] : "")) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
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
    const auto click = [&](int x, int y, int held) {
        runtime.mouseOver(x, y);
        runtime.idle();
        runtime.mouseDown(x, y);
        run(held);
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
        } else if (what == "over") {
            words >> x >> y;
            runtime.mouseOver(x, y);
            run(kStepMs * 2);
        } else if (what == "click") {
            words >> x >> y;
            click(x, y, kStepMs * 5);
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
        } else if (what == "cursor") {
            std::printf("  %s\n", runtime.cursor().c_str());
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
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool ishell play <game folder> [moves file, or -] [saves folder]\n");
        return 2;
    }
    return play({argv + 2, argv + argc});
}

const Commands kCommands("ishell", {{"play", "<game folder> [moves file, or -] [saves folder]",
                                     "play a title without a window, from a list of moves", cmdPlay}});

} // namespace
