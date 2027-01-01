// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/game_screen.h"

#include "common/fs.h"
#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/editor/game_list.h"
#include "engines/tilepuzzle/formats/packed_game.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/editor/story_editor.h"
#include "engines/tilepuzzle/render/text.h"

#include <algorithm>
#include <functional>
#include <tuple>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

using Kind = GameRow::Kind;

constexpr size_t kRows = 19;
constexpr int kRowHeight = 16;
constexpr int kTop = 88;
constexpr Rect kList{40, kTop, kEditorWidth - 40, kTop + int(kRows) * kRowHeight};
// Where the columns start, from the list's left.
constexpr int kTitleAt = 36;
constexpr int kSizeAt = 262;
constexpr int kFileAt = 324;
constexpr int kStoryAt = 484;
constexpr int kMusicAt = 526;

class GameScreen : public Dialog {
public:
    GameScreen(size_t level, EditorCalls calls) : _level(level), _calls(std::move(calls)) {}

    void shown(Context &ctx) override {
        if (_file.empty()) {
            _file = ctx.pack.entry(_level).file;
            _row = _level == Pack::kHub ? GameRow{Kind::kHub, 0} : GameRow{Kind::kLevel, _level};
        }
        _calls.reread(ctx);
        look(ctx);
    }

    void event(Context &ctx, const Event &ev) override {
        if (ev.type == EventType::kMouseWheel) {
            _first = std::clamp(_first - ev.wheelY, 0, std::max(0, int(_rows.size() - std::min(_rows.size(), kRows))));
        } else if (clicked(ev) && kList.contains(ev.mouseX, ev.mouseY)) {
            const size_t at = size_t(_first + (ev.mouseY - kList.top) / kRowHeight);
            if (at >= _rows.size())
                return;
            _row = _rows[at];
            _message.clear();
            if (ev.clicks > 1)
                edit(ctx);
        } else if (ev.type == EventType::kKeyDown) {
            key(ctx, ev);
        } else if (ev.type == EventType::kFocusGained) {
            _calls.reread(ctx);
            look(ctx);
        }
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        text::panel(out, {24, 24, out.w - 24, out.h - 24}, ega::kBlue, ega::kLightCyan);
        text::draw(out, 44, 40, std::string("The game") + (_calls.unsaved(ctx) ? " *" : ""), ega::kYellow, 2);
        for (const auto &[at, name] :
             {std::pair(kTitleAt, "Title"), std::pair(kSizeAt, "Size"), std::pair(kFileAt, "File"),
              std::pair(kStoryAt, "Story"), std::pair(kMusicAt, "Music")})
            text::draw(out, kList.left + at, kTop - 14, name, ega::kLightCyan);
        const size_t end = std::min(_rows.size(), size_t(_first) + kRows);
        for (size_t i = size_t(_first); i < end; ++i)
            drawRow(ctx, out, _rows[i], kTop + int(i - size_t(_first)) * kRowHeight);
        drawFoot(out);
    }

private:
    // Lays the rows out as the game is now, and looks for what's wrong with it.
    void look(const Context &ctx) {
        _rows = gameRows(ctx.pack);
        _problems = checkGame(ctx.pack);
        const auto at = std::find(_rows.begin(), _rows.end(), _row);
        const int row = at == _rows.end() ? 0 : int(at - _rows.begin());
        _row = _rows[size_t(row)];
        _first = std::clamp(_first, std::max(0, row - int(kRows) + 1), row);
    }

    const GameProblem *problem(const GameRow &row) const {
        const auto at = std::find_if(_problems.begin(), _problems.end(),
                                     [&row](const GameProblem &problem) { return problem.row == row; });
        return at == _problems.end() ? nullptr : &*at;
    }

    void drawRow(const Context &ctx, Surface &out, const GameRow &row, int top) const {
        const bool picked = row == _row;
        const int left = kList.left;
        if (picked)
            draw::fillRect(out, left, top, kList.width(), kRowHeight - 1, ega::kCyan);
        const uint8_t dim = picked ? ega::kWhite : ega::kGrey;
        const std::string *music = &ctx.pack.music;
        if (row.kind == Kind::kEnding) {
            const Tale &ending = ctx.pack.ending;
            music = &ending.story.music;
            text::draw(out, left + 6, top + 3, "The ending", ega::kYellow);
            text::draw(out, left + (ending.file.empty() ? kSizeAt : kFileAt), top + 3,
                       ending.file.empty() ? "none yet" : text::fitted(ending.file, kStoryAt - kFileAt - 8), dim);
        } else if (row.kind == Kind::kHub) {
            const Pack::Entry &hub = ctx.pack.hub;
            music = &hub.music;
            text::draw(out, left + 6, top + 3, "The hub", ega::kYellow);
            const std::string size = std::to_string(hub.level.width()) + " x " + std::to_string(hub.level.height());
            text::draw(out, left + kSizeAt, top + 3, ctx.pack.hasHub() ? size : "none yet", dim);
            text::draw(out, left + kFileAt, top + 3, text::fitted(hub.file, kStoryAt - kFileAt - 8), dim);
        } else if (row.kind == Kind::kGame) {
            text::draw(out, left + 6, top + 3, text::fitted(ctx.pack.title, kSizeAt - 16), ega::kYellow);
            const std::string author = ctx.pack.author.empty() ? "" : "by " + ctx.pack.author;
            text::draw(out, left + kSizeAt, top + 3, text::fitted(author, kMusicAt - kSizeAt - 10), dim);
        } else if (row.kind == Kind::kChapter) {
            const Pack::Chapter &c = ctx.pack.chapters[row.index];
            music = &c.music;
            text::draw(out, left + 16, top + 3, text::fitted(c.title, kSizeAt - 26),
                       picked ? ega::kWhite : ega::kLightGreen);
            if (c.needs.count > 0)
                text::draw(out, left + kSizeAt, top + 3, "needs " + needsText(c.needs), dim);
        } else {
            const Pack::Entry &e = ctx.pack.levels[row.index];
            music = &e.music;
            const std::string size = std::to_string(e.level.width()) + " x " + std::to_string(e.level.height());
            text::draw(out, left + 6, top + 3, std::to_string(row.index + 1), dim);
            text::draw(out, left + kTitleAt, top + 3, text::fitted(e.level.title, kSizeAt - kTitleAt - 10),
                       ega::kWhite);
            text::draw(out, left + kSizeAt, top + 3, size, dim);
            text::draw(out, left + kFileAt, top + 3, text::fitted(e.file, kStoryAt - kFileAt - 8), dim);
            for (const auto &[tale, letter, at] :
                 {std::tuple(&e.before, "B", kStoryAt + 3), std::tuple(&e.after, "A", kStoryAt + 15)})
                if (!tale->file.empty())
                    text::draw(out, left + at, top + 3, letter,
                               !tale->problem.empty() ? ega::kLightRed
                               : picked               ? ega::kWhite
                                                      : ega::kLightCyan);
        }
        if (!music->empty())
            draw::fillRect(out, left + kMusicAt + 11, top + 4, 7, 7, picked ? ega::kWhite : ega::kLightCyan);
        if (problem(row) != nullptr)
            drawMark(out, left - 10, top + 2);
    }

    // For a row with something wrong.
    static void drawMark(Surface &out, int x, int y) {
        draw::fillRect(out, x, y, 9, 11, ega::kRed);
        text::draw(out, x + 2, y + 1, "!", ega::kWhite);
    }

    void drawFoot(Surface &out) const {
        std::string line = _message;
        std::string more;
        const uint8_t color = line.empty() ? ega::kLightRed : ega::kWhite;
        if (const GameProblem *here = problem(_row); line.empty() && here != nullptr) {
            line = here->text;
            const auto all = std::count_if(_problems.begin(), _problems.end(),
                                           [this](const GameProblem &problem) { return problem.row == _row; });
            if (all > 1)
                more = " (and " + std::to_string(all - 1) + " more)";
        } else if (line.empty() && !_problems.empty()) {
            const auto marked = std::count_if(_rows.begin(), _rows.end(),
                                              [this](const GameRow &row) { return problem(row) != nullptr; });
            line = std::to_string(marked) + (marked == 1 ? " row has" : " rows have") +
                   " something wrong: go to one marked ! to see what.";
        }
        text::draw(out, 44, out.h - 78, text::fitted(line, out.w - 88 - text::width(more)) + more, color);
        constexpr const char *kKeys[] = {
            "Enter: edit   N: new level   D: duplicate   C: chapter from here   Del: take off the list",
            "B, A: its story before, after   Ctrl+Up, Down: move it   Ctrl+S: save   Esc: back",
            "S: write the engine's sounds out, to change   P: pack it into one file   O: open the folder"};
        int y = out.h - 64;
        for (const char *keys : kKeys) {
            text::draw(out, 44, y, keys, ega::kLightGreen);
            y += 12;
        }
    }

    void key(Context &ctx, const Event &ev) {
        const auto rows = int(_rows.size());
        const int at = int(std::find(_rows.begin(), _rows.end(), _row) - _rows.begin());
        const bool up = ev.key == key::kUp;
        if (up || ev.key == key::kDown || ev.key == key::kPageUp || ev.key == key::kPageDown) {
            _message.clear();
            if ((ev.mods & (keymod::kCtrl | keymod::kShift)) && (up || ev.key == key::kDown)) {
                if (!moveRow(ctx.pack, _row, up) && _row.kind == Kind::kChapter && up && at > 1)
                    _message = "The levels above aren't in a chapter: give them one first, with C on the first.";
            } else {
                const int by = up ? -1 : ev.key == key::kDown ? 1 : ev.key == key::kPageUp ? -int(kRows) : int(kRows);
                _row = _rows[size_t(std::clamp(at + by, 0, rows - 1))];
            }
            return look(ctx);
        }
        if (ev.repeat)
            return;
        _message.clear();
        if (ev.mods & keymod::kCtrl) {
            if (ev.key == 's')
                _message = _calls.save(ctx);
            return;
        }
        switch (ev.key) {
        case key::kEscape:
            return leave(ctx);
        case key::kReturn:
        case key::kKpEnter:
            return edit(ctx);
        case 'n':
            _row = addLevel(ctx.pack, _row, {ctx.pack.freeFileName(), startingLevel(), {}, {}, {}});
            break;
        case 'd':
            duplicate(ctx);
            break;
        case 'c':
            return newChapter(ctx);
        case key::kDelete:
        case key::kBackspace:
            return remove(ctx);
        case 'b':
        case 'a':
            if (_row.kind != Kind::kLevel)
                _message = "A story goes before or after a level: pick one.";
            else
                openStory(ctx, ev.key == 'a');
            return;
        case 's':
            writeSounds(ctx);
            break;
        case 'p':
            packUp(ctx);
            break;
        case 'o':
            if (Error err = ctx.sys.openFolder(ctx.pack.folder))
                _message = "The folder can't be opened: " + err.message + ".";
            return;
        default:
            return;
        }
        look(ctx);
    }

    void edit(Context &ctx) {
        if (_row.kind == Kind::kGame)
            ctx.push(gameForm(ctx));
        else if (_row.kind == Kind::kChapter)
            ctx.push(
                chapterForm(ctx, ctx.pack.chapters[_row.index],
                            [index = _row.index](Context &c) -> Pack::Chapter & { return c.pack.chapters[index]; }));
        else if (_row.kind == Kind::kEnding)
            openStory(ctx, true);
        else if (_row.kind == Kind::kHub)
            openHub(ctx);
        else
            leave(ctx, _row.index);
    }

    // Opens the hub; asks first if there's to be one, for the game's players come by it.
    void openHub(Context &ctx) {
        if (ctx.pack.hasHub())
            return leave(ctx, Pack::kHub);
        ctx.push(makeQuestion("Make a hub? Players then walk to the levels through it, and don't pick them from lists. "
                              "It starts with a door to each level, in a room for each chapter.",
                              {"Make a Hub", "Leave It"}, [this](Context &c, size_t answer) {
                                  if (answer != 0)
                                      return;
                                  c.pack.hub = {c.pack.freeFileName("hub"), startingHub(c.pack), {}, {}, {}};
                                  look(c);
                              }));
    }

    // Opens a level's story before or after it, or the ending; asks first if its file can't be read.
    void openStory(Context &ctx, bool after) {
        const Pack &pack = ctx.pack;
        StoryPlace place;
        std::string name = "ending";
        if (_row.kind == Kind::kEnding) {
            place = {"The ending", {}, pack.titleTune(), [](Pack &p) -> Tale & { return p.ending; }};
        } else {
            const size_t level = _row.index;
            const Pack::Entry &e = pack.levels[level];
            place = {
                (after ? "After " : "Before ") + std::to_string(level + 1) + ", " + e.level.title,
                {},
                pack.levelTune(level),
                [level, after](Pack &p) -> Tale & { return after ? p.levels[level].after : p.levels[level].before; }};
            name = e.file.substr(e.file.rfind('/') + 1); // from the start without one, as npos + 1 is 0
            name = name.substr(0, name.rfind('.')) + (after ? "-after" : "-before");
        }
        const Tale &tale = place.tale(ctx.pack);
        place.file = tale.file.empty() ? pack.freeStoryName(name) : tale.file;
        if (tale.problem.empty())
            return ctx.push(makeStoryEditor(tale.story, std::move(place), _calls));
        ctx.push(makeQuestion("The story in " + tale.file + " can't be told: " + tale.problem +
                                  ". Start it afresh? Saving then writes over what's there.",
                              {"Start Afresh", "Leave It"}, [this, place](Context &c, size_t answer) {
                                  if (answer == 0)
                                      c.push(makeStoryEditor({}, place, _calls));
                              }));
    }

    void leave(Context &ctx, size_t level) const {
        ctx.pop();
        _calls.open(ctx, level);
    }

    // Back to the level that was open, wherever it is by now; or, if it's gone, to what's in its place.
    void leave(Context &ctx) {
        const std::vector<Pack::Entry> &levels = ctx.pack.levels;
        if (_level == Pack::kHub)
            return leave(ctx, ctx.pack.hasHub() ? Pack::kHub : 0);
        const auto at =
            std::find_if(levels.begin(), levels.end(), [this](const Pack::Entry &e) { return e.file == _file; });
        leave(ctx, at == levels.end() ? std::min(_level, levels.size() - 1) : size_t(at - levels.begin()));
    }

    void duplicate(Context &ctx) {
        if (_row.kind != Kind::kLevel)
            return;
        Pack::Entry copy = ctx.pack.levels[_row.index];
        copy.file = ctx.pack.freeFileName();
        copy.before = copy.after = {}; // they'd be in the same files
        copy.level.title += " (copy)";
        _row = addLevel(ctx.pack, _row, std::move(copy));
    }

    void remove(Context &ctx) {
        if (_row.kind == Kind::kChapter) {
            takeOff(ctx);
        } else if (_row.kind == Kind::kLevel && ctx.pack.levels.size() == 1) {
            _message = "It's the only level: a game has at least one.";
        } else if (_row.kind == Kind::kLevel || (_row.kind == Kind::kHub && ctx.pack.hasHub()) ||
                   (_row.kind == Kind::kEnding && !ctx.pack.ending.file.empty())) {
            std::string what = _row.kind == Kind::kHub ? "the hub" : "the ending";
            bool stories = false;
            if (_row.kind == Kind::kLevel) {
                const Pack::Entry &e = ctx.pack.levels[_row.index];
                what = '"' + text::fitted(e.level.title, 200) + '"';
                stories = !e.before.file.empty() || !e.after.file.empty();
                what += stories ? " and its stories" : "";
            }
            const char *left = !isSaved(_calls.saved(), ctx.pack, _row)
                                   ? "Not all of it is saved, and what isn't will be lost."
                               : stories ? "Their files stay."
                                         : "Its file stays.";
            ctx.push(makeQuestion("Take " + what + " off the list? " + left, {"Take It Off", "Keep It"},
                                  [this](Context &c, size_t answer) {
                                      if (answer == 0)
                                          takeOff(c);
                                  }));
        }
    }

    // The row after it is picked then.
    void takeOff(Context &ctx) {
        const size_t at = size_t(std::find(_rows.begin(), _rows.end(), _row) - _rows.begin());
        if (_row.kind == Kind::kLevel)
            _calls.takenOff(ctx.pack.levels[_row.index].file);
        else if (_row.kind == Kind::kHub)
            _calls.takenOff(ctx.pack.hub.file);
        removeRow(ctx.pack, _row);
        _rows = gameRows(ctx.pack);
        _row = _rows[std::min(at, _rows.size() - 1)];
        look(ctx);
    }

    void writeSounds(Context &ctx) {
        int written = 0;
        if (Error err = Sounds::writeOwn(ctx.pack.folder, written))
            _message = "They can't be written: " + err.message + ".";
        else if (written == 0)
            _message = "They're there already, in the game's folder, under sounds.";
        else
            _message =
                std::to_string(written) + " sounds written to the game's folder, under sounds: change them there.";
    }

    void packUp(Context &ctx) {
        if (_calls.unsaved(ctx)) {
            _message = "Save it first, with Ctrl+S: what's packed is the game as it's saved.";
            return;
        }
        const std::filesystem::path &folder = ctx.pack.folder;
        const std::string name = fs::toUtf8(folder.has_filename() ? folder.filename() : "game") + kPackedEnding;
        const Error err = packGame(folder, folder / fs::fromUtf8(name));
        _message = err ? "It can't be packed: " + err.message + "."
                       : "The whole game is in " + text::fitted(name, 200) + ", in its folder: press O to get it.";
    }

    std::unique_ptr<Screen> gameForm(const Context &ctx) {
        std::vector<Field> fields = {
            {"Title", ctx.pack.title, "Shown on the title screen and in the launcher."},
            {"Author", ctx.pack.author, "Shown on the title screen."},
            {"Music", ctx.pack.music, kTuneHelp, Field::Kind::kTune, "none"},
            {"Lives", ctx.pack.lives > 0 ? std::to_string(ctx.pack.lives) : std::string(),
             "How many players start with, 1 to 99: they can't go back a move then. Empty: they can, and there are no "
             "lives.",
             Field::Kind::kNumber},
        };
        return makeForm("The game", std::move(fields), [](Context &c, const std::vector<Field> &f) -> std::string {
            int lives = 0;
            if (!f[3].text.empty() && (!parseNumber(f[3].text, lives) || lives < 1 || lives > kMostLives))
                return "A game's lives are 1 to " + std::to_string(kMostLives) + ", or empty for none.";
            c.pack.lives = lives;
            c.pack.title = f[0].text;
            c.pack.author = f[1].text;
            c.pack.music = f[2].text;
            return {};
        });
    }

    // It's there once the form is accepted: its heading may leave levels open that weren't.
    void newChapter(Context &ctx) {
        Pack::Chapter chapter;
        chapter.title = "Chapter " + std::to_string(ctx.pack.chapters.size() + 1);
        ctx.push(chapterForm(ctx, chapter, [this](Context &c) -> Pack::Chapter & {
            _row = addChapter(c.pack, _row, {});
            return c.pack.chapters[_row.index];
        }));
    }

    // `chosen` gives the chapter that gets what's been filled in.
    static std::unique_ptr<Screen> chapterForm(const Context &ctx, const Pack::Chapter &c,
                                               std::function<Pack::Chapter &(Context &)> chosen) {
        std::vector<Field> fields = {
            {"Title", c.title, "Shown where players pick a chapter."},
            {"Needs", writeNeeds(c.needs),
             "What opens it: 5 levels, 8 medals, 6 silver, 3 gold or 4 treasures, say. Empty: it's open from the start."},
            {"Music", c.music, kTuneHelp, Field::Kind::kTune, "the game's", ctx.pack.titleTune()},
        };
        const auto done = [chosen = std::move(chosen)](Context &c, const std::vector<Field> &f) -> std::string {
            Needs needs;
            if (f[0].text.empty())
                return "A chapter has a title.";
            if (!parseNeeds(f[1].text, needs))
                return "That's a number and one of these words: levels, medals, silver, gold, treasures.";
            Pack::Chapter &chapter = chosen(c);
            chapter.title = f[0].text;
            chapter.needs = needs;
            chapter.music = f[2].text;
            return {};
        };
        return makeForm("Chapter", std::move(fields), done);
    }

    const size_t _level; // where the one that's open was
    std::string _file;   // and its file
    EditorCalls _calls;
    std::vector<GameRow> _rows;
    std::vector<GameProblem> _problems;
    GameRow _row; // the one picked
    int _first = 0;
    std::string _message;
};

} // namespace

std::unique_ptr<Screen> makeGameScreen(size_t level, EditorCalls calls) {
    return std::make_unique<GameScreen>(level, std::move(calls));
}

} // namespace reluva::tilepuzzle
