// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/engine.h"
#include "engines/platformer/audio/sound.h"
#include "engines/platformer/editor/autotile.h"
#include "engines/platformer/editor/edit_history.h"
#include "engines/platformer/editor/pixel_edit.h"
#include "engines/platformer/editor/reach.h"
#include "engines/platformer/editor/text_edit.h"
#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/stamp.h"
#include "engines/platformer/formats/story.h"
#include "engines/platformer/frontend/controls.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/view.h"

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <tuple>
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
    enum class Tool { kDraw, kRect, kFill, kPick, kErase, kSelect };
    /** A rectangle of the level's tiles. */
    struct Region {
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        /** Whether the tile is one of its own. */
        bool contains(int tx, int ty) const { return tx >= x && ty >= y && tx < x + w && ty < y + h; }
        /** Equal when every field is. */
        bool operator==(const Region &) const = default;
    };

    /**
     * @param mixer What its sound goes through; null for none.
     * @param instruments What a level's music plays on, tried; empty for the FM synthesizer.
     */
    Editor(System &sys, const GameTarget &target, audio::Mixer *mixer, audio::MidiPlayer::MakeSynth instruments = {});

    /** Reads the game and opens its first level; makes one if it has none. */
    Error open();
    /** Runs it until the player leaves it. */
    Result run();
    /** One frame: events taken, the screen drawn; false once it's to be left. */
    bool step();

    /** The level open, as it is now. */
    const Level &level() const { return _level; }
    /** The game's game.ini, and its tiles with their settings, as they are now. */
    ///@{
    const Project &project() const { return _project; }
    const TileSet &tiles() const { return _art.tiles(); }
    ///@}
    /** The game's art as the editor shows and plays it, its pictures as they've been drawn. */
    const Art &art() const { return _art; }
    /** Its file, in the game's levels/. */
    const std::string &file() const { return _file; }
    /** Whether the level, game.ini, the tiles' settings, the art's pictures or the texts have changes not saved. */
    bool dirty() const {
        return _dirty || _projectDirty || _tilesDirty || _tilePixelsDirty || _spritesDirty || textsDirty();
    }
    /** What has changes not saved, named for a question, as "meadow.lvl and story.txt"; empty if nothing. */
    std::string unsavedNames() const;
    /** Whether that part has changes not saved. */
    bool dirty(Part part) const {
        return part == Part::kLevel ? _dirty : part == Part::kTiles ? _tilesDirty : _projectDirty;
    }
    /**
     * What can be undone and redone. A change is taken into it as a step
     * by the next change, undo, redo or save, or at the end of a frame
     * with no mouse button held on the level.
     */
    const EditHistory &history() const { return _history; }
    /** Whether a level is being tried out. */
    bool testing() const { return _test.has_value(); }
    /** The level being tried out; null when none is. */
    const World *trial() const { return _test ? &*_test : nullptr; }
    /** Whether the trial's presses are being recorded for a demo (F9). */
    bool recording() const { return _recording; }
    /** The screen as last drawn. */
    const Surface &screen() const { return _screen; }
    /** What the status line says now. */
    const std::string &status() const { return _status; }
    /** What Check found, the last time it looked: the open level's first. */
    const std::vector<Problem> &problems() const { return _problems; }
    /** What's being edited, with what, and the object chosen on the Objects layer; -1 for none, or for several. */
    ///@{
    Layer layer() const { return _layer; }
    Tool tool() const { return _tool; }
    int selected() const { return _chosen.size() == 1 ? _chosen.front() : -1; }
    ///@}
    /** The objects chosen on the Objects layer, by their places in the level's objects, first to last. */
    const std::vector<int> &chosen() const { return _chosen; }
    /** The rectangle the Select tool has marked on the planes, if any. */
    const std::optional<Region> &region() const { return _region; }
    /**
     * What Copy or Cut took last, kept when another level is opened: a
     * level the size of what was taken, its objects at their places in
     * it; and whether it took the tiles of both planes, or objects alone.
     */
    ///@{
    const Level &clipboard() const { return _clip; }
    bool clipboardTiles() const { return _clipTiles; }
    ///@}
    /** The level's tile at the middle of the view. */
    std::pair<int, int> middleTile() const;
    /** How much the view is zoomed, in percent: 25, 50, 100, 200, 300 or 400. */
    int zoomPercent() const;
    /** Where the view's top left is, in the level's pixels. */
    std::pair<int, int> viewAt() const { return {_viewX, _viewY}; }
    /**
     * Where play's camera would be for the game's screen (the target's
     * Screen Shape) in the middle of the view, kept in the level as play
     * keeps it: the backdrop is drawn as play draws it there.
     */
    Camera backdropCamera() const;

    /** What the view shows, each turned on and off by its key and the View panel. */
    enum class Shown {
        kGrid,     // G: the tiles' edges, at 100% and up
        kBack,     // Shift+1: the back plane
        kFront,    // Shift+2: the front plane
        kObjects,  // O: the objects, on the planes' layers
        kBackdrop, // K: the level's backdrop layers, behind its tiles
        kMinimap,  // N: the whole level, small, at the view's foot
        kFrame,    // V: the game's screen, both its shapes, at the mouse
        kReach,    // R: where the player can get to from the tile under the mouse
        kRuler,    // M: a drag on the level measures instead of editing
        kEffects,  // W: the level's weather and darkness, as play draws them
    };
    /** Whether the view shows it, and turning it on or off. */
    ///@{
    bool shown(Shown what) const;
    void show(Shown what, bool on);
    ///@}
    /**
     * The ways the Reach overlay shows from the tile under the mouse, as
     * last worked out (reachPaths): kept till the tile, the level, its
     * tiles' settings or game.ini change.
     */
    const std::vector<ReachPath> &reach() const { return _reachPaths; }
    /** The Ruler's two ends, in tiles, once a drag has measured. */
    const std::optional<Region> &ruler() const { return _rulerLine; }
    /** The text being typed, its cursor and its kind, while a field is open; null when none is. */
    const TextEdit *typing() const { return _field.active ? &_field.edit : nullptr; }
    /**
     * What's typed to find, on the status line, while Ctrl+F's search of
     * the sign's box or the Texts panel's text is open; null when it isn't.
     */
    const TextEdit *finding() const { return _finding ? &_findEdit : nullptr; }

    /** What the mouse and keys do, for the tests too; tile positions are the level's. */
    ///@{
    void setLayer(Layer layer);
    /** Any tool but Select drops the region. */
    void setTool(Tool tool);
    /** The brush is the tile alone; a tile group's brush is put away. */
    void setBrush(uint16_t tile);
    /**
     * The tile group the brush paints, by its place in tiles().groups; -1
     * when it paints tiles. Draw, Box and Fill put down the group's tiles
     * picked by their neighbours, and pick again those around them; erasing,
     * with either button, picks those around again too.
     */
    ///@{
    int brushGroup() const { return _brushGroup; }
    void setBrushGroup(int group);
    ///@}
    /**
     * A new tile group, with one rule giving the tile shown in the palette
     * wherever it's painted, as one change to the tiles' settings.
     * @return Its place in tiles().groups; -1 if the name is taken, empty or too long, or there are as many as
     *         there can be, which the status line says.
     */
    int addGroup(const std::string &name);
    /** Gives a group new rules, joins, name or edge, as one change; false, said why, for a name it can't have. */
    bool setGroup(int index, const TileGroup &group);
    void deleteGroup(int index);
    void paint(int tx, int ty);
    void fill(int tx, int ty, bool erase = false);
    void rectangle(int x0, int y0, int x1, int y1, bool erase = false);
    /** What placeObject takes for one of game.ini's enemy types: this, then its name. */
    static constexpr const char *kPlaceEnemy = "enemy:";
    /**
     * Places an object of a type, or of one of game.ini's enemy types by
     * kPlaceEnemy and its name, as an `enemy` object of that kind.
     * @return The object's index; -1 if it can't go there.
     */
    int placeObject(const std::string &type, int tx, int ty);
    void deleteObject(int index);
    /** An empty value, or the type's own, takes the property out. */
    void setProp(int index, const std::string &key, const std::string &value);
    /** Marks a region from corner to corner, kept within the level, as the Select tool does. */
    void selectRegion(int x0, int y0, int x1, int y1);
    /** Chooses the object alone, or with `toggle` adds it to those chosen or takes it out. */
    void chooseObject(int index, bool toggle = false);
    /** Adds every object whose tile is in the box, from corner to corner, to those chosen. */
    void chooseObjects(int x0, int y0, int x1, int y1);
    /** Drops the region and the objects chosen. */
    void dropSelection();
    /** Sets a property on every chosen object whose type takes it, as one change. */
    void setChosenProp(const std::string &key, const std::string &value);
    /**
     * On the Objects layer the chosen objects, on a plane the region's two
     * planes and the objects that go with it (those whose tile is in it,
     * or for one pasted or moved, those pasted or moved with it), to the
     * clipboard.
     * @return Whether there was anything to take.
     */
    ///@{
    bool copy();
    bool cut();
    ///@}
    /** Deletes the chosen objects, or the region's tiles and objects, as copy() would take them. */
    void deleteSelection();
    /**
     * The clipboard, its top left at the tile; the tiles and objects that
     * would be past the level's edge, and the objects the level can't
     * take, are left out, and the status line says so. Its objects are
     * given new names, and their links to each other follow them. What's
     * pasted is then the region, or the objects chosen, to be moved into
     * place; a region moved gives back the tiles it was pasted over, and
     * takes only the pasted objects.
     * @return Whether anything was pasted.
     */
    bool paste(int tx, int ty);
    /**
     * Stamps, kept in the game's stamps/ (docs/engines/platformer/formats/stamp.md):
     * what copy() would take, or with nothing chosen the clipboard,
     * saved under a name; one put on the clipboard, to be pasted as
     * Ctrl+V pastes; renamed; deleted. Each false, said why, when it can't
     * be done. A stamp whose tiles the tileset hasn't can't be taken.
     */
    ///@{
    bool saveAsStamp(const std::string &name);
    bool takeStamp(const std::string &name);
    bool renameStampTo(const std::string &from, const std::string &to);
    bool removeStamp(const std::string &name);
    /** The game's stamps by name, as the Stamps panel lists them. */
    std::vector<std::string> stamps() const;
    /** Whether the Stamps panel is shown (Ctrl+Shift+V). */
    bool stampsShown() const { return _panel == Panel::kStamps; }
    ///@}
    /**
     * Game.ini's enemy types, as the Game panel's Enemies page makes and
     * changes them: each a change to undo, saved with game.ini.
     */
    ///@{
    /** A new type that walks, as the walker does; false, said why, for a name it can't have or one taken. */
    bool addEnemyType(const std::string &name);
    /** Takes a type out; the levels' enemies of it are left for Check to show. */
    void deleteEnemyType(int index);
    /**
     * Sets a part as game.ini would have it. Changing how it moves, the
     * parts left at the old way's defaults take the new way's.
     * @return false for a part it hasn't, or a value the part can't have.
     */
    bool setEnemyTypePart(int index, const char *key, const std::string &value);
    ///@}
    /** Game.ini's weapons, as the Game panel's Weapons page makes and changes them, as enemy types are. */
    ///@{
    /** A new weapon, as the blaster fires; false, said why, for a name it can't have, one taken, or one too many. */
    bool addWeapon(const std::string &name);
    /** Takes a weapon out; the levels' pickups of it are left for Check to show. */
    void deleteWeapon(int index);
    /** Sets a part, or its label, as game.ini would have it. @return false for a value the part can't have. */
    bool setWeaponPart(int index, const char *key, const std::string &value);
    ///@}
    /** Game.ini's items, as the Game panel's Items page makes and changes them, as weapons are. */
    ///@{
    /** A new item, a bomb; false, said why, for a name it can't have, one taken, or one too many. */
    bool addItem(const std::string &name);
    /** Takes an item out; the levels' pickups of it, and doors that ask for it, are left for Check to show. */
    void deleteItem(int index);
    /** Sets a part, or its label, as game.ini would have it. @return false for a value the part can't have. */
    bool setItemPart(int index, const char *key, const std::string &value);
    ///@}
    void resizeLevel(int w, int h, int dx, int dy);
    void undo();
    void redo();
    bool save();
    bool openLevel(const std::string &file);
    bool newLevel(const std::string &file, LevelKind kind);
    void playtest(bool fromMouse);
    /** The game's levels and maps whose names it can use, as the episode's folder has them. */
    std::vector<std::string> levelFiles() const;
    /**
     * The episode whose levels are edited, by its place in game.ini's; -1
     * in a game without episodes. Its folder is the one levels are opened,
     * made, listed and tried in, and Check opens a problem of another's in it.
     */
    int episode() const { return _episode; }
    /**
     * Edits another episode's levels: its first level opened (else its
     * folder's first, else a new one), the folder made if it isn't there.
     * The open level must have no changes not saved.
     * @return Whether it was done; the status line says why not.
     */
    bool openEpisode(int episode);
    /**
     * Adds an episode to game.ini, and saves it: the id, the title
     * "Episode <n>", its own folder in levels/ named by the id with a new
     * level in it, its first; by the id and a number, where another
     * episode's folder has the id's name in any case. A game without episodes gets two, its own
     * levels the first's, "Episode 1", id `episode1`, so that what's made
     * so far, its saves and scores, stay as they are. game.ini must have no
     * changes not saved. The new one is opened.
     * @return Whether it was done; the status line says why not.
     */
    bool newEpisode(const std::string &id);
    /** Takes an episode out of game.ini, and saves it; its folder and levels are left. */
    bool deleteEpisode(int episode);
    /** The level a new game of the episode edited starts in: its own start, else game.ini's. */
    std::string firstLevel() const;
    /**
     * Gives a level a new file name, and every name of it in the game the
     * new one: game.ini's start, levels' next, entrances', gates' and
     * exits' levels, gates' Also Needs, and the saved games' places, done
     * levels and goal items. The open level and game.ini must have no
     * changes not saved.
     * @return Whether it was done; the status line says why not.
     */
    bool renameLevel(const std::string &from, const std::string &to);
    /** Copies a level to a new file, as it's saved, and stays in the level open. */
    bool duplicateLevel(const std::string &from, const std::string &to);
    /**
     * Deletes a level's file, but not the first level of any episode of its folder; what names it is left as it is,
     * for Check to show.
     */
    bool deleteLevel(const std::string &file);
    /** The places in the game that name a level, as "<file>: <what>", game.ini's first. */
    std::vector<std::string> levelReferences(const std::string &file) const;
    /** The level the Open panel's Rename, Duplicate and Delete are for: the one right-clicked, else the open one. */
    const std::string &fileChosen() const { return _fileChosen.empty() ? _file : _fileChosen; }
    /** The question asked in the box over the rest, waiting for a choice; empty when none is. */
    const std::string &question() const { return _choices.empty() ? kNoQuestion : _confirmText; }
    /** Takes the question's choice with that label, as its button does. @return Whether it has one. */
    bool answer(const std::string &choice);
    /** The sounds and music, for the tests. */
    const SoundPlayer &sounds() const { return _sounds; }
    ///@}

    /** What the Pixels panel's left button does on the picture. */
    enum class PixelTool { kPencil, kFill, kPicker, kHandle, kLine, kBox, kEllipse, kSelect };
    /**
     * The Pixels panel: a tile's or a sprite frame's picture drawn over the
     * level, zoomed, pixel by pixel. What's drawn is in the game's art at
     * once, the level and the panels showing it, and saved with the rest; a
     * frame of the engine's is the game's own once it's drawn on
     * (docs/engines/platformer/systems/editor.md#the-pixels-panel).
     * @return Whether it's open on it: not for tile 0, always empty, or a frame neither art has.
     */
    ///@{
    bool editTilePixels(int tile);
    bool editFramePixels(const std::string &frame);
    ///@}
    /** Closes the Pixels panel, back to the palette. */
    void closePixels();
    /** Whether the Pixels panel is open, and what it's drawing on. */
    ///@{
    bool drawingPixels() const { return _panel == Panel::kPixels; }
    const PixelTarget &pixelTarget() const { return _pixTarget; }
    ///@}
    /** The picture being drawn, as it is now, and a frame's handle. */
    ///@{
    const image::Image &pixels() const { return _pixels; }
    std::pair<int, int> pixelHandle() const { return {_pixHandleX, _pixHandleY}; }
    ///@}
    /** The tool, and the colour it draws with: clear (alpha 0) to rub out. */
    ///@{
    PixelTool pixelTool() const { return _pixTool; }
    void setPixelTool(PixelTool tool);
    Rgba pixelColour() const { return _pixColour; }
    void setPixelColour(Rgba colour);
    ///@}
    /**
     * The tool on a pixel of the picture: the right button draws clear, or
     * picks as the left does. `first`: the button has just gone down; each
     * press and what it's held for is one step to undo.
     */
    void pixelClick(int px, int py, bool right, bool first);
    /** Whether the Box and the Ellipse draw their insides too. */
    ///@{
    bool pixelFilled() const { return _pixFilled; }
    void setPixelFilled(bool filled) { _pixFilled = filled; }
    ///@}
    /**
     * The pixels chosen with the Select tool, kept on the picture: what
     * Flip, Turn, copying and Delete take, the whole picture where there's
     * none. It stays as the panel goes to another tile or frame.
     */
    ///@{
    const std::optional<Region> &pixelSelection() const { return _pixSelection; }
    void selectPixels(const Region &region);
    void dropPixelSelection() { _pixSelection.reset(); }
    ///@}
    /**
     * Ctrl+C, X and V: the selection, or the whole picture, copied (cut
     * leaving it clear), and pasted with its top left at the pixel under the
     * mouse, else the selection's, else the picture's, clear pixels and all,
     * clipped; what's pasted is then the selection. Kept while the editor's
     * open, from tile to tile and frame to frame.
     */
    ///@{
    void copyPixels();
    void cutPixels();
    void pastePixels();
    const image::Image &pixelClip() const { return _pixClip; }
    ///@}
    /** Makes the selection, or the whole picture, clear: a step of its own. */
    void clearPixels();
    /**
     * Turns the selection, or the picture, round left to right (Flip), or a
     * quarter round clockwise (Turn), each a step of its own. The whole of a
     * frame turned is its height wide; its handle goes round with it.
     */
    ///@{
    void flipPixels();
    void turnPixels();
    ///@}
    /**
     * Adds a row of tiles to tiles.png, all clear, after the last: as many
     * as it is wide, up to the 4096 tiles a game has, and opens the first.
     * Their settings are none; the other tiles, tiles.ini and its groups are
     * as they were. A step of the panel's undo, which can't go back past it
     * once the tiles are saved, nor while the level, a tile's settings or a
     * group has one of them.
     * @return Whether it was made taller.
     */
    bool addTiles();
    /** Makes a frame's picture another size, its top left kept, the rest clear: false for a tile, or no size. */
    bool resizeFrame(int w, int h);
    /** Moves a frame's handle, from its top left. */
    void setFrameHandle(int x, int y);
    /** The Pixels panel's own undo and redo, which Ctrl+Z and Ctrl+Y are while it's open. */
    ///@{
    void undoPixels();
    void redoPixels();
    const PixelHistory &pixelHistory() const { return _pixHistory; }
    ///@}
    /** Where the picture is drawn on the screen, in its pixels, and how many of them a pixel of it takes. */
    ///@{
    Region pixelBox() const;
    int pixelZoom() const;
    ///@}
    /** Whether tiles.png's or sprites.png's pictures have been drawn on and not saved. */
    ///@{
    bool tilePixelsDirty() const { return _tilePixelsDirty; }
    bool spritesDirty() const { return _spritesDirty; }
    ///@}

    /** The game's texts, beside game.ini: story.txt, ending.txt and readme.txt. */
    enum class GameText { kStory, kEnding, kReadme };
    /** How many there are. */
    static constexpr int kGameTexts = 3;
    /** The most bytes of one the editor takes, as much as the game reads. */
    static constexpr size_t kMaxGameText = size_t(1) << 20;
    /** A text's file name. */
    static const char *gameTextFile(GameText which);
    /**
     * The Texts panel: one of the texts typed over the level, under it the
     * game's screen showing the page the cursor is on as the game will
     * (docs/engines/platformer/systems/editor.md#the-texts-panel). It's
     * saved with the rest; Check reads it as it is here.
     * @return Whether it's open on it: not for a file too long, or one that couldn't be read.
     */
    bool editText(GameText which);
    /** Whether the Texts panel is open, and on which text. */
    ///@{
    bool editingTexts() const { return _panel == Panel::kTexts; }
    GameText textShown() const { return _textShown; }
    ///@}
    /** A text as it's typed now, and its cursor. */
    const TextEdit &gameText(GameText which) const { return _texts[size_t(which)].edit; }
    /** Whether a text, or any, has changes not saved. */
    ///@{
    bool textDirty(GameText which) const;
    bool textsDirty() const;
    ///@}
    /** The page of the text shown that the game's screen under it shows, from 0. */
    int previewPage() const;
    /**
     * Whether the preview holds the page's motion at its end, or plays it
     * round from when the page was first shown (the panel's Motion).
     */
    ///@{
    bool motionStill() const { return _motionStill; }
    void setMotionStill(bool still) { _motionStill = still; }
    ///@}
    /** The game's screen under the text, as last drawn; the size of the game's for the target's Screen Shape. */
    const Surface &textPreview() const { return _preview; }
    /** What's wrong with the text shown, as Check says it: lines the game can't follow, pictures it can't show. */
    std::vector<std::string> textProblems() const;

private:
    static inline const std::string kNoQuestion;
    enum class Panel { kPalette, kLevel, kGame, kOpen, kCheck, kView, kArt, kGroups, kPixels, kTexts, kStamps };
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
        TextEdit edit;
        std::string label;
        bool active = false;
        bool box = false; // a long text, typed in a box over the level
        int top = 0;      // the box's lines, or the status line's characters, scrolled past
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
    static constexpr int kBoxColumns = 48;   // the long text box's lines, as typed
    static constexpr int kTextsColumns = 74; // the Texts panel's

    // Input.
    void handle(const Event &ev);
    void key(const Event &ev);
    void mouseDown(const Event &ev);
    void mouseMove(const Event &ev);
    void mouseUp(const Event &ev);
    void wheel(const Event &ev);
    void mapClick(int tx, int ty, bool right, bool first);
    void objectClick(int tx, int ty, bool right, bool first);
    void selectClick(int tx, int ty, bool right, bool first);
    void dragEnded(int tx, int ty, bool right);
    bool toTile(int sx, int sy, int &tx, int &ty) const;
    int paletteRows() const;
    int paletteCell(int sx, int sy) const;
    void pan(int dx, int dy);
    void zoomBy(int by);
    // The zoom as the screen's pixels to the level's, and what's shown at it.
    int zoomOut() const;
    int zoomIn() const;
    int toScreen(int levelPixels) const;
    int toLevel(int screenPixels) const;
    int viewW() const; // in the level's pixels
    int viewH() const;
    // The minimap: its place on the screen, or nothing when it isn't shown; and the view moved to a point of it.
    std::optional<Region> minimapBox() const;
    void minimapTo(int sx, int sy);
    void computeTileColours();
    void scrollPanel(int by); // the Open panel's rows or Check's problems; the palette's rows otherwise

    // Editing.
    Plane plane() const;
    void eraseTile(int tx, int ty);
    uint16_t brushAt(int x, int y, int fromX, int fromY) const;
    const TileGroup *groupBrush() const; // null when the brush is tiles
    // What's painted with the group brush (a tile of 0 erases), and its neighbours picked again, as one change.
    void autoPaint(const std::vector<PlacedTile> &painted);
    std::string groupName(const std::string &typed); // empty, said on the status line, when it can't be one
    void pickBrush(int x0, int y0, int x1, int y1);
    void setArea(int index, int w, int h);
    std::string nextId(const std::string &type) const;
    int objectAt(int tx, int ty) const;
    std::vector<int> objectsIn(const Region &region) const; // those whose tile is in it
    bool isChosen(int index) const;
    // The region's tiles and objects, or the chosen objects, taken hold of at a tile and dragged to another.
    void beginMove(int tx, int ty);
    void moveTo(int tx, int ty);
    void markRegion(std::optional<Region> region); // newly marked: it covers empty tiles, and carries what's in it
    std::vector<int> regionObjects() const;        // the objects that go with the region
    void pasteHere();                              // at the mouse; at the view's top left when it isn't over the level
    std::optional<Stamp> selectionStamp();         // what copy() takes; none, said why, when there's nothing
    void askSaveStamp();                           // a name typed, for the selection or the clipboard
    void askRenameStamp(const std::string &name);
    void askDeleteStamp(const std::string &name);
    void readStamps(); // the Stamps panel's list, from the files
    void drawStamps(int x, int y, int w, int h);
    std::string clipText() const;
    // The properties every chosen object takes alike, its name aside.
    std::vector<const PropSpec *> sharedProps() const;
    void edit(Part part = Part::kLevel);                              // before each change, for undo: what it's to
    void renameLinks(const std::string &from, const std::string &to); // the links in the level to an object renamed
    void askArrivals(const std::string &from, const std::string &to); // and the exits elsewhere that arrive at it
    void takeStep();                                                  // the change under way, a step of its own
    void undone(Parts changed);                                       // after an undo or a redo
    void keepBrushGroup(const std::string &name); // the group brush found again by its name after an undo or a redo
    bool &dirtyFlag(Part part);
    void newStroke(); // what a held button does next is a step of its own: after an undo, a paste, a delete

    // Files.
    std::string levelsFolderName() const; // the episode's: "levels", "levels/two"
    std::filesystem::path levelsDir() const;
    std::filesystem::path levelPath(const std::string &file) const;
    // A folder's files with the extension ("" for the game's own folder), sorted: all of them, or those
    // named as the game takes them (plainFileName), the only ones offered.
    std::vector<std::string> allFiles(const char *folder, const char *extension) const;
    std::vector<std::string> gameFiles(const char *folder, const char *extension) const;
    std::vector<std::string> musicFiles() const; // of every kind the game plays
    bool saveTiles();
    bool saveSprites();
    // The game's art read again after a save, what's not saved kept as it's been made.
    // @return Whether what was saved reads back as it was.
    bool readArtBack(bool tilesSaved, bool spritesSaved);
    bool parseTileNumbers(const std::string &text, std::vector<uint16_t> &out);  // said on the status line if not
    bool parseLetters(const std::string &text, std::vector<TileCondition> &out); // the same
    bool saveAs(const std::string &file);
    // A level's file name as typed, with .lvl, if the game can use it; empty, said on the status line, if not.
    std::string newFileName(const std::string &typed);
    // The Open panel's Rename, Duplicate and Delete, asking first: about changes not saved, then what they'll do.
    bool unsavedFirst(const std::function<void()> &then);
    void askRename(const std::string &file);
    void askDuplicate(const std::string &file);
    void askDelete(const std::string &file);
    void askEpisode(int episode); // to edit it, saving first
    void askNewEpisode();
    void askDeleteEpisode();

    // Panels, questions and typing.
    void showPanel(Panel panel);
    void checkNow();
    void goToProblem(const Problem &problem);
    void showProblem(const Problem &problem);
    void askLeave();
    // `then` is done once the level is open.
    void askOpen(const std::string &file, const std::function<void()> &then = {});
    void askNew(const std::string &file, LevelKind kind);
    void confirm(const std::string &text, std::vector<Choice> choices);
    void choose(size_t index);
    void leave(Result result);
    // `box`: a long text, of several lines.
    void typeInto(const std::string &label, const std::string &text, std::function<void(const std::string &)> commit,
                  bool box = false);
    void fieldKey(const Event &ev);
    void endField();
    // Typing's keys for any text (editor_texts.cpp): those that move the cursor, Shift selecting as it goes, and
    // Ctrl+A; whether it was one. `rows`: what PgUp and PgDn move.
    bool moveKey(TextEdit &t, const Event &ev, int columns, int rows);
    // A click or drag over a text's box, its first line shown at (x, y): the cursor there, Shift or a drag
    // selecting to it, a double click the word.
    void pointText(TextEdit &t, int columns, int top, int x, int y, const Event &ev, bool drag);
    void copyText(const std::string &text);
    std::string pastedText();
    // Ctrl+F's search: the text it's in (the box's, or the Texts panel's), and finding the next or the one before.
    TextEdit *findIn();
    void openFind();
    void findKey(const Event &ev);
    void findNext(bool back);
    Region boxText() const; // where the sign's box's lines are, in the screen's pixels
    int boxRows() const;    // how many of them it shows
    // Behind a line of a text drawn at (x, y), what's selected of it.
    void drawSelected(const TextEdit &t, int columns, int line, int x, int y);
    void message(const std::string &text) { _status = text; }

    // The Pixels panel (editor_pixels.cpp).
    bool openPixels(const PixelTarget &target);
    PixelState pixelState() const;                       // what's drawn now, as undo keeps it
    PixelState stateOf(const PixelTarget &target) const; // as the art has it
    // The frame a game's enemy type's frame the art hasn't is begun from: its look's; empty for any other frame.
    std::string enemyFrameBase(const std::string &frame) const;
    void setPixelState(const PixelState &state);
    void pixelsChanged();    // what's drawn put into the art, and marked to save
    void stepPixels(int by); // to the next tile or frame
    bool pixelKey(const Event &ev);
    void setTilesHeight(const PixelState &state); // tiles.png as tall as a step that grew it had it
    std::string newTilesUsed(int first) const;    // why a growth can't be undone, the tiles from `first` in use
    bool selectionOr(Region &out) const;          // the selection on the picture, else the whole of it
    bool toPixel(int sx, int sy, int &px, int &py) const;
    void pixelMouse(int sx, int sy, bool right, bool first);
    void drawPixels();
    void drawPixelPanel(int x, int y, int w, int h);

    // The Texts panel (editor_texts.cpp).
    struct TextFile {
        TextEdit edit;
        std::string saved;    // as its file has it, line breaks as \n; empty when there's none
        bool readable = true; // false: too long, or it couldn't be read, so it isn't offered for typing
        std::string problem;  // why not
        // What undo goes back to, and redo on to: the text and its cursor.
        std::vector<std::pair<std::string, size_t>> undo;
        std::vector<std::pair<std::string, size_t>> redo;
        int run = 0; // the last undo step's kind, typing (1) or deleting (2), which go on in one step; 0 for others
        int top = 0; // its lines scrolled past
    };
    TextFile &shownText() { return _texts[size_t(_textShown)]; }
    int textRows() const { return _textShown == GameText::kReadme ? 28 : 12; } // shown at a time, over the preview
    void readTexts();
    bool saveTexts();
    bool textKey(const Event &ev); // whether it was the text's
    // A change to the text shown, an undo step of its own unless it goes on a run of the same `run` (and isn't
    // `fresh`: what's typed over a selection begins a run).
    void changeText(int run, const std::function<void(TextEdit &)> &change, bool fresh = false);
    void textType(const std::string &typed);
    void undoText();
    void redoText();
    void textMouse(const Event &ev, bool drag);
    void textCursorMoved(); // the preview follows the cursor
    void insertTextLine(const std::string &line);
    void drawTexts();
    void drawTextsPanel(int x, int y, int w, int h);
    void syncTextInput(); // the system's text input on while a field or the Texts panel takes typing
    // Whether Check's problem is of a line of the story or the ending, and which.
    bool textProblemAt(const Problem &problem, GameText &which, int &line) const;

    // Trying a level.
    int testAbilities() const; // the Ability bits it's tried with
    void startTest();
    void stopTest(const std::string &why);
    void recordDemo();
    std::string saveDemo(); // what's said of it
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
    void drawChosenProps(int x, int y, int w); // several chosen
    void drawRegionPanel(int x, int y, int w);
    void drawLevelProps(int x, int y, int w);
    int drawBackdropProps(int x, int y, int w, int layer);
    void drawGameProps(int x, int y, int w);
    int drawEnemyTypes(int x, int y, int w); // the Game panel's Enemies page
    int drawWeapons(int x, int y, int w);    // and its Weapons page
    int drawItems(int x, int y, int w);      // and its Items page
    int drawEpisodes(int x, int y, int w);   // and its Episodes page
    void drawOpen(int x, int y, int w, int h);
    void drawCheck(int x, int y, int w, int h);
    void drawView(int x, int y, int w);
    std::vector<Light> mapLights(int ox, int oy) const; // a dark level's on the map, at the view's place and zoom
    int drawEffectProps(int x, int y, int w);           // the Level panel's weather and darkness
    void drawArt(int x, int y, int w, int h);
    void drawGroups(int x, int y, int w, int h);
    void drawRule(int x, int y, int group, int rule); // its neighbours, a 3 x 3 grid of buttons, and its tile
    void drawBackdrop(int ox, int oy, int ts);
    void drawMinimap();
    void drawOverlays(int ox, int oy); // the screen frame, the reach and the ruler
    void drawTextBox();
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
    int _episode = -1;    // the episode edited, by its place in _project's
    Project _testProject; // the game as the episode tried plays it, which the trial's world holds
    Art _art;
    std::vector<std::string> _artProblems;
    SoundPlayer _sounds;
    ControlInput _input;
    Surface _screen;
    Surface _mapSurface;      // the level's part of the screen, drawn clipped to it
    Surface _backdropSurface; // the backdrop layers behind the view, in the level's pixels, as last drawn
    // The view, zoom, level's height, sky and layers they're for.
    std::optional<std::tuple<int, int, int, int, int, int, int, std::vector<Backdrop>>> _backdropFor;
    std::vector<Color> _tileColours; // each tile's, for the minimap

    Level _level;
    std::string _file;
    std::filesystem::path _commentsFrom; // while a level is saved under a new name: the file whose comments it keeps
    bool _dirty = false;
    bool _projectDirty = false;
    bool _tilesDirty = false;
    bool _overwriteTiles = false; // the maker said to save over tile files that couldn't be read, once
    EditHistory _history;
    bool _inStroke = false;    // a mouse button held on the level
    bool _strokeSaved = false; // the stroke's step is begun, and under way

    Layer _layer = Layer::kFront;
    Tool _tool = Tool::kDraw;
    Panel _panel = Panel::kPalette;
    std::vector<uint16_t> _brush = {1}; // _brushW x _brushH tiles, rows top first
    int _brushGroup = -1;               // the tile group painted with instead, by its place in the tiles' groups
    int _groupShown = 0;                // the Groups panel's group, and its rule
    int _ruleShown = 0;
    int _rulesTop = 0; // its rules scrolled past
    int _brushW = 1;
    int _brushH = 1;
    int _paletteTop = 0;   // rows scrolled past
    int _paletteFrom = -1; // a drag across the palette: where it began
    int _paletteTo = -1;
    int _tileShown = 1; // the tile whose settings are shown
    std::string _placing = "start";
    std::vector<int> _chosen; // in order, for binary_search
    bool _picking = false;    // the next object clicked is the chosen ones' link
    std::string _pickingKey;
    bool _grid = true;
    bool _objectsShown = true;
    bool _backShown = true;
    bool _frontShown = true;
    bool _backdropShown = true;
    bool _minimap = false;
    bool _frame = false;
    bool _effectsShown = false;
    bool _reachShown = false;
    bool _rulerOn = false;
    int _zoom = 3;          // of the zooms in editor.cpp, from the smallest: 200%
    uint64_t _revision = 0; // counted up with each change, undo and level opened, for what's worked out from them
    std::optional<std::tuple<int, int, uint64_t>> _reachFor; // the tile and revision _reachPaths are for
    std::vector<ReachPath> _reachPaths;
    std::optional<Region> _rulerLine; // from (x, y) to (x + w, y + h), in tiles
    bool _measuring = false;
    bool _minimapDrag = false;
    std::string _fileChosen; // the Open panel's, for Rename, Duplicate and Delete; empty: the open level
    int _artPage = 0;        // the Art panel's: sprite frames, sounds, music
    int _artTop = 0;         // its list's rows scrolled past
    std::string _artFrame;   // the frame, or the first of the animation, it shows
    PixelTarget _pixTarget;  // the Pixels panel's, and the picture as it's drawn
    image::Image _pixels;
    int _pixHandleX = 0;
    int _pixHandleY = 0;
    PixelTool _pixTool = PixelTool::kPencil;
    Rgba _pixColour = {255, 255, 255, 255};
    PixelHistory _pixHistory;
    bool _pixFilled = false;
    std::optional<Region> _pixSelection;
    image::Image _pixClip;
    image::Image _pixBefore; // a shape's picture as it was before it, drawn on afresh as the mouse moves
    int _pixFromX = 0;       // and where it's dragged from
    int _pixFromY = 0;
    int _tileSaves = 0;      // how many times the tiles have been saved
    bool _pixStroke = false; // the stroke's step is kept
    int _pixLastX = -1;      // the pixel it was last on
    int _pixLastY = -1;
    bool _tilePixelsDirty = false;
    bool _spritesDirty = false;
    bool _overwriteSprites = false; // the maker said to save over sprite files that couldn't be read, once
    int _viewX = 0;                 // the level's pixel at the top left of the view
    int _viewY = 0;
    int _openTop = 0;   // the Open panel's rows scrolled past
    int _checkTop = 0;  // Check's problems scrolled past
    int _panelPage = 1; // the Open panel's rows or Check's problems shown, as last drawn

    std::vector<Button> _buttons; // as last drawn
    Field _field;
    bool _boxDrag = false; // a drag selecting in the sign's box
    std::string _textClip; // what was copied of a text, for a system with no clipboard
    bool _finding = false; // Ctrl+F's search typed on the status line
    TextEdit _findEdit;    // what's typed to find
    std::string _findText; // what was last looked for, for F3
    bool _help = false;
    std::string _confirmText;
    std::vector<Choice> _choices;
    std::vector<Problem> _problems;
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
    int _grabX = 0; // where in the object it was taken hold of; moving several, the tile
    int _grabY = 0;
    bool _resizing = false;
    bool _dragged = false; // the mouse has left the tile it went down on
    int _toggleOnUp = -1;  // Shift pressed on this object: chosen or not once let go, unless an area was sized
    bool _marking = false; // a rectangle being dragged: the Select tool's, or a box of objects
    bool _moving = false;  // the region or the chosen objects being dragged
    Level _moveFrom;       // the level as it was when they were taken hold of
    std::optional<Region> _moveRegion;
    std::vector<uint16_t> _moveUnder; // _regionUnder, as it was then
    std::vector<int> _carried;        // the objects that go with them

    std::optional<Region> _region;
    // What the region's tiles lie over, a plane after the other, row by row, put back when it's moved off: empty
    // for empty tiles, as for a region newly marked; for one pasted, the tiles there before; for one moved, those
    // where it went.
    std::vector<uint16_t> _regionUnder;
    std::optional<std::vector<int>> _regionObjects; // the objects it carries, once pasted or moved; else those in it
    Level _clip;
    bool _clipTiles = false; // a region's, with both planes; else objects alone
    // The Stamps panel's: each stamp's name and its size or why it can't be pasted, as last read; the one chosen.
    std::vector<std::pair<std::string, std::string>> _stampList;
    std::string _stampChosen;

    std::optional<World> _test;
    Camera _testCamera;
    Surface _testScreen;
    std::string _testMessage;
    int _testPage = 0;          // the message's page shown
    bool _testFromSpot = false; // tried from the mouse, at (_testX, _testY), the world's units
    int _testX = 0;
    int _testY = 0;
    bool _recording = false;     // the trial's presses kept for a demo
    std::vector<DemoTick> _demo; // a tick each
    std::string _testNotice;     // said along the trial's foot in place of its keys
    int _testSkill = 1;
    bool _testFound = false; // tried with every ability the game gives, not only those it starts with
    int _backdrop = 0;       // the backdrop layer the Level panel shows, by its place in Level::backdrops
    int _gamePage = 0;       // which page of the Game panel's settings shows, as drawGameProps names them
    int _enemyShown = 0;     // the Enemies page's type, by its place in game.ini's
    int _weaponShown = 0;    // the Weapons page's, the same way
    int _itemShown = 0;      // and the Items page's
    int _enemyPage = 0;      // and its page of parts, as drawEnemyTypes names them
    uint64_t _testLast = 0;
    uint64_t _testBehind = 0; // sixtieths of a millisecond not yet ticked

    std::array<TextFile, kGameTexts> _texts;
    GameText _textShown = GameText::kStory;
    int _textPage = -1; // the preview's page, chosen in the panel; -1: the cursor's
    Surface _preview;
    bool _motionStill = false; // the preview's page held at its motion's end, not played
    StoryPage _motionFor;      // the page whose motion the preview plays, and since when on the clock
    uint64_t _motionFrom = 0;
    static constexpr int kMotionHold = 60; // ticks the preview holds a page's end before playing it again
    bool _textInput = false;               // as the system was last told

    bool _done = false;
    Result _result = Result::kQuit;
};

} // namespace reluva::platformer
