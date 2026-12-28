// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Star Trek: Legacy's data viewer, in reluva-viewer only: pages showing
// what the install's files hold, as Reluva's readers read them. Each page
// draws into an RGBA32 surface of the viewer's size, so reluva-tool can
// draw one without a window. See docs/engines/stlegacy/systems/viewer.md.

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/stlegacy/formats/database.h"
#include "engines/stlegacy/formats/sprite_table.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/render/effects.h"
#include "graphics/gfx3d.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

/** The viewer's size, in pixels. */
///@{
constexpr int kViewerW = 1024;
constexpr int kViewerH = 768;
///@}

/** The height of the status line along the bottom. */
constexpr int kStatusH = 14;

/** A sprite table, read, by its path under the install. */
struct ViewerTable {
    std::string path;
    SpriteTable table;
    /** Why it couldn't be read; empty when it was. */
    std::string error;
};

/** What every page reads from. */
struct ViewerData {
    GameFiles files;
    /** Every `.spr` in the install, in the order the install lists them. */
    std::vector<ViewerTable> tables;
    /** Db/dbsound.csv and Db/dbmusic.csv, found as the program finds them; empty without them. */
    ///@{
    DbTable soundTable;
    DbTable musicTable;
    ///@}
    /** Where sounds play; nullptr without sound, when pages play nothing. */
    audio::Mixer *mixer = nullptr;

    /** Lists the install and reads db.pak (GameFiles::open), the sprite tables and the sound tables. */
    Error open(const std::filesystem::path &install);

    /**
     * Every file whose name ends with `ext` (".dds"), in any case, in the
     * install's order; with `folder`, only those under it ("sounds/").
     */
    std::vector<std::string> filesEnding(std::string_view ext, std::string_view folder = {}) const;
};

/** What a frame drew: for the frame times measured (stlegacy bench). */
struct GpuStats {
    size_t draws = 0;       // draw calls, the post-process chain's among them
    size_t passes = 0;      // of the face groups' effects, the glow pass's among them
    size_t shadowDraws = 0; // into the shadow maps
    int shadowSize = 0;     // the largest shadow map's side; 0: none drawn
    size_t shadowMaps = 0;  // drawn
    size_t casters = 0;     // others' objects drawn into them, summed over the maps
    size_t targets = 0;     // render targets made: the chain's and the shadow maps
    size_t objects = 0;     // the objects drawn
    size_t undrawn = 0;     // face groups with no technique the card validates, not drawn
};

/** One page of the viewer. */
class Page {
public:
    virtual ~Page() = default;
    /** Its name, as the status line and reluva-tool give it. */
    virtual const char *name() const = 0;
    /** How many items it has; the viewer skips a page with none. */
    virtual size_t count() const = 0;
    /** Which item is shown, 0 to count() - 1. */
    virtual size_t index() const = 0;
    /** Shows item `i`, as the keys would step to it. */
    virtual void select(size_t i) = 0;
    /** Draws it into `screen`, an RGBA32 surface of the viewer's size. */
    virtual void draw(Surface &screen) = 0;
    /**
     * Draws it through `renderer`, a frame begun and presented, with
     * `overlay` (the viewer's size, cleared transparent here) on top for
     * what's drawn in 2D; sets status() as draw() does.
     * @return false for a page drawn only in software, by draw().
     */
    virtual bool drawGpu(gfx::Renderer3D & /*renderer*/, Surface & /*overlay*/) { return false; }
    /** The Graphics Detail the GPU's drawing picks the effects' techniques for (G steps through them). */
    virtual void setDetail(GraphicsDetail /*detail*/) {}
    /** The card's pixel shaders the techniques are picked for (P steps through them; ps_2_b first). */
    virtual void setShaders(PixelShaders /*shaders*/) {}
    /** What the last drawGpu() drew; null for a page drawn only in software. */
    virtual const GpuStats *gpuStats() const { return nullptr; }
    /**
     * The status line of what's drawn: the item, what the readers make of
     * it, or why it can't be shown. Set by draw().
     */
    virtual const std::string &status() const = 0;
    /** Whether the item drawn last was read and shown; false for an unsupported one. */
    virtual bool shown() const = 0;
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

/** What most pages share: a list of items stepped through, and the status of the one drawn. */
class ListPage : public Page {
public:
    size_t index() const override { return _index; }
    void select(size_t i) override;
    const std::string &status() const override { return _status; }
    bool shown() const override { return _shown; }

protected:
    /** The item changed: what's loaded for the last one is let go. */
    virtual void changed() {}
    /** Steps through the items by stepIndex's keys. @return Whether the key was one. */
    bool stepKey(uint32_t pressed);
    /** "3/49  <what>": the item's place, for the status line. */
    std::string place(std::string_view what) const;
    /** Ends draw(): the status line drawn, and kept with whether the item was shown. */
    void finish(Surface &screen, std::string line, bool shown);

    size_t _index = 0;
    std::string _status;
    bool _shown = false;
};

/** The pages, in the order Tab steps through them; `data` must outlive them. */
std::vector<std::unique_ptr<Page>> makePages(const ViewerData &data);

/** Each kind's page. */
///@{
std::unique_ptr<Page> makeModelPage(const ViewerData &data);
std::unique_ptr<Page> makeChunkPage(const ViewerData &data);
std::unique_ptr<Page> makeTexturePage(const ViewerData &data);
std::unique_ptr<Page> makeSpritePage(const ViewerData &data);
std::unique_ptr<Page> makeFontPage(const ViewerData &data);
std::unique_ptr<Page> makeSoundPage(const ViewerData &data);
std::unique_ptr<Page> makeMusicPage(const ViewerData &data);
std::unique_ptr<Page> makeMoviePage(const ViewerData &data);
std::unique_ptr<Page> makeOdfPage(const ViewerData &data);
std::unique_ptr<Page> makeMapPage(const ViewerData &data);
///@}

/**
 * A picture file as RGBA: a DDS's first face at the largest level no
 * wider or taller than `maxSize` (0 for the largest there is), or a TGA,
 * BMP, JPEG or PNG whole.
 */
Error loadPicture(const GameFiles &files, const std::string &path, image::Image &out, uint32_t maxSize = 0);

/**
 * Textures by name, found as the program finds them
 * (GameFiles::findTexture), each read once at no more than `maxSize`.
 */
class TextureCache {
public:
    TextureCache(const GameFiles &files, uint32_t maxSize) : _files(files), _maxSize(maxSize) {}
    /** The texture `name`, or null when it isn't found or can't be read. */
    const image::Image *find(const std::string &name);
    /** How many names asked for weren't found, or couldn't be read. */
    size_t missing() const;
    void clear() { _cache.clear(); }

private:
    const GameFiles &_files;
    uint32_t _maxSize;
    std::map<std::string, std::unique_ptr<image::Image>> _cache; // lowercased name -> null when missing
};

/** Fills a rectangle of an RGBA32 surface, clipped to it. */
void fillRect(Surface &s, int x, int y, int w, int h, Color c);
/** A rectangle's outline, one pixel wide. */
void frameRect(Surface &s, int x, int y, int w, int h, Color c);
/** A line between two points, clipped to the surface. */
void drawLine(Surface &s, int x0, int y0, int x1, int y1, Color c);
/** Reluva's own font, for the pages' words; `text` is the game's (Windows-1252). */
void drawLabel(Surface &s, int x, int y, std::string_view text, Color c);
/** A checkerboard, under pictures with alpha. */
void drawChecker(Surface &s, int x, int y, int w, int h);
/**
 * A picture scaled by `scale` (whole pixels, or a fraction to shrink),
 * blended by its alpha over what's there, or opaque.
 */
void drawScaled(Surface &s, const image::Image &img, int x, int y, float scale, bool alpha);
/** The scale that fits a `w` by `h` picture in a `boxW` by `boxH` box, at most `most`. */
float fitScale(int w, int h, int boxW, int boxH, float most);

/** The status line along the bottom: its text over a dark band. */
void drawStatus(Surface &s, std::string_view line);

/**
 * Steps `index` through `n` items by the usual keys: Left/Right one,
 * PageUp/PageDown ten, Home/End to the ends.
 * @return Whether the key was one of them.
 */
bool stepIndex(uint32_t pressed, size_t n, size_t &index);

/** A path's last part, after its last '/'. */
std::string_view leafName(std::string_view path);

} // namespace reluva::stlegacy
