// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Retained Mode's drawing, through Direct3D's fixed-function pipeline, and
// picking.

#include "emulation/x86/directx/retained.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace reluva::x86::rm {

namespace {

// D3DRMLIGHTTYPE.
enum : uint32_t { kLightAmbient = 0, kLightPoint = 1, kLightSpot = 2, kLightDirectional = 3, kLightParallelPoint = 4 };
// D3DRMRENDERQUALITY's parts.
constexpr uint32_t kShadeMask = 0x7;
constexpr uint32_t kLightOn = 0x8; // D3DRMLIGHT_ON
// D3DRMMATERIALMODE.
constexpr uint32_t kMaterialFromParent = 1;
constexpr uint32_t kMaterialFromFrame = 2;
// D3DRMRENDERMODE's sorted transparency.
constexpr uint32_t kRenderSortedTransparency = 0x2;
// The device's render states and texture stage states used here
// (DirectX 5's and 7's numbers).
enum : uint32_t {
    kRsZEnable = 7,
    kRsShadeMode = 9,
    kRsZWriteEnable = 14,
    kRsSrcBlend = 19,
    kRsDestBlend = 20,
    kRsCullMode = 22,
    kRsZFunc = 23,
    kRsDitherEnable = 26,
    kRsAlphaBlendEnable = 27,
    kRsSpecularEnable = 29,
    kRsColorKeyEnable = 41,
    kRsLighting = 137,
    kRsAmbient = 139,
    kRsColorVertex = 141,
    kRsNormalizeNormals = 143,
    kRsDiffuseMaterialSource = 145,
    kRsAmbientMaterialSource = 147,
    kRsFogEnable = 28,
    kRsFogColor = 34,
    kRsFogTableMode = 35,
    kRsFogStart = 36,
    kRsFogEnd = 37,
    kRsFogDensity = 38,
    kRsRangeFogEnable = 48,
    kRsFogVertexMode = 140,
};
enum : uint32_t {
    kTssColorOp = 1,
    kTssColorArg1 = 2,
    kTssColorArg2 = 3,
    kTssAlphaOp = 4,
    kTssAlphaArg1 = 5,
    kTssAlphaArg2 = 6,
    kTssAddressU = 13,
    kTssAddressV = 14,
    kTssMagFilter = 16,
    kTssMinFilter = 17,
    kTssMipFilter = 18
};
// How each D3DRMTEXTUREQUALITY filters: a level's texels (point 1, linear
// 2), and between mip levels (none 1, point 2, linear 3).
struct TextureFilter {
    uint32_t texel;
    uint32_t level;
};
constexpr TextureFilter kTextureFilters[] = {{1, 1}, {2, 1}, {1, 2}, {1, 3}, {2, 2}, {2, 3}};
// A mesh's vertex as Direct3D takes it (D3DFVF_XYZ | NORMAL | DIFFUSE |
// TEX1): its position, normal, the group's colour (for when it's unlit) and
// its texture coordinates.
constexpr uint32_t kRmVertexFvf = 0x152;

// D3DRMFILLMODE: points 0, then these.
constexpr uint32_t kFillMask = 0x1c0;
constexpr uint32_t kFillWireframe = 0x40;
constexpr uint32_t kFillSolid = 0x80;

// Each part of a quality, shading, lighting and filling, the lower of two's.
uint32_t lowest(uint32_t a, uint32_t b) {
    uint32_t r = 0;
    for (const uint32_t part : {kShadeMask, 0x38u, kFillMask})
        r |= std::min(a & part, b & part);
    return r;
}

// What's drawn of a visual, if it's a kind of mesh.
Mesh *meshOf(const std::shared_ptr<ComObject> &visual, bool flat) {
    auto *o = dynamic_cast<RmObject *>(visual.get());
    return o ? o->mesh(flat) : nullptr;
}

// Whether a face is seen from its front: its vertices clockwise there.
bool facesCamera(const Mesh::Group &g, const std::vector<uint32_t> &face, const Matrix &world, const Matrix &view,
                 uint32_t projection) {
    const Matrix toCamera = multiply(world, view);
    Vector at[3];
    for (size_t i = 0; i < 3; ++i)
        at[i] = transformPoint(g.vertices[face[i]].position, toCamera);
    const Vector n = cross({at[1][0] - at[0][0], at[1][1] - at[0][1], at[1][2] - at[0][2]},
                           {at[2][0] - at[0][0], at[2][1] - at[0][1], at[2][2] - at[0][2]});
    const bool orthographic = projection == 1 || projection == 3;
    return (orthographic ? n[2] : dot(n, at[0])) < 0;
}

dx::Color colorOf(uint32_t argb) {
    return {float((argb >> 16) & 0xff) / 255.0f, float((argb >> 8) & 0xff) / 255.0f, float(argb & 0xff) / 255.0f,
            float(argb >> 24) / 255.0f};
}

} // namespace

bool outside(const Box &box, const Matrix &m) {
    int beyond[6] = {};
    for (int i = 0; i < 8; ++i) {
        const Vector q{(i & 1) ? box.high[0] : box.low[0], (i & 2) ? box.high[1] : box.low[1],
                       (i & 4) ? box.high[2] : box.low[2]};
        const float cx = q[0] * m[0] + q[1] * m[4] + q[2] * m[8] + m[12];
        const float cy = q[0] * m[1] + q[1] * m[5] + q[2] * m[9] + m[13];
        const float cz = q[0] * m[2] + q[1] * m[6] + q[2] * m[10] + m[14];
        const float cw = q[0] * m[3] + q[1] * m[7] + q[2] * m[11] + m[15];
        beyond[0] += cx < -cw;
        beyond[1] += cx > cw;
        beyond[2] += cy < -cw;
        beyond[3] += cy > cw;
        beyond[4] += cz < 0;
        beyond[5] += cz > cw;
    }
    return std::any_of(std::begin(beyond), std::end(beyond), [](int n) { return n == 8; });
}

std::vector<Placed> place(Frame &root, const Matrix &world, const Matrix *view) {
    std::vector<Placed> placed;
    std::vector<Placed> todo{{&root, world, {&root}}};
    while (!todo.empty() && placed.size() < 65536) { // a frame its own visual stops at the limit
        Placed p = std::move(todo.back());
        todo.pop_back();
        if (view && p.frame->boxEnabled && p.frame->box) {
            const Box &box = *p.frame->box;
            // A box of nothing "completely prevents a frame from being rendered".
            if ((box.low == Vector{} && box.high == Vector{}) || outside(box, multiply(p.world, *view)))
                continue;
        }
        std::vector<Frame *> next;
        for (const auto &v : p.frame->visuals)
            if (auto *vf = dynamic_cast<Frame *>(v.get()))
                next.push_back(vf);
        for (const auto &child : p.frame->children)
            next.push_back(child.get());
        for (auto it = next.rbegin(); it != next.rend(); ++it) { // the stack's last out first
            std::vector<Frame *> path = p.path;
            path.push_back(*it);
            todo.push_back({*it, multiply((*it)->transform, p.world), std::move(path)});
        }
        placed.push_back(std::move(p));
    }
    return placed;
}

void Viewport::render(Frame &root) {
    if (!device || !device->d3d || !camera || width <= 0 || height <= 0)
        return;
    dx::Device &d = *device->d3d;
    const auto savedStates = d.renderStates;
    const auto savedStages = d.stageStates;
    const auto savedTexture = d.textures[0];
    const auto savedTransforms = d.transforms;
    const auto savedLights = d.lights;
    const dx::Material savedMaterial = d.material;
    const dx::Viewport savedViewport = d.viewport;

    d.viewport = {x, y, width, height, 0, 1};
    d.transforms[2] = view();
    d.transforms[3] = projectionMatrix();
    const Matrix viewProjection = multiply(d.transforms[2], d.transforms[3]);

    const std::vector<Placed> placed = place(root, root.world(), &viewProjection);

    // The lights: ambient ones added together, the others Direct3D's. A
    // light's attenuation never makes it brighter, and its range is a
    // spotlight's alone (as the documentation says). A parallel point
    // light lights each mesh from where it is, in one direction across it:
    // a directional light aimed at the mesh's middle as it's drawn.
    d.lights.clear();
    dx::Color ambient;
    uint32_t lightIndex = 0;
    struct ParallelPoint {
        uint32_t index;
        Vector at;
    };
    std::vector<ParallelPoint> parallelPoints;
    std::map<const Light *, std::pair<Vector, Vector>> lit; // where each light is, and which way it faces
    for (const Placed &p : placed)
        for (const auto &o : p.frame->lights) {
            const auto *l = dynamic_cast<Light *>(o.get());
            if (!l)
                continue;
            const dx::Color color = colorOf(l->color);
            if (l->type == kLightAmbient) {
                ambient.r += color.r, ambient.g += color.g, ambient.b += color.b;
                continue;
            }
            dx::Light dl;
            dl.type = l->type == kLightDirectional || l->type == kLightParallelPoint ? 3
                      : l->type == kLightSpot                                        ? 2
                                                                                     : 1;
            dl.diffuse = color;
            dl.specular = color;
            const Vector at = transformPoint({0, 0, 0}, p.world);
            const Vector dir = normalized(transformDirection(p.frame->axes()[0], p.world)); // where its frame faces
            std::copy(at.begin(), at.end(), dl.position);
            std::copy(dir.begin(), dir.end(), dl.direction);
            lit[l] = {at, dir};
            dl.range = l->type == kLightSpot ? l->range : 0;
            dl.attenuationAtMostOne = true;
            if (l->type == kLightParallelPoint)
                parallelPoints.push_back({lightIndex, at});
            dl.att0 = l->constant;
            dl.att1 = l->linear;
            dl.att2 = l->quadratic;
            dl.theta = 2 * l->umbra; // umbra and penumbra as half angles (inferred)
            dl.phi = 2 * l->penumbra;
            dl.falloff = 1;
            dl.enabled = true;
            d.lights[lightIndex++] = dl;
        }
    auto clamp1 = [](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    d.renderStates[kRsAmbient] = 0xff000000u | clamp1(ambient.r) << 16 | clamp1(ambient.g) << 8 | clamp1(ambient.b);
    d.lightsAtMostWhite = true;
    d.renderStates[kRsDitherEnable] = device->dither ? 1 : 0; // SetDither's, on unless the program turns it off
    d.renderStates[kRsZEnable] = d.depth ? 1 : 0;
    d.renderStates[kRsZWriteEnable] = d.depth ? 1 : 0;
    d.renderStates[kRsZFunc] = 4;    // D3DCMP_LESSEQUAL
    d.renderStates[kRsCullMode] = 3; // a face's front is clockwise, as Direct3D's
    d.renderStates[kRsColorVertex] = 0;
    d.renderStates[kRsNormalizeNormals] = 1; // a scaled frame's normals, lit as unit ones
    d.renderStates[kRsColorKeyEnable] = 0;
    // The scene's fog, by the camera's distance along its view, worked out
    // at each vertex: linear, exponential or exponential squared
    // (D3DRMFOGMODE), as Direct3D's 3, 1 and 2.
    const Frame &scene = *camera->scene();
    d.renderStates[kRsFogEnable] = scene.fogEnable ? 1 : 0;
    d.renderStates[kRsFogColor] = scene.fogColor;
    d.renderStates[kRsFogTableMode] = 0;
    d.renderStates[kRsFogVertexMode] = scene.fogMode == 1 ? 1 : scene.fogMode == 2 ? 2 : 3;
    d.renderStates[kRsFogStart] = bits(scene.fogStart);
    d.renderStates[kRsFogEnd] = bits(scene.fogEnd);
    d.renderStates[kRsFogDensity] = bits(scene.fogDensity);
    d.renderStates[kRsRangeFogEnable] = 0;

    // With sorted transparency (D3DRMRENDERMODE_SORTEDTRANSPARENCY), the
    // translucent groups are drawn after the rest, farthest first, writing
    // no depth (inferred); else each where it comes.
    const bool sorted = (device->renderMode & kRenderSortedTransparency) != 0;
    struct Later {
        const Placed *p;
        Mesh *mesh;
        const Mesh::Group *g;
        float depth;
    };
    std::vector<Later> later;
    // The parallel point lights aimed at a mesh's middle, in the world.
    auto aim = [&](const Placed &p, Mesh &mesh) {
        if (parallelPoints.empty() || !mesh.bounds())
            return;
        const Box &box = *mesh.bounds();
        const Vector middle = transformPoint(
            {(box.low[0] + box.high[0]) / 2, (box.low[1] + box.high[1]) / 2, (box.low[2] + box.high[2]) / 2}, p.world);
        for (const ParallelPoint &pp : parallelPoints) {
            const Vector dir = normalized({middle[0] - pp.at[0], middle[1] - pp.at[1], middle[2] - pp.at[2]});
            std::copy(dir.begin(), dir.end(), d.lights[pp.index].direction);
        }
    };
    // Where a group's colour and texture come from (D3DRMMATERIALMODE): its
    // own (FROMMESH), its frame's (FROMFRAME), or as its frame's parent
    // has them (FROMPARENT), up to a frame that says. A frame's texture is
    // the group's under FROMFRAME, and else only where the group has none
    // (inferred: the documentation doesn't say when it's used).
    struct Source {
        uint32_t color;
        Texture *texture;
        uint32_t wraps;    // the texture's topology: kMapWrapU and kMapWrapV
        bool vertexColors; // the vertices' colours, not `color`
    };
    auto sourceOf = [](const Frame &frame, const Mesh::Group &g) {
        const Frame *from = &frame;
        for (int up = 0; from && from->materialMode == kMaterialFromParent && up < 256; ++up)
            from = from->parent.lock().get();
        const bool all = from && from->materialMode == kMaterialFromFrame;
        const Frame *textured = all ? (from->texture ? from : nullptr) : g.texture ? nullptr : &frame;
        Source source;
        source.color = all ? from->color : g.color;
        source.texture = textured ? textured->texture.get() : g.texture.get();
        source.wraps = textured ? (textured->wrapU ? kMapWrapU : 0) | (textured->wrapV ? kMapWrapV : 0)
                                : g.mapping & (kMapWrapU | kMapWrapV);
        source.vertexColors = !all && g.vertexColors;
        return source;
    };
    std::vector<uint8_t> vertices;
    std::vector<uint32_t> indices;
    auto drawGroup = [&](const Placed &p, const Mesh::Group &g, bool lowered) {
        // A mesh's own, whatever the device's ("Mesh objects ignore the device's quality settings").
        const uint32_t quality = lowered ? lowest(g.quality, device->quality) : g.quality;
        const Source source = sourceOf(*p.frame, g);
        const uint32_t argb = source.color;
        const dx::Color color = colorOf(argb);
        dx::Material mat;
        mat.diffuse = color;
        mat.ambient = color;
        if (g.material) {
            mat.power = g.material->power;
            mat.specular = {g.material->specular[0], g.material->specular[1], g.material->specular[2], 1};
            mat.emissive = {g.material->emissive[0], g.material->emissive[1], g.material->emissive[2], 1};
        }
        d.material = mat;
        d.renderStates[kRsLighting] = (quality & kLightOn) ? 1 : 0;
        d.renderStates[kRsSpecularEnable] = g.material && mat.power > 0 ? 1 : 0;
        d.renderStates[kRsShadeMode] = (quality & kShadeMask) == 0 ? 1 : 2; // flat, else Gouraud
        d.renderStates[kRsColorVertex] = source.vertexColors ? 1 : 0;
        d.renderStates[kRsDiffuseMaterialSource] = 1; // D3DMCS_COLOR1
        d.renderStates[kRsAmbientMaterialSource] = 1;
        const bool translucent = source.vertexColors
                                     ? std::any_of(g.vertices.begin(), g.vertices.end(),
                                                   [](const Mesh::Vertex &v) { return (v.color >> 24) < 0xff; })
                                     : color.a < 1;
        d.renderStates[kRsAlphaBlendEnable] = translucent ? 1 : 0;
        d.renderStates[kRsSrcBlend] = 5;  // D3DBLEND_SRCALPHA
        d.renderStates[kRsDestBlend] = 6; // D3DBLEND_INVSRCALPHA

        auto &stage = d.stageStates[0];
        std::shared_ptr<dx::Surface> surface = source.texture ? source.texture->drawn() : nullptr;
        d.textures[0] = surface;
        stage[kTssColorOp] = surface ? 4 : 2;   // MODULATE the texture and the colour, or the colour
        stage[kTssColorArg1] = surface ? 2 : 0; // D3DTA_TEXTURE, D3DTA_DIFFUSE
        stage[kTssColorArg2] = 0;
        stage[kTssAlphaOp] = surface ? 4 : 2;
        stage[kTssAlphaArg1] = surface ? 2 : 0;
        stage[kTssAlphaArg2] = 0;
        stage[kTssAddressU] = 1; // D3DTADDRESS_WRAP
        stage[kTssAddressV] = 1;
        const TextureFilter &filter = kTextureFilters[std::min<size_t>(device->textureQuality, 5)];
        stage[kTssMagFilter] = filter.texel;
        stage[kTssMinFilter] = filter.texel;
        stage[kTssMipFilter] = filter.level;
        d.stageStates[1][kTssColorOp] = 1; // D3DTOP_DISABLE
        d.stageStates[1][kTssAlphaOp] = 1;

        vertices.clear();
        indices.clear();
        auto put = [&](const Mesh::Vertex &v, float u, float w) {
            const size_t at = vertices.size();
            vertices.resize(at + 36);
            uint8_t *o = vertices.data() + at;
            const uint32_t vertexColor = source.vertexColors ? v.color : argb;
            std::memcpy(o, v.position.data(), 12);
            std::memcpy(o + 12, v.normal.data(), 12);
            std::memcpy(o + 24, &vertexColor, 4);
            std::memcpy(o + 28, &u, 4);
            std::memcpy(o + 32, &w, 4);
        };
        for (const Mesh::Vertex &v : g.vertices)
            put(v, v.u, v.v);
        const uint32_t fill = quality & kFillMask;
        const bool wraps = source.texture && source.wraps && fill >= kFillSolid;
        size_t triangles = 0;
        for (const auto &face : g.faces) {
            if (face.size() < 3 ||
                std::any_of(face.begin(), face.end(), [&](uint32_t i) { return i >= g.vertices.size(); }))
                continue;
            triangles += face.size() - 2;
            if (fill < kFillSolid) { // its corners, or its edges, where it faces the camera
                if (!facesCamera(g, face, p.world, d.transforms[2], projection))
                    continue;
                for (size_t i = 0; i < face.size(); ++i) {
                    indices.push_back(face[i]);
                    if (fill == kFillWireframe)
                        indices.push_back(face[(i + 1) % face.size()]);
                }
                continue;
            }
            std::vector<uint32_t> corners = face;
            if (wraps)
                // Its vertices apart from its neighbours', their coordinates
                // the shorter way round from its first's.
                for (uint32_t &i : corners) {
                    const Mesh::Vertex &v = g.vertices[i];
                    const Mesh::Vertex &first = g.vertices[face[0]];
                    i = uint32_t(vertices.size() / 36);
                    put(v, (source.wraps & kMapWrapU) ? v.u + std::round(first.u - v.u) : v.u,
                        (source.wraps & kMapWrapV) ? v.v + std::round(first.v - v.v) : v.v);
                }
            for (size_t i = 1; i + 1 < corners.size(); ++i) // a fan
                indices.insert(indices.end(), {corners[0], corners[i], corners[i + 1]});
        }
        if (!indices.empty())
            d.drawVertices(fill >= kFillSolid       ? 4
                           : fill == kFillWireframe ? 2
                                                    : 1,
                           kRmVertexFvf, vertices.data(), 36, uint32_t(vertices.size() / 36), &indices);
        device->trianglesDrawn += uint32_t(triangles);
    };
    const bool flat = (device->quality & kShadeMask) == 0;
    // A shadow, black and unlit (inferred), its faces seen from either side.
    auto drawShadow = [&](const Shadow &shadow, const Matrix &world, const Vector &at, const Vector &facing) {
        const bool directional = shadow.light->type == kLightDirectional;
        Mesh::Group g;
        g.color = 0xff000000;
        g.quality = kFillSolid;
        auto cast = [&](RmObject &visual, const Matrix &place) {
            if (const Mesh *mesh = visual.mesh(flat))
                shadow.cast(*mesh, place, directional ? facing : at, directional, g);
        };
        if (auto *frame = dynamic_cast<Frame *>(shadow.visual.get())) {
            for (const Placed &p : place(*frame, frame->world()))
                for (const auto &v : p.frame->visuals)
                    if (auto *o = dynamic_cast<RmObject *>(v.get()); o && o->mesh(flat))
                        cast(*o, p.world);
        } else {
            cast(*shadow.visual, world);
        }
        if (g.faces.empty())
            return;
        // Brought a little nearer the camera, along the line to it, so that
        // the surface it lies on doesn't show through.
        const Vector eye = transformPoint({0, 0, 0}, camera->world());
        for (Mesh::Vertex &v : g.vertices)
            for (size_t k = 0; k < 3; ++k)
                v.position[k] += (eye[k] - v.position[k]) * 0.002f;
        Frame plain;
        d.transforms[1] = identity();
        d.renderStates[kRsCullMode] = 1; // D3DCULL_NONE
        drawGroup({&plain, identity(), {}}, g, false);
        d.renderStates[kRsCullMode] = 3;
    };
    // A user visual: the program asked whether it can be seen, and then to
    // draw it, its frame's transform set; the states it leaves put back.
    auto drawUser = [&](const std::shared_ptr<UserVisual> &user) {
        auto tell = [&](uint32_t reason) {
            return s->callWith(user->function, user, s->interfaces.userVisual,
                               {user->argument, reason, s->com.pointer(device, s->interfaces.device),
                                s->com.pointer(shared_from_this(), s->interfaces.viewport)});
        };
        const auto states = d.renderStates;
        const auto stages = d.stageStates;
        const auto texture = d.textures[0];
        const auto transforms = d.transforms;
        const auto lights = d.lights;
        const dx::Viewport viewport = d.viewport;
        if (user->function && tell(0)) // D3DRMUSERVISUAL_CANSEE
            tell(1);                   // D3DRMUSERVISUAL_RENDER
        d.renderStates = states;
        d.stageStates = stages;
        d.textures[0] = texture;
        d.transforms = transforms;
        d.lights = lights;
        d.viewport = viewport;
    };
    for (const Placed &p : placed)
        for (const auto &v : p.frame->visuals) {
            if (const auto *shadow = dynamic_cast<Shadow *>(v.get()); shadow && shadow->light && shadow->visual) {
                const auto light = lit.find(shadow->light.get());
                if (light != lit.end())
                    drawShadow(*shadow, p.world, light->second.first, light->second.second);
                continue;
            }
            if (const auto user = std::dynamic_pointer_cast<UserVisual>(v)) {
                d.transforms[1] = p.world;
                drawUser(user);
                continue;
            }
            Mesh *mesh = meshOf(v, flat);
            if (!mesh || !mesh->bounds() || outside(*mesh->bounds(), multiply(p.world, viewProjection)))
                continue;
            aim(p, *mesh);
            for (const Mesh::Group &g : mesh->groups) {
                if (g.vertices.empty() || g.faces.empty())
                    continue;
                const uint32_t argb = sourceOf(*p.frame, g).color;
                if (sorted && (argb >> 24) < 0xff) {
                    // Its depth: its first vertex's, in the camera's terms.
                    const Vector at = transformPoint(g.vertices[0].position, multiply(p.world, d.transforms[2]));
                    later.push_back({&p, mesh, &g, at[2]});
                    continue;
                }
                d.transforms[1] = p.world;
                drawGroup(p, g, mesh->deviceQuality);
            }
        }
    std::stable_sort(later.begin(), later.end(), [](const Later &a, const Later &b) { return a.depth > b.depth; });
    if (!later.empty())
        d.renderStates[kRsZWriteEnable] = 0;
    for (const Later &l : later) {
        aim(*l.p, *l.mesh);
        d.transforms[1] = l.p->world;
        drawGroup(*l.p, *l.g, l.mesh->deviceQuality);
    }
    // Decals: textures as visuals, drawn after the rest.
    for (const Placed &p : placed)
        for (const auto &v : p.frame->visuals)
            if (auto *texture = dynamic_cast<Texture *>(v.get()))
                drawDecal(d, *texture, p.world, viewProjection);

    d.renderStates = savedStates;
    d.stageStates = savedStages;
    d.textures[0] = savedTexture;
    d.transforms = savedTransforms;
    d.lights = savedLights;
    d.material = savedMaterial;
    d.viewport = savedViewport;
}

// A decal: its texture drawn into a rectangle aligned with the viewport,
// its origin (a point of the texture, from its top-left corner) at its
// frame's position; its size the decal's, in model units at that depth
// (D3DRMTexture::SetDecalScale), or, not scaled, the texture's own in
// pixels (inferred); in front of what's nearer, and written into the Z
// buffer (inferred); the transparent colour, if it has one, left out.
void Viewport::drawDecal(dx::Device &d, Texture &texture, const Matrix &world, const Matrix &viewProjection) const {
    const std::shared_ptr<dx::Surface> &surface = texture.surface;
    if (!surface || !d.target || surface->d.width <= 0 || surface->d.height <= 0)
        return;
    const Matrix all = multiply(world, viewProjection);
    const float cx = all[12];
    const float cy = all[13];
    const float cz = all[14];
    const float cw = all[15];
    if (cw <= 0 || cz < 0 || cz > cw)
        return;
    const float sx = float(x) + (cx / cw + 1) * float(width) / 2;
    const float sy = float(y) + (1 - cy / cw) * float(height) / 2;
    const float depth = cz / cw;
    const int tw = surface->d.width;
    const int th = surface->d.height;
    float rw = float(tw);
    float rh = float(th);
    if (texture.decalScale) {
        const Matrix proj = projectionMatrix();
        rw = texture.decalWidth * proj[0] * float(width) / 2 / cw;
        rh = texture.decalHeight * proj[5] * float(height) / 2 / cw;
    }
    if (rw <= 0 || rh <= 0)
        return;
    const float left = sx - float(texture.decalOriginX) * rw / float(tw);
    const float top = sy - float(texture.decalOriginY) * rh / float(th);
    d.finishDraws();
    dx::Surface &target = *d.target;
    dx::Surface *zbuffer = d.depth.get();
    const uint32_t zMask = zbuffer ? (zbuffer->d.format.g ? zbuffer->d.format.g : 0xffff) : 0;
    const uint32_t z = uint32_t(double(std::clamp(depth, 0.0f, 1.0f)) * zMask + 0.5);
    const int x0 = std::max({int(std::floor(left)), x, 0});
    const int y0 = std::max({int(std::floor(top)), y, 0});
    const int x1 = std::min({int(std::ceil(left + rw)), x + width, target.d.width});
    const int y1 = std::min({int(std::ceil(top + rh)), y + height, target.d.height});
    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px) {
            const int u = int((float(px) + 0.5f - left) / rw * float(tw));
            const int v = int((float(py) + 0.5f - top) / rh * float(th));
            if (u < 0 || v < 0 || u >= tw || v >= th)
                continue;
            const uint32_t argb = surface->argb(u, v);
            if (texture.decalTransparency && (argb & 0xffffff) == (texture.decalTransparentColor & 0xffffff))
                continue;
            if (zbuffer && px < zbuffer->d.width && py < zbuffer->d.height) {
                if (z > (zbuffer->pixel(px, py) & zMask))
                    continue;
                zbuffer->setPixel(px, py, z);
            }
            target.setPixel(px, py, d.targetValue(argb));
        }
    target.touched();
    if (zbuffer)
        zbuffer->touched();
}

std::vector<PickHit> Viewport::pick(int px, int py) {
    std::vector<PickHit> hits;
    if (!camera || width <= 0 || height <= 0 || px < x || py < y || px >= x + width || py >= y + height)
        return hits;
    const Matrix viewProjection = multiply(view(), projectionMatrix());
    // The point at a pixel's centre, as the rasterizer fills it.
    const float fx = float(px) + 0.5f;
    const float fy = float(py) + 0.5f;
    for (const Placed &p : place(*camera->scene(), camera->scene()->world(), &viewProjection))
        for (const auto &v : p.frame->visuals) {
            const Mesh *mesh = meshOf(v, false);
            if (!mesh)
                continue;
            const Matrix all = multiply(p.world, viewProjection);
            PickHit best;
            bool found = false;
            for (size_t gi = 0; gi < mesh->groups.size(); ++gi) {
                const Mesh::Group &g = mesh->groups[gi];
                // Each vertex on the screen, or none if it's behind the front plane.
                std::vector<std::optional<std::array<float, 3>>> screen(g.vertices.size());
                for (size_t i = 0; i < g.vertices.size(); ++i) {
                    const Vector &q = g.vertices[i].position;
                    const float cx = q[0] * all[0] + q[1] * all[4] + q[2] * all[8] + all[12];
                    const float cy = q[0] * all[1] + q[1] * all[5] + q[2] * all[9] + all[13];
                    const float cz = q[0] * all[2] + q[1] * all[6] + q[2] * all[10] + all[14];
                    const float cw = q[0] * all[3] + q[1] * all[7] + q[2] * all[11] + all[15];
                    if (cw <= 0 || cz < 0)
                        continue;
                    screen[i] = std::array<float, 3>{float(x) + (cx / cw + 1) * float(width) / 2,
                                                     float(y) + (1 - cy / cw) * float(height) / 2, cz / cw};
                }
                for (size_t fi = 0; fi < g.faces.size(); ++fi) {
                    const auto &face = g.faces[fi];
                    for (size_t k = 1; k + 1 < face.size(); ++k) {
                        const uint32_t ids[3] = {face[0], face[k], face[k + 1]};
                        if (ids[0] >= screen.size() || ids[1] >= screen.size() || ids[2] >= screen.size() ||
                            !screen[ids[0]] || !screen[ids[1]] || !screen[ids[2]])
                            continue;
                        const auto &a = *screen[ids[0]];
                        const auto &b = *screen[ids[1]];
                        const auto &cc = *screen[ids[2]];
                        const float area = (b[0] - a[0]) * (cc[1] - a[1]) - (b[1] - a[1]) * (cc[0] - a[0]);
                        if (area == 0)
                            continue;
                        // Barycentric weights; either winding is picked.
                        const float wa = ((b[0] - fx) * (cc[1] - fy) - (b[1] - fy) * (cc[0] - fx)) / area;
                        const float wb = ((cc[0] - fx) * (a[1] - fy) - (cc[1] - fy) * (a[0] - fx)) / area;
                        const float wc = 1 - wa - wb;
                        if (wa < 0 || wb < 0 || wc < 0)
                            continue;
                        const float z = wa * a[2] + wb * b[2] + wc * cc[2];
                        if (z > 1 || (found && z >= best.position[2]))
                            continue;
                        found = true;
                        best.face = uint32_t(fi);
                        best.group = int32_t(gi);
                        best.position[0] = fx;
                        best.position[1] = fy;
                        best.position[2] = z;
                    }
                }
            }
            if (!found)
                continue;
            best.visual = v;
            for (Frame *f : p.path)
                best.path.push_back(std::static_pointer_cast<Frame>(f->shared_from_this()));
            hits.push_back(std::move(best));
        }
    std::stable_sort(hits.begin(), hits.end(),
                     [](const PickHit &a, const PickHit &b) { return a.position[2] < b.position[2]; });
    return hits;
}

namespace {

// What a ray in the mesh's terms meets: its nearest face, either side.
std::optional<PickHit> rayMesh(const Mesh &mesh, const Vector &from, const Vector &along, uint32_t flags) {
    std::optional<PickHit> best;
    for (size_t gi = 0; gi < mesh.groups.size(); ++gi) {
        const Mesh::Group &g = mesh.groups[gi];
        for (size_t fi = 0; fi < g.faces.size(); ++fi) {
            const auto &face = g.faces[fi];
            for (size_t k = 1; k + 1 < face.size(); ++k) {
                const Mesh::Vertex *corner[3] = {&g.vertices[face[0]], &g.vertices[face[k]], &g.vertices[face[k + 1]]};
                Vector ab;
                Vector ac;
                Vector to;
                for (size_t i = 0; i < 3; ++i) {
                    ab[i] = corner[1]->position[i] - corner[0]->position[i];
                    ac[i] = corner[2]->position[i] - corner[0]->position[i];
                    to[i] = from[i] - corner[0]->position[i];
                }
                const Vector p = cross(along, ac);
                const float det = dot(ab, p);
                if (det == 0)
                    continue;
                const Vector q = cross(to, ab);
                const float wb = dot(to, p) / det;
                const float wc = dot(along, q) / det;
                const float t = dot(ac, q) / det;
                if (wb < 0 || wc < 0 || wb + wc > 1 || t < 0 || (best && t >= best->distance))
                    continue;
                const float weight[3] = {1 - wb - wc, wb, wc};
                const size_t nearest = size_t(std::max_element(weight, weight + 3) - weight);
                PickHit h;
                h.face = g.faceIds.empty() ? uint32_t(fi) : g.faceIds[fi];
                h.group = int32_t(gi);
                h.distance = t;
                // Each as asked: between the corners, or the nearest's.
                auto between = [&](uint32_t flag, auto part) {
                    if (!(flags & flag))
                        return part(*corner[nearest]);
                    float sum = 0;
                    for (size_t i = 0; i < 3; ++i)
                        sum += weight[i] * part(*corner[i]);
                    return sum;
                };
                h.u = between(4, [](const Mesh::Vertex &v) { return v.u; });
                h.v = between(4, [](const Mesh::Vertex &v) { return v.v; });
                for (size_t i = 0; i < 3; ++i)
                    h.normal[i] = between(0x10, [i](const Mesh::Vertex &v) { return v.normal[i]; });
                h.normal = normalized(h.normal);
                h.color = g.color;
                if (g.vertexColors) {
                    h.color = 0;
                    for (uint32_t shift = 0; shift < 32; shift += 8) {
                        const auto part = [shift](const Mesh::Vertex &v) { return float((v.color >> shift) & 0xff); };
                        h.color |= uint32_t(between(8, part) + 0.5f) << shift;
                    }
                }
                best = h;
            }
        }
    }
    return best;
}

// Where a ray enters a box; none if it misses it.
std::optional<float> rayBox(const Box &box, const Vector &from, const Vector &along) {
    float first = 0;
    float last = 1e30f;
    for (size_t k = 0; k < 3; ++k) {
        if (along[k] == 0) {
            if (from[k] < box.low[k] || from[k] > box.high[k])
                return std::nullopt;
            continue;
        }
        const float a = (box.low[k] - from[k]) / along[k];
        const float b = (box.high[k] - from[k]) / along[k];
        first = std::max(first, std::min(a, b));
        last = std::min(last, std::max(a, b));
    }
    return first <= last ? std::optional(first) : std::nullopt;
}

} // namespace

std::vector<PickHit> rayPick(Frame &root, const Matrix &reference, const Vector &from, const Vector &direction,
                             uint32_t flags) {
    std::vector<PickHit> hits;
    for (const Placed &p : place(root, root.world()))
        for (const auto &v : p.frame->visuals) {
            Mesh *mesh = meshOf(v, false);
            if (!mesh || !mesh->bounds())
                continue;
            // Distances along the ray are the same in its terms and the mesh's.
            const Matrix toMesh = multiply(reference, inverse(p.world));
            const Vector start = transformPoint(from, toMesh);
            const Vector along = transformDirection(direction, toMesh);
            const std::optional<float> entered = rayBox(*mesh->bounds(), start, along);
            if (!entered)
                continue;
            std::optional<PickHit> hit;
            if (flags & 1) { // D3DRMRAYPICK_ONLYBOUNDINGBOXES
                hit.emplace();
                hit->distance = *entered;
            } else {
                hit = rayMesh(*mesh, start, along, flags);
            }
            if (!hit)
                continue;
            for (size_t k = 0; k < 3; ++k)
                hit->position[k] = from[k] + direction[k] * hit->distance;
            hit->visual = v;
            for (Frame *f : p.path)
                hit->path.push_back(std::static_pointer_cast<Frame>(f->shared_from_this()));
            hits.push_back(std::move(*hit));
        }
    std::stable_sort(hits.begin(), hits.end(),
                     [](const PickHit &a, const PickHit &b) { return a.distance < b.distance; });
    if ((flags & 2) && hits.size() > 1) // D3DRMRAYPICK_IGNOREFURTHERPRIMITIVES
        hits.erase(hits.begin() + 1, hits.end());
    return hits;
}

} // namespace reluva::x86::rm
