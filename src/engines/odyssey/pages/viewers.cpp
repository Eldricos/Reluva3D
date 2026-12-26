// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's flat pages (viewers.h): the containers, textures,
// fonts, text, sounds and films.

#include "engines/odyssey/pages/viewers.h"

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/sound.h"
#include "engines/odyssey/formats/text.h"
#include "engines/odyssey/formats/tpc.h"
#include "engines/odyssey/formats/two_da.h"

#include "audio/decode.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/text.h"
#include "graphics/font.h"
#include "image/image.h"
#include "video/bink.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>

namespace reluva::odyssey {

namespace {

const uint16_t kWAVType = resourceTypeOf("wav");
const uint16_t kTPCType = resourceTypeOf("tpc");
const uint16_t kTGAType = resourceTypeOf("tga");
const uint16_t kDLGType = resourceTypeOf("dlg");
const uint16_t kTwoDAType = resourceTypeOf("2da");

const Color kGrey{170, 170, 170};
const Color kGreen{120, 220, 120};
const Color kRed{240, 110, 110};
const Color kYellow{240, 220, 120};

int lines(int top) {
    return (kScreenH - top - font::kLineHeight * 2) / font::kLineHeight;
}

// A list's step by key: Left/Right one, PageUp/PageDown `jump`, Home/End
// the ends; -1 for a key that isn't one.
int stepped(uint32_t key, int index, int count, int jump) {
    switch (key) {
    case key::kLeft:
        return (index + count - 1) % count;
    case key::kRight:
        return (index + 1) % count;
    case key::kPageUp:
        return std::max(0, index - jump);
    case key::kPageDown:
        return std::min(count - 1, index + jump);
    case key::kHome:
        return 0;
    case key::kEnd:
        return count - 1;
    default:
        return -1;
    }
}

bool readWhole(const std::filesystem::path &p, std::vector<uint8_t> &out) {
    std::ifstream in(p, std::ios::binary);
    if (!in)
        return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

// A folder's files with an extension, all the way down, in the order
// Windows lists them.
std::vector<std::filesystem::path> filesUnder(const std::filesystem::path &root, const char *folder,
                                              const char *extension) {
    std::vector<std::filesystem::path> out;
    const auto dir = fs::findDirectory(root, folder);
    if (!dir)
        return out;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(*dir, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file() && fs::toLower(it->path().extension().string()) == extension)
            out.push_back(it->path());
    std::stable_sort(out.begin(), out.end(), [](const auto &a, const auto &b) {
        return fs::windowsNameLess(a.generic_string(), b.generic_string());
    });
    return out;
}

// A picture drawn on a surface at (x, y), `scale` times its size (a
// fraction below 1), over a chequer where it's see-through.
void blit(Surface &s, const image::Image &img, int x, int y, float scale) {
    const int w = int(float(img.w) * scale);
    const int h = int(float(img.h) * scale);
    for (int dy = 0; dy < h; ++dy) {
        const int sy = y + dy;
        if (sy < 0 || sy >= s.h)
            continue;
        const int iy = std::min(img.h - 1, int(float(dy) / scale));
        uint8_t *row = s.row(sy);
        for (int dx = 0; dx < w; ++dx) {
            const int sx = x + dx;
            if (sx < 0 || sx >= s.w)
                continue;
            const uint8_t *p = img.pixel(std::min(img.w - 1, int(float(dx) / scale)), iy);
            const int back = ((dx / 8 + dy / 8) & 1) ? 90 : 60;
            uint8_t *o = row + sx * 4;
            for (int k = 0; k < 3; ++k)
                o[k] = uint8_t((p[k] * p[3] + back * (255 - p[3])) / 255);
            o[3] = 255;
        }
    }
}

// The scale that fits a picture in w x h: smaller to fit, else larger by
// a whole number up to 4.
float fitScale(int imgW, int imgH, int w, int h) {
    if (imgW <= 0 || imgH <= 0)
        return 1;
    const float fit = std::min(float(w) / float(imgW), float(h) / float(imgH));
    return fit < 1 ? fit : std::min(4.0f, std::floor(fit));
}

std::vector<std::string> splitLines(const std::string &text) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at <= text.size()) {
        const size_t end = text.find('\n', at);
        std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        out.push_back(text::windows1252ToUtf8(line));
        if (end == std::string::npos)
            break;
        at = end + 1;
    }
    while (!out.empty() && out.back().empty())
        out.pop_back();
    return out;
}

// What the search holds, container by container, in the order it asks.
class ContainersPage : public Page {
public:
    explicit ContainersPage(ViewerContext &ctx) : Page(ctx) {}
    bool empty() const override { return false; }
    void activate() override {
        use2D();
        setTitle("Containers (Tab: next page, Esc: back)");
    }
    void handleEvent(const Event &ev) override {
        if (ev.type != EventType::kKeyDown)
            return;
        const int n = int(_ctx.resources.containers().size() + _ctx.resources.problems().size());
        if (ev.key == key::kDown || ev.key == key::kPageDown)
            _scroll = std::min(std::max(0, n - 1), _scroll + (ev.key == key::kDown ? 1 : lines(80)));
        else if (ev.key == key::kUp || ev.key == key::kPageUp)
            _scroll = std::max(0, _scroll - (ev.key == key::kUp ? 1 : lines(80)));
    }
    void update(uint64_t) override {
        clear(0, 0, 0);
        int y = 16;
        text(16, y, _ctx.title, {255, 255, 255}, 2);
        y += font::kLineHeight * 2 + 6;
        text(16, y, "Not playable yet. Tab: textures, fonts, models, walkmeshes, areas, text, sounds, films.", kGrey);
        y += font::kLineHeight * 2;
        int row = 0;
        for (const kotor::Container *c : _ctx.resources.containers()) {
            if (row++ < _scroll)
                continue;
            if (y > kScreenH - font::kLineHeight * 3)
                break;
            text(16, y, kotor::containerKindName(c->kind()), kGreen);
            text(64, y, c->name());
            text(400, y, std::to_string(c->resources().size()) + " resources", kGrey);
            y += font::kLineHeight;
        }
        for (const std::string &p : _ctx.resources.problems()) {
            if (row++ < _scroll || y > kScreenH - font::kLineHeight * 3)
                continue;
            text(16, y, p, kRed);
            y += font::kLineHeight;
        }
        text(16, kScreenH - font::kLineHeight - 6,
             "In the order the game asks them. Up/Down: scroll   Tab: next page   Esc: back", kGrey);
        _ctx.sys.updateScreen(_ctx.screen);
    }

private:
    int _scroll = 0;
};

// Every TPC and TGA the search finds.
class TexturePage : public Page {
public:
    explicit TexturePage(ViewerContext &ctx) : Page(ctx), _entries(resourcesOf(ctx.resources, {kTPCType, kTGAType})) {}
    bool empty() const override { return _entries.empty(); }
    void activate() override {
        use2D();
        show(_index);
    }
    void handleEvent(const Event &ev) override {
        if (ev.type != EventType::kKeyDown)
            return;
        const int next = stepped(ev.key, _index, int(_entries.size()), 100);
        if (next >= 0) {
            _layer = 0;
            _level = 0;
            show(next);
        } else if (ev.key == 'l' && _tpc.layers().size() > 1) {
            _layer = (_layer + 1) % _tpc.layers().size();
            show(_index);
        } else if (ev.key == 'm' && !_tpc.layers().empty() && _tpc.layers()[0].size() > 1) {
            _level = (_level + 1) % _tpc.layers()[0].size();
            show(_index);
        } else if (ev.key == 'x') {
            _showText = !_showText;
        }
    }
    bool select(std::string_view name) override {
        const int i = indexOf(_entries, name);
        if (i >= 0) {
            _layer = 0;
            _level = 0;
            show(i);
        }
        return i >= 0;
    }
    void update(uint64_t) override {
        clear(24, 24, 30);
        const ResourceName &e = _entries[size_t(_index)];
        text(8, 6,
             resourceName(e.resref, e.type) + "  (" + std::to_string(_index + 1) + "/" +
                 std::to_string(_entries.size()) + ")",
             {255, 255, 255});
        text(8, 6 + font::kLineHeight, _info, _error.empty() ? kGrey : kRed);
        const int top = 6 + font::kLineHeight * 3;
        const int areaW = _showText && !_txi.empty() ? kScreenW / 2 - 16 : kScreenW - 16;
        const float scale = fitScale(_image.w, _image.h, areaW, kScreenH - top - font::kLineHeight * 2);
        if (_image.w > 0)
            blit(_ctx.screen, _image, 8, top, scale);
        if (_showText) {
            int y = top;
            for (const std::string &l : _txi) {
                if (y > kScreenH - font::kLineHeight * 3)
                    break;
                text(kScreenW / 2, y, l.substr(0, 52), kYellow);
                y += font::kLineHeight;
            }
        }
        text(8, kScreenH - font::kLineHeight - 4,
             "Left/Right, PgUp/PgDn, Home/End: texture   L: layer   M: level   X: TXI   Tab: next page", kGrey);
        _ctx.sys.updateScreen(_ctx.screen);
    }

private:
    void show(int index) {
        _index = index;
        const ResourceName &e = _entries[size_t(index)];
        setTitle("Textures: " + resourceName(e.resref, e.type));
        _image = {};
        _error.clear();
        _txi.clear();
        _tpc = TPC();
        std::vector<uint8_t> bytes;
        if (Error err = _ctx.resources.read(e.resref, e.type, bytes)) {
            _error = err.message;
        } else if (e.type == kTGAType) {
            if (Error err = image::decode(bytes, _image))
                _error = err.message;
            else
                _info = "TGA, " + std::to_string(_image.w) + " x " + std::to_string(_image.h);
        } else if (Error err = _tpc.load(std::move(bytes))) {
            _error = err.message;
        } else if (Error err2 = _tpc.decode(_layer, _level, _image)) {
            _error = err2.message;
        } else {
            const size_t layers = _tpc.layers().size();
            const size_t levels = _tpc.layers()[0].size();
            _info = std::string(TPC::name(_tpc.format())) + ", " + std::to_string(_tpc.width()) + " x " +
                    std::to_string(_tpc.height()) + (_tpc.cube() ? ", a cube map" : "") + "; layer " +
                    std::to_string(_layer + 1) + "/" + std::to_string(layers) + ", level " +
                    std::to_string(_level + 1) + "/" + std::to_string(levels) + " (" + std::to_string(_image.w) +
                    " x " + std::to_string(_image.h) + ")" + (_tpc.text().empty() ? "" : "; a TXI");
            _txi = splitLines(_tpc.text());
        }
        if (!_error.empty())
            _info = _error;
    }

    std::vector<ResourceName> _entries;
    int _index = 0;
    size_t _layer = 0;
    size_t _level = 0;
    bool _showText = true;
    TPC _tpc;
    image::Image _image;
    std::vector<std::string> _txi;
    std::string _info;
    std::string _error;
};

// The fonts' textures, drawn from their glyph tables. The 18 fonts are
// `dialogfont` and `fnt_` textures (txi.md); a character is taken as its
// code's glyph (guessed).
class FontPage : public Page {
public:
    explicit FontPage(ViewerContext &ctx) : Page(ctx) {
        for (const ResourceName &r : resourcesOf(ctx.resources, {kTPCType})) {
            const std::string lower = fs::toLower(r.resref);
            if (lower.rfind("dialogfont", 0) == 0 || lower.rfind("fnt_", 0) == 0)
                _entries.push_back(r);
        }
    }
    bool empty() const override { return _entries.empty(); }
    void activate() override {
        use2D();
        show(_index);
    }
    void handleEvent(const Event &ev) override {
        if (ev.type != EventType::kKeyDown)
            return;
        const int next = stepped(ev.key, _index, int(_entries.size()), 5);
        if (next >= 0)
            show(next);
        else if (ev.key == 'p')
            _showPage = !_showPage;
    }
    bool select(std::string_view name) override {
        const int i = indexOf(_entries, name);
        if (i >= 0)
            show(i);
        return i >= 0;
    }
    void update(uint64_t) override {
        clear(20, 22, 30);
        const ResourceName &e = _entries[size_t(_index)];
        text(8, 6,
             resourceName(e.resref, e.type) + "  (" + std::to_string(_index + 1) + "/" +
                 std::to_string(_entries.size()) + ")",
             {255, 255, 255});
        text(8, 6 + font::kLineHeight, _error.empty() ? _info : _error, _error.empty() ? kGrey : kRed);
        const int top = 8 + font::kLineHeight * 3;
        if (_showPage && _image.w > 0) {
            const float scale = fitScale(_image.w, _image.h, kScreenW - 16, kScreenH - top - font::kLineHeight * 2);
            blit(_ctx.screen, _image, 8, top, scale);
            for (const TXI::Glyph &g : _glyphs)
                outline(8 + int(g.left * float(_image.w) * scale), top + int((1 - g.top) * float(_image.h) * scale),
                        8 + int(g.right * float(_image.w) * scale),
                        top + int((1 - g.bottom) * float(_image.h) * scale));
        } else if (_image.w > 0) {
            int y = top;
            for (const char *line :
                 {"The quick brown fox jumps over the lazy dog.", "THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG.",
                  "0123456789 !\"#$%&'()*+,-./:;<=>?@", "[\\]^_`{|}~",
                  "\xc0\xc9\xce\xd5\xdc \xe0\xe9\xee\xf5\xfc \xdf\xe7\xf1"}) {
                y += sample(8, y, line) + 6;
                if (y > kScreenH - 40)
                    break;
            }
        }
        text(8, kScreenH - font::kLineHeight - 4,
             "Left/Right: font   P: the texture with its glyphs' boxes   Tab: next page", kGrey);
        _ctx.sys.updateScreen(_ctx.screen);
    }

private:
    void show(int index) {
        _index = index;
        const ResourceName &e = _entries[size_t(index)];
        setTitle("Fonts: " + e.resref);
        _image = {};
        _glyphs.clear();
        _error.clear();
        std::vector<uint8_t> bytes;
        TPC tpc;
        if (Error err = _ctx.resources.read(e.resref, e.type, bytes))
            _error = err.message;
        else if (Error err2 = tpc.load(std::move(bytes)))
            _error = err2.message;
        else if (Error err3 = tpc.decode(0, 0, _image))
            _error = err3.message;
        else
            _glyphs = tpc.txi().glyphs();
        if (_error.empty() && _glyphs.empty())
            _error = "its TXI has no glyph table";
        _info = std::to_string(_glyphs.size()) + " characters, " + std::to_string(_image.w) + " x " +
                std::to_string(_image.h) + ", fontheight " + std::to_string(tpc.txi().number("fontheight"));
    }

    // A line in the font, its glyphs' pixels as they are: returns its height.
    int sample(int x, int y, std::string_view line) {
        int height = 0;
        for (const char c : line) {
            const size_t code = uint8_t(c);
            if (code >= _glyphs.size())
                continue;
            const TXI::Glyph &g = _glyphs[code];
            const int x0 = int(g.left * float(_image.w));
            const int y0 = int((1 - g.top) * float(_image.h));
            const int x1 = int(g.right * float(_image.w));
            const int y1 = int((1 - g.bottom) * float(_image.h));
            for (int gy = y0; gy < y1; ++gy) {
                const int sy = y + gy - y0;
                if (sy < 0 || sy >= kScreenH || gy < 0 || gy >= _image.h)
                    continue;
                for (int gx = x0; gx < x1; ++gx) {
                    const int sx = x + gx - x0;
                    if (sx < 0 || sx >= kScreenW || gx < 0 || gx >= _image.w)
                        continue;
                    const uint8_t *p = _image.pixel(gx, gy);
                    uint8_t *o = _ctx.screen.row(sy) + sx * 4;
                    for (int k = 0; k < 3; ++k)
                        o[k] = uint8_t((p[k] * p[3] + o[k] * (255 - p[3])) / 255);
                }
            }
            x += x1 - x0;
            height = std::max(height, y1 - y0);
        }
        return height;
    }

    void outline(int x0, int y0, int x1, int y1) {
        const auto dot = [&](int x, int y) {
            if (x >= 0 && x < kScreenW && y >= 0 && y < kScreenH) {
                uint8_t *o = _ctx.screen.row(y) + x * 4;
                o[0] = 255;
                o[1] = 80;
                o[2] = 200;
            }
        };
        for (int x = x0; x <= x1; ++x) {
            dot(x, y0);
            dot(x, y1);
        }
        for (int y = y0; y <= y1; ++y) {
            dot(x0, y);
            dot(x1, y);
        }
    }

    std::vector<ResourceName> _entries;
    int _index = 0;
    bool _showPage = false;
    image::Image _image;
    std::vector<TXI::Glyph> _glyphs;
    std::string _info;
    std::string _error;
};

// GFF files, tables, the talk table, dialogues and the text formats.
class TextPage : public Page {
public:
    explicit TextPage(ViewerContext &ctx) : Page(ctx) {
        const auto kind = [&](const char *label, std::initializer_list<const char *> extensions) {
            std::vector<uint16_t> types;
            for (const char *e : extensions)
                if (resourceTypeOf(e) != kResourceTypeNone)
                    types.push_back(resourceTypeOf(e));
            Kind k{label, {}};
            for (const uint16_t t : types)
                for (const ResourceName &r : resourcesOf(ctx.resources, {t}))
                    k.files.push_back(r);
            if (!k.files.empty())
                _kinds.push_back(std::move(k));
        };
        kind("Dialogues", {"dlg"});
        kind("Areas and modules", {"are", "git", "ifo"});
        kind("Templates", {"utc", "utd", "ute", "uti", "utm", "utp", "uts", "utt", "utw"});
        kind("Other GFF", {"jrl", "fac", "gui", "pth", "itp", "bic", "ptm", "ptt"});
        kind("Tables", {"2da"});
        kind("TXI", {"txi"});
        kind("Layouts", {"lyt"});
        kind("Visibility", {"vis"});
        if (ctx.talk)
            _kinds.push_back({"Talk table", {{"dialog", resourceTypeOf("tlk")}}});
    }
    bool empty() const override { return _kinds.empty(); }
    void activate() override {
        use2D();
        show();
    }
    void handleEvent(const Event &ev) override {
        if (ev.type != EventType::kKeyDown)
            return;
        const int page = lines(30);
        const int n = int(_lines.size());
        switch (ev.key) {
        case key::kLeft:
        case key::kRight: {
            const int count = int(_kinds[_kind].files.size());
            _file = ev.key == key::kLeft ? (_file + count - 1) % count : (_file + 1) % count;
            show();
            return;
        }
        case 'f':
            _kind = (_kind + 1) % _kinds.size();
            _file = 0;
            show();
            return;
        case 'd':
            _dialogueTree = !_dialogueTree;
            show();
            return;
        case ',':
            _across = std::max(0, _across - 20);
            return;
        case '.':
            _across += 20;
            return;
        case key::kUp:
            _scroll = std::max(0, _scroll - 1);
            return;
        case key::kDown:
            _scroll = std::min(std::max(0, n - page), _scroll + 1);
            return;
        case key::kPageUp:
            _scroll = std::max(0, _scroll - page);
            return;
        case key::kPageDown:
            _scroll = std::min(std::max(0, n - page), _scroll + page);
            return;
        case key::kHome:
            _scroll = 0;
            return;
        case key::kEnd:
            _scroll = std::max(0, n - page);
            return;
        default:
            return;
        }
    }
    bool select(std::string_view name) override {
        for (size_t k = 0; k < _kinds.size(); ++k) {
            const int i = indexOf(_kinds[k].files, name);
            if (i >= 0) {
                _kind = k;
                _file = i;
                show();
                return true;
            }
        }
        return false;
    }
    void update(uint64_t) override {
        clear(12, 14, 20);
        const Kind &k = _kinds[_kind];
        const ResourceName &f = k.files[size_t(_file)];
        text(8, 4,
             k.label + ": " + resourceName(f.resref, f.type) + "  (" + std::to_string(_file + 1) + "/" +
                 std::to_string(k.files.size()) + ")   lines " + std::to_string(_scroll + 1) + "-" +
                 std::to_string(std::min<size_t>(_lines.size(), size_t(_scroll + lines(30)))) + " of " +
                 std::to_string(_lines.size()),
             {255, 255, 255});
        int y = 4 + font::kLineHeight * 2;
        const size_t width = size_t((kScreenW - 16) / font::kAdvance);
        for (size_t i = size_t(_scroll); i < _lines.size() && y < kScreenH - font::kLineHeight * 2; ++i) {
            const std::string &l = _lines[i];
            const size_t skip = text::utf8PrefixBytes(l, size_t(_across));
            const std::string shown = skip < l.size() ? l.substr(skip) : std::string();
            text(8, y, shown.substr(0, text::utf8PrefixBytes(shown, width)));
            y += font::kLineHeight;
        }
        text(8, kScreenH - font::kLineHeight - 4,
             "Left/Right: file   F: kind   Up/Down/PgUp/PgDn/Home/End: scroll   ,/.: across   D: dialogue/GFF", kGrey);
        _ctx.sys.updateScreen(_ctx.screen);
    }

private:
    struct Kind {
        std::string label;
        std::vector<ResourceName> files;
    };

    void show() {
        _scroll = 0;
        _across = 0;
        _lines.clear();
        const ResourceName &f = _kinds[_kind].files[size_t(_file)];
        setTitle("Text: " + resourceName(f.resref, f.type));
        if (_kinds[_kind].label == "Talk table") {
            for (uint32_t i = 0; i < _ctx.talk->size(); ++i)
                _lines.push_back(text::windows1252ToUtf8(talkEntryText(std::to_string(i), _ctx.talk->entry(i))));
            for (std::string &l : _lines)
                std::replace(l.begin(), l.end(), '\t', ' ');
            return;
        }
        std::vector<uint8_t> bytes;
        if (Error err = _ctx.resources.read(f.resref, f.type, bytes)) {
            _lines.push_back(err.message);
            return;
        }
        if (f.type == kTwoDAType) {
            TwoDA table;
            if (Error err = table.parse(bytes))
                _lines.push_back(err.message);
            else
                _lines = columns(twoDAText(table));
            return;
        }
        if (isGFF(bytes.data(), bytes.size())) {
            GFF gff;
            if (Error err = gff.read(bytes)) {
                _lines.push_back(err.message);
                return;
            }
            if (f.type == kDLGType && _dialogueTree)
                _lines = dialogue(gff.root());
            else
                _lines = splitLines(gffText(gff));
            return;
        }
        _lines = splitLines(std::string(bytes.begin(), bytes.end()));
    }

    // A table's tab-separated text in padded columns.
    static std::vector<std::string> columns(const std::string &tsv) {
        std::vector<std::vector<std::string>> rows;
        std::vector<size_t> widths;
        for (const std::string &line : splitLines(tsv)) {
            rows.push_back(text::split(line, '\t'));
            for (size_t c = 0; c < rows.back().size(); ++c) {
                if (widths.size() <= c)
                    widths.push_back(0);
                widths[c] = std::max(widths[c], font::length(rows.back()[c]));
            }
        }
        std::vector<std::string> out;
        for (const auto &row : rows) {
            std::string l;
            for (size_t c = 0; c < row.size(); ++c)
                l += row[c] + std::string(widths[c] - font::length(row[c]) + 2, ' ');
            out.push_back(l);
        }
        return out;
    }

    // A dialogue as its tree: from each starting line, the lines and the
    // player's replies in turn, each indented under the one before. A line
    // met again is named, not followed.
    std::vector<std::string> dialogue(const GFFStruct &root) const {
        std::vector<std::string> out;
        const std::vector<GFFStruct> &entries = root.getList("EntryList");
        const std::vector<GFFStruct> &replies = root.getList("ReplyList");
        std::set<std::pair<bool, int64_t>> shown;
        const auto said = [&](const GFFStruct &s) {
            const GFFLocString text = s.getLocString("Text");
            std::string t;
            if (!text.substrings.empty())
                t = text.substrings[0].text;
            else if (text.strRef != kGFFNoStrRef)
                t = talkText(text.strRef);
            return text::windows1252ToUtf8(t);
        };
        const auto walk = [&](auto &&self, bool reply, int64_t index, int depth, bool link) -> void {
            const std::vector<GFFStruct> &list = reply ? replies : entries;
            const std::string indent(size_t(std::min(depth, 30)) * 2, ' ');
            const std::string label = (reply ? "reply " : "entry ") + std::to_string(index);
            if (index < 0 || size_t(index) >= list.size()) {
                out.push_back(indent + label + ": not in the file");
                return;
            }
            if (link || !shown.insert({reply, index}).second) {
                out.push_back(indent + "(" + label + " again)");
                return;
            }
            const GFFStruct &s = list[size_t(index)];
            const std::string speaker = reply ? "Player" : s.getString("Speaker");
            std::string t = said(s);
            std::replace(t.begin(), t.end(), '\n', ' ');
            std::replace(t.begin(), t.end(), '\r', ' ');
            out.push_back(indent + label + " [" + (speaker.empty() ? "owner" : speaker) + "] " +
                          (t.empty() ? "(nothing said)" : t));
            for (const GFFStruct &next : s.getList(reply ? "EntriesList" : "RepliesList"))
                self(self, !reply, next.getInt("Index", -1), depth + 1, next.getBool("IsChild"));
        };
        for (const GFFStruct &start : root.getList("StartingList")) {
            const std::string condition = start.getString("Active");
            out.push_back("start" + (condition.empty() ? std::string() : " if " + condition));
            walk(walk, false, start.getInt("Index", -1), 1, false);
        }
        if (out.empty())
            out.push_back("No starting lines.");
        return out;
    }

    std::vector<Kind> _kinds;
    size_t _kind = 0;
    int _file = 0;
    int _scroll = 0;
    int _across = 0;
    bool _dialogueTree = true;
    std::vector<std::string> _lines;
};

// Every sound: the archives', then the stream folders'.
class SoundPage : public Page {
public:
    explicit SoundPage(ViewerContext &ctx) : Page(ctx) {
        Folder archives{"archives", {}};
        for (const ResourceName &r : resourcesOf(ctx.resources, {kWAVType}))
            archives.entries.push_back({r.resref, {}});
        if (!archives.entries.empty())
            _folders.push_back(std::move(archives));
        for (const char *folder : {"streamwaves", "streammusic", "streamsounds"}) {
            Folder f{folder, {}};
            for (const auto &p : filesUnder(ctx.folder, folder, ".wav"))
                f.entries.push_back({p.lexically_relative(ctx.folder).generic_string(), p});
            if (!f.entries.empty())
                _folders.push_back(std::move(f));
        }
    }
    bool empty() const override { return _folders.empty(); }
    void activate() override {
        use2D();
        select(_index);
    }
    void deactivate() override { stop(); }
    void handleEvent(const Event &ev) override {
        if (ev.type != EventType::kKeyDown)
            return;
        const int n = int(_folders[_folder].entries.size());
        const int next = stepped(ev.key, _index, n, 100);
        if (next >= 0) {
            select(next);
        } else if (ev.key == 'f') {
            _folder = (_folder + 1) % _folders.size();
            select(0);
        } else if (ev.key == key::kSpace || ev.key == key::kReturn) {
            if (_ctx.mixer && _playing != audio::kNoSound && _ctx.mixer->isPlaying(_playing))
                stop();
            else
                play();
        }
    }
    bool select(std::string_view name) override {
        const std::string want = fs::toLower(std::string(name));
        for (size_t f = 0; f < _folders.size(); ++f)
            for (size_t i = 0; i < _folders[f].entries.size(); ++i) {
                const Entry &e = _folders[f].entries[i];
                if (fs::toLower(e.name) == want || fs::toLower(e.path.stem().string()) == want) {
                    _folder = f;
                    select(int(i));
                    return true;
                }
            }
        return false;
    }
    void update(uint64_t) override {
        clear(10, 16, 24);
        const Folder &f = _folders[_folder];
        text(8, 6, f.label + "  (" + std::to_string(_index + 1) + "/" + std::to_string(f.entries.size()) + ")",
             {255, 255, 255});
        int y = 6 + font::kLineHeight * 2;
        const int page = lines(y + font::kLineHeight * 3);
        const int first = std::max(0, _index - page / 2);
        for (int i = first; i < int(f.entries.size()) && i < first + page; ++i) {
            text(16, y, f.entries[size_t(i)].name, i == _index ? kYellow : Color{200, 200, 200});
            y += font::kLineHeight;
        }
        const bool on = _ctx.mixer && _playing != audio::kNoSound && _ctx.mixer->isPlaying(_playing);
        text(8, kScreenH - font::kLineHeight * 2 - 6, _info + (on ? "   playing" : ""), _error ? kRed : kGreen);
        text(8, kScreenH - font::kLineHeight - 4,
             std::string("Left/Right, PgUp/PgDn: sound   F: folder   Space/Enter: play or stop") +
                 (_ctx.mixer ? "" : "   (no audio device)"),
             kGrey);
        _ctx.sys.updateScreen(_ctx.screen);
    }

private:
    struct Entry {
        std::string name;
        std::filesystem::path path; // empty for an archive's
    };
    struct Folder {
        std::string label;
        std::vector<Entry> entries;
    };

    void select(int index) {
        stop();
        _index = index;
        const Entry &e = _folders[_folder].entries[size_t(index)];
        setTitle("Sounds: " + e.name);
        std::vector<uint8_t> bytes;
        _sound.reset();
        _error = false;
        Error err = e.path.empty()             ? _ctx.resources.read(e.name, kWAVType, bytes)
                    : readWhole(e.path, bytes) ? Error()
                                               : Error::fail("can't be read");
        auto s = std::make_shared<audio::Sound>();
        size_t start = 0;
        const SoundWrapping wrapping = soundWrapping(bytes, start);
        if (!err)
            err = decodeGameSound(bytes, *s);
        if (err) {
            _error = true;
            _info = err.message;
            return;
        }
        static const char *const kWrapping[] = {"a WAV", "MP3 after an empty WAV header", "a WAV after MP3 frames"};
        _info = std::string(kWrapping[size_t(wrapping)]) + ": " + audio::formatName(s->format) + ", " +
                std::to_string(s->rate) + " Hz, " + (s->channels == 2 ? "stereo" : "mono") + ", " +
                std::to_string(s->rate ? double(s->frames()) / s->rate : 0).substr(0, 5) + " s";
        _sound = std::move(s);
    }
    void play() {
        stop();
        if (_ctx.mixer && _sound)
            _playing = _ctx.mixer->play(_sound, audio::SoundType::kEffects);
    }
    void stop() {
        if (_ctx.mixer && _playing != audio::kNoSound)
            _ctx.mixer->stop(_playing);
        _playing = audio::kNoSound;
    }

    std::vector<Folder> _folders;
    size_t _folder = 0;
    int _index = 0;
    std::shared_ptr<const audio::Sound> _sound;
    audio::SoundHandle _playing = audio::kNoSound;
    std::string _info;
    bool _error = false;
};

// The films, played with their sound: frames shown as the sound's clock
// (or the system's, without one) reaches them.
class FilmPage : public Page {
public:
    explicit FilmPage(ViewerContext &ctx) : Page(ctx), _films(filesUnder(ctx.folder, "movies", ".bik")) {}
    bool empty() const override { return _films.empty(); }
    void activate() override {
        use2D();
        start(_index);
    }
    void deactivate() override { stopSound(); }
    void handleEvent(const Event &ev) override {
        if (ev.type != EventType::kKeyDown)
            return;
        const int next = stepped(ev.key, _index, int(_films.size()), 10);
        if (next >= 0) {
            start(next);
        } else if (ev.key == key::kReturn) {
            start(_index);
        } else if (ev.key == key::kSpace) {
            _paused = !_paused;
            const uint64_t now = _ctx.sys.getMillis();
            if (_paused)
                _heldAt = clock(now);
            _startMs = now - uint64_t(_heldAt * 1000);
            if (_ctx.mixer && _sound != audio::kNoSound)
                _ctx.mixer->setPaused(_sound, _paused);
        }
    }
    bool select(std::string_view name) override {
        const std::string want = fs::toLower(std::string(name));
        for (size_t i = 0; i < _films.size(); ++i)
            if (fs::toLower(_films[i].stem().string()) == want || fs::toLower(_films[i].filename().string()) == want) {
                start(int(i));
                return true;
            }
        return false;
    }
    void update(uint64_t nowMs) override {
        if (_open && !_paused && !_ended) {
            const double t = clock(nowMs);
            const double fps =
                _movie.rateDenominator() ? double(_movie.rateNumerator()) / _movie.rateDenominator() : 30;
            // Frames are decoded in turn up to the clock's, the picture
            // kept of the last.
            while (!_ended && double(_movie.frameNumber() + 1) <= t * fps) {
                bool more = true;
                if (Error err = _movie.nextFrame(more)) {
                    _error = err.message;
                    _ended = true;
                } else if (!more) {
                    _ended = true;
                } else {
                    _movie.toRgba(_frame.rgba);
                    _frame.w = _movie.width();
                    _frame.h = _movie.height();
                }
            }
        }
        clear(0, 0, 0);
        if (_frame.w > 0) {
            const float scale = fitScale(_frame.w, _frame.h, kScreenW, kScreenH - font::kLineHeight * 4);
            blit(_ctx.screen, _frame, (kScreenW - int(float(_frame.w) * scale)) / 2,
                 font::kLineHeight * 2 + (kScreenH - font::kLineHeight * 4 - int(float(_frame.h) * scale)) / 2, scale);
        }
        text(8, 4,
             _films[size_t(_index)].filename().string() + "  (" + std::to_string(_index + 1) + "/" +
                 std::to_string(_films.size()) + ")  " + _info +
                 (_paused  ? "  paused"
                  : _ended ? "  ended"
                           : ""),
             _error.empty() ? Color{230, 230, 230} : kRed);
        if (!_error.empty())
            text(8, 4 + font::kLineHeight, _error, kRed);
        text(8, kScreenH - font::kLineHeight - 4, "Left/Right: film   Space: pause   Enter: again   Tab: next page",
             kGrey);
        _ctx.sys.updateScreen(_ctx.screen);
    }

private:
    void start(int index) {
        stopSound();
        _index = index;
        _open = false;
        _ended = false;
        _paused = false;
        _heldAt = 0;
        _error.clear();
        _frame = {};
        setTitle("Films: " + _films[size_t(index)].filename().string());
        std::vector<uint8_t> bytes;
        _movie = bink::Movie();
        if (!readWhole(_films[size_t(index)], bytes)) {
            _error = "can't be read";
            return;
        }
        if (Error err = _movie.open(std::move(bytes))) {
            _error = err.message;
            return;
        }
        _open = true;
        _info = std::to_string(_movie.width()) + " x " + std::to_string(_movie.height()) + ", " +
                std::to_string(_movie.frameCount()) + " frames, Bink " + std::string(1, _movie.revision());
        if (_ctx.mixer && _movie.audioRate() > 0) {
            // The soundtrack decoded whole first; the frames then skip it.
            auto track = std::make_shared<audio::Sound>();
            if (!_movie.decodeAllAudio(track->samples)) {
                track->rate = _movie.audioRate();
                track->channels = _movie.audioChannels();
                _rate = track->rate;
                _sound = _ctx.mixer->play(std::move(track), audio::SoundType::kMusic);
            }
        }
        _startMs = _ctx.sys.getMillis();
    }
    double clock(uint64_t nowMs) const {
        if (_paused)
            return _heldAt;
        if (_ctx.mixer && _sound != audio::kNoSound && _ctx.mixer->isPlaying(_sound) && _rate > 0)
            return _ctx.mixer->position(_sound) / _rate;
        return double(nowMs - _startMs) / 1000.0;
    }
    void stopSound() {
        if (_ctx.mixer && _sound != audio::kNoSound)
            _ctx.mixer->stop(_sound);
        _sound = audio::kNoSound;
    }

    std::vector<std::filesystem::path> _films;
    int _index = 0;
    bink::Movie _movie;
    bool _open = false;
    bool _ended = false;
    bool _paused = false;
    double _heldAt = 0;
    uint64_t _startMs = 0;
    int _rate = 0;
    audio::SoundHandle _sound = audio::kNoSound;
    image::Image _frame;
    std::string _info;
    std::string _error;
};

} // namespace

std::vector<ResourceName> resourcesOf(const kotor::Resources &resources, std::initializer_list<uint16_t> types) {
    std::vector<ResourceName> out;
    std::set<std::string> seen;
    for (const kotor::Container *c : resources.containers())
        for (const kotor::Container::Resource &r : c->resources())
            if (std::find(types.begin(), types.end(), r.type) != types.end() &&
                seen.insert(resourceKey(r.resref, r.type)).second)
                out.push_back({r.resref, r.type});
    return out;
}

int indexOf(const std::vector<ResourceName> &list, std::string_view name) {
    const std::string want = fs::toLower(std::string(name));
    for (size_t i = 0; i < list.size(); ++i)
        if (fs::toLower(list[i].resref) == want || fs::toLower(resourceName(list[i].resref, list[i].type)) == want)
            return int(i);
    return -1;
}

void Page::setTitle(const std::string &what) {
    _ctx.sys.setWindowTitle("Reluva - " + _ctx.title + " - " + what);
}

void Page::use2D() {
    log::warnIfFailed(_ctx.sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32), "no flat picture");
}

void Page::clear(uint8_t r, uint8_t g, uint8_t b) {
    uint8_t *p = _ctx.screen.pixels.data();
    for (size_t i = 0; i + 3 < _ctx.screen.pixels.size(); i += 4) {
        p[i] = r;
        p[i + 1] = g;
        p[i + 2] = b;
        p[i + 3] = 255;
    }
}

void Page::text(int x, int y, const std::string &s, Color c, int scale) {
    font::drawText(_ctx.screen, x, y, s, c, scale);
}

std::string Page::talkText(uint32_t strref) const {
    if (!_ctx.talk || strref >= _ctx.talk->size())
        return {};
    return std::string(_ctx.talk->entry(strref).text);
}

std::vector<std::unique_ptr<Page>> makePages(ViewerContext &ctx) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(std::make_unique<ContainersPage>(ctx));
    pages.push_back(std::make_unique<TexturePage>(ctx));
    pages.push_back(std::make_unique<FontPage>(ctx));
    pages.push_back(makeModelPage(ctx));
    pages.push_back(makeWalkmeshPage(ctx));
    pages.push_back(makeAreaPage(ctx));
    pages.push_back(std::make_unique<TextPage>(ctx));
    pages.push_back(std::make_unique<SoundPage>(ctx));
    pages.push_back(std::make_unique<FilmPage>(ctx));
    return pages;
}

} // namespace reluva::odyssey
