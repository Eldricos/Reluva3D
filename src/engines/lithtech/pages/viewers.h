// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// LithTech's data viewer, in reluva-viewer: what a game's archive holds.
// Tab moves between the pages, Esc leaves. On each, Left/Right step through
// its files (PageUp/PageDown by 10, Home/End) and I shows or hides the
// words.
//
// Holes (3D): a world, with its sky, lightmaps and models. Drag to look,
// W/A/S/D move, Space/C up and down, Shift faster, R back to the start.
// L turns the lightmaps off and on, T the textures; H shows what the game
// never does: invisible walls, and the places the ball is checked against.
//
// Models (3D): drag to turn, the wheel or +/- zooms, R resets, P stops and
// starts the animation, [ and ] step through them, T turns the skin off
// and on.
//
// Pictures: textures (.DTX) and pictures (.PCX, .PSD) over a checkerboard
// where they're see-through. S shows a texture's four sizes, A its colours
// without the see-through.
//
// Sprites: their textures one after another, at their own speed; P stops
// and starts them.
//
// Fonts: every letter, and a sentence.
//
// Courses: a course's settings, and its logo.

#include "common/system.h"
#include "common/types.h"
#include "engines/lithtech/formats/font.h"
#include "engines/lithtech/formats/model.h"
#include "engines/lithtech/formats/rez_archive.h"
#include "engines/lithtech/formats/texture.h"
#include "engines/lithtech/pages/hole_scene.h"
#include "graphics/gfx3d.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::lithtech {

/** The viewer's size, in pixels. */
///@{
constexpr int kViewerWidth = 800;
constexpr int kViewerHeight = 600;
///@}

/** What the pages share. */
struct ViewContext {
    System &sys;
    Surface &screen; // RGBA32, shown after each update but on a 3D page
    const RezArchive &files;
};

/** One page: a list of files, one of them shown. */
class Page {
public:
    /** Lists the archive's files whose names end in one of `extensions`, by name. */
    Page(ViewContext &context, std::string title, const std::vector<std::string_view> &extensions);
    virtual ~Page() = default;

    /** How many files it has to show; the viewer skips a page with none. */
    size_t count() const { return _names.size(); }
    /** Whether it's drawing in 3D, and so paced by the screen. */
    virtual bool drawing3D() const { return false; }
    /** The page is come to, and left. */
    ///@{
    virtual void enter() { show(); }
    virtual void leave() {}
    ///@}
    /** An event the viewer doesn't take itself. */
    virtual void handle(const Event &event);
    /** Draws what moves. */
    virtual void update(uint64_t /*now*/) {}

protected:
    /** Shows the file at index(). */
    virtual void show() = 0;
    /** A key that doesn't step through the files. */
    virtual void key(uint32_t /*pressed*/) {}

    /** The file being shown: its number, its name, and its contents. */
    ///@{
    size_t index() const { return _index; }
    const std::string &file() const { return _names[_index]; }
    Error load(std::vector<uint8_t> &out) const { return _context.files.read(file(), out); }
    ///@}
    /** Names the file in the window's title. */
    void setTitle();
    /** The screen made one colour, and a line of words on it. */
    ///@{
    void clear();
    void line(int row, const std::string &text, Color colour = {220, 220, 220});
    ///@}
    /** Whether the words are to be shown. */
    bool words() const { return _words; }

    ViewContext &_context;

private:
    std::string _title;
    std::vector<std::string> _names;
    size_t _index = 0;
    bool _words = true;
};

/** A page that draws in 3D, with words over it. */
class Page3D : public Page {
public:
    using Page::Page;
    bool drawing3D() const override { return _renderer != nullptr; }
    void enter() override;
    void leave() override;
    void handle(const Event &event) override;
    void update(uint64_t now) override;

protected:
    /** Frees what show() made; the renderer is still there. */
    virtual void unload();
    /** Draws a frame, begun and ended by the caller's caller. */
    virtual void drawFrame(uint64_t now, float seconds) = 0;
    /** The mouse dragged this far, in pixels, and the wheel turned. */
    ///@{
    virtual void dragged(int across, int down) = 0;
    virtual void wheel(int /*turned*/) {}
    ///@}

    /** A texture of the archive's, made once; 0 (white) if it can't be read, which is noted. */
    gfx::TextureId texture(const std::string &path);
    /** Fills the overlay with these lines of words. */
    void say(const std::vector<std::string> &lines);

    gfx::Renderer3D *_renderer = nullptr;
    std::vector<std::string> _missing; // textures that couldn't be read

private:
    std::map<std::string, gfx::TextureId> _textures;
    Surface _overlay;
    bool _dragging = false;
    int _lastX = 0;
    int _lastY = 0;
    uint64_t _last = 0;
};

/** Each page (the comment at the top says what it shows). */
///@{
std::unique_ptr<Page> makeHolePage(ViewContext &context);
std::unique_ptr<Page> makeModelPage(ViewContext &context);
std::unique_ptr<Page> makePicturePage(ViewContext &context);
std::unique_ptr<Page> makeSpritePage(ViewContext &context);
std::unique_ptr<Page> makeFontPage(ViewContext &context);
std::unique_ptr<Page> makeCoursePage(ViewContext &context);
///@}

/** Any picture of the archive's as RGBA: a texture's largest size, a PCX, a PSD. */
Error readPicture(const RezArchive &files, const std::string &path, image::Image &out);
/**
 * A picture in the middle of a box of the screen, made larger (up to 4
 * times) or smaller to fit it, over a checkerboard where it's see-through.
 */
void drawPicture(Surface &screen, const image::Image &picture, int x, int y, int w, int h, bool seeThrough = true);

} // namespace reluva::lithtech
