// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/ishell/formats/media_db.h"
#include "engines/ishell/game/clip.h"
#include "engines/ishell/game/panorama.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// The iShell engine's data viewer, in reluva-viewer. Each page draws into
// the viewer's RGBA32 screen, its keys on the bottom line.

namespace reluva::ishell {

/** The viewer's screen, in pixels: the game's own, and its heading and its keys above and below. */
///@{
constexpr int kViewerWidth = 640;
constexpr int kViewerHeight = 512;
constexpr int kHeadingHeight = 16;
///@}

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
    /** Draws it, at a time in milliseconds. */
    virtual void draw(Surface &screen, uint64_t now) = 0;
    /** The page is left: what plays stops. */
    virtual void leave() {}
};

/** The title's documents, as text. Up/Down, Space: scroll. */
class DocumentPage : public ViewerPage {
public:
    /** Those in the archive of the title's Content folder. */
    explicit DocumentPage(const std::filesystem::path &content);
    size_t count() const override { return _db.entries().size(); }
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen, uint64_t now) override;

private:
    MediaDb _db;
    size_t _current = 0;
    size_t _first = 0; // the line at the top
    std::vector<std::string> _lines;
};

/**
 * The scenes' nodes, each looked around in. A, D, W, S: turn;
 * +, -: zoom; H: the hot spots over the picture, on or off.
 */
class PlacePage : public ViewerPage {
public:
    /** Those of every scene in the title's Content folder. */
    explicit PlacePage(const std::filesystem::path &content);
    size_t count() const override { return _places.size(); }
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen, uint64_t now) override;

private:
    struct Place {
        std::filesystem::path scene;
        int node;
    };
    std::vector<Place> _places;
    size_t _current = 0;
    std::filesystem::path _open; // the scene _panorama is
    std::unique_ptr<Panorama> _panorama;
    bool _hotSpots = true;
    std::string _error;
};

/** The pictures, the films and the sounds. Space: play again. */
class MediaPage : public ViewerPage {
public:
    /** Without `mixer` (no audio device) it's silent. */
    MediaPage(const std::filesystem::path &content, audio::Mixer *mixer);
    size_t count() const override { return _files.size(); }
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen, uint64_t now) override;
    void leave() override;

private:
    std::filesystem::path _folder;
    std::vector<std::filesystem::path> _files;
    audio::Mixer *_mixer;
    size_t _current = 0;
    std::unique_ptr<Clip> _clip;
    Surface _picture;
    std::string _error;
    audio::SoundHandle _playing = audio::kNoSound;
    bool _begin = false; // at the next drawing, which has the time
    uint64_t _began = 0;
};

/** Puts a picture under the heading, made smaller if it doesn't fit. */
void drawPicture(Surface &screen, const Surface &picture);
/** The line at the top, and the one at the bottom. */
///@{
void drawHeading(Surface &screen, const std::string &text);
void drawKeys(Surface &screen, const std::string &text);
///@}

} // namespace reluva::ishell
