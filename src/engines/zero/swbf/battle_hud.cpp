// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/battle_hud.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/text.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr InterfaceColor kWhite{255, 255, 255, 255};
// What's said to everyone, and to one's own side: the readme has their colours.
constexpr InterfaceColor kSaid{255, 255, 0, 255};
constexpr InterfaceColor kTeamSaid{0, 255, 0, 255};
constexpr InterfaceColor kGreen{32, 223, 32, 255}; // 0x7067d8
constexpr InterfaceColor kRed{223, 32, 32, 255};
constexpr InterfaceColor kHeat{0, 152, 255, 255};    // 0x509465
constexpr InterfaceColor kFriend{32, 223, 223, 255}; // 0x7067e8, by 0x7373dc
constexpr InterfaceColor kText{223, 223, 32, 255};

constexpr float kPanelX = 40; // from the screen's side, and
constexpr float kPanelY = 25; // from its top (0x6dc194, 0x6dc304)
constexpr float kPanelTurn = 30;
constexpr float kMessageTime = 10; // seconds (0x5129e3)
constexpr size_t kMessages = 5;    // at once (0x512b20)
constexpr float kMessageLine = 20;
constexpr float kFlash = 0.5f; // seconds
constexpr size_t kMostNames = 64;

// A piece of a panel: where, and which part of its texture (0 to 1).
struct Piece {
    const char *texture;
    float x;
    float y;
    float width;
    float height;
    InterfaceRect part;
};

// The health's, by their right ends (0x6dc320 on).
constexpr Piece kHealthFill{"hud1", -30, 2, 84, 13, {0.1719f, 0.0391f, 0.8281f, 0.1406f}};
constexpr Piece kHealthFrame{"hud1", 0, 0, 118, 33, {0.0547f, 0.1719f, 0.9843f, 0.4297f}};
constexpr Piece kHealthIcon{"hud_health", -6, 4, 24, 24, {0, 0, 1, 1}};
constexpr Piece kSecondFill{"hud1", -59, 18, 48, 12, {0.3047f, 0.7578f, 0.6797f, 0.8516f}};
constexpr Piece kSecondFrame{"hud1", -27, 16, 84, 33, {0.2891f, 0.4453f, 0.9531f, 0.7109f}};
constexpr Piece kVehicleIcon{"hud_vehiclehealth", -35, 20, 24, 24, {0, 0, 1, 1}};
// Who's in each seat (0x6dc30c): a frame, and what's in it if it's taken.
constexpr size_t kMostSeats = 5;
constexpr float kSeatsApart = 7;
constexpr Piece kSeatFrame{"hud2", -89, 35, 11, 10, {0.0156f, 0.3516f, 0.1016f, 0.4297f}};
constexpr Piece kSeatFill{"hud2", -89, 35, 11, 10, {0.0156f, 0.5f, 0.1016f, 0.5781f}};
constexpr Piece kSecondIcon{"", -35, 20, 24, 24, {0, 0, 1, 1}};

// The two weapons', by their left ends (0x6dc198, 0x6dc1e0): the same
// pictures, mirrored. The second's inner places are from its frame's.
struct WeaponPlace {
    Piece frame;
    Piece fill;
    float iconX;
    float iconY;
    float textX;
    float textY;
};
constexpr std::array<WeaponPlace, 2> kWeapons{{
    {{"hud1", 0, 0, 118, 33, {0.9766f, 0.1719f, 0.0551f, 0.4297f}},
     {"hud1", 30, 2, 84, 13, {0.8281f, 0.0391f, 0.1719f, 0.1406f}},
     6,
     3,
     66,
     -3},
    {{"hud1", 27, 16, 84, 33, {0.9453f, 0.4453f, 0.2891f, 0.7031f}},
     {"hud1", 59, 18, 48, 12, {0.6797f, 0.7578f, 0.3047f, 0.8516f}},
     33,
     19,
     75,
     13},
}};

// The reinforcements', from the middle of the screen's top (0x518cc0).
constexpr float kBarScale = 1.7f;
constexpr Piece kBarFrame{"hud2", -59, 0, 118, 19, {0.0391f, 0.0391f, 0.9609f, 0.1875f}};
constexpr float kBarLength = 55;
constexpr float kBarHeight = 4;
constexpr float kBarTop = 0.6875f;
constexpr float kBarBottom = 0.7031f;

InterfaceImage &addPiece(InterfaceObject &to, const Piece &piece, const InterfaceColor &color, bool byRight = false) {
    auto image = std::make_unique<InterfaceImage>();
    image->texture = piece.texture;
    const float left = byRight ? piece.x - piece.width : piece.x;
    image->rect = {left, piece.y, left + piece.width, piece.y + piece.height};
    image->part = piece.part;
    image->color = color;
    return static_cast<InterfaceImage &>(to.add(std::move(image)));
}

// Only the first `share` of it, from the left or the right.
Piece filled(Piece piece, float share, bool fromRight) {
    share = std::clamp(share, 0.0f, 1.0f);
    const float wide = piece.part.right - piece.part.left;
    piece.width *= share;
    if (fromRight)
        piece.part.left = piece.part.right - wide * share;
    else
        piece.part.right = piece.part.left + wide * share;
    return piece;
}

std::u16string wide(const std::string &text) {
    return {text.begin(), text.end()};
}

// Each "%s" in turn is one of these.
std::u16string filledIn(std::u16string text, const std::vector<std::u16string> &with) {
    size_t at = 0;
    for (const std::u16string &each : with) {
        at = text.find(u"%s", at);
        if (at == std::u16string::npos)
            break;
        text.replace(at, 2, each);
        at += each.size();
    }
    return text;
}

// "rep_weap_inf_rifle" as its text's key has it, with its first few breaks points.
std::string pointed(std::string name, int breaks) {
    for (char &c : name)
        if (c == '_' && breaks-- > 0)
            c = '.';
    return name;
}

const char *listOf(Side side) {
    switch (side) {
    case Side::kAlliance:
        return "common.sides.all";
    case Side::kEmpire:
        return "common.sides.imp";
    case Side::kRepublic:
        return "common.sides.rep";
    case Side::kCis:
        return "common.sides.cis";
    default:
        return "common.sides.neu";
    }
}

std::string numbered(const std::string &list, size_t number) {
    return list + (number < 10 ? ".0" : ".") + std::to_string(number);
}

} // namespace

BattleNames::BattleNames(FindText find, const Conquest &conquest, std::string world)
    : _find(std::move(find)), _conquest(conquest), _world(std::move(world)) {
}

std::u16string BattleNames::text(const std::string &key) const {
    return _find(key).value_or(wide(key));
}

std::u16string BattleNames::unit(const std::string &type) const {
    return _find("entity." + pointed(type, 1)).value_or(wide(type)); // 0x45114a
}

std::u16string BattleNames::weapon(const std::string &type) const {
    return _find("weapons." + pointed(type, 2)).value_or(wide(type)); // 0x4e3596
}

bool BattleNames::hasWeapon(const std::string &type) const {
    return _find("weapons." + pointed(type, 2)).has_value();
}

std::u16string BattleNames::side(int team) const {
    return _find(sideKey(team)).value_or(wide(_conquest.team(team).setup->name));
}

std::string BattleNames::sideKey(int team) const {
    const Side side = _conquest.sideOf(team);
    return side == Side::kLocals ? "level." + _world + ".locals" : std::string(listOf(side)) + ".name"; // (0x4fd70f)
}

std::u16string BattleNames::post(int number) const {
    const auto named = _find("level." + _world + "." + _conquest.posts()[size_t(number)].label()); // 0x4f39b9
    return named ? *named : text("common.none");
}

size_t BattleNames::countOf(const std::string &list) const {
    const auto [it, added] = _counts.try_emplace(list, 0);
    while (added && it->second < kMostNames && _find(numbered(list, it->second + 1)))
        ++it->second;
    return it->second;
}

std::u16string BattleNames::soldier(int character) const {
    if (std::u16string name = _people ? _people(character) : std::u16string(); !name.empty())
        return name;
    const Character &who = _conquest.character(character);
    if (who.team > 2)
        return side(who.team);
    // Sides without a list of first names have two letters, and without one of last names three digits (0x4fdbe0).
    const std::string list = listOf(_conquest.sideOf(who.team));
    const auto [first, last] = who.names;
    std::u16string name{char16_t(u'A' + first % 26), char16_t(u'A' + first / 26 % 26)};
    if (const size_t count = countOf(list + ".firstnames"))
        name = text(numbered(list + ".firstnames", first % count + 1));
    if (const size_t count = countOf(list + ".lastnames"))
        return name + u" " + text(numbered(list + ".lastnames", last % count + 1));
    return name + u" " + wide(text::format("%03u", last % 1000));
}

BattleHud::BattleHud(const Catalog &catalog, size_t file, const Battle &battle, const Conquest &conquest,
                     const MissionSetup &setup, const BattleNames &names)
    : _battle(battle), _conquest(conquest), _setup(setup), _names(names), _fonts(catalog, file),
      _map(catalog, battle, conquest, setup, file) {
}

void BattleHud::takeNews(const ConquestEvent &event, int team) {
    const auto tell = [&](const char *key, const std::vector<std::u16string> &with, int whose) {
        const InterfaceColor color = colorOf(_setup, team, whose);
        addMessage(filledIn(_names.text(std::string("game.infomsg.") + key), with), color);
    };
    if (event.kind == ConquestEvent::Kind::kDied) {
        const std::u16string who = _names.soldier(event.character);
        if (event.by == event.character)
            tell("suicide", {who}, event.team);
        else if (event.by < 0)
            tell("died", {who}, event.team);
        else {
            const int by = _conquest.character(event.by).team;
            tell(_battle.areFriends(by, event.team) ? "teamkill" : "killed", {_names.soldier(event.by), who}, by);
        }
    } else if (event.kind == ConquestEvent::Kind::kPost) {
        if (event.change == CommandPost::Change::kCaptured)
            tell("captured", {_names.side(event.team), _names.post(event.post)}, event.team);
        else if (event.change == CommandPost::Change::kLost)
            tell("lost", {_names.side(event.team), _names.post(event.post)}, event.team);
    }
}

void BattleHud::addMessage(std::u16string text, const InterfaceColor &color) {
    _messages.push_back({std::move(text), color, kMessageTime});
    if (_messages.size() > kMessages)
        dropMessage();
}

void BattleHud::tell(const std::u16string &text) {
    addMessage(text, kWhite);
}

void BattleHud::tellSaid(const std::u16string &name, const std::u16string &text, bool toTeam) {
    addMessage(name + u": " + text, toTeam ? kTeamSaid : kSaid);
}

void BattleHud::tellPerson(const std::u16string &name, bool came) {
    addMessage(filledIn(_names.text(came ? "game.infomsg.joined" : "game.infomsg.left"), {name}), kWhite);
}

void BattleHud::dropMessage() {
    _messages.pop_front();
    _scroll = 1;
}

void BattleHud::update(float seconds, int team, int player, const std::vector<BattleEvent> &events,
                       const std::vector<ConquestEvent> &news) {
    _seconds += seconds;
    _map.update(seconds, events);
    for (Message &message : _messages)
        message.left -= seconds;
    while (!_messages.empty() && _messages.front().left <= 0)
        dropMessage();
    _scroll = std::max(0.0f, _scroll - 2 * seconds);
    for (float &hit : _hits)
        hit = std::max(0.0f, hit - seconds);
    _hurt = std::max(0.0f, _hurt - 2 * seconds);
    for (const ConquestEvent &event : news)
        takeNews(event, team);

    const Fighter *self = player < 0 ? nullptr : _conquest.fighterOf(player);
    for (const BattleEvent &event : events) {
        if (!self || event.kind != BattleEvent::Kind::kHurt || event.fighter != self->id)
            continue;
        _hurt = 1;
        const Fighter *by = event.by >= 0 ? _battle.fighter(event.by) : nullptr;
        if (!by || by == self)
            continue;
        const gfx::Vec3 to = minus(by->body.place(), self->body.place());
        const float ahead = dot(to, axisOf(self->body.frame(), 2));
        const float aside = dot(to, axisOf(self->body.frame(), 0));
        // The frame's first axis is to the soldier's left.
        const size_t side = std::abs(ahead) > std::abs(aside) ? (ahead > 0 ? 3 : 1) : (aside > 0 ? 2 : 0);
        _hits[side] = 1;
    }
}

InterfaceText &BattleHud::addText(InterfaceObject &to, const char *font, const std::u16string &text, float x, float y,
                                  const InterfaceColor &color) {
    auto out = std::make_unique<InterfaceText>();
    out->font = _fonts.find(font);
    out->text = text;
    out->color = color;
    out->breaks = InterfaceText::Break::kNone;
    out->order = 0;
    out->setPosition(x, y);
    return static_cast<InterfaceText &>(to.add(std::move(out)));
}

void BattleHud::drawBattle(InterfacePainter &painter, int team) {
    InterfaceAnchor top;
    top.screenX = 0.5f;
    auto &bar = top.add(std::make_unique<InterfaceObject>(InterfaceKind::kContainer));
    bar.matrix[0] = bar.matrix[5] = kBarScale;
    addPiece(bar, kBarFrame, kWhite);
    // The player's own on the left, each shrinking towards the middle.
    const std::array<int, 2> teams{team, team == 1 ? 2 : 1};
    float textTop = 20 * kBarScale;
    for (size_t i = 0; i < teams.size(); ++i) {
        const Team &each = _conquest.team(teams[i]);
        const float share =
            each.initial > 0 ? std::clamp(float(each.reinforcements) / float(each.initial), 0.0f, 1.0f) : 0;
        InterfaceColor color = colorOf(_setup, team, teams[i]);
        // It flashes while they bleed.
        if (each.bleedRate > 0 && std::fmod(_seconds, 0.25f) < 0.125f)
            color = kWhite;
        const bool left = i == 0;
        const float length = kBarLength * share;
        const float u = left ? share * 0.4141f + 0.0781f : 0.9219f - share * 0.4141f;
        const Piece fill{
            "hud2",
            left ? -1 - length : 1,
            1,
            length,
            kBarHeight,
            left ? InterfaceRect{u, kBarTop, 0.0781f, kBarBottom} : InterfaceRect{0.9219f, kBarTop, u, kBarBottom}};
        addPiece(bar, fill, color);
        InterfaceText &count = addText(bar, "gamefont_tiny", wide(std::to_string(std::max(0, each.reinforcements))),
                                       left ? -36 : 4, 4, color);
        count.scaleX = count.scaleY = 0.6f;
        count.boxWidth = 32;
        count.across = left ? InterfaceText::Across::kRight : InterfaceText::Across::kLeft;
        if (each.isCounting && _conquest.winner() == 0) {
            const int whole = std::max(0, int(std::ceil(each.countdown)));
            const bool large = whole <= 20;
            const std::u16string time =
                whole >= 60
                    ? wide(std::to_string(whole / 60) + (whole % 60 < 10 ? ":0" : ":") + std::to_string(whole % 60))
                    : wide(std::to_string(whole));
            InterfaceText &shown =
                addText(top, large ? "gamefont_large" : "gamefont_medium", time, -100, textTop, color);
            shown.boxWidth = 200;
            shown.across = InterfaceText::Across::kCentre;
            textTop += 30;
        }
    }
    painter.add(top);
}

void BattleHud::drawMessages(InterfacePainter &painter) {
    // By the bottom right corner, the oldest at the top (0x51285e, 0x512a84). The original's begin at
    // 0.9 whatever they are, where the last wouldn't be seen: all of them fit here.
    InterfaceAnchor messages;
    messages.screenX = 1;
    messages.screenY = 1;
    float y = (_scroll - float(kMessages)) * kMessageLine;
    for (const Message &message : _messages) {
        InterfaceText &line = addText(messages, "gamefont_tiny", message.text, 0, y, message.color);
        line.across = InterfaceText::Across::kRight;
        line.down = InterfaceText::Down::kBottom;
        y += kMessageLine;
    }
    painter.add(messages);
}

void BattleHud::drawHealth(InterfacePainter &painter, const Fighter &self) const {
    InterfaceAnchor corner;
    corner.screenX = 1;
    auto &panel = corner.add(std::make_unique<InterfaceObject>(InterfaceKind::kContainer));
    panel.rotate(0, -kPanelTurn, 0);
    panel.setPosition(-kPanelX, kPanelY);
    const float share = self.body.health() / std::max(1.0f, self.body.type().maxHealth);
    InterfaceColor color = kRed;
    for (size_t i = 0; i < 3; ++i)
        color[i] = uint8_t(float(color[i]) + (255 - float(color[i])) * _hurt);
    // Each bar is in front of its frame (0x50a5a0).
    addPiece(panel, kHealthFrame, kWhite, true);
    addPiece(panel, filled(kHealthFill, share, true), color, true);
    addPiece(panel, kHealthIcon, kWhite, true);

    if (const Vehicle *in = _battle.vehicleOf(self)) {
        addPiece(panel, kSecondFrame, kWhite, true);
        addPiece(panel, filled(kSecondFill, in->health() / std::max(1.0f, in->type().maxHealth), true), kRed, true);
        addPiece(panel, kVehicleIcon, kWhite, true);
        for (size_t i = 0; i < std::min(in->seats().size(), kMostSeats); ++i) {
            const int rider = in->seats()[i].rider;
            Piece piece = rider < 0 ? kSeatFrame : kSeatFill;
            piece.x += float(i) * kSeatsApart;
            addPiece(panel, piece, rider < 0 ? kWhite : rider == self.id ? kWhite : kFriend);
        }
        painter.add(corner);
        return;
    }
    const Weapon *shield = self.shield();
    const bool jet = self.body.type().jet != SoldierClass::Jet::kNone;
    if (shield || jet) {
        const float left = shield ? shield->shield() / std::max(1.0f, shield->type().shield) : self.body.jetFuel();
        Piece icon = kSecondIcon;
        icon.texture = shield ? "hud_shield_icon" : "hud_jetpack_icon";
        addPiece(panel, kSecondFrame, kWhite, true);
        addPiece(panel, filled(kSecondFill, left, true), kRed, true);
        addPiece(panel, icon, kWhite, true);
    }
    painter.add(corner);
}

void BattleHud::drawWeapon(InterfaceObject &to, const Weapon &weapon, size_t place) {
    const WeaponPlace &at = kWeapons[place];
    const WeaponClass &type = weapon.type();
    addPiece(to, at.frame, kWhite);
    if (weapon.strength() > 0)
        addPiece(to, filled(at.fill, weapon.strength(), false), kGreen);
    else if (!type.hasClip() && type.heatPerShot > 0)
        addPiece(to, filled(at.fill, 1 - weapon.heat(), false),
                 weapon.state() == WeaponState::kOverheat ? kRed : kHeat);
    if (!type.icon.empty()) {
        Piece icon{"", at.iconX, at.iconY, 24, 24, {0, 0, 1, 1}};
        icon.texture = type.icon.c_str();
        addPiece(to, icon, kWhite);
    }
    if (!type.hasClip())
        return;
    const int spare = weapon.clips() * type.rounds;
    // What's in the clip, and how many more: one of them alone in the middle.
    const auto add = [&](const std::u16string &text, float x, bool byRight) {
        InterfaceText &out = addText(to, "gamefont_tiny", text, byRight ? x - 100 : x, at.textY, kText);
        out.boxWidth = byRight ? 100 : 0;
        out.across = byRight ? InterfaceText::Across::kRight : InterfaceText::Across::kLeft;
    };
    if (type.rounds > 1) {
        add(wide(std::to_string(weapon.rounds())), at.textX, true);
        add(u"/", at.textX + 1, false);
        add(wide(std::to_string(spare)), at.textX + 8, false);
    } else {
        add(wide(std::to_string(weapon.rounds() + spare)), at.textX + 18, true);
    }
}

void BattleHud::drawWeapons(InterfacePainter &painter, const Fighter &self) {
    InterfaceAnchor corner;
    auto &panel = corner.add(std::make_unique<InterfaceObject>(InterfaceKind::kContainer));
    panel.rotate(0, kPanelTurn, 0);
    panel.setPosition(kPanelX, kPanelY);
    const Seat *seat = _battle.seatOf(self);
    for (size_t i = 0; i < self.held.size(); ++i) {
        const int held = seat ? seat->held[i] : self.held[i];
        if (held >= 0)
            drawWeapon(panel, seat ? seat->guns[size_t(held)].weapon : self.weapons[size_t(held)].weapon, i);
    }
    if (const Weapon *shown = _battle.heldBy(self))
        addText(panel, "gamefont_tiny", _names.weapon(shown->type().name), 123, 1, kText);
    painter.add(corner);
}

void BattleHud::drawHits(InterfacePainter &painter) {
    constexpr float kLong = 128;
    constexpr float kDeep = 64;
    // At the middle of each of the screen's edges (0x6dcb50).
    constexpr std::array<std::array<float, 2>, 4> kPlaces{{{1, 0.5f}, {0.5f, 1}, {0, 0.5f}, {0.5f, 0}}};
    for (size_t i = 0; i < _hits.size(); ++i) {
        if (_hits[i] <= 0)
            continue;
        const float x = kPlaces[i][0] * painter.width();
        const float y = kPlaces[i][1] * painter.height();
        const bool upright = i % 2 == 0;
        const float across = (upright ? kDeep : kLong) / 2;
        const float down = (upright ? kLong : kDeep) / 2;
        painter.addPicture("hit_indicator", {x - across, y - down, x + across, y + down},
                           {223, 32, 32, uint8_t(255 * _hits[i])});
    }
}

void BattleHud::drawSoldier(InterfacePainter &painter, const Fighter &self, int character, bool zoomed, bool map) {
    const float width = painter.width();
    const float height = painter.height();
    const Weapon *weapon = _battle.heldBy(self);
    if (zoomed && weapon && !weapon->type().scope.empty()) {
        // A quarter of the circle, turned over for each of the others.
        const std::string &scope = weapon->type().scope;
        const float half = height / 2;
        const float left = width / 2 - half;
        const std::array<float, 3> xs{left, left + half, left + height};
        const std::array<float, 3> ys{0, half, height};
        for (size_t x = 0; x < 2; ++x)
            for (size_t y = 0; y < 2; ++y)
                painter.addPicture(
                    scope, {xs[x], ys[y], xs[x + 1], ys[y + 1]}, kWhite,
                    {x == 0 ? 0.0f : 1.0f, y == 0 ? 0.0f : 1.0f, x == 0 ? 1.0f : 0.0f, y == 0 ? 1.0f : 0.0f});
        for (const InterfaceRect &side : {InterfaceRect{0, 0, left, height}, {left + height, 0, width, height}})
            painter.addPicture("white", side, {0, 0, 0, 255});
    } else if (weapon && !weapon->type().reticle.empty()) {
        constexpr float kReticle = 64;
        const float x = width / 2;
        const float y = height / 2;
        painter.addPicture(weapon->type().reticle,
                           {x - kReticle / 2, y - kReticle / 2, x + kReticle / 2, y + kReticle / 2}, kWhite);
    }
    drawHits(painter);
    drawHealth(painter, self);
    drawWeapons(painter, self);
    if (map)
        drawMap(painter, {self.team, character, -1, BattleMap::Size::kCorner});
}

void BattleHud::drawMap(InterfacePainter &painter, const BattleMap::Viewer &viewer) {
    painter.add(_map.draw(viewer));
}

// It comes and goes about half its strength (0x5175f0).
void BattleHud::drawOutside(InterfacePainter &painter, float seconds) {
    constexpr float kPace = 22.36f; // the root of 500, in radians a second
    InterfaceAnchor middle;
    middle.screenX = middle.screenY = 0.5f;
    InterfaceColor color = kRed;
    color[3] = uint8_t(128 + 126 * maths::cos(kPace * seconds));
    InterfaceText &line =
        addText(middle, "gamefont_large", _names.text("game.tooltips.leaving_battlefield"), 0, 0, color);
    line.across = InterfaceText::Across::kCentre;
    line.down = InterfaceText::Down::kCentre;
    painter.add(middle);
}

void BattleHud::drawNames(InterfacePainter &painter, const std::vector<Label> &labels, int team) {
    InterfaceAnchor all;
    for (const Label &label : labels) {
        InterfaceText &line =
            addText(all, "gamefont_tiny", label.name, label.x, label.y, colorOf(_setup, team, label.team));
        line.across = InterfaceText::Across::kCentre;
        line.down = InterfaceText::Down::kBottom;
    }
    painter.add(all);
}

void BattleHud::drawVote(InterfacePainter &painter, const std::u16string &name, int yes, int seconds) {
    std::u16string text = filledIn(_names.text("game.infomsg.bootplayer"), {name});
    for (const int number : {yes, seconds})
        if (const size_t at = text.find(u"%d"); at != std::u16string::npos)
            text.replace(at, 2, wide(std::to_string(number)));
    InterfaceAnchor all;
    constexpr int kSoon = 15;
    addText(all, "gamefont_small", text, 20, 100, seconds > kSoon ? kWhite : kRed); // (0x506490)
    painter.add(all);
}

void BattleHud::drawTyping(InterfacePainter &painter, const std::u16string &text, bool toTeam) {
    InterfaceAnchor all;
    all.screenY = 0.75f;
    const std::u16string cursor = std::fmod(_seconds, 1.0f) < 0.5f ? u"_" : u"";
    addText(all, "gamefont_small",
            _names.text(toTeam ? "ifs.controls.teamchat" : "ifs.controls.chat") + u": " + text + cursor, 20, 0,
            toTeam ? kTeamSaid : kSaid);
    painter.add(all);
}

void BattleHud::drawWaiting(InterfacePainter &painter, const std::u16string &text) {
    InterfaceAnchor middle;
    middle.screenX = middle.screenY = 0.5f;
    InterfaceColor color = kWhite;
    color[3] = uint8_t(255 * (1 - std::abs(2 * std::fmod(_seconds, 1.0f) - 1))); // (0x55bb7c)
    InterfaceText &line = addText(middle, "gamefont_small", text, 0, 0, color);
    line.across = InterfaceText::Across::kCentre;
    line.down = InterfaceText::Down::kCentre;
    painter.add(middle);
}

void BattleHud::drawResult(InterfacePainter &painter, bool won) {
    constexpr float kWidth = 512;
    constexpr float kHeight = 128;
    const float x = (painter.width() - kWidth) / 2;
    const float y = (painter.height() - kHeight) / 2;
    painter.addPicture("ig_victory_defeat", {x, y, x + kWidth, y + kHeight}, kWhite,
                       {0, won ? 0 : 0.5f, 1, won ? 0.5f : 1});
}

} // namespace reluva::zero::swbf
