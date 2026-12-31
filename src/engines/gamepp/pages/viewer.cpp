// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Game++ engine's data viewer (viewers.h), as reluva-viewer runs it.
// Tab and Shift+Tab move between the pages; Esc goes back to
// reluva-viewer's list.

#include "engines/viewer.h"

#include "audio/mixer.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/gamepp/pages/viewers.h"

#include <memory>
#include <utility>
#include <vector>

namespace reluva {

namespace {

class GameppViewer : public Engine {
public:
    GameppViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _files.open(_target.path))
            return err;
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, *_mixer);
        show(audioOut ? _mixer.get() : nullptr);
        if (audioOut)
            _sys.stopAudio();
        return Error::success();
    }

private:
    // The pages, until Esc or the window is closed.
    void show(audio::Mixer *mixer) {
        using namespace gamepp;
        _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        log::warnIfFailed(_sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32), "no picture");
        ViewerContext ctx{_sys, _screen, _target.description, _target.path, _files, mixer};
        std::vector<std::unique_ptr<Page>> pages;
        pages.push_back(std::make_unique<FilesPage>(ctx));
        pages.push_back(std::make_unique<ModelPage>(ctx));
        pages.push_back(std::make_unique<LandscapePage>(ctx));
        pages.push_back(std::make_unique<TexturePage>(ctx));
        pages.push_back(std::make_unique<FontPage>(ctx));
        pages.push_back(std::make_unique<TextPage>(ctx));
        pages.push_back(std::make_unique<SoundPage>(ctx));
        pages.push_back(std::make_unique<MoviePage>(ctx));
        pages.push_back(std::make_unique<MusicPage>(ctx));
        pages.push_back(std::make_unique<ScriptPage>(ctx));
        std::erase_if(pages, [](const auto &page) { return page->empty(); });

        size_t page = 0;
        pages[page]->activate();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool escape = ev.type == EventType::kKeyDown && ev.key == key::kEscape && !pages[page]->typing();
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher || escape) {
                    pages[page]->deactivate();
                    return;
                }
                if (ev.type == EventType::kKeyDown && ev.key == key::kTab) {
                    pages[page]->deactivate();
                    page = (page + (ev.mods & keymod::kShift ? pages.size() - 1 : 1)) % pages.size();
                    pages[page]->activate();
                    continue;
                }
                pages[page]->handleEvent(ev);
            }
            pages[page]->update(_sys.getMillis());
            _sys.delayMillis(5);
        }
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    gamepp::GameFiles _files;
    std::unique_ptr<audio::Mixer> _mixer;
};

class GameppMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "gamepp"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<GameppViewer>(system, target);
    }
};

} // namespace

const MetaViewer &gameppMetaViewer() {
    static const GameppMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
