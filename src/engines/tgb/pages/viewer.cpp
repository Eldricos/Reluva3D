// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Torque Game Builder engine's data viewer, in reluva-viewer: a game's
// rooms, pictures, fonts, sounds and scripts (see viewers.h for each page's
// keys). Tab moves between the pages, Esc leaves.

#include "engines/viewer.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "common/stream.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

namespace reluva {

namespace tgb {

std::vector<std::string> GameData::files(const std::vector<std::string> &extensions) const {
    std::vector<std::string> found;
    std::error_code ec;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(folder, ec)) {
        const std::string extension = fs::toLower(entry.path().extension().string());
        if (entry.is_regular_file() && std::count(extensions.begin(), extensions.end(), extension))
            found.push_back(entry.path().lexically_relative(folder).generic_string());
    }
    std::stable_sort(found.begin(), found.end());
    return found;
}

Error GameData::picture(const std::string &name, image::Image &out) const {
    out = {};
    for (const char *extension : {".xpng", ".png"})
        if (const auto path = fs::findFile(folder, name + extension)) {
            std::vector<uint8_t> file;
            if (!readFile(*path, file))
                return Error::fail(name + extension + " can't be read");
            return decodePicture(std::move(file), key, out);
        }
    return Error::fail("There's no picture " + name);
}

void drawHeading(Surface &screen, const std::string &text) {
    font::drawText(screen, 4, 4, text, {230, 230, 230});
}

void drawKeys(Surface &screen, const std::string &text) {
    font::drawText(screen, 4, screen.h - 12, text + "  Tab: next page", {150, 150, 170});
}

void fillRect(Surface &screen, int x, int y, int width, int height, Color color) {
    const int left = std::max(x, 0);
    const int right = std::min(x + width, screen.w);
    for (int row = std::max(y, 0); row < std::min(y + height, screen.h); row++)
        for (int column = left; column < right; column++) {
            uint8_t *pixel = screen.row(row) + ptrdiff_t(column) * 4;
            pixel[0] = color.r;
            pixel[1] = color.g;
            pixel[2] = color.b;
        }
}

void drawLine(Surface &screen, float x0, float y0, float x1, float y1, Color color) {
    const int steps = std::max(1, int(std::max(std::abs(x1 - x0), std::abs(y1 - y0))));
    for (int n = 0; n <= steps; n++) {
        const float at = float(n) / float(steps);
        fillRect(screen, int(x0 + (x1 - x0) * at), int(y0 + (y1 - y0) * at), 1, 1, color);
    }
}

} // namespace tgb

namespace {

using tgb::kViewerHeight;
using tgb::kViewerWidth;
using tgb::ViewerPage;

class TgbViewer : public Engine {
public:
    TgbViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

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
        tgb::GameData game{_target.path, {}};
        crypto::Key key;
        if (Error err = tgb::findCipherKey(game.folder, key))
            log::warning("%s", err.message.c_str());
        else
            game.key = key;
        tgb::RoomPage rooms(game);
        tgb::PicturePage pictures(game);
        tgb::FontPage fonts(game);
        tgb::SoundPage sounds(game, mixer);
        tgb::ScriptPage scripts(game);
        const std::array<ViewerPage *, 5> pages = {&rooms, &pictures, &fonts, &sounds, &scripts};
        std::array<size_t, 5> shown{};
        size_t page = 0;
        while (page < pages.size() && pages[page]->count() == 0)
            page++;
        if (page == pages.size())
            return Error::fail("Nothing to show in " + _target.path.string());
        pages[page]->select(0);

        Surface screen;
        screen.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
        _sys.setWindowTitle("Reluva - Torque Game Builder Data");
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    pages[page]->leave();
                    return Error::success();
                }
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
            pages[page]->draw(screen);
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

class TgbMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "tgb"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TgbViewer>(system, target);
    }
};

} // namespace

const MetaViewer &tgbMetaViewer() {
    static const TgbMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
