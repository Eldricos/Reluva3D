// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/game/object_model.h"

#include "common/maths.h"
#include "engines/stacademy/formats/scenes.h"
#include "image/pcx.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace reluva::stacademy {

namespace {

using Point = std::array<float, 3>;

constexpr float kDegrees = 3.14159265f / 180.0f;

std::string folderOf(const std::string &path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? "" : path.substr(0, slash);
}

// The file's own name, without its extension.
std::string baseOf(const std::string &path) {
    const size_t slash = path.find_last_of("/\\:");
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    return name.substr(0, name.find_last_of('.'));
}

// A key's place, turning and size put on a point, as LightWave does: size,
// then bank about Z, pitch about X, and heading about Y.
Point moved(const SceneKey &key, Point p) {
    for (size_t i = 0; i < 3; ++i)
        p[i] *= key.scale[i];
    const auto turn = [&p](size_t a, size_t b, float degrees) {
        const float s = maths::sin(degrees * kDegrees);
        const float c = maths::cos(degrees * kDegrees);
        const float first = p[a] * c + p[b] * s;
        p[b] = p[b] * c - p[a] * s;
        p[a] = first;
    };
    turn(0, 1, key.angles[2]);
    turn(2, 1, key.angles[1]);
    turn(0, 2, key.angles[0]);
    for (size_t i = 0; i < 3; ++i)
        p[i] += key.position[i];
    return p;
}

// Between two keys in a straight line, where LightWave goes in a curve.
SceneKey keyAt(const SceneObject &object, int frame) {
    if (object.keys.empty())
        return {};
    const SceneKey *before = &object.keys.front();
    for (const SceneKey &key : object.keys) {
        if (key.frame > frame) {
            if (key.frame == before->frame || frame <= before->frame)
                return *before;
            const float t = float(frame - before->frame) / float(key.frame - before->frame);
            SceneKey out = *before;
            for (size_t i = 0; i < 3; ++i) {
                out.position[i] += (key.position[i] - before->position[i]) * t;
                out.angles[i] += (key.angles[i] - before->angles[i]) * t;
                out.scale[i] += (key.scale[i] - before->scale[i]) * t;
            }
            return out;
        }
        before = &key;
    }
    return *before;
}

class Loader {
public:
    Loader(const GameFiles &files, ObjectModel &out) : _files(files), _out(out) {}

    // `place` puts a point of the model where it belongs; its pictures are found from `folder`.
    template<typename Place>
    Error add(const std::string &name, const std::string &folder, Place &&place) {
        std::vector<uint8_t> data;
        Model model;
        if (Error e = _files.read(name, data))
            return e;
        if (Error e = readModel(data.data(), data.size(), model))
            return Error::fail(name + ": " + e.message);
        for (const ModelPolygon &polygon : model.polygons) {
            const ModelSurface &surface = model.surfaces[polygon.surface];
            const int image = surface.hasTexture ? picture(surface.texture.picture, folder) : -1;
            for (uint32_t i = 2; i < polygon.count; ++i) { // points and lines are left
                ObjectTriangle t;
                const std::array<uint32_t, 3> from{polygon.first, polygon.first + i - 1, polygon.first + i};
                for (size_t c = 0; c < 3; ++c) {
                    const Point &point = model.points[model.corners[from[c]]];
                    t.corners[c].texture = textureCoordinates(surface.texture, point);
                    t.corners[c].position = place(point);
                    const Point &p = t.corners[c].position;
                    _out.radius = std::max(_out.radius, std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]));
                }
                joinSeam(surface.texture, t);
                t.normal = normalOf(t);
                t.color = surface.color;
                t.diffuse = surface.diffuse;
                t.luminosity = surface.luminosity;
                t.picture = image;
                t.twoSided = (surface.flags & 0x100) != 0;
                _out.triangles.push_back(t);
            }
        }
        return Error::success();
    }

private:
    // A picture round a model meets itself: a triangle across the join goes on past its edge.
    static void joinSeam(const ModelTexture &texture, ObjectTriangle &t) {
        if (texture.mapping == ModelTexture::Mapping::kPlanar)
            return;
        float most = 0.0f;
        for (const ObjectTriangle::Corner &c : t.corners)
            most = std::max(most, c.texture[0]);
        for (ObjectTriangle::Corner &c : t.corners)
            if (most - c.texture[0] > 0.5f)
                c.texture[0] += 1.0f;
    }

    static Point normalOf(const ObjectTriangle &t) {
        const Point &a = t.corners[0].position;
        const Point &b = t.corners[1].position;
        const Point &c = t.corners[2].position;
        const Point u{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const Point v{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        Point n{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        for (float &value : n)
            value = length > 0.0f ? value / length : 0.0f;
        return n;
    }

    // The models name the artists' own files (`.iff` and all). The game's are
    // `.PCX` of the same name, in TEXTURE beside the scene or its folder.
    int picture(const std::string &named, const std::string &folder) {
        const std::string file = "/" + baseOf(named) + ".pcx";
        const std::string key = normalizeArchiveName(file);
        const auto found = _pictures.find(key);
        if (found != _pictures.end())
            return found->second;
        int index = -1;
        for (const std::string &place : {folder + "/TEXTURE", folderOf(folder) + "/TEXTURE"}) {
            std::vector<uint8_t> data;
            image::Image image;
            if (!_files.has(place + file) || _files.read(place + file, data) ||
                image::decodePcx(data.data(), data.size(), image))
                continue;
            index = int(_out.pictures.size());
            _out.pictures.push_back(std::move(image));
            break;
        }
        if (index < 0)
            _out.missing.push_back(folder + "/TEXTURE" + file);
        _pictures.emplace(key, index);
        return index;
    }

    const GameFiles &_files;
    ObjectModel &_out;
    std::map<std::string, int> _pictures;
};

} // namespace

Error loadObjectModel(const GameFiles &files, const std::string &name, int frame, ObjectModel &out) {
    out = {};
    Loader loader(files, out);
    const std::string folder = folderOf(name);
    const std::string extension = normalizeArchiveName(name.substr(name.find_last_of('.') + 1));
    if (extension != "lws") {
        // In OBJ, which is beside the scene.
        return loader.add(name, folderOf(folder), [](const Point &p) { return p; });
    }
    std::vector<uint8_t> data;
    Scene scene;
    if (Error e = files.read(name, data))
        return e;
    if (Error e = readScene(data.data(), data.size(), scene))
        return Error::fail(name + ": " + e.message);
    std::vector<SceneKey> keys;
    for (const SceneObject &object : scene.objects)
        keys.push_back(keyAt(object, frame));
    for (size_t i = 0; i < scene.objects.size(); ++i) {
        if (scene.objects[i].file.empty())
            continue;
        const std::string model = folder + "/OBJ/" + baseOf(scene.objects[i].file) + ".LWO";
        if (!files.has(model)) {
            out.missing.push_back(model);
            continue;
        }
        const Error e = loader.add(model, folder, [&](Point p) {
            // Up the parents, no further than there are objects should they go round.
            size_t steps = 0;
            for (int at = int(i); at >= 0 && steps < scene.objects.size();
                 at = scene.objects[size_t(at)].parent, ++steps)
                p = moved(keys[size_t(at)], p);
            return p;
        });
        if (e)
            return e;
    }
    return Error::success();
}

} // namespace reluva::stacademy
