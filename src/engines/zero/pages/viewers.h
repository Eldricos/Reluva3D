// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Zero's data viewer: pages showing what Star Wars Battlefront's files hold,
// opened in reluva-viewer (viewer.cpp). Tab moves to the next page, Esc
// leaves. On each, Left/Right step, PageUp/PageDown jump 10, Home/End go to
// the first and the last.
//
// Maps:     every map as it starts: ground, water, sky and what's placed in
//           it. Drag to look, W/A/S/D to move, E and Q for up and down,
//           Shift to go faster; G, O, V, U, K and F show or hide the ground,
//           objects, plants, water, sky and fog; M turns its own sounds on
//           or off; R goes back to the start, I shows or hides the info.
// Battle:   a soldier of any class on a map, against four of the other side.
//           The mouse looks, W/A/S/D move, Space jumps, C tapped crouches
//           and held lies down; the left button or F shoots, the right or G
//           uses the other weapon, the middle or Z held zooms, R reloads,
//           Q, E and the wheel change weapons; V goes between the
//           soldier's eyes and behind their back, H has the others shoot
//           back, N and B go to the next map and the last; M turns the
//           sounds on or off, I shows or hides the info.
// Models:   every model in 3D. Drag to turn, wheel or +/- to zoom, R resets
//           the view, B shows or hides the bones, I the info. C and V pick
//           the animation, among those made for its bones; Space pauses.
// Textures: every texture. A shows alpha as see-through or not, F picks the
//           format, U and D the mip level, N the face or slice.
// Fonts:    the game's fonts. P shows the pictures instead of the sample.
// Text:     the game's texts in each language. Up/Down and the wheel scroll.
// Sounds:   every bank of samples and every stream. Up/Down pick and play a
//           sound, Space plays or stops it.

#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/soldier_camera.h"
#include "engines/zero/formats/animations.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/packs.h"
#include "engines/zero/formats/texts.h"
#include "engines/zero/formats/textures.h"
#include "engines/zero/media/battle_sounds.h"
#include "engines/zero/media/sound_player.h"
#include "engines/zero/render/battle_scene.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/swbf/map_sounds.h"

#include "audio/mixer.h"
#include "common/events.h"
#include "common/system.h"
#include "graphics/gfx3d.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** The 2D and 3D screens' size, in pixels. */
///@{
constexpr int kScreenW = 800;
constexpr int kScreenH = 600;
///@}

/** What every page shares; the viewer owns it, for as long as the pages live. */
struct ViewerContext {
    System &sys;
    Surface &screen;
    std::string title; ///< The game's, for the window.
    const Catalog &catalog;
    std::filesystem::path data; ///< The folder the catalog lists.
    audio::Mixer &mixer;
};

/** One of the viewer's pages, a list of things shown one at a time. */
class Page {
public:
    /** Keeps `ctx`, which must outlive the page. */
    explicit Page(ViewerContext &ctx) : _ctx(ctx) {}
    virtual ~Page() = default;

    /** How many things it has to show; a page with none is skipped. */
    virtual size_t count() const = 0;
    /** Called as the page is shown: it sets up the screen it draws on. */
    virtual void activate() = 0;
    /** Called as another page takes the screen, or the viewer closes. */
    virtual void deactivate() {}
    /** An event for the page (but Tab and Esc, which the viewer takes). */
    virtual void handleEvent(const Event &ev);
    /** Draws a frame and presents it; `nowMs` is the system's clock. */
    virtual void update(uint64_t nowMs) = 0;

protected:
    /** Shows the thing at _index. */
    virtual void show() = 0;
    /** The catalog's entries of a kind, by name; one of each name in a file's folder. */
    std::vector<const CatalogEntry *> entriesOf(uint32_t kind) const;
    /** Sets the window's title to "Reluva - `game` - `what`". */
    void setTitle(const std::string &what);
    /** Puts the 2D screen in the window, empty. */
    void use2D();
    /** Shows the 2D screen. */
    void present();
    /** Draws a picture on the 2D screen, over a checkerboard if `alpha`, no larger than fits below `top`. */
    void picture(const Surface &image, int top, bool alpha);
    /** "name  (3/120)  its file" for the thing at _index. */
    std::string heading(const CatalogEntry &entry) const;

    ViewerContext &_ctx;
    size_t _index = 0;
};

/** Every map (keys in the comment at the top). */
class MapPage : public Page {
public:
    /** Lists the maps; one is read as it's shown. */
    explicit MapPage(ViewerContext &ctx);
    ~MapPage() override { deactivate(); }
    size_t count() const override { return _files.size(); }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;

private:
    void show() override;
    void loadSounds();
    void resetView();
    void drawInfo();

    std::vector<size_t> _files;
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<MapScene> _scene;
    MapScene::Shown _shown;
    std::unique_ptr<SoundPlayer> _player;
    std::unique_ptr<swbf::MapSounds> _sounds; // what sounds by itself; it plays through _player
    Surface _overlay;
    std::string _error;
    gfx::Vec3 _eye{};
    float _yaw = 0;
    float _pitch = 0;
    bool _dragging = false;
    bool _showInfo = true;
    int _lastX = 0;
    int _lastY = 0;
    uint64_t _lastMs = 0;
    float _seconds = 0; // what moves by itself has been shown for
    uint32_t _keys = 0; // the moving keys held, a bit each
};

/** Every class of soldier, to be played on a map (keys in the comment at the top). */
class BattlePage : public Page {
public:
    /** Lists the classes. */
    explicit BattlePage(ViewerContext &ctx);
    ~BattlePage() override { deactivate(); }
    size_t count() const override { return _maps.empty() ? 0 : _classes.size(); }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;
    /** Shows a class on a map, if there are such; once activated, if it isn't yet. */
    void pick(const std::string &type, const std::string &map);
    /** How the fight stands, a line each. */
    std::vector<std::string> report() const;
    /** What of it could not be shown. */
    std::set<std::string> problems() const;

private:
    struct Entry {
        std::string name;
        size_t file = 0;
    };
    /** The battle, and what has to go before it does. */
    struct Fight {
        explicit Fight(const Catalog &catalog) : book(catalog) {}
        ClassBook book;
        std::unique_ptr<Battle> battle;
        std::unique_ptr<BattleScene> scene;
        std::unique_ptr<BattleSounds> sounds;
        SoldierCamera camera;
        int self = -1;
        std::vector<int> enemies;
        float deadFor = 0;
    };

    void show() override;
    void loadMap();
    void startFight();
    void leaveFight();
    void press(uint32_t key, bool down);
    void control(float seconds);
    void controlEnemies(float seconds);
    void step(float seconds);
    void drawBattle();
    void drawInfo();

    std::vector<Entry> _classes;
    std::vector<size_t> _maps;
    size_t _map = 0;
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<MapScene> _scene;
    Battlefield _field;
    std::unique_ptr<SoundPlayer> _player;
    std::unique_ptr<Fight> _fight;
    Controls _held;
    uint32_t _keys = 0; // the moving keys held, a bit each
    bool _firstPerson = false;
    bool _enemiesShoot = false;
    bool _showInfo = true;
    int _deaths = 0;
    int _kills = 0;
    std::mt19937 _random{1}; // the camera's shaking
    Surface _overlay;
    std::string _error;
    uint64_t _lastMs = 0;
    float _seconds = 0;
};

/** Every model, with its animations (keys in the comment at the top). */
class ModelPage : public Page {
public:
    /** Lists the models; one is read as it's shown. */
    explicit ModelPage(ViewerContext &ctx);
    ~ModelPage() override { deactivate(); }
    size_t count() const override { return _entries.size(); }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;

private:
    struct Clip {
        const AnimationSet *set;
        const Animation *animation;
        size_t apart; // how many bones only one of it and the model has
    };
    void show() override;
    void resetView();
    void findClips();
    void drawInfo(const std::vector<gfx::Mat4> &pose, const gfx::Mat4 &viewProj);

    std::vector<const CatalogEntry *> _entries;
    std::vector<AnimationSet> _sets; // read when the page is first shown
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<Assets> _assets;
    DrawnModel *_model = nullptr;
    std::vector<Clip> _clips;
    size_t _clip = 0; // 0: at rest, else _clips' by one less
    float _frame = 0;
    bool _playing = true;
    Surface _overlay;
    std::string _error;
    float _yaw = 0;
    float _pitch = 0;
    float _distance = 1;
    bool _dragging = false;
    bool _showInfo = true;
    bool _showBones = false;
    int _lastX = 0;
    int _lastY = 0;
    uint64_t _lastMs = 0;
    float _seconds = 0; // what moves by itself has been shown for
};

/** Every texture (keys in the comment at the top). */
class TexturePage : public Page {
public:
    /** Lists the textures; one is read as it's shown. */
    explicit TexturePage(ViewerContext &ctx);
    size_t count() const override { return _entries.size(); }
    void activate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t) override { present(); }

private:
    void show() override;
    void draw();

    std::vector<const CatalogEntry *> _entries;
    LoadedChunk _loaded; // _texture's pixels are in it
    Texture _texture;
    size_t _image = 0;
    size_t _level = 0;
    size_t _part = 0; // the face, or the slice
    bool _alpha = true;
    std::string _error;
};

/** The game's fonts (keys in the comment at the top). */
class FontPage : public Page {
public:
    /** Lists the fonts; one is read as it's shown. */
    explicit FontPage(ViewerContext &ctx);
    size_t count() const override { return _entries.size(); }
    void activate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t) override { present(); }

private:
    void show() override;

    std::vector<const CatalogEntry *> _entries;
    bool _showPictures = false;
};

/** The game's texts (keys in the comment at the top). */
class TextPage : public Page {
public:
    /** Lists the languages; one's texts are read as it's shown. */
    explicit TextPage(ViewerContext &ctx);
    size_t count() const override { return _entries.size(); }
    void activate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t) override { present(); }

private:
    void show() override;
    void draw();

    std::vector<const CatalogEntry *> _entries;
    std::vector<std::string> _lines;
    int _top = 0;
};

/** The game's samples and streams (keys in the comment at the top). */
class SoundPage : public Page {
public:
    /** Lists the banks and streams; a sound is read as it's played. */
    explicit SoundPage(ViewerContext &ctx);
    ~SoundPage() override { deactivate(); }
    size_t count() const override { return _packs.size(); }
    void activate() override;
    void deactivate() override;
    void handleEvent(const Event &ev) override;
    void update(uint64_t nowMs) override;

private:
    void show() override;
    void play();
    void stop();

    std::vector<std::pair<std::string, Pack>> _packs; // with their files
    size_t _item = 0;
    audio::SoundHandle _playing = audio::kNoSound;
    std::string _info;
};

} // namespace reluva::zero
