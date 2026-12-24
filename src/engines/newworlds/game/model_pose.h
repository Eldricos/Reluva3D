// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/render/model_textures.h"

#include <map>
#include <string>
#include <vector>

namespace reluva::newworlds {

// Moving a model's parts: the crew's and construction vehicles' .arf
// animations, and the turrets and guns of tanks, artillery and defences.
// A geometry part belongs to one of the .mdl's nodes (GeoModel::Part::node,
// named by the .mdl's parts list: turret=1, gun=2); see
// docs/engines/newworlds/formats/mdl.md#moving-parts.

// Where a part is moved to: v' = to + m × (v − from); normals turn by m.
struct PartPose {
    bool moved = false;
    float m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    GeoModel::Vec3 from{0, 0, 0};
    GeoModel::Vec3 to{0, 0, 0};

    GeoModel::Vec3 turn(const GeoModel::Vec3 &v) const {
        return {m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z,
                m[6] * v.x + m[7] * v.y + m[8] * v.z};
    }
    GeoModel::Vec3 apply(const GeoModel::Vec3 &v) const {
        if (!moved)
            return v;
        const GeoModel::Vec3 r = turn({v.x - from.x, v.y - from.y, v.z - from.z});
        return {to.x + r.x, to.y + r.y, to.z + r.z};
    }
};
using Pose = std::vector<PartPose>; // one per geometry part

// An .arf animation: its frames (a transform per animated part each) and
// the .mdl state it plays (walk, stand, manipulate).
struct Animation {
    std::string name;
    std::string state;
    std::vector<std::vector<PartTransform>> frames;
};

// The model descriptions and animations in a set of archives, found by model.
class ModelDescriptions {
public:
    explicit ModelDescriptions(const Archives &archives);
    // A model's .mdl: the same folder and name under mdl/ (geo/kln/k_bop.geo:
    // mdl/kln/k_bop.mdl), or without the underscores (geo/map/ice/ice_07.geo:
    // mdl/ice/ice07.mdl), or without a suffix (k_bop_l: k_bop).
    bool find(const std::string &modelName, MdlModel &out) const;
    // The .arf sets that fit it (docs/engines/newworlds/formats/arf.md#the-sets-in-every-actor-archive),
    // those named like the model first, then those in its folder.
    std::vector<Animation> animations(const std::string &modelName, const MdlModel &mdl) const;
    // Its first state's materials (mdl.h mdlMaterials), for a geometry with
    // that many texture slots; empty if it has no model description or no list.
    std::vector<MdlMaterial> materials(const std::string &modelName, size_t slots) const;

private:
    const Archives &_archives;
    std::map<std::string, EntryRef> _modelDescriptions; // by "folder/stem"
};

// An animation frame's pose: each part moved by the animated part of its
// node's name, from the .mdl's reference pose (docs/engines/newworlds/formats/arf.md#behaviour).
Pose framePose(const GeoModel &geo, const MdlModel &mdl, const std::vector<PartTransform> &frame);

// Whether the model has a turret (turret or turret_1 ... in its parts).
bool hasTurret(const MdlModel &mdl);
// Its turrets turned by yaw (radians, anticlockwise from above) about the
// upright through their turret_axis points, and their guns, turning with
// them, raised by pitch (radians, muzzles up) about the line across them
// through their gun_elevate points. The guns point along −y.
Pose turretPose(const GeoModel &geo, const MdlModel &mdl, float yaw, float pitch);
// A gun's muzzle as that pose puts it, in the model's own axes: gun -1
// the plain gun_muzzle point, gun k gun_muzzle_<k+1> (as STNW.exe names a
// type's weapon k's, 0x5c1dc3); false if it has none.
bool muzzlePoint(const GeoModel &geo, const MdlModel &mdl, int gun, float yaw, float pitch, GeoModel::Vec3 &out);
// A gun's turning points in the model's axes, unposed: its turret's axis
// (turret_axis, or _N for gun N) and its elevation point (gun_elevate);
// either standing for the other where only one is named; false if neither.
bool gunPivots(const GeoModel &geo, const MdlModel &mdl, int gun, GeoModel::Vec3 &axis, GeoModel::Vec3 &elevate);

} // namespace reluva::newworlds
