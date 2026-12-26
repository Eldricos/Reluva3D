// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's Battle page.

#include "engines/zero/pages/viewers.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"
#include "graphics/font.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace reluva::zero {

namespace {

constexpr float kNear = 0.1f;
constexpr float kFar = 6000;
constexpr float kLook = 0.0025f; // radians for the mouse's own unit
constexpr float kApart = 14;
constexpr float kRespawn = 4; // seconds dead
constexpr int kEnemies = 4;

enum : uint32_t { kForward = 1, kBack = 2, kLeft = 4, kRight = 8 };

uint32_t moveKey(uint32_t k) {
    switch (k) {
    case 'w':
        return kForward;
    case 's':
        return kBack;
    case 'a':
        return kLeft;
    case 'd':
        return kRight;
    default:
        return 0;
    }
}

// Whom a side fights.
std::string enemySide(const std::string &type) {
    const std::string side = type.substr(0, 3);
    if (side == "rep")
        return "cis";
    if (side == "cis")
        return "rep";
    return side == "imp" ? "all" : "imp";
}

// How far up and down is seen, where a fourth less than across is (0x619f30).
float upAndDown(float across) {
    return 2 * maths::atan(maths::tan(across / 2) * float(kScreenH) / float(kScreenW));
}

std::string mapName(const Catalog &catalog, size_t file) {
    return fs::toLower(std::filesystem::path(catalog.files()[file]).stem().string());
}

} // namespace

BattlePage::BattlePage(ViewerContext &ctx) : Page(ctx), _maps(mapFiles(ctx.catalog)) {
    for (const CatalogEntry *entry : entriesOf(tag("entc"))) {
        LoadedChunk loaded;
        ObjectClass type;
        if (!fs::toLower(ctx.catalog.files()[entry->file]).starts_with("side") || ctx.catalog.load(*entry, loaded) ||
            readClass(loaded.chunk(), type))
            continue;
        const std::string base = fs::toLower(type.base);
        if (base == "soldier" || base == "walkerdroid")
            _classes.push_back({fs::toLower(entry->name), entry->file});
    }
    pick("rep_inf_clone_trooper", "nab1");
}

void BattlePage::pick(const std::string &type, const std::string &map) {
    for (size_t i = 0; i < _maps.size(); ++i)
        if (mapName(_ctx.catalog, _maps[i]) == map)
            _map = i;
    for (size_t i = 0; i < _classes.size(); ++i)
        if (_classes[i].name == type)
            _index = i;
    if (_scene)
        loadMap();
}

void BattlePage::activate() {
    _held = {};
    _keys = 0;
    if (Error err = _ctx.sys.init3D(kScreenW, kScreenH, _renderer)) {
        _renderer = nullptr;
        use2D();
        font::drawText(_ctx.screen, 4, 4, "The Battle page needs 3D drawing: " + err.message, {255, 120, 120});
        return;
    }
    _overlay.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
    _scene = std::make_unique<MapScene>(*_renderer, _ctx.catalog);
    _ctx.sys.setRelativeMouse(true);
    loadMap();
}

void BattlePage::deactivate() {
    if (_scene)
        _ctx.sys.setRelativeMouse(false);
    leaveFight();
    _scene.reset();
    _renderer = nullptr;
}

// The sounds and pictures go before the battle they're of.
void BattlePage::leaveFight() {
    if (_fight) {
        _fight->sounds.reset();
        _fight->scene.reset();
    }
    _fight.reset();
    _player.reset();
}

void BattlePage::loadMap() {
    leaveFight();
    _error = _scene->load(_maps[_map]).message;
    if (Error err = _field.load(_ctx.catalog, _maps[_map]); err && _error.empty())
        _error = err.message;
    show();
}

void BattlePage::show() {
    if (_scene)
        startFight();
}

void BattlePage::startFight() {
    leaveFight();
    const Entry &entry = _classes[_index];
    const size_t file = _maps[_map];
    setTitle(entry.name);
    const std::optional<StartPlace> start = _field.start(kApart);
    if (!start) {
        _error = "no open ground near a command post";
        return;
    }
    _fight = std::make_unique<Fight>(_ctx.catalog);
    Fight &fight = *_fight;
    fight.battle = std::make_unique<Battle>(fight.book, _field.world(), 1);
    fight.battle->setWater(_field.water());
    fight.self = fight.battle->spawn(entry.name, entry.file, 1, start->place, start->yaw);
    Fighter *self = fight.battle->fighter(fight.self);
    if (!self) {
        _error = "no class " + entry.name;
        _fight.reset();
        return;
    }
    self->player = true;

    const std::string side = enemySide(entry.name);
    const gfx::Vec3 ahead = axisOf(self->body.frame(), 2);
    const gfx::Vec3 across = axisOf(self->body.frame(), 0);
    for (const Entry &other : _classes) {
        const size_t count = fight.enemies.size();
        if (count == kEnemies)
            break;
        if (!other.name.starts_with(side + "_inf"))
            continue;
        const float aside = (float(count) - float(kEnemies - 1) / 2) * 2.5f;
        const gfx::Vec3 place = along(along(start->place, ahead, kApart), across, aside);
        const auto ground = _field.openGround(place, 1);
        const int id = fight.battle->spawn(other.name, other.file, 2, ground ? ground->place : place,
                                           start->yaw + std::numbers::pi_v<float>);
        if (id >= 0)
            fight.enemies.push_back(id);
    }

    fight.scene = std::make_unique<BattleScene>(*_renderer, _ctx.catalog, _scene->assets(), file);
    _player = std::make_unique<SoundPlayer>(_ctx.mixer);
    const bool clones = entry.name.starts_with("rep") || entry.name.starts_with("cis");
    const std::string map = mapName(_ctx.catalog, file);
    for (const swbf::Era era : {clones ? swbf::Era::kCloneWars : swbf::Era::kCivilWar,
                                clones ? swbf::Era::kCivilWar : swbf::Era::kCloneWars}) {
        if (!swbf::learnMapSounds(*_player, _ctx.catalog, _ctx.data, map, era))
            continue;
        fight.sounds =
            std::make_unique<BattleSounds>(*_player, _ctx.catalog, _field, file, swbf::foleyOf(_ctx.catalog, map, era));
        break;
    }
}

void BattlePage::press(uint32_t key, bool down) {
    const uint32_t move = moveKey(key);
    _keys = down ? _keys | move : _keys & ~move;
    switch (key) {
    case key::kSpace:
        _held.jump = down;
        break;
    case 'c':
        _held.posture = down;
        break;
    case 'r':
        _held.reload = down;
        break;
    case 'z':
        _held.zoom = down;
        break;
    case 'f':
        _held.fire = down;
        break;
    case 'g':
        _held.fireOther = down;
        break;
    default:
        break;
    }
}

void BattlePage::handleEvent(const Event &ev) {
    if (!_scene)
        return;
    if (ev.type == EventType::kMouseMove) {
        _held.turn -= ev.moveX * kLook;
        _held.look -= ev.moveY * kLook;
    } else if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        const bool down = ev.type == EventType::kMouseDown;
        if (ev.button == MouseButton::kLeft)
            _held.fire = down;
        else if (ev.button == MouseButton::kRight)
            _held.fireOther = down;
        else if (ev.button == MouseButton::kMiddle)
            _held.zoom = down;
    } else if (ev.type == EventType::kMouseWheel) {
        _held.change = ev.wheelY > 0 ? 1 : -1;
    } else if (ev.type == EventType::kKeyUp) {
        press(ev.key, false);
    } else if (ev.type == EventType::kKeyDown) {
        press(ev.key, true);
        if (ev.repeat)
            return;
        if (ev.key == 'q')
            _held.change = 1;
        else if (ev.key == 'e')
            _held.changeOther = 1;
        else if (ev.key == 'v')
            _firstPerson = !_firstPerson;
        else if (ev.key == 'h')
            _enemiesShoot = !_enemiesShoot;
        else if (ev.key == 'i')
            _showInfo = !_showInfo;
        else if (ev.key == 'm' && _player)
            _player->setEnabled(!_player->isEnabled());
        else if (ev.key == 'n' || ev.key == 'b') {
            _map = (_map + (ev.key == 'n' ? 1 : _maps.size() - 1)) % _maps.size();
            loadMap();
        } else
            Page::handleEvent(ev);
    }
}

void BattlePage::control(float seconds) {
    Fight &fight = *_fight;
    Fighter &self = *fight.battle->fighter(fight.self);
    const auto way = [&](uint32_t to, uint32_t from) { return float((_keys & to) != 0) - float((_keys & from) != 0); };
    _held.forward = way(kForward, kBack);
    _held.strafe = way(kRight, kLeft);
    self.controls = _held;
    _held.turn = _held.look = 0;
    _held.change = _held.changeOther = 0;
    if (!self.body.alive() && (fight.deadFor += seconds) > kRespawn) {
        ++_deaths;
        startFight();
    }
}

// They stand there, or turn to the player and shoot in bursts.
void BattlePage::controlEnemies(float seconds) {
    Fight &fight = *_fight;
    const Fighter *self = fight.battle->fighter(fight.self);
    for (size_t i = 0; self && i < fight.enemies.size(); ++i) {
        Fighter *enemy = fight.battle->fighter(fight.enemies[i]);
        if (!enemy)
            continue;
        enemy->controls = {};
        if (!_enemiesShoot || !self->body.alive())
            continue;
        const gfx::Vec3 to = minus(self->body.eye(), enemy->body.eye());
        const float yaw = maths::atan2(to[0], to[2]);
        const float pitch = maths::atan2(to[1] - 0.4f, maths::hypot(to[0], to[2]));
        const float most = 3 * seconds;
        enemy->controls.turn =
            std::clamp(std::remainder(yaw - enemy->body.yaw(), 2 * std::numbers::pi_v<float>), -most, most);
        enemy->controls.look = std::clamp(pitch - enemy->body.pitch(), -most, most);
        constexpr float kRound = 3; // seconds from burst to burst
        enemy->controls.fire = std::fmod(_seconds + float(i) * kRound / kEnemies, kRound) < 0.8f;
    }
}

void BattlePage::step(float seconds) {
    control(seconds);
    if (!_fight)
        return;
    controlEnemies(seconds);
    Fight &fight = *_fight;
    Battle &battle = *fight.battle;
    battle.update(seconds);
    const std::vector<BattleEvent> events = battle.takeEvents();
    for (const BattleEvent &event : events)
        _kills += event.kind == BattleEvent::Kind::kDeath && event.by == fight.self && event.fighter != fight.self;
    Fighter &self = *battle.fighter(fight.self);
    const bool inside = _firstPerson && self.body.alive();
    fight.camera.update(seconds, self, _field.world(), inside);
    self.aimFrom = fight.camera.eye();
    fight.scene->update(seconds, battle, events, fight.camera.eye(), fight.self);
    _scene->air().update(seconds, fight.camera.eye(), {fight.camera.right(), fight.camera.up(), fight.camera.back()});
    if (fight.sounds) {
        for (const auto &fighter : battle.fighters())
            if (const SoldierAnimator::Step foot = fight.scene->stepOf(fighter->id);
                foot != SoldierAnimator::Step::kNone)
                fight.sounds->step(*fighter, foot == SoldierAnimator::Step::kLeft);
        fight.sounds->update(seconds, battle, events);
    }
    _player->setListener({fight.camera.eye(), fight.camera.right(), self.body.velocity()});
    _player->update(seconds);
}

void BattlePage::drawBattle() {
    Fight &fight = *_fight;
    const SoldierCamera &camera = fight.camera;
    const Fighter &self = *fight.battle->fighter(fight.self);
    const bool inside = _firstPerson && self.body.alive();
    BattleView view{camera.eye(), {camera.right(), camera.up(), camera.back()}, inside ? fight.self : -1};
    // Turned a little about each of its axes (0x4406c4).
    if (const float shake = fight.scene->shake(view.eye) * 0.1f; shake > 0) {
        const float yaw = random::between(_random, -shake, shake);
        const float pitch = random::between(_random, -shake, shake);
        const float roll = random::between(_random, -shake, shake);
        const Facing still = view.facing;
        view.facing.back = unit(along(along(still.back, still.right, yaw), still.up, pitch));
        view.facing.right = unit(cross(along(still.up, still.right, roll), view.facing.back));
        view.facing.up = cross(view.facing.back, view.facing.right);
    }
    const gfx::Vec3 ahead = times(view.facing.back, -1);
    const float aspect = float(kScreenW) / float(kScreenH);
    const gfx::Mat4 way = gfx::lookAlong(view.eye, ahead, view.facing.up);
    _renderer->beginFrame(gfx::multiply(gfx::perspective(upAndDown(camera.fov()), aspect, kNear, kFar), way), view.eye,
                          _scene->farColor());
    _scene->setLamps(fight.scene->lamps(view.eye));
    Light near;
    _scene->draw(view.eye, view.facing, {}, _seconds, [&](const Light &light, Pass pass) {
        near = light;
        fight.scene->draw(*fight.battle, view, light, pass);
    });
    if (!inside || self.zoom() > 1)
        return;
    constexpr float kArmsNear = 0.02f;
    constexpr float kArmsFar = 20;
    _renderer->clearDepth();
    _renderer->setView(gfx::multiply(gfx::perspective(upAndDown(camera.fov()), aspect, kArmsNear, kArmsFar), way),
                       view.eye);
    fight.scene->drawArms(*fight.battle, view, near);
}

std::vector<std::string> BattlePage::report() const {
    std::vector<std::string> out;
    const Fighter *self = _fight ? _fight->battle->fighter(_fight->self) : nullptr;
    if (!self)
        return out;
    out.push_back(_classes[_index].name + "  (" + std::to_string(_index + 1) + "/" + std::to_string(count()) + ") on " +
                  mapName(_ctx.catalog, _maps[_map]));
    char text[160];
    std::snprintf(text, sizeof text, "health %.0f of %.0f   killed %d, died %d", self->body.health(),
                  self->body.type().maxHealth, _kills, _deaths);
    out.emplace_back(text);
    for (const int held : self->held) {
        if (held < 0)
            continue;
        const Weapon &weapon = self->weapons[size_t(held)].weapon;
        std::snprintf(text, sizeof text, "%s: %d rounds, %d clips, heat %.2f", weapon.type().name.c_str(),
                      weapon.rounds(), weapon.clips(), weapon.heat());
        out.emplace_back(text);
    }
    return out;
}

std::set<std::string> BattlePage::problems() const {
    std::set<std::string> out;
    if (_scene)
        out = _scene->problems();
    if (_fight && _fight->sounds)
        for (const std::string &name : _fight->sounds->unknown())
            out.insert("no sound " + name);
    return out;
}

void BattlePage::drawInfo() {
    std::fill(_overlay.pixels.begin(), _overlay.pixels.end(), 0);
    int y = 4;
    const auto line = [&](const std::string &text, Color color) {
        font::drawText(_overlay, 4, y, text, color);
        y += font::kLineHeight;
    };
    if (!_error.empty())
        line(_error, {255, 120, 120});
    if (!_fight)
        return;
    font::drawText(_overlay, kScreenW / 2 - 3, kScreenH / 2 - 4, "+", {255, 255, 255});
    if (!_showInfo)
        return;
    for (const std::string &text : report())
        line(text, {230, 230, 230});
    constexpr size_t kMostProblems = 8;
    size_t shown = 0;
    for (const std::string &problem : problems())
        if (shown++ < kMostProblems)
            line(problem, {255, 200, 120});
}

void BattlePage::update(uint64_t nowMs) {
    if (!_scene) {
        present();
        return;
    }
    const float seconds = _lastMs ? std::min(0.1f, float(nowMs - _lastMs) / 1000) : 0;
    _lastMs = nowMs;
    _seconds += seconds;
    if (_fight && seconds > 0)
        step(seconds);
    if (_fight)
        drawBattle();
    else
        _renderer->beginFrame(gfx::identity(), {}, {0, 0, 0});
    drawInfo();
    _renderer->endFrame(&_overlay);
}

} // namespace reluva::zero
