// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/xwing/formats/fonts.h"
#include "engines/xwing/game_files.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// X-Wing Alliance's data viewer, in reluva-viewer only: pages showing what
// the game's files hold. Each page draws into an RGBA32 surface of the
// viewer's size, so reluva-tool can draw one without a window.

namespace reluva::xwing {

/** The viewer's size, in pixels. */
///@{
constexpr int kViewerW = 800;
constexpr int kViewerH = 600;
///@}
/** The game's front end's screen. */
///@{
constexpr int kScreenW = 640;
constexpr int kScreenH = 480;
///@}

/** What every page reads from. */
struct ViewerData {
    /** The install's files, and its CDs'. */
    std::vector<GameFile> files;
    /** The names of the craft, by their numbers in SHIPLIST.TXT. */
    std::map<int, std::string> craft;
    /** The front end's fonts, by size: 10, 12, 15 and 20. */
    std::map<int, Font> fonts;
    /** Where sounds play; nullptr without sound, when pages play nothing. */
    audio::Mixer *mixer = nullptr;

    /** Finds the files, and reads the names and fonts; an error if there are no files. */
    Error open(const std::filesystem::path &install, const std::map<std::string, std::string> &settings = {});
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
    /**
     * Moves on what plays (a sound, a movie) to `millis`, the viewer's
     * clock. @return Whether it changed what's drawn.
     */
    virtual bool update(uint64_t /*millis*/) { return false; }
    /** The page is left: what it plays stops. */
    virtual void leave() {}
};

/** A page of one kind of file, one shown at a time, read when it's first drawn. */
class FilePage : public Page {
public:
    size_t count() const override { return _files.size(); }
    /** Left, Right and the like step through the files; others go to handleOther(). */
    bool handleKey(uint32_t pressed) final;
    /** Draws the file, or why it can't be read, and the status line. */
    void draw(Surface &screen) final;

protected:
    /** Those of `data`'s files with one of the extensions. */
    FilePage(const ViewerData &data, std::initializer_list<std::string_view> extensions);

    /** Reads a file; what the last one left must go first. */
    virtual Error load(const GameFile &file) = 0;
    /** Draws the file read. @return What the status line says of it. */
    virtual std::string drawFile(Surface &screen) = 0;
    /** A key that doesn't step through the files, with a file read. */
    virtual bool handleOther(uint32_t pressed) = 0;
    /** Another file was stepped to. */
    virtual void changed() {}
    /** Reads the file if it hasn't been; false if it can't be. */
    bool ensureLoaded();

private:
    std::vector<GameFile> _files;
    size_t _index = 0;
    bool _loaded = false;
    std::string _error;
};

/** The pages, in the order Tab steps through them; `data` must outlive them. */
std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data);

/** Each kind's page. */
///@{
std::unique_ptr<Page> makeModelPage(const ViewerData &data);
std::unique_ptr<Page> makePicturePage(const ViewerData &data);
std::unique_ptr<Page> makeResourcePage(const ViewerData &data);
std::unique_ptr<Page> makeFontPage(const ViewerData &data);
std::unique_ptr<Page> makeTextPage(const ViewerData &data);
std::unique_ptr<Page> makeMissionPage(const ViewerData &data);
std::unique_ptr<Page> makeMusicPage(const ViewerData &data);
std::unique_ptr<Page> makeSoundPage(const ViewerData &data);
std::unique_ptr<Page> makeMoviePage(const ViewerData &data);
///@}

/** Fills a rectangle of an RGBA32 surface, clipped to it. */
void fillRect(Surface &s, int x, int y, int w, int h, Color c);

/** A checkered rectangle, for what's clear to show over. */
void fillChecks(Surface &s, int x, int y, int w, int h);

/**
 * Steps `index` through `n` items by the usual keys: Left/Right one,
 * PageUp/PageDown ten, Home/End to the ends.
 * @return Whether the key was one of them.
 */
bool stepIndex(uint32_t pressed, size_t n, size_t &index);

/** Draws `text` in one of the game's fonts. @return The x after it. */
int drawGameText(Surface &s, const Font &font, int x, int y, std::string_view text, Color colour);
/** How wide drawGameText draws `text`. */
int gameTextWidth(const Font &font, std::string_view text);

/** `text` in lines of up to `columns` characters, broken at spaces, and at `$`, the game's own line break. */
std::vector<std::string> wrapText(std::string_view text, size_t columns);

} // namespace reluva::xwing
