// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How a title's elements are laid out and drawn, and one picture dissolved into the next
// (docs/engines/ishell/games/crystalkey/systems/drawing.md).

#include "engines/ishell/game/panorama.h"
#include "engines/ishell/game/runtime.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::ishell {

namespace {

// How a picture's own colours are used: its Mode, as QuickDraw numbers them.
constexpr int kTransparentColour = 36;
constexpr int kStraightAlpha = 256;

// The part of the screen an element may draw in, and its shape there.
struct Shape {
    Rect clip;
    const Region *region = nullptr; // null for all of the clip
    int x = 0;                      // where the region's corner is
    int y = 0;

    bool contains(int px, int py) const { return !region || region->contains(px - x, py - y); }
};

template<typename Paint>
void eachPixel(Surface &out, const Shape &shape, const Paint &paint) {
    for (int y = shape.clip.top; y < shape.clip.bottom; y++)
        for (int x = shape.clip.left; x < shape.clip.right; x++)
            if (shape.contains(x, y))
                paint(out.row(y) + size_t(x) * 4, x, y);
}

void put(uint8_t *to, const uint8_t *from) {
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
}

// A colour's part, 0 to 65535 in a document as QuickDraw has them; those of fields are to 255.
uint8_t part(const Object &object, const char *name, int otherwise) {
    const int value = object.number(name, otherwise);
    return uint8_t(value > 255 ? value >> 8 : value);
}

void drawPicture(const Element &e, Surface &out, const Shape &shape) {
    const image::Image &picture = *e.picture;
    const Object &object = *e.object;
    const std::string kind = e.boxKind.empty() ? "DrawDefault" : e.boxKind;
    const int mode = object.number("Mode");
    const uint8_t clear[] = {part(object, "Red", 0), part(object, "Green", 0), part(object, "Blue", 0)};
    int left = 0;
    int top = 0;
    if (kind == "DrawFlipbook") {
        const int columns = std::max(object.number("ColumnCount", 1), 1);
        left = (e.cell - 1) % columns * e.width;
        top = (e.cell - 1) / columns * e.height;
    }
    eachPixel(out, shape, [&](uint8_t *to, int x, int y) {
        int px = x - shape.x + left;
        int py = y - shape.y + top;
        if (kind == "DrawScaled") {
            px = px * picture.w / std::max(e.width, 1);
            py = py * picture.h / std::max(e.height, 1);
        } else if (kind == "DrawTiled") {
            px %= picture.w;
            py %= picture.h;
        }
        if (px < 0 || py < 0 || px >= picture.w || py >= picture.h)
            return;
        const uint8_t *from = picture.pixel(px, py);
        if (mode == kTransparentColour && std::equal(clear, clear + 3, from))
            return;
        if (mode != kStraightAlpha) {
            put(to, from);
            return;
        }
        for (int n = 0; n < 3; n++)
            to[n] = uint8_t((from[n] * from[3] + to[n] * (255 - from[3])) / 255);
    });
}

void drawFrame(const Element &e, const Surface &frame, Surface &out, const Shape &shape) {
    const int width = std::max(e.width, 1);
    const int height = std::max(e.height, 1);
    eachPixel(out, shape, [&](uint8_t *to, int x, int y) {
        const int px = (x - shape.x) * frame.w / width;
        const int py = (y - shape.y) * frame.h / height;
        if (px >= 0 && py >= 0 && px < frame.w && py < frame.h)
            put(to, frame.row(py) + size_t(px) * 4);
    });
}

void drawText(const Element &e, Surface &out, const Shape &shape, bool typing) {
    const Object &object = *e.object;
    if (!object.flag("Transparent", true))
        eachPixel(out, shape, [](uint8_t *to, int, int) { to[0] = to[1] = to[2] = 255; });
    // Reluva's own letters, about as tall and wide as the typeface's.
    const int size = object.number("FontSize", 12);
    font::RasterFont letters;
    letters.capHeight = std::max(size * 3 / 4, font::kCapHeight);
    letters.advance = std::max(size * 6 / 11, font::kAdvance);
    letters.spacing = font::Spacing::kProportional;
    letters.weight = object.flag("Bold") ? font::Weight::kBold : font::Weight::kRegular;
    const Color color{part(object, "FontRed", 0), part(object, "FontGreen", 0), part(object, "FontBlue", 0)};
    const int lineHeight = size * 6 / 5;
    int y = shape.y + 1;
    const auto line = [&](const std::string &text) {
        letters.draw(out, shape.x + 1, y, text, color, shape.clip);
        y += lineHeight;
    };
    std::string text; // the line so far
    std::string word;
    const auto endWord = [&] {
        if (!text.empty() && letters.measure(text + word) > e.width - 2) {
            line(text);
            text.clear();
        }
        text += word;
        word.clear();
    };
    for (const char c : e.text) {
        if (c == '\r' || c == '\n') {
            endWord();
            line(text);
            text.clear();
        } else {
            word += c;
            if (c == ' ')
                endWord();
        }
    }
    endWord();
    line(typing ? text + "|" : text);
}

} // namespace

double Runtime::filterBrightness(const Value &description) {
    // A QuickTime effect's description: the lightness is multiplied by the number in its atom "vmul", in hundredths
    // of its own, 16 bytes past the name.
    const std::string &bytes = description.text;
    const size_t at = bytes.find("vmul");
    if (at == std::string::npos || at + 20 > bytes.size())
        return 1;
    int value = 0;
    for (size_t n = at + 16; n < at + 20; n++)
        value = value << 8 | uint8_t(bytes[n]);
    return std::clamp(value, 0, 1000) / 100.0;
}

void Runtime::dataSize(const Element &element, int &width, int &height) const {
    width = height = 0;
    if (element.picture) {
        width = element.picture->w;
        height = element.picture->h;
    } else if (element.clip) {
        width = element.clip->width();
        height = element.clip->height();
    } else if (element.panorama) {
        width = element.panorama->width();
        height = element.panorama->height();
    } else if (element.kind == ElementKind::kDocument && !element.children.empty()) {
        width = element.children.front()->width;
        height = element.children.front()->height;
    }
}

void Runtime::adjust(Element &element, int parentWidth, int parentHeight) {
    // From the inside out for a document's size, which is its element's.
    if (element.kind == ElementKind::kDocument && !element.children.empty())
        adjust(*element.children.front(), element.width, element.height);
    int width = 0;
    int height = 0;
    dataSize(element, width, height);
    const auto size = [&](const char *property, int data, int layout, int &out) {
        const std::string how = element.object->text(property);
        if (how == "GetDataWidth" || how == "GetDataHeight")
            out = data;
        else if (how == "GetLayoutWidth" || how == "GetLayoutHeight")
            out = layout;
    };
    size("AdjustWidth", width, parentWidth, element.width);
    size("AdjustHeight", height, parentHeight, element.height);
    const auto place = [](const std::string &how, int room, int &out) {
        if (how == "AlignToLeft" || how == "AlignToTop")
            out = 0;
        else if (how == "AlignToCenter" || how == "AlignToMiddle")
            out = room / 2;
        else if (how == "AlignToRight" || how == "AlignToBottom")
            out = room;
    };
    place(element.adjustX, parentWidth - element.width, element.x);
    place(element.adjustY, parentHeight - element.height, element.y);
    for (const ElementPtr &child : element.children)
        adjust(*child, element.width, element.height);
}

void Runtime::drawElement(Element &element, Surface &out, int originX, int originY, Rect clip) {
    if (!element.shown || (element.status != ElementStatus::kOffscreen && element.status != ElementStatus::kOnscreen))
        return;
    const int left = originX + element.x;
    const int top = originY + element.y;
    Shape shape{{left, top, left + element.width, top + element.height},
                element.hasRegion ? &element.region : nullptr,
                left,
                top};
    shape.clip.clip(clip);
    if (!shape.clip.isEmpty()) {
        switch (element.kind) {
        case ElementKind::kBox:
            if (element.boxKind == "DrawOpaque") {
                const uint8_t fill[] = {part(*element.object, "Red", 0), part(*element.object, "Green", 0),
                                        part(*element.object, "Blue", 0)};
                eachPixel(out, shape, [&](uint8_t *to, int, int) { put(to, fill); });
            } else if (element.boxKind == "DrawFilter") {
                eachPixel(out, shape, [&](uint8_t *to, int, int) {
                    for (int n = 0; n < 3; n++)
                        to[n] = uint8_t(std::min(to[n] * element.brightness, 255.0));
                });
            }
            break;
        case ElementKind::kImage:
            if (element.picture)
                drawPicture(element, out, shape);
            break;
        case ElementKind::kMovie:
            if (element.clip) {
                element.shownFrame = element.clip->frameAt(element.clock.at(now()));
                if (const Surface *frame = element.clip->picture(element.shownFrame))
                    drawFrame(element, *frame, out, shape);
            }
            break;
        case ElementKind::kField:
            drawText(element, out, shape,
                     element.object->flag("Editable", true) && _keyElement.lock().get() == &element);
            break;
        case ElementKind::kPanorama:
            if (element.panorama)
                if (const Surface *view = element.panorama->picture())
                    drawFrame(element, *view, out, shape);
            break;
        default:
            break;
        }
    }
    if (element.clipping)
        clip = shape.clip;
    if (!clip.isEmpty())
        for (const ElementPtr &child : element.children)
            drawElement(*child, out, left, top, clip);
}

void Runtime::draw(Surface &out) {
    out.create(kWidth, kHeight, PixelFormat::kRGBA32);
    for (size_t n = 3; n < out.pixels.size(); n += 4)
        out.pixels[n] = 255;
    if (_root)
        drawElement(*_root, out, 0, 0, {0, 0, kWidth, kHeight});
}

void Runtime::showScreen() {
    if (!_dirty && _effect < 0)
        return;
    if (_effect >= 0) {
        const Surface from = _screen;
        Surface to;
        draw(to);
        dissolve(from, to);
        _effect = -1;
        _screen = std::move(to);
    } else {
        draw(_screen);
    }
    _dirty = false;
    _host.present(_screen);
}

constexpr int kEffectStepMs = 8;

void Runtime::dissolve(const Surface &from, const Surface &to) {
    if (from.pixels == to.pixels)
        return;
    const double start = _host.now();
    while (!_host.leaving()) {
        const double part = _effect > 0 ? (_host.now() - start) / _effect : 1;
        if (part >= 1)
            break;
        const int weight = int(part * 256);
        for (size_t n = 0; n < to.pixels.size(); n++)
            _screen.pixels[n] = uint8_t((from.pixels[n] * (256 - weight) + to.pixels[n] * weight) >> 8);
        _host.present(_screen);
        _host.wait(kEffectStepMs);
    }
}

} // namespace reluva::ishell
