// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's `keen record` for episodes 4 and 5.

#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/session.h"
#include "engines/keen/galaxy/world.h"
#include "engines/keen/tools/record.h"

#include <array>
#include <cstdio>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace reluva::keen::tools {

namespace {

using namespace reluva::keen::galaxy;

/** Writes down each step of episodes 4 and 5. */
class GalaxyRecorder : public Recorder {
public:
    GalaxyRecorder(const RecordOrder &order, Game &game, PlayedSystem &system, std::ostream &out)
        : Recorder(order, system, out, kTicks), _game(game) {}

    /** The ticks of the step that comes. Leaves the game after the last. */
    int step() {
        if (const int number = _game.world->level.number(); number != _number) {
            _number = number;
            forget();
            for (std::vector<uint16_t> &plane : _planes)
                plane.clear();
        }
        return next();
    }

private:
    static constexpr int kTicks = 3;

    void place(int x, int y) override { _game.world->placeKeen(x, y); }

    void write(int ticks) override {
        const World &world = *_game.world;
        putStep(ticks, std::to_string(world.clock), _game.random.place());
        std::ostringstream line;
        const Controls &controls = world.controls;
        line << "x=" << controls.x << " y=" << controls.y << " jump=" << controls.jump
             << " pogo=" << (controls.pogo ? 2 : 0);
        put("controls", line.str());
        line.str({});
        const Progress &progress = _game.progress;
        line << "level=" << _number << " view_x=" << int16_t(world.level.viewX())
             << " view_y=" << int16_t(world.level.viewY()) << " score=" << progress.score << " lives=" << progress.lives
             << " shots=" << progress.shots << " drops=" << progress.drops << " leaving=" << int(world.leaving);
        put("state", line.str());
        std::set<std::string> there;
        for (const Object *o = world.objects.first(); o; o = o->next) {
            // By the place the program has for it.
            const std::string name = "object " + hex(int(_game.data.program.objectsPlace()) + o->number * 0x4c, 4);
            there.insert(name);
            put(name, describe(*o));
        }
        for (const std::string &name : named("object "))
            if (!there.contains(name))
                gone(name);
        for (size_t i = 0; i < _planes.size(); ++i)
            putPlane(int(i), _planes[i], world.level.plane(Plane(i)), world.level.width());
    }

    static std::string describe(const Object &o) {
        std::ostringstream line;
        line << "kind=" << o.kind << " active=" << int(o.activity) << " clips=" << int(o.clipping) << " x=" << o.x
             << " y=" << o.y << " facing_x=" << o.facingX << " facing_y=" << o.facingY << " move_x=" << o.moveX
             << " move_y=" << o.moveY << " speed_x=" << o.speedX << " speed_y=" << o.speedY << " time=" << o.time
             << " state=" << hex(o.state, 4) << " picture=" << o.picture << " left=" << o.box.left
             << " top=" << o.box.top << " right=" << o.box.right << " bottom=" << o.box.bottom << " w54=" << o.ground
             << " w56=" << o.wallLeft << " w58=" << o.ceiling << " w60=" << o.wallRight;
        for (size_t i = 0; i < o.own.size(); ++i)
            line << " w" << 62 + i * 2 << '=' << o.own[i];
        return line.str();
    }

    Game &_game;
    int _number = -1; // the level's
    std::array<std::vector<uint16_t>, 3> _planes;
};

} // namespace

int recordGalaxy(RecordOrder &order, std::ostream &out) {
    Data data;
    if (Error err = load(order.folder, order.episode, data)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    PlayedSystem system;
    Console console(system, {}, data.audio, [](bool) { return true; });
    Game game(data, console);
    game.seed = uint8_t(order.seed);
    GalaxyRecorder recorder(order, game, system, out);
    console.setPace([&] { return recorder.step(); });
    try {
        if (Error err = console.start()) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        const Command first = order.commands[0];
        int number = 0;
        if (first.name == "demo" || first.name == "level") {
            number = first.number();
            order.commands.erase(order.commands.begin());
        }
        if (first.name == "demo") {
            game.playDemo(number);
        } else {
            game.request.newGame = Difficulty::kNormal;
            playGame(game, number);
        }
        std::printf("the game ended\n");
    } catch (const GameLeft &) {}
    std::printf("%d steps written\n", recorder.steps());
    return 0;
}

} // namespace reluva::keen::tools
