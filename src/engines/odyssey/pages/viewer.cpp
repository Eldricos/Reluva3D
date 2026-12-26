// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Odyssey engine's data viewer (viewers.h), as reluva-viewer runs it:
// Knights of the Old Republic's resources found as the game finds them,
// shown page by page. Tab moves between the pages; Esc goes back to
// reluva-viewer's list.

#include "engines/viewer.h"
#include "engines/odyssey/pages/viewers.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"

#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva {

namespace {

class OdysseyViewer : public Engine {
public:
    OdysseyViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        // The game's own settings pick its texture packs; without its ini,
        // the program's defaults.
        std::string ini;
        if (const std::optional<std::filesystem::path> p = fs::findFile(_target.path, "swkotor.ini")) {
            std::ifstream in(*p, std::ios::binary);
            ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        if (Error err = _resources.open(_target.path, ini))
            return err;
        if (const std::optional<std::filesystem::path> tlk = fs::findFile(_target.path, "dialog.tlk"))
            if (!_talk.open(*tlk))
                _haveTalk = true;

        // One mixer for the pages that play sounds; without an audio
        // device nothing plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        return pages(audioOut ? _mixer.get() : nullptr);
    }

private:
    // The pages, until Esc or the window is closed.
    Error pages(audio::Mixer *mixer) {
        using namespace odyssey;
        _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        ViewerContext ctx{_sys, _screen, _target.description, _target.path, _resources, _haveTalk ? &_talk : nullptr,
                          mixer};
        std::vector<std::unique_ptr<Page>> pages = makePages(ctx);
        size_t page = 0;
        pages[page]->activate();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    pages[page]->deactivate();
                    return Error::success();
                }
                if (ev.type == EventType::kKeyDown && ev.key == key::kTab) {
                    pages[page]->deactivate();
                    do
                        page = (page + 1) % pages.size();
                    while (pages[page]->empty());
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
    odyssey::kotor::Resources _resources;
    odyssey::TalkTable _talk;
    bool _haveTalk = false;
    std::unique_ptr<audio::Mixer> _mixer;
};

class OdysseyMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "odyssey"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<OdysseyViewer>(system, target);
    }
};

} // namespace

const MetaViewer &odysseyMetaViewer() {
    static const OdysseyMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
