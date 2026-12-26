// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_view.h"

#include "common/maths.h"
#include "engines/jedi/game/read_file.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <span>
#include <string>
#include <utility>

namespace reluva::jedi {

namespace {

struct WeaponPicture {
    const char *file; // without its .bm
    int x;
    int y;
};

// Each weapon's, in the order of its own numbers for them, and where they
// are when it's held still (0xfe618).
constexpr WeaponPicture kFist[] = {{"rhand1", 172, 141}, {"punch1", 55, 167}, {"punch2", 59, 114}, {"punch3", 56, 141}};
constexpr WeaponPicture kPistol[] = {{"pistol1", 165, 142}, {"pistol2", 169, 136}, {"pistol3", 169, 136}};
constexpr WeaponPicture kRifle[] = {{"rifle1", 113, 127}, {"rifle2", 112, 114}};
constexpr WeaponPicture kDetonator[] = {
    {"therm1", 161, 131}, {"therm2", 179, 165}, {"therm3", 180, 102}, {"rhand1", 132, 150}};
constexpr WeaponPicture kRepeater[] = {{"autogun1", 156, 138}, {"autogun2", 163, 140}, {"autogun3", 163, 140}};
constexpr WeaponPicture kFusionCutter[] = {{"fusion1", 19, 152}, {"fusion2", 23, 155}, {"fusion3", 23, 155},
                                           {"fusion4", 23, 155}, {"fusion5", 23, 155}, {"fusion6", 23, 155}};
constexpr WeaponPicture kMortar[] = {
    {"mortar1", 123, 119}, {"mortar2", 126, 117}, {"mortar3", 127, 119}, {"mortar4", 123, 116}};
constexpr WeaponPicture kMine[] = {{"clay1", 105, 153}, {"clay2", 105, 153}, {"rhand1", 132, 150}};
constexpr WeaponPicture kConcussionRifle[] = {{"concuss1", 130, 131}, {"concuss2", 191, 129}, {"concuss3", 188, 132}};
constexpr WeaponPicture kCannon[] = {
    {"assault1", 206, -74}, {"assault2", 208, -60}, {"assault3", 224, 81}, {"assault4", 230, 86}};

constexpr std::array<std::span<const WeaponPicture>, Weapon::kKinds> kWeapons{
    kFist, kPistol, kRifle, kDetonator, kRepeater, kFusionCutter, kMortar, kMine, kConcussionRifle, kCannon};

// How far off they are, for the light on them (0x8dcd0).
constexpr Fixed kWeaponDistance = 6 * kOne;
constexpr Fixed kMaskDistance = 2 * kOne;
constexpr int kMaskX = 105;
constexpr int kMaskY = 141;
// How much lower both are in a picture that's narrower than the screen, before they're made as much smaller.
constexpr int kLowerWhenNarrow = 8;

// How strong a flash is by its whole number (0xe64ec, 0xe652c, 0xe656c), of kFullChannel.
constexpr std::array<uint8_t, 16> kReds{4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 63};
constexpr std::array<uint8_t, 16> kGreens{2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 32};
constexpr std::array<uint8_t, 16> kBlues{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
constexpr int kFullChannel = 0x3f;

// For each setting of the gamma correction, what the strengths are raised to (0x18060).
constexpr std::array<double, GameSettings::kMaxGamma + 1> kGammaPowers{1.0, 10.0 / 13, 2.0 / 3, 5.0 / 9, 10.0 / 21};

// The frames it takes for the goggles to be seen through, and no more (0x51ef0, 0x51f10).
constexpr int kFramesToGreen = 2;
constexpr int kFramesFromGreen = 3;

int strengthOf(const std::array<uint8_t, 16> &strengths, Fixed amount) {
    return strengths[size_t(std::min(amount >> 16, int(strengths.size()) - 1))];
}

Error readPicture(const GameFiles &files, const std::string &name, Picture &out) {
    Bitmap bitmap;
    if (Error err = readFile(files, name + ".BM", parseBitmap, bitmap))
        return err;
    if (bitmap.parts.empty())
        return Error::fail(name + ".BM: no picture");
    out = std::move(bitmap.parts.front().picture);
    return Error::success();
}

} // namespace

Error MissionView::open(const GameFiles &files, const ScreenSize &size) {
    _size = size;
    _weapons.assign(kWeapons.size(), {});
    for (size_t weapon = 0; weapon < kWeapons.size(); ++weapon) {
        for (const WeaponPicture &picture : kWeapons[weapon]) {
            _weapons[weapon].emplace_back();
            if (Error err = readPicture(files, picture.file, _weapons[weapon].back()))
                return err;
        }
    }
    if (Error err = readPicture(files, "GMASK", _mask))
        return err;
    if (Error err = _status.open(files))
        return err;
    return _words.open(files);
}

void MissionView::begin(const Mission &mission, const GameSettings &settings, bool isSmooth) {
    _picture.create(_size.w(), _size.h(), PixelFormat::kCLUT8);
    _renderer.reset();
    _between.reset();
    if (isSmooth)
        _between.emplace(mission);
    _renderer.emplace(isSmooth ? _between->scene() : mission.scene());
    _wornBefore = _worn = {};
    set(settings);
    _map.begin(mission);
    _isGreen = false;
    _unlikeGoggles = 0;
    mixColors(mission);
}

void MissionView::set(const GameSettings &settings) {
    _renderer->set({frameOfSize(settings.screenSize, _size), 1 << settings.graphicDetail, settings.shipDetail});
    const double power = kGammaPowers[size_t(settings.gamma)];
    for (size_t i = 0; i < _brighter.size(); ++i)
        _brighter[i] = uint8_t(maths::pow(double(i) / kFullChannel, power) * kFullChannel);
}

// 0x10bd8
void MissionView::draw(Mission &mission, const Automap::Controls &controls) {
    // The map and the display draw on what the level's picture leaves, too.
    std::ranges::fill(_picture.pixels, uint8_t(0));
    _renderer->draw(mission.camera(), _picture);
    mission.saw(_renderer->drawnObjects());
    drawWorn(wornOf(mission));
    _renderer->widenColumns();
    turnGreen(mission);
    _map.run(mission, controls, _renderer->drawnWalls());
    _status.run(mission);
    drawDisplays(mission);
}

void MissionView::take(const Mission &mission, const Automap::Controls &controls) {
    _between->take(mission);
    _wornBefore = std::exchange(_worn, wornOf(mission));
    turnGreen(mission);
    _map.run(mission, controls, _renderer->drawnWalls());
    _status.run(mission);
}

void MissionView::drawBetween(Mission &mission, double part) {
    std::ranges::fill(_picture.pixels, uint8_t(0));
    _between->moveTo(part);
    _renderer->draw(_between->camera(), _picture);
    mission.saw(_renderer->drawnObjects());
    const auto onItsWay = [part](const InFront &from, const InFront &to) {
        if (from.picture != to.picture)
            return to;
        return InFront{to.picture, InBetween::between(from.x, to.x, part), InBetween::between(from.y, to.y, part)};
    };
    drawWorn({onItsWay(_wornBefore.weapon, _worn.weapon), onItsWay(_wornBefore.mask, _worn.mask)});
    _renderer->widenColumns();
    drawDisplays(mission);
}

void MissionView::drawDisplays(const Mission &mission) {
    _map.draw(mission, _renderer->frame(), _picture);
    _status.draw(_size, _picture);
    _words.draw(_picture, _size.scale, mission.clock());
    if (mission.state().cheats.showsPlace)
        writePlace(mission);
}

void MissionView::turnGreen(const Mission &mission) {
    const bool isGreen = mission.state().worn.goggles;
    _unlikeGoggles = isGreen == _isGreen ? 0 : _unlikeGoggles + 1;
    if (_unlikeGoggles >= (isGreen ? kFramesToGreen : kFramesFromGreen))
        _isGreen = isGreen;
    mixColors(mission);
}

// 0x1bbc2
void MissionView::writePlace(const Mission &mission) {
    constexpr int kLeft = 164;
    constexpr int kTop = 10;
    const Camera eyes = mission.camera();
    const Level::Vertex at = _map.isShown() ? _map.middle() : Level::Vertex{eyes.place.x, eyes.place.z};
    const SceneObject &player = mission.scene().objects[size_t(mission.state().object)];
    char text[80];
    std::snprintf(text, sizeof(text), "X:%04d Y:%.1f Z:%04d H:%.1f S:%d%%", at.x >> 16, -player.place.y / double(kOne),
                  at.z >> 16, player.height / double(kOne), mission.state().secretsPercent());
    _words.write(_picture, _size.scale, _size.width - kScreenWidth + kLeft, kTop, text);
}

// 0x8dcd0
MissionView::Worn MissionView::wornOf(const Mission &mission) const {
    Worn worn;
    const Weapon &weapon = mission.weapon();
    const Player::Sway step = mission.player().stepSway();
    const int lower = _renderer->frame().isNarrow() ? kLowerWhenNarrow : 0;
    if (!weapon.isStowed()) {
        const size_t kind = size_t(weapon.kind());
        const size_t picture = size_t(weapon.picture());
        const WeaponPicture &place = kWeapons[kind][picture];
        const Player::Sway lean = mission.player().lean();
        const Player::Sway sway = weapon.isSteady() ? Player::Sway() : step;
        // Its picture ends where the original's screen does, so it stays at the edge of a wider one.
        const int aside = weapon.kind() == Weapon::kCannon ? (_size.width - kScreenWidth) / 2 : 0;
        worn.weapon = {&_weapons[kind][picture], fromWhole(place.x + aside + lean.x + sway.x + weapon.offsetX()),
                       fromWhole(place.y + lean.y + sway.y + weapon.offsetY() + lower)};
    }
    if (mission.state().worn.mask)
        worn.mask = {&_mask, fromWhole(kMaskX - (step.x >> 3)), fromWhole(kMaskY + (step.y >> 2) + lower)};
    return worn;
}

void MissionView::drawWorn(const Worn &worn) {
    if (worn.weapon.picture)
        _renderer->drawInFront(*worn.weapon.picture, worn.weapon.x, worn.weapon.y, kWeaponDistance);
    if (worn.mask.picture)
        _renderer->drawInFront(*worn.mask.picture, worn.mask.x, worn.mask.y, kMaskDistance);
}

void MissionView::mixColors(const Mission &mission) {
    const Palette &palette = mission.scene().palette;
    const std::vector<Color> last = std::exchange(_colors.colors, {});
    for (const Color &c : palette.colors())
        _colors.colors.push_back({uint8_t(c.r >> 2), uint8_t(c.g >> 2), uint8_t(c.b >> 2)});
    std::ranges::copy(StatusDisplay::lamps(mission), _colors.colors.begin() + StatusDisplay::kFirstLamp);
    for (Color &c : _colors.colors)
        c = {_brighter[c.r], _brighter[c.g], _brighter[c.b]};

    if (_isGreen)
        for (Color &c : _colors.colors)
            c = {0, uint8_t((c.r >> 2) + (c.g >> 1) + (c.b >> 2)), 0};

    // One flash at a time. All of this is in the card's 6 bits a channel.
    const MissionState &state = mission.state();
    const auto flash = [this](uint8_t Color::*channel, int strength) {
        const int left = kFullChannel - strength;
        for (Color &c : _colors.colors) {
            const int lit = kFullChannel - (kFullChannel - c.*channel) * left / 64;
            c = {uint8_t(c.r * left / 64), uint8_t(c.g * left / 64), uint8_t(c.b * left / 64)};
            c.*channel = uint8_t(lit);
        }
    };
    if (state.red != 0)
        flash(&Color::r, strengthOf(kReds, state.red));
    else if (state.green != 0)
        flash(&Color::g, strengthOf(kGreens, state.green));
    else if (state.blue != 0)
        flash(&Color::b, strengthOf(kBlues, state.blue));

    const auto widened = [](uint8_t channel) { return uint8_t(channel << 2 | channel >> 4); };
    for (Color &c : _colors.colors)
        c = {widened(c.r), widened(c.g), widened(c.b)};
    _hasNewColors = !std::ranges::equal(
        last, _colors.colors, [](const Color &a, const Color &b) { return a.r == b.r && a.g == b.g && a.b == b.b; });
}

} // namespace reluva::jedi
