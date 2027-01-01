// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/scene/sod_meshes.h"

#include "common/text.h"
#include "engines/storm3d/scene/model_tree.h"
#include "image/image.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace reluva::storm3d {

void SodMeshes::clear() {
    if (_renderer) {
        for (const gfx::MeshId m : _meshes)
            _renderer->destroyMesh(m);
        for (const auto &[name, id] : _textures)
            if (id)
                _renderer->destroyTexture(id);
    }
    _meshes.clear();
    _textures.clear();
    _models.clear();
    _quads.clear();
}

gfx::TextureId SodMeshes::texture(const std::string &name) {
    const std::string key = text::toLower(name);
    if (const auto it = _textures.find(key); it != _textures.end())
        return it->second;
    gfx::TextureId id = 0;
    // The full-colour texture first, as the Images page shows them.
    for (const char *folder : {"Textures/RGB/", "Textures/Index8/"}) {
        std::vector<uint8_t> data;
        image::Image img;
        if (_files.read(folder + name + ".tga", data) || image::decode(data, img))
            continue;
        if (_renderer->createTexture(img.w, img.h, img.rgba.data(), gfx::TextureParams{}, id))
            id = 0;
        break;
    }
    _textures[key] = id;
    return id;
}

namespace {
bool underSystem(const SodModel &model, size_t node);
} // namespace

SodMeshes::Built SodMeshes::build(const SodModel &model, int level) {
    Built built;
    if (!_renderer)
        return built;
    const std::vector<gfx::Mat4> world = ModelTree::worldMatrices(model);
    std::vector<gfx::Vec3> points;
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        const SodModel::Node &node = model.nodes[i];
        if (node.mesh < 0 || ModelTree::assimilationPart(model, i) ||
            (level >= 0 && !ModelTree::shownAtLevel(model, i, level)))
            continue;
        const SodModel::Mesh &mesh = model.meshes[size_t(node.mesh)];
        // Normals by vertex: the faces' around it added up, each counting
        // as much whatever its size, as the game's draws of a starbase fit
        // (the median vertex within 0.001). The faces wind so that
        // (c - a) x (b - a) points out: the other way, 4first's moon is dark
        // where the game's draws light it.
        std::vector<gfx::Vec3> normals(mesh.vertices.size(), gfx::Vec3{0, 0, 0});
        for (const SodModel::Group &g : mesh.groups)
            for (const SodModel::Face &f : g.faces) {
                const auto &a = mesh.vertices[f.vertex[0]];
                const auto &b = mesh.vertices[f.vertex[1]];
                const auto &c = mesh.vertices[f.vertex[2]];
                const gfx::Vec3 u{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const gfx::Vec3 v{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                const gfx::Vec3 n{v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0]};
                const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (len <= 0)
                    continue;
                for (const uint16_t k : f.vertex)
                    for (int d = 0; d < 3; ++d)
                        normals[k][size_t(d)] += n[size_t(d)] / len;
            }
        std::vector<gfx::Vertex> vertices;
        std::vector<uint32_t> indices;
        std::vector<Part> parts;
        for (const SodModel::Group &g : mesh.groups) {
            Part part;
            part.firstIndex = uint32_t(indices.size());
            for (const SodModel::Face &f : g.faces) {
                gfx::Vec3 middle{};
                for (const uint16_t k : f.vertex)
                    for (size_t d = 0; d < 3; ++d)
                        middle[d] += mesh.vertices[k][d] / 3;
                part.faceMiddles.push_back(middle);
                for (int k = 0; k < 3; ++k) {
                    gfx::Vertex v{};
                    const auto &p = mesh.vertices[f.vertex[size_t(k)]];
                    const auto &uv = mesh.uvs[f.uv[size_t(k)]];
                    gfx::Vec3 n = normals[f.vertex[size_t(k)]];
                    const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                    for (int d = 0; d < 3; ++d) {
                        v.pos[d] = p[size_t(d)];
                        v.normal[d] = len > 0 ? n[size_t(d)] / len : 0;
                    }
                    v.uv[0] = uv[0];
                    v.uv[1] = uv[1];
                    std::fill(std::begin(v.color), std::end(v.color), uint8_t(255));
                    indices.push_back(uint32_t(vertices.size()));
                    vertices.push_back(v);
                    const gfx::Vec3 at = gfx::transformPoint(world[i], {p[0], p[1], p[2]});
                    points.push_back(at);
                    for (int d = 0; d < 3; ++d) {
                        built.lo[size_t(d)] = std::min(built.lo[size_t(d)], at[size_t(d)]);
                        built.hi[size_t(d)] = std::max(built.hi[size_t(d)], at[size_t(d)]);
                    }
                }
            }
            part.indexCount = uint32_t(indices.size()) - part.firstIndex;
            for (const SodModel::LightingMaterial &m : model.materials)
                if (m.name == g.material) {
                    part.colour = {std::min(1.0f, m.diffuse[0]), std::min(1.0f, m.diffuse[1]),
                                   std::min(1.0f, m.diffuse[2]), 1};
                    part.ambient = {m.ambient[0], m.ambient[1], m.ambient[2]};
                    part.specular = {m.specular[0], m.specular[1], m.specular[2]};
                    part.power = m.power;
                    part.mode = m.mode;
                }
            part.team = text::equalsIgnoreCase(std::string_view(g.material).substr(0, 5), "team_");
            parts.push_back(part);
        }
        if (indices.empty())
            continue;
        gfx::MeshId id = 0;
        if (_renderer->createMesh(vertices, indices, id))
            continue;
        _meshes.push_back(id);
        const gfx::TextureId tex = texture(mesh.texture);
        for (Part &part : parts) {
            part.mesh = id;
            part.texture = tex;
            part.world = world[i];
            part.drawMode = mesh.drawMode;
            built.parts.push_back(part);
        }
    }
    addSprites(model, world, built);
    addEmitters(model, world, built);
    sphere(model, world, built);
    // The shield (0x467c90, 0x467ec0): through the box's corners, the half
    // box times the square root of 3, then grown or shrunk until the
    // farthest vertex is on it, then each axis longer by shieldPad over the
    // longest; shieldPad 0.5, which no definition sets (0x46684d).
    if (!built.empty()) {
        constexpr float kCorners = 1.7320508f;
        constexpr float kPad = 0.5f;
        gfx::Vec3 half{};
        gfx::Vec3 middle{};
        for (size_t d = 0; d < 3; ++d) {
            half[d] = std::max(1e-3f, (built.hi[d] - built.lo[d]) / 2 * kCorners);
            middle[d] = (built.lo[d] + built.hi[d]) / 2;
        }
        float farthest = 0;
        for (const gfx::Vec3 &p : points) {
            float sum = 0;
            for (size_t d = 0; d < 3; ++d)
                sum += (p[d] - middle[d]) * (p[d] - middle[d]) / (half[d] * half[d]);
            farthest = std::max(farthest, sum);
        }
        const float grow = farthest > 0 ? std::sqrt(farthest) : 1;
        const float longest = std::max({half[0], half[1], half[2]}) * grow;
        for (size_t d = 0; d < 3; ++d)
            built.shield[d] = half[d] * grow * (1 + kPad / longest);
    }
    return built;
}

void SodMeshes::sphere(const SodModel &model, const std::vector<gfx::Mat4> &world, Built &built) {
    // Each node adds its points: a mesh its vertices (0x5861f0), at every
    // detail level and with the parts it shows once assimilated; a sprite
    // node the corners it's drawn with (0x58ea50), a billboard's turned to
    // face along z, none if it has no sprite. Bbattle's sensor light, a
    // billboard 2 high, takes its sphere's middle from its vertices' -0.119
    // up to the program's 0.504. So it comes out as the program's memory
    // has it for 34 of A Line in the Sand's 40 models, the rest off by up
    // to 20 for a reason not traced.
    std::vector<gfx::Vec3> points;
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        const SodModel::Node &node = model.nodes[i];
        if (node.mesh >= 0) {
            for (const auto &p : model.meshes[size_t(node.mesh)].vertices)
                points.push_back(gfx::transformPoint(world[i], {p[0], p[1], p[2]}));
        } else if (node.type == SodModel::kSprite) {
            const SpriteTable::SpriteNode *sprite = sprites()->spriteNodeFor(node.name);
            if (!sprite)
                continue;
            const float w = float(sprite->width);
            const float h = float(sprite->height);
            const gfx::Vec3 at = gfx::transformPoint(world[i], {0, 0, 0});
            for (const float x : {-1.0f, 1.0f})
                for (const float y : {-1.0f, 1.0f})
                    points.push_back(sprite->billboard ? gfx::Vec3{at[0] + x * w, at[1] + y * h, at[2]}
                                                       : gfx::transformPoint(world[i], {x * w / 2, y * h / 2, 0}));
        }
    }
    if (points.empty())
        return;
    gfx::Vec3 lo = points.front();
    gfx::Vec3 hi = lo;
    for (const gfx::Vec3 &p : points)
        for (size_t d = 0; d < 3; ++d) {
            lo[d] = std::min(lo[d], p[d]);
            hi[d] = std::max(hi[d], p[d]);
        }
    for (size_t d = 0; d < 3; ++d)
        built.sphereMiddle[d] = (lo[d] + hi[d]) / 2;
    float most = 0;
    for (const gfx::Vec3 &p : points) {
        float sum = 0;
        for (size_t d = 0; d < 3; ++d)
            sum += (p[d] - built.sphereMiddle[d]) * (p[d] - built.sphereMiddle[d]);
        most = std::max(most, sum);
    }
    built.radius = std::sqrt(most);
}

const SpriteTable *SodMeshes::sprites() {
    if (!_spriteTable) {
        _spriteTable.emplace();
        const SpriteTable::Loader loader = [this](std::string_view name, std::string &text) {
            std::vector<uint8_t> data;
            if (Error err = _files.read("Sprites/" + std::string(name), data))
                return err;
            text.assign(data.begin(), data.end());
            return Error::success();
        };
        // A table that fails leaves what was read before it: those sprites
        // are drawn, the rest aren't.
        _spriteTable->load("sprites.spr", loader);
    }
    return &*_spriteTable;
}

// Each sprite node's sprite: a unit square of its rectangle of the texture
// (made once a sprite), placed at the node.
namespace {

// Whether a node hangs under one of a ship's systems: what's there shows
// when the system is damaged (emitter.spr's "Damage emitters", plasma and
// steam venting; damage.spr's "crew damage" fires).
bool underSystem(const SodModel &model, size_t node) {
    static const char *const kSystems[] = {"damage", "crew", "engines", "life", "sensors", "shield", "weapons"};
    std::string parent = model.nodes[node].parent;
    // Up the parents, at most as many as there are nodes, against loops.
    for (size_t steps = 0; !parent.empty() && steps <= model.nodes.size(); ++steps) {
        for (const char *system : kSystems)
            if (text::equalsIgnoreCase(parent, system))
                return true;
        auto up = std::find_if(model.nodes.begin(), model.nodes.end(),
                               [&parent](const SodModel::Node &n) { return n.name == parent; });
        if (up == model.nodes.end())
            break;
        parent = up->parent;
    }
    return false;
}

} // namespace

void SodMeshes::addSprites(const SodModel &model, const std::vector<gfx::Mat4> &world, Built &built) {
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (model.nodes[i].type == SodModel::kSprite && !ModelTree::assimilationPart(model, i)) {
            const size_t before = built.sprites.size();
            addSprite(sprites()->spriteNodeFor(model.nodes[i].name), world[i], built);
            for (size_t k = before; k < built.sprites.size(); ++k)
                built.sprites[k].damage = underSystem(model, i);
        }
}

// A sprite node's sprite: a unit square of its rectangle of the texture
// (made once a sprite), placed at `world`.
void SodMeshes::addSprite(const SpriteTable::SpriteNode *node, const gfx::Mat4 &world, Built &built) {
    const SpriteTable *table = sprites();
    const SpriteTable::Sprite *sprite = node ? table->sprite(node->sprite) : nullptr;
    if (!sprite || !_renderer)
        return;
    SpritePart part;
    part.texture = texture(sprite->texture);
    if (!part.texture)
        return;
    auto quad = _quads.find(sprite->name);
    if (quad == _quads.end()) {
        const float rw = float(sprite->referenceWidth > 0 ? sprite->referenceWidth : 1);
        const float rh = float(sprite->referenceHeight > 0 ? sprite->referenceHeight : 1);
        const float u0 = float(sprite->u) / rw;
        const float v0 = float(sprite->v) / rh;
        const float u1 = float(sprite->u + sprite->w) / rw;
        const float v1 = float(sprite->v + sprite->h) / rh;
        std::vector<gfx::Vertex> vertices(4);
        const float corners[4][4] = {
            {-0.5f, 0.5f, u0, v0}, {0.5f, 0.5f, u1, v0}, {0.5f, -0.5f, u1, v1}, {-0.5f, -0.5f, u0, v1}};
        for (size_t k = 0; k < 4; ++k) {
            vertices[k].pos[0] = corners[k][0];
            vertices[k].pos[1] = corners[k][1];
            vertices[k].normal[2] = 1;
            vertices[k].uv[0] = corners[k][2];
            vertices[k].uv[1] = corners[k][3];
            std::fill(std::begin(vertices[k].color), std::end(vertices[k].color), uint8_t(255));
        }
        gfx::MeshId id = 0;
        if (_renderer->createMesh(vertices, {0, 1, 2, 0, 2, 3}, id))
            return;
        _meshes.push_back(id);
        quad = _quads.emplace(sprite->name, id).first;
    }
    part.quad = quad->second;
    part.world = world;
    // A billboard's size is half its width and height: the planets' glows,
    // 495 for planets of 450, show as rims just outside them only so.
    // Another's is its whole: the loading screen's badge, (16, 16), is drawn
    // 16 across (inferred, from those two).
    const float scale = node->billboard ? 2.0f : 1.0f;
    part.width = float(node->width) * scale;
    part.height = float(node->height) * scale;
    for (size_t k = 0; k < 3; ++k)
        part.colour[k] = float(node->colour[k]);
    const SpriteTable::Animation *a = table->animation(node->animation);
    if (a && a->kind == "colour" && !a->keyframes.empty())
        part.colourAnimation = a;
    if (a && a->kind == "draw" && !a->keyframes.empty() && a->duration > 0)
        part.shown = a;
    for (const std::string &name : sprite->animations) {
        const SpriteTable::Animation *f = table->animation(name);
        if (f && f->kind == "offset" && f->autoLayout == "square" && f->count > 1 && f->duration > 0) {
            part.frames = f;
            part.frameWidth = float(sprite->w) / float(sprite->referenceWidth > 0 ? sprite->referenceWidth : 1);
            part.frameHeight = float(sprite->h) / float(sprite->referenceHeight > 0 ? sprite->referenceHeight : 1);
        }
    }
    part.billboard = node->billboard;
    part.additive = sprite->material != "alphathreshold";
    built.sprites.push_back(part);
    // The sprite counts towards the model's size.
    const gfx::Vec3 at = gfx::transformPoint(world, {0, 0, 0});
    const float r = std::max(part.width, part.height) / 2;
    for (size_t d = 0; d < 3; ++d) {
        built.lo[d] = std::min(built.lo[d], at[d] - r);
        built.hi[d] = std::max(built.hi[d], at[d] + r);
    }
}

const SodMeshes::Built *SodMeshes::spriteNode(const std::string &name) {
    const std::string key = "@" + text::toLower(name);
    if (const auto it = _models.find(key); it != _models.end())
        return it->second ? &*it->second : nullptr;
    std::optional<Built> &built = _models[key];
    // By its own name only: a sprite node is an object's when its
    // definition is named for it (the planets' "Nimbus").
    const SpriteTable *table = sprites();
    for (const SpriteTable::SpriteNode &n : table->spriteNodes())
        if (text::equalsIgnoreCase(n.name, name)) {
            Built b;
            addSprite(&n, gfx::identity(), b);
            if (!b.sprites.empty())
                built = std::move(b);
            break;
        }
    return built ? &*built : nullptr;
}

// Each emitter node's emitter, by name: its settings, and its particles'
// sprite as a sprite part placed at the node.
void SodMeshes::addEmitters(const SodModel &model, const std::vector<gfx::Mat4> &world, Built &built) {
    const SpriteTable *table = sprites();
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        if (model.nodes[i].type != SodModel::kEmitter || ModelTree::assimilationPart(model, i))
            continue;
        const SpriteTable::Emitter *emitter = nullptr;
        for (const SpriteTable::Emitter &e : table->emitters())
            if (text::equalsIgnoreCase(e.name, model.nodes[i].emitter))
                emitter = &e;
        if (!emitter)
            continue;
        auto setting = [emitter](const char *key, float fallback) {
            const auto it = emitter->settings.find(key);
            return it == emitter->settings.end() ? fallback : float(std::atof(it->second.c_str()));
        };
        const auto kind = emitter->settings.find("type");
        const auto sprite = emitter->settings.find("sprite");
        if (kind == emitter->settings.end() || sprite == emitter->settings.end() ||
            (kind->second != "spray" && kind->second != "cloud"))
            continue; // a beam, or one with no sprite: not drawn
        Built one;
        addSprite(table->spriteNodeFor(sprite->second), world[i], one);
        if (one.sprites.empty())
            continue;
        EmitterPart part;
        part.kind = kind->second == "cloud" ? EmitterPart::Kind::kCloud : EmitterPart::Kind::kSpray;
        part.particle = one.sprites[0];
        part.period = std::max(0.001f, setting("firing_period", 0.1f));
        part.lifespan = std::max(0.01f, setting("lifespan", 1));
        part.velocity = setting("velocity", 0);
        part.spread = setting("spread_angle", 0);
        part.expansion = setting("expansion_rate", 0);
        part.count = int(setting("particle_count", 0));
        part.radius = setting("cloud_radius", 0);
        part.seed = uint32_t(i * 2654435761u) ^ uint32_t(built.emitters.size() + 1);
        part.damage = underSystem(model, i);
        built.emitters.push_back(part);
    }
}

std::vector<SodMeshes::Particle> SodMeshes::particlesAt(const EmitterPart &e, double seconds) {
    // A number from 0 to 1 for each particle and draw, the same each time.
    auto unit = [](uint32_t a, uint32_t b, uint32_t c) {
        uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ c * 0xc2b2ae35u;
        h ^= h >> 16;
        h *= 0x7feb352du;
        h ^= h >> 15;
        h *= 0x846ca68bu;
        h ^= h >> 16;
        return float(h & 0xffffff) / float(0x1000000);
    };
    const gfx::Mat4 &w = e.particle.world;
    const gfx::Vec3 origin{w[12], w[13], w[14]};
    const gfx::Vec3 axis{w[8], w[9], w[10]}; // its front: the third row of its transform
    auto particle = [&](float age, const gfx::Vec3 &from, const gfx::Vec3 &dir) {
        Particle p;
        for (size_t d = 0; d < 3; ++d)
            p.at[d] = from[d] + dir[d] * e.velocity * age;
        p.size = std::max(0.0f, 1 + e.expansion * age);
        p.colour = e.particle.colourAnimation ? colourAt(*e.particle.colourAnimation, age) : e.particle.colour;
        return p;
    };
    // A direction within `degrees` of `axis`, or anywhere if it's 180.
    auto within = [&](float degrees, uint32_t k, uint32_t c) {
        const float cone = degrees * 3.14159265f / 180 * unit(e.seed, k, c);
        const float around = 6.2831853f * unit(e.seed, k, c + 1);
        // Two axes square to the emitter's.
        gfx::Vec3 a{axis[1], -axis[0], 0};
        if (std::fabs(axis[2]) > 0.9f)
            a = {0, axis[2], -axis[1]};
        const float la = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        for (float &v : a)
            v /= la;
        const gfx::Vec3 b{axis[1] * a[2] - axis[2] * a[1], axis[2] * a[0] - axis[0] * a[2],
                          axis[0] * a[1] - axis[1] * a[0]};
        gfx::Vec3 d{};
        for (size_t i = 0; i < 3; ++i)
            d[i] = axis[i] * std::cos(cone) + (a[i] * std::cos(around) + b[i] * std::sin(around)) * std::sin(cone);
        return d;
    };
    std::vector<Particle> out;
    if (e.kind == EmitterPart::Kind::kSpray) {
        // Fired at each multiple of the period: those of the last lifespan.
        const double last = std::floor(seconds / e.period);
        for (int k = 0; k < 400; ++k) {
            const double n = last - k;
            const float age = float(seconds - n * e.period);
            if (age >= e.lifespan)
                break;
            const uint32_t id = uint32_t(int64_t(n));
            out.push_back(particle(age, origin, within(e.spread, id, 0)));
        }
    } else {
        // Each renewed in its own time, somewhere new within the radius.
        for (int i = 0; i < e.count && i < 400; ++i) {
            const double t = seconds + double(unit(e.seed, uint32_t(i), 7)) * e.lifespan;
            const uint32_t round = uint32_t(int64_t(std::floor(t / e.lifespan)));
            const float age = float(t - std::floor(t / e.lifespan) * e.lifespan);
            const gfx::Vec3 dir = within(180, uint32_t(i), round * 4 + 11);
            const float r = e.radius * std::cbrt(unit(e.seed, uint32_t(i), round * 4 + 13));
            const gfx::Vec3 from{origin[0] + dir[0] * r, origin[1] + dir[1] * r, origin[2] + dir[2] * r};
            out.push_back(particle(age, from, within(180, uint32_t(i), round * 4 + 17)));
        }
    }
    return out;
}

int SodMeshes::frameAt(const SpriteTable::Animation &a, double seconds) {
    if (a.count <= 0 || a.duration <= 0)
        return 0;
    const double t = std::fmod(std::max(0.0, seconds), a.duration);
    return std::clamp(int(t / a.duration * a.count), 0, a.count - 1);
}

std::array<float, 3> SodMeshes::colourAt(const SpriteTable::Animation &a, double seconds) {
    const std::vector<std::vector<double>> &keys = a.keyframes;
    auto colour = [](const std::vector<double> &row) {
        std::array<float, 3> c{1, 1, 1};
        for (size_t k = 0; k < 3 && k + 1 < row.size(); ++k)
            c[k] = float(row[k + 1]);
        return c;
    };
    if (keys.empty())
        return {1, 1, 1};
    const double t = a.duration > 0 ? std::fmod(seconds, a.duration) : 0;
    if (keys[0].empty() || t <= keys[0][0])
        return colour(keys[0]);
    for (size_t i = 1; i < keys.size(); ++i) {
        if (keys[i].empty() || t > keys[i][0])
            continue;
        const std::array<float, 3> from = colour(keys[i - 1]);
        if (a.interpolation == "step")
            return from;
        const std::array<float, 3> to = colour(keys[i]);
        const double span = keys[i][0] - keys[i - 1][0];
        const float f = span > 0 ? float((t - keys[i - 1][0]) / span) : 1;
        return {from[0] + (to[0] - from[0]) * f, from[1] + (to[1] - from[1]) * f, from[2] + (to[2] - from[2]) * f};
    }
    return colour(keys.back());
}

const SodMeshes::Built *SodMeshes::model(const std::string &name) {
    const std::string key = text::toLower(name);
    if (const auto it = _models.find(key); it != _models.end())
        return it->second ? &*it->second : nullptr;
    std::optional<Built> &built = _models[key];
    std::vector<uint8_t> data;
    SodModel model;
    if (_files.read("SOD/" + name + ".sod", data) || model.parse(data))
        return nullptr;
    const std::vector<int> levels = ModelTree::detailLevels(model);
    // The higher a level's number, the more detailed it is.
    built = build(model, levels.empty() ? -1 : levels.back());
    return &*built;
}

void SodMeshes::drawPart(const Part &part, const gfx::Mat4 &place, bool behind,
                         const std::optional<gfx::Vec3> *team) const {
    const std::optional<gfx::Vec3> &colour = team && *team ? *team : _team;
    // A background is added up, onto the frame cleared black: the game draws
    // MbgKlin3's star sphere (one, zero) and its nebula's cube over it (one,
    // one), which comes to the same.
    const bool additive = behind || part.drawMode == "additive" || part.drawMode == "wormhole";
    gfx::DrawCall call;
    call.mesh = part.mesh;
    call.firstIndex = part.firstIndex;
    call.indexCount = part.indexCount;
    call.model = gfx::multiply(place, part.world);
    call.texture = part.texture;
    call.color = part.team && colour ? std::array<float, 4>{(*colour)[0], (*colour)[1], (*colour)[2], 1} : part.colour;
    // Both sides drawn: whether the game culls the back ones isn't known.
    call.state.cull = gfx::Cull::kNone;
    if (additive) {
        call.state.src = gfx::Blend::kOne;
        call.state.dst = gfx::Blend::kOne;
        call.state.depthWrite = false;
    } else if (part.mode != 0) { // mode 0 its colour as it is (0x599c00)
        // As the game lights a vertex (0x5835b0, 0x599e10): the material's
        // ambient and the scene's added, then its diffuse by each light;
        // in mode 2, its specular by each light's highlight too (0x5837a0,
        // 0x59a290), added over the texture, as the game's draws turn
        // Direct3D's specular on. The mode picks which (0x585e8d).
        call.rgbSource = gfx::ColorSource::kLighting;
        call.materialLit = true;
        call.materialEmissive = part.ambient;
        call.materialAmbient = {1, 1, 1};
        if (part.mode == 2) {
            call.materialSpecular = part.specular;
            call.materialPower = part.power;
        }
        call.ambientLight = _lighting.ambient;
        for (size_t i = 0; i < _lighting.lights.size() && i < 3; ++i) {
            const Lighting::Directed &l = _lighting.lights[i];
            if (i == 0)
                call.directedLight = l.colour, call.lightDirection = l.toLight;
            else
                call.fillLight[i - 1] = l.colour, call.fillDirection[i - 1] = l.toLight;
        }
    }
    if (!additive && part.drawMode == "alphathreshold")
        call.state.alphaTest = gfx::AlphaTest::kGe128;
    if (behind) {
        call.state.depthTest = false;
        call.state.depthWrite = false;
    }
    _renderer->draw(call);
}

void SodMeshes::drawSprite(const SpritePart &sprite, const gfx::Mat4 &place, double seconds) const {
    if (sprite.shown && !shownAt(*sprite.shown, seconds))
        return;
    const gfx::Mat4 node = gfx::multiply(place, sprite.world);
    // How much the model is scaled: its node's first axis' length.
    const float scale = std::sqrt(node[0] * node[0] + node[1] * node[1] + node[2] * node[2]);
    gfx::Mat4 m = gfx::identity();
    if (sprite.billboard) {
        // Facing the camera: the screen's axes, at the node.
        for (size_t d = 0; d < 3; ++d) {
            m[d] = _right[d] * sprite.width * scale;
            m[4 + d] = _up[d] * sprite.height * scale;
            m[12 + d] = node[12 + d];
        }
        m[10] = 1;
    } else {
        // Across the node's second axis and up its first (inferred: the
        // loading screen's badge, whose node swaps x and y, shows upright).
        for (size_t d = 0; d < 3; ++d) {
            m[d] = node[4 + d] * sprite.width;
            m[4 + d] = node[d] * sprite.height;
            m[8 + d] = node[8 + d];
            m[12 + d] = node[12 + d];
        }
    }
    gfx::DrawCall call;
    call.mesh = sprite.quad;
    call.firstIndex = 0;
    call.indexCount = 6;
    call.model = m;
    call.texture = sprite.texture;
    const std::array<float, 3> c = sprite.colourAnimation ? colourAt(*sprite.colourAnimation, seconds) : sprite.colour;
    call.color = {c[0], c[1], c[2], 1};
    if (sprite.frames) {
        // Played through once each duration, row by row from the sprite's own.
        const int side = std::max(1, int(std::lround(std::sqrt(double(sprite.frames->count)))));
        const int frame = frameAt(*sprite.frames, seconds);
        call.preRow0 = {1, 0, float(frame % side) * sprite.frameWidth};
        call.preRow1 = {0, 1, float(frame / side) * sprite.frameHeight};
    }
    call.state.cull = gfx::Cull::kNone;
    call.state.depthWrite = false;
    if (sprite.additive) {
        call.state.src = gfx::Blend::kOne;
        call.state.dst = gfx::Blend::kOne;
    } else {
        call.state.alphaTest = gfx::AlphaTest::kGe128;
    }
    _renderer->draw(call);
}

void SodMeshes::draw(const Built &built, const gfx::Mat4 &place, bool behind) const {
    draw({{&built, place}}, behind);
}

void SodMeshes::drawAt(const Built &built, const gfx::Mat4 &place, double seconds) const {
    drawAll({{&built, place}}, false, nullptr, nullptr, seconds);
}

gfx::Mat4 SodMeshes::shieldOf(const Built &built, const gfx::Mat4 &place) {
    // The model's axes, each its semi-axis long, about the box's middle.
    gfx::Mat4 shield = gfx::identity();
    for (size_t j = 0; j < 3; ++j)
        for (size_t d = 0; d < 3; ++d)
            shield[j * 4 + d] = place[j * 4 + d] * built.shield[j];
    gfx::Vec3 middle{};
    for (size_t d = 0; d < 3; ++d)
        middle[d] = (built.lo[d] + built.hi[d]) / 2;
    middle = gfx::transformPoint(place, middle);
    shield[12] = middle[0], shield[13] = middle[1], shield[14] = middle[2];
    return shield;
}

void SodMeshes::drawShieldDown(const Built &built, const gfx::Mat4 &place, double seconds) {
    // Xshlddie.SOD, of a sphere of radius 5, brought to the unit sphere and
    // stretched onto the whole shield (0x4635f8).
    const Built *whole = model("Xshlddie");
    if (!_renderer || built.empty() || !whole)
        return;
    gfx::Mat4 down = gfx::identity();
    down[0] = down[5] = down[10] = 0.2f;
    drawAt(*whole, gfx::multiply(shieldOf(built, place), down), seconds);
}

void SodMeshes::drawShieldHit(const Built &built, const gfx::Mat4 &place, const gfx::Vec3 &from, int frame,
                              const std::array<float, 3> &colour, const std::string &name) {
    const gfx::TextureId tex = texture(name);
    const Built *cap = model("Xshldx01");
    if (!_renderer || !tex || built.empty() || !cap || cap->parts.empty())
        return;
    const gfx::Mat4 shield = shieldOf(built, place);
    const gfx::Vec3 middle{shield[12], shield[13], shield[14]};
    // Where the shot's way to the middle meets it: the way to the shooter
    // in the unit sphere's coordinates, which the shield's axes (square to
    // each other, as a unit's place) take to the world (0x4e83b0).
    gfx::Vec3 away{};
    for (size_t j = 0; j < 3; ++j) {
        float dot = 0;
        float square = 0;
        for (size_t d = 0; d < 3; ++d) {
            dot += shield[j * 4 + d] * (from[d] - middle[d]);
            square += shield[j * 4 + d] * shield[j * 4 + d];
        }
        away[j] = square > 0 ? dot / square : 0;
    }
    const float length = std::sqrt(away[0] * away[0] + away[1] * away[1] + away[2] * away[2]);
    if (length <= 0)
        return;
    const gfx::Vec3 to{away[0] / length, away[1] / length, away[2] / length};
    auto cross = [](const gfx::Vec3 &a, const gfx::Vec3 &b) {
        return gfx::Vec3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    };
    const gfx::Vec3 helper = std::abs(to[1]) < 0.9f ? gfx::Vec3{0, 1, 0} : gfx::Vec3{1, 0, 0};
    gfx::Vec3 across = cross(helper, to);
    const float n = std::sqrt(across[0] * across[0] + across[1] * across[1] + across[2] * across[2]);
    for (float &c : across)
        c /= n;
    const gfx::Vec3 up = cross(to, across);
    // The cap is of a sphere of radius 5 round +z: brought to the unit
    // sphere, its +z turned to the hit, then stretched onto the shield.
    gfx::Mat4 turn = gfx::identity();
    for (size_t d = 0; d < 3; ++d)
        turn[d] = across[d] / 5, turn[4 + d] = up[d] / 5, turn[8 + d] = to[d] / 5;
    constexpr int kSide = 4; // 16 frames, 4 by 4
    frame = std::clamp(frame, 0, kSide * kSide - 1);
    for (const Part &part : cap->parts) {
        gfx::DrawCall call;
        call.mesh = part.mesh;
        call.firstIndex = part.firstIndex;
        call.indexCount = part.indexCount;
        call.model = gfx::multiply(gfx::multiply(shield, turn), part.world);
        call.texture = tex;
        call.preRow0 = {1.0f / kSide, 0, float(frame % kSide) / kSide};
        call.preRow1 = {0, 1.0f / kSide, float(frame / kSide) / kSide};
        call.color = {colour[0], colour[1], colour[2], 1};
        call.state.cull = gfx::Cull::kNone;
        call.state.src = gfx::Blend::kOne;
        call.state.dst = gfx::Blend::kOne;
        call.state.depthWrite = false;
        _renderer->draw(call);
    }
}

void SodMeshes::draw(const std::vector<std::pair<const Built *, gfx::Mat4>> &batch, bool behind,
                     const std::vector<std::optional<gfx::Vec3>> *teams, const std::vector<bool> *damaged) const {
    drawAll(batch, behind, teams, damaged, _seconds);
}

void SodMeshes::drawAll(const std::vector<std::pair<const Built *, gfx::Mat4>> &batch, bool behind,
                        const std::vector<std::optional<gfx::Vec3>> *teams, const std::vector<bool> *damaged,
                        double seconds) const {
    if (!_renderer)
        return;
    // Opaque parts first, then the additive ones and the sprites over them.
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < batch.size(); ++i)
            for (const Part &part : batch[i].first->parts)
                if ((part.drawMode == "additive" || part.drawMode == "wormhole") == (pass == 1))
                    drawPart(part, batch[i].second, behind, teams && i < teams->size() ? &(*teams)[i] : nullptr);
    if (behind)
        return;
    auto showing = [&](size_t i) { return _showDamage || (damaged && i < damaged->size() && (*damaged)[i]); };
    for (size_t i = 0; i < batch.size(); ++i)
        for (const SpritePart &sprite : batch[i].first->sprites)
            if (!sprite.damage || showing(i))
                drawSprite(sprite, batch[i].second, seconds);
    for (size_t i = 0; i < batch.size(); ++i)
        for (const EmitterPart &emitter : batch[i].first->emitters)
            for (const Particle &p :
                 emitter.damage && !showing(i) ? std::vector<Particle>{} : particlesAt(emitter, seconds)) {
                SpritePart sprite = emitter.particle;
                // At the particle, with the emitter node's own axes.
                sprite.world[12] = p.at[0];
                sprite.world[13] = p.at[1];
                sprite.world[14] = p.at[2];
                sprite.width *= p.size;
                sprite.height *= p.size;
                sprite.colourAnimation = nullptr;
                sprite.shown = nullptr;
                sprite.colour = p.colour;
                drawSprite(sprite, batch[i].second, seconds);
            }
}

} // namespace reluva::storm3d
