// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/audio/eax.h"

#include "common/archive.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace reluva::idtech3 {

namespace {

constexpr float kMaxReflectionsDelay = 0.3f; // EAX 3.0's longest, s
constexpr float kMaxReverbDelay = 0.1f;
constexpr uint32_t kUndefinedEnvironment = 26;
// How far behind a plane a point may be and still count as in front
// (0x10004740).
constexpr float kPlaneTolerance = 1.0f;

float dot(const Vec3f &a, const Vec3f &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Vec3f minus(const Vec3f &a, const Vec3f &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

// The DLL's: a zero vector stays zero.
Vec3f normalized(const Vec3f &v) {
    const float length = std::sqrt(dot(v, v));
    const float k = length != 0 ? 1.0f / length : 0.0f;
    return {v[0] * k, v[1] * k, v[2] * k};
}

// Which sides of `box` a point is outside of: x below 0x20, above 0x10;
// y 8, 4; z 2, 1.
uint32_t outcode(const Vec3f &p, const EalFile::Box &box) {
    uint32_t code = 0;
    for (int axis = 0; axis < 3; ++axis) {
        const uint32_t below = 0x20u >> (2 * axis);
        if (p[axis] < box.min[axis])
            code |= below;
        else if (p[axis] > box.max[axis])
            code |= below >> 1;
    }
    return code;
}

struct Face {
    int id = 0;
    int axis = 0;
    float plane = 0; // where it is along the axis
    float sign = 0;  // which way it faces
};

// The faces a point with `code` sees, in x, y, z order (0x10002bbc).
std::vector<Face> visibleFaces(uint32_t code, const EalFile::Box &box) {
    static constexpr std::array<std::array<int, 2>, 3> kIds{{{4, 5}, {3, 2}, {0, 1}}};
    std::vector<Face> faces;
    for (int axis = 0; axis < 3; ++axis) {
        const uint32_t below = 0x20u >> (2 * axis);
        if (code & (below >> 1))
            faces.push_back({kIds[axis][1], axis, box.max[axis], 1.0f});
        else if (code & below)
            faces.push_back({kIds[axis][0], axis, box.min[axis], -1.0f});
    }
    return faces;
}

// The two axes a face spans, as its hit is tested.
std::array<int, 2> faceAxes(int face) {
    if (face <= 1)
        return {0, 1};
    if (face <= 3)
        return {0, 2};
    return {2, 1};
}

} // namespace

audio::Mixer::RoomPaths sourceFilter(const SourcePath &path) {
    const float occlusion = float(path.occlusion);
    const float obstruction = float(path.obstruction);
    const float direct = occlusion * path.occlusionDirectRatio;
    const float room = occlusion * path.occlusionRoomRatio;
    audio::Mixer::RoomPaths f;
    f.directHigh = audio::millibelGain(obstruction + direct);
    f.directLow = audio::millibelGain(obstruction * path.obstructionLFRatio + direct * path.occlusionLFRatio);
    f.roomHigh = audio::millibelGain(room);
    f.roomLow = audio::millibelGain(room * path.occlusionLFRatio);
    return f;
}

audio::ReverbSettings underwaterEnvironment() {
    audio::ReverbSettings s;
    s.environment = 22;
    s.environmentSize = 1.8f;
    s.diffusion = 1.0f;
    s.room = -1000;
    s.roomHF = -4000;
    s.roomLF = 0;
    s.decayTime = 1.49f;
    s.decayHFRatio = 0.10f;
    s.decayLFRatio = 1.0f;
    s.reflections = -449;
    s.reflectionsDelay = 0.007f;
    s.reverb = 1700;
    s.reverbDelay = 0.011f;
    s.echoTime = 0.25f;
    s.echoDepth = 0;
    s.modulationTime = 1.18f;
    s.modulationDepth = 0.348f;
    s.airAbsorptionHF = -5.0f;
    s.hfReference = 5000;
    s.lfReference = 250;
    s.roomRolloffFactor = 0;
    s.flags = 0x3f;
    return s;
}

audio::ReverbSettings interpolateEnvironment(const audio::ReverbSettings &from, const audio::ReverbSettings &to,
                                             float ratio) {
    if (ratio >= 1.0f)
        return to;
    if (ratio <= 0.0f)
        return from;
    const float back = 1.0f - ratio;
    auto linear = [&](float a, float b) { return a == b ? a : a * back + b * ratio; };
    auto level = [&](int32_t a, int32_t b) { return a == b ? a : int32_t(float(a) * back + float(b) * ratio); };
    auto geometric = [&](float a, float b, float bias = 0.0f) {
        return a == b ? a : std::exp(std::log(a + bias) * back + std::log(b + bias) * ratio);
    };
    // Each pan made at most 1 long first; a part the two share stays.
    auto pan = [&](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        auto unit = [](std::array<float, 3> v) {
            const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            if (len > 1.0f)
                for (float &c : v)
                    c /= len;
            return v;
        };
        const std::array<float, 3> ua = unit(a);
        const std::array<float, 3> ub = unit(b);
        std::array<float, 3> out{};
        for (size_t i = 0; i < 3; ++i)
            out[i] = a[i] == b[i] ? a[i] : ub[i] + back * (ua[i] - ub[i]);
        return out;
    };
    audio::ReverbSettings r;
    r.environment = kUndefinedEnvironment;
    r.environmentSize = geometric(from.environmentSize, to.environmentSize);
    r.diffusion = linear(from.diffusion, to.diffusion);
    r.room = level(from.room, to.room);
    r.roomHF = level(from.roomHF, to.roomHF);
    r.roomLF = level(from.roomLF, to.roomLF);
    r.decayTime = geometric(from.decayTime, to.decayTime);
    r.decayHFRatio = geometric(from.decayHFRatio, to.decayHFRatio);
    r.decayLFRatio = geometric(from.decayLFRatio, to.decayLFRatio);
    r.reflections = level(from.reflections, to.reflections);
    // The delays may be 0: a tenth of a millisecond added for the log.
    r.reflectionsDelay = from.reflectionsDelay == to.reflectionsDelay
                             ? from.reflectionsDelay
                             : geometric(from.reflectionsDelay, to.reflectionsDelay, 0.0001f);
    r.reflectionsPan = pan(from.reflectionsPan, to.reflectionsPan);
    r.reverb = level(from.reverb, to.reverb);
    r.reverbDelay =
        from.reverbDelay == to.reverbDelay ? from.reverbDelay : geometric(from.reverbDelay, to.reverbDelay, 0.0001f);
    r.reverbPan = pan(from.reverbPan, to.reverbPan);
    r.echoTime = geometric(from.echoTime, to.echoTime);
    r.echoDepth = linear(from.echoDepth, to.echoDepth);
    r.modulationTime = geometric(from.modulationTime, to.modulationTime);
    r.modulationDepth = linear(from.modulationDepth, to.modulationDepth);
    r.airAbsorptionHF = linear(from.airAbsorptionHF, to.airAbsorptionHF);
    r.hfReference = geometric(from.hfReference, to.hfReference);
    r.lfReference = geometric(from.lfReference, to.lfReference);
    r.roomRolloffFactor = linear(from.roomRolloffFactor, to.roomRolloffFactor);
    r.flags = from.flags & to.flags;
    r.reflectionsDelay = std::min(r.reflectionsDelay, kMaxReflectionsDelay);
    r.reverbDelay = std::min(r.reverbDelay, kMaxReverbDelay);
    return r;
}

int32_t EaxRooms::room(const Vec3f &point) const {
    const EalFile &f = *_file;
    int32_t node = f.root;
    // A tree that loops is cut off where a sound one couldn't be.
    for (size_t steps = 0; node >= 0 && size_t(node) < f.nodes.size() && steps <= f.nodes.size(); ++steps) {
        const EalFile::Node &n = f.nodes[size_t(node)];
        const float d = dot(n.normal, minus(point, n.point));
        const int32_t child = d >= -kPlaneTolerance ? n.front : n.back;
        if (uint32_t(child) & EalFile::kLeaf) {
            const uint32_t leaf = uint32_t(child) & ~EalFile::kLeaf;
            return leaf < f.leafRooms.size() ? f.leafRooms[leaf] : -1;
        }
        node = child;
    }
    return -1;
}

const audio::ReverbSettings *EaxRooms::environment(int32_t id) const {
    if (id == -1)
        return &_file->defaultEnvironment;
    if (id < 0 || size_t(id) >= _file->environments.size())
        return nullptr;
    return &_file->environments[size_t(id)].settings;
}

int32_t EaxRooms::listenerEnvironment(const Vec3f &point, bool lock) {
    const int32_t r = room(point);
    if (lock) {
        _listenerRoom = r;
        _listenerPoint = point;
    }
    const std::vector<int32_t> &envs = _file->roomEnvironments;
    return r >= 0 && size_t(r) < envs.size() ? envs[size_t(r)] : -1;
}

SourcePath EaxRooms::source(const Vec3f &point) const {
    const EalFile &f = *_file;
    SourcePath out;
    out.occlusionRoomRatio = 0.5f; // the DLL's, where nothing occludes
    const int32_t sourceRoom = room(point);
    const size_t width = f.roomEnvironments.size() + 1;
    const int64_t cell = int64_t(width) * (int64_t(_listenerRoom) + 1) + sourceRoom + 1;
    const int32_t between = cell >= 0 && size_t(cell) < f.roomMaterials.size() ? f.roomMaterials[size_t(cell)] : -2;
    if (between > -2) {
        const EalFile::Material &m =
            between >= 0 && size_t(between) < f.materials.size() ? f.materials[size_t(between)] : f.defaultMaterial;
        if (m.flags == 1) {
            out.obstruction = m.level;
            out.obstructionLFRatio = m.lfRatio;
        } else {
            out.occlusion = m.level;
            out.occlusionLFRatio = m.lfRatio;
            out.occlusionRoomRatio = m.roomRatio;
        }
    }
    if (sourceRoom != _listenerRoom)
        return out;

    int32_t best = 0;
    for (const EalFile::Box &box : f.boxes) {
        if (box.room < sourceRoom)
            continue;
        if (box.room > sourceRoom)
            break;
        const uint32_t heard = outcode(_listenerPoint, box);
        const uint32_t code = outcode(point, box);
        if ((heard & code) == 0) {
            for (const Face &face : visibleFaces(code, box)) {
                // The line from the sound to the listener where it meets
                // the face's plane; the DLL doesn't check that it's
                // between them.
                const float across = (_listenerPoint[face.axis] - point[face.axis]) * face.sign;
                if (across == 0)
                    continue;
                const float t = -((point[face.axis] - face.plane) * face.sign) / across;
                Vec3f hit;
                for (int i = 0; i < 3; ++i)
                    hit[i] = (1 - t) * point[i] + t * _listenerPoint[i];
                const auto [u, v] = faceAxes(face.id);
                if (hit[u] < box.min[u] || hit[u] > box.max[u] || hit[v] < box.min[v] || hit[v] > box.max[v])
                    continue;
                best = std::min(best, diffraction(point, hit, face.id, box));
                break;
            }
        }
        if (best <= f.diffractionLevel) {
            best = f.diffractionLevel;
            break;
        }
    }
    if (best < 0) {
        out.obstruction = std::min(out.obstruction, best);
        out.obstructionLFRatio = std::max(out.obstructionLFRatio, f.diffractionLFRatio);
    }
    return out;
}

int32_t EaxRooms::diffraction(const Vec3f &source, Vec3f hit, int face, const EalFile::Box &box) const {
    const EalFile &f = *_file;
    // To the edge on the far side of the box's middle from the hit: along
    // z on the y faces, else along y.
    const int axis = face == 2 || face == 3 ? 2 : 1;
    const float middle = (box.min[axis] - box.max[axis]) * 0.5f + box.max[axis];
    hit[axis] = hit[axis] >= middle ? box.min[axis] : box.max[axis];
    const float bend = dot(normalized(minus(_listenerPoint, hit)), normalized(minus(source, hit)));
    if (bend >= 0)
        return f.diffractionLevel;
    // Past the angle, all of it; short of it, a share.
    const float x = bend + 1.0f;
    const float threshold = float(f.diffractionAngle) * 0.011111111f;
    return x < threshold ? int32_t(float(f.diffractionLevel) * x / threshold) : f.diffractionLevel;
}

std::shared_ptr<EaxRooms> loadLevelRooms(const SearchSet &files, const std::string &map) {
    std::vector<uint8_t> data;
    auto file = std::make_shared<EalFile>();
    if (files.read("eagle/" + map + ".eal", data) || !parseEal(data, *file))
        return nullptr;
    return std::make_shared<EaxRooms>(std::move(file));
}

} // namespace reluva::idtech3
