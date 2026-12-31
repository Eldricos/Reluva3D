// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5's data viewer, as reluva-viewer runs it: Tab moves between the
// pages, Esc leaves.

#include "common/events.h"
#include "common/settings.h"
#include "engines/factor5/pages/pages.h"
#include "engines/viewer.h"
#include "graphics/font.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace factor5 {

std::vector<GameFile> filesOf(const GameFiles &files, std::initializer_list<FileKind> kinds) {
    std::vector<GameFile> out;
    for (const GameFile &file : files.files())
        if (std::find(kinds.begin(), kinds.end(), file.kind) != kinds.end())
            out.push_back(file);
    return out;
}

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

void drawStatus(Surface &s, std::string_view line) {
    fillRect(s, 0, s.h - 14, s.w, 14, {0, 0, 0});
    font::drawText(s, 4, s.h - 12, line, {230, 230, 230});
}

std::string placeText(size_t index, size_t count, std::string_view name) {
    return std::to_string(index + 1) + "/" + std::to_string(count) + "  " + std::string(name);
}

std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages = makeModelPages(data);
    for (auto &page : makePicturePages(data))
        pages.push_back(std::move(page));
    pages.push_back(makeMoviePage(data));
    pages.push_back(makeTextPage(data));
    for (auto &page : makeSoundPages(data))
        pages.push_back(std::move(page));
    return pages;
}

bool stepIndex(uint32_t pressed, size_t n, size_t &index) {
    if (n == 0)
        return false;
    if (pressed == key::kRight)
        index = (index + 1) % n;
    else if (pressed == key::kLeft)
        index = (index + n - 1) % n;
    else if (pressed == key::kPageDown)
        index = std::min(index + 10, n - 1);
    else if (pressed == key::kPageUp)
        index = index >= 10 ? index - 10 : 0;
    else if (pressed == key::kHome)
        index = 0;
    else if (pressed == key::kEnd)
        index = n - 1;
    else
        return false;
    return true;
}

} // namespace factor5

namespace {

/** Stops the viewer's sound however it's left. */
class AudioOutput {
public:
    AudioOutput(System &system, audio::Mixer &mixer) : _sys(system), _on(!audio::startMixerOutput(system, mixer)) {}
    ~AudioOutput() {
        if (_on)
            _sys.stopAudio();
    }
    AudioOutput(const AudioOutput &) = delete;
    AudioOutput &operator=(const AudioOutput &) = delete;
    bool on() const { return _on; }

private:
    System &_sys;
    bool _on;
};

class Factor5Viewer : public Engine {
public:
    Factor5Viewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.files.open(_target.path, _target.settings))
            return err;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const AudioOutput output(_sys, mixer);
        if (output.on())
            _data.mixer = &mixer;

        std::vector<std::unique_ptr<factor5::Page>> pages = factor5::makePages(_data);
        std::erase_if(pages, [](const auto &p) { return p->count() == 0; });
        if (pages.empty())
            return Error::fail("Nothing to show in " + _target.path.string());
        if (Error err = _sys.initGraphics(factor5::kViewerW, factor5::kViewerH, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(factor5::kViewerW, factor5::kViewerH, PixelFormat::kRGBA32);

        size_t page = 0;
        const auto show = [&] {
            pages[page]->draw(screen);
            _sys.setWindowTitle(std::string("Reluva - ") + _target.description + " - " + pages[page]->name() + " (" +
                                pages[page]->keys() + ", Tab: next page)");
        };
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kEscape) {
                    pages[page]->leave();
                    return Error::success();
                }
                if (ev.key == key::kTab) {
                    pages[page]->leave();
                    page = (page + 1) % pages.size();
                    show();
                } else if (pages[page]->handleKey(ev.key))
                    show();
            }
            if (pages[page]->update())
                show();
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    factor5::ViewerData _data;
};

class Factor5MetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "factor5"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<Factor5Viewer>(system, target);
    }
};

} // namespace

const MetaViewer &factor5MetaViewer() {
    static const Factor5MetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
