// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/strata/app/canvas.h"
#include "engines/strata/app/content.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/editor/script_text.h"
#include "engines/strata/editor/shape_ops.h"
#include "engines/strata/editor/texture_ops.h"
#include "engines/strata/game/world.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/world/level.h"
#include "image/image.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::strata {

/** Every key of the editor and what it does, as its Help page lists them. */
const std::vector<std::pair<std::string, std::string>> &editorKeys();

/**
 * Strata's level editor: a map from above on a grid, its vertices,
 * walls, sectors and things picked and changed there or in a 3D view of
 * it, with their settings in a panel at the side, undo, checks and test
 * play (docs/engines/strata/systems/editor.md).
 */
class Editor {
public:
    /** What the editor wants of the engine. */
    enum class Request { kNone, kTestPlay, kGame, kQuit };

    Editor(System &sys, Content &content, Canvas &canvas);

    /** Opens a map of the project by name, or starts it new if there's no such map yet. */
    void open(const std::string &name);
    /** Whether a map is open. */
    bool hasMap() const { return !_mapName.empty(); }

    void event(const Event &e);
    void update(uint64_t millis);
    void draw(Surface &screen);

    Request request() const { return _request; }
    void clearRequest() { _request = Request::kNone; }
    /** Back from test play: the mouse as the editor has it. */
    void resume();

    /** The map for test play, its name, where to start it (from the 3D view's camera, or its start) and the skill. */
    ///@{
    const Level &level() const { return _level; }
    /**
     * The map as the 3D view shows it while doors and lifts set off there
     * (E) move: a copy, never saved; nullptr when nothing's been set off.
     */
    const Level *movingLevel() const { return _moving ? &_moving->level : nullptr; }
    const std::string &mapName() const { return _mapName; }
    std::optional<Camera> testFrom() const { return _testFrom; }
    int testSkill() const { return _testSkill; }
    ///@}
    /**
     * The skill F9 plays at and the map panel totals, and whether only the
     * things on it are drawn and can be picked, as the map panel sets them.
     */
    void setSkill(int skill, bool only);
    /** Whether the map has changes not saved. */
    bool unsaved() const { return _dirty || scriptUnsaved(); }

    /** A problem with the script being edited, on its line (0 for one on no line): for the script page. */
    struct ScriptProblem {
        int line = 0;
        std::string text;
        bool error = false; // the compiler's, with which the script doesn't run; else a warning against the map
    };
    /** Whether the script page is showing, and its text and problems: for tests. */
    ///@{
    bool scripting() const { return _scripting; }
    const edit::ScriptText &scriptText() const { return _script; }
    const std::vector<ScriptProblem> &scriptProblems() const { return _scriptProblems; }
    /** The completion's choices showing, and which is picked: none when it's closed. */
    const std::vector<std::string> &completions() const;
    int completionPicked() const { return _completionPick; }
    /** Where a place in the script is on screen, as the last frame drew it: the middle of its line's row. */
    std::pair<int, int> scriptScreenPlace(edit::TextPlace p) const;
    /** What the last checks (F5, a save or a test) found. */
    const std::vector<Problem> &problems() const { return _problems; }
    ///@}

    /** Saves the map to the project's maps folder. */
    Error save();
    /**
     * Renames a map of the project, as the Project popup does, and what
     * names it (edit::renameMap()), the open map's own copy and name
     * included: with no changes of its own, it's saved.
     */
    void renameMap(const std::string &from, const std::string &to);

    /** Where a point of the map is in the 2D view, as last drawn: for tests that click on the map. */
    Vec2 toScreen(Vec2 p) const;
    /** What the status line last said: for tests. */
    const std::string &statusText() const { return _status; }
    /** The centre of the panel field or button `label` the last frame drew, if it drew one: for tests. */
    std::optional<std::pair<int, int>> fieldAt(const std::string &label) const;
    /** The mode (0 vertices, 1 walls, 2 sectors, 3 things) and what's selected in it: for tests. */
    ///@{
    int modeIndex() const { return int(_mode); }
    const std::set<int> &selection() const { return _selection; }
    ///@}
    /** The lines of editorKeys() the Help page last drew, the first and one past the last: for tests. */
    std::pair<int, int> helpShown() const { return _helpShown; }

    /**
     * A picture drawn under the 2D map to trace over (a plan, a sketch),
     * from the project's tracing folder; kept for each map in the
     * folder's tracing.ini, not in the map.
     */
    struct Tracing {
        std::string file; // its name in the tracing folder; empty for none
        float left = 0;   // where its west edge is on the map
        float top = 0;    // and its north edge
        float scale = 1;  // map units to a pixel of it
        int opacity = 50; // percent
        bool shown = true;
    };
    /** The open map's tracing picture, as it's set. */
    const Tracing &tracing() const { return _tracing; }

private:
    enum class Mode { kVertices, kWalls, kSectors, kThings };
    enum class Tool { kSelect, kPolygon, kRectangle, kShape, kMeasure, kCut };
    enum class Popup { kNone, kTextures, kThings, kSpecials, kMapInfo, kMaps, kChecks, kHelp, kConfirm, kPrefabs };

    // A place on screen that does something when clicked, found again from the last frame drawn.
    struct Hit {
        int x;
        int y;
        int w;
        int h;
        std::function<void()> click;
        std::function<void(int)> wheel;
        std::string field = {}; // the panel field's or button's label, for the wheel's steps to merge and tests to find
    };
    // What undo goes back to: the map, without what rebuild() works out, and what was selected in it.
    struct Step {
        Level level;
        Mode mode = Mode::kSectors;
        std::set<int> selection;
    };
    // A line being typed into: a field of the panel or a popup.
    struct Typing {
        std::string label;
        std::string text;
        std::function<void(const std::string &)> apply;
    };
    struct Drag {
        bool active = false;
        bool moved = false;
        bool box = false; // a box being drawn to select what's in it
        Vec2 start;       // where it began, in the map
        Vec2 now;
        std::vector<int> vertices; // moved with it, and where each was
        std::vector<Vec2> vertexFrom;
        std::vector<int> things;
        std::vector<Vec2> thingFrom;
    };

    // editor.cpp: the map, changes, undo.
    void loadDefaults();
    // Before a change: what undo goes back to. A `nudge` names what it nudges ("floor 3"): the same nudge again
    // straight after, to the same selection, joins the step the first made.
    void change(const std::string &nudge = {});
    void unchange();        // after change(), for a change that didn't happen: the steps as they were
    void changed();         // after one: rebuilt, unsaved
    void forgetGonePicks(); // the 3D view's picks, if what they name is gone
    void undo();
    void redo();
    Step current();       // the map, taken for a step, with the mode and selection
    void restore(Step s); // back to a step: its map rebuilt, its mode and selection
    void setMode(Mode m);
    void select(int index, bool add);
    std::vector<int> selectedInOrder() const; // as clicked; any selected otherwise after, by number
    Vec2 onWall(Vec2 p) const;                // the corner or point of a wall near `p` (the Cut tool's ends)
    void splitAlong(Vec2 a, Vec2 b);
    void stairs(float step);
    void joinSelected();
    void clearSelection();
    void status(const std::string &text);
    void deleteSelection();
    void insertAtCursor();
    void finishPolygon();
    void runChecks();
    /** Whether the 3D view's pixel picked is a water's surface, which is drawn as its sector's floor or ceiling. */
    bool surfacePicked(const Pick &p) const;
    /** The map's script as its file has it now: it's edited outside the editor. */
    void rereadScript();
    void jumpTo(Vec2 at, float zoomTo = 0);
    void testPlay(bool fromCamera);
    void leave(Request then);
    edit::SectorStyle styleAt(Vec2 p) const;
    void copyProperties();
    void pasteProperties(bool everything); // the look (textures, a thing's kind), or every setting
    // Textures lined up from a side or across the walls selected, replaced in the map or the selection, and found.
    void alignFrom(edit::SideRef side, edit::Part part, bool matchY);
    void alignSelected(bool back, bool matchY);
    void replaceTexture(int from, bool inSelection); // kNone: the one to replace chosen first
    void selectUsing(bool sectors);
    // Sectors with what stands in them, or things, reshaped about the middle of the selection on the grid; sectors
    // joined to what they touch after, as a drop is.
    void reshape(const edit::Reshape &r);
    // The selected sectors' light, floor or ceiling spread evenly from the first clicked to the last.
    void grade(edit::Graded what);
    // What's like the first selected in `same` selected instead, in the same mode.
    void selectLike(edit::Same same);
    // What has the tag selected, in the mode it's found in first (the mode in use if it has any), and shown.
    void findTag(int tag);
    // A backup of map `map`: `which` is "auto" for the changes not saved, or 1 (the last save) to kBackupsKept.
    std::filesystem::path backupFile(const std::string &map, const std::string &which) const;
    void keepSaves();     // before a save: the file it replaces kept, the older ones moved down
    void backUp();        // the changes not saved, a while after the first of them
    void offerBackup();   // as a map opens: its changes not saved, if they're newer than its file
    void curveSelected(); // the walls selected bent by the panel's pieces and bulge
    void openScript();    // the script page, with the open map's script
    void closeScript();
    bool scriptUnsaved() const;
    Error saveScript();   // the script page's text to the map's .script, or the file taken away if it's empty
    void refreshScript(); // _scriptProblems, after the text changes
    void scriptEvent(const Event &e);
    void scriptKey(const Event &e);
    void scriptEdited(); // after any change to the text: its problems, the cursor in view, the completion
    void
    openCompletion(bool asked); // asked with Ctrl+Space, else as a word's typed: only if there's something to offer
    void acceptCompletion();
    void keepCursorInView();
    edit::TextPlace scriptPlaceAt(int x, int y) const;
    float scriptX(const std::string &line, int col) const;
    void drawScript();
    void loadTracing(); // the open map's tracing picture, from tracing.ini
    void saveTracing();
    bool readTracingImage(); // the picture's file, into _tracingImage; false with the reason on the status line
    void drawTracing();

    // editor_input.cpp: the mouse and the keys.
    void mouseDown(const Event &e);
    void mouseUp(const Event &e);
    void mouseMove(const Event &e);
    void keyDown(const Event &e);
    void key3D(const Event &e);
    /** Sets off in the 3D view what moves what's picked: its wall's special, or a special that works its sector. */
    void setOff(const Pick &p);
    /** Puts the 3D view's map back as it is, nothing moving. */
    void stopMoving();
    void popupKey(const Event &e);
    Vec2 toMap(float sx, float sy) const;
    /** `p` on the vertex near it, or else the grid; a vertex of `skip` (those being dragged) is never the one. */
    Vec2 snapped(Vec2 p, const std::vector<int> &skip = {}) const;
    int nearestVertex(Vec2 p, float pixels, const std::vector<int> &skip = {}) const;
    int nearestWall(Vec2 p, float pixels) const;
    /** Whether thing `t` is drawn and can be picked: with Only its things, only on the skill played at. */
    bool shown(const Thing &t) const;
    int nearestThing(Vec2 p, float pixels) const;
    int hovered() const;
    void boxSelect(Vec2 a, Vec2 b, bool add);
    void startDrag(Vec2 at);
    void cancelDrag(); // Escape mid-drag: everything back where it was
    bool inMapView(int x, int y) const;
    void move3D(float dt);

    // editor_panel.cpp: the toolbar, the panel and the popups.
    void drawToolbar();
    void drawPanel();
    void panelContents(); // drawPanel()'s, once
    void drawStatus();
    void drawPopup();
    void panelVertex(int &y);
    void panelWalls(int &y);
    void panelSectors(int &y);
    void panelThings(int &y);
    void panelMap(int &y);
    void panelShape(int &y); // turning, mirroring and scaling, for sectors and things
    void panelTracing(int &y);
    static constexpr float kMinTracingScale = 1.0f / 64; // map units to a pixel of the tracing picture
    static constexpr float kMaxTracingScale = 256;
    void heading(int &y, const std::string &text);
    void field(int &y, const std::string &label, const std::string &value, std::function<void()> click,
               std::function<void(int)> wheel = {});
    void textField(int &y, const std::string &label, const std::string &value,
                   const std::function<void(const std::string &)> &apply, std::function<void(int)> wheel = {});
    void toggle(int &y, const std::string &label, bool on, std::function<void()> flip);
    void buttonRow(int &y, const std::vector<std::pair<std::string, std::function<void()>>> &buttons);
    bool button(int x, int y, int w, int h, const std::string &label, std::function<void()> click, bool on = false);
    // With `missing`, also the textures no file provides that the map has, to find them by.
    void chooseTexture(std::function<void(int)> then, bool flats, std::string title = {}, bool missing = false);
    void chooseThing(std::function<void(const std::string &)> then);
    void chooseSpecial(std::function<void(const Special &)> then);
    void openMapInfo(); // the Map popup, its messages scrolled to the top
    void confirm(const std::string &text, std::function<void()> yes, std::function<void()> no);
    void startTyping(const std::string &label, const std::string &text, std::function<void(const std::string &)> apply);

    // editor_geometry.cpp: joining what's dropped to what it touches, copying and pasting sectors, prefabs.
    void joinDropped(const std::vector<int> &vertices);
    bool geometryKey(uint32_t k); // Ctrl+Shift and `k`, if it's one of these
    void copyGeometry();
    void pasteGeometry();
    bool pasteGeometryAt(Vec2 at);
    void openPrefabs();
    void savePrefab(const std::string &name);
    void insertPrefab(const std::string &name);

    // editor_draw.cpp: the map from above, and in 3D.
    void drawMap();
    void draw3D();
    void drawGrid();
    void drawThing(const Thing &t, bool selected, bool hover);

    // The layout, set as each frame is drawn: the screen's size, its height over 800, and the parts' sizes.
    int _w = 1280;
    int _h = 800;
    float _u = 1;
    int _toolbarH = 40;
    int _panelW = 340;
    int _statusH = 28;

    System &_sys;
    Content &_content;
    Canvas &_canvas;
    Renderer _renderer;
    Frame _frame;
    Request _request = Request::kNone;

    Level _level;
    std::string _mapName;
    bool _dirty = false;
    std::optional<uint64_t> _changedAt; // _now at the first change since the map was saved or backed up
    std::vector<Step> _undo;
    std::vector<Step> _redo;
    // What the last change() dropped, for unchange() to put back.
    std::vector<Step> _redoDropped;
    std::optional<Step> _oldestDropped;
    // The last change's nudge with its mode and selection, and when; and whether it joined the step before.
    std::string _lastNudge;
    uint64_t _lastNudgeAt = 0;
    bool _joined = false;
    // The panel field the wheel is turning, while it is: its change is a nudge of it.
    std::string _wheelField;

    Mode _mode = Mode::kSectors;
    Tool _tool = Tool::kSelect;
    bool _3d = false;
    // What the 3D view's doors and lifts move in: a copy of the map, with a game's world to move them as play
    // would, dropped at any change to the map, undo or leaving 3D.
    struct Moving {
        Level level;
        std::unique_ptr<World> world; // on `level`, which stays where it is for it
        uint64_t since = 0;           // _now when its first was set off
        uint64_t ticks = 0;           // the world's ticks since then
    };
    std::unique_ptr<Moving> _moving;
    std::set<int> _selection;
    std::vector<int> _clickOrder; // what select() was given, in order: some may since have been unselected
    std::vector<Vec2> _polygon;   // the corners of the sector being drawn
    // The Measure tool's line, from where it was pressed to where it's dragged or was let go; while measuring, the
    // button is still down.
    std::optional<std::pair<Vec2, Vec2>> _measure;
    bool _measuring = false;
    Drag _drag;
    bool _panning = false;
    float _panFromX = 0;
    float _panFromY = 0;
    Vec2 _panFromCentre;

    // The view from above: the map point at the middle of the map area, and screen pixels a map unit.
    Vec2 _centre;
    float _zoom = 0.5f;
    int _grid = 32;
    bool _snap = true;
    float _mouseX = 0;
    float _mouseY = 0;
    Vec2 _cursor; // the mouse in the map

    // The 3D view.
    Camera _camera;
    // Each thing's sector when the 3D view last drew it, by index: a hint, checked before it's used, so one gone
    // stale with an edit costs only the search it saves.
    std::vector<int> _thingSectors;
    bool _looking = false; // the right button held, turning the view
    Pick _pick;            // what's under the mouse
    Pick _picked;          // what was clicked
    bool _keys3D[6] = {};  // forward, back, left, right, up, down
    uint64_t _lastMillis = 0;

    // Settings new things are made with, and what Copy took.
    edit::SectorStyle _style;
    std::string _thingType = "grunt";
    struct Clipboard {
        bool sector = false;
        Sector sectorValue;
        bool wall = false;
        Wall wallValue;
        bool thing = false;
        Thing thingValue;
        int texture = kNone;
    } _clip;

    // Sectors copied with their walls and things (Ctrl+Shift+C), or a prefab, kept apart from the settings
    // copied; and what they are, for the Prefabs popup.
    Level _geometry;
    std::string _geometryName;

    std::vector<Problem> _problems;
    std::string _status;
    uint64_t _statusUntil = 0;
    uint64_t _now = 0;

    std::vector<Hit> _hits;     // from the last frame
    std::vector<Hit> _nextHits; // being made by this one
    std::optional<Typing> _typing;
    Popup _popup = Popup::kNone;
    std::string _filter; // typed to narrow a popup's list
    int _scroll = 0;     // a popup's list, scrolled
    // The panel's rows scrolled, for the selection it was scrolled for.
    int _panelScroll = 0;
    std::set<int> _panelFor;
    Mode _panelMode = Mode::kVertices;
    bool _flatsOnly = false;
    bool _listMissing = false;
    std::string _textureTitle; // the texture popup's, if not the usual
    std::function<void(int)> _onTexture;
    std::function<void(const std::string &)> _onThing;
    std::function<void(const Special &)> _onSpecial;
    std::string _confirmText;
    std::function<void()> _onYes;
    std::function<void()> _onNo;
    std::string _newMapName;

    std::optional<Camera> _testFrom;
    int _testSkill = kStandard; // F9 plays at it, and the map panel's totals are its
    bool _skillOnly = false;    // only the things on _testSkill are drawn and picked
    std::pair<int, int> _helpShown;
    int _shapeSides = 8;  // the shape tool's
    int _curvePieces = 8; // and Curve's
    float _curveBulge = 32;
    Tracing _tracing;
    bool _scripting = false;   // the script page showing, in place of the map
    bool _scriptInput = false; // text input turned on for it: popups turn it off
    edit::ScriptText _script;
    std::string _scriptFor; // the map whose script _script holds; empty when none's been read
    std::vector<ScriptProblem> _scriptProblems;
    int _scriptTop = 0;   // the first line shown
    int _scriptRows = 30; // how many lines the page showed, at the last frame
    int _scriptTextX = 0; // where the lines' text starts on screen, at the last frame
    int _scriptTextY = 0;
    int _scriptRowH = 20;
    bool _scriptDragging = false;
    bool _swallowText = false; // a key with Ctrl was the last event, so text coming now is its, not typed
    std::optional<edit::Completion> _completion;
    int _completionPick = 0;
    image::Image _tracingImage; // empty when there's none, or it can't be read
};

} // namespace reluva::strata
