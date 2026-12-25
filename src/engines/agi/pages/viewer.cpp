// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The AGI engine's data viewer, in reluva-viewer: pictures, views, sounds,
// scripts, and words (see viewers.h for each page's keys). Tab moves
// between the pages, Esc leaves.

#include "common/settings.h"
#include "engines/agi/pages/viewers.h"
#include "engines/viewer.h"
#include "graphics/font.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace agi {

void fill(Surface &screen, Rect area, Color colour) {
    area.clip({0, 0, screen.w, screen.h});
    for (int y = area.top; y < area.bottom; ++y) {
        uint8_t *pixel = screen.row(y) + area.left * 4;
        for (int x = area.left; x < area.right; ++x) {
            *pixel++ = colour.r;
            *pixel++ = colour.g;
            *pixel++ = colour.b;
            *pixel++ = 255;
        }
    }
}

void drawInfo(Surface &screen, std::string_view first, std::string_view second) {
    const int top = screen.h - kInfoHeight;
    fill(screen, {0, top, screen.w, screen.h}, {16, 16, 24});
    font::drawText(screen, 4, top + 3, first, {230, 230, 230});
    font::drawText(screen, 4, top + 15, second, {170, 170, 190});
}

bool ResourceChoice::handleKey(uint32_t key) {
    if (empty())
        return false;
    constexpr size_t kFar = 10;
    const size_t last = _resources.places(_type).size() - 1;
    switch (key) {
    case key::kLeft:
        _at -= std::min<size_t>(_at, 1);
        return true;
    case key::kRight:
        _at = std::min(last, _at + 1);
        return true;
    case key::kPageUp:
        _at -= std::min(_at, kFar);
        return true;
    case key::kPageDown:
        _at = std::min(last, _at + kFar);
        return true;
    case key::kHome:
        _at = 0;
        return true;
    case key::kEnd:
        _at = last;
        return true;
    default:
        return false;
    }
}

Error ResourceChoice::find(std::span<const uint8_t> &out) const {
    return _resources.find(_type, _resources.places(_type)[_at].number, out);
}

std::string ResourceChoice::text() const {
    const auto &places = _resources.places(_type);
    return std::string(resourceTypeName(_type)) + " " + std::to_string(places[_at].number) + " (" +
           std::to_string(_at + 1) + " of " + std::to_string(places.size()) + ")";
}

namespace {

class Viewer : public Engine {
public:
    Viewer(System &system, GameTarget target) : _system(system), _target(std::move(target)) {}

    Error run() override {
        Resources resources;
        if (Error err = resources.open(_target.path))
            return err;
        audio::Mixer mixer(_system.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_system, mixer);
        const Error err = showPages(resources, heard ? &mixer : nullptr);
        if (heard)
            _system.stopAudio();
        return err;
    }

private:
    Error showPages(const Resources &resources, audio::Mixer *mixer) {
        std::vector<std::unique_ptr<Page>> pages;
        pages.push_back(std::make_unique<PicturePage>(resources));
        pages.push_back(std::make_unique<ViewPage>(resources));
        pages.push_back(std::make_unique<SoundPage>(resources, mixer));
        pages.push_back(std::make_unique<ScriptPage>(resources));
        pages.push_back(std::make_unique<WordPage>(_target.path));
        std::erase_if(pages, [](const auto &page) { return page->empty(); });
        if (Error err = _system.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
        size_t shown = 0;
        const auto show = [&] {
            _system.setWindowTitle(_target.description + ": " + pages[shown]->name());
            pages[shown]->draw(screen);
        };
        show();
        while (true) {
            Event event;
            while (_system.pollEvent(event)) {
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (event.type != EventType::kKeyDown)
                    continue;
                if (event.key == key::kEscape)
                    return Error::success();
                if (event.key == key::kTab) {
                    pages[shown]->leave();
                    shown = (shown + 1) % pages.size();
                    show();
                } else if (pages[shown]->handleKey(event.key)) {
                    pages[shown]->draw(screen);
                }
            }
            if (pages[shown]->update(_system.getMillis()))
                pages[shown]->draw(screen);
            _system.updateScreen(screen);
            _system.delayMillis(10);
        }
    }

    System &_system;
    GameTarget _target;
};

class AgiMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "agi"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<Viewer>(system, target);
    }
};

} // namespace

} // namespace agi

const MetaViewer &agiMetaViewer() {
    static const agi::AgiMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
