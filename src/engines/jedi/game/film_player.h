// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "engines/jedi/formats/delta.h"
#include "engines/jedi/formats/film.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/game/text_crawl.h"
#include "engines/jedi/game/transition.h"

#include <optional>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * Plays a cut scene's film a frame at a time, into a picture and lists of
 * what else is to happen; it neither waits nor sounds itself
 * (docs/engines/jedi/games/darkforces/systems/cut-scenes.md).
 */
class FilmPlayer {
public:
    /** What a sound is to do now. */
    struct SoundCommand {
        const std::string *file = nullptr; // as the film names it
        const Film::Command *command = nullptr;
    };

    /**
     * Reads a film and the pictures and palettes it names, all from its
     * archive; as in the original, one that's missing one of them isn't
     * played.
     * @param crawlLag With it, the film's picture `textcraw` is the opening's
     *        text, which falls behind by so many 1/256ths of a row each frame.
     */
    Error open(const Archive &archive, const std::string &name, std::optional<int> crawlLag = {});

    const Film &film() const { return _film; }
    /** The frame next() gives, from 0. */
    int frame() const { return _frame; }
    bool finished() const { return _frame >= _film.length; }

    /** Goes on by a frame; `shown` are the colours on the screen, which stay if the film doesn't change them. */
    void next(const Colors &shown);

    /** The frame, and how it comes on the screen. */
    ///@{
    const FilmPicture &picture() const { return _picture; }
    Cut cut() const { return _cut; }
    ///@}
    /** What the sounds do as the frame is made ready. */
    const std::vector<SoundCommand> &sounds() const { return _sounds; }
    /** The music's cue then, by its place in the sequence; 0 stops the music. */
    std::optional<int> cue() const { return _cue; }

private:
    // Something in the film, and where it is now.
    struct Actor {
        const Film::Part *part = nullptr;
        size_t next = 0; // its next command
        std::vector<Delta> frames;
        PartialPalette colors;
        bool crawls = false;

        // In whole ones and 1/256ths.
        struct Number {
            int whole = 0;
            int part = 0;
            void add(const Number &by);
        };
        Number x;
        Number y;
        Number speedX;
        Number speedY;
        Number frame;
        Number frameSpeed;
        int left = 0; // of all its frames together
        int right = 0;
        int layer = 0;
        bool shown = false;
        bool flipped = false;
        int cue = 0;
    };

    void move(Actor &actor) const;
    void obey(Actor &actor, const Film::Command &command);
    void draw(Actor &actor);

    Film _film;
    std::vector<Actor> _actors; // in the film's order
    std::vector<size_t> _order; // the furthest first
    std::optional<TextCrawl> _crawl;
    int _crawlLag = 0;
    int _frame = 0;
    FilmPicture _picture;
    Cut _cut;
    std::vector<SoundCommand> _sounds;
    std::optional<int> _cue;
};

} // namespace reluva::jedi
