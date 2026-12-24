// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/map_scene.h"

#include "common/fs.h"
#include "common/maths.h"
#include "engines/zero/formats/config.h"

#include <algorithm>
#include <array>
#include <map>

namespace reluva::zero {

namespace {

const std::string kModelExtension = ".msh";
// The light on the ground is kept halved: 128 is full, and a few places are
// brighter.
constexpr float kGroundLight = 2;
constexpr float kDegrees = 3.14159265f / 180;

gfx::Vec3 colorOf(const ConfigItem *item, const gfx::Vec3 &otherwise) {
    if (!item || item->values.size() < 3)
        return otherwise;
    return {item->number(0) / 255, item->number(1) / 255, item->number(2) / 255};
}

} // namespace

std::vector<size_t> mapFiles(const Catalog &catalog) {
    std::vector<size_t> out;
    for (const CatalogEntry &entry : catalog.entries())
        if (entry.tag == tag("wrld"))
            out.push_back(entry.file);
    return out;
}

std::string geometryOf(const WorldObject &object, const ObjectClass &type) {
    std::string name = ObjectClass{{}, {}, object.properties}.value("GeometryName");
    if (name.empty())
        name = type.value("GeometryName");
    if (fs::toLower(name).ends_with(kModelExtension))
        name.resize(name.size() - kModelExtension.size());
    return name;
}

Error MapScene::load(size_t file) {
    clear();
    LoadedChunk loaded;
    for (const CatalogEntry &entry : _catalog.entries()) {
        if (entry.file != file || (entry.tag != tag("wrld") && entry.tag != tag("tern")))
            continue;
        if (Error err = _catalog.load(entry, loaded))
            return err;
        if (entry.tag == tag("wrld")) {
            if (Error err = readWorld(loaded.chunk(), _world))
                return err;
            continue;
        }
        Terrain terrain;
        if (Error err = readTerrain(loaded.chunk(), terrain))
            return err;
        if (Error err = loadGround(terrain, file))
            return err;
        for (const Water &water : terrain.water)
            if (Error err = loadWater(water, file))
                return err;
    }
    loadSky(file);

    std::map<std::string, ObjectClass> types;
    for (const WorldObject &object : _world.objects) {
        const auto [it, added] = types.try_emplace(object.type);
        if (added)
            if (const CatalogEntry *entry = _catalog.find(tag("entc"), object.type, file)) {
                if (Error err = _catalog.load(*entry, loaded))
                    return err;
                if (Error err = readClass(loaded.chunk(), it->second))
                    return err;
            }
        for (size_t i = 0; i < 3; ++i)
            _middle[i] += object.place[12 + i] / float(_world.objects.size());
        const std::string geometry = geometryOf(object, it->second);
        if (geometry.empty())
            continue;
        if (const DrawnModel *model = _assets.model(geometry, file))
            _objects.push_back({model, object.place});
    }
    return Error::success();
}

Error MapScene::addLayer(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices, Layer layer) {
    if (indices.empty())
        return Error::success();
    layer.count = uint32_t(indices.size());
    if (Error err = _renderer.createMesh(vertices, indices, layer.mesh))
        return err;
    _layers.push_back(layer);
    return Error::success();
}

// Each texture's triangles are drawn together: first every patch's first
// texture, solid, then the second and the third over it. A layer's alpha is
// its share of the weights so far, so the three mix as their weights say.
Error MapScene::loadGround(const Terrain &terrain, size_t file) {
    for (size_t layer = 0; layer < kMostPatchTextures; ++layer)
        for (size_t t = 0; t < terrain.textures.size(); ++t) {
            std::vector<gfx::Vertex> vertices;
            std::vector<uint32_t> indices;
            const float size = t < terrain.tileSizes.size() && terrain.tileSizes[t] > 0 ? terrain.tileSizes[t] : 1;
            for (const TerrainPatch &patch : terrain.patches) {
                if (layer >= patch.textures.size() || patch.textures[layer] != t)
                    continue;
                const uint32_t first = uint32_t(vertices.size());
                for (const TerrainVertex &v : patch.vertices) {
                    gfx::Vertex out{};
                    std::copy(v.position.begin(), v.position.end(), out.pos);
                    std::copy(v.normal.begin(), v.normal.end(), out.normal);
                    std::copy(v.color.begin(), v.color.end(), out.color);
                    out.uv[0] = v.position[0] / size;
                    out.uv[1] = v.position[2] / size;
                    float below = 0;
                    for (size_t i = 0; i < layer; ++i)
                        below += v.weights[i];
                    const float all = below + v.weights[layer];
                    out.color[3] = layer == 0 ? 255 : uint8_t(all > 0 ? v.weights[layer] / all * 255 : 0);
                    vertices.push_back(out);
                }
                for (const uint32_t i : patch.indices)
                    indices.push_back(first + i);
            }
            if (indices.empty())
                continue;
            if (Error err = addLayer(vertices, indices,
                                     {.texture = _assets.texture(terrain.textures[t], file), .blended = layer > 0}))
                return err;
        }
    return Error::success();
}

Error MapScene::loadWater(const Water &water, size_t file) {
    std::vector<gfx::Vertex> vertices;
    std::vector<uint32_t> indices;
    const float half = float(water.across) * water.cell / 2;
    for (int z = 0; z < water.across; ++z)
        for (int x = 0; x < water.across; ++x) {
            if (!water.cells[size_t(z) * size_t(water.across) + size_t(x)])
                continue;
            const uint32_t first = uint32_t(vertices.size());
            for (int corner = 0; corner < 4; ++corner) {
                gfx::Vertex v{};
                v.pos[0] = float(x + (corner & 1)) * water.cell - half;
                v.pos[1] = water.height;
                v.pos[2] = float(z + (corner >> 1)) * water.cell - half;
                // Its texture goes once over a cell; the game's own way of
                // laying it isn't known.
                v.uv[0] = v.pos[0] / water.cell;
                v.uv[1] = v.pos[2] / water.cell;
                v.normal[1] = 1;
                std::copy(water.color.begin(), water.color.end(), v.color);
                vertices.push_back(v);
            }
            indices.insert(indices.end(), {first, first + 2, first + 1, first + 1, first + 2, first + 3});
        }
    return addLayer(vertices, indices,
                    {.texture = _assets.texture(water.texture, file), .blended = true, .water = true});
}

// The one sky in the map's file: on Yavin its name isn't what the world says.
void MapScene::loadSky(size_t file) {
    for (const CatalogEntry &entry : _catalog.entries()) {
        if (entry.file != file || entry.tag != tag("sky_"))
            continue;
        LoadedChunk loaded;
        ConfigItem sky;
        if (_catalog.load(entry, loaded) || readConfig(loaded.chunk(), sky))
            continue;
        if (const ConfigItem *info = sky.find("SkyInfo")) {
            _light.fog = colorOf(info->find("FogColor"), _light.fog);
            _light.ambient = colorOf(info->find("AmbientColor"), _light.ambient);
            if (const ConfigItem *range = info->find("FogRange"); range && range->number(1) > 0) {
                _light.fogNear = range->number(0);
                _light.fogFar = range->number(1);
            }
        }
        if (const ConfigItem *sun = sky.find("SunInfo")) {
            _light.sun = colorOf(sun->find("Color"), _light.sun);
            if (const ConfigItem *angle = sun->find("Angle")) {
                const float across = angle->number(0) * kDegrees;
                const float up = -angle->number(1) * kDegrees;
                _light.toSun = {maths::cos(up) * maths::sin(across), maths::sin(up),
                                maths::cos(up) * maths::cos(across)};
            }
        }
        if (const ConfigItem *dome = sky.find("DomeInfo"))
            for (const ConfigItem &item : dome->items)
                if (item.name == hashName("DomeModel"))
                    if (const ConfigItem *geometry = item.find("Geometry"); geometry && !geometry->text(0).empty())
                        if (const DrawnModel *model = _assets.model(geometry->text(0), file))
                            _domes.push_back(model);
    }
}

Color MapScene::farColor() const {
    const auto part = [&](size_t i) { return uint8_t(std::clamp(_light.fog[i], 0.0f, 1.0f) * 255); };
    return {part(0), part(1), part(2)};
}

void MapScene::draw(const gfx::Vec3 &eye, const Shown &shown) {
    Light light = _light;
    if (!shown.fog)
        light.fogFar = 0;
    if (shown.sky)
        for (const DrawnModel *dome : _domes)
            _assets.drawSky(*dome);
    const auto layers = [&](bool water) {
        for (const Layer &layer : _layers) {
            if (layer.water != water)
                continue;
            gfx::DrawCall call;
            call.mesh = layer.mesh;
            call.indexCount = layer.count;
            call.texture = layer.texture;
            call.rgbSource = gfx::ColorSource::kVertex;
            call.fogColor = light.fog;
            call.fogNear = light.fogNear;
            call.fogFar = light.fogFar;
            if (layer.blended) {
                call.alphaSource = gfx::ColorSource::kVertex;
                call.state.src = gfx::Blend::kSrcAlpha;
                call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
                call.state.depthWrite = false;
            }
            if (water)
                call.state.cull = gfx::Cull::kNone;
            else
                call.color = {kGroundLight, kGroundLight, kGroundLight, 1};
            _renderer.draw(call);
        }
    };
    if (shown.ground)
        layers(false);
    if (shown.objects)
        for (const Object &o : _objects)
            _assets.draw(*o.model, o.place, o.model->rest, light, Pass::kOpaque);
    if (shown.water)
        layers(true);
    if (!shown.objects)
        return;
    std::vector<std::pair<float, const Object *>> far;
    for (const Object &o : _objects) {
        float square = 0;
        for (size_t i = 0; i < 3; ++i)
            square += (o.place[12 + i] - eye[i]) * (o.place[12 + i] - eye[i]);
        far.emplace_back(square, &o);
    }
    std::stable_sort(far.begin(), far.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (const auto &[square, o] : far)
        _assets.draw(*o->model, o->place, o->model->rest, light, Pass::kTranslucent);
}

void MapScene::clear() {
    for (const Layer &layer : _layers)
        _renderer.destroyMesh(layer.mesh);
    _layers.clear();
    _objects.clear();
    _domes.clear();
    _assets.clear();
    _world = {};
    _light = {};
    _middle = {};
}

} // namespace reluva::zero
