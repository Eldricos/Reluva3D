// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/menu.h"

#include <algorithm>

namespace reluva::strata {

void MenuStack::push(Menu m) {
    // The boxes drawn were the menu below's: a click before the next draw mustn't land on them.
    _hits.clear();
    m.selected = std::clamp(m.selected, 0, std::max(0, int(m.items.size()) - 1));
    if (!m.items.empty() && !m.items[size_t(m.selected)].enabled) {
        _menus.push_back(std::move(m));
        move(1);
        return;
    }
    _menus.push_back(std::move(m));
}

void MenuStack::pop() {
    if (!_menus.empty())
        _menus.pop_back();
    _hits.clear();
}

bool MenuStack::move(int delta) {
    if (_menus.empty())
        return false;
    Menu &m = top();
    const int n = int(m.items.size());
    for (int step = 1; step <= n; ++step) {
        const int i = ((m.selected + delta * step) % n + n) % n;
        if (m.items[size_t(i)].enabled) {
            m.selected = i;
            return true;
        }
    }
    return false;
}

bool MenuStack::adjust(int delta) {
    if (_menus.empty() || top().items.empty())
        return false;
    // A copy, so the menu can change under it.
    const auto fn = top().items[size_t(top().selected)].adjust;
    if (!fn)
        return false;
    fn(delta);
    return true;
}

bool MenuStack::choose() {
    if (_menus.empty() || top().items.empty())
        return false;
    const MenuItem &item = top().items[size_t(top().selected)];
    if (!item.enabled)
        return false;
    if (item.choose) {
        const auto fn = item.choose;
        fn();
        return true;
    }
    if (item.adjust) {
        const auto fn = item.adjust;
        fn(1);
        return true;
    }
    return false;
}

bool MenuStack::back() {
    if (_menus.empty() || !top().closable)
        return false;
    pop();
    return true;
}

bool MenuStack::hover(int x, int y) {
    if (_menus.empty())
        return false;
    for (const Hit &h : _hits)
        if (x >= h.x && y >= h.y && x < h.x + h.w && y < h.y + h.h && size_t(h.index) < top().items.size() &&
            top().items[size_t(h.index)].enabled) {
            const bool changed = top().selected != h.index;
            top().selected = h.index;
            return changed;
        }
    return false;
}

bool MenuStack::click(int x, int y) {
    if (_menus.empty())
        return false;
    for (const Hit &h : _hits)
        if (x >= h.x && y >= h.y && x < h.x + h.w && y < h.y + h.h) {
            // A line that's off chooses nothing: not the one selected before.
            if (size_t(h.index) >= top().items.size() || !top().items[size_t(h.index)].enabled)
                return false;
            top().selected = h.index;
            return choose();
        }
    return false;
}

void MenuStack::draw(Canvas &c, float scale) {
    _hits.clear();
    if (_menus.empty())
        return;
    const Menu &m = top();
    // Bigger, but no wider than the screen.
    const float screen = float(c.height()) / 800.0f;
    const float across = float(m.width) + (m.beside ? 376.0f : 0.0f) + 40.0f;
    const float u = screen * std::max(1.0f, std::min(scale, float(c.width()) / (across * screen)));
    const float size = 26 * u;
    const int line = int(40 * u);
    const int w = int(float(m.width) * u);
    const int titleH = m.title.empty() ? 0 : int(70 * u);
    const int footerH = m.footer.empty() ? 0 : int(56 * u);
    // Too many lines for the screen: as many as fit, scrolled to keep the one selected in the middle.
    const int room = std::max(1, (c.height() - int(80 * u) - titleH - footerH) / line);
    const int n = int(m.items.size());
    const int shown = std::min(n, room);
    const int first = std::clamp(m.selected - shown / 2, 0, n - shown);
    const int h = titleH + line * shown + footerH + int(40 * u);
    // With a box beside it, the two together are in the middle.
    const int besideW = m.beside ? int(360 * u) : 0;
    const int gap = m.beside ? int(16 * u) : 0;
    const int x = (c.width() - w - gap - besideW) / 2;
    const int y = std::max(int(20 * u), (c.height() - h) / 2);
    c.fill(x, y, w, h, {8, 12, 18, 215});
    c.frame(x, y, w, h, {90, 200, 190, 255}, std::max(1, int(2 * u)));
    if (m.beside) {
        const int bx = x + w + gap;
        c.fill(bx, y, besideW, h, {8, 12, 18, 215});
        c.frame(bx, y, besideW, h, {90, 200, 190, 255}, std::max(1, int(2 * u)));
        m.beside(c, m.selected, bx, y, besideW, h);
    }
    int at = y + int(20 * u);
    if (!m.title.empty()) {
        c.centred(x + w / 2, at, m.title, 34 * u, {255, 220, 120, 255}, true);
        at += titleH;
    }
    for (size_t i = size_t(first); i < size_t(first + shown); ++i) {
        const MenuItem &item = m.items[i];
        const bool sel = int(i) == m.selected;
        if (sel)
            c.fill(x + int(10 * u), at - int(4 * u), w - int(20 * u), line - int(2 * u), {40, 110, 105, 200});
        const Rgba colour = !item.enabled ? Rgba{110, 110, 110, 255}
                            : sel         ? Rgba{255, 255, 255, 255}
                                          : Rgba{190, 210, 205, 255};
        c.text(x + int(30 * u), at, item.label, size, colour, sel);
        if (item.value) {
            const std::string v = item.value();
            c.text(x + w - int(30 * u) - c.textWidth(v, size), at, v, size, {255, 220, 120, 255});
        }
        _hits.push_back({int(i), x, at - int(4 * u), w, line});
        at += line;
    }
    // Arrows where there are more lines than shown.
    const Rgba more{90, 200, 190, 255};
    if (first > 0)
        c.centred(x + w / 2, at - line * shown - int(26 * u), "\xe2\x96\xb2", 16 * u, more);
    if (first + shown < n)
        c.centred(x + w / 2, at - int(8 * u), "\xe2\x96\xbc", 16 * u, more);
    if (!m.footer.empty()) {
        at += int(10 * u);
        const auto lines = c.wrap(m.footer, 18 * u, w - int(40 * u));
        for (const std::string &l : lines) {
            c.centred(x + w / 2, at, l, 18 * u, {170, 190, 190, 255});
            at += c.lineHeight(18 * u);
        }
    }
}

} // namespace reluva::strata
