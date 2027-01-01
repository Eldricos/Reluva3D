// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/translation.h"

#include "common/stream.h"
#include "engines/nfs/formats/fsh.h"
#include "engines/nfs/formats/text_table.h"
#include "engines/nfs/formats/viv.h"
#include "graphics/bitmap_letters.h"
#include "graphics/made_letters.h"

#include <algorithm>
#include <charconv>
#include <array>
#include <fstream>
#include <map>
#include <optional>
#include <set>

namespace reluva::nfs {

namespace stdfs = std::filesystem;

namespace {

// The letters every font of the text but the titles' draws.
constexpr const char *kAnyTextFont = "text";
// NFS III's titles' font, whose letters the titles' alphabet holds.
constexpr const char *kTitleFont = "sci20";

// NFS II SE's race messages and the pictures they're drawn with.
constexpr const char *kRaceText = "gamedata/dashhud/pc/textsim.eng";
constexpr const char *kRacePicturesFile = "gamedata/dashhud/pc/hud.fsh";
constexpr const char *kRaceFont = "hud";

constexpr std::string_view kViv = "/car.viv/";
constexpr std::string_view kEnglish = ".eng";

// The English text's files of either game, by their names in textFiles.
bool isTextTable(std::string_view name) {
    return name == "fedata/text/text.eng" || name == "fedata/pc/text/text.eng" || name == kRaceText;
}
bool isMenu(std::string_view name) {
    return name.starts_with("fedata/menus/") && name.ends_with(".mnu");
}
bool isCarText(std::string_view name) {
    return name.find(kViv) != std::string_view::npos && name.ends_with("/fedata.eng");
}
bool isFont(std::string_view name) {
    return name.ends_with(".ffn");
}

std::string fontName(std::string_view file) {
    const size_t slash = file.rfind('/');
    const std::string_view base = file.substr(slash == std::string_view::npos ? 0 : slash + 1);
    return std::string(base.substr(0, base.size() - 4));
}

std::string asString(const std::vector<uint8_t> &bytes) {
    return {bytes.begin(), bytes.end()};
}

// A car's text (fedata.<lang> in its car.viv): a header of 47 bytes, its
// count of strings a u16 at 45, then their u32 offsets, then the strings,
// each ended by a 0; empty ones share an offset. The 40 of every retail car.
constexpr size_t kCarTextHeader = 47;

struct CarText {
    std::vector<uint8_t> header;
    std::vector<std::string> strings;
};

std::optional<CarText> readCarText(const std::vector<uint8_t> &data) {
    if (data.size() < kCarTextHeader + 4)
        return std::nullopt;
    const size_t count = size_t(data[45]) | size_t(data[46]) << 8;
    if (data.size() < kCarTextHeader + 4 * count)
        return std::nullopt;
    CarText out{{data.begin(), data.begin() + std::ptrdiff_t(kCarTextHeader)}, {}};
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = &data[kCarTextHeader + 4 * i];
        const size_t at = size_t(p[0]) | size_t(p[1]) << 8 | size_t(p[2]) << 16 | size_t(p[3]) << 24;
        if (at < kCarTextHeader + 4 * count || at >= data.size())
            return std::nullopt;
        const auto begin = data.begin() + std::ptrdiff_t(at);
        out.strings.emplace_back(begin, std::find(begin, data.end(), 0));
    }
    return out;
}

std::vector<uint8_t> writeCarText(const CarText &text) {
    std::vector<uint8_t> out = text.header;
    out.resize(kCarTextHeader + 4 * text.strings.size(), 0);
    for (size_t i = 0; i < text.strings.size(); ++i) {
        const size_t at = out.size();
        for (int b = 0; b < 4; ++b)
            out[kCarTextHeader + 4 * i + size_t(b)] = uint8_t(at >> (8 * b));
        out.insert(out.end(), text.strings[i].begin(), text.strings[i].end());
        out.push_back(0);
    }
    return out;
}

// A menu's lines of its own: each `text=` that isn't a key of the string
// table (`kTextPause`, `kMenuPAUSEContinue002`...), by its number among
// the menu's `text=` lines, from 1, and where its value is in the file.
struct MenuLine {
    std::string key;
    size_t from = 0;
    size_t to = 0;
};

std::vector<MenuLine> menuLines(std::string_view data) {
    std::vector<MenuLine> out;
    size_t number = 0;
    for (size_t at = 0; at < data.size();) {
        size_t end = data.find('\n', at);
        if (end == std::string_view::npos)
            end = data.size();
        std::string_view line = data.substr(at, end - at);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        if (line.starts_with("text=")) {
            ++number;
            const std::string_view value = line.substr(5);
            const bool key = value.size() > 1 && value[0] == 'k' && value[1] >= 'A' && value[1] <= 'Z';
            if (!key && !value.empty())
                out.push_back({std::to_string(number), at + 5, at + line.size()});
        }
        at = end + 1;
    }
    return out;
}

// A translation as the game reads it: a byte a letter, a line on one line.
std::string shown(std::string_view translation, text::CodePage codePage) {
    std::string flat(translation);
    std::replace(flat.begin(), flat.end(), '\n', ' ');
    std::replace(flat.begin(), flat.end(), '\t', ' ');
    return text::toCodePage(flat, codePage);
}

// NFS II SE's front end's font for a string, by its record's size
// (nfs2sen.exe 0x4056e0). 24 picks none: such a line draws in the font
// left from the one before.
std::string placedFont(int size) {
    switch (size) {
    case 13:
        return "swiss13";
    case 14:
        return "fixed14";
    case 16:
        return "swiss16";
    case 18:
        return "swiss18";
    case 36:
        return "swiss36";
    default:
        return "";
    }
}

// Where a game file is found: the highest layer that has it and doesn't
// hide it, then the install, then the CD. Names are matched without case.
class Roots {
public:
    explicit Roots(const GameFolders &folders) {
        std::set<std::string> hidden;
        for (auto it = folders.layers.rbegin(); it != folders.layers.rend(); ++it) {
            _roots.push_back({it->folder, hidden});
            hidden.insert(it->hidden.begin(), it->hidden.end());
        }
        _roots.push_back({folders.install, hidden});
        if (!folders.cd.empty())
            _roots.push_back({folders.cd, hidden});
    }

    // The files in `folder` (normalized) as the game finds them, by name.
    std::map<std::string, stdfs::path> files(std::string_view folder) const {
        std::map<std::string, stdfs::path> out;
        for (const Root &root : _roots) {
            const stdfs::path dir = resolve(root.folder, folder);
            std::error_code ec;
            if (dir.empty() || !stdfs::is_directory(dir, ec))
                continue;
            for (const auto &entry : stdfs::directory_iterator(dir, ec)) {
                if (!entry.is_regular_file(ec))
                    continue;
                const std::string name =
                    std::string(folder) + "/" + normalizeArchiveName(entry.path().filename().string());
                if (!root.hidden.contains(name))
                    out.emplace(name, entry.path());
            }
        }
        return out;
    }

    // Folders under `folder` (normalized) in any root, by normalized name.
    std::set<std::string> folders(std::string_view folder) const {
        std::set<std::string> out;
        for (const Root &root : _roots) {
            const stdfs::path dir = resolve(root.folder, folder);
            std::error_code ec;
            if (dir.empty() || !stdfs::is_directory(dir, ec))
                continue;
            for (const auto &entry : stdfs::directory_iterator(dir, ec))
                if (entry.is_directory(ec))
                    out.insert(std::string(folder) + "/" + normalizeArchiveName(entry.path().filename().string()));
        }
        return out;
    }

private:
    struct Root {
        stdfs::path folder;
        std::set<std::string> hidden;
    };

    // `relative`'s folders found in `root` whatever their case; empty if not there.
    static stdfs::path resolve(const stdfs::path &root, std::string_view relative) {
        stdfs::path at = root;
        for (const std::string &part : text::split(relative, '/')) {
            std::error_code ec;
            stdfs::path found;
            for (const auto &entry : stdfs::directory_iterator(at, ec))
                if (text::equalsIgnoreCase(entry.path().filename().string(), part)) {
                    found = entry.path();
                    break;
                }
            if (found.empty())
                return {};
            at = found;
        }
        return at;
    }

    std::vector<Root> _roots;
};

// The game's text and fonts as textFiles gives them. A car's text is read
// from its archive as it's asked for.
class TextFiles : public Archive {
public:
    explicit TextFiles(const GameFolders &folders) {
        const Roots roots(folders);
        const auto take = [this](const std::map<std::string, stdfs::path> &found, auto &&wanted) {
            for (const auto &[name, path] : found)
                if (wanted(name))
                    _files.emplace(name, path);
        };
        take(roots.files("fedata/text"), [](std::string_view n) { return isTextTable(n) || isFont(n); });
        take(roots.files("fedata/menus"), isMenu);
        take(roots.files("gamedata/dashhud"), isFont);
        take(roots.files("fedata/pc/text"), [](std::string_view n) { return isTextTable(n) || isFont(n); });
        take(roots.files("gamedata/dashhud/pc"),
             [](std::string_view n) { return isTextTable(n) || n == kRacePicturesFile; });
        for (const std::string &car : roots.folders("gamedata/carmodel")) {
            const auto found = roots.files(car);
            const auto viv = found.find(car + "/car.viv");
            VivArchive archive;
            if (viv == found.end() || archive.open(viv->second) || !archive.has("fedata.eng"))
                continue;
            _archives.emplace(car + "/car.viv", viv->second);
            _files.emplace(car + "/car.viv/fedata.eng", viv->second);
        }
    }

    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, path] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.contains(normalizeArchiveName(name)); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string n = normalizeArchiveName(name);
        const auto it = _files.find(n);
        if (it == _files.end())
            return Error::fail(n + " isn't among the game's text and fonts");
        if (const size_t viv = n.find(kViv); viv != std::string::npos) {
            VivArchive archive;
            if (Error e = archive.open(it->second))
                return e;
            return archive.read(n.substr(viv + kViv.size()), out);
        }
        if (!readFile(it->second, out))
            return Error::fail("Can't read " + it->second.string());
        return Error::success();
    }
    std::string describe() const override { return "the Need for Speed's text and fonts"; }

    // The car.viv files the cars' text is in, by name, as the game finds them.
    const std::map<std::string, stdfs::path> &archives() const { return _archives; }

private:
    std::map<std::string, stdfs::path> _files;
    std::map<std::string, stdfs::path> _archives;
};

// A font's glyphs in cells of one height: each glyph's rows where the
// font draws them below the line's top.
struct FontCells {
    Font font;
    int top = 0;  // the cells' first row, from the line's top
    int rows = 0; // their height
    std::shared_ptr<std::map<uint8_t, BitmapGlyph>> own = std::make_shared<std::map<uint8_t, BitmapGlyph>>();
    std::shared_ptr<BitmapLetters> letters;
};

Error readCells(const std::vector<uint8_t> &bytes, const FontLettering &lettering, FontCells &out) {
    if (Error e = parseFont(bytes, out.font))
        return e;
    int top = 0;
    int bottom = 0;
    bool any = false;
    for (const Font::Glyph &g : out.font.glyphs) {
        if (g.width <= 0 || g.height <= 0)
            continue;
        top = any ? std::min(top, g.offsetY) : g.offsetY;
        bottom = any ? std::max(bottom, g.offsetY + g.height) : g.offsetY + g.height;
        any = true;
    }
    out.top = top;
    out.rows = bottom - top;
    for (unsigned code = 0x21; code <= 0xff; ++code) {
        const Font::Glyph &g = out.font.glyphs[code];
        if (g.width <= 0 || g.height <= 0)
            continue;
        BitmapGlyph cell{g.width, out.rows, std::vector<uint8_t>(size_t(g.width) * size_t(out.rows), 0)};
        for (int k = 0; k < g.height; ++k)
            std::copy_n(out.font.coverage.begin() +
                            std::ptrdiff_t(size_t(g.y + k) * size_t(out.font.atlasWidth) + size_t(g.x)),
                        g.width, cell.pixels.begin() + std::ptrdiff_t(size_t(g.offsetY - top + k) * size_t(g.width)));
        out.own->emplace(uint8_t(code), std::move(cell));
    }
    out.letters =
        std::make_shared<BitmapLetters>(lettering.glyphs([own = out.own](uint8_t byte) -> const BitmapGlyph * {
            const auto it = own->find(byte);
            return it == own->end() ? nullptr : &it->second;
        }));
    return Error::success();
}

int median(std::vector<int> values) {
    if (values.empty())
        return 0;
    std::stable_sort(values.begin(), values.end());
    return values[values.size() / 2];
}

bool isLetter(uint32_t c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xc0 && c <= 0x24f && c != 0xd7 && c != 0xf7) ||
           (c >= 0x386 && c <= 0x3ff) || (c >= 0x400 && c <= 0x4ff);
}

// The byte NFS III's titles draw for a byte of the text (0x4d9320).
uint8_t titleByte(uint8_t byte) {
    if (byte >= 0xe0)
        return uint8_t(byte - 0x20);
    if (byte >= 'a' && byte <= 'z')
        return uint8_t(byte - 0x20);
    return byte;
}

// NFS II SE's race messages in capitals, as its pictures draw them: a
// letter stays small where the code page has no capital for it.
std::string inCapitals(std::string_view utf8, text::CodePage codePage) {
    std::string out;
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t c = text::nextUtf8(utf8, i);
        const uint32_t upper = text::toUpperLetter(c);
        out += text::utf8Of(text::codePageHas(codePage, upper) ? upper : c);
    }
    return out;
}

// HUD.FSH's letter pictures, by byte, as cells of one height for
// BitmapLetters: a value of 255 where the picture's commonest ink is,
// 128 where its other ink is, 0 elsewhere, its outline left out.
struct RacePictures {
    std::map<uint8_t, const Shape *> own; // the first picture of each name
    std::shared_ptr<std::map<uint8_t, BitmapGlyph>> cells = std::make_shared<std::map<uint8_t, BitmapGlyph>>();
    std::shared_ptr<BitmapLetters> letters;
    // the pictures' values: where nothing is, the outline, the ink and its edge
    uint8_t clear = 0;
    uint8_t outline = 0;
    uint8_t solid = 0;
    uint8_t edge = 0;
    int top = 0; // the cells' first row, above the line the pictures stand on
    int gap = 0; // a picture's usual space after it
};

uint8_t commonest(const std::map<uint8_t, size_t> &uses) {
    return uses.empty() ? 0 : std::max_element(uses.begin(), uses.end(), [](auto &a, auto &b) {
                                  return a.second < b.second;
                              })->first;
}

Error readRacePictures(const ShapeBank &bank, const FontLettering &lettering, RacePictures &out) {
    for (const Shape &shape : bank.shapes) {
        const std::string &n = shape.name;
        if (n.size() != 4 || n[0] != 'f' ||
            !std::all_of(n.begin() + 1, n.end(), [](char c) { return c >= '0' && c <= '9'; }))
            continue;
        const int code = std::stoi(n.substr(1));
        if (code >= 0x20 && code <= 0xff && shape.type == kShape8Bit && shape.width > 0 && shape.height > 0)
            out.own.emplace(uint8_t(code), &shape);
    }
    if (out.own.empty())
        return Error::fail("HUD.FSH has no letter pictures");
    // Nothing is drawn with the palette's see-through colour (255 in the
    // retail file's, the one of alpha 0); the outline is the commonest
    // other value on the pictures' edges.
    const std::vector<uint8_t> &palette = out.own.begin()->second->palette;
    bool clear = false;
    for (size_t i = 3; i < palette.size() && !clear; i += 4)
        if (palette[i] == 0) {
            out.clear = uint8_t(i / 4);
            clear = true;
        }
    if (!clear)
        return Error::fail("HUD.FSH's letters have no see-through colour");
    std::map<uint8_t, size_t> edges;
    std::map<uint8_t, size_t> inside;
    for (const auto &[byte, shape] : out.own)
        for (int y = 0; y < shape->height; ++y)
            for (int x = 0; x < shape->width; ++x) {
                const uint8_t v = shape->pixels[size_t(y) * size_t(shape->width) + size_t(x)];
                const bool border = x == 0 || y == 0 || x == shape->width - 1 || y == shape->height - 1;
                if (v != out.clear)
                    ++(border ? edges : inside)[v];
            }
    out.outline = commonest(edges);
    inside.erase(out.outline);
    out.solid = commonest(inside);
    inside.erase(out.solid);
    out.edge = inside.empty() ? out.solid : commonest(inside);
    int bottom = 0;
    std::vector<int> gaps;
    for (const auto &[byte, shape] : out.own) {
        out.top = std::max(out.top, shape->centerY);
        bottom = std::max(bottom, shape->height - shape->centerY);
        gaps.push_back(shape->centerX + shape->x - shape->width);
    }
    out.gap = median(gaps);
    const int rows = out.top + bottom;
    for (const auto &[byte, shape] : out.own) {
        BitmapGlyph cell{shape->width, rows, std::vector<uint8_t>(size_t(shape->width) * size_t(rows), 0)};
        for (int y = 0; y < shape->height; ++y)
            for (int x = 0; x < shape->width; ++x) {
                const uint8_t v = shape->pixels[size_t(y) * size_t(shape->width) + size_t(x)];
                const uint8_t level = v == out.solid ? 255 : v == out.clear || v == out.outline ? 0 : 128;
                cell.pixels[size_t(out.top - shape->centerY + y) * size_t(shape->width) + size_t(x)] = level;
            }
        out.cells->emplace(byte, std::move(cell));
    }
    out.letters =
        std::make_shared<BitmapLetters>(lettering.glyphs([cells = out.cells](uint8_t byte) -> const BitmapGlyph * {
            const auto it = cells->find(byte);
            return it == cells->end() ? nullptr : &it->second;
        }));
    return Error::success();
}

// A cell's level as a picture's value; under a quarter is nothing.
bool inked(uint8_t level) {
    return level >= 64;
}

// A picture of a cell's ink, outlined as the file's are: the outline on
// every pixel beside the ink, the corners too. Nullopt for a cell of no ink.
std::optional<Shape> racePicture(const BitmapGlyph &cell, const RacePictures &pictures, uint8_t byte) {
    int left = cell.width;
    int right = -1;
    int top = cell.height;
    int bottom = -1;
    for (int y = 0; y < cell.height; ++y)
        for (int x = 0; x < cell.width; ++x)
            if (inked(cell.pixels[size_t(y) * size_t(cell.width) + size_t(x)])) {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
    if (right < 0)
        return std::nullopt;
    const auto level = [&cell](int x, int y) -> uint8_t {
        return x < 0 || y < 0 || x >= cell.width || y >= cell.height
                   ? 0
                   : cell.pixels[size_t(y) * size_t(cell.width) + size_t(x)];
    };
    Shape shape;
    shape.name = text::format("f%03u", unsigned(byte));
    shape.type = kShape8Bit;
    shape.width = right - left + 3;
    shape.height = bottom - top + 3;
    // Drawn with its top this far above the line it stands on, then the
    // pen moved on by its centre and x (0x4674c3 to 0x4674f5).
    shape.centerX = shape.width + pictures.gap;
    shape.centerY = pictures.top - top + 1;
    shape.y = -shape.centerY;
    shape.pixels.resize(size_t(shape.width) * size_t(shape.height));
    for (int y = 0; y < shape.height; ++y)
        for (int x = 0; x < shape.width; ++x) {
            const int cx = left - 1 + x;
            const int cy = top - 1 + y;
            const uint8_t v = level(cx, cy);
            uint8_t out = pictures.clear;
            if (v >= 192)
                out = pictures.solid;
            else if (inked(v))
                out = pictures.edge;
            else
                for (int dy = -1; dy <= 1 && out == pictures.clear; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if (inked(level(cx + dx, cy + dy))) {
                            out = pictures.outline;
                            break;
                        }
            shape.pixels[size_t(y) * size_t(shape.width) + size_t(x)] = out;
        }
    return shape;
}

// A font beside `name` in its folder that has each of its glyphs, the
// same, and more: NFS II SE's swiss36 is swiss36a's capitals of the menus'
// first words. Written for a pack as that one, it has its letters.
std::string fullerFont(const Archive &game, const std::string &name, const std::vector<uint8_t> &bytes) {
    Font font;
    if (parseFont(bytes, font))
        return {};
    const auto picture = [](const Font &f, const Font::Glyph &g) {
        std::vector<uint8_t> out;
        for (int y = 0; y < g.height; ++y)
            for (int x = 0; x < g.width; ++x)
                out.push_back(f.coverage[size_t(g.y + y) * size_t(f.atlasWidth) + size_t(g.x + x)]);
        return out;
    };
    const auto folderOf = [](const std::string &file) { return file.substr(0, file.rfind('/') + 1); };
    for (const std::string &other : game.list()) {
        std::vector<uint8_t> otherBytes;
        Font fuller;
        if (other == name || !isFont(other) || folderOf(other) != folderOf(name) || game.read(other, otherBytes) ||
            parseFont(otherBytes, fuller))
            continue;
        bool all = true;
        int more = 0;
        for (unsigned code = 0; code < 256 && all; ++code) {
            const Font::Glyph &g = font.glyphs[code];
            const Font::Glyph &h = fuller.glyphs[code];
            if (!font.has(uint8_t(code))) {
                more += fuller.has(uint8_t(code)) ? 1 : 0;
                continue;
            }
            all = h.width == g.width && h.height == g.height && h.advance == g.advance && h.offsetX == g.offsetX &&
                  h.offsetY == g.offsetY && picture(fuller, h) == picture(font, g);
        }
        if (all && more > 0)
            return other;
    }
    return {};
}

constexpr int kScreenWidth = 640;
constexpr const char *kPlacedTable = "fedata/pc/text/text.eng";

// A front-end font as a pack's text is drawn in it: the pack's own, or the
// game's written with the pack's letters, from the fuller one as writeFonts
// writes it; as the game's where that can't be written.
std::optional<Font> fontAsPlayed(const Archive &files, const TranslationAdapter &adapter,
                                 const std::shared_ptr<ttf::Font> &made, const std::string &name) {
    std::vector<uint8_t> bytes;
    if (files.read(name, bytes))
        return std::nullopt;
    std::vector<uint8_t> forText = bytes;
    if (!adapter.pack() || !adapter.pack()->has(name)) {
        std::string from = fullerFont(files, name, bytes);
        std::vector<uint8_t> fromBytes;
        if (from.empty() || files.read(from, fromBytes)) {
            from = name;
            fromBytes = bytes;
        }
        if (fontForText(fromBytes, {adapter.codePage(), adapter.fontCodePage(from), made}, forText))
            forText = bytes;
    }
    Font font;
    if (parseFont(forText, font))
        return std::nullopt;
    return font;
}

// The room a line of NFS II SE's front end has to the screen's edge, by
// how 0x405540 places it: from x for one drawn from its left, up to x for
// one drawn to it, either side of x for a centred one.
int screenRoom(const TextTable::Place &place) {
    switch (place.style % 3) {
    case 0:
        return kScreenWidth - place.x;
    case 1:
        return place.x;
    default:
        return 2 * std::min(place.x, kScreenWidth - place.x);
    }
}

// NFS II SE's front-end lines wider than the screen leaves them, in the
// font of their size as played. A line the code places itself has x and
// y of 0, and size 24 picks no font, so neither is measured. Every line
// of the English fits its room so measured.
void pastScreenEdge(const Archive &files, const TranslationAdapter &adapter,
                    const std::map<TranslationKey, std::string> &applied, std::vector<TranslationOverflow> &out) {
    std::vector<uint8_t> bytes;
    TextTable table;
    if (files.read(kPlacedTable, bytes) || parseTextTable(bytes, table))
        return;
    std::shared_ptr<ttf::Font> made;
    (void)lettersFont(adapter, made); // unreadable: measured without its letters
    std::map<std::string, std::optional<Font>> fonts;
    for (const auto &[key, translation] : applied) {
        if (key.file != kPlacedTable)
            continue;
        size_t i = 0;
        const char *end = key.key.data() + key.key.size();
        if (std::from_chars(key.key.data(), end, i).ptr != end || i >= table.places.size())
            continue;
        const TextTable::Place &place = table.places[i];
        const std::string font = placedFont(place.fontSize);
        if (font.empty() || (place.x == 0 && place.y == 0))
            continue;
        const std::string file = "fedata/pc/text/" + font + ".ffn";
        auto [played, newFont] = fonts.try_emplace(file);
        if (newFont)
            played->second = fontAsPlayed(files, adapter, made, file);
        if (!played->second)
            continue;
        const int width = played->second->measure(shown(translation, adapter.codePage()));
        const int room = screenRoom(place);
        if (width > room)
            out.push_back({key, std::to_string(width) + " pixels wide in " + font + ", and " + std::to_string(room) +
                                    " to the screen's edge from x " + std::to_string(place.x)});
    }
}

// NFS II SE's race messages wider than the screen, in HUD.FSH's pictures
// as played: each byte's picture moves the pen on by its centre's x and
// its x, one with none by 10 (0x467370 to 0x467505). Where a message
// starts isn't traced, so only the screen's width is its room.
void raceMessagesPastScreen(const Archive &files, const TranslationAdapter &adapter,
                            const std::map<TranslationKey, std::string> &applied,
                            std::vector<TranslationOverflow> &out) {
    std::vector<uint8_t> hud;
    if (files.read(kRacePicturesFile, hud))
        return;
    std::vector<std::string> lines;
    std::vector<TranslationKey> keys;
    std::string drawn;
    std::string used;
    for (const auto &[key, translation] : applied) {
        used += shown(translation, adapter.codePage());
        if (key.file != kRaceText)
            continue;
        keys.push_back(key);
        lines.push_back(shown(inCapitals(translation, adapter.codePage()), adapter.codePage()));
        drawn += lines.back();
    }
    if (lines.empty())
        return;
    if (!adapter.pack() || !adapter.pack()->has(kRacePicturesFile)) {
        std::shared_ptr<ttf::Font> made;
        (void)lettersFont(adapter, made);
        std::vector<uint8_t> written;
        if (!raceLettersForText(hud, {adapter.codePage(), text::CodePage::kWindows1252, made}, drawn, used, written))
            hud = std::move(written);
    }
    ShapeBank bank;
    if (parseShapeBank(hud, bank))
        return;
    std::map<uint8_t, int> advances;
    for (const Shape &shape : bank.shapes)
        if (shape.name.size() == 4 && shape.name[0] == 'f' &&
            std::all_of(shape.name.begin() + 1, shape.name.end(), [](char c) { return c >= '0' && c <= '9'; }))
            if (const int code = std::stoi(shape.name.substr(1)); code >= 0x20 && code <= 0xff)
                advances[uint8_t(code)] = shape.centerX + shape.x;
    for (size_t i = 0; i < lines.size(); ++i) {
        int width = 0;
        for (const char c : lines[i]) {
            const auto found = advances.find(raceMessagePicture(uint8_t(c)));
            width += found == advances.end() ? 10 : found->second;
        }
        if (width > kScreenWidth)
            out.push_back({keys[i], std::to_string(width) + " pixels wide in HUD.FSH's pictures, wider than the " +
                                        std::to_string(kScreenWidth) + " of the screen"});
    }
}

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override {
        return {
            "the player's name, chat and the address: the pack's letters, as WM_CHAR in its code page; what the game keeps of a byte past 0x7F isn't known"};
    }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string &name : files.list()) {
            std::vector<uint8_t> bytes;
            if (isFont(name) || files.read(name, bytes))
                continue;
            if (isTextTable(name)) {
                TextTable table;
                if (parseTextTable(bytes, table))
                    continue;
                for (size_t i = 0; i < table.strings.size(); ++i) {
                    // An empty string shows nothing to translate.
                    if (table.strings[i].empty())
                        continue;
                    const std::string font = name.starts_with("fedata/pc/")
                                                 ? placedFont(i < table.places.size() ? table.places[i].fontSize : 0)
                                             : name.starts_with("gamedata/") ? kRaceFont
                                                                             : kAnyTextFont;
                    out.push_back({{name, std::to_string(i), ""}, text::windows1252ToUtf8(table.strings[i]), font});
                }
            } else if (isMenu(name)) {
                const std::string data = asString(bytes);
                for (const MenuLine &line : menuLines(data))
                    out.push_back(
                        {{name, line.key, ""},
                         text::windows1252ToUtf8(std::string_view(data).substr(line.from, line.to - line.from)),
                         kAnyTextFont});
            } else if (isCarText(name)) {
                const std::optional<CarText> car = readCarText(bytes);
                if (!car)
                    continue;
                for (size_t i = 0; i < car->strings.size(); ++i)
                    if (!car->strings[i].empty())
                        out.push_back(
                            {{name, std::to_string(i), ""}, text::windows1252ToUtf8(car->strings[i]), kAnyTextFont});
            }
        }
        return out;
    }

    std::string table(std::string_view file) const override {
        if (isMenu(file))
            return "menus.tsv";
        if (isCarText(file))
            return "cars.tsv";
        if (file.ends_with("textsim.eng"))
            return "textsim.tsv";
        return "text.tsv";
    }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        size_t count = 0;
        out = bytes;
        const auto translation = [&](const std::string &key) -> const std::string * {
            const auto it = applied.find({std::string(file), key, ""});
            return it == applied.end() ? nullptr : &it->second;
        };
        if (isTextTable(file)) {
            TextTable table;
            if (Error e = parseTextTable(bytes, table))
                return e;
            bool changed = false;
            for (size_t i = 0; i < table.strings.size(); ++i)
                if (const std::string *t = translation(std::to_string(i)); t && !table.strings[i].empty()) {
                    const std::string line = shown(file == kRaceText ? inCapitals(*t, codePage()) : *t, codePage());
                    changed |= line != table.strings[i];
                    table.strings[i] = line;
                    ++count;
                }
            // A table written again isn't byte for byte the game's: kept
            // as it is where no line changes, so the game reads its own.
            if (changed)
                out = writeTextTable(table);
        } else if (isMenu(file)) {
            std::string data = asString(bytes);
            const std::vector<MenuLine> lines = menuLines(data);
            for (auto it = lines.rbegin(); it != lines.rend(); ++it)
                if (const std::string *t = translation(it->key)) {
                    data.replace(it->from, it->to - it->from, shown(*t, codePage()));
                    ++count;
                }
            out.assign(data.begin(), data.end());
        } else if (isCarText(file)) {
            std::optional<CarText> car = readCarText(bytes);
            if (!car)
                return Error::fail(std::string(file) + " isn't a car's text the game reads");
            bool changed = false;
            for (size_t i = 0; i < car->strings.size(); ++i)
                if (const std::string *t = translation(std::to_string(i)); t && !car->strings[i].empty()) {
                    const std::string line = shown(*t, codePage());
                    changed |= line != car->strings[i];
                    car->strings[i] = line;
                    ++count;
                }
            if (changed)
                out = writeCarText(*car);
        }
        if (filled)
            *filled = count;
        return Error::success();
    }

    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        for (const std::string &name : game.list())
            if ((isFont(name) || name == kRacePicturesFile) && pack.has(name))
                out.push_back(name);
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        std::vector<std::function<bool(uint32_t)>> text;
        for (const std::string &name : files.list()) {
            if (!isFont(name))
                continue;
            std::vector<uint8_t> bytes;
            if (Error e = files.read(name, bytes))
                return e;
            // A font written as a fuller one has that one's letters.
            if (const std::string from = fullerFont(files, name, bytes); !from.empty())
                if (Error e = files.read(from, bytes))
                    return e;
            FontCells cells;
            if (Error e = readCells(bytes, {codePage(), fontCodePage(name), made}, cells))
                return Error::fail("The font " + name + " can't be read: " + e.message);
            auto draws = [letters = translationFontLetters(*this, cells.letters, made)](uint32_t c) {
                return c == ' ' || letters(c);
            };
            const std::string font = fontName(name);
            // The titles draw their letters of their own alphabet, and
            // NFS II SE's front end each line in the font of its size.
            if (font != kTitleFont && !name.starts_with("fedata/pc/"))
                text.push_back(draws);
            out.emplace(font, std::move(draws));
        }
        // The race's messages, in capitals, of HUD.FSH's pictures.
        std::vector<uint8_t> hud;
        ShapeBank bank;
        RacePictures pictures;
        if (files.has(kRacePicturesFile) && !files.read(kRacePicturesFile, hud) && !parseShapeBank(hud, bank) &&
            !readRacePictures(bank, {codePage(), text::CodePage::kWindows1252, made}, pictures))
            out.emplace(kRaceFont, [letters = translationFontLetters(*this, pictures.letters, made),
                                    page = codePage()](uint32_t c) {
                const uint32_t upper = text::toUpperLetter(c);
                return c == ' ' || letters(text::codePageHas(page, upper) ? upper : c);
            });
        if (out.empty())
            return Error::fail("The game's fonts aren't found");
        if (!text.empty())
            out.emplace(kAnyTextFont, [text = std::move(text)](uint32_t c) {
                return std::all_of(text.begin(), text.end(), [c](const auto &draws) { return draws(c); });
            });
        return Error::success();
    }

    std::vector<TranslationOverflow> overlong(const Archive &files, const std::vector<TranslatableText> & /*text*/,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        pastScreenEdge(files, *this, applied, out);
        raceMessagesPastScreen(files, *this, applied, out);
        if (!files.has("fedata/text/text.eng"))
            return out;
        // The titles' alphabet the pack's text makes, of every line of
        // the front end's table and menus: a line with a letter it leaves
        // out draws a space there in a title.
        std::vector<std::string> strings;
        for (const auto &[key, translation] : applied)
            if (key.file == "fedata/text/text.eng" || isMenu(key.file))
                strings.push_back(shown(translation, codePage()));
        const TitleAlphabet alphabet = titleAlphabet(strings, codePage());
        if (alphabet.left.empty())
            return out;
        for (const auto &[key, translation] : applied) {
            if (key.file != "fedata/text/text.eng" && !isMenu(key.file))
                continue;
            std::string missing;
            for (const char c : shown(translation, codePage()))
                if (const auto b = uint8_t(titleByte(uint8_t(c)));
                    alphabet.left.find(char(b)) != std::string::npos && missing.find(char(b)) == std::string::npos)
                    missing += char(b);
            if (!missing.empty())
                out.push_back({key, "its letters " + text::codePageToUtf8(missing, codePage()) + " aren't among the " +
                                        std::to_string(kTitleLetters) +
                                        " of the titles' alphabet: blank where it's a title"});
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

} // namespace

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

std::string gameLanguage(const stdfs::path &install) {
    static const std::array<std::pair<std::string_view, std::string_view>, 6> kLanguages{{{"english", "eng"},
                                                                                          {"german", "ger"},
                                                                                          {"french", "fre"},
                                                                                          {"spanish", "spa"},
                                                                                          {"italian", "ita"},
                                                                                          {"swedish", "swe"}}};
    std::error_code ec;
    stdfs::path file;
    for (const auto &entry : stdfs::directory_iterator(install, ec))
        if (text::equalsIgnoreCase(entry.path().filename().string(), "install.win"))
            file = entry.path();
    std::ifstream in(file);
    std::string line;
    if (file.empty() || !std::getline(in, line))
        return "eng";
    line = text::toLower(text::trim(line));
    for (const auto &[word, ending] : kLanguages)
        if (line == word || (line.size() > 3 && line.substr(3) == word))
            return std::string(ending);
    return "eng";
}

std::unique_ptr<Archive> textFiles(const GameFolders &folders) {
    return std::make_unique<TextFiles>(folders);
}

uint8_t raceMessagePicture(uint8_t byte) {
    switch (byte) {
    case '[':
    case '{':
        return '(';
    case ']':
    case '}':
        return ')';
    case '|':
        return 'I';
    case '`':
    case '^':
        return 0x91;
    case 0xe1:
    case 0xe4:
    case 0xe7:
    case 0xe9:
    case 0xed:
    case 0xf1:
    case 0xf3:
    case 0xf6:
    case 0xfa:
    case 0xfc:
        return uint8_t(byte - 0x20);
    default:
        return byte >= 'a' && byte <= 'z' ? uint8_t(byte - 0x20) : byte;
    }
}

Error raceLettersForText(const std::vector<uint8_t> &hud, const FontLettering &lettering, const std::string &drawn,
                         const std::string &used, std::vector<uint8_t> &out, std::string *notDrawn) {
    out = hud;
    if (notDrawn)
        notDrawn->clear();
    ShapeBank bank;
    if (Error e = parseShapeBank(hud, bank))
        return e;
    RacePictures pictures;
    if (Error e = readRacePictures(bank, lettering, pictures))
        return e;
    const TextLetters text = lettering.textLetters(pictures.letters);
    const auto capital = [&text](uint8_t byte) {
        const uint32_t letter = text.letter(byte);
        const uint32_t upper = text::toUpperLetter(letter);
        return text::codePageHas(text.codePage(), upper) ? upper : letter;
    };
    // The text's bytes first, then the code page's other letters, the
    // most used first.
    std::vector<std::pair<uint8_t, bool>> wanted;
    std::set<uint8_t> seen;
    for (const char c : drawn)
        if (uint8_t(c) >= 0x20 && seen.insert(uint8_t(c)).second)
            wanted.emplace_back(uint8_t(c), true);
    std::map<uint32_t, size_t> uses;
    for (const char c : used)
        ++uses[capital(uint8_t(c))];
    std::vector<uint8_t> typed;
    for (unsigned code = 0x80; code <= 0xff; ++code)
        if (isLetter(text.letter(uint8_t(code))) && !seen.contains(uint8_t(code)))
            typed.push_back(uint8_t(code));
    std::stable_sort(typed.begin(), typed.end(),
                     [&](uint8_t a, uint8_t b) { return uses[capital(a)] > uses[capital(b)]; });
    for (const uint8_t code : typed)
        wanted.emplace_back(code, false);

    size_t count = pictures.own.size();
    std::map<uint8_t, uint32_t> shows; // a picture's byte: the letter it's to draw
    std::map<uint8_t, Shape> written;
    for (const auto &[byte, inText] : wanted) {
        const uint8_t at = raceMessagePicture(byte);
        const uint32_t letter = text.letter(byte);
        // The space has no picture of the game's, nor `[` and the like,
        // which the program draws with another's: as it does.
        if (letter == ' ' || (at != byte && !isLetter(letter)))
            continue;
        const uint32_t shown = capital(byte);
        const auto missing = [&, byte = byte, inText = inText] {
            if (inText && notDrawn)
                *notDrawn += char(byte);
        };
        if (const auto it = shows.find(at); it != shows.end()) {
            if (it->second != shown)
                missing();
            continue;
        }
        const uint8_t from = shown == letter ? byte : text::codePageByte(text.codePage(), shown);
        const BitmapGlyph *glyph = text.glyph(from);
        const auto own = pictures.cells->find(at);
        if (glyph && own != pictures.cells->end() && *glyph == own->second) {
            shows[at] = shown;
            continue;
        }
        std::optional<Shape> picture = glyph ? racePicture(*glyph, pictures, at) : std::nullopt;
        if (!picture) {
            // A picture of its own would have been its glyph: one here is
            // another letter's, which is worse than none.
            if (own != pictures.cells->end()) {
                Shape gone;
                gone.name = text::format("f%03u", unsigned(at));
                if (!written.contains(at))
                    --count;
                written[at] = std::move(gone);
            }
            missing();
            continue;
        }
        if (own == pictures.cells->end()) {
            if (count >= size_t(kRacePictures)) {
                missing();
                continue;
            }
            ++count;
        }
        written[at] = std::move(*picture);
        shows[at] = shown;
    }
    if (written.empty())
        return Error::success();
    std::vector<Shape> shapes;
    shapes.reserve(written.size());
    for (auto &[byte, shape] : written)
        shapes.push_back(std::move(shape));
    return replaceShapes(hud, shapes, out);
}

Error fontForText(const std::vector<uint8_t> &font, const FontLettering &lettering, std::vector<uint8_t> &out,
                  bool titles, const std::string *drawn) {
    FontCells cells;
    if (Error e = readCells(font, lettering, cells))
        return e;
    const TextLetters text = lettering.textLetters(cells.letters);
    // A glyph made sits as the font's own do: their usual bearing and gap.
    std::vector<int> bearings;
    std::vector<int> gaps;
    std::map<std::vector<uint8_t>, uint8_t> ownAt;
    for (const auto &[byte, glyph] : *cells.own) {
        const Font::Glyph &g = cells.font.glyphs[byte];
        bearings.push_back(g.offsetX);
        gaps.push_back(g.advance - g.width - g.offsetX);
        ownAt.emplace(glyph.pixels, byte);
    }
    const int bearing = median(bearings);
    const int gap = median(gaps);
    // A made letter's ink is the commonest of its row (MadeLetters), which
    // in these fonts' grey edges is their palest: it's drawn instead as
    // solid as the font's own letters are most often over half.
    std::map<uint8_t, size_t> solidUses;
    for (const auto &[byte, glyph] : *cells.own)
        for (const uint8_t v : glyph.pixels)
            if (v > 127)
                ++solidUses[v];
    const uint8_t solid =
        solidUses.empty() ? 255 : std::max_element(solidUses.begin(), solidUses.end(), [](auto &a, auto &b) {
                                      return a.second < b.second;
                                  })->first;

    // The glyph each byte is to draw: a small letter's capital at the
    // byte the program makes of it in capitals, where the code page has
    // none; in the titles' font, also at its own byte where the program
    // leaves it small (below 0xE0 but a to z). Each with the byte whose
    // glyph it is.
    std::map<uint8_t, std::pair<const BitmapGlyph *, uint8_t>> wanted;
    for (unsigned code = 0x21; code <= 0xff; ++code)
        wanted[uint8_t(code)] = {text.glyph(uint8_t(code)), uint8_t(code)};
    for (unsigned code = 0xe0; code <= 0xff; ++code) {
        const auto capital = uint8_t(code - 0x20);
        const uint32_t letter = text.letter(uint8_t(code));
        if (wanted[capital].first || !isLetter(letter))
            continue;
        const uint8_t byte = text::codePageByte(text.codePage(), text::toUpperLetter(letter));
        if (byte != 0 && byte != code)
            wanted[capital] = {text.glyph(byte), byte};
    }
    if (titles)
        for (unsigned code = 0x21; code < 0xe0; ++code) {
            const uint32_t letter = text.letter(uint8_t(code));
            const uint32_t upper = text::toUpperLetter(letter);
            const uint8_t byte =
                upper == letter || (code >= 'a' && code <= 'z') ? 0 : text::codePageByte(text.codePage(), upper);
            if (byte != 0)
                wanted[uint8_t(code)] = {text.glyph(byte), byte};
        }
    std::set<uint8_t> leftOut;
    if (drawn)
        for (unsigned code = 0x80; code <= 0xff; ++code)
            if (drawn->find(char(code)) == std::string::npos) {
                wanted[uint8_t(code)] = {nullptr, uint8_t(code)};
                leftOut.insert(uint8_t(code));
            }

    std::map<uint8_t, FontGlyphPicture> pictures;
    for (const auto &[byte, source] : wanted) {
        const auto [glyph, drawnBy] = source;
        const auto own = cells.own->find(byte);
        if (glyph && own != cells.own->end() && *glyph == own->second)
            continue;
        // A byte the pack has no letter for keeps the font's own glyph:
        // NFS II SE stopped in its menus with swiss36 written so, its Ö emptied.
        if (!glyph && (own == cells.own->end() || !leftOut.contains(byte)))
            continue;
        FontGlyphPicture picture;
        if (!glyph) {
            pictures.emplace(byte, std::move(picture));
            continue;
        }
        int inkTop = glyph->height;
        int inkBottom = -1;
        for (int y = 0; y < glyph->height; ++y)
            for (int x = 0; x < glyph->width; ++x)
                if (glyph->pixels[size_t(y) * size_t(glyph->width) + size_t(x)] != 0) {
                    inkTop = std::min(inkTop, y);
                    inkBottom = std::max(inkBottom, y);
                }
        // One of the font's own, drawn at another byte: its spacing too.
        const auto same = ownAt.find(glyph->pixels);
        const Font::Glyph *from =
            same != ownAt.end() && glyph->height == cells.rows ? &cells.font.glyphs[same->second] : nullptr;
        if (inkBottom < 0) {
            picture.advance = from ? from->advance : glyph->width + gap;
            pictures.emplace(byte, std::move(picture));
            continue;
        }
        picture.width = glyph->width;
        picture.height = inkBottom - inkTop + 1;
        picture.coverage.assign(glyph->pixels.begin() + std::ptrdiff_t(size_t(inkTop) * size_t(glyph->width)),
                                glyph->pixels.begin() + std::ptrdiff_t(size_t(inkBottom + 1) * size_t(glyph->width)));
        if (text.made(drawnBy))
            for (uint8_t &v : picture.coverage)
                v = v ? solid : 0;
        picture.offsetX = from ? from->offsetX : bearing;
        picture.offsetY = cells.top + inkTop;
        picture.advance = from ? from->advance : bearing + glyph->width + gap;
        pictures.emplace(byte, std::move(picture));
    }
    if (pictures.empty()) {
        out = font;
        return Error::success();
    }
    return writeFontGlyphs(font, pictures, out);
}

namespace {

// The glyph NFS III's titles draw a letter of their alphabet with: R with
// r's and - with _'s (0x4d9492).
uint8_t titleGlyph(char c) {
    return uint8_t(c == 'R' ? 'r' : c == '-' ? '_' : c);
}

// A glyph's height in NFS III's copy of the glyphs: its picture's box with
// the line's top (0x4f0b60), none for the space or a code without a glyph.
int cachedHeight(const Font &font, uint8_t code) {
    const Font::Glyph &g = font.glyphs[code];
    return code == ' ' || !font.has(code) ? 0 : std::max(0, g.offsetY + g.height) - std::min(0, g.offsetY);
}

} // namespace

GlyphCache glyphCache(const std::vector<uint8_t> &titleFont, std::string_view alphabet,
                      const std::vector<uint8_t> &cachedFont) {
    constexpr int kSide = 256;
    constexpr int kRowEnd = 255;
    constexpr int kCachedTop = 128;
    struct Placed {
        int x;
        int y;
        int width;
        int height;
        bool title;
        char byte;
    };
    std::vector<Placed> placed;
    int x = 0;
    int y = 0;
    int tallest = 0;
    const auto place = [&](const Font &font, uint8_t code, bool title, char byte) {
        const Font::Glyph &g = font.glyphs[code];
        const int width = g.advance + 1;
        const int height = cachedHeight(font, code);
        tallest = std::max(tallest, height);
        if (x + width + 4 > kRowEnd) {
            y += tallest;
            x = 0;
            tallest = 0;
        }
        placed.push_back({x, y, width, height, title, byte});
        x += width;
    };
    Font titles;
    if (!parseFont(titleFont, titles))
        for (const char c : alphabet)
            place(titles, titleGlyph(c), true, c);
    Font cached;
    if (!parseFont(cachedFont, cached)) {
        x = 0;
        y = kCachedTop;
        for (unsigned code = 0x20; code <= 0xff; ++code)
            place(cached, uint8_t(code), false, char(code));
    }
    GlyphCache out;
    for (size_t i = 0; i < placed.size(); ++i) {
        const Placed &p = placed[i];
        bool lost = p.height > 0 && (p.y >= kSide || p.y + p.height > kSide);
        for (size_t j = i + 1; !lost && p.height > 0 && j < placed.size(); ++j) {
            const Placed &q = placed[j];
            lost = q.height > 0 && q.x < p.x + p.width && p.x < q.x + q.width && q.y < p.y + p.height &&
                   p.y < q.y + q.height;
        }
        if (lost)
            (p.title ? out.titles : out.cached) += p.byte;
    }
    return out;
}

TitleAlphabet titleAlphabet(const std::vector<std::string> &strings, text::CodePage codePage) {
    std::map<uint8_t, size_t> uses;
    for (const std::string &s : strings)
        for (const char c : s) {
            // By the letter as written: Greek's ς is put in capitals at a
            // byte that's no letter of its code page, drawn as Σ.
            if (isLetter(text::codePageCodePoint(codePage, uint8_t(c))))
                ++uses[titleByte(uint8_t(c))];
        }
    std::vector<std::pair<uint8_t, size_t>> byUse(uses.begin(), uses.end());
    std::stable_sort(byUse.begin(), byUse.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    std::set<uint8_t> kept;
    TitleAlphabet out;
    for (const auto &[byte, count] : byUse) {
        if (kept.size() < kTitleLetters - 1)
            kept.insert(byte);
        else
            out.left += char(byte);
    }
    out.letters = " ";
    for (const uint8_t byte : kept)
        out.letters += char(byte);
    std::sort(out.left.begin(), out.left.end());
    for (const auto &[byte, count] : byUse)
        if (kept.count(byte))
            out.byUse += char(byte);
    return out;
}

void fitTitleAlphabet(TitleAlphabet &alphabet, const std::vector<uint8_t> &titleFont,
                      const std::vector<uint8_t> &cachedFont) {
    Font font;
    if (parseFont(titleFont, font))
        return;
    const auto height = [&](char c) { return cachedHeight(font, titleGlyph(c)); };
    // A letter not in the alphabet is drawn as its first (0x4d936f), so the
    // space stays there.
    const size_t first = alphabet.letters.starts_with(' ') ? 1 : 0;
    for (;;) {
        std::stable_sort(alphabet.letters.begin() + std::ptrdiff_t(first), alphabet.letters.end(),
                         [&](char a, char b) { return height(a) > height(b); });
        if (glyphCache(titleFont, alphabet.letters, cachedFont).titles.empty() || alphabet.byUse.empty())
            return;
        const char least = alphabet.byUse.back();
        alphabet.byUse.pop_back();
        alphabet.letters.erase(alphabet.letters.find(least), 1);
        alphabet.left += least;
        std::sort(alphabet.left.begin(), alphabet.left.end());
    }
}

namespace {

// The game's fonts written into `folder` for a pack, as fontForText, where
// that changes them; not those the pack brings in its own. NFS III's
// titles' `alphabet` (null for a game without one) is fitted to the
// titles' font as written, before the cached font is checked against
// both in the game's copy of their glyphs.
Error writeFonts(const TextFiles &game, const TranslationLettering &lettering, const std::string &drawn,
                 TitleAlphabet *alphabet, const stdfs::path &folder, std::vector<std::string> *log, bool &any) {
    if (!lettering.adapter || !lettering.adapter->pack() || !any)
        return Error::success();
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(*lettering.adapter, made))
        return e;
    std::vector<std::string> names;
    std::vector<uint8_t> titleBytes;
    std::vector<uint8_t> cachedBytes;
    for (const std::string &name : game.list()) {
        if (!isFont(name))
            continue;
        names.push_back(name);
        // A font that can't be read is as none: no glyphs in the copy.
        if (fontName(name) == kTitleFont && titleBytes.empty() && game.read(name, titleBytes))
            titleBytes.clear();
        if (fontName(name) == kCachedFont && cachedBytes.empty() && game.read(name, cachedBytes))
            cachedBytes.clear();
    }
    const auto rank = [](const std::string &name) {
        return fontName(name) == kTitleFont ? 0 : fontName(name) == kCachedFont ? 2 : 1;
    };
    std::stable_sort(names.begin(), names.end(),
                     [&](const std::string &a, const std::string &b) { return rank(a) < rank(b); });
    bool fitted = alphabet == nullptr;
    const auto fit = [&] {
        if (!fitted)
            fitTitleAlphabet(*alphabet, titleBytes, cachedBytes);
        fitted = true;
    };
    const auto lost = [&](const std::vector<uint8_t> &font) {
        return glyphCache(titleBytes, alphabet ? std::string_view(alphabet->letters) : kEnglishTitles, font).cached;
    };
    int written = 0;
    bool firstTitle = true;
    for (const std::string &name : names) {
        if (rank(name) > 0)
            fit();
        std::vector<uint8_t> bytes;
        if (lettering.adapter->pack()->has(name) || game.read(name, bytes))
            continue;
        std::vector<uint8_t> forText;
        const bool cached = fontName(name) == kCachedFont;
        std::string from = fullerFont(game, name, bytes);
        std::vector<uint8_t> fromBytes;
        if (from.empty() || game.read(from, fromBytes)) {
            from = name;
            fromBytes = bytes;
        }
        // The cached font draws the name the player types (0x4ccfc0's
        // letters, T38): it keeps every letter of the code page too, unless
        // that leaves a byte the text draws without room.
        std::string kept = drawn;
        if (cached)
            for (unsigned code = 0x80; code <= 0xff; ++code)
                if (isLetter(text::codePageCodePoint(lettering.codePage(), uint8_t(code))) &&
                    kept.find(char(code)) == std::string::npos)
                    kept += char(code);
        const FontLettering forFont = fontLettering(lettering, made, from);
        const bool titles = fontName(name) == kTitleFont;
        Error e = fontForText(fromBytes, forFont, forText, titles, cached ? &kept : nullptr);
        if (!e && cached && kept != drawn) {
            const std::string past = lost(forText);
            if (std::any_of(past.begin(), past.end(), [&](char c) { return drawn.find(c) != std::string::npos; })) {
                if (log)
                    log->push_back("The font " + name +
                                   " hasn't room for the letters a player can type besides "
                                   "the text's: only the text's kept");
                e = fontForText(fromBytes, forFont, forText, titles, &drawn);
            }
        }
        if (e) {
            if (log)
                log->push_back("The font " + name + " is kept as it is: " + e.message);
            continue;
        }
        if (titles && firstTitle) {
            titleBytes = forText;
            firstTitle = false;
        }
        if (forText == bytes || (from != name && forText == fromBytes))
            continue;
        if (const std::string past = cached ? lost(forText) : std::string(); log && !past.empty())
            log->push_back("The font " + name + " hasn't room for these in the game's copy of it: " +
                           text::codePageToUtf8(past, lettering.codePage()));
        const stdfs::path to = folder / stdfs::path(name);
        std::error_code ec;
        stdfs::create_directories(to.parent_path(), ec);
        if (!writeFile(to, forText))
            return Error::fail("Can't write " + to.string());
        ++written;
    }
    fit();
    if (log && written)
        log->push_back(std::to_string(written) + " of the game's fonts written with the pack's letters");
    return Error::success();
}

// Every line of the game's text, as written.
std::string everyLine(const Archive &files) {
    std::string out;
    for (const std::string &name : files.list()) {
        std::vector<uint8_t> bytes;
        if (isFont(name) || name == kRacePicturesFile || files.read(name, bytes))
            continue;
        TextTable table;
        if (isTextTable(name) && !parseTextTable(bytes, table))
            for (const std::string &line : table.strings)
                out += line;
        if (isMenu(name)) {
            const std::string data = asString(bytes);
            for (const MenuLine &line : menuLines(data))
                out += data.substr(line.from, line.to - line.from);
        }
        if (const std::optional<CarText> car = isCarText(name) ? readCarText(bytes) : std::nullopt)
            for (const std::string &line : car->strings)
                out += line;
    }
    return out;
}

// NFS II SE's HUD.FSH written into `folder` with the pictures the pack's
// race messages draw (raceLettersForText); not where the pack brings its own.
Error writeRacePictures(const TextFiles &game, const Archive &translated, const TranslationLettering &lettering,
                        const stdfs::path &folder, std::vector<std::string> *log, bool &any) {
    std::vector<uint8_t> hud;
    std::vector<uint8_t> race;
    TextTable table;
    if (!any || !lettering.adapter || !lettering.adapter->pack() || lettering.adapter->pack()->has(kRacePicturesFile) ||
        game.read(kRacePicturesFile, hud) || translated.read(kRaceText, race) || parseTextTable(race, table))
        return Error::success();
    std::shared_ptr<ttf::Font> made;
    if (Error e = lettersFont(*lettering.adapter, made))
        return e;
    std::string drawn;
    for (const std::string &line : table.strings)
        drawn += line;
    std::vector<uint8_t> written;
    std::string notDrawn;
    if (Error e = raceLettersForText(hud, {lettering.codePage(), text::CodePage::kWindows1252, made}, drawn,
                                     everyLine(translated), written, &notDrawn)) {
        if (log)
            log->push_back("HUD.FSH is kept as it is: " + e.message);
        return Error::success();
    }
    if (log && !notDrawn.empty())
        log->push_back("HUD.FSH has no picture for these of the race's messages: " +
                       text::codePageToUtf8(notDrawn, lettering.codePage()));
    if (written == hud)
        return Error::success();
    const stdfs::path to = folder / stdfs::path(kRacePicturesFile);
    std::error_code ec;
    stdfs::create_directories(to.parent_path(), ec);
    if (!writeFile(to, written))
        return Error::fail("Can't write " + to.string());
    if (log)
        log->push_back("HUD.FSH written with the pack's letters for the race's messages");
    return Error::success();
}

// The front end's text as written, for the titles' alphabet: the table's
// strings and the menus' lines.
std::vector<std::string> frontEndText(const Archive &files) {
    std::vector<std::string> out;
    for (const std::string &name : files.list()) {
        std::vector<uint8_t> bytes;
        if ((name != "fedata/text/text.eng" && !isMenu(name)) || files.read(name, bytes))
            continue;
        if (isMenu(name)) {
            const std::string data = asString(bytes);
            for (const MenuLine &line : menuLines(data))
                out.push_back(data.substr(line.from, line.to - line.from));
            continue;
        }
        TextTable table;
        if (!parseTextTable(bytes, table))
            out.insert(out.end(), table.strings.begin(), table.strings.end());
    }
    return out;
}

// The bytes the front end's text draws, of its table, menus and cars, and
// those the program makes of them in capitals.
std::string drawnBytes(const Archive &files) {
    std::vector<std::string> strings = frontEndText(files);
    for (const std::string &name : files.list()) {
        std::vector<uint8_t> bytes;
        if (!isCarText(name) || files.read(name, bytes))
            continue;
        if (const std::optional<CarText> car = readCarText(bytes))
            strings.insert(strings.end(), car->strings.begin(), car->strings.end());
    }
    std::string out;
    for (const std::string &s : strings)
        for (const char c : s)
            for (const char b : {c, char(titleByte(uint8_t(c)))})
                if (out.find(b) == std::string::npos)
                    out += b;
    return out;
}

} // namespace

Error translateFiles(GameFolders &folders, const ContentSession *session, const stdfs::path &packFolder,
                     const stdfs::path &folder, std::vector<std::string> *log) {
    std::unique_ptr<Archive> translated = textFiles(folders);
    const Archive *untranslated = translated.get();
    TranslationLettering lettering;
    if (session) {
        if (Error e = applyTranslation(translationAdapter(), *session, translated, log, &lettering))
            return e;
    } else if (!packFolder.empty()) {
        if (Error e = applyTranslationFolder(translationAdapter(), packFolder, packFolder.filename().string(),
                                             translated, log, &lettering))
            return e;
    }
    if (lettering.adapter)
        folders.typedCodePage = lettering.codePage();
    // A profile with no translation: its files as they are.
    if (translated.get() == untranslated)
        return Error::success();
    std::error_code ec;
    stdfs::remove_all(folder, ec);
    stdfs::create_directories(folder, ec);
    if (ec)
        return Error::fail("Can't make " + folder.string() + ": " + ec.message());
    const TextFiles game(folders);
    const std::string language = gameLanguage(folders.install);
    // The English's name, as the game reads its language's.
    const auto inLanguage = [&language](std::string name) {
        if (name.ends_with(kEnglish))
            name.replace(name.size() - kEnglish.size(), kEnglish.size(), "." + language);
        return name;
    };
    bool any = false;
    for (const std::string &name : game.list()) {
        std::vector<uint8_t> bytes;
        std::vector<uint8_t> original;
        // HUD.FSH is a pack's own here, else writeRacePictures's.
        if (isFont(name) || translated->read(name, bytes) || (!game.read(name, original) && original == bytes))
            continue;
        if (const size_t viv = name.find(kViv); viv != std::string::npos) {
            // The car's archive as the game finds it, its text in the
            // game's language in place.
            const std::string archiveName = name.substr(0, viv + kViv.size() - 1);
            VivArchive archive;
            if (Error e = archive.open(game.archives().at(archiveName)))
                return e;
            const std::string member = inLanguage(name.substr(viv + kViv.size()));
            std::vector<std::vector<uint8_t>> kept;
            std::vector<VivFile> files;
            bool placed = false;
            kept.reserve(archive.entries().size());
            for (const VivArchive::Entry &entry : archive.entries()) {
                if (normalizeArchiveName(entry.name) == member) {
                    files.push_back({entry.name, bytes});
                    placed = true;
                    continue;
                }
                kept.emplace_back();
                if (Error e = archive.read(entry.name, kept.back()))
                    return e;
                files.push_back({entry.name, kept.back()});
            }
            if (!placed)
                files.push_back({member, bytes});
            std::vector<uint8_t> written;
            if (Error e = writeViv(files, written))
                return e;
            bytes = std::move(written);
        }
        const stdfs::path to = folder / stdfs::path(name.find(kViv) != std::string::npos
                                                        ? name.substr(0, name.find(kViv) + kViv.size() - 1)
                                                        : inLanguage(name));
        stdfs::create_directories(to.parent_path(), ec);
        if (!writeFile(to, bytes))
            return Error::fail("Can't write " + to.string());
        any = true;
    }
    std::optional<TitleAlphabet> alphabet;
    if (game.has("fedata/text/text.eng") && any)
        alphabet = titleAlphabet(frontEndText(*translated), lettering.codePage());
    if (Error e =
            writeFonts(game, lettering, drawnBytes(*translated), alphabet ? &*alphabet : nullptr, folder, log, any))
        return e;
    if (Error e = writeRacePictures(game, *translated, lettering, folder, log, any))
        return e;
    if (alphabet) {
        folders.titleAlphabet = alphabet->letters;
        if (log && !alphabet->left.empty())
            log->push_back("The titles' alphabet holds " + std::to_string(alphabet->letters.size()) +
                           " letters, so these are spaces in titles: " +
                           text::codePageToUtf8(alphabet->left, lettering.codePage()));
    }
    if (any)
        folders.layers.push_back({folder, {}});
    return Error::success();
}

} // namespace reluva::nfs
