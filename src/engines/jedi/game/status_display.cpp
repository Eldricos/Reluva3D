// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/status_display.h"

#include "engines/jedi/enlarged.h"
#include "engines/jedi/game/read_file.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reluva::jedi {

namespace {

// The rows its top is on as it slides away (0xe55b8).
constexpr std::array<int, 4> kSteps{160, 170, 185, 200};
constexpr int kRightAt = 260;

// Each lamp of the battery is so many hundredths of it, and as bright as
// this when it's full.
constexpr int kLampPart = 20;
constexpr uint8_t kFullLamp = 0x3a;
constexpr int kDimmest = 8;
constexpr Color kShieldedLamp{0x37, 0x37, 1};

template<typename... Numbers>
std::string printed(const char *format, Numbers... numbers) {
    char text[16];
    std::snprintf(text, sizeof(text), format, numbers...);
    return text;
}

Error readPicture(const GameFiles &files, const char *name, Picture &out) {
    Bitmap bitmap;
    if (Error err = readFile(files, name, parseBitmap, bitmap))
        return err;
    if (bitmap.parts.empty())
        return Error::fail(std::string(name) + ": no picture");
    out = std::move(bitmap.parts.front().picture);
    return Error::success();
}

} // namespace

// 0x1a815
Error StatusDisplay::open(const GameFiles &files) {
    _shown = {};
    struct Part {
        const char *name;
        Picture *out;
    };
    const Part kPictures[] = {
        {"STATUSLF.BM", &_left}, {"STATUSRT.BM", &_right}, {"LIGHTON.BM", &_lightOn}, {"LIGHTOFF.BM", &_lightOff}};
    for (const Part &part : kPictures)
        if (Error err = readPicture(files, part.name, *part.out))
            return err;
    struct Letters {
        const char *name;
        Font *out;
    };
    const Letters kFonts[] = {
        {"AMONUM.FNT", &_ammunition}, {"SUPERWEP.FNT", &_charged}, {"ARMNUM.FNT", &_small}, {"HELNUM.FNT", &_health}};
    for (const Letters &font : kFonts)
        if (Error err = readFile(files, font.name, parseFont, *font.out))
            return err;
    return Error::success();
}

void StatusDisplay::show(bool shown) {
    _isShown = shown;
    _step = shown ? 0 : int(kSteps.size()) - 1;
}

StatusDisplay::Ammunition StatusDisplay::ammunitionOf(const Mission &mission) {
    const auto left = [&](Supply supply) { return mission.state().carried.count(supply); };
    switch (mission.weapon().kind()) {
    case Weapon::kPistol:
    case Weapon::kRifle:
        return {left(Supply::kEnergy), -1};
    case Weapon::kDetonator:
        return {left(Supply::kDetonators), -1};
    case Weapon::kRepeater:
    case Weapon::kFusionCutter:
    case Weapon::kConcussionRifle:
        return {left(Supply::kPower), -1};
    case Weapon::kMortar:
        return {left(Supply::kShells), -1};
    case Weapon::kMine:
        return {left(Supply::kMines), -1};
    case Weapon::kCannon:
        return {left(Supply::kPlasma), left(Supply::kMissiles)};
    default:
        return {};
    }
}

// 0x1ad7b
void StatusDisplay::run(const Mission &mission) {
    const int to = _isShown ? 0 : int(kSteps.size()) - 1;
    _step += _step < to ? 1 : _step > to ? -1 : 0;
    update(mission);
}

void StatusDisplay::draw(const ScreenSize &size, Surface &screen) const {
    const int top = kSteps[size_t(_step)];
    putOnScreen(_left, size.scale, screen, 0, top);
    putOnScreen(_right, size.scale, screen, size.width - kScreenWidth + kRightAt, top);
}

void StatusDisplay::update(const Mission &mission) {
    const int lives = mission.state().carried.lives % 10;
    if (std::exchange(_shown.lives, lives) != lives)
        write(printed("%d", lives), _health, _left, 52, 26);
    const bool hasLight = mission.state().worn.headlight;
    if (std::exchange(_shown.hasLight, hasLight) != hasLight || _shown.first == Shown::kNothing)
        put(hasLight ? _lightOn : _lightOff, _right, 19, 0);
    const int shields = mission.player().isShielded() ? Belongings::kMostShields : mission.player().shields();
    if (std::exchange(_shown.shields, shields) != shields)
        write(printed("%03d", shields), _small, _left, 15, 26);
    const int health = mission.player().health();
    if (std::exchange(_shown.health, health) != health)
        write(printed("%03d", health), _health, _left, 33, 26);

    const Ammunition has = ammunitionOf(mission);
    const bool isCharged = mission.weapon().showsCharge();
    if (has.first == _shown.first && has.second == _shown.second && isCharged == _shown.isCharged)
        return;
    _shown.first = has.first;
    _shown.second = has.second;
    _shown.isCharged = isCharged;
    write(has.first < 0 ? ":::" : printed("%03d", has.first), isCharged ? _charged : _ammunition, _right, 12, 21);
    write(has.second < 0 ? "::" : printed("%02d", has.second), _small, _right, 25, 12);
}

std::array<Color, StatusDisplay::kLamps> StatusDisplay::lamps(const Mission &mission) {
    std::array<Color, kLamps> out{};
    if (mission.player().isShielded()) {
        out[0] = out[1] = kShieldedLamp;
    } else {
        const int shields = mission.player().shields();
        out[0] = {0, uint8_t(((std::max(shields, 100) - 100) >> 1) + kDimmest), 1};
        out[1] = {0, uint8_t((std::min(shields, 100) >> 1) + kDimmest), 1};
    }
    const int health = std::min(mission.player().health(), 100);
    out[2] = {uint8_t((health >> 1) + kDimmest), uint8_t(health * 0x3f / 400), 1};
    int battery = toWhole(mission.state().carried.count(Supply::kBattery) * 100 / 2);
    for (size_t i = 3; i < out.size(); ++i) {
        out[i] = {1, battery > kLampPart ? kFullLamp : uint8_t((battery * 5 >> 1) + kDimmest), 1};
        battery = battery > kLampPart ? battery - kLampPart : 0;
    }
    return out;
}

void StatusDisplay::put(const Picture &picture, Picture &on, int x, int y) {
    for (int column = 0; column < picture.w && x + column < on.w; ++column)
        for (int row = 0; row < picture.h && y + row < on.h; ++row)
            if (const uint8_t pixel = picture.at(column, row))
                on.pixels[size_t(x + column) * size_t(on.h) + size_t(on.h - 1 - y - row)] = pixel;
}

void StatusDisplay::write(std::string_view text, const Font &font, Picture &on, int x, int y) {
    for (const char c : text) {
        const Font::Glyph *glyph = font.find(c);
        if (!glyph)
            continue;
        for (int row = 0; row < font.height && y + row < on.h; ++row)
            for (int column = 0; column < glyph->w && x + column < on.w; ++column)
                if (const uint8_t pixel = glyph->pixels[size_t(row) * size_t(glyph->w) + size_t(column)])
                    on.pixels[size_t(x + column) * size_t(on.h) + size_t(on.h - 1 - y - row)] = pixel;
        x += glyph->w + font.gap;
    }
}

void StatusDisplay::putOnScreen(const Picture &picture, int scale, Surface &screen, int x, int y) {
    for (int row = 0; row < picture.h; ++row)
        for (int column = 0; column < picture.w; ++column)
            if (const uint8_t pixel = picture.at(column, row))
                putPixel(screen, scale, x + column, y + row, pixel);
}

} // namespace reluva::jedi
