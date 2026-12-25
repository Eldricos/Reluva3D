// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/battle_map.h"

#include "common/fs.h"
#include "common/maths.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero::swbf {

namespace {

constexpr InterfaceColor kWhite{255, 255, 255, 255};
constexpr InterfaceColor kFriendColor{32, 223, 32, 255}; // 0x7067d4 on
constexpr InterfaceColor kEnemyColor{223, 32, 32, 255};
constexpr InterfaceColor kNeutralColor{192, 192, 192, 255};
constexpr InterfaceColor kLocalsColor{223, 223, 32, 255};

constexpr float kBeyond = 100;       // metres of the picture past the posts farthest out (0x512510)
constexpr float kAroundPlayer = 125; // metres from them to its edge, standing (0x511f3c)
constexpr float kSlow = 10;          // metres a second up to which it's that,
constexpr float kFast = 100;         // and at which it's twice as far
constexpr uint8_t kPictureAlpha = 128;
constexpr float kIcon = 8; // pixels, before a class's own scale (0x695dd0)
constexpr float kPlayerIcon = 16;
constexpr float kSlice = 1; // pixels of a round picture's slices
constexpr float kShows = 1; // seconds a shot gives an enemy away

struct Layout {
    float across; // pixels
    float x;      // of its middle, from
    float y;
    float screenX; // here
    float screenY;
};
// By BattleMap::Size (0x6dc658, 0x67c6b0).
constexpr Layout kLayouts[] = {{112, 56, -56, 0, 1}, {360, 0, 0, 0.5f, 0.5f}, {328, -128, 0, 1, 0.5f}};

InterfaceImage &addImage(InterfaceObject &to, const std::string &texture, const InterfaceRect &rect,
                         const InterfaceRect &part, const InterfaceColor &color) {
    auto image = std::make_unique<InterfaceImage>();
    image->texture = texture;
    image->rect = rect;
    image->part = part;
    image->color = color;
    return static_cast<InterfaceImage &>(to.add(std::move(image)));
}

} // namespace

InterfaceColor colorOf(const MissionSetup &setup, int viewer, int team) {
    if (setup.teams[size_t(team)].side == Side::kLocals)
        return kLocalsColor;
    switch (setup.teams[size_t(viewer)].relations[size_t(team)]) {
    case Relation::kFriend:
        return kFriendColor;
    case Relation::kEnemy:
        return kEnemyColor;
    case Relation::kNeutral:
        break;
    }
    return kNeutralColor;
}

std::string worldNameOf(const Catalog &catalog, size_t file) {
    std::string first;
    for (const CatalogEntry &entry : catalog.entries()) {
        if (entry.tag != tag("wrld") || entry.file != file)
            continue;
        const std::string name = fs::toLower(entry.name);
        const CatalogEntry *picture = catalog.find(tag("tex_"), name + "_map", file);
        if (picture && picture->file == file)
            return name;
        if (first.empty())
            first = name;
    }
    return first;
}

BattleMap::BattleMap(const Catalog &catalog, const Battle &battle, const Conquest &conquest, const MissionSetup &setup,
                     size_t file)
    : _battle(battle), _conquest(conquest), _setup(setup), _picture(worldNameOf(catalog, file) + "_map") {
    // The picture is of the square around the posts.
    std::array<float, 2> least{};
    std::array<float, 2> most{};
    bool any = false;
    for (const CommandPost &post : conquest.posts()) {
        if (post.isGone())
            continue;
        const std::array<float, 2> at{post.place()[12], post.place()[14]};
        for (size_t i = 0; i < 2; ++i) {
            least[i] = any ? std::min(least[i], at[i]) : at[i];
            most[i] = any ? std::max(most[i], at[i]) : at[i];
        }
        any = true;
    }
    _world = {(least[0] + most[0]) / 2, (least[1] + most[1]) / 2,
              std::max(most[0] - least[0], most[1] - least[1]) / 2 + kBeyond};
}

void BattleMap::update(float seconds, const std::vector<BattleEvent> &events) {
    _seconds += seconds;
    for (float &left : _shot)
        left -= seconds;
    for (const BattleEvent &event : events) {
        if (event.kind != BattleEvent::Kind::kWeapon || event.weaponEvent != WeaponEvent::kShot || event.fighter < 0)
            continue;
        if (size_t(event.fighter) >= _shot.size())
            _shot.resize(size_t(event.fighter) + 1);
        _shot[size_t(event.fighter)] = kShows;
    }
}

std::array<float, 2> BattleMap::placeOn(const Window &window, const gfx::Vec3 &at) const {
    const float scale = window.across / 2 / window.half;
    return {(at[0] - window.x) * scale, (at[2] - window.z) * scale};
}

void BattleMap::addPicture(InterfaceObject &to, const Window &window) const {
    const float edge = window.across / 2;
    const float slice = window.round ? kSlice : window.across;
    const float share = window.half / _world[2] / 2; // of the picture, to its edge
    const float u = (window.x - _world[0]) / _world[2] / 2 + 0.5f;
    const float v = (window.z - _world[1]) / _world[2] / 2 + 0.5f;
    for (float y = -edge; y < edge; y += slice) {
        const float middle = y + slice / 2;
        const float x = window.round ? std::sqrt(std::max(0.0f, edge * edge - middle * middle)) : edge;
        addImage(to, _picture, {-x, y, x, y + slice},
                 {u - x / edge * share, v + y / edge * share, u + x / edge * share, v + (y + slice) / edge * share},
                 {255, 255, 255, kPictureAlpha});
    }
}

void BattleMap::addIcon(InterfaceObject &to, const std::string &texture, const std::array<float, 2> &at, float size,
                        const InterfaceColor &color, const std::optional<gfx::Vec3> &facing) const {
    InterfaceImage &icon = addImage(to, texture, {-size / 2, -size / 2, size / 2, size / 2}, {0, 0, 1, 1}, color);
    icon.order = 0;
    if (facing) {
        const float length = std::max(0.001f, maths::hypot((*facing)[0], (*facing)[2]));
        const float s = (*facing)[0] / length;
        const float c = -(*facing)[2] / length;
        icon.matrix[0] = icon.matrix[5] = c;
        icon.matrix[1] = s;
        icon.matrix[4] = -s;
    }
    icon.setPosition(at[0], at[1]);
}

// (0x5114a1)
uint8_t BattleMap::alphaOf(const Viewer &viewer, int team, float left) const {
    constexpr uint8_t kWhole = 255;
    // A jammed side doesn't even see its own.
    for (const int by : {1, 2})
        if (_setup.teams[size_t(by)].has(Bonus::kSensorJam))
            return by == viewer.team ? kWhole : 0;
    // All those left of a side without reinforcements show too.
    const Team &theirs = _conquest.team(team);
    if (!_battle.areEnemies(viewer.team, team) || _isEasy || theirs.reinforcements <= theirs.living)
        return kWhole;
    return uint8_t(255 * std::clamp(left / kShows, 0.0f, 1.0f));
}

void BattleMap::addSoldiers(InterfaceObject &to, const Window &window, const Viewer &viewer) const {
    for (const auto &fighter : _battle.fighters()) {
        const std::string &texture = fighter->body.type().mapIcon;
        const bool own = viewer.character >= 0 && _conquest.fighterOf(viewer.character) == fighter.get();
        if (texture.empty() || !fighter->body.alive() || (fighter->vehicle >= 0 && !own))
            continue;
        const float left = size_t(fighter->id) < _shot.size() ? _shot[size_t(fighter->id)] : 0;
        const uint8_t alpha = own ? 255 : alphaOf(viewer, fighter->team, left);
        if (alpha == 0)
            continue;
        const std::array<float, 2> at = placeOn(window, fighter->body.place());
        const float edge = window.across / 2;
        if (window.round && at[0] * at[0] + at[1] * at[1] > edge * edge)
            continue;
        InterfaceColor color = own ? kWhite : colorOf(_setup, viewer.team, fighter->team);
        color[3] = std::min(color[3], alpha);
        addIcon(to, own ? "player_icon" : texture, at, own ? kPlayerIcon : kIcon * fighter->body.type().mapScale, color,
                axisOf(fighter->body.frame(), 2));
    }
}

void BattleMap::addVehicles(InterfaceObject &to, const Window &window, const Viewer &viewer) const {
    for (const auto &vehicle : _battle.vehicles()) {
        const VehicleClass &type = vehicle->type();
        if (type.mapIcon.empty() || !vehicle->alive())
            continue;
        float left = 0;
        for (const Seat &seat : vehicle->seats())
            if (seat.rider >= 0 && size_t(seat.rider) < _shot.size())
                left = std::max(left, _shot[size_t(seat.rider)]);
        const uint8_t alpha = alphaOf(viewer, vehicle->team, left);
        if (alpha == 0)
            continue;
        const std::array<float, 2> at = placeOn(window, vehicle->place());
        const float edge = window.across / 2;
        if (window.round && at[0] * at[0] + at[1] * at[1] > edge * edge)
            continue;
        InterfaceColor color = vehicle->isEmpty() ? kNeutralColor : colorOf(_setup, viewer.team, vehicle->team);
        color[3] = std::min(color[3], alpha);
        addIcon(to, type.mapIcon, at, kIcon * type.mapScale, color, axisOf(vehicle->frame(), 2));
    }
}

void BattleMap::addPosts(InterfaceObject &to, const Window &window, const Viewer &viewer) const {
    const float edge = window.across / 2;
    for (size_t i = 0; i < _conquest.posts().size(); ++i) {
        const CommandPost &post = _conquest.posts()[i];
        if (post.isGone())
            continue;
        std::array<float, 2> at = placeOn(window, originOf(post.place()));
        // Those beyond it are at its edge, the way to them.
        const float far = maths::hypot(at[0], at[1]);
        if (window.round && far > edge)
            for (float &way : at)
                way *= edge / far;
        InterfaceColor color = colorOf(_setup, viewer.team, post.team());
        if (post.team() == 0)
            color = kNeutralColor;
        // It blinks in the colour of who takes it (0x511a3e).
        const bool changing = post.taken() > 0 || post.lost() > 0;
        if (changing && std::fmod(_seconds, 0.25f) < 0.125f)
            color = post.taker() != 0 ? colorOf(_setup, viewer.team, post.taker()) : kNeutralColor;
        const std::string texture = post.setup().value("MapTexture");
        const std::string scale = post.setup().value("MapScale");
        const float size = kIcon * (scale.empty() ? 1 : std::strtof(scale.c_str(), nullptr));
        addIcon(to, texture.empty() ? "hud_flag_icon" : texture, at, size, color);
        if (int(i) == viewer.post)
            addIcon(to, "hud_icon_flash", at, size * (1.5f + 0.25f * std::fmod(_seconds * 2, 1.0f)), kWhite);
    }
}

const InterfaceObject &BattleMap::draw(const Viewer &viewer) {
    const Layout &layout = kLayouts[size_t(viewer.size)];
    _anchor = std::make_unique<InterfaceAnchor>();
    _anchor->screenX = layout.screenX;
    _anchor->screenY = layout.screenY;
    auto &turned = _anchor->add(std::make_unique<InterfaceObject>(InterfaceKind::kContainer));
    _turned = &turned;
    turned.setPosition(layout.x, layout.y);

    _window = {_world[0], _world[1], _world[2], layout.across, true};
    const Fighter *self = viewer.character >= 0 ? _conquest.fighterOf(viewer.character) : nullptr;
    if (viewer.size == Size::kCorner && self) {
        const gfx::Vec3 &way = self->body.velocity();
        const float speed = maths::hypot(way[0], way[2]);
        const float share = std::clamp((speed - kSlow) / (kFast - kSlow), 0.0f, 1.0f);
        _window.x = self->body.place()[0];
        _window.z = self->body.place()[2];
        _window.half = kAroundPlayer * (1 + share);
        // Turned so that the way the player faces is up.
        const gfx::Vec3 ahead = axisOf(self->body.frame(), 2);
        turned.matrix[0] = turned.matrix[5] = -ahead[2];
        turned.matrix[1] = -ahead[0];
        turned.matrix[4] = ahead[0];
    }
    addPicture(turned, _window);
    addVehicles(turned, _window, viewer);
    addSoldiers(turned, _window, viewer);
    addPosts(turned, _window, viewer);
    return *_anchor;
}

int BattleMap::postAt(float x, float y, float width, float height) const {
    if (!_turned)
        return -1;
    const auto at = onPlane(*_turned, x, y, width, height);
    if (!at)
        return -1;
    int best = -1;
    float nearest = 2 * kIcon;
    for (size_t i = 0; i < _conquest.posts().size(); ++i) {
        const std::array<float, 2> post = placeOn(_window, originOf(_conquest.posts()[i].place()));
        const float far = maths::hypot((*at)[0] - post[0], (*at)[1] - post[1]);
        if (far < nearest && !_conquest.posts()[i].isGone()) {
            nearest = far;
            best = int(i);
        }
    }
    return best;
}

} // namespace reluva::zero::swbf
