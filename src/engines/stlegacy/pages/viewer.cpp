// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's data viewer, as reluva-viewer runs it: Tab moves
// between the pages, Esc leaves.

#include "common/events.h"
#include "common/settings.h"
#include "common/text.h"
#include "engines/stlegacy/pages/pages.h"
#include "engines/viewer.h"
#include "graphics/font.h"
#include "image/dds.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva {

namespace stlegacy {

Error ViewerData::open(const std::filesystem::path &install) {
    if (Error err = files.open(install))
        return err;
    tables.clear();
    for (const std::string &path : filesEnding(".spr")) {
        ViewerTable t;
        t.path = path;
        std::vector<uint8_t> bytes;
        Error err = files.read(path, bytes);
        if (!err)
            err =
                parseSpriteTable(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), t.table);
        if (err)
            t.error = err.message;
        tables.push_back(std::move(t));
    }
    // The tables are opened by their bare names, as the program opens them
    // (docs/engines/stlegacy/formats/database.md).
    const auto table = [&](const char *name, DbTable &out) {
        out = DbTable{};
        std::vector<uint8_t> bytes;
        const std::optional<std::string> path = files.findByName(name);
        if (path && !files.read(*path, bytes))
            out = parseDbTable(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
    };
    table("dbsound.csv", soundTable);
    table("dbmusic.csv", musicTable);
    return Error::success();
}

std::vector<std::string> ViewerData::filesEnding(std::string_view ext, std::string_view folder) const {
    std::vector<std::string> out;
    for (const std::string &f : files.files())
        if (text::hasSuffixIgnoreCase(f, ext) &&
            (folder.empty() ||
             (f.size() > folder.size() && text::equalsIgnoreCase(f.substr(0, folder.size()), folder))))
            out.push_back(f);
    return out;
}

void ListPage::select(size_t i) {
    if (count() == 0)
        return;
    _index = std::min(i, count() - 1);
    changed();
}

bool ListPage::stepKey(uint32_t pressed) {
    if (!stepIndex(pressed, count(), _index))
        return false;
    changed();
    return true;
}

std::string ListPage::place(std::string_view what) const {
    return std::to_string(_index + 1) + "/" + std::to_string(count()) + "  " + std::string(what);
}

void ListPage::finish(Surface &screen, std::string line, bool shown) {
    drawStatus(screen, line);
    _status = std::move(line);
    _shown = shown;
}

Error loadPicture(const GameFiles &files, const std::string &path, image::Image &out, uint32_t maxSize) {
    out = image::Image{};
    std::vector<uint8_t> bytes;
    if (Error err = files.read(path, bytes))
        return err;
    if (!image::dds::isDds(bytes))
        return image::decode(bytes, out);
    image::dds::Texture tex;
    if (Error err = image::dds::read(bytes, tex))
        return err;
    uint32_t level = 0;
    while (maxSize && level + 1 < tex.levels && (tex.at(0, level).width > maxSize || tex.at(0, level).height > maxSize))
        ++level;
    std::vector<uint8_t> rgba;
    if (Error err = image::dds::decode(bytes, tex, 0, level, rgba))
        return err;
    const image::dds::Level &l = tex.at(0, level);
    out.w = int(l.width);
    // A volume's slices come one under another; the first is enough here.
    out.h = int(l.height);
    rgba.resize(size_t(out.w) * size_t(out.h) * 4);
    out.rgba = std::move(rgba);
    return Error::success();
}

const image::Image *TextureCache::find(const std::string &name) {
    const std::string key = text::toLower(name);
    auto it = _cache.find(key);
    if (it == _cache.end()) {
        std::unique_ptr<image::Image> img;
        // A name may come with its extension: the program's search adds its own.
        std::string bare = name;
        const size_t dot = bare.rfind('.');
        if (dot != std::string::npos && bare.find('/', dot) == std::string::npos)
            bare.resize(dot);
        if (const std::optional<std::string> path = _files.findTexture(bare)) {
            img = std::make_unique<image::Image>();
            if (loadPicture(_files, *path, *img, _maxSize) || img->w == 0)
                img.reset();
        }
        it = _cache.emplace(key, std::move(img)).first;
    }
    return it->second.get();
}

size_t TextureCache::missing() const {
    return size_t(std::count_if(_cache.begin(), _cache.end(), [](const auto &e) { return !e.second; }));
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

void frameRect(Surface &s, int x, int y, int w, int h, Color c) {
    fillRect(s, x, y, w, 1, c);
    fillRect(s, x, y + h - 1, w, 1, c);
    fillRect(s, x, y, 1, h, c);
    fillRect(s, x + w - 1, y, 1, h, c);
}

void drawLine(Surface &s, int x0, int y0, int x1, int y1, Color c) {
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    // A line far off the screen is passed over rather than walked.
    if (std::max({std::abs(x0), std::abs(x1), std::abs(y0), std::abs(y1)}) > 1 << 15)
        return;
    while (true) {
        if (x0 >= 0 && y0 >= 0 && x0 < s.w && y0 < s.h) {
            uint8_t *p = s.row(y0) + size_t(x0) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
        if (x0 == x1 && y0 == y1)
            break;
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void drawLabel(Surface &s, int x, int y, std::string_view text, Color c) {
    font::drawText(s, x, y, text::windows1252ToUtf8(text), c);
}

void drawChecker(Surface &s, int x, int y, int w, int h) {
    for (int ty = 0; ty < h; ty += 8)
        for (int tx = 0; tx < w; tx += 8) {
            const uint8_t v = ((tx + ty) / 8) % 2 ? 90 : 60;
            fillRect(s, x + tx, y + ty, std::min(8, w - tx), std::min(8, h - ty), {v, v, v});
        }
}

void drawScaled(Surface &s, const image::Image &img, int x, int y, float scale, bool alpha) {
    if (img.w <= 0 || img.h <= 0 || scale <= 0)
        return;
    const int w = std::max(1, int(float(img.w) * scale));
    const int h = std::max(1, int(float(img.h) * scale));
    const int x0 = std::max(x, 0);
    const int y0 = std::max(y, 0);
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    for (int py = y0; py < y1; ++py) {
        const int sy = std::min(img.h - 1, int(float(py - y) / scale));
        uint8_t *d = s.row(py) + size_t(x0) * 4;
        for (int px = x0; px < x1; ++px, d += 4) {
            const int sx = std::min(img.w - 1, int(float(px - x) / scale));
            const uint8_t *p = img.pixel(sx, sy);
            const int a = alpha ? p[3] : 255;
            for (int k = 0; k < 3; ++k)
                d[k] = uint8_t((p[k] * a + d[k] * (255 - a)) / 255);
            d[3] = 255;
        }
    }
}

float fitScale(int w, int h, int boxW, int boxH, float most) {
    if (w <= 0 || h <= 0)
        return 1;
    const float fit = std::min(float(boxW) / float(w), float(boxH) / float(h));
    if (fit >= 1)
        return std::min(most, float(int(fit)));
    return fit;
}

void drawStatus(Surface &s, std::string_view line) {
    fillRect(s, 0, s.h - kStatusH, s.w, kStatusH, {0, 0, 0});
    drawLabel(s, 4, s.h - kStatusH + 2, line, {230, 230, 230});
}

std::string_view leafName(std::string_view path) {
    const size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeModelPage(data));
    pages.push_back(makeChunkPage(data));
    pages.push_back(makeTexturePage(data));
    pages.push_back(makeSpritePage(data));
    pages.push_back(makeFontPage(data));
    pages.push_back(makeSoundPage(data));
    pages.push_back(makeMusicPage(data));
    pages.push_back(makeMoviePage(data));
    pages.push_back(makeOdfPage(data));
    pages.push_back(makeMapPage(data));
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

} // namespace stlegacy

namespace {

class StLegacyViewer : public Engine {
public:
    StLegacyViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _data.open(_target.path))
            return err;
        // One mixer for as long as the viewer runs; without an audio device
        // the sounds and movies are shown and not heard.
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

        std::vector<std::unique_ptr<stlegacy::Page>> pages = stlegacy::makePages(_data);
        std::erase_if(pages, [](const auto &p) { return p->count() == 0; });
        if (pages.empty())
            return Error::fail("Nothing to show in " + _target.path.string());
        // On the GPU where there's one, the models through the game's
        // effects (pages draw the rest in software, shown over the frame);
        // else all in software.
        gfx::Renderer3D *renderer = nullptr;
        if (_sys.init3D(stlegacy::kViewerW, stlegacy::kViewerH, renderer))
            renderer = nullptr;
        if (!renderer)
            if (Error err = _sys.initGraphics(stlegacy::kViewerW, stlegacy::kViewerH, PixelFormat::kRGBA32))
                return err;
        Surface screen;
        screen.create(stlegacy::kViewerW, stlegacy::kViewerH, PixelFormat::kRGBA32);

        size_t page = 0;
        auto show = [&] {
            if (!renderer) {
                pages[page]->draw(screen);
            } else if (!pages[page]->drawGpu(*renderer, screen)) {
                pages[page]->draw(screen);
                renderer->beginFrame(gfx::identity(), {0, 0, 0}, {0, 0, 0});
                renderer->endFrame(&screen);
            }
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
            if (!renderer)
                _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

private:
    System &_sys;
    GameTarget _target;
    stlegacy::ViewerData _data;
};

class StLegacyMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "stlegacy"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StLegacyViewer>(system, target);
    }
};

} // namespace

const MetaViewer &stlegacyMetaViewer() {
    static const StLegacyMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
