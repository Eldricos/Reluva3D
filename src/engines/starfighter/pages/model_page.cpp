// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Models page: every model, turning, with its animation.
//   Left/Right: turn it   [ and ]: look from lower or higher   + and -: nearer or farther
//   Space: play or stop its animation   Enter: the next level of detail

#include "common/events.h"
#include "common/maths.h"
#include "common/text.h"
#include "engines/starfighter/game/model_set.h"
#include "engines/starfighter/pages/pages.h"
#include "graphics/soft3d/view3d.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace reluva::starfighter {

namespace {

// Alpha from which a pixel hides what's behind it.
constexpr uint8_t kOpaque = 250;

class ModelPage : public Page {
public:
    ModelPage(Surface &screen, const GameData &data) : Page(screen, data) {
        for (const GameData::File *file : data.filesEnding(".pmdl")) {
            _files.push_back(file);
            _names.push_back(file->name.substr(0, file->name.size() - 5));
        }
    }

    const char *name() const override { return "Models"; }

protected:
    Error load(size_t index, uint64_t nowMs) override {
        _pictures.clear();
        _detail = 0;
        _start = nowMs;
        std::vector<uint8_t> bytes;
        if (Error err = data().read(*_files[index], bytes))
            return err;
        if (Error err = _set.open(std::move(bytes)))
            return err;
        _playing = _set.length() > 0;
        fit();
        return Error::success();
    }

    bool moving() const override { return _playing || scrolls(); }

    bool pressed(uint32_t key, uint64_t nowMs) override {
        switch (key) {
        case key::kLeft:
            _yaw -= 0.15f;
            return true;
        case key::kRight:
            _yaw += 0.15f;
            return true;
        case '[':
            _pitch = std::max(-1.5f, _pitch - 0.15f);
            return true;
        case ']':
            _pitch = std::min(1.5f, _pitch + 0.15f);
            return true;
        case '=':
        case '+':
        case key::kKpPlus:
            _zoom *= 0.85f;
            return true;
        case '-':
        case key::kKpMinus:
            _zoom /= 0.85f;
            return true;
        case key::kSpace:
            _playing = !_playing && _set.length() > 0;
            _start = nowMs;
            return true;
        case key::kReturn:
            _detail = (_detail + 1) % std::max<size_t>(1, _set.detailLevels());
            return true;
        default:
            return false;
        }
    }

    void draw(Surface &view, uint64_t nowMs, std::string &line1, std::string &line2) override {
        fillRect(view, 0, 0, view.w, view.h, {48, 52, 64});
        _seconds = float(nowMs - _start) / 1000;
        const float length = _set.length();
        const float time = length > 0 ? std::fmod(_seconds, length) : 0;
        const std::vector<Placement> placed = _set.placements(_playing, time);
        const soft3d::OrbitCamera camera({_centre.x, _centre.y, _centre.z}, _yaw, _pitch, _distance * _zoom, view.w,
                                         view.h);
        _raster.begin(view);
        size_t triangles = 0;
        // What can be seen through goes over the rest.
        for (const bool clear : {false, true})
            for (size_t i = 0; i < placed.size(); ++i)
                if (const Mesh *mesh = meshOf(i))
                    for (const Mesh::Part &part : mesh->parts) {
                        const Material *material = _set.material(part.material);
                        if (isClear(material) != clear)
                            continue;
                        drawPart(camera, part, placed[i], material);
                        triangles += part.triangles.size();
                    }
        line1 = text::format("%zu parts, %zu meshes, %zu materials, %zu triangles drawn", _set.model().nodes.size(),
                             _set.meshCount(), _set.materialCount(), triangles);
        if (const size_t levels = _set.detailLevels(); levels > 1)
            line1 += text::format("   detail %zu of %zu", _detail + 1, levels);
        if (length > 0) {
            line2 = text::format("%s %.1f of %.1f s, %zu animations:", _playing ? "playing" : "at rest,",
                                 double(_playing ? time : 0), double(length), _set.animationCount());
            for (const std::string &range : _set.rangeNames())
                line2 += " " + range;
        }
    }

private:
    const Mesh *meshOf(size_t node) const {
        const std::vector<Model::Detail> &details = _set.model().nodes[node].details;
        return details.empty() ? nullptr : _set.mesh(details[std::min(_detail, details.size() - 1)].mesh);
    }

    const image::Image *picture(const std::string &name) {
        const auto [it, added] = _pictures.try_emplace(text::toLower(name));
        if (added)
            if (const GameData::File *file = data().find(name)) {
                std::vector<uint8_t> bytes;
                if (!data().read(*file, bytes) && image::decode(bytes, it->second))
                    it->second = {};
            }
        return it->second.w > 0 ? &it->second : nullptr;
    }

    bool isClear(const Material *material) {
        if (!material)
            return false;
        if (material->additive)
            return true;
        const image::Image *img = material->layers.empty() ? nullptr : picture(material->layers[0].picture);
        if (!img)
            return false;
        for (size_t i = 3; i < img->rgba.size(); i += 4)
            if (img->rgba[i] < kOpaque)
                return true;
        return false;
    }

    bool scrolls() const {
        for (size_t i = 0; i < _set.model().nodes.size(); ++i)
            if (const Mesh *mesh = meshOf(i))
                for (const Mesh::Part &part : mesh->parts)
                    if (const Material *m = _set.material(part.material))
                        if (m->scrollU != 0 || m->scrollV != 0 || m->columns * m->rows > 1)
                            return true;
        return false;
    }

    // Looks at the whole of the meshes at rest.
    void fit() {
        Vector low{1e30f, 1e30f, 1e30f};
        Vector high{-1e30f, -1e30f, -1e30f};
        const std::vector<Placement> placed = _set.placements(false, 0);
        for (size_t i = 0; i < placed.size(); ++i)
            if (const Mesh *mesh = meshOf(i))
                for (const Mesh::Part &part : mesh->parts)
                    for (const Vector &point : part.points) {
                        const Vector p = placed[i] * point;
                        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
                    }
        if (low.x > high.x)
            low = high = {};
        _centre = {(low.x + high.x) / 2, (low.y + high.y) / 2, (low.z + high.z) / 2};
        const Vector size{high.x - low.x, high.y - low.y, high.z - low.z};
        _distance = std::max(0.01f, std::sqrt(size.x * size.x + size.y * size.y + size.z * size.z) * 1.1f);
        _zoom = 1;
        _yaw = 0.7f;
        _pitch = 0.4f;
    }

    struct Skin {
        const image::Image *img = nullptr;
        size_t set = 0;
        float strength = 1;
        bool clampU = false;
        bool clampV = false;
    };

    static const uint8_t *texel(const Skin &skin, float u, float v) {
        const auto along = [](float at, int size, bool clamp) {
            at = clamp ? std::clamp(at, 0.0f, 1.0f) : at - std::floor(at);
            return std::clamp(int(at * float(size)), 0, size - 1);
        };
        return skin.img->pixel(along(u, skin.img->w, skin.clampU), along(v, skin.img->h, skin.clampV));
    }

    void drawPart(const soft3d::OrbitCamera &camera, const Mesh::Part &part, const Placement &placed,
                  const Material *material) {
        // The later ones, the detail seen from near, are mixed into the first by their strength.
        std::vector<Skin> skins;
        if (material)
            for (const Material::Layer &layer : material->layers)
                if (const image::Image *img = picture(layer.picture); img && layer.textureSet < part.textures.size())
                    skins.push_back({img, layer.textureSet, layer.strength, layer.clampU, layer.clampV});
        const bool plain = skins.empty();
        const Color color = material ? Color{material->red, material->green, material->blue} : Color{200, 200, 200};
        const bool additive = material && material->additive;
        const bool lit = part.colors.empty() && !part.normals.empty() && !(material && material->selfLit);
        float shiftU = 0;
        float shiftV = 0;
        float shrinkU = 1;
        float shrinkV = 1;
        if (material) {
            shiftU = material->scrollU * _seconds;
            shiftV = material->scrollV * _seconds;
            if (const int frames = material->columns * material->rows; frames > 1) {
                const int frame = int(_seconds * material->framesPerSecond) % frames;
                shrinkU = 1 / float(material->columns);
                shrinkV = 1 / float(material->rows);
                shiftU += float(frame % material->columns) * shrinkU;
                shiftV += float(frame / material->columns) * shrinkV;
            }
        }
        if (plain)
            skins.push_back({});
        const soft3d::Vec sun = soft3d::normalize({-0.4f, -0.6f, 0.7f});
        std::vector<soft3d::Vec> points;
        std::vector<float> light;
        points.reserve(part.points.size());
        for (size_t i = 0; i < part.points.size(); ++i) {
            const Vector p = placed * part.points[i];
            points.push_back({p.x, p.y, p.z});
            float level = 1;
            if (lit) {
                const Vector n = placed.turn * part.normals[i];
                level = 0.45f + 0.55f * std::max(0.0f, soft3d::dot(soft3d::normalize({n.x, n.y, n.z}), sun));
            }
            light.push_back(level);
        }
        for (const Skin &skin : skins) {
            const bool detail = &skin != &skins[0];
            for (const auto &triangle : part.triangles) {
                std::vector<soft3d::ViewVertex> corners;
                for (const uint16_t at : triangle) {
                    const Mesh::Part::TexturePoint t = plain ? Mesh::Part::TexturePoint{} : part.textures[skin.set][at];
                    soft3d::ViewVertex v = camera.toView(points[at], t.u * shrinkU + shiftU, t.v * shrinkV + shiftV);
                    v.s = light[at];
                    if (!part.colors.empty()) {
                        v.r = float(part.colors[at][0]) / 255;
                        v.g = float(part.colors[at][1]) / 255;
                        v.b = float(part.colors[at][2]) / 255;
                    }
                    corners.push_back(v);
                }
                corners = soft3d::clipNear(corners, camera.nearZ);
                std::vector<soft3d::ScreenVertex> on;
                for (const soft3d::ViewVertex &v : corners)
                    on.push_back(camera.project(v));
                if (detail) // just in front of the first, which is as near
                    for (soft3d::ScreenVertex &v : on)
                        v.invZ *= 1.0002f;
                const auto shade = [&](int, int, float u, float v, float s, float r, float g, float b, uint8_t *to) {
                    const uint8_t flat[4] = {color.r, color.g, color.b, 255};
                    const uint8_t *from = plain ? flat : texel(skin, u, v);
                    const float tint[3] = {s * r, s * g, s * b};
                    const int alpha = detail ? int(skin.strength * 255) : from[3];
                    for (int c = 0; c < 3; ++c) {
                        const int own = int(float(from[c]) * tint[c]);
                        to[c] = uint8_t(additive ? std::min(255, to[c] + own * alpha / 255)
                                                 : (own * alpha + to[c] * (255 - alpha)) / 255);
                    }
                    return !detail && !additive && alpha >= kOpaque;
                };
                for (size_t i = 2; i < on.size(); ++i)
                    _raster.drawTriangle(on[0], on[i - 1], on[i], shade);
            }
        }
    }

    std::vector<const GameData::File *> _files;
    ModelSet _set;
    std::map<std::string, image::Image> _pictures;
    soft3d::Rasterizer _raster;
    Vector _centre;
    float _distance = 1;
    float _zoom = 1;
    float _yaw = 0;
    float _pitch = 0;
    size_t _detail = 0;
    bool _playing = false;
    uint64_t _start = 0;
    float _seconds = 0;
};

} // namespace

std::unique_ptr<Page> makeModelPage(Surface &screen, const GameData &data) {
    return std::make_unique<ModelPage>(screen, data);
}

} // namespace reluva::starfighter
