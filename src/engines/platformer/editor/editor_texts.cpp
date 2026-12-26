// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's Texts panel: story.txt, ending.txt and readme.txt typed over
// the level, with the game's screen under them showing them as it will.

#include "common/fs.h"
#include "common/text.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/formats/story.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/render/canvas.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstring>

namespace reluva::platformer {

namespace {

constexpr int kRowH = 11;
// The text's box, in the map's part of the screen, and its lines as typed.
constexpr int kBoxX = 8;
constexpr int kBoxTop = 16; // below the map's top
// A logical line's columns: wide enough that no line is broken, for moving by the file's own lines.
constexpr int kWhole = int(Editor::kMaxGameText) + 1;
constexpr size_t kUndoSteps = 200;

const Color kBackground = {28, 28, 40};
const Color kLabelColour = {160, 160, 184};
const Color kYellow = {255, 255, 85};
const Color kWhite = {255, 255, 255};
const Color kBlack = {0, 0, 0};
const Color kRed = {255, 96, 96};
const Color kMarkup = {85, 255, 255};

std::string clip(const std::string &text, int width) {
    const int columns = std::max(1, width / font::kAdvance);
    return int(text.size()) <= columns ? text : text.substr(0, size_t(std::max(1, columns - 1))) + "~";
}

// Lines of at most `columns`, broken between words where they can be.
std::vector<std::string> wrapped(const std::string &text, int columns) {
    return wrapWords(text, size_t(std::max(1, columns)));
}

// The text the game shows for a story or an ending as it's typed: the ending's own words when it has none.
std::string screenText(Editor::GameText which, const std::string &text, const std::string &title) {
    return which == Editor::GameText::kEnding ? endingText(text, title) : text;
}

} // namespace

const char *Editor::gameTextFile(GameText which) {
    switch (which) {
    case GameText::kStory:
        return "story.txt";
    case GameText::kEnding:
        return "ending.txt";
    case GameText::kReadme:
        break;
    }
    return "readme.txt";
}

void Editor::readTexts() {
    for (int i = 0; i < kGameTexts; ++i) {
        TextFile &f = _texts[size_t(i)];
        f = {};
        const char *name = gameTextFile(GameText(i));
        std::string text;
        if (const auto found = fs::findFile(_dir, name)) {
            if (!readText(*found, text, kMaxGameText)) {
                f.readable = false;
                f.problem = std::string(name) + " is over 1 MB or can't be read: the editor leaves it as it is";
                continue;
            }
        }
        // Typed with \n alone; a file's \r\n are saved so.
        std::string lines;
        lines.reserve(text.size());
        for (size_t at = 0; at < text.size(); ++at)
            if (!(text[at] == '\r' && at + 1 < text.size() && text[at + 1] == '\n'))
                lines += text[at];
        f.saved = lines;
        f.edit = TextEdit(std::move(lines), true, kMaxGameText);
        f.edit.start();
    }
}

bool Editor::saveTexts() {
    for (int i = 0; i < kGameTexts; ++i) {
        TextFile &f = _texts[size_t(i)];
        if (!textDirty(GameText(i)))
            continue;
        const char *name = gameTextFile(GameText(i));
        const auto found = fs::findFile(_dir, name);
        if (const Error e = writeText(found ? *found : _dir / name, f.edit.text())) {
            message(std::string("Couldn't save ") + name + ": " + e.message);
            return false;
        }
        f.saved = f.edit.text();
        f.run = 0;
    }
    return true;
}

bool Editor::textDirty(GameText which) const {
    const TextFile &f = _texts[size_t(which)];
    return f.readable && f.edit.text() != f.saved;
}

bool Editor::textsDirty() const {
    for (int i = 0; i < kGameTexts; ++i)
        if (textDirty(GameText(i)))
            return true;
    return false;
}

bool Editor::editText(GameText which) {
    const TextFile &f = _texts[size_t(which)];
    if (!f.readable) {
        message(f.problem);
        return false;
    }
    if (_field.active)
        endField();
    if (_panel == Panel::kPixels)
        closePixels();
    _panel = Panel::kTexts;
    _textShown = which;
    _textPage = -1;
    message(which == GameText::kReadme
                ? "Type the readme; Ctrl+S saves it with the level, Esc goes back"
                : "[page] and [picture <file>] make pages, [sprite], [move] and the rest move them; Ctrl+S "
                  "saves");
    return true;
}

int Editor::previewPage() const {
    const TextFile &f = _texts[size_t(_textShown)];
    std::vector<int> starts;
    const std::vector<StoryPage> pages =
        parseStory(screenText(_textShown, f.edit.text(), _project.title), nullptr, &starts);
    if (pages.empty())
        return 0;
    if (_textPage >= 0)
        return std::min(_textPage, int(pages.size()) - 1);
    // The page the cursor's line is on: the last to begin at or before it.
    const auto &t = f.edit.text();
    const int line = 1 + int(std::count(t.begin(), t.begin() + std::ptrdiff_t(f.edit.cursor()), '\n'));
    int page = 0;
    for (size_t i = 0; i < starts.size(); ++i)
        if (starts[i] <= line)
            page = int(i);
    return page;
}

std::vector<std::string> Editor::textProblems() const {
    if (_textShown == GameText::kReadme)
        return {};
    return storyProblems(_dir, _art, _texts[size_t(_textShown)].edit.text());
}

void Editor::changeText(int run, const std::function<void(TextEdit &)> &change, bool fresh) {
    TextFile &f = shownText();
    if (!f.readable)
        return;
    const std::pair<std::string, size_t> before = {f.edit.text(), f.edit.cursor()};
    change(f.edit);
    if (f.edit.text() == before.first)
        return;
    if (fresh || run == 0 || run != f.run || f.undo.empty()) {
        f.undo.push_back(before);
        if (f.undo.size() > kUndoSteps)
            f.undo.erase(f.undo.begin());
    }
    f.redo.clear();
    f.run = run;
    textCursorMoved();
}

void Editor::textType(const std::string &typed) {
    changeText(1, [&](TextEdit &t) { t.insert(typed); }, shownText().edit.selecting());
}

void Editor::undoText() {
    TextFile &f = shownText();
    if (f.undo.empty()) {
        message("Nothing to undo in " + std::string(gameTextFile(_textShown)));
        return;
    }
    f.redo.emplace_back(f.edit.text(), f.edit.cursor());
    const auto [text, cursor] = f.undo.back();
    f.undo.pop_back();
    f.edit = TextEdit(text, true, kMaxGameText);
    f.edit.setCursor(cursor);
    f.run = 0;
    textCursorMoved();
}

void Editor::redoText() {
    TextFile &f = shownText();
    if (f.redo.empty()) {
        message("Nothing to redo in " + std::string(gameTextFile(_textShown)));
        return;
    }
    f.undo.emplace_back(f.edit.text(), f.edit.cursor());
    const auto [text, cursor] = f.redo.back();
    f.redo.pop_back();
    f.edit = TextEdit(text, true, kMaxGameText);
    f.edit.setCursor(cursor);
    f.run = 0;
    textCursorMoved();
}

void Editor::textCursorMoved() {
    _textPage = -1;
}

void Editor::insertTextLine(const std::string &line) {
    changeText(0, [&](TextEdit &t) {
        // At the start of the cursor's own line, so that the line inserted is one of its own.
        int at = 0;
        int column = 0;
        t.cursorAt(kWhole, at, column);
        t.moveTo(kWhole, at, 0);
        t.insert(line + "\n");
    });
}

bool Editor::textKey(const Event &ev) {
    TextFile &f = shownText();
    TextEdit &t = f.edit;
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    if (moveKey(t, ev, kTextsColumns, textRows() - 1)) {
        f.run = 0;
        textCursorMoved();
        return true;
    }
    if (ctrl) {
        switch (ev.key) {
        case 's':
            return false;
        case 'z':
            shift ? redoText() : undoText();
            return true;
        case 'y':
            redoText();
            return true;
        case 'c':
            copyText(t.selected());
            return true;
        case 'x':
            // A cut, or a paste, is a step of its own to undo.
            if (t.selecting()) {
                copyText(t.selected());
                changeText(0, [](TextEdit &e) { e.cut(); });
            }
            return true;
        case 'v': {
            const std::string pasted = pastedText();
            changeText(0, [&](TextEdit &e) { e.paste(pasted); });
            return true;
        }
        case 'f':
            openFind();
            return true;
        default:
            return true;
        }
    }
    switch (ev.key) {
    case key::kF1:
    case key::kF1 + 4: // F5
        return false;
    case key::kF1 + 2: // F3
        findNext(shift);
        return true;
    case key::kEscape:
        _panel = Panel::kPalette;
        message("");
        return true;
    case key::kReturn:
    case key::kKpEnter:
        changeText(0, [](TextEdit &e) { e.insert("\n"); });
        return true;
    case key::kBackspace:
    case key::kDelete:
        // A selection deleted is a step of its own; characters deleted one after another go together.
        changeText(t.selecting() ? 0 : 2, [&](TextEdit &e) { ev.key == key::kBackspace ? e.backspace() : e.erase(); });
        return true;
    default:
        // The rest are typed, and come as text; none is the level's while the text takes them.
        return true;
    }
}

void Editor::textMouse(const Event &ev, bool drag) {
    TextFile &f = shownText();
    const int y = kMapTop + kBoxTop;
    if (!drag && (ev.mouseX < kBoxX - 3 || ev.mouseX >= kBoxX + kTextsColumns * font::kAdvance + 3 || ev.mouseY < y ||
                  ev.mouseY >= y + textRows() * kRowH))
        return;
    pointText(f.edit, kTextsColumns, f.top, kBoxX, y, ev, drag);
    f.run = 0;
    textCursorMoved();
}

bool Editor::moveKey(TextEdit &t, const Event &ev, int columns, int rows) {
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    switch (ev.key) {
    case 'a':
        if (!ctrl)
            return false;
        t.selectAll();
        return true;
    case key::kLeft:
        t.left(shift);
        return true;
    case key::kRight:
        t.right(shift);
        return true;
    case key::kUp:
        t.up(columns, shift);
        return true;
    case key::kDown:
        t.down(columns, shift);
        return true;
    case key::kHome:
        ctrl ? t.start(shift) : t.home(columns, shift);
        return true;
    case key::kEnd:
        ctrl ? t.end(shift) : t.lineEnd(columns, shift);
        return true;
    case key::kPageUp:
    case key::kPageDown:
        for (int i = 0; i < std::max(1, rows); ++i)
            ev.key == key::kPageUp ? t.up(columns, shift) : t.down(columns, shift);
        return true;
    default:
        return false;
    }
}

void Editor::pointText(TextEdit &t, int columns, int top, int x, int y, const Event &ev, bool drag) {
    // Rounded down, above the box too, so that a drag above it goes up a line.
    const int dy = ev.mouseY - y;
    const int line = top + (dy >= 0 ? dy / kRowH : -((kRowH - 1 - dy) / kRowH));
    // A click goes to the gap nearest it; a double click's word is the one of the character under it.
    const bool word = !drag && ev.clicks >= 2;
    const int column = std::max(0, (ev.mouseX - x + (word ? 0 : font::kAdvance / 2)) / font::kAdvance);
    t.moveTo(columns, line, column, drag || (ev.mods & keymod::kShift) != 0);
    if (word)
        t.selectWord();
}

void Editor::copyText(const std::string &text) {
    if (text.empty()) {
        message("Nothing is selected to copy");
        return;
    }
    // Kept here as well, for a system whose clipboard is gone or that has none.
    _textClip = text;
    _sys.setClipboardText(text);
}

std::string Editor::pastedText() {
    std::string text;
    if (!_sys.clipboardText(text))
        text = _textClip;
    return text;
}

TextEdit *Editor::findIn() {
    if (_field.active)
        return _field.box ? &_field.edit : nullptr;
    return _panel == Panel::kTexts ? &shownText().edit : nullptr;
}

void Editor::openFind() {
    if (!findIn())
        return;
    // What's selected, a line of it, is what's looked for first.
    TextEdit *in = findIn();
    std::string what = in->selecting() ? in->selected() : _findText;
    what = what.substr(0, what.find('\n'));
    _findEdit = TextEdit(what, false, 200);
    _findEdit.selectAll();
    _finding = true;
    syncTextInput();
}

void Editor::findKey(const Event &ev) {
    const bool shift = (ev.mods & keymod::kShift) != 0;
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    switch (ev.key) {
    case key::kReturn:
    case key::kKpEnter:
    case key::kF1 + 2: // F3
        _findText = _findEdit.text();
        findNext(shift);
        return;
    case key::kEscape:
        _finding = false;
        syncTextInput();
        message("");
        return;
    case key::kBackspace:
        _findEdit.backspace();
        return;
    case key::kDelete:
        _findEdit.erase();
        return;
    default:
        break;
    }
    if (ctrl && ev.key == 'v')
        _findEdit.paste(pastedText());
    else if (ctrl && ev.key == 'c')
        copyText(_findEdit.selected());
    else
        moveKey(_findEdit, ev, int(kMaxTyped) + 1, 1);
}

void Editor::findNext(bool back) {
    TextEdit *in = findIn();
    if (!in)
        return;
    if (_findText.empty()) {
        openFind();
        return;
    }
    bool wrapped = false;
    if (!in->find(_findText, back, &wrapped)) {
        message("\"" + _findText + "\" isn't in the text");
        return;
    }
    if (!_field.active) {
        shownText().run = 0;
        textCursorMoved();
    }
    message(wrapped ? "Found, going round from the " + std::string(back ? "end" : "start") : std::string("Found"));
}

bool Editor::textProblemAt(const Problem &problem, GameText &which, int &line) const {
    for (const GameText text : {GameText::kStory, GameText::kEnding}) {
        const std::string prefix = std::string(gameTextFile(text)) + ": line ";
        if (!problem.level.empty() || !problem.text.starts_with(prefix))
            continue;
        const size_t end = problem.text.find(':', prefix.size());
        if (end != std::string::npos &&
            parseNumber(std::string_view(problem.text).substr(prefix.size(), end - prefix.size()), line, 1,
                        int(kMaxGameText))) {
            which = text;
            return true;
        }
    }
    return false;
}

void Editor::syncTextInput() {
    const bool on = !_test && (_field.active || _panel == Panel::kTexts || _finding);
    if (on != _textInput) {
        _sys.setTextInput(on);
        _textInput = on;
    }
}

void Editor::drawTexts() {
    canvas::fill(_screen, 0, kMapTop, kMapW, kMapH, kBackground);
    TextFile &f = shownText();
    const TextEdit &t = f.edit;
    const char *name = gameTextFile(_textShown);
    int line = 0;
    int column = 0;
    t.cursorAt(kTextsColumns, line, column);
    int fileLine = 0;
    int fileColumn = 0;
    t.cursorAt(kWhole, fileLine, fileColumn);
    canvas::text(
        _screen, kBoxX, kMapTop + 3,
        text::format("%s%s: line %d, column %d", name, textDirty(_textShown) ? "*" : "", fileLine + 1, fileColumn + 1),
        kYellow);
    // The lines typed, scrolled to keep the cursor in sight; markup lines in a colour of their own.
    const std::vector<size_t> starts = t.lineStarts(kTextsColumns);
    f.top = std::clamp(f.top, std::max(0, line - textRows() + 1), line);
    canvas::fill(_screen, kBoxX - 3, (kMapTop + kBoxTop) - 2, kTextsColumns * font::kAdvance + 6,
                 textRows() * kRowH + 3, kBlack);
    for (int i = f.top; i < int(starts.size()) && i < f.top + textRows(); ++i) {
        const size_t from = starts[size_t(i)];
        const size_t to = size_t(i) + 1 < starts.size() ? starts[size_t(i) + 1] : t.text().size();
        std::string shown = t.text().substr(from, to - from);
        if (!shown.empty() && shown.back() == '\n')
            shown.pop_back();
        const size_t begins = from == 0 ? 0 : t.text().rfind('\n', from - 1) + 1;
        const size_t ends = std::min(t.text().find('\n', begins), t.text().size());
        const bool markup = _textShown != GameText::kReadme && storyMarkupLine(t.text().substr(begins, ends - begins));
        drawSelected(t, kTextsColumns, i, kBoxX, (kMapTop + kBoxTop) + (i - f.top) * kRowH);
        canvas::text(_screen, kBoxX, (kMapTop + kBoxTop) + (i - f.top) * kRowH, shown, markup ? kMarkup : kWhite);
    }
    if (_sys.getMillis() / 400 % 2 == 0)
        canvas::fill(_screen, kBoxX + column * font::kAdvance - 1, (kMapTop + kBoxTop) + (line - f.top) * kRowH - 1, 1,
                     kRowH, kYellow);
    const int below = (kMapTop + kBoxTop) + textRows() * kRowH + 4;
    if (_textShown == GameText::kReadme) {
        canvas::text(_screen, kBoxX, below + 4, "The game doesn't show readme.txt: the launcher lists it with the",
                     kLabelColour);
        canvas::text(_screen, kBoxX, below + 4 + kRowH, "game's documents, as it's written.", kLabelColour);
        return;
    }

    // The game's own screen for it, drawn by the game's own code: the title screen, and the text over it.
    const bool ending = _textShown == GameText::kEnding;
    const std::string title = ending ? "The End" : "Story";
    const std::string text = screenText(_textShown, t.text(), _project.title);
    const std::vector<StoryPage> pages = parseStory(text);
    const int page = previewPage();
    std::string label;
    drawTitleScreen(_preview, _art, _dir, _project);
    if (pages.empty()) {
        label = "Empty: the main menu has no Story";
    } else if (plainStory(pages)) {
        const std::vector<std::string> lines = wrapped(pages[0].text, kTextColumns);
        drawTextScreen(_preview, _art, title, {}, 0, lines, 0);
        label = text::format("As the game shows it: one page, %d %s", int(lines.size()),
                             lines.size() == 1 ? "line" : "lines");
    } else {
        const StoryPage &p = pages[size_t(page)];
        const PageLayout layout = storyPageLayout(_preview.w, _preview.h, _art, title, &p);
        const std::vector<std::string> lines = wrapped(p.text, layout.columns);
        // Its motion played round and round from when the page was first shown, or its end held.
        const int length = std::max(storyEnd(p, typedLetters(lines)), storyTurn(p));
        int ticks = kMotionEnd;
        if (!p.cues.empty() && !_motionStill) {
            const uint64_t now = _sys.getMillis();
            if (!(_motionFor == p)) {
                _motionFor = p;
                _motionFrom = now;
            }
            ticks = int((now - _motionFrom) * kTicksPerSecond / 1000 % uint64_t(length + kMotionHold));
        }
        drawTextScreen(_preview, _art, title, pages, page, lines, 0, ticks);
        label = text::format("As the game shows it: page %d of %d", page + 1, int(pages.size()));
        if (int(lines.size()) > layout.rows)
            label += text::format(", %d of its %d lines at a time", layout.rows, int(lines.size()));
        if (!p.cues.empty())
            label += ticks == kMotionEnd ? std::string(", its motion's end")
                                         : text::format(", tick %d of %d", std::min(ticks, length), length);
    }
    if (ending && text::trim(t.text()).empty())
        label += " (the game's own words: ending.txt is empty)";
    const int px = (kMapW - _preview.w) / 2;
    const int py = kMapTop + kMapH - _preview.h - 2;
    canvas::text(_screen, kBoxX, py - kRowH - 1, clip(label, kMapW - 2 * kBoxX), kLabelColour);
    for (int y = 0; y < _preview.h; ++y)
        std::memcpy(_screen.row(py + y) + size_t(px) * 4, _preview.row(y), size_t(_preview.w) * 4);
}

void Editor::drawTextsPanel(int x, int y, int w, int h) {
    const int bottom = y + h;
    canvas::text(_screen, x, y, "The Game's Texts", kYellow);
    y += kRowH + 2;
    const char *labels[] = {"Story", "Ending", "Readme"};
    const int bw = (w - 4) / 3;
    for (int i = 0; i < kGameTexts; ++i)
        button(x + i * (bw + 2), y, bw, std::string(labels[i]) + (textDirty(GameText(i)) ? "*" : ""),
               _textShown == GameText(i), [this, i] { editText(GameText(i)); });
    y += kRowH + 7;
    const TextFile &f = _texts[size_t(_textShown)];
    const char *name = gameTextFile(_textShown);
    const bool there = fs::findFile(_dir, name).has_value();
    y = row(x, y, w, "File", std::string(name) + (there ? "" : " (new)"), {});
    const char *shown[] = {"Menu's Story", "Game won", "By the launcher"};
    y = row(x, y, w, "Shown", shown[int(_textShown)], {});
    const std::vector<size_t> logical = f.edit.lineStarts(kWhole);
    y = row(x, y, w, "Lines", text::format("%d, %d bytes", int(logical.size()), int(f.edit.text().size())), {});
    if (_textShown != GameText::kReadme) {
        const int pages =
            std::max<int>(1, int(parseStory(screenText(_textShown, f.edit.text(), _project.title)).size()));
        const int page = previewPage();
        y = row(
            x, y, w, "Preview", text::format("Page %d of %d", page + 1, pages),
            [this, page, pages] { _textPage = (page + 1) % pages; },
            [this, page, pages] { _textPage = (page + pages - 1) % pages; });
        const std::vector<StoryPage> shownPages = parseStory(screenText(_textShown, f.edit.text(), _project.title));
        const bool moving = page < int(shownPages.size()) && !shownPages[size_t(page)].cues.empty();
        y = row(x, y, w, "Motion",
                !moving        ? std::string("None on this page")
                : _motionStill ? std::string("At its end")
                               : std::string("Playing"),
                [this] { _motionStill = !_motionStill; });
        y += 3;
        const int half = (w - 2) / 2;
        button(x, y, half, "Insert Page", false, [this] { insertTextLine("[page]"); });
        button(x + half + 2, y, half, "Insert Picture", false, [this] {
            typeInto("A picture in the game's folder, then above, left, right or full", "",
                     [this](const std::string &typed) {
                         if (!typed.empty())
                             insertTextLine("[picture " + typed + "]");
                     });
        });
        y += kRowH + 6;
    }
    if (textDirty(_textShown)) {
        button(x, y, w, "Back to as Saved", false,
               [this] { changeText(0, [this](TextEdit &t) { t = TextEdit(shownText().saved, true, kMaxGameText); }); });
        y += kRowH + 6;
    }
    // What Check will say of it, as it is now.
    const std::vector<std::string> problems = textProblems();
    if (_textShown != GameText::kReadme) {
        y = row(x, y, w, "Check",
                problems.empty()
                    ? std::string("Nothing wrong")
                    : text::format("%d %s", int(problems.size()), problems.size() == 1 ? "problem" : "problems"),
                {});
        for (const std::string &problem : problems)
            for (const std::string &part : wrapped(problem, w / font::kAdvance - 1)) {
                if (y > bottom - 6 * kRowH)
                    break;
                canvas::text(_screen, x + 4, y + 1, part, kRed);
                y += kRowH;
            }
    }
    // The pictures beside them, and their sizes.
    y = bottom - 4 * kRowH - 4;
    for (const char *picture : {"title.png", "icon.png"}) {
        std::string value = "None";
        if (const auto found = fs::findFile(_dir, picture)) {
            const image::Image *image = _art.backdrop(found->filename().string());
            value = image ? text::format("%d x %d", image->w, image->h) : std::string("Can't be read");
        }
        y = row(x, y, w, picture, value, {});
    }
    canvas::text(_screen, x, y + 3, clip("title.png: behind them", w), kLabelColour);
    canvas::text(_screen, x, y + 3 + kRowH, clip("Ctrl+S saves with the level", w), kLabelColour);
}

} // namespace reluva::platformer
