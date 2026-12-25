// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune's data viewer, in reluva-viewer: the game's screen, the
// wheel, the hostess, the tunes, the puzzles and the champions. Tab goes to
// the next page, Esc leaves; each page's file has its other keys.

#include "audio/mixer.h"
#include "common/settings.h"
#include "common/system.h"
#include "engines/viewer.h"
#include "engines/wof/pages/pages.h"
#include "graphics/cga.h"
#include "graphics/pc_font.h"

#include <cstddef>
#include <utility>

namespace reluva {

namespace wof {

void drawText(Surface &screen, int column, int row, const std::string &text, Ink ink) {
    pc_font::draw(screen, column * pc_font::kSize, row * pc_font::kSize, text, ink);
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, const GameData &data, audio::PCSpeaker &speaker) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeScreenPage(screen, data, speaker));
    pages.push_back(makeWheelPage(screen, data));
    pages.push_back(makeHostessPage(screen, data));
    pages.push_back(makeTunePage(screen, data, speaker));
    pages.push_back(makePuzzlePage(screen, data));
    pages.push_back(makeChampionPage(screen, data));
    return pages;
}

} // namespace wof

namespace {

class WofViewer : public Engine {
public:
    WofViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error e = _data.open(_target.path))
            return e;
        _sys.setScreenShape(cga::kShapeWidth, cga::kShapeHeight);
        if (Error e = _sys.initGraphics(cga::kWidth, cga::kHeight, PixelFormat::kCLUT8))
            return e;
        const auto palette = cga::palette(cga::ColorSet::kGreenRedBrown, true);
        _sys.setPalette(palette.data(), 0, int(palette.size()));
        _screen.create(cga::kWidth, cga::kHeight, PixelFormat::kCLUT8);

        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const auto speaker = std::make_shared<audio::PCSpeaker>();
        mixer.playOutput(speaker, audio::SoundType::kEffects);
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        const Error result = show(*speaker);
        if (audioOut)
            _sys.stopAudio();
        return result;
    }

private:
    Error show(audio::PCSpeaker &speaker) {
        const std::vector<std::unique_ptr<wof::Page>> pages = wof::makePages(_screen, _data, speaker);
        size_t current = 0;
        const auto activate = [&] {
            pages[current]->activate(_sys.getMillis());
            _sys.setWindowTitle(pages[current]->title());
        };
        activate();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool pressed = ev.type == EventType::kKeyDown;
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (pressed && ev.key == key::kEscape)) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (pressed && ev.key == key::kTab) {
                    pages[current]->deactivate();
                    current = (current + 1) % pages.size();
                    activate();
                } else if (pressed) {
                    pages[current]->handleKey(ev.key, _sys.getMillis());
                    _sys.setWindowTitle(pages[current]->title());
                }
            }
            pages[current]->update(_sys.getMillis());
            _sys.updateScreen(_screen);
            _sys.delayMillis(5);
        }
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    wof::GameData _data;
};

class WofMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "wof"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<WofViewer>(system, target);
    }
};

} // namespace

const MetaViewer &wofMetaViewer() {
    static const WofMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
