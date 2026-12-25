// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/jedi/game_files.h"
#include "graphics/palette.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The Jedi engine's data viewer, in reluva-viewer only: pages showing what
// Dark Forces' archives hold. Each page draws into an RGBA32 surface of the
// viewer's size, so reluva-tool can draw one without a window.

namespace reluva::jedi {

/** The viewer's size, in pixels. */
///@{
constexpr int kViewerW = 800;
constexpr int kViewerH = 600;
///@}

/** A file in one of the archives. */
struct FileRef {
    const IndexedArchive *archive = nullptr;
    std::string name;
};

/** What every page reads from: the install's archives, and its palettes. */
struct ViewerData {
    GameFiles files;
    /** The .lfd archives that can be read. */
    std::vector<std::unique_ptr<LfdArchive>> lfds;
    /** Every .pal, by name, sorted. */
    std::vector<std::pair<std::string, Palette>> palettes;
    /** Where sounds play; nullptr without sound, when pages play nothing. */
    audio::Mixer *mixer = nullptr;

    Error open(const std::filesystem::path &install);

    /** Every file of these kinds ("bm"), in the archives' order. */
    std::vector<FileRef> filesOf(std::initializer_list<std::string_view> kinds) const;
    /** The place in palettes of the one with the file's name, else the first level's, else 0. */
    size_t paletteFor(std::string_view name) const;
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
     * Moves on what plays to `millis`, the viewer's clock.
     * @return Whether it changed what's drawn.
     */
    virtual bool update(uint64_t /*millis*/) { return false; }
    /** The page is left: what it plays stops. */
    virtual void leave() {}
};

/**
 * A page of files, one shown at a time: Left/Right steps through them,
 * PageUp/PageDown by ten, Home/End to the ends; the line along the bottom
 * says what the file is, or why it can't be read.
 */
class FilePage : public Page {
public:
    FilePage(const ViewerData &data, std::vector<FileRef> files) : _data(data), _files(std::move(files)) {}

    size_t count() const override { return _files.size(); }
    void draw(Surface &screen) final;
    bool handleKey(uint32_t pressed) final;

protected:
    /** Reads the file now shown. */
    virtual Error load(const std::vector<uint8_t> &bytes) = 0;
    /** Draws what load read. */
    virtual void drawFile(Surface &screen) = 0;
    /** A key that doesn't pick a file. @return Whether it changed what's drawn. */
    virtual bool handleOther(uint32_t /*pressed*/) { return false; }
    /** What to add to the bottom line. */
    virtual std::string more() const { return {}; }

    const ViewerData &data() const { return _data; }
    /** The file shown; its archive and name. */
    const FileRef &file() const { return _files[_index]; }

private:
    void reload();

    const ViewerData &_data;
    std::vector<FileRef> _files;
    size_t _index = 0;
    bool _loaded = false;
    std::string _error;
    std::string _line;
};

/** The pages, in the order Tab steps through them; `data` must outlive them. */
std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data);

/** Each kind's page. */
///@{
std::unique_ptr<Page> makeLevelPage(const ViewerData &data);
std::unique_ptr<Page> makeViewPage(const ViewerData &data);
std::unique_ptr<Page> makePathPage(const ViewerData &data);
std::unique_ptr<Page> makeTexturePage(const ViewerData &data);
std::unique_ptr<Page> makeSpritePage(const ViewerData &data);
std::unique_ptr<Page> makeModelPage(const ViewerData &data);
std::unique_ptr<Page> makeScreenPage(const ViewerData &data);
std::unique_ptr<Page> makePalettePage(const ViewerData &data);
std::unique_ptr<Page> makeFontPage(const ViewerData &data);
std::unique_ptr<Page> makeSoundPage(const ViewerData &data);
std::unique_ptr<Page> makeFilmPage(const ViewerData &data);
std::unique_ptr<Page> makeMusicPage(const ViewerData &data);
std::unique_ptr<Page> makeTextPage(const ViewerData &data);
///@}

/** Fills a rectangle of an RGBA32 surface, clipped to it. */
void fillRect(Surface &s, int x, int y, int w, int h, Color c);

/** Draws a line one pixel wide, both ends included, clipped to the surface. */
void drawLine(Surface &s, double x0, double y0, double x1, double y1, Color c);

/** An entry of a palette. */
Color colorOf(const Palette &palette, int index);

/** Steps `index` one way or the other through `n`, from either end to the other. */
void step(size_t &index, size_t n, bool forward);

} // namespace reluva::jedi
