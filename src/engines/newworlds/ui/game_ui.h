// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/formats/texture.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// The in-game interface's look, from a side's GUI archive (fedgui, kligui,
// romgui): its frame pieces, fonts, icons and portraits, and panels drawn
// with them where recordings of play show the game's (see
// docs/engines/newworlds/systems/interface.md#the-in-game-interface). Not playable: the
// panels show what they're given.
class GameUi {
public:
    // small_ and large_ point into fonts_: a move keeps them (the vector's
    // buffer moves with it), a copy wouldn't, so there's none.
    GameUi() = default;
    GameUi(const GameUi &) = delete;
    GameUi &operator=(const GameUi &) = delete;
    GameUi(GameUi &&) = default;
    GameUi &operator=(GameUi &&) = default;

    // side: 'F', 'K' or 'R'. False if the side's GUI archive isn't there.
    bool load(const Archives &archives, char side);
    bool loaded() const { return _loaded; }

    // A framed panel as STNW.exe draws its windows (0x525100): the side's
    // sqre pieces round a black inside, the title centred in the top bar,
    // the opacity button's light at its right end. The frame's widths:
    // kFrameSide each side, kFrameTop the top bar, kFrameFoot the foot.
    static constexpr int kFrameSide = 12;
    static constexpr int kFrameTop = 17;
    static constexpr int kFrameFoot = 22;
    // The title's and the opacity button's heights are the side's (NEW
    // WORLDS' and COMMUNICATIONS' descriptors), unless given.
    // (A pop-up, the posture box, has no opacity button: opacityY -2.)
    void drawPanel(Surface &s, int x, int y, int w, int h, std::string_view title, int titleY = -1, int opacityY = -1,
                   bool opaque = true, Color fill = Color{0, 0, 0}) const;
    int opacityY() const { return _opacityY; }
    // The TRICORDER's own: its title and opacity button's heights (the
    // Federation's lower than its other panels') and its size toggle
    // (stogbut, small box or full screen) at the left of its top bar.
    int tricorderTitleY() const { return _side == 'F' ? 6 : _titleY; }
    int tricorderOpacityY() const { return _side == 'F' ? 5 : _opacityY; }
    void drawSizeToggle(Surface &s, int panelX, int panelY) const;
    // The panels' buttons, from the theme's sheets (STNW.exe's cell tables,
    // 0x523f60-0x524260: three states a sheet, rows 0, 12 and 24: dark,
    // lit, pressed). A pill (basebut; the short cell 34 x 12, the long 45 x
    // 12) drawn to w x h, its label centred; a VCR button (vcr, 19 x 12:
    // `which` 0 |<, 1 <, 2 >, 3 >|, 4 and 5 the round < and >); the close box (closebut, 12 x 12).
    static constexpr int kVcrW = 19;
    static constexpr int kButtonH = 12;
    void drawPill(Surface &s, int x, int y, int w, int h, std::string_view label, bool longPill, int state = 0) const;
    void drawVcr(Surface &s, int x, int y, int which, int state = 0) const;
    void drawClose(Surface &s, int x, int y) const;
    // Text in the side's small or larger font; returns the x after it.
    int drawSmall(Surface &s, int x, int y, std::string_view text, Color c) const;
    int drawLarge(Surface &s, int x, int y, std::string_view text, Color c) const;
    int smallWidth(std::string_view text) const;
    int smallHeight() const;
    // Word-wraps text into lines of at most width pixels in the small font.
    std::vector<std::string> wrapSmall(std::string_view text, int width) const;
    // A picture, scaled to w x h, see-through where colour-keyed.
    // Scaled to w x h; clipped: at its own size, cut to w x h.
    void drawPicture(Surface &s, const Texture &t, int x, int y, int w, int h, bool clipped = false) const;
    // A dialog's frame (the theme's corner and border pictures, kDialogEdge
    // all round, the border's outer edge outward on every side) round a
    // black inside: the game's yes/no boxes (0x535ec0).
    static constexpr int kDialogEdge = 12;
    void drawDialog(Surface &s, int x, int y, int w, int h) const;

    // A message sender's portrait where the mission gives no number: the
    // section's usual face in the race's list of 40 (command 1,
    // intelligence 2, engineering 3, security 4, science 5,
    // communications 6, medical 7), the natives' for an incoming message
    // (Taubat 11, Hubrin 12, Metar 13, Orion 14), the side's emblem
    // otherwise.
    const Texture *portraitFor(std::string_view sender, std::string_view natives) const;
    // An officer's face (its small portrait), by the index the mission
    // gives it in the race's list of 40 (docs/engines/newworlds/systems/crew.md#crew-and-efficiency).
    const Texture *officerFace(int index) const;
    // A message's face: the large portrait for its officer number (the
    // list's entry number - 1; docs/engines/newworlds/systems/tricorder.md#the-tricorder), or null.
    const Texture *messageFace(int number) const;
    const Texture *icon(std::string_view name) const; // "logo32", "shldicon", "pbattack", "science", ...
    // A building's or vehicle's small portrait by its picture's name
    // ("fhub", "fcy", "fpv"; docs/engines/newworlds/formats/gui.md#pictures), or none.
    const Texture *objectPortrait(std::string_view name) const;

    // Colours: the panel titles, ordinary text, highlighted text.
    Color titleColor() const { return _title; }
    Color textColor() const { return _text; }
    Color brightColor() const { return _bright; }

private:
    void blit(Surface &s, const Texture &t, int dx, int dy, bool flipX, bool flipY, bool transpose) const;
    // Part of a picture (sx, sy, w, h) at (dx, dy), mirrored across if flipX;
    // wrapping in the picture, as the frame's edges repeat.
    void blitPart(Surface &s, const Texture &t, int sx, int sy, int w, int h, int dx, int dy, bool flipX = false) const;
    bool _loaded = false;
    char _side = 'F';
    Texture _corner;
    Texture _border;
    Texture _wallpaper;
    // The window frame's pieces (the theme's sqre set): three corner
    // pictures (each a top corner, x 0-11, and a bottom one, x 13-24), two
    // top bars, the side, two feet; the title bar's buttons; the pills and
    // the VCR buttons.
    Texture _cornerPics[3];
    Texture _topBars[2];
    Texture _edge;
    Texture _feet[2];
    Texture _opacity;
    Texture _sizeToggle;
    Texture _pills;
    Texture _vcr;
    Texture _close;
    int _titleY = 4;
    int _opacityY = 4;
    std::map<std::string, Texture> _icons;
    std::vector<Texture> _officerFaces;                   // the race's 40 (empty where one is missing)
    std::vector<Texture> _largeFaces;                     // the same 40, large (the messages')
    std::map<std::string, Texture, std::less<>> _objects; // the small building and craft portraits
    std::map<std::string, Texture> _natives;
    std::vector<GameFont> _fonts;
    const GameFont *_small = nullptr;
    const GameFont *_large = nullptr;
    Color _title{232, 170, 40};
    Color _text{80, 160, 255};
    Color _bright{100, 230, 230};
};

} // namespace reluva::newworlds
