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
#include "engines/keen/vorticons/episode.h"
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
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::keen::vorticons;
using reluva::keen::GameLeft;
using reluva::keen::keyNamed;

// Where each episode's program has what an object or a thing does, which is
// what a record of it says; 0 where it isn't in that one.
template<typename Does>
struct Address {
    Does does;
    std::array<int, 3> at;
};
constexpr std::array kActions = std::to_array<Address<Action>>({
    {Action::kNothing, {0x3360, 0x61a2, 0x6a00}},
    {Action::kWalk, {0x3867, 0x66a9, 0x6f07}},
    {Action::kCrouch, {0x3b8b, 0x69cd, 0x7230}},
    {Action::kAir, {0x3c99, 0x6adb, 0x7344}},
    {Action::kShoot, {0x3e12, 0x6c54, 0x74ba}},
    {Action::kPogoAir, {0x3ec8, 0x6d0a, 0x756e}},
    {Action::kPogoGround, {0x4054, 0x6e96, 0x76f9}},
    {Action::kFrozen, {0x26fe, 0x4a29, 0x5553}},
    {Action::kLeave, {0x40ef, 0x6f31, 0x7795}},
    {Action::kDie, {0x41f8, 0x703a, 0x789e}},
    {Action::kFly, {0x4808, 0x7567, 0x7e29}},
    {Action::kBurst, {0x47e8, 0x7547, 0x7e05}},
    {Action::kFall, {0x489d, 0x75fc, 0x7ec0}},
    {Action::kLie, {0x488e, 0x75ed, 0x7eb1}},
    {Action::kVorticonWalk, {0x1c0e, 0x3e19, 0x414a}},
    {Action::kVorticonJump, {0x1cc8, 0x3ee6, 0x4227}},
    {Action::kVorticonLook, {0x1d15, 0x3f33, 0x4275}},
    {Action::kVanish, {0x290e, 0x5750, 0x5f98}},
    {Action::kYorpWalk, {0x194f, 0, 0}},
    {Action::kYorpLook, {0x19d3, 0, 0}},
    {Action::kYorpStunned, {0x1a2c, 0, 0}},
    {Action::kGargWalk, {0x1aa8, 0, 0}},
    {Action::kGargLook, {0x1b51, 0, 0}},
    {Action::kButlerWalk, {0x1dc7, 0, 0}},
    {Action::kButlerTurn, {0x1e5e, 0, 0}},
    {Action::kTankLand, {0x1f75, 0, 0}},
    {Action::kTankWalk, {0x1ea9, 0, 0}},
    {Action::kTankTurn, {0x1f8f, 0, 0}},
    {Action::kTankShoot, {0x1fc1, 0, 0}},
    {Action::kIceFly, {0x2192, 0, 0}},
    {Action::kIceBitFly, {0x2151, 0, 0}},
    {Action::kYouthWalk, {0, 0x3fcc, 0x4311}},
    {Action::kYouthJump, {0, 0x404c, 0x4391}},
    {Action::kPlatformFly, {0, 0x467c, 0x4c47}},
    {Action::kPlatformWait, {0, 0x46bf, 0x4cca}},
    {Action::kEliteWalk, {0, 0x40ce, 0}},
    {Action::kEliteJump, {0, 0x423c, 0}},
    {Action::kEliteShoot, {0, 0x41c2, 0}},
    {Action::kScrubLeft, {0, 0x42c1, 0}},
    {Action::kScrubUp, {0, 0x444d, 0}},
    {Action::kScrubRight, {0, 0x43c9, 0}},
    {Action::kScrubDown, {0, 0x4345, 0}},
    {Action::kScrubFall, {0, 0x44d1, 0}},
    {Action::kGuardWalk, {0, 0x4539, 0}},
    {Action::kGuardTurn, {0, 0x4647, 0}},
    {Action::kGuardShoot, {0, 0x45b0, 0}},
    {Action::kSparkFly, {0, 0x46df, 0x4e02}},
    {Action::kMotherWalk, {0, 0, 0x440c}},
    {Action::kMotherShoot, {0, 0, 0x44b9}},
    {Action::kFireFly, {0, 0, 0x466e}},
    {Action::kMeepWalk, {0, 0, 0x4746}},
    {Action::kMeepSing, {0, 0, 0x47d3}},
    {Action::kWaveFly, {0, 0, 0x48d2}},
    {Action::kNinjaStand, {0, 0, 0x48f7}},
    {Action::kNinjaJump, {0, 0, 0x499d}},
    {Action::kFoobWalk, {0, 0, 0x4a0c}},
    {Action::kFoobScared, {0, 0, 0x4b2c}},
    {Action::kFoobRun, {0, 0, 0x4ad8}},
    {Action::kBallFly, {0, 0, 0x4c0b}},
    {Action::kJackFly, {0, 0, 0x4bbd}},
    {Action::kCannonFly, {0, 0, 0x4cf2}},
    {Action::kHeartBeat, {0, 0, 0x4ea6}},
});
constexpr std::array kContacts = std::to_array<Address<Contact>>({
    {Contact::kNothing, {0x3360, 0x61a2, 0x6a00}},
    {Contact::kKeen, {0x45c4, 0x73ba, 0x7c53}},
    {Contact::kShot, {0x4849, 0x75a8, 0x7e6b}},
    {Contact::kEnemyShot, {0x4a00, 0x775f, 0x46c6}},
    {Contact::kVorticon, {0x1d6e, 0x3f8c, 0x42d0}},
    {Contact::kYorp, {0x1a68, 0, 0}},
    {Contact::kGarg, {0x1bce, 0, 0}},
    {Contact::kButler, {0x1e94, 0, 0}},
    {Contact::kTank, {0x2045, 0, 0}},
    {Contact::kChain, {0x22bb, 0, 0}},
    {Contact::kIce, {0x22a6, 0, 0}},
    {Contact::kYouth, {0, 0x4093, 0x43d9}},
    {Contact::kElite, {0, 0x4283, 0}},
    {Contact::kScrub, {0, 0x4507, 0}},
    {Contact::kSpark, {0, 0x4716, 0x4e19}},
    {Contact::kMother, {0, 0, 0x470c}},
    {Contact::kMeep, {0, 0, 0x4898}},
    {Contact::kNinja, {0, 0, 0x49cd}},
    {Contact::kFoob, {0, 0, 0x4b7e}},
    {Contact::kHeart, {0, 0, 0x4ebe}},
});
constexpr std::array kThingActions = std::to_array<Address<ThingAction>>({
    {ThingAction::kNothing, {0x3360, 0x61a2, 0x6a00}},
    {ThingAction::kOpen, {0x273d, 0x557f, 0x5da9}},
    {ThingAction::kExtend, {0x4a8b, 0x77ef, 0x8090}},
    {ThingAction::kWithdraw, {0x4afa, 0x785e, 0x8101}},
    {ThingAction::kFlash, {0x4a45, 0x77a9, 0x8048}},
    {ThingAction::kThrow, {0x204a, 0, 0}},
    {ThingAction::kDrop, {0x2369, 0, 0}},
    {ThingAction::kBreakUp, {0, 0x4860, 0}},
    {ThingAction::kShootRight, {0, 0, 0x4d34}},
    {ThingAction::kShootDown, {0, 0, 0x4d9b}},
    {ThingAction::kStamp, {0, 0, 0x50f4}},
    {ThingAction::kReach, {0, 0, 0x52f1}},
    {ThingAction::kHold, {0, 0, 0x552e}},
    {ThingAction::kLoseLegs, {0, 0, 0x4fb6}},
    {ThingAction::kLoseRest, {0, 0, 0x5063}},
});

template<typename Table, typename Does>
int addressOf(const Table &table, Does does, int episode) {
    for (const auto &one : table)
        if (one.does == does)
            return one.at[size_t(episode - 1)];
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

    /** From the map; it goes on into the levels. */
    void start(const Overworld &map) { _map = &map; }
    /** One level alone. */
    void start(World &world) { _only = &world; }

    // The ticks of the step that comes. Leaves the game after the last.
    int step() {
        const int number = _game.world ? _game.world->number() : kMapLevel;
        if (number != _number) {
            const bool first = !_number;
            _number = number;
            _tiles.clear();
            _objects.clear();
            _waitsHere = 0;
            _last.clear();
            // The record starts once the picture is shown.
            if (first) {
                ++_waitsHere;
                return Console::kLeastTicks;
            }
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
    // Whether a step has gone by in this level: there are two waits before.
    bool played() const { return _waitsHere > 1; }

    void obey(const Command &command) {
        if (command.name == "ticks") {
            _ticks = command.number();
        } else if (command.name == "wait") {
            _waits = command.number();
        } else if (command.name == "place") {
            if (_only && command.arguments.size() == 2)
                _only->placeKeen(command.number() * kTile, std::atoi(command.arguments[1].c_str()) * kTile);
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
        const World *world = _game.world;
        // As record.py leaves out what the original only has from before: the
        // clock on the map, and the controls before a level's first step.
        _out << "step " << _steps << " ticks " << ticks << " clock "
             << (world ? std::to_string(_game.console.lastStep()) : "-") << " random " << int(_game.random.place())
             << " keys " << (held.empty() ? "-" : held) << '\n';
        std::ostringstream line;
        if (world && played()) {
            const Controls &controls = world->controls();
            line << "direction=" << controls.direction << " jump=" << controls.jump << " pogo=" << controls.pogo;
            put("controls", line.str());
            line.str({});
        }
        const Progress &progress = _game.progress;
        line << "level=" << _number << " view_x=" << (world ? world->viewX() : _map->view().x)
             << " view_y=" << (world ? world->viewY() : _map->view().y) << " score=" << progress.score
             << " lives=" << progress.lives << " shots=" << progress.shots << " pogo=" << progress.pogo;
        if (world)
            line << " leaving=" << world->leaving();
        put("state", line.str());
        std::string sums;
        for (const uint16_t word : _game.random.sums())
            for (const int byte : {word & 0xff, word >> 8})
                sums += hex(byte, 2);
        put("sums", sums);
        if (world)
            writeObjects(*world);
        else
            put("keen", "x=" + std::to_string(progress.mapX) + " y=" + std::to_string(progress.mapY));
        const Level &level = world ? world->level() : _map->level();
        writePlane(0, _tiles, level.tiles, level.width);
        writePlane(1, _objects, level.objects, level.width);
        ++_steps;
        ++_waitsHere;
    }

    // What changed since the last step, or nothing at the first of a level.
    void writePlane(int number, std::vector<uint16_t> &last, const std::vector<uint16_t> &now, int width) {
        for (size_t at = 0; at < std::min(last.size(), now.size()); ++at)
            if (last[at] != now[at])
                _out << "  map " << number << ' ' << at % size_t(width) << ' ' << at / size_t(width) << ' ' << now[at]
                     << '\n';
        last = now;
    }

    void writeObjects(const World &world) {
        const auto &objects = world.objects();
        // Until his first step Keen's box is the one from the map.
        for (size_t i = played() ? 0 : 1; i < objects.size(); ++i)
            put("object " + std::to_string(i), describe(world, objects[i]));
        for (size_t i = objects.size(); _last.erase("object " + std::to_string(i)); ++i)
            _out << "  object " << i << " gone\n";
        const auto &things = world.things();
        for (size_t i = 0; i < things.size(); ++i)
            put("thing " + std::to_string(i), describe(world, things[i]));
    }

    static std::string hex(int value, int digits) {
        std::array<char, 16> text;
        std::snprintf(text.data(), text.size(), "%0*x", digits, unsigned(value));
        return text.data();
    }

    std::string describe(const World &world, const Object &o) const {
        if (o.kind == Kind::kNone)
            return "free";
        // Episode 2's guard has a function of its own that does nothing.
        constexpr int kGuardTouched = 0x4677;
        const int contact =
            o.kind == Kind::kGuard ? kGuardTouched : addressOf(kContacts, o.contact, _game.data.episode);
        std::ostringstream line;
        line << "kind=" << world.numberOf(o.kind) << " active=" << o.awake << " x=" << o.x << " y=" << o.y
             << " left=" << o.box.left << " top=" << o.box.top << " right=" << o.box.right << " bottom=" << o.box.bottom
             << " move_x=" << o.moveX << " move_y=" << o.moveY << " speed_x=" << o.speedX << " speed_y=" << o.speedY
             << " w36=" << o.hits << " w38=" << o.firstPicture << " picture=" << o.picture << " time=" << o.time
             << " w44=" << o.own << " w46=" << o.next << " w48=" << o.stood
             << " think=" << hex(addressOf(kActions, o.action, _game.data.episode), 4) << " touch=" << hex(contact, 4);
        return line.str();
    }

    std::string describe(const World &world, const Thing &thing) const {
        const auto both = [](int low, int high) { return int32_t(uint32_t(low & 0xffff) | uint32_t(high) << 16); };
        std::ostringstream line;
        line << thing.x << ' ' << thing.y << ' ' << both(world.numberOf(thing.kind), thing.time) << ' '
             << both(thing.own[0], thing.own[1]) << ' ' << thing.own[2];
        // Eight that no thing uses.
        for (int i = 0; i < 8; ++i)
            line << " 0";
        line << ' ' << int16_t(addressOf(kThingActions, thing.action, _game.data.episode));
        return line.str();
    }

    std::vector<Command> _commands;
    Game &_game;
    PlayedSystem &_sys;
    std::ostream &_out;
    World *_only = nullptr;
    const Overworld *_map = nullptr;
    int _number = 0; // the level's, or kMapLevel
    size_t _next = 0;
    int _waits = 0;
    int _ticks = Console::kLeastTicks;
    int _steps = 0;
    int _waitsHere = 0; // in this level, or on the map since the last one
    std::set<std::string> _held;
    std::vector<uint32_t> _toRelease;
    std::vector<std::string> _tapped;
    std::map<std::string, std::string> _last;
    std::vector<uint16_t> _tiles;
    std::vector<uint16_t> _objects;
};

int cmdRecord(int argc, char **argv) {
    const std::string gameId = argc < 6 ? "" : argv[3];
    if (gameId != "keen1" && gameId != "keen2" && gameId != "keen3") {
        std::fprintf(stderr, "usage: reluva-tool keen record <game folder> <keen1 to 3> <keys file> <record> [seed]\n");
        return 2;
    }
    const int episode = gameId.back() - '0';
    std::ifstream keys(argv[4]);
    std::vector<Command> commands = readCommands(keys);
    if (commands.empty()) {
        std::fprintf(stderr, "%s has no commands\n", argv[4]);
        return 1;
    }
    Data data;
    if (Error err = load(argv[2], episode, data)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::ofstream out(argv[5], std::ios::binary);
    const int seed = argc > 6 ? std::atoi(argv[6]) : 0;
    out << gameId << " seed " << seed << '\n';

    PlayedSystem system;
    // The game's own keys, as in the original, and not the launcher's.
    std::map<std::string, std::string> settings;
    for (const auto &[action, scanCode] : controlKeys())
        if (!scanCode)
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
            const std::unique_ptr<Overworld> map = game.episode.map(game);
            recorder.start(*map);
            map->play();
        } else {
            const std::unique_ptr<World> world = game.episode.level(game, number);
            recorder.start(*world);
            world->play();
        }
        std::printf("the level ended\n");
    } catch (const GameLeft &) {}
    std::printf("%d steps written to %s\n", recorder.steps(), argv[5]);
    return out ? 0 : 1;
}

const reluva::tool::Commands
    kCommands("keen", {{"record", "<game folder> <keen1 to 3> <keys file> <record> [seed]",
                        "play a level, or from the map on, from a list of keys, and write down each step", cmdRecord}});

} // namespace
