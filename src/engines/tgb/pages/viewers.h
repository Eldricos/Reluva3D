// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/crypto.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/tgb/formats/font.h"
#include "engines/tgb/formats/room.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The Torque Game Builder engine's data viewer, in reluva-viewer. Each page
// draws into the viewer's RGBA32 screen, its keys on the bottom line.

namespace reluva::tgb {

/** The viewer's screen, in pixels: room for a game screen, with a heading above and the keys below. */
///@{
constexpr int kViewerWidth = 1024;
constexpr int kHeadingHeight = 16;
constexpr int kViewerHeight = 768 + 2 * kHeadingHeight;
///@}

/** A game's folder, and the key its pictures need, when its program has it. */
struct GameData {
    std::filesystem::path folder;
    std::optional<crypto::Key> key;

    /** Its files with one of these extensions (lower case, with the dot), as paths in the folder, in order. */
    std::vector<std::string> files(const std::vector<std::string> &extensions) const;
    /** A picture as a script names it: from the game's folder, without the extension. */
    Error picture(const std::string &name, image::Image &out) const;
};

/** Writes the page's heading, on the top line. */
void drawHeading(Surface &screen, const std::string &text);
/** Writes the page's keys, on the bottom line. */
void drawKeys(Surface &screen, const std::string &text);
/** Fills a rectangle, clipped to the screen. */
void fillRect(Surface &screen, int x, int y, int width, int height, Color color);
/** Draws a line, clipped to the screen. */
void drawLine(Surface &screen, float x0, float y0, float x1, float y1, Color color);

/** One page of the viewer: a list of things, one shown at a time (Left/Right, PageUp/PageDown, Home/End). */
class ViewerPage {
public:
    virtual ~ViewerPage() = default;

    /** How many things it has; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Shows one. */
    virtual void select(size_t index) = 0;
    /** A key of its own. */
    virtual void handleKey(uint32_t key) = 0;
    /** Draws it. */
    virtual void draw(Surface &screen) = 0;
    /** The page is left: what plays stops. */
    virtual void leave() {}
};

/** The rooms, as their scripts lay them out. D: the darkness; O: the outlines of what can be clicked. */
class RoomPage : public ViewerPage {
public:
    /** Those of `game`, which outlives the page. */
    explicit RoomPage(const GameData &game);
    size_t count() const override { return _names.size(); }
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen) override;

private:
    void render();

    const GameData &_game;
    std::vector<std::string> _names;
    size_t _current = 0;
    Room _room;
    Surface _picture;
    bool _dark = false;
    bool _outlines = false;
    size_t _missing = 0; // sprites whose picture can't be read
    std::string _error;
};

/** The pictures. */
class PicturePage : public ViewerPage {
public:
    /** Those of `game`, which outlives the page. */
    explicit PicturePage(const GameData &game);
    size_t count() const override { return _files.size(); }
    void select(size_t index) override;
    void handleKey(uint32_t /*key*/) override {}
    void draw(Surface &screen) override;

private:
    const GameData &_game;
    std::vector<std::string> _files;
    size_t _current = 0;
    image::Image _picture;
    std::string _error;
};

/** The fonts: every letter each has. */
class FontPage : public ViewerPage {
public:
    /** Those of `game`, which outlives the page. */
    explicit FontPage(const GameData &game);
    size_t count() const override { return _files.size(); }
    void select(size_t index) override;
    void handleKey(uint32_t /*key*/) override {}
    void draw(Surface &screen) override;

private:
    const GameData &_game;
    std::vector<std::string> _files;
    size_t _current = 0;
    Font _font;
    std::string _error;
};

/** The sounds, each with its shape. Space: play it, or stop it. */
class SoundPage : public ViewerPage {
public:
    /** Those of `game`, which outlives the page. Without `mixer` (no audio device) it's silent. */
    SoundPage(const GameData &game, audio::Mixer *mixer);
    size_t count() const override { return _files.size(); }
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen) override;
    void leave() override;

private:
    const GameData &_game;
    std::vector<std::string> _files;
    audio::Mixer *_mixer;
    size_t _current = 0;
    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _playing = audio::kNoSound;
    std::string _error;
};

/** The scripts' code and the particle effects, as text. Up/Down, Space: scroll. */
class ScriptPage : public ViewerPage {
public:
    /** Those of `game`, which outlives the page. */
    explicit ScriptPage(const GameData &game);
    size_t count() const override { return _files.size(); }
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen) override;

private:
    const GameData &_game;
    std::vector<std::string> _files;
    size_t _current = 0;
    size_t _first = 0; // the line at the top
    std::vector<std::string> _lines;
};

} // namespace reluva::tgb
