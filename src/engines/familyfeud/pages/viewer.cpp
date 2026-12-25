// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Family Feud's data viewer, in reluva-viewer: its pictures, questions,
// fonts, tunes and words (pages.h, for each page's keys). Tab goes to the
// next page, Esc leaves.

#include "engines/familyfeud/pages/pages.h"
#include "engines/viewer.h"

namespace reluva {

namespace {

class FamilyfeudViewer : public Engine {
public:
    FamilyfeudViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        familyfeud::GameData data;
        if (Error err = data.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(familyfeud::kPageW, familyfeud::kPageH, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(familyfeud::kPageW, familyfeud::kPageH, PixelFormat::kRGBA32);
        const std::vector<std::unique_ptr<familyfeud::Page>> pages = familyfeud::makePages(data);
        size_t current = 0;
        const auto show = [&] {
            pages[current]->draw(screen);
            _sys.setWindowTitle(std::string("Family Feud: ") + pages[current]->name());
        };
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kEscape)
                    return Error::success();
                if (ev.key == key::kTab)
                    current = (current + 1) % pages.size();
                else
                    pages[current]->handleKey(ev.key);
                show();
            }
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
};

class FamilyfeudMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "familyfeud"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<FamilyfeudViewer>(system, target);
    }
};

} // namespace

const MetaViewer &familyfeudMetaViewer() {
    static const FamilyfeudMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
