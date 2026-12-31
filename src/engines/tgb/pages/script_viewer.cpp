// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/stream.h"
#include "common/system.h"
#include "engines/tgb/formats/effect.h"
#include "engines/tgb/formats/script.h"
#include "engines/tgb/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <utility>

namespace reluva::tgb {

namespace {

constexpr size_t kLinesShown = size_t((kViewerHeight - 2 * kHeadingHeight) / font::kLineHeight);

Error listFile(const std::filesystem::path &path, std::vector<std::string> &lines) {
    std::vector<uint8_t> file;
    if (!readFile(path, file))
        return Error::fail("The file can't be read");
    if (path.extension() == ".eff") {
        Effect effect;
        if (Error err = effect.read(file))
            return err;
        lines = listEffect(effect);
        return Error::success();
    }
    CompiledScript script;
    std::vector<Instruction> code;
    if (Error err = script.read(file))
        return err;
    if (Error err = script.takeApart(code))
        return err;
    lines = listScript(code);
    return Error::success();
}

} // namespace

ScriptPage::ScriptPage(const GameData &game) : _game(game), _files(game.files({".dso", ".eff"})) {
}

void ScriptPage::select(size_t index) {
    _current = index;
    _first = 0;
    _lines.clear();
    if (Error err = listFile(_game.folder / _files[index], _lines))
        _lines = {err.message};
}

void ScriptPage::handleKey(uint32_t key) {
    const size_t last = _lines.size() - std::min(_lines.size(), kLinesShown);
    if (key == key::kDown)
        _first = std::min(_first + 1, last);
    else if (key == key::kUp)
        _first -= std::min<size_t>(_first, 1);
    else if (key == key::kSpace)
        _first = std::min(_first + kLinesShown, last);
}

void ScriptPage::draw(Surface &screen) {
    drawHeading(screen, std::to_string(_current + 1) + "/" + std::to_string(count()) + "  " + _files[_current] +
                            "  line " + std::to_string(_first + 1) + " of " + std::to_string(_lines.size()));
    for (size_t n = 0; n < kLinesShown && _first + n < _lines.size(); n++)
        font::drawText(screen, 4, kHeadingHeight + int(n) * font::kLineHeight, _lines[_first + n], {200, 210, 200});
    drawKeys(screen, "Left/Right: script  Up/Down, Space: scroll");
}

} // namespace reluva::tgb
