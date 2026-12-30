// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/gui/message_box.h"

#include "engines/odyssey/gui/painter.h"

#include <algorithm>
#include <tuple>

namespace reluva::odyssey {

namespace {

// The icon's box, above the message (guessed: the program makes the
// panel 32 taller for it, 0x61d9c4).
constexpr int kIconSide = 32;
constexpr int kIconTop = 8;

} // namespace

Error placeMessageBox(const GUILayout &confirm, bool twoButtons, bool icon, int lineHeight,
                      const std::function<int(int width)> &lines, MessageBoxPlaces &out) {
    const GUIControl *message = confirm.find("lb_message");
    const GUIControl *ok = confirm.find("btn_ok");
    const GUIControl *cancel = confirm.find("btn_cancel");
    if (!message || !ok || !cancel)
        return Error::fail("the message box's layout has no LB_MESSAGE, BTN_OK or BTN_CANCEL");
    lineHeight = std::max(1, lineHeight);
    out = {};
    out.panel = confirm.panel().extent;
    out.message = message->extent;
    out.ok = ok->extent;
    // The lines are as wide as the list's row, which leaves room for its
    // scroll bar.
    const int besideText = message->protoItem.empty() ? 0 : message->extent.width - message->protoItem[0].extent.width;
    if (icon) {
        out.panel.height += kIconSide;
        out.panel.top -= kIconSide / 2;
        out.message.top += kIconSide;
    }
    if (!twoButtons) {
        out.panel.height -= cancel->extent.height + 2;
        out.panel.top += (cancel->extent.height + 2) / 2;
    }
    auto fits = [&] {
        return lines(out.message.width - besideText) * lineHeight <= out.message.height - 2 * message->padding;
    };
    while (!fits()) {
        if (out.panel.height > 160 && out.panel.width < 440) {
            out.panel.width += 40;
            out.message.width += 40;
            out.panel.left -= 20;
        } else if (out.panel.height < 280) {
            out.panel.height += lineHeight;
            out.message.height += lineHeight;
            out.panel.top -= lineHeight / 2;
        } else {
            break; // its scroll bar shows the rest
        }
    }
    out.textWidth = out.message.width - besideText;
    // The buttons centred, under the message and each other (0x61dda9).
    out.ok.top = out.message.top + out.message.height + 4;
    out.ok.left = out.panel.width / 2 - out.ok.width / 2;
    if (twoButtons) {
        out.cancel = cancel->extent;
        out.cancel.top = out.ok.top + out.ok.height + 2;
        out.cancel.left = out.panel.width / 2 - out.cancel.width / 2;
    }
    if (icon)
        out.icon = {out.panel.width / 2 - kIconSide / 2, kIconTop, kIconSide, kIconSide};
    return Error::success();
}

void MessageBox::setUp(const GUILayout &confirm, GUIPainter &painter, int width, int height) {
    _confirm = &confirm;
    _painter = &painter;
    _width = width;
    _height = height;
}

void MessageBox::show(std::string text, std::string ok, std::string cancel, std::string icon) {
    _text = std::move(text);
    _ok = std::move(ok);
    _cancel = std::move(cancel);
    _icon = std::move(icon);
    _hovered.clear();
    _pressed.clear();
    _shown = true;
}

std::optional<MessageBoxPlaces> MessageBox::places() const {
    if (!_shown || !_confirm || !_painter)
        return std::nullopt;
    const GUIControl *message = _confirm->find("lb_message");
    if (!message || message->protoItem.empty() || !message->protoItem[0].text)
        return std::nullopt;
    const std::string &font = message->protoItem[0].text->font;
    MessageBoxPlaces out;
    if (placeMessageBox(
            *_confirm, !_cancel.empty(), !_icon.empty(), _painter->lineHeight(font),
            [&](int width) { return _painter->lineCount(font, _text, width); }, out))
        return std::nullopt;
    // Moved as the layout's own panel is (0x61d960 keeps its centre).
    const GUIExtent given = _confirm->panel().extent;
    const GUIExtent at = placePanel(given, GUIPlacement::kCentred640, _width, _height);
    out.panel.left += at.left - given.left;
    out.panel.top += at.top - given.top;
    return out;
}

std::string MessageBox::buttonAt(int x, int y) const {
    const std::optional<MessageBoxPlaces> p = places();
    if (!p)
        return {};
    const auto on = [&](const GUIExtent &b) {
        return x >= p->panel.left + b.left && x < p->panel.left + b.left + b.width && y >= p->panel.top + b.top &&
               y < p->panel.top + b.top + b.height;
    };
    if (on(p->ok))
        return "btn_ok";
    if (!_cancel.empty() && on(p->cancel))
        return "btn_cancel";
    return {};
}

MessageBox::Answer MessageBox::event(const Event &ev) {
    if (!_shown)
        return Answer::kNone;
    if (ev.type == EventType::kMouseMove) {
        _hovered = buttonAt(ev.mouseX, ev.mouseY);
    } else if (ev.type == EventType::kMouseDown) {
        _pressed = buttonAt(ev.mouseX, ev.mouseY);
    } else if (ev.type == EventType::kMouseUp) {
        const std::string at = buttonAt(ev.mouseX, ev.mouseY);
        const bool same = !at.empty() && at == _pressed;
        _pressed.clear();
        if (same)
            return at == "btn_ok" ? Answer::kOK : Answer::kCancel;
    } else if (ev.type == EventType::kKeyDown && !ev.repeat && ev.key == key::kEscape) {
        return Answer::kCancel;
    }
    return Answer::kNone;
}

void MessageBox::draw(Surface &overlay) const {
    const std::optional<MessageBoxPlaces> p = places();
    if (!p)
        return;
    GUIControl panel = _confirm->panel();
    panel.extent = p->panel;
    _painter->drawControl(overlay, panel, 0, 0, {});
    const GUIControl &message = *_confirm->find("lb_message");
    const GUIText &style = *message.protoItem[0].text;
    const int x = p->panel.left;
    const int y = p->panel.top;
    _painter->drawText(overlay, style.font, _text,
                       {x + p->message.left + message.padding, y + p->message.top + message.padding, p->textWidth,
                        p->message.height - 2 * message.padding},
                       style.alignment, style.color.value_or(std::array<float, 3>{1, 1, 1}), 1.0f, true);
    for (const auto &[tag, label, place] :
         {std::tuple{"btn_ok", &_ok, p->ok}, std::tuple{"btn_cancel", &_cancel, p->cancel}}) {
        const GUIControl *c = _confirm->find(tag);
        if (!c || label->empty())
            continue;
        GUIControl button = *c;
        button.extent = place;
        GUIControlState st;
        st.highlighted = _hovered == tag;
        st.text = *label;
        _painter->drawControl(overlay, button, x, y, st);
    }
    if (!_icon.empty()) {
        const GUIPicture &icon = _painter->pictures().get(_icon);
        if (icon.read)
            drawPicture(overlay, icon, 0, 0, 1, 1, x + p->icon.left, y + p->icon.top, p->icon.width, p->icon.height,
                        {1, 1, 1}, 1.0f);
    }
}

} // namespace reluva::odyssey
