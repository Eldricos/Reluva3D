// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's `keen record`: plays Reluva's own game from a list of keys
// and writes down each step, as tools/keen-re's record.py does the
// original's. The two can then be compared.

#include "common/headless_system.h"
#include "devtools/tool.h"
#include "engines/keen/tools/keys.h"
#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/overworld.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::keen::vorticons;
using reluva::keen::keyNamed;

// Where episode 1's program has what an object does, which is what a record
// of it says.
int addressOf(Action action) {
    switch (action) {
    case Action::kNothing:
        return 0x3360;
    case Action::kWalk:
        return 0x3867;
    case Action::kCrouch:
        return 0x3b8b;
    case Action::kAir:
        return 0x3c99;
    case Action::kShoot:
        return 0x3e12;
    case Action::kPogoAir:
        return 0x3ec8;
    case Action::kPogoGround:
        return 0x4054;
    case Action::kFrozen:
        return 0x26fe;
    case Action::kLeave:
        return 0x40ef;
    case Action::kDie:
        return 0x41f8;
    case Action::kFly:
        return 0x4808;
    case Action::kBurst:
        return 0x47e8;
    case Action::kFall:
        return 0x489d;
    case Action::kLie:
        return 0x488e;
    case Action::kYorpWalk:
        return 0x194f;
    case Action::kYorpLook:
        return 0x19d3;
    case Action::kYorpStunned:
        return 0x1a2c;
    case Action::kGargWalk:
        return 0x1aa8;
    case Action::kGargLook:
        return 0x1b51;
    case Action::kVorticonWalk:
        return 0x1c0e;
    case Action::kVorticonJump:
        return 0x1cc8;
    case Action::kVorticonLook:
        return 0x1d15;
    case Action::kButlerWalk:
        return 0x1dc7;
    case Action::kButlerTurn:
        return 0x1e5e;
    case Action::kTankLand:
        return 0x1f75;
    case Action::kTankWalk:
        return 0x1ea9;
    case Action::kTankTurn:
        return 0x1f8f;
    case Action::kTankShoot:
        return 0x1fc1;
    case Action::kIceFly:
        return 0x2192;
    case Action::kIceBitFly:
        return 0x2151;
    case Action::kVanish:
        return 0x290e;
    }
    return 0;
}

int addressOf(Contact contact) {
    switch (contact) {
    case Contact::kNothing:
        return 0x3360;
    case Contact::kKeen:
        return 0x45c4;
    case Contact::kShot:
        return 0x4849;
    case Contact::kTankShot:
        return 0x4a00;
    case Contact::kYorp:
        return 0x1a68;
    case Contact::kGarg:
        return 0x1bce;
    case Contact::kVorticon:
        return 0x1d6e;
    case Contact::kButler:
        return 0x1e94;
    case Contact::kTank:
        return 0x2045;
    case Contact::kChain:
        return 0x22bb;
    case Contact::kIce:
        return 0x22a6;
    }
    return 0;
}

int addressOf(ThingAction action) {
    switch (action) {
    case ThingAction::kNothing:
        return 0x3360;
    case ThingAction::kOpen:
        return 0x273d;
    case ThingAction::kExtend:
        return 0x4a8b;
    case ThingAction::kWithdraw:
        return 0x4afa;
    case ThingAction::kThrow:
        return 0x204a;
    case ThingAction::kDrop:
        return 0x2369;
    case ThingAction::kFlash:
        return 0x4a45;
    }
    return 0;
}

struct Command {
    int line = 0;
    std::string name;
    std::vector<std::string> arguments;
    int number() const { return arguments.empty() ? 0 : std::atoi(arguments[0].c_str()); }
};

std::vector<Command> readCommands(std::istream &in) {
    std::vector<Command> commands;
    std::string line;
    for (int number = 1; std::getline(in, line); ++number) {
        std::istringstream words(line.substr(0, line.find('#')));
        Command command;
        command.line = number;
        words >> command.name;
        for (std::string word; words >> word;)
            command.arguments.push_back(word);
        if (!command.name.empty())
            commands.push_back(std::move(command));
    }
    return commands;
}

/** The computer that Reluva's game is played on, its keys pressed by the list. */
class PlayedSystem : public HeadlessSystem {
public:
    void key(uint32_t key, bool down) {
        Event event;
        event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        event.key = key;
        _events.push_back(event);
    }
    bool pollEvent(Event &event) override {
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }

    // Keys for a window that the game opens, one every so often: time only
    // passes while it waits for something other than a step.
    void answer(std::vector<uint32_t> keys) {
        _answers.assign(keys.begin(), keys.end());
        _nextAnswer = getMillis() + kAnswerMillis;
    }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (_answers.empty() || getMillis() < _nextAnswer)
            return;
        key(_answers.front(), true);
        key(_answers.front(), false);
        _answers.pop_front();
        _nextAnswer = getMillis() + kAnswerMillis;
    }

private:
    static constexpr uint64_t kAnswerMillis = 1000;
    std::deque<Event> _events;
    std::deque<uint32_t> _answers;
    uint64_t _nextAnswer = 0;
};

/** Goes through a list of keys, a step at a time, and writes the state at each. */
class Recorder {
public:
    Recorder(std::vector<Command> commands, Game &game, PlayedSystem &system, std::ostream &out)
        : _commands(std::move(commands)), _game(game), _sys(system), _out(out) {}

    void start(const Overworld &map) {
        _map = &map;
        _number = kMapLevel;
        _started = false;
    }
    void start(World &world, int number) {
        _world = &world;
        _number = number;
        _tiles = world.level().tiles;
        _started = false;
    }

    // The ticks of the step that comes. Leaves the game after the last.
    int step() {
        // The first wait is before the picture is shown.
        if (!_started) {
            _started = true;
            return Console::kLeastTicks;
        }
        write(_steps ? _ticks : 0);
        for (const uint32_t key : _toRelease)
            _sys.key(key, false);
        for (const std::string &name : _tapped)
            _held.erase(name);
        _toRelease.clear();
        _tapped.clear();
        while (_waits == 0) {
            if (_next == _commands.size())
                throw GameLeft{};
            obey(_commands[_next++]);
        }
        --_waits;
        return _ticks;
    }
    int steps() const { return _steps; }

private:
    void obey(const Command &command) {
        if (command.name == "ticks") {
            _ticks = command.number();
        } else if (command.name == "wait") {
            _waits = command.number();
        } else if (command.name == "place") {
            if (_world && command.arguments.size() == 2)
                _world->placeKeen(command.number() * kTile, std::atoi(command.arguments[1].c_str()) * kTile);
        } else if (command.name == "answer") {
            std::vector<uint32_t> keys;
            for (const std::string &name : command.arguments)
                keys.push_back(keyNamed(name));
            _sys.answer(keys);
            _waits = 1;
        } else {
            for (const std::string &name : command.arguments) {
                const uint32_t key = keyNamed(name);
                _sys.key(key, command.name != "release");
                if (command.name == "release")
                    _held.erase(name);
                else
                    _held.insert(name);
                if (command.name == "tap") {
                    _toRelease.push_back(key);
                    _tapped.push_back(name);
                }
            }
            if (command.name == "tap")
                _waits = 1;
        }
    }

    // A line, if it isn't what it was.
    void put(const std::string &name, const std::string &text) {
        std::string &last = _last[name];
        if (last == text)
            return;
        last = text;
        _out << "  " << name << ' ' << text << '\n';
    }

    void write(int ticks) {
        std::string held;
        for (const std::string &name : _held)
            held += (held.empty() ? "" : "+") + name;
        _out << "step " << _steps << " ticks " << ticks << " clock " << _game.console.lastStep() << " random "
             << int(_game.random.place()) << " keys " << (held.empty() ? "-" : held) << '\n';
        std::ostringstream line;
        // The original keeps no copy of them on the map.
        const Controls controls = _world ? _world->controls() : Controls();
        line << "direction=" << (_world && _steps ? controls.direction : 0) << " jump=" << controls.jump
             << " pogo=" << controls.pogo;
        put("controls", line.str());
        line.str({});
        const Progress &progress = _game.progress;
        line << "level=" << _number << " view_x=" << (_world ? _world->viewX() : _map->view().x)
             << " view_y=" << (_world ? _world->viewY() : _map->view().y) << " score=" << progress.score
             << " lives=" << progress.lives << " shots=" << progress.shots << " pogo=" << progress.pogo
             << " leaving=" << (_world && _world->leaving());
        put("state", line.str());
        std::string sums;
        for (const uint16_t word : _game.random.sums())
            for (const int byte : {word & 0xff, word >> 8})
                sums += hex(byte, 2);
        put("sums", sums);
        if (_world)
            writeObjects();
        const Level &level = _world ? _world->level() : _map->level();
        // The map is only there once it's played.
        if (_steps == 0 && _map)
            _tiles = level.tiles;
        for (size_t at = 0; at < level.tiles.size(); ++at)
            if (_tiles[at] != level.tiles[at])
                _out << "  map 0 " << at % size_t(level.width) << ' ' << at / size_t(level.width) << ' '
                     << level.tiles[at] << '\n';
        _tiles = level.tiles;
        ++_steps;
    }

    void writeObjects() {
        const auto &objects = _world->objects();
        for (size_t i = 0; i < objects.size(); ++i)
            put("object " + std::to_string(i), describe(objects[i], i == 0));
        const auto &things = _world->things();
        for (size_t i = 0; i < things.size(); ++i)
            put("thing " + std::to_string(i), describe(things[i]));
    }

    static std::string hex(int value, int digits) {
        std::array<char, 16> text;
        std::snprintf(text.data(), text.size(), "%0*x", digits, unsigned(value));
        return text.data();
    }

    std::string describe(const Object &o, bool keen) const {
        if (o.kind == Kind::kNone)
            return "free";
        Box box = o.box;
        // The original still has Keen's box from the map before his first step.
        if (_steps == 0 && keen) {
            const Sprite &sprite = _game.data.graphics.sprites[size_t(sprite::kMapDown)];
            const Progress &progress = _game.progress;
            box = {progress.mapX + sprite.left * kPixel, progress.mapY + sprite.top * kPixel,
                   progress.mapX + sprite.right * kPixel, progress.mapY + sprite.bottom * kPixel};
        }
        std::ostringstream line;
        line << "kind=" << int(o.kind) << " active=" << o.awake << " x=" << o.x << " y=" << o.y << " left=" << box.left
             << " top=" << box.top << " right=" << box.right << " bottom=" << box.bottom << " move_x=" << o.moveX
             << " move_y=" << o.moveY << " speed_x=" << o.speedX << " speed_y=" << o.speedY << " w36=" << o.hits
             << " w38=" << o.firstPicture << " picture=" << o.picture << " time=" << o.time << " w44=" << o.own
             << " w46=" << o.next << " w48=" << o.stood << " think=" << hex(addressOf(o.action), 4)
             << " touch=" << hex(addressOf(o.contact), 4);
        return line.str();
    }

    static std::string describe(const Thing &thing) {
        const auto both = [](int low, int high) { return int32_t(uint32_t(low & 0xffff) | uint32_t(high) << 16); };
        std::ostringstream line;
        line << thing.x << ' ' << thing.y << ' ' << both(int(thing.kind), thing.time) << ' '
             << both(thing.own[0], thing.own[1]) << ' ' << thing.own[2];
        // Eight that no thing uses.
        for (int i = 0; i < 8; ++i)
            line << " 0";
        line << ' ' << int16_t(addressOf(thing.action));
        return line.str();
    }

    std::vector<Command> _commands;
    Game &_game;
    PlayedSystem &_sys;
    std::ostream &_out;
    // The one of them that's played.
    World *_world = nullptr;
    const Overworld *_map = nullptr;
    int _number = 0;
    bool _started = false;
    size_t _next = 0;
    int _waits = 0;
    int _ticks = Console::kLeastTicks;
    int _steps = 0;
    std::set<std::string> _held;
    std::vector<uint32_t> _toRelease;
    std::vector<std::string> _tapped;
    std::map<std::string, std::string> _last;
    std::vector<uint16_t> _tiles;
};

int cmdRecord(int argc, char **argv) {
    if (argc < 6 || std::string(argv[3]) != "keen1") {
        std::fprintf(stderr, "usage: reluva-tool keen record <game folder> keen1 <keys file> <record> [seed]\n");
        return 2;
    }
    std::ifstream keys(argv[4]);
    std::vector<Command> commands = readCommands(keys);
    if (commands.empty()) {
        std::fprintf(stderr, "%s has no commands\n", argv[4]);
        return 1;
    }
    Data data;
    if (Error err = load(argv[2], 1, data)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::ofstream out(argv[5], std::ios::binary);
    const int seed = argc > 6 ? std::atoi(argv[6]) : 0;
    out << "keen1 seed " << seed << '\n';

    PlayedSystem system;
    // The game's own keys, as in the original, and not the launcher's.
    std::map<std::string, std::string> settings;
    for (const input::Action &action : controlActions())
        if (!actionKey(action.id))
            settings["binding." + action.context + "." + action.id] = "";
    Console console(system, settings, data.sounds, [](bool) { return true; });
    Game game(data, console, Random(data.program.randomTables(), uint8_t(seed)), argv[2], {});
    game.startNew();
    const int number = commands[0].name == "level" ? commands[0].number() : kMapLevel;
    if (number != kMapLevel)
        commands.erase(commands.begin());
    Recorder recorder(std::move(commands), game, system, out);
    console.setPace([&] { return recorder.step(); });
    try {
        if (Error err = console.start()) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        if (number == kMapLevel) {
            Overworld map(game);
            recorder.start(map);
            map.play();
        } else {
            World world(game, number);
            recorder.start(world, number);
            world.play();
        }
        std::printf("the level ended\n");
    } catch (const GameLeft &) {}
    std::printf("%d steps written to %s\n", recorder.steps(), argv[5]);
    return out ? 0 : 1;
}

const reluva::tool::Commands
    kCommands("keen", {{"record", "<game folder> keen1 <keys file> <record> [seed]",
                        "play a level or the map from a list of keys, and write down each step", cmdRecord}});

} // namespace
