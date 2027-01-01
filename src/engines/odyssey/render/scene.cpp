// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/render/scene.h"

#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/tpc.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "image/image.h"

#include <algorithm>
#include <cmath>

namespace reluva::odyssey {

namespace {

constexpr float kPi = 3.14159265f;
// Every saber's (mdl.md).
constexpr size_t kSaberVertices = 176;
constexpr float kMostShadowLength = 20; // metres

const uint16_t kTPCType = resourceTypeOf("tpc");
const uint16_t kTGAType = resourceTypeOf("tga");
const uint16_t kTXIType = resourceTypeOf("txi");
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

// A node's place in its parent's space `time` seconds into an animation
// that keys it as `keyed`, or at rest for nullptr.
struct NodePose {
    std::array<float, 3> position{};
    std::array<float, 4> orientation{};
    float scale = 1;
};

NodePose nodePose(const MDLNode &n, const MDLNode *keyed, float time) {
    NodePose p{n.position, n.orientation, 1};
    if (keyed)
        for (const MDLController &c : keyed->controllers) {
            if (c.type == kMDLPosition) {
                // Added to the node's own place: of 84,411 such keys in the
                // models' own animations, 79,050 start near nothing, not
                // near the place (inferred).
                const auto v = sample(c, time, 3);
                p.position = {n.position[0] + v[0], n.position[1] + v[1], n.position[2] + v[2]};
            } else if (c.type == kMDLOrientation) {
                const auto v = sample(c, time, 4);
                p.orientation = {v[3], v[0], v[1], v[2]};
            } else if (c.type == kMDLScale) {
                p.scale = sample(c, time, 1)[0];
            }
        }
    if (p.scale <= 0)
        p.scale = 1;
    return p;
}

bool sameName(const std::string &a, const std::string &b) {
    return fs::toLower(a) == fs::toLower(b);
}

} // namespace

namespace {

// A height map's normals, from its slopes within each frame, wrapping at
// the frame's edges, steeper by `scaling`: what the game makes of
// `bumpmapscaling` isn't traced (guessed).
void heightsToNormals(image::Image &img, const std::array<int, 2> &frames, float scaling) {
    const int fw = std::max(1, img.w / std::max(1, frames[0]));
    const int fh = std::max(1, img.h / std::max(1, frames[1]));
    std::vector<float> height(size_t(img.w) * size_t(img.h));
    for (size_t i = 0; i < height.size(); ++i)
        height[i] = float(img.rgba[i * 4]) / 255;
    const auto at = [&](int x, int y, int dx, int dy) {
        const int x0 = x / fw * fw;
        const int y0 = y / fh * fh;
        const int xx = x0 + (x - x0 + dx + fw) % fw;
        const int yy = y0 + (y - y0 + dy + fh) % fh;
        return height[size_t(yy) * size_t(img.w) + size_t(xx)];
    };
    // Slopes a texel, as many of them as a frame is wide, times the scaling.
    const float steep = scaling * float(fw) / 2;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            const float nx = -(at(x, y, 1, 0) - at(x, y, -1, 0)) * steep;
            const float ny = -(at(x, y, 0, 1) - at(x, y, 0, -1)) * steep;
            const float length = std::sqrt(nx * nx + ny * ny + 1);
            uint8_t *p = &img.rgba[(size_t(y) * size_t(img.w) + size_t(x)) * 4];
            p[0] = uint8_t(std::lround((nx / length * 0.5f + 0.5f) * 255));
            p[1] = uint8_t(std::lround((ny / length * 0.5f + 0.5f) * 255));
            p[2] = uint8_t(std::lround((1 / length * 0.5f + 0.5f) * 255));
            p[3] = 255;
        }
}

// An image's frames, `grid` across and down, each a texture of its own,
// so that a mesh's coordinates past 1 repeat its frame, not the sheet;
// none if one couldn't be made.
std::vector<gfx::TextureId> makeFrames(gfx::Renderer3D &renderer, const image::Image &img,
                                       const std::array<int, 2> &grid, const gfx::TextureParams &params) {
    const int across = std::max(1, grid[0]);
    const int down = std::max(1, grid[1]);
    const int fw = img.w / across;
    const int fh = img.h / down;
    std::vector<gfx::TextureId> out;
    if (fw <= 0 || fh <= 0)
        return out;
    std::vector<uint8_t> frame(size_t(fw) * size_t(fh) * 4);
    // Left to right, then down (guessed).
    for (int fy = 0; fy < down; ++fy)
        for (int fx = 0; fx < across; ++fx) {
            for (int y = 0; y < fh; ++y)
                std::copy_n(&img.rgba[((size_t(fy * fh + y) * size_t(img.w)) + size_t(fx * fw)) * 4], size_t(fw) * 4,
                            &frame[size_t(y) * size_t(fw) * 4]);
            gfx::TextureId id = 0;
            if (renderer.createTexture(fw, fh, frame.data(), params, id)) {
                for (const gfx::TextureId made : out)
                    renderer.destroyTexture(made);
                return {};
            }
            out.push_back(id);
        }
    return out;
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
    TXI txi;
    std::array<int, 2> grid{1, 1};
    if (!_resources.read(key, kTPCType, bytes) && !tpc.load(std::move(bytes)) && !tpc.decode(0, 0, img)) {
        read = true;
        txi = tpc.txi();
    } else if (!_resources.read(key, kTGAType, bytes) && !image::decode(bytes, img)) {
        read = true;
        // A TGA's TXI is a file of its own, as the water's are.
        if (!_resources.read(key, kTXIType, bytes))
            txi = TXI(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
    }
    if (read) {
        // Bumpy-shiny comes with a bumpmaptexture in all 104 that name one
        // in the world packs; an environment map, in all but one, without:
        // Manaan's sea, LMA_ocean, whose bump map is taken as bumpy-shiny's
        // (guessed).
        if (txi.find("bumpyshinytexture"))
            reflection = txi.value("bumpyshinytexture");
        else if (txi.find("envmaptexture"))
            reflection = txi.value("envmaptexture");
        if (!reflection.empty())
            bump = txi.value("bumpmaptexture");
        if (txi.find("wateralpha"))
            t.waterAlpha = std::clamp(txi.number("wateralpha", 1), 0.0f, 1.0f);
        masked = !reflection.empty();
        additive = fs::toLower(txi.value("blending")) == "additive";
        grid = txi.frames();
        t.fps = txi.number("fps");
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
    t.frames = makeFrames(_renderer, img, grid, params);
    t.id = t.frames.empty() ? 0 : t.frames[0];
    // Asked for after the texture is made: a cube or normal map of the
    // same name would otherwise find it half made.
    Texture &made = _textures[key];
    if (!reflection.empty())
        made.reflection = cube(reflection);
    if (!bump.empty() && made.reflection) {
        const NormalMap &n = normalMap(bump);
        made.bump = n.frames.empty() ? 0 : n.frames[0];
        made.bumpFrames = n.frames;
        made.bumpFps = n.fps;
    }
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

const TextureCache::NormalMap &TextureCache::normalMap(const std::string &name) {
    const std::string key = fs::toLower(name);
    if (auto it = _normalMaps.find(key); it != _normalMaps.end())
        return it->second;
    NormalMap &made = _normalMaps[key];
    std::array<int, 2> grid{1, 1};
    std::vector<uint8_t> bytes;
    TPC tpc;
    image::Image img;
    if (!_resources.read(key, kTPCType, bytes) && !tpc.load(std::move(bytes)) && !tpc.decode(0, 0, img)) {
        grid = tpc.txi().frames();
        made.fps = tpc.txi().number("fps");
    } else if (!_resources.read(key, kTGAType, bytes) && !image::decode(bytes, img)) {
        TXI txi;
        if (!_resources.read(key, kTXIType, bytes))
            txi = TXI(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
        grid = txi.frames();
        made.fps = txi.number("fps");
        if (txi.number("isbumpmap") == 1)
            heightsToNormals(img, grid, txi.number("bumpmapscaling", 1));
    } else {
        return made;
    }
    // The renderer's v runs the other way from the game's (makeMesh), so
    // green, along v, is turned over (guessed: which way the game's runs
    // isn't traced).
    for (size_t i = 1; i < img.rgba.size(); i += 4)
        img.rgba[i] = uint8_t(255 - img.rgba[i]);
    gfx::TextureParams params;
    params.anisotropic = true;
    made.frames = makeFrames(_renderer, img, grid, params);
    return made;
}

void TextureCache::release() {
    for (const auto &[name, t] : _textures)
        for (const gfx::TextureId id : t.frames)
            _renderer.destroyTexture(id);
    for (const auto &[name, id] : _cubes)
        if (id)
            _renderer.destroyTexture(id);
    for (const auto &[name, n] : _normalMaps)
        for (const gfx::TextureId id : n.frames)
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
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].emitter)
            makeEmitter(int(i), textures);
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
    if ((n.flags & kMDLSaber) && vertices.size() == kSaberVertices) {
        // A blade is 44 columns of 4 vertices up it, two halves of 22. At
        // rest each half's second column is an edge and the rest lie on
        // the centre line, so each half's first two columns make the
        // blade, centre to edge; the others are likely its trail as it
        // swings (inferred), and the file's 12 faces use only the first
        // 34 vertices (mdl.md).
        for (const uint32_t half : {0u, 22u})
            for (uint32_t s = 0; s < 3; ++s) {
                const uint32_t a = half * 4 + s;
                const uint32_t b = (half + 1) * 4 + s;
                for (const uint32_t v : {a, b, b + 1, a, b + 1, a + 1})
                    indices.push_back(v);
            }
    } else {
        for (const MDLFace &f : m.faces)
            for (const uint16_t v : f.vertices)
                indices.push_back(v < vertices.size() ? v : 0);
    }
    if (mesh.skinned)
        mesh.vertices = vertices;
    mesh.shadow = m.shadow && !mesh.aabb;
    // A model's hidden casters are likely made for its shadow, coarser
    // than what's drawn (drawing.md): where it has any, only they cast.
    _hiddenCasters = _hiddenCasters || (mesh.shadow && !mesh.render);
    if (mesh.shadow) {
        for (const gfx::Vertex &v : vertices)
            mesh.shadowPositions.push_back({v.pos[0], v.pos[1], v.pos[2]});
        mesh.shadowIndices = indices;
    }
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
    if (_renderer)
        for (const Emitter &e : _emitters)
            if (e.mesh)
                _renderer->destroyMesh(e.mesh);
    _emitters.clear();
    _hiddenCasters = false;
    _renderer = nullptr;
}

int SceneModel::findAnimation(const std::string &name) const {
    for (size_t i = 0; i < _animations.size(); ++i)
        if (sameName(_animations[i].animation->name, name))
            return int(i);
    return -1;
}

void SceneModel::lend(const SceneModel &from) {
    for (const Animation &a : from.animations())
        if (findAnimation(a.animation->name) < 0)
            _animations.push_back({a.owner, a.animation, &from});
}

void SceneModel::unlend(const SceneModel &from) {
    _animations.erase(
        std::remove_if(_animations.begin(), _animations.end(), [&](const Animation &a) { return a.lender == &from; }),
        _animations.end());
}

void SceneModel::poseFace(const MDLAnimation &talk, int from, int to, float blend) {
    const std::vector<MDLNode> &nodes = _model.nodes();
    if (_locals.size() != nodes.size()) {
        _locals.resize(nodes.size());
        for (size_t i = 0; i < nodes.size(); ++i)
            _locals[i] = local(nodes[i].position, nodes[i].orientation, 1);
    }
    const float frame = talk.length / 15;
    bool moved = false;
    for (const MDLNode &an : talk.nodes) {
        const int i = _model.find(an.name);
        if (i < 0 || an.controllers.empty())
            continue;
        const NodePose a = nodePose(nodes[size_t(i)], &an, float(from) * frame);
        const NodePose b = nodePose(nodes[size_t(i)], &an, float(to) * frame);
        std::array<float, 3> position{};
        for (size_t k = 0; k < 3; ++k)
            position[k] = a.position[k] + (b.position[k] - a.position[k]) * blend;
        // The nearer way round, then made a unit again.
        const float dot = a.orientation[0] * b.orientation[0] + a.orientation[1] * b.orientation[1] +
                          a.orientation[2] * b.orientation[2] + a.orientation[3] * b.orientation[3];
        const float sign = dot < 0 ? -1.0f : 1.0f;
        std::array<float, 4> orientation{};
        float length = 0;
        for (size_t k = 0; k < 4; ++k) {
            orientation[k] = a.orientation[k] + (sign * b.orientation[k] - a.orientation[k]) * blend;
            length += orientation[k] * orientation[k];
        }
        length = std::sqrt(length);
        if (length > 0)
            for (float &v : orientation)
                v /= length;
        _locals[size_t(i)] = local(position, orientation, a.scale);
        moved = true;
    }
    if (!moved)
        return;
    for (size_t i = 0; i < nodes.size(); ++i)
        _posed[i] = nodes[i].parent >= 0 ? gfx::multiply(_posed[size_t(nodes[i].parent)], _locals[i]) : _locals[i];
    for (Mesh &m : _meshes)
        if (m.skinned)
            skin(m);
}

void SceneModel::pose(int index, float time, const NodeTurn &turn) {
    stepEmitters(index, time);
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
        _locals.resize(nodes.size());
        for (size_t i = 0; i < nodes.size(); ++i) {
            const NodePose p = nodePose(nodes[i], keyed[i], time);
            _locals[i] = local(p.position, p.orientation, p.scale);
            _posed[i] = nodes[i].parent >= 0 ? gfx::multiply(_posed[size_t(nodes[i].parent)], _locals[i]) : _locals[i];
        }
    }
    if (turn.node >= 0 && size_t(turn.node) < nodes.size())
        turnNode(turn);
    for (Mesh &m : _meshes)
        if (m.skinned)
            skin(m);
}

// Pitched about right, then that yawed about up.
Mat4 turnedAbout(const Vec3 &point, float yaw, float pitch) {
    const float cy = maths::cos(yaw);
    const float sy = maths::sin(yaw);
    const float cp = maths::cos(pitch);
    const float sp = maths::sin(pitch);
    Mat4 r = gfx::identity();
    r[0] = cy;
    r[1] = sy;
    r[4] = -sy * cp;
    r[5] = cy * cp;
    r[6] = sp;
    r[8] = sy * sp;
    r[9] = -cy * sp;
    r[10] = cp;
    for (int k = 0; k < 3; ++k)
        r[12 + k] = point[k] - (r[k] * point[0] + r[4 + k] * point[1] + r[8 + k] * point[2]);
    return r;
}

// Each of the node and those below it, in the model's space.
void SceneModel::turnNode(const NodeTurn &turn) {
    const Mat4 &at = _posed[size_t(turn.node)];
    const Mat4 r = turnedAbout({at[12], at[13], at[14]}, turn.yaw, turn.pitch);
    const std::vector<MDLNode> &nodes = _model.nodes();
    for (size_t i = 0; i < nodes.size(); ++i) {
        int up = int(i);
        while (up >= 0 && up != turn.node)
            up = nodes[size_t(up)].parent;
        if (up == turn.node)
            _posed[i] = gfx::multiply(r, _posed[i]);
    }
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
    if (mesh.shadow)
        for (size_t v = 0; v < out.size() && v < mesh.shadowPositions.size(); ++v)
            mesh.shadowPositions[v] = {out[v].pos[0], out[v].pos[1], out[v].pos[2]};
    if (_renderer)
        (void)_renderer->setMeshVertices(mesh.id, out);
}

namespace {

Vec3 minus(const Vec3 &a, const Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

Vec3 cross(const Vec3 &a, const Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

float dot(const Vec3 &a, const Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// A face of a volume, wound so that it faces away from `inside`.
void addFace(const Vec3 &a, const Vec3 &b, const Vec3 &c, const Vec3 &inside, std::vector<gfx::Vertex> &out) {
    const bool outward = dot(cross(minus(b, a), minus(c, a)), minus(a, inside)) >= 0;
    for (const Vec3 *p : {&a, outward ? &b : &c, outward ? &c : &b}) {
        gfx::Vertex v{};
        for (size_t k = 0; k < 3; ++k)
            v.pos[k] = (*p)[k];
        out.push_back(v);
    }
}

} // namespace

// Each triangle facing the light makes a closed prism of its own, from
// the triangle away from the light to the floor: counted one by one, the
// prisms needn't meet, so meshes that aren't closed cast as well as
// those that are. How the game builds its volumes isn't traced; its
// shadow program pushes vertices away from a light and stops them at a
// plane (drawing.md).
void SceneModel::shadowVolume(const gfx::Mat4 &place, const gfx::Vec3 &light, float floor,
                              std::vector<gfx::Vertex> &out) const {
    for (const Mesh &m : _meshes) {
        if (!m.shadow || (_hiddenCasters && m.render))
            continue;
        const gfx::Mat4 at = m.skinned ? place : gfx::multiply(place, _posed[size_t(m.node)]);
        std::vector<Vec3> world(m.shadowPositions.size());
        std::vector<Vec3> pushed(m.shadowPositions.size());
        std::vector<bool> reaches(m.shadowPositions.size());
        for (size_t v = 0; v < world.size(); ++v) {
            world[v] = moved(at, m.shadowPositions[v]);
            const Vec3 &p = world[v];
            // Only lit from above; and what's below the floor already isn't pushed.
            reaches[v] = light[2] > p[2] + 0.01f;
            // At most 20 m (guessed), as a vertex just under its light would
            // otherwise go nearly for ever.
            const Vec3 away = minus(p, light);
            const float length = std::sqrt(dot(away, away));
            float t = reaches[v] ? std::max(0.0f, (p[2] - floor) / (light[2] - p[2])) : 0;
            if (length > 0)
                t = std::min(t, kMostShadowLength / length);
            pushed[v] = {p[0] + (p[0] - light[0]) * t, p[1] + (p[1] - light[1]) * t, p[2] + (p[2] - light[2]) * t};
        }
        // Each prism starts 2 cm from its triangle, away from the light, so
        // the caster's own lit side isn't inside it however depths round.
        for (size_t v = 0; v < world.size(); ++v) {
            const Vec3 away = minus(world[v], light);
            const float length = std::sqrt(dot(away, away));
            if (reaches[v] && length > 0)
                for (size_t k = 0; k < 3; ++k)
                    world[v][k] += away[k] / length * 0.02f;
        }
        for (size_t i = 0; i + 2 < m.shadowIndices.size(); i += 3) {
            const uint32_t ia = m.shadowIndices[i];
            const uint32_t ib = m.shadowIndices[i + 1];
            const uint32_t ic = m.shadowIndices[i + 2];
            if (ia >= world.size() || ib >= world.size() || ic >= world.size())
                continue;
            if (!reaches[ia] || !reaches[ib] || !reaches[ic])
                continue;
            const Vec3 &a = world[ia];
            const Vec3 &b = world[ib];
            const Vec3 &c = world[ic];
            const Vec3 normal = cross(minus(b, a), minus(c, a));
            if (dot(normal, minus(light, a)) <= 0)
                continue;
            const Vec3 &a2 = pushed[ia];
            const Vec3 &b2 = pushed[ib];
            const Vec3 &c2 = pushed[ic];
            Vec3 inside{};
            for (size_t k = 0; k < 3; ++k)
                inside[k] = (a[k] + b[k] + c[k] + a2[k] + b2[k] + c2[k]) / 6;
            addFace(a, b, c, inside, out);
            addFace(a2, b2, c2, inside, out);
            const std::array<std::array<const Vec3 *, 4>, 3> sides{
                {{&a, &b, &b2, &a2}, {&b, &c, &c2, &b2}, {&c, &a, &a2, &c2}}};
            for (const auto &q : sides) {
                addFace(*q[0], *q[1], *q[2], inside, out);
                addFace(*q[0], *q[2], *q[3], inside, out);
            }
        }
    }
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
        l.shadow = n.light->shadow;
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
            const TextureCache::Texture &texture =
                options.texture && options.texture->id && texture.id ? *options.texture : m.texture;
            const bool hasTexture = options.textures && texture.id;
            // Water is seen through by its `wateralpha`, its texture's alpha
            // being the reflection's share.
            const bool water = hasTexture && texture.waterAlpha < 1;
            const TextureBlend blend = m.aabb                 ? TextureBlend::kAlpha
                                       : m.alpha < 1 || water ? TextureBlend::kAlpha
                                       : hasTexture           ? texture.blend
                                                              : TextureBlend::kOpaque;
            if ((blend != TextureBlend::kOpaque) != (blended == 1))
                continue;
            gfx::DrawCall call;
            call.mesh = m.id;
            call.indexCount = m.indices;
            call.model = m.skinned ? place : gfx::multiply(place, _posed[size_t(m.node)]);
            call.texture = hasTexture ? texture.id : 0;
            call.state.cull = gfx::Cull::kNone; // which way the game's faces wind isn't known
            const bool lightmapped = options.lightmaps && m.lightmap.id && !m.aabb;
            if (m.aabb)
                call.color = {0.3f, 0.9f, 0.4f, 0.35f};
            else if (!hasTexture)
                call.color = {m.diffuse[0], m.diffuse[1], m.diffuse[2], m.alpha};
            else
                call.color[3] = m.alpha * (water ? texture.waterAlpha : 1);
            // Additive draws fade to black in the fog, adding nothing.
            call.fogColor = blend == TextureBlend::kAdditive ? gfx::Vec3{} : options.fogColor;
            call.fogNear = options.fogNear;
            call.fogFar = options.fogFar;
            if (hasTexture)
                call.texture = frameAt(texture.frames, texture.fps, options.time, texture.id);
            gfx::Shading lit;
            lit.fogColor = call.fogColor;
            lit.fogNear = call.fogNear;
            lit.fogFar = call.fogFar;
            lit.cutOut = blend == TextureBlend::kAlpha && !water ? 1.0f / 255 : 0;
            lit.textureAlpha = !water;
            if (lightmapped) {
                // In one draw, so the fog comes after the lightmap.
                lit.kind = gfx::Shading::Kind::kLightmap;
                lit.textures[0] = m.lightmap.id;
                call.shading = &lit;
            } else if (options.lit && options.lighting && !m.aabb) {
                const ObjectLighting &l = *options.lighting;
                lit.ambientTop = lit.ambientBottom = l.ambient;
                lit.lights = l.lights;
                lit.lightCount = l.count;
                lit.mostLight = 1;
                call.shading = &lit;
            } else if (options.lit) {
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
            if (options.reflections != Reflections::kOff && hasTexture && texture.reflection &&
                blend != TextureBlend::kAdditive && !m.aabb)
                reflect(renderer, texture, call, options.reflections, options.time);
        }
    drawEmitters(renderer, place, options);
}

void SceneModel::reflect(gfx::Renderer3D &renderer, const TextureCache::Texture &texture, const gfx::DrawCall &drawn,
                         Reflections share, float time) const {
    // Over what's drawn, as `share` says, the world taken as the cube map's
    // directions (guessed: how the game combines them, and what its rows at
    // c[90] hold, aren't traced; drawing.md).
    gfx::Shading how;
    how.kind = texture.bump ? gfx::Shading::Kind::kBump : gfx::Shading::Kind::kPlain;
    how.ambientTop = how.ambientBottom = {0, 0, 0};
    how.textureAlpha = false;
    // Fading to black in the fog, as it's added.
    how.fogNear = drawn.fogNear;
    how.fogFar = drawn.fogFar;
    how.reflection = texture.reflection;
    how.textures[0] = frameAt(texture.bumpFrames, texture.bumpFps, time, texture.bump);
    how.reflectionShare = share == Reflections::kAlpha ? gfx::Shading::ReflectionShare::kAlpha
                                                       : gfx::Shading::ReflectionShare::kOneMinusAlpha;
    gfx::DrawCall call = drawn;
    call.color = {1, 1, 1, 1};
    call.shading = &how;
    call.state.src = gfx::Blend::kOne;
    call.state.dst = gfx::Blend::kOne;
    // Mixed: the cube map by one minus the texture's alpha, plus what's
    // drawn by its alpha, the pass carrying that alpha. Only over what was
    // drawn whole: a blended texture's alpha is how much of it shows.
    if (share == Reflections::kMixed && drawn.state.dst == gfx::Blend::kZero) {
        how.textureAlpha = true;
        call.state.dst = gfx::Blend::kSrcAlpha;
    }
    // Pulled towards the camera rather than drawn at an equal depth:
    // shaded draws place their vertices by a shader of their own, whose
    // depths may differ in the last bit.
    call.state.depthBias = true;
    call.state.depthWrite = false;
    call.state.alphaTest = gfx::AlphaTest::kNone;
    renderer.draw(call);
}

std::array<gfx::Vec3, 2> cameraAxes(const gfx::Vec3 &forward) {
    gfx::Vec3 right{forward[1], -forward[0], 0};
    const float length = std::sqrt(right[0] * right[0] + right[1] * right[1]);
    if (length < 1e-6f)
        right = {1, 0, 0};
    else
        right = {right[0] / length, right[1] / length, 0};
    const gfx::Vec3 up{right[1] * forward[2] - right[2] * forward[1], right[2] * forward[0] - right[0] * forward[2],
                       right[0] * forward[1] - right[1] * forward[0]};
    return {right, up};
}

namespace {

// The most particles an emitter keeps, for the viewer's sake: the game's
// own limit isn't traced.
constexpr size_t kMostParticles = 200;

float mix3(const std::array<float, 3> &v, float f, float mid, bool hasMid) {
    if (!hasMid)
        return v[0] + (v[2] - v[0]) * f;
    if (f < mid)
        return v[0] + (v[1] - v[0]) * (mid > 0 ? f / mid : 1);
    return v[1] + (v[2] - v[1]) * (mid < 1 ? (f - mid) / (1 - mid) : 1);
}

} // namespace

void SceneModel::makeEmitter(int node, TextureCache &textures) {
    const MDLNode &n = _model.nodes()[size_t(node)];
    Emitter e;
    e.node = node;
    e.draws.seed(uint32_t(node) + 1);
    const std::string update = fs::toLower(n.emitter->update);
    e.update = update == "fountain" ? Emitter::Update::kFountain
               : update == "single" ? Emitter::Update::kSingle
                                    : Emitter::Update::kOther;
    const std::string blend = fs::toLower(n.emitter->blend);
    e.blend = blend == "lighten"                                    ? Emitter::Blend::kLighten
              : blend == "punch-through" || blend == "punchthrough" ? Emitter::Blend::kPunch
                                                                    : Emitter::Blend::kNormal;
    e.grid = {int(std::max(1u, n.emitter->xGrid)), int(std::max(1u, n.emitter->yGrid))};
    if (!n.emitter->texture.empty() && fs::toLower(n.emitter->texture) != "null")
        e.texture = textures.get(n.emitter->texture);
    _emitters.push_back(std::move(e));
}

// How the game moves its particles isn't traced, but for the controllers'
// names (mdl.md); all of this is the viewer's reading of them (guessed).
// A fountain gives birth at `birthrate` a second, each particle living
// `lifeExp` seconds, leaving along the emitter's z within half of
// `spread` of it, at `velocity` and up to `randvel` more, from a square
// `xsize` by `ysize` centimetres, pulled down by `grav` and slowed by
// `drag`. A single emitter keeps one particle where it is; explosions
// and lightning aren't drawn.
void SceneModel::stepEmitters(int animation, float time) {
    const MDLAnimation *a =
        animation >= 0 && size_t(animation) < _animations.size() ? _animations[size_t(animation)].animation : nullptr;
    const float at = a && a->length > 0 ? std::fmod(time, a->length) : 0;
    for (Emitter &e : _emitters) {
        const MDLNode &n = _model.nodes()[size_t(e.node)];
        const MDLNode *keyed = nullptr;
        if (a)
            for (const MDLNode &an : a->nodes)
                if (sameName(an.name, n.name))
                    keyed = &an;
        EmitterSettings &s = e.now;
        s = EmitterSettings();
        s.color = {{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}}};
        for (const MDLNode *from : {&n, keyed}) {
            if (!from)
                continue;
            for (const MDLController &c : from->controllers) {
                const auto v = sample(c, from == &n ? 0 : at, 3);
                switch (c.type) {
                case kMDLBirthrate:
                    s.birthrate = v[0];
                    break;
                case kMDLLifeExpectancy:
                    s.life = v[0];
                    break;
                case kMDLVelocity:
                    s.velocity = v[0];
                    break;
                case kMDLRandomVelocity:
                    s.randomVelocity = v[0];
                    break;
                case kMDLSpread:
                    s.spread = v[0];
                    break;
                case kMDLGravity:
                    s.gravity = v[0];
                    break;
                case kMDLDrag:
                    s.drag = v[0];
                    break;
                case kMDLXSize:
                    s.xSize = v[0];
                    break;
                case kMDLYSize:
                    s.ySize = v[0];
                    break;
                case kMDLFps:
                    s.fps = v[0];
                    break;
                case kMDLFrameStart:
                    s.frameStart = v[0];
                    break;
                case kMDLFrameEnd:
                    s.frameEnd = v[0];
                    break;
                case kMDLPercentMid:
                    s.percentMid = v[0];
                    break;
                case kMDLAlphaStart:
                    s.alpha[0] = v[0];
                    break;
                case kMDLAlphaMid:
                    s.alpha[1] = v[0];
                    s.hasMid = true;
                    break;
                case kMDLAlphaEnd:
                    s.alpha[2] = v[0];
                    break;
                case kMDLSizeStart:
                    s.size[0][0] = v[0];
                    break;
                case kMDLSizeMid:
                    s.size[1][0] = v[0];
                    s.hasMid = true;
                    break;
                case kMDLSizeEnd:
                    s.size[2][0] = v[0];
                    break;
                case kMDLSizeStartY:
                    s.size[0][1] = v[0];
                    break;
                case kMDLSizeMidY:
                    s.size[1][1] = v[0];
                    break;
                case kMDLSizeEndY:
                    s.size[2][1] = v[0];
                    break;
                case kMDLColorStart:
                    s.color[0] = {v[0], v[1], v[2]};
                    break;
                case kMDLColorMid:
                    s.color[1] = {v[0], v[1], v[2]};
                    s.hasMid = true;
                    break;
                case kMDLColorEnd:
                    s.color[2] = {v[0], v[1], v[2]};
                    break;
                default:
                    break;
                }
            }
        }
        // A time gone back, as when the page starts over, starts the
        // emitter over; long gaps are taken a tenth of a second at most.
        if (time < e.last) {
            e.particles.clear();
            e.owed = 0;
        }
        const float dt = e.last < 0 || time < e.last ? 0 : std::min(time - e.last, 0.1f);
        e.last = time;
        for (Particle &p : e.particles) {
            p.age += dt;
            p.velocity[2] -= s.gravity * dt;
            const float slow = std::max(0.0f, 1 - s.drag * dt);
            for (size_t k = 0; k < 3; ++k) {
                p.velocity[k] *= slow;
                p.position[k] += p.velocity[k] * dt;
            }
        }
        std::erase_if(e.particles, [](const Particle &p) { return p.life >= 0 && p.age >= p.life; });
        if (e.update == Emitter::Update::kSingle) {
            if (e.particles.empty())
                e.particles.push_back({{}, {}, 0, -1});
        } else if (e.update == Emitter::Update::kFountain && s.life > 0) {
            e.owed += std::max(0.0f, s.birthrate) * dt;
            while (e.owed >= 1) {
                e.owed -= 1;
                if (e.particles.size() >= kMostParticles)
                    continue;
                Particle p;
                const float x = random::between(e.draws, -0.5f, 0.5f);
                const float y = random::between(e.draws, -0.5f, 0.5f);
                p.position = {x * s.xSize / 100, y * s.ySize / 100, 0};
                const float off = random::unit(e.draws) * s.spread / 2;
                const float round = random::between(e.draws, 0.0f, 2 * kPi);
                const float speed = s.velocity + random::unit(e.draws) * s.randomVelocity;
                p.velocity = {maths::sin(off) * maths::cos(round) * speed, maths::sin(off) * maths::sin(round) * speed,
                              maths::cos(off) * speed};
                p.life = s.life;
                e.particles.push_back(p);
            }
        }
        if (!e.particles.empty() && !e.mesh && _renderer) {
            std::vector<gfx::Vertex> vertices(kMostParticles * 4);
            std::vector<uint32_t> indices;
            for (uint32_t q = 0; q < kMostParticles; ++q)
                for (const uint32_t i : {0u, 1u, 3u, 0u, 3u, 2u})
                    indices.push_back(q * 4 + i);
            if (_renderer->createMesh(vertices, indices, e.mesh))
                e.mesh = 0;
        }
    }
}

void SceneModel::drawEmitters(gfx::Renderer3D &renderer, const gfx::Mat4 &place, const DrawOptions &options) const {
    const gfx::Vec3 &right = options.cameraRight;
    const gfx::Vec3 &up = options.cameraUp;
    if (right[0] == 0 && right[1] == 0 && right[2] == 0)
        return;
    std::vector<gfx::Vertex> vertices(kMostParticles * 4);
    for (const Emitter &e : _emitters) {
        // One with no texture, or none found, isn't drawn (guessed).
        if (!e.mesh || e.particles.empty() || !e.texture.id)
            continue;
        const EmitterSettings &s = e.now;
        const gfx::Mat4 at = gfx::multiply(place, _posed[size_t(e.node)]);
        std::fill(vertices.begin(), vertices.end(), gfx::Vertex{});
        size_t count = 0;
        for (const Particle &p : e.particles) {
            if (count >= kMostParticles)
                break;
            const float f = p.life > 0 ? std::clamp(p.age / p.life, 0.0f, 1.0f) : 0;
            const float mid = std::clamp(s.percentMid, 0.0f, 1.0f);
            const float w = mix3({s.size[0][0], s.size[1][0], s.size[2][0]}, f, mid, s.hasMid);
            float h = mix3({s.size[0][1], s.size[1][1], s.size[2][1]}, f, mid, s.hasMid);
            if (h <= 0)
                h = w;
            const float alpha = std::clamp(mix3(s.alpha, f, mid, s.hasMid), 0.0f, 1.0f);
            std::array<float, 3> color{};
            for (size_t k = 0; k < 3; ++k)
                color[k] =
                    std::clamp(mix3({s.color[0][k], s.color[1][k], s.color[2][k]}, f, mid, s.hasMid), 0.0f, 1.0f);
            // Its frame of the texture's grid, frameStart to frameEnd at fps, round again.
            const int first = std::max(0, int(s.frameStart));
            const int last = std::max(first, int(s.frameEnd));
            const int frame = first + (s.fps > 0 ? int(p.age * s.fps) % (last - first + 1) : 0);
            const int cells = e.grid[0] * e.grid[1];
            const int cell = frame % std::max(1, cells);
            const float u0 = float(cell % e.grid[0]) / float(e.grid[0]);
            const float v0 = float(cell / e.grid[0]) / float(e.grid[1]);
            const float du = 1.0f / float(e.grid[0]);
            const float dv = 1.0f / float(e.grid[1]);
            const gfx::Vec3 centre = moved(at, p.position);
            for (int corner = 0; corner < 4; ++corner) {
                const float sx = (corner & 1) ? 0.5f : -0.5f;
                const float sy = corner >= 2 ? 0.5f : -0.5f;
                gfx::Vertex &v = vertices[count * 4 + size_t(corner)];
                for (size_t k = 0; k < 3; ++k)
                    v.pos[k] = centre[k] + right[k] * sx * w + up[k] * sy * h;
                v.uv[0] = u0 + ((corner & 1) ? du : 0);
                v.uv[1] = v0 + (corner >= 2 ? 0 : dv);
                v.normal[2] = 1;
                for (size_t k = 0; k < 3; ++k)
                    v.color[k] = uint8_t(std::lround(color[k] * 255));
                v.color[3] = uint8_t(std::lround(alpha * 255));
            }
            ++count;
        }
        if (count == 0 || renderer.setMeshVertices(e.mesh, vertices))
            continue;
        gfx::DrawCall call;
        call.mesh = e.mesh;
        call.indexCount = uint32_t(count * 6);
        call.texture = options.textures ? e.texture.id : 0;
        call.rgbSource = gfx::ColorSource::kVertex;
        call.alphaSource = gfx::ColorSource::kVertex;
        call.state.cull = gfx::Cull::kNone;
        call.state.depthWrite = false;
        if (e.blend == Emitter::Blend::kLighten) {
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOne;
        } else if (e.blend == Emitter::Blend::kPunch) {
            call.state.alphaTest = gfx::AlphaTest::kGe128;
            call.state.depthWrite = true;
        } else {
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        }
        call.fogColor = e.blend == Emitter::Blend::kLighten ? gfx::Vec3{} : options.fogColor;
        call.fogNear = options.fogNear;
        call.fogFar = options.fogFar;
        renderer.draw(call);
    }
}

gfx::TextureId frameAt(const std::vector<gfx::TextureId> &frames, float fps, float time, gfx::TextureId fallback) {
    if (frames.size() <= 1 || fps <= 0 || time < 0)
        return fallback;
    return frames[size_t(int64_t(time * fps) % int64_t(frames.size()))];
}

gfx::Mat4 placement(const std::array<float, 3> &position, const std::array<float, 4> &orientation) {
    return local(position, orientation, 1);
}

gfx::Mat4 placement(const std::array<float, 3> &position, float radians) {
    const float half = radians / 2;
    return local(position, {maths::cos(half), 0, 0, maths::sin(half)}, 1);
}

} // namespace reluva::odyssey
