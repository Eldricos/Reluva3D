// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Game++ engine's data viewer: pages showing what Force Commander's
// archives hold, opened in reluva-viewer (viewer.cpp). Its use is described
// in docs/engines/gamepp/systems/data-viewer.md.

#include "audio/imuse.h"
#include "audio/mixer.h"
#include "audio/stream.h"
#include "common/events.h"
#include "common/system.h"
#include "engines/gamepp/formats/maps.h"
#include "engines/gamepp/formats/model.h"
#include "engines/gamepp/formats/script_listing.h"
#include "engines/gamepp/formats/text.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/pages/picture.h"
#include "image/image.h"
#include "video/sanm.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** The viewer's screen, in pixels. */
///@{
constexpr int kScreenW = 960;
constexpr int kScreenH = 720;
///@}

/** What every page shares; the viewer owns all of it for as long as they live. */
struct ViewerContext {
    System &sys;
    Surface &screen;
    std::string title; ///< The game's, for the window.
    std::filesystem::path gameFolder;
    const GameFiles &files;
    audio::Mixer *mixer; ///< nullptr without an audio device.
};

/**
 * One of the viewer's pages, shown one at a time: a list of files, one of
 * them open. Left and Right step through it, PageUp and PageDown by ten,
 * Home and End go to its ends, and letters typed after / find a name.
 */
class Page {
public:
    /**
     * @param ctx Outlives the page.
     * @param what The page's name, for the window.
     * @param names What it lists, by path.
     */
    Page(ViewerContext &ctx, std::string what, std::vector<std::string> names);
    virtual ~Page() = default;

    bool empty() const { return _names.empty(); }
    void activate();
    virtual void deactivate() {}
    /** An event for the page (not Tab or Esc, which the viewer takes). */
    void handleEvent(const Event &ev);
    /** Draws a frame and shows it; `nowMs` is the system's clock. */
    void update(uint64_t nowMs);
    /** Whether it's taking a name typed, so Esc is its own. */
    bool typing() const { return _typing; }

protected:
    /** Opens the file selected; what's wrong with it, or "", goes in error(). */
    virtual Error open(const std::string &name) = 0;
    virtual void draw(uint64_t nowMs) = 0;
    /** A key the list doesn't take, or the mouse. */
    virtual void handle(const Event &) {}
    /** What its own keys do, for the bottom line. */
    virtual std::string help() const { return ""; }

    const std::string &selected() const { return _names[_index]; }
    const std::string &error() const { return _error; }
    /** A file of the main archive. */
    Error read(const std::string &name, std::vector<uint8_t> &data) const;
    void text(int x, int y, const std::string &s, Color c = {225, 225, 225}, int scale = 1);
    /** A list of lines below the page's title, scrolled by Up, Down and the wheel. */
    void drawLines(const std::vector<std::string> &lines);
    void scrollTo(size_t line) { _scroll = line; }

    ViewerContext &_ctx;

private:
    void select(size_t index);
    void find(const Event &ev);

    std::string _what;
    std::vector<std::string> _names;
    size_t _index = 0;
    std::string _error;
    size_t _scroll = 0;
    bool _opened = false;
    bool _typing = false;
    std::string _typed;
};

/** Both archives' files by kind, and how much they take. */
class FilesPage : public Page {
public:
    explicit FilesPage(ViewerContext &ctx);

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override { drawLines(_lines), static_cast<void>(nowMs); }

    std::vector<std::string> _lines;
};

/** A view turned by dragging and brought nearer with the wheel. */
class OrbitView {
public:
    void reset(const Extent &extent, float yaw, float pitch);
    /** Turns about another point, from as far as before. */
    void moveTo(const soft3d::Vec &centre) { _extent.centre = centre; }
    void handle(const Event &ev);
    soft3d::OrbitCamera camera() const;

private:
    Extent _extent;
    float _yaw = 0;
    float _pitch = 0;
    float _distance = 1;
    bool _dragging = false;
    int _lastX = 0;
    int _lastY = 0;
};

/**
 * Every model, with the animations that move as many joints as it has: C
 * and V pick one, Space stops it, B draws the joints.
 */
class ModelPage : public Page {
public:
    explicit ModelPage(ViewerContext &ctx);

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override;
    void handle(const Event &ev) override;
    std::string help() const override;
    void pick(int step);
    void drawJoints(const soft3d::OrbitCamera &camera, std::span<const JointPose> pose);

    TextureStore _textures;
    std::vector<std::pair<std::string, size_t>> _animations; // each with how many joints it moves
    Model _model;
    Animation _animation;
    std::vector<size_t> _fitting; // of _animations, those of as many joints
    size_t _picked = 0;           // 0 for none, else of _fitting, from 1
    OrbitView _view;
    bool _joints = false;
    bool _stopped = false;
    size_t _frame = 0;
    uint64_t _frameMs = 0;
};

/**
 * Every landscape: its height map in the colours of one of its other maps,
 * which M changes. W, A, S and D move the cell whose view is shown.
 */
class LandscapePage : public Page {
public:
    explicit LandscapePage(ViewerContext &ctx);

private:
    enum class Shown { kHeight, kGrade, kRegions, kVisible };
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override;
    void handle(const Event &ev) override;
    std::string help() const override { return "M: colours   W/A/S/D: the cell looked from   drag, wheel: turn, zoom"; }
    void colour();

    HeightMap _heights;
    GradeMap _grades;
    PassabilityMap _regions;
    VisibleMap _visible;
    std::vector<std::string> _notes; // on the maps beside it
    Shown _shown = Shown::kHeight;
    std::vector<Color> _colours;
    std::array<int, 2> _cell{};
    OrbitView _view;
};

/** Every picture, over a checked ground. */
class TexturePage : public Page {
public:
    explicit TexturePage(ViewerContext &ctx);

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override;

    image::Image _picture;
};

/** The fonts: every character, from their pictures. */
class FontPage : public Page {
public:
    explicit FontPage(ViewerContext &ctx);

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override;

    GameFont _font;
    std::vector<image::Image> _pictures;
};

/** The texts of the .gtx files. */
class TextPage : public Page {
public:
    explicit TextPage(ViewerContext &ctx);

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override { drawLines(_lines), static_cast<void>(nowMs); }

    std::vector<std::string> _lines;
};

/** The sound effects and the speech: Space plays and stops. */
class SoundPage : public Page {
public:
    explicit SoundPage(ViewerContext &ctx);
    void deactivate() override;

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override;
    void handle(const Event &ev) override;
    std::string help() const override { return "Space: play, stop"; }

    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _playing = audio::kNoSound;
};

/** The cut scenes: Space plays and stops, and . steps a frame. */
class MoviePage : public Page {
public:
    explicit MoviePage(ViewerContext &ctx) : Page(ctx, "Movies", ctx.files.movies()) {}
    void deactivate() override;

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override;
    void handle(const Event &ev) override;
    std::string help() const override { return "Space: play, stop   .: next frame"; }
    void nextFrame();
    void play();

    sanm::Decoder _movie;
    std::string _damaged;        // what was wrong with the frame shown
    std::vector<int16_t> _sound; // from the movie's start to as far as it's decoded
    size_t _queued = 0;          // of it, to _stream
    std::shared_ptr<audio::QueuingStream> _stream;
    audio::SoundHandle _playing = audio::kNoSound;
    bool _started = false;
    uint64_t _startMs = 0; // when frame _startFrame was shown, while it plays
    int _startFrame = 0;
    uint64_t _nowMs = 0;
};

/**
 * The music: Space plays and stops, E ends its loop, going on to what's
 * after it, and K skips ten seconds. Its map is shown: its parts, and the
 * jumps between them.
 */
class MusicPage : public Page {
public:
    explicit MusicPage(ViewerContext &ctx) : Page(ctx, "Music", ctx.files.music()) {}
    void deactivate() override;

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override;
    void handle(const Event &ev) override;
    std::string help() const override { return "Space: play, stop   E: end the loop   K: skip 10 seconds"; }

    std::shared_ptr<audio::ImuseMusic> _music;
    std::shared_ptr<audio::ImuseStream> _stream;
    audio::SoundHandle _playing = audio::kNoSound;
};

/** Every object's script, as text. N asks the game's program for its commands' names. */
class ScriptPage : public Page {
public:
    explicit ScriptPage(ViewerContext &ctx);

private:
    Error open(const std::string &name) override;
    void draw(uint64_t nowMs) override { drawLines(_lines), static_cast<void>(nowMs); }
    void handle(const Event &ev) override;
    std::string help() const override;

    ScriptWords _words;
    std::string _names; // why the commands have no names
    std::vector<std::string> _lines;
};

} // namespace reluva::gamepp
