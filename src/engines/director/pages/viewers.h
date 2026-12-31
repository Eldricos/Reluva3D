// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/director/formats/movie.h"
#include "engines/director/formats/script.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The Director engine's data viewer, in reluva-viewer. Each page draws into
// the viewer's RGBA32 screen, its keys on the bottom line.

namespace reluva::director {

/** The viewer's screen, in pixels: a stage, with a heading above and the keys below. */
///@{
constexpr int kViewerWidth = 640;
constexpr int kViewerHeight = 512;
constexpr int kHeadingHeight = 16;
///@}

/** One page of the viewer: files, and in each a list of things, one shown at a time. */
class ViewerPage {
public:
    virtual ~ViewerPage() = default;

    /** How many files it has; the viewer skips a page with none. */
    virtual size_t files() const = 0;
    /** Goes to a file, and says how many things are in it. */
    virtual size_t open(size_t file) = 0;
    /** Shows one of them. */
    virtual void select(size_t index) = 0;
    /** A key of its own. */
    virtual void handleKey(uint32_t key) = 0;
    /** Draws it, at a time in milliseconds. */
    virtual void draw(Surface &screen, uint64_t now) = 0;
    /** The page is left: what plays stops. */
    virtual void leave() {}
};

/** Lines of text, scrolled: Up/Down, a page at a time with Space. */
class TextLines {
public:
    void set(const std::vector<std::string> &lines);
    void handleKey(uint32_t key);
    /** Draws those that fit under the heading; each is in Windows' characters. */
    void draw(Surface &screen) const;

private:
    std::vector<std::string> _lines;
    size_t _first = 0; // the line at the top
};

/** The members of each file: pictures, film loops and sounds played, fields. Space: play again. */
class CastPage : public ViewerPage {
public:
    /** Those of `files`. Without `mixer` (no audio device) it's silent. */
    CastPage(std::vector<std::filesystem::path> files, audio::Mixer *mixer);
    size_t files() const override { return _files.size(); }
    size_t open(size_t file) override;
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen, uint64_t now) override;
    void leave() override;

private:
    void clear();
    Error show(const Member &member);

    std::vector<std::filesystem::path> _files;
    audio::Mixer *_mixer;
    Cast _cast;
    size_t _file = 0;
    std::string _heading;
    Surface _picture;
    Score _loop; // without frames unless the member is a film loop
    std::shared_ptr<audio::Sound> _sound;
    TextLines _text;
    audio::SoundHandle _playing = audio::kNoSound;
    bool _begin = false; // at the next drawing, which has the time
    uint64_t _began = 0;
};

/**
 * The frames of each movie's score, roughly drawn (sketchFrame), or as a
 * list of what is in each channel. Space: the one or the other.
 */
class ScorePage : public ViewerPage {
public:
    explicit ScorePage(std::vector<std::filesystem::path> movies) : _files(std::move(movies)) {}
    size_t files() const override { return _files.size(); }
    size_t open(size_t file) override;
    void select(size_t index) override;
    void handleKey(uint32_t key) override;
    void draw(Surface &screen, uint64_t now) override;

private:
    std::vector<std::filesystem::path> _files;
    Movie _movie;
    size_t _file = 0;
    std::string _heading;
    Surface _picture;
    TextLines _channels;
    bool _listed = false;
};

/** The scripts of each file, as their instructions. */
class ScriptPage : public ViewerPage {
public:
    /** Those of the files that have scripts. */
    explicit ScriptPage(const std::vector<std::filesystem::path> &files);
    size_t files() const override { return _files.size(); }
    size_t open(size_t file) override;
    void select(size_t index) override;
    void handleKey(uint32_t key) override { _lines.handleKey(key); }
    void draw(Surface &screen, uint64_t now) override;

private:
    std::vector<std::filesystem::path> _files;
    Cast _cast;
    ScriptList _scripts;
    size_t _file = 0;
    std::string _heading;
    TextLines _lines;
};

/** Where a frame's members are looked for. */
using FindMember = std::function<Movie::Found(MemberRef)>;

/**
 * A frame drawn well enough to tell what it is, and not as the original
 * does it: a sprite's picture stretched to its size, without white in the
 * inks that clear the background. What isn't a bitmap, or isn't there, is
 * an outline, red in the second case.
 */
void sketchFrame(const Frame &frame, const FindMember &find, Surface &out);

/** Puts a picture under the heading, made smaller if it doesn't fit. */
void drawPicture(Surface &screen, const Surface &picture);
/** The line at the top, and the one at the bottom. */
///@{
void drawHeading(Surface &screen, const std::string &text);
void drawKeys(Surface &screen, const std::string &text);
///@}

} // namespace reluva::director
