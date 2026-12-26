// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/terraglyph/formats/art.h"
#include "engines/terraglyph/formats/objects.h"
#include "engines/terraglyph/formats/sounds.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

// The pages of Phantom of the Knight's data viewer (viewer.cpp): each
// draws into a 640 by 506 RGBA32 screen, the game's 640 by 480 with two
// lines of information under it.

namespace reluva::terraglyph {

constexpr int kPageW = 640;
constexpr int kPageH = 506;
constexpr int kPictureH = 480; // what's above the information lines

/**
 * The game's files the pages show, from an import's `cd/Scooby` folder
 * or the folder itself: the art file, the sound files, `object.ini` and
 * the language file. Objects are read as they're first asked for.
 */
class GameData {
public:
    /** Opens what's there; fails only if the art file can't be read. */
    Error open(const std::filesystem::path &dir);

    const ArtFile &art() const { return _art; }
    const ObjectIni &objects() const { return _objects; }
    const std::map<int, std::string> &messages() const { return _messages; }

    struct Sounds {
        std::string name; // the file's
        SoundFile file;
    };
    const std::vector<Sounds> &sounds() const { return _sounds; }

    /** An object's block, read the first time; null if it can't be. */
    const ArtObject *object(size_t index, Error *why = nullptr);

    /** An animation by its name: its object's number and its own. */
    bool findAnimation(const std::string &name, uint32_t &object, uint32_t &number) const;

    /**
     * Draws an object's animation's step with the object's point at
     * (x, y), what's see-through left out. Returns whether there was a
     * picture to draw.
     */
    bool drawStep(Surface &s, uint32_t object, uint32_t animation, size_t step, int x, int y);

private:
    ArtFile _art;
    ObjectIni _objects;
    std::map<int, std::string> _messages;
    std::vector<Sounds> _sounds;
    std::map<size_t, ArtObject> _read;
};

/** Drawing the pages share (pages.cpp). */
///@{
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
void drawCheckerboard(Surface &s, int h);
/** The information lines under the picture. */
void drawInfo(Surface &s, const std::string &line1, const std::string &line2 = {});
/** Rows of text over the picture's place, scrolled to show row `current`, which is marked. */
void drawList(Surface &s, const std::vector<std::string> &rows, int current);
///@}

/**
 * One page of the viewer. Its keys are the viewer's but for Tab and Esc,
 * and its time the viewer's clock, so `reluva-tool terraglyph page` can
 * draw one after given keys and times as the viewer would.
 */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, which the tool takes in any case: "Rooms", "Objects"... */
    virtual const char *name() const = 0;
    /** How many things it shows; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    virtual void activate(uint64_t nowMs) = 0;
    /** Stops its sound when another page is shown. */
    virtual void deactivate() {}
    virtual void handleKey(uint32_t key, uint64_t nowMs) = 0;
    /** Plays on to `nowMs`, drawing the page again if it changes. */
    virtual void update(uint64_t nowMs) { (void)nowMs; }
    /** What the window's title says. */
    virtual std::string title() const = 0;
};

/** How often the pages show an animation's next step: Reluva's own, as the art file gives no times. */
constexpr uint64_t kStepMs = 100;

std::unique_ptr<Page> makeRoomPage(Surface &screen, GameData &data);
std::unique_ptr<Page> makeObjectPage(Surface &screen, GameData &data);
/** `mixer` plays into the System's output; null for no sound. */
std::unique_ptr<Page> makeSoundPage(Surface &screen, GameData &data, audio::Mixer *mixer);
std::unique_ptr<Page> makeTextPage(Surface &screen, GameData &data);

/** The pages, in the order Tab goes through them: rooms, objects, sounds, and object.ini with the messages. */
std::vector<std::unique_ptr<Page>> makePages(Surface &screen, GameData &data, audio::Mixer *mixer);

} // namespace reluva::terraglyph
