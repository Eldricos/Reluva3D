// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's `keen record` for episodes 1 to 3.

#include "engines/keen/tools/record.h"
#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/overworld.h"
#include "engines/keen/vorticons/world.h"

#include <array>
#include <cstdio>
#include <map>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

namespace reluva::keen::tools {

namespace {

using namespace reluva::keen::vorticons;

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

/** Writes down each step of episodes 1 to 3. */
class VorticonsRecorder : public Recorder {
public:
    VorticonsRecorder(const RecordOrder &order, Game &game, PlayedSystem &system, std::ostream &out)
        : Recorder(order, system, out, Console::kLeastTicks), _game(game) {}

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
            forget();
            // The record starts once the picture is shown.
            if (first) {
                ++_waitsHere;
                return Console::kLeastTicks;
            }
        }
        return next();
    }

private:
    // Whether a step has gone by in this level: there are two waits before.
    bool played() const { return _waitsHere > 1; }

    void place(int x, int y) override {
        if (_only)
            _only->placeKeen(x * kTile, y * kTile);
    }

    void write(int ticks) override {
        const World *world = _game.world;
        // As record.py leaves out what the original only has from before: the
        // clock on the map, and the controls before a level's first step.
        putStep(ticks, world ? std::to_string(_game.console.lastStep()) : "-", _game.random.place());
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
        putPlane(0, _tiles, level.tiles, level.width);
        putPlane(1, _objects, level.objects, level.width);
        ++_waitsHere;
    }

    void writeObjects(const World &world) {
        const auto &objects = world.objects();
        // Until his first step Keen's box is the one from the map.
        for (size_t i = played() ? 0 : 1; i < objects.size(); ++i)
            put("object " + std::to_string(i), describe(world, objects[i]));
        for (size_t i = objects.size(); gone("object " + std::to_string(i));)
            ++i;
        const auto &things = world.things();
        for (size_t i = 0; i < things.size(); ++i)
            put("thing " + std::to_string(i), describe(world, things[i]));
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

    Game &_game;
    World *_only = nullptr;
    const Overworld *_map = nullptr;
    int _number = 0;    // the level's, or kMapLevel
    int _waitsHere = 0; // in this level, or on the map since the last one
    std::vector<uint16_t> _tiles;
    std::vector<uint16_t> _objects;
};

} // namespace

int recordVorticons(RecordOrder &order, std::ostream &out) {
    Data data;
    if (Error err = load(order.folder, order.episode, data)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    PlayedSystem system;
    // The game's own keys, as in the original, and not the launcher's.
    std::map<std::string, std::string> settings;
    for (const auto &[action, scanCode] : controlKeys())
        if (!scanCode)
            settings["binding." + action.context + "." + action.id] = "";
    Console console(system, settings, data.sounds, [](bool) { return true; });
    Game game(data, console, Random(data.program.randomTables(), uint8_t(order.seed)), order.folder, {});
    game.startNew();
    const int number = order.commands[0].name == "level" ? order.commands[0].number() : kMapLevel;
    if (number != kMapLevel)
        order.commands.erase(order.commands.begin());
    VorticonsRecorder recorder(order, game, system, out);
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
    std::printf("%d steps written\n", recorder.steps());
    return 0;
}

} // namespace reluva::keen::tools
