// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/script_text.h"

#include "engines/strata/game/script.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace reluva::strata::edit {

namespace {

bool continuation(char c) {
    return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
}

bool wordChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

int leadingSpaces(const std::string &s) {
    int n = 0;
    while (n < int(s.size()) && s[size_t(n)] == ' ')
        ++n;
    return n;
}

std::string firstWord(const std::string &line) {
    std::vector<ScriptWord> w;
    size_t comment = 0;
    scriptWords(line, w, comment);
    return w.empty() ? std::string() : w[0].text;
}

bool number(std::string_view s) {
    if (s.empty())
        return false;
    size_t i = s[0] == '-' ? 1 : 0;
    bool digit = false;
    for (; i < s.size(); ++i) {
        if (std::isdigit(static_cast<unsigned char>(s[i])))
            digit = true;
        else if (s[i] != '.')
            return false;
    }
    return digit;
}

bool among(const std::vector<std::string> &list, const std::string &w) {
    return std::find(list.begin(), list.end(), w) != list.end();
}

// Whether word `i` of a line whose words are `w` is a tag, and of what.
enum class TagOf { kNone, kTrigger, kSector, kMonster, kDestination };

TagOf tagKind(const std::vector<ScriptWord> &w, size_t i) {
    if (w.empty() || i == 0)
        return TagOf::kNone;
    const std::string &cmd = w[0].text;
    if (cmd == "on" && i == 2 && w.size() > 1)
        return w[1].text == "trigger"  ? TagOf::kTrigger
               : w[1].text == "enter"  ? TagOf::kSector
               : w[1].text == "killed" ? TagOf::kMonster
                                       : TagOf::kNone;
    if ((cmd == "special" && i == 2) || (cmd == "light" && i == 1))
        return TagOf::kSector;
    if (cmd == "spawn" && i == 2)
        return TagOf::kDestination;
    return TagOf::kNone;
}

} // namespace

void ScriptText::set(std::string_view text) {
    _lines.clear();
    size_t at = 0;
    while (at <= text.size()) {
        size_t nl = text.find('\n', at);
        if (nl == std::string_view::npos)
            nl = text.size();
        std::string line(text.substr(at, nl - at));
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        _lines.push_back(std::move(line));
        at = nl + 1;
    }
    // The newline ending the last line isn't a line of its own.
    if (_lines.size() > 1 && _lines.back().empty())
        _lines.pop_back();
    _cursor = _anchor = {};
    _goal = 0;
    _undo.clear();
    _redo.clear();
    _typing = false;
    _version = _savedVersion = 0;
    _nextVersion = 1;
}

std::string ScriptText::text() const {
    if (_lines.size() == 1 && _lines[0].empty())
        return {};
    std::string out;
    for (const std::string &l : _lines) {
        out += l;
        out += '\n';
    }
    return out;
}

std::string ScriptText::selection() const {
    const TextPlace a = std::min(_cursor, _anchor);
    const TextPlace b = std::max(_cursor, _anchor);
    if (a.line == b.line)
        return _lines[size_t(a.line)].substr(size_t(a.col), size_t(b.col - a.col));
    std::string out = _lines[size_t(a.line)].substr(size_t(a.col)) + "\n";
    for (int l = a.line + 1; l < b.line; ++l)
        out += _lines[size_t(l)] + "\n";
    return out + _lines[size_t(b.line)].substr(0, size_t(b.col));
}

TextPlace ScriptText::clamped(TextPlace p) const {
    p.line = std::clamp(p.line, 0, int(_lines.size()) - 1);
    const std::string &l = _lines[size_t(p.line)];
    p.col = std::clamp(p.col, 0, int(l.size()));
    while (p.col > 0 && p.col < int(l.size()) && continuation(l[size_t(p.col)]))
        --p.col;
    return p;
}

int ScriptText::goalFor(TextPlace p) const {
    const std::string &l = _lines[size_t(p.line)];
    int n = 0;
    for (int i = 0; i < p.col; ++i)
        n += continuation(l[size_t(i)]) ? 0 : 1;
    return n;
}

void ScriptText::place(TextPlace p, bool select) {
    _cursor = clamped(p);
    if (!select)
        _anchor = _cursor;
    _goal = goalFor(_cursor);
    _typing = false;
}

void ScriptText::selectAll() {
    _anchor = {};
    _cursor = {int(_lines.size()) - 1, int(_lines.back().size())};
    _typing = false;
}

void ScriptText::selectWord(TextPlace p) {
    p = clamped(p);
    const std::string &l = _lines[size_t(p.line)];
    int a = p.col;
    int b = p.col;
    while (a > 0 && wordChar(l[size_t(a - 1)]))
        --a;
    while (b < int(l.size()) && wordChar(l[size_t(b)]))
        ++b;
    _anchor = {p.line, a};
    _cursor = {p.line, b};
    _goal = goalFor(_cursor);
    _typing = false;
}

void ScriptText::move(Move m, bool select, int lines) {
    // With a selection and no Shift, left and right go to its start and end.
    if (!select && hasSelection() && (m == Move::kLeft || m == Move::kRight)) {
        place(m == Move::kLeft ? std::min(_cursor, _anchor) : std::max(_cursor, _anchor));
        return;
    }
    TextPlace p = _cursor;
    const std::string &l = _lines[size_t(p.line)];
    bool keepGoal = false;
    switch (m) {
    case Move::kLeft:
        if (p.col > 0) {
            --p.col;
            while (p.col > 0 && continuation(l[size_t(p.col)]))
                --p.col;
        } else if (p.line > 0) {
            --p.line;
            p.col = int(_lines[size_t(p.line)].size());
        }
        break;
    case Move::kRight:
        if (p.col < int(l.size())) {
            ++p.col;
            while (p.col < int(l.size()) && continuation(l[size_t(p.col)]))
                ++p.col;
        } else if (p.line + 1 < int(_lines.size())) {
            ++p.line;
            p.col = 0;
        }
        break;
    case Move::kWordLeft:
        if (p.col == 0 && p.line > 0) {
            --p.line;
            p.col = int(_lines[size_t(p.line)].size());
            break;
        }
        while (p.col > 0 && !wordChar(l[size_t(p.col - 1)]))
            --p.col;
        while (p.col > 0 && wordChar(l[size_t(p.col - 1)]))
            --p.col;
        break;
    case Move::kWordRight:
        if (p.col == int(l.size()) && p.line + 1 < int(_lines.size())) {
            ++p.line;
            p.col = 0;
            break;
        }
        while (p.col < int(l.size()) && !wordChar(l[size_t(p.col)]))
            ++p.col;
        while (p.col < int(l.size()) && wordChar(l[size_t(p.col)]))
            ++p.col;
        break;
    case Move::kUp:
    case Move::kDown: {
        p.line = std::clamp(p.line + (m == Move::kUp ? -lines : lines), 0, int(_lines.size()) - 1);
        const std::string &to = _lines[size_t(p.line)];
        int chars = 0;
        p.col = 0;
        while (p.col < int(to.size()) && chars < _goal) {
            ++p.col;
            while (p.col < int(to.size()) && continuation(to[size_t(p.col)]))
                ++p.col;
            ++chars;
        }
        keepGoal = true;
        break;
    }
    case Move::kHome: {
        // First to the line's text, past its indentation, then to its very start.
        const int text = leadingSpaces(l);
        p.col = p.col == text ? 0 : text;
        break;
    }
    case Move::kEnd:
        p.col = int(l.size());
        break;
    case Move::kTop:
        p = {};
        break;
    case Move::kBottom:
        p = {int(_lines.size()) - 1, int(_lines.back().size())};
        break;
    }
    const int goal = _goal;
    place(p, select);
    if (keepGoal)
        _goal = goal;
}

void ScriptText::remember(bool typing) {
    _redo.clear();
    if (!(typing && _typing)) {
        _undo.push_back({_lines, _cursor, _anchor, _version});
        if (_undo.size() > size_t(kMostUndo))
            _undo.erase(_undo.begin());
    }
    _typing = typing;
    _version = _nextVersion++;
}

void ScriptText::eraseSelection() {
    if (!hasSelection())
        return;
    const TextPlace a = std::min(_cursor, _anchor);
    const TextPlace b = std::max(_cursor, _anchor);
    std::string &first = _lines[size_t(a.line)];
    first = first.substr(0, size_t(a.col)) + _lines[size_t(b.line)].substr(size_t(b.col));
    _lines.erase(_lines.begin() + a.line + 1, _lines.begin() + b.line + 1);
    _cursor = _anchor = a;
}

void ScriptText::insertLines(std::string_view s) {
    std::string &line = _lines[size_t(_cursor.line)];
    const std::string rest = line.substr(size_t(_cursor.col));
    line.resize(size_t(_cursor.col));
    size_t at = 0;
    int l = _cursor.line;
    for (;;) {
        const size_t nl = s.find('\n', at);
        std::string piece(s.substr(at, nl == std::string_view::npos ? std::string_view::npos : nl - at));
        if (!piece.empty() && piece.back() == '\r' && nl != std::string_view::npos)
            piece.pop_back();
        _lines[size_t(l)] += piece;
        if (nl == std::string_view::npos)
            break;
        _lines.insert(_lines.begin() + l + 1, std::string());
        ++l;
        at = nl + 1;
    }
    _cursor = {l, int(_lines[size_t(l)].size())};
    _lines[size_t(l)] += rest;
    _anchor = _cursor;
    _goal = goalFor(_cursor);
}

void ScriptText::type(std::string_view s) {
    std::string clean;
    for (const char c : s) {
        if (c == '\t')
            clean += std::string(size_t(kIndent), ' ');
        else if (c == '\n' || c == '\r') {
            if (!clean.empty())
                type(clean);
            clean.clear();
            if (c == '\n')
                newline();
        } else if (static_cast<unsigned char>(c) >= 0x20 && c != 0x7f)
            clean += c;
    }
    if (clean.empty())
        return;
    // A word typed on and on is one step of undo; a space ends it, as does anything but typing.
    const bool word = std::all_of(clean.begin(), clean.end(), [](char c) { return c != ' '; });
    remember(word && !hasSelection());
    eraseSelection();
    insertLines(clean);
    _typing = word;
    // An end or else typed on a line of its own goes out a step at once, as the block it ends does.
    const std::string &l = _lines[size_t(_cursor.line)];
    const std::string rest = l.substr(size_t(leadingSpaces(l)));
    if ((rest == "end" || rest == "else") && _cursor.col == int(l.size()))
        reindent(_cursor.line);
}

void ScriptText::paste(std::string_view s) {
    if (s.empty() && !hasSelection())
        return;
    remember(false);
    eraseSelection();
    std::string clean;
    for (const char c : s)
        if (c == '\t')
            clean += std::string(size_t(kIndent), ' ');
        else if (c == '\n' || (static_cast<unsigned char>(c) >= 0x20 && c != 0x7f))
            clean += c;
    insertLines(clean);
    _typing = false;
}

int ScriptText::depth(int line) const {
    int d = 0;
    for (int l = 0; l < line && l < int(_lines.size()); ++l) {
        const std::string w = firstWord(_lines[size_t(l)]);
        if (w == "on" || w == "if")
            ++d;
        else if (w == "end")
            d = std::max(0, d - 1);
    }
    if (line < int(_lines.size())) {
        const std::string w = firstWord(_lines[size_t(line)]);
        if (w == "end" || w == "else")
            d = std::max(0, d - 1);
    }
    return d;
}

void ScriptText::reindent(int line) {
    std::string &l = _lines[size_t(line)];
    const int had = leadingSpaces(l);
    const int want = depth(line) * kIndent;
    l = std::string(size_t(want), ' ') + l.substr(size_t(had));
    for (TextPlace *p : {&_cursor, &_anchor})
        if (p->line == line)
            p->col = std::max(want, p->col - had + want);
}

void ScriptText::newline() {
    remember(false);
    eraseSelection();
    const int line = _cursor.line;
    std::string &l = _lines[size_t(line)];
    std::string rest = l.substr(size_t(_cursor.col));
    l.resize(size_t(_cursor.col));
    // The spaces either side of where the line's broken go.
    while (!l.empty() && l.back() == ' ')
        l.pop_back();
    rest.erase(0, size_t(leadingSpaces(rest)));
    const std::string w = firstWord(l);
    if (w == "end" || w == "else")
        reindent(line);
    _lines.insert(_lines.begin() + line + 1, rest);
    reindent(line + 1);
    _cursor = _anchor = {line + 1, depth(line + 1) * kIndent};
    _goal = goalFor(_cursor);
    _typing = false;
}

void ScriptText::backspace() {
    if (hasSelection()) {
        remember(false);
        eraseSelection();
        return;
    }
    if (_cursor.col == 0 && _cursor.line == 0)
        return;
    remember(false);
    const TextPlace to = _cursor;
    move(Move::kLeft);
    _anchor = to;
    eraseSelection();
    _goal = goalFor(_cursor);
}

void ScriptText::del() {
    if (hasSelection()) {
        remember(false);
        eraseSelection();
        return;
    }
    if (_cursor.line + 1 == int(_lines.size()) && _cursor.col == int(_lines.back().size()))
        return;
    remember(false);
    const TextPlace from = _cursor;
    move(Move::kRight);
    _anchor = from;
    eraseSelection();
    _goal = goalFor(_cursor);
}

void ScriptText::indent(bool out) {
    remember(false);
    const int a = std::min(_cursor.line, _anchor.line);
    const int b = std::max(_cursor.line, _anchor.line);
    for (int line = a; line <= b; ++line) {
        std::string &l = _lines[size_t(line)];
        const int by = out ? -std::min(kIndent, leadingSpaces(l)) : kIndent;
        if (by > 0)
            l.insert(0, size_t(by), ' ');
        else
            l.erase(0, size_t(-by));
        for (TextPlace *p : {&_cursor, &_anchor})
            if (p->line == line)
                p->col = std::max(0, p->col + by);
    }
    _goal = goalFor(_cursor);
}

void ScriptText::complete(int from, std::string_view with) {
    remember(false);
    std::string &l = _lines[size_t(_cursor.line)];
    from = std::clamp(from, 0, _cursor.col);
    l.replace(size_t(from), size_t(_cursor.col - from), with);
    _cursor = _anchor = {_cursor.line, from + int(with.size())};
    _goal = goalFor(_cursor);
    _typing = false;
}

bool ScriptText::undo() {
    if (_undo.empty())
        return false;
    _redo.push_back({_lines, _cursor, _anchor, _version});
    State s = std::move(_undo.back());
    _undo.pop_back();
    _lines = std::move(s.lines);
    _cursor = s.cursor;
    _anchor = s.anchor;
    _version = s.version;
    _goal = goalFor(_cursor);
    _typing = false;
    return true;
}

bool ScriptText::redo() {
    if (_redo.empty())
        return false;
    _undo.push_back({_lines, _cursor, _anchor, _version});
    State s = std::move(_redo.back());
    _redo.pop_back();
    _lines = std::move(s.lines);
    _cursor = s.cursor;
    _anchor = s.anchor;
    _version = s.version;
    _goal = goalFor(_cursor);
    _typing = false;
    return true;
}

std::vector<ColourSpan> colourLine(std::string_view line, const ThingCatalog &things) {
    using C = ScriptColour;
    std::vector<ScriptWord> w;
    size_t comment = 0;
    const bool closed = scriptWords(line, w, comment);
    std::vector<ColourSpan> out;
    const std::string cmd = w.empty() ? std::string() : w[0].text;
    static const std::vector<std::string> kActions = scriptActions();
    static const std::vector<std::string> kSounds = scriptSounds();
    for (size_t i = 0; i < w.size(); ++i) {
        const std::string &s = w[i].text;
        C c = C::kPlain;
        if (s[0] == '"')
            c = cmd == "message" && i == 1 ? C::kText : C::kUnknown;
        else if (i == 0)
            c = s == "on" || s == "end" || s == "if" || s == "else" ? C::kKeyword
                : among(scriptCommands(), s)                        ? C::kCommand
                                                                    : C::kUnknown;
        else if (cmd == "on" && i == 1)
            c = among(scriptEvents(), s) ? C::kEvent : C::kUnknown;
        else if (cmd == "if" && i == 1 && s == "not")
            c = C::kKeyword;
        else if (cmd == "if" && among(scriptComparisons(), s))
            c = C::kCompare;
        else if (cmd == "special" && i == 1)
            c = among(kActions, s) ? C::kName : C::kUnknown;
        else if (cmd == "sound" && i == 1)
            c = among(kSounds, s) ? C::kName : C::kUnknown;
        else if ((cmd == "spawn" || cmd == "give") && i == 1)
            c = things.find(s) >= 0 ? C::kName : C::kUnknown;
        else if (number(s))
            c = C::kNumber;
        else if (scriptName(s))
            c = C::kVariable;
        else
            c = C::kUnknown;
        // A quote left open runs to the line's end: it's the last word.
        if (!closed && i + 1 == w.size())
            c = C::kUnknown;
        out.push_back({w[i].at, w[i].at + s.size(), c});
    }
    if (comment < line.size())
        out.push_back({comment, line.size(), C::kComment});
    return out;
}

ScriptFacts scriptFacts(const Level &level, const ThingCatalog &things) {
    std::set<int> trigger;
    std::set<int> sector;
    std::set<int> monster;
    std::set<int> destination;
    for (const Wall &w : level.walls)
        if (w.special.action == Action::kScript && w.tag > 0)
            trigger.insert(w.tag);
    for (const Sector &s : level.sectors)
        if (s.tag > 0)
            sector.insert(s.tag);
    for (const Thing &t : level.things) {
        if (t.tag <= 0)
            continue;
        const int def = things.find(t.type);
        if (def >= 0 && things[def].kind == ThingKind::kMonster)
            monster.insert(t.tag);
        if (t.type == "teleport_dest")
            destination.insert(t.tag);
    }
    return {{trigger.begin(), trigger.end()},
            {sector.begin(), sector.end()},
            {monster.begin(), monster.end()},
            {destination.begin(), destination.end()}};
}

Completion complete(const ScriptText &text, const ThingCatalog &things, const ScriptFacts &facts) {
    const TextPlace at = text.cursor();
    const std::string &line = text.lines()[size_t(at.line)];
    Completion out;
    // The word being typed: letters, digits and _, or a comparison's characters.
    int from = at.col;
    const auto partOfWord = [](char c) { return wordChar(c) || c == '=' || c == '<' || c == '>' || c == '!'; };
    while (from > 0 && partOfWord(line[size_t(from - 1)]))
        --from;
    out.from = from;
    std::vector<ScriptWord> before;
    size_t comment = 0;
    if (!scriptWords(std::string_view(line).substr(0, size_t(from)), before, comment) || comment < size_t(from))
        return out;
    const std::string typed = line.substr(size_t(from), size_t(at.col - from));
    const size_t index = before.size();
    const std::string cmd = index > 0 ? before[0].text : std::string();

    // The script's variables, wherever they're set, added to or tested: not the word being typed.
    std::set<std::string> variables;
    for (size_t n = 0; n < text.lines().size(); ++n) {
        std::vector<ScriptWord> w;
        size_t c = 0;
        scriptWords(text.lines()[n], w, c);
        if (w.size() >= 2 && (w[0].text == "set" || w[0].text == "add" || w[0].text == "if"))
            for (size_t i = 1; i < w.size(); ++i)
                if (scriptName(w[i].text) && w[i].text != "not" && !(int(n) == at.line && w[i].at == size_t(from)))
                    variables.insert(w[i].text);
    }
    std::vector<std::string> choices;
    const auto addAll = [&](const std::vector<std::string> &list) {
        choices.insert(choices.end(), list.begin(), list.end());
    };
    const auto addTags = [&](const std::vector<int> &tags) {
        for (const int t : tags)
            choices.push_back(std::to_string(t));
    };
    const auto addVariables = [&] { choices.insert(choices.end(), variables.begin(), variables.end()); };
    if (index == 0) {
        if (text.depth(at.line) == 0 && firstWord(line) != "end" && firstWord(line) != "else")
            choices = {"on"};
        else {
            choices = {"if", "else", "end"};
            addAll(scriptCommands());
        }
    } else if (cmd == "on" && index == 1) {
        addAll(scriptEvents());
    } else if (cmd == "special" && index == 1) {
        addAll(scriptActions());
    } else if (cmd == "sound" && index == 1) {
        addAll(scriptSounds());
    } else if ((cmd == "spawn" || cmd == "give") && index == 1) {
        for (const ThingDef &d : things.defs()) {
            const ThingKind k = d.kind;
            if (cmd == "give" ? k == ThingKind::kPickup : k != ThingKind::kPlayerStart && k != ThingKind::kTeleportDest)
                choices.push_back(d.name);
        }
    } else if ((cmd == "set" || cmd == "add") && index == 1) {
        addVariables();
    } else if ((cmd == "set" || cmd == "add") && index == 2) {
        addVariables();
    } else if (cmd == "if" && index == 1) {
        choices = {"not"};
        addVariables();
    } else if (cmd == "if" && index == 2 && before[1].text != "not") {
        addAll(scriptComparisons());
    } else if (cmd == "if" && (index == 2 || index == 3)) {
        addVariables();
    } else {
        std::vector<ScriptWord> words = before;
        words.push_back({size_t(from), typed});
        switch (tagKind(words, index)) {
        case TagOf::kTrigger:
            addTags(facts.triggerTags);
            break;
        case TagOf::kSector:
            addTags(facts.sectorTags);
            break;
        case TagOf::kMonster:
            addTags(facts.monsterTags);
            break;
        case TagOf::kDestination:
            addTags(facts.destinationTags);
            break;
        case TagOf::kNone:
            break;
        }
    }
    for (const std::string &c : choices)
        if (c.starts_with(typed) && !among(out.choices, c))
            out.choices.push_back(c);
    return out;
}

std::optional<int> tagAt(std::string_view line, size_t col) {
    std::vector<ScriptWord> w;
    size_t comment = 0;
    scriptWords(line, w, comment);
    for (size_t i = 0; i < w.size(); ++i)
        if (col >= w[i].at && col <= w[i].at + w[i].text.size() && tagKind(w, i) != TagOf::kNone) {
            const std::string &s = w[i].text;
            if (s.empty() || s.size() > 7 ||
                !std::all_of(s.begin(), s.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); }))
                return std::nullopt;
            const int tag = std::stoi(s);
            return tag > 0 ? std::optional<int>(tag) : std::nullopt;
        }
    return std::nullopt;
}

} // namespace reluva::strata::edit
