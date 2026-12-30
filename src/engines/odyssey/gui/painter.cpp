// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/gui/painter.h"

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/tpc.h"

#include "common/fs.h"
#include "common/maths.h"

#include <algorithm>
#include <cmath>

namespace reluva::odyssey {

namespace {

const uint16_t kTPCType = resourceTypeOf("tpc");
const uint16_t kTGAType = resourceTypeOf("tga");
const uint16_t kTXIType = resourceTypeOf("txi");

uint8_t toByte(float v) {
    return uint8_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

// The picture's colour at (u, v), fractions with v down from the top, from
// its four nearest pixels; each channel 0 to 1.
std::array<float, 4> sample(const image::Image &img, float u, float v) {
    const float fx = std::clamp(u * float(img.w) - 0.5f, 0.0f, float(img.w - 1));
    const float fy = std::clamp(v * float(img.h) - 0.5f, 0.0f, float(img.h - 1));
    const int x0 = int(fx);
    const int y0 = int(fy);
    const int x1 = std::min(x0 + 1, img.w - 1);
    const int y1 = std::min(y0 + 1, img.h - 1);
    const float ax = fx - float(x0);
    const float ay = fy - float(y0);
    std::array<float, 4> out{};
    const uint8_t *p00 = img.pixel(x0, y0);
    const uint8_t *p10 = img.pixel(x1, y0);
    const uint8_t *p01 = img.pixel(x0, y1);
    const uint8_t *p11 = img.pixel(x1, y1);
    for (size_t c = 0; c < 4; ++c) {
        const float top = float(p00[c]) + (float(p10[c]) - float(p00[c])) * ax;
        const float bottom = float(p01[c]) + (float(p11[c]) - float(p01[c])) * ax;
        out[c] = (top + (bottom - top) * ay) / 255.0f;
    }
    return out;
}

// The lines `s` makes in a box `width` wide: broken at line feeds, and at
// the last space before a word would cross the edge (guessed).
// fnt_d16x16's TXI gives its glyphs in a 32-column grid, 10 pixels high,
// where its picture holds them 16 to a row at twice the size, so read by
// the TXI it draws fragments. How the program draws it isn't traced; its
// text is drawn in the controls' default font, dialogfont16x16 (0x416d9e),
// until it is (guessed).
std::string_view fontFor(std::string_view font) {
    return fs::toLower(font) == "fnt_d16x16" ? std::string_view("dialogfont16x16") : font;
}

std::vector<std::string> wrap(GUIPainter &painter, std::string_view font, std::string_view s, int width) {
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    while (i <= s.size()) {
        if (i == s.size() || s[i] == '\n') {
            lines.push_back(line);
            line.clear();
            ++i;
            continue;
        }
        size_t end = s.find_first_of(" \n", i);
        if (end == std::string_view::npos)
            end = s.size();
        const std::string word(s.substr(i, end - i));
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && painter.textWidth(font, longer) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = longer;
        }
        i = end;
        if (i < s.size() && s[i] == ' ')
            ++i;
    }
    while (lines.size() > 1 && lines.back().empty())
        lines.pop_back();
    return lines;
}

// Mixes a sampled colour into a pixel of the target.
void blend(uint8_t *o, const std::array<float, 4> &c, const GUIPicture &p, const std::array<float, 3> &tint,
           float alpha) {
    const float share = c[3] * alpha;
    // The target's alpha isn't premultiplied, as an overlay's
    // isn't: the colours are mixed as their shares weigh them, so
    // what's drawn over see-through pixels keeps its colour.
    const float da = float(o[3]) / 255.0f;
    std::array<float, 3> mixed{};
    float top = 0;
    for (size_t k = 0; k < 3; ++k) {
        const float src = c[k] * tint[k];
        const float dst = float(o[k]) / 255.0f * da;
        mixed[k] = p.additive ? std::min(1.0f, dst + src * share) : src * share + dst * (1 - share);
        top = std::max(top, mixed[k]);
    }
    // An additive picture's light is as opaque as it's bright
    // (guessed), so that over black it adds as it would.
    const float outA = p.additive ? std::max(da, top) : share + da * (1 - share);
    for (size_t k = 0; k < 3; ++k)
        o[k] = toByte(outA > 0 ? mixed[k] / outA : 0);
    o[3] = toByte(outA);
}

} // namespace

GUIExtent placePanel(const GUIExtent &panel, GUIPlacement placement, int screenW, int screenH) {
    GUIExtent out = panel;
    // Halved towards zero, as the program's sar after cdq does.
    switch (placement) {
    case GUIPlacement::kCentredBox:
        out.left += (screenW - panel.width) / 2;
        out.top += (screenH - panel.height) / 2;
        break;
    case GUIPlacement::kCentred640:
        out.left += (screenW - 640) / 2;
        out.top += (screenH - 480) / 2;
        break;
    case GUIPlacement::kAsGiven:
        break;
    }
    return out;
}

std::string mainMenuLayout(int screenW) {
    switch (screenW) {
    case 800:
        return "mainmenu8x6";
    case 1024:
        return "mainmenu10x7";
    case 1280:
        return "mainmenu12x9";
    case 1600:
        return "mainmenu16x12";
    default:
        return "mainmenu";
    }
}

const GUIPicture &GUIPictures::get(std::string_view name) {
    const std::string key = fs::toLower(std::string(name));
    if (auto it = _pictures.find(key); it != _pictures.end())
        return it->second;
    GUIPicture &p = _pictures[key];
    if (key.empty())
        return p;
    std::vector<uint8_t> bytes;
    TPC tpc;
    TXI txi;
    if (!_resources.read(key, kTPCType, bytes) && !tpc.load(std::move(bytes)) && !tpc.decode(0, 0, p.image)) {
        p.read = true;
        txi = tpc.txi();
    } else if (!_resources.read(key, kTGAType, bytes) && !image::decode(bytes, p.image)) {
        p.read = true;
        if (!_resources.read(key, kTXIType, bytes))
            txi = TXI(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
    }
    if (!p.read)
        return p;
    p.additive = txi.value("blending") == "additive";
    p.glyphs = txi.glyphs();
    // fontheight and spacingR are in hundreds of pixels (txi.md).
    p.fontHeight = txi.number("fontheight") * 100.0f;
    p.spacingR = txi.number("spacingR") * 100.0f;
    return p;
}

void drawPicture(Surface &target, const GUIPicture &p, float u0, float v0, float u1, float v1, int x, int y, int w,
                 int h, const std::array<float, 3> &tint, float alpha, int turns) {
    if (!p.read || w <= 0 || h <= 0 || p.image.w <= 0 || p.image.h <= 0)
        return;
    const int left = std::max(x, 0);
    const int top = std::max(y, 0);
    const int right = std::min(x + w, target.w);
    const int bottom = std::min(y + h, target.h);
    for (int ty = top; ty < bottom; ++ty) {
        uint8_t *row = target.row(ty);
        const float fy = (float(ty - y) + 0.5f) / float(h);
        for (int tx = left; tx < right; ++tx) {
            const float fx = (float(tx - x) + 0.5f) / float(w);
            float a = fx;
            float b = fy;
            switch (turns & 3) {
            case 1:
                a = fy;
                b = 1 - fx;
                break;
            case 2:
                a = 1 - fx;
                b = 1 - fy;
                break;
            case 3:
                a = 1 - fy;
                b = fx;
                break;
            default:
                break;
            }
            const std::array<float, 4> c = sample(p.image, u0 + (u1 - u0) * a, v0 + (v1 - v0) * b);
            blend(row + tx * 4, c, p, tint, alpha);
        }
    }
}

void drawPictureTurned(Surface &target, const GUIPicture &p, int x, int y, int w, int h,
                       const std::array<float, 3> &tint, float alpha, float radians) {
    if (!p.read || w <= 0 || h <= 0 || p.image.w <= 0 || p.image.h <= 0)
        return;
    const float c = maths::cos(radians);
    const float s = maths::sin(radians);
    const float cx = float(x) + float(w) / 2;
    const float cy = float(y) + float(h) / 2;
    // The box turned covers at most its diagonal's square.
    const int reach = int(std::sqrt(float(w * w + h * h)) / 2) + 1;
    for (int ty = std::max(int(cy) - reach, 0); ty < std::min(int(cy) + reach, target.h); ++ty) {
        uint8_t *row = target.row(ty);
        for (int tx = std::max(int(cx) - reach, 0); tx < std::min(int(cx) + reach, target.w); ++tx) {
            // Turned back by the angle into the picture's own box.
            const float dx = float(tx) + 0.5f - cx;
            const float dy = float(ty) + 0.5f - cy;
            const float a = (dx * c + dy * s) / float(w) + 0.5f;
            const float b = (-dx * s + dy * c) / float(h) + 0.5f;
            if (a < 0 || a >= 1 || b < 0 || b >= 1)
                continue;
            blend(row + tx * 4, sample(p.image, a, b), p, tint, alpha);
        }
    }
}

std::string GUIPainter::textOf(const GUIText &t) const {
    if (!t.text.empty())
        return t.text;
    if (_talk && t.strref < _talk->size())
        return std::string(_talk->entry(t.strref).text);
    return {};
}

int GUIPainter::textWidth(std::string_view font, std::string_view s) {
    const GUIPicture &f = _pictures.get(fontFor(font));
    float width = 0;
    for (const char ch : s) {
        const size_t code = uint8_t(ch);
        if (code < f.glyphs.size())
            width += (f.glyphs[code].right - f.glyphs[code].left) * float(f.image.w) + f.spacingR;
    }
    return int(width + 0.5f);
}

void GUIPainter::drawText(Surface &target, std::string_view font, std::string_view s, const GUIExtent &box,
                          int32_t alignment, const std::array<float, 3> &color, float alpha, bool clip, int firstLine) {
    font = fontFor(font);
    const GUIPicture &f = _pictures.get(font);
    if (!f.read || f.glyphs.empty() || s.empty())
        return;
    const int lineHeight = std::max(1, int(f.fontHeight + 0.5f));
    std::vector<std::string> lines = wrap(*this, font, s, box.width);
    lines.erase(lines.begin(), lines.begin() + std::clamp(firstLine, 0, int(lines.size())));
    const int height = lineHeight * int(lines.size());
    int y = box.top;
    if (alignment & 16)
        y = box.top + (box.height - height) / 2;
    else if (alignment & 32)
        y = box.top + box.height - height;
    for (const std::string &line : lines) {
        if (clip && y + lineHeight > box.top + box.height)
            break;
        const int width = textWidth(font, line);
        float x = float(box.left);
        if (alignment & 2)
            x = float(box.left + (box.width - width) / 2);
        else if (alignment & 4)
            x = float(box.left + box.width - width);
        for (const char ch : line) {
            const size_t code = uint8_t(ch);
            if (code >= f.glyphs.size())
                continue;
            const TXI::Glyph &g = f.glyphs[code];
            const float w = (g.right - g.left) * float(f.image.w);
            const float h = (g.top - g.bottom) * float(f.image.h);
            // The boxes' y is 1 at the texture's top (txi.md).
            drawPicture(target, f, g.left, 1 - g.top, g.right, 1 - g.bottom, int(x), y, int(w + 0.5f), int(h + 0.5f),
                        color, alpha);
            x += w + f.spacingR;
        }
        y += lineHeight;
    }
}

void GUIPainter::drawScrollBar(Surface &target, const GUIControl &bar, int x, int y, int first, int shown, int total) {
    const GUIExtent box{x + bar.extent.left, y + bar.extent.top, bar.extent.width, bar.extent.height};
    const bool upright = box.height > box.width;
    const float alpha = bar.alpha.value_or(1.0f);
    // The arrow is DIR's picture at its size, at most half the bar long,
    // centred across it or as wide; the border fills the track between
    // the arrows (0x419050).
    const GUIPicture *arrow = bar.dir ? &_pictures.get(bar.dir->image) : nullptr;
    GUIExtent a{box.left, box.top, arrow && arrow->read ? arrow->image.w : 0,
                arrow && arrow->read ? arrow->image.h : 0};
    GUIExtent track = box;
    if (upright) {
        a.height = std::min(a.height, box.height / 2);
        if (a.width < box.width)
            a.left = box.left + (box.width - a.width) / 2;
        else
            a.width = box.width;
        track.top += a.height;
        track.height -= 2 * a.height;
    } else {
        a.width = std::min(a.width, box.width / 2);
        if (a.height < box.height)
            a.top = box.top + (box.height - a.height) / 2;
        else
            a.height = box.height;
        track.left += a.width;
        track.width -= 2 * a.width;
    }
    // DRAWMODE 1 draws only the arrows that can be used; 0 the border, the
    // thumb and both arrows (0x4192c0, 0x417ce0, 0x417d00).
    const bool all = (bar.drawMode & 1) == 0;
    const bool up = all || (shown < total && first >= 1);
    const bool down = all || (shown < total && first + shown < total);
    if (all && bar.border) {
        drawBorder(target, *bar.border, track, alpha);
        // The thumb within the border's edges (guessed: 0x414f50 isn't
        // traced), as long as the share shown and at least 4, placed by
        // the first row shown (0x4191b3).
        const int d = bar.border->edge.empty() && bar.border->corner.empty() ? 0 : bar.border->dimension;
        GUIExtent thumb{track.left + d, track.top + d, track.width - 2 * d, track.height - 2 * d};
        if (total > 1) {
            if (upright) {
                const int length = std::max(4, shown * thumb.height / std::max(1, shown + total));
                thumb.top += (thumb.height - length) * first / (total - 1);
                thumb.height = length;
            } else {
                const int length = std::max(4, shown * thumb.width / std::max(1, shown + total));
                thumb.left += (thumb.width - length) * first / (total - 1);
                thumb.width = length;
            }
        }
        if (bar.thumb)
            drawPicture(target, _pictures.get(bar.thumb->image), 0, 0, 1, 1, thumb.left, thumb.top, thumb.width,
                        thumb.height, {1, 1, 1}, alpha, 0);
    }
    if (!arrow || !arrow->read)
        return;
    // The second arrow at the far end, flipped (0x419375).
    if (up)
        drawPicture(target, *arrow, 0, 0, 1, 1, a.left, a.top, a.width, a.height, {1, 1, 1}, alpha, 0);
    if (down && upright)
        drawPicture(target, *arrow, 0, 1, 1, 0, a.left, box.top + box.height - a.height, a.width, a.height, {1, 1, 1},
                    alpha, 0);
    else if (down)
        drawPicture(target, *arrow, 1, 0, 0, 1, box.left + box.width - a.width, a.top, a.width, a.height, {1, 1, 1},
                    alpha, 0);
}

int GUIPainter::scrollBarArrowAt(const GUIControl &bar, int x, int y, int px, int py) {
    const GUIExtent box{x + bar.extent.left, y + bar.extent.top, bar.extent.width, bar.extent.height};
    if (!bar.dir || px < box.left || px >= box.left + box.width || py < box.top || py >= box.top + box.height)
        return 0;
    const GUIPicture &arrow = _pictures.get(bar.dir->image);
    if (!arrow.read)
        return 0;
    if (box.height > box.width) {
        const int h = std::min(arrow.image.h, box.height / 2);
        return py < box.top + h ? -1 : py >= box.top + box.height - h ? 1 : 0;
    }
    const int w = std::min(arrow.image.w, box.width / 2);
    return px < box.left + w ? -1 : px >= box.left + box.width - w ? 1 : 0;
}

int GUIPainter::lineCount(std::string_view font, std::string_view s, int width) {
    return int(wrap(*this, fontFor(font), s, width).size());
}

int GUIPainter::lineHeight(std::string_view font) {
    const GUIPicture &f = _pictures.get(fontFor(font));
    return f.read && !f.glyphs.empty() ? std::max(1, int(f.fontHeight + 0.5f)) : 0;
}

void GUIPainter::drawBorder(Surface &target, const GUIBorder &b, const GUIExtent &box, float alpha) {
    // The fill stretched over the box within the edges, the edges along
    // its sides turned to face out, the corners in theirs (guessed). With
    // no edge or corner named the fill takes the whole box, whatever the
    // dimension (inferred: the Gameplay screen's left arrow, 24 wide, has
    // 32, and would show nothing).
    const int d = b.edge.empty() && b.corner.empty() ? 0 : b.dimension;
    const GUIPicture &fill = _pictures.get(b.fill);
    drawPicture(target, fill, 0, 0, 1, 1, box.left + d, box.top + d, box.width - 2 * d, box.height - 2 * d, b.color,
                alpha);
    if (d <= 0)
        return;
    const GUIPicture &edge = _pictures.get(b.edge);
    const GUIPicture &corner = _pictures.get(b.corner);
    const int l = box.left;
    const int t = box.top;
    const int r = box.left + box.width - d;
    const int btm = box.top + box.height - d;
    drawPicture(target, edge, 0, 0, 1, 1, l + d, t, box.width - 2 * d, d, b.color, alpha, 0);
    drawPicture(target, edge, 0, 0, 1, 1, r, t + d, d, box.height - 2 * d, b.color, alpha, 1);
    drawPicture(target, edge, 0, 0, 1, 1, l + d, btm, box.width - 2 * d, d, b.color, alpha, 2);
    drawPicture(target, edge, 0, 0, 1, 1, l, t + d, d, box.height - 2 * d, b.color, alpha, 3);
    drawPicture(target, corner, 0, 0, 1, 1, l, t, d, d, b.color, alpha, 0);
    drawPicture(target, corner, 0, 0, 1, 1, r, t, d, d, b.color, alpha, 1);
    drawPicture(target, corner, 0, 0, 1, 1, r, btm, d, d, b.color, alpha, 2);
    drawPicture(target, corner, 0, 0, 1, 1, l, btm, d, d, b.color, alpha, 3);
}

void GUIPainter::drawControl(Surface &target, const GUIControl &c, int x, int y, const GUIControlState &state) {
    if (state.hidden)
        return;
    const GUIExtent box{x + c.extent.left, y + c.extent.top, c.extent.width, c.extent.height};
    const float alpha = c.alpha.value_or(1.0f);
    const GUIBorder *border = c.border ? &*c.border : nullptr;
    if (state.selected && state.highlighted && c.highlightSelected)
        border = &*c.highlightSelected;
    else if (state.selected && c.selected)
        border = &*c.selected;
    else if (state.highlighted && c.highlight)
        border = &*c.highlight;
    if (border) {
        // A switch's box a square of its height at its left, its text over
        // the rest (guessed: its fill, i_checkbox01, is 32 x 32).
        GUIExtent drawn = box;
        if (GUIControlType(c.type) == GUIControlType::kToggle)
            drawn.width = std::min(box.width, box.height);
        if (state.picture.empty()) {
            drawBorder(target, *border, drawn, alpha);
        } else {
            GUIBorder b = *border;
            b.fill = state.picture;
            b.color = {1, 1, 1};
            drawBorder(target, b, drawn, alpha);
        }
    } else if (!state.picture.empty()) {
        drawPicture(target, _pictures.get(state.picture), 0, 0, 1, 1, box.left, box.top, box.width, box.height,
                    {1, 1, 1}, alpha, 0);
    }
    if (c.progress && c.maxValue > 0) {
        // The bar's filled share, from the left or else the right (guessed).
        GUIExtent bar = box;
        bar.width = box.width * std::clamp(state.value >= 0 ? state.value : c.curValue, 0, c.maxValue) / c.maxValue;
        if (!c.startFromLeft)
            bar.left = box.left + box.width - bar.width;
        drawBorder(target, *c.progress, bar, alpha);
    }
    if (GUIControlType(c.type) == GUIControlType::kSlider && c.thumb && c.maxValue > 0) {
        // The thumb at its own size, its middle at the value's share of the
        // slider's width, centred on its height (guessed).
        const GUIPicture &thumb = _pictures.get(c.thumb->image);
        const int value = std::clamp(state.value >= 0 ? state.value : c.curValue, 0, c.maxValue);
        const int w = thumb.image.w;
        const int h = thumb.image.h;
        drawPicture(target, thumb, 0, 0, 1, 1, box.left + box.width * value / c.maxValue - w / 2,
                    box.top + (box.height - h) / 2, w, h, {1, 1, 1}, alpha, 0);
    }
    if (c.text) {
        const std::string s = state.text.empty() ? textOf(*c.text) : state.text;
        std::array<float, 3> color = c.text->color.value_or(std::array<float, 3>{1, 1, 1});
        // Under the pointer, the text halfway to white (guessed: the main
        // menu's buttons' highlights draw nothing of their own).
        if (state.highlighted && c.highlight)
            for (float &k : color)
                k = (k + 1) / 2;
        GUIExtent within = box;
        if (GUIControlType(c.type) == GUIControlType::kToggle && c.border) {
            const int side = std::min(box.width, box.height);
            within.left += side;
            within.width -= side;
        }
        drawText(target, c.text->font, s, within, c.text->alignment, color, alpha);
    }
}

void GUIPainter::draw(Surface &target, const GUILayout &layout, GUIPlacement placement,
                      const std::map<std::string, GUIControlState> &state) {
    static const GUIControlState kNone;
    auto stateOf = [&](const GUIControl &c) -> const GUIControlState & {
        const auto it = state.find(fs::toLower(c.tag));
        return it == state.end() ? kNone : it->second;
    };
    GUIControl panel = layout.panel();
    panel.extent = placePanel(panel.extent, placement, target.w, target.h);
    drawControl(target, panel, 0, 0, stateOf(panel));
    // The controls' extents count from the panel's top left (gui.md).
    for (const GUIControl &c : layout.controls())
        drawControl(target, c, panel.extent.left, panel.extent.top, stateOf(c));
}

} // namespace reluva::odyssey
