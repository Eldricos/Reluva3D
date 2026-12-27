// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The Odyssey engine's data viewer: pages showing what Knights of the Old
// Republic's files hold, opened in reluva-viewer (viewer.cpp). Tab moves
// to the next page, Esc leaves. Its use is described in
// docs/engines/odyssey/README.md.
//
// Containers: where the game finds its resources, in the order it asks.
// Textures:   every TPC and TGA. Left/Right step, PageUp/PageDown jump
//             100, Home/End; L the next layer (a cube map's face, a
//             sheet's frame), M the next level, X the TXI's text.
// Fonts:      the fonts' textures, drawn from their glyph tables.
//             Left/Right step, P shows the texture with each glyph's box.
// Menus:      the menus' .gui layouts, drawn as the game draws them; the
//             control under the pointer highlighted, its tag shown.
// Models:     every model in 3D. Left/Right step, PageUp/PageDown jump
//             100; drag to turn, wheel or +/- to zoom, R to reset, C and
//             V pick the animation (its own or its supermodels'), Space
//             pauses, T for textures, L for lightmaps, W for the
//             walkmesh's mesh, H for the meshes the game hides (a
//             character's bones), M for reflections (by one minus the
//             texture's alpha, by its alpha, off), I for the info.
// Walkmeshes: every WOK, PWK and DWK, its faces coloured by material.
//             Left/Right step, drag to turn, wheel to zoom.
// Areas:      each module's area: its rooms with their lightmaps, and its
//             doors, placeables and creatures in place. Left/Right pick
//             the module; drag to look, W/A/S/D/Q/E to move (Shift
//             faster), R to go back to where the player comes in, B
//             to look down from above, O for the objects, K for the
//             walkmeshes, V to draw only the rooms the camera's room
//             sees, M for reflections, as for models, F for the fog, G
//             for the grass, H for the creatures' shadows.
// Text:       GFF files, tables, the talk table, dialogues, layouts and
//             the like as text. Left/Right pick a file, F the next kind,
//             Up/Down, PageUp/PageDown and Home/End scroll, D a
//             dialogue's tree or its GFF.
// Sounds:     every sound, in the archives and the stream folders.
//             Left/Right step, PageUp/PageDown jump 100, F the next
//             folder, Space or Enter plays or stops.
// Films:      the films in movies/, played with their sound. Left/Right
//             pick one, Space pauses, Enter starts it again.

#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/kotor/resources.h"

#include "audio/mixer.h"
#include "common/events.h"
#include "common/system.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/** The 2D screen's size, in pixels: the game's smallest mode. */
///@{
constexpr int kScreenW = 640;
constexpr int kScreenH = 480;
///@}

/**
 * What every page shares: the platform, a 2D screen for the pages that
 * draw on it, the game's resources as it finds them, and its talk table.
 * The viewer owns all of it, for as long as the pages live.
 */
struct ViewerContext {
    System &sys;
    Surface &screen;
    std::string title; // the game's, for the window
    std::filesystem::path folder;
    kotor::Resources &resources; // the area page loads modules into it
    const TalkTable *talk;       // nullptr without dialog.tlk
    audio::Mixer *mixer;         // nullptr without an audio device
};

/** A resource found by the search: its name and type, in its own case. */
struct ResourceName {
    std::string resref;
    uint16_t type = 0;
};

/**
 * Every resource of `types` the search finds, once each, in the order
 * it asks its containers, each container's in its own order: the first of
 * a name is the one the game reads.
 */
std::vector<ResourceName> resourcesOf(const kotor::Resources &resources, std::initializer_list<uint16_t> types);

/**
 * The index of a resource in a list, by its resref or its file name
 * (`resref.ext`), case ignored; -1 if it isn't there.
 */
int indexOf(const std::vector<ResourceName> &list, std::string_view name);

/** The viewer's colours for notes and errors. */
///@{
inline constexpr Color kGrey{170, 170, 170};
inline constexpr Color kRed{240, 110, 110};
///@}

/**
 * A list's step by key: Left/Right one, PageUp/PageDown `jump`, Home/End
 * the ends.
 * @return the new index, or -1 for a key that isn't one.
 */
int stepped(uint32_t key, int index, int count, int jump);

/** One of the viewer's pages, shown one at a time. */
class Page {
public:
    /** Keeps `ctx`, which must outlive the page. */
    explicit Page(ViewerContext &ctx) : _ctx(ctx) {}
    virtual ~Page() = default;

    /** Whether the page has anything to show; empty ones are skipped. */
    virtual bool empty() const = 0;
    /** Called as the page is shown: it sets up the screen it draws on. */
    virtual void activate() = 0;
    /** Called as another page takes the screen, or the viewer closes. */
    virtual void deactivate() {}
    /** An event for the page (but Tab and Esc, which the viewer takes). */
    virtual void handleEvent(const Event &ev) = 0;
    /** Draws a frame (and presents it); `nowMs` is the system's clock. */
    virtual void update(uint64_t nowMs) = 0;
    /**
     * Shows the item of a name, case ignored ("p_bastilabb", "m01aa.lyt"
     * where kinds share names): for reluva-tool's view command. Called
     * once the page is active.
     * @return false if the page hasn't it.
     */
    virtual bool select(std::string_view name) {
        (void)name;
        return false;
    }

protected:
    /** Sets the window's title to "Reluva - `game` - `what`". */
    void setTitle(const std::string &what);
    /** Puts the 2D screen (kScreenW by kScreenH, RGBA32) in the window, for pages that draw on it. */
    void use2D();
    /** Fills the 2D screen with an opaque colour. */
    void clear(uint8_t r, uint8_t g, uint8_t b);
    /** Writes on the 2D screen in the built-in font, `scale` times its size. */
    void text(int x, int y, const std::string &s, Color c = {230, 230, 230}, int scale = 1);
    /** A string of the talk table, or "" without one. */
    std::string talkText(uint32_t strref) const;

    ViewerContext &_ctx;
};

/** The pages, in the order Tab shows them. */
std::vector<std::unique_ptr<Page>> makePages(ViewerContext &ctx);

/** The 3D pages (model_page.cpp, area_page.cpp). */
///@{
std::unique_ptr<Page> makeModelPage(ViewerContext &ctx);
std::unique_ptr<Page> makeWalkmeshPage(ViewerContext &ctx);
std::unique_ptr<Page> makeAreaPage(ViewerContext &ctx);
/** The menus page (gui_page.cpp). */
std::unique_ptr<Page> makeGUIPage(ViewerContext &ctx);
///@}

} // namespace reluva::odyssey
