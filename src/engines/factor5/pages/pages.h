// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/factor5/game_files.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Factor 5's data viewer, in reluva-viewer only: pages showing what the
// game's archives hold. Each page draws into an RGBA32 surface of the
// viewer's size, so reluva-tool can draw one without a window.

namespace reluva::factor5 {

/** The viewer's size, in pixels, and the area above its status line. */
///@{
constexpr int kViewerW = 800;
constexpr int kViewerH = 600;
constexpr int kViewerArea = kViewerH - 16;
///@}
constexpr Color kViewerBackground = {40, 40, 48};
constexpr int kViewerGap = 8;

/** What every page reads from. */
struct ViewerData {
    GameFiles files;
    /** Where sounds play; nullptr without sound, when pages play nothing. */
    audio::Mixer *mixer = nullptr;
};

/** One page of the viewer. */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, as the status line and reluva-tool give it. */
    virtual const char *name() const = 0;
    /** How many items it has; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Draws it into `screen`, an RGBA32 surface of the viewer's size. */
    virtual void draw(Surface &screen) = 0;
    /** A key pressed on the page. @return Whether it changed what's drawn. */
    virtual bool handleKey(uint32_t pressed) = 0;
    /** Its keys, for the window's title. */
    virtual const char *keys() const = 0;
    /** Moves on what plays. @return Whether it changed what's drawn. */
    virtual bool update() { return false; }
    /** The page is left: what it plays stops. */
    virtual void leave() {}
};

/** The pages, in the order Tab steps through them; `data` must outlive them. */
std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data);

/** Each file's pages. */
///@{
std::vector<std::unique_ptr<Page>> makePicturePages(const ViewerData &data);
std::vector<std::unique_ptr<Page>> makeModelPages(const ViewerData &data);
std::vector<std::unique_ptr<Page>> makeSoundPages(const ViewerData &data);
std::unique_ptr<Page> makeTextPage(const ViewerData &data);
std::unique_ptr<Page> makeMoviePage(const ViewerData &data);
///@}

/** The files of any of the kinds, in the archives' order. */
std::vector<GameFile> filesOf(const GameFiles &files, std::initializer_list<FileKind> kinds);

/** Fills a rectangle of an RGBA32 surface, clipped to it. */
void fillRect(Surface &s, int x, int y, int w, int h, Color c);

/** The status line along the bottom: its text over a dark band. */
void drawStatus(Surface &s, std::string_view line);
/** "3/20  name", as every page's status line begins. */
std::string placeText(size_t index, size_t count, std::string_view name);

/**
 * Steps `index` through `n` items by the usual keys: Left/Right one,
 * PageUp/PageDown ten, Home/End to the ends.
 * @return Whether the key was one of them.
 */
bool stepIndex(uint32_t pressed, size_t n, size_t &index);

} // namespace reluva::factor5
