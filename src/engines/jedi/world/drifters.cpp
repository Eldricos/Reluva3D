// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/drifters.h"

#include "engines/jedi/world/collision.h"

namespace reluva::jedi {

void Drifters::run() {
    for (Drifter &drifter : _drifters) {
        SceneObject &object = _stage.object(drifter.object);
        if (object.sector < 0) // taken or crushed, but not gone yet
            continue;
        const Fixed floor = _stage.scene.sectors[size_t(object.sector)].gapAt(object.place.y).floor;
        if (const auto by = _stage.machinery.driftOf(object.sector, object.place.y)) {
            drifter.speed.x = by->x;
            drifter.speed.z = by->z;
        }
        if ((drifter.speed.x | drifter.speed.z) != 0)
            goAlong(drifter);
        if (object.falls)
            fall(drifter, floor);
        const Fixed left = kOne - 2 * _stage.seconds;
        drifter.speed.x = multiply(drifter.speed.x, left);
        drifter.speed.z = multiply(drifter.speed.z, left);
        turn(object);
    }
}

void Drifters::forget(int object) {
    _drifters.remove_if([object](const Drifter &drifter) { return drifter.object == object; });
}

void Drifters::goAlong(Drifter &drifter) {
    const Vector3 from = _stage.object(drifter.object).place;
    const Level::Vertex to{add(from.x, _stage.eachSecond(drifter.speed.x)),
                           add(from.z, _stage.eachSecond(drifter.speed.z))};
    const int began = _stage.object(drifter.object).sector;
    LinePath path(_stage.scene, {from.x, from.z}, to);
    int sector = began;
    // Only a wall stops it, no step however high (0x5bbdc).
    for (int wall = path.next(sector); wall >= 0; wall = path.next(sector)) {
        sector = _stage.scene.sectors[size_t(sector)].walls[size_t(wall)].next;
        if (sector < 0)
            return;
    }
    SceneObject &object = _stage.object(drifter.object);
    object.place.x = to.x;
    object.place.z = to.z;
    if (sector != began)
        _stage.machinery.enterSector(drifter.object, sector);
}

void Drifters::fall(Drifter &drifter, Fixed floor) {
    constexpr Fixed kGravity = 150 * kOne;
    Fixed &y = _stage.object(drifter.object).place.y;
    drifter.speed.y = add(drifter.speed.y, _stage.eachSecond(kGravity));
    y = add(y, _stage.eachSecond(drifter.speed.y));
    if (y > floor) {
        drifter.speed.y = 0;
        y = floor;
    }
}

void Drifters::turn(SceneObject &object) const {
    if (object.spin == SceneObject().spin)
        return;
    const auto turned = [&](int angle, int speed) { return int(int16_t(angle + _stage.eachSecond(speed))); };
    object.pitch = turned(object.pitch, object.spin[0]);
    object.yaw = turned(object.yaw, object.spin[1]);
    object.roll = turned(object.roll, object.spin[2]);
    object.turn = rotation(object.pitch, object.yaw, object.roll);
}

} // namespace reluva::jedi
