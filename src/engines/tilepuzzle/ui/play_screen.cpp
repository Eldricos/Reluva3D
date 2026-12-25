// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/play_screen.h"

#include "engines/tilepuzzle/game/playthrough.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/render/view.h"

#include <algorithm>
#include <array>
#include <optional>

namespace reluva::tilepuzzle {

namespace {

constexpr int kStatusHeight = 24;
constexpr int kCardLines = 23; // from the card's top to its first line
constexpr int kCardLineHeight = 13;
constexpr const char *kPauseItems[] = {"Go on", "Restart", "Leave"};
// Long enough to see what happened before a key held down goes on.
constexpr int kTicksBeforeNext = kTicksPerSecond / 2;

const char *deathText(Death death) {
    switch (death) {
    case Death::kDrowned:
        return "You drowned.";
    case Death::kFell:
        return "You fell.";
    case Death::kBlast:
        return "The blast got you.";
    case Death::kVenom:
        return "The venom got you.";
    case Death::kTime:
        return "Out of time.";
    default:
        return "You were caught.";
    }
}

class PlayScreen : public Screen {
public:
    // With no index, a test of `level` for the editor.
    PlayScreen(const Level &level, std::optional<size_t> index, std::function<void(const std::string &)> won)
        : _level(level), _index(index), _onWon(std::move(won)), _game(level),
          _state(index ? State::kIntro : State::kPlaying) {}

    void event(Context &ctx, const Event &event) override {
        if (_state == State::kPaused && (event.type == EventType::kMouseMove || event.type == EventType::kMouseDown)) {
            const int item = (event.mouseY - cardArea(std::size(kPauseItems)).top - kCardLines) / kCardLineHeight;
            if (event.mouseY < cardArea(std::size(kPauseItems)).top + kCardLines || item >= int(std::size(kPauseItems)))
                return;
            _pauseItem = item;
        }
        // A click goes on wherever the select control does.
        if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft)
            select(ctx);
        // Coming back to a game that had gone on without its player would be unfair.
        if (event.type == EventType::kFocusLost && _state == State::kPlaying)
            menu(ctx);
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        _inState += ticks;
        if (controls.restart() && _state != State::kIntro)
            return restart();
        if (controls.rewind() && (_state == State::kPlaying || _state == State::kRewound || _state == State::kDied) &&
            _game.rewind()) {
            ctx.sounds.rewind();
            _tapped = Direction::kNone;
            return enter(State::kRewound);
        }
        if (controls.menu())
            return menu(ctx);
        if (controls.select())
            return select(ctx);
        if (_state == State::kPaused && stepY(controls.repeated()) != 0) {
            constexpr int kItems = int(std::size(kPauseItems));
            _pauseItem = (_pauseItem + stepY(controls.repeated()) + kItems) % kItems;
            ctx.sounds.tick();
        }
        // Moving is as good as a key to start with. After going back, it's
        // for the player to say when time goes on.
        if ((_state == State::kIntro || _state == State::kRewound) && controls.pressed() != Direction::kNone)
            enter(State::kPlaying);
        if (_state == State::kPlaying)
            play(ctx, controls, ticks);
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        const Rect area(0, 0, out.w, out.h - kStatusHeight);
        const Point at = placeOf(world().player());
        const View view =
            View::around(area, world().width(), world().height(), {at.x + kTileSize / 2, at.y + kTileSize / 2});
        drawWorld(out, ctx.art, world(), view, _clock);
        drawStatus(ctx, out);
        const Mover &p = world().player();
        const bool inPlay = _state == State::kPlaying || _state == State::kRewound;
        if (inPlay && p.left == 0 && world().ground(p.x, p.y) == Ground::kSign)
            drawSign(out, view.origin.y + at.y < area.height() / 2);
        else if (!inPlay)
            drawCard(out);
    }

private:
    enum class State { kIntro, kPlaying, kRewound, kPaused, kDied, kWon };

    Rect cardArea(size_t lines) const {
        const int half = (kCardLines + 7 + int(lines) * kCardLineHeight) / 2;
        const int middle = (height() - kStatusHeight) / 2;
        return {48, middle - half, width() - 48, middle + half};
    }

    void enter(State state) {
        _state = state;
        _inState = 0;
    }

    void restart() {
        _game = Playthrough(_level);
        _tapped = Direction::kNone;
        enter(State::kPlaying);
    }

    void menu(Context &ctx) {
        if (_state == State::kPlaying || _state == State::kRewound) {
            _pausedIn = _state;
            _pauseItem = 0;
            enter(State::kPaused);
        } else if (_state == State::kPaused) {
            enter(_pausedIn);
        } else {
            ctx.pop();
        }
    }

    void select(Context &ctx) {
        switch (_state) {
        case State::kIntro:
        case State::kRewound:
            enter(State::kPlaying);
            break;
        case State::kPaused:
            if (_pauseItem == 0)
                enter(_pausedIn);
            else if (_pauseItem == 1)
                restart();
            else
                ctx.pop();
            break;
        case State::kDied:
            if (_inState >= kTicksBeforeNext)
                restart();
            break;
        case State::kWon:
            if (_inState < kTicksBeforeNext)
                break;
            ctx.pop();
            if (_index && *_index + 1 < ctx.pack.levels.size())
                ctx.push(makePlayScreen(ctx, *_index + 1));
            break;
        default:
            break;
        }
    }

    void play(Context &ctx, const Controls &controls, int ticks) {
        // A tap during a step counts for the next one, however short it was.
        if (controls.pressed() != Direction::kNone)
            _tapped = controls.pressed();
        for (int i = 0; i < ticks && world().status() == Status::kPlaying; ++i) {
            // What's held matters only when the player can set off: keeping it
            // the same in between keeps the recording short.
            if (world().ready()) {
                _holding = _tapped != Direction::kNone ? _tapped : controls.held();
                _tapped = Direction::kNone;
            }
            _game.tick(_holding);
            ctx.sounds.play(world().happened());
        }
        if (world().status() == Status::kDied) {
            enter(State::kDied);
        } else if (world().status() == Status::kWon) {
            enter(State::kWon);
            if (_onWon)
                _onWon(_game.recording().text());
            if (_index)
                _saved = ctx.progress.won(ctx.pack.levels[*_index].file, world().ticks());
        }
    }

    void drawStatus(const Context &ctx, Surface &out) const {
        const int top = out.h - kStatusHeight;
        draw::fillRect(out, 0, top, out.w, kStatusHeight, ega::kBlue);
        draw::fillRect(out, 0, top, out.w, 1, ega::kLightBlue);
        ctx.art.draw(out, Tile::kGem1, 4, top + 5);
        const std::string gems = world().exitOpen() ? "Exit open" : std::to_string(world().gemsLeft());
        text::draw(out, 24, top + 8, gems, world().exitOpen() ? ega::kLightGreen : ega::kWhite);
        int left = 88;
        for (int c = 0; c < kKeyColors; ++c) {
            if (world().keys(c) == 0)
                continue;
            ctx.art.draw(out, Tile(int(Tile::kKeyRed) + c), left, top + 5);
            if (world().keys(c) > 1)
                text::draw(out, left + 18, top + 8, std::to_string(world().keys(c)), ega::kWhite);
            left += 28;
        }
        for (int k = int(ThingKind::kSpikedBoots); k <= int(ThingKind::kHeavyBoots); ++k)
            if (world().wears(ThingKind(k))) {
                ctx.art.draw(out, Art::thingTile({ThingKind(k), Direction::kNone}), left, top + 5);
                left += 18;
            }
        // The seconds still to come are rounded up: 0:00 is the end.
        const bool limited = world().ticksLeft() >= 0;
        const std::string time = timeText(limited ? world().ticksLeft() + kTicksPerSecond - 1 : world().ticks());
        const bool hurry = limited && world().ticksLeft() < 10 * kTicksPerSecond;
        text::draw(out, out.w - 6 - text::width(time), top + 8, time, hurry ? ega::kLightRed : ega::kWhite);
        const int right = out.w - 44;
        const bool rewound = _state == State::kRewound;
        const std::string title = text::fitted(rewound ? "Move to go on" : _level.title, right - left);
        text::draw(out, right - text::width(title), top + 8, title, rewound ? ega::kYellow : ega::kLightCyan);
    }

    // At the bottom if the player is near the top, so as not to cover them.
    void drawSign(Surface &out, bool low) const {
        const std::string message = _level.signText(world().player().x, world().player().y);
        const std::vector<std::string> lines = text::wrapped(message.empty() ? "The sign is blank." : message, 46);
        const int height = int(lines.size()) * text::kLineHeight + 14;
        const int top = low ? out.h - kStatusHeight - 6 - height : 6;
        const Rect r(12, top, out.w - 12, top + height);
        text::panel(out, r, ega::kBrown, ega::kYellow);
        for (size_t i = 0; i < lines.size(); ++i)
            text::draw(out, r.left + 10, r.top + 8 + int(i) * text::kLineHeight, lines[i], ega::kWhite);
    }

    void drawCard(Surface &out) const {
        std::string heading;
        std::vector<std::string> lines;
        uint8_t fill = ega::kBlue;
        switch (_state) {
        case State::kIntro:
            heading = "Level " + std::to_string(*_index + 1);
            lines = text::wrapped(_level.title, 34);
            if (_level.gemsToOpen() > 0)
                lines.push_back("Gems to find: " + std::to_string(_level.gemsToOpen()));
            if (_level.timeLimit > 0)
                lines.push_back("Time: " + timeText(_level.timeLimit * kTicksPerSecond));
            break;
        case State::kPaused:
            heading = "Paused";
            lines.assign(std::begin(kPauseItems), std::end(kPauseItems));
            break;
        case State::kDied:
            heading = deathText(world().death());
            lines = {"Rewind to take back a move", "Select to try again"};
            fill = ega::kRed;
            break;
        default:
            heading = "Level complete!";
            lines = {"Time: " + timeText(world().ticks())};
            if (!_index)
                lines.push_back(_onWon ? "Kept as the level's solution" : "Back to the editor");
            else if (_saved)
                lines.push_back("Your progress can't be saved");
            fill = ega::kGreen;
            break;
        }
        const Rect r = cardArea(lines.size());
        text::panel(out, r, fill, ega::kWhite);
        text::drawCentred(out, out.w / 2, r.top + 8, heading, ega::kYellow);
        for (size_t i = 0; i < lines.size(); ++i) {
            const bool picked = _state != State::kPaused || int(i) == _pauseItem;
            const int y = r.top + kCardLines + int(i) * kCardLineHeight;
            text::drawCentred(out, out.w / 2, y, lines[i], picked ? ega::kWhite : ega::kLightBlue);
        }
    }

    const World &world() const { return _game.world(); }

    const Level _level;
    const std::optional<size_t> _index;
    const std::function<void(const std::string &)> _onWon;
    Playthrough _game;
    State _state;
    State _pausedIn = State::kPlaying;
    Error _saved;
    Direction _tapped = Direction::kNone;
    Direction _holding = Direction::kNone;
    int _pauseItem = 0;
    int _inState = 0;
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makePlayScreen(const Context &ctx, size_t index) {
    return std::make_unique<PlayScreen>(ctx.pack.levels[index].level, index, nullptr);
}

std::unique_ptr<Screen> makeTestScreen(const Level &level, std::function<void(const std::string &)> won) {
    return std::make_unique<PlayScreen>(level, std::nullopt, std::move(won));
}

} // namespace reluva::tilepuzzle
