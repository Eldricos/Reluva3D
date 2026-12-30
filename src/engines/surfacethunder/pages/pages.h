// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/surfacethunder/formats/mgf.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Battleship: Surface Thunder's data viewer, in reluva-viewer only: pages
// showing what the game's MGF archives hold. Each page draws into an RGBA32
// surface of the viewer's size, so reluva-tool can draw one without a window.

namespace reluva::surfacethunder {

/** The viewer's size, in pixels: room for the game's 640x480 pictures and a status line. */
///@{
constexpr int kViewerW = 800;
constexpr int kViewerH = 600;
///@}

/** A file in one of the archives. */
struct FileRef {
    const MgfArchive *archive = nullptr;
    const MgfEntry *entry = nullptr;

    /** Its archive's file name and its own, for the status line. */
    std::string describe() const;
    /** Its bytes. */
    Error read(std::vector<uint8_t> &out) const;
};

/** What every page reads from: the install's archives. */
struct ViewerData {
    /** Every MGF archive in the install and its Resource folder, by name. */
    std::vector<std::unique_ptr<MgfArchive>> archives;
    /** Where sounds play; nullptr without sound, when pages play nothing. */
    audio::Mixer *mixer = nullptr;

    /** Opens the archives; fails if there are none. */
    Error open(const std::filesystem::path &install);
    /** Every file whose name ends with one of `exts` (".mgtext"), ignoring case, in the archives' order. */
    std::vector<FileRef> filesEnding(std::initializer_list<std::string_view> exts) const;
};

/** One page of the viewer. */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, as the window's title and reluva-tool give it. */
    virtual const char *name() const = 0;
    /** How many items it has; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Draws it into `screen`, an RGBA32 surface of the viewer's size. */
    virtual void draw(Surface &screen) = 0;
    /** A key pressed on the page. @return Whether it changed what's drawn. */
    virtual bool handleKey(uint32_t pressed) = 0;
    /** Its keys, for the window's title. */
    virtual const char *keys() const = 0;
    /** Moves on what plays to `millis`, the viewer's clock. @return Whether it changed what's drawn. */
    virtual bool update(uint64_t /*millis*/) { return false; }
    /** The page is left: what it plays stops. */
    virtual void leave() {}
};

/** The pages, in the order Tab steps through them; `data` must outlive them. */
std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data);

/** Each kind's page. */
///@{
std::unique_ptr<Page> makePicturePage(const ViewerData &data);
std::unique_ptr<Page> makeSpritePage(const ViewerData &data);
std::unique_ptr<Page> makeFontPage(const ViewerData &data);
std::unique_ptr<Page> makeTextPage(const ViewerData &data);
std::unique_ptr<Page> makeSoundPage(const ViewerData &data);
std::unique_ptr<Page> makeMusicPage(const ViewerData &data);
std::unique_ptr<Page> makeMoviePage(const ViewerData &data);
std::unique_ptr<Page> makeModelPage(const ViewerData &data);
std::unique_ptr<Page> makeMapPage(const ViewerData &data);
std::unique_ptr<Page> makeScriptPage(const ViewerData &data);
///@}

/** Fills a rectangle of an RGBA32 surface, clipped to it. */
void fillRect(Surface &s, int x, int y, int w, int h, Color c);

/** The status line along the bottom: its text over a dark band. */
void drawStatus(Surface &s, std::string_view line);

/**
 * Steps `index` through `n` items by the usual keys: Left/Right one,
 * PageUp/PageDown ten, Home/End to the ends.
 * @return Whether the key was one of them.
 */
bool stepIndex(uint32_t pressed, size_t n, size_t &index);

/** "3/27  Data.mgf: FE_Main.fem": an item's place and where it's from. */
std::string itemLine(size_t index, size_t count, const FileRef &file);

} // namespace reluva::surfacethunder
