// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/editor/solver_screen.h"

#include "engines/tilepuzzle/editor/dialogs.h"
#include "engines/tilepuzzle/game/solver.h"
#include "engines/tilepuzzle/render/text.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

// Bytes: a small level's search seldom takes a tenth of it, and a large one's would never end.
constexpr size_t kMostMemory = size_t(512) << 20;
// How long it searches between two pictures, in milliseconds; and in steps, as
// a system without a screen has a clock that stands still meanwhile.
constexpr uint64_t kSliceMillis = 12;
constexpr int kSliceSteps = 4096;
constexpr int kStepsPerLook = 16; // at the clock

constexpr Rect kPanel{100, 130, kEditorWidth - 100, 330};

class SolverScreen : public Screen {
public:
    SolverScreen(const Level &level, std::function<void(Context &, const std::string &)> found)
        : _solver(std::in_place, level), _found(std::move(found)) {}

    int width() const override { return kEditorWidth; }
    int height() const override { return kEditorHeight; }

    void event(Context &ctx, const Event &ev) override {
        const bool over = !_solver && ((ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) ||
                                       (ev.type == EventType::kKeyDown && !ev.repeat && ev.key == key::kReturn));
        if (over || (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
            ctx.pop();
    }

    void update(Context &ctx, const Controls &, int) override {
        if (!_solver)
            return;
        const uint64_t start = ctx.sys.getMillis();
        bool on = true;
        for (int i = 0; on && i < kSliceSteps; ++i) {
            if (i % kStepsPerLook == 0 && ctx.sys.getMillis() - start >= kSliceMillis)
                break;
            on = _solver->step() && _solver->memory() < kMostMemory;
        }
        _result = _solver->result();
        _memory = _solver->memory();
        if (on)
            return;
        _solver.reset();
        if (_result.outcome == SolverResult::Outcome::kSolved) {
            ctx.pop();
            _found(ctx, _result.solution);
        }
    }

    void draw(const Context &, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        text::panel(out, kPanel, ega::kBlue, ega::kLightCyan);
        const int left = kPanel.left + 24;
        text::draw(out, left, kPanel.top + 18, title(), ega::kYellow, 2);
        text::draw(out, left, kPanel.top + 52, std::to_string(_result.states) + " positions looked at", ega::kWhite);
        const int whole = kPanel.width() - 48;
        const int part = int(uint64_t(whole) * std::min(_memory, kMostMemory) / kMostMemory);
        draw::fillRect(out, left, kPanel.top + 70, whole, 8, ega::kBlack);
        draw::fillRect(out, left, kPanel.top + 70, part, 8, ega::kCyan);
        int y = kPanel.top + 92;
        for (const std::string &line : text::wrapped(about(), whole / text::width(" "))) {
            text::draw(out, left, y, line, ega::kGrey);
            y += text::kLineHeight + 2;
        }
        text::draw(out, left, kPanel.bottom - 26, _solver ? "Esc: stop" : "Enter: back", ega::kLightGreen);
    }

private:
    const char *title() const {
        if (_solver)
            return "Looking for a solution";
        return _result.outcome == SolverResult::Outcome::kUnsolvable ? "No way found" : "Given up";
    }

    const char *about() const {
        if (_solver)
            return "It ends when it finds one, or when the bar is full: then the level has too many ways to "
                   "be played for all of them to be tried.";
        if (_result.outcome == SolverResult::Outcome::kUnsolvable)
            return "Every way it knows has been tried, and none beats the level. It only waits in steps of a "
                   "moment, so a level that hangs on perfect timing may still be possible.";
        return "The level has too many ways to be played for all of them to be tried. Beat it yourself, with "
               "F5: that finds a solution just as well.";
    }

    std::optional<Solver> _solver; // until the search is over
    std::function<void(Context &, const std::string &)> _found;
    SolverResult _result;
    size_t _memory = 0; // bytes, taken by the search
};

} // namespace

std::unique_ptr<Screen> makeSolverScreen(const Level &level,
                                         std::function<void(Context &, const std::string &)> found) {
    return std::make_unique<SolverScreen>(level, std::move(found));
}

} // namespace reluva::tilepuzzle
