// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/play_screen.h"

#include "engines/tilepuzzle/game/medals.h"
#include "engines/tilepuzzle/game/playthrough.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/render/view.h"
#include "engines/tilepuzzle/ui/map_screen.h"
#include "engines/tilepuzzle/ui/standing.h"
#include "engines/tilepuzzle/ui/story_screen.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <initializer_list>
#include <optional>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kStatusHeight = 24;
constexpr int kCardLines = 23; // from the card's top to its first line
constexpr int kCardLineHeight = 13;
constexpr int kLeastTitle = 24; // of the status bar: less has no room for any of it
constexpr int kDoorWidth = 204; // of a line about a chapter
// A replay goes this much faster while a way is held.
constexpr int kFastReplay = 4;

// What a card offers.
enum class Choice {
    kPlay,
    kResume,
    kMap,
    kRace,
    kWatchBest,
    kReadStory,
    kGoOn,
    kRestart,
    kLeave,
    kRewind,
    kNext,
    kWatchThis
};
// `costs`: starting again is for a life.
const char *choiceText(Choice choice, bool costs) {
    switch (choice) {
    case Choice::kPlay:
        return "Play";
    case Choice::kResume:
        return "Go on where you left";
    case Choice::kMap:
        return "Look at the map";
    case Choice::kRace:
        return "Race your best run";
    case Choice::kWatchBest:
        return "Watch your best run";
    case Choice::kReadStory:
        return "Read its story";
    case Choice::kGoOn:
        return "Go on";
    case Choice::kRestart:
        return costs ? "Start again, for a life" : "Start again";
    case Choice::kRewind:
        return "Take back a move";
    case Choice::kNext:
        return "Next level";
    case Choice::kWatchThis:
        return "Watch this run";
    default:
        return "Leave";
    }
}

struct Card {
    std::string heading;
    std::vector<std::string> lines;
    std::vector<Choice> choices;
    uint8_t fill = ega::kBlue;
    Medal medal = Medal::kNone;
};

const char *deathText(Death death) {
    switch (death) {
    case Death::kDrowned:
        return "You drowned.";
    case Death::kBurned:
        return "You burned.";
    case Death::kFell:
        return "You fell.";
    case Death::kBlast:
        return "The blast got you.";
    case Death::kMine:
        return "You stepped on a mine.";
    case Death::kVenom:
        return "The venom got you.";
    case Death::kDart:
        return "The dart got you.";
    case Death::kSpear:
        return "The spear got you.";
    case Death::kTime:
        return "Out of time.";
    default:
        return "You were caught.";
    }
}

class PlayScreen : public Screen {
public:
    // With no index, a test of `level` for the editor. `startLives` is the game's, 0 in one where
    // players go back a move instead.
    PlayScreen(const Level &level, std::string tune, std::optional<size_t> index, Progress::Best best, bool story,
               std::optional<Playthrough> left, std::function<void(const std::string &)> won, int startLives = 0,
               int lives = 0)
        : _level(level), _tune(std::move(tune)), _index(index), _story(story), _onWon(std::move(won)),
          _startLives(startLives), _lives(lives), _medals(index ? medalMoves(level) : MedalMoves{}),
          _best(std::move(best)), _game(level), _left(std::move(left)),
          _state(index ? State::kIntro : State::kPlaying) {
        checkBestRun();
    }

    std::optional<std::string> tune(const Context &) const override { return _tune; }
    bool isPlay() const override { return !isCard(); }

    // Goes on at once with the game left, which it has.
    void resume() {
        _game = std::move(*_left);
        _left.reset();
        _ghost.clear();
        enter(State::kWaiting);
    }

    // Starts at that place in the level, once the player moves.
    void startFrom(Playthrough from) {
        _from = std::move(from);
        restart();
    }

    void leaving(Context &ctx) override { keep(ctx); }

    void shown(Context &ctx) override {
        if (std::exchange(_looking, false))
            return;
        if (!_index)
            return;
        if (_telling) {
            _telling = false;
            enter(_state == State::kFinished ? State::kWon : _state);
            _justTold = true;
            return;
        }
        const Pack::Entry &level = ctx.pack.levels[*_index];
        ctx.last = {level.file, false, ctx.last.count + 1};
        _chapters = standing(ctx.pack, ctx.progress);
        if (_state == State::kIntro && !_left && level.before.ready() && _best.ticks < 0 &&
            ctx.told.insert(level.before.file).second)
            tell(ctx, {&level.before});
    }

    void event(Context &ctx, const Event &event) override {
        const bool click = event.type == EventType::kMouseDown && event.button == MouseButton::kLeft;
        if (isCard() && (click || event.type == EventType::kMouseMove)) {
            const Card c = card();
            const int top = cardArea(c).top + kCardLines + int(c.lines.size()) * kCardLineHeight;
            const int item = event.mouseY < top ? -1 : (event.mouseY - top) / kCardLineHeight;
            if (item >= 0 && item < int(c.choices.size()))
                _picked = item;
        }
        // A click goes on wherever the select control does.
        if (click)
            select(ctx);
        // Coming back to a game that had gone on without its player would be unfair.
        if (event.type == EventType::kFocusLost && _state == State::kPlaying)
            menu(ctx);
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        _inState += ticks;
        if (_state == State::kFinished) {
            if (_inState >= kTicksBeforeNext && !_telling)
                tell(ctx, {_ending ? &ctx.pack.ending : nullptr, &ctx.pack.levels[*_index].after});
            return;
        }
        // A key still going down from the story isn't meant for the level.
        if (_justTold && _inState < kTicksBeforeNext)
            return;
        if (controls.restart() && _state != State::kIntro)
            return restartPressed(ctx);
        if (controls.rewind() && _startLives == 0 &&
            (_state == State::kPlaying || _state == State::kWaiting || _state == State::kDied))
            return rewind(ctx);
        if (controls.map() && _state != State::kWon && _state != State::kWatching)
            return look(ctx);
        if (controls.menu())
            return menu(ctx);
        if (controls.select())
            return select(ctx);
        if (_state == State::kWatching)
            return watch(controls, ticks);
        if (isCard())
            pick(ctx, controls);
        // After going back, or being away, it's for the player to say when time goes on.
        if (_state == State::kWaiting && controls.pressed() != Direction::kNone)
            enter(State::kPlaying);
        if (_state == State::kPlaying)
            play(ctx, controls, ticks);
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        const World &world = shown();
        const Rect area(0, 0, out.w, out.h - kStatusHeight);
        const Point at = placeOf(world.player());
        const View view =
            View::around(area, world.width(), world.height(), {at.x + kTileSize / 2, at.y + kTileSize / 2});
        drawWorld(out, ctx.art, world, view, _clock);
        if (world.dark())
            drawDark(out, world, view, _clock);
        if (_state != State::kWatching && size_t(world.ticks()) < _ghost.size())
            drawGhost(out, ctx.art, _ghost[size_t(world.ticks())], view);
        drawStatus(ctx, out);
        const Mover &p = world.player();
        if (isCard())
            drawCard(out);
        else if (p.left == 0 && world.ground(p.x, p.y) == Ground::kSign)
            drawSign(out, view.origin.y + at.y < area.height() / 2);
    }

private:
    enum class State {
        kIntro,
        kPlaying,
        kWaiting, // for the player to move
        kPaused,
        kDied,
        kFinished,
        kWon,
        kWatching
    }; // kFinished: to be told

    bool isCard() const {
        return _state != State::kPlaying && _state != State::kWaiting && _state != State::kWatching &&
               _state != State::kFinished;
    }

    // Whether the game has only just ended, or a story.
    bool tooSoon() const {
        return (_state == State::kDied || _state == State::kWon || _justTold) && _inState < kTicksBeforeNext;
    }

    // Tells those of the stories there's something to tell of, the last first.
    void tell(Context &ctx, std::initializer_list<const Tale *> tales) {
        for (const Tale *tale : tales)
            if (tale != nullptr && tale->ready()) {
                ctx.push(makeStoryScreen(tale->story));
                _telling = true;
            }
    }

    Rect cardArea(const Card &card) const {
        const int half = (kCardLines + 7 + int(card.lines.size() + card.choices.size()) * kCardLineHeight) / 2;
        const int middle = (height() - kStatusHeight) / 2;
        return {48, middle - half, width() - 48, middle + half};
    }

    void enter(State state) {
        _state = state;
        _inState = 0;
        _picked = 0;
        _justTold = false;
    }

    void restart() {
        _game = _from ? *_from : Playthrough(_level);
        if (!_ghost.empty())
            _ghost = playerPath(_level, _best.run); // it may be a better one by now
        _tapped = Direction::kNone;
        enter(_from ? State::kWaiting : State::kPlaying);
    }

    // A level that's been beaten is played for nothing.
    bool isRisky() const { return _startLives > 0 && _best.ticks < 0; }

    // Whether it would be giving up a game under way: one that's lost has been paid for.
    bool restartCosts() const { return isRisky() && _state != State::kDied && shown().moves() > 0; }

    void restartPressed(Context &ctx) {
        if (_over)
            return;
        if (!restartCosts())
            return restart();
        // A life is too much for one key pressed by mistake.
        if (_state != State::kPaused)
            menu(ctx);
        const std::vector<Choice> choices = card().choices;
        _picked = int(std::find(choices.begin(), choices.end(), Choice::kRestart) - choices.begin());
    }

    void startAgain(Context &ctx) {
        if (restartCosts()) {
            loseLife(ctx);
            if (_over)
                return enter(State::kDied);
        }
        restart();
    }

    // With the last one goes all that was won in the chapter, and the player has as many as at first.
    void loseLife(Context &ctx) {
        _over = --_lives == 0;
        _saved = ctx.progress.setLives(_over ? _startLives : _lives);
        const auto note = [this](const Error &err) {
            if (err && _saved.ok)
                _saved = err;
        };
        std::vector<std::string> files = {ctx.pack.levels[*_index].file};
        if (_over) {
            const ChapterStanding &chapter = _chapters[chapterOf(_chapters, *_index)];
            for (size_t i = chapter.first; i < chapter.end; ++i)
                files.push_back(ctx.pack.levels[i].file);
            note(ctx.progress.forget(files));
        }
        for (const std::string &file : files)
            note(ctx.unfinished.drop(file));
    }

    void rewind(Context &ctx) {
        if (!_game.rewind())
            return;
        ctx.sounds.rewind();
        _tapped = Direction::kNone;
        enter(State::kWaiting);
    }

    void menu(Context &ctx) {
        if (_state == State::kPlaying || _state == State::kWaiting) {
            _pausedIn = _state;
            keep(ctx);
            enter(State::kPaused);
        } else if (_state == State::kPaused) {
            enter(_pausedIn);
        } else if (_state == State::kWatching) {
            enter(_watchedIn);
        } else {
            leave(ctx);
        }
    }

    void leave(Context &ctx) {
        keep(ctx);
        ctx.pop();
    }

    // Keeps the game to go on with another time, but for one that's won; one that's lost as it was a move before.
    void keep(Context &ctx) {
        if (!_index || _over)
            return;
        std::optional<Playthrough> before;
        if (_game.world().status() == Status::kDied) {
            if (_startLives > 0)
                return;
            before = _game;
            before->rewind();
        }
        const auto now = std::chrono::system_clock::now().time_since_epoch();
        const Error err = ctx.unfinished.keep(ctx.pack.levels[*_index].file, _level, before ? *before : _game,
                                              std::chrono::duration_cast<std::chrono::seconds>(now).count());
        _kept = err.ok;
    }

    // Shows the map. The game stands still until the player, back from it, moves.
    void look(Context &ctx) {
        _looking = true;
        if (_state == State::kPlaying)
            enter(State::kWaiting);
        ctx.push(makeMapScreen(shown(), _level.title));
    }

    void pick(Context &ctx, const Controls &controls) {
        const int choices = int(card().choices.size());
        // Moving is as good as a key to start with, where it doesn't pick anything.
        const Direction way = controls.pressed();
        if (_state == State::kIntro && way != Direction::kNone && (choices == 1 || stepY(way) == 0))
            return _left ? resume() : enter(State::kPlaying);
        // A key still held from the game picks nothing, and nor does one just after it.
        if (choices < 2 || stepY(way) == 0 || tooSoon())
            return;
        _picked = (_picked + stepY(way) + choices) % choices;
        ctx.sounds.tick();
    }

    void select(Context &ctx) {
        if (_state == State::kWaiting)
            return enter(State::kPlaying);
        if (_state == State::kWatching)
            return enter(_watchedIn);
        if (!isCard() || tooSoon())
            return;
        switch (card().choices[size_t(_picked)]) {
        case Choice::kPlay:
            _ghost.clear();
            return enter(State::kPlaying);
        case Choice::kResume:
            return resume();
        case Choice::kMap:
            return look(ctx);
        case Choice::kRace:
            _ghost = playerPath(_level, _best.run);
            return enter(State::kPlaying);
        case Choice::kWatchBest:
            return startWatching(_best.run);
        case Choice::kWatchThis:
            return startWatching(_game.recording().text());
        case Choice::kReadStory: {
            const Pack::Entry &level = ctx.pack.levels[*_index];
            return tell(ctx, {_best.ticks < 0 ? nullptr : &level.after, &level.before});
        }
        case Choice::kGoOn:
            return enter(_pausedIn);
        case Choice::kRestart:
            return startAgain(ctx);
        case Choice::kRewind:
            return rewind(ctx);
        case Choice::kNext:
            ctx.pop();
            return ctx.push(makePlayScreen(ctx, *_next));
        default:
            return leave(ctx);
        }
    }

    void startWatching(const std::string &run) {
        _watchedIn = _state;
        _replay.emplace(_level, run);
        enter(State::kWatching);
    }

    void watch(const Controls &controls, int ticks) {
        if (_replay->world().status() == Status::kPlaying)
            _inState = 0;
        else if (_inState >= 2 * kTicksBeforeNext)
            return enter(_watchedIn);
        for (int i = controls.held() == Direction::kNone ? ticks : ticks * kFastReplay; i > 0; --i)
            _replay->tick();
    }

    // The level may have changed since its best run.
    void checkBestRun() {
        if (!proveRun(_level, _best.run).solved)
            _best.run.clear();
    }

    void play(Context &ctx, const Controls &controls, int ticks) {
        // A tap during a step counts for the next one, however short it was.
        if (controls.pressed() != Direction::kNone)
            _tapped = controls.pressed();
        for (int i = 0; i < ticks && _game.world().status() == Status::kPlaying; ++i) {
            // What's held matters only when the player can set off: keeping it
            // the same in between keeps the recording short.
            if (_game.world().ready()) {
                _holding = _tapped != Direction::kNone ? _tapped : controls.held();
                _tapped = Direction::kNone;
            }
            _game.tick(_holding);
            ctx.sounds.play(_game.world().happened());
        }
        if (_game.world().status() == Status::kDied) {
            if (isRisky())
                loseLife(ctx);
            else if (_startLives > 0 && _index)
                _saved = ctx.unfinished.drop(ctx.pack.levels[*_index].file);
            enter(State::kDied);
        } else if (_game.world().status() == Status::kWon)
            win(ctx);
    }

    void win(Context &ctx) {
        enter(State::kWon);
        _ending = false;
        const std::string run = _game.recording().text();
        if (_onWon)
            _onWon(run);
        if (!_index)
            return;
        const std::string &file = ctx.pack.levels[*_index].file;
        _before = _best;
        _saved = ctx.progress.won(file, _level, run);
        if (Error err = ctx.unfinished.drop(file); err && _saved.ok)
            _saved = err;
        _best = ctx.progress.best(file);
        ctx.last.beaten |= _before.ticks < 0;
        _gained = _startLives > 0 ? std::clamp(_best.treasures - _before.treasures, 0, kMostLives - _lives) : 0;
        if (_gained > 0) {
            _lives += _gained;
            if (Error err = ctx.progress.setLives(_lives); err && _saved.ok)
                _saved = err;
        }
        const std::vector<ChapterStanding> before = std::exchange(_chapters, standing(ctx.pack, ctx.progress));
        _next = levelAfter(_chapters, *_index);
        if (ctx.pack.hasHub())
            _next.reset(); // the way there is for the player to walk
        // One line of those that opened and two of the one in the way, a title being as long as
        // it likes: the card has no room for more.
        _doors.clear();
        const std::string now = "Now open: ";
        int opened = 0;
        for (size_t c = 0; c < _chapters.size(); ++c)
            if (_chapters[c].open && !before[c].open && ++opened == 1)
                _doors = {now + text::fitted(_chapters[c].title, kDoorWidth - text::width(now))};
        if (opened > 1)
            _doors = {std::to_string(opened) + " more chapters are open now"};
        const size_t after = chapterOf(_chapters, *_index) + 1;
        const bool room = opened == 0 || !_saved; // that it can't be saved takes a line as well
        if (room && *_index + 1 == _chapters[after - 1].end && after < _chapters.size() && !_chapters[after].open) {
            _doors.push_back(text::fitted(_chapters[after].title, kDoorWidth) + ":");
            _doors.push_back(_chapters[after].missing);
        }
        if (_before.ticks >= 0)
            return;
        // The first win of the last level left is the end of the game, wherever that level is in it.
        _ending = isFinished(_chapters) && ctx.pack.ending.ready();
        if (_ending)
            _next.reset();
        if (_ending || ctx.pack.levels[*_index].after.ready())
            enter(State::kFinished);
    }

    void drawStatus(const Context &ctx, Surface &out) const {
        const World &world = shown();
        const int top = out.h - kStatusHeight;
        draw::fillRect(out, 0, top, out.w, kStatusHeight, ega::kBlue);
        draw::fillRect(out, 0, top, out.w, 1, ega::kLightBlue);
        ctx.art.draw(out, Tile::kGem1, 4, top + 5);
        const std::string gems = world.exitOpen() ? "Exit open" : std::to_string(std::max(0, world.gemsLeft()));
        text::draw(out, 24, top + 8, gems, world.exitOpen() ? ega::kLightGreen : ega::kWhite);
        int left = 88;
        if (_startLives > 0) {
            ctx.art.draw(out, Tile::kPlayerDown1, left, top + 5);
            const std::string lives = std::to_string(_lives);
            text::draw(out, left + 18, top + 8, lives, _lives > 1 ? ega::kWhite : ega::kLightRed);
            left += 18 + text::width(lives) + 6;
        }
        if (const int all = _level.count(ThingKind::kTreasure); all > 0) {
            ctx.art.draw(out, Tile::kTreasure1, left, top + 5);
            const std::string found = std::to_string(world.treasures()) + "/" + std::to_string(all);
            text::draw(out, left + 18, top + 8, found, world.treasures() == all ? ega::kLightGreen : ega::kWhite);
            left += 18 + text::width(found) + 6;
        }
        if (const int all = world.goals(); all > 0) {
            ctx.art.draw(out, Tile::kGoal, left, top + 5);
            const std::string placed = std::to_string(all - world.goalsLeft()) + "/" + std::to_string(all);
            text::draw(out, left + 18, top + 8, placed, world.goalsLeft() == 0 ? ega::kLightGreen : ega::kWhite);
            left += 18 + text::width(placed) + 6;
        }
        // Room for 9999 moves, so that the title stays where it is.
        const int right = out.w - 6 - text::width("9999 moves") - 10;
        left = drawCarried(ctx, out, left, right);
        // The seconds still to come are rounded up: 0:00 is the end.
        const bool limited = world.ticksLeft() >= 0;
        const std::string time = timeText(limited ? world.ticksLeft() + kTicksPerSecond - 1 : world.ticks());
        const bool hurry = limited && world.ticksLeft() < 10 * kTicksPerSecond;
        text::draw(out, out.w - 6 - text::width(time), top + 3, time, hurry ? ega::kLightRed : ega::kWhite);
        const std::string moves = movesText(world.moves());
        text::draw(out, out.w - 6 - text::width(moves), top + 13, moves, ega::kGrey);
        const std::string message = _state == State::kWaiting    ? "Move to go on"
                                    : _state == State::kWatching ? "Replay"
                                                                 : "";
        const std::string title = text::fitted(message.empty() ? _level.title : message, right - left);
        if (right - left >= kLeastTitle)
            text::draw(out, right - text::width(title), top + 8, title,
                       message.empty() ? ega::kLightCyan : ega::kYellow);
    }

    // The keys, and what's worn; gives where the next thing goes. They're closer together if there's no room else.
    int drawCarried(const Context &ctx, Surface &out, int left, int right) const {
        constexpr int kKeyWidth = 28; // with how many there are
        constexpr int kWornWidth = 18;
        const World &world = shown();
        const int top = out.h - kStatusHeight;
        int wide = 0;
        for (int c = 0; c < kKeyColors; ++c)
            wide += world.keys(c) > 0 ? kKeyWidth : 0;
        for (int k = int(ThingKind::kSpikedBoots); k <= int(ThingKind::kLantern); ++k)
            wide += world.wears(ThingKind(k)) ? kWornWidth : 0;
        const int room = right - left;
        int used = 0;
        const auto place = [&](int width) {
            const int at = left + (wide > room ? used * room / wide : used);
            used += width;
            return at;
        };
        for (int c = 0; c < kKeyColors; ++c) {
            if (world.keys(c) == 0)
                continue;
            const int x = place(kKeyWidth);
            ctx.art.drawKeyed(out, Tile(int(Tile::kKeyRed) + c), c, x, top + 5);
            if (world.keys(c) > 1)
                text::draw(out, x + 18, top + 8, std::to_string(world.keys(c)), ega::kWhite);
        }
        for (int k = int(ThingKind::kSpikedBoots); k <= int(ThingKind::kLantern); ++k)
            if (world.wears(ThingKind(k)))
                ctx.art.draw(out, Art::thingTile({ThingKind(k), Direction::kNone}), place(kWornWidth), top + 5);
        return left + std::min(wide, room);
    }

    // At the bottom if the player is near the top, so as not to cover them.
    void drawSign(Surface &out, bool low) const {
        const std::string message = _level.signText(shown().player().x, shown().player().y);
        text::message(out, {0, 0, out.w, out.h - kStatusHeight}, low,
                      text::wrapped(message.empty() ? "The sign is blank." : message, text::kMessageColumns),
                      ega::kBrown, ega::kYellow);
    }

    // With none, what the next one takes.
    void addMedalLine(std::vector<std::string> &lines, Medal has) const {
        if (_medals.gold == 0 || has == Medal::kGold)
            return;
        const Medal next = Medal(int(has) + 1);
        const int most = next == Medal::kGold ? _medals.gold : next == Medal::kSilver ? _medals.silver : _medals.bronze;
        lines.push_back(std::string(medalName(next)) + " takes " + movesText(most) + " or fewer");
    }

    Card card() const {
        Card c;
        switch (_state) {
        case State::kIntro:
            c.heading = "Level " + std::to_string(*_index + 1);
            c.lines = text::wrapped(_level.title, 34);
            // What a game that's under way has left to do is seen in it, and the card has no room for more.
            if (const int gems = _level.gemsToOpen(), goals = _game.world().goals(); !_left && goals > 0)
                c.lines.push_back((gems > 0 ? "Gems: " + std::to_string(gems) + ", boulders to place: "
                                            : std::string("Boulders to place: ")) +
                                  std::to_string(goals));
            else if (!_left && gems > 0)
                c.lines.push_back("Gems to find: " + std::to_string(gems));
            if (const int all = _level.count(ThingKind::kTreasure); !_left && all > 0)
                c.lines.push_back(_best.ticks < 0 ? "Treasures: " + std::to_string(all)
                                                  : treasuresText(_best.treasures, _level) + " found");
            if (!_left && _level.timeLimit > 0)
                c.lines.push_back("Time: " + timeText(_level.timeLimit * kTicksPerSecond));
            if (_best.ticks >= 0)
                c.lines.push_back(bestText(_best));
            c.medal = medalFor(_medals, _best.moves);
            addMedalLine(c.lines, c.medal);
            if (_left)
                c.lines.push_back("You left it after " + movesText(_left->world().moves()));
            c.choices = {Choice::kPlay};
            if (_left)
                c.choices = {Choice::kResume, Choice::kRestart};
            if (!_best.run.empty())
                c.choices.insert(c.choices.end(), {Choice::kRace, Choice::kWatchBest});
            if (_story)
                c.choices.push_back(Choice::kReadStory);
            break;
        case State::kPaused:
            c.heading = "Paused";
            if (_index && _game.world().moves() > 0)
                c.lines = {_kept ? "Leaving keeps your place" : "Your place can't be kept"};
            c.choices = {Choice::kGoOn, Choice::kMap, Choice::kRestart, Choice::kLeave};
            break;
        case State::kDied:
            c.heading = deathText(_game.world().death());
            c.choices = {Choice::kRewind, Choice::kRestart, Choice::kLeave};
            if (_startLives > 0)
                c.choices.erase(c.choices.begin());
            if (isRisky() && !_over)
                c.lines = {livesText(_lives) + " left"};
            if (_over) {
                if (_game.world().status() == Status::kDied)
                    c.lines = {c.heading};
                c.heading = "Game over";
                c.lines.emplace_back(_chapters.size() > 1 ? "Win this chapter's levels again" : "Win the levels again");
                c.choices = {Choice::kLeave};
            }
            if (_saved && _startLives > 0)
                c.lines.push_back("Your progress can't be saved");
            c.fill = ega::kRed;
            break;
        default:
            c.heading = "Level complete!";
            c.lines = {movesText(_game.world().moves()) + ", " + timeText(_game.world().ticks())};
            if (const int all = _level.count(ThingKind::kTreasure); all > 0)
                c.lines[0] += ", " + std::to_string(_game.world().treasures()) + "/" + std::to_string(all) +
                              (all == 1 ? " treasure" : " treasures");
            if (_gained > 0) // in the place of the other: the card has no room for both
                c.lines.push_back(livesText(_gained) + " more, for treasure");
            else if (_index && _before.ticks >= 0)
                c.lines.push_back(bestText(_before) + " before");
            c.medal = medalFor(_medals, _game.world().moves());
            if (c.medal != Medal::kNone)
                c.lines.push_back(std::string(medalName(c.medal)) + " medal");
            addMedalLine(c.lines, c.medal);
            c.lines.insert(c.lines.end(), _doors.begin(), _doors.end());
            if (!_index && _onWon)
                c.lines.push_back("Kept as the level's solution");
            if (_saved)
                c.lines.push_back("Your progress can't be saved");
            c.choices = {Choice::kLeave, Choice::kWatchThis, Choice::kRestart};
            if (_next)
                c.choices.insert(c.choices.begin(), Choice::kNext);
            c.fill = ega::kGreen;
            break;
        }
        return c;
    }

    void drawCard(Surface &out) const {
        const Card c = card();
        const Rect r = cardArea(c);
        text::panel(out, r, c.fill, ega::kWhite);
        text::drawCentred(out, out.w / 2, r.top + 8, c.heading, ega::kYellow);
        if (c.medal != Medal::kNone) {
            const int beside = text::width(c.heading) / 2 + 6;
            drawMedal(out, c.medal, out.w / 2 + beside, r.top + 7);
            drawMedal(out, c.medal, out.w / 2 - beside - kMedalSize, r.top + 7);
        }
        int y = r.top + kCardLines;
        for (const std::string &line : c.lines) {
            text::drawCentred(out, out.w / 2, y, line, ega::kWhite);
            y += kCardLineHeight;
        }
        for (size_t i = 0; i < c.choices.size(); ++i) {
            const bool picked = int(i) == _picked;
            if (picked)
                draw::fillRect(out, r.left + 6, y - 2, r.width() - 12, kCardLineHeight - 1, ega::kBlack);
            text::drawCentred(out, out.w / 2, y, choiceText(c.choices[i], restartCosts()),
                              picked ? ega::kYellow : ega::kLightCyan);
            y += kCardLineHeight;
        }
    }

    // The game, the one left before it goes on, or the replay being watched.
    const World &shown() const {
        return _state == State::kWatching         ? _replay->world()
               : _state == State::kIntro && _left ? _left->world()
                                                  : _game.world();
    }

    const Level _level;
    const std::string _tune;
    const std::optional<size_t> _index;
    const bool _story; // it has one that can be read again
    const std::function<void(const std::string &)> _onWon;
    const int _startLives;
    int _lives;         // left
    int _gained = 0;    // with the last win
    bool _over = false; // the last life is gone
    const MedalMoves _medals;
    Progress::Best _best;
    Progress::Best _before; // the last win
    std::vector<ChapterStanding> _chapters;
    std::optional<size_t> _next;     // the level to go on to, once it's won
    std::vector<std::string> _doors; // what's said of the chapters that opened, or of the one in the way
    Playthrough _game;
    std::optional<Playthrough> _left; // the game to go on with, until that's chosen
    std::optional<Playthrough> _from; // where a test starts, if not at the level's start
    State _state;
    State _pausedIn = State::kPlaying;
    bool _ending = false;  // the win was the game's last
    bool _telling = false; // a story is over this screen
    bool _justTold = false;
    bool _looking = false; // the map is over this screen
    bool _kept = true;     // the game could be, when it was paused
    std::optional<Replay> _replay;
    State _watchedIn = State::kIntro;
    std::vector<Mover> _ghost; // where the best run's player is on each tick; empty without a race
    Error _saved;
    Direction _tapped = Direction::kNone;
    Direction _holding = Direction::kNone;
    int _picked = 0; // on the card
    int _inState = 0;
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makePlayScreen(const Context &ctx, size_t index) {
    const Pack::Entry &e = ctx.pack.levels[index];
    const Progress::Best best = ctx.progress.best(e.file);
    const bool story = e.before.ready() || (best.ticks >= 0 && e.after.ready());
    const Unfinished::Game *left = ctx.unfinished.find(e.file, e.level);
    return std::make_unique<PlayScreen>(e.level, ctx.pack.levelTune(index), index, best, story,
                                        left ? resumed(e.level, *left) : std::nullopt, nullptr, ctx.pack.lives,
                                        ctx.progress.lives(ctx.pack.lives));
}

std::unique_ptr<Screen> makeResumedScreen(const Context &ctx, const std::string &file) {
    const auto &levels = ctx.pack.levels;
    const auto at =
        std::find_if(levels.begin(), levels.end(), [&file](const Pack::Entry &e) { return e.file == file; });
    if (at == levels.end())
        return nullptr;
    const Unfinished::Game *game = ctx.unfinished.find(file, at->level);
    std::optional<Playthrough> left = game ? resumed(at->level, *game) : std::nullopt;
    if (!left)
        return nullptr;
    const auto index = size_t(at - levels.begin());
    auto screen =
        std::make_unique<PlayScreen>(at->level, ctx.pack.levelTune(index), index, ctx.progress.best(file), false,
                                     std::move(left), nullptr, ctx.pack.lives, ctx.progress.lives(ctx.pack.lives));
    screen->resume();
    return screen;
}

std::unique_ptr<Screen> makeTestScreen(const Level &level, std::string tune,
                                       std::function<void(const std::string &)> won, std::optional<Playthrough> from) {
    auto screen = std::make_unique<PlayScreen>(level, std::move(tune), std::nullopt, Progress::Best{}, false,
                                               std::nullopt, std::move(won));
    if (from)
        screen->startFrom(std::move(*from));
    return screen;
}

} // namespace reluva::tilepuzzle
