// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's data viewer, as reluva-viewer runs it: Tab
// moves between the pages, Esc leaves.

#include "common/events.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/surfacethunder/pages/pages.h"
#include "engines/viewer.h"
#include "graphics/font.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace reluva {

namespace surfacethunder {

std::string FileRef::describe() const {
    return std::filesystem::path(archive->describe()).filename().string() + ": " + entry->name;
}

Error FileRef::read(std::vector<uint8_t> &out) const {
    return archive->readEntry(*entry, out);
}

Error ViewerData::open(const std::filesystem::path &install) {
    archives.clear();
    // The game's archives are at the top of the install, its music and
    // movies in Resource/ (docs/engines/surfacethunder/formats/mgf.md); the
    // names' case differs between them (Fonts.MGF, MUSIC.MGF).
    std::vector<std::filesystem::path> found;
    std::error_code ec;
    for (const std::filesystem::path &dir : {install, install / "Resource"})
        for (const auto &e : std::filesystem::directory_iterator(dir, ec))
            if (e.is_regular_file() && fs::toLower(e.path().extension().string()) == ".mgf")
                found.push_back(e.path());
    std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
        return fs::toLower(a.filename().string()) < fs::toLower(b.filename().string());
    });
    for (const auto &file : found) {
        auto mgf = std::make_unique<MgfArchive>();
        if (!mgf->open(file))
            archives.push_back(std::move(mgf));
    }
    if (archives.empty())
        return Error::fail("No MGF archives in " + install.string());
    return Error::success();
}

std::vector<FileRef> ViewerData::filesEnding(std::initializer_list<std::string_view> exts) const {
    std::vector<FileRef> out;
    for (const auto &mgf : archives)
        for (const MgfEntry &e : mgf->entries()) {
            const std::string name = fs::toLower(e.name);
            if (std::any_of(exts.begin(), exts.end(), [&](std::string_view ext) { return name.ends_with(ext); }))
                out.push_back({mgf.get(), &e});
        }
    return out;
}

std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makePicturePage(data));
    pages.push_back(makeSpritePage(data));
    pages.push_back(makeFontPage(data));
    pages.push_back(makeTextPage(data));
    pages.push_back(makeSoundPage(data));
    pages.push_back(makeMusicPage(data));
    pages.push_back(makeMoviePage(data));
    pages.push_back(makeModelPage(data));
    pages.push_back(makeMapPage(data));
    pages.push_back(makeScriptPage(data));
    return pages;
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

std::string itemLine(size_t index, size_t count, const FileRef &file) {
    return std::to_string(index + 1) + "/" + std::to_string(count) + "  " + file.describe();
}

} // namespace surfacethunder

namespace {

class SurfaceThunderViewer : public Engine {
public:
    SurfaceThunderViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.open(_target.path))
            return err;
        // One mixer for as long as the viewer runs; without an audio device
        // the sounds are shown and not heard.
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
        if (audioOut)
            _data.mixer = &mixer;

        std::vector<std::unique_ptr<surfacethunder::Page>> pages = surfacethunder::makePages(_data);
        std::erase_if(pages, [](const auto &p) { return p->count() == 0; });
        if (pages.empty())
            return Error::fail("Nothing to show in " + _target.path.string());
        if (Error err = _sys.initGraphics(surfacethunder::kViewerW, surfacethunder::kViewerH, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(surfacethunder::kViewerW, surfacethunder::kViewerH, PixelFormat::kRGBA32);

        size_t page = 0;
        auto show = [&] {
            pages[page]->draw(screen);
            _sys.setWindowTitle(std::string("Reluva - ") + _target.description + " - " + pages[page]->name() + " (" +
                                pages[page]->keys() + ", Tab: next page)");
        };
        show();
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    pages[page]->leave();
                    return Error::success();
                }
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
            if (pages[page]->update(_sys.getMillis()))
                show();
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    surfacethunder::ViewerData _data;
};

class SurfaceThunderMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "surfacethunder"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SurfaceThunderViewer>(system, target);
    }
};

} // namespace

const MetaViewer &surfacethunderMetaViewer() {
    static const SurfaceThunderMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
