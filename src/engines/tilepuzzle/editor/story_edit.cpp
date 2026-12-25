// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/story_edit.h"

#include "engines/tilepuzzle/render/story_page.h"

#include <algorithm>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr size_t kMostUndo = 500;

bool isInside(const std::string &text, size_t at) {
    return at < text.size() && (uint8_t(text[at]) & 0xc0) == 0x80;
}

// The places between two characters beside `at`.
size_t before(const std::string &text, size_t at) {
    do
        --at;
    while (at > 0 && isInside(text, at));
    return at;
}
size_t after(const std::string &text, size_t at) {
    do
        ++at;
    while (isInside(text, at));
    return at;
}

StoryPage emptyPage() {
    StoryPage page;
    page.lines.emplace_back();
    return page;
}

} // namespace

StoryEdit::StoryEdit(const Story &story) : _now{story, {}} {
    for (StoryPage &page : _now.story.pages)
        if (page.lines.empty())
            page.lines.emplace_back();
}

Story StoryEdit::finished() const {
    Story story = _now.story;
    for (StoryPage &page : story.pages) {
        for (std::string &line : page.lines)
            line.erase(line.find_last_not_of(' ') + 1);
        while (!page.lines.empty() && page.lines.back().empty())
            page.lines.pop_back();
    }
    return story;
}

size_t StoryEdit::row() const {
    const std::vector<StoryRow> rows = storyRows(page());
    // Where a word too long for a row goes on in the next one, it's at that one's start.
    const auto next = std::find_if(rows.begin(), rows.end(), [this](const StoryRow &r) {
        return r.line > caret().line || (r.line == caret().line && r.begin > caret().at);
    });
    return size_t(next - rows.begin()) - 1;
}

size_t StoryEdit::columnOf(size_t row) const {
    const StoryRow r = storyRows(page())[row];
    size_t column = 0;
    for (size_t at = r.begin; at < caret().at; at = after(page().lines[r.line], at))
        ++column;
    return column;
}

void StoryEdit::change() {
    _undo.push_back(_now);
    if (_undo.size() > kMostUndo)
        _undo.erase(_undo.begin());
    _redo.clear();
    _typing = false;
    _column.reset();
}

void StoryEdit::type(std::string_view utf8) {
    if (utf8.empty())
        return;
    if (!_typing || utf8.front() == ' ')
        change();
    line().insert(_now.caret.at, utf8);
    _now.caret.at += utf8.size();
    _typing = true;
}

void StoryEdit::breakLine() {
    change();
    std::string rest = line().substr(_now.caret.at);
    line().resize(_now.caret.at);
    std::vector<std::string> &lines = _now.story.pages[_now.caret.page].lines;
    ++_now.caret.line;
    _now.caret.at = 0;
    lines.insert(lines.begin() + std::ptrdiff_t(_now.caret.line), std::move(rest));
}

void StoryEdit::erase(bool toTheLeft) {
    std::vector<std::string> &lines = _now.story.pages[_now.caret.page].lines;
    if (toTheLeft ? _now.caret.at == 0 && _now.caret.line == 0
                  : _now.caret.at == line().size() && _now.caret.line + 1 == lines.size())
        return;
    change();
    if (toTheLeft && _now.caret.at == 0) {
        --_now.caret.line;
        _now.caret.at = line().size();
    } else if (toTheLeft) {
        _now.caret.at = before(line(), _now.caret.at);
    }
    if (_now.caret.at == line().size()) {
        const auto next = lines.begin() + std::ptrdiff_t(_now.caret.line) + 1;
        line() += *next;
        lines.erase(next);
    } else {
        line().erase(_now.caret.at, after(line(), _now.caret.at) - _now.caret.at);
    }
}

void StoryEdit::go(Move move) {
    _typing = false;
    const std::vector<StoryRow> rows = storyRows(page());
    const size_t here = row();
    if (move == Move::kUp || move == Move::kDown) {
        const size_t column = _column.value_or(columnOf(here));
        if (move == Move::kUp ? here > 0 : here + 1 < rows.size())
            place(move == Move::kUp ? here - 1 : here + 1, column);
        _column = column;
        return;
    }
    _column.reset();
    Caret &c = _now.caret;
    if (move == Move::kRowStart) {
        c.at = rows[here].begin;
    } else if (move == Move::kRowEnd) {
        place(here, std::string::npos);
    } else if (move == Move::kLeft) {
        if (c.at > 0) {
            c.at = before(line(), c.at);
        } else if (c.line > 0) {
            --c.line;
            c.at = line().size();
        }
    } else if (c.at < line().size()) {
        c.at = after(line(), c.at);
    } else if (c.line + 1 < page().lines.size()) {
        c = {c.page, c.line + 1, 0};
    }
}

void StoryEdit::place(size_t row, size_t column) {
    _typing = false;
    _column.reset();
    const std::vector<StoryRow> rows = storyRows(page());
    const StoryRow &r = rows[std::min(row, rows.size() - 1)];
    const std::string &text = page().lines[r.line];
    // The end of a row that breaks inside a word is the start of the next.
    const bool insideWord = r.end < text.size() && text[r.end] != ' ';
    size_t at = r.begin;
    for (; column > 0 && at < r.end && !(insideWord && after(text, at) == r.end); --column)
        at = after(text, at);
    _now.caret = {_now.caret.page, r.line, at};
}

void StoryEdit::turnPage(bool back) {
    if (back ? _now.caret.page == 0 : _now.caret.page + 1 == _now.story.pages.size())
        return;
    _typing = false;
    _column.reset();
    _now.caret = {back ? _now.caret.page - 1 : _now.caret.page + 1, 0, 0};
}

bool StoryEdit::addPage() {
    if (_now.story.pages.size() == kMostPages)
        return false;
    change();
    ++_now.caret.page;
    _now.story.pages.insert(_now.story.pages.begin() + std::ptrdiff_t(_now.caret.page), emptyPage());
    _now.caret = {_now.caret.page, 0, 0};
    return true;
}

void StoryEdit::removePage() {
    change();
    std::vector<StoryPage> &pages = _now.story.pages;
    pages.erase(pages.begin() + std::ptrdiff_t(_now.caret.page));
    if (pages.empty())
        pages.push_back(emptyPage());
    _now.caret = {std::min(_now.caret.page, pages.size() - 1), 0, 0};
}

void StoryEdit::setPicture(const std::string &file) {
    if (file == page().picture)
        return;
    change();
    _now.story.pages[_now.caret.page].picture = file;
}

void StoryEdit::setMusic(const std::string &file) {
    if (file == _now.story.music)
        return;
    change();
    _now.story.music = file;
}

bool StoryEdit::undo() {
    if (_undo.empty())
        return false;
    _redo.push_back(std::exchange(_now, std::move(_undo.back())));
    _undo.pop_back();
    _typing = false;
    _column.reset();
    return true;
}

bool StoryEdit::redo() {
    if (_redo.empty())
        return false;
    _undo.push_back(std::exchange(_now, std::move(_redo.back())));
    _redo.pop_back();
    _typing = false;
    _column.reset();
    return true;
}

} // namespace reluva::tilepuzzle
