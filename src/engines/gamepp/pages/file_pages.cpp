// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's pages but the ones in 3D, and what all of them share.

#include "engines/gamepp/pages/viewers.h"

#include "audio/wav.h"
#include "common/log.h"
#include "common/text.h"
#include "engines/gamepp/host/script_commands.h"
#include "graphics/font.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr Color kGrey{150, 150, 150};
constexpr Color kBlue{150, 200, 255};
constexpr Color kRed{255, 120, 120};
constexpr int kLine = font::kLineHeight + 2;
constexpr int kTop = 3 * kLine; // under the page's title
constexpr int kMargin = 8;
constexpr size_t kLinesShown = size_t((kScreenH - kTop - 2 * kLine) / kLine);
constexpr const char *kPictureFolder = "Subsystems/RE3D/Textures/";
constexpr const char *kSpeech = "Voice Lines.rpk/"; // before the speech's names, which are of the other archive

std::vector<std::string> join(std::vector<std::string> a, std::vector<std::string> b) {
    a.insert(a.end(), std::make_move_iterator(b.begin()), std::make_move_iterator(b.end()));
    return a;
}

std::vector<std::string> sounds(const GameFiles &files) {
    std::vector<std::string> out = files.withExtension(".wav");
    for (const RpkArchive::Entry &e : files.speech().entries())
        if (text::toLower(e.name).ends_with(".wav"))
            out.push_back(kSpeech + e.name);
    return out;
}

} // namespace

Page::Page(ViewerContext &ctx, std::string what, std::vector<std::string> names)
    : _ctx(ctx), _what(std::move(what)), _names(std::move(names)) {
}

void Page::activate() {
    _ctx.sys.setWindowTitle("Reluva - " + _ctx.title + " - " + _what);
    if (!_opened)
        select(0);
}

void Page::select(size_t index) {
    _index = std::min(index, _names.size() - 1);
    _scroll = 0;
    _opened = true;
    _error = open(selected()).message;
}

Error Page::read(const std::string &name, std::vector<uint8_t> &data) const {
    return _ctx.files.main().read(name, data);
}

void Page::text(int x, int y, const std::string &s, Color c, int scale) {
    font::drawText(_ctx.screen, x, y, s, c, scale);
}

void Page::find(const Event &ev) {
    if (ev.key == key::kEscape || ev.key == key::kReturn) {
        _typing = false;
        return;
    }
    if (ev.key == key::kBackspace) {
        if (!_typed.empty())
            _typed.pop_back();
        return;
    }
    if (ev.key < ' ' || ev.key > '~')
        return;
    _typed += char(ev.key);
    // From the one shown on, round to it.
    for (size_t i = 0; i < _names.size(); ++i) {
        const size_t at = (_index + i) % _names.size();
        if (text::toLower(_names[at]).find(_typed) != std::string::npos) {
            if (at != _index)
                select(at);
            return;
        }
    }
}

void Page::handleEvent(const Event &ev) {
    if (ev.type == EventType::kMouseWheel)
        _scroll = size_t(std::max<int64_t>(0, int64_t(_scroll) - int64_t(ev.wheelY) * 3));
    if (ev.type != EventType::kKeyDown) {
        handle(ev);
        return;
    }
    if (_typing) {
        find(ev);
        return;
    }
    switch (ev.key) {
    case key::kLeft:
        select(_index ? _index - 1 : _names.size() - 1);
        break;
    case key::kRight:
        select(_index + 1 < _names.size() ? _index + 1 : 0);
        break;
    case key::kPageUp:
        select(_index > 10 ? _index - 10 : 0);
        break;
    case key::kPageDown:
        select(_index + 10);
        break;
    case key::kHome:
        select(0);
        break;
    case key::kEnd:
        select(_names.size() - 1);
        break;
    case key::kUp:
        _scroll -= _scroll > 0;
        break;
    case key::kDown:
        ++_scroll;
        break;
    case ' ':
        // A page of lines, for the pages that show them.
        _scroll += kLinesShown;
        handle(ev);
        break;
    case '/':
        _typing = true;
        _typed.clear();
        break;
    default:
        handle(ev);
        break;
    }
}

void Page::update(uint64_t nowMs) {
    Surface &screen = _ctx.screen;
    for (size_t i = 0; i + 3 < screen.pixels.size(); i += 4) {
        screen.pixels[i] = 24;
        screen.pixels[i + 1] = 27;
        screen.pixels[i + 2] = 36;
        screen.pixels[i + 3] = 255;
    }
    if (_error.empty())
        draw(nowMs);
    else
        text(kMargin, kTop, "This file " + _error, kRed);
    text(kMargin, 6, text::format("%s %zu of %zu", _what.c_str(), _index + 1, _names.size()), kGrey);
    text(kMargin, 6 + kLine, selected(), kBlue);
    const std::string its = help();
    text(kMargin, kScreenH - kLine,
         _typing ? "Find: " + _typed + "_"
                 : its + (its.empty() ? "" : "   ") + "Left/Right: step   /: find   Tab: next page",
         kGrey);
    _ctx.sys.updateScreen(screen);
}

void Page::drawLines(const std::vector<std::string> &lines) {
    _scroll = std::min(_scroll, lines.size() > kLinesShown ? lines.size() - kLinesShown : 0);
    int y = kTop;
    for (size_t i = _scroll; i < std::min(lines.size(), _scroll + kLinesShown); ++i, y += kLine)
        text(kMargin, y, lines[i]);
}

FilesPage::FilesPage(ViewerContext &ctx) : Page(ctx, "Archive", {"forcecommand.rpk", "Voice Lines.rpk"}) {
}

Error FilesPage::open(const std::string &name) {
    const RpkArchive &archive = name == "forcecommand.rpk" ? _ctx.files.main() : _ctx.files.speech();
    struct Kind {
        size_t files = 0;
        uint64_t bytes = 0;
    };
    std::map<std::string, Kind> kinds;
    uint64_t bytes = 0;
    for (const RpkArchive::Entry &e : archive.entries()) {
        const std::string file = text::toLower(fileName(e.name));
        // All of a kind have the same name, or the same extension.
        const size_t dot = file.rfind('.');
        const bool alike = file == "code.bin" || file.ends_with(".pro") || dot == std::string::npos;
        Kind &kind = kinds[alike ? file : file.substr(dot)];
        ++kind.files;
        kind.bytes += e.size;
        bytes += e.size;
    }
    _lines = {text::format("%zu files in %zu folders, %.1f MB", archive.entries().size(), archive.folders(),
                           double(bytes) / 1e6),
              ""};
    for (const auto &[kind, of] : kinds)
        _lines.push_back(text::format("%-14s %6zu files %9.1f KB", kind.c_str(), of.files, double(of.bytes) / 1000));
    return Error::success();
}

TexturePage::TexturePage(ViewerContext &ctx)
    : Page(ctx, "Texture", join(ctx.files.withExtension(".bmp"), ctx.files.withExtension(".tga"))) {
}

Error TexturePage::open(const std::string &name) {
    return _ctx.files.picture(name, _picture);
}

void TexturePage::draw(uint64_t) {
    // The checks show through what's see-through.
    const int scale = std::max(1, std::min((kScreenW - 2 * kMargin) / std::max(1, _picture.w),
                                           (kScreenH - kTop - 2 * kLine) / std::max(1, _picture.h)));
    for (int y = 0; y < std::min(_picture.h * scale, kScreenH - kTop); ++y) {
        uint8_t *row = _ctx.screen.row(kTop + y) + ptrdiff_t(kMargin) * 4;
        for (int x = 0; x < std::min(_picture.w * scale, kScreenW - kMargin); ++x, row += 4) {
            const uint8_t *p = _picture.pixel(x / scale, y / scale);
            const int ground = (x / 8 + y / 8) % 2 ? 90 : 60;
            for (int k = 0; k < 3; ++k)
                row[k] = uint8_t((p[k] * p[3] + ground * (255 - p[3])) / 255);
        }
    }
    text(kScreenW - 200, 6, text::format("%d x %d, shown %d times", _picture.w, _picture.h, scale));
}

FontPage::FontPage(ViewerContext &ctx) : Page(ctx, "Font", ctx.files.withExtension(".fnt")) {
}

Error FontPage::open(const std::string &name) {
    std::vector<uint8_t> data;
    if (Error err = read(name, data))
        return err;
    if (Error err = readFont(data, _font))
        return err;
    int32_t last = -1;
    for (const GameFont::Character &c : _font.characters)
        last = std::max(last, std::min(c.picture, 63));
    const std::string stem = fileName(name).substr(0, fileName(name).rfind('.'));
    _pictures.assign(size_t(last + 1), {});
    for (size_t i = 0; i < _pictures.size(); ++i) {
        if (Error err = _ctx.files.picture(kPictureFolder + text::format("_%zu_%s.bmp", i, stem.c_str()), _pictures[i]))
            return err;
    }
    return Error::success();
}

void FontPage::draw(uint64_t) {
    int x = kMargin;
    int y = kTop;
    for (size_t i = 0; i < _font.characters.size(); ++i) {
        const GameFont::Character &c = _font.characters[i];
        if (!c.width)
            continue;
        if (x + int(c.width) + 6 > kScreenW - kMargin) {
            x = kMargin;
            y += int(_font.height) + 6;
        }
        const bool drawn = c.picture >= 0 && size_t(c.picture) < _pictures.size();
        for (int py = 0; drawn && py < int(_font.height) && y + py < kScreenH - 2 * kLine; ++py)
            for (int px = 0; px < int(c.width); ++px) {
                const image::Image &from = _pictures[size_t(c.picture)];
                const int fx = int(c.x) + px;
                const int fy = int(c.y) + py;
                if (fx < 0 || fy < 0 || fx >= from.w || fy >= from.h)
                    continue;
                const uint8_t *p = from.pixel(fx, fy);
                uint8_t *to = _ctx.screen.row(y + py) + ptrdiff_t(x + px) * 4;
                for (int k = 0; k < 3; ++k)
                    to[k] = uint8_t(std::max<int>(to[k], p[k]));
            }
        x += int(c.width) + 6;
    }
    text(kScreenW - 200, 6, text::format("%u high, %zu pictures", _font.height, _pictures.size()));
}

TextPage::TextPage(ViewerContext &ctx) : Page(ctx, "Text", ctx.files.withExtension(".gtx")) {
}

Error TextPage::open(const std::string &name) {
    std::vector<uint8_t> data;
    if (Error err = read(name, data))
        return err;
    GameText read;
    if (Error err = readText(data, read))
        return err;
    _lines.clear();
    for (const GameText::Entry &e : read.entries) {
        const std::string heading = text::format("%5u  %-16s ", e.id, text::windows1252ToUtf8(e.name).c_str());
        const std::string all = text::windows1252ToUtf8(e.text);
        // A line of its own for each of the text's, under the first.
        for (size_t at = 0; at <= all.size();) {
            const size_t end = std::min(all.find('\n', at), all.size());
            _lines.push_back((at ? std::string(24, ' ') : heading) + all.substr(at, end - at));
            at = end + 1;
        }
    }
    return Error::success();
}

SoundPage::SoundPage(ViewerContext &ctx) : Page(ctx, "Sound", sounds(ctx.files)) {
}

Error SoundPage::open(const std::string &name) {
    deactivate();
    _sound = std::make_shared<audio::Sound>();
    std::vector<uint8_t> data;
    const std::string speech = kSpeech;
    if (Error err =
            name.starts_with(speech) ? _ctx.files.speech().read(name.substr(speech.size()), data) : read(name, data))
        return err;
    return audio::decodeWav(data, *_sound);
}

void SoundPage::deactivate() {
    if (_ctx.mixer)
        _ctx.mixer->stop(_playing);
    _playing = audio::kNoSound;
}

void SoundPage::handle(const Event &ev) {
    if (ev.type != EventType::kKeyDown || ev.key != ' ' || !_ctx.mixer || !_sound)
        return;
    if (_ctx.mixer->isPlaying(_playing))
        deactivate();
    else
        _playing = _ctx.mixer->play(_sound, audio::SoundType::kEffects);
}

void SoundPage::draw(uint64_t) {
    const std::vector<int16_t> &samples = _sound->samples;
    const int channels = std::max(1, _sound->channels);
    const size_t frames = samples.size() / size_t(channels);
    text(kMargin, kTop,
         text::format("%d Hz, %d channel%s, %.2f seconds%s", _sound->rate, channels, channels > 1 ? "s" : "",
                      _sound->rate ? double(frames) / _sound->rate : 0.0,
                      _ctx.mixer ? "" : "; no audio device to play it on"));
    // The loudest of the samples in each column.
    const int middle = kScreenH / 2;
    const size_t columns = size_t(kScreenW - 2 * kMargin);
    for (size_t x = 0; x < columns && frames; ++x) {
        int most = 0;
        const size_t end = std::max((x + 1) * frames / columns, x * frames / columns + 1);
        for (size_t i = x * frames / columns; i < std::min(end, frames); ++i)
            most = std::max(most, std::abs(int(samples[i * size_t(channels)])));
        const int reach = most * 200 / 32768;
        for (int y = middle - reach; y <= middle + reach; ++y) {
            uint8_t *p = _ctx.screen.row(y) + (size_t(kMargin) + x) * 4;
            p[0] = 120, p[1] = 190, p[2] = 240;
        }
    }
}

ScriptPage::ScriptPage(ViewerContext &ctx) : Page(ctx, "Script", ctx.files.withExtension("/code.bin")) {
    _words.enumerations = ctx.files.enumerations();
}

Error ScriptPage::open(const std::string &name) {
    std::vector<uint8_t> data;
    if (Error err = read(name, data))
        return err;
    Script script;
    if (Error err = readScript(data, script))
        return err;
    _lines = listScript(script, _words);
    for (std::string &line : _lines)
        line = text::windows1252ToUtf8(line);
    return Error::success();
}

void ScriptPage::handle(const Event &ev) {
    if (ev.type != EventType::kKeyDown || ev.key != 'n' || !_words.libraries.empty())
        return;
    if (Error err = readScriptLibraries(_ctx.gameFolder, _words.libraries))
        _names = err.message;
    log::warnIfFailed(open(selected()), "the script can't be listed again");
}

std::string ScriptPage::help() const {
    if (!_names.empty())
        return "No commands' names: " + _names;
    return _words.libraries.empty() ? "N: the commands' names, from the game's program" : "Up/Down, Space: scroll";
}

} // namespace reluva::gamepp
