// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "common/types.h"
#include "engines/newworlds/model_textures.h"
#include "engines/newworlds/exe_image.h"
#include "engines/newworlds/fif.h"
#include "engines/newworlds/levels.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::newworlds {

// The game's front end (docs/formats/newworlds/exe-tables.md#the-front-end):
// the main menu, Single Player Campaign, Game Options and Multiplayer Setup,
// laid out from STNW.exe's own dialog templates and drawn with its own
// bitmaps. The lists and text boxes are written in the game's fe8pt font.
// Network play isn't there: the multiplayer screen shows its Create and Join
// buttons in their disabled art.

// A bitmap resource (a DIB: BITMAPINFOHEADER, palette, rows): 8- or 24-bit,
// uncompressed. Rows top down, RGB.
struct DibImage {
    int w = 0, h = 0;
    std::vector<uint8_t> rgb;
};
Error decodeDib(const std::vector<uint8_t>& data, DibImage& out);

// A dialog template (DLGTEMPLATEEX, or the older DLGTEMPLATE): its size and
// font, in dialog units, and its controls.
struct DialogTemplate {
    struct Item {
        uint32_t id = 0;     // 0xffffffff for the unnumbered (-1) ones
        uint32_t style = 0;
        int x = 0, y = 0, cx = 0, cy = 0;
        uint16_t kind = 0;   // the class's ordinal (0x80 button ... 0x85 combo box), else 0
        std::string className; // a named class ("msctls_trackbar32")
        uint16_t image = 0;  // a title that is a resource ordinal ("#163" for a bitmap static)
        std::string title;
    };
    uint32_t style = 0;
    int x = 0, y = 0, cx = 0, cy = 0;
    int pointSize = 0;
    std::string face;
    std::vector<Item> items;
};
Error parseDialog(const std::vector<uint8_t>& data, DialogTemplate& out);

// game.ini's text with the key (in [STNW]) set to the value: its line
// replaced (the first, ignoring case), else added after [STNW] (a [STNW]
// line added first when there is none).
std::string setIniValue(std::string_view gameIni, std::string_view key, std::string_view value);

class FrontEnd {
public:
    // gameDir holds STNW.exe (the art), kapla.rse (the mission list) and
    // game.ini (progress and screen size).
    FrontEnd(Surface& screen, const Archives& archives, const std::filesystem::path& gameDir, audio::Mixer* mixer);

    // Whether the exe's art was read; why not, if it wasn't.
    bool ready() const { return ready_; }
    const std::string& why() const { return why_; }

    // The main menu on the screen; with `fanfare` the game's startup sound
    // (MEDIA\startrek.wav), as each time the launcher comes up.
    void activate(bool fanfare);
    void handleEvent(const Event& ev);
    void update(uint64_t nowMs);

    // What was asked for, once.
    enum class Action { None, Play, Movie, Quit };
    Action take() {
        const Action a = action_;
        action_ = Action::None;
        return a;
    }
    // For Play: the level's short name, the side ('F', 'K', 'R') and
    // cadet mode.
    const std::string& level() const { return level_; }
    char side() const { return side_; }
    bool cadet() const { return cadet_; }
    // The volumes (0-127; the game's 127, 80 and 127 at start), for the
    // session only; and the screen size Accept Settings wrote, once.
    int effectsVolume() const { return volume_[0]; }
    int musicVolume() const { return volume_[1]; }
    int voiceVolume() const { return volume_[2]; }
    bool takeResolution(int& w, int& h);

    // For tests and shots: which screen is up (0 main, 1 single player,
    // 2 options, 3 multiplayer) and the mission list's lines.
    int screenShown() const { return int(page_); }
    std::vector<std::string> listLines() const;

private:
    enum class Screen { Main, Single, Options, Multi };
    struct Control {
        uint32_t id = 0;
        int x = 0, y = 0, w = 0, h = 0; // on the screen
        uint16_t kind = 0;
        std::string className, title;
        uint32_t style = 0;
        int bitmap = -1;   // resource id; -1 none
        bool visible = true;
        bool contains(int px, int py) const { return visible && px >= x && py >= y && px < x + w && py < y + h; }
    };
    struct Dialog {
        DialogTemplate tpl;
        int x = 0, y = 0, w = 0, h = 0; // its client area on the screen
        std::vector<Control> controls;
        Control* find(uint32_t id);
    };

    bool loadDialog(uint16_t id, Dialog& out, const std::map<uint32_t, int>& bitmaps);
    const DibImage* bitmap(int id);
    void open(Screen s);
    void redraw();
    void drawDialog(Dialog& d);
    void drawBitmap(int id, int x, int y, int clipX, int clipY, int clipW, int clipH, bool pushed = false);
    void drawText(int x, int y, std::string_view text, Color c);
    int textWidth(std::string_view text) const;
    int lineHeight() const;
    void drawMainText(const Control& c);
    void drawList(const Control& c);
    int listShown(const Control& c) const;
    void drawTrackbar(const Control& c, int value);
    void drawCheck(const Control& c, bool on, std::string_view label);
    void drawBox(const Control& c, std::string_view text);
    void click(uint32_t id);
    Control* controlAt(int x, int y);
    Dialog& dialog(); // the screen's
    void chooseRace(uint32_t id);
    void readProgress();
    void wrapMainText();
    void setTrack(int slot, int px);

    Surface& screen_;
    std::filesystem::path gameDir_, gameIni_;
    audio::Mixer* mixer_;
    bool ready_ = false;
    std::string why_;
    ExeImage exe_;
    std::map<int, DibImage> bitmaps_;
    Dialog main_, single_, options_, multi_;
    Screen page_ = Screen::Main;
    std::vector<GameFont> fonts_;
    const GameFont* font_ = nullptr;
    bool dirty_ = true;

    // The main menu's text window: the version text, or the credits
    // (About STNW swaps them), wrapped, and how far it is scrolled.
    std::string about_, credits_, status_;
    bool showCredits_ = false;
    std::vector<std::string> mainLines_;
    int mainScroll_ = 0;

    // Single player: the race button down (0 none), the list.
    std::vector<Level> levels_; // kapla.rse
    uint32_t race_ = 0;
    struct Entry {
        std::string shortName, title;
    };
    std::vector<Entry> list_;
    int selected_ = -1, listScroll_ = 0;
    bool cadetBox_ = false;
    std::array<int, 6> reached_{};
    bool progressRead_ = false;

    // Options: the sliders being set, the screen size chosen.
    int volume_[3] = {127, 80, 127}, editVolume_[3] = {127, 80, 127};
    int dragTrack_ = -1;
    uint32_t resolutionButton_ = 0;
    bool resolutionChanged_ = false;
    int resolutionW_ = 640, resolutionH_ = 480;

    uint32_t focus_ = 0;   // the control with the focus rectangle (0 none)
    uint32_t pressed_ = 0; // the button held down (0 none)
    bool pressedInside_ = false;
    Action action_ = Action::None;
    std::string level_;
    char side_ = 'F';
    bool cadet_ = false;
};

} // namespace reluva::newworlds
