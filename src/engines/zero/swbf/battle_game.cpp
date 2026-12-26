// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/battle_game.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/swbf/mission_script.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr float kNear = 0.1f;
constexpr float kFar = 6000;
constexpr float kArmsNear = 0.02f;
constexpr float kArmsFar = 20;
constexpr float kLook = 0.0005f; // radians for the mouse's own unit, times the profile's speed
constexpr float kShotFov = 1.134464f;

constexpr float kDeadFor = 4;   // seconds before the player chooses again
constexpr float kResultFor = 7; // seconds the result shows, and the battle goes on (0x507630)
constexpr float kStatsFor = 20; // seconds everybody has for how it went, before the session's next battle
constexpr size_t kMapName = 4;  // "nab1c" is a mission on "nab1"
constexpr const char *kPauseMenu = "ifs_pausemenu";
constexpr const char *kStatsScreen = "ifs_teamstats";
constexpr uint32_t kWaitingText = 0xcf273b03; // "WAITING FOR PLAYERS ..."; its key's name isn't known
constexpr size_t kLongestLine = 100;          // bytes a player can say at once

// Missions are named for the side that attacks: the Republic and the CIS
// have the one war, the Alliance and the Empire the other.
Era eraOf(const std::string &mission) {
    const char side = mission.size() > kMapName ? mission[kMapName] : 'c';
    return side == 'c' || side == 'r' ? Era::kCloneWars : Era::kCivilWar;
}

// How far up and down is seen, where a fourth less than across is (0x619f30).
float upAndDown(float across) {
    return 2 * maths::atan(maths::tan(across / 2) * float(kShellHeight) / float(kShellWidth));
}

// Turns a vector as a quaternion does, w first.
gfx::Vec3 turnedBy(const std::array<float, 4> &q, const gfx::Vec3 &v) {
    const gfx::Vec3 axis{q[1], q[2], q[3]};
    const gfx::Vec3 twice = times(cross(axis, v), 2);
    return plus(along(v, twice, q[0]), cross(axis, twice));
}

// The control an event is of a key or button.
ControlCode controlOf(const Event &event) {
    switch (event.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp:
        return controlOfKey(event.key);
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        return controlOfButton(event.button);
    default:
        return kNoControl;
    }
}

std::string fileName(const Catalog &catalog, size_t file) {
    return fs::toLower(std::filesystem::path(catalog.files()[file]).stem().string());
}

} // namespace

void HeldControls::press(ControlCode code) {
    if (code == kNoControl)
        return;
    std::erase(_held, code);
    _held.push_back(code);
    _pressed.push_back(code);
}

void HeldControls::clear() {
    _held.clear();
    _pressed.clear();
}

bool HeldControls::isIn(const std::vector<ControlCode> &codes, const Profile &profile, Action action) const {
    const std::array<ControlCode, 2> &keys = profile.keys[size_t(_mode)][size_t(action)];
    return std::any_of(codes.begin(), codes.end(),
                       [&](ControlCode code) { return code == keys[0] || code == keys[1]; });
}

BattleGame::BattleGame(gfx::Renderer3D &renderer, const Catalog &catalog, Shell &shell, Mission mission, uint32_t seed,
                       Session *session)
    : _renderer(renderer), _catalog(catalog), _shell(shell), _mission(std::move(mission)), _scene(renderer, catalog),
      _painter(renderer, _scene.assets(), catalog, 0), _session(session), _random(seed) {
    if (session)
        _start = session->battle();
}

BattleGame::~BattleGame() {
    end();
}

Error BattleGame::start() {
    _mission.map = fs::toLower(_mission.map);
    if (Error err = readMission(_catalog, _mission.map, _setup))
        return err;
    // Campaigns and Galactic Conquest have only the heroes they give (0x4f69d0).
    const ShellState &shell = _shell.state();
    const bool wanted = _start ? _start->rules.heroes : shell.players[0].heroes;
    const bool heroes = wanted && !shell.historicalRules && !shell.conquestRules;
    for (const size_t number : {1u, 2u}) {
        TeamSetup &team = _setup.teams[number];
        if (shell.conquestRules)
            team.bonuses |= shell.bonuses[number - 1];
        if (heroes || team.has(Bonus::kHero))
            team.bringHero();
    }
    const std::string map = _mission.map.substr(0, kMapName);
    const std::vector<size_t> files = mapFiles(_catalog);
    const auto it =
        std::find_if(files.begin(), files.end(), [&](size_t file) { return fileName(_catalog, file) == map; });
    if (it == files.end())
        return Error::fail("There's no map " + map);
    _file = *it;
    if (Error err = _scene.load(_file, true))
        return err;
    if (Error err = _field.load(_catalog, _file))
        return err;
    _scene.air().setBirds(_setup.birds, _setup.birdSize, _setup.birdsLowest);
    if (learnMapSounds(_shell.sounds(), _catalog, _shell.state().data, map, eraOf(_mission.map)))
        _mapSounds = std::make_unique<MapSounds>(_shell.sounds(), mapSoundsOf(_scene.world(), _catalog, _file));
    _team = _mission.side == 2 ? 2 : 1;
    _firstPerson = _shell.state().players[0].firstPerson;
    return begin();
}

Error BattleGame::begin() {
    end();
    Engagement::Rules rules;
    if (_start) {
        rules.seed = _start->seed;
        rules.friendlyFire = _start->rules.teamDamage ? 1 : 0; // (0x44ee00)
        rules.mostComputers = _start->rules.computers;
    } else {
        rules.seed = _random();
        rules.friendlyFire = float(_shell.state().players[0].friendlyFire) * 0.01f;
    }
    // People can be on either side of a session's battle, so neither's computers are the better.
    rules.skills = _skills ? *_skills : skillsOf(_setup, difficulty(), _start ? 0 : _team);
    _fight = std::make_unique<Fight>();
    Fight &fight = *_fight;
    fight.engagement = std::make_unique<Engagement>(_catalog, _field, _setup, _file, rules);
    Engagement &engagement = *fight.engagement;
    engagement.setHelp(_help);
    if (_session)
        fight.shared = std::make_unique<SharedBattle>(*_session, engagement, _field.world());
    fight.scene = std::make_unique<BattleScene>(_renderer, _catalog, _scene.assets(), _file);
    for (const MapScene::Attached &attached : _scene.effects())
        fight.scene->startEffect(attached.effect, attached.place);
    fight.holograms = std::make_unique<PostHolograms>(_catalog, _scene.assets(), engagement.conquest(), _setup, _file);
    fight.sounds =
        std::make_unique<BattleSounds>(_shell.sounds(), _catalog, _field, _file,
                                       foleyOf(_catalog, _mission.map.substr(0, kMapName), eraOf(_mission.map)));
    fight.voices = std::make_unique<BattleVoices>(_shell.sounds(), engagement.conquest());
    fight.names = std::make_unique<BattleNames>([this](const std::string &key) { return _shell.state().find(key); },
                                                engagement.conquest(), worldNameOf(_catalog, _file));
    fight.hud =
        std::make_unique<BattleHud>(_catalog, _file, engagement.battle(), engagement.conquest(), _setup, *fight.names);
    fight.hud->setEasy(difficulty() == Difficulty::kEasy);
    fight.spawn = std::make_unique<SpawnScreen>(_shell, engagement.book(), engagement.conquest(), engagement.fixtures(),
                                                _setup, *fight.names, _file);
    for (const size_t side : {0u, 1u})
        _shell.state().teamNames[side] = fight.names->sideKey(int(side) + 1);
    if (fight.shared)
        fight.names->setPeople([this](int character) { return toUtf16(_fight->shared->nameOf(character)); });
    _person = _session ? -1 : engagement.addPerson(_team);
    _player = _person < 0 ? -1 : engagement.person(_person).character;
    _self = -1;
    _orders = {};
    _told = false;
    if (!_session && _person < 0)
        return Error::fail(_mission.map + " has no soldiers");
    if (!_setup.cameras.empty())
        _shot = _setup.cameras[random::below(_random, _setup.cameras.size())];
    enter(_session ? Stage::kWatching : Stage::kChoosing);
    return Error::success();
}

void BattleGame::end() {
    if (!_fight)
        return;
    // These are of the battle, and go before it.
    _fight->spawn.reset();
    _fight->hud.reset();
    _fight->voices.reset();
    _fight->sounds.reset();
    _fight->scene.reset();
    _fight->shared.reset();
    _fight.reset();
}

Difficulty BattleGame::difficulty() const {
    const int level = _start ? _start->rules.difficulty : _shell.state().players[0].difficulty;
    return Difficulty(std::clamp(level, 1, 3) - 1);
}

Fighter *BattleGame::self() {
    return _self >= 0 ? battle().fighter(_self) : nullptr;
}

const SoldierCamera &BattleGame::camera() const {
    if (_fight->shared && _fight->shared->ahead())
        return _fight->shared->ahead()->camera;
    return _fight->engagement->person(_person).camera;
}

bool BattleGame::turnsByMouse() const {
    return !_paused && !_typing && (_stage == Stage::kPlaying || _stage == Stage::kDead || _stage == Stage::kOver);
}

void BattleGame::enter(Stage stage) {
    if (_paused)
        resume();
    _stage = stage;
    _stageTime = 0;
    _held.clear();
    _turn = _look = 0;
    _orders.ready = false;
    const ShellState &state = _shell.state();
    const bool canSwitch =
        _start ? !_start->rules.autoAssign : state.canSwitchSides && !state.conquestRules; // (0x51a113)
    if (stage == Stage::kChoosing)
        _fight->spawn->open(_team, canSwitch);
    else
        _fight->spawn->close();
}

void BattleGame::pause() {
    _paused = true;
    _typing.reset();
    _held.clear();
    _shell.screens().push(kPauseMenu);
    _shell.state().cursor = true;
}

void BattleGame::resume() {
    _paused = false;
    // Whatever's open over it goes too.
    _shell.screens().pop(kPauseMenu);
    _shell.screens().pop();
    _shell.state().cursor = _stage == Stage::kChoosing;
}

void BattleGame::takeRequests() {
    ShellBattle &asked = _shell.state().battle;
    if (std::exchange(asked.resuming, false) && _paused)
        resume();
    const Fighter *fighter = self();
    if (std::exchange(asked.dying, false) && fighter && fighter->body.alive() && _stage == Stage::kPlaying)
        _orders.dying = true;
    _leaving = _leaving || asked.leaving || _shell.isLeaving();
    if (std::exchange(asked.statsDone, false) && _stage == Stage::kStats) {
        if (!_session) {
            _leaving = true;
        } else if (_session->isHost()) {
            _done = true;
        } else {
            _shell.screens().pop(kStatsScreen);
            _shell.screens().pop();
            _shell.state().cursor = false;
            enter(Stage::kWatching);
        }
    }
    if (std::exchange(asked.restarting, false) && !_session) {
        if (_paused)
            resume();
        if (Error err = begin())
            _leaving = true;
    }
}

ShellBattle::Row BattleGame::rowOf(int character) const {
    const Fight &fight = *_fight;
    const Statistics &statistics = fight.engagement->statistics();
    const Character &who = conquest().character(character);
    const CharacterRecord &record = statistics.of(character);
    const auto nameOf = [&](int number) {
        // In a session the player may have another name than their own.
        return number == _player && !_session ? _shell.state().players[0].name : fight.names->soldier(number);
    };
    const auto favorite = [](const CharacterRecord::Times &times, const auto &name) -> ShellBattle::Row::Most {
        const std::string longest = Statistics::favorite(times);
        return longest.empty() ? ShellBattle::Row::Most{}
                               : ShellBattle::Row::Most{name(longest), int(times.at(longest))};
    };
    const auto unit = [&](const std::string &type) { return fight.names->unit(type); };
    // Only weapons that have a name count: not all of the vehicles' do (0x4efd3f).
    CharacterRecord::Times weapons = record.weapons;
    std::erase_if(weapons, [&](const auto &each) { return !fight.names->hasWeapon(each.first); });
    const auto met = [&](int number, int times) {
        return number < 0 ? ShellBattle::Row::Most{} : ShellBattle::Row::Most{nameOf(number), times};
    };
    const int nemesis = statistics.nemesisOf(character);
    const int bait = statistics.baitOf(character);
    return {.name = nameOf(character),
            .team = who.team,
            .player = character == _player,
            .kills = who.points(),
            .deaths = who.deaths,
            .captures = who.captures,
            .teamKills = who.teamKills,
            .headShots = record.headShots,
            .vehicles = record.vehicles,
            .weakKills = record.weakKills,
            .bestStreak = record.bestStreak,
            .bestSpree = record.bestSpree,
            .escapes = record.escapes,
            .longestLife = int(record.longestLife),
            .longestStay = int(record.longestStay),
            .unit = favorite(record.classes, unit),
            .weapon = favorite(weapons, [&](const std::string &type) { return fight.names->weapon(type); }),
            .vehicle = favorite(record.vehicleTimes, unit),
            .nemesis = met(nemesis, nemesis < 0 ? 0 : statistics.of(nemesis).victims[size_t(character)]),
            .bait = met(bait, bait < 0 ? 0 : record.victims[size_t(bait)])};
}

void BattleGame::openStats() {
    ShellState &state = _shell.state();
    state.battle.rows.clear();
    for (int i = 0; i < int(conquest().characters().size()); ++i)
        if (const Character &who = conquest().character(i); who.team <= 2 && !who.gone)
            state.battle.rows.push_back(rowOf(i));
    for (const size_t side : {0u, 1u}) {
        const Side of = conquest().sideOf(int(side) + 1);
        state.battle.icons[side] = iconModelOf(of == Side::kLocals ? Side::kRepublic : of); // (0x41d5b0)
        state.battle.left[side] = std::max(conquest().team(int(side) + 1).reinforcements, 0);
        state.battle.colors[side] = colorOf(_setup, _team, int(side) + 1);
    }
    _shell.screens().push(kStatsScreen);
    state.cursor = true;
}

bool BattleGame::handleTyping(const Event &event) {
    if (!_typing)
        return false;
    if (event.type == EventType::kTextInput) {
        const char skipped = std::exchange(_typing->skips, 0);
        const bool isSkipped = skipped != 0 && fs::toLower(event.text) == std::string(1, skipped);
        if (!isSkipped && _typing->text.size() + std::strlen(event.text) <= kLongestLine)
            _typing->text += event.text;
    } else if (event.type == EventType::kKeyDown && event.key == key::kBackspace) {
        // A letter can be several bytes, all but its first of this kind.
        while (!_typing->text.empty() && (uint8_t(_typing->text.back()) & 0xc0) == 0x80)
            _typing->text.pop_back();
        if (!_typing->text.empty())
            _typing->text.pop_back();
    } else if (event.type == EventType::kKeyDown && (event.key == key::kReturn || event.key == key::kEscape)) {
        if (event.key == key::kReturn && !_typing->text.empty())
            _session->say(_typing->text, _typing->toTeam);
        _typing.reset();
    } else if (event.type == EventType::kKeyDown) {
        _typing->skips = 0;
    } else if (event.type == EventType::kKeyUp) {
        _held.release(controlOfKey(event.key));
    }
    return event.type != EventType::kMouseMove;
}

void BattleGame::handleControl(const Event &event, ControlCode code) {
    using Action = HeldControls::Action;
    if (!_session || code == kNoControl || event.repeat)
        return;
    const Profile &profile = _shell.state().players[0];
    ShellNetwork &net = _shell.state().net;
    const bool down = event.type == EventType::kKeyDown || event.type == EventType::kMouseDown;
    if (_held.isFor(code, profile, Action::kPlayers)) {
        net.listHeld = down;
        if (down && !_paused && _stage != Stage::kStats) {
            net.listOnly = true;
            pause();
        }
        return;
    }
    const bool toTeam = _held.isFor(code, profile, Action::kTeamChat);
    if (!down || _paused || _stage == Stage::kStats || (!toTeam && !_held.isFor(code, profile, Action::kChat)))
        return;
    _held.clear();
    const bool isLetter = event.type == EventType::kKeyDown && event.key > ' ' && event.key < 127;
    _typing = Typing{{}, toTeam, isLetter ? char(event.key) : char(0)};
}

void BattleGame::handle(const Event &event) {
    const bool escape = event.type == EventType::kKeyDown && event.key == key::kEscape && !event.repeat;
    if (handleTyping(event))
        return;
    if (_paused || _stage == Stage::kStats) {
        handleControl(event, controlOf(event));
        _shell.handle(event);
        return;
    }
    if (escape && _stage != Stage::kOver) {
        pause();
        return;
    }
    handleControl(event, controlOf(event));
    if (_stage == Stage::kChoosing) {
        _shell.handle(event);
        _fight->spawn->handle(event, _fight->hud->map());
        return;
    }
    switch (event.type) {
    case EventType::kMouseMove: {
        const Profile &profile = _shell.state().players[0];
        const auto mode = size_t(_held.mode());
        const float speed = kLook * profile.mouseSpeed[mode];
        _turn -= event.moveX * speed;
        _look -= event.moveY * speed * (profile.flipped[mode] ? -1.0f : 1.0f);
        break;
    }
    case EventType::kMouseDown:
        _held.press(controlOfButton(event.button));
        break;
    case EventType::kMouseUp:
        _held.release(controlOfButton(event.button));
        break;
    case EventType::kMouseWheel:
        if (event.wheelY != 0) {
            _held.press(controlOfWheel(event.wheelY > 0));
            _held.release(controlOfWheel(event.wheelY > 0));
        }
        break;
    case EventType::kKeyDown:
        if (!event.repeat)
            _held.press(controlOfKey(event.key));
        break;
    case EventType::kKeyUp:
        _held.release(controlOfKey(event.key));
        break;
    default:
        break;
    }
}

void BattleGame::control(const Fighter &self, float seconds) {
    using Action = HeldControls::Action;
    const Vehicle *in = battle().vehicleOf(self);
    _held.setMode(!in                                             ? HeldControls::Mode::kFoot
                  : in->type().kind == VehicleClass::Kind::kFlyer ? HeldControls::Mode::kFlyer
                                                                  : HeldControls::Mode::kVehicle);
    const Profile &profile = _shell.state().players[0];
    const auto way = [&](Action to, Action from) {
        return float(_held.holds(profile, to)) - float(_held.holds(profile, from));
    };
    const auto next = [&](Action to, Action from) {
        return int(_held.pressed(profile, to)) - int(_held.pressed(profile, from));
    };
    Controls &controls = _orders.controls;
    controls = {};
    controls.forward = way(Action::kForward, Action::kBack);
    controls.strafe = way(Action::kRight, Action::kLeft);
    constexpr float kKeysTurn = 3; // radians a second; what turns more slowly does so as fast as it can
    controls.turn = std::exchange(_turn, 0.0f) + way(Action::kTurnLeft, Action::kTurnRight) * kKeysTurn * seconds;
    controls.look = std::exchange(_look, 0.0f) + way(Action::kLookUp, Action::kLookDown) * kKeysTurn * seconds;
    controls.jump = _held.holds(profile, Action::kJump);
    controls.posture = _held.holds(profile, Action::kPosture);
    controls.fire = _held.holds(profile, Action::kFire);
    controls.fireOther = _held.holds(profile, Action::kFireOther);
    controls.reload = _held.holds(profile, Action::kReload);
    controls.zoom = _held.holds(profile, Action::kZoom);
    controls.use = _held.holds(profile, Action::kUse);
    // The key of the next weapon changes seats in a vehicle.
    (in ? controls.changeSeat : controls.change) = next(Action::kNext, Action::kLast);
    controls.changeOther = next(Action::kNextOther, Action::kLastOther);
    if (_held.pressed(profile, Action::kView))
        _firstPerson = !_firstPerson;
    _orders.firstPerson = _firstPerson;
    if (_held.pressed(profile, Action::kMap))
        _wholeMap = !_wholeMap;
    _held.forget();
}

void BattleGame::takeChoice() {
    SpawnScreen &spawn = *_fight->spawn;
    spawn.update();
    _team = spawn.team();
    _orders.team = _team;
    _orders.unit = spawn.unit();
    _orders.post = spawn.post();
    // Nobody comes while they look at the menu, which the battle doesn't wait for in a session.
    _orders.ready = spawn.isReady() && (!_paused || _shell.state().net.listHeld);
}

void BattleGame::updateStage(float seconds) {
    _stageTime += seconds;
    const Conquest &conquest = this->conquest();
    if (conquest.winner() != 0 && !std::exchange(_told, true)) {
        enter(Stage::kOver);
        return;
    }
    switch (_stage) {
    case Stage::kChoosing:
        takeChoice();
        if (const Fighter *came = conquest.fighterOf(_player)) {
            _self = came->id;
            enter(Stage::kPlaying);
        }
        break;
    case Stage::kPlaying:
        if (!conquest.fighterOf(_player))
            enter(Stage::kDead);
        break;
    case Stage::kDead:
        if (_stageTime > kDeadFor && !_paused)
            enter(Stage::kChoosing);
        break;
    case Stage::kOver:
        if (_stageTime > kResultFor) {
            enter(Stage::kStats);
            openStats();
        }
        break;
    case Stage::kStats:
    case Stage::kWatching:
        break;
    }
}

void BattleGame::tell(const std::string &text) {
    if (_fight)
        _fight->hud->tell(toUtf16(text));
}

// Who's there, what they say, and whose soldier the player is.
void BattleGame::meetOthers() {
    const SharedBattle &shared = *_fight->shared;
    if (_person != shared.person() && shared.person() >= 0) {
        _person = shared.person();
        _player = _fight->engagement->person(_person).character;
        _team = conquest().character(_player).team;
        enter(Stage::kChoosing);
    }
    for (const Session::Said &said : _session->takeSaid()) {
        const std::u16string name = toUtf16(said.name);
        switch (said.kind) {
        case Session::Said::Kind::kChat:
        case Session::Said::Kind::kTeamChat:
            _fight->hud->tellSaid(name, toUtf16(said.text), said.kind == Session::Said::Kind::kTeamChat);
            break;
        case Session::Said::Kind::kJoined:
        case Session::Said::Kind::kLeft:
            _fight->hud->tellPerson(name, said.kind == Session::Said::Kind::kJoined);
            break;
        }
    }
    ShellNetwork &net = _shell.state().net;
    net.players.clear();
    net.colors = {colorOf(_setup, _team, 1), colorOf(_setup, _team, 2)};
    for (const Session::Member &member : _session->members()) {
        const int character = shared.characterOf(member.seat);
        ShellNetwork::Player player{member.seat, member.name, 0, member.ping, 0, member.seat == _session->seat()};
        if (character >= 0) {
            player.team = conquest().character(character).team;
            player.kills = conquest().character(character).points();
            if (auto *host = dynamic_cast<HostSession *>(_session))
                host->setTeam(member.seat, player.team);
        }
        net.players.push_back(std::move(player));
    }
}

void BattleGame::step(float seconds) {
    Fight &fight = *_fight;
    _orders.firstPerson = _firstPerson;
    if (const Fighter *fighter = self())
        control(*fighter, seconds);
    std::vector<BattleEvent> events;
    std::vector<ConquestEvent> news;
    if (fight.shared) {
        fight.shared->update(seconds, _orders);
        events = fight.shared->events();
        news = fight.shared->news();
        if (fight.shared->isBehind())
            return;
        meetOthers();
    } else {
        fight.engagement->orders(_person) = _orders;
        fight.engagement->update(seconds);
        events = fight.engagement->events();
        news = fight.engagement->news();
    }
    _orders.dying = false;
    updateStage(seconds);
    if (fight.shared)
        fight.shared->showAhead();
    float fov = 0;
    fight.scene->update(seconds, battle(), events, view(fov).eye, _self);
    fight.holograms->update(seconds);
    fight.hud->update(seconds, _team, _player, events, news);
    updateAir(seconds);
    updateSounds(seconds, events);
    fight.voices->update(seconds, _team, _player, news);
}

void BattleGame::updateAir(float seconds) {
    float fov = 0;
    const BattleView from = view(fov);
    MapAir &air = _scene.air();
    air.update(seconds, from.eye, from.facing);
    for (const std::string &sound : air.sounds())
        _shell.sounds().play(sound);
    if (!air.look().rain || air.look().rain->splash.empty())
        return;
    // Where rain lands: on the first thing under a place ahead.
    constexpr float kAbove = 100;
    const RainLook &rain = *air.look().rain;
    for (_splashes += rain.splashes * seconds; _splashes >= 1; --_splashes) {
        const float far = std::sqrt(random::unit(_random)) * rain.splashSpread;
        const float side = random::between(_random, -far, far);
        gfx::Vec3 at = along(along(from.eye, from.facing.back, -far), from.facing.right, side);
        at[1] = from.eye[1];
        const gfx::Vec3 high = along(at, {0, 1, 0}, kAbove);
        const gfx::Vec3 low = along(at, {0, 1, 0}, -kAbove);
        const auto hit = _field.world().ray(high, low, Stops::kSoldiers);
        if (hit && !air.isSheltered(hit->point))
            _fight->scene->startEffect(rain.splash, hit->point, hit->normal);
    }
}

void BattleGame::updateSounds(float seconds, const std::vector<BattleEvent> &events) {
    Fight &fight = *_fight;
    for (const auto &fighter : battle().fighters())
        if (const SoldierAnimator::Step foot = fight.scene->stepOf(fighter->id); foot != SoldierAnimator::Step::kNone)
            fight.sounds->step(*fighter, foot == SoldierAnimator::Step::kLeft);
    fight.sounds->update(seconds, battle(), events);
    float fov = 0;
    const BattleView from = view(fov);
    SoundListener listener{from.eye, from.facing.right, {}};
    if (const Fighter *fighter = self(); fighter && _stage != Stage::kChoosing)
        listener.velocity = fighter->body.velocity();
    _shell.sounds().setListener(listener);
    if (_mapSounds)
        _mapSounds->update(listener);
}

void BattleGame::update(float seconds) {
    takeRequests();
    if ((!_paused || _session) && _stage != Stage::kStats && !_leaving && seconds > 0) {
        _seconds += seconds;
        step(seconds);
    } else if (_session && _stage == Stage::kStats && !_leaving) {
        _stageTime += seconds;
        meetOthers();
        _done = _done || (_session->isHost() && _stageTime > kStatsFor);
    }
    _shell.update(seconds);
}

BattleView BattleGame::view(float &fov) {
    const Fighter *fighter = self();
    if (!fighter || _stage == Stage::kChoosing || _stage == Stage::kWatching) {
        fov = kShotFov;
        return {_shot.place,
                {turnedBy(_shot.turn, {1, 0, 0}), turnedBy(_shot.turn, {0, 1, 0}), turnedBy(_shot.turn, {0, 0, 1})},
                -1};
    }
    const SoldierCamera &camera = this->camera();
    fov = camera.fov();
    return {camera.eye(),
            {camera.right(), camera.up(), camera.back()},
            _firstPerson && fighter->body.alive() ? fighter->id : -1};
}

void BattleGame::drawWorld() {
    Fight &fight = *_fight;
    float fov = 0;
    BattleView from = view(fov);
    // Turned a little about each of its axes (0x4406c4).
    if (const float shake = _paused ? 0 : std::max(fight.scene->shake(from.eye), _scene.air().shake()) * 0.1f;
        shake > 0) {
        const float yaw = random::between(_random, -shake, shake);
        const float pitch = random::between(_random, -shake, shake);
        const float roll = random::between(_random, -shake, shake);
        const Facing still = from.facing;
        from.facing.back = unit(along(along(still.back, still.right, yaw), still.up, pitch));
        from.facing.right = unit(cross(along(still.up, still.right, roll), from.facing.back));
        from.facing.up = cross(from.facing.back, from.facing.right);
    }
    const float aspect = float(kShellWidth) / float(kShellHeight);
    const gfx::Mat4 way = gfx::lookAlong(from.eye, times(from.facing.back, -1), from.facing.up);
    _renderer.beginFrame(gfx::multiply(gfx::perspective(upAndDown(fov), aspect, kNear, kFar), way), from.eye,
                         _scene.farColor());
    _scene.setLamps(fight.scene->lamps(from.eye));
    Light near;
    _scene.draw(from.eye, from.facing, {}, _seconds, [&](const Light &light, Pass pass) {
        near = light;
        fight.scene->draw(battle(), from, light, pass);
        fight.holograms->draw(from.eye, _team, light, pass);
    });
    if (from.hidden < 0 || self()->zoom() > 1)
        return;
    _renderer.clearDepth();
    _renderer.setView(gfx::multiply(gfx::perspective(upAndDown(fov), aspect, kArmsNear, kArmsFar), way), from.eye);
    fight.scene->drawArms(battle(), from, near);
}

void BattleGame::drawHud() {
    BattleHud &hud = *_fight->hud;
    if (_stage == Stage::kStats)
        return;
    const Fighter *fighter = self();
    if (_stage == Stage::kPlaying && fighter && fighter->body.alive())
        hud.drawSoldier(_painter, *fighter, _player, _firstPerson && fighter->zoom() > 1, !_wholeMap);
    if (_stage == Stage::kPlaying && conquest().character(_player).outside > 0)
        hud.drawOutside(_painter, conquest().character(_player).outside);
    hud.drawBattle(_painter, _team);
    if (_stage != Stage::kChoosing)
        hud.drawMessages(_painter);
    if (_stage == Stage::kChoosing)
        hud.drawMap(_painter, {_team, _player, _fight->spawn->post(), BattleMap::Size::kChoosing});
    else if (_stage == Stage::kPlaying && _wholeMap)
        hud.drawMap(_painter, {_team, _player, -1, BattleMap::Size::kWhole});
    if (_stage == Stage::kOver && _player >= 0)
        hud.drawResult(_painter, isWon());
    if (_session)
        drawOthers();
}

// The names over people's soldiers: a friend's always, and an enemy's who's aimed at (0x513cc9).
std::vector<BattleHud::Label> BattleGame::labels() {
    constexpr float kOver = 2.1f; // metres above the feet
    constexpr float kLineApart = 0.7f;
    std::vector<BattleHud::Label> out;
    float fov = 0;
    const BattleView from = view(fov);
    const float across = maths::tan(fov / 2);
    const float down = maths::tan(upAndDown(fov) / 2);
    for (const Engagement::Person &person : _fight->engagement->people()) {
        const Fighter *fighter = person.character < 0 ? nullptr : conquest().fighterOf(person.character);
        if (!fighter || person.character == _player)
            continue;
        const gfx::Vec3 to = minus(along(fighter->body.place(), {0, 1, 0}, kOver), from.eye);
        const float far = -dot(to, from.facing.back);
        if (far < kNear)
            continue;
        const float x = dot(to, from.facing.right);
        const float y = dot(to, from.facing.up);
        const int team = conquest().character(person.character).team;
        const bool isAimedAt = std::abs(x) < kLineApart && y > 0 && y < kOver + kLineApart &&
                               !_field.world().ray(from.eye, fighter->body.eye(), Stops::kSoldiers);
        if (!battle().areFriends(team, _team) && !isAimedAt)
            continue;
        out.push_back({_fight->names->soldier(person.character), _painter.width() * (1 + x / (far * across)) / 2,
                       _painter.height() * (1 - y / (far * down)) / 2, team});
    }
    return out;
}

void BattleGame::drawOthers() {
    BattleHud &hud = *_fight->hud;
    if (_start->rules.showNames && _stage != Stage::kChoosing)
        hud.drawNames(_painter, labels(), _team);
    if (const Session::Vote &vote = _session->vote(); vote.seat >= 0)
        for (const Session::Member &member : _session->members())
            if (member.seat == vote.seat)
                hud.drawVote(_painter, toUtf16(member.name), vote.yes, vote.seconds);
    if (_typing)
        hud.drawTyping(_painter, toUtf16(_typing->text), _typing->toTeam);
    if (const auto text = _shell.state().texts.find(kWaitingText);
        text != _shell.state().texts.end() && (_fight->shared->isStill() || (_told && _stage == Stage::kWatching)))
        hud.drawWaiting(_painter, toUtf16(text->second));
}

Error BattleGame::draw() {
    drawWorld();
    _renderer.clearDepth();
    _painter.begin();
    if (!_paused)
        drawHud();
    Error err = _painter.end();
    if (!err)
        err = _shell.drawOver();
    _renderer.endFrame(nullptr);
    return err;
}

} // namespace reluva::zero::swbf
