// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/events.h"
#include "image/image.h"
#include "common/types.h"
#include "engines/age/render/city_scene.h"
#include "engines/age/formats/lang.h"
#include "engines/age/formats/race.h"
#include "engines/age/game/record.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::age {

struct CarInfo;

/**
 * A control of the game's menus (tune/widget.csv: menu, its id, the
 * control's name, its id, x, y, width, height and a description).
 */
struct Widget {
    std::string menu;
    std::string name;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    std::string desc;
};
/** Reads widget.csv's rows after its heading; rows of fewer than eight fields are left out. Fails without one. */
Error parseWidgets(const std::string &csv, std::vector<Widget> &out);

/**
 * The menus' pictures: `jpg/<name>.jpg` backgrounds and `texture/<name>`
 * buttons (stacks of 4 or 5 states, one above another), read once.
 */
class MenuPictures {
public:
    /** Reads from `files`, which must outlive it. */
    explicit MenuPictures(const SearchSet &files) : _files(files) {}
    /** A background, and a button's picture, by name; nullptr if it isn't there. */
    ///@{
    const image::Image *jpg(const std::string &name);
    const image::Image *texture(const std::string &name);
    ///@}

private:
    const SearchSet &_files;
    std::map<std::string, std::unique_ptr<image::Image>> _cache;
};

/**
 * Draws `im` (scaled to w x h when given) over the overlay, blending by
 * its alpha; or one state of a stacked button.
 */
///@{
void drawPicture(Surface &overlay, const image::Image &im, int x, int y, int w = 0, int h = 0);
void drawButtonState(Surface &overlay, const image::Image &im, int x, int y, int states, int state);
///@}

/**
 * The game's menus as Reluva draws them: the main menu, the races, the
 * Crash Course and the garage, laid out by widget.csv on the jpg/
 * backgrounds. See docs/engines/age/games/mm2/systems/menus.md.
 */
class FrontEnd {
public:
    /**
     * A screen of the menus. Splash: jpg/splash.jpg, shown first in place
     * of the opening movie (logos.avi) when it can't be played (see
     * ScreenContext::openingPlayed). CrashIntro: jpg/ilon_bk, choosing the
     * school; Showcase: the garage's car alone, the whole screen.
     */
    enum class Screen { kMain, kRaces, kCrashCourse, kGarage, kSplash, kCrashIntro, kShowcase };
    /** What the menus have chosen. */
    struct Choice {
        int city = 0;
        RaceKind kind = RaceKind::kBlitz;
        int race = 0;
        bool professional = false;
        int car = 0;
        int paintJob = 0;
        bool manual = false;
        /**
         * The race's conditions: as its file has them, or changed on the
         * race menu (LAPS, OPPONENTS, and CHANGE: the game's Change Race
         * Options). A race run changed isn't recorded.
         */
        struct Conditions {
            int laps = 1;
            int opponents = 0;
            int timeOfDay = 0;
            int weather = 0;
            int cops = 0;
            float traffic = 0;
            float peds = 0;
            bool hidePeds = false;
            /** Whether two are the same in every field. */
            bool operator==(const Conditions &) const = default;
        };
        Conditions conditions;
        bool changed = false;
    };
    /** The chosen race's conditions as its file has them. */
    Choice::Conditions raceConditions() const;
    /** After the conditions are changed (the dialog). */
    void conditionsChanged() { _choice.changed = !(_choice.conditions == raceConditions()); }
    /** How many opponents the chosen race has paths for, at the chosen level. */
    int mostOpponents() const;
    /**
     * Whether the race's conditions may be changed (the game's help: once
     * placed in it; a cruise's always).
     */
    bool conditionsOpen() const;
    /** What handle() asks of the caller. */
    enum class Action {
        kNone,
        kChanged,
        kStart,
        kMultiplayer,
        kOptions,
        kQuit,
        kReplays,
        kNewDriver,     // the main menu's CREATE NEW DRIVER
        kDeleteDriver,  // DELETE THIS DRIVER
        kDriverStats,   // DRIVER'S STATS
        kRaceRecords,   // RACE RECORDS
        kDriverChanged, // another driver chosen: their record to read
        kRaceOptions,   // the race menu's CHANGE: Change Race Options
        kCityChoice,    // Enter on LOCATION: Race Locales
        kLocked,        // GO DRIVE with a locked car: "You cannot pick a locked vehicle"
        kHelp,          // the navigation bar's Help
        kMinimise,      // and its Minimise
    };
    /** The drivers, for the main menu's SELECT DRIVER (Left/Right chooses). */
    void setDrivers(DriverRoster *roster) { _roster = roster; }

    /**
     * Reads widget.csv; the cities, cars, strings and record must outlive
     * it (the record read again as it changes).
     */
    FrontEnd(const SearchSet &files, const std::vector<CityInfo> &cities, const std::vector<CarInfo> &cars,
             const GameStrings &strings, const PlayerRecord &record);
    /** Whether the menus' files are there, with a city and a car to offer. */
    bool loaded() const { return _ok; }

    /** Takes a key or click; what the caller is to do about it. */
    Action handle(const Event &ev);
    /** Draws the screen over the 640 x 480 overlay. */
    void draw(Surface &overlay);

    /** The screen showing. */
    Screen screen() const { return _screen; }
    /** Past the splash to the main menu (after the opening movie). */
    void leaveSplash() {
        if (_screen == Screen::kSplash)
            go(Screen::kMain);
    }
    /**
     * Back from a race: to the screen it was chosen on (refreshed, for
     * what's been unlocked).
     */
    void afterRace() { go(_afterGarage); }
    /** The choice looked at again (another driver's record, say). */
    void refreshChoice() { refresh(); }
    /** What the menus have chosen, to read or set. */
    Choice &choice() { return _choice; }
    /** The control with the focus (for the menus' voices). */
    std::string focusedWidget() const {
        const auto list = items();
        return _focus >= 0 && size_t(_focus) < list.size() ? list[size_t(_focus)].widget : std::string();
    }
    /**
     * Where the garage shows the car (in the overlay's pixels), to draw it
     * there in 3D; empty off the garage.
     */
    struct Rect {
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
    };
    /** The garage's window for the car (empty off the garage). */
    Rect carWindow() const;
    // "U": everything open, whatever the record says; and whether the key
    // does that (not in fair play).
    bool openAll = false;
    bool mayOpenAll = true;
    // Whether the main menu's Multiplayer button leads anywhere.
    bool multiplayer = false;
    /**
     * The garage alone (for the multiplayer lobby's car): Esc goes back
     * to the main menu, GO DRIVE starts.
     */
    void showGarage() {
        _afterGarage = Screen::kMain;
        _screen = Screen::kGarage;
        _focus = 0;
        refresh();
    }
    /**
     * Whether a race of the chosen city and kind, a car, or a car's paint
     * job is open to the driver at the chosen level (or openAll).
     */
    ///@{
    bool raceOpen(int index) const;
    bool carOpen(int car) const;
    bool paintOpen(int car, int paintJob) const;
    ///@}

private:
    struct Item {
        Item(std::string w, bool b, bool e = true, std::string p = {}, int n = 0)
            : widget(std::move(w)), button(b), enabled(e), picture(std::move(p)), states(n) {}
        std::string widget;  // its widget.csv name (its picture, for buttons)
        bool button = false; // else a field changed with Left/Right
        bool enabled = true;
        std::string picture; // when it isn't the widget's name
        int states = 0;      // when the description doesn't say
        const std::string &pictureName() const { return picture.empty() ? widget : picture; }
    };
    std::vector<Item> items() const;
    std::vector<Item> screenItems() const;
    int statesOf(const Item &item, const Widget &w) const {
        return item.states ? item.states : w.desc.find("5 State") != std::string::npos ? 5 : 4;
    }
    const Widget *widget(const std::string &name) const;
    void go(Screen s);
    void activate(const Item &item, Action &action);
    void change(const Item &item, int step);
    void refresh(); // the race's names and settings
    void text(Surface &o, const std::string &widget, const std::string &s, Color c = {255, 230, 140}) const;
    void bar(Surface &o, const std::string &widget, float share) const;
    bool hit(const Item &item, int x, int y);

    const SearchSet &_files;
    const std::vector<CityInfo> &_cities;
    const std::vector<CarInfo> &_cars;
    const GameStrings &_strings;
    const PlayerRecord &_record;
    DriverRoster *_roster = nullptr;
    bool _driverChanged = false;
    std::string _conditionsFor; // the race the conditions are of
    bool quickRace() const {
        std::string map;
        RaceKind kind;
        int index = 0;
        return _record.lastRace(map, kind, index);
    }
    MenuPictures _pictures;
    std::vector<Widget> _widgets;
    bool _ok = false;

    Screen _screen = Screen::kSplash;
    Screen _afterGarage = Screen::kRaces; // where the garage goes back to
    int _focus = 0;
    Choice _choice;
    std::vector<std::string> _raceNames;
    RaceDefinition _race;
    int _paintJobs = 1;
    // The .info figures (Horsepower, Top Speed, Durability, Mass) of each
    // car, for the garage's bars, and the most of each.
    std::vector<std::array<float, 4>> _figures;
    std::array<float, 4> _most{};
};

} // namespace reluva::age
