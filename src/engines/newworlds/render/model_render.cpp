// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/render/model_render.h"

#include "common/maths.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/render/view3d.h"

#include <algorithm>
#include <cmath>

namespace reluva::newworlds {

bool loadTexturedModel(const Archives &archives, const std::vector<TextureFile> &textureFiles, const std::string &name,
                       TexturedModel &out) {
    out = TexturedModel{};
    bool ok = false;
    for (const auto &a : archives)
        if (const CatEntry *e = a->find(name)) {
            std::vector<uint8_t> data;
            ok = !a->read(*e, data) && !parseGeo(data, out.geo);
            break;
        }
    if (!ok)
        return false;
    // Its textures as the model viewer finds them (model_textures.h).
    size_t needed = 0;
    for (const auto &face : out.geo.faces)
        needed = std::max<size_t>(needed, face.corners.back().extra[4] + 1);
    std::vector<const TextureFile *> slots = findModelTextures(name, textureFiles, needed);
    addDoorTextures(out.geo, name, textureFiles, slots);
    addPadTextures(out.geo, name, textureFiles, slots);
    for (const TextureFile *t : slots) {
        Texture tex;
        std::vector<uint8_t> data;
        if (t) {
            CatArchive &cat = *archives[t->ref.archive];
            if (cat.read(cat.entries()[t->ref.entry], data) || decodeTexture(data, tex))
                tex = Texture{};
        }
        out.textures.push_back(std::move(tex));
    }
    // Its model description's materials (mdl/... beside geo/...): the slots whose
    // unlit layer glows (MdlMaterial::glowSet).
    out.glowSlots.assign(out.textures.size(), 0);
    if (name.rfind("geo/", 0) == 0 && name.size() > 8 && name.compare(name.size() - 4, 4, ".geo") == 0) {
        const std::string mdl = "mdl/" + name.substr(4, name.size() - 8) + ".mdl";
        for (const auto &a : archives)
            if (const CatEntry *e = a->find(mdl)) {
                std::vector<uint8_t> data;
                if (!a->read(*e, data)) {
                    const std::vector<MdlMaterial> mats = mdlMaterials(data, out.textures.size());
                    for (size_t k = 0; k < mats.size() && k < out.textures.size(); ++k)
                        out.glowSlots[k] = mats[k].glowSet != 0 && !out.textures[k].alpha.empty();
                }
                break;
            }
    }
    return true;
}

ModelViewStyle briefingModelStyle(char side) {
    // The game's ghost alpha, 0.333, for every side, and its light: no
    // diffuse, the light all ambient (0x4d87a5 zeroes the camera's +0x134,
    // which the lighting, 0x513c40, multiplies by the facing, and sets
    // +0x140, added flat), so every face alike in the light's colour.
    (void)side;
    ModelViewStyle style{{255, 255, 255}, 0.333f};
    style.ambient = 1, style.diffuse = 0;
    return style;
}

bool drawModelView(Surface &target, Rasterizer &raster, const TexturedModel &m, float yaw, float pitch,
                   const ModelViewStyle &style) {
    return drawModelView(target, raster, m, yaw, pitch, style, -1);
}

bool drawModelOrbit(Surface &target, Rasterizer &raster, const TexturedModel &m, float turn,
                    const ModelViewStyle &style, float k) {
    // STNW.exe's orbit camera (mode 1, 0x5d28d9), k a new camera's 1.25
    // (a camera taken up from a ground step keeps that step's 2.5): the eye R along the object's forward and 3kR out at angle
    // t, R (0.5k (cos t + 0.8) + 0.5) above the model's origin, looking at
    // it; R its bounds radius (the model's scale drops out: the camera
    // scales with it). A briefing model's record has heading 0, so its
    // forward is +y and it is drawn turned Rz(pi) (every actor at heading
    // + pi): in the model's own axes the eye is the same point turned a
    // half turn. Scored against the J6 Romulan step 9 recording's anomaly
    // device widths and heights, with t at the 1.25 rate below.
    const float r = std::max(1.0f, m.geo.radius);
    const float ex = -3 * k * r * maths::cos(turn);
    const float ey = -(r + 3 * k * r * maths::sin(turn));
    const float ez = r * (0.5f * k * (maths::cos(turn) + 0.8f) + 0.5f);
    const float across = maths::hypot(ex, ey);
    // (OrbitCamera's eye at yaw y is off along (sin y, -cos y).)
    return drawModelView(target, raster, m, maths::atan2(ex, -ey), maths::atan2(ez, across), style,
                         maths::hypot(across, ez));
}

bool drawModelView(Surface &target, Rasterizer &raster, const TexturedModel &m, float yaw, float pitch,
                   const ModelViewStyle &style, float distance) {
    Vec lo{1e30f, 1e30f, 1e30f};
    Vec hi{-1e30f, -1e30f, -1e30f};
    for (const auto &part : m.geo.parts)
        for (const auto &v : part.vertices) {
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
            hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
        }
    if (lo.x > hi.x)
        return false;
    // (Given a distance, looking at the model's origin from there; else
    // fitted round its bounds.)
    const Vec centre = distance > 0 ? Vec{0, 0, 0} : (lo + hi) * 0.5f;
    const float radius = std::max(1.0f, std::sqrt(dot(hi - lo, hi - lo)) * 0.5f);
    const OrbitCamera cam(centre, yaw, pitch, distance > 0 ? distance : radius * 3.0f, target.w, target.h);
    const Vec light = normalize({0.4f, -0.3f, 1.0f});
    raster.begin(target);
    // See-through, in two passes: the nearest surface's depths first, then
    // its colour blended over what's behind, so the model's own far faces
    // don't show through it (the recordings' views show none).
    const bool seeThrough = style.opacity < 1;
    for (int pass = seeThrough ? 0 : 1; pass < 2; ++pass)
        for (const GeoModel::Face &face : m.geo.faces) {
            if (face.corners.size() < 3 || face.part >= m.geo.parts.size())
                continue;
            const auto &verts = m.geo.parts[face.part].vertices;
            std::vector<Vec> world;
            for (const GeoModel::Corner &c : face.corners)
                if (c.vertex < verts.size())
                    world.push_back({verts[c.vertex].x, verts[c.vertex].y, verts[c.vertex].z});
            if (world.size() != face.corners.size())
                continue;
            const Vec n = normalize(cross(world[1] - world[0], world[2] - world[0]));
            const float faceLit = style.ambient + style.diffuse * std::fabs(dot(n, light));
            // (A planet's light: the models' normals point inward, so the
            // outward side's facing is minus theirs, as in play.)
            float planetLit[3] = {0, 0, 0};
            if (style.planetLight) {
                const float facing = std::max(0.0f, -dot(n, Vec{style.sun[0], style.sun[1], style.sun[2]}));
                for (int k = 0; k < 3; ++k)
                    planetLit[k] =
                        std::min(1.0f, style.planetAmbient[size_t(k)] + style.planetDiffuse[size_t(k)] * facing);
            }
            std::vector<ViewVertex> poly;
            for (size_t i = 0; i < world.size(); ++i)
                poly.push_back(cam.toView(world[i], face.corners[i].u, face.corners[i].v));
            poly = clipNear(poly, cam.nearZ);
            if (poly.size() < 3)
                continue;
            std::vector<ScreenVertex> s;
            for (const ViewVertex &v : poly) {
                s.push_back(cam.project(v));
                if (seeThrough && pass == 1)
                    s.back().invZ *= 1.0005f; // (the front surface passes; those behind it don't)
            }
            if (style.cull != 0) {
                float area = 0;
                for (size_t i = 0; i < s.size(); ++i)
                    area += s[i].x * s[(i + 1) % s.size()].y - s[(i + 1) % s.size()].x * s[i].y;
                if ((style.cull > 0) == (area > 0))
                    continue;
            }
            const uint32_t ti = face.corners.back().extra[4];
            const Texture *tex = ti < m.textures.size() && !m.textures[ti].rgba.empty() ? &m.textures[ti] : nullptr;
            const bool glows = tex && ti < m.glowSlots.size() && m.glowSlots[ti];
            if (!tex && style.texturedOnly)
                continue;
            auto depthOnly = [&](float u, float v, uint8_t *) {
                if (tex) {
                    const int tx = std::clamp(int(u * float(tex->width)), 0, tex->width - 1);
                    const int ty = std::clamp(int(v * float(tex->height)), 0, tex->height - 1);
                    if (tex->rgba[(size_t(ty) * size_t(tex->width) + size_t(tx)) * 4 + 3] == 0)
                        return false;
                }
                return true;
            };
            if (pass == 0) {
                for (size_t i = 1; i + 1 < s.size(); ++i)
                    raster.drawTriangle(s[0], s[i], s[i + 1], depthOnly);
                continue;
            }
            auto shade = [&](float u, float v, uint8_t *out) {
                uint8_t c[3] = {150, 150, 150};
                float glow = 0; // the unlit layer's alpha here
                if (tex) {
                    const int tx = std::clamp(int(u * float(tex->width)), 0, tex->width - 1);
                    const int ty = std::clamp(int(v * float(tex->height)), 0, tex->height - 1);
                    const uint8_t *p = &tex->rgba[(size_t(ty) * size_t(tex->width) + size_t(tx)) * 4];
                    if (p[3] == 0)
                        return false; // colour-keyed: see-through
                    c[0] = p[0], c[1] = p[1], c[2] = p[2];
                    // (A glowing slot: its texture again at full light over the
                    // lit one, blended by its alpha, held to the game's 4 bits
                    // (ARGB4444; its alpha test drops the clear texels).)
                    if (glows) {
                        const uint8_t a = tex->alpha[size_t(ty) * size_t(tex->width) + size_t(tx)];
                        glow = a < 16 ? 0.0f : float(a & 0xf0) / 240.0f;
                    }
                }
                const uint8_t tint[3] = {style.light.r, style.light.g, style.light.b};
                for (int k = 0; k < 3; ++k) {
                    const float channel = style.planetLight ? planetLit[k] : faceLit;
                    const float lit = std::min(1.0f, channel) * (1 - glow) + glow;
                    const float level = float(c[k]) * lit * float(tint[k]) / 255.0f;
                    out[k] = uint8_t(style.opacity >= 1 ? level
                                                        : float(out[k]) * (1 - style.opacity) + level * style.opacity);
                }
                return style.opacity >= 1; // (see-through: the depths are the first pass's)
            };
            for (size_t i = 1; i + 1 < s.size(); ++i)
                raster.drawTriangle(s[0], s[i], s[i + 1], shade);
        }
    return true;
}

} // namespace reluva::newworlds
