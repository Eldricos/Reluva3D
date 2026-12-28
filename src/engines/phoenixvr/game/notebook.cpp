// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/notebook.h"

#include <algorithm>
#include <cstdio>

namespace reluva::phoenixvr {

bool Notebook::add(int message, const std::tm &time) {
    if (std::any_of(_entries.begin(), _entries.end(), [&](const Entry &e) { return e.message == message; }))
        return false;
    _entries.push_back({message, time});
    return true;
}

bool Notebook::previous() {
    if (_page == 0)
        return false;
    _page--;
    return true;
}

bool Notebook::next(size_t end) {
    if (end >= _entries.size())
        return false;
    _page++;
    if (size_t(_page) == _starts.size())
        _starts.push_back(end);
    return true;
}

std::string notebookLine(const Notebook::Entry &entry, const std::vector<Message> &messages) {
    const std::string &text =
        entry.message >= 0 && size_t(entry.message) < messages.size() ? messages[size_t(entry.message)].text : "";
    char when[48];
    std::snprintf(when, sizeof when, "[%d/%d/%d %d:%d] ", entry.time.tm_mon + 1, entry.time.tm_mday,
                  entry.time.tm_year + 1900, entry.time.tm_hour, entry.time.tm_min);
    return when + text;
}

size_t drawNotebookPage(image::Image &into, const Font &font, const Notebook &notebook,
                        const std::vector<Message> &messages, size_t start) {
    const std::vector<Notebook::Entry> &entries = notebook.entries();
    const int lines = font.cellHeight > 0 ? Notebook::kHeight / font.cellHeight : 0;
    int line = 0;
    size_t i = start;
    for (; i < entries.size(); i++) {
        line = drawText(into, font, notebookLine(entries[entries.size() - 1 - i], messages), 0x000000, 0,
                        line * font.cellHeight);
        // An entry counts as on the page only if it ended before the last line (0x42cd28).
        if (line >= lines)
            break;
    }
    return i;
}

} // namespace reluva::phoenixvr
