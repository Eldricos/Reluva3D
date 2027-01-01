// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/dialogs.h"

#include "common/text.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/game/world.h"
#include "engines/tilepuzzle/render/text.h"

#include <algorithm>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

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
            if (isPicked(_fields[i])) {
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
        const bool picked = isPicked(_fields[_at]);
        std::string problem = _problem;
        if (_fields[_at].kind == Field::Kind::kTune && _rested >= kTicksPerSecond / 3 && problem.empty() &&
            !ctx.music.problem().empty())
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

    static bool isPicked(const Field &field) {
        return field.kind == Field::Kind::kTune || field.kind == Field::Kind::kPicture ||
               field.kind == Field::Kind::kLevel || field.kind == Field::Kind::kYes;
    }

    // Finds what there is to pick from: the folder may have more in it by now.
    void look(const Context &ctx) {
        constexpr std::string_view kPictures[] = {".png"};
        _tunes = filesIn(ctx.pack.folder, tuneEndings(), kSoundsFolder);
        _pictures = filesIn(ctx.pack.folder, kPictures);
        std::erase(_pictures, kTilesFile);
        _levels.clear();
        _titles.clear();
        for (const Pack::Entry &e : ctx.pack.levels) {
            _levels.push_back(e.file);
            _titles.push_back(std::to_string(_levels.size()) + ". " + e.level.title);
        }
    }

    const std::vector<std::string> &files(const Field &field) const {
        static const std::vector<std::string> kYes = {"yes"};
        if (field.kind == Field::Kind::kYes)
            return kYes;
        return field.kind == Field::Kind::kTune ? _tunes : field.kind == Field::Kind::kLevel ? _levels : _pictures;
    }

    // Whether a file is the one of that name, as the game finds it: the case doesn't matter.
    static auto isNamed(const std::string &name) {
        return [&name](const std::string &file) { return reluva::text::equalsIgnoreCase(file, name); };
    }

    void type(const char *typed) {
        Field &field = _fields[_at];
        if (isPicked(field))
            return;
        const bool number = field.kind == Field::Kind::kNumber;
        for (const char *c = typed; *c; ++c)
            if (uint8_t(*c) >= ' ' && field.text.size() < kLongest && (!number || (*c >= '0' && *c <= '9')))
                field.text += *c;
    }

    // Goes on to the next file, or back: none, for a tune silence, then the folder's.
    void pick(int by) {
        Field &field = _fields[_at];
        if (!isPicked(field))
            return;
        std::vector<std::string> choices = {""};
        if (field.kind == Field::Kind::kTune)
            choices.emplace_back(kNoMusic);
        choices.insert(choices.end(), files(field).begin(), files(field).end());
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
        const bool silence = field.kind == Field::Kind::kTune && field.text == kNoMusic;
        const bool gone = !field.text.empty() && !silence &&
                          std::none_of(files(field).begin(), files(field).end(), isNamed(field.text));
        std::string shown = field.text.empty() ? field.unset
                            : silence          ? "silence"
                                               : field.text + (gone ? " (missing)" : "");
        if (field.kind == Field::Kind::kLevel && !gone && !field.text.empty())
            shown =
                _titles[size_t(std::find_if(_levels.begin(), _levels.end(), isNamed(field.text)) - _levels.begin())];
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
        const bool typed = !isPicked(_fields[_at]);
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
    std::vector<std::string> _pictures;
    std::vector<std::string> _levels; // the game's, by their files, and what they're called here
    std::vector<std::string> _titles;
    int _rested = 0; // ticks since a file was picked
};

class Question : public Dialog {
public:
    Question(const std::string &question, std::vector<std::string> answers,
             std::function<void(Context &, size_t)> answered)
        : _question(text::wrapped(question, 62)), _answers(std::move(answers)), _answered(std::move(answered)) {}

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
        for (size_t i = 0; i < _question.size(); ++i)
            text::drawCentred(out, out.w / 2, 130 + int(i) * text::kLineHeight, _question[i], ega::kYellow);
        for (size_t i = 0; i < _answers.size(); ++i) {
            const Rect r = row(i);
            if (i == _at)
                draw::fillRect(out, r.left, r.top, r.width(), r.height(), ega::kCyan);
            text::drawCentred(out, out.w / 2, r.top + 4, _answers[i], ega::kWhite);
        }
    }

private:
    Rect row(size_t i) const {
        const int top = 160 + int(_question.size() - 1) * text::kLineHeight + int(i) * 22;
        return {200, top, kEditorWidth - 200, top + 18};
    }

    void answer(Context &ctx) {
        ctx.pop();
        _answered(ctx, _at);
    }

    std::vector<std::string> _question; // its lines
    std::vector<std::string> _answers;
    std::function<void(Context &, size_t)> _answered;
    size_t _at = 0;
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
            {"T  X", "turn the piece you paste, or the creature you paint with; mirror the piece"},
            {"P  G  Tab", "pieces kept for the game's other levels; show the grid; the next tab of tiles"},
            {"1 to 6", "the link colour: of gates, switches, burrows, golems..."},
            {"Click a sign",
             "with the sign tile picked: write what it says; a level door: its level; a gem gate: its gems"},
            {"Ctrl+arrows", "move the whole level by a cell"},
            {"Ctrl+Z  Ctrl+Y", "undo, redo"},
            {"F4", "list what's wrong with the level, and show where; again: the next place"},
            {"F5", "play the level; winning keeps your moves as its solution"},
            {"F6", "play it from the cell under the mouse"},
            {"F7", "watch the solution, or see where it goes wrong now, and play on from there"},
            {"F8", "look for a solution: for small levels"},
            {"F9", "draw the game's own pictures; first the tile picked on the right"},
            {"F2  F3", "the level's title, hint, size, music; the game's levels, chapters, stories, hub"},
            {"PgUp  PgDn", "the level before, the level after"},
            {"Ctrl+S", "save the whole game"},
            {"Esc", "back to the title"},
        };
        draw::fill(out, ega::kBlack);
        text::panel(out, {24, 24, out.w - 24, out.h - 24}, ega::kBlue, ega::kLightCyan);
        text::draw(out, 44, 40, "Level editor", ega::kYellow, 2);
        int y = 74;
        for (const auto &[keys, what] : kLines) {
            text::draw(out, 44, y, keys, ega::kWhite);
            text::draw(out, 144, y, what, ega::kLightCyan);
            y += 15;
        }
        text::draw(out, 44, out.h - 46, "Any key: back", ega::kLightGreen);
    }
};

} // namespace

std::unique_ptr<Screen> makeForm(std::string title, std::vector<Field> fields,
                                 std::function<std::string(Context &, const std::vector<Field> &)> done) {
    return std::make_unique<Form>(std::move(title), std::move(fields), std::move(done));
}

std::unique_ptr<Screen> makeQuestion(const std::string &question, std::vector<std::string> answers,
                                     std::function<void(Context &, size_t)> answered) {
    return std::make_unique<Question>(question, std::move(answers), std::move(answered));
}

std::unique_ptr<Screen> makeEditorHelp() {
    return std::make_unique<EditorHelp>();
}

} // namespace reluva::tilepuzzle
