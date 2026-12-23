// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The iShell engine's data viewer, in reluva-viewer: a title's documents,
// its places, and its pictures, films and sounds (see viewers.h for each
// page's keys). Tab moves between the pages, Esc leaves.

#include "engines/viewer.h"

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/ishell/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>

namespace reluva {

namespace ishell {

void drawPicture(Surface &screen, const Surface &picture) {
    if (picture.w < 1 || picture.h < 1)
        return;
    const int room = screen.h - 2 * kHeadingHeight;
    const double scale = std::min({1.0, double(screen.w) / picture.w, double(room) / picture.h});
    const int width = int(picture.w * scale);
    const int height = int(picture.h * scale);
    const int left = (screen.w - width) / 2;
    const int top = kHeadingHeight + (room - height) / 2;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            const uint8_t *from = picture.row(int(y / scale)) + ptrdiff_t(x / scale) * 4;
            std::copy_n(from, 3, screen.row(top + y) + ptrdiff_t(left + x) * 4);
        }
}

void drawHeading(Surface &screen, const std::string &text) {
    font::drawText(screen, 4, 4, text, {230, 230, 230});
}

void drawKeys(Surface &screen, const std::string &text) {
    font::drawText(screen, 4, screen.h - 12, text + "  Tab: next page", {150, 150, 170});
}

} // namespace ishell

namespace {

using ishell::DocumentPage;
using ishell::kViewerHeight;
using ishell::kViewerWidth;
using ishell::MediaPage;
using ishell::PlacePage;
using ishell::ViewerPage;

class IshellViewer : public Engine {
public:
    IshellViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _sys.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32))
            return err;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        const Error result = show(heard ? &mixer : nullptr);
        if (heard)
            _sys.stopAudio();
        return result;
    }

private:
    Error show(audio::Mixer *mixer) {
        const std::filesystem::path content = _target.path / "Content";
        DocumentPage documents(content);
        PlacePage places(content);
        MediaPage media(content, mixer);
        const std::array<ViewerPage *, 3> pages = {&documents, &places, &media};
        std::array<size_t, 3> shown{};
        size_t page = 0;
        while (page < pages.size() && pages[page]->count() == 0)
            page++;
        if (page == pages.size())
            return Error::fail("Nothing to show in " + _target.path.string());
        pages[page]->select(0);

        Surface screen;
        screen.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
        _sys.setWindowTitle("Reluva - iShell Data");
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                    return Error::success();
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kTab) {
                    pages[page]->leave();
                    do
                        page = (page + 1) % pages.size();
                    while (pages[page]->count() == 0);
                    pages[page]->select(shown[page]);
                } else if (const size_t next = moved(ev.key, shown[page], pages[page]->count()); next != shown[page]) {
                    shown[page] = next;
                    pages[page]->select(next);
                } else {
                    pages[page]->handleKey(ev.key);
                }
            }
            for (size_t n = 0; n < screen.pixels.size(); n++)
                screen.pixels[n] = n % 4 == 3 ? 255 : 0; // black, and not see-through
            pages[page]->draw(screen, _sys.getMillis());
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

    static size_t moved(uint32_t key, size_t at, size_t count) {
        constexpr size_t kJump = 10;
        if (key == key::kRight)
            return (at + 1) % count;
        if (key == key::kLeft)
            return (at + count - 1) % count;
        if (key == key::kPageDown)
            return std::min(at + kJump, count - 1);
        if (key == key::kPageUp)
            return at - std::min(at, kJump);
        if (key == key::kHome)
            return 0;
        return key == key::kEnd ? count - 1 : at;
    }

    System &_sys;
    GameTarget _target;
};

class IshellMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "ishell"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<IshellViewer>(system, target);
    }
};

} // namespace

const MetaViewer &ishellMetaViewer() {
    static const IshellMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
