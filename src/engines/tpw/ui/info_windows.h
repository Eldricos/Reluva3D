// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "engines/tpw/options.h"
#include "engines/tpw/park/park.h"
#include "engines/tpw/ui/front_end.h"
#include "engines/tpw/ui/globe.h"
#include "engines/tpw/ui/object_names.h"
#include "engines/tpw/ui/park_windows.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tpw {

/**
 * The park's menus' windows of information: the visitors' statistics, a
 * visitor's window and their list, the attractions' list, the park's
 * statistics and awards, the Message Center, and the game's menu. See
 * docs/engines/tpw/games/simcoaster/systems/park-windows.md.
 */

/** Which visitors a tab shows: all, or a generation's. */
enum class VisitorGroup { kAll, kChildren, kAdults, kSeniors };

/** Visitor Statistics (UITEXT 376 to 385), as the recording shows it at 7:20. */
class VisitorStatsWindow {
public:
    enum class Control { kNone, kTab, kClose };
    void open() {
        _open = true;
        _group = VisitorGroup::kAll;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    bool _open = false;
    VisitorGroup _group = VisitorGroup::kAll;
    Control _over = Control::kNone;
};

/**
 * A visitor's window ("Visitor #{28}", UITEXT 658), as the recording
 * shows it at 9:30: their ratings and counts, what they're doing, and
 * the arrows to the visitors before and after them.
 */
class VisitorWindow {
public:
    enum class Control { kNone, kGoTo, kPrevious, kNext, kClose };
    void open(int visitor) {
        _open = true;
        _visitor = visitor;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    int visitor() const { return _visitor; }
    /** kChose when the camera's to go to them (the left button). */
    WindowResult handle(const Event &ev, const Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    int _visitor = 0;
    Control _over = Control::kNone;
};

/** List All Visitors: a tab a generation, their number, cash, time, rides, thought and happiness (366 to 371). */
class VisitorListWindow {
public:
    enum class Control { kNone, kTab, kRow, kOk, kClose };
    void open() {
        _open = true;
        _chosen = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** The visitor chosen: 0 for none. */
    int chosen() const { return _chosen; }
    WindowResult handle(const Event &ev, const Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    std::vector<int> listed(const Park &park) const;
    bool _open = false;
    VisitorGroup _group = VisitorGroup::kAll;
    int _chosen = 0;
    Control _over = Control::kNone;
};

/**
 * List All Attractions, as the second recording's: a tab a kind, its
 * kind's columns, a row an attraction with its track's add-ons under it,
 * a scrollbar; the row chosen's running cost, profit to date, level and
 * weather below. The tick opens the chosen one's window.
 */
class AttractionListWindow {
public:
    /** kTab takes the tab's place, 0 to 4, and kRow the row's on show. */
    enum class Control { kNone, kTab, kRow, kUp, kDown, kOk, kCancel, kClose };
    /** A row: its object, and the add-on's place among its own, −1 for the object itself. */
    struct Row {
        size_t object = 0;
        int addOn = -1;
    };
    void open() {
        _open = true;
        _chosen = -1;
        _first = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** The object chosen, by its place in the park's objects; −1 for none. */
    int chosen() const { return _chosen; }
    WindowResult handle(const Event &ev, const Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const ObjectNames &names) const;
    static ScreenRect placeOf(Control control, size_t index = 0);
    /** The tab's rows, in the park's order. */
    std::vector<Row> rows(const Park &park) const;

private:
    bool _open = false;
    size_t _tab = 0;
    int _chosen = -1;
    size_t _first = 0; // the row at the top, scrolled to
    Control _over = Control::kNone;
};

/**
 * Park Statistics (UITEXT 422), as the second recording's: the visitors in
 * the park and to date over a graph of the year, three years or twelve,
 * of the visitors in, their arrivals or the park's rating, a point a month.
 */
class ParkStatsWindow {
public:
    /** kSpan and kShow take their place, 0 to 2. */
    enum class Control { kNone, kSpan, kShow, kClose };
    void open() {
        _open = true;
        _span = 0;
        _shown = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control, size_t index = 0);
    /**
     * What the graph shows: the value at the span's start, then at each
     * month's end since, the last the latest; and how many months it spans.
     */
    static std::vector<int> points(const Park &park, size_t span, size_t shown, int &months);

private:
    bool _open = false;
    size_t _span = 0;  // 1 year, 3 or 12
    size_t _shown = 0; // the visitors in, the arrival rate, the rating
    Control _over = Control::kNone;
    size_t _overIndex = 0;
};

/**
 * Park Awards ("Park Awards - {20}", 452), as the second recording shows
 * it (`ch012` 14:32): the awards (453 to 460) four to a row, each held one
 * its rosette under its name, the others nothing; the one last won glowing
 * as the window first shows it.
 */
class AwardsWindow {
public:
    enum class Control { kNone, kClose, kCancel };
    /** Opened with the park's name, and the award last won, by its place in Park::Award, to glow (-1 none). */
    void open(std::string park, int newest = -1) {
        _open = true;
        _park = std::move(park);
        _newest = newest;
        _shownFor = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** The glow's pulse, by the screen's clock. */
    void advance(uint32_t ms) { _shownFor += ms; }
    WindowResult handle(const Event &ev);
    /** Draws it with the awards held, by their places in Park::Award. */
    void draw(Surface &screen, const WindowKit &kit, const std::array<bool, Park::kAwardCount> &held) const;
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    std::string _park;
    int _newest = -1;
    uint32_t _shownFor = 0; // since opened
    Control _over = Control::kNone;
};

/**
 * The Message Center (UITEXT 861), as the recording shows it at 20:10:
 * the messages received, newest first, with their dates; the one chosen
 * in full; deleting it. A message about a member of staff has a button
 * (`b_goto`) in its foot, as the second recording's wage demand
 * (`ch009` 0:41).
 */
class MessageCenterWindow {
public:
    /** A message as it was received, on a day of the park's. */
    struct Received {
        Park::Message message;
        uint32_t day = 0;
        bool read = false;
    };
    enum class Control { kNone, kRow, kDelete, kOk, kClose, kGoTo };
    void open() {
        _open = true;
        _chosen = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** kChose when the chosen message's button is clicked. */
    WindowResult handle(const Event &ev, std::vector<Received> &inbox);
    /** The message chosen; nullptr for none. */
    const Received *chosen(const std::vector<Received> &inbox) const {
        return _chosen < inbox.size() ? &inbox[inbox.size() - 1 - _chosen] : nullptr;
    }
    /** Draws the inbox, its chosen message to `player`, its dates as `date` writes a day. */
    void draw(Surface &screen, const WindowKit &kit, const std::vector<Received> &inbox, const std::string &player,
              const std::function<std::string(uint32_t)> &date) const;
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    bool _open = false;
    size_t _chosen = 0; // in the inbox as listed, newest first
    Control _over = Control::kNone;
};

/**
 * Activating a special ride, as the second recording's ("Special Ride:
 * <name>", UITEXT 116): its model turning; a row for each member of staff
 * its abilities need, with whoever's assigned; the golden tickets it
 * costs; "Activate Ride" (984) activates it once all's there.
 */
class ActivateRideWindow {
public:
    void open(size_t object, std::string name, const LoadedModel *model) {
        _open = true;
        _object = object;
        _name = std::move(name);
        _model = model;
        _clock = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    size_t object() const { return _object; }
    void advance(uint32_t ms) { _clock += ms; }
    /** kChose once it's activated. */
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const;
    /** The "Activate Ride" button. */
    static ScreenRect okRect();
    /** The red cross; the close button at the top does the same. */
    static ScreenRect cancelRect();
    static ScreenRect closeRect();

private:
    bool _open = false;
    size_t _object = 0;
    std::string _name;
    const LoadedModel *_model = nullptr;
    uint32_t _clock = 0;
    mutable soft3d::Rasterizer _rasterizer;
};

/**
 * The Park Map (UITEXT 852), as the second recording's (`ch007` 4:17,
 * `ch013` 43:04): the whole screen black but for the world's map picture
 * (`2dmap.tga`), and over it a bar (`ui/mapgizmo`) of three drop-downs,
 * what's drawn of the visitors, the staff and the attractions, with a pad
 * to move the map, zoom buttons and the cross. A click on the map takes
 * the camera there.
 */
class ParkMapWindow {
public:
    /**
     * The Park Map (852), or Visitor Opinion (854): the same map, opened
     * on the visitors' happiness and the attractions' ratings (guessed:
     * the recording never opens it).
     */
    enum class Mode { kPark, kOpinion };
    /** "Visitor Info"'s choices, in its list's order (UITEXT 473 to 477, and "None", 472). */
    enum class VisitorInfo { kHappiness, kSick, kHungry, kThirsty, kBored, kNone };
    /** "Staff To View"'s (478 to 483, 472). */
    enum class StaffView { kEngineers, kEntertainers, kGuards, kGardeners, kScientists, kJanitors, kNone };
    /** "Attraction Details"' (484 to 487, 472). */
    enum class AttractionDetails { kState, kOpinion, kUpgrade, kType, kNone };
    /** The drop-downs, left to right. */
    enum class List { kVisitors, kStaff, kAttractions };
    static constexpr size_t kLists = 3;
    enum class Control { kNone, kList, kItem, kLeft, kRight, kUp, kDown, kZoomIn, kZoomOut, kClose, kMap };
    /** A control's place; a list's by its index, an item of the open list's by its. */
    ScreenRect placeOf(Control control, size_t index = 0) const;
    /** Reads the world's map and the marks; without them it shows the bar on black. */
    void load(const SearchSet &files, const std::string &folder);
    /** Opens it on the defaults, as the recording's, or Visitor Opinion's; the camera's cell at the screen's middle. */
    void open(const Park::Cell &camera, Mode mode = Mode::kPark);
    Mode mode() const { return _mode; }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    VisitorInfo visitorInfo() const { return VisitorInfo(_chosen[size_t(List::kVisitors)]); }
    StaffView staffView() const { return StaffView(_chosen[size_t(List::kStaff)]); }
    AttractionDetails attractionDetails() const { return AttractionDetails(_chosen[size_t(List::kAttractions)]); }
    /** The drop-down open, if any. */
    std::optional<List> dropped() const { return _dropped; }
    /** kChose with the cell clicked in target(); kClosed by the cross. */
    WindowResult handle(const Event &ev);
    Park::Cell target() const { return _target; }
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    /** A point of the screen. */
    struct Spot {
        int x = 0;
        int y = 0;
    };
    /** Where a cell's middle is on the screen as the map's moved and zoomed, and the cell under a point. */
    Spot placeOf(const Park::Cell &cell) const;
    Park::Cell cellAt(int x, int y) const;
    /** The map picture's side on the screen, in pixels. */
    int mapSide() const { return _side; }

private:
    bool _open = false;
    Mode _mode = Mode::kPark;
    Park::Cell _target;
    std::array<size_t, kLists> _chosen{};
    std::optional<List> _dropped;
    int _lit = -1; // the open list's item under the mouse
    // Where the map picture's top left is on the screen, and its side.
    int _left = 0;
    int _top = 0;
    int _side = 0;
    int _zoom = 0; // zoomed in so many times
    image::Image _map;
    std::array<image::Image, Attractions::kKinds> _marks; // by Attractions::Kind
    // The marks: stars (one to five), upgrades (one, two), and the dots,
    // glows and signs, by kLayerMarks' order.
    std::array<image::Image, 5> _stars;
    std::array<image::Image, 2> _upgrades;
    std::array<image::Image, 4> _layerMarks;
};

/**
 * The Overview Map (853), to move between the worlds ("use the Overview
 * Map to move between Land of Invention and Polar Zone", MISSION_DESC 3),
 * as the second recording's (`ch013` 54:37): the front end's globe over
 * the whole screen, turned to a world; in a panel each world's
 * challenges won ("{5}: {22} of {23} challenges completed", UITEXT 491),
 * the one facing in red, and the current objective (492); a bar
 * (`ui/atmapgizmo`) naming the world under the mouse, or the one facing,
 * with arrows to turn the globe and the cross. Clicking another open
 * world goes there.
 */
class OverviewMapWindow {
public:
    /** A world as the player's file and the park stand, in the globe's order. */
    struct World {
        int theme = 0; // as Park numbers themes
        bool open = false;
        int won = 0; // its challenges won, of `challenges`
        int challenges = 0;
    };
    enum class Control { kNone, kTurnLeft, kTurnRight, kClose };
    static ScreenRect placeOf(Control control);
    /** Reads the front end's scene for the globe; without it the panel and bar show on black. */
    void load(const SearchSet &files);
    /** Opens it turned to the world the park's in; `objective` is the current objective's line. */
    void open(std::vector<World> worlds, int here, std::string objective);
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** kChose with the world clicked in chosen(): another, open. */
    WindowResult handle(const Event &ev);
    int chosen() const { return _chosen; }
    /** The world facing, by its place in the globe's order. */
    size_t facing() const { return _facing; }
    void draw(Surface &screen, const WindowKit &kit) const;

private:
    int worldAt(int x, int y) const;
    bool _open = false;
    std::vector<World> _worlds;
    int _here = -1;
    int _chosen = -1;
    size_t _facing = 0;
    int _hovered = -1; // the world under the mouse, by its place; −1 for none
    std::string _objective;
    bool _globeRead = false;
    FrontEndScene _scene;
    Globe _globe;
    mutable soft3d::Rasterizer _rasterizer;
};

/**
 * Save Game and Load Game (UITEXT 777, 778), as the second recording's
 * Save Game (`ch006` 3:21, `ch007` 1:56): the player's saves by name and
 * when they were written (779, 780); a field at the foot for the name, a
 * save clicked putting its own there; a name already used asked about
 * ("FILE ALREADY EXISTS", 781) in the dialog over it; one chosen deleted
 * once the player says yes ("Delete Savegame", 4, 5). Load Game, which no
 * recording opens, is laid out the same. See
 * docs/engines/tpw/games/simcoaster/systems/saving.md.
 */
class SaveLoadWindow {
public:
    enum class Mode { kSave, kLoad };
    /** A save as listed: its name, and when it was written. */
    struct Row {
        std::string name;
        std::string date;
    };
    enum class Control { kNone, kRow, kOk, kCancel, kClose, kDelete, kYes, kNo };
    void open(Mode mode, std::vector<Row> rows) {
        _open = true;
        _mode = mode;
        _rows = std::move(rows);
        _chosen = -1;
        _asking = Asking::kNone;
        _placeholder = mode == Mode::kSave;
        _typed.clear();
    }
    /** The saves again, after one's deleted: none chosen. */
    void setRows(std::vector<Row> rows) {
        _rows = std::move(rows);
        _chosen = -1;
    }
    /** Takes the save the player has said to delete: its row, or −1 for none. */
    int takeDelete() { return std::exchange(_toDelete, -1); }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    Mode mode() const { return _mode; }
    /** Whether a name can be typed now: saving, and nothing asked. */
    bool naming() const { return _open && _mode == Mode::kSave && _asking == Asking::kNone; }
    /**
     * Takes clicks and typing: kChose once a save's to be written (over
     * chosen(), or a new one, chosen() −1, named typed()) or loaded
     * (chosen()); kClosed on the cross.
     */
    WindowResult handle(const Event &ev);
    /** The save chosen, in the rows; −1 for a new one. */
    int chosen() const { return _chosen; }
    const std::string &typed() const { return _typed; }
    void draw(Surface &screen, const WindowKit &kit) const;
    /** Where a control is: a list row by its place. */
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    enum class Asking { kNone, kReplace, kDelete };
    WindowResult answer(bool yes);
    bool _open = false;
    Mode _mode = Mode::kSave;
    std::vector<Row> _rows;
    int _chosen = -1; // in _rows
    Asking _asking = Asking::kNone;
    bool _placeholder = false; // "New Save" in the field till something's typed
    int _toDelete = -1;
    std::string _typed;
    Control _over = Control::kNone;
    WindowKit::DialogControl _overDialog = WindowKit::DialogControl::kNone;
};

/**
 * Options (UITEXT 783): its Graphics, Sound and Game tabs (784 to 786),
 * laid out as the second recording shows the Graphics and Game tabs:
 * framed groups of ticks and sliders. What Reluva follows can be changed:
 * the three volumes, the game's speed, the advisor and the tip of the day;
 * the rest show as they are for Reluva, grey. See
 * docs/engines/tpw/games/simcoaster/systems/options.md.
 */
class OptionsWindow {
public:
    enum class Tab { kGraphics, kSound, kGame };
    enum class Control { kNone, kTab, kMinus, kPlus, kSlider, kAdvisor, kTipOfTheDay, kOk, kCancel, kClose };
    void open(const GameOptions &options) {
        _open = true;
        _options = _opened = options;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /**
     * kChose when an option's changed (options() has it), as also when the
     * cross puts back what it opened with; kClosed on the tick.
     */
    WindowResult handle(const Event &ev);
    const GameOptions &options() const { return _options; }
    Tab tab() const { return _tab; }
    void draw(Surface &screen, const WindowKit &kit) const;
    /** Where a control is on the tab shown: a tab by its place, a slider's parts by its number in the tab. */
    ScreenRect placeOf(Control control, size_t index = 0) const;

private:
    int *sliderValue(size_t slider);

    bool _open = false;
    Tab _tab = Tab::kSound;
    mutable Tab _shownTab = Tab::kSound;
    GameOptions _options;
    GameOptions _opened;
};

/**
 * The game's menu, over the park on Esc, as the recording shows it at
 * 4:20: Load Game, Save Game, Select A New Player, Go Online, Options,
  * Go to Coaster Design Kit, Resume Game, Quit Game. Loading, saving,
 * choosing a new player, the options, resuming and quitting work; going
 * online and the Coaster Design Kit are grey.
 */
class GameMenu {
public:
    enum class Choice { kNone, kResume, kQuit, kLoad, kSave, kOptions, kNewPlayer };
    void open() {
        _open = true;
        _over = -1;
        _asking = -1;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /**
     * Takes the mouse and Esc. Select A New Player and Quit Game ask first
     * (UITEXT 775, 773), their choice coming once the player says yes.
     */
    Choice handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit) const;
    /** An item's line, top to bottom. */
    static ScreenRect itemRect(size_t item);
    /** The question's yes (OK) and no (cancel) buttons. */
    static ScreenRect askRect(bool yes);

private:
    bool _open = false;
    int _over = -1;
    int _asking = -1; // the item whose question shows; −1 for none
};

} // namespace reluva::tpw
