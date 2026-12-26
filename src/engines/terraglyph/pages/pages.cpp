// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/pages/pages.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/terraglyph/formats/strings.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::terraglyph {

namespace {

constexpr int kRowH = 12;

// A file of the game's, where an import keeps it or beside the program.
std::optional<std::filesystem::path> gameFile(const std::filesystem::path &dir, const std::string &name) {
    if (auto p = fs::findFile(dir, "cd/Scooby/" + name))
        return p;
    return fs::findFile(dir, name);
}

std::string readText(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return {};
    return std::string(bytes.begin(), bytes.end());
}

} // namespace

Error GameData::open(const std::filesystem::path &dir) {
    const auto art = gameFile(dir, "TGIFILE.ART");
    if (!art)
        return Error::fail("no TGIFILE.ART in " + dir.string());
    if (Error err = _art.open(*art))
        return err;
    if (const auto ini = gameFile(dir, "object.ini"))
        _objects.load(readText(*ini));
    if (const auto eng = gameFile(dir, "SCOOBY.ENG"))
        _messages = parseLanguageFile(readText(*eng));
    for (const char *name : {"MUSIC.DAT", "SFX.DAT", "VOICE.DAT"}) {
        Sounds s{name, {}};
        if (const auto p = gameFile(dir, name); p && !s.file.open(*p))
            _sounds.push_back(std::move(s));
    }
    return Error::success();
}

const ArtObject *GameData::object(size_t index, Error *why) {
    if (auto it = _read.find(index); it != _read.end())
        return &it->second;
    ArtObject o;
    if (Error err = _art.readObject(index, o)) {
        if (why)
            *why = err;
        return nullptr;
    }
    return &_read.emplace(index, std::move(o)).first->second;
}

bool GameData::findAnimation(const std::string &name, uint32_t &object, uint32_t &number) const {
    const ArtName *n = _art.find(name);
    if (!n || n->kind() != ArtKind::kAnimation)
        return false;
    const int owner = _art.ownerOf(*n);
    if (owner < 0)
        return false;
    object = uint32_t(owner);
    number = n->number();
    return true;
}

bool GameData::drawStep(Surface &s, uint32_t objectIndex, uint32_t animation, size_t step, int x, int y) {
    const ArtObject *o = object(objectIndex);
    if (!o || animation >= o->animations.size() || o->animations[animation].steps.empty())
        return false;
    const auto &steps = o->animations[animation].steps;
    const ArtStep &st = steps[step % steps.size()];
    if (st.cel >= o->cels.size() || o->cels[st.cel].blank)
        return false;
    const ArtCel &cel = o->cels[st.cel];
    ArtFrame frame;
    if (o->frame(cel.frame, frame))
        return false;
    image::blit(s, frame.toImage(), x + cel.x, y + cel.y);
    return true;
}

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(s.w, x + w);
    const int y1 = std::min(s.h, y + h);
    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px) {
            uint8_t *p = s.pixels.data() + (size_t(py) * size_t(s.w) + size_t(px)) * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
}

void drawCheckerboard(Surface &s, int h) {
    for (int y = 0; y < h; y += 8)
        for (int x = 0; x < s.w; x += 8) {
            const uint8_t v = ((x / 8 + y / 8) & 1) ? 96 : 72;
            fillRect(s, x, y, 8, std::min(8, h - y), {v, v, v});
        }
}

void drawInfo(Surface &s, const std::string &line1, const std::string &line2) {
    fillRect(s, 0, kPictureH, s.w, s.h - kPictureH, {16, 16, 24});
    font::drawText(s, 4, kPictureH + 2, line1, {230, 230, 230});
    if (!line2.empty())
        font::drawText(s, 4, kPictureH + 14, line2, {170, 170, 190});
}

void drawList(Surface &s, const std::vector<std::string> &rows, int current) {
    fillRect(s, 0, 0, s.w, kPictureH, {24, 24, 32});
    const int shown = (kPictureH - 8) / kRowH;
    const int first = std::clamp(current - shown / 2, 0, std::max(0, int(rows.size()) - shown));
    for (int i = 0; i < shown && first + i < int(rows.size()); ++i) {
        const int r = first + i;
        if (r == current)
            fillRect(s, 0, 4 + i * kRowH - 1, s.w, kRowH, {60, 60, 100});
        font::drawText(s, 8, 4 + i * kRowH, rows[size_t(r)], {230, 230, 230});
    }
}

std::vector<std::unique_ptr<Page>> makePages(Surface &screen, GameData &data, audio::Mixer *mixer) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(makeRoomPage(screen, data));
    pages.push_back(makeObjectPage(screen, data));
    pages.push_back(makeSoundPage(screen, data, mixer));
    pages.push_back(makeTextPage(screen, data));
    return pages;
}

} // namespace reluva::terraglyph
