// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/events.h"
#include "common/types.h"
#include "engines/tpw/formats/bf4.h"
#include "engines/tpw/formats/str.h"
#include "engines/tpw/park/park.h"
#include "engines/tpw/ui/hire_window.h"
#include "engines/tpw/ui/model_view.h"
#include "engines/tpw/ui/object_names.h"
#include "engines/tpw/ui/ui_model.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tpw {

/**
 * What the park's smaller windows share: the interface's pieces, its fonts
 * and strings, and ways to draw them. See
 * docs/engines/tpw/games/simcoaster/systems/staff.md#the-windows.
 */
class WindowKit {
public:
    /** Reads the models, the bars' picture, the fonts and UITEXT and THOUGHTS. */
    Error load(const SearchSet &files);

    /** A control's meshes, in the order the models name them. */
    static constexpr size_t kPlain = 0;
    static constexpr size_t kGreyed = 1;
    static constexpr size_t kLit = 2;

    /** A window's frame and its title. */
    void window(Surface &screen, const ScreenRect &r, const std::string &title) const;
    /**
     * A question over the window under it, as the Personnel File's and the
     * second recording's "FILE ALREADY EXISTS" (`ch007` 1:57): the screen
     * dimmed, the dialog's window, its title in white and its lines, blank
     * ones too, centred in dark blue; its tick, cross and close.
     * @param text the title, a blank line, then the question's lines
     * @param over the control the mouse is over, lit
     */
    enum class DialogControl { kNone, kYes, kNo, kClose };
    void dialog(Surface &screen, const std::string &text, DialogControl over) const;
    /** Which of the dialog's controls is at a point. */
    static DialogControl dialogControl(int x, int y);
    /** Where one of the dialog's controls is. */
    static ScreenRect dialogPlace(DialogControl control);
    /** A sunken frame, black within. */
    void frame(Surface &screen, const ScreenRect &r) const;
    /** The menus' see-through panel. */
    void panel(Surface &screen, const ScreenRect &r) const;
    /** A line in the titles' font. */
    void title(Surface &screen, int x, int y, const std::string &s, Color c) const;
    int titleWidth(const std::string &s) const;
    /** A day as the HUD's date shows it: "14.Jan.00". */
    std::string date(uint32_t day) const;
    /** A line of text, in the window's small font. */
    void text(Surface &screen, int x, int y, const std::string &s, Color c = Color{255, 255, 255}) const;
    int textWidth(const std::string &s) const;
    /**
     * Text broken into lines at its line breaks and between words to fit `width`, from (x, y).
     * @return the y below its last line
     */
    int paragraph(Surface &screen, int x, int y, int width, const std::string &s) const;
    /** The lines paragraph() breaks text into. */
    std::vector<std::string> wrap(const std::string &s, int width) const;
    /** A paragraph's lines' spacing. */
    static constexpr int kLineHeight = 12;
    /** A rating as a bar, 0 to 1: the stat bars' picture's red to green. */
    void bar(Surface &screen, int x, int y, int width, float level, int height = 8) const;
    /** A button: minus, plus, the door, fire, train, OK, cancel, close, the arrows, a window's menu. */
    enum class Button { kMinus, kPlus, kDoor, kFire, kTrain, kOk, kCancel, kClose, kLeft, kRight, kMenu };
    void button(Surface &screen, Button b, const ScreenRect &r, size_t state) const;
    /**
     * A column's header button with its label; greyed, as the game shows one
     * that does nothing now; chosen, as a tab or choice in use.
     */
    void header(Surface &screen, const ScreenRect &r, const std::string &label, bool greyed = false,
                bool chosen = false) const;
    /** A tab of the staff's kinds. */
    void staffTab(Surface &screen, Park::StaffKind kind, const ScreenRect &r, size_t state) const;
    /**
     * The tooltips of the buttons and tabs drawn since clearTips(), as
     * UIHELPTEXT has them ("Ok", "Fire employee", "Show engineers"): the
          * one at a point, the last drawn there, if any.
     */
    std::optional<uint32_t> tipAt(int x, int y) const;
    void clearTips() const { _tips.clear(); }
    /** Adds a tooltip of UIHELPTEXT's where something's drawn. */
    void addTip(const ScreenRect &r, uint32_t help) const { _tips.emplace_back(r, help); }

    /** UITEXT's string, with its parameters filled. */
    std::string ui(uint32_t index) const { return _ui.text(index); }
    std::string ui(uint32_t index, const std::map<int, std::string> &values) const;
    /** THOUGHTS.str's string. */
    std::string thought(uint32_t index) const { return _thoughts.text(index); }
    /** A kind of staff's name, as STAFF_TYPES.str has it: "Engineer". */
    std::string staffType(Park::StaffKind kind) const;
    /** What a member of staff is doing, as STAFFSTATES.str has it: "Resting". */
    std::string staffState(const Park::StaffMember &m) const;
    /** STAFFSTATES.str's line: 8 "Training". */
    std::string staffStateText(uint32_t index) const { return _staffStates.text(index); }
    /** TAG_SYSTEM.str's string, the park's messages, with its parameters filled. */
    std::string tag(uint32_t index, const std::map<int, std::string> &values = {}) const;
    /** A lender's name, LOANNAMES.str's: "Cash Unlimited". */
    std::string lender(int index) const { return _lenders.text(uint32_t(index)); }
    /** What a visitor's doing, as KIDSTATES.str has it: 6 "Doing nothing". */
    std::string kidState(uint32_t index, const std::map<int, std::string> &values = {}) const;
    /** One of the interface's other models (`ui/<name>.MD2`, read with the rest), a mesh of it. */
    void piece(Surface &screen, const std::string &name, size_t mesh, const ScreenRect &r) const;
    /** A line in the big menus' font (MENUBIG), and its width. */
    void menuText(Surface &screen, int x, int y, const std::string &s, Color c) const;
    int menuTextWidth(const std::string &s) const;
    /** A line in the small titles' font (TITLESMALL). */
    void smallTitle(Surface &screen, int x, int y, const std::string &s, Color c) const;
    int smallTitleWidth(const std::string &s) const;
    /** A rectangle filled with a colour. */
    static void fill(Surface &screen, const ScreenRect &r, Color c);
    /** The statistics windows' graph paper over r: ten rows, and `columns` columns numbered below it from 1. */
    void graphGrid(Surface &screen, const ScreenRect &r, int columns) const;
    /**
     * A line over graphGrid's paper, a point a month from its left edge,
     * `low` at its bottom and `high` at its top: each point but the first
     * marked, and the last's value by it.
     */
    void graphLine(Surface &screen, const ScreenRect &r, const std::vector<int> &values, int months, int low, int high,
                   Color c) const;
    /** Money as the windows show it: "$ 500", "-$ 500". */
    static std::string money(int amount);
    /** Whether an event is a left click. */
    static bool isClick(const Event &ev);
    /** The windows' list rows' height, and a chosen row's colour. */
    static constexpr int kRowHeight = 13;
    static constexpr Color kChosenRow{106, 125, 150};
    static constexpr Color kChosenLabel{24, 48, 104};
    /** A field's chosen text's ground, and its caret, as the Personnel File's. */
    static constexpr Color kFieldSelection{91, 144, 174};
    /** The president's letter on a mission done, OBJECTIVE_COMPLETE.str's, by the mission. */
    std::string objectiveLetter(int mission) const { return _objectiveLetters.text(uint32_t(mission)); }
    /** A park's message as it reads: its title; its text and lines, and the challenge it's about. */
    std::string messageTitle(const Park::Message &m) const;
    std::vector<std::string> messageText(const Park::Message &m) const;
    /** An ability's name, ABILITIES.str's: 10 "Water/Drainage". */
    std::string ability(int index) const { return _abilities.text(uint32_t(index)); }
    /** A challenge's title, CHALLENGE_TITLES.str's, by its number. */
    std::string challengeTitle(int number) const { return _challengeTitles.text(uint32_t(number)); }
    /** A world's name, THEMENAMES.str's, by the missions' theme number (Park::theme): 1 "Land of Invention". */
    std::string worldName(int theme) const { return _worlds.text(uint32_t(Park::themeName(theme))); }
    /** A mission's name, OPERATION.str's, by its number: 0 "Operation Expand!". */
    std::string operation(int mission) const { return _operations.text(uint32_t(mission)); }
    /** A shop's ingredient slider's label, INGREDIENT.str's, by its SpecialIngredient: 1 "Amount of fat". */
    std::string ingredient(int ingredient) const { return _ingredients.text(uint32_t(ingredient - 1)); }
    /** A rank, PROMOTIONLEVELS.str's: 1 "Assistant Manager". */
    std::string rank(int index) const { return _ranks.text(uint32_t(index)); }
    /** TOTD.str's: the tips of the day, 0 to 91, then the window's own words. */
    std::string totd(int index) const { return _totd.text(uint32_t(index)); }

private:
    mutable std::vector<std::pair<ScreenRect, uint32_t>> _tips; // where tipAt() looks
    LoadedModel _window;
    LoadedModel _dialog;
    LoadedModel _frame;
    LoadedModel _header;
    std::array<LoadedModel, 11> _buttons;
    std::array<LoadedModel, Park::kStaffKinds> _tabs;
    image::Image _bar;
    CharacterSet _characters;
    Font _titleFont;
    Font _font;
    StringTable _ui;
    StringTable _thoughts;
    StringTable _months;
    StringTable _staffTypes;
    StringTable _staffStates;
    StringTable _tags;
    StringTable _lenders;
    StringTable _ranks;
    StringTable _operations;
    StringTable _ingredients;
    StringTable _objectiveLetters;
    StringTable _kidStates;
    StringTable _worlds;
    StringTable _challengeTitles;
    StringTable _abilities;
    StringTable _totd;
    Font _menuFont;
    Font _smallTitleFont;
    Font _dialogFont;
    std::map<std::string, LoadedModel> _pieces;
    LoadedModel _panel;
};

/** What a click in one of these windows did. */
enum class WindowResult { kNone, kClosed, kChose };

/**
 * A right-click menu of an attraction, a member of staff, the gates or a
 * plant: its title and items (UITEXT's), at the point clicked, as the
 * recording's at 11:16.
 */
class PopupMenu {
public:
    /** Opens it; its items' parameters filled from `values` ({25}, the cost of another; {27}, a scrap value). */
    void open(std::string title, std::vector<uint32_t> items, int x, int y, std::map<int, std::string> values = {});
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** Greys an item that doesn't apply: shown, not chosen. */
    void setGreyed(size_t item) {
        _greyed.resize(_items.size());
        if (item < _greyed.size())
            _greyed[item] = true;
    }
    bool greyed(size_t item) const { return item < _greyed.size() && _greyed[item]; }
    /**
     * Takes a mouse event; a click on an item chooses it, one elsewhere
     * closes the menu, one on a greyed item does nothing.
     */
    WindowResult handle(const Event &ev);
    /** The item chosen, its string's number, and its place in the menu. */
    uint32_t chosen() const { return _chosen; }
    size_t chosenIndex() const { return _chosenIndex; }
    /** Shows an item as this text rather than its string, as an object's name. */
    void setLabel(size_t item, std::string label) {
        _labels.resize(_items.size());
        if (item < _labels.size())
            _labels[item] = std::move(label);
    }
    void draw(Surface &screen, const WindowKit &kit) const;
    /** An item's line, at 640 × 480. */
    ScreenRect itemRect(size_t item) const;

private:
    ScreenRect panel() const;
    bool _open = false;
    std::string _title;
    std::vector<uint32_t> _items;
    std::vector<std::string> _labels; // by item; empty for its string
    std::vector<bool> _greyed;        // by item
    std::map<int, std::string> _values;
    int _x = 0;
    int _y = 0;
    int _lit = -1;
    uint32_t _chosen = 0;
    size_t _chosenIndex = 0;
};

/**
 * An attraction's window, as the recording's at 11:18: its model turning,
 * its ratings and accounts, and its price, which − and + change; the door
 * opens and closes it.
 */
class AttractionWindow {
public:
    /**
     * Its controls: a ride's or shop's slider, kSpeed to kDuration and
     * kQuality to kIngredient, sets it where clicked, and its − and + step
     * it; kPrevious and kNext go to the one before or after of its kind;
     * kMenu, the notes button, opens its right-click menu.
     */
    enum class Control {
        kNone,
        kMinus,
        kPlus,
        kDoor,
        kOk,
        kClose,
        kSpeed,
        kCapacity,
        kDuration,
        kApplyAll,
        kCancel,
        kQuality,
        kPortion,
        kIngredient,
        kQualityMinus,
        kPortionMinus,
        kIngredientMinus,
        kQualityPlus,
        kPortionPlus,
        kIngredientPlus,
        kSpeedMinus,
        kCapacityMinus,
        kDurationMinus,
        kSpeedPlus,
        kCapacityPlus,
        kDurationPlus,
        kPrevious,
        kNext,
        kMenu
    };
    void open(const Park &park, size_t object, std::string name, const LoadedModel *model);
    /** Whether its notes button was clicked, once: the screen opens its menu there. */
    bool takeMenu() { return std::exchange(_menu, false); }
    /**
     * Whether its arrows were clicked, once: the screen opens the one
     * before or after of its kind.
     * @return -1 for the one before, 1 for the one after, 0 if neither
     */
    int takeStep() { return std::exchange(_step, 0); }
    /**
     * Whether its price and opening go to every attraction of its kind
     * too ("Apply settings to all shops of this type" and the like, UITEXT
     * 70 to 74): a shop's, sideshow's, toilet's or kiosk's tick box.
     */
    bool appliesToAll() const { return _applyAll; }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    size_t object() const { return _object; }
    /**
     * Takes a mouse event, changing the park's price and opening as clicked,
     * a ride's speed, capacity and duration and a shop's quality, portion
     * and ingredient where their sliders are clicked; the cross puts its
     * price and sliders back as they were opened.
     */
    WindowResult handle(const Event &ev, Park &park);
    void advance(uint32_t ms) { _clock += ms; }
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    /** @param photo a photo kiosk's window, smaller, its controls elsewhere */
    static ScreenRect placeOf(Control control, bool photo = false);

private:
    bool _open = false;
    size_t _object = 0;
    std::string _name;
    const LoadedModel *_model = nullptr;
    bool _photo = false;
    Control _over = Control::kNone;
    uint32_t _clock = 0;
    bool _applyAll = false;
    int _step = 0;
    bool _menu = false;
    bool shows(Control c, const Park &park) const;
    void drawShop(Surface &screen, const WindowKit &kit, const Park &park) const;
    void drawRide(Surface &screen, const WindowKit &kit, const Park &park) const;

    int _openedFare = 0;
    std::array<int, Park::kShopSettings> _openedShop{};
    std::array<int, Park::kRideSettings> _openedSettings{};
    mutable soft3d::Rasterizer _rasterizer;
};

/**
 * An info kiosk's window, as the second recording's: the attraction it
 * promotes, chosen in PromoteWindow; its door, notes button and arrows;
 * the tick box sending its promotion and opening to every kiosk; the
 * cross puts back the attraction it was promoting when it opened.
 */
class InfoKioskWindow {
public:
    enum class Control { kNone, kPromote, kDoor, kApplyAll, kOk, kCancel, kClose, kMenu, kPrevious, kNext };
    void open(const Park &park, size_t object, std::string name, const LoadedModel *model);
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    size_t object() const { return _object; }
    /** Whether its chooser was asked for, once: the screen opens PromoteWindow. */
    bool takeChoose() { return std::exchange(_choose, false); }
    /** Whether its notes button was clicked, once: the screen opens its menu there. */
    bool takeMenu() { return std::exchange(_menu, false); }
    /**
     * Whether its arrows were clicked, once.
     * @return -1 for the kiosk before, 1 for the one after, 0 if neither
     */
    int takeStep() { return std::exchange(_step, 0); }
    /** Has it promote an attraction, and every kiosk while ticked. */
    void promote(Park &park, int object) const;
    WindowResult handle(const Event &ev, Park &park);
    void advance(uint32_t ms) { _clock += ms; }
    /** @param promoted the name of the attraction it promotes */
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const std::string &promoted) const;
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    size_t _object = 0;
    std::string _name;
    const LoadedModel *_model = nullptr;
    Control _over = Control::kNone;
    uint32_t _clock = 0;
    bool _applyAll = false;
    bool _choose = false;
    bool _menu = false;
    int _step = 0;
    int _openedPromoted = -1;
    mutable soft3d::Rasterizer _rasterizer;
};

/**
 * "Select Attraction to Promote" (UITEXT 46), as the second recording's:
 * the park's rides, sideshows and shops on three tabs, by name.
 */
class PromoteWindow {
public:
    enum class Control { kNone, kTab, kRow, kOk, kCancel, kClose };
    /** An attraction to list: its place in the park's objects, and its shown name. */
    struct Entry {
        size_t object = 0;
        std::string name;
    };
    /** Opens on the tab of the one promoted now, chosen; −1 for none. */
    void open(const Park &park, std::vector<Entry> entries, int promoted);
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** The object chosen; −1 for none. */
    int chosen() const { return _chosen; }
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit) const;
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    std::vector<size_t> shown() const;
    bool _open = false;
    std::vector<Entry> _entries;
    std::vector<Attractions::Kind> _kinds;
    size_t _tab = 0;
    int _chosen = -1;
    Control _over = Control::kNone;
};

/**
 * The gates' window, titled with the park's name as the second
 * recording's ("CHRISTMAS Country", `ch013` 34:48): the park's entry
 * price, and the door opening and closing the park.
 */
class GateWindow {
public:
    enum class Control { kNone, kMinus, kPlus, kDoor, kOk, kClose };
    void open(std::string name) {
        _open = true;
        _name = std::move(name);
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    std::string _name;
    Control _over = Control::kNone;
};

/**
 * Tip of the Day (TOTD 93), as the second recording's (ch013 55:00): a
 * portrait, the tip centred in a black frame, "Disable Tip of the day" to
 * tick, Next for another and the cross. Each tip is chosen at random, its
 * portrait the president's or the advisor's. See
 * docs/engines/tpw/games/simcoaster/systems/park-windows.md#tip-of-the-day.
 */
class TipWindow {
public:
    enum class Control { kNone, kDisable, kNext, kCancel, kClose };
    /** The tips, TOTD 0 to 91. */
    static constexpr int kTips = 92;
    /** Opens on a tip; `seed` starts its random choices. */
    void open(uint32_t seed);
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** The tip shown, in TOTD. */
    int tip() const { return _tip; }
    /** Whether "Disable Tip of the day" is ticked: the screen turns the option off as the window closes. */
    bool disabled() const { return _disable; }
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit) const;
    static ScreenRect placeOf(Control control);

private:
    void pick();
    bool _open = false;
    bool _disable = false;
    int _tip = 0;
    size_t _portrait = 0; // in ui/mugshot
    uint32_t _random = 0;
    Control _over = Control::kNone;
};

/**
 * A member of staff's window, as the second recording's: their sprite
 * turning, their wage with − and +, their ratings, a bar for their
 * thought; the menu button opens the menu their right click does, the
 * arrows step through the others of their kind, the tick keeps the wage
 * and the cross puts it back.
 */
class StaffWindow {
public:
    enum class Control { kNone, kMinus, kPlus, kMenu, kPrevious, kNext, kOk, kCancel, kClose };
    void open(int staff, int wage) {
        _open = true;
        _staff = staff;
        _openedWage = wage;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    int staff() const { return _staff; }
    WindowResult handle(const Event &ev, Park &park);
    /** Whether the menu button was clicked, once: the screen opens the member's menu. */
    bool takeMenu() { return std::exchange(_menu, false); }
    void advance(uint32_t ms) { _clock += ms; }
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const;
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    int _staff = 0;
    int _openedWage = 0;
    bool _menu = false;
    Control _over = Control::kNone;
    uint32_t _clock = 0;
};

/**
 * "Select Ability To Learn" (UITEXT 705), as a member of staff goes for
 * training: the abilities their kind can learn, one chosen ("Ability",
 * 706); none for scientists and entertainers (711, 712), none yet for the
 * others (707 to 710); "EMPLOYEE ALREADY TRAINED" if it's theirs already
 * (714), or asked first if they'd lose another (715); with none to
 * learn, the tick sends them for the experience alone. Laid out by guess.
 * See docs/engines/tpw/games/simcoaster/systems/staff.md#training.
 */
class AbilityWindow {
public:
    enum class Control { kNone, kRow, kOk, kCancel };
    void open(int staff, Park::StaffKind kind, int held, std::vector<int> abilities) {
        _open = true;
        _staff = staff;
        _kind = kind;
        _held = held;
        _abilities = std::move(abilities);
        _chosen = -1;
        _note = 0;
        _asking = false;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    int staff() const { return _staff; }
    /** kChose once an ability's to be learnt: chosen(); kClosed on the cross. */
    WindowResult handle(const Event &ev);
    int chosen() const { return _chosen >= 0 ? _abilities[size_t(_chosen)] : 0; }
    void draw(Surface &screen, const WindowKit &kit) const;
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    bool _open = false;
    int _staff = 0;
    Park::StaffKind _kind = Park::StaffKind::kJanitor;
    int _held = 0;
    std::vector<int> _abilities;
    int _chosen = -1;
    uint32_t _note = 0;   // a line of UITEXT's shown: 714, or none
    bool _asking = false; // whether they're to lose the ability they have
};

/**
 * "Select An Employee" (UITEXT 695), as the second recording's: a tab
 * for each kind, those of the kind shown by name, ability, experience,
 * happiness and what they're doing (696 to 700); each clicked is chosen,
 * or not. It picks who clears the mission's obstacle (missions.md) and
 * who's sent for training (staff.md). See
 * docs/engines/tpw/games/simcoaster/systems/staff.md#the-windows.
 */
class EmployeeWindow {
public:
    enum class Control { kNone, kTab, kRow, kOk, kCancel, kClose };
    /** Those it offers, with their kinds; the first kind with anyone shown. */
    void open(std::vector<int> staff, std::vector<Park::StaffKind> kinds);
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** kChose on the tick, with chosen(); kClosed on the cross. */
    WindowResult handle(const Event &ev);
    const std::vector<int> &chosen() const { return _chosen; }
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const;
    /** A tab by kind, a row of those shown by its place, or a button. */
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    std::vector<int> shown() const;
    bool _open = false;
    std::vector<int> _staff;
    std::vector<Park::StaffKind> _kinds;
    Park::StaffKind _kind = Park::StaffKind::kEngineer;
    std::vector<int> _chosen;
};

/**
 * The staff listed by kind (List All Staff, "All Janitors"...), as the
 * second recording's: their experience, wage, ability, happiness and
 * energy; the one chosen's status, the kind's happiness and all the
 * staff's below. A row clicked is chosen, the tick opens its window.
 */
class StaffListWindow {
public:
    enum class Control { kNone, kTab, kRow, kOk, kCancel, kClose };
    void open(Park::StaffKind kind) {
        _open = true;
        _kind = kind;
        _chosen = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** The member chosen: 0 for none. */
    int chosen() const { return _chosen; }
    WindowResult handle(const Event &ev, const Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const;
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    std::vector<int> listed(const Park &park) const;
    bool _open = false;
    Park::StaffKind _kind = Park::StaffKind::kEngineer;
    int _chosen = 0;
    Control _over = Control::kNone;
    size_t _overIndex = 0;
};

/**
 * The Training Room (UITEXT 226), as the second recording's: a row for
 * each member of staff in training or on their way, their kind, what
 * they're to learn, chosen from a drop-down of what their kind can, how far
 * they are, and a cross calling them back; the button at the foot asks for
 * "Select An Employee" to send more.
 */
class TrainingWindow {
public:
    enum class Control { kNone, kArrow, kRecall, kChoice, kAdd, kCancel, kClose };
    /** The most rows shown: the recording's room is full at three. */
    static constexpr size_t kRows = 3;
    void open() {
        _open = true;
        _dropped = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev, Park &park);
    /** Whether the add button was clicked, once: the screen opens "Select An Employee". */
    bool takeAdd() { return std::exchange(_add, false); }
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const;
    /** A row's arrow or cross, or a choice of the drop-down, by its index. */
    static ScreenRect placeOf(Control control, size_t index = 0);
    /** Those in training or on their way, in the order of the staff. */
    static std::vector<int> trainees(const Park &park);

private:
    bool _open = false;
    int _dropped = 0; // whose drop-down's open, 0 for none
    bool _add = false;
};

/**
 * "Financial Controls For Staff" (UITEXT 260), as the second recording's:
 * how to adjust, then a box for each kind's wage, ticked to be changed,
 * its amount typed or stepped; the tick changes the ticked kinds.
 */
class StaffFinanceWindow {
public:
    /** kHow takes the adjustment's place, 0 to 2; kTick, kField, kMinus and kPlus a kind. */
    enum class Control { kNone, kHow, kTick, kField, kMinus, kPlus, kOk, kCancel, kClose };
    void open() {
        _open = true;
        _how = Park::Adjustment::kSetTo;
        _ticked.fill(false);
        _amounts.fill(std::nullopt);
        _field = -1;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** kChose once the tick has changed the wages; kClosed on the cross or Escape. */
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit) const;
    static ScreenRect placeOf(Control control, size_t index = 0);

private:
    bool _open = false;
    Park::Adjustment _how = Park::Adjustment::kSetTo;
    std::array<bool, Park::kStaffKinds> _ticked{};
    std::array<std::optional<int>, Park::kStaffKinds> _amounts{}; // none until one's typed or stepped
    int _field = -1;                                              // the kind typed for, -1 for none
    Control _over = Control::kNone;
    size_t _overIndex = 0;
};

/**
 * "Buy upgrade" (UITEXT 529), as the second recording's: what a ride can
 * have, its next level, a photo kiosk, its track's add-ons, by name and
 * price (12, 277); a row clicked is chosen, the tick buys it.
 */
class BuyUpgradeWindow {
public:
    enum class Control { kNone, kRow, kOk, kCancel, kClose };
    /** A row: its name, and its price, 0 for none shown. */
    struct Offer {
        std::string name;
        int price = 0;
    };
    void open(std::vector<Offer> offers) {
        _open = true;
        _offers = std::move(offers);
        _chosen = -1;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** kChose on the tick with a row chosen, with chosen(); kClosed on the cross. */
    WindowResult handle(const Event &ev);
    /** The row chosen, by its place; -1 for none. */
    int chosen() const { return _chosen; }
    void draw(Surface &screen, const WindowKit &kit) const;
    static ScreenRect placeOf(Control control, size_t row = 0);

private:
    bool _open = false;
    std::vector<Offer> _offers;
    int _chosen = -1;
};

/**
 * A wage demand (UITEXT 251 to 259), as the second recording's: who, what
 * they say, their numbers, the player's offer, which − and + change, and
 * how it's taken; refused, accept the demand or let them go. The cross
 * lets them go.
 */
class WageDemandWindow {
public:
    enum class Control { kNone, kMinus, kPlus, kOk, kCancel, kClose, kAccept, kLetGo };
    void open(int raise) {
        _open = true;
        _offer = raise;
        _answer = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const;
    void advance(uint32_t ms) { _clock += ms; }
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    int _offer = 0;
    uint32_t _answer = 0; // UITEXT's 255 to 257 once offered
    Control _over = Control::kNone;
    uint32_t _clock = 0;
};

/**
 * The Research Lab (UITEXT 285), as the recording's at 14:52: its two
 * projects, each with how far on, the days to go, what's left to spend
 * and its scientists, Edit Project and Cancel Project; Start New Project;
 * the work rate, which − and + change.
 */
class ResearchLabWindow {
public:
    enum class Control { kNone, kEdit, kCancel, kStart, kRateDown, kRateUp, kRate, kOk, kClose };
    void open() { _open = true; }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** What a click asks for beyond the lab itself: a project to choose, or one's staff to assign. */
    enum class Wants { kNothing, kChoose, kAssign };
    Wants handle(const Event &ev, Park &park);
    /** The slot an Edit Project or Start New Project was for. */
    size_t slot() const { return _slot; }
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &staffNames,
              const ObjectNames &names) const;
    static ScreenRect placeOf(Control control, size_t slot = 0);

private:
    bool _open = false;
    size_t _slot = 0;
    Control _over = Control::kNone;
    size_t _overSlot = 0;
};

/**
 * Choosing a project (UITEXT 307), as the recording's at 14:42: each
 * with its type, the consultant it needs, a bar of its time, and its
 * cost; the tick starts the one chosen.
 */
class ProjectWindow {
public:
    enum class Control { kNone, kRow, kOk, kCancel, kClose };
    void open(size_t slot) {
        _open = true;
        _slot = slot;
        _row = 0;
        _message = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const ObjectNames &names) const;
    static ScreenRect placeOf(Control control, size_t row = 0);

private:
    bool _open = false;
    size_t _slot = 0;
    size_t _row = 0;
    Control _over = Control::kNone;
    uint32_t _message = 0; // why the chosen can't be started, UITEXT's; 0 for none
};

/**
 * Assigning scientists to a project (UITEXT 321), as the second
 * recording's: those available and those assigned, with their
 * experience, a row chosen moved across by the arrows; its consultant, or
 * none needed; how many work on the other project, if any.
 */
class AssignWindow {
public:
    enum class Control { kNone, kAvailableRow, kAssignedRow, kAssign, kUnassign, kOk, kCancel, kClose };
    void open(size_t slot) {
        _open = true;
        _slot = slot;
        _chosen = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &staffNames,
              const ObjectNames &names) const;
    static ScreenRect placeOf(Control control, size_t row = 0);

private:
    std::vector<int> available(const Park &park) const;
    std::vector<int> assigned(const Park &park) const;
    bool _open = false;
    size_t _slot = 0;
    int _chosen = 0;
    Control _over = Control::kNone;
};

/** An attraction's financial summary (UITEXT 45, 170 to 178): last month's takings, costs and profit, and to date. */
class FinanceSummaryWindow {
public:
    void open(size_t object, std::string name) {
        _open = true;
        _object = object;
        _name = std::move(name);
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect okRect();

private:
    bool _open = false;
    size_t _object = 0;
    std::string _name;
};

/**
 * An attraction's Opinion Summary (UITEXT 429 to 451), as the second
 * recording's: this month's survey, its users' opinions of it, of its
 * price and why they were let down, its users and those who walked away;
 * the cross and the close button shut it.
 */
class OpinionWindow {
public:
    enum class Control { kNone, kClose, kCancel };
    void open(size_t object, std::string name) {
        _open = true;
        _object = object;
        _name = std::move(name);
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    size_t object() const { return _object; }
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    size_t _object = 0;
    std::string _name;
    Control _over = Control::kNone;
};

/**
 * Naming an attraction, a member of staff or the park, as the second
 * recording's Rename Item (`ch007` 2:19, `ch013` 32:01): the name as its
 * sign's two lines, a field each; the first's text chosen, so typing
 * replaces it; a field clicked, or Tab, to type in the other; the tick or
 * Return to keep it, the cross or the close to leave it as it was.
 */
class RenameWindow {
public:
    enum class Control { kNone, kFirst, kSecond, kOk, kCancel, kClose };
    void open(size_t object, const std::string &name) {
        start(name);
        _object = object;
        _staff = 0;
        _park = false;
    }
    /** Opens it on a member of staff's name, by their number. */
    void openStaff(int staff, const std::string &name) {
        start(name);
        _staff = staff;
        _park = false;
    }
    /** Opens it on the park's name. */
    void openPark(const std::string &name) {
        start(name);
        _staff = 0;
        _park = true;
    }
    /** Whether it names the park. */
    bool park() const { return _park; }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    size_t object() const { return _object; }
    /** The member of staff it names; 0 if it names an object. */
    int staff() const { return _staff; }
    /** The name as typed: its two lines, a space between. */
    std::string typed() const;
    /** Takes typing and clicks: kChose once the name's kept, kClosed when it's left. */
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit) const;
    static ScreenRect placeOf(Control control);
    /**
     * A name as a sign's two lines: split at its last space, a number at
     * its end kept with the word before ("InvenTiVe" / "World 2", "LAND
     * OF" / "Invention", as the recording's).
     */
    static std::array<std::string, 2> lines(const std::string &name);

private:
    void start(const std::string &name) {
        _open = true;
        _lines = lines(name);
        _field = 0;
        _chosenText = true;
        _over = Control::kNone;
    }
    bool _open = false;
    size_t _object = 0;
    int _staff = 0;
    bool _park = false;
    std::array<std::string, 2> _lines;
    size_t _field = 0;        // the field typed in
    bool _chosenText = false; // the field's text chosen, to be replaced
    Control _over = Control::kNone;
};

/**
 * Financial Statistics (UITEXT 386 to 402), as the third recording's: a
 * button and lamp for each of its twelve lines, from the bank balance to
 * the staff's wages, each shown or not; the lines shown graphed over the
 * year, three years or twelve, a point a month; last month in summary.
 */
class FinanceStatsWindow {
public:
    /** kSpan takes its place, 0 to 2; kLine its line, 0 to 11. */
    enum class Control { kNone, kSpan, kLine, kClose, kCancel };
    static constexpr size_t kLines = 12;
    /** Opens on the year, the bank balance shown. */
    void open() {
        _open = true;
        _span = 0;
        _shown = {};
        _shown[0] = true;
        _over = Control::kNone;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    bool shown(size_t line) const { return line < kLines && _shown[line]; }
    /** A line's button shows or hides it; kClosed on the cross at either corner. */
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control, size_t index = 0);
    /**
     * A line's points over a span, as ParkStatsWindow::points has them:
     * the span's start, then each month's end since; and how many months
     * it spans.
     */
    static std::vector<int> points(const Park &park, size_t span, size_t line, int &months);

private:
    bool _open = false;
    size_t _span = 0;
    std::array<bool, kLines> _shown{};
    Control _over = Control::kNone;
    size_t _overIndex = 0;
};

/**
 * Loans (UITEXT 403 to 421), as the second recording's: those available
 * or those outstanding, a tab each; the row chosen, the first to begin
 * with, is taken or repaid by the tick once the game's dialog has asked.
 */
class LoansWindow {
public:
    enum class Control { kNone, kAvailable, kOutstanding, kRow, kOk, kCancel, kClose };
    void open() {
        _open = true;
        _outstanding = false;
        _row = 0;
        _asking = Asking::kNothing;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    /** kChose once a loan's been taken or repaid, the window left open; kClosed on the cross or Escape. */
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control, size_t row = 0);

private:
    // The question over it: to take a loan, to repay one, or that it can't be.
    enum class Asking { kNothing, kTake, kRepay, kCantRepay };
    bool _open = false;
    bool _outstanding = false; // which list shows
    size_t _row = 0;
    Asking _asking = Asking::kNothing;
    Control _over = Control::kNone;
    WindowKit::DialogControl _overDialog = WindowKit::DialogControl::kNone;
};

/** The Share Portfolio (UITEXT 466 to 470): the share price, the player's shares, their value and stake. */
class PortfolioWindow {
public:
    void open(std::string owner, int rank) {
        _open = true;
        _owner = std::move(owner);
        _rank = rank;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect okRect();

private:
    bool _open = false;
    std::string _owner; // empty for none known
    int _rank = 1;
};

/**
 * Attraction Finance Controls (UITEXT 179 to 189): a kind of price, as
 * StaffFinanceWindow does the wages, set, changed by so much or by a
 * percentage.
 */
class AttractionFinanceWindow {
public:
    enum class Control { kNone, kKindLeft, kKindRight, kLeft, kRight, kMinus, kPlus, kOk, kClose };
    void open() {
        _open = true;
        _amount = 0;
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    WindowResult handle(const Event &ev, Park &park);
    void draw(Surface &screen, const WindowKit &kit, const Park &park) const;
    static ScreenRect placeOf(Control control);

private:
    bool _open = false;
    Park::PriceKind _kind = Park::PriceKind::kRide;
    Park::Adjustment _how = Park::Adjustment::kChangeBy;
    int _amount = 0;
    Control _over = Control::kNone;
};

/** A message to the player, TAG_SYSTEM's: its title, its text and lines; the tick puts it away. */
class MessageWindow {
public:
    void open(Park::Message message) {
        _open = true;
        _message = std::move(message);
    }
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    const Park::Message &message() const { return _message; }
    WindowResult handle(const Event &ev);
    /** Draws it, as tall as its text; the tick at its foot. */
    void draw(Surface &screen, const WindowKit &kit) const;
    /** The tick, where it was last drawn. */
    ScreenRect okRect() const;

private:
    bool _open = false;
    Park::Message _message;
    mutable int _height = 0; // as last drawn
};

} // namespace reluva::tpw
