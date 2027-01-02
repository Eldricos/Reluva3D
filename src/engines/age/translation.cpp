// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/translation.h"

#include "common/archive.h"
#include "common/content_search.h"
#include "engines/age/filesystem.h"
#include "common/help_translation.h"
#include "engines/age/own_text.h"
#include "engines/age/ui/front_end.h"
#include "common/pe.h"
#include "common/text.h"
#include "graphics/font.h"
#include "graphics/font_letters.h"
#include "graphics/text_letters.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace reluva::age {

namespace {

constexpr std::string_view kStrings = "mmlang.dll";
// The game's help, which the front end's ? opens (RaceScreen::menuEvent).
constexpr std::string_view kHelp = "MM2HELP.HLP";

// The keys of a .cinfo or .info file whose value is shown: one text, or a
// list of them split by '|' (the first Count of them, for a race list).
struct ShownKey {
    std::string_view name;
    bool list;
    std::string_view count; // for a list: the key saying how many are used; empty: all
};

constexpr ShownKey kCityKeys[] = {
    {"LocalizedName", false, {}},
    {"BlitzNames", true, "BlitzCount"},
    {"CircuitNames", true, "CircuitCount"},
    {"CheckpointNames", true, "CheckpointCount"},
};
constexpr ShownKey kCarKeys[] = {
    {"Description", false, {}},
    {"Colors", true, {}},
};

bool endsWith(std::string_view s, std::string_view end) {
    return s.size() >= end.size() && s.substr(s.size() - end.size()) == end;
}

// Which of the tune files a name is: a city's, a car's, or neither.
std::span<const ShownKey> shownKeys(std::string_view file) {
    if (file.rfind("tune/", 0) != 0 || file.find('/', 5) != std::string_view::npos)
        return {};
    if (endsWith(file, ".cinfo"))
        return kCityKeys;
    if (endsWith(file, ".info"))
        return kCarKeys;
    return {};
}

// A line of a tune file: its key, its value, and where the value is.
struct IniLine {
    std::string_view key;
    std::string_view value; // without the line's end, nor the spaces before it
    size_t at = 0;          // the value's offset in the file
};

std::vector<IniLine> iniLines(std::string_view text) {
    std::vector<IniLine> out;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        std::string_view line = text.substr(at, end - at);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix(1);
        if (const size_t eq = line.find('='); eq != std::string_view::npos)
            out.push_back({line.substr(0, eq), line.substr(eq + 1), at + eq + 1});
        at = end + 1;
    }
    return out;
}

// A list's items as the game reads them: trailing spaces cut.
std::vector<std::string> listItems(std::string_view value) {
    std::vector<std::string> out;
    for (size_t at = 0;;) {
        const size_t bar = value.find('|', at);
        std::string item(value.substr(at, bar == std::string_view::npos ? std::string_view::npos : bar - at));
        while (!item.empty() && item.back() == ' ')
            item.pop_back();
        out.push_back(std::move(item));
        if (bar == std::string_view::npos)
            return out;
        at = bar + 1;
    }
}

std::string itemKey(std::string_view key, size_t index) {
    return std::string(key) + " " + std::to_string(index + 1);
}

// The lines of a tune file the game shows, by key.
std::vector<std::pair<std::string, std::string>> tuneText(std::span<const ShownKey> keys, std::string_view text) {
    const std::vector<IniLine> lines = iniLines(text);
    auto valueOf = [&](std::string_view key) -> std::optional<std::string_view> {
        for (const IniLine &line : lines)
            if (line.key == key)
                return line.value;
        return std::nullopt;
    };
    std::vector<std::pair<std::string, std::string>> out;
    for (const ShownKey &key : keys) {
        const auto value = valueOf(key.name);
        if (!value)
            continue;
        if (!key.list) {
            if (!value->empty())
                out.emplace_back(std::string(key.name), std::string(*value));
            continue;
        }
        std::vector<std::string> items = listItems(*value);
        if (!key.count.empty())
            items.resize(std::min(
                items.size(), size_t(std::max(0, std::atoi(std::string(valueOf(key.count).value_or("0")).c_str())))));
        for (size_t i = 0; i < items.size(); ++i)
            if (!items[i].empty())
                out.emplace_back(itemKey(key.name, i), items[i]);
    }
    return out;
}

// A translation can't hold what ends a tune file's line, nor a list's '|'.
bool fitsTune(std::string_view text, bool list) {
    return text.find_first_of(list ? "\r\n|" : "\r\n") == std::string_view::npos;
}

Error fillTune(std::string_view file, std::span<const ShownKey> keys, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out, size_t *filled) {
    const std::string text(bytes.begin(), bytes.end());
    auto translation = [&](const std::string &key) -> const std::string * {
        const auto it = applied.find({std::string(file), key, ""});
        return it == applied.end() ? nullptr : &it->second;
    };
    // Each shown value written again, last first so earlier offsets hold.
    std::vector<std::pair<IniLine, std::string>> changes;
    for (const IniLine &line : iniLines(text))
        for (const ShownKey &key : keys) {
            if (line.key != key.name)
                continue;
            if (!key.list) {
                if (const std::string *t = translation(std::string(key.name)); t && fitsTune(*t, false))
                    changes.emplace_back(line, *t);
                continue;
            }
            std::vector<std::string> items = listItems(line.value);
            bool changed = false;
            for (size_t i = 0; i < items.size(); ++i)
                if (const std::string *t = translation(itemKey(key.name, i)); t && fitsTune(*t, true)) {
                    items[i] = *t;
                    changed = true;
                }
            if (!changed)
                continue;
            std::string value;
            for (size_t i = 0; i < items.size(); ++i)
                value += (i ? "|" : "") + items[i];
            changes.emplace_back(line, value);
        }
    std::string result = text;
    size_t count = 0;
    for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
        result.replace(it->first.at, it->first.value.size(), it->second);
        ++count;
    }
    out.assign(result.begin(), result.end());
    if (filled)
        *filled = count;
    return Error::success();
}

// race/<city>/<city>_rewards.csv: what a race opens, said on its results.
bool rewardsFile(std::string_view file) {
    return file.rfind("race/", 0) == 0 && endsWith(file, "_rewards.csv");
}

// A rewards row's message: after four fields, to its end without what
// parseRewards cuts (record.cpp). Its offset and size, or none for the
// heading, an empty line or one of fewer fields.
std::optional<std::pair<size_t, size_t>> rewardMessage(std::string_view line) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ',' || line.back() == ' '))
        line.remove_suffix(1);
    size_t at = 0;
    for (int f = 0; f < 4; ++f) {
        const size_t comma = line.find(',', at);
        if (comma == std::string_view::npos)
            return std::nullopt;
        at = comma + 1;
    }
    return std::pair{at, line.size() - at};
}

// The rewards' rows after the heading, each with its line's place in the
// file; keyed "row N", N counting the messages.
std::vector<std::pair<std::string, std::pair<size_t, size_t>>> rewardRows(std::string_view text) {
    std::vector<std::pair<std::string, std::pair<size_t, size_t>>> out;
    bool heading = true;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        const std::string_view line = text.substr(at, end - at);
        if (heading)
            heading = false;
        else if (const auto message = rewardMessage(line))
            out.push_back({"row " + std::to_string(out.size() + 1), {at + message->first, message->second}});
        at = end + 1;
    }
    return out;
}

// What parseRewards would cut from a message's end, or a line's end, can't be in one.
bool fitsReward(std::string_view text) {
    return fitsTune(text, false) && !text.empty() && text.back() != ',' && text.back() != ' ';
}

Error fillRewards(std::string_view file, const std::vector<uint8_t> &bytes,
                  const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out, size_t *filled) {
    std::string text(bytes.begin(), bytes.end());
    const auto rows = rewardRows(text);
    size_t count = 0;
    // Last first, so earlier offsets hold.
    for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
        const auto found = applied.find({std::string(file), it->first, ""});
        if (found == applied.end() || !fitsReward(found->second))
            continue;
        text.replace(it->second.first, it->second.second, found->second);
        ++count;
    }
    out.assign(text.begin(), text.end());
    if (filled)
        *filled = count;
    return Error::success();
}

// Each line of Reluva's own its English, then after a tab what's shown in its place.
Error fillOwn(const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out, size_t *filled) {
    const std::string own = fillOwnText(ownLines(), applied, filled);
    out.assign(own.begin(), own.end());
    return Error::success();
}

// A race's name in a city's lists, which the records' table cuts.
bool isRaceName(std::string_view key) {
    return key.starts_with("BlitzNames ") || key.starts_with("CircuitNames ") || key.starts_with("CheckpointNames ");
}

// A team's name in the lobby's players list (NetMenus::teamName): COPS,
// ROBBERS, BLUE, RED.
bool isTeamName(std::string_view key) {
    return key == "122" || key == "123" || key == "124" || key == "125";
}

// A name in a column that cuts it at `letters` (the lobby's players list,
// NetMenus::draw); where the English is already longer, the English's
// length, so that only what a translation adds is told.
std::optional<std::string> pastColumn(std::string_view english, std::string_view words, size_t letters,
                                      std::string_view where) {
    const size_t room = std::max(letters, font::length(english));
    const size_t n = font::length(words);
    if (n <= room)
        return std::nullopt;
    std::string detail = std::to_string(n) + " letters, " + std::string(where) + " shows " + std::to_string(letters) +
                         ": the rest is cut";
    if (room > letters)
        detail += " (the English's " + std::to_string(room) + ")";
    return detail;
}

// What a race opened, as the results screen wraps it (RaceMenus): a word
// longer than a row runs past it, and rows past the screen's foot aren't
// seen. Several opened at once are joined into one, so a message alone is
// the least it takes.
std::optional<std::string> pastUnlockBox(const std::string &message) {
    size_t rows = 0;
    size_t row = 0;
    size_t longest = 0;
    std::istringstream words(message);
    for (std::string word; words >> word;) {
        const size_t letters = font::length(word);
        longest = std::max(longest, letters);
        if (row && row + 1 + letters > kUnlockLetters)
            ++rows, row = 0;
        row += (row ? 1 : 0) + letters;
    }
    rows += row ? 1 : 0;
    if (longest > kUnlockLetters)
        return "a word of " + std::to_string(longest) + " letters, past the row's " + std::to_string(kUnlockLetters);
    if (rows > kUnlockRows)
        return std::to_string(rows) + " rows, the screen shows " + std::to_string(kUnlockRows);
    return std::nullopt;
}

// Reluva's own lines where they're drawn: all in Reluva's font, 6 pixels a
// letter at scale 1, on the game's 640 x 480, with what's put in them at
// its longest. Where the English is already past a room, the room is the
// English's, so a translation is told only for what it adds.
constexpr int kScreenW = 640;

// What fills one of a line's %1 to %9: the longest of its sources.
enum class From {
    kSelf,        // the line held, where it's drawn inside another
    kLetters,     // so many letters
    kOwn,         // another of Reluva's own lines
    kString,      // one of mmlang.dll's, by its number
    kCityNames,   // the cities' names (tune/<city>.cinfo)
    kRaceNames,   // their races' names
    kLessonNames, // the Crash Course's lessons' (raceNames: mmlang.dll's)
    kColours,     // the cars' colours (tune/<car>.info)
    kKeyNames,    // a key's (keyName)
};

struct Source {
    From from;
    size_t count = 0;          // kLetters: how many; kString: its number
    std::string_view own = {}; // kOwn: its English
};
using Slot = std::vector<Source>;

Source self() {
    return {From::kSelf};
}
Source letters(size_t n) {
    return {From::kLetters, n};
}
Source own(std::string_view english) {
    return {From::kOwn, 0, english};
}
Source gameString(size_t id) {
    return {From::kString, id};
}
Source every(From group) {
    return {group};
}

enum class Fit {
    kWidth,   // from where it's drawn to what it would run into
    kCentred, // drawCentred's: placed by its bytes, drawn by its letters
    kWrap,    // wrapWords' rows, so many shown
    kHeading, // a table's heading, over its rows' columns
    kWidget,  // at a widget.csv box's x + 6 (FrontEnd::text and the menus'), held to its width
};

struct Room {
    Fit fit = Fit::kWidth;
    int pixels = 0; // kWidth, kCentred
    int scale = 1;
    size_t letters = 0;               // kWrap: a row's; kHeading: the whole heading's
    size_t rows = 0;                  // kWrap
    std::vector<size_t> columns = {}; // kHeading: the letter each column after the first starts at
    std::string_view menu = {};       // kWidget
    std::string_view widget = {};
};

Room width(int pixels, int scale = 1) {
    return {Fit::kWidth, pixels, scale};
}
Room centred(int scale) {
    return {Fit::kCentred, kScreenW, scale};
}
Room wrap(size_t letters, size_t rows) {
    return {Fit::kWrap, 0, 1, letters, rows};
}
Room heading(size_t letters, std::vector<size_t> columns) {
    return {Fit::kHeading, 0, 1, letters, 0, std::move(columns)};
}
Room box(std::string_view menu, std::string_view widget) {
    return {Fit::kWidget, 0, 1, 0, 0, {}, menu, widget};
}

struct Place {
    std::string_view english;
    std::string_view where;
    Room room;
    std::vector<Slot> fills = {};  // its own %1 to %9
    std::string_view drawn = {};   // the line it's put in, where it's drawn in another
    std::vector<Slot> around = {}; // that line's, one of them the line held
};

// The keys' names keyName gives, each with the digits put in it.
constexpr std::pair<std::string_view, size_t> kKeyLines[] = {
    {"Up", 0},       {"Down", 0},      {"Left", 0},         {"Right", 0},       {"Space", 0},     {"Enter", 0},
    {"Tab", 0},      {"Backspace", 0}, {"Insert", 0},       {"Delete", 0},      {"Home", 0},      {"End", 0},
    {"Page Up", 0},  {"Page Down", 0}, {"Left Shift", 0},   {"Right Shift", 0}, {"Left Ctrl", 0}, {"Right Ctrl", 0},
    {"Left Alt", 0}, {"Right Alt", 0}, {"Keypad Enter", 0}, {"Keypad .", 0},    {"Keypad %1", 1}, {"Key %1", 3},
};

std::vector<Place> makeOwnPlaces() {
    // A driver's name is typed to 20 letters (GameMenus::handle); a
    // player's comes in 40 bytes at most (NetSession's kMostName); a
    // meeting server's, and an address's, are typed to 31 (NetMenus::handle).
    const Slot driver = {letters(20)};
    const Slot player = {letters(40)};
    const Slot server = {letters(31)};
    const Slot clock = {letters(7)}; // clockText's m:ss.s, from ten minutes
    const Slot times = {own("Morning"), own("Noon"), own("Evening"), own("Night")};
    const Slot weathers = {own("Clear"), own("Cloudy"), own("Fog"), own("Rain")};
    const Slot kinds = {own("Blitz"), own("Circuit"), own("Checkpoint"), own("Crash Course"), own("Cruise")};
    const Slot keys = {every(From::kKeyNames)};
    // A ping's, its column's start: 1 to 3 digits, or via the server.
    const Slot ping = {own("via server"), letters(3)};
    // Busted's, by the race: Blitz's and Checkpoint's "Game over!" (their
    // groups' 162 and 182, RaceScreen::raceMessage), else Reluva's.
    const Slot gameOver = {gameString(162), gameString(182), own("Game over!")};
    const int chat = 58 * font::kAdvance;                   // NetMenus::drawLobby cuts its lines to 58
    const int netLines = kScreenW - 4;                      // RaceScreen::drawNetLines, from x 4, uncut
    const int settings = 38 + 222 - (38 + 4);               // kSettingsBox, its lines from 4 in
    const int results = 410 - 46;                           // RaceMenus: the box from kBoxX to the buttons at kResultX
    const int foot = kScreenW - 4;                          // the menus' hints at their foot, from x 4
    const int finish = kScreenW - 60;                       // RaceScreen's words at the race's end, from x 60
    const int sessionsPing = 329 - 6 - 42 * font::kAdvance; // textscroll's row after 42 letters
    // Customize Controls: the first key at 180 to the second at 250, the
    // tighter, as the second has 84 to its row's bar's end.
    const int keyColumn = 250 - 180;
    const int controls = 70 + 500 - 300; // drawControlsList: keys at 300 in the box to 570
    const std::string_view lobby = "the lobby's chat, which cuts it";
    const std::string_view race = "the session's lines in a race";
    const std::string_view message = "the network's message box";
    const std::string_view settingsBox = "the lobby's settings";
    const std::string_view result = "the results' box";
    const std::string_view outcome = "the race's end, at scale 3";
    std::vector<Place> out = {
        // the front end's (FrontEnd::draw)
        {"Player", "the main menu's driver", box("Main Menu", "DRIVER NAME"), {}, "%1 (Professional)", {{self()}}},
        {"Player", "the main menu's driver", box("Main Menu", "DRIVER NAME"), {}, "%1 (Amateur)", {{self()}}},
        {"%1 (Professional)", "the main menu's driver", box("Main Menu", "DRIVER NAME"), {driver}},
        {"%1 (Professional)", "the driver's records, to the dialog's edge", width(50 + 540 - 76), {driver}},
        {"%1 (Amateur)", "the main menu's driver", box("Main Menu", "DRIVER NAME"), {driver}},
        {"%1 (Amateur)", "the driver's records, to the dialog's edge", width(50 + 540 - 76), {driver}},
        {"%1 (Pro)", "the main menu's drivers, to the buttons at 439", width(439 - 184), {driver}},
        {"%1 (locked)", "the race's name", box("Single Race Menu", "RACE NAME"), {{every(From::kRaceNames)}}},
        {"%1 (locked)", "the lesson's name", box("Crash Course", "CRASH NAME"), {{every(From::kLessonNames)}}},
        {"%1 (locked)", "the car's colour", box("Garage Menu", "CAR COLOR"), {{every(From::kColours)}}},
        {"Changed: not recorded", "the screen, from 404", width(kScreenW - 404)},
        {"Best: 1st", "the screen, from 404", width(kScreenW - 404)},
        {"Best: 2nd", "the screen, from 404", width(kScreenW - 404)},
        {"Best: 3rd", "the screen, from 404", width(kScreenW - 404)},
        {"Best: %1th", "the screen, from 404", width(kScreenW - 404), {{letters(1)}}},
        {"Left/Right: the city, the lesson   Enter: the garage", "the screen, from 300", width(kScreenW - 300)},
        {"Manual", "the transmission's box", box("Garage Menu", "TRANSMISSION")},
        {"Automatic", "the transmission's box", box("Garage Menu", "TRANSMISSION")},
        {"Up/Down, Left/Right, Enter, Esc; U: everything open (on)", "the screen's foot", width(foot)},
        {"Up/Down, Left/Right, Enter, Esc; U: everything open (off)", "the screen's foot", width(foot)},
        // the options (GameMenus)
        {"Default output", "the audio's device box", box("Audio Options", "DEVICE")},
        {"Full Screen", "the display's box", box("Graphics Options", "DISPLAY")},
        {"Window", "the display's box", box("Graphics Options", "DISPLAY")},
        {"Enter: change it", "the screen, from 432", width(kScreenW - 432)},
        {"Left/Right: which key", "the screen, from 432", width(kScreenW - 432)},
        {"Backspace: none", "the screen, from 432", width(kScreenW - 432)},
        {"Esc: as it was", "the screen, from 432", width(kScreenW - 432)},
        {"Press a key", "the first key's column", width(keyColumn)},
        {"None: this is Reluva", "the About box's PID", box("AboutMenu Menu", "PID Label")},
        {"No replays saved yet", "the replays' list's bar", width(194 + 258 - 198)},
        {"Up/Down, Left/Right, Enter, Esc", "the screen's foot", width(foot)},
        // drawControlWarning's box, 300 wide inside its 2-pixel frame
        {"NO GAME CONTROLLER", "the controller's warning at scale 2", width(300 - 4, 2)},
        {"IS CONNECTED.", "the controller's warning at scale 2", width(300 - 4, 2)},
        {"USE IT ANYWAY?", "the controller's warning at scale 2", width(300 - 4, 2)},
        // the drivers' records (GameMenus::buildTable): a place in 4 letters, not cut
        {"1st", "the records' place column", width(4 * font::kAdvance)},
        {"2nd", "the records' place column", width(4 * font::kAdvance)},
        {"3rd", "the records' place column", width(4 * font::kAdvance)},
        {"4th", "the records' place column", width(4 * font::kAdvance)},
        {"5th", "the records' place column", width(4 * font::kAdvance)},
        {"6th", "the records' place column", width(4 * font::kAdvance)},
        {"7th", "the records' place column", width(4 * font::kAdvance)},
        {"8th", "the records' place column", width(4 * font::kAdvance)},
        // its rows: the name in 26 and a space, then a place, a time and
        // two spaces (17), or a time and its driver in 20 and a space (21);
        // drawn at 76 on the 540 wide dialog at 50
        {"Race                       Amateur          Professional", "the driver's records", heading(85, {27, 44})},
        {"Race                       Amateur              Professional", "the race records", heading(85, {27, 48})},
        // the network's menus (NetMenus)
        {"Morning", "the time's box", box("Host Race Menu", "TIME")},
        {"Morning", settingsBox, width(settings), {}, "%1, %2", {{self()}, weathers}},
        {"Noon", "the time's box", box("Host Race Menu", "TIME")},
        {"Noon", settingsBox, width(settings), {}, "%1, %2", {{self()}, weathers}},
        {"Evening", "the time's box", box("Host Race Menu", "TIME")},
        {"Evening", settingsBox, width(settings), {}, "%1, %2", {{self()}, weathers}},
        {"Night", "the time's box", box("Host Race Menu", "TIME")},
        {"Night", settingsBox, width(settings), {}, "%1, %2", {{self()}, weathers}},
        {"Clear", "the weather's box", box("Host Race Menu", "WEATHER")},
        {"Clear", settingsBox, width(settings), {}, "%1, %2", {times, {self()}}},
        {"Cloudy", "the weather's box", box("Host Race Menu", "WEATHER")},
        {"Cloudy", settingsBox, width(settings), {}, "%1, %2", {times, {self()}}},
        {"Fog", "the weather's box", box("Host Race Menu", "WEATHER")},
        {"Fog", settingsBox, width(settings), {}, "%1, %2", {times, {self()}}},
        {"Rain", "the weather's box", box("Host Race Menu", "WEATHER")},
        {"Rain", settingsBox, width(settings), {}, "%1, %2", {times, {self()}}},
        // Another host's limit, as the host's own are mmlang.dll's 5 to 30 minutes: 5 digits.
        {"%1 minutes", settingsBox, width(settings), {{letters(5)}}},
        {"%1 is the host now", lobby, width(chat), {player}},
        {"%1 is the host now", race, width(netLines), {player}},
        {"The host plays other files than yours: other mods, their order or the game's release", lobby, width(chat)},
        {"The host plays other files than yours: other mods, their order or the game's release", race, width(netLines)},
        {"%1 plays other files than yours: other mods, their order or the game's release",
         lobby,
         width(chat),
         {player}},
        {"%1 plays other files than yours: other mods, their order or the game's release",
         race,
         width(netLines),
         {player}},
        {"The session is full", message, wrap(38, 4)},
        {"The session is full", lobby, width(chat)},
        {"The session is full", race, width(netLines)},
        {"The game has started: wait for the lobby", message, wrap(38, 4)},
        {"The game has started: wait for the lobby", lobby, width(chat)},
        {"The game has started: wait for the lobby", race, width(netLines)},
        {"The password is wrong", lobby, width(chat)},
        {"The password is wrong", race, width(netLines)},
        {"The host plays only with players who have its files: the same mods, in the same order", message, wrap(38, 4)},
        {"The host plays only with players who have its files: the same mods, in the same order", lobby, width(chat)},
        {"The host plays only with players who have its files: the same mods, in the same order", race,
         width(netLines)},
        {"The host didn't answer", message, wrap(38, 4)},
        {"The host didn't answer", lobby, width(chat)},
        {"The host didn't answer", race, width(netLines)},
        {"The network is not available", message, wrap(38, 4)},
        // Else the system's words for the port, which have no bound.
        {"Playing on this computer only: %1", message, wrap(38, 4), {{own("no network")}}},
        {"no network", message, wrap(38, 4), {}, "Playing on this computer only: %1", {{self()}}},
        {"Can't find the meeting server %1", message, wrap(38, 4), {server}},
        {"Can't find %1", message, wrap(38, 4), {server}},
        {"Listed at the meeting server %1: players there can join", lobby, width(chat), {server}},
        {"Listed at the meeting server %1: players there can join", race, width(netLines), {server}},
        {"The meeting server %1 isn't answering", lobby, width(chat), {server}},
        {"The meeting server %1 isn't answering", race, width(netLines), {server}},
        // PortMapping's why, in English ("The router didn't answer UPnP or NAT-PMP"), and kNetPort.
        {"%1: for players on the Internet, pass UDP port %2 on to this computer by hand",
         lobby,
         width(chat),
         {{letters(40)}, {letters(5)}}},
        {"%1: for players on the Internet, pass UDP port %2 on to this computer by hand",
         race,
         width(netLines),
         {{letters(40)}, {letters(5)}}},
        // UPnP or NAT-PMP; an address and port, a.b.c.d:p in 21 at most.
        {"The router passes the port on (%1): players on the Internet join %2",
         lobby,
         width(chat),
         {{letters(7)}, {letters(21), own("this computer's Internet address")}}},
        {"The router passes the port on (%1): players on the Internet join %2",
         race,
         width(netLines),
         {{letters(7)}, {letters(21), own("this computer's Internet address")}}},
        {"this computer's Internet address",
         lobby,
         width(chat),
         {},
         "The router passes the port on (%1): players on the Internet join %2",
         {{letters(7)}, {self()}}},
        {"this computer's Internet address",
         race,
         width(netLines),
         {},
         "The router passes the port on (%1): players on the Internet join %2",
         {{letters(7)}, {self()}}},
        {"%1 pts", "the limit's box", box("Host Race Menu", "LIMIT VALUE"), {{letters(2)}}}, // 1 to 50
        {"%1 laps", settingsBox, width(settings), {{letters(3)}}},                           // a byte's
        {"No limit", settingsBox, width(settings)},
        {"%1 points", settingsBox, width(settings), {{letters(5)}}}, // another host's, 16 bits
        {"%1, %2", settingsBox, width(settings), {times, weathers}},
        {"%1, %2", result, width(results), {kinds, {every(From::kCityNames)}}},
        {"%1, %2", "the controls' list", width(controls), {keys, keys}},
        // its rows: the name in 15, the car in 19 (29 without teams), the
        // team in 9, ready in 6, each and a space, then the ping; drawn at
        // compscroll's x + 6, 355 wide
        {"Player          Car                 Team      Ready  Ping", "the lobby's players",
         heading(58, {16, 36, 46, 53})},
        {"Player          Car                           Ready  Ping", "the lobby's players", heading(58, {16, 46, 53})},
        {"yes", "the lobby's ready column", width(6 * font::kAdvance)},
        // the name in 16 and a space, players and 6 spaces, the event in
        // 15 and a space, then the ping; drawn at textscroll's x + 6, 329 wide
        {"Session          Players  Event           Ping", "the sessions' list", heading(53, {17, 26, 42})},
        {"None on this network yet. JOIN to give an address.", "the sessions' list", width(329 - 6)},
        // the ping, then whether it's playing, then a password or another version
        {"via server",
         "the sessions' ping column",
         width(sessionsPing),
         {},
         "%1%2%3",
         {{self()}, {own(" (playing)")}, {own(" (password)"), own(" (other version)")}}},
        {" (playing)",
         "the sessions' ping column",
         width(sessionsPing),
         {},
         "%1%2%3",
         {ping, {self()}, {own(" (password)"), own(" (other version)")}}},
        {" (password)",
         "the sessions' ping column",
         width(sessionsPing),
         {},
         "%1%2%3",
         {ping, {own(" (playing)")}, {self()}}},
        {" (other version)",
         "the sessions' ping column",
         width(sessionsPing),
         {},
         "%1%2%3",
         {ping, {own(" (playing)")}, {self()}}},
        // above and below Reluva's meeting server field at 46, left of textscroll at 289
        {"MEETING SERVER", "the room left of the sessions' list", width(289 - 46)},
        {"When players can't reach each other", "the room left of the sessions' list", width(289 - 46)},
        {"Can't find that server", "the room left of the sessions' list", width(289 - 46)},
        {"Asking the server...", "the room left of the sessions' list", width(289 - 46)},
        {"%1 session(s) there", "the room left of the sessions' list", width(289 - 46), {{letters(4)}}},
        {"Port %1 unless given", "the address dialog, from 192", width(120 + 400 - 192), {{letters(5)}}},
        {"Up/Down, Left/Right, Enter, Esc; type in the boxes", "the screen's foot", width(foot)},
        // the results (RaceMenus)
        {"Blitz", result, width(results), {}, "%1, %2", {{self()}, {every(From::kCityNames)}}},
        {"Circuit", result, width(results), {}, "%1, %2", {{self()}, {every(From::kCityNames)}}},
        {"Checkpoint", result, width(results), {}, "%1, %2", {{self()}, {every(From::kCityNames)}}},
        {"Crash Course", result, width(results), {}, "%1, %2", {{self()}, {every(From::kCityNames)}}},
        {"Cruise", result, width(results), {}, "%1, %2", {{self()}, {every(From::kCityNames)}}},
        {"Failed", "the results' box at scale 2", width(results, 2)},
        {"Time %1", result, width(results), {clock}},
        {"Penalty %1 s", result, width(results), {{letters(3)}}},
        {"Controls (F1 to go on)", "the controls' list", width(70 + 500 - 80)},
        // the race (RaceScreen)
        {"Busted! %1", outcome, width(finish, 3), {gameOver}},
        {"Busted! %1", result, width(results), {gameOver}},
        {"Game over!", outcome, width(finish, 3), {}, "Busted! %1", {{self()}}},
        {"Game over!", result, width(results), {}, "Busted! %1", {{self()}}},
        {"Wrecked! Game over!", outcome, width(finish, 3)},
        {"Wrecked! Game over!", result, width(results)},
        {"Lesson passed", outcome, width(finish, 3)},
        {"Lesson passed", result, width(results)},
        {"Lesson failed", outcome, width(finish, 3)},
        {"Lesson failed", result, width(results)},
        {"PENALTY %1 s", "the screen, from 2", width(kScreenW - 2), {{letters(3)}}},
        {"Enter: next lesson   R: restart lesson   Esc: back to the menu", "the screen, from 60", width(finish)},
        {"R: restart lesson   Enter: back to the menu", "the screen, from 60", width(finish)},
        // its place, the name in 40, not cut: a received name is no longer
        {"racing", "the finish's rows", width(finish), {}, "%1. %2 %3", {{letters(1)}, {letters(40)}, {self()}}},
        {"Enter: back to the menu   I: instant replay", "the screen, from 60", width(finish)},
        {"Enter: everyone back to the lobby", "the screen, from 60", width(finish)},
        {"Waiting for the host (Esc: leave the session)", "the screen, from 60", width(finish)},
        {"POLICE CHASING", "the screen at scale 2, from 4", width(kScreenW - 4, 2)},
        // the cruise's, at scale 4; the stunt's, at its end and on its results
        {"Busted!", "at scale 4", centred(4)},
        {"Busted!", outcome, width(finish, 3)},
        {"Busted!", result, width(results)},
        {"Wrecked!", "at scale 4", centred(4)},
        {"Wrecked!", outcome, width(finish, 3)},
        {"Wrecked!", result, width(results)},
        {"You fell in!", outcome, width(finish, 3)},
        {"You fell in!", result, width(results)},
        // after the game's "Great job! You can stop on a dime!" (204) and the time
        {"%1 m from the end",
         outcome,
         width(finish, 3),
         {{letters(3)}},
         "%1  %2  %3",
         {{gameString(204)}, clock, {self()}}},
        {"%1 m from the end",
         result,
         width(results),
         {{letters(3)}},
         "%1  %2  %3",
         {{gameString(204)}, clock, {self()}}},
        // a network race
        {"The gold is back where it started", "at scale 2", centred(2)},
        // a team's (COPS, ROBBERS, BLUE, RED: 122 to 125) or a player's
        {"%1 won",
         outcome,
         width(finish, 3),
         {{gameString(122), gameString(123), gameString(124), gameString(125), letters(40)}}},
        {"Waiting for the host", "at scale 2", centred(2)},
        // the mode, Cops & Robbers or Cruise (79, 80), and the city
        {"%1  (%2)",
         "the screen, from 4",
         width(kScreenW - 4),
         {{gameString(79), gameString(80)}, {every(From::kCityNames)}}},
        {"LEFT %1", "the screen at scale 2, from 4", width(kScreenW - 4, 2), {clock}},
        {"TIME %1", "the screen at scale 2, from 4", width(kScreenW - 4, 2), {clock}},
        // a replay, under its bar from 6
        {"This replay has gone its own way from %1: Reluva has changed since it was saved",
         "the screen, from 6",
         width(kScreenW - 6),
         {clock}},
        {"Saved as \"%1\"", "the screen, from 6", width(kScreenW - 6), {{letters(40)}}}, // typed to 40
        // the help viewer's (HelpViewer::draw), its buttons centred by
        // letters; the rest of its own it never draws here, as MM2 opens
        // the help with load(), in English: no tabs, search or printing
        {"Up/Down, Enter: read   Esc: close", "the help's foot, to its Close button", width(523 - 24)},
        {"Back", "the help's Back button", width(426 - 346)},
        {"Topics", "the help's Topics button", width(517 - 432)},
        {"Close", "the help's Close button", width(616 - 523)},
        {"Tab: next link  Enter: follow", "the help's foot, to its Back button", width(346 - 104)},
    };
    for (const auto &[english, digits] : kKeyLines) {
        const std::vector<Slot> fills = digits ? std::vector<Slot>{{letters(digits)}} : std::vector<Slot>{};
        out.push_back({english, "the first key's column", width(keyColumn), fills});
        out.push_back({english, "the controls' list", width(controls), fills, "%1, %2", {{self()}, keys}});
    }
    return out;
}

const std::vector<Place> &ownPlaces() {
    static const std::vector<Place> kPlaces = makeOwnPlaces();
    return kPlaces;
}

// Reluva's own lines held to where they're drawn, over a pack's words.
class OwnRooms {
public:
    OwnRooms(const Archive &files, const std::vector<TranslatableText> &text,
             const std::map<TranslationKey, std::string> &applied)
        : _applied(applied) {
        if (std::vector<uint8_t> csv; !files.read("tune/widget.csv", csv))
            (void)parseWidgets(std::string(csv.begin(), csv.end()), _widgets);
        for (const TranslatableText &line : text) {
            _english[line.key] = line.english;
            const auto keys = shownKeys(line.key.file);
            if (keys.data() == std::data(kCityKeys) && line.key.key == "LocalizedName")
                _groups[From::kCityNames].push_back(line.key);
            else if (keys.data() == std::data(kCityKeys) && isRaceName(line.key.key))
                _groups[From::kRaceNames].push_back(line.key);
            else if (keys.data() == std::data(kCarKeys) && line.key.key.starts_with("Colors "))
                _groups[From::kColours].push_back(line.key);
            else if (line.key.file == kStrings && lesson(std::strtoul(line.key.key.c_str(), nullptr, 10)))
                _groups[From::kLessonNames].push_back(line.key);
        }
    }

    // What's wrong with `words` for the own line `english` where it's first past its room.
    std::optional<std::string> told(std::string_view english, const std::string &words) const {
        for (const Place &place : ownPlaces())
            if (place.english == english)
                if (auto detail = past(place, drawn(place, words), drawn(place, std::string(english))))
                    return detail;
        return std::nullopt;
    }

private:
    static bool lesson(unsigned long id) {
        const auto in = [id](uint32_t first) { return id >= first && id < first + strings::kLessonCount; };
        return in(strings::kLondonLessons) || in(strings::kSfLessons);
    }

    std::string shown(const TranslationKey &key) const {
        if (const auto it = _applied.find(key); it != _applied.end())
            return it->second;
        const auto it = _english.find(key);
        return it == _english.end() ? std::string() : it->second;
    }
    std::string shownOwn(std::string_view english) const {
        const auto it = _applied.find({std::string(kOwnTextFile), std::string(english), ""});
        return it == _applied.end() ? std::string(english) : it->second;
    }

    // The longest of a slot's sources, `held` standing for the line held.
    std::string longest(const Slot &slot, const std::string &held) const {
        std::vector<std::string> all;
        for (const Source &source : slot)
            switch (source.from) {
            case From::kSelf:
                all.push_back(held);
                break;
            case From::kLetters:
                all.emplace_back(source.count, 'W');
                break;
            case From::kOwn:
                all.push_back(shownOwn(source.own));
                break;
            case From::kString:
                all.push_back(shown({std::string(kStrings), std::to_string(source.count), ""}));
                break;
            case From::kKeyNames:
                for (const auto &[name, digits] : kKeyLines)
                    all.push_back(text::withArgs(shownOwn(name), {std::string(digits, '0')}));
                break;
            default:
                if (const auto it = _groups.find(source.from); it != _groups.end())
                    for (const TranslationKey &key : it->second)
                        all.push_back(shown(key));
                break;
            }
        std::string out;
        for (const std::string &s : all)
            if (font::length(s) > font::length(out))
                out = s;
        return out;
    }

    std::vector<std::string> filled(const std::vector<Slot> &slots, const std::string &held) const {
        std::vector<std::string> out;
        for (const Slot &slot : slots)
            out.push_back(longest(slot, held));
        return out;
    }

    // The line as it's drawn with `words`: its fill-ins at their longest, in the line it's put in.
    std::string drawn(const Place &place, const std::string &words) const {
        const std::string line = text::withArgs(words, filled(place.fills, {}));
        if (place.drawn.empty())
            return line;
        return text::withArgs(shownOwn(place.drawn), filled(place.around, line));
    }

    std::optional<std::string> past(const Place &place, const std::string &line, const std::string &english) const {
        const Room &room = place.room;
        const int advance = font::kAdvance * room.scale;
        const std::string where(place.where);
        switch (room.fit) {
        case Fit::kWidget: {
            for (const Widget &w : _widgets)
                if (w.menu == room.menu && w.name == room.widget)
                    return pastWidth(place, line, english, w.w - 6, advance);
            return std::nullopt;
        }
        case Fit::kWidth:
            return pastWidth(place, line, english, room.pixels, advance);
        case Fit::kCentred: {
            // RaceScreen::drawCentred: from (the width - its bytes) / 2, as far as its letters.
            const auto over = [&](const std::string &s) {
                const int x = (room.pixels - int(s.size()) * advance) / 2;
                return std::max(-x, x + int(font::length(s)) * advance - room.pixels);
            };
            const int by = over(line);
            if (by <= 0 || by <= over(english))
                return std::nullopt;
            return "centred on the screen by its bytes " + where + ": " + std::to_string(by) + " pixels past its edge";
        }
        case Fit::kWrap: {
            const auto measure = [&](const std::string &s) {
                size_t widest = 0;
                const auto rows = font::wrapWords(s, room.letters);
                for (const std::string &row : rows)
                    widest = std::max(widest, font::length(row));
                return std::pair{widest, rows.size()};
            };
            const auto [widest, rows] = measure(line);
            const auto [englishWidest, englishRows] = measure(english);
            if (widest > std::max(room.letters, englishWidest))
                return "a word of " + std::to_string(widest) + " letters, past the " + std::to_string(room.letters) +
                       " of a row of " + where;
            if (rows > std::max(room.rows, englishRows))
                return std::to_string(rows) + " rows of " + std::to_string(room.letters) + " letters, " + where +
                       " shows " + std::to_string(room.rows);
            return std::nullopt;
        }
        case Fit::kHeading: {
            // Each column's word ends before the space its rows leave.
            const auto across = [](const std::string &s, size_t at) {
                return at < font::length(s) && s[text::utf8PrefixBytes(s, at)] != ' ';
            };
            for (const size_t start : room.columns)
                if (across(line, start - 1) && !across(english, start - 1))
                    return "a word runs across the edge of " + where + "' column at letter " + std::to_string(start);
            if (font::length(line) > std::max(room.letters, font::length(english)))
                return std::to_string(font::length(line)) + " letters, past the " + std::to_string(room.letters) +
                       " of " + where;
            return std::nullopt;
        }
        }
        return std::nullopt;
    }

    static std::optional<std::string> pastWidth(const Place &place, const std::string &line, const std::string &english,
                                                int pixels, int advance) {
        const size_t letters = font::length(line);
        const size_t room = size_t(std::max(0, pixels) / advance);
        const size_t englishLetters = font::length(english);
        if (letters <= std::max(room, englishLetters))
            return std::nullopt;
        std::string out = std::to_string(letters) + " letters";
        if (!place.fills.empty() || !place.drawn.empty())
            out += ", with what's put in it at its longest";
        out += ", past the " + std::to_string(room) + " of " + std::string(place.where);
        if (englishLetters > room)
            out += " (the English's " + std::to_string(englishLetters) + ")";
        return out;
    }

    const std::map<TranslationKey, std::string> &_applied;
    std::map<TranslationKey, std::string> _english;
    std::map<From, std::vector<TranslationKey>> _groups;
    std::vector<Widget> _widgets;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {
            "a driver's and a replay's name, the network's fields and chat: any letter, kept as UTF-8, their lengths in letters"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        std::vector<uint8_t> bytes;
        PeImage image;
        std::map<uint32_t, std::string> strings;
        if (!files.read(kStrings, bytes) && !parsePe(bytes, image) && !readPeStrings(bytes, image, strings))
            for (const auto &[id, english] : strings)
                if (!fontSpecification(english))
                    out.push_back(
                        {{std::string(kStrings), std::to_string(id), ""}, english, std::string(kTranslationFont)});
        if (files.has(kOwnTextFile))
            for (const std::string_view line : ownLines())
                out.push_back({{std::string(kOwnTextFile), std::string(line), ""},
                               std::string(line),
                               std::string(kTranslationFont)});
        if (!files.read(kHelpTextFile, bytes))
            for (const auto &[key, english] :
                 readHelpWords(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
                out.push_back({{std::string(kHelpTextFile), key, ""}, english, std::string(kTranslationFont)});
        for (const std::string &name : files.list()) {
            const std::string file = normalizeArchiveName(name);
            const auto keys = shownKeys(file);
            if (keys.empty() || files.read(name, bytes))
                continue;
            for (auto &[key, english] :
                 tuneText(keys, std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
                out.push_back({{file, key, ""}, english, std::string(kTranslationFont)});
        }
        for (const std::string &name : files.list()) {
            const std::string file = normalizeArchiveName(name);
            if (!rewardsFile(file) || files.read(name, bytes))
                continue;
            const std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            for (const auto &[key, place] : rewardRows(text))
                out.push_back({{file, key, ""},
                               std::string(text.substr(place.first, place.second)),
                               std::string(kTranslationFont)});
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        if (endsWith(file, ".cinfo"))
            return "cities.tsv";
        if (endsWith(file, ".info"))
            return "cars.tsv";
        if (file == kOwnTextFile)
            return std::string(kOwnTextTable);
        if (file == kHelpTextFile)
            return std::string(kHelpTable);
        if (rewardsFile(file))
            return "rewards.tsv";
        return "strings.tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        if (const auto keys = shownKeys(file); !keys.empty())
            return fillTune(file, keys, bytes, applied, out, filled);
        if (file == kOwnTextFile)
            return fillOwn(applied, out, filled);
        if (file == kHelpTextFile) {
            const std::string words = writeHelpWords(
                std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), applied, filled);
            out.assign(words.begin(), words.end());
            return Error::success();
        }
        if (rewardsFile(file))
            return fillRewards(file, bytes, applied, out, filled);
        if (file != kStrings) {
            out = bytes;
            if (filled)
                *filled = 0;
            return Error::success();
        }
        std::map<uint32_t, std::string> strings;
        for (const auto &[key, translation] : applied)
            if (key.file == file)
                strings[uint32_t(std::strtoul(key.key.c_str(), nullptr, 10))] = translation;
        if (Error e = replacePeStrings(bytes, strings, out))
            return Error::fail(std::string(kStrings) + ": " + e.message);
        if (filled)
            *filled = strings.size();
        return Error::success();
    }

    Error letters(const Archive & /*files*/, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        out.emplace(std::string(kTranslationFont), [extra = font::translationLetters(std::move(made))](
                                                       uint32_t letter) { return font::drawsLetter(letter, extra); });
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        const OwnRooms rooms(files, text, applied);
        for (const TranslatableText &line : text) {
            const auto it = applied.find(line.key);
            if (it == applied.end())
                continue;
            if (line.key.file == kOwnTextFile) {
                if (!ownTextFits(it->second))
                    out.push_back({line.key, "a line here can't hold a line's end or a tab: shown in English"});
                else if (auto detail = rooms.told(line.key.key, it->second))
                    out.push_back({line.key, std::move(*detail)});
                continue;
            }
            if (line.key.file == kHelpTextFile) {
                if (!helpWordsFit(line.english, it->second))
                    out.push_back({line.key, "a help's line keeps its pictures and links ({picture N}, "
                                             "{link N}...{/link}), each link closed: shown in English"});
                continue;
            }
            if (rewardsFile(line.key.file)) {
                if (!fitsReward(it->second))
                    out.push_back({line.key, "a message here can't hold a line's end, nor end with a comma or a space: "
                                             "shown in English"});
                else if (auto detail = pastUnlockBox(it->second))
                    out.push_back({line.key, std::move(*detail)});
                continue;
            }
            if (line.key.file == kStrings) {
                if (!isTeamName(line.key.key))
                    continue;
                if (auto detail = pastColumn(line.english, it->second, kLobbyTeamLetters, "the lobby's team column"))
                    out.push_back({line.key, std::move(*detail)});
                continue;
            }
            if (shownKeys(line.key.file).empty())
                continue;
            const bool list = line.key.key.find(' ') != std::string::npos;
            if (!fitsTune(it->second, list))
                out.push_back(
                    {line.key, list ? "a name here can't hold a line's end or a '|', the list's mark: shown in English"
                                    : "a name here can't hold a line's end: shown in English"});
            else if (isRaceName(line.key.key) && font::length(it->second) > kRaceNameLetters)
                out.push_back({line.key, std::to_string(font::length(it->second)) +
                                             " letters, the records' table shows " + std::to_string(kRaceNameLetters) +
                                             ": the rest is cut"});
            else if (line.key.key == "Description") {
                // Held to the lobby's column with teams, the narrower of its two.
                if (auto detail =
                        pastColumn(line.english, it->second, kLobbyCarLetters, "the lobby's car column, with teams,"))
                    out.push_back({line.key, std::move(*detail)});
            }
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
    text::CodePage gameCodePage(text::CodePage /*pack*/) const override { return text::CodePage::kUnicode; }
};

// A search set's files as one archive, as the adapter's are read.
class SetFiles : public Archive {
public:
    explicit SetFiles(SearchSet set) : _set(std::move(set)) {}
    // With Reluva's own for a translation to fill in, where no mod has
    // them: reluva.txt, its own lines, and reluva-help.txt, the help's
    // words, where the game has its help.
    std::vector<std::string> list() const override {
        std::vector<std::string> out = _set.list();
        for (const std::string_view name : {kOwnTextFile, kHelpTextFile})
            if (!_set.has(name) && own(name))
                out.emplace_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _set.has(name) || own(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        if (!_set.has(name) && own(name)) {
            std::string text;
            if (normalizeArchiveName(name) == kOwnTextFile) {
                text = ownTextFile(ownLines());
            } else {
                std::vector<uint8_t> help;
                if (Error e = _set.read(kHelp, help))
                    return e;
                text = helpTextFile(help);
                if (text.empty())
                    return Error::fail(std::string(kHelp) + " can't be read as a help");
            }
            out.assign(text.begin(), text.end());
            return Error::success();
        }
        return _set.read(name, out);
    }
    std::string describe() const override { return "the game's files"; }

private:
    bool own(std::string_view name) const {
        const std::string file = normalizeArchiveName(name);
        return file == kOwnTextFile || (file == kHelpTextFile && _set.has(kHelp));
    }
    SearchSet _set;
};

} // namespace

bool fontSpecification(std::string_view text) {
    size_t parts = 0;
    for (size_t at = 0;; ++parts) {
        const size_t comma = text.find(',', at);
        const std::string_view part =
            text.substr(at, comma == std::string_view::npos ? std::string_view::npos : comma - at);
        if (parts > 0) {
            std::string_view digits = part;
            while (!digits.empty() && digits.front() == ' ')
                digits.remove_prefix(1);
            if (digits.empty() || digits.find_first_not_of("0123456789") != std::string_view::npos)
                return false;
        } else if (part.empty()) {
            return false;
        }
        if (comma == std::string_view::npos)
            return parts + 1 == 5;
        at = comma + 1;
    }
}

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    return std::make_shared<Adapter>();
}

Error releaseFiles(const std::filesystem::path &install, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out) {
    SearchSet set;
    std::vector<std::string> warnings;
    if (Error e = mountGame(set, install, warnings))
        return e;
    for (size_t i = 0; i < over.size(); ++i) {
        std::vector<ContentLayerArchive> archives;
        if (Error e = openGameFolder(over[i], true, warnings, archives))
            return e;
        for (ContentLayerArchive &archive : archives)
            set.add(std::move(archive.archive), int(i + 1) * kPrioritiesPerFolder + archive.rank);
    }
    out = std::make_unique<SetFiles>(std::move(set));
    return Error::success();
}

Error loadHelp(HelpViewer &help, const SearchSet &files, const GameStrings &strings) {
    help.setSay([&strings](std::string_view english) { return strings.own(english); });
    if (std::vector<uint8_t> words; !files.read(kHelpTextFile, words)) {
        const std::string_view text(reinterpret_cast<const char *>(words.data()), words.size());
        if (helpTranslated(text))
            help.setWords(readHelpWords(text));
    }
    std::vector<uint8_t> file;
    if (Error err = files.read(kHelp, file))
        return err;
    if (Error err = help.load(std::move(file), "Midtown Madness 2 Help"))
        return Error::fail(std::string(kHelp) + ": " + err.message);
    return Error::success();
}

Error translateFiles(SearchSet &files, const ContentSession *session, const std::filesystem::path &pack,
                     std::vector<std::string> &log, font::ExtraLetters &letters) {
    letters = nullptr;
    if (!session && pack.empty())
        return Error::success();
    std::unique_ptr<Archive> all = std::make_unique<SetFiles>(std::move(files));
    files.clear();
    TranslationLettering lettering;
    const Error err = session
                          ? applyTranslation(translationAdapter(), *session, all, &log, &lettering)
                          : applyTranslationFolder(translationAdapter(), pack, pack.string(), all, &log, &lettering);
    files.add(std::move(all), 0);
    if (err || !lettering.adapter)
        return err;
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(*lettering.adapter, made))
        return e;
    letters = font::translationLetters(std::move(made));
    return Error::success();
}

} // namespace reluva::age
