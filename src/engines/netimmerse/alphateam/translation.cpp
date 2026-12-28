// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/alphateam/translation.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/netimmerse/alphateam/content.h"
#include "engines/netimmerse/formats/ddf.h"
#include "engines/netimmerse/formats/pac_archive.h"
#include "graphics/bitmap_letters.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::netimmerse::alphateam {

namespace stdfs = std::filesystem;

namespace {

constexpr std::string_view kTextArchive = "locale_en.pac";
constexpr std::string_view kFontArchive = "etc.pac";
constexpr std::string_view kTableEnd = "_en.txt";

bool isTable(std::string_view name) {
    return name.ends_with(kTableEnd) && name.find('/') == std::string_view::npos;
}

bool isFont(std::string_view name) {
    return name.ends_with(".ddf") && name.find('/') == std::string_view::npos;
}

std::string_view asText(const std::vector<uint8_t> &bytes) {
    return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
}

// A line of a table, without its line's end.
struct TableLine {
    std::string_view text;
    size_t at = 0;  // where it starts in the file
    size_t end = 0; // where its line's end starts
};

std::vector<TableLine> tableLines(std::string_view file) {
    std::vector<TableLine> out;
    for (size_t at = 0; at < file.size();) {
        size_t next = file.find('\n', at);
        if (next == std::string_view::npos)
            next = file.size();
        size_t end = next;
        if (end > at && file[end - 1] == '\r')
            --end;
        out.push_back({file.substr(at, end - at), at, end});
        at = next + 1;
    }
    return out;
}

bool isKeyLine(std::string_view line) {
    return line.size() >= 4 && line.starts_with("==") && line.ends_with("==");
}

// The game's lines are what follow an entry's key line, blank lines and
// those starting with '#' (the files' comments) left out.
bool isTextLine(std::string_view line) {
    return !line.empty() && line.front() != '#' && !isKeyLine(line);
}

// An entry: its key, and the span of its lines of text in the file.
struct TableEntry {
    std::string key;
    std::vector<std::string_view> lines;
    size_t from = 0; // the first line's start
    size_t to = 0;   // the last line's end, before its line's end
};

std::vector<TableEntry> tableEntries(std::string_view file) {
    std::vector<TableEntry> out;
    for (const TableLine &line : tableLines(file)) {
        if (isKeyLine(line.text)) {
            out.push_back({std::string(line.text.substr(2, line.text.size() - 4)), {}, 0, 0});
            continue;
        }
        if (out.empty() || !isTextLine(line.text))
            continue;
        TableEntry &entry = out.back();
        if (entry.lines.empty())
            entry.from = line.at;
        entry.lines.push_back(line.text);
        entry.to = line.end;
    }
    std::erase_if(out, [](const TableEntry &e) { return e.lines.empty(); });
    return out;
}

// A translation is written as the entry's lines, one for each of its own:
// a blank one, or one the game would read as a comment or a key, can't be;
// nor a '[', which the text window reads as starting a mark it hides, up
// to the next ']' (measured on the title screen).
bool fitsTable(std::string_view translation) {
    if (translation.find_first_of("\r[") != std::string_view::npos)
        return false;
    for (size_t at = 0;;) {
        const size_t next = translation.find('\n', at);
        if (!isTextLine(translation.substr(at, next == std::string_view::npos ? next : next - at)))
            return false;
        if (next == std::string_view::npos)
            return true;
        at = next + 1;
    }
}

std::string tableName(std::string_view file) {
    std::string stem(file.substr(0, file.size() - kTableEnd.size()));
    return stem + ".tsv";
}

// A page of a font, as the game's are: an 8-bit TGA with a palette of 32
// bits a colour, white, its alpha the glyphs' coverage.
struct Page {
    std::vector<uint8_t> header;  // the header and the palette, kept as they are
    std::vector<uint8_t> alphaOf; // by palette index
    bool topFirst = true;
    int width = 0;
    int height = 0;
    std::vector<uint8_t> alpha; // rows top first
};

Error readPage(const std::vector<uint8_t> &file, Page &out) {
    out = {};
    if (file.size() < 18)
        return Error::fail("too short for a TGA");
    const size_t idLength = file[0];
    const size_t first = size_t(file[3] | file[4] << 8);
    const size_t colours = size_t(file[5] | file[6] << 8);
    out.width = file[12] | file[13] << 8;
    out.height = file[14] | file[15] << 8;
    if (file[1] != 1 || file[2] != 1 || file[7] != 32 || file[16] != 8 || first != 0 || colours == 0 || colours > 256)
        return Error::fail("not an 8-bit TGA with a palette, as the game's pages are");
    const size_t pixels = 18 + idLength + colours * 4;
    if (file.size() < pixels + size_t(out.width) * size_t(out.height))
        return Error::fail("cut short");
    out.header.assign(file.begin(), file.begin() + std::ptrdiff_t(pixels));
    for (size_t i = 0; i < colours; ++i)
        out.alphaOf.push_back(file[18 + idLength + i * 4 + 3]);
    out.alphaOf.resize(256, 0);
    out.topFirst = (file[17] & 0x20) != 0;
    out.alpha.resize(size_t(out.width) * size_t(out.height));
    for (int y = 0; y < out.height; ++y) {
        const size_t row = size_t(out.topFirst ? y : out.height - 1 - y);
        for (int x = 0; x < out.width; ++x)
            out.alpha[size_t(y) * size_t(out.width) + size_t(x)] =
                out.alphaOf[file[pixels + row * size_t(out.width) + size_t(x)]];
    }
    return Error::success();
}

// The page with `alpha` as its pixels, each the palette's nearest.
std::vector<uint8_t> writePage(const Page &page, const std::vector<uint8_t> &alpha) {
    const size_t colours = size_t(page.header[5] | page.header[6] << 8);
    std::array<uint8_t, 256> nearest{};
    for (int a = 0; a < 256; ++a) {
        int best = 256;
        for (size_t i = 0; i < colours; ++i)
            if (const int d = std::abs(int(page.alphaOf[i]) - a); d < best) {
                best = d;
                nearest[size_t(a)] = uint8_t(i);
            }
    }
    std::vector<uint8_t> out = page.header;
    out.resize(page.header.size() + alpha.size());
    for (int y = 0; y < page.height; ++y) {
        const size_t row = size_t(page.topFirst ? y : page.height - 1 - y);
        for (int x = 0; x < page.width; ++x)
            out[page.header.size() + row * size_t(page.width) + size_t(x)] =
                nearest[alpha[size_t(y) * size_t(page.width) + size_t(x)]];
    }
    return out;
}

// A page's rows, the baseline at `ascent`: a glyph's cell.
struct Cell {
    int ascent = 0;
    int rows = 0;
};

Cell cellOf(const DdfFont &font, int page) {
    return {font.pageAscent[size_t(page)], font.pageAscent[size_t(page)] + font.pageDescent[size_t(page)]};
}

// A glyph's coverage in its cell, as far as the cell goes.
std::optional<BitmapGlyph> cellGlyph(const DdfFont::Glyph &g, const Cell &cell, const Page &page) {
    if (g.width() <= 0 || g.height() <= 0)
        return std::nullopt;
    BitmapGlyph out{g.width(), cell.rows, std::vector<uint8_t>(size_t(g.width()) * size_t(cell.rows), 0)};
    for (int k = 0; k < g.height(); ++k) {
        const int row = cell.ascent - g.above + k;
        const int y = g.y + k;
        if (row < 0 || row >= cell.rows || y < 0 || y >= page.height)
            continue;
        for (int x = 0; x < g.width(); ++x)
            if (g.x + x >= 0 && g.x + x < page.width)
                out.pixels[size_t(row) * size_t(g.width()) + size_t(x)] =
                    page.alpha[size_t(y) * size_t(page.width) + size_t(g.x + x)];
    }
    return out;
}

// A glyph of one cell at another's size, each pixel the average of what
// it covers, the baselines kept together.
BitmapGlyph scaledGlyph(const BitmapGlyph &g, const Cell &from, const Cell &to) {
    const double s = double(to.rows) / double(from.rows);
    const int width = std::max(1, int(std::lround(g.width * s)));
    BitmapGlyph out{width, to.rows, std::vector<uint8_t>(size_t(width) * size_t(to.rows), 0)};
    const double shift = to.ascent - from.ascent * s;
    for (int y = 0; y < to.rows; ++y)
        for (int x = 0; x < width; ++x) {
            const double y0 = (y - shift) / s;
            const double y1 = (y + 1 - shift) / s;
            const double x0 = x / s;
            const double x1 = (x + 1) / s;
            double sum = 0;
            double area = 0;
            for (int sy = std::max(0, int(std::floor(y0))); sy < std::min(g.height, int(std::ceil(y1))); ++sy)
                for (int sx = std::max(0, int(std::floor(x0))); sx < std::min(g.width, int(std::ceil(x1))); ++sx) {
                    const double a = (std::min(y1, sy + 1.0) - std::max(y0, double(sy))) *
                                     (std::min(x1, sx + 1.0) - std::max(x0, double(sx)));
                    sum += a * g.pixels[size_t(sy) * size_t(g.width) + size_t(sx)];
                    area += a;
                }
            out.pixels[size_t(y) * size_t(width) + size_t(x)] =
                uint8_t(std::lround(area > 0 ? sum / ((x1 - x0) * (y1 - y0)) : 0));
        }
    return out;
}

int median(std::vector<int> values) {
    if (values.empty())
        return 0;
    std::nth_element(values.begin(), values.begin() + std::ptrdiff_t(values.size() / 2), values.end());
    return values[values.size() / 2];
}

// A font's glyphs for its letters (BitmapLetters) at page 1's size, by
// byte: its own of page 1, and page 0's scaled to it.
struct FontGlyphs {
    DdfFont font;
    Page pages[2];
    // shared with the letters, which outlive it
    std::shared_ptr<std::map<uint8_t, BitmapGlyph>> own = std::make_shared<std::map<uint8_t, BitmapGlyph>>();
    std::shared_ptr<BitmapLetters> letters;
};

Error readFont(const std::vector<uint8_t> &font, const std::vector<uint8_t> &page0, const std::vector<uint8_t> &page1,
               const FontLettering &lettering, FontGlyphs &out) {
    if (Error e = out.font.parse(font))
        return e;
    const DdfFont &f = out.font;
    if (f.pages != 2 || f.last != 255 || f.first > 128)
        return Error::fail("not two pages of the bytes " + std::to_string(f.first) + " to 255");
    for (int c = f.first; c <= f.last; ++c)
        if (f.glyphs[size_t(c - f.first)].page != (c < 128 ? 0 : 1))
            return Error::fail("byte " + std::to_string(c) + " isn't on the page the game's fonts have it on");
    for (int p = 0; p < 2; ++p) {
        if (Error e = readPage(p ? page1 : page0, out.pages[p]))
            return Error::fail("page " + std::to_string(p) + ": " + e.message);
        if (out.pages[p].width != f.pageWidth || out.pages[p].height != f.pageHeight)
            return Error::fail("page " + std::to_string(p) + " isn't of the font's size");
    }
    const Cell small = cellOf(f, 1);
    for (int c = f.first; c <= f.last; ++c) {
        const int page = c < 128 ? 0 : 1;
        auto glyph = cellGlyph(f.glyphs[size_t(c - f.first)], cellOf(f, page), out.pages[page]);
        if (glyph)
            out.own->emplace(uint8_t(c), page ? *glyph : scaledGlyph(*glyph, cellOf(f, 0), small));
    }
    out.letters =
        std::make_shared<BitmapLetters>(lettering.glyphs([own = out.own](uint8_t byte) -> const BitmapGlyph * {
            const auto it = own->find(byte);
            return it == own->end() ? nullptr : &it->second;
        }));
    return Error::success();
}

std::vector<uint8_t> writeFont(const DdfFont &font) {
    std::vector<uint8_t> out(4 + 64, 0);
    std::copy_n("FNT2", 4, out.begin());
    std::copy_n(font.name.begin(), std::min<size_t>(font.name.size(), 63), out.begin() + 4);
    const auto put = [&out](int v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(unsigned(v) >> 8));
    };
    for (const int v : {font.pageWidth, font.pageHeight, font.first, font.last, font.pages})
        put(v);
    for (int p = 0; p < font.pages; ++p) {
        put(font.pageAscent[size_t(p)]);
        put(font.pageDescent[size_t(p)]);
    }
    for (const DdfFont::Glyph &g : font.glyphs)
        for (const int v : {g.x, g.y, g.above, g.below, -g.left, g.right, g.advance, 0, g.page})
            put(v);
    return out;
}

// An archive of files held in memory, by normalized name.
class HeldFiles : public Archive {
public:
    explicit HeldFiles(std::map<std::string, std::vector<uint8_t>> files) : _files(std::move(files)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, bytes] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _files.contains(normalizeArchiveName(name)); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto it = _files.find(normalizeArchiveName(name));
        if (it == _files.end())
            return Error::fail(std::string(name) + " isn't among the game's text and fonts");
        out = it->second;
        return Error::success();
    }
    std::string describe() const override { return "LEGO Alpha Team's text and fonts"; }

private:
    std::map<std::string, std::vector<uint8_t>> _files;
};

class Adapter : public TranslationAdapter {
public:
    std::vector<std::string> typing() const override { return {"nowhere the player types was found"}; }
    std::vector<TranslatableText> text(const Archive &files) const override {
        std::vector<TranslatableText> out;
        for (const std::string &name : files.list()) {
            std::vector<uint8_t> bytes;
            if (!isTable(name) || files.read(name, bytes))
                continue;
            for (const TableEntry &entry : tableEntries(asText(bytes))) {
                std::string english;
                for (const std::string_view line : entry.lines)
                    english += (english.empty() ? "" : "\n") + text::windows1252ToUtf8(line);
                out.push_back({{name, entry.key, ""}, english, kTranslationFont});
            }
        }
        return out;
    }

    std::string table(std::string_view file) const override { return tableName(file); }

    Error fill(std::string_view file, const std::vector<uint8_t> &bytes,
               const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
               size_t *filled) const override {
        size_t count = 0;
        out = bytes;
        if (isTable(file)) {
            const std::string_view text = asText(bytes);
            // The line's end the file has, for the lines a translation adds.
            const std::string_view end = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
            const std::vector<TableEntry> entries = tableEntries(text);
            std::string result(text);
            for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
                const auto t = applied.find({std::string(file), it->key, ""});
                if (t == applied.end() || !fitsTable(t->second))
                    continue;
                std::string written = text::toCodePage(t->second, codePage());
                for (size_t at = 0; (at = written.find('\n', at)) != std::string::npos; at += end.size())
                    written.replace(at, 1, end);
                result.replace(it->from, it->to - it->from, written);
                ++count;
            }
            out.assign(result.begin(), result.end());
        }
        if (filled)
            *filled = count;
        return Error::success();
    }

    std::vector<std::string> packFiles(const Archive &pack, const Archive &game) const override {
        std::vector<std::string> out;
        for (const std::string &name : game.list())
            if (!isTable(name) && pack.has(name))
                out.push_back(name);
        return out;
    }

    Error letters(const Archive &files, bool /*borrowed*/, TranslationFonts &out) const override {
        out.clear();
        std::shared_ptr<ttf::Font> made;
        if (Error e = lettersFont(*this, made))
            return e;
        std::vector<std::function<bool(uint32_t)>> fonts;
        for (const std::string &name : files.list()) {
            if (!isFont(name))
                continue;
            std::vector<uint8_t> bytes[3];
            if (Error e = files.read(name, bytes[0]))
                return e;
            for (int p = 0; p < 2; ++p)
                if (Error e = files.read(DdfFont::pageName(name, p), bytes[p + 1]))
                    return Error::fail("The font " + name + "'s page " + std::to_string(p) + " isn't found");
            FontGlyphs glyphs;
            if (Error e = readFont(bytes[0], bytes[1], bytes[2], {codePage(), fontCodePage(name), made}, glyphs))
                return Error::fail("The font " + name + " can't be read: " + e.message);
            fonts.push_back(translationFontLetters(*this, glyphs.letters, made));
        }
        // The space isn't in the fonts: the text window moves on by its own width.
        out.emplace(kTranslationFont, [fonts = std::move(fonts)](uint32_t c) {
            return c == ' ' || std::all_of(fonts.begin(), fonts.end(), [c](const auto &draws) { return draws(c); });
        });
        return Error::success();
    }

    // The text window hides what's between '[' and ']' (measured on the
    // title screen): Windows-1252's, -1251's and -1253's guillemets, which
    // every font has, show.
    std::array<std::string_view, 2> madeUpMarks() const override { return {"\u00ab", "\u00bb"}; }

    std::vector<TranslationOverflow> overlong(const Archive & /*files*/, const std::vector<TranslatableText> &text,
                                              const std::map<TranslationKey, std::string> &applied) const override {
        std::vector<TranslationOverflow> out;
        for (const TranslatableText &line : text)
            if (const auto it = applied.find(line.key); it != applied.end() && !fitsTable(it->second))
                out.push_back({line.key, "a line here can't be blank or start with '#', nor be \"==...==\", and "
                                         "the game hides what follows a '[': shown in English"});
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

// The release's archive of that name, as it spells it.
std::optional<stdfs::path> releaseArchive(const stdfs::path &install, std::string_view key) {
    return fs::findFile(install, key);
}

Error readMember(const stdfs::path &install, const std::vector<ContentFolderLayer> &layers, std::string_view archive,
                 const PacArchive &released, const std::string &member, std::vector<uint8_t> &out) {
    // The game opens a member loose in its folder before any archive.
    if (const auto loose = fs::findFile(install, member))
        return readFile(*loose, out) ? Error::success() : Error::fail("Can't read " + loose->string());
    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        if (layer->hidden.contains(member))
            continue;
        if (const auto file = fs::findFile(layer->folder, member))
            return readFile(*file, out) ? Error::success() : Error::fail("Can't read " + file->string());
        if (const auto file = fs::findFile(layer->folder, std::string(archive) + "/" + member))
            return readFile(*file, out) ? Error::success() : Error::fail("Can't read " + file->string());
        if (layer->hidden.contains(std::string(archive)))
            continue;
        if (const auto whole = fs::findFile(layer->folder, archive)) {
            PacArchive pac;
            if (Error e = pac.open(*whole))
                return e;
            if (pac.has(member))
                return pac.read(member, out);
        }
    }
    return released.read(member, out);
}

} // namespace

Error fontForText(const std::vector<uint8_t> &font, const std::vector<uint8_t> &page0,
                  const std::vector<uint8_t> &page1, const FontLettering &lettering, FontForText &out) {
    out = {};
    FontGlyphs g;
    if (Error e = readFont(font, page0, page1, lettering, g))
        return e;
    const TextLetters text = lettering.textLetters(g.letters);
    DdfFont f = g.font;
    const Cell cell = cellOf(f, 1);
    std::map<uint8_t, const BitmapGlyph *> added;
    std::vector<uint8_t> none;
    for (int c = 128; c <= 255; ++c) {
        const auto byte = uint8_t(c);
        const BitmapGlyph *glyph = text.glyph(byte);
        const auto own = g.own->find(byte);
        if (glyph && own != g.own->end() && *glyph == own->second)
            continue;
        if (!glyph && own == g.own->end())
            continue;
        if (glyph)
            added.emplace(byte, glyph);
        else
            none.push_back(byte);
    }
    if (added.empty() && none.empty()) {
        out.font = font;
        out.page = page1;
        return Error::success();
    }
    out.changed = true;
    // A glyph made sits as page 1's own do: their usual bearing, and their
    // usual gap to the next.
    std::vector<int> lefts;
    std::vector<int> gaps;
    for (int c = 128; c <= 255; ++c)
        if (const DdfFont::Glyph &own = f.glyphs[size_t(c - f.first)]; own.width() > 0) {
            lefts.push_back(own.left);
            gaps.push_back(own.advance - own.right);
        }
    const int left = median(lefts);
    const int gap = median(gaps);

    struct Item {
        std::vector<uint8_t> bytes;
        const BitmapGlyph *glyph = nullptr; // null: kept, copied from `from`
        DdfFont::Glyph from;
        int top = 0; // a made glyph's first row of ink in its cell
        int rows = 0;
        int width = 0;
    };
    std::vector<Item> items;
    std::map<std::tuple<int, int, int, int>, size_t> keptAt;
    for (int c = 128; c <= 255; ++c) {
        const auto byte = uint8_t(c);
        const DdfFont::Glyph &own = f.glyphs[size_t(c - f.first)];
        if (added.contains(byte) || own.width() <= 0 || own.height() <= 0 ||
            std::find(none.begin(), none.end(), byte) != none.end())
            continue;
        const auto key = std::tuple{own.x, own.y, own.width(), own.height()};
        if (const auto it = keptAt.find(key); it != keptAt.end()) {
            items[it->second].bytes.push_back(byte);
            continue;
        }
        keptAt.emplace(key, items.size());
        items.push_back({{byte}, nullptr, own, 0, own.height(), own.width()});
    }
    std::map<const BitmapGlyph *, size_t> madeAs;
    for (const auto &[byte, glyph] : added) {
        if (const auto it = madeAs.find(glyph); it != madeAs.end()) {
            items[it->second].bytes.push_back(byte);
            continue;
        }
        int top = glyph->height;
        int bottom = -1;
        for (int y = 0; y < glyph->height; ++y)
            for (int x = 0; x < glyph->width; ++x)
                if (glyph->pixels[size_t(y) * size_t(glyph->width) + size_t(x)] != 0) {
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
        // A glyph with no ink, a space's like, is no letter to place.
        if (bottom < 0) {
            none.push_back(byte);
            continue;
        }
        madeAs.emplace(glyph, items.size());
        items.push_back({{byte}, glyph, {}, top, bottom - top + 1, glyph->width});
    }
    std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.rows > b.rows; });

    // Shelves a row apart, glyphs a column apart, for the page's filtering
    // not to take in a neighbour's.
    std::vector<uint8_t> alpha(g.pages[1].alpha.size(), 0);
    const int width = g.pages[1].width;
    const int height = g.pages[1].height;
    int x = 0;
    int shelf = 0;
    int shelfRows = 0;
    for (const Item &item : items) {
        if (x + item.width > width) {
            shelf += shelfRows + 1;
            x = 0;
            shelfRows = 0;
        }
        if (item.width > width || shelf + item.rows > height) {
            out.unplaced += int(item.bytes.size());
            for (const uint8_t byte : item.bytes)
                f.glyphs[size_t(byte - f.first)] = {0, 0, 0, 0, 0, 0, 0, 1};
            continue;
        }
        shelfRows = std::max(shelfRows, item.rows);
        for (int k = 0; k < item.rows; ++k)
            for (int i = 0; i < item.width; ++i)
                alpha[size_t(shelf + k) * size_t(width) + size_t(x + i)] =
                    item.glyph ? item.glyph->pixels[size_t(item.top + k) * size_t(item.width) + size_t(i)]
                               : g.pages[1].alpha[size_t(item.from.y + k) * size_t(width) + size_t(item.from.x + i)];
        for (const uint8_t byte : item.bytes) {
            DdfFont::Glyph &to = f.glyphs[size_t(byte - f.first)];
            if (item.glyph)
                to = {x,
                      shelf,
                      cell.ascent - item.top,
                      item.top + item.rows - cell.ascent,
                      left,
                      left + item.width,
                      left + item.width + gap,
                      1};
            else
                to.x = x, to.y = shelf;
        }
        x += item.width + 1;
    }
    // Drawn as nothing: no glyph of page 1's to take.
    for (const uint8_t byte : none)
        f.glyphs[size_t(byte - f.first)] = {0, 0, 0, 0, 0, 0, 0, 1};
    out.font = writeFont(f);
    out.page = writePage(g.pages[1], alpha);
    return Error::success();
}

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    return std::make_shared<Adapter>();
}

std::unique_ptr<Archive> textFiles(const stdfs::path &install, const std::vector<ContentFolderLayer> &layers) {
    std::map<std::string, std::vector<uint8_t>> files;
    for (const std::string_view archive : {kTextArchive, kFontArchive}) {
        const auto path = releaseArchive(install, archive);
        PacArchive released;
        if (!path || released.open(*path))
            continue;
        std::vector<std::string> members;
        for (const PacArchive::Entry &entry : released.entries()) {
            const std::string name = normalizeArchiveName(entry.name);
            if (archive == kTextArchive ? isTable(name) : isFont(name)) {
                members.push_back(name);
                if (isFont(name))
                    for (int p = 0; p < 2; ++p)
                        members.push_back(normalizeArchiveName(DdfFont::pageName(name, p)));
            }
        }
        for (const std::string &member : members) {
            std::vector<uint8_t> bytes;
            if (!readMember(install, layers, archive, released, member, bytes))
                files.emplace(member, std::move(bytes));
        }
    }
    return std::make_unique<HeldFiles>(std::move(files));
}

Error translateFiles(const stdfs::path &install, const ContentSession *session, const stdfs::path &packFolder,
                     const stdfs::path &folder, std::vector<ContentFolderLayer> &layers,
                     std::vector<std::string> *log) {
    std::unique_ptr<Archive> translated = textFiles(install, layers);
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
    if (translated.get() == untranslated)
        return Error::success();
    const std::unique_ptr<Archive> game = textFiles(install, layers);
    std::map<std::string, std::vector<uint8_t>> changed;
    for (const std::string &name : game->list()) {
        std::vector<uint8_t> bytes;
        std::vector<uint8_t> original;
        if (!translated->read(name, bytes) && (game->read(name, original) || original != bytes))
            changed[name] = std::move(bytes);
    }
    std::shared_ptr<ttf::Font> made;
    if (lettering.adapter)
        if (Error e = lettersFont(*lettering.adapter, made))
            return e;
    int fonts = 0;
    for (const std::string &name : game->list()) {
        if (!isFont(name))
            continue;
        std::vector<uint8_t> bytes[3];
        const std::string pages[2] = {normalizeArchiveName(DdfFont::pageName(name, 0)),
                                      normalizeArchiveName(DdfFont::pageName(name, 1))};
        if (translated->read(name, bytes[0]) || translated->read(pages[0], bytes[1]) ||
            translated->read(pages[1], bytes[2]))
            continue;
        FontForText font;
        if (Error e = fontForText(bytes[0], bytes[1], bytes[2], fontLettering(lettering, made, name), font)) {
            if (log)
                log->push_back("The font " + name + " is drawn as it is: " + e.message);
            continue;
        }
        if (!font.changed)
            continue;
        changed[name] = std::move(font.font);
        changed[pages[1]] = std::move(font.page);
        ++fonts;
        if (font.unplaced && log)
            log->push_back("The font " + name + " has no room for " + std::to_string(font.unplaced) +
                           " of the pack's letters: drawn as nothing");
    }
    if (fonts && log)
        log->push_back(std::to_string(fonts) + " of the game's fonts written with the pack's letters");
    if (changed.empty())
        return Error::success();
    // A member loose in the game's folder is read before any archive's.
    for (const auto &[name, bytes] : changed)
        if (fs::findFile(install, name) && log)
            log->push_back(name + " is the game folder's own, loose, which the game reads first: shown as it is");

    const stdfs::path files = folder / "files";
    std::error_code ec;
    stdfs::remove_all(files, ec);
    for (const auto &[name, bytes] : changed) {
        const std::string_view archive = isTable(name) ? kTextArchive : kFontArchive;
        const auto spelled = releaseArchive(install, archive);
        const stdfs::path to = files / (spelled ? spelled->filename() : stdfs::path(archive)) / name;
        stdfs::create_directories(to.parent_path(), ec);
        std::ofstream file(to, std::ios::binary);
        file.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!file)
            return Error::fail("Can't write " + to.string());
    }
    std::vector<ContentFolderLayer> over = layers;
    over.push_back({files, {}});
    std::vector<ContentFolderLayer> generated;
    if (Error e = generatedLayers(install, over, folder / "archives", generated))
        return e;
    layers.insert(layers.end(), generated.begin(), generated.end());
    return Error::success();
}

} // namespace reluva::netimmerse::alphateam
