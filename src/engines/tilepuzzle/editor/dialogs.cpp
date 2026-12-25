// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/dialogs.h"

#include "common/text.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/game/world.h"
#include "engines/tilepuzzle/render/text.h"

#include <algorithm>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

// The editor's screens take keys as they are, not as the game's controls.
class Dialog : public Screen {
public:
    int width() const override { return kEditorWidth; }
    int height() const override { return kEditorHeight; }
    void update(Context &, const Controls &, int) override {}
};

bool clicked(const Event &ev) {
    return ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft;
}

class Form : public Dialog {
public:
    Form(std::string title, std::vector<Field> fields,
         std::function<std::string(Context &, const std::vector<Field> &)> done)
        : _title(std::move(title)), _fields(std::move(fields)), _done(std::move(done)) {}

    void shown(Context &ctx) override {
        ctx.sys.setTextInput(true);
        _opening.reset();
        look(ctx);
    }

    void update(Context &, const Controls &, int ticks) override { _rested += ticks; }

    // A tune is heard as it's picked, but not each one passed on the way: a recording takes a moment to read.
    std::optional<std::string> tune(const Context &) const override {
        const Field &field = _fields[_at];
        if (field.kind != Field::Kind::kTune || field.text == kNoMusic)
            return std::string();
        if (_rested < kTicksPerSecond / 3)
            return std::nullopt;
        return field.text.empty() ? field.unsetTune : field.text;
    }

    void event(Context &ctx, const Event &ev) override {
        if (_opening.sent(ev))
            return;
        if (ev.type == EventType::kFocusGained) {
            // What's been put right or changed meanwhile is heard as it is now.
            ctx.music.refresh();
            look(ctx);
        } else if (clicked(ev)) {
            for (size_t i = 0; i < _fields.size(); ++i)
                if (const Rect r = box(i); r.contains(ev.mouseX, ev.mouseY)) {
                    _at = i;
                    if (ev.mouseX < r.left + kArrowWidth || ev.mouseX >= r.right - kArrowWidth)
                        pick(ev.mouseX < r.left + kArrowWidth ? -1 : 1);
                }
        } else if (ev.type == EventType::kTextInput) {
            type(ev.text);
        } else if (ev.type == EventType::kKeyDown) {
            key(ctx, ev);
        }
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        text::panel(out, {24, 24, out.w - 24, out.h - 24}, ega::kBlue, ega::kLightCyan);
        text::draw(out, 44, 40, _title, ega::kYellow, 2);
        for (size_t i = 0; i < _fields.size(); ++i) {
            const Rect r = box(i);
            const bool here = i == _at;
            text::draw(out, 44, r.top + 4, _fields[i].label, here ? ega::kWhite : ega::kLightCyan);
            draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kBlack);
            draw::frameRect(out, r.left, r.top, r.width(), r.height(), here ? ega::kYellow : ega::kCyan);
            if (_fields[i].kind == Field::Kind::kTune) {
                drawPicked(out, i);
                continue;
            }
            // The end of a long line, where typing goes.
            std::string shown = _fields[i].text;
            while (text::width(shown) > r.width() - 16)
                shown.erase(0, 1);
            text::draw(out, r.left + 5, r.top + 4, shown, ega::kWhite);
            if (here)
                draw::fillRect(out, r.left + 5 + text::width(shown), r.top + 3, 2, 11, ega::kYellow);
        }
        const bool picked = _fields[_at].kind == Field::Kind::kTune;
        std::string problem = _problem;
        if (picked && _rested >= kTicksPerSecond / 3 && problem.empty() && !ctx.music.problem().empty())
            problem = "It can't be played: " + ctx.music.problem() + ".";
        const std::vector<std::string> said =
            text::wrapped(problem.empty() ? _fields[_at].help : problem, kHelpColumns);
        for (size_t i = 0; i < std::min(said.size(), kHelpRows); ++i)
            text::draw(out, 44, out.h - 78 + int(i) * text::kLineHeight, said[i],
                       problem.empty() ? ega::kGrey : ega::kLightRed);
        text::draw(out, 44, out.h - 50,
                   picked ? "Enter: keep     Left, Right: pick     Tab, Up, Down: next     Esc: back without changing"
                          : "Enter: keep     Tab, Up, Down: next     Esc: back without changing",
                   ega::kLightGreen);
    }

private:
    static constexpr size_t kLongest = 400;
    static constexpr int kArrowWidth = 16; // at the ends of a box to pick in
    static constexpr int kHelpColumns = 92;
    static constexpr size_t kHelpRows = 2;

    // Finds what there is to pick from: the folder may have more in it by now.
    void look(const Context &ctx) { _tunes = filesIn(ctx.pack.folder, tuneEndings(), kSoundsFolder); }

    // Whether a file is the one of that name, as the game finds it: the case doesn't matter.
    static auto isNamed(const std::string &name) {
        return [&name](const std::string &file) { return reluva::text::equalsIgnoreCase(file, name); };
    }

    void type(const char *typed) {
        Field &field = _fields[_at];
        if (field.kind == Field::Kind::kTune)
            return;
        const bool number = field.kind == Field::Kind::kNumber;
        for (const char *c = typed; *c; ++c)
            if (uint8_t(*c) >= ' ' && field.text.size() < kLongest && (!number || (*c >= '0' && *c <= '9')))
                field.text += *c;
    }

    // Goes on to the next tune, or back: none of its own, silence, then the folder's.
    void pick(int by) {
        Field &field = _fields[_at];
        if (field.kind != Field::Kind::kTune)
            return;
        std::vector<std::string> choices = {"", kNoMusic};
        choices.insert(choices.end(), _tunes.begin(), _tunes.end());
        const auto at = std::find_if(choices.begin(), choices.end(), isNamed(field.text));
        // From one that's gone, to the ends of the list.
        const int from = at != choices.end() ? int(at - choices.begin()) : by > 0 ? -1 : 0;
        const int count = int(choices.size());
        field.text = choices[size_t((from + by + count) % count)];
        _rested = 0;
    }

    void drawPicked(Surface &out, size_t i) const {
        const Field &field = _fields[i];
        const Rect r = box(i);
        const bool gone = !field.text.empty() && field.text != kNoMusic &&
                          std::none_of(_tunes.begin(), _tunes.end(), isNamed(field.text));
        const std::string shown = field.text.empty()       ? field.unset
                                  : field.text == kNoMusic ? "silence"
                                                           : field.text + (gone ? " (missing)" : "");
        const uint8_t color = gone ? ega::kLightRed : field.text.empty() ? ega::kGrey : ega::kWhite;
        text::draw(out, r.left + kArrowWidth, r.top + 4, text::fitted(shown, r.width() - 2 * kArrowWidth), color);
        const uint8_t arrows = i == _at ? ega::kYellow : ega::kCyan;
        text::draw(out, r.left + 5, r.top + 4, "<", arrows);
        text::draw(out, r.right - 11, r.top + 4, ">", arrows);
    }

    static Rect box(size_t i) {
        const int top = 74 + int(i) * 28;
        return {150, top, kEditorWidth - 44, top + 17};
    }

    void leave(Context &ctx) {
        ctx.sys.setTextInput(false);
        ctx.pop();
    }

    void key(Context &ctx, const Event &ev) {
        std::string &text = _fields[_at].text;
        const size_t count = _fields.size();
        const bool typed = _fields[_at].kind != Field::Kind::kTune;
        const bool back = ev.key == key::kUp || (ev.key == key::kTab && (ev.mods & keymod::kShift));
        if (ev.key == key::kEscape) {
            leave(ctx);
        } else if (ev.key == key::kReturn || ev.key == key::kKpEnter) {
            _problem = _done(ctx, _fields);
            if (_problem.empty())
                leave(ctx);
        } else if (back) {
            _at = (_at + count - 1) % count;
        } else if (ev.key == key::kDown || ev.key == key::kTab) {
            _at = (_at + 1) % count;
        } else if (ev.key == key::kLeft || ev.key == key::kRight) {
            pick(ev.key == key::kLeft ? -1 : 1);
        } else if (ev.key == key::kBackspace && typed) {
            // A whole character, of however many bytes.
            while (!text.empty() && (uint8_t(text.back()) & 0xc0) == 0x80)
                text.pop_back();
            if (!text.empty())
                text.pop_back();
        }
    }

    std::string _title;
    std::vector<Field> _fields;
    std::function<std::string(Context &, const std::vector<Field> &)> _done;
    std::string _problem;
    OpeningKey _opening;
    size_t _at = 0;
    std::vector<std::string> _tunes; // in the game's folder
    int _rested = 0;                 // ticks since a tune was picked
};

class Question : public Dialog {
public:
    Question(std::string question, std::vector<std::string> answers, std::function<void(Context &, size_t)> answered)
        : _question(std::move(question)), _answers(std::move(answers)), _answered(std::move(answered)) {}

    void event(Context &ctx, const Event &ev) override {
        if (ev.type == EventType::kMouseMove || clicked(ev))
            for (size_t i = 0; i < _answers.size(); ++i)
                if (row(i).contains(ev.mouseX, ev.mouseY)) {
                    _at = i;
                    if (clicked(ev))
                        answer(ctx);
                    return;
                }
        // An answer is a key of its own, not the last one still held.
        if (ev.type != EventType::kKeyDown || ev.repeat)
            return;
        if (ev.key == key::kEscape)
            ctx.pop();
        else if (ev.key == key::kUp)
            _at = (_at + _answers.size() - 1) % _answers.size();
        else if (ev.key == key::kDown || ev.key == key::kTab)
            _at = (_at + 1) % _answers.size();
        else if (ev.key == key::kReturn || ev.key == key::kKpEnter)
            answer(ctx);
    }

    void draw(const Context &, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        text::panel(out, {120, 110, out.w - 120, row(_answers.size()).top + 16}, ega::kBlue, ega::kLightCyan);
        text::drawCentred(out, out.w / 2, 130, _question, ega::kYellow);
        for (size_t i = 0; i < _answers.size(); ++i) {
            const Rect r = row(i);
            if (i == _at)
                draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kCyan);
            text::drawCentred(out, out.w / 2, r.top + 4, _answers[i], ega::kWhite);
        }
    }

private:
    static Rect row(size_t i) {
        const int top = 160 + int(i) * 22;
        return {200, top, kEditorWidth - 200, top + 18};
    }

    void answer(Context &ctx) {
        ctx.pop();
        _answered(ctx, _at);
    }

    std::string _question;
    std::vector<std::string> _answers;
    std::function<void(Context &, size_t)> _answered;
    size_t _at = 0;
};

class LevelList : public Dialog {
public:
    LevelList(size_t current, std::function<void(Context &, size_t)> open) : _at(current), _open(std::move(open)) {}

    void event(Context &ctx, const Event &ev) override {
        const size_t count = ctx.pack.levels.size();
        if (ev.type == EventType::kMouseWheel) {
            pick(int(_at) - ev.wheelY, count);
        } else if (clicked(ev)) {
            for (size_t i = _first; i < std::min(count, _first + kRows); ++i)
                if (row(i).contains(ev.mouseX, ev.mouseY)) {
                    _at = i;
                    if (ev.clicks > 1)
                        leave(ctx);
                }
        } else if (ev.type == EventType::kKeyDown) {
            key(ctx, ev);
        }
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        text::panel(out, {24, 24, out.w - 24, out.h - 24}, ega::kBlue, ega::kLightCyan);
        text::draw(out, 44, 40, "Levels", ega::kYellow, 2);
        for (size_t i = _first; i < std::min(ctx.pack.levels.size(), _first + kRows); ++i) {
            const Pack::Entry &e = ctx.pack.levels[i];
            const Rect r = row(i);
            if (i == _at)
                draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kCyan);
            const std::string size = std::to_string(e.level.width()) + " x " + std::to_string(e.level.height());
            text::draw(out, r.left + 6, r.top + 2, std::to_string(i + 1), ega::kWhite);
            text::draw(out, r.left + 36, r.top + 2, text::fitted(e.level.title, 240), ega::kWhite);
            const uint8_t dim = i == _at ? ega::kWhite : ega::kGrey;
            text::draw(out, r.left + 286, r.top + 2, size, dim);
            text::draw(out, r.left + 356, r.top + 2, text::fitted(e.file, 180), dim);
        }
        text::draw(out, 44, out.h - 66,
                   "Enter: edit   N: new   D: duplicate   Ctrl+Up/Down: move   Del: take off the list",
                   ega::kLightGreen);
        text::draw(out, 44, out.h - 50, "Taking a level off the list leaves its file in the folder.   Esc: back",
                   ega::kGrey);
    }

private:
    static constexpr size_t kRows = 20;

    Rect row(size_t i) const {
        const int top = 72 + int(i - _first) * 16;
        return {40, top, kEditorWidth - 40, top + 15};
    }

    void pick(int at, size_t count) {
        _at = size_t(std::clamp(at, 0, int(count) - 1));
        _first = std::clamp(_first, _at >= kRows ? _at - kRows + 1 : 0, _at);
    }

    void leave(Context &ctx) {
        ctx.pop();
        _open(ctx, _at);
    }

    void key(Context &ctx, const Event &ev) {
        auto &levels = ctx.pack.levels;
        const int by = ev.key == key::kUp ? -1 : ev.key == key::kDown ? 1 : 0;
        if (ev.key == key::kEscape || ev.key == key::kReturn || ev.key == key::kKpEnter) {
            // Esc too: the level that was open may have moved, or gone.
            leave(ctx);
        } else if (by != 0) {
            const int to = int(_at) + by;
            if ((ev.mods & keymod::kCtrl) && to >= 0 && to < int(levels.size()))
                std::swap(levels[_at], levels[size_t(to)]);
            pick(to, levels.size());
        } else if (ev.key == 'n' || ev.key == 'd') {
            Pack::Entry made{ctx.pack.freeFileName(), ev.key == 'd' ? levels[_at].level : startingLevel(),
                             ev.key == 'd' ? levels[_at].music : ""};
            if (ev.key == 'd')
                made.level.title += " (copy)";
            levels.insert(levels.begin() + std::ptrdiff_t(_at) + 1, std::move(made));
            pick(int(_at) + 1, levels.size());
        } else if (ev.key == key::kDelete && levels.size() > 1) {
            levels.erase(levels.begin() + std::ptrdiff_t(_at));
            pick(int(_at), levels.size());
        }
    }

    size_t _at;
    size_t _first = 0;
    std::function<void(Context &, size_t)> _open;
};

class EditorHelp : public Dialog {
public:
    void event(Context &ctx, const Event &ev) override {
        if (ev.type == EventType::kKeyDown || clicked(ev))
            ctx.pop();
    }

    void draw(const Context &, Surface &out) const override {
        constexpr std::pair<const char *, const char *> kLines[] = {
            {"Left button", "paint with the tile picked on the right; again on a creature: turn it"},
            {"Right button", "clear: first what's in a cell, then its ground"},
            {"Middle button", "drag the view"},
            {"Wheel, arrows", "move the view (Shift+wheel: sideways); or click the small map"},
            {"B  L  R  O", "draw freely, a line, a filled rectangle, its outline"},
            {"F  I", "fill an area; pick up the tile under the mouse"},
            {"C  V", "copy: drag over a piece of the level; paste: click where it goes"},
            {"T  G", "turn the creature you paint with; show the grid"},
            {"1 to 6", "the link colour: of gates, switches, burrows, golems..."},
            {"Click a sign", "with the sign tile picked: write what it says"},
            {"Ctrl+arrows", "move the whole level by a cell"},
            {"Ctrl+Z  Ctrl+Y", "undo, redo"},
            {"F4", "list what's wrong with the level, and show where; again: the next place"},
            {"F5", "play the level; winning keeps your moves as its solution"},
            {"F6", "play it from the cell under the mouse"},
            {"F7", "watch the solution, or see where it goes wrong now"},
            {"F8", "look for a solution: for small levels"},
            {"F2  F3", "the level's title, hint, size and rules; the list of levels"},
            {"PgUp  PgDn", "the level before, the level after"},
            {"Ctrl+S", "save every level changed"},
            {"Esc", "back to the title"},
        };
        draw::fill(out, ega::kBlack);
        text::panel(out, {24, 24, out.w - 24, out.h - 24}, ega::kBlue, ega::kLightCyan);
        text::draw(out, 44, 40, "Level editor", ega::kYellow, 2);
        int y = 74;
        for (const auto &[keys, what] : kLines) {
            text::draw(out, 44, y, keys, ega::kWhite);
            text::draw(out, 144, y, what, ega::kLightCyan);
            y += 17;
        }
        text::draw(out, 44, out.h - 46, "Any key: back", ega::kLightGreen);
    }
};

} // namespace

std::unique_ptr<Screen> makeForm(std::string title, std::vector<Field> fields,
                                 std::function<std::string(Context &, const std::vector<Field> &)> done) {
    return std::make_unique<Form>(std::move(title), std::move(fields), std::move(done));
}

std::unique_ptr<Screen> makeQuestion(std::string question, std::vector<std::string> answers,
                                     std::function<void(Context &, size_t)> answered) {
    return std::make_unique<Question>(std::move(question), std::move(answers), std::move(answered));
}

std::unique_ptr<Screen> makeLevelList(size_t current, std::function<void(Context &, size_t)> open) {
    return std::make_unique<LevelList>(current, std::move(open));
}

std::unique_ptr<Screen> makeEditorHelp() {
    return std::make_unique<EditorHelp>();
}

} // namespace reluva::tilepuzzle
