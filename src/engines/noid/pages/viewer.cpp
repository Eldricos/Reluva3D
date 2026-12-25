// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's data viewer, in reluva-viewer: the pictures,
// animations, floors and sounds (pages.h, and each page's file for its
// keys). Tab goes to the next page, Esc leaves.

#include "engines/viewer.h"

#include "common/settings.h"
#include "engines/noid/pages/pages.h"

namespace reluva {

namespace {

using namespace noid;

class NoidViewer : public Engine {
public:
    NoidViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error e = loadGameData(_target.path, _data))
            return e;
        if (Error e = _sys.initGraphics(kPageW, kPageH, PixelFormat::kRGBA32))
            return e;
        _screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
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

        const auto pages = makePages(_screen, _data, audioOut ? &mixer : nullptr);
        size_t current = 0;
        const auto show = [&] {
            pages[current]->activate(_sys.getMillis());
            _sys.setWindowTitle(std::string("Avoid the Noid: ") + pages[current]->name());
        };
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    pages[current]->deactivate();
                    return Error::success();
                }
                if (ev.type != EventType::kKeyDown)
                    continue;
                if (ev.key == key::kTab) {
                    pages[current]->deactivate();
                    current = (current + 1) % pages.size();
                    show();
                } else {
                    pages[current]->handleKey(ev.key, _sys.getMillis());
                }
            }
            pages[current]->update(_sys.getMillis());
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    Surface _screen;
    GameData _data;
};

class NoidMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "noid"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NoidViewer>(system, target);
    }
};

} // namespace

const MetaViewer &noidMetaViewer() {
    static const NoidMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
