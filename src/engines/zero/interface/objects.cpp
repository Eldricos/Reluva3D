// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/interface/objects.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::zero {

namespace {

constexpr int kMostLines = 80;
constexpr int kTabSpaces = 8;
constexpr float kRadians = 0.0174533f;
// The view's size at a distance of 1 (0x6047f0).
constexpr float kViewWidth = 0.6667f;
constexpr float kViewHeight = 0.5f;
constexpr float kNear = 1;
constexpr float kFar = 10000;
// How long each phase takes, in seconds (0x6dc120); the first is the text's own.
constexpr float kPhaseSeconds[] = {0, 0.1f, 0.05f, 0.05f, 0.15f, 0.15f};

int scaled(int value, float by) {
    return int(float(value) * by + 0.5f);
}

gfx::Mat4 turned(size_t from, size_t to, float degrees) {
    const float c = maths::cos(degrees * kRadians);
    const float s = maths::sin(degrees * kRadians);
    gfx::Mat4 m = gfx::identity();
    m[from * 4 + from] = c;
    m[from * 4 + to] = s;
    m[to * 4 + from] = -s;
    m[to * 4 + to] = c;
    return m;
}

// Puts a text's characters into lines (0x615b50).
class LineBreaker {
public:
    explicit LineBreaker(const InterfaceText &text)
        : _text(text),
          _words(text.breaks == InterfaceText::Break::kWord || text.breaks == InterfaceText::Break::kWordReformat) {
        const int height = text.lineHeight() + text.leading;
        if (text.boxHeight > 0)
            _most = height > 0 ? size_t(std::max(1, text.boxHeight / height)) : 1;
    }

    std::vector<InterfaceText::Line> run() {
        const std::u16string &all = _text.text;
        bool spaceBefore = false;
        for (size_t i = 0; i < all.size() && !_full; ++i) {
            const char16_t c = all[i];
            const Glyph *glyph = _text.font->find(c);
            const bool space = c == u'\n' || c == u'\t' || c == u' ';
            if (space && spaceBefore && _text.passesEdge() && c != u'\n')
                continue;
            int width = 0;
            if (c == u'\t')
                width = _text.tabWidth() - _width % _text.tabWidth();
            else if (glyph && c != u'\n')
                width = _text.advance(*glyph);
            if (space && !spaceBefore) {
                _wordEnd = i;
                _widthAtEnd = _width;
            } else if (!space && spaceBefore) {
                _wordStart = i;
                _widthAtStart = _width;
            }
            spaceBefore = space;
            if (c == u'\n') {
                finish(i, _width);
                begin(i + 1, 0);
                continue;
            }
            if (!space && _words && _text.boxWidth > 0 && _width + width > _text.boxWidth && i > _start) {
                if (_wordEnd > _start && _wordStart > _wordEnd) {
                    finish(_wordEnd, _widthAtEnd);
                    begin(_wordStart, _width - _widthAtStart);
                } else {
                    finish(i, _width);
                    begin(i, 0);
                }
            }
            _width += width;
        }
        if (!_full && _start < all.size())
            finish(all.size(), _width);
        return std::move(_lines);
    }

private:
    void finish(size_t end, int width) {
        _lines.push_back({_text.text.substr(_start, end - _start), width});
        if (_lines.size() < _most)
            return;
        // At the bottom, the last lines stay.
        if (_text.down != InterfaceText::Down::kBottom)
            _full = true;
        else if (_lines.size() > _most)
            _lines.erase(_lines.begin());
    }

    void begin(size_t start, int width) {
        _start = start;
        _width = width;
        _wordEnd = _wordStart = start;
        _widthAtEnd = _widthAtStart = 0;
    }

    const InterfaceText &_text;
    const bool _words;
    size_t _most = kMostLines;
    std::vector<InterfaceText::Line> _lines;
    bool _full = false;
    size_t _start = 0;
    size_t _wordEnd = 0;
    size_t _wordStart = 0;
    int _width = 0;
    int _widthAtEnd = 0;
    int _widthAtStart = 0;
};

} // namespace

InterfaceColor multiply(const InterfaceColor &a, const InterfaceColor &b) {
    InterfaceColor out{};
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = uint8_t(float(a[i]) * float(b[i]) / 255 + 0.5f);
    return out;
}

InterfaceObject &InterfaceObject::add(std::unique_ptr<InterfaceObject> child) {
    // After those of the same order: in front of them.
    auto at = children.end();
    while (at != children.begin() && (*std::prev(at))->order < child->order)
        --at;
    child->parent = this;
    return **children.insert(at, std::move(child));
}

void InterfaceObject::setOrder(uint8_t value) {
    order = value;
    if (!parent)
        return;
    const auto at = std::find_if(parent->children.begin(), parent->children.end(),
                                 [&](const std::unique_ptr<InterfaceObject> &c) { return c.get() == this; });
    if (at == parent->children.end())
        return;
    std::unique_ptr<InterfaceObject> self = std::move(*at);
    parent->children.erase(at);
    parent->add(std::move(self));
}

InterfaceObject *InterfaceObject::find(const std::string &wanted) const {
    const auto it = std::find_if(children.begin(), children.end(),
                                 [&](const std::unique_ptr<InterfaceObject> &c) { return c->name == wanted; });
    return it == children.end() ? nullptr : it->get();
}

void InterfaceObject::setPosition(float x, float y) {
    matrix[12] = x;
    matrix[13] = y;
}

void InterfaceObject::setPosition(float x, float y, float z) {
    setPosition(x, y);
    matrix[14] = z;
}

void InterfaceObject::rotate(float x, float y, float z) {
    // Around y first, then x, then z (0x41f6e0).
    matrix = gfx::multiply(matrix, gfx::multiply(turned(0, 1, z), gfx::multiply(turned(1, 2, x), turned(2, 0, y))));
}

int InterfaceText::advance(const Glyph &glyph) const {
    return scaled(glyph.advance, scaleX) + spacing;
}

int InterfaceText::lineHeight() const {
    return font ? scaled(font->lineHeight, scaleY) : 0;
}

int InterfaceText::tabWidth() const {
    const Glyph *space = font ? font->find(u' ') : nullptr;
    return std::max(1, (space ? advance(*space) : spacing) * kTabSpaces);
}

std::vector<InterfaceText::Line> InterfaceText::lines() const {
    return font && !text.empty() ? LineBreaker(*this).run() : std::vector<Line>();
}

int InterfaceText::extent() const {
    int width = 0;
    if (font)
        for (const char16_t c : text) {
            if (c == u'\t')
                width += tabWidth() - width % tabWidth();
            else if (const Glyph *glyph = font->find(c))
                width += advance(*glyph);
        }
    return width;
}

int InterfaceText::lineLeft(const Line &line) const {
    if (across == Across::kLeft)
        return 0;
    const int left = boxWidth - line.width;
    return across == Across::kRight ? left : left >> 1;
}

int InterfaceText::firstTop(size_t lines) const {
    if (down == Down::kTop)
        return 0;
    const int left = boxHeight - int(lines) * (lineHeight() + leading);
    return down == Down::kBottom ? left : left >> 1;
}

InterfaceRect InterfaceText::displayRect() const {
    const std::vector<Line> laid = lines();
    int width = extent();
    if (laid.size() > 1)
        width = std::max_element(laid.begin(), laid.end(), [](const Line &a, const Line &b) {
                    return a.width < b.width;
                })->width;
    // Without the leading, unlike where the lines are drawn (0x615930).
    const int height = int(laid.size()) * lineHeight();
    InterfaceRect out;
    if (across != Across::kLeft)
        out.left = float(boxWidth - width) * (across == Across::kRight ? 1.0f : 0.5f);
    if (down != Down::kTop)
        out.top = float(boxHeight - height) * (down == Down::kBottom ? 1.0f : 0.5f);
    out.right = out.left + float(width);
    out.bottom = out.top + float(height);
    return out;
}

void InterfaceFlashyText::start() {
    phase = Phase::kWaiting;
    time = 0;
}

void InterfaceFlashyText::update(float seconds) {
    if (phase == Phase::kDone)
        return;
    time += seconds;
    while (phase != Phase::kDone) {
        const float length = phase == Phase::kWaiting ? startDelay : kPhaseSeconds[size_t(phase)];
        if (time < length)
            return;
        time -= length;
        phase = Phase(uint8_t(phase) + 1);
    }
}

float InterfaceFlashyText::progress() const {
    const float length = phase == Phase::kDone ? 0 : kPhaseSeconds[size_t(phase)];
    return length > 0 ? time / length : 1;
}

float interfaceDistance(float width) {
    return width / kViewWidth;
}

gfx::Mat4 interfaceView(float width, float height) {
    const float distance = interfaceDistance(width);
    gfx::Mat4 view = gfx::identity();
    view[5] = -1;
    view[12] = -width / 2;
    view[13] = height / 2;
    view[14] = -distance;
    gfx::Mat4 lens{};
    lens[0] = 2 / kViewWidth;
    lens[5] = 2 / (height / distance);
    lens[10] = kFar / (kNear - kFar);
    lens[11] = -1;
    lens[14] = kNear * kFar / (kNear - kFar);
    static_assert(kViewHeight / kViewWidth > 0.7499f && kViewHeight / kViewWidth < 0.7501f, "a screen of 4:3");
    return gfx::multiply(lens, view);
}

gfx::Mat4 placeOf(const InterfaceObject &object, float width, float height) {
    gfx::Mat4 place = object.matrix;
    if (const auto *anchor = dynamic_cast<const InterfaceAnchor *>(&object)) {
        place[12] += anchor->screenX * width;
        place[13] += anchor->screenY * height;
    }
    return object.parent ? gfx::multiply(placeOf(*object.parent, width, height), place) : place;
}

std::optional<std::array<float, 2>> onPlane(const InterfaceObject &object, float x, float y, float width,
                                            float height) {
    const gfx::Mat4 m = gfx::multiply(interfaceView(width, height), placeOf(object, width, height));
    // Of a place (u, v, 0) on the plane, the view gives (a u + b v + c) / w for
    // each of x and y: two equations for u and v.
    const float sx = x / width * 2 - 1;
    const float sy = 1 - y / height * 2;
    const float a0 = m[0] - sx * m[3];
    const float b0 = m[4] - sx * m[7];
    const float c0 = m[12] - sx * m[15];
    const float a1 = m[1] - sy * m[3];
    const float b1 = m[5] - sy * m[7];
    const float c1 = m[13] - sy * m[15];
    const float area = a0 * b1 - a1 * b0;
    constexpr float kEdgeOn = 1e-12f;
    if (std::abs(area) < kEdgeOn)
        return std::nullopt;
    return std::array<float, 2>{(b0 * c1 - b1 * c0) / area, (a1 * c0 - a0 * c1) / area};
}

} // namespace reluva::zero
