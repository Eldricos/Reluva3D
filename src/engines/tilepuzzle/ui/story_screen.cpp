// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/story_screen.h"

#include "common/fs.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/render/story_page.h"
#include "engines/tilepuzzle/render/text.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

namespace {

// A broken picture can take a tenth of a second to find out about, and a story has up to 200 pages.
constexpr size_t kMostUnshown = 10;

class StoryScreen : public Screen {
public:
    explicit StoryScreen(Story story) : _story(std::move(story)) {}

    std::optional<std::string> tune(const Context &) const override {
        if (_story.music.empty())
            return std::nullopt;
        return _story.music == kNoMusic ? "" : _story.music;
    }

    void shown(Context &ctx) override {
        if (!turn(ctx, 0, true))
            ctx.pop();
    }

    void event(Context &ctx, const Event &event) override {
        if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft && _clock >= kTicksBeforeNext)
            next(ctx);
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        // A key still going down from the game doesn't turn a page.
        if (_clock < kTicksBeforeNext)
            return;
        if (controls.menu())
            ctx.pop();
        else if (controls.select() || controls.pressed() == Direction::kRight)
            next(ctx);
        else if (controls.rewind() || controls.pressed() == Direction::kLeft)
            back(ctx);
    }

    void draw(const Context &, Surface &out) const override {
        drawStory(out, _shown.page, _shown.rows, _row, _shown.picture.w > 0 ? &_shown.picture : nullptr);
        if (_clock / 30 % 2)
            text::draw(out, out.w - 11, out.h - 11, ">", ega::kYellow);
    }

private:
    struct Shown {
        size_t at = 0; // in the story
        StoryPage page;
        std::vector<StoryRow> rows;
        Surface picture; // of no size without one
    };

    // Shows the page, or the nearest one on from it or back that has something on it; false if there's none.
    bool turn(const Context &ctx, size_t at, bool on) {
        // Back from the first, `at` is past the end as well.
        for (; at < _story.pages.size(); at += on ? 1 : size_t(-1)) {
            Shown next{at, _story.pages[at], {}, {}};
            std::string &picture = next.page.picture;
            const std::string name = fs::toLower(picture);
            if (_unshown.contains(name) || _unshown.size() >= kMostUnshown ||
                (!picture.empty() && loadPicture(pathOf(ctx.pack.folder, picture), next.picture))) {
                // One that can't be shown is left out, and not read again for each page that has it.
                if (!name.empty())
                    _unshown.insert(name);
                next.picture = Surface();
                picture.clear();
            }
            if (next.page.empty())
                continue;
            next.rows = storyRows(next.page);
            _shown = std::move(next);
            _row = 0;
            return true;
        }
        return false;
    }

    size_t room() const { return storyRoom(_shown.picture.w > 0); }

    void next(Context &ctx) {
        if (_row + room() < _shown.rows.size())
            _row += room();
        else if (!turn(ctx, _shown.at + 1, true))
            ctx.pop();
    }

    void back(const Context &ctx) {
        if (_row > 0)
            _row -= room();
        else if (turn(ctx, _shown.at - 1, false) && !_shown.rows.empty())
            _row = (_shown.rows.size() - 1) / room() * room();
    }

    const Story _story;
    Shown _shown;
    std::set<std::string> _unshown; // pictures, in lower case
    size_t _row = 0;                // the first on the screen
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makeStoryScreen(const Story &story) {
    return std::make_unique<StoryScreen>(story);
}

} // namespace reluva::tilepuzzle
