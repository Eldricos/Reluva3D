// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's menus page: each .gui drawn as the game's menus are,
// the control under the pointer highlighted, its tag and kind shown.

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/pages/viewers.h"

#include "common/fs.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::odyssey {

namespace {

const uint16_t kGUIType = resourceTypeOf("gui");

// The window sizes the main menu has layouts for, and the smallest.
constexpr int kWindows[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 960}, {1600, 1200}};

const char *kindName(int32_t type) {
    switch (GUIControlType(type)) {
    case GUIControlType::kPanel:
        return "panel";
    case GUIControlType::kLabel:
        return "label";
    case GUIControlType::kHighlightLabel:
        return "label with a highlight";
    case GUIControlType::kButton:
        return "button";
    case GUIControlType::kToggle:
        return "toggle";
    case GUIControlType::kSlider:
        return "slider";
    case GUIControlType::kScrollBar:
        return "scroll bar";
    case GUIControlType::kProgressBar:
        return "progress bar";
    case GUIControlType::kListBox:
        return "list box";
    }
    return "unknown kind";
}

class GUIPage : public Page {
public:
    explicit GUIPage(ViewerContext &ctx)
        : Page(ctx), _entries(resourcesOf(ctx.resources, {kGUIType})), _pictures(ctx.resources),
          _painter(_pictures, ctx.talk) {}

    bool empty() const override { return _entries.empty(); }
    void activate() override {
        use2D();
        show(_index);
    }
    void handleEvent(const Event &ev) override {
        if (ev.type == EventType::kMouseMove) {
            _mouseX = ev.mouseX;
            _mouseY = ev.mouseY;
            return;
        }
        if (ev.type != EventType::kKeyDown)
            return;
        const int next = stepped(ev.key, _index, int(_entries.size()), 10);
        if (next >= 0)
            show(next);
        else if (ev.key == 'h')
            _header = !_header;
        else if (ev.key == 'w') {
            _window = (_window + 1) % int(std::size(kWindows) + 1);
            size();
        }
    }
    bool select(std::string_view name) override {
        const int i = indexOf(_entries, name);
        if (i >= 0)
            show(i);
        return i >= 0;
    }
    void update(uint64_t) override {
        clear(20, 22, 30);
        const int top = _header ? 6 + font::kLineHeight * 3 : 0;
        const int bottom = _header ? font::kLineHeight + 8 : 0;
        std::string under;
        if (_error.empty()) {
            const float scale =
                std::min(float(kScreenW) / float(_canvas.w), float(kScreenH - top - bottom) / float(_canvas.h));
            // The control under the pointer, in the layout's pixels: the
            // last drawn there, as it's the one on top.
            const int lx = int(float(_mouseX) / scale);
            const int ly = int(float(_mouseY - top) / scale);
            std::map<std::string, GUIControlState> state;
            const GUIExtent p = placePanel(_layout.panel().extent, _placement, _canvas.w, _canvas.h);
            for (const GUIControl &c : _layout.controls()) {
                const int x = p.left + c.extent.left;
                const int y = p.top + c.extent.top;
                if (lx >= x && lx < x + c.extent.width && ly >= y && ly < y + c.extent.height) {
                    under = c.tag + ", " + kindName(c.type) + " at " + std::to_string(c.extent.left) + "," +
                            std::to_string(c.extent.top) + " " + std::to_string(c.extent.width) + "x" +
                            std::to_string(c.extent.height);
                    state.clear();
                    state[fs::toLower(c.tag)].highlighted = true;
                }
            }
            std::fill(_canvas.pixels.begin(), _canvas.pixels.end(), uint8_t(0));
            _painter.draw(_canvas, _layout, _placement, state);
            show(_canvas, top, scale);
        }
        if (_header) {
            const ResourceName &e = _entries[size_t(_index)];
            text(8, 6,
                 resourceName(e.resref, e.type) + "  (" + std::to_string(_index + 1) + "/" +
                     std::to_string(_entries.size()) + ")  " + _info,
                 {255, 255, 255});
            text(8, 6 + font::kLineHeight, _error.empty() ? under : _error, _error.empty() ? kGrey : kRed);
            text(8, kScreenH - font::kLineHeight - 4,
                 "Left/Right: layout   W: window size   H: hide this text   Mouse: highlight   Tab: next page", kGrey);
        }
        _ctx.sys.updateScreen(_ctx.screen);
    }

private:
    void show(int index) {
        _index = index;
        const ResourceName &e = _entries[size_t(index)];
        setTitle("Menus: " + e.resref);
        _error.clear();
        _info.clear();
        std::vector<uint8_t> bytes;
        GFF gff;
        if (Error err = _ctx.resources.read(e.resref, e.type, bytes))
            _error = err.message;
        else if (Error err2 = gff.read(bytes))
            _error = err2.message;
        else if (Error err3 = _layout.read(gff))
            _error = err3.message;
        if (!_error.empty())
            return;
        size();
    }

    // The window it's drawn in: by default the one it's made for, 640 x
    // 480 or the panel's own if bigger, as the main menus' are; or one of
    // the game's sizes, a 640 x 480 layout centred in it as the menus put
    // theirs (gui.md).
    void size() {
        if (!_error.empty())
            return;
        const GUIExtent &p = _layout.panel().extent;
        const int madeW = std::max(640, p.left + p.width);
        const int madeH = std::max(480, p.top + p.height);
        _placement = madeW == 640 && madeH == 480 ? GUIPlacement::kCentred640 : GUIPlacement::kAsGiven;
        const bool own = _window == 0;
        const int w = own ? madeW : kWindows[size_t(_window - 1)][0];
        const int h = own ? madeH : kWindows[size_t(_window - 1)][1];
        _canvas.create(w, h, PixelFormat::kRGBA32);
        _info = std::to_string(_layout.controls().size()) + " controls, made for " + std::to_string(madeW) + " x " +
                std::to_string(madeH) + (own ? "" : ", in " + std::to_string(w) + " x " + std::to_string(h));
    }

    // The canvas over the screen's background, `scale` times its size.
    void show(const Surface &canvas, int top, float scale) {
        const int w = int(float(canvas.w) * scale);
        const int h = int(float(canvas.h) * scale);
        for (int dy = 0; dy < h && top + dy < kScreenH; ++dy) {
            const uint8_t *src = canvas.row(std::min(canvas.h - 1, int(float(dy) / scale)));
            uint8_t *row = _ctx.screen.row(top + dy);
            for (int dx = 0; dx < w && dx < kScreenW; ++dx) {
                const uint8_t *p = src + std::min(canvas.w - 1, int(float(dx) / scale)) * 4;
                uint8_t *o = row + dx * 4;
                for (int k = 0; k < 3; ++k)
                    o[k] = uint8_t((p[k] * p[3] + o[k] * (255 - p[3])) / 255);
                o[3] = 255;
            }
        }
    }

    std::vector<ResourceName> _entries;
    GUIPictures _pictures;
    GUIPainter _painter;
    GUILayout _layout;
    Surface _canvas;
    GUIPlacement _placement = GUIPlacement::kAsGiven;
    int _window = 0; // 0 for the layout's own size, else kWindows' index + 1
    int _index = 0;
    int _mouseX = 0;
    int _mouseY = 0;
    bool _header = true;
    std::string _info;
    std::string _error;
};

} // namespace

std::unique_ptr<Page> makeGUIPage(ViewerContext &ctx) {
    return std::make_unique<GUIPage>(ctx);
}

} // namespace reluva::odyssey
