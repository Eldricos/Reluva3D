// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's script page: the open map's script, edited with its
// words coloured, its mistakes and warnings shown on their lines as it's
// typed, and what a word could be offered as it's typed.

#include "engines/strata/editor/editor.h"

#include "engines/strata/editor/checks.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/script.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>

namespace reluva::strata {

namespace {

constexpr Rgba kPage{16, 19, 24, 255};
constexpr Rgba kGutter{24, 28, 35, 255};
constexpr Rgba kBarColour{34, 40, 48, 255};
constexpr Rgba kLineColour{60, 70, 82, 255};
constexpr Rgba kSelection{50, 80, 120, 255};
constexpr Rgba kCurrentLine{26, 31, 39, 255};
constexpr Rgba kNumber{100, 110, 120, 255};
constexpr Rgba kTextColour{220, 228, 232, 255};
constexpr Rgba kDimColour{140, 152, 160, 255};
constexpr Rgba kErrorColour{255, 110, 90, 255};
constexpr Rgba kWarningColour{255, 200, 90, 255};
constexpr Rgba kCursorColour{255, 255, 255, 255};
constexpr size_t kMostShownProblems = 4;
constexpr size_t kMostShownChoices = 8;

Rgba colourOf(edit::ScriptColour c) {
    using C = edit::ScriptColour;
    switch (c) {
    case C::kKeyword:
        return {200, 150, 255, 255};
    case C::kEvent:
        return {255, 200, 90, 255};
    case C::kCommand:
        return {110, 180, 255, 255};
    case C::kName:
        return {120, 220, 160, 255};
    case C::kNumber:
        return {240, 150, 100, 255};
    case C::kText:
        return {230, 215, 140, 255};
    case C::kComment:
        return {110, 122, 134, 255};
    case C::kVariable:
        return {150, 220, 230, 255};
    case C::kCompare:
        return {200, 200, 210, 255};
    case C::kUnknown:
        return kErrorColour;
    case C::kPlain:
        break;
    }
    return kTextColour;
}

bool control(const Event &e) {
    return (e.mods & keymod::kCtrl) != 0;
}

bool shifted(const Event &e) {
    return (e.mods & keymod::kShift) != 0;
}

int leading(const std::string &s) {
    int n = 0;
    while (n < int(s.size()) && s[size_t(n)] == ' ')
        ++n;
    return n;
}

} // namespace

const std::vector<std::string> &Editor::completions() const {
    static const std::vector<std::string> kNone;
    return _completion ? _completion->choices : kNone;
}

bool Editor::scriptUnsaved() const {
    return !_scriptFor.empty() && _scriptFor == _mapName && _script.dirty();
}

void Editor::openScript() {
    if (!hasMap()) {
        status("Open a map first: a script is a map's.");
        return;
    }
    // Read again unless it has changes of its own: it may have been changed in another editor since.
    if (_scriptFor != _mapName || !_script.dirty()) {
        const std::string text = readScript(_content.project.mapFile(_mapName));
        if (_scriptFor != _mapName || text != _script.text()) {
            _script.set(text);
            _scriptTop = 0;
        }
        _scriptFor = _mapName;
    }
    _scripting = true;
    _3d = false;
    _completion.reset();
    _sys.setTextInput(true);
    _scriptInput = true;
    refreshScript();
    status("The script of " + _mapName + ": F4 goes back to the map.");
}

void Editor::closeScript() {
    _scripting = false;
    _scriptDragging = false;
    _completion.reset();
    _sys.setTextInput(false);
    _scriptInput = false;
}

Error Editor::saveScript() {
    if (!scriptUnsaved())
        return Error::success();
    const auto file = scriptFile(_content.project.mapFile(_mapName));
    std::error_code ec;
    const std::string text = _script.text();
    // A script of nothing but spaces is none: its file goes.
    if (std::all_of(text.begin(), text.end(), [](char c) { return c == ' ' || c == '\n'; })) {
        std::filesystem::remove(file, ec);
        if (ec)
            return Error::fail("the script's file can't be taken away: " + ec.message());
    } else {
        std::ofstream out(file, std::ios::binary);
        out << text;
        out.close();
        if (!out)
            return Error::fail("the script can't be written to " + file.filename().string());
    }
    _script.saved();
    _level.script = text;
    return Error::success();
}

void Editor::refreshScript() {
    _scriptProblems.clear();
    Script compiled;
    if (const auto e = compileScript(_script.text(), _content.things, compiled)) {
        _scriptProblems.push_back({e->line, e->message, true});
        return;
    }
    for (const ScriptNote &n : scriptNotes(_level, _content.things, compiled))
        _scriptProblems.push_back(
            {n.line, n.line > 0 ? "Line " + std::to_string(n.line) + " " + n.text : n.text, false});
    std::stable_sort(_scriptProblems.begin(), _scriptProblems.end(),
                     [](const ScriptProblem &a, const ScriptProblem &b) { return a.line < b.line; });
}

void Editor::keepCursorInView() {
    const int line = _script.cursor().line;
    const int rows = std::max(1, _scriptRows);
    if (line < _scriptTop)
        _scriptTop = line;
    else if (line >= _scriptTop + rows)
        _scriptTop = line - rows + 1;
    _scriptTop = std::clamp(_scriptTop, 0, std::max(0, int(_script.lines().size()) - 1));
}

void Editor::scriptEdited() {
    refreshScript();
    keepCursorInView();
    if (_completion)
        openCompletion(true);
}

void Editor::openCompletion(bool asked) {
    const edit::Completion c = edit::complete(_script, _content.things, edit::scriptFacts(_level, _content.things));
    const std::string &line = _script.lines()[size_t(_script.cursor().line)];
    const std::string typed = line.substr(size_t(c.from), size_t(_script.cursor().col - c.from));
    // Typed, it offers something only once a word's begun, and not the word already there.
    const bool nothing =
        c.choices.empty() || (!asked && (typed.empty() || (c.choices.size() == 1 && c.choices[0] == typed)));
    if (nothing) {
        _completion.reset();
        return;
    }
    const std::string picked = _completion && _completionPick < int(_completion->choices.size())
                                   ? _completion->choices[size_t(_completionPick)]
                                   : "";
    _completion = c;
    const auto at = std::find(c.choices.begin(), c.choices.end(), picked);
    _completionPick = at == c.choices.end() ? 0 : int(at - c.choices.begin());
}

void Editor::acceptCompletion() {
    if (!_completion || _completion->choices.empty())
        return;
    const std::string choice = _completion->choices[size_t(_completionPick)];
    const int from = _completion->from;
    _completion.reset();
    _script.complete(from, choice);
    scriptEdited();
}

float Editor::scriptX(const std::string &line, int col) const {
    // Indentation drawn wider than a space, so the blocks show.
    const float size = 15 * _u;
    const float step = float(_canvas.textWidth("n", size));
    const int lead = leading(line);
    if (col <= lead)
        return float(col) * step;
    return float(lead) * step + float(_canvas.textWidth(line.substr(size_t(lead), size_t(col - lead)), size));
}

std::pair<int, int> Editor::scriptScreenPlace(edit::TextPlace p) const {
    const std::string &line = _script.lines()[size_t(p.line)];
    return {_scriptTextX + int(scriptX(line, p.col)),
            _scriptTextY + (p.line - _scriptTop) * _scriptRowH + _scriptRowH / 2};
}

edit::TextPlace Editor::scriptPlaceAt(int x, int y) const {
    const auto &lines = _script.lines();
    const int row = y < _scriptTextY ? -1 : (y - _scriptTextY) / std::max(1, _scriptRowH);
    const int line = std::clamp(_scriptTop + row, 0, int(lines.size()) - 1);
    const std::string &l = lines[size_t(line)];
    const float want = float(x - _scriptTextX);
    int best = 0;
    float bestDistance = 1e30f;
    for (int col = 0; col <= int(l.size()); ++col) {
        if (col < int(l.size()) && (static_cast<unsigned char>(l[size_t(col)]) & 0xc0) == 0x80)
            continue;
        const float d = std::fabs(scriptX(l, col) - want);
        if (d < bestDistance) {
            bestDistance = d;
            best = col;
        }
    }
    return {line, best};
}

void Editor::scriptEvent(const Event &e) {
    // The text a key with Ctrl makes comes straight after it, if it comes at all.
    const bool swallow = _swallowText;
    if (e.type != EventType::kKeyUp)
        _swallowText = false;
    switch (e.type) {
    case EventType::kTextInput:
        if (swallow)
            return;
        _script.type(e.text);
        refreshScript();
        keepCursorInView();
        // A word's letters, digits or _ go on offering; anything else closes what's offered.
        if (e.text[0] != '\0' && (std::isalnum(static_cast<unsigned char>(e.text[0])) || e.text[0] == '_' ||
                                  e.text[0] == '=' || e.text[0] == '<' || e.text[0] == '>' || e.text[0] == '!'))
            openCompletion(false);
        else
            _completion.reset();
        return;
    case EventType::kKeyDown:
        scriptKey(e);
        return;
    case EventType::kMouseDown: {
        if (e.button != MouseButton::kLeft)
            return;
        for (auto it = _hits.rbegin(); it != _hits.rend(); ++it)
            if (e.mouseX >= it->x && e.mouseY >= it->y && e.mouseX < it->x + it->w && e.mouseY < it->y + it->h &&
                it->click) {
                const auto fn = it->click;
                fn();
                return;
            }
        if (e.mouseY < _scriptTextY || e.mouseX < _scriptTextX - int(8 * _u))
            return;
        const edit::TextPlace p = scriptPlaceAt(e.mouseX, e.mouseY);
        _completion.reset();
        if (control(e)) {
            if (const auto tag = edit::tagAt(_script.lines()[size_t(p.line)], size_t(p.col))) {
                closeScript();
                findTag(*tag);
                return;
            }
        }
        if (e.clicks >= 2)
            _script.selectWord(p);
        else
            _script.place(p, shifted(e));
        _scriptDragging = e.clicks < 2;
        return;
    }
    case EventType::kMouseMove:
        if (_scriptDragging)
            _script.place(scriptPlaceAt(e.mouseX, e.mouseY), true);
        return;
    case EventType::kMouseUp:
        _scriptDragging = false;
        return;
    case EventType::kMouseWheel:
        _scriptTop = std::clamp(_scriptTop - e.wheelY * 3, 0, std::max(0, int(_script.lines().size()) - 1));
        return;
    default:
        return;
    }
}

void Editor::scriptKey(const Event &e) {
    const uint32_t k = e.key;
    const bool ctrl = control(e);
    const bool shift = shifted(e);
    _swallowText = ctrl;
    if (_completion) {
        const int n = int(_completion->choices.size());
        if (k == key::kUp || k == key::kDown) {
            _completionPick = (_completionPick + (k == key::kUp ? n - 1 : 1)) % n;
            return;
        }
        if (k == key::kTab || k == key::kReturn || k == key::kKpEnter) {
            acceptCompletion();
            return;
        }
        if (k == key::kEscape) {
            _completion.reset();
            return;
        }
    }
    using Move = edit::ScriptText::Move;
    const auto moveBy = [&](Move m, int lines = 1) {
        _script.move(m, shift, lines);
        _completion.reset();
        keepCursorInView();
    };
    if (k == key::kEscape || k == key::kF1 + 3) {
        closeScript();
        status("Back to the map." +
               std::string(scriptUnsaved() ? " The script's changes are kept until you save." : ""));
        return;
    }
    if (k == key::kF1) {
        _popup = Popup::kHelp;
        _scroll = 0;
        return;
    }
    if (k == key::kF1 + 4) {
        runChecks();
        return;
    }
    if (k == key::kF1 + 8) {
        testPlay(shift);
        return;
    }
    if (ctrl) {
        switch (k) {
        case 's':
            save();
            return;
        case 'z':
            if (shift ? _script.redo() : _script.undo())
                scriptEdited();
            return;
        case 'y':
            if (_script.redo())
                scriptEdited();
            return;
        case 'a':
            _script.selectAll();
            return;
        case 'c':
        case 'x':
            if (!_script.hasSelection())
                return;
            _sys.setClipboardText(_script.selection());
            if (k == 'x') {
                _script.backspace();
                scriptEdited();
            }
            return;
        case 'v':
            _script.paste(_sys.clipboardText());
            _completion.reset();
            scriptEdited();
            return;
        case key::kSpace:
            openCompletion(true);
            if (!_completion)
                status("Nothing to offer here.");
            return;
        case key::kLeft:
            moveBy(Move::kWordLeft);
            return;
        case key::kRight:
            moveBy(Move::kWordRight);
            return;
        case key::kHome:
            moveBy(Move::kTop);
            return;
        case key::kEnd:
            moveBy(Move::kBottom);
            return;
        default:
            return;
        }
    }
    switch (k) {
    case key::kLeft:
        moveBy(Move::kLeft);
        return;
    case key::kRight:
        moveBy(Move::kRight);
        return;
    case key::kUp:
        moveBy(Move::kUp);
        return;
    case key::kDown:
        moveBy(Move::kDown);
        return;
    case key::kHome:
        moveBy(Move::kHome);
        return;
    case key::kEnd:
        moveBy(Move::kEnd);
        return;
    case key::kPageUp:
        moveBy(Move::kUp, std::max(1, _scriptRows - 1));
        return;
    case key::kPageDown:
        moveBy(Move::kDown, std::max(1, _scriptRows - 1));
        return;
    case key::kReturn:
    case key::kKpEnter:
        _completion.reset();
        _script.newline();
        scriptEdited();
        return;
    case key::kBackspace:
        _script.backspace();
        scriptEdited();
        if (_completion)
            openCompletion(false);
        return;
    case key::kDelete:
        _completion.reset();
        _script.del();
        scriptEdited();
        return;
    case key::kTab:
        // Lines selected, or Shift, move a step in or out; else the cursor goes on a step.
        if (shift || _script.cursor().line != _script.anchor().line)
            _script.indent(shift);
        else
            _script.type(std::string(size_t(edit::ScriptText::kIndent), ' '));
        scriptEdited();
        return;
    default:
        return;
    }
}

void Editor::drawScript() {
    Canvas &c = _canvas;
    const int top = _toolbarH;
    const int bottom = _h - _statusH;
    const float size = 15 * _u;
    const int rowH = int(20 * _u);
    c.fill(0, top, _w, bottom - top, kPage);

    // Its title and buttons.
    const int barH = int(34 * _u);
    c.fill(0, top, _w, barH, kBarColour);
    c.fill(0, top + barH - 1, _w, 1, kLineColour);
    const std::string title = "Script of " + _mapName + (scriptUnsaved() ? "  (changed, not saved)" : "");
    c.text(int(12 * _u), top + (barH - c.lineHeight(size)) / 2, title, size, kTextColour, true);
    const int bw = int(170 * _u);
    const int bh = int(26 * _u);
    button(_w - bw - int(10 * _u), top + (barH - bh) / 2, bw, bh, "Back to the map (F4)", [this] { closeScript(); });
    button(_w - bw * 2 - int(20 * _u), top + (barH - bh) / 2, bw, bh, "Save (Ctrl+S)", [this] { save(); });

    // Its problems, below the text: each goes to its line when clicked.
    const size_t shown = std::min(_scriptProblems.size(), kMostShownProblems);
    const int problemsH = int(shown + (_scriptProblems.size() > shown ? 1 : 0)) * rowH + int(10 * _u);
    const int problemsY = bottom - std::max(problemsH, rowH + int(10 * _u));
    c.fill(0, problemsY, _w, bottom - problemsY, kBarColour);
    c.fill(0, problemsY, _w, 1, kLineColour);
    int py = problemsY + int(5 * _u);
    if (_scriptProblems.empty())
        c.text(int(12 * _u), py, "No problems: the script compiles, and the map has everything it names.", size,
               kDimColour);
    for (size_t i = 0; i < shown; ++i) {
        const ScriptProblem &p = _scriptProblems[i];
        const std::string text = p.error ? "Line " + std::to_string(p.line) + ": " + p.text + "." : p.text;
        c.text(int(12 * _u), py, text, size, p.error ? kErrorColour : kWarningColour);
        if (p.line > 0)
            _nextHits.push_back({0,
                                 py,
                                 _w,
                                 rowH,
                                 [this, line = p.line] {
                                     _script.place({line - 1, 0});
                                     _scriptTop = std::max(0, line - 1 - _scriptRows / 2);
                                     _completion.reset();
                                 },
                                 {},
                                 "Problem " + std::to_string(i + 1)});
        py += rowH;
    }
    if (_scriptProblems.size() > shown)
        c.text(int(12 * _u), py, "and " + std::to_string(_scriptProblems.size() - shown) + " more: F5 lists them all.",
               size, kDimColour);

    // The lines, numbered.
    const int textTop = top + barH + int(4 * _u);
    const int gutterW = c.textWidth("00000", size) + int(12 * _u);
    c.fill(0, top + barH, gutterW, problemsY - top - barH, kGutter);
    _scriptRowH = rowH;
    _scriptRows = std::max(1, (problemsY - textTop) / rowH);
    _scriptTextX = gutterW + int(10 * _u);
    _scriptTextY = textTop;
    const auto &lines = _script.lines();
    _scriptTop = std::clamp(_scriptTop, 0, std::max(0, int(lines.size()) - 1));
    std::vector<int> errorLines;
    std::vector<int> warningLines;
    for (const ScriptProblem &p : _scriptProblems)
        (p.error ? errorLines : warningLines).push_back(p.line);
    const edit::TextPlace selFrom = std::min(_script.cursor(), _script.anchor());
    const edit::TextPlace selTo = std::max(_script.cursor(), _script.anchor());
    const int textH = c.lineHeight(size);
    for (int row = 0; row < _scriptRows && _scriptTop + row < int(lines.size()); ++row) {
        const int n = _scriptTop + row;
        const std::string &line = lines[size_t(n)];
        const int y = textTop + row * rowH;
        const int ty = y + (rowH - textH) / 2;
        const bool error = std::find(errorLines.begin(), errorLines.end(), n + 1) != errorLines.end();
        const bool warning = std::find(warningLines.begin(), warningLines.end(), n + 1) != warningLines.end();
        if (n == _script.cursor().line && !_script.hasSelection())
            c.fill(gutterW, y, _w - gutterW, rowH, kCurrentLine);
        const std::string number = std::to_string(n + 1);
        c.text(gutterW - int(6 * _u) - c.textWidth(number, size), ty, number, size,
               error     ? kErrorColour
               : warning ? kWarningColour
                         : kNumber);
        // The selection behind the text.
        if (_script.hasSelection() && n >= selFrom.line && n <= selTo.line) {
            const int a = n == selFrom.line ? selFrom.col : 0;
            const int b = n == selTo.line ? selTo.col : int(line.size());
            const float x0 = scriptX(line, a);
            const float x1 = scriptX(line, b) + (n < selTo.line ? float(c.textWidth(" ", size)) : 0);
            c.fill(_scriptTextX + int(x0), y, std::max(1, int(x1 - x0)), rowH, kSelection);
        }
        for (const edit::ColourSpan &s : edit::colourLine(line, _content.things))
            c.text(_scriptTextX + int(scriptX(line, int(s.from))), ty, line.substr(s.from, s.to - s.from), size,
                   colourOf(s.colour));
        // A line with a mistake is underlined, from its text's start to its end.
        if ((error || warning) && !line.empty()) {
            const float x0 = scriptX(line, leading(line));
            const float x1 = scriptX(line, int(line.size()));
            c.fill(_scriptTextX + int(x0), y + rowH - int(3 * _u), std::max(1, int(x1 - x0)), std::max(1, int(2 * _u)),
                   error ? kErrorColour : kWarningColour);
        }
        if (n == _script.cursor().line) {
            const int cx = _scriptTextX + int(scriptX(line, _script.cursor().col));
            c.fill(cx, y + int(2 * _u), std::max(1, int(2 * _u)), rowH - int(4 * _u), kCursorColour);
        }
    }

    // What the word being typed could be, under it.
    if (_completion && !_completion->choices.empty()) {
        const edit::TextPlace at = _script.cursor();
        const int row = at.line - _scriptTop;
        const std::string &line = lines[size_t(at.line)];
        const int x = _scriptTextX + int(scriptX(line, _completion->from));
        const size_t n = _completion->choices.size();
        const size_t first = size_t(std::max(0, _completionPick - int(kMostShownChoices) + 1));
        const size_t count = std::min(n - first, kMostShownChoices);
        int w = int(120 * _u);
        for (size_t i = first; i < first + count; ++i)
            w = std::max(w, c.textWidth(_completion->choices[i], size) + int(20 * _u));
        int y = textTop + (row + 1) * rowH;
        if (y + int(count) * rowH > problemsY)
            y = textTop + row * rowH - int(count) * rowH;
        c.fill(x, y, w, int(count) * rowH, kBarColour);
        c.frame(x, y, w, int(count) * rowH, kLineColour);
        for (size_t i = first; i < first + count; ++i) {
            const int ry = y + int(i - first) * rowH;
            if (int(i) == _completionPick)
                c.fill(x + 1, ry, w - 2, rowH, kSelection);
            c.text(x + int(8 * _u), ry + (rowH - textH) / 2, _completion->choices[i], size, kTextColour);
            _nextHits.push_back({x,
                                 ry,
                                 w,
                                 rowH,
                                 [this, i] {
                                     _completionPick = int(i);
                                     acceptCompletion();
                                 },
                                 {},
                                 "Choice " + _completion->choices[i]});
        }
        if (n > count)
            c.text(x + w + int(6 * _u), y, std::to_string(n) + " in all", 13 * _u, kDimColour);
    }
}

} // namespace reluva::strata
