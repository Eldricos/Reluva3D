// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/game_ui.h"

#include "common/text.h"

#include <algorithm>
#include <cctype>

namespace reluva::newworlds {

namespace {

bool loadPicture(const Archives &archives, const std::string &name, Texture &out) {
    for (const auto &a : archives)
        if (const CatEntry *e = a->find(name)) {
            std::vector<uint8_t> data;
            return !a->read(*e, data) && !decodeTexture(data, out);
        }
    return false;
}

// Each race's 40 officer faces, the small portraits (ptrt/crew/sm) in the
// order the game lists them: the mission gives each officer an index here.
// Some are shared with the natives or another race's folder.
constexpr const char *kFaces[3][40] = {
    {"f_c9_s",  "f_c33_s", "f_c7_s",  "f_c20_s", "f_c21_s", "f_c32_s", "f_c23_s",  "f_c1_s",   "k_plyr_s", "r_plyr_s",
     "taubat",  "hubrin",  "metar",   "orion",   "f_c31_s", "f_c3_s",  "f_c4_s",   "f_c5_s",   "f_c8_s",   "f_c11_s",
     "f_c12_s", "f_c13_s", "f_c14_s", "f_c34_s", "f_c16_s", "f_c19_s", "fairbk_s", "f_sarek_", "f_fox_s",  "hubrin",
     "f_c9_s",  "f_c33_s", "f_c1_s",  "f_c20_s", "f_c21_s", "f_c32_s", "f_c23_s",  "taubat",   "orion",    "hubrin"},
    {"k_c1_s",  "k_c2_s",  "k_c3_s",  "k_c4_s",  "k_c5_s",  "k_c6_s",  "k_c27_s", "f_c7_s",  "k_plyr_s", "r_plyr_s",
     "taubat",  "hubrin",  "metar",   "orion",   "k_c7_s",  "k_c8_s",  "k_c9_s",  "k_c10_s", "k_c11_s",  "k_c12_s",
     "k_c13_s", "k_c14_s", "k_c15_s", "k_c16_s", "k_c17_s", "k_c18_s", "k_c19_s", "k_c20_s", "k_c21_s",  "kirgat_s",
     "k_c1_s",  "k_c2_s",  "k_c3_s",  "k_c4_s",  "k_c5_s",  "k_c6_s",  "k_c27_s", "taubat",  "orion",    "hubrin"},
    {"r_c17_s",  "r_c18_s", "r_c19_s", "r_c20_s", "r_c21_s", "r_c24_s", "r_c25_s", "f_c7_s",  "k_plyr_s", "r_plyr_s",
     "taubat",   "hubrin",  "metar",   "orion",   "r_c1_s",  "r_c2_s",  "r_c3_s",  "r_c4_s",  "r_c5_s",   "r_c6_s",
     "r_c7_s",   "r_c8_s",  "r_c9_s",  "r_c10_s", "r_c11_s", "r_c12_s", "r_c13_s", "r_c14_s", "r_c15_s",  "jathek_s",
     "r_nark_s", "r_c18_s", "r_c19_s", "r_c20_s", "r_c21_s", "r_c24_s", "r_c25_s", "taubat",  "orion",    "hubrin"},
};

// Each sender's usual face, by its number in the race's list (STNW.exe's
// mail strings name a number each, ~NNN~, parsed at 0x52ea60; these are a
// section's usual one, as the lists are laid out): the sections' officers,
// then the natives.
constexpr std::pair<const char *, int> kSenderFaces[] = {
    {"Command", 1}, {"Operations", 1},     {"Intelligence", 2}, {"Engineering", 3}, {"Security", 4},
    {"Science", 5}, {"Communications", 6}, {"Medical", 7},      {"Starfleet", 27},
};
constexpr std::pair<const char *, int> kNativeFaces[] = {{"taubat", 11}, {"hubrin", 12}, {"metar", 13}, {"orion", 14}};

// Puts a texture's pixel down, blended by its alpha layer when it has one
// (the frame pieces' edges are smoothed that way).
void putPixel(uint8_t *o, const Texture &t, size_t i) {
    const uint8_t *p = &t.rgba[i * 4];
    if (p[3] == 0)
        return;
    const int a = t.alpha.empty() ? 255 : t.alpha[i];
    for (int c = 0; c < 3; ++c)
        o[c] = uint8_t((p[c] * a + o[c] * (255 - a)) / 255);
}

} // namespace

bool GameUi::load(const Archives &archives, char side) {
    _side = side;
    const std::string folder = side == 'K' ? "kln" : side == 'R' ? "rom" : "fed";
    const std::string base = "lbp/gui/" + folder + "/";
    _loaded =
        loadPicture(archives, base + "corner.lbp", _corner) && loadPicture(archives, base + "border.lbp", _border);
    if (!_loaded)
        return false;
    loadPicture(archives, base + "wallpapr.lbp", _wallpaper);
    // The window frame (the theme's sqre set, STNW.exe 0x526170), the title
    // bar's buttons, the pills and the VCR buttons.
    for (int i = 0; i < 3; ++i)
        loadPicture(archives, base + "sqre/asycnr0" + char('1' + i) + ".lbp", _cornerPics[i]);
    for (int i = 0; i < 2; ++i) {
        loadPicture(archives, base + "sqre/asytop0" + char('1' + i) + ".lbp", _topBars[i]);
        loadPicture(archives, base + "sqre/asybot0" + char('1' + i) + ".lbp", _feet[i]);
    }
    loadPicture(archives, base + "sqre/asybleft.lbp", _edge);
    loadPicture(archives, base + "opacbutt.lbp", _opacity);
    loadPicture(archives, base + "stogbut.lbp", _sizeToggle);
    loadPicture(archives, base + "basebut.lbp", _pills);
    loadPicture(archives, base + "vcr.lbp", _vcr);
    loadPicture(archives, base + "closebut.lbp", _close);
    // The build panels' cell (the theme's +0xe0: f-s, k_s, r_s).
    if (Texture t; loadPicture(archives,
                               base + "ptrt/" +
                                   (side == 'K'   ? "k_s"
                                    : side == 'R' ? "r_s"
                                                  : "f-s") +
                                   ".lbp",
                               t))
        _icons["cell"] = std::move(t);
    // Where the title and the opacity button sit in the top bar, by side:
    // NEW WORLDS' and COMMUNICATIONS' descriptors (0x6653e8, 0x665a68,
    // 0x6660e8; 0x669c00, 0x669df8, 0x669ff0): 4 and 4, the Romulans' 3
    // and 2.
    _titleY = side == 'R' ? 3 : 4;
    _opacityY = side == 'R' ? 2 : 4;
    // The panels' icons, and the playbook's (its orders: pbattack, ...;
    // the scans' from the shared folder).
    for (const char *n : {"logo32",   "shldicon", "pwricon",  "popnicon", "pcmdicon", "rcmdicon", "medcicon",
                          "farmicon", "crfticon", "bildicon", "closebut", "vcr",      "pbattack", "pbbombrd",
                          "pbcaptre", "pbdefend", "pbmove",   "pbprohre", "pbprotct", "pbreturn"}) {
        Texture t;
        if (loadPicture(archives, base + n + ".lbp", t))
            _icons[n] = std::move(t);
    }
    for (const char *n : {"science", "medical", "engine", "fedaln", "klnaln", "romaln", "tbalmt", "hbalmt", "mtalmt",
                          "orionaln", "rromaln", "rtaualn"}) {
        Texture t;
        if (loadPicture(archives, std::string("lbp/gui/") + n + ".lbp", t))
            _icons[n] = std::move(t);
    }
    // The officers' faces: from the side's own folder, else whichever
    // race's has the picture (f_c7 in the Klingon and Romulan lists, the
    // other races' player faces).
    for (const char *stem : kFaces[side == 'K' ? 1 : side == 'R' ? 2 : 0]) {
        Texture t;
        for (const char *f : {folder.c_str(), "fed", "kln", "rom"})
            if (loadPicture(archives, std::string("lbp/gui/") + f + "/ptrt/crew/sm/" + stem + ".lbp", t))
                break;
        _officerFaces.push_back(std::move(t));
        // The large one: the same name without "_s" (three are spelt
        // otherwise).
        std::string large = stem;
        if (large == "f_sarek_")
            large = "f_sarek";
        else if (large == "kirgat_s")
            large = "k_kirgat";
        else if (large == "r_nark_s")
            large = "r_narok";
        else if (large.size() > 2 && large.compare(large.size() - 2, 2, "_s") == 0)
            large.resize(large.size() - 2);
        Texture l;
        for (const char *f : {folder.c_str(), "fed", "kln", "rom"})
            if (loadPicture(archives, std::string("lbp/gui/") + f + "/ptrt/crew/lg/" + large + ".lbp", l))
                break;
        _largeFaces.push_back(std::move(l));
    }
    // The portraits of the side's buildings and craft, small ("fhub_s") and large ("fhub").
    for (const char *portraitDir : {"ptrt/build/sm/", "ptrt/craft/sm/", "ptrt/build/lg/", "ptrt/craft/lg/"}) {
        const std::string under = base + portraitDir;
        for (const auto &a : archives)
            for (const CatEntry &e : a->entries())
                if (e.name.rfind(under, 0) == 0 && e.name.size() > under.size() + 4 &&
                    e.name.compare(e.name.size() - 4, 4, ".lbp") == 0) {
                    const std::string stem = e.name.substr(under.size(), e.name.size() - under.size() - 4);
                    Texture t;
                    if (!_objects.count(stem) && loadPicture(archives, e.name, t))
                        _objects[stem] = std::move(t);
                }
    }
    for (const char *n : {"taubat", "metar", "hubrin", "orion"}) {
        Texture t;
        if (loadPicture(archives, base + "ptrt/crew/lg/" + n + ".lbp", t))
            _natives[n] = std::move(t);
    }
    // Fonts: the panel titles in fepnttle, the rest in fe5pt, whatever the
    // side. Recordings of the game's Klingon and Romulan HUDs show these
    // (the titles' and lines' widths match them to a pixel or two, and
    // their letters are plain), not the sides' own kl/rm fonts, whose R
    // reads as a 9 and N as a D.
    _fonts = loadGameFonts(archives);
    for (const GameFont &g : _fonts) {
        if (g.name == "fnt/fe5pt")
            _small = &g;
        if (g.name == "fnt/fepnttle")
            _large = &g;
    }
    // The colours, as the recordings show them: the lines blue, the titles
    // orange (Klingon) or white (Federation, Romulan).
    _text = {25, 128, 235};
    _title = side == 'K' ? Color{240, 150, 40} : Color{255, 255, 255};
    return true;
}

void GameUi::blit(Surface &s, const Texture &t, int dx, int dy, bool flipX, bool flipY, bool transpose) const {
    const int w = transpose ? t.height : t.width;
    const int h = transpose ? t.width : t.height;
    for (int y = 0; y < h; ++y) {
        if (dy + y < 0 || dy + y >= s.h)
            continue;
        uint8_t *row = s.row(dy + y);
        for (int x = 0; x < w; ++x) {
            if (dx + x < 0 || dx + x >= s.w)
                continue;
            int sx = transpose ? y : x;
            int sy = transpose ? x : y;
            if (flipX)
                sx = t.width - 1 - sx;
            if (flipY)
                sy = t.height - 1 - sy;
            putPixel(row + (dx + x) * 4, t, size_t(sy) * size_t(t.width) + size_t(sx));
        }
    }
}

void GameUi::drawDialog(Surface &s, int x0, int y0, int w, int h) const {
    const int e = kDialogEdge;
    for (int y = std::max(0, y0); y < std::min(s.h, y0 + h); ++y) {
        uint8_t *row = s.row(y);
        for (int x = std::max(0, x0); x < std::min(s.w, x0 + w); ++x) {
            const int dx = x - x0;
            const int dy = y - y0;
            const int fromLeft = dx;
            const int fromRight = w - 1 - dx;
            const int fromTop = dy;
            const int fromBottom = h - 1 - dy;
            const int across = std::min(fromLeft, fromRight);
            const int down = std::min(fromTop, fromBottom);
            uint8_t *o = row + x * 4;
            if (across >= e && down >= e) { // the inside, black
                o[0] = o[1] = o[2] = 0;
                continue;
            }
            const Texture *t = nullptr;
            int tx = 0;
            int ty = 0;
            if (across < e && down < e) { // a corner, mirrored to its place
                t = &_corner, tx = across, ty = down;
            } else if (down < e) { // the top or bottom edge, tiled along it
                t = &_border, tx = (dx - e) % std::max(1, _border.width), ty = down;
            } else { // a side: the border turned
                t = &_border, tx = (dy - e) % std::max(1, _border.width), ty = across;
            }
            if (t->rgba.empty() || tx >= t->width || ty >= t->height)
                continue;
            putPixel(o, *t, size_t(ty) * size_t(t->width) + size_t(tx));
        }
    }
}

void GameUi::drawPicture(Surface &s, const Texture &t, int x0, int y0, int w, int h, bool clipped) const {
    if (clipped)
        w = std::min(w, t.width), h = std::min(h, t.height);
    if (t.rgba.empty() || w <= 0 || h <= 0)
        return;
    for (int y = 0; y < h; ++y) {
        if (y0 + y < 0 || y0 + y >= s.h)
            continue;
        uint8_t *row = s.row(y0 + y);
        const int sy = clipped ? y : y * t.height / h;
        for (int x = 0; x < w; ++x) {
            if (x0 + x < 0 || x0 + x >= s.w)
                continue;
            putPixel(row + (x0 + x) * 4, t, size_t(sy) * size_t(t.width) + size_t(clipped ? x : x * t.width / w));
        }
    }
}

void GameUi::blitPart(Surface &s, const Texture &t, int sx, int sy, int w, int h, int dx, int dy, bool flipX) const {
    if (t.rgba.empty())
        return;
    for (int y = 0; y < h; ++y) {
        if (dy + y < 0 || dy + y >= s.h)
            continue;
        uint8_t *row = s.row(dy + y);
        const int ty = (sy + y) % t.height;
        for (int x = 0; x < w; ++x) {
            if (dx + x < 0 || dx + x >= s.w)
                continue;
            const int tx = (sx + (flipX ? w - 1 - x : x)) % t.width;
            putPixel(row + (dx + x) * 4, t, size_t(ty) * size_t(t.width) + size_t(tx));
        }
    }
}

void GameUi::drawPanel(Surface &s, int x, int y, int w, int h, std::string_view title, int titleY, int opacityY,
                       bool opaque, Color fill) const {
    titleY = titleY < 0 ? _titleY : titleY, opacityY = opacityY == -1 ? _opacityY : opacityY;
    constexpr int kSide = kFrameSide;
    constexpr int kTop = kFrameTop;
    constexpr int kFoot = kFrameFoot;
    const int iw = w - 2 * kSide;
    const int ih = h - kTop - kFoot;
    // The inside: black (the HUD windows' fill colour, 0), or the fill given.
    for (int yy = std::max(0, y + kTop); yy < std::min(s.h, y + h - kFoot); ++yy) {
        uint8_t *row = s.row(yy);
        for (int xx = std::max(0, x + kSide); xx < std::min(s.w, x + w - kSide); ++xx)
            row[xx * 4] = fill.r, row[xx * 4 + 1] = fill.g, row[xx * 4 + 2] = fill.b;
    }
    // The HUD panels' style: every corner from the first picture but the
    // top right, from the third; the first top bar and foot. Each corner is
    // cut from its picture (top x 0-11, y 0-16; bottom x 13-24, y 0-21),
    // the right-hand ones mirrored; the edges repeat at their own size
    // from the inside's edge.
    const Texture &corners = _cornerPics[0];
    if (iw > 0) {
        blitPart(s, _topBars[0], 0, 0, iw, kTop, x + kSide, y);
        blitPart(s, _feet[0], 0, 0, iw, kFoot, x + kSide, y + h - kFoot);
    }
    if (ih > 0) {
        blitPart(s, _edge, 0, 0, kSide, ih, x, y + kTop);
        blitPart(s, _edge, 0, 0, kSide, ih, x + w - kSide, y + kTop, true);
    }
    blitPart(s, corners, 0, 0, kSide, kTop, x, y);
    blitPart(s, _cornerPics[2], 0, 0, kSide, kTop, x + w - kSide, y, true);
    blitPart(s, corners, 13, 0, kSide, kFoot, x, y + h - kFoot);
    blitPart(s, corners, 13, 0, kSide, kFoot, x + w - kSide, y + h - kFoot, true);
    // The title, centred; the opacity button (on: its light over it) 19
    // in from the right (143 in the 162-wide panels, 301 in the 320).
    if (!title.empty()) {
        const int tw = _large ? _large->textWidth(title) : 0;
        drawLarge(s, x + (w - tw) / 2, y + titleY, title, _title);
    }
    if (opacityY != -2) {
        blitPart(s, _opacity, 0, 0, 12, 12, x + w - 19, y + opacityY);
        if (opaque) // (its light: the panel doesn't fade)
            blitPart(s, _opacity, 16, 16, 12, 12, x + w - 19, y + opacityY);
    }
}

void GameUi::drawSizeToggle(Surface &s, int panelX, int panelY) const {
    // (Its place by side: the Federation's (6, 5), the Klingons' (4, 4),
    // the Romulans' (4, 3).)
    const int tx = _side == 'F' ? 6 : 4;
    const int ty = _side == 'F' ? 5 : _side == 'K' ? 4 : 3;
    blitPart(s, _sizeToggle, 0, 0, 12, 12, panelX + tx, panelY + ty);
}

void GameUi::drawPill(Surface &s, int x, int y, int w, int h, std::string_view label, bool longPill, int state) const {
    // The cell scaled to the button's rectangle.
    const int cw = longPill ? 45 : 34;
    const int cx = longPill ? 34 : 0;
    const int cy = std::clamp(state, 0, 2) * kButtonH;
    if (!_pills.rgba.empty() && w > 0 && h > 0)
        for (int yy = 0; yy < h; ++yy) {
            if (y + yy < 0 || y + yy >= s.h)
                continue;
            uint8_t *row = s.row(y + yy);
            const int ty = cy + yy * kButtonH / h;
            for (int xx = 0; xx < w; ++xx)
                if (x + xx >= 0 && x + xx < s.w)
                    putPixel(row + (x + xx) * 4, _pills, size_t(ty) * size_t(_pills.width) + size_t(cx + xx * cw / w));
        }
    // The label in the small font, centred: a light grey, white lit, a
    // darker grey pressed (the button draw 0x539fc0's colours 0x6639d0-d8).
    static constexpr Color kLabel[3] = {{208, 208, 208}, {255, 255, 255}, {160, 160, 160}};
    if (_small && !label.empty())
        _small->drawText(s, x + (w - _small->textWidth(label)) / 2 + 1, y + (h - _small->size) / 2, label,
                         kLabel[std::clamp(state, 0, 2)]);
}

void GameUi::drawVcr(Surface &s, int x, int y, int which, int state) const {
    // |<, the square <, the square >, >|; the round < and >.
    static constexpr int kColumns[6] = {38, 76, 95, 57, 0, 19};
    blitPart(s, _vcr, kColumns[std::clamp(which, 0, 5)], std::clamp(state, 0, 2) * kButtonH, kVcrW, kButtonH, x, y);
}

void GameUi::drawClose(Surface &s, int x, int y) const {
    blitPart(s, _close, 0, 0, 12, 12, x, y);
}

int GameUi::drawSmall(Surface &s, int x, int y, std::string_view text, Color c) const {
    return _small ? _small->drawText(s, x, y, text, c) : x;
}

int GameUi::drawLarge(Surface &s, int x, int y, std::string_view text, Color c) const {
    return _large ? _large->drawText(s, x, y, text, c) : drawSmall(s, x, y, text, c);
}

int GameUi::smallWidth(std::string_view text) const {
    return _small ? _small->textWidth(text) : 0;
}

int GameUi::smallHeight() const {
    return _small ? _small->lineHeight : 9;
}

std::vector<std::string> GameUi::wrapSmall(std::string_view text, int width) const {
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        const size_t space = std::min(text.find(' ', i), text.size());
        const std::string word(text.substr(i, space - i));
        const std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && smallWidth(next) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = next;
        }
        i = space + 1;
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

const Texture *GameUi::portraitFor(std::string_view sender, std::string_view natives) const {
    for (const auto &[section, number] : kSenderFaces)
        if (sender.rfind(section, 0) == 0)
            if (const Texture *face = messageFace(number))
                return face;
    if (sender.rfind("Incoming", 0) == 0) {
        for (const auto &[name, number] : kNativeFaces)
            if (natives == name)
                if (const Texture *face = messageFace(number))
                    return face;
        const auto it = _natives.find(std::string(natives));
        if (it != _natives.end())
            return &it->second;
    }
    return icon("logo32");
}

const Texture *GameUi::officerFace(int index) const {
    if (index < 0 || size_t(index) >= _officerFaces.size() || _officerFaces[size_t(index)].rgba.empty())
        return nullptr;
    return &_officerFaces[size_t(index)];
}

const Texture *GameUi::messageFace(int number) const {
    if (number < 1 || size_t(number) > _largeFaces.size() || _largeFaces[size_t(number - 1)].rgba.empty())
        return nullptr;
    return &_largeFaces[size_t(number - 1)];
}

const Texture *GameUi::objectPortrait(std::string_view name) const {
    const auto it = _objects.find(name);
    return it == _objects.end() ? nullptr : &it->second;
}

const Texture *GameUi::icon(std::string_view name) const {
    const auto it = _icons.find(std::string(name));
    return it == _icons.end() ? nullptr : &it->second;
}

} // namespace reluva::newworlds
