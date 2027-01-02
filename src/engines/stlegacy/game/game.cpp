// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/game.h"

#include "common/detection.h"
#include "common/text.h"
#include "common/xml.h"
#include "emulation/x86/cpu.h"
#include "engines/stlegacy/detection.h"
#include "engines/stlegacy/formats/config.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <tuple>
#include <utility>

namespace reluva::stlegacy {

std::optional<std::string> firstCampaignMission(const GameFiles &files) {
    const std::optional<std::string> path = files.find("campaign/Legacy/Legacy.xml");
    std::vector<uint8_t> bytes;
    if (!path || files.read(*path, bytes))
        return std::nullopt;
    xml::Document doc;
    xml::ReadOptions options;
    options.defaultEncoding = "windows-1252";
    if (xml::read(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), doc, options))
        return std::nullopt;
    for (const xml::Element &e : doc.root.children)
        if (const std::string *file = e.attribute("file"))
            return *file;
    return std::nullopt;
}

bool giveTracedInput(Game &game, std::string_view input) {
    const std::vector<std::string> words = text::split(input, ' ');
    if (words.size() == 3 && words[0] == "key" && (words[2] == "down" || words[2] == "up")) {
        const uint32_t code = keyMapKey(words[1]);
        if (!code)
            return false;
        game.setKey(code, words[2] == "down");
        return true;
    }
    if (words.size() == 2 && words[0] == "button" && (words[1] == "down" || words[1] == "up")) {
        game.button(words[1] == "down");
        return true;
    }
    if (words.size() == 2 && words[0] == "move") {
        const std::vector<std::string> xy = text::split(words[1], ',');
        int x = 0;
        int y = 0;
        if (xy.size() != 2 || std::from_chars(xy[0].data(), xy[0].data() + xy[0].size(), x).ec != std::errc() ||
            std::from_chars(xy[1].data(), xy[1].data() + xy[1].size(), y).ec != std::errc())
            return false;
        game.pointer(float(x), float(y));
        return true;
    }
    return false;
}

Game::Game() = default;

Game::~Game() = default;

void Game::setLog(std::function<void(const std::string &)> log) {
    _log = std::move(log);
    if (_mission)
        _mission->log = _log;
}

void Game::setTrace(std::function<void(const std::string &)> trace) {
    _trace = std::move(trace);
    if (_mission)
        _mission->trace = _trace;
}

Error Game::open(const GameFiles &files, const std::string &mission) {
    std::optional<std::string> path = files.find("sol/" + mission);
    if (!path)
        path = files.findByName(mission);
    if (!path)
        return Error::fail("No map " + mission + " in " + files.install().string());
    if (Error e = files.read(*path, _mapBytes))
        return e;
    if (Error e = readSol(_mapBytes, _map))
        return Error::fail(mission + ": " + e.message);
    // 1.0's teams take in planets; 1.1's and 1.2's, and so an unknown release's, don't.
    _world.spawn(files, _map, knownVersion(folderLookup(files.install())) == "1.0");
    _files = &files;
    _replayed.clear();
    _positions.clear();
    _director.reset();
    _fade = {};
    _teamValues.clear();
    _directorRoom = 0;
    _process = 0;
    _cycles = 0;
    _time = 0;
    _bindings.clear();
    _held.clear();
    _wasHeld.clear();
    _control = {};
    _flown = false;
    _presses = 0;
    readInterface(files);
    // A player's own key map over the game's (0x4cc010).
    for (const char *name : {"user.map", "input.map"}) {
        std::vector<uint8_t> bytes;
        const std::optional<std::string> keys = files.findByName(name);
        if (!keys || files.read(*keys, bytes))
            continue;
        _bindings = parseKeyMap(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())).bindings;
        break;
    }
    _mission.reset();
    if (!_map.missionClass || _map.missionScript.empty() || _map.missionRules.empty())
        return Error::success();
    _mission = std::make_unique<MissionHost>(*this);
    _mission->log = _log;
    _mission->trace = _trace;
    if (Error e = _mission->load(files, _map.missionScript, _map.missionRules))
        return e;
    // The game's variables of the teams are 0 by the first pass, not the
    // -1 a hot_int starts at: the moons' and strengths' set by 0x4031c0
    // (0x40349d to 0x403576), the rest by the hosted program's trace.
    for (const GameObjectGetter &g : gameObjectGetters())
        if (g.name.rfind("moons_team_", 0) == 0 || g.name.rfind("strength_team_", 0) == 0 ||
            g.name.rfind("tried_warp_team_", 0) == 0 || g.name == "band_selected")
            _mission->set(_mission->variable(g.name), 0);
    // So are the director's two ([0x7cf790], [0x7cf7b4]) until it sets them, at the end of a pass it's there.
    _mission->set(_mission->variable("isCineractiveDone"), 0);
    _mission->set(_mission->variable("isCineractiveCancel"), 0);
    return _mission->start();
}

void Game::cycle() {
    cycle(float(kCycleMs) * kGameSpeed * 0.001f);
}

void Game::cycle(float dt) {
    // A trace begins its first pass, and some others, with the objects as they are then.
    if (_trace && traceObjectsAt(_cycles + 1)) {
        std::map<int32_t, TracedObject> objects;
        for (const GameObject &o : _world.objects()) {
            if (!o.id || o.gone)
                continue;
            TracedObject t;
            t.id = o.id;
            t.team = o.team;
            t.craft = o.craft();
            t.dead = o.dead;
            t.removed = o.removed;
            const std::array<float, 3> p = o.position();
            std::copy(p.begin(), p.end(), t.at);
            objects[o.id] = t;
        }
        for (const auto &[id, t] : objects)
            _trace(traceObjectLine(t));
        for (const auto &[id, t] : objects)
            if (const GameObject *o = _world.find(id); o && o->craft() && o->combat.hull.present)
                _trace(traceHullLine(id, o->combat.hull.current, o->combat.shields.system.present,
                                     o->combat.shields.hitPoints));
    }
    if (_trace && traceFlightFrom && _cycles + 1 >= traceFlightFrom) {
        std::map<int32_t, TracedFlight> flights;
        for (const GameObject &o : _world.objects()) {
            if (!o.id || o.gone || o.removed || !o.flightDefinition.found)
                continue;
            TracedFlight f;
            f.id = o.id;
            f.at = {o.transform[9], o.transform[10], o.transform[11]};
            f.forward = {o.transform[6], o.transform[7], o.transform[8]};
            f.up = {o.transform[3], o.transform[4], o.transform[5]};
            f.velocity = o.flight.velocity;
            flights[o.id] = f;
        }
        for (const auto &[id, f] : flights)
            _trace(traceFlightLine(f));
    }
    // The game camera's frames after the last cycle's passes, with the
    // pointer's moves taken since (see chaseStep).
    if (_chasePending) {
        _chasePending = false;
        chaseStep(_chaseDt);
    }
    if (_trace) {
        TracedCamera c;
        const CameraFrame f = camera();
        c.director = _director != nullptr;
        c.progress = _director ? _director->track(0).progress : 0;
        c.done = _director && _director->done();
        c.at = f.at;
        c.forward = f.forward;
        c.up = f.up;
        c.fov = _fovY;
        if (_chase.started()) {
            c.chase = int(_chase.mode());
            c.seconds = _chaseSeconds;
            c.pitch = _chase.pitch();
            c.yaw = _chase.yaw();
            c.target = _chaseTarget;
            if (const GameObject *p = player())
                c.ship = p->transform;
        }
        _trace(traceCameraLine(c));
    }
    // The interface takes what was given (the window's messages, the
    // mouse's state and buffer) and acts on it before the mission's pass,
    // which comes before the world's (0x474af5, 0x474b47); the game time
    // after both (0x474b7f).
    interfaceStep(dt);
    // The teams' strengths, before the missions' pass, at its first and every 200th (0x403fb0 from 0x41059f).
    if (_mission && _cycles % 200 == 0)
        countStrengths();
    if (_mission)
        _mission->pass(dt);
    applyKeys();
    const GameObject *p = player();
    _world.playerCraft = p ? p->id : 0;
    _world.pass = _cycles + 1;
    _world.step(dt, _map.paths);
    // The hosted program's hits for this pass, after the crafts' own part, as the world's step deals its own.
    for (; _nextHit < _givenHits.size() && _givenHits[_nextHit].first <= _cycles + 1; ++_nextHit) {
        const TracedHit &t = _givenHits[_nextHit].second;
        if (_givenHits[_nextHit].first < _cycles + 1)
            continue;
        Hit h;
        h.target = t.target;
        h.amount = t.amount;
        h.system = t.system;
        h.kind = t.kind;
        h.attacker = t.attacker;
        h.weapon = t.weapon;
        ProgramRandom random(t.state);
        _world.hit(h, _world.hitRules, random);
    }
    if (_trace)
        for (const World::HitTaken &t : _world.hitsTaken()) {
            TracedHit h;
            h.target = t.hit.target;
            h.amount = t.hit.amount;
            h.system = t.hit.system;
            h.kind = t.hit.kind;
            h.attacker = t.hit.attacker;
            h.weapon = t.hit.weapon;
            h.state = t.state;
            _trace(traceHitLine(h));
            if (t.result.killed)
                _trace(traceDiedLine(h.target));
        }
    // The cineractive director runs after the pass (0x474b69): its tracks
    // moved on and the camera made (0x620460), isCineractiveDone set by
    // whether all its tracks are done and isCineractiveCancel by a skip
    // (Escape and 2 seconds of the director's clock), which nothing here
    // asks; then, done, the script it holds is let on (0x6207df, 0x61f1b0).
    if (_director) {
        _director->step(dt, cameraObjects());
        const bool done = _director->done();
        if (_mission) {
            _mission->set(_mission->variable("isCineractiveDone"), done ? 1 : 0);
            _mission->set(_mission->variable("isCineractiveCancel"), 0);
        }
        if (const uint32_t script = done ? _director->release() : 0; script && _mission)
            _mission->resume(script);
    }
    // The game camera's frames come after the passes (0x474ba0's
    // 0x52cfa0), while no cinematic has the camera: made as the next
    // cycle begins.
    _chasePending = !_director;
    _chaseDt = dt;
    if (_director)
        _chaseSeconds.clear();
    // The fade moves on as a frame is drawn; here, one a cycle.
    if (const uint32_t script = _fade.step(dt); script && _mission)
        _mission->resume(script);
    ++_cycles;
    _time += dt;
}

CameraObject Game::cameraObjects() const {
    return [this](int32_t id, Vec3 &at, Vec3 &forward) {
        const GameObject *o = _world.find(id);
        if (!o || o->gone)
            return false;
        at = o->position();
        forward = {o->transform[6], o->transform[7], o->transform[8]};
        return true;
    };
}

CameraFrame Game::camera() const {
    if (_director)
        return _director->camera();
    if (_chase.started())
        return _chase.camera();
    const CrosshairView v = crosshairView();
    return lookAlong(v.eye, cameraForward(v.camera));
}

int Game::pathNamed(const std::string &name) const {
    for (size_t i = 0; i < _map.paths.size(); ++i)
        if (_map.paths[i].name == name)
            return int(i);
    return -1;
}

GameObject *Game::orderable(int32_t id) {
    GameObject *o = _world.find(id);
    return o && !o->dead && o->craft() && o->scripted ? o : nullptr;
}

namespace {

// The flight's channels: the input map's names (0x544ba0, 0x548290).
enum FlightChannel : uint8_t {
    kPitchUp,
    kPitchDown,
    kPitchLeft,
    kPitchRight,
    kThrottleUp,
    kThrottleDown,
    kThrottleUpPad,
    kThrottleDownPad,
    kFullStop,
    kFlightChannels,
};

constexpr const char *kFlightChannelNames[kFlightChannels] = {
    "pitch_up",        "pitch_down",        "pitch_left",
    "pitch_right",     "throttle_up",       "throttle_down",
    "throttle_up_pad", "throttle_down_pad", "throttle_toggle_fullstop"};

// How much of the top speed a throttle key's press adds or takes: Reluva's own.
constexpr float kThrottleStep = 0.25f;

bool isFlightChannel(std::string_view channel) {
    for (const char *name : kFlightChannelNames)
        if (text::equalsIgnoreCase(channel, name))
            return true;
    return false;
}

} // namespace

bool Game::held(const KeyBinding &b) const {
    if (b.inputs.empty())
        return false;
    for (const KeyInput &in : b.inputs) {
        bool down = false;
        if (text::equalsIgnoreCase(in.device, "keyboard")) {
            // The bare modifiers are either side's.
            if (text::equalsIgnoreCase(in.input, "Shift"))
                down = _held.count(key::kLShift) || _held.count(key::kRShift);
            else if (text::equalsIgnoreCase(in.input, "Control"))
                down = _held.count(key::kLCtrl) || _held.count(key::kRCtrl);
            else if (text::equalsIgnoreCase(in.input, "Alt"))
                down = _held.count(key::kLAlt) || _held.count(key::kRAlt);
            else if (const uint32_t code = keyMapKey(in.input))
                down = _held.count(code) > 0;
        }
        if (down != in.held)
            return false;
    }
    return true;
}

bool Game::channelHeld(std::string_view channel) const {
    for (const KeyBinding &b : _bindings)
        if (text::equalsIgnoreCase(b.channel, channel) && held(b))
            return true;
    return false;
}

bool Game::setKey(uint32_t pressed, bool down) {
    const bool targetWas = channelHeld("DoTarget");
    const bool warpWas = channelHeld("throttle_warp");
    if (down)
        _held.insert(pressed);
    else
        _held.erase(pressed);
    // The interface's keys (input.map's DoTarget and throttle_warp), as
    // they change, a press and its letting go within one cycle both kept.
    bool interfaceKey = false;
    for (const auto &[channel, was, kind] : {std::tuple{"DoTarget", targetWas, Input::Kind::kTarget},
                                             std::tuple{"throttle_warp", warpWas, Input::Kind::kWarp}}) {
        const bool now = channelHeld(channel);
        if (now != was) {
            Input in;
            in.kind = kind;
            in.down = now;
            _inputs.push_back(in);
            interfaceKey = true;
        }
    }
    for (const KeyBinding &b : _bindings) {
        if (!isFlightChannel(b.channel))
            continue;
        for (const KeyInput &in : b.inputs)
            if (in.held && text::equalsIgnoreCase(in.device, "keyboard") && keyMapKey(in.input) == pressed &&
                (!down || held(b)))
                return true;
    }
    return interfaceKey;
}

void Game::pointer(float x, float y) {
    Input in;
    in.kind = Input::Kind::kMove;
    in.x = x;
    in.y = y;
    _inputs.push_back(in);
}

void Game::button(bool down) {
    Input in;
    in.kind = Input::Kind::kButton;
    in.down = down;
    _inputs.push_back(in);
}

void Game::readInterface(const GameFiles &files) {
    _inputs.clear();
    _commands.clear();
    _pointerKnown = false;
    _camera = {};
    _chase = {};
    _chasePending = false;
    _chaseHold = 0;
    _chaseHeld = false;
    _chaseDt = 0;
    _chaseSeconds.clear();
    _chaseTarget = {0, 0, 0};
    _chaseSettings = {};
    _objectives = false;
    _objectivesClose.reset();
    _flight = false;
    _chosen = 0;
    _picked = 0;
    _menuTarget = 0;
    _titles = 0;
    _trackers.clear();
    _menu = {};
    _fovY = 0.9f;
    _reticule = 16;
    float hold = 0.4f;
    xml::Document doc;
    if (readInterfaceFile(files, "ui/controls.xml", doc)) {
        _chaseSettings = {readChaseSettings(doc.root, "SetupFreeCam"), readChaseSettings(doc.root, "SetupCombatCam"),
                          readChaseSettings(doc.root, "SetupTargetCam")};
        if (const xml::Element *free = findElement(doc.root, "TargetingMode", "FreeTargeting"))
            if (const xml::Element *p = free->child("Properties"))
                if (const std::string *r = p->attribute("reticuleRadius"))
                    _reticule = odfReal(*r);
        // The timer's time is its animation's last frame's.
        if (const xml::Element *timer = findElement(doc.root, "UIAnimation", "CommandTimer"))
            for (const xml::Element &frame : timer->children)
                if (const std::string *t = frame.attribute("time"))
                    hold = odfReal(*t);
    }
    _targetKey = TargetKey(hold);
    if (readInterfaceFile(files, "ui/hud/context_menu.xml", doc) && !_menu.read(doc.root))
        _menu = {};
    if (readInterfaceFile(files, "ui/objectives.xml", doc))
        _objectivesClose = layoutOf(doc.root, "ExitButton");
    if (readInterfaceFile(files, "ui/scriptinterface.xml", doc)) {
        const std::function<void(const xml::Element &)> trackers = [&](const xml::Element &e) {
            if (const std::string *n = e.attribute("name"); n && e.name == "ObjectTracker")
                _trackers.insert(*n);
            for (const xml::Element &c : e.children)
                trackers(c);
        };
        if (const xml::Element *mode = findElement(doc.root, "UIMode", "ScriptInterfaceMode"))
            trackers(*mode);
    }
    for (const char *name : {"config.cfg", "myconfig.cfg"}) {
        const std::optional<std::string> path = files.findByName(name);
        std::vector<uint8_t> data;
        if (!path || files.read(*path, data))
            continue;
        const ConfigFile config =
            parseConfig(std::string_view(reinterpret_cast<const char *>(data.data()), data.size()));
        if (const ConfigStatement *st = config.find("cfg_CameraFOV"); st && st->number)
            _fovY = configNumber(st->value);
    }
}

CrosshairView Game::crosshairView() const {
    CrosshairView v;
    v.camera = _camera;
    v.fovY = _fovY;
    // The crosshair is at the middle of the game camera's view.
    if (_chase.started() && !_director) {
        v.eye = _chase.camera().at;
        v.camera = cameraAlong(_chase.camera().forward);
        return v;
    }
    // The eye is behind the ship by its sphere and a third (the game
    // camera's pivotRadius, 1.3, in ui/controls.xml), as near as the
    // hosted run's eye was measured; the camera's own motion isn't followed.
    if (const GameObject *p = player()) {
        const std::array<float, 3> at = p->position();
        const std::array<float, 3> f = cameraForward(_camera);
        for (size_t i = 0; i < 3; ++i)
            v.eye[i] = at[i] - f[i] * p->radius * 1.3f;
    }
    return v;
}

MenuTarget Game::menuTarget(int32_t id) const {
    MenuTarget t;
    const GameObject *o = _world.find(id);
    const GameObject *p = player();
    if (!o || !p)
        return t;
    t.playerTeam = o->team == p->team;
    t.friendly = t.playerTeam;
    t.enemy = o->team != 0 && o->team != p->team;
    t.craft = o->type == ObjectClass::kCraft;
    t.planet = o->type == ObjectClass::kPlanet;
    t.station = o->type == ObjectClass::kStarbase;
    const std::array<float, 3> a = o->position();
    const std::array<float, 3> b = p->position();
    const float dx = a[0] - b[0];
    const float dy = a[1] - b[1];
    const float dz = a[2] - b[2];
    t.range = std::sqrt(dx * dx + dy * dy + dz * dz);
    return t;
}

void Game::carryOut(const Command &c) {
    const GameObject *p = player();
    GameObject *ship = p ? _world.find(p->id) : nullptr;
    GameObject *target = _world.find(c.target);
    switch (c.kind) {
    case Command::Kind::kOrder:
        // The default command (0x4cf120) on an object that isn't a craft:
        // the order the player's craft gives it (0x4013d0), which for a
        // planet is to orbit it (0x16, traced). What it gives others, and
        // its point beside a friendly craft (besideTarget), aren't followed.
        if (ship && !ship->dead && target && !target->dead && target != ship && target->type == ObjectClass::kPlanet) {
            ship->order = {};
            ship->order.kind = CraftOrder::Kind::kObject;
            ship->order.type = CraftOrder::kOrbitOrder;
            ship->order.target = target->id;
            ship->direct = false;
        }
        // On an enemy's craft it is to attack it (0x5b7cd4, the order's
        // 0xa, traced), which the player's craft's AI flies (World::attack);
        // and the target the player's weapons fire at (+0x5e4 gives it after, traced).
        if (ship && !ship->dead && target && target->craft() && !target->dead && target->team != 0 &&
            target->team != ship->team) {
            ship->order = {};
            ship->order.kind = CraftOrder::Kind::kObject;
            ship->order.type = CraftOrder::kAttackOrder;
            ship->order.target = target->id;
            ship->direct = false;
            ship->combat.target = target->id;
        }
        break;
    case Command::Kind::kUse:
        use(c.type, c.target);
        break;
    case Command::Kind::kFire:
        if (ship && !ship->dead)
            ship->combat.firingPhasers = true;
        break;
    case Command::Kind::kWarp:
        // The warp key orders the player's craft to warp to a point ahead
        // of it as it is when the order is given (0x540530), whatever it
        // was doing.
        if (ship && !ship->dead) {
            ship->order = {};
            ship->order.kind = CraftOrder::Kind::kPoint;
            ship->order.type = CraftOrder::kWarpOrder;
            ship->order.to = warpKeyPoint(ship->transform);
            ship->direct = false;
        }
        break;
    }
}

void Game::giveHits(std::vector<std::pair<uint64_t, TracedHit>> hits) {
    _givenHits = std::move(hits);
    _nextHit = 0;
    _world.weaponsHit = false;
}

void Game::giveDraws(const std::vector<std::pair<uint64_t, TracedDraw>> &draws) {
    std::vector<World::GivenDraw> given;
    for (const auto &[pass, d] : draws)
        given.push_back({pass, AiDraw(int(d.kind)), d.state});
    _world.giveDraws(std::move(given));
}

void Game::setSpins(const std::map<int32_t, float> &spins) {
    for (const auto &[id, spin] : spins)
        if (GameObject *o = _world.find(id); o && o->type == ObjectClass::kPlanet)
            o->spin = spin;
}

void Game::interfaceStep(float dt) {
    const uint64_t now = _cycles + 1;
    std::vector<Command> due;
    for (auto it = _commands.begin(); it != _commands.end();)
        if (it->due == now) {
            due.push_back(*it);
            it = _commands.erase(it);
        } else {
            ++it;
        }
    for (const Command &c : due)
        carryOut(c);
    const GameObject *p = player();
    // What the interface sends on is dispatched the next cycle (0x4cf490)
    // and carried out the one after (0x5b6e70, 0x48d570); the warp key's
    // the next.
    const auto send = [&](Command::Kind kind, int32_t target, size_t type, uint64_t after) {
        Command c;
        c.kind = kind;
        c.due = now + after;
        c.target = target;
        c.type = type;
        _commands.push_back(c);
    };
    for (const Input &in : _inputs) {
        switch (in.kind) {
        case Input::Kind::kMove:
            if (_pointerKnown && !_objectives && !_targetKey.menu()) {
                const int dx = displayX(in.x) - displayX(_pointerX);
                const int dy = displayY(in.y) - displayY(_pointerY);
                turnCamera(_camera, dx, dy);
            }
            _pointerX = in.x;
            _pointerY = in.y;
            _pointerKnown = true;
            break;
        case Input::Kind::kButton:
            // In flight the left button's press fires the phasers at the
            // ship's target (input.map's fire_primary_mouse: FirePrimary
            // as it goes down), the next cycle, as the warp key's (STL12's
            // 4,154 on 1.0, of its press taken at 4,153); they are held
            // while their energy lasts (World::fire). What CeasePrimary,
            // as it comes up, does to them isn't traced: the hosted run's
            // beams are spent first.
            if (_flight && p && !_objectives && !_targetKey.menu() && in.down)
                send(Command::Kind::kFire, 0, 0, 1);
            if (in.down || !_pointerKnown)
                break;
            // A click is taken as the button is let go.
            if (_objectives) {
                if (_objectivesClose && _objectivesClose->contains(_pointerX, _pointerY))
                    _objectives = false;
            } else if (_targetKey.menu()) {
                const MenuButton *b = _menu.at(_pointerX, _pointerY, menuTarget(_menuTarget));
                if (b && b->command == "doUse" && b->type == "Scan")
                    send(Command::Kind::kUse, _menuTarget, 1, 2);
                else if (b && _log)
                    _log("context menu: " + b->name + "'s command isn't followed");
            }
            break;
        case Input::Kind::kTarget:
            if (_objectives)
                break;
            // What's under the crosshair as the pointer has turned the
            // camera this pass: the hosted run's key, just after a move,
            // ordered the attack of what the move had brought there (STL12's 4145).
            _picked = pickNow();
            if (in.down) {
                // With nothing under the crosshair the key moves the
                // camera (moveInDirection), which isn't followed.
                if (_picked)
                    _targetKey.press();
            } else if (_targetKey.release() == TargetKey::Event::kCommand) {
                send(Command::Kind::kOrder, _picked, 0, 2);
            }
            break;
        case Input::Kind::kWarp:
            if (in.down && !_objectives && p) {
                send(Command::Kind::kWarp, 0, 0, 1);
            }
            break;
        }
    }
    _inputs.clear();
    if (_targetKey.step(dt) == TargetKey::Event::kMenu)
        _menuTarget = _picked;
    // Open, the menu keeps the camera on its object (ContextMode's SetupTargetCam).
    if (_targetKey.menu())
        if (const GameObject *t = _world.find(_menuTarget); t && p) {
            const CrosshairView v = crosshairView();
            const std::array<float, 3> at = t->position();
            _camera = cameraAlong({at[0] - v.eye[0], at[1] - v.eye[1], at[2] - v.eye[2]});
        }
    if (_objectives || _targetKey.menu())
        return;
    // The flight interface, once the mission has given it back and with
    // nothing over it, chooses the player's ship when none of theirs is
    // ([0x790f8c], 0x53fb60, 0x4da200), ordering it to stop (0x4da2b0's
    // 1, 0x4dc4e0, an order of type 2): still from +0x3a4, it stays so.
    if (_flight && p) {
        const GameObject *chosen = _world.find(_chosen);
        if (!chosen || chosen->dead || chosen->removed) {
            _chosen = p->id;
            if (GameObject *ship = _world.find(p->id))
                ship->order = {};
        }
    }
    _picked = pickNow();
}

namespace {

// The free mode's turn a display pixel, radians (0x52ad3f): 0.008 times
// the options' mouse sensitivity ([0x7a3c00]+0x48, 0.49 as the hosted
// run has it) and 0.0005 ([0x7432f0], [0x7432f4]).
constexpr float kChasePerPixel = 0.008f * 0.49f + 0.0005f;
// A frame's move of the pointer as short as this is none ([0x7406a4], 0x4dab50).
constexpr float kChaseDeadZone = 2;

} // namespace

ChaseShip Game::chaseShip(const GameObject &o) const {
    ChaseShip ship;
    ship.transform = o.transform;
    ship.radius = o.radius;
    ship.cameraRadiusScale = o.cameraRadiusScale;
    ship.pivotRadiusScale = o.pivotRadiusScale;
    return ship;
}

const ChaseSettings &Game::chaseSettings(ChaseCamera::Mode mode) const {
    switch (mode) {
    case ChaseCamera::Mode::kTarget:
        return _chaseSettings[1];
    case ChaseCamera::Mode::kFocus:
        return _chaseSettings[2];
    case ChaseCamera::Mode::kFree:
        break;
    }
    return _chaseSettings[0];
}

void Game::giveCameraFrames(const std::map<uint64_t, TracedCamera> &cameras) {
    _cameraFrames.clear();
    for (const auto &[pass, c] : cameras)
        if (c.chase)
            _cameraFrames[pass] = c.seconds;
}

void Game::chaseStep(float dt) {
    const size_t before = _chaseSeconds.size();
    _chaseSeconds.clear();
    const GameObject *p = player();
    if (!p)
        return;
    // One frame a cycle, or the hosted run's between the last pass and this.
    std::vector<float> seconds = {dt};
    if (!_cameraFrames.empty()) {
        const auto it = _cameraFrames.find(_cycles + 1);
        seconds = it == _cameraFrames.end() ? std::vector<float>() : it->second;
    }
    // The open context menu looks at its object (ContextMode's
    // SetupTargetCam, MODE_SET_LOOK_AT focus); an enemy made the ship's
    // target, at it (NewEnemyTarget's CombatCamera, the look `target`);
    // else the camera is free (NoTarget's FreeCamera).
    ChaseCamera::Mode mode = ChaseCamera::Mode::kFree;
    const GameObject *t = _targetKey.menu() ? _world.find(_menuTarget) : nullptr;
    if (t) {
        mode = ChaseCamera::Mode::kFocus;
    } else if (const GameObject *e = _world.liveCraft(p->combat.target); e && e->team != 0 && e->team != p->team) {
        t = e;
        mode = ChaseCamera::Mode::kTarget;
    }
    // Free again, the camera is at its object for the frame that took
    // the change and one more (FreeCamera's MODE_ACTIVATE_EX is
    // `delayed`), the angles from the last: the program's frames after
    // the menu's key is let go are at the object for two, on each
    // release. Natively the last cycle's frames were the first of them.
    const ChaseCamera::Mode was = _chase.mode();
    if (mode != ChaseCamera::Mode::kFree) {
        _chaseHold = 0;
        _chaseHeld = false;
    } else if (was != ChaseCamera::Mode::kFree && !_chaseHeld) {
        _chaseHold = before < 2 ? 2 - int(before) : 0;
        _chaseHeld = true;
    }
    if (t)
        _chaseTarget = t->position();
    const ChaseSettings &s = chaseSettings(mode);
    const ChaseShip ship = chaseShip(*p);
    // The program's frame takes the pointer's moves the passes after it
    // are given (the hosted run's, taken after a pass, have turned the
    // camera by the next pass's start): those not yet taken by the
    // interface, in display pixels, as it would take them.
    float dx = 0;
    float dy = 0;
    if (!_objectives && !_targetKey.menu()) {
        float x = _pointerX;
        float y = _pointerY;
        bool known = _pointerKnown;
        for (const Input &in : _inputs)
            if (in.kind == Input::Kind::kMove) {
                if (known) {
                    dx += float(displayX(in.x) - displayX(x));
                    dy += float(displayY(in.y) - displayY(y));
                }
                x = in.x;
                y = in.y;
                known = true;
            }
    }
    for (float t : seconds) {
        if (_chaseHold > 0) {
            _chase.step(t, ship, _chaseTarget, chaseSettings(was));
            --_chaseHold;
            continue;
        }
        _chase.setMode(mode);
        if (mode == ChaseCamera::Mode::kFree)
            _chase.turn(dx, dy, kChasePerPixel, kChaseDeadZone, s);
        _chase.step(t, ship, _chaseTarget, s);
    }
    if (_chaseHold == 0) {
        _chase.setMode(mode);
        _chaseHeld = false;
    }
    _chaseSeconds = std::move(seconds);
}

std::map<uint64_t, TracedCamera> Game::chaseOnHosted(const std::map<uint64_t, TracedCamera> &hosted) const {
    std::map<uint64_t, TracedCamera> out;
    const GameObject *p = player();
    if (!p)
        return out;
    ChaseCamera chase;
    ChaseShip ship = chaseShip(*p);
    for (const auto &[pass, h] : hosted) {
        TracedCamera c = h;
        if (!h.director && h.chase >= 1 && h.chase <= 3) {
            const auto mode = ChaseCamera::Mode(h.chase);
            const ChaseSettings &s = chaseSettings(mode);
            chase.setMode(mode);
            chase.setAngles(h.pitch, h.yaw);
            ship.transform = h.ship;
            for (float t : h.seconds)
                chase.step(t, ship, h.target, s);
            if (chase.started()) {
                c.at = chase.camera().at;
                c.forward = chase.camera().forward;
                c.up = chase.camera().up;
            }
        }
        out[pass] = c;
    }
    return out;
}

int32_t Game::pickNow() const {
    // What the crosshair can pick: an object seen and there (HighlightFilter,
    // ui/controls.xml), not a nebula, scrap or the background's, nor the player's own.
    const GameObject *p = player();
    std::vector<Pickable> candidates;
    for (const GameObject &o : _world.objects()) {
        if (!o.id || o.dead || o.removed || o.gone || !o.shown || &o == p || o.type == ObjectClass::kNebula ||
            o.type == ObjectClass::kScrap || o.type == ObjectClass::kBackground)
            continue;
        candidates.push_back({o.id, o.position(), o.radius});
    }
    return pickUnderCrosshair(crosshairView(), _reticule, candidates);
}

void Game::applyKeys() {
    std::vector<uint8_t> now(kFlightChannels);
    for (size_t c = 0; c < kFlightChannels; ++c)
        now[c] = channelHeld(kFlightChannelNames[c]);
    _wasHeld.resize(kFlightChannels, 0);
    const auto pressed = [&](FlightChannel c) {
        const bool edge = now[c] && !_wasHeld[c];
        _presses += edge;
        return edge;
    };
    const bool up = pressed(kThrottleUp) | pressed(kThrottleUpPad);
    const bool slower = pressed(kThrottleDown) | pressed(kThrottleDownPad);
    const bool stop = pressed(kFullStop);
    for (size_t c = kPitchUp; c <= kPitchRight; ++c)
        pressed(FlightChannel(c));
    _flown = _flown || std::find(now.begin(), now.end(), 1) != now.end();
    _wasHeld.swap(now);
    const std::vector<uint8_t> &on = _wasHeld;
    if (!_flown)
        return;
    if (up)
        _control.throttle = std::min(1.0f, _control.throttle + kThrottleStep);
    if (slower)
        _control.throttle = std::max(0.0f, _control.throttle - kThrottleStep);
    if (stop)
        _control.throttle = 0;
    _control.turn = float(int(on[kPitchRight]) - int(on[kPitchLeft]));
    _control.pitch = float(int(on[kPitchUp]) - int(on[kPitchDown]));
    if (const GameObject *p = player())
        if (GameObject *ship = _world.find(p->id)) {
            ship->direct = true;
            ship->control = _control;
        }
}

bool Game::use(size_t type, int32_t target) {
    const GameObject *p = player();
    GameObject *o = _world.find(target);
    if (!p || p->dead || !o || o->dead || type >= GameObject::kUses || o->uses[type].made)
        return false;
    o->uses[type] = {true, p->id};
    return true;
}

const GameObject *Game::player() const {
    for (const GameObject &o : _world.objects())
        if (o.type == ObjectClass::kCraft && o.team == 1)
            return &o;
    return nullptr;
}

namespace {

float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

uint32_t floatBits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// What the program gives for the distance to an object that isn't there
// (0x40b905: 1e30, at 0x6ab0dc).
constexpr float kNoDistance = 1e30f;

} // namespace

void Game::countStrengths() {
    // Each team's crafts' hulls' most (0x4036c0, 0x4a6790), in the crafts'
    // list's order, the dead with them until they're removed; not
    // starbases (+0x279), nor those with +0x43c set, which no craft of
    // STL12's run has (combat.md). The moons' are counted the pass after
    // (0x403fb0), and aren't yet.
    std::map<int32_t, float> strengths;
    for (const GameObject &o : _world.objects()) {
        if (!o.craft() || !o.id || o.gone || o.removed || o.combatDefinition.starbase)
            continue;
        strengths[o.team] += o.combat.hull.present ? o.combat.hull.max : 0;
    }
    for (int32_t team = 1; team <= 8; ++team)
        _mission->set(_mission->variable("strength_team_" + std::to_string(team)), int32_t(floatBits(strengths[team])));
}

uint32_t Game::positionOf(MissionHost &host, const GameObject *o) {
    // The program gives the object's own vector (+0xe8), or one of zeros
    // (0x7629b4); here each object has its room in the process, written
    // as it is asked for.
    const int32_t key = o ? o->id : 0;
    auto it = _positions.find(key);
    if (it == _positions.end())
        it = _positions.emplace(key, host.allocate(12)).first;
    const std::array<float, 3> p = o ? o->position() : std::array<float, 3>{0, 0, 0};
    for (uint32_t i = 0; i < 3; ++i)
        host.cpu().write32(it->second + 4 * i, floatBits(p[i]));
    return it->second;
}

void Game::replayAnswers(TraceAnswers answers) {
    _replay = std::move(answers);
    _replayed.clear();
}

bool Game::answer(MissionHost &host, MissionCall &call) {
    const auto id = [&call](size_t i) { return int32_t(call.args[i]); };
    if (std::find(_replay.slots.begin(), _replay.slots.end(), call.offset) != _replay.slots.end()) {
        const uint64_t pass = host.counts().passes;
        const size_t n = _replayed[{pass, call.offset}]++;
        if (_replay.find(pass, call.offset, n, call.result))
            return true;
    }
    // An id the mission keeps in a variable of its own, passed by its address (+0x138).
    const auto idAt = [&host](uint32_t address) {
        return host.cpu().valid(address, 4) ? int32_t(host.cpu().read32(address)) : 0;
    };
    switch (call.offset) {
    case 0x094:
        // The game's clock (0x62fcc0 reads [0x7d2830]), which the world's
        // part of each cycle moves on (0x62fc70), after the missions' pass.
        call.real = _time;
        return true;
    case 0x0b8:
        // (id, flag): an object's +0x2a (0x40bdf0), which keeps its shadow off.
        if (GameObject *o = _world.find(id(0)); o && !o->dead)
            o->noShadow = uint8_t(call.args[1]) != 0;
        return true;
    case 0x0c8: {
        // An object's team (0x40c810, 0x487740: +0x128, as no object has an owner yet, +0x134); 0 for none.
        const GameObject *o = _world.live(id(0));
        call.result = o ? uint32_t(o->team) : 0;
        return true;
    }
    case 0x0cc: {
        // An object's second team (+0x130, 0x40c840); 0 for none.
        const GameObject *o = _world.live(id(0));
        call.result = o ? uint32_t(o->secondTeam) : 0;
        return true;
    }
    case 0x0f0: {
        // (team, definition): how many objects of the team (0x40d960 through 0x40d990).
        ObjectCount what;
        what.team = id(0);
        what.odf = host.text(call.args[1]);
        call.result = uint32_t(_world.count(what));
        return true;
    }
    case 0x108: {
        // (id, radius, team, definition): how many of the team are within
        // the radius of the object (0x40dc00); 0 when it isn't there.
        const GameObject *o = _world.live(id(0));
        if (!o) {
            call.result = 0;
            return true;
        }
        ObjectCount what;
        what.at = o->position();
        what.radius = asFloat(call.args[1]);
        what.team = id(2);
        what.odf = host.text(call.args[3]);
        call.result = uint32_t(_world.count(what));
        return true;
    }
    case 0x138: {
        // (&id, &id): the distance between two objects (0x40b860), at the
        // x87's double precision; 1e30 when either isn't there.
        const GameObject *a = _world.find(idAt(call.args[0]));
        const GameObject *b = _world.find(idAt(call.args[1]));
        if (!a || a->dead || !b || b->dead) {
            call.real = kNoDistance;
            return true;
        }
        const std::array<float, 3> p = a->position();
        const std::array<float, 3> q = b->position();
        const double dx = double(p[0]) - double(q[0]);
        const double dy = double(p[1]) - double(q[1]);
        const double dz = double(p[2]) - double(q[2]);
        call.real = std::sqrt(dz * dz + dy * dy + dx * dx);
        return true;
    }
    case 0x144:
        // Whether an object is there, made and not dead (0x40bbc0).
        call.result = _world.live(id(0)) ? 1 : 0;
        return true;
    case 0x14c: {
        // Whether a craft is left out of counts (+0x340, 0x408a70); 1 for one that isn't a live craft.
        const GameObject *o = _world.liveCraft(id(0));
        call.result = !o || o->uncounted ? 1 : 0;
        return true;
    }
    case 0x150: {
        // (id, team): 0 for a live craft of the team that counts, else 1
        // (0x408a90, through +0x144, +0x14c and +0x0c8).
        const GameObject *o = _world.liveCraft(id(0));
        call.result = o && !o->uncounted && o->team == id(1) ? 0 : 1;
        return true;
    }
    case 0x1d8: {
        // (team, n): the team's nth craft (0x40ccb0), if it's still found; else 0.
        const std::vector<int32_t> &crafts = _world.teamCrafts(id(0));
        const int32_t n = id(1);
        const GameObject *o = n >= 0 && size_t(n) < crafts.size() ? _world.find(crafts[size_t(n)]) : nullptr;
        call.result = o && o->craft() ? uint32_t(o->id) : 0;
        return true;
    }
    case 0x21c: {
        // (id, flag): a craft put under the mission's orders or freed of
        // them (+0x33c, 0x407bf0); its id, or 0 when it isn't a live craft.
        GameObject *o = _world.find(id(0));
        if (!o || o->dead || !o->craft()) {
            call.result = 0;
            return true;
        }
        o->scripted = uint8_t(call.args[1]) != 0;
        call.result = call.args[0];
        return true;
    }
    case 0x2b4: {
        // (id, target, flag): a craft under the mission's orders sent to
        // an object that is made (0x408670, the order 0x404730), of type 5,
        // or 0x2d with the flag.
        GameObject *o = orderable(id(0));
        const GameObject *t = _world.find(id(1));
        if (o && t) {
            o->order = {};
            o->order.kind = CraftOrder::Kind::kObject;
            o->order.type = uint8_t(call.args[2]) ? 0x2d : 5;
            o->order.target = t->id;
        }
        return true;
    }
    case 0x2b8: {
        // (id, path, flag): a craft under the mission's orders sent along a
        // path, by its name (0x408610, the order 0x4048b0), from its first point.
        GameObject *o = orderable(id(0));
        const int path = pathNamed(host.text(call.args[1]));
        if (o && path >= 0) {
            o->order = {};
            o->order.kind = CraftOrder::Kind::kPath;
            o->order.type = uint8_t(call.args[2]) ? 0x2d : 5;
            o->order.path = size_t(path);
        }
        return true;
    }
    case 0x26c: {
        // (id, target): a craft under the mission's orders sent to attack
        // an object that is made and not dead (0x40b630, the order 0x404730 of type 0xa).
        GameObject *o = orderable(id(0));
        const GameObject *t = _world.live(id(1));
        if (o && t) {
            o->order = {};
            o->order.kind = CraftOrder::Kind::kObject;
            o->order.type = CraftOrder::kAttackOrder;
            o->order.target = t->id;
        }
        return true;
    }
    case 0x2bc:
        // (id): a craft under the mission's orders told to wait (0x4086e0, the order 0x404710 of type 4).
        if (GameObject *o = orderable(id(0)))
            o->order = {};
        return true;
    case 0x288:
        // (id, flag): a live craft's AI (its +0x68 as CraftProcess) given
        // the flag at its +0x28, and given back (0x408180, 0x4a6150); 0
        // without one. What the flag does isn't followed: here a room
        // stands for the AI.
        call.result = 0;
        if (_world.liveCraft(id(0))) {
            if (!_process)
                _process = host.allocate(4);
            call.result = _process;
        }
        return true;
    case 0x2a4:
    case 0x2ac:
        // (id): a craft under the mission's orders has its cloaking
        // device engaged, or let go (0x408560 into 0x48b160, 0x4085c0 into
        // 0x487710). The program engages it only with its weapons idle,
        // and cloaked the craft can't be seen or fire; neither is followed.
        if (GameObject *o = orderable(id(0)); o && o->combatDefinition.cloak)
            o->combat.cloaked = call.offset == 0x2a4;
        return true;
    case 0x3a0:
    case 0x3a4: {
        // (id, path[, n]): an object that isn't dead put at its path's nth
        // point (0x40c310; +0x3a4 is its first, 0x409050), still: its
        // velocity zeroed (+0x118), and its node moved
        // there through its class's +0x38. A point the path hasn't is
        // logged, as the program logs it (0x40c3b3), and nothing moves.
        GameObject *o = _world.find(id(0));
        const int path = pathNamed(host.text(call.args[1]));
        const size_t n = call.offset == 0x3a0 ? size_t(call.args[2]) : 0;
        if (!o || o->dead || path < 0)
            return true;
        const SolPath &p = _map.paths[size_t(path)];
        if (n >= p.points.size()) {
            if (_log)
                _log("no point " + std::to_string(n) + " in path " + p.name);
            return true;
        }
        std::copy(p.points[n].begin(), p.points[n].end(), o->transform.begin() + 9);
        o->flight.velocity = {0, 0, 0};
        return true;
    }
    case 0x3b8: {
        // (id, target): an object turned to face another's position (0x40c620, 0x40c580).
        GameObject *o = _world.find(id(0));
        const GameObject *t = _world.find(id(1));
        if (o && !o->dead && t) {
            const std::array<float, 3> at = o->position();
            const std::array<float, 3> to = t->position();
            faceAlong(o->transform, {to[0] - at[0], to[1] - at[1], to[2] - at[2]});
        }
        return true;
    }
    case 0x3bc: {
        // (id, path): an object turned to face its path's first point (0x40c540, 0x40c580).
        GameObject *o = _world.find(id(0));
        const int path = pathNamed(host.text(call.args[1]));
        if (o && !o->dead && path >= 0 && !_map.paths[size_t(path)].points.empty()) {
            const std::array<float, 3> at = o->position();
            const std::array<float, 3> &to = _map.paths[size_t(path)].points[0];
            faceAlong(o->transform, {to[0] - at[0], to[1] - at[1], to[2] - at[2]});
        }
        return true;
    }
    case 0x3d4:
    case 0x3e0:
        // (id, speed): a craft's top speed, and twice it its acceleration,
        // at its engine's +0x30 and +0x34 (0x409150; +0x3e0, 0x409110,
        // through it). Under 0 gives them back to its engines (0x484950).
        if (GameObject *o = _world.find(id(0)); o && !o->dead && o->craft()) {
            o->flight.engines.topSpeed = asFloat(call.args[1]);
            o->flight.engines.acceleration = 2 * o->flight.engines.topSpeed;
        }
        return true;
    case 0x344: {
        // An object by its label (0x48bb10): its id, or 0.
        const GameObject *o = _world.findLabel(host.text(call.args[0]));
        call.result = o ? uint32_t(o->id) : 0;
        return true;
    }
    case 0x350:
        // An object's position (0x40b790), or zeros when it isn't live.
        call.result = positionOf(host, _world.live(id(0)));
        return true;
    case 0x358: {
        // (definition, team, path, n, dx, dy, dz): an object spawned at a
        // path's nth point and the offset (0x40c020, 0x40bf60), facing as
        // the game's axes (0x7a1a24, which 0x6a1250 sets); its id, or 0
        // when the path, the point, or the definition isn't found. The
        // program reads before the path's points for an n under 0.
        const int path = pathNamed(host.text(call.args[2]));
        const int32_t n = id(3);
        call.result = 0;
        if (!_files || path < 0 || n < 0 || size_t(n) >= _map.paths[size_t(path)].points.size())
            return true;
        const std::array<float, 3> &p = _map.paths[size_t(path)].points[size_t(n)];
        std::array<float, 3> at;
        for (size_t i = 0; i < 3; ++i)
            at[i] = float(double(p[i]) + double(asFloat(call.args[4 + i])));
        // A name without a '.' is given ".odf" (0x40bf7f, 0x6286c0).
        std::string odf = host.text(call.args[0]);
        if (odf.find('.') == std::string::npos)
            odf += ".odf";
        const GameObject *o = _world.spawnObject(*_files, odf, id(1), at);
        if (!o)
            return true;
        call.result = uint32_t(o->id);
        if (_trace) {
            TracedObject t;
            t.id = o->id;
            t.team = o->team;
            t.craft = o->craft();
            t.dead = o->dead;
            t.removed = o->removed;
            const std::array<float, 3> q = o->position();
            std::copy(q.begin(), q.end(), t.at);
            call.traced.push_back(traceSpawnLine(t));
        }
        return true;
    }
    case 0x370:
        // An object removed (0x4090e0, its class's +0x10), dead or not.
        _world.remove(id(0));
        return true;
    case 0x388:
        // (id, team): a live craft moved to another team (0x40c8a0, its
        // class's +0x98: 0x48d940). What another class does isn't traced.
        if (GameObject *o = _world.find(id(0)); o && !o->dead && o->craft())
            _world.setTeam(*o, id(1));
        return true;
    case 0x38c:
        // (id, team): a live object's second team (+0x130, 0x40c870).
        if (GameObject *o = _world.find(id(0)); o && !o->dead)
            o->secondTeam = id(1);
        return true;
    case 0x3cc:
        // (id, throttle): a live craft's throttle (0x40cd00, 0x486900). The
        // program passes it on to [0x787090]'s too, for a craft with
        // +0x434 set, which none is here.
        if (GameObject *o = _world.find(id(0)); o && !o->dead && o->craft())
            setThrottle(o->flight, asFloat(call.args[1]), _world.engineSettings());
        return true;
    case 0x658:
        // (id, bit, flag): a bit of a live object's +0x10 set or cleared
        // (0x40d320), the bit's number taken as x86 shifts take it, its low 5 bits.
        if (GameObject *o = _world.find(id(0)); o && !o->dead) {
            const uint32_t bit = 1u << (call.args[1] & 31);
            o->flags = uint8_t(call.args[2]) ? o->flags | bit : o->flags & ~bit;
        }
        return true;
    case 0x3f4:
        // (id, flag): a live craft's +0x1b6 (0x409c80).
        if (GameObject *o = _world.find(id(0)); o && !o->dead && o->craft())
            o->flag1b6 = uint8_t(call.args[1]) != 0;
        return true;
    case 0x490:
        // (id, flag): an object's +0x28 (0x409d70), dead or not.
        if (GameObject *o = _world.find(id(0)))
            o->shown = uint8_t(call.args[1]) != 0;
        return true;
    case 0x44c: {
        // (team, n, value): a value of the team's (0x4099c0, 0x4802f0),
        // given back. A team past the table's nine isn't answered: the
        // program would write past it.
        const int32_t team = id(0);
        if (team < 0 || team >= World::kTeams)
            return false;
        _teamValues[{team, id(1)}] = call.args[2];
        call.result = call.args[2];
        return true;
    }
    case 0x4ac:
        // A piece of music started by its file's name (0x409e60, 0x458400):
        // 1, as the hosted program gives for the opening's. There's no sound yet.
        call.result = 1;
        return true;
    case 0x4d4:
        // Whether a speech is not playing (0x409f20): none ever is, as there's no sound yet.
        call.result = 1;
        return true;
    case 0x4dc:
        // (script, hold): a cinematic starts (0x40e820): the director made
        // if there's none (0x620630), holding the script when asked; the
        // teams' flags, the crafts' stop and the interface's hiding it
        // does too aren't made here.
        if (!_director) {
            _director = std::make_unique<Cineractive>(call.args[1] ? call.args[0] : 0);
            if (_director->script())
                host.suspend(_director->script());
        }
        call.result = 0;
        return true;
    case 0x4f4:
    case 0x504: {
        // (script, path, speed, target): a shot along a path, looking at
        // an object (0x40a1c0, 0x6218d0); (script, eye, target): one from
        // an object at another (0x40a0f0, 0x621510). The camera is the
        // script's first (0x61f230): it waits until the shot is done
        // (0x61f130 suspends it), unless it had the camera; another
        // script's taking it lets the last one's go without letting it
        // on. Either starts isCineractiveDone at 0; a path or object not
        // there leaves the last shot as it was. 1 for a shot; 0 for none,
        // where the program gives what it last looked up.
        if (!_director)
            return false;
        if (_director->take(call.args[0]))
            host.suspend(call.args[0]);
        if (_mission)
            _mission->set(_mission->variable("isCineractiveDone"), 0);
        const CameraObject objects = cameraObjects();
        Vec3 at;
        Vec3 forward;
        call.result = 0;
        if (call.offset == 0x4f4) {
            const int path = pathNamed(host.text(call.args[1]));
            if (path < 0 || !objects(id(3), at, forward))
                return true;
            const SolPath &p = _map.paths[size_t(path)];
            _director->shotAlong(p, p.field0, asFloat(call.args[2]), id(3), objects);
        } else {
            if (!objects(id(1), at, forward) || !objects(id(2), at, forward))
                return true;
            _director->shotBetween(id(1), id(2), objects);
        }
        call.result = 1;
        return true;
    }
    case 0x4e4:
        // (x, y, z, turned): the eye's offset from its track, in its way's axes when turned (0x409f70, 0x620c80).
        if (!_director)
            return false;
        _director->eyeOffset({asFloat(call.args[0]), asFloat(call.args[1]), asFloat(call.args[2])},
                             uint8_t(call.args[3]) != 0, cameraObjects());
        call.result = 0;
        return true;
    case 0x524:
        // (flag): the eye's path gone along at one pace, its legs
        // measured (0x40a270, 0x621d00, 0x621ba0); the director's object
        // given back, here a room standing for it.
        if (!_director)
            return false;
        _director->setEvenPace(uint8_t(call.args[0]) != 0);
        if (!_directorRoom)
            _directorRoom = host.allocate(4);
        call.result = _directorRoom;
        return true;
    case 0x484:
    case 0x488:
        // (script, seconds, delay, white, wait): the screen darkened
        // (0x409ce0, 0x50cf30) or cleared from dark (0x409d20, 0x50cf60),
        // to or from black or white, the script waiting for it when asked.
        _fade.start(call.offset == 0x484, asFloat(call.args[1]), asFloat(call.args[2]), uint8_t(call.args[3]) != 0,
                    uint8_t(call.args[4]) ? call.args[0] : 0);
        if (_fade.script)
            host.suspend(_fade.script);
        return true;
    case 0x48c:
        // The fade taken off (0x409d60, 0x50cfa0).
        _fade.clear();
        call.result = 0;
        return true;
    case 0x4bc:
        // Ends the mission's start (0x409ea0): the cinematic and camera
        // state it clears isn't made yet, so there's nothing to clear.
        call.result = 0;
        return true;
    case 0x604:
    case 0x608:
    case 0x60c: {
        // (id, type): whether a live object has had a use of the type made
        // of it (0x40d130), by whom (0x40d170), or the use forgotten
        // (0x40d1b0); 0 for an object not there or dead. The program
        // doesn't check the type, so one past its six, which would read the
        // object's next field, isn't answered.
        if (call.args[1] >= GameObject::kUses)
            return false;
        GameObject *o = _world.find(id(0));
        GameObject::Use *use = o && !o->dead ? &o->uses[call.args[1]] : nullptr;
        call.result = 0;
        if (use && call.offset == 0x604)
            call.result = use->made ? 1 : 0;
        else if (use && call.offset == 0x608)
            call.result = uint32_t(use->by);
        else if (use)
            *use = {};
        return true;
    }
    case 0x52c:
        // The cinematic's end (0x40e8b0): the director deleted (0x621ac0),
        // not letting its script on, and the flight interface given back
        // (the interface's command ToggleStratMapOff, +0x600); the teams'
        // flags it sets (+0x12a) and the sound's aren't kept here.
        _director.reset();
        _flight = true;
        return true;
    case 0x218:
        // The interface's markers' flags cleared (0x407bc0, 0x402800): none are kept here.
    case 0x464:
        // The objectives' file read for the screen (0x40a2c0, 0x527a70): its text isn't shown yet.
        return true;
    case 0x328:
        // A title shown (0x408c30, 0x50cab0): the count of those shown
        // before it ([0x7988f8], from 0), which nothing else reads or sets.
        call.result = _titles++;
        return true;
    case 0x458:
        // The objectives' screen put up (0x40a290, 0x525450: ObjectivesMode), or taken down with 0.
        _objectives = uint8_t(call.args[0]) != 0;
        return true;
    case 0x5f4:
    case 0x5f8:
        // (tracker, id): an objective's tracker put on an object, or taken
        // off (0x4ed7c0, 0x4ed060): 1 when ui/scriptinterface.xml's
        // ScriptInterfaceMode has an ObjectTracker of the name (0x4ecf00), else 0.
        call.result = _trackers.count(host.text(call.args[0])) ? 1 : 0;
        return true;
    case 0x174:
    case 0x180: {
        // A craft's shields (0x4092e0, 0x409350): -2 for no live craft or
        // none, -1 when their system's health is gone, 0 when it is
        // disabled; then +0x174 their system's health's fraction, +0x180
        // their hit points' (0 while they're down).
        const GameObject *o = _world.liveCraft(id(0));
        const Shields *sh = o && o->combat.shields.system.present ? &o->combat.shields : nullptr;
        if (!sh)
            call.real = -2;
        else if (sh->system.current == 0)
            call.real = -1;
        else if (sh->system.disabled)
            call.real = 0;
        else if (call.offset == 0x174)
            call.real = double(sh->system.current / sh->system.max);
        else
            call.real = sh->down ? 0 : double(sh->hitPoints / sh->maxHitPoints);
        return true;
    }
    case 0x178: {
        // A craft's hull's health's fraction (0x4093e0); 0 for no live craft, 1 for one without a hull.
        const GameObject *o = _world.liveCraft(id(0));
        if (!o)
            call.real = 0;
        else if (!o->combat.hull.present)
            call.real = 1;
        else
            call.real = double(o->combat.hull.current / o->combat.hull.max);
        return true;
    }
    case 0x1a0:
        // (id, fraction): a live craft's engines set to the fraction of
        // their most, as +0x1b0 sets the hull (0x40ca40, 0x40ca70).
        if (const GameObject *live = _world.liveCraft(id(0)))
            if (GameObject *o = _world.find(live->id); o->combat.engines.present) {
                ShipSystem &engines = o->combat.engines;
                const float delta = asFloat(call.args[1]) * engines.max - engines.current;
                if (delta < 0)
                    engines.damage(-delta, _world.combatSettings());
                else
                    engines.repair(delta, _world.combatSettings());
            }
        return true;
    case 0x1b0:
        // (id, fraction): a live craft's hull set to the fraction of its
        // most (0x40cb80, 0x40ca70), by damage or repair; its systems'
        // segments, which would round it, are none for STL12's crafts.
        if (const GameObject *live = _world.liveCraft(id(0)))
            if (GameObject *o = _world.find(live->id); o->combat.hull.present) {
                ShipSystem &hull = o->combat.hull;
                const float delta = asFloat(call.args[1]) * hull.max - hull.current;
                if (delta < 0)
                    hull.damage(-delta, _world.combatSettings());
                else
                    hull.repair(delta, _world.combatSettings());
                if (hull.current == 0)
                    _world.kill(*o);
            }
        return true;
    case 0x5e4: {
        // The target a live craft attacks (0x40d040, its AI's), the
        // player's from F; 0 for none.
        const GameObject *o = _world.liveCraft(id(0));
        call.result = o && _world.liveCraft(o->combat.target) ? uint32_t(o->combat.target) : 0;
        return true;
    }
    case 0x5e8: {
        // An object's sphere's radius (0x40d0f0); 0 for one not there or dead.
        const GameObject *o = _world.live(id(0));
        call.real = o ? double(o->radius) : 0;
        return true;
    }
    case 0x3dc:
        // (flag): [0x72fea8] set, its last value given (0x409ab0); 1 as
        // the program starts (its data's). The crafts' code reads it
        // (0x4a3930, 0x4a7820), for what isn't traced yet.
        call.result = _craftsFlag ? 1 : 0;
        _craftsFlag = uint8_t(call.args[0]) != 0;
        return true;
    case 0x5fc:
        // (team, flag): whether a team's crafts take damage, all nine's under 0 (0x40aee0).
        _world.setTeamDamaged(id(0), uint8_t(call.args[1]) != 0);
        return true;
    case 0x618:
        // (id, n): a live craft's byte +0x396 (0x40b0f0), which nothing in
        // STL12's run sets: 0 throughout the hosted program's trace.
        call.result = 0;
        return true;
    case 0x660:
        // The options' Tutorial (0x40b440 reads [0x7a3c00]+0x4c, which
        // 0x60aac2 sets): there are no options yet, and a fresh copy's is on.
        call.result = tutorial ? 1 : 0;
        return true;
    default:
        return false;
    }
}

} // namespace reluva::stlegacy
