// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/formats/menus.h"

#include "common/text.h"

#include <cstdlib>
#include <utility>

namespace reluva::hasbroclassic {

namespace {

constexpr size_t kMenuFields = 11;
constexpr size_t kPartFields = 10;

// The lines the program reads: not the blank ones, nor those that '#' or
// ';' makes a comment.
class Lines {
public:
    explicit Lines(std::string_view text) {
        for (const std::string &line : text::split(text, '\n')) {
            std::string kept = text::trim(line);
            if (!kept.empty() && kept[0] != '#' && kept[0] != ';')
                _lines.push_back(std::move(kept));
        }
    }
    bool next(std::string &line) {
        if (_at == _lines.size())
            return false;
        line = _lines[_at++];
        return true;
    }

private:
    std::vector<std::string> _lines;
    size_t _at = 0;
};

// What's after a field's name. The program goes by the fields' order: the
// names differ (FONTTYPE, SPEED), and it doesn't look at them.
bool fieldValue(const std::string &line, std::string &value) {
    const size_t colon = line.find(':');
    if (colon == std::string::npos)
        return false;
    value = text::trim(std::string_view(line).substr(colon + 1));
    return true;
}

std::vector<int> numbers(const std::string &value) {
    std::vector<int> out;
    if (!value.empty())
        for (const std::string &part : text::split(value, ','))
            out.push_back(std::atoi(part.c_str()));
    return out;
}

int firstNumber(const std::string &value) {
    return std::atoi(value.c_str());
}

// The first line and those after it, `count` in all, as their values.
Error readFields(Lines &lines, const std::string &file, std::string line, size_t count,
                 std::vector<std::string> &values) {
    values.clear();
    while (true) {
        std::string value;
        if (!fieldValue(line, value))
            return Error::fail(file + " has a line where a field should be: " + line);
        values.push_back(std::move(value));
        if (values.size() == count)
            return Error::success();
        if (!lines.next(line))
            return Error::fail(file + " ends within a menu");
    }
}

Error readMenus(std::string_view text, const std::string &file, std::vector<Menu> &out) {
    Lines lines(text);
    std::string line;
    std::vector<std::string> v;
    bool inMenu = false;
    while (lines.next(line)) {
        if (line[0] == '~')
            return Error::success();
        if (line[0] == '*') {
            inMenu = false;
            continue;
        }
        if (Error e = readFields(lines, file, line, inMenu ? kPartFields : kMenuFields, v))
            return e;
        if (!inMenu) {
            Menu menu;
            const std::vector<int> ids = numbers(v[0]);
            menu.file = file;
            menu.id = ids.empty() ? 0 : ids[0];
            menu.area = ids.size() > 1 ? ids[1] : 0;
            menu.type = firstNumber(v[1]);
            menu.picture = firstNumber(v[4]);
            menu.text = v[10];
            out.push_back(std::move(menu));
            inMenu = true;
            continue;
        }
        MenuPart part;
        part.id = firstNumber(v[0]);
        part.type = firstNumber(v[1]);
        part.font = firstNumber(v[2]);
        part.active = firstNumber(v[3]) != 0;
        part.pictures = numbers(v[4]);
        part.share = firstNumber(v[7]);
        part.sound = firstNumber(v[8]);
        part.text = v[9];
        out.back().parts.push_back(std::move(part));
    }
    return Error::fail(file + " has no end");
}

} // namespace

Error readMenuScript(std::string_view text,
                     const std::function<bool(const std::string &name, std::string &text)> &include, MenuScript &out) {
    out = {};
    MenuScript script;
    Lines lines(text);
    std::string line;
    bool settings = false; // the three between the pictures' files and the fonts
    while (lines.next(line)) {
        if (line[0] == '~') {
            out = std::move(script);
            return Error::success();
        }
        if (line[0] == '$') {
            const std::string name = text::trim(std::string_view(line).substr(1));
            std::string included;
            if (!include(name, included))
                return Error::fail("the menus' " + name + " isn't there");
            if (Error e = readMenus(included, name, script.menus))
                return e;
        } else if (line.find(':') != std::string::npos) {
            settings = true;
        } else {
            (settings ? script.fonts : script.pictureFiles).push_back(line);
        }
    }
    return Error::fail("the menus' script has no end");
}

std::string menuPictureFile(const Menu &menu) {
    // Each area's own, by the numbers the program loads them to.
    switch (menu.area) {
    case 2:
        return "selectcard.obj"; // 0x563e66
    case 3:
        return "classic.obj";
    case 4:
        return "login.obj";
    case 6:
        return "variations.obj"; // 0x565993
    case 7:
        return "nameplate.obj";
    case 11:
        return "highscore.obj"; // 0x55f485
    case 12:
        return text::equalsIgnoreCase(menu.file, "credits.inc") ? "credits.obj" : "options.obj"; // 0x55e0e4, 0x55e1ab
    case 8:
        break;
    default:
        return {};
    }
    // Area 8 is the screen shown: the choice before a game, or the game.
    static const std::pair<const char *, const char *> kScreens[] = {
        {"startgame.inc", "startgame.obj"},                   // 0x564b75
        {"Opponent_Selection.inc", "Opponent_Selection.obj"}, // 0x562a98
        {"Rummy.inc", "Rummy.obj"},                           // 0x5021ca
        {"FreePark.inc", "freepark.obj"},                     // 0x4ec5fc
        {"Spades.inc", "Spades.obj"},                         // 0x51bed0
        {"racko.inc", "racko.obj"},                           // 0x50789f
        {"Hearts.inc", "hearts.obj"},                         // 0x51315f
        {"Rook.inc", "rook.obj"},                             // 0x4f65d8
        {"Cribbage.inc", "Cribbage.obj"},                     // 0x52abdd
        {"MilleBornes.inc", "MilleBornes.obj"},               // 0x4dc849
        {"solitaire.inc", "solitaire.obj"},                   // 0x4fd0d2
        // The boxes that ask are in every game's, by the same numbers.
        {"dialogs.inc", "Rummy.obj"},
        // Choosing how to play with others (0x566818 to 0x569ae7).
        {"netsetup.inc", "netsetup.obj"},
        {"ipx.inc", "netsetup.obj"},
        {"tcpip.inc", "netsetup.obj"},
        {"modem.inc", "netsetup.obj"},
        {"staging.inc", "netsetup.obj"},
        {"chat.inc", "netsetup.obj"},
        {"hotseat.inc", "netsetup.obj"},
    };
    for (const auto &[script, pictures] : kScreens)
        if (text::equalsIgnoreCase(menu.file, script))
            return pictures;
    return {};
}

} // namespace reluva::hasbroclassic
