// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/front_end.h"

#include "audio/decode.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/ui/mission_surface.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <sstream>

namespace reluva::newworlds {

namespace {

uint16_t le16(const std::vector<uint8_t> &d, size_t o) {
    return o + 2 <= d.size() ? uint16_t(d[o] | d[o + 1] << 8) : 0;
}
uint32_t le32(const std::vector<uint8_t> &d, size_t o) {
    return uint32_t(le16(d, o)) | uint32_t(le16(d, o + 2)) << 16;
}

// --- STNW.exe's front end (docs/engines/newworlds/systems/front-end.md#the-front-end) -----------------------

// The dialogs' resource ids.
constexpr uint16_t kMainDialog = 0x69;
constexpr uint16_t kSingleDialog = 0xa4;
constexpr uint16_t kOptionsDialog = 0xb5;
constexpr uint16_t kMultiDialog = 0x83;
// The text the main menu's window shows (0x653304, the version and
// copyright; 0x653308 the credits, for About STNW), and the multiplayer
// screen's game name and status as they are with no DirectPlay
// (0x634b80 "Game 1", 0x634cac).
constexpr uint32_t kAboutText = 0x653304;
constexpr uint32_t kCreditsText = 0x653308;
constexpr uint32_t kGameName = 0x634b80;
constexpr uint32_t kNoNetwork = 0x634cac;

// Control ids.
constexpr uint32_t kExit = 2;
constexpr uint32_t kMainText = 0x3fc;
constexpr uint32_t kPlayMovie = 0x3fd;
constexpr uint32_t kMultiplayer = 0x400;
constexpr uint32_t kAbout = 0x402;
constexpr uint32_t kSinglePlayer = 0x418;
constexpr uint32_t kOptions = 0x458;
constexpr uint32_t kOldInterface = 0x452;
constexpr uint32_t kFederation = 0x442;
constexpr uint32_t kRomulan = 0x443;
constexpr uint32_t kKlingon = 0x444;
constexpr uint32_t kTutorial = 0x455;
constexpr uint32_t kList = 0x41b;
constexpr uint32_t kBack = 0x43e;
constexpr uint32_t kPlay = 0x43f;
constexpr uint32_t kPlayDisabled = 0x46f;
constexpr uint32_t kCadet = 0x47f;
constexpr uint32_t kEffects = 0x459;
constexpr uint32_t kMusic = 0x461;
constexpr uint32_t kVoice = 0x462;
constexpr uint32_t kAccept = 0x463;
constexpr uint32_t kCancel = 0x40c;
constexpr uint32_t kRes640 = 0x47b;
constexpr uint32_t kRes800 = 0x47c;
constexpr uint32_t kRes1024 = 0x47d;
constexpr uint32_t kCount = 0x44f;
constexpr uint32_t kSpin = 0x450;
constexpr int kListItem = 13;   // a list's lines: MS Sans Serif 8's height
constexpr int kTrackInset = 15; // the slider thumb's middle at the ends
constexpr uint32_t kCreate = 0x409;
constexpr uint32_t kJoin = 0x40a;
constexpr uint32_t kHostDisabled = 0x46a;
constexpr uint32_t kJoinDisabled = 0x417;
constexpr uint32_t kGameNameBox = 0x448;
constexpr uint32_t kStatusBox = 0x3f1;
constexpr uint32_t kProvider = 0x3f2;
constexpr uint32_t kBroadband = 0x47e;

// Each button's picture (BM_SETIMAGE at WM_INITDIALOG, the bitmaps loaded
// just before: 0x416f70, 0x417100, 0x417260 and the main menu's 0x4bfba0).
const std::map<uint32_t, int> kMainArt = {{kSinglePlayer, 173}, {kMultiplayer, 170}, {kOptions, 180},
                                          {kPlayMovie, 169},    {kAbout, 168},       {kExit, 122}};
const std::map<uint32_t, int> kSingleArt = {{kPlay, 208},    {kPlayDisabled, 209}, {kBack, 207},    {kFederation, 193},
                                            {kRomulan, 195}, {kKlingon, 194},      {kTutorial, 210}};
const std::map<uint32_t, int> kOptionsArt = {
    {kAccept, 213}, {kCancel, 212}, {kRes640, 242}, {kRes800, 243}, {kRes1024, 241}};
const std::map<uint32_t, int> kMultiArt = {{kCreate, 138},       {kJoin, 1013},  {kHostDisabled, 204},
                                           {kJoinDisabled, 159}, {kCancel, 139}, {kFederation, 193},
                                           {kRomulan, 195},      {kKlingon, 194}};

// Dialog units to pixels (MapDialogRect): x by a quarter, y by an eighth of
// the font's average character size: MS Sans Serif 8 6 x 13 (the
// single-player dialog in the recordings: Play at 251, 264 at 376, 429);
// Times New Roman 10 8 x 15 (a recording of the main menu: its text window,
// 147, 33, 179 x 73, at 294, 62 and running off the screen's right edge,
// its scroll bar out of sight; the buttons 194 x 22 at 68 and 270).
struct BaseUnits {
    int x = 6;
    int y = 13;
};
BaseUnits baseUnits(const DialogTemplate &t) {
    std::string face = t.face;
    std::transform(face.begin(), face.end(), face.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (face.find("times") != std::string::npos)
        return {8, 15};
    return {6, 13};
}
int mulDiv(int a, int b, int c) {
    return a >= 0 ? (a * b * 2 + c) / (2 * c) : -((-a * b * 2 + c) / (2 * c));
}

// Windows' colours, for what the game leaves to Windows (the button
// faces round the pictures, the selection, the check box and scroll bars),
// as the recordings show them.
constexpr Color kWhite{255, 255, 255};
constexpr Color kBlack{0, 0, 0};
constexpr Color kFace{240, 240, 240};
constexpr Color kShadow{160, 160, 160};
constexpr Color kDarkShadow{105, 105, 105};
constexpr Color kLight{227, 227, 227};
constexpr Color kHighlight{51, 153, 255};
constexpr Color kTrack{240, 240, 240};
constexpr Color kThumb{205, 205, 205};
constexpr Color kEdge{130, 130, 130};

// The thin frame the recordings show round the lists and text boxes:
// grey above and left, white below and right.
void thinFrame(Surface &s, int x, int y, int w, int h) {
    fillRect(s, x, y, w, 1, kEdge), fillRect(s, x, y, 1, h, kEdge);
    fillRect(s, x, y + h - 1, w, 1, kLight), fillRect(s, x + w - 1, y, 1, h, kLight);
}

// The dotted focus rectangle.
void focusRect(Surface &s, int x, int y, int w, int h) {
    for (int i = 0; i < w; i += 2)
        plot(s, x + i, y, kBlack), plot(s, x + i, y + h - 1, kBlack);
    for (int i = 0; i < h; i += 2)
        plot(s, x, y + i, kBlack), plot(s, x + w - 1, y + i, kBlack);
}

// A raised (or, pushed, sunken) 3-D box's edges.
void edges(Surface &s, int x, int y, int w, int h, bool sunken) {
    const Color tl = sunken ? kShadow : kWhite;
    const Color br = sunken ? kWhite : kDarkShadow;
    const Color tl2 = sunken ? kDarkShadow : kLight;
    const Color br2 = sunken ? kLight : kShadow;
    fillRect(s, x, y, w, 1, tl), fillRect(s, x, y, 1, h, tl);
    fillRect(s, x, y + h - 1, w, 1, br), fillRect(s, x + w - 1, y, 1, h, br);
    fillRect(s, x + 1, y + 1, w - 2, 1, tl2), fillRect(s, x + 1, y + 1, 1, h - 2, tl2);
    fillRect(s, x + 1, y + h - 2, w - 2, 1, br2), fillRect(s, x + w - 2, y + 1, 1, h - 2, br2);
}

void arrow(Surface &s, int cx, int cy, int dir, Color c) { // dir: -1 up, 1 down
    for (int i = 0; i < 4; ++i)
        fillRect(s, cx - i, cy + (dir < 0 ? i - 2 : 1 - i), 2 * i + 1, 1, c);
}

// The exe's text (ExeImage::cstr, its Latin-1 bytes as UTF-8) for the
// game's fonts: Windows-1252's trademark sign (0x99) spelled out, the fonts
// having Latin-1 only.
std::string fromExe(const std::string &text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (static_cast<unsigned char>(text[i]) == 0xc2 && i + 1 < text.size() &&
            static_cast<unsigned char>(text[i + 1]) == 0x99)
            out += "TM", ++i;
        else
            out += text[i];
    }
    return out;
}

} // namespace

// --- Resources -----------------------------------------------------------------

Error decodeDib(const std::vector<uint8_t> &d, DibImage &out) {
    const uint32_t header = le32(d, 0);
    if (header < 40 || d.size() < header)
        return Error::fail("not a bitmap");
    const int32_t w = int32_t(le32(d, 4));
    const int32_t h = int32_t(le32(d, 8));
    const int bits = le16(d, 14);
    const uint32_t compression = le32(d, 16);
    uint32_t colours = le32(d, 32);
    if (w <= 0 || h == 0 || w > 4096 || std::abs(h) > 4096 || compression != 0 || (bits != 8 && bits != 24))
        return Error::fail("unsupported bitmap");
    if (bits == 8 && colours == 0)
        colours = 256;
    if (bits == 24)
        colours = 0;
    const size_t palette = header;
    const size_t pixels = header + size_t(colours) * 4;
    const size_t stride = (size_t(w) * size_t(bits) / 8 + 3) & ~size_t(3);
    const int rows = std::abs(h);
    if (pixels + stride * size_t(rows) > d.size())
        return Error::fail("bitmap cut short");
    out.w = w, out.h = rows;
    out.rgb.assign(size_t(w) * size_t(rows) * 3, 0);
    for (int y = 0; y < rows; ++y) {
        const uint8_t *src = d.data() + pixels + stride * size_t(h > 0 ? rows - 1 - y : y);
        uint8_t *dst = out.rgb.data() + size_t(y) * size_t(w) * 3;
        for (int x = 0; x < w; ++x, dst += 3) {
            const uint8_t *p =
                bits == 24 ? src + x * 3 : d.data() + palette + size_t(std::min<uint32_t>(src[x], colours - 1)) * 4;
            dst[0] = p[2], dst[1] = p[1], dst[2] = p[0];
        }
    }
    return Error::success();
}

Error parseDialog(const std::vector<uint8_t> &d, DialogTemplate &out) {
    out = DialogTemplate{};
    size_t o = 0;
    auto u16 = [&] {
        const uint16_t v = le16(d, o);
        o += 2;
        return v;
    };
    auto u32 = [&] {
        const uint32_t v = le32(d, o);
        o += 4;
        return v;
    };
    auto wide = [&] {
        std::string s;
        while (o + 2 <= d.size()) {
            const uint16_t c = u16();
            if (!c)
                break;
            if (c < 0x80)
                s += char(c);
            else if (c < 0x800)
                s += char(0xc0 | c >> 6), s += char(0x80 | (c & 0x3f));
            else
                s += char(0xe0 | c >> 12), s += char(0x80 | (c >> 6 & 0x3f)), s += char(0x80 | (c & 0x3f));
        }
        return s;
    };
    // A name or an ordinal (0xffff then the number); 0 for none.
    auto nameOrOrdinal = [&](uint16_t &ordinal, std::string &name) {
        ordinal = 0, name.clear();
        if (le16(d, o) == 0xffff) {
            o += 2;
            ordinal = u16();
        } else
            name = wide();
    };
    if (d.size() < 26)
        return Error::fail("dialog cut short");
    const bool ex = le16(d, 0) == 1 && le16(d, 2) == 0xffff;
    if (ex) {
        o = 8; // version, signature, help id
        u32(); // extended style
        out.style = u32();
    } else {
        out.style = u32();
        u32();
    }
    const int count = u16();
    out.x = int16_t(u16()), out.y = int16_t(u16()), out.cx = int16_t(u16()), out.cy = int16_t(u16());
    uint16_t ord;
    std::string name;
    nameOrOrdinal(ord, name); // menu
    nameOrOrdinal(ord, name); // class
    wide();                   // caption
    if (out.style & 0x40) {   // DS_SETFONT
        out.pointSize = u16();
        if (ex)
            u16(), o += 2; // weight, italic, charset
        out.face = wide();
    }
    for (int i = 0; i < count; ++i) {
        o = (o + 3) & ~size_t(3);
        if (o >= d.size())
            return Error::fail("dialog cut short");
        DialogTemplate::Item it;
        if (ex) {
            u32(), u32(); // help id, extended style
            it.style = u32();
        } else {
            it.style = u32();
            u32();
        }
        it.x = int16_t(u16()), it.y = int16_t(u16()), it.cx = int16_t(u16()), it.cy = int16_t(u16());
        it.id = ex ? u32() : u16();
        if (!ex && it.id == 0xffff)
            it.id = 0xffffffff;
        nameOrOrdinal(it.kind, it.className);
        nameOrOrdinal(it.image, it.title);
        const uint16_t extra = u16();
        o += extra;
        if (o > d.size())
            return Error::fail("dialog cut short");
        out.items.push_back(std::move(it));
    }
    return Error::success();
}

std::string setIniValue(std::string_view text, std::string_view key, std::string_view value) {
    auto lower = [](std::string_view s) {
        std::string r(s);
        std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return r;
    };
    const std::string want = lower(key);
    const std::string line = std::string(key) + "=" + std::string(value);
    const std::string eol = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
    size_t at = 0;
    size_t section = std::string_view::npos;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        const size_t next = end == std::string_view::npos ? text.size() : end + 1;
        if (end == std::string_view::npos)
            end = text.size();
        std::string_view l = text.substr(at, end - at);
        if (!l.empty() && l.back() == '\r')
            l.remove_suffix(1);
        size_t s = 0;
        while (s < l.size() && (l[s] == ' ' || l[s] == '\t'))
            ++s;
        const std::string trimmed = lower(l.substr(s));
        if (trimmed.rfind(want, 0) == 0) {
            size_t e = want.size();
            while (e < trimmed.size() && trimmed[e] == ' ')
                ++e;
            if (e < trimmed.size() && trimmed[e] == '=')
                return std::string(text.substr(0, at)) + std::string(l.substr(0, s)) + line +
                       std::string(text.substr(at + l.size()));
        }
        if (section == std::string_view::npos && trimmed.rfind("[stnw]", 0) == 0)
            section = next;
        at = next;
    }
    if (section != std::string_view::npos) {
        std::string head(text.substr(0, section));
        if (!head.empty() && head.back() != '\n')
            head += eol;
        return head + line + eol + std::string(text.substr(section));
    }
    std::string r(text);
    if (!r.empty() && r.back() != '\n')
        r += eol;
    return r + "[STNW]" + eol + line + eol;
}

// --- The screens ---------------------------------------------------------------

ListRoom missionListRoom(const std::vector<uint8_t> &exe) {
    ListRoom out;
    ExeImage image;
    if (image.load(exe, "STNW.exe"))
        return out;
    for (const uint16_t id : {kSingleDialog, kMultiDialog}) {
        DialogTemplate tpl;
        if (parseDialog(image.resource(5, id), tpl))
            continue;
        const BaseUnits b = baseUnits(tpl);
        for (const DialogTemplate::Item &it : tpl.items) {
            if (it.id != kList)
                continue;
            const int width = mulDiv(it.cx, b.x, 4) - 4;
            const int rows = std::max(1, (mulDiv(it.cy, b.y, 8) - 2) / kListItem);
            if (out.width == 0 || width < out.width)
                out.width = width;
            if (out.rows == 0 || rows < out.rows)
                out.rows = rows;
        }
    }
    return out;
}

std::string frontEndProblem(const std::filesystem::path &exe) {
    ExeImage image;
    if (Error err = image.load(exe))
        return err.message;
    DialogTemplate dialog;
    for (const uint16_t id : {kMainDialog, kSingleDialog, kOptionsDialog, kMultiDialog})
        if (parseDialog(image.resource(5, id), dialog) || dialog.items.empty())
            return "STNW.exe has no front-end dialogs";
    DibImage art;
    if (decodeDib(image.resource(2, 163), art) || !art.w)
        return "STNW.exe has no front-end art";
    return {};
}

FrontEnd::Control *FrontEnd::Dialog::find(uint32_t id) {
    for (Control &c : controls)
        if (c.id == id)
            return &c;
    return nullptr;
}

FrontEnd::FrontEnd(Surface &screen, const Archives &archives, const GameFiles &files, GameIni gameIni,
                   audio::Mixer *mixer)
    : _screen(screen), _files(files), _gameIni(std::move(gameIni)), _mixer(mixer) {
    _fonts = loadGameFonts(archives);
    for (const GameFont &f : _fonts)
        if (f.name == "fnt/fe8pt")
            _font = &f;
    const auto exePath = files.find("STNW.exe");
    if (!exePath) {
        _why = "no STNW.exe in the game folder";
        return;
    }
    if (Error err = _exe.load(*exePath)) {
        _why = err.message;
        return;
    }
    if (!loadDialog(kMainDialog, _main, kMainArt) || !loadDialog(kSingleDialog, _single, kSingleArt) ||
        !loadDialog(kOptionsDialog, _options, kOptionsArt) || !loadDialog(kMultiDialog, _multi, kMultiArt)) {
        _why = "STNW.exe has no front-end dialogs";
        return;
    }
    if (!bitmap(163)) {
        _why = "STNW.exe has no front-end art";
        return;
    }
    _about = fromExe(_exe.cstr(_exe.u32(kAboutText), 4096));
    _credits = fromExe(_exe.cstr(_exe.u32(kCreditsText), 8192));
    _status = fromExe(_exe.cstr(kNoNetwork, 128));

    // The mission list: kapla.rse (as level.dat), else level.dat.
    for (const char *name : {"kapla.rse", "level.dat"}) {
        const auto path = files.find(name);
        if (!path)
            continue;
        std::ifstream in(*path, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::vector<std::string> skipped;
        std::vector<Level> levels;
        if (!parseLevelList(text, levels, &skipped)) {
            levels.erase(std::remove_if(levels.begin(), levels.end(), [](const Level &l) { return l.commentedOut; }),
                         levels.end());
            _levels = std::move(levels);
            break;
        }
    }
    if (const std::string text = _gameIni.read(); !text.empty()) {
        const GameResolution r = parseResolution(text);
        _resolutionW = r.width, _resolutionH = r.height;
    }
    _ready = true;
}

bool FrontEnd::loadDialog(uint16_t id, Dialog &out, const std::map<uint32_t, int> &art) {
    if (parseDialog(_exe.resource(5, id), out.tpl) || out.tpl.items.empty())
        return false;
    const BaseUnits b = baseUnits(out.tpl);
    out.w = mulDiv(out.tpl.cx, b.x, 4), out.h = mulDiv(out.tpl.cy, b.y, 8);
    // DS_CENTER: in the middle of the 640 x 480 launcher; else at its
    // place there, inside its frame (3 pixels).
    constexpr int kFrame = 3;
    // One larger than the screen (the main menu, 718 wide) stands at its
    // top left corner, as the recording shows it, cut off at the right.
    if (out.tpl.style & 0x800)
        out.x = std::max(0, (640 - out.w) / 2), out.y = out.w > 640 ? 0 : std::max(0, (480 - out.h) / 2);
    else
        out.x = mulDiv(out.tpl.x, b.x, 4) + kFrame, out.y = mulDiv(out.tpl.y, b.y, 8) + kFrame;
    for (const DialogTemplate::Item &it : out.tpl.items) {
        Control c;
        c.id = it.id;
        c.x = out.x + mulDiv(it.x, b.x, 4), c.y = out.y + mulDiv(it.y, b.y, 8);
        c.w = mulDiv(it.cx, b.x, 4), c.h = mulDiv(it.cy, b.y, 8);
        c.kind = it.kind, c.className = it.className, c.style = it.style, c.title = it.title;
        c.visible = (it.style & 0x10000000) != 0; // WS_VISIBLE
        if (const auto a = art.find(it.id); a != art.end())
            c.bitmap = a->second;
        else if (it.kind == 0x82 && (it.style & 0x1f) == 0x0e && it.image) // a bitmap static
            c.bitmap = it.image;
        out.controls.push_back(std::move(c));
    }
    return true;
}

const DibImage *FrontEnd::bitmap(int id) {
    if (const auto it = _bitmaps.find(id); it != _bitmaps.end())
        return it->second.w ? &it->second : nullptr;
    DibImage &img = _bitmaps[id];
    if (decodeDib(_exe.resource(2, uint32_t(id)), img))
        img = DibImage{};
    return img.w ? &img : nullptr;
}

void FrontEnd::activate(bool fanfare) {
    open(Screen::kMain);
    if (fanfare && _mixer)
        if (const auto path = _files.find("MEDIA/startrek.wav")) {
            std::ifstream in(*path, std::ios::binary);
            const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            auto sound = std::make_shared<audio::Sound>();
            if (!audio::decodeSound(data, *sound))
                _mixer->play(std::move(sound), audio::SoundType::kMusic);
        }
}

void FrontEnd::open(Screen s) {
    _page = s;
    _pressed = 0, _dragTrack = -1;
    if (s == Screen::kMain) {
        _showCredits = false;
        _mainScroll = 0;
        if (Control *c = _main.find(kOldInterface))
            c->visible = false; // (hidden at WM_INITDIALOG)
        wrapMainText();
    } else if (s == Screen::kSingle) {
        // Read each time the dialog opens: no race, no list, Play disabled.
        readProgress();
        _race = 0, _list.clear(), _selected = -1, _listScroll = 0;
        _single.find(kPlay)->visible = false;
        _single.find(kPlayDisabled)->visible = true;
    } else if (s == Screen::kOptions) {
        std::copy(std::begin(_volume), std::end(_volume), std::begin(_editVolume));
        _resolutionButton = _resolutionW >= 1024 ? kRes1024 : _resolutionW >= 800 ? kRes800 : kRes640;
    } else {
        _race = 0;
        // As it opens (the recording): Create and Join disabled until a
        // race is chosen, the Cable/DSL box hidden, the address boxes
        // shown only for a provider (none here, with no DirectPlay).
        for (uint32_t id :
             {kCreate, kJoin, kPlay, kPlayDisabled, kBroadband, 0x465u, 0x464u, 0x3eeu, 0x3eau, 0x3edu, 0x3ebu})
            if (Control *c = _multi.find(id))
                c->visible = false;
        // The multiplayer levels (the recording's list): the joint J
        // levels and the head-to-head D levels, the first selected.
        _list.clear();
        for (const Level &l : _levels) {
            const char first = l.shortName.empty() ? 0 : char(std::toupper(static_cast<unsigned char>(l.shortName[0])));
            if (first == 'J' || first == 'D')
                _list.push_back({l.shortName, l.title});
        }
        _selected = _list.empty() ? -1 : 0, _listScroll = 0;
        for (uint32_t id : {kHostDisabled, kJoinDisabled, kCount, kSpin})
            if (Control *c = _multi.find(id))
                c->visible = true;
    }
    // The focus on the first visible control that takes it (the
    // recordings: Single Player Campaign, Back, the effects slider, Cancel).
    _focus = 0;
    for (const Control &c : dialog().controls)
        if (c.visible && (c.style & 0x10000) && c.id != 0xffffffff) {
            _focus = c.id;
            break;
        }
    _dirty = true;
    redraw();
}

void FrontEnd::readProgress() {
    _reached = {}, _progressRead = false;
    std::ifstream in(_gameIni.current(), std::ios::binary);
    if (!in)
        return;
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const CampaignProgress p = parseProgress(text);
    _reached = p.reached, _progressRead = p.read;
}

// The list for a race (0x419340): the joint J levels and the race's own,
// up to its progress; the tutorial's C levels; the U, D and E ones never.
void FrontEnd::chooseRace(uint32_t id) {
    _race = id;
    _side = id == kKlingon ? 'K' : id == kRomulan ? 'R' : 'F';
    _list.clear();
    CampaignProgress progress;
    progress.reached = _reached, progress.read = _progressRead;
    for (const Level &l : _levels) {
        if (l.shortName.empty())
            continue;
        const char first = char(std::toupper(static_cast<unsigned char>(l.shortName[0])));
        const bool wanted = id == kTutorial ? first == 'C' : first == 'J' || first == _side;
        if (wanted && (id == kTutorial || levelReached(progress, _levels, l.shortName, _side)))
            _list.push_back({l.shortName, l.title});
    }
    _selected = _list.empty() ? -1 : 0, _listScroll = 0;
    _single.find(kPlay)->visible = true;
    _single.find(kPlayDisabled)->visible = false;
    _dirty = true;
}

std::vector<std::string> FrontEnd::listLines() const {
    std::vector<std::string> r;
    for (const Entry &e : _list)
        r.push_back(e.shortName + " " + e.title);
    return r;
}

bool FrontEnd::takeResolution(int &w, int &h) {
    if (!_resolutionChanged)
        return false;
    _resolutionChanged = false;
    w = _resolutionW, h = _resolutionH;
    return true;
}

// --- Drawing -------------------------------------------------------------------

int FrontEnd::textWidth(std::string_view text) const {
    return _font ? _font->textWidth(text) : int(text.size()) * 6;
}
int FrontEnd::lineHeight() const {
    return _font ? _font->lineHeight : 10;
}
void FrontEnd::drawText(int x, int y, std::string_view text, Color c) {
    if (_font)
        _font->drawText(_screen, x, y, text, c);
}

void FrontEnd::drawBitmap(int id, int x, int y, int cx, int cy, int cw, int ch, bool pushed) {
    const DibImage *img = bitmap(id);
    if (!img)
        return;
    if (pushed)
        ++x, ++y;
    const int x0 = std::max({cx, x, 0});
    const int y0 = std::max({cy, y, 0});
    const int x1 = std::min({cx + cw, x + img->w, _screen.w});
    const int y1 = std::min({cy + ch, y + img->h, _screen.h});
    for (int yy = y0; yy < y1; ++yy) {
        const uint8_t *src = img->rgb.data() + (size_t(yy - y) * size_t(img->w) + size_t(x0 - x)) * 3;
        uint8_t *dst = _screen.row(yy) + x0 * 4;
        for (int xx = x0; xx < x1; ++xx, src += 3, dst += 4)
            dst[0] = src[0], dst[1] = src[1], dst[2] = src[2], dst[3] = 255;
    }
    if (pushed) { // the pushed button's sunken edge
        fillRect(_screen, cx, cy, cw, 1, kDarkShadow);
        fillRect(_screen, cx, cy, 1, ch, kDarkShadow);
    }
}

void FrontEnd::wrapMainText() {
    const Control *c = _main.find(kMainText);
    _mainLines.clear();
    if (!c)
        return;
    const int width = c->w - 2 - 16 - 8; // its border, scroll bar and margins
    std::string_view text = _showCredits ? _credits : _about;
    size_t at = 0;
    while (at <= text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        std::string_view para = text.substr(at, end - at);
        if (!para.empty() && para.back() == '\r')
            para.remove_suffix(1);
        std::string line;
        size_t w = 0;
        bool any = false;
        while (w <= para.size()) {
            size_t sp = para.find(' ', w);
            if (sp == std::string_view::npos)
                sp = para.size();
            const std::string word(para.substr(w, sp - w));
            const std::string tryLine = line.empty() ? word : line + " " + word;
            if (!line.empty() && textWidth(tryLine) > width)
                _mainLines.push_back(line), line = word;
            else
                line = tryLine;
            any = true;
            w = sp + 1;
        }
        if (any)
            _mainLines.push_back(line);
        if (end >= text.size())
            break;
        at = end + 1;
    }
    while (!_mainLines.empty() && _mainLines.back().empty())
        _mainLines.pop_back();
}

// A classic vertical scroll bar down the box's right side; `first` of
// `total` lines from the top, `shown` at once.
static void scrollBar(Surface &s, int x, int y, int h, int first, int total, int shown) {
    constexpr int kW = 16;
    const bool on = total > shown;
    fillRect(s, x, y, kW, h, kTrack);
    fillRect(s, x, y, kW, kW, kFace), edges(s, x, y, kW, kW, false);
    fillRect(s, x, y + h - kW, kW, kW, kFace), edges(s, x, y + h - kW, kW, kW, false);
    const Color a = on ? kBlack : kShadow;
    arrow(s, x + kW / 2 - 1, y + kW / 2, -1, a);
    arrow(s, x + kW / 2 - 1, y + h - kW / 2 - 1, 1, a);
    if (!on)
        return;
    const int track = h - 2 * kW;
    const int thumb = std::max(8, track * shown / total);
    const int top = y + kW + (track - thumb) * first / std::max(1, total - shown);
    fillRect(s, x, top, kW, thumb, kThumb);
}

void FrontEnd::drawMainText(const Control &c) {
    fillRect(_screen, c.x, c.y, c.w, c.h, kBlack);
    thinFrame(_screen, c.x, c.y, c.w, c.h);
    const int lh = lineHeight() + 2;
    const int shown = std::max(1, (c.h - 4) / lh);
    _mainScroll = std::clamp(_mainScroll, 0, std::max(0, int(_mainLines.size()) - shown));
    const int inner = c.w - 2 - 16;
    for (int i = 0; i < shown && _mainScroll + i < int(_mainLines.size()); ++i) {
        const std::string &l = _mainLines[size_t(_mainScroll + i)];
        drawText(c.x + 1 + (inner - textWidth(l)) / 2, c.y + 2 + i * lh, l, kWhite);
    }
    scrollBar(_screen, c.x + c.w - 1 - 16, c.y + 1, c.h - 2, _mainScroll, int(_mainLines.size()), shown);
}

void FrontEnd::drawList(const Control &c) {
    fillRect(_screen, c.x, c.y, c.w, c.h, kBlack);
    thinFrame(_screen, c.x, c.y, c.w, c.h);
    const int shown = listShown(c);
    _listScroll = std::clamp(_listScroll, 0, std::max(0, int(_list.size()) - shown));
    // A scroll bar only when the lines don't all fit (as the multiplayer
    // list's in the recording).
    const bool bar = int(_list.size()) > shown;
    const int width = c.w - 2 - (bar ? 16 : 0);
    for (int i = 0; i < shown && _listScroll + i < int(_list.size()); ++i) {
        const int y = c.y + 1 + i * kListItem;
        const int index = _listScroll + i;
        if (index == _selected)
            fillRect(_screen, c.x + 1, y, width, kListItem, kHighlight);
        drawText(c.x + 3, y + (kListItem - lineHeight()) / 2, _list[size_t(index)].title, kWhite);
    }
    if (bar)
        scrollBar(_screen, c.x + c.w - 1 - 16, c.y + 1, c.h - 2, _listScroll, int(_list.size()), shown);
}

int FrontEnd::listShown(const Control &c) const {
    return std::max(1, (c.h - 2) / kListItem);
}

// As the recording's sliders: black in a thin grey frame, the channel a
// light line 11 in from each end, the thumb a light block 10 x 21 whose
// middle runs from 15 in at 0 to 15 in from the right at 127.
void FrontEnd::drawTrackbar(const Control &c, int value) {
    fillRect(_screen, c.x, c.y, c.w, c.h, kBlack);
    frameRect(_screen, c.x, c.y, c.w, c.h, kShadow);
    constexpr int kThumbW = 10;
    constexpr int kThumbH = 21;
    const int cy = c.y + c.h / 2;
    fillRect(_screen, c.x + 11, cy - 1, c.w - 22, 2, kLight);
    const int mid = c.x + kTrackInset + (c.w - 2 * kTrackInset) * std::clamp(value, 0, 127) / 127;
    fillRect(_screen, mid - kThumbW / 2, cy - kThumbH / 2, kThumbW, kThumbH, kFace);
    frameRect(_screen, mid - kThumbW / 2, cy - kThumbH / 2, kThumbW, kThumbH, kShadow);
    if (_focus == c.id)
        focusRect(_screen, c.x + 1, c.y + 1, c.w - 2, c.h - 2);
}

void FrontEnd::drawCheck(const Control &c, bool on, std::string_view label) {
    // (As large as the control: the game's art frames the 10 x 10 unit
    // box, and the recordings show it filling the frame.)
    const int kBox = std::min(c.w, c.h);
    const int bx = c.x;
    const int by = c.y + (c.h - kBox) / 2;
    fillRect(_screen, bx, by, kBox, kBox, kWhite);
    edges(_screen, bx, by, kBox, kBox, true);
    if (on)
        for (int i = 0; i < 7; ++i) { // the tick
            const int x = bx + kBox / 2 - 4 + i;
            const int y = by + kBox / 2 - 2 + (i < 3 ? i : 2 - (i - 2));
            fillRect(_screen, x, y, 1, 3, kBlack);
        }
    if (!label.empty())
        drawText(bx + kBox + 4, c.y + (c.h - lineHeight()) / 2, label, kWhite);
}

void FrontEnd::drawBox(const Control &c, std::string_view text) {
    fillRect(_screen, c.x, c.y, c.w, c.h, kBlack);
    thinFrame(_screen, c.x, c.y, c.w, c.h);
    if (!text.empty())
        drawText(c.x + 3, c.y + (c.h - lineHeight()) / 2, text, kWhite);
}

void FrontEnd::drawDialog(Dialog &d) {
    // Bottom up: the background (the unnumbered bitmap static) first, then
    // the controls from the template's last (the first is on top).
    std::vector<Control *> order;
    for (Control &c : d.controls)
        if (c.id == 0xffffffff)
            order.push_back(&c);
    for (auto it = d.controls.rbegin(); it != d.controls.rend(); ++it)
        if (it->id != 0xffffffff)
            order.push_back(&*it);
    for (Control *cp : order) {
        Control &c = *cp;
        if (!c.visible)
            continue;
        const bool button = c.kind == 0x80;
        const uint32_t type = c.style & 0xf;
        if (c.bitmap >= 0 && c.kind == 0x82) {
            drawBitmap(c.bitmap, c.x, c.y, d.x, d.y, d.w, d.h); // (the static sizes itself to its bitmap)
            continue;
        }
        if (c.bitmap >= 0 && button) {
            const bool radio = type == 9 || type == 4; // BS_AUTORADIOBUTTON, BS_RADIOBUTTON
            bool down = _pressed == c.id && _pressedInside;
            if (radio)
                down = down || (&d == &_single && _race == c.id) || (&d == &_multi && _race == c.id) ||
                       (&d == &_options && _resolutionButton == c.id);
            // The button's own face, then its picture in the middle, inside
            // the face's edges (the recording's main menu: the face shows
            // either side of the narrower pictures).
            fillRect(_screen, c.x, c.y, c.w, c.h, kFace);
            edges(_screen, c.x, c.y, c.w, c.h, down);
            const DibImage *img = bitmap(c.bitmap);
            if (img)
                drawBitmap(c.bitmap, c.x + (c.w - img->w) / 2, c.y + (c.h - img->h) / 2, c.x + 2, c.y + 2, c.w - 4,
                           c.h - 4, down);
            if (_focus == c.id)
                focusRect(_screen, c.x + 3, c.y + 3, c.w - 6, c.h - 6);
            continue;
        }
        if (button && (type == 3 || type == 2)) { // check boxes
            const bool on = c.id == kCadet ? _cadetBox : false;
            drawCheck(c, on, c.title);
            continue;
        }
        if (c.className == "msctls_trackbar32") {
            const int slot = c.id == kEffects ? 0 : c.id == kMusic ? 1 : 2;
            drawTrackbar(c, _editVolume[slot]);
            continue;
        }
        if (c.id == kMainText && &d == &_main) {
            drawMainText(c);
            continue;
        }
        if (c.id == kList) {
            drawList(c);
            continue;
        }
        if (&d == &_multi) {
            if (c.id == kGameNameBox)
                drawBox(c, fromExe(_exe.cstr(kGameName, 64)));
            else if (c.id == kStatusBox) { // (its modal frame: white, grey, dark)
                drawBox(c, _status);
                frameRect(_screen, c.x, c.y, c.w, c.h, kLight);
                frameRect(_screen, c.x + 1, c.y + 1, c.w - 2, c.h - 2, kShadow);
                frameRect(_screen, c.x + 2, c.y + 2, c.w - 4, c.h - 4, kDarkShadow);
            } else if (c.id == kCount) { // the player count, 2, flat
                fillRect(_screen, c.x, c.y, c.w, c.h, kFace);
                frameRect(_screen, c.x, c.y, c.w, c.h, kShadow);
                const std::string n = "2";
                drawText(c.x + (c.w - textWidth(n)) / 2, c.y + (c.h - lineHeight()) / 2, n, kDarkShadow);
            } else if (c.className == "msctls_updown32") { // its up and down arrows
                const int half = c.h / 2;
                for (int k = 0; k < 2; ++k) {
                    fillRect(_screen, c.x, c.y + k * half, c.w, half, kFace);
                    frameRect(_screen, c.x, c.y + k * half, c.w, half, kShadow);
                    arrow(_screen, c.x + c.w / 2, c.y + k * half + half / 2, k ? 1 : -1, kShadow);
                }
            } else if (c.id == kProvider) { // a closed drop-down list
                Control shut = c;
                shut.h = 13 + 6;
                drawBox(shut, "");
                fillRect(_screen, shut.x + shut.w - 18, shut.y + 2, 16, shut.h - 4, kFace);
                edges(_screen, shut.x + shut.w - 18, shut.y + 2, 16, shut.h - 4, false);
                arrow(_screen, shut.x + shut.w - 11, shut.y + shut.h / 2, 1, kShadow);
            }
        }
    }
}

void FrontEnd::redraw() {
    if (!_dirty)
        return;
    _dirty = false;
    fillScreen(_screen, kBlack);
    if (!_ready) {
        drawText(16, 16, _why, kWhite);
        return;
    }
    Dialog &d = _page == Screen::kMain      ? _main
                : _page == Screen::kSingle  ? _single
                : _page == Screen::kOptions ? _options
                                            : _multi;
    drawDialog(d);
}

void FrontEnd::update(uint64_t) {
    redraw();
}

// --- Input -----------------------------------------------------------------------

FrontEnd::Dialog &FrontEnd::dialog() {
    return _page == Screen::kMain      ? _main
           : _page == Screen::kSingle  ? _single
           : _page == Screen::kOptions ? _options
                                       : _multi;
}

FrontEnd::Control *FrontEnd::controlAt(int x, int y) {
    Dialog &d = dialog();
    // The topmost: the template's first (Windows' z-order), the
    // background last.
    for (Control &c : d.controls)
        if (c.contains(x, y) && c.id != 0xffffffff)
            return &c;
    return nullptr;
}

void FrontEnd::setTrack(int slot, int px) {
    const Control *c = _options.find(slot == 0 ? kEffects : slot == 1 ? kMusic : kVoice);
    if (!c)
        return;
    const int left = c->x + kTrackInset;
    const int right = c->x + c->w - kTrackInset;
    _editVolume[slot] = std::clamp((px - left) * 127 / std::max(1, right - left), 0, 127);
    _dirty = true;
}

void FrontEnd::click(uint32_t id) {
    switch (_page) {
    case Screen::kMain:
        if (id == kSinglePlayer)
            open(Screen::kSingle);
        else if (id == kMultiplayer)
            open(Screen::kMulti);
        else if (id == kOptions)
            open(Screen::kOptions);
        else if (id == kPlayMovie)
            _action = Action::kMovie;
        else if (id == kAbout) {
            _showCredits = true, _mainScroll = 0;
            wrapMainText();
        } else if (id == kExit)
            _action = Action::kQuit;
        break;
    case Screen::kSingle:
        if (id == kFederation || id == kRomulan || id == kKlingon || id == kTutorial)
            chooseRace(id);
        else if (id == kCadet)
            _cadetBox = !_cadetBox;
        else if (id == kBack)
            open(Screen::kMain);
        else if (id == kPlay && _selected >= 0 && size_t(_selected) < _list.size()) {
            _level = _list[size_t(_selected)].shortName;
            _cadet = _cadetBox;
            _action = Action::kPlay;
        }
        break;
    case Screen::kOptions:
        if (id == kRes640 || id == kRes800 || id == kRes1024)
            _resolutionButton = id;
        else if (id == kAccept) {
            std::copy(std::begin(_editVolume), std::end(_editVolume), std::begin(_volume));
            const int w = _resolutionButton == kRes1024 ? 1024 : _resolutionButton == kRes800 ? 800 : 640;
            const int h = w * 3 / 4;
            const std::string text =
                setIniValue(setIniValue(_gameIni.read(), "GAMEXRES", std::to_string(w)), "GAMEYRES", std::to_string(h));
            if (_gameIni.write(text)) {
                _resolutionW = w, _resolutionH = h;
                _resolutionChanged = true;
            }
            open(Screen::kMain);
        } else if (id == kCancel)
            open(Screen::kMain);
        break;
    case Screen::kMulti:
        if (id == kCancel)
            open(Screen::kMain);
        else if (id == kFederation || id == kRomulan || id == kKlingon)
            _race = id;
        break;
    }
    _dirty = true;
}

void FrontEnd::handleEvent(const Event &ev) {
    if (!_ready)
        return;
    if (ev.type == EventType::kKeyDown) {
        if (ev.key == key::kEscape) // IDCANCEL: Exit, Back, Cancel
            click(_page == Screen::kMain ? kExit : _page == Screen::kSingle ? kBack : kCancel);
        else if ((_page == Screen::kSingle || _page == Screen::kMulti) && !_list.empty() &&
                 (ev.key == key::kUp || ev.key == key::kDown)) {
            _selected = std::clamp(_selected + (ev.key == key::kUp ? -1 : 1), 0, int(_list.size()) - 1);
            const Control *c = dialog().find(kList);
            const int shown = c ? listShown(*c) : 1;
            _listScroll = std::clamp(_listScroll, _selected - shown + 1, _selected);
            _dirty = true;
        } else if (ev.key == key::kReturn) {
            // The focused button, else the dialog's default (Options'
            // Accept Settings; the others have none).
            const Control *f = _focus ? dialog().find(_focus) : nullptr;
            if (f && f->visible && f->kind == 0x80 && f->bitmap >= 0)
                click(_focus);
            else if (_page == Screen::kOptions)
                click(kAccept);
        }
        redraw();
        return;
    }
    if (ev.type == EventType::kMouseWheel) {
        if (_page == Screen::kMain)
            _mainScroll -= ev.wheelY * 3;
        else
            _listScroll -= ev.wheelY * 3;
        _dirty = true;
    } else if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
        Control *c = controlAt(ev.mouseX, ev.mouseY);
        if (c && (c->style & 0x10000)) // WS_TABSTOP: a click takes the focus
            _focus = c->id, _dirty = true;
        if (!c) {
        } else if (c->className == "msctls_trackbar32") {
            _dragTrack = c->id == kEffects ? 0 : c->id == kMusic ? 1 : 2;
            setTrack(_dragTrack, ev.mouseX);
        } else if (c->id == kList && _page != Screen::kMain) {
            // (A double click does nothing more: the recording's Play only.)
            const int shown = listShown(*c);
            if (int(_list.size()) > shown && ev.mouseX >= c->x + c->w - 17) { // its scroll bar
                if (ev.mouseY < c->y + 17)
                    --_listScroll;
                else if (ev.mouseY >= c->y + c->h - 17)
                    ++_listScroll;
                else
                    _listScroll += ev.mouseY < c->y + c->h / 2 ? -shown : shown;
            } else {
                const int i = _listScroll + (ev.mouseY - c->y - 1) / kListItem;
                if (i >= 0 && i < int(_list.size()))
                    _selected = i;
            }
            _dirty = true;
        } else if (_page == Screen::kMain && c->id == kMainText && ev.mouseX >= c->x + c->w - 17) {
            const int lh = lineHeight() + 2;
            const int shown = std::max(1, (c->h - 4) / lh);
            if (ev.mouseY < c->y + 17)
                --_mainScroll;
            else if (ev.mouseY >= c->y + c->h - 17)
                ++_mainScroll;
            else
                _mainScroll += ev.mouseY < c->y + c->h / 2 ? -shown : shown;
            _dirty = true;
        } else if (c->kind == 0x80 && (c->bitmap >= 0 || (c->style & 0xf) == 3)) {
            _pressed = c->id, _pressedInside = true;
            _dirty = true;
        }
    } else if (ev.type == EventType::kMouseMove) {
        if (_dragTrack >= 0)
            setTrack(_dragTrack, ev.mouseX);
        else if (_pressed) {
            const Control *c = controlAt(ev.mouseX, ev.mouseY);
            const bool inside = c && c->id == _pressed;
            if (inside != _pressedInside)
                _pressedInside = inside, _dirty = true;
        }
    } else if (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) {
        _dragTrack = -1;
        if (_pressed) {
            const uint32_t id = _pressed;
            const Control *c = controlAt(ev.mouseX, ev.mouseY);
            _pressed = 0;
            _dirty = true;
            if (c && c->id == id)
                click(id);
        }
    }
    redraw();
}

} // namespace reluva::newworlds
