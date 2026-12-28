// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/gui/message_box.h"

#include <algorithm>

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

} // namespace reluva::odyssey
