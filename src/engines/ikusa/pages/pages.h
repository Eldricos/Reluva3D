// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/types.h"
#include "engines/ikusa/galaxyangel/formats/picture.h"
#include "engines/ikusa/galaxyangel/game_data.h"
#include "graphics/truetype.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The pages of Galaxy Angel's data viewer (viewer.cpp). Each is a list at
// the left and what's chosen in it at the right: text, a picture at its
// place on the game's 640 by 480 screen, or a sound.
//   Up/Down: previous/next   PageUp/PageDown: a page at a time   Home/End: first/last
//   Left/Right: back and on through its text
//   Space or Enter: play or stop its sound

namespace reluva::ikusa::galaxyangel {

constexpr int kPageW = 920;
constexpr int kPageH = 520;

/** What a page shows of a thing. */
struct Shown {
    std::vector<std::string> lines;
    Picture picture;                     ///< no frames: none
    std::shared_ptr<audio::Sound> sound; ///< null: none
};

/**
 * One page. Its time is the viewer's clock, so `reluva-tool ikusa page`
 * can draw one after given keys as the viewer would.
 */
class Page {
public:
    /** What it lists, and how to show one of them. */
    struct Contents {
        std::string name;
        std::vector<std::string> rows;
        std::function<Shown(size_t row)> show;
    };

    /** @param mixer Null for no sound. */
    Page(Surface &screen, ttf::Font &font, audio::Mixer *mixer, Contents contents);

    const std::string &name() const { return _contents.name; }
    size_t count() const { return _contents.rows.size(); }
    /** Draws the page as it's shown, at `nowMs`. */
    void activate(uint64_t nowMs);
    /** Stops its sound when another page is shown. */
    void deactivate() { stop(); }
    void handleKey(uint32_t key, uint64_t nowMs);
    /** Plays on to `nowMs`, drawing the page again if it changes. */
    void update(uint64_t nowMs);
    /** What the window's title says. */
    std::string title() const;

private:
    void choose(int row, uint64_t nowMs);
    void stop();
    uint32_t frameAt(uint64_t nowMs) const;
    void draw(uint64_t nowMs);
    void drawText(int x, int y, int w, const std::string &text, Color colour);

    Surface &_screen;
    ttf::Font &_font;
    audio::Mixer *_mixer;
    Contents _contents;
    Shown _shown;
    bool _loaded = false;
    int _current = 0;
    int _top = 0; ///< the first line of its text shown
    uint64_t _since = 0;
    uint32_t _frame = 0;
    audio::SoundHandle _playing = audio::kNoSound;
};

/**
 * The pages, in the order Tab goes through them: scenes, movies, battles,
 * pictures, animations, sounds, scripts, tables and models.
 */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, ttf::Font &font, const GameData &data,
                                             audio::Mixer *mixer);

} // namespace reluva::ikusa::galaxyangel
