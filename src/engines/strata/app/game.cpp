// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's flow: the title, starting and ending maps, the controls
// read into each tick, the menus, saving and loading. What it draws is
// in game_draw.cpp.

#include "engines/strata/app/game.h"

#include "common/binding_names.h"

#include "engines/strata/app/saves.h"
#include "engines/strata/app/pads.h"
#include "engines/strata/app/view.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <ctime>
#include <cstdio>

namespace reluva::strata {

namespace {

constexpr const char *kOptionsFile = "options.ini";
constexpr const char *kTitleMusic = "@drift";
// A meeting server lists games by this: Strata's are found apart from other engines'.
constexpr const char *kNetGame = "strata";
constexpr size_t kGamesShown = 6;

// When a game was saved, in the player's time zone: shown to them, never part of play.
std::string savedWhen(int64_t written) {
    const auto when = std::time_t(written);
    char text[32] = "";
    if (const std::tm *local = std::localtime(&when))
        std::strftime(text, sizeof text, "Saved %Y-%m-%d %H:%M", local);
    return text;
}

std::string clock(uint32_t ticks) {
    const uint32_t seconds = ticks / kTicRate;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%u:%02u", seconds / 60, seconds % 60);
    return buf;
}

std::string onOff(bool on) {
    return on ? "On" : "Off";
}

} // namespace

Game::Game(System &sys, Content &content, const GameTarget &target, AudioOut &audio, Canvas &canvas)
    : _sys(sys), _content(content), _target(target), _audio(audio), _canvas(canvas),
      _renderer(content.palette, content.textures) {
    _options.load(target.settings, target.savePath / kOptionsFile);
    _audio.setVolumes(_options.effectsVolume, _options.musicVolume);
    _actions = controls();
    _input.configure(_actions, target.settings);
    _input.setContext(kMenuContext);
    for (const input::Action &a : _actions)
        _held[a.id] = false;
}

bool Game::playing() const {
    return _mode == Mode::kPlaying && _menus.empty() && _world;
}

bool Game::pressed(const char *action) {
    const bool now = _input.value(action) > 0.5f;
    bool &was = _held[action];
    const bool press = now && !was;
    was = now;
    return press;
}

void Game::setContext() {
    const bool play = playing();
    if (_contextIsPlay != play) {
        _contextIsPlay = play;
        _input.setContext(play ? kPlayContext : kMenuContext);
        for (auto &[id, held] : _held)
            held = true; // nothing held into the new context counts as a press
    }
}

void Game::updateMouseMode() {
    const bool relative = playing();
    if (relative != _relativeMouse) {
        _relativeMouse = relative;
        _sys.setRelativeMouse(relative);
        _sys.setMouseCursorVisible(!relative);
        // Play turns the view by the mouse; the menus' pointer is free to leave the window.
        _sys.setMouseConfinementAllowed(relative);
    }
}

void Game::event(const Event &e) {
    _idleSince = _uiTick;
    if (playingDemo()) {
        // The press that stops it isn't the title menu's too.
        if (e.type == EventType::kMouseDown || (e.type == EventType::kKeyDown && !e.repeat))
            showTitle();
        return;
    }
    // A key typed isn't also a binding's: Escape would go back twice. Its release still goes, as any key's.
    if (!_menus.empty() && _menus.top().typing && typeInto(e))
        return;
    _input.event(e);
    if (!_menus.empty()) {
        if (e.type == EventType::kMouseMove && _menus.hover(e.mouseX, e.mouseY))
            _audio.playLocal(_content.sounds, Sound::kMenu);
        if (e.type == EventType::kMouseDown && e.button == MouseButton::kLeft && _menus.click(e.mouseX, e.mouseY))
            _audio.playLocal(_content.sounds, Sound::kMenuChoose);
        if (e.type == EventType::kMouseWheel && _menus.move(e.wheelY > 0 ? -1 : 1))
            _audio.playLocal(_content.sounds, Sound::kMenu);
        return;
    }
    const bool click = e.type == EventType::kMouseDown || (e.type == EventType::kKeyDown && !e.repeat);
    if (click && _mode == Mode::kTally && _uiTick - _tally.shownSince > 30)
        leaveTally();
    else if (click && _mode == Mode::kFinale && _uiTick > 60)
        showTitle();
}

void Game::update(uint64_t millis) {
    if (_lastMillis == 0 || millis < _lastMillis)
        _lastMillis = millis;
    const uint64_t elapsed = std::min<uint64_t>(millis - _lastMillis, 250);
    _lastMillis = millis;
    _uiMillis += elapsed;
    _uiTick = uint32_t(_uiMillis * 60 / 1000);
    ++_fpsFrames;
    if (millis - _fpsSince >= 1000) {
        _fps = _fpsFrames;
        _fpsFrames = 0;
        _fpsSince = millis;
    }
    setContext();
    updateMouseMode();
    updateNetwork(elapsed);
    GamepadState pad;
    // In split screen the pads are players 2 to 4's while they play; the first still works the menus.
    const bool padsPlay = split() && _mode == Mode::kPlaying && _menus.empty();
    _input.controller(0, !padsPlay && _sys.readGamepad(0, pad) ? &pad : nullptr);

    // Text comes in only while a menu is typing, so that keys don't type into a window that isn't waiting for it.
    const bool typing = !_menus.empty() && _menus.top().typing;
    if (typing != _textInput) {
        _textInput = typing;
        _sys.setTextInput(typing);
    }
    // A network game goes on under a menu, as the others' do: this player just does nothing.
    const auto playOnUnder = [&] {
        if (_netWorld && _mode == Mode::kPlaying && _world) {
            _ticksDue += double(elapsed) * kTicRate / 1000.0;
            netTicks(TickInput(), TickInput());
        }
    };
    if (typing) {
        playOnUnder();
        _input.beginFrame();
        return;
    }
    // The title's demos, after a while with nothing pressed or moved.
    constexpr uint32_t kAttractTics = 20 * 60;
    if (_mode == Mode::kTitle && _menus.size() == 1 && _uiTick - _idleSince > kAttractTics) {
        _idleSince = _uiTick;
        playNextDemo();
    }
    if (!_menus.empty()) {
        // The world holds still under a menu, and the time towards its next tick with it: a view drawn so far
        // between ticks goes on from there, not back to the last tick's start.
        Sound s = Sound::kNone;
        if (pressed("menu_up") && _menus.move(-1))
            s = Sound::kMenu;
        if (pressed("menu_down") && _menus.move(1))
            s = Sound::kMenu;
        if (pressed("menu_left") && _menus.adjust(-1))
            s = Sound::kMenu;
        if (pressed("menu_right") && _menus.adjust(1))
            s = Sound::kMenu;
        if (pressed("menu_select") && _menus.choose())
            s = Sound::kMenuChoose;
        if (pressed("menu_back") && _menus.back())
            s = Sound::kMenuChoose;
        _audio.playLocal(_content.sounds, s);
        _titleAngle += float(elapsed) * 0.00012f;
        playOnUnder();
        _input.beginFrame();
        return;
    }

    switch (_mode) {
    case Mode::kTitle:
        openTitleMenu();
        break;
    case Mode::kTally:
    case Mode::kFinale: {
        const bool go = pressed("menu_select") || pressed("menu_back");
        if (go && _mode == Mode::kTally && _uiTick - _tally.shownSince > 30)
            leaveTally();
        else if (go && _mode == Mode::kFinale && _uiTick > 60)
            showTitle();
        break;
    }
    case Mode::kPlaying: {
        if (playingDemo()) {
            _ticksDue += double(elapsed) * kTicRate / 1000.0;
            for (int ran = 0; _ticksDue >= 1 && ran < 8; ++ran) {
                _ticksDue -= 1;
                if (!_run->step()) {
                    showTitle();
                    break;
                }
                if (_run->starts() != _runStarts)
                    beginMap();
                playSounds();
            }
            _ticksDue = std::min(_ticksDue, 1.0);
            _frac = float(_ticksDue);
            break;
        }
        // The mouse's motion no tick has taken yet, kept through a frame that goes no further: the view has
        // shown it, so the next tick still takes it.
        const auto holdMouse = [this] {
            _heldTurn = mouseTurn();
            _heldLook = mouseLook();
        };
        if (pressed("pause_menu")) {
            holdMouse();
            openPauseMenu();
            break;
        }
        if (pressed("automap"))
            _automap = !_automap;
        if (pressed("say") && _net) {
            holdMouse();
            openSayMenu();
            break;
        }
        if (_input.value("map_zoom_in") > 0.5f)
            _mapZoom = std::min(4.0f, _mapZoom * (1 + float(elapsed) * 0.002f));
        if (_input.value("map_zoom_out") > 0.5f)
            _mapZoom = std::max(0.04f, _mapZoom / (1 + float(elapsed) * 0.002f));
        // Any player's Start pauses the game for all.
        bool padPause = false;
        for (int i = 1; split() && i < _world->players(); ++i) {
            GamepadState p;
            if (_sys.readGamepad(i - 1, p) && padStart(p, _padHeld[size_t(i)])) {
                _padHeld[size_t(i)] = p.buttons;
                padPause = true;
            }
        }
        if (padPause) {
            holdMouse();
            openPauseMenu();
            break;
        }
        if (pressed("quicksave"))
            saveGame(kQuickSave);
        if (pressed("quickload")) {
            holdMouse();
            if (Error e = loadGame(kQuickSave))
                _world->message(e.message);
            break;
        }
        _ticksDue += double(elapsed) * kTicRate / 1000.0;
        if (_ticksDue < 1) {
            // Nothing read: the mouse's motion and the presses wait for the next tick.
            _frac = float(_ticksDue);
            return;
        }
        TickInput in = readInput();
        // The others' pads are read once a frame, as the keys are; their presses count once too.
        std::vector<TickInput> inputs{in};
        for (int i = 1; i < _world->players(); ++i) {
            GamepadState p;
            inputs.push_back(_sys.readGamepad(i - 1, p) ? padInput(p, _padHeld[size_t(i)], _options.alwaysRun)
                                                        : TickInput());
        }
        if (_netWorld) {
            // The mouse's motion and the presses go in once; the keys held, every tick.
            TickInput rest = in;
            rest.turn = _keyTurn;
            rest.look = _keyLook;
            rest.weapon = -1;
            rest.cycle = 0;
            rest.itemCycle = 0;
            rest.useItem = false;
            rest.centre = false;
            _heldTurn = 0;
            _heldLook = 0;
            netTicks(in, rest);
            break;
        }
        float mouseTurned = mouseTurn();
        // What the view showed of the mouse's look, which stops at the most there is. A tick that centres the
        // view takes none of it, but eases level from it.
        const float pitch = _world->playerState(me()).pitch;
        float mouseLooked = std::clamp(pitch + mouseLook(), -rules::kMaxPitch, rules::kMaxPitch) - pitch;
        _heldTurn = 0;
        _heldLook = 0;
        int ran = 0;
        while (_ticksDue >= 1 && ran < 8 && _mode == Mode::kPlaying && _world) {
            // A dead player's tick takes no turning.
            const bool alive = _world->player(me()).health > 0;
            // The pads' presses count once, as the keys' do.
            const auto pressesTaken = [&inputs] {
                for (size_t i = 1; i < inputs.size(); ++i) {
                    inputs[i].weapon = -1;
                    inputs[i].cycle = 0;
                    inputs[i].itemCycle = 0;
                    inputs[i].useItem = false;
                    inputs[i].centre = false;
                }
            };
            if (_run) {
                inputs[0] = in;
                _run->tick(inputs, _cheatsChosen);
                _cheatsChosen = 0;
                pressesTaken();
                if (_run->starts() != _runStarts) {
                    beginMap();
                    break;
                }
            } else if (_loopback) {
                inputs[0] = in;
                for (size_t i = 0; i < inputs.size(); ++i)
                    _loopback->give(int(i), inputs[i]);
                // Waiting for a player's input, as a machine would for the network: the time due waits too.
                if (!_loopback->step(_uiMillis))
                    break;
                pressesTaken();
                if (const auto d = _loopback->desync(); d && !_desyncTold) {
                    _desyncTold = true;
                    _world->message("Out of step with player " + std::to_string(d->player + 1) + "'s world at tick " +
                                    std::to_string(d->tick) + ".");
                }
            } else {
                inputs[0] = in;
                _world->tick(inputs);
                pressesTaken();
            }
            _tickedTurn = alive ? mouseTurned : 0;
            _tickedLook = alive ? mouseLooked : 0;
            mouseTurned = 0;
            mouseLooked = 0;
            // The mouse's motion and the presses count once; the keys held, every tick.
            in.turn = _keyTurn;
            in.look = _keyLook;
            in.weapon = -1;
            in.cycle = 0;
            in.itemCycle = 0;
            in.useItem = false;
            in.centre = false;
            _ticksDue -= 1;
            ++ran;
            playSounds();
            tickPlay();
        }
        _ticksDue = std::min(_ticksDue, 1.0);
        _frac = float(_ticksDue);
        break;
    }
    }
    _input.beginFrame();
}

TickInput Game::readInput() {
    TickInput in;
    const bool runHeld = _input.value("run") > 0.5f;
    in.run = _options.alwaysRun != runHeld;
    in.forward = std::clamp(_input.value("forward") - _input.value("back"), -1.0f, 1.0f);
    in.strafe = std::clamp(_input.value("strafe_right") - _input.value("strafe_left"), -1.0f, 1.0f);
    _keyTurn = (_input.value("turn_left") - _input.value("turn_right")) * (in.run ? 0.06f : 0.04f);
    _keyLook = (_input.value("look_up") - _input.value("look_down")) * 0.012f;
    in.turn = _keyTurn + mouseTurn();
    in.look = _keyLook + mouseLook();
    in.fire = _input.value("fire") > 0.5f;
    in.use = _input.value("use") > 0.5f;
    in.jump = _input.value("jump") > 0.5f;
    in.crouch = _input.value("crouch") > 0.5f;
    in.centre = pressed("center_view");
    for (int w = 0; w < kWeapons; ++w)
        if (pressed(("weapon_" + std::to_string(w + 1)).c_str()))
            in.weapon = w;
    if (pressed("next_weapon"))
        in.cycle = 1;
    if (pressed("prev_weapon"))
        in.cycle = -1;
    in.useItem = pressed("use_item");
    if (pressed("next_item"))
        in.itemCycle = 1;
    if (pressed("prev_item"))
        in.itemCycle = -1;
    return in;
}

// The mouse's motion since the last tick took it, as the next will: radians, and heights of the picture.
float Game::mouseTurn() const {
    const float sens = float(_options.sensitivity) / 5.0f;
    return _heldTurn - _input.value("mouse_turn") * 0.0025f * sens;
}

float Game::mouseLook() const {
    if (!_options.mouseLook)
        return _heldLook;
    const float sens = float(_options.sensitivity) / 5.0f;
    return _heldLook - _input.value("mouse_look") * 0.0016f * sens * (_options.invertMouse ? -1.0f : 1.0f);
}

Camera Game::camera(int player) const {
    if (!_world || player < 0 || player >= _world->players())
        return {};
    // Only this machine's player has the mouse; in lockstep it's played the delay later, and shown then.
    if (player != me() || _loopback || _net)
        return playerCamera(*_world, _frac, {}, player);
    MouseView mouse{_tickedTurn, _tickedLook, 0, 0};
    // The next tick turns the player by exactly what the mouse has moved: drawn now, that's no guess. A dead
    // player's tick won't.
    if (_world->player(player).health > 0) {
        mouse.pendingTurn = mouseTurn();
        mouse.pendingLook = mouseLook();
    }
    return playerCamera(*_world, _frac, mouse);
}

std::vector<Panel> Game::panels(int screenW, int screenH) const {
    // A network game's other players are on their own screens.
    const int n = _world && !_net ? _world->players() : 1;
    if (n <= 1)
        return {{0, 0, screenW, screenH}};
    const int halfH = screenH / 2;
    // Two one above the other, so each keeps the screen's width; three or four in its quarters.
    if (n == 2)
        return {{0, 0, screenW, halfH}, {0, halfH, screenW, screenH - halfH}};
    const int halfW = screenW / 2;
    std::vector<Panel> out{{0, 0, halfW, halfH},
                           {halfW, 0, screenW - halfW, halfH},
                           {0, halfH, halfW, screenH - halfH},
                           {halfW, halfH, screenW - halfW, screenH - halfH}};
    out.resize(size_t(n));
    return out;
}

std::unique_ptr<World> Game::makeWorld(Level &level, int skill, const std::vector<Inventory> &carried) {
    GameRules rules = _rules;
    // A network game's worlds are made the same on every machine: their seeds, and the host's autoaim.
    const bool net = _net && _net->state() == NetSession::State::kPlaying;
    _seed = net ? _net->newWorld() : uint32_t(_sys.getMillis()) * 2654435761u + 1;
    auto world = std::make_unique<World>(level, _content.things, _content.textures, skill, rules, carried, _seed);
    world->autoaim = net ? _net->started().autoaim : _options.autoaim;
    if (net)
        world->setNames(_net->names());
    world->steadyLights = _options.lessFlashing;
    world->viewBob = float(_options.viewBob) / 100.0f;
    return world;
}

std::vector<Inventory> Game::carried() const {
    std::vector<Inventory> out;
    for (int i = 0; _world && i < _world->players(); ++i)
        out.push_back(_world->inventory(i));
    return out;
}

void Game::tickPlay() {
    if (!_world)
        return;
    if (_world->restartRequested()) {
        restartMap();
        return;
    }
    if (_world->exit() == Exit::kTravel && !_testing)
        travel();
    else if (_world->exit() != Exit::kNone)
        endMap();
}

void Game::restartMap() {
    if (_testing) {
        testPlay(_testLevel, _mapName, _testFrom, _skill);
        return;
    }
    // Classic Rules: a death costs a life, and the map starts again with the kit a game starts with and the score
    // it was started with; the last life lost, the game's over.
    const bool classic = _rules.classic && !several() && _world && _world->player().health <= 0;
    if (classic) {
        const int lives = _world->playerState().lives - 1;
        const int score = _startInventories.empty() ? 0 : _startInventories[0].score;
        if (lives < 1) {
            gameOver(_world->playerState().score);
            return;
        }
        Inventory kit;
        kit.score = score;
        kit.lives = lives;
        _startInventories = {kit};
    }
    if (_floors.arrival.empty()) {
        if (Error e = startMap(_mapName, _startInventories, false))
            showMessage("Can't start the map again", e.message);
        return;
    }
    auto level = std::make_unique<Level>();
    Error e = loadMap(_content.project.mapFile(_mapName), _content.textures, *level);
    auto world = makeWorld(*level, _skill, _startInventories);
    if (!e)
        e = worldFromBytes(_floors.arrival, *world);
    if (e) {
        showMessage("Can't start the map again", e.message);
        return;
    }
    if (classic)
        world->carry(_startInventories[0]);
    stopRecording();
    _level = std::move(level);
    _world = std::move(world);
    beginMap();
}

const std::vector<std::string> &Game::floors() const {
    static const std::vector<std::string> kNoFloors;
    if (_episode < 0 || size_t(_episode) >= _content.project.episodes.size())
        return kNoFloors;
    return _content.project.episodes[size_t(_episode)].floors;
}

int Game::floorHere() const {
    if (_episode < 0 || size_t(_episode) >= _content.project.episodes.size())
        return 0;
    return _content.project.episodes[size_t(_episode)].floorOf(_mapName);
}

void Game::travel() {
    const int to = _world->travelTo();
    _world->stay();
    const int here = floorHere();
    if (here == 0) {
        _world->message("This goes to no floor: the map isn't one of the episode's floors.");
    } else if (to == 0) {
        openFloorMenu();
    } else if (to == here) {
        _world->message("You're on that floor.");
    } else if (to < 0 || to > int(floors().size())) {
        _world->message("There's no floor " + std::to_string(to) + ".");
    } else if (Error e = goToFloor(to)) {
        showMessage("Can't go to that floor", e.message);
    }
}

// The floors reached are offered, and the one above the highest of them: the episode goes up a floor at a time,
// coming back down to any as the player likes.
void Game::openFloorMenu() {
    const std::vector<std::string> &all = floors();
    const int here = floorHere();
    const Episode &episode = _content.project.episodes[size_t(_episode)];
    int highest = here;
    for (const auto &[name, bytes] : _floors.left)
        highest = std::max(highest, episode.floorOf(name));
    Menu m;
    m.title = "Floors";
    for (int i = 1; i <= int(all.size()); ++i) {
        Level level;
        const std::string &name = all[size_t(i - 1)];
        const bool reads = !loadMap(_content.project.mapFile(name), _content.textures, level);
        const std::string title = reads && !level.info.title.empty() ? level.info.title : name;
        m.items.push_back({std::to_string(i) + ": " + title + (i == here ? " (Here)" : ""),
                           [this, i] {
                               _menus.clear();
                               if (Error e = goToFloor(i))
                                   showMessage("Can't go to that floor", e.message);
                           },
                           {},
                           {},
                           reads && i != here && i <= highest + 1});
    }
    m.items.push_back({"Stay Here", [this] { _menus.pop(); }, {}, {}, true});
    // The floor above, or on the top floor Stay Here.
    m.selected = here < int(all.size()) && m.items[size_t(here)].enabled ? here : int(m.items.size()) - 1;
    _menus.push(std::move(m));
}

Error Game::goToFloor(int floor) {
    const std::vector<std::string> &all = floors();
    if (floor < 1 || floor > int(all.size()))
        return Error::fail("there's no floor " + std::to_string(floor));
    const std::string name = all[size_t(floor - 1)];
    const int from = floorHere();
    auto level = std::make_unique<Level>();
    if (Error e = loadMap(_content.project.mapFile(name), _content.textures, *level))
        return e;
    const std::vector<Inventory> carrying = carried();
    auto world = makeWorld(*level, _skill, carrying);
    const Episode &episode = _content.project.episodes[size_t(_episode)];
    const auto keptAs = [&](const std::string &map) {
        return std::find_if(_floors.left.begin(), _floors.left.end(),
                            [&](const auto &f) { return episode.floorOf(f.first) == episode.floorOf(map); });
    };
    if (auto kept = keptAs(name); kept != _floors.left.end()) {
        if (Error e = worldFromBytes(kept->second, *world))
            return e;
        for (int i = 0; i < world->players() && size_t(i) < carrying.size(); ++i)
            world->carry(carrying[size_t(i)], i);
    }
    // Come up or down to a floor, the player stands where its destination for the floor left is, if it has one; a
    // floor come back to without one, where they left it.
    world->arrive(from);
    world->holdUse();
    stopRecording();
    std::vector<uint8_t> left = worldBytes(*_world);
    if (auto was = keptAs(_mapName); was != _floors.left.end())
        was->second = std::move(left);
    else
        _floors.left.emplace_back(_mapName, std::move(left));
    if (auto now = keptAs(name); now != _floors.left.end())
        _floors.left.erase(now);
    _level = std::move(level);
    _world = std::move(world);
    _mapName = name;
    _startInventories = carrying;
    _floors.arrival = worldBytes(*_world);
    beginMap();
    saveGame(kAutoSave);
    return Error::success();
}

void Game::playSounds() {
    if (!_world)
        return;
    const std::vector<SoundEvent> events = _world->takeSounds();
    if (events.empty())
        return;
    // In split screen each sound is heard by the player nearest it, as they'd hear it: one speaker for all,
    // so not by every player at once. A player's own are theirs.
    std::vector<std::vector<SoundEvent>> by(size_t(_world->players()));
    for (const SoundEvent &e : events) {
        if (_net) {
            // On this machine, all are this player's to hear; the others' own are where they are.
            SoundEvent heard = e;
            heard.local = e.local && e.actor == me();
            by[size_t(me())].push_back(heard);
            continue;
        }
        size_t nearest = 0;
        if (e.local && _world->isPlayer(e.actor)) {
            nearest = size_t(e.actor);
        } else {
            for (int i = 1; i < _world->players(); ++i)
                if (length(_world->player(i).pos - e.pos) < length(_world->player(int(nearest)).pos - e.pos))
                    nearest = size_t(i);
        }
        SoundEvent heard = e;
        // Another player's own sound is where they are, to the one hearing it.
        heard.local = e.local && size_t(e.actor) == nearest;
        by[nearest].push_back(heard);
    }
    for (int i = 0; i < _world->players(); ++i) {
        if (by[size_t(i)].empty())
            continue;
        const Actor &p = _world->player(i);
        const Acoustics acoustics = listen(_world->level(), p.sector, p.pos, _content.textures.sky());
        // Captions are this machine's first player's: they're drawn in their part of the screen.
        if (_options.captions && i == me())
            caption(hear(by[size_t(i)], p.pos, p.angle, &acoustics));
        _audio.play(_content.sounds, by[size_t(i)], p.pos, p.angle, &acoustics);
    }
}

void Game::caption(const std::vector<Heard> &heard) {
    for (const Heard &h : heard) {
        const std::string &text = _content.sounds.caption(h.sound);
        if (text.empty())
            continue;
        // One line a caption: the same again moves it to the newest, from where it was heard this time.
        auto same = std::find_if(_captions.begin(), _captions.end(), [&](const Caption &c) { return c.text == text; });
        if (same != _captions.end())
            _captions.erase(same);
        _captions.push_back({text, h.bearing, h.local, _uiMillis + kCaptionMillis});
        if (_captions.size() > kMaxCaptions)
            _captions.erase(_captions.begin());
    }
}

Error Game::startMap(const std::string &name, const std::vector<Inventory> &inventories, bool autosave) {
    stopRecording();
    auto level = std::make_unique<Level>();
    if (Error e = loadMap(_content.project.mapFile(name), _content.textures, *level))
        return e;
    auto world = makeWorld(*level, _skill, inventories);
    _level = std::move(level);
    _world = std::move(world);
    _mapName = name;
    _startInventories = inventories;
    _floors.arrival = floorHere() ? worldBytes(*_world) : std::vector<uint8_t>();
    beginMap();
    if (autosave && !_testing)
        saveGame(kAutoSave);
    return Error::success();
}

// What starting a map sets of the game about the world, whoever made it: the game, or a recording's run.
void Game::startLockstep() {
    _loopback.reset();
    _desyncTold = false;
    if (!several() || _splitLag < 0 || _run || !_world)
        return;
    Level map;
    if (loadMap(_content.project.mapFile(_mapName), _content.textures, map))
        return;
    LoopbackPlay::Setup s;
    s.catalog = &_content.things;
    s.textures = &_content.textures;
    s.skill = _skill;
    s.rules = _rules;
    s.inventories = _startInventories;
    s.seed = _seed;
    s.lagMillis = uint64_t(_splitLag);
    s.start = worldBytes(*_world);
    _loopback = std::make_unique<LoopbackPlay>(*_world, map, s, [this] { return _uiMillis; });
}

void Game::beginMap() {
    _captions.clear();
    startLockstep();
    if (_run) {
        _runStarts = _run->starts();
        _world->viewBob = float(_options.viewBob) / 100.0f;
        _world->steadyLights = _options.lessFlashing;
    }
    _mode = Mode::kPlaying;
    _menus.clear();
    _automap = false;
    _ticksDue = 0;
    _tickedTurn = 0;
    _tickedLook = 0;
    _heldTurn = 0;
    _heldLook = 0;
    _padHeld.fill(~0u);
    _audio.stopEffects();
    _audio.music(_content.project, _level->info.music);
    _world->message(_level->info.title.empty() ? _mapName : _level->info.title);
    _savedAt = _world->time();
}

void Game::startRecording() {
    stopRecording();
    _run = std::make_unique<RecordingRun>(_content.project, _content.textures, _content.things, _level, _world);
    RecordingHeader h;
    h.project = _content.project.title;
    h.map = _mapName;
    h.skill = _skill;
    h.seed = uint32_t(_sys.getMillis()) * 2654435761u + 1;
    h.inventory = _startInventories.empty() ? Inventory() : _startInventories[0];
    h.autoaim = _options.autoaim;
    h.rules = _rules;
    for (size_t i = 1; i < size_t(_rules.players); ++i)
        h.others.push_back(i < _startInventories.size() ? _startInventories[i] : Inventory());
    _cheatsChosen = 0;
    if (_net) {
        // Every machine would have to start the map again: this one records from the world as it is.
        h.rules = _world->rules();
        h.autoaim = _world->autoaim;
        h.names = _net->names();
        h.names.resize(size_t(h.rules.players));
        h.others.resize(size_t(h.rules.players - 1));
        _run->recordFromHere(h);
        _runStarts = _run->starts();
        _menus.clear();
        _world->message("Recording a demo: the pause menu stops it.");
        return;
    }
    if (Error e = _run->record(h)) {
        _run.reset();
        showMessage("Can't record", e.message);
        return;
    }
    beginMap();
    _world->message("Recording a demo: the pause menu stops it.");
}

void Game::stopRecording() {
    if (!_run)
        return;
    const std::unique_ptr<RecordingRun> run = std::move(_run);
    if (run->playing() || run->recording().ticks.empty())
        return;
    const auto folder = _target.savePath / kDemosFolder;
    std::filesystem::path file;
    for (int n = 1; file.empty() || std::filesystem::exists(file); ++n)
        file = folder / (_mapName + "-" + std::to_string(n) + kRecordingExtension);
    if (Error e = writeRecording(file, run->recording())) {
        if (_world)
            _world->message(e.message);
        return;
    }
    _lastRecording = file;
    if (_world)
        _world->message("Recorded " + file.filename().string() + " in the save folder's demos.");
}

Error Game::playDemo(const std::filesystem::path &file) {
    Recording r;
    if (Error e = readRecording(file, r))
        return e;
    stopRecording();
    auto run = std::make_unique<RecordingRun>(_content.project, _content.textures, _content.things, _level, _world);
    if (Error e = run->play(std::move(r))) {
        showTitle();
        return e;
    }
    _run = std::move(run);
    // Played on one screen, split between its players, a network game's too.
    _rules = _run->recording().header.rules;
    _testing = false;
    _floors = {};
    _mapName = _run->recording().header.map;
    _skill = _run->recording().header.skill;
    beginMap();
    return Error::success();
}

// The project's demos, then those recorded in the save folder, each in turn; those that can't be played passed by.
void Game::playNextDemo() {
    std::vector<std::filesystem::path> files;
    for (const auto &folder : {_content.project.folder(kDemosFolder), _target.savePath / kDemosFolder}) {
        std::vector<std::filesystem::path> here;
        std::error_code ec;
        for (std::filesystem::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec))
            if (i->path().extension() == kRecordingExtension)
                here.push_back(i->path());
        std::stable_sort(here.begin(), here.end(), [](const auto &a, const auto &b) { return a < b; });
        files.insert(files.end(), here.begin(), here.end());
    }
    for (size_t tried = 0; tried < files.size(); ++tried)
        if (!playDemo(files[_nextDemo++ % files.size()]))
            return;
}

Error Game::newGame(int episode, int skill) {
    if (_content.project.episodes.empty())
        return Error::fail("the project has no episodes");
    _episode = std::clamp(episode, 0, int(_content.project.episodes.size()) - 1);
    _skill = std::clamp(skill, 0, kSkills - 1);
    _testing = false;
    _floors = {};
    _rules = GameRules();
    _rules.classic = _options.classicRules;
    return startMap(_content.project.episodes[size_t(_episode)].start, {}, true);
}

Error Game::newSplitGame(const GameRules &rules, const std::string &map, int skill, int lockstepLag) {
    if (rules.players < 2 || rules.players > kMaxPlayers || rules.mode == PlayMode::kSingle)
        return Error::fail("a split screen game is of 2 to 4 players, in co-op or deathmatch");
    _rules = rules;
    _skill = std::clamp(skill, 0, kSkills - 1);
    _episode = 0;
    _testing = false;
    _floors = {};
    _padHeld.fill(~0u);
    _splitLag = std::max(-1, lockstepLag);
    // A map not of the first episode's floors plays on as any other, by its next.
    if (Error e = startMap(map, {}, false)) {
        _rules = GameRules();
        return e;
    }
    return Error::success();
}

void Game::testPlay(const Level &level, const std::string &mapName, std::optional<Camera> from, int skill) {
    stopRecording();
    _testing = true;
    _floors = {};
    _testLevel = level;
    _testFrom = from;
    _skill = skill;
    _mapName = mapName;
    _level = std::make_unique<Level>(level);
    _rules = GameRules();
    _loopback.reset();
    _world = makeWorld(*_level, _skill, {});
    if (from)
        _world->placePlayer(from->pos, from->angle);
    _startInventories.clear();
    _mode = Mode::kPlaying;
    _menus.clear();
    _automap = false;
    _ticksDue = 0;
    _tickedTurn = 0;
    _tickedLook = 0;
    _heldTurn = 0;
    _heldLook = 0;
    _audio.stopEffects();
    _audio.music(_content.project, _level->info.music);
    _world->message("Testing " + mapName + ": Escape for the menu, and the way back to the editor.");
}

void Game::gameOver(int score) {
    showTitle();
    showMessage("Game Over", "Your score: " + std::to_string(score) + ".");
}

Game::Bonus Game::bonusFor(const World &world, int par) {
    const PlayerState &ps = world.playerState();
    Bonus b;
    const auto perfect = [](int got, int total) { return total > 0 && got >= total ? kPerfectBonus : 0; };
    b.kills = perfect(ps.kills, world.totalKills());
    b.items = perfect(ps.items, world.totalItems());
    b.secrets = perfect(ps.secrets, world.totalSecrets());
    const int seconds = int(world.time() / kTicRate);
    b.time = par > seconds ? (par - seconds) * kParPoints : 0;
    return b;
}

void Game::endMap() {
    stopRecording();
    if (_testing) {
        _request = Request::kEditor;
        return;
    }
    // The episode's floors end with it, or with any exit from them: another episode's floors start afresh.
    _floors = {};
    const PlayerState &ps = _world->playerState(me());
    Tally t;
    t.title = _level->info.title.empty() ? _mapName : _level->info.title;
    t.next = _world->exit() == Exit::kSecret && !_level->info.secretNext.empty() ? _level->info.secretNext
                                                                                 : _level->info.next;
    t.kills = ps.kills;
    t.totalKills = _world->totalKills();
    t.items = ps.items;
    t.totalItems = _world->totalItems();
    t.secrets = ps.secrets;
    t.totalSecrets = _world->totalSecrets();
    t.helped = ps.helped;
    t.harmed = ps.harmed;
    t.totalPeople = _world->totalPeople();
    t.ticks = _world->time();
    t.par = _level->info.par;
    t.shownSince = _uiTick;
    // Classic Rules' bonuses go to the score before it's carried on.
    t.classic = _rules.classic && !several();
    if (t.classic && _world->player().health > 0) {
        t.bonus = bonusFor(*_world, t.par);
        _world->award(0, t.bonus.kills + t.bonus.items + t.bonus.secrets + t.bonus.time);
    }
    t.score = ps.score;
    t.lives = ps.lives;
    t.inventories = carried();
    t.mode = _rules.mode;
    for (int i = 0; several() && i < _world->players(); ++i) {
        const PlayerState &each = _world->playerState(i);
        t.scores.push_back({each.kills, each.items, each.secrets, _world->frags(i)});
    }
    if (!t.next.empty()) {
        Level next;
        if (!loadMap(_content.project.mapFile(t.next), _content.textures, next))
            t.nextTitle = next.info.title.empty() ? t.next : next.info.title;
        else
            t.next.clear();
    }
    _tally = t;
    _mode = Mode::kTally;
    _audio.stopEffects();
    _audio.music(_content.project, "@victory");
}

void Game::leaveTally() {
    if (_tally.next.empty()) {
        // The game's over, on every machine at once: nothing to say.
        _net.reset();
        _netWorld = false;
        _mode = Mode::kFinale;
        _uiMillis = 0;
        _uiTick = 0;
        _loopback.reset();
        _world.reset();
        _level.reset();
        return;
    }
    if (Error e = startMap(_tally.next, _tally.inventories, true)) {
        showTitle();
        showMessage("Can't start the next map", e.message);
    }
}

bool Game::typeInto(const Event &e) {
    std::string &text = *_menus.top().typing;
    if (e.type == EventType::kTextInput) {
        std::string add;
        for (const char *p = e.text; *p; ++p)
            if (static_cast<unsigned char>(*p) >= 0x20 && *p != 0x7f)
                add += *p;
        if (text.size() + add.size() <= _menus.top().most)
            text += add;
        return true;
    }
    if (e.type != EventType::kKeyDown)
        return false;
    if (e.key == key::kBackspace) {
        // A whole character: its UTF-8 continuation bytes are 10xxxxxx.
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xc0) == 0x80)
            text.pop_back();
        if (!text.empty())
            text.pop_back();
    } else if (e.key == key::kReturn || e.key == key::kKpEnter) {
        if (_menus.choose())
            _audio.playLocal(_content.sounds, Sound::kMenuChoose);
    } else if (e.key == key::kEscape) {
        if (_menus.back())
            _audio.playLocal(_content.sounds, Sound::kMenuChoose);
    }
    return true;
}

void Game::saveGame(const std::string &id, const std::string &name) {
    if (!_world || _testing)
        return;
    if (_net) {
        if (id != kAutoSave)
            _world->message("A network game can't be saved.");
        return;
    }
    // Several players come back after a death, so a game of theirs can be saved with one dead.
    if (!several() && _world->player().health <= 0) {
        _world->message("You can't save while dead.");
        return;
    }
    SaveHeader h;
    h.mapTitle = _level->info.title.empty() ? _mapName : _level->info.title;
    const std::string players =
        !several() ? ""
                   : ", " + std::string(_rules.mode == PlayMode::kDeathmatch ? "deathmatch" : "co-op") + " for " +
                         std::to_string(_rules.players);
    h.label = name.empty() ? h.mapTitle + players + ", " + skillName(_skill) + ", " + clock(_world->time()) : name;
    // A map's start save is made before its view is first drawn: the last map's view would be wrong.
    if (id != kAutoSave)
        h.thumbnail = thumbnailOf(_frame);
    h.map = _mapName;
    h.project = _content.project.title;
    h.skill = _skill;
    h.episode = _episode;
    h.ticks = _world->time();
    const Inventory start = _startInventories.empty() ? Inventory() : _startInventories[0];
    std::vector<Inventory> others;
    for (size_t i = 1; i < size_t(_world->players()); ++i)
        others.push_back(i < _startInventories.size() ? _startInventories[i] : Inventory());
    if (Error e = writeSave(_target.savePath, id, h, start, *_world, kSaveVersion, _floors, others)) {
        _world->message("Not saved: " + e.message);
        return;
    }
    _savedAt = _world->time();
    if (id != kAutoSave)
        _world->message(id == kQuickSave ? "Quicksaved." : "Game saved.");
}

Error Game::loadGame(const std::string &id) {
    if (!validSaveId(id))
        return Error::fail("there's no saved game " + id);
    // A saved game is for one: loading it leaves a network game.
    _net.reset();
    _netWorld = false;
    const auto file = saveFile(_target.savePath, id);
    SaveHeader h;
    if (Error e = readSaveHeader(file, h))
        return e;
    if (h.project != _content.project.title)
        return Error::fail("that game was saved in another project, " + h.project);
    auto level = std::make_unique<Level>();
    if (Error e = loadMap(_content.project.mapFile(h.map), _content.textures, *level))
        return e;
    auto world = std::make_unique<World>(*level, _content.things, _content.textures, h.skill, Inventory(), 1);
    Inventory start;
    KeptFloors floors;
    std::vector<Inventory> others;
    if (Error e = readSave(file, h, start, *world, &floors, &others))
        return e;
    world->autoaim = _options.autoaim;
    world->steadyLights = _options.lessFlashing;
    world->viewBob = float(_options.viewBob) / 100.0f;
    stopRecording();
    // The lockstep test's worlds were of the game left; a split screen game loaded is played as one world.
    _loopback.reset();
    _desyncTold = false;
    _level = std::move(level);
    _world = std::move(world);
    _mapName = h.map;
    _skill = h.skill;
    _episode = std::clamp(h.episode, 0, std::max(0, int(_content.project.episodes.size()) - 1));
    _rules = _world->rules();
    _startInventories = {start};
    _startInventories.insert(_startInventories.end(), others.begin(), others.end());
    _padHeld.fill(~0u);
    _floors = std::move(floors);
    _testing = false;
    _mode = Mode::kPlaying;
    _menus.clear();
    _automap = false;
    _ticksDue = 0;
    _tickedTurn = 0;
    _tickedLook = 0;
    _heldTurn = 0;
    _heldLook = 0;
    _audio.stopEffects();
    _audio.music(_content.project, _level->info.music);
    _savedAt = _world->time();
    _world->message("Loaded: " + h.label);
    return Error::success();
}

void Game::showTitle() {
    stopRecording();
    _idleSince = _uiTick;
    _mode = Mode::kTitle;
    _loopback.reset();
    _net.reset();
    _netWorld = false;
    _meetingHost = nullptr;
    _world.reset();
    _level.reset();
    _testing = false;
    _floors = {};
    _menus.clear();
    if (!_titleLevel && !_content.project.episodes.empty()) {
        auto level = std::make_unique<Level>();
        if (!loadMap(_content.project.mapFile(_content.project.episodes[0].start), _content.textures, *level))
            _titleLevel = std::move(level);
    }
    _audio.stopEffects();
    _audio.music(_content.project, kTitleMusic);
    openTitleMenu();
}

void Game::resume() {
    // The opposite of what's wanted, so the next update sets it.
    _relativeMouse = !playing();
    _contextIsPlay = !playing();
    _lastMillis = 0;
    _sys.setTextInput(false);
    _textInput = false;
}

void Game::showMessage(const std::string &title, const std::string &text) {
    Menu m;
    m.title = title;
    m.footer = text;
    m.items.push_back({"OK", [this] { _menus.pop(); }, {}, {}, true});
    _menus.push(std::move(m));
}

void Game::confirm(const std::string &question, std::function<void()> yes) {
    Menu m;
    m.title = "Are You Sure?";
    m.footer = question;
    m.items.push_back({"Yes",
                       [this, yes = std::move(yes)] {
                           _menus.pop();
                           yes();
                       },
                       {},
                       {},
                       true});
    m.items.push_back({"No", [this] { _menus.pop(); }, {}, {}, true});
    m.selected = 1;
    _menus.push(std::move(m));
}

void Game::unlessUnsaved(bool sinceSave, const std::string &question, std::function<void()> then) {
    // A few seconds: opening the menu just after a load or a save shouldn't ask.
    constexpr uint32_t kUnsavedTics = 5 * kTicRate;
    const bool losing = _world && !_testing && _world->player(me()).health > 0 &&
                        _world->time() - (sinceSave ? _savedAt : 0) > kUnsavedTics;
    if (losing)
        confirm(question, std::move(then));
    else
        then();
}

void Game::openTitleMenu() {
    if (!_menus.empty())
        return;
    const auto saves = listSaves(_target.savePath, _content.project.title);
    Menu m;
    m.closable = false; // the title is the screen's, above it
    m.items.push_back(
        {"New Game",
         [this] {
             if (_content.project.episodes.size() <= 1) {
                 openSkillMenu(0);
                 return;
             }
             Menu e;
             e.title = "Which Episode?";
             for (size_t i = 0; i < _content.project.episodes.size(); ++i)
                 e.items.push_back(
                     {_content.project.episodes[i].title, [this, i] { openSkillMenu(int(i)); }, {}, {}, true});
             _menus.push(std::move(e));
         },
         {},
         {},
         true});
    m.items.push_back({"Continue",
                       [this, saves] {
                           if (saves.empty())
                               return;
                           if (Error e = loadGame(saves[0].id))
                               showMessage("Can't continue", e.message);
                       },
                       {},
                       {},
                       !saves.empty()});
    m.items.push_back({"Load Game", [this] { openSaveMenu(false); }, {}, {}, !saves.empty()});
    m.items.push_back({"Split Screen", [this] { openSplitScreenMenu(); }, {}, {}, !_content.project.maps().empty()});
    m.items.push_back({"Network Game", [this] { openNetworkMenu(); }, {}, {}, !_content.project.maps().empty()});
    m.items.push_back({"Options", [this] { openOptions(); }, {}, {}, true});
    // A packed game is played, not edited: its project folder is what the editor opens.
    if (_content.project.pack.empty())
        m.items.push_back({"Level Editor", [this] { _request = Request::kEditor; }, {}, {}, true});
    m.items.push_back({"Quit", [this] { _request = Request::kQuit; }, {}, {}, true});
    if (!_content.project.author.empty())
        m.footer = "By " + _content.project.author +
                   (_content.project.version.empty() ? "" : " - version " + _content.project.version);
    _menus.push(std::move(m));
}

void Game::chooseStartMap(const std::vector<std::string> &maps) {
    // The first episode's start first, the first time.
    if (_splitMap < maps.size())
        return;
    _splitMap = 0;
    if (!_content.project.episodes.empty())
        for (size_t i = 0; i < maps.size(); ++i)
            if (maps[i] == _content.project.episodes[0].start)
                _splitMap = i;
}

void Game::addGameChoices(Menu &m, const std::vector<std::string> &maps) {
    const auto step = [](int &v, int by, int lo, int hi) { v = std::clamp(v + by, lo, hi); };
    m.items.push_back({"Game",
                       {},
                       [this] { return _splitRules.mode == PlayMode::kCoop ? "Co-op" : "Deathmatch"; },
                       [this](int) {
                           _splitRules.mode =
                               _splitRules.mode == PlayMode::kCoop ? PlayMode::kDeathmatch : PlayMode::kCoop;
                       },
                       true});
    m.items.push_back({"Map",
                       {},
                       [this, maps] { return maps[std::min(_splitMap, maps.size() - 1)]; },
                       [this, maps](int d) { _splitMap = (_splitMap + (d < 0 ? maps.size() - 1 : 1)) % maps.size(); },
                       true});
    m.items.push_back({"Skill",
                       {},
                       [this] { return std::string(skillName(_splitSkill)); },
                       [this, step](int d) { step(_splitSkill, d, 0, kSkills - 1); },
                       true});
    m.items.push_back({"Monsters",
                       {},
                       [this] { return onOff(_splitRules.monsters); },
                       [this](int) { _splitRules.monsters = !_splitRules.monsters; },
                       true});
    m.items.push_back({"Frag Limit",
                       {},
                       [this] { return _splitRules.fragLimit ? std::to_string(_splitRules.fragLimit) : "None"; },
                       [this, step](int d) { step(_splitRules.fragLimit, d * 5, 0, 100); },
                       true});
    m.items.push_back(
        {"Time Limit",
         {},
         [this] { return _splitRules.timeLimit ? std::to_string(_splitRules.timeLimit) + " Minutes" : "None"; },
         [this, step](int d) { step(_splitRules.timeLimit, d * 5, 0, 60); },
         true});
}

void Game::openSplitScreenMenu() {
    const std::vector<std::string> maps = _content.project.maps();
    if (maps.empty())
        return;
    chooseStartMap(maps);
    const auto step = [](int &v, int by, int lo, int hi) { v = std::clamp(v + by, lo, hi); };
    Menu m;
    m.title = "Split Screen";
    m.width = 640;
    m.items.push_back({"Players",
                       {},
                       [this] { return std::to_string(_splitRules.players); },
                       [this, step](int d) { step(_splitRules.players, d, 2, kMaxPlayers); },
                       true});
    addGameChoices(m, maps);
    m.items.push_back({"Lockstep Test",
                       {},
                       [this] {
                           return _splitLag < 0    ? std::string("Off")
                                  : _splitLag == 0 ? std::string("No Lag")
                                                   : std::to_string(_splitLag) + " ms Lag";
                       },
                       [this](int d) {
                           static constexpr std::array<int, 5> kLags{-1, 0, 50, 100, 200};
                           const auto at = std::find(kLags.begin(), kLags.end(), _splitLag);
                           const int i = at == kLags.end() ? 0 : int(at - kLags.begin());
                           _splitLag = kLags[size_t((i + (d < 0 ? int(kLags.size()) - 1 : 1)) % int(kLags.size()))];
                       },
                       true});
    m.items.push_back(
        {"Start",
         [this, maps] {
             GameRules rules = _splitRules;
             // The limits are a deathmatch's; co-op always has its monsters.
             if (rules.mode == PlayMode::kCoop) {
                 rules.fragLimit = 0;
                 rules.timeLimit = 0;
                 rules.monsters = true;
             }
             if (Error e = newSplitGame(rules, maps[std::min(_splitMap, maps.size() - 1)], _splitSkill, _splitLag))
                 showMessage("Can't start the game", e.message);
         },
         {},
         {},
         true});
    m.selected = int(m.items.size()) - 1;
    m.footer = "Player 1 plays on the keyboard and mouse, players 2 to 4 on the pads, in the order they were "
               "connected. Monsters, Frag Limit and Time Limit are for a deathmatch. Lockstep Test plays each "
               "player's world on its own, as network play will, and says if they come apart.";
    _menus.push(std::move(m));
}

void Game::openSkillMenu(int episode) {
    Menu m;
    m.title = "How Hard?";
    for (int s = 0; s < kSkills; ++s)
        m.items.push_back({skillName(s),
                           [this, episode, s] {
                               if (Error e = newGame(episode, s))
                                   showMessage("Can't start the game", e.message);
                           },
                           {},
                           {},
                           true});
    m.selected = kStandard;
    m.footer = "Trainee halves the damage you take and doubles the ammo you find; Relentless's monsters are faster "
               "and quicker to shoot; on Merciless they come back.";
    _menus.push(std::move(m));
}

void Game::openPauseMenu() {
    Menu m;
    m.title = _testing ? "Testing " + _mapName : "Paused";
    m.items.push_back({"Resume", [this] { _menus.pop(); }, {}, {}, true});
    if (_testing)
        m.items.push_back({"Back to the Editor", [this] { _request = Request::kEditor; }, {}, {}, true});
    m.items.push_back({"Save Game",
                       [this] { openSaveMenu(true); },
                       {},
                       {},
                       !_testing && !_net && _world && (several() || _world->player().health > 0)});
    m.items.push_back({"Load Game", [this] { openSaveMenu(false); }, {}, {}, !_testing});
    m.items.push_back({"Options", [this] { openOptions(); }, {}, {}, true});
    m.items.push_back({"Restart the Map",
                       [this] {
                           unlessUnsaved(false, "Start the map again, losing what you've done on it?",
                                         [this] { restartMap(); });
                       },
                       {},
                       {},
                       true});
    m.items.push_back({"Cheats", [this] { openCheats(); }, {}, {}, true});
    if (!_testing)
        m.items.push_back({"Quit to the Title",
                           [this] {
                               unlessUnsaved(true, "Quit to the title, losing what you've done since the last save?",
                                             [this] { showTitle(); });
                           },
                           {},
                           {},
                           true});
    m.items.push_back({recording() ? "Stop Recording" : "Record a Demo",
                       [this] {
                           if (recording()) {
                               stopRecording();
                               _menus.clear();
                               return;
                           }
                           // A network game's is recorded from here, as its map can't start again for one.
                           if (_net)
                               startRecording();
                           else
                               unlessUnsaved(false, "Start the map again, recording it, losing what you've done on it?",
                                             [this] { startRecording(); });
                       },
                       {},
                       {},
                       !_testing});
    _menus.push(std::move(m));
}

void Game::openCheats() {
    Menu m;
    m.title = "Cheats";
    m.items.push_back({"Invulnerable",
                       {},
                       [this] { return onOff(_world && _world->god); },
                       [this](int) {
                           if (_world)
                               _world->god = !_world->god;
                           _cheatsChosen |= cheat::kGod;
                       },
                       true});
    m.items.push_back({"Walk Through Walls",
                       {},
                       [this] { return onOff(_world && _world->noclip); },
                       [this](int) {
                           if (_world)
                               _world->noclip = !_world->noclip;
                           _cheatsChosen |= cheat::kNoclip;
                       },
                       true});
    m.items.push_back({"Every Weapon and Key",
                       [this] {
                           if (_world)
                               _world->giveAll();
                           _cheatsChosen |= cheat::kGiveAll;
                           _menus.clear();
                       },
                       {},
                       {},
                       true});
    m.items.push_back({"Kill Every Monster",
                       [this] {
                           if (_world)
                               _world->killAll();
                           _cheatsChosen |= cheat::kKillAll;
                           _menus.clear();
                       },
                       {},
                       {},
                       true});
    m.items.push_back({"Reveal the Map",
                       [this] {
                           if (_world)
                               _world->revealMap();
                           _cheatsChosen |= cheat::kReveal;
                           _menus.clear();
                       },
                       {},
                       {},
                       true});
    _menus.push(std::move(m));
}

void Game::openSaveMenu(bool saving) {
    Menu m;
    m.title = saving ? "Save Game" : "Load Game";
    std::vector<std::string> ids;
    for (int i = 1; i <= kSaveSlots; ++i)
        ids.push_back("slot" + std::to_string(i));
    if (!saving) {
        ids.emplace_back(kQuickSave);
        ids.emplace_back(kAutoSave);
    }
    // What's in each line's slot, for the box beside the menu; an empty slot's header has no map.
    auto headers = std::make_shared<std::vector<SaveHeader>>();
    for (const std::string &id : ids) {
        SaveHeader h;
        const bool there = !readSaveHeader(saveFile(_target.savePath, id), h) && h.project == _content.project.title;
        std::string label = id == kQuickSave ? "Quicksave" : id == kAutoSave ? "Map start" : "Slot " + id.substr(4);
        label += ": " + (there ? h.label : std::string("empty"));
        if (!saving && !there && (id == kQuickSave || id == kAutoSave))
            continue;
        headers->push_back(there ? h : SaveHeader());
        m.items.push_back(
            {label,
             [this, id, saving, there, name = h.label] {
                 if (saving) {
                     const std::string mapTitle = _level->info.title.empty() ? _mapName : _level->info.title;
                     openNameMenu(id, there ? name : mapTitle, there);
                     return;
                 }
                 unlessUnsaved(true, "Load " + name + ", losing what you've done since the last save?", [this, id] {
                     if (Error e = loadGame(id))
                         showMessage("Can't load", e.message);
                 });
             },
             {},
             {},
             saving || there});
    }
    m.beside = [this, headers](Canvas &c, int item, int x, int y, int w, int) {
        // As big as the box, which is 360 across at the usual text size.
        const float u = float(w) / 360.0f;
        if (item < 0 || size_t(item) >= headers->size())
            return;
        const SaveHeader &h = (*headers)[size_t(item)];
        int at = y + int(20 * u);
        const int left = x + int(20 * u);
        if (h.map.empty()) {
            c.text(left, at, "An empty slot", 22 * u, {170, 190, 190, 255});
            return;
        }
        const int scale = std::max(1, (w - int(40 * u)) / std::max(1, h.thumbnail.w));
        if (h.thumbnail.w > 0) {
            c.picture(h.thumbnail, _content.palette, left, at, scale, {0, 0, 0, 0}, _options.brightness);
            at += h.thumbnail.h * scale + int(14 * u);
        }
        for (const std::string &line :
             {h.mapTitle, std::string(skillName(h.skill)) + ", " + clock(h.ticks) + " played", savedWhen(h.written)}) {
            c.text(left, at, line, 20 * u, {190, 210, 205, 255});
            at += c.lineHeight(20 * u);
        }
    };
    _menus.push(std::move(m));
}

void Game::openNameMenu(const std::string &id, const std::string &name, bool replacing) {
    Menu m;
    m.title = "Name the Save";
    m.typing = std::make_shared<std::string>(name.substr(0, kMaxSaveName));
    m.footer = "Type a name, then Enter to save, or Escape to go back.";
    const auto text = m.typing;
    m.items.push_back({"Name",
                       [this, id, text, replacing] {
                           const auto save = [this, id, text] {
                               saveGame(id, *text);
                               _menus.clear();
                           };
                           if (replacing)
                               confirm("Save over the game in this slot?", save);
                           else
                               save();
                       },
                       [this, text] { return *text + ((_uiTick / 30) % 2 ? "_" : " "); },
                       {},
                       true});
    _menus.push(std::move(m));
}

void Game::openOptions() {
    Menu m;
    m.title = "Options";
    auto changed = [this] {
        _options.save(_target.savePath / kOptionsFile);
        _audio.setVolumes(_options.effectsVolume, _options.musicVolume);
        if (_world && !_net) {
            _world->autoaim = _options.autoaim;
            _world->steadyLights = _options.lessFlashing;
            _world->viewBob = float(_options.viewBob) / 100.0f;
        }
    };
    auto toggle = [&](const char *label, bool &flag) {
        m.items.push_back({label,
                           {},
                           [&flag] { return onOff(flag); },
                           [&flag, changed](int) {
                               flag = !flag;
                               changed();
                           },
                           true});
    };
    auto number = [&](const char *label, int &value, int low, int high, int step, const char *unit) {
        m.items.push_back({label,
                           {},
                           [&value, unit] { return std::to_string(value) + unit; },
                           [&value, low, high, step, changed](int d) {
                               value = std::clamp(value + d * step, low, high);
                               changed();
                           },
                           true});
    };
    m.items.push_back({"Detail",
                       {},
                       [this] {
                           const char *names[] = {"Low", "High", "Full"};
                           return std::string(names[_options.detail]);
                       },
                       [this, changed](int d) {
                           _options.detail = (_options.detail + d + 3) % 3;
                           changed();
                       },
                       true});
    number("Field of View", _options.fov, 60, 120, 5, " degrees");
    number("Mouse Speed", _options.sensitivity, 1, 10, 1, "");
    toggle("Mouse Look", _options.mouseLook);
    toggle("Invert Mouse", _options.invertMouse);
    toggle("Always Run", _options.alwaysRun);
    toggle("Autoaim", _options.autoaim);
    toggle("Crosshair", _options.crosshair);
    number("Brightness", _options.brightness, 0, kMaxBrightness, 1, "");
    toggle("Frames a Second", _options.showFps);
    number("Effects Volume", _options.effectsVolume, 0, 100, 10, "%");
    number("Music Volume", _options.musicVolume, 0, 100, 10, "%");
    number("View Bob", _options.viewBob, 0, 100, 25, "%");
    toggle("Less Flashing", _options.lessFlashing);
    number("Text Size", _options.textSize, 100, 150, 25, "%");
    toggle("Captions", _options.captions);
    toggle("Classic Rules", _options.classicRules);
    m.items.push_back({"Controls", [this] { openControls(); }, {}, {}, true});
    m.footer = "Left and right change a setting. The controls are changed in the launcher's Game Controls. Classic "
               "Rules, from a new game alone: a score, and lives; a death starts the map again with nothing.";
    _menus.push(std::move(m));
}

std::string Game::boundTo(const std::string &id, size_t most) const {
    const std::vector<std::string> tokens = _input.tokens(id);
    std::string out;
    for (size_t i = 0; i < tokens.size() && i < most; ++i)
        out += (i == 0 ? "" : " or ") + input::bindingName(tokens[i], false);
    return out.empty() ? "nothing" : out;
}

void Game::openControls() {
    Menu m;
    m.title = "Controls";
    m.width = 720;
    for (const input::Action &a : _actions) {
        const std::string label = a.context == kMenuContext ? "Menus: " + a.label : a.label;
        m.items.push_back({label, [] {}, [this, id = a.id] { return boundTo(id, 2); }, {}, true});
    }
    m.footer = "The first two bindings of each. They're changed in the launcher's Game Controls, with the game closed.";
    _menus.push(std::move(m));
}

uint32_t Game::projectCheck() const {
    uint32_t hash = 2166136261u;
    for (const std::string &map : _content.project.maps()) {
        const uint32_t each = contentChecksum(_content.project, map);
        for (int i = 0; i < 4; ++i)
            hash = (hash ^ ((each >> (8 * i)) & 0xffu)) * 16777619u;
    }
    return hash;
}

bool Game::meetingAddress(net::Address &out) {
    if (_options.meetingServer.empty())
        return false;
    const auto [host, port] = net::splitHostPort(_options.meetingServer, net::kMeetingPort);
    uint32_t ip = 0;
    if (!_sys.resolveHost(host, ip))
        return false;
    out = {ip, port};
    return true;
}

NetStart Game::netSettings() const {
    const std::vector<std::string> maps = _content.project.maps();
    NetStart s;
    s.rules = _splitRules;
    // The limits are a deathmatch's; co-op always has its monsters.
    if (s.rules.mode == PlayMode::kCoop) {
        s.rules.fragLimit = 0;
        s.rules.timeLimit = 0;
        s.rules.monsters = true;
    }
    s.map = maps.empty() ? std::string() : maps[std::min(_splitMap, maps.size() - 1)];
    s.skill = _splitSkill;
    s.autoaim = _options.autoaim;
    return s;
}

Error Game::hostNetwork() {
    std::unique_ptr<net::UdpSocket> socket;
    if (Error e = _sys.openUdp(kNetPort, socket))
        return e;
    if (!socket)
        return Error::fail("The network is not available");
    _meetingHost = nullptr;
    net::Address meeting;
    if (meetingAddress(meeting)) {
        auto listed = std::make_unique<net::MeetingSocket>(std::move(socket), meeting, kNetGame);
        _meetingHost = listed.get();
        socket = std::move(listed);
    } else if (!_options.meetingServer.empty()) {
        showMessage("No Meeting Server", "Can't find " + _options.meetingServer +
                                             ": the game is hosted for this network and the host's address only.");
    }
    _browser.reset();
    _meetingFinder.reset();
    chooseStartMap(_content.project.maps());
    _net = NetSession::host(std::move(socket), _options.netName, _content.project.title, projectCheck());
    _net->setSettings(netSettings());
    _netWorld = false;
    _listedAt = 0;
    openLobbyMenu();
    return Error::success();
}

Error Game::joinNetwork(const net::Address &at) {
    std::unique_ptr<net::UdpSocket> socket;
    // A meeting server's connection is its socket's; any other game answers any socket.
    if (net::isMeetingAddress(at) && _meetingFinder)
        socket = std::move(_meetingFinder);
    else if (Error e = _sys.openUdp(0, socket))
        return e;
    if (!socket)
        return Error::fail("The network is not available");
    _browser.reset();
    _meetingFinder.reset();
    _meetingHost = nullptr;
    _net = NetSession::join(std::move(socket), at, _options.netName, _content.project.title, projectCheck());
    _netWorld = false;
    openLobbyMenu();
    return Error::success();
}

bool Game::startNetwork() {
    if (!_net || !_net->hosting())
        return false;
    _net->setSettings(netSettings());
    if (!_net->start(uint32_t(_sys.getMillis()) * 2654435761u + 1))
        return false;
    startNetworkWorld();
    return true;
}

void Game::startNetworkWorld() {
    const NetStart &s = _net->started();
    _rules = s.rules;
    _skill = std::clamp(s.skill, 0, kSkills - 1);
    _episode = 0;
    _testing = false;
    _floors = {};
    _splitLag = -1;
    _padHeld.fill(~0u);
    _lobbyDepth = 0;
    _netWorld = true;
    _stalledSince = 0;
    if (_meetingHost)
        _meetingHost->unpublish();
    if (Error e = startMap(s.map, {}, false)) {
        _net->leave();
        endNetwork("Can't start " + s.map + ": " + e.message);
    }
}

void Game::endNetwork(const std::string &why) {
    _net.reset();
    _netWorld = false;
    _meetingHost = nullptr;
    _lobbyDepth = 0;
    _rules = GameRules();
    showTitle();
    if (!why.empty())
        showMessage("The Network Game Is Over", why);
}

void Game::updateNetwork(uint64_t elapsed) {
    _netMillis += elapsed;
    const uint64_t ms = _netMillis;
    if (_browser)
        _browser->update(ms);
    if (_meetingFinder) {
        if (!_listedAt || ms >= _listedAt + 2000) {
            _listedAt = ms;
            _meetingFinder->requestList();
        }
        net::Address from;
        std::vector<uint8_t> data;
        while (_meetingFinder->receive(from, data)) {}
    }
    if (_browser || _meetingFinder) {
        _found = _browser ? _browser->found() : std::vector<NetFound>();
        if (_meetingFinder)
            for (const net::MeetingSocket::Listed &l : _meetingFinder->listed()) {
                NetFound f;
                if (!parseNetInfo(l.info, _content.project.title, projectCheck(), f))
                    continue;
                f.meetingId = l.id;
                _found.push_back(f);
            }
    }
    if (!_net)
        return;
    _net->update(ms);
    for (NetSession::ChatLine &line : _net->takeChat()) {
        const std::vector<std::string> &names = _net->names();
        const std::string who = size_t(line.from) < names.size() ? names[size_t(line.from)] : "?";
        _chatShown.push_back({who + ": " + line.text, line.from, ms + kChatShownMillis});
        if (_chatShown.size() > kChatLinesShown)
            _chatShown.pop_front();
        if (line.from != _net->me())
            _audio.playLocal(_content.sounds, Sound::kMenu);
    }
    if (_net->state() == NetSession::State::kEnded) {
        // Kept: the session that says it goes.
        const std::string why = _net->reason();
        endNetwork(why);
        return;
    }
    if (_net->state() == NetSession::State::kPlaying) {
        if (!_netWorld)
            startNetworkWorld();
        // A network game's tally goes on by itself after ten seconds, under a menu or not: the others wait for it.
        else if (_mode == Mode::kTally && _uiTick - _tally.shownSince > 600)
            leaveTally();
        return;
    }
    // Out of the lobby, by Escape: the game's left.
    if (_menus.size() < _lobbyDepth) {
        _net.reset();
        _lobbyDepth = 0;
        _meetingHost = nullptr;
        return;
    }
    if (_net->hosting()) {
        _net->setSettings(netSettings());
        if (_meetingHost && (!_listedAt || ms >= _listedAt + 3000)) {
            _listedAt = ms;
            _meetingHost->publish(_options.netName, netInfo(_options.netName, _content.project.title, projectCheck(),
                                                            int(_net->names().size()), false));
        }
    }
}

void Game::netTicks(TickInput first, const TickInput &rest) {
    for (int ran = 0; _ticksDue >= 1 && ran < 8 && _mode == Mode::kPlaying && _world && _netWorld; ++ran) {
        Lockstep *l = _net ? _net->lockstep() : nullptr;
        if (!l)
            break;
        if (l->canGive()) {
            l->give(first);
            first = rest;
        }
        l->pump(_netMillis);
        if (!l->ready()) {
            // Waiting for another player's input, as everyone does for the slowest: the time due waits too.
            if (!_stalledSince)
                _stalledSince = _netMillis;
            _stalledFor = l->waitingFor();
            break;
        }
        _stalledSince = 0;
        if (_run)
            _run->tick(l->take(), 0);
        else
            _world->tick(l->take());
        if (_world->time() % Lockstep::kCheckTics == 0)
            l->check(_world->time(), _world->checksum());
        if (const auto &d = l->desync(); d && !_desyncTold) {
            _desyncTold = true;
            const std::string who = size_t(d->player) < _net->names().size()
                                        ? _net->names()[size_t(d->player)]
                                        : "player " + std::to_string(d->player + 1);
            _world->message("Out of step with " + who + "'s world at tick " + std::to_string(d->tick) + ".");
        }
        _ticksDue -= 1;
        playSounds();
        tickPlay();
    }
    _ticksDue = std::min(_ticksDue, 1.0);
    _frac = float(_ticksDue);
}

void Game::openTextMenu(const std::string &title, std::string *target, size_t most, const std::string &footer) {
    Menu m;
    m.title = title;
    m.typing = std::make_shared<std::string>(target->substr(0, most));
    m.most = most;
    m.footer = footer;
    const auto text = m.typing;
    m.items.push_back({title,
                       [this, text, target, most] {
                           *target = text->substr(0, most);
                           _options.save(_target.savePath / kOptionsFile);
                           _menus.pop();
                       },
                       [this, text] { return *text + ((_uiTick / 30) % 2 ? "_" : " "); },
                       {},
                       true});
    _menus.push(std::move(m));
}

void Game::openSayMenu() {
    Menu m;
    m.title = "Say";
    m.typing = std::make_shared<std::string>();
    m.most = kMaxChat;
    m.width = 720;
    m.footer = "Everyone in the game reads it. Enter to say it, Escape not to.";
    const auto text = m.typing;
    m.items.push_back({"Say",
                       [this, text] {
                           if (_net)
                               _net->say(*text);
                           _menus.pop();
                       },
                       [this, text] { return *text + ((_uiTick / 30) % 2 ? "_" : " "); },
                       {},
                       true});
    _menus.push(std::move(m));
}

void Game::openNetworkMenu() {
    Menu m;
    m.title = "Network Game";
    m.width = 640;
    m.items.push_back({"Your Name",
                       [this] {
                           openTextMenu("Your Name", &_options.netName, kMaxNetName,
                                        "What the other players see you called. Enter to keep it.");
                       },
                       [this] { return _options.netName; },
                       {},
                       true});
    m.items.push_back({"Meeting Server",
                       [this] {
                           openTextMenu("Meeting Server", &_options.meetingServer, 120,
                                        "A meeting server's name or address, and :port if it isn't 28530; empty "
                                        "for none. Enter to keep it.");
                       },
                       [this] { return _options.meetingServer.empty() ? "None" : _options.meetingServer; },
                       {},
                       true});
    m.items.push_back({"Host a Game",
                       [this] {
                           if (Error e = hostNetwork())
                               showMessage("Can't Host a Game", e.message);
                       },
                       {},
                       {},
                       true});
    m.items.push_back({"Join a Game", [this] { openJoinMenu(); }, {}, {}, true});
    m.footer = "Players on this network find a game hosted here by themselves; others through a meeting server "
               "both name, or by the host's address and port " +
               std::to_string(kNetPort) + ".";
    _menus.push(std::move(m));
}

void Game::openJoinMenu() {
    std::unique_ptr<net::UdpSocket> socket;
    if (Error e = _sys.openUdp(0, socket); e || !socket) {
        showMessage("Can't Join a Game", e ? e.message : "The network is not available");
        return;
    }
    _browser = std::make_unique<NetBrowser>(std::move(socket), _content.project.title, projectCheck());
    _browser->setBroadcasts(_sys.broadcastAddresses());
    _meetingFinder.reset();
    net::Address meeting;
    if (meetingAddress(meeting)) {
        std::unique_ptr<net::UdpSocket> other;
        if (!_sys.openUdp(0, other) && other)
            _meetingFinder = std::make_unique<net::MeetingSocket>(std::move(other), meeting, kNetGame);
    }
    _found.clear();
    _listedAt = 0;
    Menu m;
    m.title = "Join a Game";
    m.width = 640;
    for (size_t i = 0; i < kGamesShown; ++i)
        m.items.push_back({"Game " + std::to_string(i + 1),
                           [this, i] {
                               if (i >= _found.size())
                                   return;
                               const NetFound f = _found[i];
                               if (!f.sameProject) {
                                   showMessage("Can't Join", "That game is of another project, or other files of it.");
                                   return;
                               }
                               const net::Address at =
                                   f.meetingId && _meetingFinder ? _meetingFinder->connect(f.meetingId) : f.address;
                               if (Error e = joinNetwork(at))
                                   showMessage("Can't Join", e.message);
                           },
                           [this, i] {
                               if (i >= _found.size())
                                   return std::string(i == 0 ? "Looking..." : "");
                               const NetFound &f = _found[i];
                               return f.name + " (" + std::to_string(f.players) +
                                      (f.players == 1 ? " player" : " players") + (f.playing ? ", playing" : "") +
                                      (f.sameProject ? "" : ", other files") + ")";
                           },
                           {},
                           true});
    m.items.push_back({"Join an Address",
                       [this] {
                           auto text = std::make_shared<std::string>();
                           Menu a;
                           a.title = "Join an Address";
                           a.typing = text;
                           a.footer = "The host's name or address, and :port if it isn't " + std::to_string(kNetPort) +
                                      ". Enter to join.";
                           a.items.push_back({"Address",
                                              [this, text] {
                                                  const auto [host, port] = net::splitHostPort(*text, kNetPort);
                                                  uint32_t ip = 0;
                                                  if (!_sys.resolveHost(host, ip)) {
                                                      showMessage("Can't Join", "Can't find " + *text + ".");
                                                      return;
                                                  }
                                                  if (Error e = joinNetwork({ip, port}))
                                                      showMessage("Can't Join", e.message);
                                              },
                                              [this, text] { return *text + ((_uiTick / 30) % 2 ? "_" : " "); },
                                              {},
                                              true});
                           _menus.push(std::move(a));
                       },
                       {},
                       {},
                       true});
    m.footer = "Games hosted on this network, and at the meeting server if one is set.";
    _menus.push(std::move(m));
}

void Game::openLobbyMenu() {
    const std::vector<std::string> maps = _content.project.maps();
    Menu m;
    const bool hosting = _net->hosting();
    m.title = hosting ? "Hosting a Game" : "Joined a Game";
    m.width = 640;
    for (int p = 0; p < kMaxPlayers; ++p)
        m.items.push_back({"Player " + std::to_string(p + 1),
                           {},
                           [this, p] {
                               if (!_net)
                                   return std::string();
                               if (_net->state() == NetSession::State::kJoining)
                                   return std::string(p == 0 ? "Asking the host..." : "");
                               const auto &names = _net->names();
                               if (size_t(p) >= names.size())
                                   return std::string("Open");
                               const int ping = p == 0 ? -1 : _net->ping(p);
                               return names[size_t(p)] + (p == _net->me() ? " (You)" : "") +
                                      (ping >= 0 ? ", " + std::to_string(ping) + " ms" : "");
                           },
                           {},
                           false});
    m.items.push_back({"Input Delay",
                       {},
                       [this] {
                           if (!_net || _net->state() != NetSession::State::kLobby)
                               return std::string();
                           std::vector<int> pings;
                           for (size_t p = 0; p < _net->names().size(); ++p)
                               pings.push_back(_net->ping(int(p)));
                           return std::to_string(NetSession::delayFor(pings) * 1000 / kTicRate) + " ms";
                       },
                       {},
                       false});
    m.items.push_back({"Say", [this] { openSayMenu(); }, {}, {}, true});
    if (hosting) {
        addGameChoices(m, maps);
        m.items.push_back({"Start",
                           [this] {
                               if (!startNetwork())
                                   _menus.top().footer = "There's no one to play with yet.";
                           },
                           {},
                           {},
                           true});
        m.selected = int(m.items.size()) - 1;
        m.footer = "Players join from Network Game, Join a Game. Start when everyone's here; Escape to stop hosting.";
    } else {
        m.items.push_back({"Game",
                           {},
                           [this] {
                               if (!_net || _net->state() != NetSession::State::kLobby)
                                   return std::string();
                               const NetStart &s = _net->settings();
                               return std::string(s.rules.mode == PlayMode::kCoop ? "Co-op" : "Deathmatch") + " on " +
                                      s.map + ", " + skillName(s.skill);
                           },
                           {},
                           false});
        m.footer = "Waiting for the host to start the game. Escape to leave.";
    }
    _menus.push(std::move(m));
    _lobbyDepth = _menus.size();
}

} // namespace reluva::strata
