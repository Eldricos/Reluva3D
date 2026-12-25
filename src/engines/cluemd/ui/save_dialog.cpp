// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/save_dialog.h"

#include "common/events.h"
#include "common/text.h"
#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/game/save_files.h"
#include "engines/cluemd/ui/alert.h"

#include <algorithm>

namespace reluva::cluemd {

namespace {

constexpr Cells kBox = {13, 10, 27, 17};
constexpr int kLeft = 13;
constexpr int kTitleRow = 10;
constexpr int kFirstRow = 12; // of three, the one in the middle to choose
constexpr int kNameRow = 15;
constexpr int kButtonRow = 16;
constexpr Point kArrowCell = {26, 13};
constexpr Cells kOk = {13, 16, 17, 17};
constexpr Cells kCancel = {19, 16, 27, 17};
constexpr size_t kRowWidth = kLongestSaveName + 1; // one in from the name's

constexpr uint8_t kFrameColour = 3;
constexpr uint8_t kTextColour = 2;
constexpr uint8_t kArrowColour = 1;

Rect rowArea(int row) {
    return Cells(kBox.left, row, kBox.right, row + 1).pixels();
}

/** The box, while it's open. */
class SaveDialog {
public:
    SaveDialog(Stage &stage, const std::vector<std::string> &saves, std::string &name)
        : _stage(stage), _saves(saves), _name(name) {
        const auto same = std::ranges::find(saves, name);
        _middle = same == saves.end() ? 0 : int(same - saves.begin());
    }

    void draw(const GameText &text, const std::string &title) {
        Canvas &canvas = _stage.canvas();
        canvas.clear(kBox);
        canvas.frame(kBox, Frame::kWindow, kFrameColour);
        canvas.write(kLeft, kTitleRow, kFrameColour, title);
        canvas.write(kLeft, kButtonRow, kTextColour, message(text, Message::kOkCancel));
        canvas.write(kArrowCell.x, kArrowCell.y, kArrowColour, "<");
        drawSaves();
        drawName(_name);
    }

    /** Whether they chose one. */
    bool run() {
        using enum Input::Kind;
        for (;;) {
            const Input input = _stage.next();
            const bool key = input.kind == kKey;
            if (input.kind == kLeave || (key && input.key == key::kEscape))
                return false;
            if (key && input.key == key::kReturn && accept())
                return true;
            if (input.kind != kPress)
                continue;
            const Point at = _stage.pointer();
            if (kCancel.pixels().contains(at))
                return false;
            if (kOk.pixels().contains(at) && accept())
                return true;
            if (rowArea(kNameRow).contains(at))
                typeName();
            else if (rowArea(kFirstRow).contains(at))
                scroll(-1);
            else if (rowArea(kFirstRow + 2).contains(at))
                scroll(1);
            else if (rowArea(kFirstRow + 1).contains(at) && !_saves.empty())
                drawName(_name = _saves[size_t(_middle)]);
        }
    }

private:
    void drawSaves() {
        for (int i = 0; i < 3; ++i) {
            const int which = _middle + i - 1;
            std::string row = which >= 0 && which < int(_saves.size()) ? ' ' + _saves[size_t(which)] : "";
            row.resize(kRowWidth, ' ');
            _stage.canvas().write(kLeft, kFirstRow + i, kTextColour, row);
        }
    }

    void drawName(std::string name) {
        name.resize(kLongestSaveName, '.');
        _stage.canvas().write(kLeft, kNameRow, kTextColour, name);
    }

    void scroll(int by) {
        _middle = std::clamp(_middle + by, 0, std::max(int(_saves.size()) - 1, 0));
        drawSaves();
    }

    bool accept() {
        if (isSaveName(_name))
            return true;
        ask(_stage, "[0][|A name has up to eight|letters or numbers, and|up to three after a dot.][Ok]");
        return false;
    }

    // Typed after what's there (0152:127b), until Enter or a press; Escape
    // has it as it was.
    void typeName() {
        using enum Input::Kind;
        const std::string before = _name;
        _stage.setTyping(true);
        _stage.setPointerShown(false);
        for (bool done = false; !done;) {
            drawName(_name.size() < kLongestSaveName ? _name + '_' : _name);
            const Input input = _stage.next();
            const char letter =
                input.letter >= 'a' && input.letter <= 'z' ? char(input.letter - 'a' + 'A') : input.letter;
            if (input.kind == kLetter && _name.size() < kLongestSaveName && (letter == '.' || isSaveNameLetter(letter)))
                _name += letter;
            else if (input.kind == kKey && input.key == key::kBackspace && !_name.empty())
                _name.pop_back();
            else if (input.kind == kKey && input.key == key::kEscape)
                _name = before;
            else if (input.kind == kPress || input.kind == kLeave)
                _stage.putBack(input);
            done = input.kind == kPress || input.kind == kLeave ||
                   (input.kind == kKey && (input.key == key::kReturn || input.key == key::kEscape));
        }
        _stage.setPointerShown(true);
        _stage.setTyping(false);
        drawName(_name);
    }

    Stage &_stage;
    const std::vector<std::string> &_saves;
    std::string &_name;
    int _middle = 0; // the saved game in the middle row
};

} // namespace

bool chooseSave(Stage &stage, const GameText &text, const std::string &title, const std::vector<std::string> &saves,
                std::string &name) {
    const std::string before = name;
    const Surface behind = stage.canvas().surface();
    SaveDialog dialog(stage, saves, name);
    dialog.draw(text, title);
    const bool chosen = dialog.run();
    if (!chosen)
        name = before;
    stage.canvas().picture(behind, 0, 0);
    return chosen;
}

} // namespace reluva::cluemd
