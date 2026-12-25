// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's data viewer (viewers.h), as reluva-viewer runs it.

#include "engines/viewer.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/zero/pages/viewers.h"
#include "engines/zero/swbf/files.h"

#include <algorithm>
#include <memory>
#include <set>

namespace reluva {

namespace zero {

void Page::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown || count() == 0)
        return;
    constexpr size_t kJump = 10;
    const size_t last = count() - 1;
    size_t to = _index;
    switch (ev.key) {
    case key::kLeft:
        to = _index ? _index - 1 : last;
        break;
    case key::kRight:
        to = _index < last ? _index + 1 : 0;
        break;
    case key::kPageUp:
        to = _index - std::min(_index, kJump);
        break;
    case key::kPageDown:
        to = std::min(_index + kJump, last);
        break;
    case key::kHome:
        to = 0;
        break;
    case key::kEnd:
        to = last;
        break;
    default:
        return;
    }
    if (to == _index)
        return;
    _index = to;
    show();
}

std::vector<const CatalogEntry *> Page::entriesOf(uint32_t kind) const {
    std::vector<const CatalogEntry *> out;
    std::set<std::string> seen;
    for (const CatalogEntry &entry : _ctx.catalog.entries()) {
        if (entry.tag != kind)
            continue;
        const std::string &file = _ctx.catalog.files()[entry.file];
        if (seen.insert(file.substr(0, file.find('/')) + "/" + fs::toLower(entry.name)).second)
            out.push_back(&entry);
    }
    std::stable_sort(out.begin(), out.end(), [](const CatalogEntry *a, const CatalogEntry *b) {
        return fs::toLower(a->name) < fs::toLower(b->name);
    });
    return out;
}

void Page::setTitle(const std::string &what) {
    _ctx.sys.setWindowTitle("Reluva - " + _ctx.title + " - " + what);
}

void Page::use2D() {
    _ctx.sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32);
    _ctx.screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
}

void Page::present() {
    _ctx.sys.updateScreen(_ctx.screen);
}

void Page::picture(const Surface &image, int top, bool alpha) {
    Surface &screen = _ctx.screen;
    constexpr int kMostTimes = 8;
    const float scale =
        std::min({float(screen.w) / float(image.w), float(screen.h - top) / float(image.h), float(kMostTimes)});
    const int w = std::max(1, int(float(image.w) * scale));
    const int h = std::max(1, int(float(image.h) * scale));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t *from = image.row(y * image.h / h) + size_t(x * image.w / w) * 4;
            uint8_t *to = screen.row(top + y) + size_t(x) * 4;
            const int solid = alpha ? from[3] : 255;
            const int check = (x / 8 + y / 8) % 2 ? 100 : 60;
            for (size_t c = 0; c < 3; ++c)
                to[c] = uint8_t((from[c] * solid + check * (255 - solid)) / 255);
        }
}

std::string Page::heading(const CatalogEntry &entry) const {
    return entry.name + "  (" + std::to_string(_index + 1) + "/" + std::to_string(count()) + ")  " +
           _ctx.catalog.files()[entry.file];
}

} // namespace zero

namespace {

using namespace zero;

class ZeroViewer : public Engine {
public:
    ZeroViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        const auto dir = fs::findDirectory(_target.path, swbf::kDataFolder);
        if (!dir)
            return Error::fail("No " + std::string(swbf::kDataFolder) + " in " + _target.path.string());
        Catalog catalog;
        if (Error err = catalog.open(*dir))
            return err;
        Surface screen;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, !audio::startMixerOutput(_sys, mixer)};
        ViewerContext ctx{_sys, screen, _target.description, catalog, *dir, mixer};
        std::vector<std::unique_ptr<Page>> pages;
        pages.push_back(std::make_unique<MapPage>(ctx));
        pages.push_back(std::make_unique<BattlePage>(ctx));
        pages.push_back(std::make_unique<ModelPage>(ctx));
        pages.push_back(std::make_unique<TexturePage>(ctx));
        pages.push_back(std::make_unique<FontPage>(ctx));
        pages.push_back(std::make_unique<TextPage>(ctx));
        pages.push_back(std::make_unique<SoundPage>(ctx));
        std::erase_if(pages, [](const std::unique_ptr<Page> &page) { return page->count() == 0; });
        if (pages.empty())
            return Error::fail("Nothing to show in " + dir->string());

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
                    page = (page + 1) % pages.size();
                    pages[page]->activate();
                    continue;
                }
                pages[page]->handleEvent(ev);
            }
            pages[page]->update(_sys.getMillis());
            _sys.delayMillis(5);
        }
    }

private:
    System &_sys;
    GameTarget _target;
};

class ZeroMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "zero"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ZeroViewer>(system, target);
    }
};

} // namespace

const MetaViewer &zeroMetaViewer() {
    static const ZeroMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
