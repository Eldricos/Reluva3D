// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/pages/scene.h"

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/tpc.h"

#include "common/fs.h"
#include "common/maths.h"
#include "image/image.h"

#include <algorithm>
#include <cmath>

namespace reluva::odyssey {

namespace {

const uint16_t kTPCType = resourceTypeOf("tpc");
const uint16_t kTGAType = resourceTypeOf("tga");
const uint16_t kMDLType = resourceTypeOf("mdl");
const uint16_t kMDXType = resourceTypeOf("mdx");

// Supermodels have supermodels up to seven deep (mdl.md); past this a
// chain is taken as a loop.
constexpr size_t kMaxChain = 16;

using gfx::Mat4;
using gfx::Vec3;

// Column-major, m[col * 4 + row].
Mat4 fromRotation(const std::array<float, 4> &q) { // w, x, y, z
    float w = q[0];
    float x = q[1];
    float y = q[2];
    float z = q[3];
    const float n = std::sqrt(w * w + x * x + y * y + z * z);
    if (n > 0) {
        w /= n;
        x /= n;
        y /= n;
        z /= n;
    } else {
        w = 1;
    }
    Mat4 m = gfx::identity();
    m[0] = 1 - 2 * (y * y + z * z);
    m[1] = 2 * (x * y + w * z);
    m[2] = 2 * (x * z - w * y);
    m[4] = 2 * (x * y - w * z);
    m[5] = 1 - 2 * (x * x + z * z);
    m[6] = 2 * (y * z + w * x);
    m[8] = 2 * (x * z + w * y);
    m[9] = 2 * (y * z - w * x);
    m[10] = 1 - 2 * (x * x + y * y);
    return m;
}

Mat4 local(const std::array<float, 3> &position, const std::array<float, 4> &orientation, float scale) {
    Mat4 m = fromRotation(orientation);
    for (int i = 0; i < 12; ++i)
        m[size_t(i)] *= scale;
    m[12] = position[0];
    m[13] = position[1];
    m[14] = position[2];
    return m;
}

Vec3 moved(const Mat4 &m, const std::array<float, 3> &p) {
    return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
            m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
}

Vec3 turn(const Mat4 &m, const std::array<float, 3> &v) {
    return {m[0] * v[0] + m[4] * v[1] + m[8] * v[2], m[1] * v[0] + m[5] * v[1] + m[9] * v[2],
            m[2] * v[0] + m[6] * v[1] + m[10] * v[2]};
}

// A controller's row of values at a time: the keys either side mixed, a
// rotation (x, y, z, w) the shorter way round; before the first key, the
// first; after the last, the last. A bezier key's first three values are
// taken as its point (guessed).
std::array<float, 4> sample(const MDLController &c, float time, size_t count) {
    std::array<float, 4> out{};
    const size_t rows = c.rows();
    if (rows == 0 || c.width == 0 || c.values.size() < rows * c.width)
        return out;
    size_t k = 0;
    while (k + 1 < rows && c.times[k + 1] <= time)
        ++k;
    const auto row = [&](size_t r) {
        std::array<float, 4> v{};
        for (size_t i = 0; i < std::min(count, c.width); ++i)
            v[i] = c.values[r * c.width + i];
        return v;
    };
    out = row(k);
    if (k + 1 >= rows || time <= c.times[k])
        return out;
    const float span = c.times[k + 1] - c.times[k];
    const float f = span > 0 ? (time - c.times[k]) / span : 0;
    std::array<float, 4> next = row(k + 1);
    if (count == 4) {
        float dot = 0;
        for (size_t i = 0; i < 4; ++i)
            dot += out[i] * next[i];
        if (dot < 0)
            for (float &v : next)
                v = -v;
    }
    for (size_t i = 0; i < count; ++i)
        out[i] += (next[i] - out[i]) * f;
    return out;
}

bool sameName(const std::string &a, const std::string &b) {
    return fs::toLower(a) == fs::toLower(b);
}

} // namespace

const TextureCache::Texture &TextureCache::get(const std::string &name) {
    const std::string key = fs::toLower(name);
    if (auto it = _textures.find(key); it != _textures.end())
        return it->second;
    Texture &t = _textures[key];
    image::Image img;
    std::vector<uint8_t> bytes;
    TPC tpc;
    bool read = false;
    bool masked = false; // its alpha is a reflection's mask
    bool additive = false;
    std::string reflection;
    std::string bump;
    if (!_resources.read(key, kTPCType, bytes) && !tpc.load(std::move(bytes)) && !tpc.decode(0, 0, img)) {
        read = true;
        const TXI &txi = tpc.txi();
        // Bumpy-shiny comes with a bumpmaptexture in all 104 that name one
        // in the world packs; an environment map, in all but one, without.
        if (txi.find("bumpyshinytexture")) {
            reflection = txi.value("bumpyshinytexture");
            bump = txi.value("bumpmaptexture");
        } else if (txi.find("envmaptexture")) {
            reflection = txi.value("envmaptexture");
        }
        masked = !reflection.empty();
        additive = fs::toLower(txi.value("blending")) == "additive";
    } else if (!_resources.read(key, kTGAType, bytes) && !image::decode(bytes, img)) {
        read = true;
    }
    if (!read || img.w <= 0 || img.h <= 0) {
        _missing.push_back(key);
        return t;
    }
    bool alpha = false;
    for (size_t i = 3; i < img.rgba.size() && !alpha; i += 4)
        alpha = img.rgba[i] != 255;
    t.blend = additive ? TextureBlend::kAdditive : alpha && !masked ? TextureBlend::kAlpha : TextureBlend::kOpaque;
    gfx::TextureParams params;
    params.anisotropic = true;
    if (_renderer.createTexture(img.w, img.h, img.rgba.data(), params, t.id))
        t.id = 0;
    // Asked for after the texture is made: a cube or normal map of the
    // same name would otherwise find it half made.
    Texture &made = _textures[key];
    if (!reflection.empty())
        made.reflection = cube(reflection);
    if (!bump.empty() && made.reflection)
        made.bump = normalMap(bump);
    return made;
}

gfx::TextureId TextureCache::cube(const std::string &name) {
    const std::string key = fs::toLower(name);
    if (auto it = _cubes.find(key); it != _cubes.end())
        return it->second;
    gfx::TextureId &id = _cubes[key];
    std::vector<uint8_t> bytes;
    TPC tpc;
    if (_resources.read(key, kTPCType, bytes) || tpc.load(std::move(bytes)) || !tpc.cube() || tpc.layers().size() != 6)
        return id;
    std::array<image::Image, 6> faces;
    std::array<const uint8_t *, 6> pixels{};
    for (size_t f = 0; f < 6; ++f) {
        if (tpc.decode(f, 0, faces[f]) || faces[f].w != faces[0].w || faces[f].h != faces[f].w)
            return id;
        // decode() turns the rows top first; OpenGL takes a face's rows as
        // stored, from its t of 0 (drawing.md).
        image::Image &img = faces[f];
        const size_t row = size_t(img.w) * 4;
        for (int y = 0; y < img.h / 2; ++y)
            std::swap_ranges(img.rgba.begin() + std::ptrdiff_t(size_t(y) * row),
                             img.rgba.begin() + std::ptrdiff_t(size_t(y + 1) * row),
                             img.rgba.begin() + std::ptrdiff_t(size_t(img.h - 1 - y) * row));
        pixels[f] = img.rgba.data();
    }
    gfx::TextureParams params;
    params.clamp = true;
    if (_renderer.createCubeTexture(faces[0].w, pixels, params, id))
        id = 0;
    return id;
}

gfx::TextureId TextureCache::normalMap(const std::string &name) {
    const std::string key = fs::toLower(name);
    if (auto it = _normalMaps.find(key); it != _normalMaps.end())
        return it->second;
    gfx::TextureId &id = _normalMaps[key];
    std::vector<uint8_t> bytes;
    TPC tpc;
    image::Image img;
    if (_resources.read(key, kTPCType, bytes) || tpc.load(std::move(bytes)) || tpc.decode(0, 0, img))
        return id;
    // The renderer's v runs the other way from the game's (makeMesh), so
    // green, along v, is turned over (guessed: which way the game's runs
    // isn't traced).
    for (size_t i = 1; i < img.rgba.size(); i += 4)
        img.rgba[i] = uint8_t(255 - img.rgba[i]);
    gfx::TextureParams params;
    params.anisotropic = true;
    if (_renderer.createTexture(img.w, img.h, img.rgba.data(), params, id))
        id = 0;
    return id;
}

void TextureCache::release() {
    for (const auto &[name, t] : _textures)
        if (t.id)
            _renderer.destroyTexture(t.id);
    for (const auto *made : {&_cubes, &_normalMaps})
        for (const auto &[name, id] : *made)
            if (id)
                _renderer.destroyTexture(id);
    _textures.clear();
    _cubes.clear();
    _normalMaps.clear();
    _missing.clear();
}

Error SceneModel::load(const kotor::Resources &resources, const std::string &name, gfx::Renderer3D &renderer,
                       TextureCache &textures) {
    release();
    _model = Model();
    _supermodels.clear();
    _chain.clear();
    _problems.clear();
    _animations.clear();
    _bounds = {};
    const auto readModel = [&](const std::string &n, Model &out) -> Error {
        std::vector<uint8_t> mdl;
        std::vector<uint8_t> mdx;
        if (Error err = resources.read(n, kMDLType, mdl))
            return err;
        (void)resources.read(n, kMDXType, mdx); // a model may keep nothing in its MDX
        return out.load(mdl, mdx);
    };
    if (Error err = readModel(name, _model))
        return Error::fail(name + ": " + err.message);
    for (std::string super = _model.supermodel(); !super.empty() && _chain.size() < kMaxChain;) {
        if (std::any_of(_chain.begin(), _chain.end(), [&](const std::string &s) { return sameName(s, super); }) ||
            sameName(super, _model.name())) {
            _problems.push_back("supermodel " + super + " comes round again");
            break;
        }
        _chain.push_back(super);
        auto m = std::make_unique<Model>();
        if (Error err = readModel(super, *m)) {
            _problems.push_back("supermodel " + err.message);
            break;
        }
        super = m->supermodel();
        _supermodels.push_back(std::move(m));
    }
    const auto addAnimations = [&](const Model &m) {
        for (const MDLAnimation &a : m.animations())
            if (findAnimation(a.name) < 0)
                _animations.push_back({&m, &a});
    };
    addAnimations(_model);
    for (const auto &m : _supermodels)
        addAnimations(*m);

    const std::vector<MDLNode> &nodes = _model.nodes();
    _rest.assign(nodes.size(), gfx::identity());
    for (size_t i = 0; i < nodes.size(); ++i) {
        const MDLNode &n = nodes[i];
        const Mat4 l = local(n.position, n.orientation, 1);
        _rest[i] = n.parent >= 0 ? gfx::multiply(_rest[size_t(n.parent)], l) : l;
    }
    _posed = _rest;
    _renderer = &renderer;
    bool any = false;
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (!nodes[i].mesh)
            continue;
        makeMesh(int(i), renderer, textures);
        const MDLMesh &m = *nodes[i].mesh;
        if (_meshes.empty() || _meshes.back().node != int(i) || _meshes.back().aabb || !_meshes.back().render)
            continue;
        for (const auto &p : m.positions) {
            const Vec3 q = moved(_rest[i], p);
            for (size_t k = 0; k < 3; ++k) {
                _bounds[0][k] = any ? std::min(_bounds[0][k], q[k]) : q[k];
                _bounds[1][k] = any ? std::max(_bounds[1][k], q[k]) : q[k];
            }
            any = true;
        }
    }
    return {};
}

void SceneModel::makeMesh(int node, gfx::Renderer3D &renderer, TextureCache &textures) {
    const MDLNode &n = _model.nodes()[size_t(node)];
    const MDLMesh &m = *n.mesh;
    if (m.faces.empty() || m.positions.empty())
        return;
    Mesh mesh;
    mesh.node = node;
    // A mesh marked to be drawn with neither a texture nor a lightmap is
    // taken as the game's unseen one, as the white grounds round
    // m13aa's rooms (guessed).
    mesh.render = m.render && !(m.texture.empty() && m.lightmap.empty());
    mesh.aabb = (n.flags & kMDLAABB) != 0;
    mesh.skinned = (n.flags & kMDLSkin) != 0 && !m.weights.empty();
    mesh.diffuse = m.diffuse;
    for (const MDLController &c : n.controllers)
        if (c.type == kMDLAlpha && !c.values.empty())
            mesh.alpha = std::clamp(c.values[0], 0.0f, 1.0f);
    if (!m.texture.empty())
        mesh.texture = textures.get(m.texture);
    if (!m.lightmap.empty())
        mesh.lightmap = textures.get(m.lightmap);
    std::vector<gfx::Vertex> vertices(m.positions.size());
    for (size_t v = 0; v < vertices.size(); ++v) {
        gfx::Vertex &out = vertices[v];
        out = {};
        for (size_t k = 0; k < 3; ++k) {
            out.pos[k] = m.positions[v][k];
            out.normal[k] = v < m.normals.size() ? m.normals[v][k] : (k == 2 ? 1.0f : 0.0f);
        }
        // The textures' rows are kept bottom first, so v counts up from
        // the bottom (tpc.md).
        if (v < m.uv.size()) {
            out.uv[0] = m.uv[v][0];
            out.uv[1] = 1 - m.uv[v][1];
        }
        if (v < m.uv2.size()) {
            out.uv2[0] = m.uv2[v][0];
            out.uv2[1] = 1 - m.uv2[v][1];
        }
        for (uint8_t &c : out.color)
            c = 255;
    }
    std::vector<uint32_t> indices;
    for (const MDLFace &f : m.faces)
        for (const uint16_t v : f.vertices)
            indices.push_back(v < vertices.size() ? v : 0);
    if (mesh.skinned)
        mesh.vertices = vertices;
    if (renderer.createMesh(vertices, indices, mesh.id))
        return;
    mesh.indices = uint32_t(indices.size());
    _meshes.push_back(std::move(mesh));
}

void SceneModel::release() {
    if (_renderer)
        for (const Mesh &m : _meshes)
            if (m.id)
                _renderer->destroyMesh(m.id);
    _meshes.clear();
    _renderer = nullptr;
}

int SceneModel::findAnimation(const std::string &name) const {
    for (size_t i = 0; i < _animations.size(); ++i)
        if (sameName(_animations[i].animation->name, name))
            return int(i);
    return -1;
}

void SceneModel::pose(int index, float time) {
    const std::vector<MDLNode> &nodes = _model.nodes();
    if (index < 0 || size_t(index) >= _animations.size()) {
        _posed = _rest;
    } else {
        const MDLAnimation &a = *_animations[size_t(index)].animation;
        if (a.length > 0)
            time = std::fmod(time, a.length);
        else
            time = 0;
        // An animation's nodes are matched to the model's by name, which
        // holds for a supermodel's too (mdl.md matches them by number in
        // their own model).
        std::vector<const MDLNode *> keyed(nodes.size(), nullptr);
        for (const MDLNode &an : a.nodes) {
            const int i = _model.find(an.name);
            if (i >= 0)
                keyed[size_t(i)] = &an;
        }
        for (size_t i = 0; i < nodes.size(); ++i) {
            const MDLNode &n = nodes[i];
            std::array<float, 3> position = n.position;
            std::array<float, 4> orientation = n.orientation;
            float scale = 1;
            if (keyed[i])
                for (const MDLController &c : keyed[i]->controllers) {
                    if (c.type == kMDLPosition) {
                        // Added to the node's own place: of 84,411 such
                        // keys in the models' own animations, 79,050 start
                        // near nothing, not near the place (inferred).
                        const auto v = sample(c, time, 3);
                        position = {n.position[0] + v[0], n.position[1] + v[1], n.position[2] + v[2]};
                    } else if (c.type == kMDLOrientation) {
                        const auto v = sample(c, time, 4);
                        orientation = {v[3], v[0], v[1], v[2]};
                    } else if (c.type == kMDLScale) {
                        scale = sample(c, time, 1)[0];
                    }
                }
            const Mat4 l = local(position, orientation, scale > 0 ? scale : 1);
            _posed[i] = n.parent >= 0 ? gfx::multiply(_posed[size_t(n.parent)], l) : l;
        }
    }
    for (Mesh &m : _meshes)
        if (m.skinned)
            skin(m);
}

// A skin's vertices moved by their bones: each the sum, by weight, of
// where its bone takes it, from the mesh's place by the skin's own bind
// into the bone's, then by the bone's pose into the model's space.
void SceneModel::skin(Mesh &mesh) {
    const MDLMesh &m = *_model.nodes()[size_t(mesh.node)].mesh;
    std::vector<Mat4> bones(m.slotNodes.size(), _rest[size_t(mesh.node)]);
    for (size_t s = 0; s < bones.size(); ++s) {
        const uint16_t node = m.slotNodes[s];
        if (node >= _posed.size() || s >= m.slotTurns.size())
            continue;
        Mat4 bind = fromRotation(m.slotTurns[s]);
        bind[12] = m.slotMoves[s][0];
        bind[13] = m.slotMoves[s][1];
        bind[14] = m.slotMoves[s][2];
        bones[s] = gfx::multiply(_posed[node], bind);
    }
    std::vector<gfx::Vertex> out = mesh.vertices;
    for (size_t v = 0; v < out.size() && v < m.weights.size(); ++v) {
        Vec3 p{};
        Vec3 n{};
        float total = 0;
        for (size_t k = 0; k < 4; ++k) {
            const int b = m.bones[v][k];
            const float w = m.weights[v][k];
            if (b < 0 || size_t(b) >= bones.size() || w <= 0)
                continue;
            const Vec3 q =
                moved(bones[size_t(b)], {mesh.vertices[v].pos[0], mesh.vertices[v].pos[1], mesh.vertices[v].pos[2]});
            const Vec3 r = turn(bones[size_t(b)],
                                {mesh.vertices[v].normal[0], mesh.vertices[v].normal[1], mesh.vertices[v].normal[2]});
            for (size_t i = 0; i < 3; ++i) {
                p[i] += q[i] * w;
                n[i] += r[i] * w;
            }
            total += w;
        }
        if (total <= 0) {
            p = moved(_rest[size_t(mesh.node)], {out[v].pos[0], out[v].pos[1], out[v].pos[2]});
            n = turn(_rest[size_t(mesh.node)], {out[v].normal[0], out[v].normal[1], out[v].normal[2]});
        }
        for (size_t i = 0; i < 3; ++i) {
            out[v].pos[i] = p[i];
            out[v].normal[i] = n[i];
        }
    }
    if (_renderer)
        (void)_renderer->setMeshVertices(mesh.id, out);
}

std::vector<SceneLight> SceneModel::lights(const gfx::Mat4 &place) const {
    std::vector<SceneLight> out;
    const std::vector<MDLNode> &nodes = _model.nodes();
    for (size_t i = 0; i < nodes.size() && i < _rest.size(); ++i) {
        const MDLNode &n = nodes[i];
        if (!n.light)
            continue;
        SceneLight l;
        const gfx::Mat4 at = gfx::multiply(place, _rest[i]);
        l.position = {at[12], at[13], at[14]};
        float multiplier = 1;
        for (const MDLController &c : n.controllers) {
            if (c.values.empty())
                continue;
            if (c.type == kMDLLightColor && c.values.size() >= 3)
                l.color = {c.values[0], c.values[1], c.values[2]};
            else if (c.type == kMDLLightRadius)
                l.radius = c.values[0];
            else if (c.type == kMDLLightMultiplier)
                multiplier = c.values[0];
        }
        for (float &v : l.color)
            v *= multiplier;
        l.ambientOnly = n.light->ambientOnly;
        out.push_back(l);
    }
    return out;
}

gfx::Mat4 SceneModel::nodeMatrix(int node) const {
    return node >= 0 && size_t(node) < _posed.size() ? _posed[size_t(node)] : gfx::identity();
}

std::array<size_t, 3> SceneModel::counts() const {
    std::array<size_t, 3> c{};
    for (const Mesh &m : _meshes) {
        if (m.aabb || !m.render)
            continue;
        ++c[0];
        c[1] += m.indices / 3;
        c[2] += _model.nodes()[size_t(m.node)].mesh->positions.size();
    }
    return c;
}

void SceneModel::draw(gfx::Renderer3D &renderer, const gfx::Mat4 &place, const DrawOptions &options) const {
    // Opaque meshes first, then those blended over them.
    for (int blended = 0; blended < 2; ++blended)
        for (const Mesh &m : _meshes) {
            if (m.aabb ? !options.walkmesh : !m.render && !options.hidden)
                continue;
            const bool hasTexture = options.textures && m.texture.id;
            const TextureBlend blend = m.aabb        ? TextureBlend::kAlpha
                                       : m.alpha < 1 ? TextureBlend::kAlpha
                                       : hasTexture  ? m.texture.blend
                                                     : TextureBlend::kOpaque;
            if ((blend != TextureBlend::kOpaque) != (blended == 1))
                continue;
            gfx::DrawCall call;
            call.mesh = m.id;
            call.indexCount = m.indices;
            call.model = m.skinned ? place : gfx::multiply(place, _posed[size_t(m.node)]);
            call.texture = hasTexture ? m.texture.id : 0;
            call.state.cull = gfx::Cull::kNone; // which way the game's faces wind isn't known
            const bool lightmapped = options.lightmaps && m.lightmap.id && !m.aabb;
            if (m.aabb)
                call.color = {0.3f, 0.9f, 0.4f, 0.35f};
            else if (!hasTexture)
                call.color = {m.diffuse[0], m.diffuse[1], m.diffuse[2], m.alpha};
            else
                call.color[3] = m.alpha;
            gfx::Shading lit;
            if (options.lit && !lightmapped && options.lighting && !m.aabb) {
                const ObjectLighting &l = *options.lighting;
                lit.ambientTop = lit.ambientBottom = l.ambient;
                lit.lights = l.lights;
                lit.lightCount = l.count;
                lit.mostLight = 1;
                lit.cutOut = blend == TextureBlend::kAlpha ? 1.0f / 255 : 0;
                call.shading = &lit;
            } else if (options.lit && !lightmapped) {
                call.rgbSource = gfx::ColorSource::kLighting;
                call.ambientLight = {0.45f, 0.45f, 0.45f};
                call.directedLight = {0.65f, 0.65f, 0.65f};
                call.lightDirection = {0.32f, -0.55f, 0.77f};
            }
            if (blend == TextureBlend::kAlpha) {
                call.state.src = gfx::Blend::kSrcAlpha;
                call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
                call.state.depthWrite = false;
                call.state.alphaTest = gfx::AlphaTest::kGt0;
            } else if (blend == TextureBlend::kAdditive) {
                call.state.src = gfx::Blend::kOne;
                call.state.dst = gfx::Blend::kOne;
                call.state.depthWrite = false;
            }
            renderer.draw(call);
            const bool reflects = options.reflections != Reflections::kOff && hasTexture && m.texture.reflection &&
                                  blend != TextureBlend::kAdditive && !m.aabb;
            if (!lightmapped) {
                if (reflects)
                    reflect(renderer, m, call, options.reflections);
                continue;
            }
            // The lightmap over it, by the second coordinates.
            gfx::DrawCall light = call;
            light.texture = m.lightmap.id;
            light.texGen = gfx::TexGen::kUv2;
            light.rgbSource = gfx::ColorSource::kConstant;
            light.color = {1, 1, 1, 1};
            light.state.src = gfx::Blend::kDstColor;
            light.state.dst = gfx::Blend::kZero;
            light.state.depthEqual = true;
            light.state.depthWrite = false;
            light.state.alphaTest = gfx::AlphaTest::kNone;
            renderer.draw(light);
            if (reflects)
                reflect(renderer, m, call, options.reflections);
        }
}

void SceneModel::reflect(gfx::Renderer3D &renderer, const Mesh &m, const gfx::DrawCall &drawn,
                         Reflections share) const {
    // Added over what's drawn, by the texture's alpha as `share` says, the
    // world taken as the cube map's directions (guessed: how the game
    // combines them, and what its rows at c[90] hold, aren't traced;
    // drawing.md).
    gfx::Shading how;
    how.kind = m.texture.bump ? gfx::Shading::Kind::kBump : gfx::Shading::Kind::kPlain;
    how.textures[0] = m.texture.bump;
    how.ambientTop = how.ambientBottom = {0, 0, 0};
    how.textureAlpha = false;
    how.reflection = m.texture.reflection;
    how.reflectionShare = share == Reflections::kAlpha ? gfx::Shading::ReflectionShare::kAlpha
                                                       : gfx::Shading::ReflectionShare::kOneMinusAlpha;
    gfx::DrawCall call = drawn;
    call.texture = m.texture.id;
    call.color = {1, 1, 1, 1};
    call.shading = &how;
    call.state.src = gfx::Blend::kOne;
    call.state.dst = gfx::Blend::kOne;
    // Pulled towards the camera rather than drawn at an equal depth:
    // shaded draws place their vertices by a shader of their own, whose
    // depths may differ in the last bit.
    call.state.depthBias = true;
    call.state.depthWrite = false;
    call.state.alphaTest = gfx::AlphaTest::kNone;
    renderer.draw(call);
}

gfx::Mat4 placement(const std::array<float, 3> &position, const std::array<float, 4> &orientation) {
    return local(position, orientation, 1);
}

gfx::Mat4 placement(const std::array<float, 3> &position, float radians) {
    const float half = radians / 2;
    return local(position, {maths::cos(half), 0, 0, maths::sin(half)}, 1);
}

} // namespace reluva::odyssey
