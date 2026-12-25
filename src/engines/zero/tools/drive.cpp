// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero drive: puts each class of vehicle on a plain, or on a
// map, and moves it about.

#include "common/fs.h"
#include "common/maths.h"
#include "devtools/tool.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/battle/vehicle.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/swbf/files.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

namespace stdfs = std::filesystem;

constexpr float kStep = 1.0f / 30;
constexpr float kApart = 30;

/** One class's turn on the map. */
class Drive {
public:
    Drive(ClassBook &book, const Battlefield &field, const VehicleClass &type, const StartPlace &start)
        : _field(field), _type(type), _vehicle(0, type, book, placeOf(start)) {
        _vehicle.seats().front().rider = 0;
    }

    /** Whether it moved as its kind should. */
    bool run();

private:
    static gfx::Mat4 placeOf(const StartPlace &start) {
        const float s = maths::sin(start.yaw);
        const float c = maths::cos(start.yaw);
        return frameOf({c, 0, -s}, {0, 1, 0}, {s, 0, c}, plus(start.place, {0, 0.5f, 0}));
    }
    void hold(float seconds, const Controls &controls);
    float height() const;
    bool guns();
    bool fly();

    const Battlefield &_field;
    const VehicleClass &_type;
    Vehicle _vehicle;
    int _steps = 0;
    int _crashes = 0;
};

void Drive::hold(float seconds, const Controls &controls) {
    for (float t = 0; t < seconds - kStep / 2; t += kStep) {
        _vehicle.update(kStep, &controls, _field.world(), _field.water());
        for (const VehicleEvent event : _vehicle.takeEvents()) {
            _steps += event == VehicleEvent::kStep;
            _crashes += event == VehicleEvent::kCrash;
        }
    }
}

float Drive::height() const {
    const gfx::Vec3 from = plus(_vehicle.place(), {0, 2, 0});
    const auto ground = _field.world().ray(from, plus(from, {0, -200, 0}), Stops::kVehicles);
    return ground ? _vehicle.place()[1] - ground->point[1] : 200;
}

bool Drive::guns() {
    int count = 0;
    int off = 0;
    for (Seat &seat : _vehicle.seats())
        for (Gun &gun : seat.guns) {
            ++count;
            // To the middle of where it can turn.
            const AimLimits &limits = seat.type->limits;
            const float yaw = (limits.yaw[0] + limits.yaw[1]) / 2;
            const float pitch = (limits.pitch[0] + limits.pitch[1]) / 2;
            gfx::Vec3 at{};
            for (int i = 0; i < 90; ++i) {
                Controls controls;
                controls.turn = yaw - seat.yaw;
                controls.look = seat.pitch - pitch;
                at = along(_vehicle.eyeOf(seat), axisOf(_vehicle.viewOf(seat), 2), 100);
                _vehicle.aim(seat, kStep, controls, at);
            }
            const Vehicle::Muzzle muzzle = _vehicle.muzzleOf(seat, gun, at);
            off += dot(muzzle.way, unit(minus(at, muzzle.place))) < 0.98f;
        }
    std::printf(" %zu seats, %d guns", _vehicle.seats().size(), count);
    std::printf(", %.1f m round, %.1f m high", _type.radius, _type.height);
    if (off > 0)
        std::printf(", %d of them pointing wrong", off);
    return off == 0;
}

bool Drive::fly() {
    Controls controls;
    controls.jump = true;
    hold(kStep, controls);
    hold(std::max(_type.takeoffTime + 2, 6.0f), {});
    const float up = height();
    const bool flies = _vehicle.flight() == Flight::kFlying;
    controls = {};
    controls.forward = 1;
    controls.look = 0.02f;
    hold(1, controls);
    controls.look = 0;
    hold(2, controls);
    const float speed = length(_vehicle.velocity());
    const float higher = height();
    const float before = _vehicle.yaw();
    controls.turn = 0.1f;
    hold(1, controls);
    const float turned = std::remainder(_vehicle.yaw() - before, 6.2831853f);
    std::printf(" takes off to %.1f m, flies at %.1f m/s, climbs to %.1f m, turns %.2f in a second", up, speed, higher,
                turned);
    return flies && speed > _type.midSpeed * 0.8f && higher > up && turned > 0.05f;
}

bool Drive::run() {
    hold(3, {});
    const float rest = height();
    const gfx::Vec3 from = _vehicle.place();
    hold(1, {});
    const float drift = length(minus(_vehicle.place(), from));
    const float level = axisOf(_vehicle.frame(), 1)[1]; // 1 is upright
    std::printf("  rests %.2f m up, %.2f upright, drifting %.2f m a second;", rest, level, drift);
    bool right = drift < 0.3f && rest > -1 && rest < 4 && level > 0.95f;
    if (_type.kind == VehicleClass::Kind::kFlyer) {
        right = fly() && right;
    } else if (!_type.isBuilding()) {
        Controls controls;
        controls.forward = 1;
        hold(3, controls);
        const float went = length(minus(_vehicle.place(), from));
        const float speed = length(_vehicle.velocity());
        hold(4, {});
        const float left = length(_vehicle.velocity());
        const float before = _vehicle.yaw();
        controls = {};
        controls.turn = 0.1f;
        hold(1, controls);
        const float turned = std::remainder(_vehicle.yaw() - before, 6.2831853f);
        std::printf(" goes %.1f m in 3 s, to %.1f m/s, stops at %.1f m/s, turns %.2f in a second, %.1f m up,", went,
                    speed, left, turned, height());
        if (_steps > 0)
            std::printf(" %d steps,", _steps);
        right = right && went > 2 && left < 1 && turned > 0.01f;
    }
    if (_crashes > 0)
        std::printf(" %d crashes,", _crashes);
    right = guns() && right;
    std::printf("%s\n", right ? "" : " (wrong)");
    return right;
}

int cmdDrive(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero drive <game folder> [map or plain] [class]\n");
        return 2;
    }
    const std::string map = argc > 3 ? fs::toLower(argv[3]) : "plain";
    const std::string only = argc > 4 ? fs::toLower(argv[4]) : "";
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    Battlefield field;
    if (!err && map == "plain") {
        constexpr float kFar = 1000;
        CollisionWorld plain;
        plain.addFace({{-kFar, 0, -kFar}, {-kFar, 0, kFar}, {kFar, 0, kFar}, {kFar, 0, -kFar}}, Stops::kAll, -1);
        plain.finish();
        field.take(std::move(plain), {}, {}, {});
    } else if (!err) {
        err = Error::fail("no map " + map);
        for (const size_t file : mapFiles(catalog))
            if (fs::toLower(stdfs::path(catalog.files()[file]).stem().string()) == map)
                err = field.load(catalog, file);
    }
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const std::optional<StartPlace> start = map == "plain" ? StartPlace{} : field.start(kApart);
    if (!start) {
        std::fprintf(stderr, "no open ground near a command post\n");
        return 1;
    }
    ClassBook book(catalog);
    std::set<std::string> done;
    size_t wrong = 0;
    for (const CatalogEntry &entry : catalog.entries()) {
        const std::string name = fs::toLower(entry.name);
        if (entry.tag != tag("entc") || (!only.empty() && name.find(only) == std::string::npos) || done.contains(name))
            continue;
        const VehicleClass *type = book.vehicle(entry.name, entry.file);
        if (!type || type->seats.empty())
            continue;
        done.insert(name);
        std::printf("%s: %.0f health,", type->name.c_str(), type->maxHealth);
        wrong += Drive(book, field, *type, *start).run() ? 0 : 1;
    }
    std::printf("%zu classes of vehicle, %zu wrong\n", done.size(), wrong);
    return wrong == 0 ? 0 : 1;
}

const Commands kCommands("zero", {{"drive", "<game folder> [map or plain] [class]",
                                   "put each class of vehicle and gun on open ground, and move it about", cmdDrive}});

} // namespace
