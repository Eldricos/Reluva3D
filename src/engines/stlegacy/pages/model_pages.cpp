// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of 3D: the M3D models, with their node trees, levels
// of detail and hardpoints, and the chunk database's pieces of ships.
// The models go through the game's effects on the GPU where there's one
// (model_gpu.h); the chunks, and the models without one, are drawn in
// software, each face group with its diffuse texture lit by one light.

#include "common/events.h"
#include "common/maths.h"
#include "common/text.h"
#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/pages/model_gpu.h"
#include "engines/stlegacy/pages/pages.h"
#include "graphics/soft3d/view3d.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <set>
#include <string>

namespace reluva::stlegacy {

namespace {

constexpr Color kBackground = {24, 26, 36};
constexpr Color kText = {220, 220, 220};
constexpr Color kDim = {140, 140, 150};
constexpr Color kHardpoint = {255, 220, 60};
constexpr Color kSpriteNode = {90, 220, 255};
constexpr Color kEmitter = {255, 140, 60};
constexpr Color kSelected = {255, 255, 255};
constexpr int kGap = 8;
constexpr int kLine = 12;
constexpr int kPanelW = 340;
constexpr float kTurn = 3.14159265f / 12;
// The textures drawn on models, at most this wide: a smaller level of each.
constexpr uint32_t kModelTexture = 256;

/** A node's place: three axis rows, then the position, as M3dNode::transform holds them. */
struct Xform {
    std::array<float, 12> m = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};

    std::array<float, 3> apply(const float *p) const {
        return {p[0] * m[0] + p[1] * m[3] + p[2] * m[6] + m[9], p[0] * m[1] + p[1] * m[4] + p[2] * m[7] + m[10],
                p[0] * m[2] + p[1] * m[5] + p[2] * m[8] + m[11]};
    }
    /** This, then `outer`: a child's place, then its parent's. */
    Xform then(const Xform &outer) const {
        Xform r;
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                r.m[size_t(row * 3 + col)] = m[size_t(row * 3)] * outer.m[size_t(col)] +
                                             m[size_t(row * 3 + 1)] * outer.m[size_t(3 + col)] +
                                             m[size_t(row * 3 + 2)] * outer.m[size_t(6 + col)];
        const std::array<float, 3> t = outer.apply(&m[9]);
        r.m[9] = t[0];
        r.m[10] = t[1];
        r.m[11] = t[2];
        return r;
    }
};

// The game's axes are Direct3D's, y up and left-handed; the view's are z
// up and right-handed, so y and z swap.
soft3d::Vec toView(const std::array<float, 3> &p) {
    return {p[0], p[2], p[1]};
}

// Each node's place in the model: its own transform, then its parents',
// up the tree (docs/engines/stlegacy/systems/viewer.md says how that was
// chosen).
std::vector<Xform> placeNodes(const M3dModel &model) {
    std::vector<Xform> world(model.nodes.size());
    std::vector<int> state(model.nodes.size(), 0); // 0 to do, 1 doing, 2 done
    const auto place = [&](auto &self, int n) -> void {
        if (state[size_t(n)] == 2)
            return;
        Xform local;
        std::copy(std::begin(model.nodes[size_t(n)].transform), std::end(model.nodes[size_t(n)].transform),
                  local.m.begin());
        const int parent = model.nodes[size_t(n)].parent;
        state[size_t(n)] = 1;
        if (parent >= 0 && parent < int(model.nodes.size()) && state[size_t(parent)] != 1) {
            self(self, parent);
            world[size_t(n)] = local.then(world[size_t(parent)]);
        } else {
            world[size_t(n)] = local;
        }
        state[size_t(n)] = 2;
    };
    for (size_t n = 0; n < model.nodes.size(); ++n)
        place(place, int(n));
    return world;
}

// A texture coordinate as a texel, the texture repeated; one that isn't a
// number (a face of a point and a line, say) as the first.
int wrap(float t, int size) {
    if (!std::isfinite(t))
        return 0;
    return std::clamp(int((t - std::floor(t)) * float(size)), 0, size - 1);
}

/** What drawing the meshes of one view shares: the camera, the light, the textures, and the extent drawn. */
struct MeshDrawer {
    Surface &screen;
    const soft3d::OrbitCamera &camera;
    soft3d::Rasterizer raster;
    TextureCache &textures;
    bool textured = true;
    size_t triangles = 0;

    MeshDrawer(Surface &s, const soft3d::OrbitCamera &c, TextureCache &t) : screen(s), camera(c), textures(t) {
        raster.begin(screen);
    }

    // A face group's texture: its diffuse slot's, or before 1.94 its mesh's own.
    const image::Image *textureOf(const M3dMesh &mesh, const M3dFaceGroup &g) {
        if (!textured)
            return nullptr;
        const std::string *name = nullptr;
        if (!g.textures.empty() && !g.textures[kM3dDiffuse].name.empty())
            name = &g.textures[kM3dDiffuse].name;
        else if (!mesh.oldTextures.empty() && !mesh.oldTextures[0].name.empty())
            name = &mesh.oldTextures[0].name;
        return name ? textures.find(*name) : nullptr;
    }

    void drawMesh(const M3dMesh &mesh, const Xform &place, const std::vector<const image::Image *> *groupTextures) {
        const size_t positions = mesh.positions.size() / 3;
        const size_t coords = mesh.texcoords.size() / 2;
        const soft3d::Vec light = soft3d::normalize({-0.4f, -0.7f, 0.6f});
        for (size_t gi = 0; gi < mesh.groups.size(); ++gi) {
            const M3dFaceGroup &g = mesh.groups[gi];
            const image::Image *tex = groupTextures ? (*groupTextures)[gi] : textureOf(mesh, g);
            const bool alpha = text::equalsIgnoreCase(g.effect, "alpha");
            const bool additive = text::equalsIgnoreCase(g.effect, "additive");
            for (size_t f = 0; f + 2 < g.indices.size(); f += 3) {
                std::array<soft3d::Vec, 3> world;
                std::array<float, 6> uv = {};
                bool bad = false;
                for (int k = 0; k < 3; ++k) {
                    const uint32_t vi = g.indices[f + size_t(k)];
                    if (vi >= g.vertices.size() || g.vertices[vi].position >= positions) {
                        bad = true;
                        break;
                    }
                    const M3dVertex &v = g.vertices[vi];
                    world[size_t(k)] = toView(place.apply(&mesh.positions[size_t(v.position) * 3]));
                    if (v.texcoord < coords) {
                        uv[size_t(k * 2)] = mesh.texcoords[size_t(v.texcoord) * 2];
                        uv[size_t(k * 2 + 1)] = mesh.texcoords[size_t(v.texcoord) * 2 + 1];
                    }
                }
                if (bad)
                    continue;
                ++triangles;
                // Lit on both sides by the face's own normal: which way the
                // game winds its faces isn't needed to see them.
                const soft3d::Vec n = soft3d::normalize(soft3d::cross(world[1] - world[0], world[2] - world[0]));
                const float s = 0.35f + 0.65f * std::fabs(soft3d::dot(n, light));
                std::vector<soft3d::ViewVertex> poly;
                for (int k = 0; k < 3; ++k) {
                    soft3d::ViewVertex vv = camera.toView(world[size_t(k)], uv[size_t(k * 2)], uv[size_t(k * 2 + 1)]);
                    vv.s = s;
                    poly.push_back(vv);
                }
                poly = soft3d::clipNear(poly, camera.nearZ);
                for (size_t k = 1; k + 1 < poly.size(); ++k)
                    raster.drawTriangle(camera.project(poly[0]), camera.project(poly[k]), camera.project(poly[k + 1]),
                                        [&](float u, float v, float light, uint8_t *px) {
                                            uint8_t c[4] = {170, 170, 175, 255};
                                            if (tex)
                                                std::copy_n(tex->pixel(wrap(u, tex->w), wrap(v, tex->h)), 4, c);
                                            if (alpha && c[3] < 128)
                                                return false;
                                            for (int k2 = 0; k2 < 3; ++k2) {
                                                const int lit = int(float(c[k2]) * light);
                                                px[k2] = uint8_t(additive ? std::min(255, px[k2] + lit) : lit);
                                            }
                                            px[3] = 255;
                                            return !additive;
                                        });
            }
        }
    }
};

// A mark at a point of the model: a cross, or a ring for the node chosen.
void drawMark(Surface &screen, const soft3d::OrbitCamera &camera, const soft3d::Vec &p, Color c, bool ring) {
    const soft3d::ViewVertex v = camera.toView(p);
    if (v.z < camera.nearZ)
        return;
    const soft3d::ScreenVertex s = camera.project(v);
    // Just past the near plane a point projects too far out for an int.
    if (!(std::abs(s.x) < 1e6f && std::abs(s.y) < 1e6f))
        return;
    const int x = int(s.x);
    const int y = int(s.y);
    if (ring) {
        frameRect(screen, x - 6, y - 6, 13, 13, c);
        return;
    }
    drawLine(screen, x - 3, y, x + 3, y, c);
    drawLine(screen, x, y - 3, x, y + 3, c);
}

// The points a mesh's faces use, placed: those no face uses don't count
// for framing it.
void addPoints(const M3dMesh &mesh, const Xform &place, std::vector<soft3d::Vec> &out) {
    const size_t positions = mesh.positions.size() / 3;
    for (const M3dFaceGroup &g : mesh.groups)
        for (const uint32_t i : g.indices)
            if (i < g.vertices.size() && g.vertices[i].position < positions)
                out.push_back(toView(place.apply(&mesh.positions[size_t(g.vertices[i].position) * 3])));
}

// The middle of a set of points and how far from it they reach.
void bounds(const std::vector<soft3d::Vec> &points, soft3d::Vec &centre, float &radius) {
    if (points.empty()) {
        centre = {0, 0, 0};
        radius = 1;
        return;
    }
    soft3d::Vec lo = points[0];
    soft3d::Vec hi = points[0];
    for (const soft3d::Vec &p : points) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    centre = (lo + hi) * 0.5f;
    const soft3d::Vec d = hi - lo;
    radius = std::max(0.01f, std::sqrt(soft3d::dot(d, d)) / 2);
}

/** The keys both 3D pages turn and move their view by. */
struct Orbit {
    float yaw = 0.7f;
    float pitch = 0.4f;
    float zoom = 1;

    bool handleKey(uint32_t pressed) {
        if (pressed == 'a')
            yaw -= kTurn;
        else if (pressed == 'd')
            yaw += kTurn;
        else if (pressed == 'w')
            pitch = std::min(1.5f, pitch + kTurn);
        else if (pressed == 's')
            pitch = std::max(-1.5f, pitch - kTurn);
        else if (pressed == '+' || pressed == '=')
            zoom = std::max(0.2f, zoom * 0.8f);
        else if (pressed == '-')
            zoom = std::min(5.0f, zoom * 1.25f);
        else
            return false;
        return true;
    }

    soft3d::OrbitCamera camera(const soft3d::Vec &centre, float radius) const {
        return {centre, yaw, pitch, radius * 2.8f * zoom, kViewerW, kViewerH - kStatusH};
    }
};

// The software camera's view as the GPU's: the same eye, way and focal
// length, the depth from its near plane to ten times its distance.
GpuView gpuView(const soft3d::OrbitCamera &c, const soft3d::Vec &centre, float radius) {
    GpuView v;
    const gfx::Vec3 eye{c.eye.x, c.eye.y, c.eye.z};
    v.eye = eye;
    v.centre = {centre.x, centre.y, centre.z};
    v.radius = radius;
    const soft3d::Vec light = soft3d::normalize({-0.4f, -0.7f, 0.6f});
    v.toLight = {light.x, light.y, light.z};
    const float fovY = 2 * maths::atan(c.halfH / c.focal);
    const gfx::Mat4 proj = gfx::perspective(fovY, c.halfW / c.halfH, c.nearZ, c.nearZ * 1000);
    const float dx = eye[0] - centre.x;
    const float dy = eye[1] - centre.y;
    const float dz = eye[2] - centre.z;
    v.screenSize = shadowScreenSize(radius, std::sqrt(dx * dx + dy * dy + dz * dz), fovY, v.height);
    v.viewProj =
        gfx::multiply(proj, gfx::lookAlong(eye, {c.forward.x, c.forward.y, c.forward.z}, {c.up.x, c.up.y, c.up.z}));
    return v;
}

const char *nodeTypeName(uint16_t type) {
    switch (type) {
    case kM3dMeshNode:
        return "mesh";
    case kM3dLight:
        return "light";
    case kM3dSprite:
        return "sprite node";
    case kM3dEmitter:
        return "emitter";
    default:
        return "node";
    }
}

/**
 * The models, M3D/ but its chunks: the meshes of one level of detail (L
 * steps through them, then all), the hardpoints, sprite nodes and
 * emitters marked (H); N shows the node tree, Up/Down choose a node in it.
 * A/D W/S turn, +/- nearer, T textures.
 */
class ModelPage : public ListPage {
public:
    explicit ModelPage(const ViewerData &data) : _data(data), _textures(data.files, kModelTexture) {
        for (const std::string &f : data.filesEnding(".m3d", "M3D/"))
            if (!text::equalsIgnoreCase(f.substr(0, 11), "M3D/chunks/"))
                _files.push_back(f);
    }

    const char *name() const override { return "Models"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override {
        return "Left/Right, A/D W/S: turn, +/-: nearer, L: level of detail, H: marks, N: node tree, Up/Down: node, "
               "T: textures, G: Graphics Detail";
    }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        load();
        if (_orbit.handleKey(pressed))
            return true;
        if (pressed == 'l')
            _lod = _lods.empty() ? 0 : (_lod + 1) % (_lods.size() + 1);
        else if (pressed == 'h')
            _marks = !_marks;
        else if (pressed == 'n')
            _tree = !_tree;
        else if (pressed == 't')
            _textured = !_textured;
        else if (pressed == 'g')
            _detail = GraphicsDetail((size_t(_detail) + 1) % kGraphicsDetailCount);
        else if (pressed == key::kDown && !_order.empty())
            _node = std::min(_node + 1, _order.size() - 1);
        else if (pressed == key::kUp)
            _node = _node ? _node - 1 : 0;
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        std::optional<View> view = layout(screen);
        if (!view)
            return;
        MeshDrawer drawer(screen, view->camera, _textures);
        drawer.textured = _textured;
        for (const int n : view->meshes)
            drawer.drawMesh(_model.meshes[size_t(_model.nodes[size_t(n)].mesh)], _world[size_t(n)], nullptr);
        annotate(screen, *view, drawer.triangles, "");
    }

    void setDetail(GraphicsDetail detail) override { _detail = detail; }
    const GpuStats *gpuStats() const override { return &_gpu.stats(); }

    bool drawGpu(gfx::Renderer3D &renderer, Surface &overlay) override {
        std::fill(overlay.pixels.begin(), overlay.pixels.end(), uint8_t(0));
        std::optional<View> view = layout(overlay);
        if (!view) {
            renderer.beginFrame(gfx::identity(), {0, 0, 0}, kBackground);
            renderer.endFrame(&overlay);
            return true;
        }
        const std::array<size_t, 3> built = {_index, _lod, size_t(_textured)};
        if (_gpuRenderer != &renderer || built != _gpuBuilt) {
            _gpuRenderer = &renderer;
            _gpuBuilt = built;
            _gpuError.clear();
            if (Error err = _gpu.begin(renderer, _textures))
                _gpuError = err.message;
            for (const int n : view->meshes) {
                const M3dMesh &mesh = _model.meshes[size_t(_model.nodes[size_t(n)].mesh)];
                _gpu.addMesh(mesh, _world[size_t(n)].m.data(), &_model, groupTextures(mesh));
            }
        }
        _gpu.setDetail(_detail);
        const GpuView gv = gpuView(view->camera, view->centre, view->radius);
        std::string effects;
        for (const auto &[name, groups] : _gpu.effectCounts())
            effects += text::format("%s%s %zu", effects.empty() ? "" : ", ", name.c_str(), groups);
        const int shadow = shadowMapSize(_detail, gv.screenSize);
        annotate(overlay, *view, _gpu.triangles(),
                 text::format(", on the GPU through %s's effects%s (%s)", graphicsDetailName(_detail),
                              _gpu.programs() ? "" : " as the built-in drawing has them",
                              effects.empty() ? "none" : effects.c_str()) +
                     (shadow > 0 && receiverInMap(gv.screenSize) ? text::format(", a shadow map of %d", shadow) : "") +
                     (_gpuError.empty() ? "" : ", " + _gpuError));
        _gpu.draw(gv, kBackground, &overlay);
        return true;
    }

    void leave() override {
        _gpu.clear();
        _gpuRenderer = nullptr;
    }

private:
    /** What a draw shows: the meshes, where they are and the camera on them. */
    struct View {
        std::vector<int> meshes;
        soft3d::Vec centre;
        float radius = 1;
        soft3d::OrbitCamera camera;
    };

    // The meshes of the level of detail chosen and the camera on them;
    // nothing, with the status drawn, when the model can't be read.
    std::optional<View> layout(Surface &screen) {
        load();
        if (!_error.empty()) {
            finish(screen, place(_files[_index]) + "  " + _error, false);
            return std::nullopt;
        }
        std::vector<int> meshes;
        for (size_t n = 0; n < _model.nodes.size(); ++n)
            if (_model.nodes[n].mesh >= 0 && shownAtLod(int(n)))
                meshes.push_back(int(n));
        std::vector<soft3d::Vec> points;
        for (const int n : meshes)
            addPoints(_model.meshes[size_t(_model.nodes[size_t(n)].mesh)], _world[size_t(n)], points);
        soft3d::Vec centre;
        float radius = 1;
        bounds(points, centre, radius);
        return View{std::move(meshes), centre, radius, _orbit.camera(centre, radius)};
    }

    // Each face group's textures by slot, as the program finds them: before
    // 1.94 the mesh's own; without a glow, the diffuse's `_Glow` if there's
    // one (0x6d7734).
    std::vector<std::array<std::string, 5>> groupTextures(const M3dMesh &mesh) {
        std::vector<std::array<std::string, 5>> out;
        for (const M3dFaceGroup &g : mesh.groups) {
            std::array<std::string, 5> names;
            if (_textured) {
                for (size_t s = 0; s < 5 && s < g.textures.size(); ++s)
                    names[s] = g.textures[s].name;
                if (names[kM3dDiffuse].empty() && !mesh.oldTextures.empty())
                    names[kM3dDiffuse] = mesh.oldTextures[0].name;
                if (names[kM3dGlow].empty() && !names[kM3dDiffuse].empty() &&
                    _data.files.findTexture(names[kM3dDiffuse] + "_Glow"))
                    names[kM3dGlow] = names[kM3dDiffuse] + "_Glow";
            }
            out.push_back(names);
        }
        return out;
    }

    // The marks, the tree and the status line, over what's drawn.
    void annotate(Surface &screen, const View &view, size_t triangles, const std::string &how) {
        const soft3d::OrbitCamera &camera = view.camera;
        std::string line = place(_files[_index]);
        const int hardpoints = m3dFindNode(_model, "hardpoints");
        size_t hardpointCount = 0;
        if (hardpoints >= 0)
            for (const int c : m3dChildren(_model, hardpoints)) {
                ++hardpointCount;
                if (_marks)
                    drawMark(screen, camera, toView(_world[size_t(c)].apply(kOrigin)), kHardpoint, false);
            }
        if (_marks)
            for (size_t n = 0; n < _model.nodes.size(); ++n) {
                const uint16_t type = _model.nodes[n].type;
                if (type == kM3dSprite || type == kM3dEmitter)
                    drawMark(screen, camera, toView(_world[n].apply(kOrigin)),
                             type == kM3dSprite ? kSpriteNode : kEmitter, false);
            }
        if (_tree)
            drawTree(screen, camera);

        line += text::format("  %s %g, %zu nodes, %zu meshes, %zu materials, %zu triangles drawn",
                             _model.magic == M3dMagic::kMad3d     ? "Mad3D_SW"
                             : _model.magic == M3dMagic::kStorm3d ? "Storm3D_SW"
                                                                  : "StarTrekDB",
                             double(_model.version), _model.nodes.size(), _model.meshes.size(), _model.materials.size(),
                             triangles);
        if (_lods.empty())
            line += ", no levels of detail";
        else if (_lod < _lods.size())
            line += text::format(", level of detail %zu of %zu (%s)", _lod + 1, _lods.size(),
                                 _model.nodes[size_t(_lods[_lod])].name.c_str());
        else
            line += text::format(", all %zu levels of detail", _lods.size());
        line += text::format(", %zu hardpoints", hardpointCount);
        if (_textures.missing())
            line += text::format(", %zu textures not found", _textures.missing());
        if (_tree && !_order.empty())
            line += ", node " + _model.nodes[size_t(_order[_node].first)].name;
        finish(screen, line + how, true);
    }

    static constexpr float kOrigin[3] = {0, 0, 0};

    void changed() override {
        _loaded = false;
        _node = 0;
        _lod = 0;
    }

    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _model = M3dModel{};
        _textures.clear();
        std::vector<uint8_t> bytes;
        Error err = _data.files.read(_files[_index], bytes);
        if (!err)
            err = readM3d(bytes, _model);
        _error = err ? err.message : "";
        _world = placeNodes(_model);
        _lods.clear();
        const int geometry = m3dFindNode(_model, "geometry");
        if (geometry >= 0)
            for (const int c : m3dChildren(_model, geometry))
                if (text::equalsIgnoreCase(_model.nodes[size_t(c)].name.substr(0, 3), "lod"))
                    _lods.push_back(c);
        // The tree in order, each node after its parent, its depth with it.
        _order.clear();
        const auto walk = [&](auto &self, int n, int depth) -> void {
            if (depth > 64)
                return;
            _order.emplace_back(n, depth);
            for (const int c : m3dChildren(_model, n))
                self(self, c, depth + 1);
        };
        for (size_t n = 0; n < _model.nodes.size(); ++n)
            if (_model.nodes[n].parent < 0)
                walk(walk, int(n), 0);
    }

    // Whether a node is drawn at the level of detail chosen: it isn't under
    // another level's node.
    bool shownAtLod(int n) const {
        if (_lod >= _lods.size())
            return true;
        for (int at = n, steps = 0; at >= 0 && steps < 256; at = _model.nodes[size_t(at)].parent, ++steps)
            if (std::find(_lods.begin(), _lods.end(), at) != _lods.end())
                return at == _lods[_lod];
        return true;
    }

    void drawTree(Surface &screen, const soft3d::OrbitCamera &camera) const {
        fillRect(screen, 0, 0, kPanelW, kViewerH - kStatusH, {16, 16, 24});
        const int rows = (kViewerH - kStatusH - 2 * kGap) / kLine - 3;
        const size_t top = _node > size_t(rows / 2) ? _node - size_t(rows / 2) : 0;
        int y = kGap;
        for (size_t i = top; i < _order.size() && int(i - top) < rows; ++i, y += kLine) {
            const auto [n, depth] = _order[i];
            const M3dNode &node = _model.nodes[size_t(n)];
            drawLabel(screen, kGap + depth * 8, y, node.name + " (" + nodeTypeName(node.type) + ")",
                      i == _node       ? kSelected
                      : node.mesh >= 0 ? kText
                                       : kDim);
        }
        if (_order.empty())
            return;
        const M3dNode &node = _model.nodes[size_t(_order[_node].first)];
        const std::array<float, 3> at = _world[size_t(_order[_node].first)].apply(kOrigin);
        y = kViewerH - kStatusH - 3 * kLine;
        drawLabel(screen, kGap, y, text::format("at (%g, %g, %g)", double(at[0]), double(at[1]), double(at[2])), kText);
        std::string more;
        if (node.mesh >= 0) {
            const M3dMesh &m = _model.meshes[size_t(node.mesh)];
            more = text::format("%zu triangles, %zu groups", m3dTriangles(m), m.groups.size());
            if (!m.groups.empty() && !m.groups[0].textures.empty())
                more += ", " + m.groups[0].textures[kM3dDiffuse].name;
        } else if (!node.text.empty())
            more = node.text;
        drawLabel(screen, kGap, y + kLine, more, kText);
        drawMark(screen, camera, toView(at), kSelected, true);
    }

    const ViewerData &_data;
    std::vector<std::string> _files;
    TextureCache _textures;
    bool _loaded = false;
    M3dModel _model;
    std::string _error;
    std::vector<Xform> _world;
    std::vector<int> _lods;
    std::vector<std::pair<int, int>> _order; // node, depth
    size_t _lod = 0;
    size_t _node = 0;
    bool _marks = true;
    bool _tree = false;
    bool _textured = true;
    Orbit _orbit;
    GpuModel _gpu;
    gfx::Renderer3D *_gpuRenderer = nullptr;
    std::array<size_t, 3> _gpuBuilt{}; // the item, level of detail and textures drawn
    std::string _gpuError;
    GraphicsDetail _detail = GraphicsDetail::kLow;
};

// A chunk file's material file: the geometry of `<name><n>.m3d` (0x558f44)
// is its name less the fewest digits that leave one that's there.
std::optional<std::string> chunkMaterialOf(const std::string &stem, const std::set<std::string> &stems) {
    for (size_t end = stem.size(); end > 0 && stem[end - 1] >= '0' && stem[end - 1] <= '9';) {
        --end;
        if (stems.count(stem.substr(0, end)))
            return stem.substr(0, end);
    }
    return std::nullopt;
}

std::string stemOf(std::string_view path) {
    std::string name(leafName(path));
    const size_t dot = name.rfind('.');
    return text::toLower(dot == std::string::npos ? name : name.substr(0, dot));
}

/**
 * The chunk database's geometry files (M3D/chunks/), each chunk a piece of
 * a ship broken apart, drawn with its material file's textures: a group's
 * index past them, or -1, untextured. Left/Right, the view's keys as the
 * models'.
 */
class ChunkPage : public ListPage {
public:
    explicit ChunkPage(const ViewerData &data) : _data(data), _textures(data.files, kModelTexture) {
        std::vector<std::string> chunks;
        std::set<std::string> stems;
        for (const std::string &f : data.filesEnding(".m3d", "M3D/chunks/")) {
            chunks.push_back(f);
            stems.insert(stemOf(f));
        }
        for (const std::string &f : chunks)
            if (const std::optional<std::string> material = chunkMaterialOf(stemOf(f), stems))
                for (const std::string &m : chunks)
                    if (stemOf(m) == *material) {
                        _files.emplace_back(f, m);
                        break;
                    }
    }

    const char *name() const override { return "Chunks"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override {
        return "Left/Right, A/D W/S: turn, +/-: nearer, T: textures, G: Graphics Detail";
    }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        if (_orbit.handleKey(pressed))
            return true;
        if (pressed == 't')
            _textured = !_textured;
        else if (pressed == 'g')
            _detail = GraphicsDetail((size_t(_detail) + 1) % kGraphicsDetailCount);
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        std::optional<soft3d::OrbitCamera> camera = layout(screen);
        if (!camera)
            return;
        MeshDrawer drawer(screen, *camera, _textures);
        const Xform none;
        for (const M3dChunk &c : _geometry.chunks) {
            std::vector<const image::Image *> textures;
            for (const M3dFaceGroup &g : c.mesh.groups) {
                const M3dChunkMaterial *m = _textured ? materialOf(g) : nullptr;
                const bool named = m && !m->textures.empty() && !m->textures[kM3dDiffuse].name.empty();
                textures.push_back(named ? _textures.find(m->textures[kM3dDiffuse].name) : nullptr);
            }
            drawer.drawMesh(c.mesh, none, &textures);
        }
        describe(screen, drawer.triangles, "");
    }

    void setDetail(GraphicsDetail detail) override { _detail = detail; }
    const GpuStats *gpuStats() const override { return &_gpu.stats(); }

    // Each chunk's groups through the effects, as the models' are: the
    // effect by the material's textures as 0x592e60 picks a model's
    // (inferred for chunks), blended by its effect's name.
    bool drawGpu(gfx::Renderer3D &renderer, Surface &overlay) override {
        std::fill(overlay.pixels.begin(), overlay.pixels.end(), uint8_t(0));
        std::optional<soft3d::OrbitCamera> camera = layout(overlay);
        if (!camera) {
            renderer.beginFrame(gfx::identity(), {0, 0, 0}, kBackground);
            renderer.endFrame(&overlay);
            return true;
        }
        const std::array<size_t, 2> built = {_index, size_t(_textured)};
        if (_gpuRenderer != &renderer || built != _gpuBuilt) {
            _gpuRenderer = &renderer;
            _gpuBuilt = built;
            _gpuError.clear();
            if (Error err = _gpu.begin(renderer, _textures))
                _gpuError = err.message;
            // M3dNode::transform's layout: the axes, then the place.
            static constexpr float kIdentity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
            for (const M3dChunk &c : _geometry.chunks) {
                M3dMesh mesh = c.mesh;
                std::vector<std::array<std::string, 5>> names(mesh.groups.size());
                for (size_t gi = 0; gi < mesh.groups.size(); ++gi) {
                    const M3dChunkMaterial *m = materialOf(mesh.groups[gi]);
                    if (!m)
                        continue;
                    mesh.groups[gi].effect = m->effect;
                    for (size_t t = 0; t < m->textures.size() && t < 5 && _textured; ++t)
                        names[gi][t] = m->textures[t].name;
                }
                _gpu.addMesh(mesh, kIdentity, nullptr, names);
            }
        }
        _gpu.setDetail(_detail);
        GpuView view = gpuView(*camera, _centre, _radius);
        std::string effects;
        for (const auto &[name, groups] : _gpu.effectCounts())
            effects += text::format("%s%s %zu", effects.empty() ? "" : ", ", name.c_str(), groups);
        describe(overlay, _gpu.triangles(),
                 text::format(", on the GPU through %s's effects%s (%s)", graphicsDetailName(_detail),
                              _gpu.programs() ? "" : " as the built-in drawing has them",
                              effects.empty() ? "none" : effects.c_str()) +
                     (_gpuError.empty() ? "" : ", " + _gpuError));
        _gpu.draw(view, kBackground, &overlay);
        return true;
    }

    void leave() override {
        _gpu.clear();
        _gpuRenderer = nullptr;
    }

private:
    void changed() override { _loaded = false; }

    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _geometry = M3dChunkFile{};
        _materials = M3dChunkFile{};
        _textures.clear();
        std::vector<uint8_t> bytes;
        Error err = _data.files.read(_files[_index].first, bytes);
        if (!err)
            err = readM3dChunkFile(bytes, true, _geometry);
        if (!err) {
            err = _data.files.read(_files[_index].second, bytes);
            if (!err)
                err = readM3dChunkFile(bytes, false, _materials);
            if (err)
                err = Error::fail("its material file: " + err.message);
        }
        _error = err ? err.message : "";
    }

    // A group's material: null for the program's default (-1) and for an
    // index past the file's.
    const M3dChunkMaterial *materialOf(const M3dFaceGroup &g) const {
        if (g.chunkMaterial < 0 || size_t(g.chunkMaterial) >= _materials.materials.size())
            return nullptr;
        return &_materials.materials[size_t(g.chunkMaterial)];
    }

    // The camera on the chunks; nothing, with the status drawn, when the
    // file can't be read.
    std::optional<soft3d::OrbitCamera> layout(Surface &screen) {
        load();
        if (!_error.empty()) {
            finish(screen, place(_files[_index].first) + "  " + _error, false);
            return std::nullopt;
        }
        std::vector<soft3d::Vec> points;
        const Xform none;
        for (const M3dChunk &c : _geometry.chunks)
            addPoints(c.mesh, none, points);
        _radius = 1;
        bounds(points, _centre, _radius);
        return _orbit.camera(_centre, _radius);
    }

    // The materials listed, and the status line.
    void describe(Surface &screen, size_t triangles, const std::string &how) {
        const auto &[path, materialPath] = _files[_index];
        size_t untextured = 0;
        for (const M3dChunk &c : _geometry.chunks)
            for (const M3dFaceGroup &g : c.mesh.groups)
                untextured += !materialOf(g);
        int y = kGap;
        drawLabel(screen, kGap, y, "materials (" + materialPath + "):", kText);
        for (size_t i = 0; i < _materials.materials.size() && y < kViewerH / 2; ++i) {
            y += kLine;
            const M3dChunkMaterial &m = _materials.materials[i];
            drawLabel(screen, kGap, y,
                      text::format("%zu %s, %s", i, m.name.c_str(), m.effect.c_str()) +
                          (m.textures.empty() ? "" : ", " + m.textures[kM3dDiffuse].name),
                      kDim);
        }
        std::string line = place(path);
        line +=
            text::format("  chunk geometry %g, %zu chunks, %zu triangles drawn; %zu materials",
                         double(_geometry.version), _geometry.chunks.size(), triangles, _materials.materials.size());
        if (untextured)
            line += text::format(", %zu groups by the default or another file's material", untextured);
        finish(screen, line + how, true);
    }

    const ViewerData &_data;
    std::vector<std::pair<std::string, std::string>> _files; // geometry, its material file
    TextureCache _textures;
    bool _loaded = false;
    M3dChunkFile _geometry;
    M3dChunkFile _materials;
    std::string _error;
    bool _textured = true;
    Orbit _orbit;
    soft3d::Vec _centre;
    float _radius = 1;
    GraphicsDetail _detail = GraphicsDetail::kLow;
    GpuModel _gpu;
    gfx::Renderer3D *_gpuRenderer = nullptr;
    std::array<size_t, 2> _gpuBuilt{}; // the item and textures drawn
    std::string _gpuError;
};

} // namespace

std::unique_ptr<Page> makeModelPage(const ViewerData &data) {
    return std::make_unique<ModelPage>(data);
}

std::unique_ptr<Page> makeChunkPage(const ViewerData &data) {
    return std::make_unique<ChunkPage>(data);
}

} // namespace reluva::stlegacy
