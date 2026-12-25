// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/alert.h"

#include "common/events.h"
#include "common/text.h"
#include "engines/cluemd/ui/stage.h"

#include <algorithm>

namespace reluva::cluemd {

namespace {

constexpr uint8_t kColour = 7;

} // namespace

// Its sizes and places are 0b90:016e's.
Alert::Alert(std::string_view written) {
    const auto bracket = [&written] {
        const size_t open = std::min(written.find('['), written.size());
        const size_t close = std::min(written.find(']', open), written.size());
        const std::string_view inside = written.substr(std::min(open + 1, close), close - std::min(open + 1, close));
        written.remove_prefix(std::min(close + 1, written.size()));
        return inside;
    };
    bracket(); // the icon, which this game doesn't have
    lines = text::split(bracket(), '|');
    const std::vector<std::string> names = text::split(bracket(), '|');

    size_t widest = 0;
    for (const std::string &line : lines)
        widest = std::max(widest, line.size());
    const int width = int(widest) + 1;
    const int height = int(lines.size()) + 2;
    const int left = kColumns / 2 - width / 2;
    const int top = 11 - height / 2;
    box = {left, top, left + width + 1, top + height + 1};

    for (size_t i = 0; i < names.size(); ++i) {
        const int length = int(names[i].size());
        const int middle = names.size() == 1 ? width / 2 : width / 4 * (i == 0 ? 1 : 3);
        const int at = left + middle - length / 2;
        const int row = top + height - 1;
        buttons.push_back({names[i], {at, row, at + length, row + 1}});
    }
}

void Alert::draw(Canvas &canvas) const {
    canvas.clear(box);
    canvas.frame(box, Frame::kWindow, kColour);
    for (const Button &button : buttons) {
        canvas.frame(button.cells, Frame::kButton, kColour);
        canvas.write(button.cells.left, button.cells.top, kColour, button.text);
    }
    for (size_t i = 0; i < lines.size(); ++i)
        canvas.write(box.left + 1, box.top + int(i), kColour, lines[i]);
}

int Alert::buttonAt(Point pixel) const {
    for (size_t i = 0; i < buttons.size(); ++i)
        if (buttons[i].cells.pixels().contains(pixel))
            return int(i) + 1;
    return 0;
}

int ask(Stage &stage, std::string_view written) {
    if (stage.answerAlerts)
        return stage.answerAlerts(written);
    const Alert alert(written);
    const Surface behind = stage.canvas().surface();
    alert.draw(stage.canvas());
    int answer = -1;
    while (answer < 0) {
        const Input input = stage.next();
        if (input.kind == Input::Kind::kLeave || (input.kind == Input::Kind::kKey && input.key == key::kEscape))
            answer = 0;
        else if (input.kind == Input::Kind::kKey && input.key == key::kReturn)
            answer = 1;
        else if (const int button = alert.buttonAt(stage.pointer()); input.kind == Input::Kind::kRelease && button)
            answer = button;
    }
    stage.canvas().picture(behind, 0, 0);
    return answer;
}

} // namespace reluva::cluemd
