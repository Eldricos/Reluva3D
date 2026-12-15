// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's data viewer, in reluva-viewer: so far the cities
// and the models (see viewers.h for each page's keys). Tab goes to the next page; Esc
// leaves.

#include "common/fs.h"
#include "engines/sparkal/pages/viewers.h"
#include "engines/viewer.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva {

namespace sparkal {

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(x, 0);
    const int y0 = std::max(y, 0);
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    for (int py = y0; py < y1; ++py) {
        uint8_t *p = s.row(py) + size_t(x0) * 4;
        for (int px = x0; px < x1; ++px, p += 4) {
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
    }
}

} // namespace sparkal

namespace {

using sparkal::CityPage;
using sparkal::ModelPage;
using sparkal::ViewerPage;

// The cities: the game's own folder of them, then the one SCURK starts
// from, at the top.
std::vector<std::filesystem::path> findCities(const std::filesystem::path &dir) {
    std::vector<std::filesystem::path> out;
    if (const auto cities = fs::findDirectory(dir, "cities"))
        for (const std::string &rel : fs::listFiles(*cities))
            if (fs::toLower(std::filesystem::path(rel).extension().string()) == ".sc2")
                out.push_back(*cities / rel);
    if (const auto start = fs::findFile(dir, "DEFAULT.SC2"))
        out.push_back(*start);
    return out;
}

// The models, in geo/.
std::vector<std::filesystem::path> findModels(const std::filesystem::path &dir) {
    std::vector<std::filesystem::path> out;
    if (const auto geo = fs::findDirectory(dir, "geo"))
        for (const std::string &rel : fs::listFiles(*geo))
            if (fs::toLower(std::filesystem::path(rel).extension().string()) == ".max")
                out.push_back(*geo / rel);
    return out;
}

class SparkalViewer : public Engine {
public:
    SparkalViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        std::vector<std::unique_ptr<ViewerPage>> pages;
        pages.push_back(std::make_unique<CityPage>(_screen, findCities(_target.path)));
        pages.push_back(std::make_unique<ModelPage>(_screen, findModels(_target.path)));
        size_t current = 0;
        while (current < pages.size() && pages[current]->count() == 0)
            current++;
        if (current == pages.size())
            return Error::fail("Nothing to show in " + _target.path.string() +
                               ": import the game from its CD for its cities and models");
        if (Error err = _sys.initGraphics(sparkal::kViewerW, sparkal::kViewerH, PixelFormat::kRGBA32))
            return err;
        _screen.create(sparkal::kViewerW, sparkal::kViewerH, PixelFormat::kRGBA32);
        pages[current]->activate();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                    return Error::success();
                if (ev.type == EventType::kKeyDown && ev.key == key::kTab) {
                    do
                        current = (current + 1) % pages.size();
                    while (pages[current]->count() == 0);
                    pages[current]->activate();
                    continue;
                }
                pages[current]->handleEvent(ev);
            }
            _sys.updateScreen(_screen);
            _sys.delayMillis(5);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
};

class SparkalMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "sparkal"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SparkalViewer>(system, target);
    }
};

} // namespace

const MetaViewer &sparkalMetaViewer() {
    static const SparkalMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
