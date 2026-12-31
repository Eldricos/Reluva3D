// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/scene/scene.h"

#include "engines/gamepp/game_files.h"
#include "engines/gamepp/pages/picture.h"

#include "common/log.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr float kFullColour = 127; // the files' and the scripts' colours go from 0 to it, their alpha to 255
constexpr float kFontPicture = 256;
constexpr float kLineWidth = 5; // of a flat stage's units: the original's one pixel, 640 across

float dot(const Model::Vec3 &a, const Model::Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Model::Vec3 less(const Model::Vec3 &a, const Model::Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

Model::Vec3 unit(const Model::Vec3 &v) {
    const float length = std::sqrt(dot(v, v));
    return length > 0 ? Model::Vec3{v[0] / length, v[1] / length, v[2] / length} : v;
}

float turnedTo(const Model::Vec3 &a, const Model::Vec3 &b, const Model::Vec3 &c) {
    // Below 0 for a triangle seen the way round the original leaves out.
    const Model::Vec3 u = less(b, a);
    const Model::Vec3 v = less(c, a);
    return dot(a, {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]});
}

template<typename T>
T *numbered(std::vector<T> &list, uint32_t number) {
    return number && number <= list.size() ? &list[number - 1] : nullptr;
}

template<typename T>
const T *numbered(const std::vector<T> &list, uint32_t number) {
    return number && number <= list.size() ? &list[number - 1] : nullptr;
}

template<typename T>
uint32_t added(std::vector<T> &list, T one) {
    list.push_back(std::move(one));
    return uint32_t(list.size());
}

// Part of the way from one of an animation's frames to the next.
std::vector<Animation::Turn> turnsAt(const Animation &animation, float frame) {
    if (animation.frames.empty())
        return {};
    const float last = float(animation.frames.size() - 1);
    const float at = std::clamp(frame, 0.0f, last);
    const auto from = size_t(at);
    std::vector<Animation::Turn> out = animation.frames[from];
    const float part = at - float(from);
    if (part <= 0)
        return out;
    const std::vector<Animation::Turn> &to = animation.frames[from + 1];
    for (size_t j = 0; j < std::min(out.size(), to.size()); ++j) {
        Animation::Turn &t = out[j];
        t.scale += (to[j].scale - t.scale) * part;
        for (size_t k = 0; k < 3; ++k)
            t.offset[k] += (to[j].offset[k] - t.offset[k]) * part;
        float with = 0;
        for (size_t k = 0; k < 4; ++k)
            with += t.rotation[k] * to[j].rotation[k];
        float length = 0;
        for (size_t k = 0; k < 4; ++k) {
            t.rotation[k] += ((with < 0 ? -to[j].rotation[k] : to[j].rotation[k]) - t.rotation[k]) * part;
            length += t.rotation[k] * t.rotation[k];
        }
        for (float &r : t.rotation)
            r /= length > 0 ? std::sqrt(length) : 1;
    }
    return out;
}

} // namespace

Model::Vec3 Placed::turned(const Model::Vec3 &v) const {
    Model::Vec3 out{};
    for (size_t r = 0; r < 3; ++r)
        for (size_t k = 0; k < 3; ++k)
            out[k] += v[r] * rows[r][k];
    return out;
}

Model::Vec3 Placed::at(const Model::Vec3 &v) const {
    const Model::Vec3 t = turned(v);
    return {t[0] + place[0], t[1] + place[1], t[2] + place[2]};
}

Model::Vec3 Placed::seen(const Model::Vec3 &v) const {
    const Model::Vec3 from = less(v, place);
    return {dot(from, rows[0]), dot(from, rows[1]), dot(from, rows[2])};
}

/** A batch, and how it's put in order. */
struct Scene::Shown {
    SceneBatch batch;
    float distance = 0;
};

uint32_t Scene::addLight(Light light) {
    return added(_lights, std::move(light));
}
uint32_t Scene::addMaterial(Material material) {
    return added(_materials, std::move(material));
}
uint32_t Scene::addFlat(float depth) {
    return added(_flats, Flat{depth, {}});
}
uint32_t Scene::addInstance(Instance instance) {
    return added(_instances, std::move(instance));
}
int32_t Scene::addGroup(uint32_t flat, Group group) {
    Flat *f = numbered(_flats, flat);
    return f ? int32_t(added(f->groups, std::move(group))) - 1 : -1;
}

Scene::Light *Scene::light(uint32_t number) {
    return numbered(_lights, number);
}
Scene::Material *Scene::material(uint32_t number) {
    return numbered(_materials, number);
}
Scene::Flat *Scene::flat(uint32_t number) {
    return numbered(_flats, number);
}
Scene::Group *Scene::group(uint32_t flat, int32_t number) {
    Flat *f = numbered(_flats, flat);
    return f && number >= 0 ? numbered(f->groups, uint32_t(number) + 1) : nullptr;
}
Scene::Instance *Scene::instance(uint32_t number) {
    return numbered(_instances, number);
}
const Scene::Font *Scene::font(uint32_t number) const {
    const auto *f = numbered(_fonts, number);
    return f ? f->get() : nullptr;
}

namespace {

// The number of a file's model, animation or font, read into `list` the first time.
template<typename T, typename Read>
uint32_t numberOfFile(std::map<std::string, uint32_t> &numbers, std::vector<std::unique_ptr<T>> &list,
                      const std::string &path, Read &&read) {
    const auto [it, first] = numbers.try_emplace(path, 0);
    if (first) {
        auto one = std::make_unique<T>();
        if (const Error err = read(*one))
            log::warning("%s: %s", path.c_str(), err.message.c_str());
        else
            it->second = added(list, std::move(one));
    }
    return it->second;
}

} // namespace

uint32_t Scene::modelOf(const std::string &path) {
    return numberOfFile(_read, _models, path, [&](Model &out) {
        std::vector<uint8_t> data;
        Error err = _files.shape(path, data);
        return err ? err : readModel(data, out);
    });
}

uint32_t Scene::animationOf(const std::string &path) {
    return numberOfFile(_read, _animations, path, [&](Animation &out) {
        std::vector<uint8_t> data;
        Error err = _files.shape(path, data);
        return err ? err : readAnimation(data, out);
    });
}

uint32_t Scene::fontOf(const std::string &path) {
    return numberOfFile(_read, _fonts, path, [&](Font &out) {
        const std::string file = path.substr(path.rfind('/') + 1);
        out.name = file.substr(0, file.rfind('.'));
        std::vector<uint8_t> data;
        Error err = _files.main().read("Fonts/" + file, data);
        return err ? err : readFont(data, out.characters);
    });
}

SceneColour Scene::lit(int32_t stage, const SceneColour &colour, const Model::Vec3 &place,
                       const Model::Vec3 &normal) const {
    std::array<float, 3> light{};
    for (const Light &l : _lights) {
        if (!l.on || std::find(l.stages.begin(), l.stages.end(), stage) == l.stages.end())
            continue;
        float much = 1;
        if (l.kind == LightKind::kDirectional) {
            much = -dot(normal, unit(l.place));
        } else if (l.kind == LightKind::kOmni) {
            const Model::Vec3 to = less(l.place, place);
            const float squared = dot(to, to);
            if (squared > l.outer * l.outer || l.outer <= 0)
                continue;
            // As measured on the original's own two; exactly so with an inner distance of 0.
            const float fall = 16 / (l.outer * l.outer + 3 * l.inner * l.outer);
            much = dot(normal, unit(to)) / (1 + fall * squared);
        }
        for (size_t k = 0; k < 3; ++k)
            light[k] += std::max(0.0f, much) * l.colour[k];
    }
    return {std::min(1.0f, colour[0] * light[0]), std::min(1.0f, colour[1] * light[1]),
            std::min(1.0f, colour[2] * light[2]), colour[3]};
}

void Scene::addModel(const Instance &instance, const Placed &camera, std::vector<Shown> &out) const {
    const Model &model = *_models[instance.model - 1];
    std::vector<Animation::Turn> turns;
    if (instance.animation && instance.animation <= _animations.size())
        turns = turnsAt(*_animations[instance.animation - 1], instance.frame);
    const std::vector<JointPose> pose = poseOf(model, turns);
    for (const size_t i : drawnParts(model)) {
        const Model::Part &part = model.parts[i];
        const Model::VertexList &list = model.vertexLists[part.vertices];
        const Model::Material &material = model.materials[part.material];
        const auto by = instance.materials.find(part.material);
        const Material *instead = by != instance.materials.end() ? numbered(_materials, by->second) : nullptr;

        Shown shown;
        SceneColour colour{1, 1, 1, 1};
        bool bothSides = false;
        if (instead) {
            shown.batch.texture = instead->texture;
            shown.batch.blended = instead->blended;
            colour = instead->colour;
        } else if (material.present) {
            shown.batch.texture = material.layers[0].texture;
            shown.batch.blended = material.modes[1] == Model::kBlended;
            shown.batch.keyed = material.modes[1] == Model::kKeyed;
            bothSides = material.flags[3];
            for (size_t k = 0; k < 3; ++k)
                colour[k] = float(material.colours[0][k]) / kFullColour;
            colour[3] = float(material.colours[0][3]) / 255;
        }
        colour[3] *= instance.fade;
        shown.batch.blended = shown.batch.blended || instance.fade < 1;

        const std::vector<PlacedVertex> placed = placeVertices(model, part, pose);
        std::vector<SceneVertex> vertices(placed.size());
        for (size_t v = 0; v < placed.size(); ++v) {
            const Model::Vec3 at = instance.placed.at(placed[v].place);
            vertices[v].place = camera.seen(at);
            vertices[v].uv = list.vertices[v].uv;
            vertices[v].colour = colour;
            if (list.hasNormals)
                vertices[v].colour = lit(instance.stage, colour, at, unit(instance.placed.turned(placed[v].normal)));
        }
        const std::vector<uint16_t> &indices = model.primitiveLists[part.primitives].triangles;
        for (size_t t = 0; t + 2 < indices.size(); t += 3) {
            const std::array<const SceneVertex *, 3> corner = {&vertices[indices[t]], &vertices[indices[t + 1]],
                                                               &vertices[indices[t + 2]]};
            if (!bothSides && turnedTo(corner[0]->place, corner[1]->place, corner[2]->place) > 0)
                continue;
            for (const SceneVertex *v : corner) {
                shown.batch.vertices.push_back(*v);
                shown.distance += v->place[2];
            }
        }
        if (shown.batch.vertices.empty())
            continue;
        shown.distance /= float(shown.batch.vertices.size());
        out.push_back(std::move(shown));
    }
}

void Scene::addGroup(const Instance &instance, const Group &group, float depth, const Placed &camera,
                     std::vector<Shown> &out) const {
    SceneColour colour = group.colour;
    colour[3] *= instance.fade;
    const auto corner = [&](float x, float y, float u, float v) {
        return SceneVertex{camera.seen(instance.placed.at({x, y, depth})), {u, v}, colour};
    };
    const auto quad = [](SceneBatch &batch, const std::array<SceneVertex, 4> &c) {
        for (const size_t i : {0, 1, 2, 2, 1, 3})
            batch.vertices.push_back(c[i]);
    };
    Shown shown;
    shown.distance = -depth;
    shown.batch.blended = true;
    if (group.kind == Group::Kind::kText) {
        const Font *f = font(group.font);
        if (!f)
            return;
        std::map<int32_t, Shown> pictures;
        for (const TextQuad &q : group.text) {
            Shown &of = pictures.try_emplace(q.picture, shown).first->second;
            const auto [left, top, right, bottom] = q.on;
            const auto [u0, v0, u1, v1] = q.from;
            quad(of.batch, {corner(left, top, u0 / kFontPicture, v0 / kFontPicture),
                            corner(right, top, u1 / kFontPicture, v0 / kFontPicture),
                            corner(left, bottom, u0 / kFontPicture, v1 / kFontPicture),
                            corner(right, bottom, u1 / kFontPicture, v1 / kFontPicture)});
        }
        for (auto &[number, of] : pictures) {
            of.batch.texture = "_" + std::to_string(number) + "_" + f->name + ".bmp";
            of.batch.brightAsAlpha = true;
            out.push_back(std::move(of));
        }
        return;
    }
    shown.batch.texture = group.texture;
    if (const Material *m = numbered(_materials, group.material)) {
        shown.batch.texture = m->texture;
        for (size_t k = 0; k < 4; ++k)
            colour[k] *= m->colour[k];
    }
    if (group.kind == Group::Kind::kLine && group.corners.size() == 2) {
        const auto [ax, ay] = group.corners[0];
        const auto [bx, by] = group.corners[1];
        const Model::Vec3 along = unit({bx - ax, by - ay, 0});
        const float across = -along[1] * kLineWidth / 2;
        const float down = along[0] * kLineWidth / 2;
        quad(shown.batch, {corner(ax - across, ay - down, 0, 0), corner(bx - across, by - down, 1, 0),
                           corner(ax + across, ay + down, 0, 1), corner(bx + across, by + down, 1, 1)});
    } else if (group.corners.size() == 4) {
        quad(shown.batch, {corner(group.corners[0][0], group.corners[0][1], 0, 0),
                           corner(group.corners[1][0], group.corners[1][1], 1, 0),
                           corner(group.corners[2][0], group.corners[2][1], 0, 1),
                           corner(group.corners[3][0], group.corners[3][1], 1, 1)});
    }
    if (!shown.batch.vertices.empty())
        out.push_back(std::move(shown));
}

void Scene::addFlat(const Instance &instance, const Placed &camera, std::vector<Shown> &out) const {
    const Flat &flat = _flats[instance.flat - 1];
    for (const Group &g : flat.groups)
        if (g.shown)
            addGroup(instance, g, flat.depth, camera, out);
}

void Scene::keepOnly(const std::set<uint32_t> &instances, const std::set<uint32_t> &lights, std::set<uint32_t> flats) {
    for (uint32_t i = 1; i <= _instances.size(); ++i) {
        if (!instances.contains(i))
            _instances[i - 1] = {};
        else
            flats.insert(_instances[i - 1].flat);
    }
    for (uint32_t i = 1; i <= _lights.size(); ++i)
        if (!lights.contains(i))
            _lights[i - 1] = {};
    for (uint32_t i = 1; i <= _flats.size(); ++i)
        if (!flats.contains(i))
            _flats[i - 1] = {};
}

std::vector<SceneView> Scene::views() const {
    std::vector<std::pair<int32_t, const Stage *>> stages;
    for (const auto &[number, stage] : _stages)
        if (stage.active)
            stages.emplace_back(number, &stage);
    std::stable_sort(stages.begin(), stages.end(),
                     [](const auto &a, const auto &b) { return a.second->order < b.second->order; });
    std::vector<SceneView> out;
    for (const auto &[number, stage] : stages) {
        const auto from = _stages.find(stage->extends);
        const Stage &seen = from != _stages.end() ? from->second : *stage;
        SceneView view{seen.flat, seen.width, stage->nearZ, stage->farZ, {}};
        std::vector<Shown> shown;
        for (const Instance &i : _instances) {
            if (!i.shown || i.stage != number)
                continue;
            if (i.flat && i.flat <= _flats.size())
                addFlat(i, seen.camera, shown);
            else if (i.model && i.model <= _models.size())
                addModel(i, seen.camera, shown);
        }
        // What's solid first, then what's seen through from the furthest.
        std::stable_sort(shown.begin(), shown.end(), [](const Shown &a, const Shown &b) {
            if (a.batch.blended != b.batch.blended)
                return b.batch.blended;
            return a.batch.blended && a.distance > b.distance;
        });
        for (Shown &s : shown)
            view.batches.push_back(std::move(s.batch));
        out.push_back(std::move(view));
    }
    return out;
}

} // namespace reluva::gamepp
