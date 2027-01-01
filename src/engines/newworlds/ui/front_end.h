// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "common/types.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/formats/exe_image.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/ui/game_folder.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::newworlds {

// The game's front end (docs/engines/newworlds/systems/front-end.md#the-front-end):
// the main menu, Single Player Campaign, Game Options and Multiplayer Setup,
// laid out from STNW.exe's own dialog templates and drawn with its own
// bitmaps. The lists and text boxes are written in the game's fe8pt font.
// Network play isn't there: the multiplayer screen shows its Create and Join
// buttons in their disabled art.

// A bitmap resource (a DIB: BITMAPINFOHEADER, palette, rows): 8- or 24-bit,
// uncompressed. Rows top down, RGB.
struct DibImage {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> rgb;
};
Error decodeDib(const std::vector<uint8_t> &data, DibImage &out);

// A dialog template (DLGTEMPLATEEX, or the older DLGTEMPLATE): its size and
// font, in dialog units, and its controls.
struct DialogTemplate {
    struct Item {
        uint32_t id = 0; // 0xffffffff for the unnumbered (-1) ones
        uint32_t style = 0;
        int x = 0;
        int y = 0;
        int cx = 0;
        int cy = 0;
        uint16_t kind = 0;     // the class's ordinal (0x80 button ... 0x85 combo box), else 0
        std::string className; // a named class ("msctls_trackbar32")
        uint16_t image = 0;    // a title that is a resource ordinal ("#163" for a bitmap static)
        std::string title;
    };
    uint32_t style = 0;
    int x = 0;
    int y = 0;
    int cx = 0;
    int cy = 0;
    int pointSize = 0;
    std::string face;
    std::vector<Item> items;
};
Error parseDialog(const std::vector<uint8_t> &data, DialogTemplate &out);

// game.ini's text with the key (in [STNW]) set to the value: its line
// replaced (the first, ignoring case), else added after [STNW] (a [STNW]
// line added first when there is none).
std::string setIniValue(std::string_view gameIni, std::string_view key, std::string_view value);

// Why STNW.exe at `exe` can't give the front end its art (not an
// executable, no front-end dialogs or art), as FrontEnd::why() says it;
// empty if it can.
std::string frontEndProblem(const std::filesystem::path &exe);

/** The room a mission's title has in the front end's list, in pixels. */
struct ListRoom {
    int width = 0; ///< with no scroll bar
    int rows = 0;  ///< the lines the list shows at once
    int bar = 16;  ///< taken off the width when more missions than rows are listed
};
/**
 * The list's room as drawList draws a title: from the box's x + 3 to its
 * inner right edge. The narrower of the single-player and multiplayer
 * dialogs' lists; 0 wide where STNW.exe, its bytes `exe`, has neither.
 */
ListRoom missionListRoom(const std::vector<uint8_t> &exe);

class FrontEnd {
public:
    // files hold STNW.exe (the art) and kapla.rse (the mission list);
    // gameIni the progress and screen size, which Accept Settings writes.
    FrontEnd(Surface &screen, const Archives &archives, const GameFiles &files, GameIni gameIni, audio::Mixer *mixer);

    // Whether the exe's art was read; why not, if it wasn't.
    bool ready() const { return _ready; }
    const std::string &why() const { return _why; }

    // The main menu on the screen; with `fanfare` the game's startup sound
    // (MEDIA\startrek.wav), as each time the launcher comes up.
    void activate(bool fanfare);
    void handleEvent(const Event &ev);
    void update(uint64_t nowMs);

    // What was asked for, once.
    enum class Action { kNone, kPlay, kMovie, kQuit };
    Action take() {
        const Action a = _action;
        _action = Action::kNone;
        return a;
    }
    // For Play: the level's short name, the side ('F', 'K', 'R') and
    // cadet mode.
    const std::string &level() const { return _level; }
    char side() const { return _side; }
    bool cadet() const { return _cadet; }
    // The volumes (0-127; the game's 127, 80 and 127 at start), for the
    // session only; and the screen size Accept Settings wrote, once.
    int effectsVolume() const { return _volume[0]; }
    int musicVolume() const { return _volume[1]; }
    int voiceVolume() const { return _volume[2]; }
    bool takeResolution(int &w, int &h);

    // For tests and shots: which screen is up (0 main, 1 single player,
    // 2 options, 3 multiplayer) and the mission list's lines.
    int screenShown() const { return int(_page); }
    std::vector<std::string> listLines() const;

private:
    enum class Screen { kMain, kSingle, kOptions, kMulti };
    struct Control {
        uint32_t id = 0;
        // on the screen
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        uint16_t kind = 0;
        std::string className;
        std::string title;
        uint32_t style = 0;
        int bitmap = -1; // resource id; -1 none
        bool visible = true;
        bool contains(int px, int py) const { return visible && px >= x && py >= y && px < x + w && py < y + h; }
    };
    struct Dialog {
        DialogTemplate tpl;
        // its client area on the screen
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        std::vector<Control> controls;
        Control *find(uint32_t id);
    };

    bool loadDialog(uint16_t id, Dialog &out, const std::map<uint32_t, int> &bitmaps);
    const DibImage *bitmap(int id);
    void open(Screen s);
    void redraw();
    void drawDialog(Dialog &d);
    void drawBitmap(int id, int x, int y, int clipX, int clipY, int clipW, int clipH, bool pushed = false);
    void drawText(int x, int y, std::string_view text, Color c);
    int textWidth(std::string_view text) const;
    int lineHeight() const;
    void drawMainText(const Control &c);
    void drawList(const Control &c);
    int listShown(const Control &c) const;
    void drawTrackbar(const Control &c, int value);
    void drawCheck(const Control &c, bool on, std::string_view label);
    void drawBox(const Control &c, std::string_view text);
    void click(uint32_t id);
    Control *controlAt(int x, int y);
    Dialog &dialog(); // the screen's
    void chooseRace(uint32_t id);
    void readProgress();
    void wrapMainText();
    void setTrack(int slot, int px);

    Surface &_screen;
    GameFiles _files;
    GameIni _gameIni;
    audio::Mixer *_mixer;
    bool _ready = false;
    std::string _why;
    ExeImage _exe;
    std::map<int, DibImage> _bitmaps;
    Dialog _main;
    Dialog _single;
    Dialog _options;
    Dialog _multi;
    Screen _page = Screen::kMain;
    std::vector<GameFont> _fonts;
    const GameFont *_font = nullptr;
    bool _dirty = true;

    // The main menu's text window: the version text, or the credits
    // (About STNW swaps them), wrapped, and how far it is scrolled.
    std::string _about;
    std::string _credits;
    std::string _status;
    bool _showCredits = false;
    std::vector<std::string> _mainLines;
    int _mainScroll = 0;

    // Single player: the race button down (0 none), the list.
    std::vector<Level> _levels; // kapla.rse
    uint32_t _race = 0;
    struct Entry {
        std::string shortName;
        std::string title;
    };
    std::vector<Entry> _list;
    int _selected = -1;
    int _listScroll = 0;
    bool _cadetBox = false;
    std::array<int, 6> _reached{};
    bool _progressRead = false;

    // Options: the sliders being set, the screen size chosen.
    int _volume[3] = {127, 80, 127};
    int _editVolume[3] = {127, 80, 127};
    int _dragTrack = -1;
    uint32_t _resolutionButton = 0;
    bool _resolutionChanged = false;
    int _resolutionW = 640;
    int _resolutionH = 480;

    uint32_t _focus = 0;   // the control with the focus rectangle (0 none)
    uint32_t _pressed = 0; // the button held down (0 none)
    bool _pressedInside = false;
    Action _action = Action::kNone;
    std::string _level;
    char _side = 'F';
    bool _cadet = false;
};

} // namespace reluva::newworlds
