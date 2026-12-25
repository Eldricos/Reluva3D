// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/events.h"
#include "common/stream.h"
#include "engines/agi/formats/code.h"
#include "engines/agi/formats/logic.h"
#include "engines/agi/formats/objects.h"
#include "engines/agi/formats/words.h"
#include "engines/agi/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace reluva::agi {

namespace {

constexpr Color kPaper{250, 246, 232};
constexpr Color kInk{32, 24, 16};
constexpr int kMargin = 8;
constexpr size_t kColumns = size_t((kViewerWidth - 2 * kMargin) / font::kAdvance);
constexpr size_t kRows = size_t((kViewerHeight - kInfoHeight - 2 * kMargin) / font::kLineHeight);
constexpr size_t kIndent = 8;

Error readGameFile(const std::filesystem::path &path, std::vector<uint8_t> &out) {
    return reluva::readFile(path, out) ? Error::success() : Error::fail(path.filename().string() + " can't be read");
}

} // namespace

void TextLines::set(const std::vector<std::string> &lines) {
    _lines.clear();
    _top = 0;
    for (const std::string &line : lines) {
        std::string rest = line;
        while (rest.size() > kColumns) {
            size_t cut = rest.rfind(' ', kColumns);
            if (cut == std::string::npos || cut <= kIndent)
                cut = kColumns;
            _lines.push_back(rest.substr(0, cut));
            rest.replace(0, cut, kIndent, ' ');
        }
        _lines.push_back(rest);
    }
}

void TextLines::draw(Surface &screen) const {
    fill(screen, {0, 0, screen.w, screen.h - kInfoHeight}, kPaper);
    for (size_t row = 0; row < kRows && _top + row < _lines.size(); ++row)
        font::drawText(screen, kMargin, kMargin + int(row) * font::kLineHeight, _lines[_top + row], kInk);
}

bool TextLines::handleKey(uint32_t key) {
    const size_t last = _lines.size() - std::min(_lines.size(), kRows);
    switch (key) {
    case key::kUp:
        _top -= std::min<size_t>(_top, 1);
        return true;
    case key::kDown:
        _top = std::min(last, _top + 1);
        return true;
    case key::kPageUp:
        _top -= std::min(_top, kRows);
        return true;
    case key::kPageDown:
        _top = std::min(last, _top + kRows);
        return true;
    case key::kHome:
        _top = 0;
        return true;
    case key::kEnd:
        _top = last;
        return true;
    default:
        return false;
    }
}

std::string TextLines::text() const {
    return "lines " + std::to_string(std::min(_top + 1, _lines.size())) + "-" +
           std::to_string(std::min(_top + kRows, _lines.size())) + " of " + std::to_string(_lines.size());
}

ScriptPage::ScriptPage(const Resources &resources) : _choice(resources, ResourceType::kLogic) {
    if (!empty())
        load();
}

void ScriptPage::load() {
    std::span<const uint8_t> data;
    Logic logic;
    std::vector<Instruction> code;
    Error err = _choice.find(data);
    if (!err)
        err = parseLogic(data, logic);
    if (!err)
        err = parseCode(logic.code, code);
    std::vector<std::string> lines;
    if (err)
        lines.push_back(err.message);
    for (const Instruction &instruction : code) {
        char offset[16];
        std::snprintf(offset, sizeof offset, "%04x  ", unsigned(instruction.offset));
        lines.push_back(offset + describe(instruction, logic));
    }
    for (size_t i = 0; i < logic.messages.size(); ++i)
        if (!logic.messages[i].empty())
            lines.push_back("message " + std::to_string(i + 1) + ": " + logic.messages[i]);
    for (std::string &line : lines)
        std::ranges::replace(line, '\n', ' ');
    _lines.set(lines);
}

void ScriptPage::draw(Surface &screen) {
    _lines.draw(screen);
    drawInfo(screen, _choice.text(), _lines.text() + "   Left/Right: script   Up/Down: scroll   Tab: next page");
}

bool ScriptPage::handleKey(uint32_t key) {
    // Page Up and the like move through the text here, not the scripts.
    if (key != key::kLeft && key != key::kRight)
        return _lines.handleKey(key);
    if (!_choice.handleKey(key))
        return false;
    load();
    return true;
}

WordPage::WordPage(const std::filesystem::path &dir) {
    std::vector<std::string> lines;
    std::vector<uint8_t> file;
    std::vector<Word> words;
    Error err = readGameFile(dir / kWordsName, file);
    if (!err)
        err = parseWords(file, words);
    if (err)
        lines.push_back(err.message);
    std::map<int, std::string> groups;
    for (const Word &word : words) {
        std::string &group = groups[word.group];
        group += (group.empty() ? "" : ", ") + word.text;
    }
    for (const auto &[number, text] : groups)
        lines.push_back("group " + std::to_string(number) + ": " + text);
    ObjectList objects;
    err = readGameFile(dir / kObjectsName, file);
    if (!err)
        err = parseObjects(file, objects);
    if (err)
        lines.push_back(err.message);
    for (size_t i = 0; i < objects.items.size(); ++i)
        lines.push_back("item " + std::to_string(i) + ": " + objects.items[i].name + ", in room " +
                        std::to_string(objects.items[i].room));
    _lines.set(lines);
    _found = std::to_string(words.size()) + " words, " + std::to_string(objects.items.size()) + " items, up to " +
             std::to_string(objects.figures) + " figures";
}

void WordPage::draw(Surface &screen) {
    _lines.draw(screen);
    drawInfo(screen, _found, _lines.text() + "   Up/Down: scroll   Tab: next page");
}

} // namespace reluva::agi
