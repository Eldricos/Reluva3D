// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/solution_screen.h"

#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/game/playthrough.h"
#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/render/view.h"
#include "engines/tilepuzzle/ui/play_screen.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kPanelHeight = 72;
constexpr Rect kMap{0, 0, kEditorWidth, kEditorHeight - kPanelHeight};
// The line that stands for the whole recording, and where it can be clicked.
constexpr Rect kLine{12, kMap.bottom + 24, kEditorWidth - 12, kMap.bottom + 32};
constexpr Rect kLineTouch{0, kLine.top - 5, kEditorWidth, kLine.bottom + 5};
// Ticks played for each that passes, in quarters.
constexpr int kSpeeds[] = {1, 2, 4, 8, 16, 32};
constexpr const char *kSpeedNames[] = {"a quarter speed", "half speed", "", "2 x speed", "4 x speed", "8 x speed"};
static_assert(std::size(kSpeeds) == std::size(kSpeedNames));
constexpr int kUsualSpeed = 2;

class SolutionScreen : public Screen {
public:
    SolutionScreen(const Level &level, const std::string &run, const Breakage &breakage, std::string tune,
                   std::function<void(const std::string &)> won)
        : _level(level), _tune(std::move(tune)), _onWon(std::move(won)), _breakage(breakage), _reel(level, run),
          _playing(!broken()) {
        if (broken())
            _reel.go(_breakage.ticks);
    }

    int width() const override { return kEditorWidth; }
    int height() const override { return kEditorHeight; }

    // Once it's won another way, what was watched here is the solution no more.
    void shown(Context &ctx) override {
        if (_won)
            ctx.pop();
    }

    void event(Context &ctx, const Event &ev) override {
        if (ev.type == EventType::kKeyDown)
            return key(ctx, ev);
        if (ev.type == EventType::kMouseUp || ev.type == EventType::kFocusLost)
            _dragging = false;
        const Point at{ev.mouseX, ev.mouseY};
        if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
            _dragging = kLineTouch.contains(at);
            if (!_dragging)
                return playOrStop();
        }
        if (_dragging && (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseMove))
            stopAt((at.x - kLine.left) * _reel.length() / kLine.width());
    }

    void update(Context &ctx, const Controls &, int ticks) override {
        _clock += ticks;
        if (!_playing)
            return;
        _quarters += ticks * kSpeeds[_speed];
        for (; _quarters >= 4 && !atEnd(); _quarters -= 4) {
            _reel.go(now() + 1);
            ctx.sounds.play(_reel.world().happened());
        }
        if (atEnd())
            _playing = false;
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        const World &world = _reel.world();
        const Point at = placeOf(world.player());
        const View view =
            View::around(kMap, world.width(), world.height(), {at.x + kTileSize / 2, at.y + kTileSize / 2});
        drawWorld(out, ctx.art, world, view, _clock);
        if (broken()) {
            const int x = view.origin.x + _breakage.cell.x * kTileSize;
            const int y = view.origin.y + _breakage.cell.y * kTileSize;
            draw::frameRect(out, x - 1, y - 1, kTileSize + 2, kTileSize + 2, ega::kYellow);
            draw::frameRect(out, x - 2, y - 2, kTileSize + 4, kTileSize + 4, ega::kLightRed);
        }
        drawPanel(out);
    }

private:
    bool broken() const { return _breakage.kind != Breakage::Kind::kNone; }
    int now() const { return _reel.world().ticks(); }
    bool atEnd() const { return now() >= _reel.length(); }

    void playOrStop() {
        _playing = !_playing;
        _quarters = 0;
        // At its end, once more from the start.
        if (_playing && atEnd())
            _reel.go(0);
    }

    void stopAt(int ticks) {
        _playing = false;
        _reel.go(ticks);
    }

    // Hands the level over to the designer as it stands here.
    void playOn(Context &ctx) {
        _playing = false;
        Playthrough from = playedTo(_level, _reel.recording(), now());
        // Where it's over there's nothing to go on with but the last move, made otherwise.
        if (from.world().status() != Status::kPlaying)
            from.rewind();
        ctx.sounds.reload();
        const auto won = [this](const std::string &run) {
            _won = true;
            _onWon(run);
        };
        ctx.push(makeTestScreen(_level, _tune, won, std::move(from)));
    }

    // To where a move sets off: the next one, or the one before.
    void step(bool forward) {
        const std::vector<int> &moves = _reel.moves();
        if (forward) {
            const auto next = std::upper_bound(moves.begin(), moves.end(), now());
            stopAt(next == moves.end() ? _reel.length() : *next);
        } else {
            const auto next = std::lower_bound(moves.begin(), moves.end(), now());
            stopAt(next == moves.begin() ? 0 : *(next - 1));
        }
    }

    void key(Context &ctx, const Event &ev) {
        switch (ev.key) {
        case key::kEscape:
        case key::kF1 + 6:
            if (!ev.repeat)
                ctx.pop();
            break;
        case key::kSpace:
        case key::kReturn:
        case key::kKpEnter:
            if (!ev.repeat)
                playOrStop();
            break;
        case key::kRight:
        case key::kLeft:
            step(ev.key == key::kRight);
            break;
        case key::kUp:
            _speed = std::min(_speed + 1, int(std::size(kSpeeds)) - 1);
            break;
        case key::kDown:
            _speed = std::max(_speed - 1, 0);
            break;
        case key::kHome:
            stopAt(0);
            break;
        case key::kEnd:
            stopAt(_reel.length());
            break;
        case 'p':
        case key::kF1 + 4:
            if (_onWon && !ev.repeat)
                playOn(ctx);
            break;
        case 'b':
            if (broken())
                stopAt(_breakage.ticks);
            break;
        default:
            break;
        }
    }

    // How it stands, in a few words.
    std::string state() const {
        if (_reel.world().status() == Status::kWon)
            return "Beaten";
        if (atEnd())
            return "The end";
        return _playing ? kSpeedNames[_speed] : "Stopped";
    }

    void drawPanel(Surface &out) const {
        draw::fillRect(out, 0, kMap.bottom, out.w, kPanelHeight, ega::kBlue);
        draw::fillRect(out, 0, kMap.bottom, out.w, 1, ega::kLightBlue);
        const std::string where = "Move " + std::to_string(_reel.world().moves()) + " of " +
                                  std::to_string(_reel.moves().size()) + "   " + timeText(now()) + " of " +
                                  timeText(_reel.length()) + "   " + state();
        text::draw(out, 12, kMap.bottom + 8, where, ega::kWhite);
        const std::string about = broken() ? breakageText(_breakage) : _level.title;
        const std::string shown = text::fitted(about, out.w - 48 - text::width(where));
        text::draw(out, out.w - 12 - text::width(shown), kMap.bottom + 8, shown,
                   broken() ? ega::kYellow : ega::kLightCyan);

        const auto along = [this](int ticks) {
            return kLine.left + ticks * kLine.width() / std::max(1, _reel.length());
        };
        draw::fillRect(out, kLine.left, kLine.top, kLine.width(), kLine.height(), ega::kBlack);
        draw::fillRect(out, kLine.left, kLine.top, along(now()) - kLine.left, kLine.height(), ega::kCyan);
        if (broken())
            draw::fillRect(out, along(_breakage.ticks) - 1, kLine.top - 2, 3, kLine.height() + 4, ega::kLightRed);
        draw::fillRect(out, along(now()) - 1, kLine.top - 3, 3, kLine.height() + 6, ega::kWhite);
        text::draw(out, 12, kMap.bottom + 42,
                   std::string("Space: ") + (_playing ? "stop" : "play") +
                       "   Left, Right: a move   Up, Down: speed   Home, End   Esc: back",
                   ega::kLightGreen);
        text::draw(out, 12, kMap.bottom + 56,
                   std::string(_onWon ? "P: play on from here   " : "") + (broken() ? "B: where it goes wrong" : ""),
                   ega::kLightGreen);
    }

    const Level _level;
    const std::string _tune;
    const std::function<void(const std::string &)> _onWon;
    Breakage _breakage;
    Reel _reel;
    bool _playing;
    bool _won = false;      // played on from here
    bool _dragging = false; // along the line
    int _speed = kUsualSpeed;
    int _quarters = 0; // of a tick, passed and not played yet
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makeSolutionScreen(const Level &level, const std::string &run, const Breakage &breakage,
                                           std::string tune, std::function<void(const std::string &)> won) {
    return std::make_unique<SolutionScreen>(level, run, breakage, std::move(tune), std::move(won));
}

} // namespace reluva::tilepuzzle
