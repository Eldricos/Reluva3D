// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <limits>
#include "engines/newworlds/game/savestate.h"
#include "common/events.h"
#include "common/system.h"
#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/types.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/game_ui.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/ui/cursors.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/render/view3d.h"
#include "engines/newworlds/game/world.h"
#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/game/planet_data.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/world_view.h"
#include "engines/newworlds/ui/mission.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"

#include <filesystem>
#include <functional>
#include <array>
#include <map>
#include <random>
#include <set>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The New Worlds data viewer's pages (reluva-viewer's, never the game's).
// Each draws into the engine's 640x480 RGBA32 screen and reports its state in
// the window title.

namespace reluva::newworlds {

// Browses every texture.
//   Left/Right: previous/next   PageUp/PageDown: jump 10   Home/End: first/last
//   F: filter (all, failed, colour-keyed, with alpha)
class TextureViewer {
public:
    TextureViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _textures.size(); }
    void activate(); // redraw and retitle after switching to this viewer
    void handleKey(uint32_t key);

private:
    struct TextureRef {
        EntryRef ref;
        bool ok = false;
        bool colourKeyed = false;
        bool alpha = false;
    };

    void classify();
    void applyFilter(int filter);
    void show(int index);
    void fill(int x0, int y0, int w, int h, uint8_t r, uint8_t g, uint8_t b);
    void drawCheckerboard();
    void drawTexture(const Texture &tex);

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    std::vector<TextureRef> _textures;
    std::vector<size_t> _visible; // indices into textures_ that pass the filter
    bool _classified = false;
    int _filter = 0;
    int _current = 0;
};

// Shows every model with its textures. A model's textures are the ones named
// after it (k_bop: k_bop_a, k_bop_b, k_bop_g), in name order; each face picks
// one with the last value of its last corner. See docs/engines/newworlds/formats/geo.md.
//   T: textures on/off   G: alpha layers (as glow, ignored, as transparency)
//   Left/Right: previous/next   PageUp/PageDown: jump 10   Home/End: first/last
//   Mouse drag or W/A/S/D: rotate   wheel or +/-: zoom   R: reset the view
//   Space: spin   P: show one part at a time   U: texture-coordinate checks
//   C: colour by texture number instead of texturing   H: smooth or flat shading
//   M: the model's points (from its .mdl) on/off   N: select the next point
//   K: play the next animation that fits the model (.arf frames), then none
//   L: outlines (solid, solid + outlines, outlines only)
//   B: back faces (hidden, shown, only back faces)   F: filter (all, multi-part, failed)
class ModelViewer {
public:
    ModelViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _models.size(); }
    void activate();
    void handleEvent(const Event &ev);
    void update(uint64_t nowMs); // redraws when something changed

private:
    void classify();
    void applyFilter(int filter);
    void show(int index);
    void resetView();
    void render();
    void updateTitle();
    void drawLine(float x0, float y0, float x1, float y1, const uint8_t *colour = nullptr);
    void loadTextures(const std::string &modelName);
    void loadModelDescription(const std::string &modelName);

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    Rasterizer _raster;
    std::vector<EntryRef> _models;
    std::vector<uint32_t> _partCounts; // per model; 0 when it doesn't decode
    std::vector<size_t> _visible;
    std::vector<TextureFile> _textureFiles; // every full-size texture
    std::vector<Texture> _modelTextures;    // the current model's, in face order
    std::vector<std::string> _modelTextureNames;
    bool _classified = false;
    int _filter = 0;
    int _current = 0;

    GeoModel _model;
    std::string _status; // decode error, if any
    ModelDescriptions _modelDescriptions;
    MdlModel _mdl;
    bool _hasMdl = false;
    bool _markers = true;
    bool _turret = false;
    int _selectedPoint = -1; // -1: none
    std::vector<Animation> _animations;
    // -1: the stored pose; animations_.size(): the turret sweep
    int _animation = -1;
    int _animFrame = 0;
    uint64_t _animMs = 0;
    static constexpr uint64_t kFrameMs = 100;
    float _centre[3] = {0, 0, 0};
    float _size = 1; // distance from the centre to the farthest vertex

    float _yaw = 0;
    float _pitch = 0;
    float _zoom = 1;
    int _soloPart = -1; // -1: all parts
    bool _spin = false;
    bool _uvCheck = false;
    bool _colourByTail = false;
    bool _textured = true;
    bool _smooth = true;
    // faces_: 0 front only, 1 both sides, 2 back only
    int _outlines = 0;
    int _faces = 0;
    int _alphaMode = 0; // see kAlphaNames
    bool _dragging = false;
    int _dragX = 0;
    int _dragY = 0;
    bool _dirty = true;
    uint64_t _lastMs = 0;
};

// Shows the planet maps (.gmf) through a world view (render/world_view.h).
//   Left/Right: previous/next map   Mouse drag: rotate   wheel or +/-: zoom
//   W/A/S/D: move   Q/E: turn   R: reset the view   L: outlines
//   O: placed objects (trees, rocks) on/off   H: smooth or flat shading
//   T: textures on/off   G: colouring (the models' own textures; the map's
//   terrain codes in its colour table; textures tinted by resource deposit)
class MapViewer {
public:
    MapViewer(System &sys, Surface &screen, const Archives &archives);
    // The page's keys and title over another page's world view (the
    // missions page's), whose map that page picks.
    MapViewer(System &sys, WorldView &view, const Archives &archives);
    // level.dat's missions, to name each map's mission in the title.
    void setLevels(std::vector<Level> levels) { _view.setLevels(std::move(levels)); }
    size_t count() const { return _view.mapCount(); }
    void activate();
    void handleEvent(const Event &ev);
    void update(uint64_t nowMs); // redraws when something changed
    // The title the page shows; the window's title, set only when it
    // changes (forgetTitle() after another page has set it).
    std::string title() const;
    void setTitle(const std::string &title);
    void forgetTitle() { _shownTitle.clear(); }

private:
    void show(int index);
    void updateTitle();

    System &_sys;
    const Archives &_archives;
    std::unique_ptr<WorldView> _own; // its own view, if it has one
    WorldView &_view;
    bool _shown = false;
    bool _dragging = false;
    int _dragX = 0;
    int _dragY = 0;
    std::string _shownTitle;
};

// Plays the sounds (.wav) and shows their waveforms.
//   Left/Right: previous/next   PageUp/PageDown: jump 10   Home/End: first/last
//   Space or Enter: play/stop   A: play each sound on selecting it
class SoundViewer {
public:
    // gameDir: the game folder, whose loose .mp3 and .wav files (Media/) are
    // listed after the archives' sounds; empty for none. mixer: the engine's,
    // playing into the System's output; nullptr when there's no output.
    SoundViewer(System &sys, Surface &screen, const Archives &archives, audio::Mixer *mixer,
                const std::filesystem::path &gameDir = {});
    size_t count() const { return _sounds.size(); }
    void activate();
    void deactivate(); // stops playing when switching to another viewer
    void handleKey(uint32_t key);
    void update(uint64_t nowMs);

private:
    void show(int index);
    void play();
    void stop();
    bool playing() const;
    void draw();
    void updateTitle();
    const std::string &nameOf(size_t sound) const;
    std::string archiveOf(size_t sound) const; // its archive's file name

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    // A sound in an archive, or a loose file in the game folder.
    struct Item {
        EntryRef ref{0, 0};
        std::filesystem::path file; // empty for an archive's
        std::string name;           // the archive's name for it, or the path in the game folder
    };
    Error read(size_t sound, std::vector<uint8_t> &data) const;
    std::vector<Item> _sounds;
    // The archives store some sounds many times over (kliactor has kneg1.wav
    // 24 times, in 4 slots of each vehicle's set), sometimes under other
    // names: each sound's first copy, and the sounds listed (all, or only
    // the first of each set of copies).
    std::vector<size_t> _firstCopy;
    std::vector<size_t> _shownSounds;
    bool _showCopies = false;
    bool _shown = false;
    bool _autoPlay = false;
    bool _wasPlaying = false;
    int _current = 0;
    std::string _status;
    std::shared_ptr<const audio::Sound> _sound; // the one shown
    audio::Mixer *_mixer;                       // one sound at a time here
    audio::SoundHandle _playing = audio::kNoSound;
};

// Shows the string tables (.stb), word-wrapped, with their ids.
class StringViewer {
public:
    StringViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _tables.size(); }
    void activate();
    void handleKey(uint32_t key);

private:
    struct Span {
        std::string text;
        Color color;
    };
    struct Line {
        std::string id; // on a string's first line
        std::vector<Span> spans;
    };

    void show(int index);
    void layout(); // wraps the table into lines_ for the screen's width
    void draw();
    void updateTitle();
    int rows() const; // lines that fit on the screen
    // Text in the current font: Reluva's own, or one of the game's.
    int measure(std::string_view text) const;
    int lineHeight() const;
    int drawSpan(int x, int y, std::string_view text, Color color);

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    std::vector<EntryRef> _tables;
    std::vector<GameFont> _fonts;
    int _font = -1; // index in fonts_, -1 for the built-in font
    bool _shown = false;
    int _current = 0;
    int _top = 0;
    int _scale = 1;
    StringTable _table;
    std::string _status;
    std::vector<Line> _lines;
};

// Shows the game's fonts: each one's characters and some sample text.
class FontViewer {
public:
    FontViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _fonts.size(); }
    void activate();
    void handleKey(uint32_t key);

private:
    void draw();
    void updateTitle();

    System &_sys;
    Surface &_screen;
    std::vector<GameFont> _fonts;
    int _current = 0;
    int _scale = 2;
    bool _boxes = false; // outline each glyph's box
};

// Shows the missions level.dat lists, each a Mission (ui/mission.h) as the
// game runs it: its map (with the map page's keys), its briefing pages from
// the side's string table, its voice clips (Media/FedVO, KlingVO, RomVO) and
// its planet's music. The maps hold no units, buildings or colonies (see
// docs/engines/newworlds/formats/gmf.md); where the missions put them isn't known.
//   Left/Right: previous/next mission   Up/Down: briefing page
//   B: briefing on/off   J: side (joint missions)
//   Space: play/stop the voice clip   N/P: next/previous clip (and play it)
//   M: the planet's music on/off   and the map viewer's keys
//   Enter: play the briefing (its pages, views and clips in turn, as
//   recordings of play showed them), or skip to its next step
//   Backspace: stop the briefing
//   X: play the mission's script a step at a time, in the order the
//   recording showed its events (the messages and objectives as they
//   change); Z: stop it
//   I: the game's interface over the map (its panels in the side's style,
//   with the script's messages and objectives; not playable)
//   C: the colony on/off (its hub where the recordings put it, and the
//   buildings the script builds; see colony.h)   V: look at the colony
//   F3: play on the map (the game's camera and controls, the colony's
//   starting units to select and move; world.h): Escape asks whether to
//   leave (in play F1, F2 and F3 are the game's cameras, F3 its close-up)
//   G: the mission as the game runs it (loading, briefing, play, report)
// The page's own parts (mission_viewer.cpp): its keys, title and notes;
// the rest is the game's.
class MissionViewer : public Mission {
public:
    MissionViewer(System &sys, Surface &screen, const Archives &archives, std::vector<Level> levels,
                  audio::Mixer *mixer, const std::filesystem::path &gameDir);
    void activate();
    void handleEvent(const Event &ev);
    void update(uint64_t nowMs);

private:
    void updateTitle() override;
    void drawNotes() override;
    void missionShown() override;
    std::string title(const std::string &mapTitle) const;

    MapViewer _mapPage; // the map page's keys and title, over the mission's view
    bool _music = false;
};

} // namespace reluva::newworlds
