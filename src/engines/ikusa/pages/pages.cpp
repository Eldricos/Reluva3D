// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/pages/pages.h"

#include "audio/wav.h"
#include "common/events.h"
#include "common/text.h"
#include "engines/ikusa/galaxyangel/describe.h"
#include "image/image.h"

#include <algorithm>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr int kListW = 280;
constexpr int kRowH = 16;
constexpr float kTextSize = 13;
constexpr int kRowsShown = kPageH / kRowH;
constexpr Color kText = {230, 230, 230};

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    for (int py = std::max(0, y); py < std::min(s.h, y + h); ++py)
        for (int px = std::max(0, x); px < std::min(s.w, x + w); ++px) {
            uint8_t *p = s.pixels.data() + (size_t(py) * size_t(s.w) + size_t(px)) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

// Shows what's clear in a picture.
void drawCheckerboard(Surface &s, int x, int y, int w, int h) {
    constexpr int kSquare = 8;
    for (int row = 0; row < h; row += kSquare)
        for (int column = 0; column < w; column += kSquare) {
            const uint8_t v = (row / kSquare + column / kSquare) & 1 ? 96 : 72;
            fillRect(s, x + column, y + row, std::min(kSquare, w - column), std::min(kSquare, h - row), {v, v, v});
        }
}

// An entry's kind by its name's ending; those without a name have to be read.
EntryKind kindByName(const std::string &name) {
    const std::pair<const char *, EntryKind> endings[] = {
        {".tbl", EntryKind::kTable},   {".idx", EntryKind::kTable},   {".scn", EntryKind::kScript},
        {".wav", EntryKind::kSound},   {".x", EntryKind::kModel},     {".rat", EntryKind::kAnimation},
        {".tbm", EntryKind::kPicture}, {".t32", EntryKind::kPicture}, {".tan", EntryKind::kPicture},
        {".prm", EntryKind::kPicture}, {".bmp", EntryKind::kBitmap}};
    for (const auto &[ending, kind] : endings)
        if (name.ends_with(ending))
            return kind;
    return EntryKind::kOther;
}

Shown showEntry(const Pak &pak, const Pak::Entry &entry) {
    Shown out;
    std::vector<uint8_t> data;
    if (Error e = pak.read(entry, data)) {
        out.lines = {e.message};
        return out;
    }
    out.lines = describe(data);
    // What's wrong with one that can't be decoded is in its lines already.
    const EntryKind kind = kindOf(data);
    if (kind == EntryKind::kPicture) {
        if (readPicture(data, out.picture))
            out.picture = {};
    } else if (kind == EntryKind::kBitmap) {
        image::Image image;
        if (!image::decode(data, image)) {
            out.picture.width = image.w;
            out.picture.height = image.h;
            out.picture.frames.push_back(std::move(image));
        }
    } else if (kind == EntryKind::kSound) {
        auto sound = std::make_shared<audio::Sound>();
        if (!audio::decodeWav(data, *sound))
            out.sound = std::move(sound);
    }
    return out;
}

} // namespace

Page::Page(Surface &screen, ttf::Font &font, audio::Mixer *mixer, Contents contents)
    : _screen(screen), _font(font), _mixer(mixer), _contents(std::move(contents)) {
}

void Page::activate(uint64_t nowMs) {
    if (!_loaded)
        choose(_current, nowMs);
    draw(nowMs);
}

void Page::choose(int row, uint64_t nowMs) {
    if (_contents.rows.empty())
        return;
    stop();
    _current = std::clamp(row, 0, int(_contents.rows.size()) - 1);
    _shown = _contents.show(size_t(_current));
    _loaded = true;
    _top = 0;
    _since = nowMs;
}

void Page::handleKey(uint32_t key, uint64_t nowMs) {
    const int last = int(_contents.rows.size()) - 1;
    switch (key) {
    case key::kDown:
        choose(_current + 1, nowMs);
        break;
    case key::kUp:
        choose(_current - 1, nowMs);
        break;
    case key::kPageDown:
        choose(_current + kRowsShown, nowMs);
        break;
    case key::kPageUp:
        choose(_current - kRowsShown, nowMs);
        break;
    case key::kHome:
        choose(0, nowMs);
        break;
    case key::kEnd:
        choose(last, nowMs);
        break;
    case key::kRight:
        _top = std::clamp(_top + kRowsShown - 1, 0, std::max(0, int(_shown.lines.size()) - kRowsShown));
        break;
    case key::kLeft:
        _top = std::max(0, _top - (kRowsShown - 1));
        break;
    case key::kSpace:
    case key::kReturn:
        if (_mixer && _playing != audio::kNoSound && _mixer->isPlaying(_playing))
            stop();
        else if (_mixer && _shown.sound)
            _playing = _mixer->play(_shown.sound, audio::SoundType::kSpeech);
        break;
    default:
        return;
    }
    draw(nowMs);
}

void Page::stop() {
    if (_mixer && _playing != audio::kNoSound)
        _mixer->stop(_playing);
    _playing = audio::kNoSound;
}

uint32_t Page::frameAt(uint64_t nowMs) const {
    uint64_t whole = 0;
    for (const Picture::Step &step : _shown.picture.steps)
        whole += step.milliseconds;
    if (!whole)
        return 0;
    uint64_t into = (nowMs - _since) % whole;
    for (const Picture::Step &step : _shown.picture.steps) {
        if (into < step.milliseconds)
            return step.frame;
        into -= step.milliseconds;
    }
    return 0;
}

void Page::update(uint64_t nowMs) {
    if (frameAt(nowMs) != _frame)
        draw(nowMs);
}

std::string Page::title() const {
    return "Galaxy Angel: " + _contents.name +
           (_contents.rows.empty() ? std::string() : ": " + _contents.rows[size_t(_current)]);
}

void Page::drawText(int x, int y, int w, const std::string &text, Color colour) {
    _font.draw(_screen, x, y, text, kTextSize, colour, 255, Rect{x, y, x + w, y + kRowH});
}

void Page::draw(uint64_t nowMs) {
    fillRect(_screen, 0, 0, kPageW, kPageH, {24, 24, 32});
    const int rows = int(_contents.rows.size());
    const int first = std::clamp(_current - kRowsShown / 2, 0, std::max(0, rows - kRowsShown));
    for (int i = 0; i < kRowsShown && first + i < rows; ++i) {
        if (first + i == _current)
            fillRect(_screen, 0, i * kRowH, kListW - 8, kRowH, {60, 60, 100});
        drawText(4, i * kRowH, kListW - 12, _contents.rows[size_t(first + i)], kText);
    }
    int y = 0;
    const Picture &picture = _shown.picture;
    if (!picture.frames.empty()) {
        _frame = frameAt(nowMs);
        // At its place on the game's screen, or at the corner if it has none there.
        const bool placed =
            picture.x >= 0 && picture.y >= 0 && picture.x + picture.width <= 640 && picture.y + picture.height <= 480;
        drawCheckerboard(_screen, kListW, 0, 640, 480);
        image::blit(_screen, picture.frames[_frame], kListW + (placed ? picture.x : 0), placed ? picture.y : 0);
        y = 480;
    }
    for (size_t i = size_t(_top); i < _shown.lines.size() && y + kRowH <= kPageH; ++i, y += kRowH)
        drawText(kListW, y, kPageW - kListW, _shown.lines[i], kText);
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, ttf::Font &font, const GameData &data,
                                             audio::Mixer *mixer) {
    std::vector<std::unique_ptr<Page>> pages;
    const auto add = [&](Page::Contents contents) {
        pages.push_back(std::make_unique<Page>(screen, font, mixer, std::move(contents)));
    };
    const auto addList = [&](const char *name, const auto &list, auto row) {
        Page::Contents contents;
        contents.name = name;
        for (const auto &item : list)
            contents.rows.push_back(row(item));
        contents.show = [&data, &list](size_t i) {
            Shown out;
            out.lines = describe(data, list[i]);
            return out;
        };
        add(std::move(contents));
    };
    addList("Scenes", data.scenes(), [&](const GameData::Scene &scene) {
        return scene.block + "  " + data.scripts()[scene.script].name + text::format("  %d texts", scene.texts);
    });
    addList("Movies", data.movies(),
            [](const GameData::Movie &movie) { return text::format("%d  ", movie.number) + movie.file; });
    addList("Battles", data.battles(), [](const GameData::Battle &battle) {
        return text::format("%x  ", unsigned(battle.number)) + battle.table;
    });

    std::vector<std::vector<EntryKind>> kinds;
    for (const GameData::Archive &archive : data.archives()) {
        std::vector<EntryKind> &of = kinds.emplace_back();
        for (size_t i = 0; i < archive.names.size(); ++i) {
            EntryKind kind = kindByName(archive.names[i]);
            std::vector<uint8_t> bytes;
            if (kind == EntryKind::kOther && !archive.pak.read(archive.pak.entries()[i], bytes))
                kind = kindOf(bytes);
            of.push_back(kind);
        }
    }
    const auto addEntries = [&](const char *name, std::vector<EntryKind> wanted) {
        Page::Contents contents;
        contents.name = name;
        std::vector<std::pair<const GameData::Archive *, size_t>> found;
        for (size_t a = 0; a < kinds.size(); ++a)
            for (size_t i = 0; i < kinds[a].size(); ++i)
                if (std::find(wanted.begin(), wanted.end(), kinds[a][i]) != wanted.end())
                    found.emplace_back(&data.archives()[a], i);
        // By name within an archive; the index is in the order of ids, which says nothing.
        std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
            return a.first != b.first ? a.first < b.first : a.first->label(a.second) < b.first->label(b.second);
        });
        for (const auto &[archive, i] : found)
            contents.rows.push_back(archive->name.substr(0, archive->name.find('.')) + "  " + archive->label(i));
        contents.show = [found](size_t row) {
            const auto &[archive, i] = found[row];
            return showEntry(archive->pak, archive->pak.entries()[i]);
        };
        add(std::move(contents));
    };
    addEntries("Pictures", {EntryKind::kPicture, EntryKind::kBitmap, EntryKind::kDds});
    addEntries("Animations", {EntryKind::kAnimation});
    addEntries("Sounds", {EntryKind::kSound});
    addEntries("Scripts", {EntryKind::kScript});
    addEntries("Tables", {EntryKind::kTable});
    addEntries("Models", {EntryKind::kModel});
    return pages;
}

} // namespace reluva::ikusa::galaxyangel
