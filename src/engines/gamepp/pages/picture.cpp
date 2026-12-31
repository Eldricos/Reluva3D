// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/pages/picture.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::gamepp {

namespace {

constexpr const char *kTextureFolder = "Subsystems/RE3D/Textures/";
constexpr float kAmbient = 0.35f;

// The least light a side turned from it gets, and the rest by how it faces.
float lightOn(const soft3d::Vec &normal, const soft3d::Vec &light) {
    return kAmbient + (1 - kAmbient) * std::max(0.0f, soft3d::dot(normal, light));
}

// Over the camera's shoulder.
soft3d::Vec lightFor(const soft3d::OrbitCamera &camera) {
    return soft3d::normalize(camera.forward * -1.0f + camera.up * 0.7f + camera.right * -0.4f);
}

template<typename Shade>
void drawClipped(soft3d::Rasterizer &raster, const soft3d::OrbitCamera &camera,
                 const std::array<soft3d::ViewVertex, 3> &corners, Shade &&shade) {
    const std::vector<soft3d::ViewVertex> shape = soft3d::clipNear({corners.begin(), corners.end()}, camera.nearZ);
    for (size_t i = 2; i < shape.size(); ++i)
        raster.drawTriangle(camera.project(shape[0]), camera.project(shape[i - 1]), camera.project(shape[i]), shade);
}

int wrapped(float at, int size) {
    const int i = int(std::floor(at * float(size))) % size;
    return i < 0 ? i + size : i;
}

uint8_t shaded(uint8_t colour, float light) {
    return uint8_t(std::clamp(float(colour) * light, 0.0f, 255.0f));
}

} // namespace

TextureStore::TextureStore(const GameFiles &files) : _files(files) {
}

const image::Image *TextureStore::find(const std::string &name) {
    const auto [it, added] = _read.try_emplace(text::toLower(name));
    if (added && !name.empty()) {
        auto picture = std::make_unique<image::Image>();
        if (!_files.picture(kTextureFolder + name, *picture) && picture->w > 0 && picture->h > 0)
            it->second = std::move(picture);
    }
    return it->second.get();
}

std::vector<std::string> TextureStore::missing() const {
    std::vector<std::string> out;
    for (const auto &[name, picture] : _read)
        if (!picture && !name.empty())
            out.push_back(name);
    return out;
}

std::vector<size_t> drawnParts(const Model &model) {
    // Ground models have each piece's parts at every level of detail.
    const std::vector<uint32_t> finest(model.details.size());
    std::vector<bool> hidden(model.parts.size());
    for (const Model::DetailParts &d : model.detailParts)
        if (!Model::drawnAt(d, finest))
            std::fill(hidden.begin() + d.first, hidden.begin() + d.end, true);
    std::vector<size_t> out;
    for (size_t i = 0; i < model.parts.size(); ++i)
        if (model.parts[i].visible && !hidden[i])
            out.push_back(i);
    return out;
}

Extent extentOf(const Model &model, std::span<const JointPose> pose) {
    Model::Vec3 least{1e30f, 1e30f, 1e30f};
    Model::Vec3 most{-1e30f, -1e30f, -1e30f};
    for (const size_t i : drawnParts(model))
        for (const PlacedVertex &v : placeVertices(model, model.parts[i], pose))
            for (size_t k = 0; k < 3; ++k) {
                least[k] = std::min(least[k], v.place[k]);
                most[k] = std::max(most[k], v.place[k]);
            }
    if (least[0] > most[0])
        return {{0, 0, 0}, 1};
    const soft3d::Vec low = toView(least);
    const soft3d::Vec high = toView(most);
    const soft3d::Vec across = high - low;
    return {(low + high) * 0.5f, std::max(0.01f, std::sqrt(soft3d::dot(across, across)) / 2)};
}

size_t drawModel(Surface &screen, const soft3d::OrbitCamera &camera, const Model &model,
                 std::span<const JointPose> pose, TextureStore &textures) {
    soft3d::Rasterizer raster;
    raster.begin(screen);
    const soft3d::Vec light = lightFor(camera);
    size_t triangles = 0;
    for (const size_t index : drawnParts(model)) {
        const Model::Part &part = model.parts[index];
        const Model::VertexList &list = model.vertexLists[part.vertices];
        const Model::Material &material = model.materials[part.material];
        const image::Image *texture = textures.find(material.layers[0].texture);
        const std::array<uint8_t, 4> plain =
            material.present ? material.colours[0] : std::array<uint8_t, 4>{160, 160, 160, 255};

        const std::vector<PlacedVertex> placed = placeVertices(model, part, pose);
        std::vector<soft3d::ViewVertex> corners(placed.size());
        for (size_t i = 0; i < placed.size(); ++i) {
            const Model::Vertex &v = list.vertices[i];
            corners[i] = camera.toView(toView(placed[i].place), v.uv[0], v.uv[1]);
            if (list.hasNormals)
                corners[i].s = lightOn(toView(placed[i].normal), light);
        }
        const auto shade = [&](float u, float v, float lit, uint8_t *out) {
            std::array<uint8_t, 4> colour = plain;
            if (texture) {
                const uint8_t *p = texture->pixel(wrapped(u, texture->w), wrapped(v, texture->h));
                colour = {p[0], p[1], p[2], p[3]};
                const uint32_t see = material.modes[1];
                if ((see == Model::kKeyed && p[0] == 255 && p[1] == 0 && p[2] == 255) ||
                    (see == Model::kBlended && p[3] < 128))
                    return false;
            }
            for (size_t k = 0; k < 3; ++k)
                out[k] = shaded(colour[k], lit);
            out[3] = 255;
            return true;
        };
        const std::vector<uint16_t> &indices = model.primitiveLists[part.primitives].triangles;
        for (size_t i = 0; i + 2 < indices.size(); i += 3)
            drawClipped(raster, camera, {corners[indices[i]], corners[indices[i + 1]], corners[indices[i + 2]]}, shade);
        triangles += indices.size() / 3;
    }
    return triangles;
}

void drawGround(Surface &screen, const soft3d::OrbitCamera &camera, const HeightMap &map,
                std::span<const Color> colours) {
    soft3d::Rasterizer raster;
    raster.begin(screen);
    const soft3d::Vec light = soft3d::normalize({-0.5f, 0.4f, 0.8f});
    const float stepX = (map.bounds.most[0] - map.bounds.least[0]) / float(map.width - 1);
    const float stepZ = (map.bounds.most[2] - map.bounds.least[2]) / float(map.depth - 1);
    const auto place = [&](uint32_t x, uint32_t z) {
        return toView({map.bounds.least[0] + stepX * float(x), map.at(x, z), map.bounds.least[2] + stepZ * float(z)});
    };
    for (uint32_t z = 0; z + 1 < map.depth; ++z)
        for (uint32_t x = 0; x + 1 < map.width; ++x) {
            const std::array<soft3d::Vec, 4> at = {place(x, z), place(x + 1, z), place(x, z + 1), place(x + 1, z + 1)};
            const Color c = colours[size_t(z) * map.width + x];
            const float lit = lightOn(soft3d::normalize(soft3d::cross(at[1] - at[0], at[2] - at[0])), light);
            const auto shade = [&](float, float, uint8_t *out) {
                out[0] = shaded(c.r, lit);
                out[1] = shaded(c.g, lit);
                out[2] = shaded(c.b, lit);
                out[3] = 255;
                return true;
            };
            for (const std::array<size_t, 3> &corner : {std::array<size_t, 3>{0, 1, 2}, std::array<size_t, 3>{1, 3, 2}})
                drawClipped(raster, camera,
                            {camera.toView(at[corner[0]]), camera.toView(at[corner[1]]), camera.toView(at[corner[2]])},
                            shade);
        }
}

} // namespace reluva::gamepp
