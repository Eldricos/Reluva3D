// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/pages/viewers.h"

#include <algorithm>

namespace reluva::director {

namespace {

/** "property a, b", or nothing without names. */
void addNames(std::vector<std::string> &lines, const std::string &what, const std::vector<std::string> &names) {
    std::string line;
    for (const std::string &name : names)
        line += (line.empty() ? what + " " : ", ") + name;
    if (!line.empty())
        lines.push_back(line);
}

} // namespace

ScriptPage::ScriptPage(const std::vector<std::filesystem::path> &files) {
    std::copy_if(files.begin(), files.end(), std::back_inserter(_files), [](const std::filesystem::path &path) {
        MovieFile file;
        return !file.open(path) && file.find("Lctx") != 0;
    });
}

size_t ScriptPage::open(size_t file) {
    _file = file;
    _lines.set({});
    _heading = _files[file].filename().string();
    Error err = _cast.open(_files[file]);
    if (!err)
        err = _scripts.read(_cast.file());
    if (err) {
        _heading += " " + err.message;
        return 0;
    }
    return _scripts.scripts().size();
}

void ScriptPage::select(size_t index) {
    const Script &script = _scripts.scripts()[index];
    _heading = _files[_file].filename().string() + "  script " + std::to_string(script.number) + " of " +
               std::to_string(_scripts.scripts().size());
    for (const Member &member : _cast.members())
        if (member.script == script.number)
            _heading += "  " + kindName(member.kind) + " " + std::to_string(member.number) + " " + member.name;
    std::vector<std::string> lines;
    addNames(lines, "property", script.properties);
    addNames(lines, "global", script.globals);
    for (const Handler &handler : script.handlers) {
        if (!lines.empty())
            lines.emplace_back();
        const std::vector<std::string> code = disassemble(_scripts, script, handler);
        lines.insert(lines.end(), code.begin(), code.end());
    }
    _lines.set(lines);
}

void ScriptPage::draw(Surface &screen, uint64_t /*now*/) {
    _lines.draw(screen);
    drawHeading(screen, _heading);
    drawKeys(screen, "Left/Right: script  Enter: next file  Up/Down, Space: scroll");
}

} // namespace reluva::director
