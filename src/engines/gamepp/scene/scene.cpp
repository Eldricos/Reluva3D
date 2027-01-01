// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/scene/scene.h"

#include "engines/gamepp/game_files.h"
#include "engines/gamepp/pages/picture.h"
#include "engines/gamepp/script/angles.h"

#include "common/log.h"
#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr float kFullColour = 127; // the files' and the scripts' colours go from 0 to it, their alpha to 255
constexpr float kFontPicture = 256;
constexpr float kLinesAcross = 640;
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

float turnedTo(const Model::Vec3 &a, const Model::Vec3 &b, const Model::Vec3 &c, bool flat) {
    // Below 0 for a triangle seen the way round the original leaves out.
    const Model::Vec3 u = less(b, a);
    const Model::Vec3 v = less(c, a);
    return dot(flat ? Model::Vec3{0, 0, 1} : a,
               {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]});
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

// Part of the way from how the joints are in one frame to another.
std::vector<Animation::Turn> between(std::vector<Animation::Turn> out, const std::vector<Animation::Turn> &to,
                                     float part) {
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

// As an animation has them at a frame, which can be part of the way to the next.
std::vector<Animation::Turn> turnsAt(const Animation &animation, float frame) {
    if (animation.frames.empty())
        return {};
    const float last = float(animation.frames.size() - 1);
    const float at = std::clamp(frame, 0.0f, last);
    const auto from = size_t(at);
    const float part = at - float(from);
    return part > 0 ? between(animation.frames[from], animation.frames[from + 1], part) : animation.frames[from];
}

} // namespace

// 0x74fca0
void addSprite(std::vector<SceneVertex> &vertices, const SceneVertex &middle, const Placed &camera,
               const SceneSprite &sprite) {
    const float nearer = (std::abs(sprite.width) + std::abs(sprite.height)) / 3;
    const Model::Vec3 from = less(middle.place, camera.place);
    const float away = std::sqrt(dot(from, from));
    const float by = away > 0 ? 1 - nearer / away : 1;
    const float s = sineOf(sprite.angle);
    const float c = cosineOf(sprite.angle);
    for (const size_t i : {0, 1, 2, 2, 1, 3}) {
        const float x = (i % 2 ? by : -by) * sprite.width;
        const float y = (i / 2 ? -by : by) * sprite.height;
        const Model::Vec3 beside = camera.turned({x * c - y * s, x * s + y * c, -nearer});
        SceneVertex &v = vertices.emplace_back(middle);
        for (size_t k = 0; k < 3; ++k)
            v.place[k] += beside[k];
        v.uv = {sprite.part[i % 2 ? 2 : 0], sprite.part[i / 2 ? 3 : 1]};
    }
}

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
    bool backwards = false; ///< It's the triangles seen from their backs that show.

    /** Those of the triangles that are seen from their front. */
    void add(const std::vector<SceneVertex> &vertices, const std::vector<uint16_t> &triangles, bool bothSides,
             bool flat) {
        for (size_t t = 0; t + 2 < triangles.size(); t += 3) {
            if (std::max({triangles[t], triangles[t + 1], triangles[t + 2]}) >= vertices.size())
                continue;
            const std::array<const SceneVertex *, 3> corner = {&vertices[triangles[t]], &vertices[triangles[t + 1]],
                                                               &vertices[triangles[t + 2]]};
            if (!bothSides && (turnedTo(corner[0]->place, corner[1]->place, corner[2]->place, flat) > 0) != backwards)
                continue;
            for (const SceneVertex *v : corner)
                batch.vertices.push_back(*v);
        }
    }

    /** A thin strip, as wide as a pixel of the original's 640 across. */
    void addLine(const SceneVertex &a, const SceneVertex &b, const Stage &seen) {
        const auto away = [&seen](const SceneVertex &v) { return seen.flat ? 1 : v.place[2]; };
        const float dx = b.place[0] / away(b) - a.place[0] / away(a);
        const float dy = b.place[1] / away(b) - a.place[1] / away(a);
        const float length = std::sqrt(dx * dx + dy * dy);
        if (away(a) <= 0 || away(b) <= 0 || length <= 0)
            return;
        const float half = seen.width / kLinesAcross / 2;
        const auto beside = [&](const SceneVertex &v, float side) {
            SceneVertex out = v;
            out.place[0] -= dy / length * side * half * away(v);
            out.place[1] += dx / length * side * half * away(v);
            return out;
        };
        addSquare({beside(a, -1), beside(b, -1), beside(a, 1), beside(b, 1)});
    }

    /**
     * Brings a corner nearer, for what's about it not to sink into what it
     * lies on.
     * @return By how much to make that smaller, to look the same as before.
     */
    static float bringNearer(SceneVertex &corner, float by) {
        const float away = std::sqrt(dot(corner.place, corner.place));
        corner.place[2] -= by;
        return away > 0 ? 1 - by / away : 1;
    }

    /** As the program has it (0x7509a0). */
    void addRibbon(const std::array<SceneVertex, 2> &ends, const std::array<ShapeLines::End, 2> &of) {
        constexpr float kNearer = 0.66f;
        const Model::Vec3 along = less(ends[1].place, ends[0].place);
        float du = ends[1].uv[0] - ends[0].uv[0];
        float dv = ends[1].uv[1] - ends[0].uv[1];
        if (const float length = std::sqrt(du * du + dv * dv); length > 0) {
            du /= length;
            dv /= length;
        } else {
            dv = 1;
        }
        std::array<SceneVertex, 4> square;
        for (size_t i = 0; i < 2; ++i) {
            SceneVertex middle = ends[i];
            const Model::Vec3 &p = ends[i].place;
            const Model::Vec3 across = unit({p[1] * along[2] - p[2] * along[1], p[2] * along[0] - p[0] * along[2],
                                             p[0] * along[1] - p[1] * along[0]});
            const float width = of[i].width * bringNearer(middle, std::abs(of[i].width) * kNearer);
            for (size_t side = 0; side < 2; ++side) {
                const float to = side ? -1.0f : 1.0f;
                SceneVertex &corner = square[2 * i + side];
                corner = middle;
                for (size_t k = 0; k < 3; ++k)
                    corner.place[k] += to * width * across[k];
                corner.uv[0] += to * of[i].across * dv;
                corner.uv[1] -= to * of[i].across * du;
            }
        }
        addSquare(square);
    }

    void addSquare(const std::array<SceneVertex, 4> &c) {
        for (const size_t i : {0, 1, 2, 2, 1, 3})
            batch.vertices.push_back(c[i]);
    }

    /** If there's any of it. */
    void addTo(std::vector<Shown> &out) {
        // By its picture's name, whatever its material says (0x724f70).
        if (isAdded(batch.texture))
            batch.adds = batch.blended = true;
        batch.keyed = batch.keyed || isKeyed(batch.texture);
        if (batch.vertices.empty())
            return;
        for (const SceneVertex &v : batch.vertices)
            distance += v.place[2];
        distance /= float(batch.vertices.size());
        out.push_back(std::move(*this));
    }
};

namespace {

/** What triangles fill of the screen, from its middle and by its width. */
struct ScreenBounds {
    std::array<float, 2> low{1, 1};
    std::array<float, 2> high{-1, -1};

    bool isEmpty() const { return low[0] >= high[0] || low[1] >= high[1]; }

    /** A triangle as the camera sees it, but for what's off the screen or nearer than it shows. */
    void add(std::vector<Model::Vec3> corners, const Scene::Stage &seen) {
        constexpr float kAcross = 0.5f;
        constexpr float kUp = kAcross / Scene::kAspect;
        const auto across = [&](const Model::Vec3 &p) { return seen.width * (seen.flat ? 1 : p[2]); };
        const auto cut = [&corners](auto inside) {
            std::vector<Model::Vec3> kept;
            for (size_t i = 0; i < corners.size(); ++i) {
                const Model::Vec3 &a = corners[i];
                const Model::Vec3 &b = corners[(i + 1) % corners.size()];
                const float fromA = inside(a);
                const float fromB = inside(b);
                if (fromA >= 0)
                    kept.push_back(a);
                if ((fromA >= 0) == (fromB >= 0))
                    continue;
                const float much = fromA / (fromA - fromB);
                kept.push_back({a[0] + (b[0] - a[0]) * much, a[1] + (b[1] - a[1]) * much, a[2] + (b[2] - a[2]) * much});
            }
            corners = std::move(kept);
        };
        cut([&](const Model::Vec3 &p) { return p[2] - seen.nearZ; });
        for (const float side : {-1.0f, 1.0f}) {
            cut([&](const Model::Vec3 &p) { return kAcross * across(p) - side * p[0]; });
            cut([&](const Model::Vec3 &p) { return kUp * across(p) - side * p[1]; });
        }
        for (const Model::Vec3 &p : corners)
            for (size_t k = 0; k < 2; ++k) {
                low[k] = std::min(low[k], p[k] / across(p));
                high[k] = std::max(high[k], p[k] / across(p));
            }
    }
};

/** All of the picture, behind everything else. */
SceneBatch backgroundOf(const SceneView &view, const SceneColour &colour) {
    constexpr float kNearlyFurthest = 0.999f;
    const float ahead = view.farZ * kNearlyFurthest;
    const float across = view.width / 2 * (view.flat ? 1 : ahead);
    const float up = across / Scene::kAspect;
    SceneBatch out;
    out.blended = true; // so that it hides nothing, whatever its depth
    for (const auto &[x, y] : {std::pair(-1, 1), {1, 1}, {-1, -1}, {-1, -1}, {1, 1}, {1, -1}})
        out.vertices.push_back({{float(x) * across, float(y) * up, ahead}, {}, colour});
    return out;
}

} // namespace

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
uint32_t Scene::addObject(Object object) {
    return added(_objects, std::move(object));
}
uint32_t Scene::addMotion(Motion motion) {
    return added(_motions, motion);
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
Scene::Object *Scene::object(uint32_t number) {
    return numbered(_objects, number);
}
Scene::Motion *Scene::motion(uint32_t number) {
    return numbered(_motions, number);
}
const Model *Scene::model(uint32_t number) const {
    const auto *m = numbered(_models, number);
    return m ? m->get() : nullptr;
}
const Animation *Scene::animation(uint32_t number) const {
    const auto *a = numbered(_animations, number);
    return a ? a->get() : nullptr;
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

float Scene::Shade::at(const Model::Vec3 &place) const {
    const auto cell = [](float by, int32_t count) { return size_t(std::clamp(by, 0.0f, float(count - 1))); };
    const size_t column = cell((place[0] - least[0]) * cells[0], columns);
    const size_t row = cell((place[2] - least[1]) * cells[1], rows);
    return light[row * size_t(columns) + column];
}

SceneColour Scene::lit(const Instance &instance, const SceneColour &colour, const Material *material,
                       const Model::Vec3 &place, const std::optional<Model::Vec3> &normal) const {
    SceneColour out{0, 0, 0, colour[3]};
    if (material)
        std::copy_n(material->emissive.begin(), 3, out.begin());
    for (const Light &l : _lights) {
        if (!l.on || std::find(l.stages.begin(), l.stages.end(), instance.stage) == l.stages.end())
            continue;
        const SceneColour *by = &colour;
        float much = instance.light;
        if (l.kind == LightKind::kAmbient) {
            if (material && material->ambient)
                by = &*material->ambient;
        } else if (!normal) {
            continue;
        } else if (l.kind == LightKind::kDirectional) {
            much *= -dot(*normal, unit(l.place));
        } else {
            const Model::Vec3 to = less(l.place, place);
            const float squared = dot(to, to);
            if (squared > l.outer * l.outer || l.outer <= 0)
                continue;
            // By what the original gives Direct3D; none at all where the two distances are the same.
            const float both = l.outer + l.inner;
            const float fall = std::max(0.0f, 16 * (l.outer - l.inner) / (l.outer * both * both));
            much *= dot(*normal, unit(to)) / (1 + fall * squared);
        }
        for (size_t k = 0; k < 3; ++k)
            out[k] += std::max(0.0f, much) * l.colour[k] * (*by)[k];
    }
    for (size_t k = 0; k < 3; ++k)
        out[k] = std::min(1.0f, out[k]);
    return out;
}

const Model *Scene::modelOf(const Instance &instance) const {
    const Object *object = numbered(_objects, instance.object);
    return model(object ? object->model : instance.model);
}

std::vector<JointPose> Scene::poseOfInstance(const Instance &instance, const Model &model) const {
    std::vector<Animation::Turn> turns;
    const auto of = [&](const Motion::Source &source) {
        const Animation *a = animation(source.animation);
        return a ? turnsAt(*a, instance.frame * source.faster + source.later) : std::vector<Animation::Turn>();
    };
    if (const Motion *motion = numbered(_motions, instance.motion)) {
        turns = of(motion->of[size_t(motion->kind == Motion::Kind::kSecond)]);
        if (motion->kind == Motion::Kind::kBlend) {
            const std::vector<Animation::Turn> to = of(motion->of[1]);
            turns = turns.empty() ? to : between(std::move(turns), to, motion->much);
        }
    } else {
        turns = of({.animation = instance.animation});
    }
    std::map<uint32_t, JointPose> first;
    for (const auto &[joint, turn] : instance.turns) {
        JointPose &pose = first[joint];
        // The rows of one are the columns of the other.
        for (size_t r = 0; r < 3; ++r)
            for (size_t c = 0; c < 3; ++c)
                pose.axes[r * 3 + c] = turn.rows[c][r];
        pose.place = turn.place;
    }
    return poseOf(model, turns, first);
}

Placed Scene::mountOf(const Instance &instance, uint32_t mount) const {
    const Model *m = modelOf(instance);
    if (!m)
        return instance.placed;
    const auto it =
        std::find_if(m->mounts.begin(), m->mounts.end(), [&](const Model::Mount &one) { return one.number == mount; });
    if (it == m->mounts.end())
        return instance.placed;
    const JointPose joint = poseOfInstance(instance, *m)[it->joint];
    const auto onJoint = [&joint](const Model::Vec3 &v) {
        Model::Vec3 out{};
        for (size_t r = 0; r < 3; ++r)
            for (size_t c = 0; c < 3; ++c)
                out[r] += joint.axes[r * 3 + c] * v[c];
        return out;
    };
    Placed out;
    for (size_t r = 0; r < 3; ++r)
        out.rows[r] = instance.placed.turned(onJoint({it->axes[r * 3], it->axes[r * 3 + 1], it->axes[r * 3 + 2]}));
    Model::Vec3 place = onJoint(it->place);
    for (size_t k = 0; k < 3; ++k)
        place[k] += joint.place[k];
    out.place = instance.placed.at(place);
    return out;
}

std::array<float, 2> Scene::slidBy(const Material &material) const {
    // By the part of a picture that's left over (0x6d8511).
    return {std::fmod(_textureFrame * material.slide[0], 1.0f), std::fmod(_textureFrame * material.slide[1], 1.0f)};
}

static SceneColour colourOf(const std::array<uint8_t, 4> &colour) {
    return {float(colour[0]) / kFullColour, float(colour[1]) / kFullColour, float(colour[2]) / kFullColour,
            float(colour[3]) / 255};
}

void Scene::addModel(const Instance &instance, const Stage &seen, std::vector<Shown> &out) const {
    const Model *near = modelOf(instance);
    if (!near)
        return;
    const Object *object = numbered(_objects, instance.object);
    const Model *shows = near;
    const Model::Vec3 away = less(instance.placed.place, seen.camera.place);
    for (const Instance::Further &f : instance.further)
        if (const Model *m = this->model(f.model);
            m && dot(away, away) >= f.squared * _detail * _detail && m->joints.size() == near->joints.size())
            shows = m;
    const Model &model = *shows;
    const std::vector<JointPose> pose = poseOfInstance(instance, model);
    for (const size_t i : drawnParts(model)) {
        const Model::Part &part = model.parts[i];
        const Model::VertexList &list = model.vertexLists[part.vertices];
        const Model::Material &material = model.materials[part.material];
        const auto by = instance.materials.find(part.material);
        const Material *instead = by != instance.materials.end() ? numbered(_materials, by->second) : nullptr;
        if (!instead && object && part.material < object->materials.size())
            instead = numbered(_materials, object->materials[part.material]);

        Shown shown;
        SceneColour colour{1, 1, 1, 1};
        bool bothSides = false;
        Material own; // What the light is by.
        if (instead) {
            own = *instead;
            shown.batch.texture = instead->texture;
            shown.batch.blended = instead->blended;
            shown.batch.adds = instead->adds;
            bothSides = instead->bothSides;
            colour = instead->colour;
        } else if (material.present) {
            shown.batch.texture = material.layers[0].texture;
            shown.batch.blended = material.modes[1] == Model::kBlended;
            shown.batch.keyed = material.modes[1] == Model::kKeyed;
            bothSides = material.flags[3];
            colour = colourOf(material.colours[0]);
            own.ambient = colourOf(material.colours[1]);
            own.emissive = colourOf(material.colours[3]);
        }
        colour[3] *= instance.fade;
        shown.batch.blended = shown.batch.blended || instance.fade < 1;

        const std::array<float, 2> slid = instead ? slidBy(*instead) : std::array<float, 2>{};
        const std::vector<PlacedVertex> placed = placeVertices(model, part, pose);
        std::vector<SceneVertex> vertices(placed.size());
        for (size_t v = 0; v < placed.size(); ++v) {
            const Model::Vec3 at = instance.placed.at(placed[v].place);
            vertices[v].place = seen.camera.seen(at);
            vertices[v].uv = {list.vertices[v].uv[0] + slid[0], list.vertices[v].uv[1] + slid[1]};
            SceneColour lightBy = colour;
            if (instance.shaded && _shade.columns > 0)
                std::fill_n(lightBy.begin(), 3, _shade.at(at));
            vertices[v].colour = lightBy;
            if (list.hasNormals)
                vertices[v].colour = lit(instance, lightBy, &own, at, unit(instance.placed.turned(placed[v].normal)));
        }
        shown.backwards = instance.backwards;
        shown.add(vertices, model.primitiveLists[part.primitives].triangles, bothSides, seen.flat);
        shown.addTo(out);
    }
}

void Scene::addObject(const Instance &instance, const Object &object, const Stage &seen,
                      std::vector<Shown> &out) const {
    for (const Object::Part &part : object.parts) {
        if (part.corners >= object.corners.size() || part.lines >= object.lines.size())
            continue;
        const ShapeCorners &corners = object.corners[part.corners];
        const ShapeLines &lines = object.lines[part.lines];
        const auto by = instance.materials.find(part.material);
        uint32_t number = part.material < object.materials.size() ? object.materials[part.material] : 0;
        if (by != instance.materials.end())
            number = by->second;
        const Material *material = numbered(_materials, number);
        Shown shown;
        shown.batch.blended = instance.fade < 1 || (material && material->blended);
        if (material) {
            shown.batch.texture = material->texture;
            shown.batch.adds = material->adds;
        }
        const std::array<float, 2> slid = material ? slidBy(*material) : std::array<float, 2>{};
        std::vector<SceneVertex> vertices(corners.places.size());
        for (size_t v = 0; v < vertices.size(); ++v) {
            SceneVertex &vertex = vertices[v];
            const Model::Vec3 at = instance.placed.at(corners.places[v]);
            vertex.place = seen.camera.seen(at);
            if (!corners.uvs.empty())
                vertex.uv = corners.uvs[std::min(v, corners.uvs.size() - 1)];
            for (size_t k = 0; k < 2; ++k)
                vertex.uv[k] += slid[k];
            if (!corners.colours.empty())
                vertex.colour = corners.colours[std::min(v, corners.colours.size() - 1)];
            if (material) {
                for (size_t k = 0; k < 4; ++k)
                    vertex.colour[k] *= material->colour[k];
                if (material->isLit)
                    vertex.colour = lit(instance, vertex.colour, material, at, std::nullopt);
            }
            vertex.colour[3] *= instance.fade;
        }
        shown.backwards = instance.backwards;
        shown.add(vertices, lines.triangles, material && material->bothSides, seen.flat);
        for (size_t i = 0; i + 1 < lines.lines.size(); i += 2)
            if (lines.lines[i] < vertices.size() && lines.lines[i + 1] < vertices.size())
                shown.addLine(vertices[lines.lines[i]], vertices[lines.lines[i + 1]], seen);
        for (const ShapeLines::Sprite &s : lines.sprites)
            if (s.corner < vertices.size())
                addSprite(shown.batch.vertices, vertices[s.corner], {},
                          {.width = s.width, .height = s.height, .angle = s.angle});
        for (size_t i = 0; i + 1 < lines.ribbons.size(); i += 2)
            if (const auto &a = lines.ribbons[i], &b = lines.ribbons[i + 1];
                std::max(a.corner, b.corner) < vertices.size())
                shown.addRibbon({vertices[a.corner], vertices[b.corner]}, {a, b});
        shown.addTo(out);
    }
}

bool isKeyed(const std::string &picture) {
    return text::toLower(picture).starts_with("ck_");
}
bool isAdded(const std::string &picture) {
    return text::toLower(picture).starts_with("ad_");
}
bool isBrightAsAlpha(const std::string &picture) {
    return text::toLower(picture).starts_with("a2_");
}
bool isDarkAsAlpha(const std::string &picture) {
    return text::toLower(picture).starts_with("sb_");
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
    shown.batch.adds = isAdded(group.texture);
    const Flat &flat = _flats[instance.flat - 1];
    const auto sharing = size_t(group.sharing);
    const uint32_t material = sharing < flat.groups.size() ? flat.groups[sharing].material : group.material;
    if (const Material *m = numbered(_materials, material)) {
        shown.batch.texture = m->texture;
        shown.batch.adds = m->adds;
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
        const auto [left, top, right, bottom] = group.part;
        quad(shown.batch, {corner(group.corners[0][0], group.corners[0][1], left, top),
                           corner(group.corners[1][0], group.corners[1][1], right, top),
                           corner(group.corners[2][0], group.corners[2][1], left, bottom),
                           corner(group.corners[3][0], group.corners[3][1], right, bottom)});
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

void Scene::keepOnly(Kept kept) {
    const auto clear = [](auto &list, const std::set<uint32_t> &keep) {
        for (uint32_t i = 1; i <= list.size(); ++i)
            if (!keep.contains(i))
                list[i - 1] = {};
    };
    clear(_instances, kept.instances);
    clear(_lights, kept.lights);
    for (const Instance &i : _instances) {
        kept.flats.insert(i.flat);
        kept.objects.insert(i.object);
    }
    clear(_flats, kept.flats);
    clear(_objects, kept.objects);
}

void Scene::keep(Snapshot &s) {
    auto count = uint32_t(_instances.size());
    s(_stages, _detail, _textureFrame, _lights, _materials, _flats, count, _objects, _motions);
    if (s.isLoading())
        _instances.clear();
    // Most are ones that were cleared, as their numbers aren't given again.
    for (uint32_t i = 0; i < count && !s.failed(); ++i) {
        if (s.isLoading())
            _instances.emplace_back();
        bool is = _instances[i] != Instance();
        s(is);
        if (is)
            s(_instances[i]);
    }
    // The files are read again, in the order that gives them the same numbers.
    std::map<std::string, uint32_t> read = _read;
    s(read);
    if (!s.isLoading())
        return;
    std::vector<std::pair<uint32_t, std::string>> files;
    for (const auto &[path, number] : read)
        files.emplace_back(number, path);
    std::stable_sort(files.begin(), files.end());
    for (const auto &[number, path] : files) {
        const std::string kind = text::toLower(path.substr(std::min(path.rfind('.'), path.size())));
        const uint32_t again = kind == ".rto" ? modelOf(path) : kind == ".fnt" ? fontOf(path) : animationOf(path);
        if (again != number)
            s.fail();
    }
}

const Scene::Stage &Scene::seenBy(const Stage &stage) const {
    const auto from = _stages.find(stage.extends);
    return from != _stages.end() ? from->second : stage;
}

Placed Scene::cameraOf(int32_t stage) const {
    const auto it = _stages.find(stage);
    return it != _stages.end() ? seenBy(it->second).camera : Placed();
}

Model::Vec3 Scene::convert(int32_t from, const Model::Vec3 &point, int32_t to) const {
    const auto a = _stages.find(from);
    const auto b = _stages.find(to);
    if (a == _stages.end() || b == _stages.end())
        return {};
    const Stage &source = seenBy(a->second);
    const Stage &target = seenBy(b->second);
    const Model::Vec3 seen = source.camera.seen(point);
    const float by = source.flat ? 1 : seen[2];
    const float across = seen[0] / by / source.width;
    const float up = seen[1] / by / source.width;
    const float along = source.flat ? (seen[2] - source.nearZ) / (source.farZ - source.nearZ) : seen[2] / source.farZ;
    const float ahead = target.flat ? target.nearZ + along * (target.farZ - target.nearZ) : along * target.farZ;
    const float wide = target.width * (target.flat ? 1 : ahead);
    return target.camera.at({across * wide, up * wide, ahead});
}

// Direct3D's fog by the corner, as the program sets it up: by how far they are, not only ahead.
static void addFog(std::vector<SceneVertex> &vertices, float from, float to) {
    for (SceneVertex &v : vertices)
        v.clear = std::clamp((to - std::sqrt(dot(v.place, v.place))) / (to - from), 0.0f, 1.0f);
}

// What's past the furthest depth isn't shown, and a renderer needn't see to it.
static void cutFurther(std::vector<SceneVertex> &vertices, float furthest) {
    const auto isPast = [&](const SceneVertex &v) { return v.place[2] > furthest; };
    if (std::none_of(vertices.begin(), vertices.end(), isPast))
        return;
    std::vector<SceneVertex> out;
    for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
        std::vector<SceneVertex> kept;
        for (size_t k = 0; k < 3; ++k) {
            const SceneVertex &from = vertices[i + k];
            const SceneVertex &to = vertices[i + (k + 1) % 3];
            if (!isPast(from))
                kept.push_back(from);
            if (isPast(from) == isPast(to))
                continue;
            const float much = (furthest - from.place[2]) / (to.place[2] - from.place[2]);
            SceneVertex cut = from;
            const auto mix = [&](auto &a, const auto &b) {
                for (size_t n = 0; n < a.size(); ++n)
                    a[n] += (b[n] - a[n]) * much;
            };
            mix(cut.place, to.place);
            mix(cut.uv, to.uv);
            mix(cut.colour, to.colour);
            cut.clear += (to.clear - from.clear) * much;
            kept.push_back(cut);
        }
        for (size_t k = 2; k < kept.size(); ++k)
            out.insert(out.end(), {kept[0], kept[k - 1], kept[k]});
    }
    vertices = std::move(out);
}

void Scene::addShown(const Instance &instance, const Stage &seen, std::vector<Shown> &out) const {
    if (instance.flat && instance.flat <= _flats.size())
        addFlat(instance, seen.camera, out);
    else if (const Object *object = numbered(_objects, instance.object); object && !object->model)
        addObject(instance, *object, seen, out);
    else
        addModel(instance, seen, out);
}

std::optional<std::array<float, 4>> Scene::boundsOf(const Instance &instance, int32_t to) const {
    const auto from = _stages.find(instance.stage);
    const auto target = _stages.find(to);
    if (from == _stages.end() || target == _stages.end() || !from->second.active || !instance.shown)
        return std::nullopt;
    const Stage &seen = seenBy(from->second);
    std::vector<Shown> shown;
    addShown(instance, seen, shown);
    ScreenBounds bounds;
    for (const Shown &s : shown)
        for (size_t i = 0; i + 2 < s.batch.vertices.size(); i += 3)
            bounds.add({s.batch.vertices[i].place, s.batch.vertices[i + 1].place, s.batch.vertices[i + 2].place}, seen);
    if (bounds.isEmpty())
        return std::nullopt;
    const Stage &wanted = seenBy(target->second);
    std::array<float, 4> out{};
    for (size_t i = 0; i < 2; ++i) {
        const float by = wanted.width * (wanted.flat ? 1 : wanted.nearZ);
        const Model::Vec3 corner = wanted.camera.at(
            {(i ? bounds.high : bounds.low)[0] * by, (i ? bounds.low : bounds.high)[1] * by, wanted.nearZ});
        out[2 * i] = corner[0];
        out[2 * i + 1] = corner[1];
    }
    return out;
}

void Scene::clearDrawn() {
    for (auto &[number, stage] : _stages)
        stage.drawn.clear();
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
        const Stage &seen = seenBy(*stage);
        SceneView view{.flat = seen.flat, .width = seen.width, .nearZ = stage->nearZ, .farZ = stage->farZ};
        view.fog = stage->fogColour;
        if (stage->background)
            view.batches.push_back(backgroundOf(view, *stage->background));
        std::vector<Shown> shown;
        for (const Instance &i : _instances) {
            if (!i.shown || i.stage != number)
                continue;
            addShown(i, seen, shown);
        }
        for (const SceneBatch &batch : stage->drawn) {
            Shown own;
            own.batch = batch;
            for (SceneVertex &v : own.batch.vertices) {
                // A flat stage's camera isn't turned quite exactly, which
                // mustn't change the order of what's at the same depth.
                const Model::Vec3 &middle = seen.camera.place;
                const float flatDepth = seen.camera.seen({middle[0], middle[1], v.place[2]})[2];
                v.place = seen.camera.seen(v.place);
                if (seen.flat)
                    v.place[2] = flatDepth;
            }
            own.addTo(shown);
        }
        // What's solid first, then what's seen through from the furthest.
        std::stable_sort(shown.begin(), shown.end(), [](const Shown &a, const Shown &b) {
            if (a.batch.blended != b.batch.blended)
                return b.batch.blended;
            return a.batch.blended && a.distance > b.distance;
        });
        for (Shown &s : shown) {
            if (!view.flat) {
                if (stage->fog > 0)
                    addFog(s.batch.vertices, view.farZ * (1 - stage->fog), view.farZ);
                cutFurther(s.batch.vertices, view.farZ);
            }
            if (!s.batch.vertices.empty())
                view.batches.push_back(std::move(s.batch));
        }
        for (SceneBatch &b : view.batches) {
            b.brightAsAlpha = b.brightAsAlpha || isBrightAsAlpha(b.texture);
            b.darkAsAlpha = b.darkAsAlpha || isDarkAsAlpha(b.texture);
        }
        out.push_back(std::move(view));
    }
    return out;
}

} // namespace reluva::gamepp
