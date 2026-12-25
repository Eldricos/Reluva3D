// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/engine.h"
#include "engines/platformer/audio/sound.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/frontend/controls.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/view.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::platformer {

/** The editor's picture: twice the game's each way, for room to work in. */
///@{
constexpr int kEditorW = 640;
constexpr int kEditorH = 400;
///@}

/**
 * The level editor: a game's levels and maps drawn tile by tile, their
 * objects placed and set, its tiles' and game.ini's settings, and any
 * level tried out at once (docs/engines/platformer/systems/editor.md).
 */
class Editor {
public:
    /** What it was left for. */
    enum class Result { kQuit, kGame };
    /** What's drawn or placed on: a plane of tiles, or the objects. */
    enum class Layer { kBack, kFront, kObjects };
    /** What a click on the level does to its tiles. */
    enum class Tool { kDraw, kRect, kFill, kPick, kErase };

    /**
     * @param mixer What its sound goes through; null for none.
     */
    Editor(System &sys, const GameTarget &target, audio::Mixer *mixer);

    /** Reads the game and opens its first level; makes one if it has none. */
    Error open();
    /** Runs it until the player leaves it. */
    Result run();
    /** One frame: events taken, the screen drawn; false once it's to be left. */
    bool step();

    /** The level open, as it is now. */
    const Level &level() const { return _level; }
    /** Its file, in the game's levels/. */
    const std::string &file() const { return _file; }
    /** Whether the level, game.ini or the tiles' settings have changes not saved. */
    bool dirty() const { return _dirty || _projectDirty || _tilesDirty; }
    /** Whether a level is being tried out. */
    bool testing() const { return _test.has_value(); }
    /** The screen as last drawn. */
    const Surface &screen() const { return _screen; }
    /** What the status line says now. */
    const std::string &status() const { return _status; }
    /** What Check found, the last time it looked. */
    const std::vector<std::string> &problems() const { return _problems; }

    /** What the mouse and keys do, for the tests too; tile positions are the level's. */
    ///@{
    void setLayer(Layer layer);
    void setTool(Tool tool) { _tool = tool; }
    void setBrush(uint16_t tile);
    void paint(int tx, int ty);
    void fill(int tx, int ty, bool erase = false);
    void rectangle(int x0, int y0, int x1, int y1, bool erase = false);
    /** @return The object's index; -1 if it can't go there. */
    int placeObject(const std::string &type, int tx, int ty);
    void deleteObject(int index);
    /** An empty value, or the type's own, takes the property out. */
    void setProp(int index, const std::string &key, const std::string &value);
    void resizeLevel(int w, int h, int dx, int dy);
    void undo();
    void redo();
    bool save();
    bool openLevel(const std::string &file);
    bool newLevel(const std::string &file, LevelKind kind);
    void playtest(bool fromMouse);
    /** The game's levels and maps whose names it can use, as levels/ has them. */
    std::vector<std::string> levelFiles() const;
    ///@}

private:
    enum class Panel { kPalette, kLevel, kGame, kOpen, kCheck };
    using Choice = std::pair<std::string, std::function<void()>>;
    struct Button {
        int x;
        int y;
        int w;
        int h;
        std::function<void()> left;
        std::function<void()> right;
    };
    struct Field {
        std::function<void(const std::string &)> commit;
        std::string text;
        std::string label;
        bool active = false;
    };

    // The screen's parts, in its pixels.
    static constexpr int kToolbarH = 20;
    static constexpr int kStatusH = 13;
    static constexpr int kPanelW = 180;
    static constexpr int kPanelX = kEditorW - kPanelW;
    static constexpr int kMapW = kPanelX;
    static constexpr int kMapTop = kToolbarH;
    static constexpr int kMapH = kEditorH - kToolbarH - kStatusH;
    static constexpr int kCell = 17; // a tile of the palette and the gap after it
    static constexpr int kPaletteColumns = 10;
    static constexpr int kPaletteRows = 8;
    static constexpr int kPaletteX = kPanelX + 5;
    static constexpr int kPaletteY = kMapTop + 4;
    static constexpr int kTypeW = 19; // an object type's button
    static constexpr int kTypeH = 25;
    static constexpr int kTypeColumns = 9;

    // Input.
    void handle(const Event &ev);
    void key(const Event &ev);
    void mouseDown(const Event &ev);
    void mouseMove(const Event &ev);
    void mouseUp(const Event &ev);
    void wheel(const Event &ev);
    void mapClick(int tx, int ty, bool right, bool first);
    void objectClick(int tx, int ty, bool right, bool first);
    bool toTile(int sx, int sy, int &tx, int &ty) const;
    int paletteRows() const;
    int paletteCell(int sx, int sy) const;
    void pan(int dx, int dy);
    void zoom(int by);

    // Editing.
    Plane plane() const;
    void eraseTile(int tx, int ty);
    uint16_t brushAt(int x, int y, int fromX, int fromY) const;
    void pickBrush(int x0, int y0, int x1, int y1);
    void setArea(int index, int w, int h);
    std::string nextId(const std::string &type) const;
    int objectAt(int tx, int ty) const;
    void edit();      // before each change, for undo
    void newStroke(); // the mouse held after an undo or redo: its own step

    // Files.
    std::filesystem::path levelsDir() const;
    std::filesystem::path levelPath(const std::string &file) const;
    // A folder's files with the extension ("" for the game's own folder), sorted: all of them, or those
    // named as the game takes them (plainFileName), the only ones offered.
    std::vector<std::string> allFiles(const char *folder, const char *extension) const;
    std::vector<std::string> gameFiles(const char *folder, const char *extension) const;
    bool saveTiles();
    bool saveAs(const std::string &file);

    // Panels, questions and typing.
    void showPanel(Panel panel);
    void checkNow();
    void askLeave();
    void askOpen(const std::string &file);
    void askNew(const std::string &file, LevelKind kind);
    void confirm(const std::string &text, std::vector<Choice> choices);
    void choose(size_t index);
    void leave(Result result);
    void typeInto(const std::string &label, const std::string &text, std::function<void(const std::string &)> commit);
    void endField();
    void message(const std::string &text) { _status = text; }

    // Trying a level.
    void stopTest(const std::string &why);
    void testEvent(const Event &ev);
    void testFrame();

    // Drawing (editor_draw.cpp).
    void draw();
    void drawToolbar();
    void drawMap();
    void drawPanel();
    void drawPalette();
    void drawTileInfo(int x, int y, int w);
    int drawObjectTypes(int x, int y, int w);
    void drawObjectProps(int x, int y, int w);
    void drawLevelProps(int x, int y, int w);
    void drawGameProps(int x, int y, int w);
    void drawOpen(int x, int y, int w, int h);
    void drawCheck(int x, int y, int w);
    void drawHelp();
    void drawConfirm();
    void drawStatus();
    void drawTest();
    void button(int x, int y, int w, const std::string &label, bool on, std::function<void()> left,
                std::function<void()> right = {});
    int row(int x, int y, int w, const std::string &label, const std::string &value, std::function<void()> left,
            std::function<void()> right = {});

    System &_sys;
    GameTarget _target;
    std::filesystem::path _dir;
    Project _project;
    Art _art;
    std::vector<std::string> _artProblems;
    SoundPlayer _sounds;
    ControlInput _input;
    Surface _screen;
    Surface _mapSurface; // the level's part of the screen, drawn clipped to it

    Level _level;
    std::string _file;
    bool _dirty = false;
    bool _projectDirty = false;
    bool _tilesDirty = false;
    bool _overwriteTiles = false; // the maker said to save over tile files that couldn't be read, once
    std::vector<Level> _undo;
    std::vector<Level> _redo;
    bool _inStroke = false; // a mouse button held on the level
    bool _strokeSaved = false;

    Layer _layer = Layer::kFront;
    Tool _tool = Tool::kDraw;
    Panel _panel = Panel::kPalette;
    std::vector<uint16_t> _brush = {1}; // _brushW x _brushH tiles, rows top first
    int _brushW = 1;
    int _brushH = 1;
    int _paletteTop = 0;   // rows scrolled past
    int _paletteFrom = -1; // a drag across the palette: where it began
    int _paletteTo = -1;
    int _tileShown = 1; // the tile whose settings are shown
    std::string _placing = "start";
    int _selected = -1;
    bool _picking = false; // the next object clicked is the chosen one's link
    std::string _pickingKey;
    bool _grid = true;
    bool _objectsShown = true;
    int _zoom = 2;
    int _viewX = 0; // the level's pixel at the top left of the view
    int _viewY = 0;
    int _openTop = 0;

    std::vector<Button> _buttons; // as last drawn
    Field _field;
    bool _help = false;
    std::string _confirmText;
    std::vector<Choice> _choices;
    std::vector<std::string> _problems;
    std::string _status;

    int _mouseX = 0;
    int _mouseY = 0;
    bool _leftDown = false;
    bool _rightDown = false;
    bool _middleDown = false;
    bool _shiftHeld = false;
    int _panRestX = 0; // what a middle drag moved that's less than a pixel of the level
    int _panRestY = 0;
    int _dragX = 0; // the tile a drag began at
    int _dragY = 0;
    int _lastTx = -1;
    int _lastTy = -1;
    int _dragObject = -1;
    int _grabX = 0; // where in the object it was taken hold of
    int _grabY = 0;
    bool _resizing = false;

    std::optional<World> _test;
    Camera _testCamera;
    Surface _testScreen;
    std::string _testMessage;
    int _testSkill = 1;
    uint64_t _testLast = 0;
    uint64_t _testBehind = 0; // sixtieths of a millisecond not yet ticked

    bool _done = false;
    Result _result = Result::kQuit;
};

} // namespace reluva::platformer
