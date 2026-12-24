// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing Alliance's data viewer, as reluva-viewer runs it: Tab moves
// between the pages, Esc leaves.

#include "engines/viewer.h"

#include "common/events.h"
#include "common/fs.h"
#include "common/settings.h"
#include "common/stream.h"
#include "engines/xwing/formats/text.h"
#include "engines/xwing/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace reluva {

namespace xwing {

Error ViewerData::open(const std::filesystem::path &install, const std::map<std::string, std::string> &settings) {
    files = findGameFiles(install, settings);
    if (files.empty())
        return Error::fail("Nothing to show in " + install.string());
    craft.clear();
    fonts.clear();
    for (const GameFile &file : files) {
        const std::string name = fs::toLower(file.name);
        std::vector<uint8_t> bytes;
        if (name == "shiplist.txt" && readFile(file.path, bytes)) {
            TextFile list;
            if (parseText(bytes, list))
                continue;
            for (const TextFile::Line &line : list.lines) {
                constexpr std::string_view kStart = "SPECIES_";
                int number = 0;
                if (line.name.starts_with(kStart) &&
                    std::from_chars(line.name.data() + kStart.size(), line.name.data() + line.name.size(), number).ec ==
                        std::errc())
                    craft[number] = line.text.substr(0, line.text.find(','));
            }
        }
        for (int size : {10, 12, 15, 20})
            if (name == "times" + std::to_string(size) + ".abp" && readFile(file.path, bytes))
                if (Font font; !parseAbp(bytes, font))
                    fonts[size] = std::move(font);
    }
    return Error::success();
}

FilePage::FilePage(const ViewerData &data, std::initializer_list<std::string_view> extensions) {
    for (const GameFile &file : data.files)
        for (std::string_view extension : extensions)
            if (fs::toLower(file.name).ends_with(extension))
                _files.push_back(file);
}

bool FilePage::ensureLoaded() {
    if (!_loaded) {
        _loaded = true;
        const Error error = load(_files[_index]);
        _error = error ? error.message : "";
    }
    return _error.empty();
}

bool FilePage::handleKey(uint32_t pressed) {
    if (stepIndex(pressed, _files.size(), _index)) {
        _loaded = false;
        changed();
        return true;
    }
    return ensureLoaded() && handleOther(pressed);
}

void FilePage::draw(Surface &screen) {
    fillRect(screen, 0, 0, screen.w, screen.h, {40, 40, 48});
    std::string line =
        std::to_string(_index + 1) + "/" + std::to_string(_files.size()) + "  " + _files[_index].name + "  ";
    line += ensureLoaded() ? drawFile(screen) : _error;
    fillRect(screen, 0, screen.h - 14, screen.w, 14, {0, 0, 0});
    font::drawText(screen, 4, screen.h - 12, line, {230, 230, 230});
}

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(x, 0);
    const int x1 = std::min(x + w, s.w);
    for (int py = std::max(y, 0); py < std::min(y + h, s.h); ++py) {
        uint8_t *p = s.row(py) + size_t(x0) * 4;
        for (int px = x0; px < x1; ++px, p += 4) {
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
    }
}

void fillChecks(Surface &s, int x, int y, int w, int h) {
    constexpr int kSide = 8;
    for (int cy = 0; cy < h; cy += kSide)
        for (int cx = 0; cx < w; cx += kSide) {
            const uint8_t grey = (cx + cy) / kSide % 2 ? 72 : 60;
            fillRect(s, x + cx, y + cy, std::min(kSide, w - cx), std::min(kSide, h - cy), {grey, grey, grey});
        }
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

int gameTextWidth(const Font &font, std::string_view text) {
    int w = 0;
    for (char c : text)
        w += font.glyphs[uint8_t(c)].w;
    return w;
}

int drawGameText(Surface &s, const Font &font, int x, int y, std::string_view text, Color colour) {
    for (char c : text) {
        const Font::Glyph &g = font.glyphs[uint8_t(c)];
        for (int gy = 0; gy < g.h; ++gy)
            for (int gx = 0; gx < g.w; ++gx) {
                const int px = x + gx;
                const int py = y + gy;
                if (px < 0 || py < 0 || px >= s.w || py >= s.h)
                    continue;
                uint8_t *p = s.row(py) + size_t(px) * 4;
                const int cover = g.coverage[size_t(gy) * size_t(g.w) + size_t(gx)];
                auto over = [&](uint8_t below, uint8_t ink) {
                    return uint8_t((below * (255 - cover) + ink * cover) / 255);
                };
                p[0] = over(p[0], colour.r);
                p[1] = over(p[1], colour.g);
                p[2] = over(p[2], colour.b);
            }
        x += g.w;
    }
    return x;
}

std::vector<std::string> wrapText(std::string_view text, size_t columns) {
    std::vector<std::string> lines;
    while (true) {
        const size_t end = text.find('$');
        std::string_view part = text.substr(0, end);
        while (part.size() > columns) {
            size_t at = part.rfind(' ', columns);
            if (at == std::string_view::npos || at == 0)
                at = columns;
            lines.emplace_back(part.substr(0, at));
            part.remove_prefix(at + (part[at] == ' ' ? 1 : 0));
        }
        lines.emplace_back(part);
        if (end == std::string_view::npos)
            return lines;
        text.remove_prefix(end + 1);
    }
}

std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeModelPage(data));
    pages.push_back(makeMissionPage(data));
    pages.push_back(makePicturePage(data));
    pages.push_back(makeResourcePage(data));
    pages.push_back(makeFontPage(data));
    pages.push_back(makeTextPage(data));
    pages.push_back(makeMoviePage(data));
    pages.push_back(makeMusicPage(data));
    pages.push_back(makeSoundPage(data));
    return pages;
}

} // namespace xwing

namespace {

class XWingViewer : public Engine {
public:
    XWingViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.open(_target.path, _target.settings))
            return err;
        // Without an audio device, sounds and movies are shown and not heard.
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
        if (audioStop.on)
            _data.mixer = &mixer;

        std::vector<std::unique_ptr<xwing::Page>> pages = xwing::makePages(_data);
        std::erase_if(pages, [](const auto &p) { return p->count() == 0; });
        if (pages.empty())
            return Error::fail("Nothing to show in " + _target.path.string());
        if (Error err = _sys.initGraphics(xwing::kViewerW, xwing::kViewerH, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(xwing::kViewerW, xwing::kViewerH, PixelFormat::kRGBA32);

        size_t page = 0;
        auto show = [&] {
            pages[page]->draw(screen);
            _sys.setWindowTitle(std::string("Reluva - ") + _target.description + " - " + pages[page]->name() +
                                " (Left/Right, " + pages[page]->keys() + ", Tab: next page)");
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
    xwing::ViewerData _data;
};

class XWingMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "xwing"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<XWingViewer>(system, target);
    }
};

} // namespace

const MetaViewer &xwingMetaViewer() {
    static const XWingMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
