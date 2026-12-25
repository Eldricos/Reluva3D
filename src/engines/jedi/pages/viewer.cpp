// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's data viewer, as reluva-viewer runs it: Tab moves
// between the pages, Esc leaves.

#include "common/events.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/pages/describe.h"
#include "engines/jedi/pages/pages.h"
#include "engines/viewer.h"
#include "graphics/font.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva {

namespace jedi {

namespace {

constexpr Color kBackground = {40, 40, 48};
constexpr Color kStatusText = {230, 230, 230};
constexpr const char *kFirstLevelsPalette = "secbase";

// "textures/wall.bm" and "WALL.PAL" are both "wall".
std::string baseName(std::string_view name) {
    return fs::toLower(std::filesystem::path(name).stem().string());
}

} // namespace

Error ViewerData::open(const std::filesystem::path &install) {
    if (Error err = files.open(install))
        return err;
    lfds.clear();
    for (const auto &path : files.lfds()) {
        auto lfd = std::make_unique<LfdArchive>();
        if (!lfd->open(path))
            lfds.push_back(std::move(lfd));
    }
    palettes.clear();
    for (const FileRef &ref : filesOf({"pal"})) {
        std::vector<uint8_t> bytes;
        Palette palette;
        if (!ref.archive->read(ref.name, bytes) && !parsePalette(bytes, palette))
            palettes.emplace_back(ref.name, palette);
    }
    if (palettes.empty())
        return Error::fail("No palettes in " + install.string());
    std::stable_sort(palettes.begin(), palettes.end(),
                     [](const auto &a, const auto &b) { return baseName(a.first) < baseName(b.first); });
    return Error::success();
}

std::vector<FileRef> ViewerData::filesOf(std::initializer_list<std::string_view> kinds) const {
    std::vector<FileRef> out;
    const auto addFrom = [&](const IndexedArchive &archive) {
        for (const auto &entry : archive.entries())
            if (std::find(kinds.begin(), kinds.end(), kindOf(entry.name)) != kinds.end())
                out.push_back({&archive, entry.name});
    };
    for (const auto &gob : files.gobs())
        addFrom(*gob);
    for (const auto &lfd : lfds)
        addFrom(*lfd);
    return out;
}

size_t ViewerData::paletteFor(std::string_view name) const {
    for (const std::string &wanted : {baseName(name), std::string(kFirstLevelsPalette)})
        for (size_t i = 0; i < palettes.size(); ++i)
            if (baseName(palettes[i].first) == wanted)
                return i;
    return 0;
}

void FilePage::reload() {
    leave();
    _loaded = true;
    std::vector<uint8_t> bytes;
    Checksum unused;
    Error err = file().archive->read(file().name, bytes);
    if (!err)
        err = describeFile(file().name, bytes, _line, unused);
    if (!err)
        err = load(bytes);
    _error = err.message;
}

void FilePage::draw(Surface &screen) {
    fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
    if (!_loaded)
        reload();
    if (_error.empty())
        drawFile(screen);
    const std::string line = std::to_string(_index + 1) + "/" + std::to_string(_files.size()) + "  " +
                             file().archive->describe() + ": " + file().name + "  " +
                             (_error.empty() ? _line + more() : _error);
    fillRect(screen, 0, screen.h - 14, screen.w, 14, {0, 0, 0});
    font::drawText(screen, 4, screen.h - 12, line, kStatusText);
}

bool FilePage::handleKey(uint32_t pressed) {
    const size_t last = _files.size() - 1;
    if (pressed == key::kRight || pressed == key::kLeft)
        step(_index, _files.size(), pressed == key::kRight);
    else if (pressed == key::kPageDown)
        _index = std::min(_index + 10, last);
    else if (pressed == key::kPageUp)
        _index = _index >= 10 ? _index - 10 : 0;
    else if (pressed == key::kHome)
        _index = 0;
    else if (pressed == key::kEnd)
        _index = last;
    else {
        if (!_loaded)
            reload();
        return _error.empty() && handleOther(pressed);
    }
    reload();
    return true;
}

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    for (int py = std::max(y, 0); py < y1; ++py)
        for (int px = std::max(x, 0); px < x1; ++px) {
            uint8_t *p = s.row(py) + size_t(px) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void drawLine(Surface &s, double x0, double y0, double x1, double y1, Color c) {
    const int steps = int(std::ceil(std::max(std::abs(x1 - x0), std::abs(y1 - y0))));
    for (int i = 0; i <= steps; ++i) {
        const double t = steps == 0 ? 0 : double(i) / steps;
        fillRect(s, int(std::floor(x0 + (x1 - x0) * t)), int(std::floor(y0 + (y1 - y0) * t)), 1, 1, c);
    }
}

Color colorOf(const Palette &palette, int index) {
    Color c;
    palette.getColor(index & 255, c.r, c.g, c.b);
    return c;
}

void step(size_t &index, size_t n, bool forward) {
    if (n != 0)
        index = (index + (forward ? 1 : n - 1)) % n;
}

std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeLevelPage(data));
    pages.push_back(makeViewPage(data));
    pages.push_back(makeTexturePage(data));
    pages.push_back(makeSpritePage(data));
    pages.push_back(makeModelPage(data));
    pages.push_back(makePathPage(data));
    pages.push_back(makeScreenPage(data));
    pages.push_back(makePalettePage(data));
    pages.push_back(makeFontPage(data));
    pages.push_back(makeSoundPage(data));
    pages.push_back(makeFilmPage(data));
    pages.push_back(makeMusicPage(data));
    pages.push_back(makeTextPage(data));
    return pages;
}

} // namespace jedi

namespace {

class JediViewer : public Engine {
public:
    JediViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.open(_target.path))
            return err;
        // Without an audio device the sounds are shown and not heard.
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

        std::vector<std::unique_ptr<jedi::Page>> pages = jedi::makePages(_data);
        std::erase_if(pages, [](const auto &p) { return p->count() == 0; });
        if (pages.empty())
            return Error::fail("Nothing to show in " + _target.path.string());
        if (Error err = _sys.initGraphics(jedi::kViewerW, jedi::kViewerH, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(jedi::kViewerW, jedi::kViewerH, PixelFormat::kRGBA32);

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
                } else if (pages[page]->handleKey(ev.key)) {
                    show();
                }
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
    jedi::ViewerData _data;
};

class JediMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "jedi"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<JediViewer>(system, target);
    }
};

} // namespace

const MetaViewer &jediMetaViewer() {
    static const JediMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
