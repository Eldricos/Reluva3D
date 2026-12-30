// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/tutorial_windows.h"

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <cstdlib>

namespace reluva::odyssey {

namespace {

// The button: Continue while another message follows, else OK (0x6a756a).
constexpr uint32_t kContinueString = 38623;
constexpr uint32_t kOKString = 1580;

} // namespace

Error TutorialWindows::open(const kotor::Resources &resources, GUIPainter &painter, int width, int height) {
    _painter = &painter;
    std::vector<uint8_t> bytes;
    TwoDA table;
    if (Error err = resources.read("tutorial", resourceTypeOf("2da"), bytes))
        return Error::fail("tutorial.2da: " + err.message);
    if (Error err = table.parse(bytes))
        return Error::fail("tutorial.2da: " + err.message);
    _rows.clear();
    for (size_t r = 0; r < table.rows(); ++r) {
        Row row;
        // Message0 on, while the next is there (0x6a74c1).
        for (int m = 0;; ++m) {
            const std::string_view cell = table.cell(r, "message" + std::to_string(m));
            if (cell.empty())
                break;
            row.messages.push_back(uint32_t(std::strtoul(std::string(cell).c_str(), nullptr, 10)));
        }
        row.icon = std::string(table.cell(r, "icon"));
        _rows.push_back(std::move(row));
    }
    _shown.resize(_rows.size(), false);
    bytes.clear();
    GFF gff;
    Error err = resources.read("confirm", resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = _confirm.read(gff);
    if (err)
        return Error::fail("confirm.gui: " + err.message);
    _box.setUp(_confirm, painter, width, height);
    _row = -1;
    return Error::success();
}

void TutorialWindows::setShownRows(std::vector<bool> shown) {
    _shown = std::move(shown);
    _shown.resize(_rows.size(), false);
}

// With the option on, a row with a message, once each (0x627c50).
bool TutorialWindows::show(int row) {
    if (!_popups || _row >= 0 || row < 0 || size_t(row) >= _rows.size() || _shown[size_t(row)] ||
        _rows[size_t(row)].messages.empty())
        return false;
    _shown[size_t(row)] = true;
    _row = row;
    _message = 0;
    showMessage();
    return true;
}

void TutorialWindows::showMessage() {
    const Row &r = _rows[size_t(_row)];
    const bool more = _message + 1 < int(r.messages.size());
    _box.show(text(r.messages[size_t(_message)]), text(more ? kContinueString : kOKString), {}, r.icon);
}

// Its next message, or the window closed (0x6a7480); Escape as the button.
void TutorialWindows::event(const Event &ev) {
    if (_row < 0 || _box.event(ev) == MessageBox::Answer::kNone)
        return;
    if (++_message < int(_rows[size_t(_row)].messages.size())) {
        showMessage();
        return;
    }
    _box.close();
    _row = -1;
}

std::string TutorialWindows::text(uint32_t strref) const {
    GUIText t;
    t.strref = strref;
    return _painter->textOf(t);
}

} // namespace reluva::odyssey
