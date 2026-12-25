// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/story_editor.h"

#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/editor/story_edit.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/render/story_page.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/ui/story_screen.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

constexpr int kPageWidth = 320;
constexpr int kPageHeight = 200;
constexpr int kLetterWidth = 6;

// Whether a picture can be shown, and why not.
std::string pictureProblem(const Pack &pack, const std::string &file, Surface &picture) {
    if (file.empty())
        return {};
    if (!isThere(pack.folder, file))
        return file + " isn't in the game's folder.";
    if (Error err = loadPicture(pathOf(pack.folder, file), picture))
        return file + " can't be shown: " + err.message + ".";
    return {};
}

class StoryEditor : public Dialog {
public:
    StoryEditor(const Story &story, StoryPlace place, EditorCalls calls)
        : _edit(story), _place(std::move(place)), _calls(std::move(calls)) {}

    void shown(Context &ctx) override {
        ctx.sys.setTextInput(true);
        _opening.reset();
        look(ctx);
    }

    void event(Context &ctx, const Event &ev) override {
        if (_opening.sent(ev))
            return;
        if (ev.type == EventType::kTextInput) {
            std::string typed;
            for (const char *c = ev.text; *c; ++c)
                if (uint8_t(*c) >= ' ')
                    typed += *c;
            _edit.type(typed);
            keep(ctx);
        } else if (ev.type == EventType::kKeyDown) {
            key(ctx, ev);
        } else if (ev.type == EventType::kMouseWheel && ev.wheelY != 0) {
            _edit.turnPage(ev.wheelY > 0);
            look(ctx);
        } else if (clicked(ev) && ev.mouseY < kPageHeight * 2) {
            const Point top = textTop();
            const int row = std::max(0, (ev.mouseY / 2 - top.y) / text::kLineHeight);
            const int column = std::max(0, (ev.mouseX / 2 - top.x + kLetterWidth / 2) / kLetterWidth);
            _edit.place(std::min(firstRow() + size_t(row), firstRow() + room() - 1), size_t(column));
        } else if (ev.type == EventType::kFocusGained) {
            _picture = {};
            look(ctx);
        }
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        Surface page;
        const Point top = drawPage(page);
        const std::vector<StoryRow> rows = storyRows(_edit.page());
        const size_t row = _edit.row();
        const std::string &line = _edit.page().lines[rows[row].line];
        const std::string_view before =
            std::string_view(line).substr(rows[row].begin, _edit.caret().at - rows[row].begin);
        draw::fillRect(page, top.x + text::width(before) - 1, top.y + int(row - firstRow()) * text::kLineHeight - 1, 1,
                       10, ega::kYellow);
        for (int y = 0; y < kPageHeight * 2; ++y)
            for (int x = 0; x < kPageWidth * 2; ++x)
                out.row(y)[x] = page.row(y / 2)[x / 2];
        drawFoot(ctx, out, rows.size());
    }

private:
    size_t room() const { return storyRoom(_picture.shown.w > 0); }
    size_t firstRow() const { return _edit.row() / room() * room(); }

    Point drawPage(Surface &page) const {
        page.create(kPageWidth, kPageHeight, PixelFormat::kCLUT8);
        return drawStory(page, _edit.page(), storyRows(_edit.page()), firstRow(),
                         _picture.shown.w > 0 ? &_picture.shown : nullptr);
    }

    Point textTop() const {
        Surface page;
        return drawPage(page);
    }

    void drawFoot(const Context &ctx, Surface &out, size_t rows) const {
        const int top = kPageHeight * 2;
        draw::fillRect(out, 0, top, out.w, out.h - top, ega::kBlue);
        draw::fillRect(out, 0, top, out.w, 1, ega::kLightCyan);
        const std::string name = _place.name + (_calls.unsaved(ctx) ? " *" : "");
        text::draw(out, 10, top + 7, text::fitted(name, 330), ega::kYellow);
        std::string at =
            "Page " + std::to_string(_edit.caret().page + 1) + " of " + std::to_string(_edit.story().pages.size());
        if (rows > room())
            at += ", screen " + std::to_string(firstRow() / room() + 1) + " of " +
                  std::to_string((rows + room() - 1) / room());
        text::draw(out, out.w - 10 - text::width(at), top + 7, at, ega::kLightCyan);
        const std::string &problem = _message.empty() ? _picture.problem : _message;
        text::draw(out, 10, top + 22, text::fitted(problem.empty() ? _place.file : problem, out.w - 20),
                   !_message.empty() ? ega::kWhite
                   : problem.empty() ? ega::kGrey
                                     : ega::kLightRed);
        text::draw(out, 10, top + 40, "Ctrl+N: new page   Ctrl+D: delete the page   PgUp, PgDn: the pages",
                   ega::kLightGreen);
        text::draw(out, 10, top + 53, "F2: picture and music   F5: see it told   Ctrl+Z, Y: undo, redo",
                   ega::kLightGreen);
        text::draw(out, 10, top + 66, "Ctrl+S: save   Esc: back, keeping it", ega::kLightGreen);
    }

    // Puts the story into the game as it is now, and shows its page.
    void keep(Context &ctx) {
        _message.clear();
        Story story = _edit.finished();
        Tale &tale = _place.tale(ctx.pack);
        if (story.empty())
            tale = {};
        else
            tale = {_place.file, std::move(story), {}};
        look(ctx);
    }

    // Reads the page's picture, if it isn't the one read already.
    void look(const Context &ctx) {
        const std::string &file = _edit.page().picture;
        if (file == _picture.file)
            return;
        _picture = {file, {}, {}};
        _picture.problem = pictureProblem(ctx.pack, file, _picture.shown);
        if (!_picture.problem.empty())
            _picture.shown = Surface();
    }

    void key(Context &ctx, const Event &ev) {
        using Move = StoryEdit::Move;
        switch (ev.key) {
        case key::kLeft:
            return _edit.go(Move::kLeft);
        case key::kRight:
            return _edit.go(Move::kRight);
        case key::kUp:
            return _edit.go(Move::kUp);
        case key::kDown:
            return _edit.go(Move::kDown);
        case key::kHome:
            return _edit.go(Move::kRowStart);
        case key::kEnd:
            return _edit.go(Move::kRowEnd);
        case key::kPageUp:
        case key::kPageDown:
            _edit.turnPage(ev.key == key::kPageUp);
            return look(ctx);
        case key::kReturn:
        case key::kKpEnter:
            _edit.breakLine();
            return keep(ctx);
        case key::kBackspace:
        case key::kDelete:
            _edit.erase(ev.key == key::kBackspace);
            return keep(ctx);
        default:
            break;
        }
        if (ev.mods & keymod::kCtrl)
            return command(ctx, ev);
        if (ev.repeat)
            return;
        if (ev.key == key::kF1 + 1)
            ctx.push(settings(ctx));
        else if (ev.key == key::kF1 + 4)
            tell(ctx);
        else if (ev.key == key::kEscape)
            leave(ctx);
    }

    void command(Context &ctx, const Event &ev) {
        if (ev.key == 'z' || ev.key == 'y') {
            const bool undo = ev.key == 'z' && !(ev.mods & keymod::kShift);
            const bool done = undo ? _edit.undo() : _edit.redo();
            if (done)
                keep(ctx);
            else
                _message = undo ? "Nothing to undo." : "Nothing to redo.";
        } else if (ev.repeat) {
            return;
        } else if (ev.key == 's') {
            _message = _calls.save(ctx);
        } else if (ev.key == 'n') {
            const bool added = _edit.addPage();
            keep(ctx);
            if (!added)
                _message = "A story has " + std::to_string(kMostPages) + " pages at most.";
        } else if (ev.key == 'd') {
            _edit.removePage();
            keep(ctx);
        }
    }

    // From this page on, as players see it.
    void tell(Context &ctx) {
        Story story = _edit.finished();
        story.pages.erase(story.pages.begin(), story.pages.begin() + std::ptrdiff_t(_edit.caret().page));
        if (story.empty()) {
            _message = "There's nothing to see from this page on yet.";
            return;
        }
        ctx.sys.setTextInput(false);
        ctx.push(makeStoryScreen(story));
    }

    void leave(Context &ctx) {
        ctx.sys.setTextInput(false);
        ctx.pop();
    }

    std::unique_ptr<Screen> settings(const Context &) {
        std::vector<Field> fields = {
            {"Picture", _edit.page().picture,
             "A .png file from the game's folder, up to 320 x 200. Text goes under one of up to 124 high.",
             Field::Kind::kPicture, "none"},
            {"Music", _edit.story().music, kTuneHelp, Field::Kind::kTune, "what's playing goes on", _place.tune},
        };
        return makeForm("The story", std::move(fields), [this](Context &c, const std::vector<Field> &f) -> std::string {
            Surface picture;
            if (f[0].text != _edit.page().picture)
                if (std::string problem = pictureProblem(c.pack, f[0].text, picture); !problem.empty())
                    return problem;
            _edit.setPicture(f[0].text);
            _edit.setMusic(f[1].text);
            keep(c);
            return {};
        });
    }

    StoryEdit _edit;
    const StoryPlace _place;
    const EditorCalls _calls;
    struct {
        std::string file; // the page's when it was read
        Surface shown;    // of no size without one
        std::string problem;
    } _picture;
    std::string _message;
    OpeningKey _opening;
};

} // namespace

std::unique_ptr<Screen> makeStoryEditor(const Story &story, StoryPlace place, const EditorCalls &calls) {
    return std::make_unique<StoryEditor>(story, std::move(place), calls);
}

} // namespace reluva::tilepuzzle
