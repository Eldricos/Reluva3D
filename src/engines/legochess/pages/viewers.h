// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi.h"
#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/legochess/formats/animation.h"
#include "engines/legochess/formats/chess.h"
#include "engines/legochess/formats/game_data.h"
#include "engines/legochess/formats/scene.h"
#include "engines/legochess/pages/scene.h"
#include "graphics/gfx3d.h"
#include "image/image.h"
#include "video/avi.h"
#include "video/frame_decoder.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

// LEGO Chess's data viewer. Its pages draw into a 1024x768 RGBA32 screen,
// larger than the game's 640x480 so a picture fits beside the list, or
// into 3D frames of that size. Tab goes to the next page.

namespace reluva::legochess {

/** The viewer's screen, in pixels. */
///@{
constexpr int kViewerW = 1024;
constexpr int kViewerH = 768;
///@}

/** What the pages have in common to draw with. */
namespace page {
constexpr int kListW = 330;
constexpr int kRowH = 12;
constexpr Color kBackground = {40, 40, 48};
constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 150, 160};
constexpr Color kSelected = {70, 90, 140};
constexpr Color kError = {255, 120, 120};

/** A rectangle in one colour, cut to the surface. */
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
/** Where the arrows, Page Up and Down, Home and End go in a list of `count`; elsewhere, `current`. */
size_t step(size_t current, size_t count, uint32_t key);
/** Rows of a list down the screen's left, the selected one in view. */
void drawList(Surface &s, const std::vector<std::string> &rows, size_t current);
/** The keys, along the screen's bottom. */
void drawKeys(Surface &s, const std::string &keys);
} // namespace page

/** A page of the viewer: what it shows, and the keys and mouse on it. */
class ViewerPage {
public:
    virtual ~ViewerPage() = default;
    /** How many things it shows; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Draws the page as it's shown; a 2D page's screen is set up for it, a 3D page sets up its own. */
    virtual void activate() = 0;
    /** Called as another page is shown: stops what's playing, and lets go of what the renderer holds. */
    virtual void deactivate() = 0;
    /** A key pressed or the mouse used on the page. */
    virtual void handleEvent(const Event &ev) = 0;
    /** Called every frame; `nowMs` is the system's clock. */
    virtual void update(uint64_t nowMs) = 0;
    /** Whether it draws its own 3D frames rather than the screen's surface. */
    virtual bool uses3D() const { return false; }
};

/**
 * The game's pictures, sounds, music and films, loose or in the archives:
 * a picture drawn, the rest played.
 *   Up/Down: previous/next   PageUp/PageDown: jump 20   Home/End: first/last
 *   Left/Right: previous/next folder   Space: play or stop
 */
class MediaPage : public ViewerPage {
public:
    /** `data` must outlive it; `mixer` may be null (no audio device): sounds aren't played. */
    MediaPage(Surface &screen, const GameData &data, audio::Mixer *mixer);
    size_t count() const override { return _names.size(); }
    void activate() override;
    void deactivate() override { stop(); }
    void handleEvent(const Event &ev) override;
    /** Moves a film on. */
    void update(uint64_t nowMs) override;

private:
    void show(size_t index);
    void play();
    void stop();
    void redraw();

    Surface &_screen;
    const GameData &_data;
    audio::Mixer *_mixer;
    std::vector<std::string> _names;
    size_t _current = 0;
    std::string _error;
    std::string _info;
    image::Image _picture;
    std::shared_ptr<audio::Sound> _sound; // a sound, or a film's
    std::shared_ptr<const audio::MidiSequence> _tune;
    std::unique_ptr<avi::Decoder> _film;
    std::unique_ptr<video::FrameDecoder> _frames;
    audio::SoundHandle _playing = audio::kNoSound;
    bool _filmPlays = false;
    int _filmFrame = 0;
    uint64_t _filmStart = 0; // 0: from the next update()
};

/**
 * The models, each with its animation and its faces' changes, or one of
 * several.
 *   Up/Down: previous/next   PageUp/PageDown: jump 20   Home/End: first/last
 *   A: its next animation   Space: hold or go on   ,/.: a frame back or on
 *   Drag, wheel or +/-: turn, nearer or farther   I: hide the text
 */
class ModelPage : public ViewerPage {
public:
    /** `data` must outlive it. */
    ModelPage(System &sys, Surface &screen, const GameData &data);
    ~ModelPage() override { ModelPage::deactivate(); }
    size_t count() const override { return _models.size(); }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;
    bool uses3D() const override { return true; }

private:
    void show(size_t index);
    void animate(size_t animation);
    void showFrame(size_t frame);

    System &_sys;
    Surface &_screen;
    const GameData &_data;
    std::vector<std::string> _models;                                // paths without endings
    std::map<std::string, std::vector<std::string>> _animationPaths; // by model
    size_t _current = 0;
    size_t _currentAnimation = 0;
    std::string _error;
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<Scene> _scene;
    Orbit _orbit;
    Surface _overlay;
    Animation _animation;
    SurfaceChanges _changes;
    size_t _frame = 0;
    bool _held = false;
    bool _showInfo = true;
    double _nextFrameMs = 0;
};

/**
 * The captures, played through the game's camera with their sounds.
 *   Up/Down: previous/next   Space: hold or go on   ,/.: a frame back or on
 *   C: the game's camera, or one of your own   R: from the start   I: hide the text
 */
class CapturePage : public ViewerPage {
public:
    /** `data` must outlive it; `mixer` may be null (no audio device): sounds aren't played. */
    CapturePage(System &sys, Surface &screen, const GameData &data, audio::Mixer *mixer);
    ~CapturePage() override { CapturePage::deactivate(); }
    size_t count() const override { return _folders.size(); }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;
    bool uses3D() const override { return true; }

private:
    struct Actor {
        size_t model = 0; // in _scene
        Animation animation;
        SurfaceChanges changes;
    };
    void show(size_t index);
    void showFrame(size_t frame);
    void playCue(size_t frame);

    System &_sys;
    Surface &_screen;
    const GameData &_data;
    audio::Mixer *_mixer;
    std::vector<std::string> _folders;
    size_t _current = 0;
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<Scene> _scene;
    std::vector<std::string> _faults;
    std::vector<Actor> _actors;
    CameraPath _camera;
    SoundCues _cues;
    SoundNames _names;
    std::map<uint8_t, audio::SoundHandle> _playing; // by the sound's number
    Orbit _orbit;
    Surface _overlay;
    size_t _frame = 0;
    bool _held = false;
    bool _ownCamera = false;
    bool _showInfo = true;
    double _nextFrameMs = 0;
};

/**
 * The tutorial's puzzles: the board, and what clicking each square does
 * for one of its pieces.
 *   Up/Down: previous/next   PageUp/PageDown: jump 20   Home/End: first/last
 *   Left/Right: the piece moved
 */
class PuzzlePage : public ViewerPage {
public:
    /** Reads every .cdf of `data`, which must outlive it. */
    PuzzlePage(Surface &screen, const GameData &data);
    size_t count() const override { return _puzzles.size(); }
    void activate() override { redraw(); }
    void deactivate() override {}
    void handleEvent(const Event &ev) override;
    void update(uint64_t) override {}

private:
    void redraw();

    Surface &_screen;
    std::vector<Puzzle> _puzzles; // those used
    std::vector<std::string> _labels;
    size_t _current = 0;
    size_t _answers = 0;
};

/**
 * The opening book: the moves it has from a position, and the board there.
 *   Up/Down: previous/next move   Right: make it   Left: take the last one back
 */
class BookPage : public ViewerPage {
public:
    /** Reads RCBOOK.BOK from `data`. */
    BookPage(Surface &screen, const GameData &data);
    size_t count() const override { return _book.moves.size(); }
    void activate() override { redraw(); }
    void deactivate() override {}
    void handleEvent(const Event &ev) override;
    void update(uint64_t) override {}

private:
    void redraw();
    // The moves to choose from after those made.
    std::vector<uint16_t> choices() const;

    Surface &_screen;
    OpeningBook _book;
    std::vector<uint16_t> _made;
    size_t _current = 0;
};

} // namespace reluva::legochess
