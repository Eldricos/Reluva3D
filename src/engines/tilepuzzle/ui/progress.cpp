// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/progress.h"

#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/game/world.h"

#include <cstdio>

namespace reluva::tilepuzzle {

Progress::Progress(const std::filesystem::path &folder) : _file(folder / "progress.txt") {
    std::string text;
    if (readTextFile(_file, text))
        return;
    LineReader in(text);
    // "<ticks> <level's file>": the file may have spaces in its name.
    while (in.next()) {
        const size_t space = in.line().find(' ');
        int ticks = 0;
        if (space != std::string_view::npos && parseNumber(in.line().substr(0, space), ticks))
            _best[std::string(in.line().substr(space + 1))] = ticks;
    }
}

int Progress::best(const std::string &file) const {
    const auto at = _best.find(file);
    return at == _best.end() ? -1 : at->second;
}

Error Progress::won(const std::string &file, int ticks) {
    const int before = best(file);
    if (before >= 0 && before <= ticks)
        return Error::success();
    _best[file] = ticks;
    std::string text;
    for (const auto &[name, time] : _best)
        text += std::to_string(time) + " " + name + "\n";
    return writeTextFile(_file, text);
}

size_t Progress::next(const Pack &pack) const {
    for (size_t i = 0; i < pack.levels.size(); ++i)
        if (best(pack.levels[i].file) < 0)
            return i;
    return 0;
}

std::string timeText(int ticks) {
    const int seconds = ticks / kTicksPerSecond;
    char text[24];
    std::snprintf(text, sizeof text, "%d:%02d", seconds / 60, seconds % 60);
    return text;
}

} // namespace reluva::tilepuzzle
