// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess's data viewer, in reluva-viewer: its pictures, sounds and
// films, its models and captures in 3D, the tutorial's puzzles and the
// opening book (see viewers.h for each page's keys). Tab goes to the next
// page; Esc leaves.

#include "engines/viewer.h"

#include "common/log.h"
#include "common/settings.h"
#include "engines/legochess/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

namespace reluva {

namespace legochess::page {

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(x, 0);
    const int x1 = std::min(x + w, s.w);
    for (int py = std::max(y, 0); py < std::min(y + h, s.h); py++) {
        uint8_t *p = s.row(py) + size_t(x0) * 4;
        for (int px = x0; px < x1; px++, p += 4) {
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
    }
}

size_t step(size_t current, size_t count, uint32_t key) {
    constexpr size_t kPage = 20;
    if (count == 0)
        return 0;
    switch (key) {
    case key::kUp:
        return current > 0 ? current - 1 : current;
    case key::kDown:
        return std::min(current + 1, count - 1);
    case key::kPageUp:
        return current > kPage ? current - kPage : 0;
    case key::kPageDown:
        return std::min(current + kPage, count - 1);
    case key::kHome:
        return 0;
    case key::kEnd:
        return count - 1;
    default:
        return current;
    }
}

void drawList(Surface &s, const std::vector<std::string> &rows, size_t current) {
    constexpr size_t kLetters = size_t(kListW - 8) / font::kAdvance;
    const int visible = (s.h - 34) / kRowH;
    int first = std::min(int(current) - visible / 3, int(rows.size()) - visible);
    first = std::max(first, 0);
    for (int i = 0; i < visible && first + i < int(rows.size()); i++) {
        const std::string &row = rows[size_t(first + i)];
        const int y = 18 + i * kRowH;
        if (size_t(first + i) == current)
            fillRect(s, 0, y, kListW, kRowH, kSelected);
        // A path's end tells more than its start.
        font::drawText(s, 4, y + 1, row.size() > kLetters ? ".." + row.substr(row.size() - kLetters + 2) : row, kText);
    }
}

void drawKeys(Surface &s, const std::string &keys) {
    fillRect(s, 0, s.h - 14, s.w, 14, {0, 0, 0});
    font::drawText(s, 4, s.h - 12, keys + "  Tab: next page  Esc: leave", kDim);
}

} // namespace legochess::page

namespace {

using namespace legochess;

class LegochessViewer : public Engine {
public:
    LegochessViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        GameData data;
        if (Error e = data.open(_target.path))
            return e;
        if (Error e = _sys.initGraphics(kViewerW, kViewerH, PixelFormat::kRGBA32))
            return e;
        _screen.create(kViewerW, kViewerH, PixelFormat::kRGBA32);
        _sys.setWindowTitle("Reluva - LEGO Chess");

        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        audio::Mixer *sounds = audioOut ? &mixer : nullptr;

        std::vector<std::unique_ptr<ViewerPage>> pages;
        pages.push_back(std::make_unique<MediaPage>(_screen, data, sounds));
        pages.push_back(std::make_unique<ModelPage>(_sys, _screen, data));
        pages.push_back(std::make_unique<CapturePage>(_sys, _screen, data, sounds));
        pages.push_back(std::make_unique<PuzzlePage>(_screen, data));
        pages.push_back(std::make_unique<BookPage>(_screen, data));
        std::erase_if(pages, [](const auto &page) { return page->count() == 0; });
        if (pages.empty())
            return Error::fail("The game's folder holds nothing to show");

        size_t current = 0;
        pages[current]->activate();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool pressed = ev.type == EventType::kKeyDown;
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (pressed && ev.key == key::kEscape)) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (!pressed || ev.key != key::kTab) {
                    pages[current]->handleEvent(ev);
                    continue;
                }
                pages[current]->deactivate();
                current = (current + 1) % pages.size();
                if (!pages[current]->uses3D())
                    log::warnIfFailed(_sys.initGraphics(kViewerW, kViewerH, PixelFormat::kRGBA32), "no flat picture");
                pages[current]->activate();
            }
            pages[current]->update(_sys.getMillis());
            if (!pages[current]->uses3D())
                _sys.updateScreen(_screen);
            _sys.delayMillis(5);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
};

class LegochessMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "legochess"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<LegochessViewer>(system, target);
    }
};

} // namespace

const MetaViewer &legochessMetaViewer() {
    static const LegochessMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
