// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Paganitzu engine's data viewer, in reluva-viewer: a part's rooms,
// pictures, messages and sounds (see viewers.h for each page's keys). Tab
// moves between the pages, Esc leaves.

#include "engines/viewer.h"

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/paganitzu/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>

namespace reluva {

namespace paganitzu {

void drawPicture(Surface &screen, const Surface &picture, Display display) {
    const Surface colored = toRgba(picture, display);
    const int left = std::max(0, (screen.w - picture.w * kViewerScale) / 2);
    const int top = std::max(kLineHeight, (screen.h - picture.h * kViewerScale) / 2);
    const int width = std::min(picture.w * kViewerScale, screen.w - left);
    const int height = std::min(picture.h * kViewerScale, screen.h - kLineHeight - top);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            std::copy_n(colored.row(y / kViewerScale) + ptrdiff_t(x / kViewerScale) * 4, 4,
                        screen.row(top + y) + ptrdiff_t(left + x) * 4);
}

void drawHeading(Surface &screen, const std::string &text) {
    font::drawText(screen, 4, 4, text, {230, 230, 230});
}

void drawKeys(Surface &screen, const std::string &text) {
    font::drawText(screen, 4, screen.h - 12, text + "  Tab: next page", {150, 150, 170});
}

} // namespace paganitzu

namespace {

using namespace paganitzu;

class PaganitzuViewer : public Engine {
public:
    PaganitzuViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        const Part *part = findPart(_target.gameId);
        if (!part)
            return Error::fail("No part of Paganitzu is called " + _target.gameId);
        if (Error err = _sys.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32))
            return err;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        show(*part, heard ? &mixer : nullptr);
        if (heard)
            _sys.stopAudio();
        return Error::success();
    }

private:
    void show(const Part &part, audio::Mixer *mixer) {
        RoomPage rooms(part, _target.path);
        PicturePage pictures(part, _target.path);
        TextPage texts(part, _target.path);
        SoundPage sounds(part, mixer);
        const std::array<ViewerPage *, 4> pages = {&rooms, &pictures, &texts, &sounds};
        std::array<size_t, 4> shown{};
        size_t page = 0;
        while (pages.at(page)->count() == 0) // the sounds are always there
            ++page;
        pages.at(page)->select(0);

        Surface screen;
        screen.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
        _sys.setWindowTitle("Reluva - Paganitzu Data");
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    pages.at(page)->leave();
                    return;
                }
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kTab) {
                    pages.at(page)->leave();
                    do
                        page = (page + 1) % pages.size();
                    while (pages.at(page)->count() == 0);
                    pages.at(page)->select(shown.at(page));
                } else if (const size_t next = moved(ev.key, shown.at(page), pages.at(page)->count());
                           next != shown.at(page)) {
                    shown.at(page) = next;
                    pages.at(page)->select(next);
                } else {
                    pages.at(page)->handleKey(ev.key);
                }
            }
            for (size_t n = 0; n < screen.pixels.size(); ++n)
                screen.pixels[n] = n % 4 == 3 ? 255 : 0; // black, and not see-through
            pages.at(page)->draw(screen);
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

    static size_t moved(uint32_t key, size_t at, size_t count) {
        constexpr size_t kJump = 10;
        switch (key) {
        case key::kRight:
            return (at + 1) % count;
        case key::kLeft:
            return (at + count - 1) % count;
        case key::kPageDown:
            return std::min(at + kJump, count - 1);
        case key::kPageUp:
            return at - std::min(at, kJump);
        case key::kHome:
            return 0;
        case key::kEnd:
            return count - 1;
        default:
            return at;
        }
    }

    System &_sys;
    GameTarget _target;
};

class PaganitzuMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "paganitzu"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<PaganitzuViewer>(system, target);
    }
};

} // namespace

const MetaViewer &paganitzuMetaViewer() {
    static const PaganitzuMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
