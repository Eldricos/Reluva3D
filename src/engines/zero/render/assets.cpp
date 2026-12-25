// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/assets.h"

#include "common/fs.h"
#include "engines/zero/formats/textures.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace reluva::zero {

namespace {

// A model's copy for the distance has the skeleton of the model it's of.
const std::string kFarSuffix = "LOWD";
// The texture classes name another in place of (0x48c1df).
const std::string kReplaced = "override_texture";

gfx::Vec3 turned(const gfx::Mat4 &m, const gfx::Vec3 &v) {
    gfx::Vec3 out{};
    for (size_t i = 0; i < 3; ++i)
        out[i] = m[i] * v[0] + m[4 + i] * v[1] + m[8 + i] * v[2];
    return out;
}

// Undoes a turn and a move (no scaling).
gfx::Mat4 inverse(const gfx::Mat4 &m) {
    gfx::Mat4 out = gfx::identity();
    for (size_t row = 0; row < 3; ++row) {
        for (size_t col = 0; col < 3; ++col)
            out[col * 4 + row] = m[row * 4 + col];
        out[12 + row] = -(m[row * 4] * m[12] + m[row * 4 + 1] * m[13] + m[row * 4 + 2] * m[14]);
    }
    return out;
}

// From where a vertex of the model is at rest to where `pose` puts it, by bone.
std::vector<gfx::Mat4> fromRest(const std::vector<gfx::Mat4> &rest, const std::vector<gfx::Mat4> &pose) {
    std::vector<gfx::Mat4> out;
    for (size_t i = 0; i < rest.size() && i < pose.size(); ++i)
        out.push_back(gfx::multiply(pose[i], inverse(rest[i])));
    return out;
}

// A vertex of a segment that bends, moved by the skeleton's bones as its own
// say. It stays where it is if its bones aren't among them.
ModelVertex bent(const ModelSegment &segment, const ModelVertex &v, const std::vector<gfx::Mat4> &bones) {
    ModelVertex out = v;
    gfx::Vec3 position{};
    gfx::Vec3 normal{};
    for (size_t i = 0; i < v.bones.size(); ++i) {
        if (v.weights[i] <= 0)
            continue;
        const size_t slot = v.bones[i];
        if (slot >= segment.boneMap.size() || segment.boneMap[slot] >= bones.size())
            return out;
        const gfx::Mat4 &m = bones[segment.boneMap[slot]];
        const gfx::Vec3 at = gfx::transformPoint(m, v.position);
        const gfx::Vec3 way = turned(m, v.normal);
        for (size_t k = 0; k < 3; ++k) {
            position[k] += at[k] * v.weights[i];
            normal[k] += way[k] * v.weights[i];
        }
    }
    out.position = position;
    out.normal = normal;
    return out;
}

gfx::Vertex toVertex(const ModelVertex &v) {
    gfx::Vertex out{};
    for (size_t i = 0; i < 3; ++i) {
        out.pos[i] = v.position[i];
        out.normal[i] = v.normal[i];
    }
    out.uv[0] = v.uv[0];
    out.uv[1] = v.uv[1];
    for (size_t i = 0; i < 4; ++i)
        out.color[i] = v.color[i];
    return out;
}

// How sharp a shine is, from the material's number, as the program makes a
// power its shaders can work out (0x649090).
float shinePower(uint32_t given) {
    constexpr float kKept = 24;
    const float power = float(given);
    return std::max(1.0f, power < kKept ? power : power / 2 + kKept / 2);
}

// What a material does to the light (docs/engines/zero/games/swbf/formats/models.md).
gfx::Shading shadingOf(const ModelSegment &segment, const DrawnModel::Part &part, const Light &light) {
    gfx::Shading out = light.shading();
    if (segment.lightBaked) {
        // In place of the scene's ambient and sun (0x5fea74).
        out.vertexColors = gfx::Shading::VertexColors::kLight;
        out.ambientTop = out.ambientBottom = {};
        out.sun = {};
    } else if (!(segment.flags & kMaterialLit)) {
        out.ambientTop = out.ambientBottom = {1, 1, 1};
        out.sun = {};
    }
    if (segment.tinted && !segment.lightBaked)
        out.vertexColors = gfx::Shading::VertexColors::kTint;
    if (part.bump) {
        out.kind = gfx::Shading::Kind::kBump;
        out.textures[0] = part.bump;
    }
    if (segment.flags & kMaterialShiny) {
        if (!part.bump)
            out.kind = gfx::Shading::Kind::kShine;
        for (size_t i = 0; i < 3; ++i)
            out.shine[i] = float(segment.settings[1] >> (16 - 8 * i) & 255) / 255 * light.sun[i];
        out.shinePower = shinePower(segment.settings[0]);
    }
    if (segment.flags & kMaterialScrolls) {
        // Against the speeds given (0x642450).
        const auto moved = [&](size_t i) {
            const float way = std::bit_cast<float>(segment.settings[i]) * light.seconds;
            return -(way - std::floor(way));
        };
        out.map[0] = {{{1, 0, 0, moved(0)}, {0, 1, 0, moved(1)}}};
    }
    return out;
}

bool seenThrough(const ModelSegment &segment) {
    return (segment.flags & (kMaterialTranslucent | kMaterialAdditive)) != 0;
}

} // namespace

gfx::Shading Light::shading() const {
    gfx::Shading out;
    out.ambientTop = ambientTop;
    out.ambientBottom = ambientBottom;
    out.sun = sun;
    out.toSun = toSun;
    out.fogColor = fog;
    out.fogNear = fogNear;
    out.fogFar = fogFar;
    out.showFrom = showFrom;
    out.fadeNear = fadeNear;
    out.fadeFar = fadeFar;
    out.lights = lamps;
    out.lightCount = lampCount;
    return out;
}

gfx::TextureId Assets::texture(const std::string &name, size_t file) {
    if (name.empty())
        return 0;
    const CatalogEntry *entry = _catalog.find(tag("tex_"), name, file);
    if (!entry) {
        _problems.insert("no texture " + name);
        return 0;
    }
    const auto [it, added] = _textures.try_emplace(entry, 0);
    if (!added)
        return it->second;
    LoadedChunk loaded;
    Texture read;
    Surface pixels;
    Error err = _catalog.load(*entry, loaded);
    if (!err)
        err = readTexture(loaded.chunk(), read);
    const TextureImage *image = err ? nullptr : bestImage(read);
    if (!err)
        err = image ? decodeTexture(*image, 0, 0, 0, pixels) : Error::fail("no format Reluva reads");
    if (!err)
        err = _renderer.createTexture(pixels.w, pixels.h, pixels.pixels.data(), {}, it->second);
    if (err)
        _problems.insert(name + ": " + err.message);
    return it->second;
}

DrawnModel *Assets::model(const std::string &name, size_t file) {
    const CatalogEntry *entry = _catalog.find(tag("modl"), name, file);
    if (!entry) {
        _problems.insert("no model " + name);
        return nullptr;
    }
    const auto [it, added] = _models.try_emplace(entry);
    if (added)
        it->second = make(name, *entry, {});
    return it->second.get();
}

std::unique_ptr<DrawnModel> Assets::ownModel(const std::string &name, size_t file, const std::string &texture) {
    const CatalogEntry *entry = _catalog.find(tag("modl"), name, file);
    if (!entry) {
        _problems.insert("no model " + name);
        return nullptr;
    }
    return make(name, *entry, texture);
}

void Assets::release(const DrawnModel &model) {
    for (const DrawnModel::Part &part : model.parts)
        if (part.mesh)
            _renderer.destroyMesh(part.mesh);
}

std::unique_ptr<DrawnModel> Assets::make(const std::string &name, const CatalogEntry &from,
                                         const std::string &replacement) {
    const CatalogEntry *entry = &from;
    auto out = std::make_unique<DrawnModel>();
    LoadedChunk loaded;
    Error err = _catalog.load(*entry, loaded);
    if (!err)
        err = readModel(loaded.chunk(), out->model);
    if (err) {
        _problems.insert(err.message);
        return nullptr;
    }
    const CatalogEntry *bones = _catalog.find(tag("skel"), name, entry->file);
    if (!bones && name.size() > kFarSuffix.size() && name.ends_with(kFarSuffix))
        bones = _catalog.find(tag("skel"), name.substr(0, name.size() - kFarSuffix.size()), entry->file);
    if (bones) {
        if (!(err = _catalog.load(*bones, loaded)))
            err = readSkeleton(loaded.chunk(), out->skeleton);
        if (err)
            _problems.insert(err.message);
    }
    out->rest = out->skeleton.restPose();

    gfx::Vec3 low{1e9f, 1e9f, 1e9f};
    gfx::Vec3 high{-1e9f, -1e9f, -1e9f};
    for (const ModelSegment &segment : out->model.segments) {
        DrawnModel::Part part;
        part.bone = segment.boneMap.empty() ? out->skeleton.find(segment.bone) : -1;
        part.count = uint32_t(segment.indices.size());
        const bool replaced = !replacement.empty() && fs::toLower(segment.textures[0]) == kReplaced;
        part.texture = texture(replaced ? replacement : segment.textures[0], entry->file);
        if (segment.material == "Bump")
            part.bump = texture(segment.textures[1], entry->file);
        std::vector<gfx::Vertex> vertices;
        for (const ModelVertex &read : segment.vertices) {
            const ModelVertex v = segment.boneMap.empty() || segment.weighted ? read : bent(segment, read, out->rest);
            vertices.push_back(toVertex(v));
            const gfx::Vec3 at =
                part.bone < 0 ? v.position : gfx::transformPoint(out->rest[size_t(part.bone)], v.position);
            for (size_t i = 0; i < 3; ++i) {
                low[i] = std::min(low[i], at[i]);
                high[i] = std::max(high[i], at[i]);
            }
        }
        if (part.count && (err = _renderer.createMesh(vertices, segment.indices, part.mesh)))
            _problems.insert(name + ": " + err.message);
        out->parts.push_back(part);
    }
    if (low[0] <= high[0]) {
        float square = 0;
        for (size_t i = 0; i < 3; ++i) {
            out->centre[i] = (low[i] + high[i]) / 2;
            square += (high[i] - low[i]) * (high[i] - low[i]) / 4;
        }
        out->radius = std::max(0.01f, std::sqrt(square));
    }
    return out;
}

const DrawnModel *Assets::farModel(const std::string &name, size_t file) {
    return model(_catalog.find(tag("modl"), name + kFarSuffix, file) ? name + kFarSuffix : name, file);
}

void Assets::draw(const DrawnModel &model, const gfx::Mat4 &place, const std::vector<gfx::Mat4> &pose,
                  const Light &light, Pass pass, const std::array<float, 4> &tint) {
    for (size_t i = 0; i < model.parts.size(); ++i) {
        const DrawnModel::Part &part = model.parts[i];
        const ModelSegment &segment = model.model.segments[i];
        if (!part.mesh || seenThrough(segment) != (pass == Pass::kTranslucent))
            continue;
        gfx::DrawCall call;
        call.mesh = part.mesh;
        call.indexCount = part.count;
        call.texture = part.texture;
        call.color = tint;
        call.model =
            part.bone >= 0 && size_t(part.bone) < pose.size() ? gfx::multiply(place, pose[size_t(part.bone)]) : place;
        gfx::Shading shading = shadingOf(segment, part, light);
        call.shading = &shading;
        if (segment.flags & kMaterialAdditive) {
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOne;
            shading.fogColor = {};
        } else if (seenThrough(segment) || light.fadeFar > 0 || tint[3] < 1) {
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        }
        // Elsewhere the alpha is something else's, like how much shines.
        shading.textureAlpha = seenThrough(segment);
        call.state.depthWrite = !seenThrough(segment);
        if (segment.flags & kMaterialCutOut) {
            call.state.cull = gfx::Cull::kNone;
            // Blended as well: its solid pixels still hide what's behind.
            call.state.depthWrite = true;
            shading.cutOut = 0.5f;
        }
        _renderer.draw(call);
    }
}

void Assets::drawSky(const DrawnModel &model, const gfx::Mat4 &place, float brightness) {
    for (size_t i = 0; i < model.parts.size(); ++i) {
        const DrawnModel::Part &part = model.parts[i];
        const ModelSegment &segment = model.model.segments[i];
        if (!part.mesh)
            continue;
        gfx::Shading shading;
        if (segment.lightBaked || segment.tinted)
            shading.vertexColors = gfx::Shading::VertexColors::kTint;
        gfx::DrawCall call;
        call.mesh = part.mesh;
        call.indexCount = part.count;
        call.texture = part.texture;
        call.model = part.bone >= 0 ? gfx::multiply(place, model.rest[size_t(part.bone)]) : place;
        call.shading = &shading;
        call.color = {brightness, brightness, brightness, 1};
        if (seenThrough(segment)) {
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        }
        call.state.depthTest = false;
        call.state.depthWrite = false;
        call.state.cull = gfx::Cull::kNone;
        _renderer.draw(call);
    }
}

void Assets::drawPlant(const DrawnModel &model, const gfx::Mat4 &place, const Light &light, const gfx::Vec3 &color) {
    for (const DrawnModel::Part &part : model.parts)
        if (part.mesh)
            drawCards(part.mesh, part.count, part.texture,
                      part.bone >= 0 ? gfx::multiply(place, model.rest[size_t(part.bone)]) : place, light, color);
}

void Assets::drawCards(gfx::MeshId mesh, uint32_t count, gfx::TextureId texture, const gfx::Mat4 &place,
                       const Light &light, const gfx::Vec3 &color) {
    gfx::Shading shading = light.shading();
    shading.vertexColors = gfx::Shading::VertexColors::kTint;
    shading.ambientTop = shading.ambientBottom = {1, 1, 1};
    shading.sun = {};
    shading.cutOut = 0.25f; // by its shader's alpha test
    gfx::DrawCall call;
    call.mesh = mesh;
    call.indexCount = count;
    call.texture = texture;
    call.model = place;
    call.color = {color[0], color[1], color[2], 1};
    call.shading = &shading;
    call.state.src = gfx::Blend::kSrcAlpha;
    call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
    call.state.cull = gfx::Cull::kNone;
    _renderer.draw(call);
}

Error Assets::bend(DrawnModel &model, const std::vector<gfx::Mat4> &pose) {
    const std::vector<gfx::Mat4> moved = fromRest(model.rest, pose);
    for (size_t p = 0; p < model.parts.size(); ++p) {
        const ModelSegment &segment = model.model.segments[p];
        if (segment.boneMap.empty() || !model.parts[p].mesh)
            continue;
        std::vector<gfx::Vertex> vertices;
        for (const ModelVertex &v : segment.vertices)
            vertices.push_back(toVertex(bent(segment, v, segment.weighted ? moved : pose)));
        if (Error err = _renderer.setMeshVertices(model.parts[p].mesh, vertices))
            return err;
    }
    return Error::success();
}

void Assets::clear() {
    for (const auto &[entry, model] : _models)
        if (model)
            release(*model);
    for (const auto &[entry, id] : _textures)
        if (id)
            _renderer.destroyTexture(id);
    _models.clear();
    _textures.clear();
    _problems.clear();
}

} // namespace reluva::zero
