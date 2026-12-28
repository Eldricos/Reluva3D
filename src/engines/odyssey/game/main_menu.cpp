// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/main_menu.h"

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"

#include "common/fs.h"
#include "common/maths.h"

#include <algorithm>

namespace reluva::odyssey {

namespace {

// The camera's field of view, in degrees, as the menu's view sets it
// (0x679262); taken as the vertical one (guessed).
constexpr float kFieldOfView = 22.726f;
constexpr float kPi = 3.14159265f;

// Controls the program fills or shows only for a reason Reluva hasn't:
// the 3D view's label, where the model is drawn in place of its fill
// (inferred: its fill, the backdrop, is also the model's Plane01); the
// developers' module warp and its list (guessed); the note of new
// downloadable content (guessed).
bool hidden(const std::string &tag) {
    const std::string t = fs::toLower(tag);
    return t == "lbl_3dview" || t == "btn_warp" || t == "lb_modules" || t == "lbl_newcontent";
}

gfx::Vec3 minus(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

} // namespace

MainMenuChoice mainMenuChoiceOf(const std::string &tag) {
    const std::string t = fs::toLower(tag);
    if (t == "btn_newgame")
        return MainMenuChoice::kNewGame;
    if (t == "btn_loadgame")
        return MainMenuChoice::kLoadGame;
    if (t == "btn_movies")
        return MainMenuChoice::kMovies;
    if (t == "btn_options")
        return MainMenuChoice::kOptions;
    if (t == "btn_exit")
        return MainMenuChoice::kExit;
    return MainMenuChoice::kNone;
}

Error MainMenu::open(const kotor::Resources &resources, GUIPainter &painter, gfx::Renderer3D &renderer,
                     TextureCache &textures, int screenW, int screenH) {
    _painter = &painter;
    _screenW = screenW;
    _screenH = screenH;
    _layoutName = mainMenuLayout(screenW);
    std::vector<uint8_t> bytes;
    GFF gff;
    if (Error err = resources.read(_layoutName, resourceTypeOf("gui"), bytes))
        return Error::fail(_layoutName + ".gui: " + err.message);
    if (Error err = gff.read(bytes))
        return Error::fail(_layoutName + ".gui: " + err.message);
    if (Error err = _layout.read(gff))
        return Error::fail(_layoutName + ".gui: " + err.message);
    const GUIExtent &p = _layout.panel().extent;
    _drawn.create(std::max(1, p.left + p.width), std::max(1, p.top + p.height), PixelFormat::kRGBA32);
    // The view's model, its animation and camera by 0x6791f7 to 0x679255.
    if (Error err = _model.load(resources, "mainmenu", renderer, textures))
        return Error::fail("mainmenu.mdl: " + err.message);
    _animation = _model.findAnimation("default");
    const std::vector<MDLNode> &nodes = _model.model().nodes();
    for (size_t i = 0; i < nodes.size(); ++i)
        if (fs::toLower(nodes[i].name) == "camerahook")
            _hook = int(i);
    return Error::success();
}

void MainMenu::toLayout(int x, int y, int &lx, int &ly) const {
    lx = _screenW > 0 ? x * _drawn.w / _screenW : x;
    ly = _screenH > 0 ? y * _drawn.h / _screenH : y;
}

std::string MainMenu::controlAt(int x, int y) const {
    int lx = 0;
    int ly = 0;
    toLayout(x, y, lx, ly);
    const GUIExtent &p = _layout.panel().extent;
    std::string found;
    // The last drawn is on top; only buttons answer the pointer.
    for (const GUIControl &c : _layout.controls()) {
        if (c.type != int32_t(GUIControlType::kButton) || hidden(c.tag))
            continue;
        const int cx = p.left + c.extent.left;
        const int cy = p.top + c.extent.top;
        if (lx >= cx && lx < cx + c.extent.width && ly >= cy && ly < cy + c.extent.height)
            found = c.tag;
    }
    return found;
}

MainMenuChoice MainMenu::event(const Event &ev) {
    switch (ev.type) {
    case EventType::kMouseMove:
        _hovered = controlAt(ev.mouseX, ev.mouseY);
        break;
    case EventType::kMouseDown:
        _hovered = controlAt(ev.mouseX, ev.mouseY);
        _pressed = _hovered;
        break;
    case EventType::kMouseUp: {
        // A button chosen as it's let go over, as it was pressed (guessed).
        const std::string at = controlAt(ev.mouseX, ev.mouseY);
        const bool chosen = !at.empty() && at == _pressed;
        _pressed.clear();
        if (chosen)
            return mainMenuChoiceOf(at);
        break;
    }
    default:
        break;
    }
    return MainMenuChoice::kNone;
}

void MainMenu::draw(gfx::Renderer3D &renderer, Surface &overlay, float seconds, bool withLayout) {
    _model.pose(_animation, seconds);
    // The camera at the hook, looking down its -Z with its Y up, as a
    // camera node is taken (inferred: so the hook looks at the model).
    const gfx::Mat4 hook = _model.nodeMatrix(_hook);
    const gfx::Vec3 eye = gfx::transformPoint(hook, {0, 0, 0});
    const gfx::Vec3 forward = minus(gfx::transformPoint(hook, {0, 0, -1}), eye);
    const gfx::Vec3 up = minus(gfx::transformPoint(hook, {0, 1, 0}), eye);
    const float aspect = _screenH > 0 ? float(_screenW) / float(_screenH) : 1;
    const gfx::Mat4 viewProj = gfx::multiply(gfx::perspective(kFieldOfView * kPi / 180, aspect, 0.1f, 100.0f),
                                             gfx::lookAlong(eye, forward, up));
    renderer.beginFrame(viewProj, eye, {0, 0, 0});
    DrawOptions options;
    options.lit = false;
    options.time = seconds;
    const auto axes = cameraAxes(forward);
    options.cameraRight = axes[0];
    options.cameraUp = axes[1];
    _model.draw(renderer, gfx::identity(), options);
    std::fill(overlay.pixels.begin(), overlay.pixels.end(), uint8_t(0));
    if (!withLayout)
        return;

    std::map<std::string, GUIControlState> state;
    if (!_hovered.empty())
        state[fs::toLower(_hovered)].highlighted = true;
    std::fill(_drawn.pixels.begin(), _drawn.pixels.end(), uint8_t(0));
    // Not the panel's fill, lbl_back01, which is opaque: the 3D view over
    // the whole panel is drawn after it, so hides it (inferred).
    const GUIExtent &p = _layout.panel().extent;
    for (const GUIControl &c : _layout.controls()) {
        if (hidden(c.tag))
            continue;
        const auto it = state.find(fs::toLower(c.tag));
        _painter->drawControl(_drawn, c, p.left, p.top, it == state.end() ? GUIControlState{} : it->second);
    }
    // The 800 x 600 layout stretched over the window (guessed: the four
    // named for a size are all 800 x 600).
    for (int y = 0; y < overlay.h; ++y) {
        const uint8_t *src = _drawn.row(std::min(_drawn.h - 1, y * _drawn.h / std::max(1, overlay.h)));
        uint8_t *row = overlay.row(y);
        for (int x = 0; x < overlay.w; ++x) {
            const uint8_t *s = src + std::min(_drawn.w - 1, x * _drawn.w / std::max(1, overlay.w)) * 4;
            std::copy(s, s + 4, row + x * 4);
        }
    }
}

} // namespace reluva::odyssey
