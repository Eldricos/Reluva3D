// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's data viewer, in reluva-viewer: the screens, the
// cards, the figures, the font, the text and the board (pages.h, and each
// page's file for its keys). Tab goes to the next page, Esc leaves.

#include "engines/cluemd/pages/pages.h"
#include "engines/viewer.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva {

namespace {

using namespace cluemd;

class CluemdViewer : public Engine {
public:
    CluemdViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.load(_target.path))
            return err;
        if (Error err = _sys.initGraphics(kPageW, kPageH, PixelFormat::kRGBA32))
            return err;
        _screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
        const std::vector<std::unique_ptr<Page>> pages = makePages(_screen, _data);
        size_t current = 0;
        const auto show = [&] {
            pages[current]->draw();
            _sys.setWindowTitle(std::string("Reluva - Clue: Master Detective - ") + pages[current]->name());
        };
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                    return Error::success();
                if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft)
                    pages[current]->handleClick(ev.mouseX, ev.mouseY);
                else if (ev.type == EventType::kKeyDown && ev.key == key::kTab)
                    current = (current + 1) % pages.size();
                else if (ev.type == EventType::kKeyDown)
                    pages[current]->handleKey(ev.key);
                else
                    continue;
                show();
            }
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    ViewerData _data;
};

class CluemdMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "cluemd"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<CluemdViewer>(system, target);
    }
};

} // namespace

const MetaViewer &cluemdMetaViewer() {
    static const CluemdMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
