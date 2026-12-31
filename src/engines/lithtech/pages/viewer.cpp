// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech's data viewer: its pages (pages/viewers.h says what each shows
// and its keys), and what they have in common.

#include "engines/viewer.h"

#include "engines/lithtech/detection.h"
#include "engines/lithtech/pages/viewers.h"

#include "common/fs.h"
#include "common/log.h"
#include "graphics/font.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace lithtech {

namespace {

constexpr Color kBackground{16, 18, 24};
constexpr int kMargin = 4;
constexpr const char *kArchive = "MINIGOLF.REZ";

} // namespace

Page::Page(ViewContext &context, std::string title, const std::vector<std::string_view> &extensions)
    : _context(context), _title(std::move(title)) {
    for (const std::string &name : context.files.list())
        if (std::any_of(extensions.begin(), extensions.end(), [&](std::string_view e) { return name.ends_with(e); }))
            _names.push_back(name);
    std::stable_sort(_names.begin(), _names.end());
}

void Page::handle(const Event &event) {
    if (event.type != EventType::kKeyDown)
        return;
    const size_t n = _names.size();
    size_t to = _index;
    switch (event.key) {
    case key::kLeft:
        to = (_index + n - 1) % n;
        break;
    case key::kRight:
        to = (_index + 1) % n;
        break;
    case key::kPageUp:
        to = _index - std::min<size_t>(_index, 10);
        break;
    case key::kPageDown:
        to = std::min(_index + 10, n - 1);
        break;
    case key::kHome:
        to = 0;
        break;
    case key::kEnd:
        to = n - 1;
        break;
    case 'i':
        _words = !_words;
        if (!drawing3D())
            show();
        return;
    default:
        key(event.key);
        return;
    }
    if (to != _index) {
        _index = to;
        show();
    }
}

void Page::setTitle() {
    _context.sys.setWindowTitle(_title + " " + std::to_string(_index + 1) + "/" + std::to_string(count()) + ": " +
                                file());
}

void Page::clear() {
    Surface &screen = _context.screen;
    for (int y = 0; y < screen.h; ++y) {
        uint8_t *p = screen.row(y);
        for (int x = 0; x < screen.w; ++x, p += 4)
            p[0] = kBackground.r, p[1] = kBackground.g, p[2] = kBackground.b, p[3] = 255;
    }
}

void Page::line(int row, const std::string &text, Color colour) {
    font::drawText(_context.screen, kMargin, kMargin + row * font::kLineHeight, text, colour);
}

void Page3D::enter() {
    if (Error err = _context.sys.init3D(kViewerWidth, kViewerHeight, _renderer)) {
        _renderer = nullptr;
        log::warnIfFailed(_context.sys.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32),
                          "nor a flat picture");
        clear();
        line(0, "This page needs 3D rendering, which isn't available:", {255, 120, 120});
        line(1, err.message);
        return;
    }
    _overlay.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
    _last = 0;
    show();
}

void Page3D::unload() {
    for (const auto &[path, id] : _textures)
        if (id)
            _renderer->destroyTexture(id);
    _textures.clear();
    _missing.clear();
}

void Page3D::leave() {
    if (!_renderer)
        return;
    unload();
    _renderer = nullptr;
    log::warnIfFailed(_context.sys.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32), "leaving 3D");
}

void Page3D::handle(const Event &event) {
    if (!_renderer)
        return;
    if (event.type == EventType::kMouseWheel) {
        wheel(event.wheelY > 0 ? 1 : -1);
    } else if (event.type == EventType::kMouseDown || event.type == EventType::kMouseUp) {
        if (event.button == MouseButton::kLeft)
            _dragging = event.type == EventType::kMouseDown;
    } else if (event.type == EventType::kMouseMove && _dragging) {
        dragged(event.mouseX - _lastX, event.mouseY - _lastY);
    } else {
        Page::handle(event);
    }
    if (event.type == EventType::kMouseDown || event.type == EventType::kMouseMove) {
        _lastX = event.mouseX;
        _lastY = event.mouseY;
    }
}

void Page3D::update(uint64_t now) {
    if (!_renderer)
        return;
    const float seconds = _last ? std::min(0.1f, float(now - _last) / 1000.0f) : 0.0f;
    _last = now;
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), uint8_t(0));
    drawFrame(now, seconds);
    _renderer->endFrame(&_overlay);
}

gfx::TextureId Page3D::texture(const std::string &path) {
    const auto [made, isNew] = _textures.try_emplace(path, gfx::TextureId(0));
    if (!isNew)
        return made->second;
    image::Image picture;
    Error err = readPicture(_context.files, path, picture);
    if (!err)
        err = _renderer->createTexture(picture.w, picture.h, picture.rgba.data(), {}, made->second);
    if (err)
        _missing.push_back(path);
    return made->second;
}

void Page3D::say(const std::vector<std::string> &lines) {
    int y = kMargin;
    for (const std::string &text : lines) {
        font::drawText(_overlay, kMargin, y, text, {230, 230, 230});
        y += font::kLineHeight;
    }
}

namespace {

class Viewer : public Engine {
public:
    Viewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        const auto archive = fs::findFile(gameFolder(_target.path), kArchive);
        if (!archive)
            return Error::fail(std::string("There's no ") + kArchive + " in " + _target.path.string());
        if (Error err = _files.open(*archive))
            return err;
        if (Error err = _sys.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32))
            return err;
        _screen.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
        ViewContext context{_sys, _screen, _files};
        std::vector<std::unique_ptr<Page>> pages;
        for (const auto make :
             {makeHolePage, makeModelPage, makePicturePage, makeSpritePage, makeFontPage, makeCoursePage})
            if (auto page = make(context); page->count() > 0)
                pages.push_back(std::move(page));
        if (pages.empty())
            return Error::fail("There's nothing to show in " + archive->string());
        size_t at = 0;
        pages[at]->enter();
        while (true) {
            Event event;
            while (_sys.pollEvent(event)) {
                const bool pressed = event.type == EventType::kKeyDown;
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher ||
                    (pressed && event.key == key::kEscape)) {
                    pages[at]->leave();
                    return Error::success();
                }
                if (pressed && event.key == key::kTab) {
                    pages[at]->leave();
                    at = (at + 1) % pages.size();
                    pages[at]->enter();
                } else {
                    pages[at]->handle(event);
                }
            }
            pages[at]->update(_sys.getMillis());
            if (!pages[at]->drawing3D()) {
                _sys.updateScreen(_screen);
                _sys.delayMillis(10);
            }
        }
    }

private:
    System &_sys;
    GameTarget _target;
    RezArchive _files;
    Surface _screen;
};

class LithTechMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "lithtech"; }
    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<Viewer>(system, target);
    }
};

} // namespace

} // namespace lithtech

const MetaViewer &lithtechMetaViewer() {
    static const lithtech::LithTechMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
