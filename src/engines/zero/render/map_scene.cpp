// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/map_scene.h"

#include "common/fs.h"
#include "common/maths.h"
#include "engines/zero/battle/vehicle_class.h"
#include "engines/zero/formats/config.h"

#include <algorithm>
#include <sstream>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>

namespace reluva::zero {

namespace {

const std::string kModelExtension = ".msh";
// The light on the ground is kept halved: 128 is full, and a few places are
// brighter.
constexpr float kGroundLight = 2;
// How far off the ground's detail is gone: eight cells, at most this many
// metres (0x626fe7).
constexpr float kMostDetail = 48;
// A thing's middle can be this much further off than its depth along the
// view, at the corners of a wide picture.
constexpr float kCorner = 1.5f;
// Things are drawn farthest first, but what's about as far off, to an eighth
// of its distance, model by model: changing the textures for each costs more
// than drawing it.
constexpr float kBands = 8;

// A row of gfx::Shading::map that takes its coordinate from x or z in the
// world, going from 0 to 1 over `size` metres.
std::array<float, 4> alongX(float size, float offset = 0) {
    return {1 / size, 0, 0, offset};
}
std::array<float, 4> alongZ(float size, float offset = 0) {
    return {0, 0, 1 / size, offset};
}

float wrapped(float v) {
    return v - std::floor(v);
}

gfx::Vec3 cross(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

gfx::Vec3 normalized(const gfx::Vec3 &v) {
    const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return length > 0 ? gfx::Vec3{v[0] / length, v[1] / length, v[2] / length} : gfx::Vec3{0, 1, 0};
}

float distance(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    float square = 0;
    for (size_t i = 0; i < 3; ++i)
        square += (a[i] - b[i]) * (a[i] - b[i]);
    return std::sqrt(square);
}

int bandOf(float away) {
    return int(maths::log(std::max(away, 1.0f)) * kBands);
}

// How far in front of the viewer a place is.
float depthOf(const gfx::Vec3 &at, const gfx::Vec3 &eye, const Facing &facing) {
    float depth = 0;
    for (size_t i = 0; i < 3; ++i)
        depth += (eye[i] - at[i]) * facing.back[i];
    return depth;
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
    std::string name = valueOf(object.properties, "GeometryName");
    if (name.empty())
        name = type.value("GeometryName");
    if (fs::toLower(name).ends_with(kModelExtension))
        name.resize(name.size() - kModelExtension.size());
    return name;
}

Error MapScene::load(size_t file, bool forBattle) {
    clear();
    LoadedChunk loaded;
    Terrain terrain;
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
        if (Error err = readTerrain(loaded.chunk(), terrain))
            return err;
    }
    loadSky(file);
    if (_sky.ground) {
        if (Error err = loadGround(terrain, file))
            return err;
        if (Error err = loadFarGround(terrain, file))
            return err;
        loadPlants(terrain, file);
    }
    if (Error err = loadWater(terrain, file))
        return err;

    ConfigItem effects;
    settings(tag("fx__"), file, effects);
    _air.load(readAir(effects), _world, terrain, _sky.toSun, file);

    for (const WorldObject &object : _world.objects) {
        const ObjectClass &type = *classOf(object.type, file);
        for (size_t i = 0; i < 3; ++i)
            _middle[i] += object.place[12 + i] / float(_world.objects.size());
        _air.place(object, type);
        addLamp(type, object.place);
        const std::string base = fs::toLower(type.base);
        if (base == "grasspatch" || base == "leafpatch") {
            growPatch(patchOf(object.type, file), {object.place[12], object.place[13], object.place[14]});
            continue;
        }
        const std::string geometry = geometryOf(object, type);
        if (geometry.empty() || (forBattle && isVehicle(type)))
            continue;
        if (const DrawnModel *model = _assets.model(geometry, file)) {
            _objects.push_back({model, _assets.farModel(geometry, file), 0, object.place});
            hang(type, *model, object.place, file);
        }
    }
    std::map<const void *, size_t> kinds;
    const auto kindOf = [&kinds](const void *thing) { return kinds.try_emplace(thing, kinds.size()).first->second; };
    for (Object &object : _objects)
        object.kind = kindOf(object.model);
    for (Growing &plant : _plants)
        plant.kind = plant.patch ? kindOf(plant.patch) : kindOf(plant.model);
    return Error::success();
}

// The patches that mix the same textures are drawn together, their shares in
// the vertices' second texture coordinates.
Error MapScene::loadGround(const Terrain &terrain, size_t file) {
    struct Same {
        std::vector<gfx::Vertex> vertices;
        std::vector<uint32_t> indices;
    };
    std::map<std::vector<size_t>, Same> groups;
    for (const TerrainPatch &patch : terrain.patches) {
        Same &group = groups[{patch.textures.begin(), patch.textures.end()}];
        const uint32_t first = uint32_t(group.vertices.size());
        for (const TerrainVertex &v : patch.vertices) {
            gfx::Vertex out{};
            std::copy(v.position.begin(), v.position.end(), out.pos);
            std::copy(v.normal.begin(), v.normal.end(), out.normal);
            std::copy(v.color.begin(), v.color.end(), out.color);
            out.color[3] = 255;
            out.uv2[0] = v.weights[0];
            out.uv2[1] = v.weights[1];
            group.vertices.push_back(out);
        }
        for (const uint32_t i : patch.indices)
            group.indices.push_back(first + i);
    }
    for (const auto &[textures, group] : groups) {
        if (group.indices.empty())
            continue;
        Ground ground;
        ground.count = uint32_t(group.indices.size());
        ground.sizes.fill(1);
        for (size_t i = 0; i < textures.size() && i < kMostPatchTextures; ++i) {
            const size_t t = textures[i];
            if (t < terrain.textures.size())
                ground.textures[i] = _assets.texture(terrain.textures[t], file);
            if (t < terrain.tileSizes.size() && terrain.tileSizes[t] > 0)
                ground.sizes[i] = terrain.tileSizes[t];
        }
        if (Error err = _renderer.createMesh(group.vertices, group.indices, ground.mesh))
            return err;
        _ground.push_back(ground);
    }
    _groundDetail = _assets.texture(terrain.detail, file);
    _groundCell = terrain.cell > 0 ? terrain.cell : 1;
    return Error::success();
}

Error MapScene::loadFarGround(const Terrain &terrain, size_t file) {
    if (terrain.far.indices.empty() || _sky.farTexture.empty() || !_sky.hasFar())
        return Error::success();
    std::vector<gfx::Vertex> vertices;
    float most = 1;
    for (const gfx::Vec3 &position : terrain.far.positions) {
        gfx::Vertex v{};
        std::copy(position.begin(), position.end(), v.pos);
        v.normal[1] = 1;
        std::fill(std::begin(v.color), std::end(v.color), uint8_t(255));
        vertices.push_back(v);
        most = std::max({most, std::abs(position[0]), std::abs(position[2])});
    }
    _farGround.count = uint32_t(terrain.far.indices.size());
    _farGround.texture = _assets.texture(_sky.farTexture, file);
    _farGround.detail = _assets.texture(_sky.farDetail, file);
    _farGround.size = most * 2;
    _farGround.cell = terrain.cell > 0 ? terrain.cell : 1;
    return _renderer.createMesh(vertices, terrain.far.indices, _farGround.mesh);
}

Error MapScene::loadWater(const Terrain &terrain, size_t file) {
    ConfigItem effects;
    if (terrain.water.empty() || !settings(tag("fx__"), file, effects))
        return Error::success();
    _waterLook = readWaterLook(effects);
    for (const Water &water : terrain.water) {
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
                    v.uv[0] = float((x + (corner & 1)) * water.units);
                    v.uv[1] = float((z + (corner >> 1)) * water.units);
                    v.normal[1] = 1;
                    std::fill(std::begin(v.color), std::end(v.color), uint8_t(255));
                    vertices.push_back(v);
                }
                indices.insert(indices.end(), {first, first + 2, first + 1, first + 1, first + 2, first + 3});
            }
        if (indices.empty())
            continue;
        Sea sea;
        sea.count = uint32_t(indices.size());
        if (Error err = _renderer.createMesh(vertices, indices, sea.mesh))
            return err;
        _seas.push_back(sea);
    }
    _waterTexture = _assets.texture(_waterLook.texture, file);
    for (int i = 0; i < _waterLook.glintCount; ++i)
        _glints.push_back(_assets.texture(_waterLook.glints + std::to_string(i), file));
    return Error::success();
}

bool MapScene::settings(uint32_t wanted, size_t file, ConfigItem &out) const {
    for (const CatalogEntry &entry : _catalog.entries()) {
        LoadedChunk loaded;
        if (entry.file == file && entry.tag == wanted && !_catalog.load(entry, loaded) &&
            !readConfig(loaded.chunk(), out))
            return true;
    }
    return false;
}

// The setting whose first value is the text "Water", of an "fx__" chunk's.
void MapScene::loadSky(size_t file) {
    ConfigItem config;
    if (!settings(tag("sky_"), file, config))
        return;
    _sky = readSky(config);
    for (const SkyDome &dome : _sky.domes)
        if (const DrawnModel *model = _assets.model(dome.geometry, file))
            _domes.push_back({model, dome.offset, dome.movement});
}

const MapScene::Patch *MapScene::patchOf(const std::string &name, size_t file) {
    const auto [it, added] = _patches.try_emplace(fs::toLower(name));
    Patch &patch = it->second;
    if (!added)
        return patch.mesh ? &patch : nullptr;
    const CatalogEntry *entry = _catalog.find(tag("entc"), name, file);
    LoadedChunk loaded;
    ObjectClass type;
    if (!entry || _catalog.load(*entry, loaded) || readClass(loaded.chunk(), type) ||
        !patch.plant.grow(type, _sky.toSun) || !patch.plant.size())
        return nullptr;
    const std::vector<uint32_t> indices = patch.plant.indices();
    patch.count = uint32_t(indices.size());
    patch.texture = _assets.texture(patch.plant.texture(), file);
    if (Error err = _renderer.createMesh(patch.plant.cards({}, 0), indices, patch.mesh))
        _assets.report(name + ": " + err.message);
    return patch.mesh ? &patch : nullptr;
}

// Patches aren't turned with what they're on: one class of Naboo's vines
// spreads along the world's x, and another along its z.
void MapScene::growPatch(const Patch *patch, const gfx::Vec3 &at) {
    if (!patch)
        return;
    Growing one;
    one.patch = patch;
    one.distance = patch->plant.distance(_sky.nearEnd);
    one.fadeNear = patch->plant.fadeNear(one.distance);
    one.place = gfx::identity();
    std::copy(at.begin(), at.end(), one.place.begin() + 12);
    _plants.push_back(one);
}

void MapScene::hang(const ObjectClass &type, const DrawnModel &model, const gfx::Mat4 &place, size_t file) {
    std::string effect;
    std::string thing;
    for (const auto &[name, value] : type.properties) {
        if (name == hashName("AttachODF")) {
            thing = value;
            effect.clear();
        } else if (name == hashName("AttachEffect")) {
            effect = value;
            thing.clear();
        } else if (name == hashName("AttachToHardPoint")) {
            const int bone = model.skeleton.find(value.substr(0, value.find(' ')));
            const gfx::Mat4 at = bone < 0 ? place : gfx::multiply(place, model.rest[size_t(bone)]);
            if (!effect.empty())
                _effects.push_back({effect, at});
            if (thing.empty())
                continue;
            growPatch(patchOf(thing, file), {at[12], at[13], at[14]});
            const ObjectClass &hung = *classOf(thing, file);
            addLamp(hung, at);
            WorldObject object;
            object.type = thing;
            object.place = at;
            _air.place(object, hung);
        }
    }
}

const ObjectClass *MapScene::classOf(const std::string &name, size_t file) {
    const auto [it, added] = _types.try_emplace(fs::toLower(name));
    if (!added)
        return &it->second;
    LoadedChunk loaded;
    if (const CatalogEntry *entry = _catalog.find(tag("entc"), name, file)) {
        Error err = _catalog.load(*entry, loaded);
        if (!err)
            err = readClass(loaded.chunk(), it->second);
        if (err)
            _assets.report(name + ": " + err.message);
    }
    return &it->second;
}

// A `Light`'s light all round. What's `Static` is in the models' own colours
// already.
void MapScene::addLamp(const ObjectClass &type, const gfx::Mat4 &place) {
    if (fs::toLower(type.base) != "light" || type.value("Static") == "1")
        return;
    Lamp lamp;
    std::istringstream(type.value("OmniRadius")) >> lamp.light.radius;
    if (lamp.light.radius <= 0)
        return;
    lamp.light.position = {place[12], place[13], place[14]};
    std::istringstream color(type.value("Color"));
    for (float &part : lamp.light.color) {
        color >> part;
        part /= 255;
    }
    if (type.value("FlickerType") == "Flicker")
        std::istringstream(type.value("FlickerPeriod")) >> lamp.flicker;
    _ownLamps.push_back(lamp);
}

void MapScene::addLamps(const gfx::Vec3 &eye, Light &light) const {
    constexpr float kFar = 100; // from the edge of its light
    constexpr float kLeast = 0.6f;
    std::vector<std::pair<float, const Lamp *>> near;
    for (const Lamp &lamp : _ownLamps)
        if (const float away = distance(lamp.light.position, eye) - lamp.light.radius; away < kFar)
            near.emplace_back(away, &lamp);
    std::stable_sort(near.begin(), near.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[away, lamp] : near) {
        if (size_t(light.lampCount) >= light.lamps.size())
            return;
        gfx::VertexLight &out = light.lamps[size_t(light.lampCount++)];
        out = lamp->light;
        if (lamp->flicker <= 0)
            continue;
        // Two waves that don't fit together look like chance.
        const float time = light.seconds / lamp->flicker;
        const float wave = (maths::sin(time) + maths::sin(time * 1.7f)) / 4 + 0.5f;
        for (float &part : out.color)
            part *= kLeast + (1 - kLeast) * wave;
    }
}

void MapScene::loadPlants(const Terrain &terrain, size_t file) {
    ConfigItem config;
    if (terrain.foliage.empty() || !settings(tag("prp_"), file, config))
        return;
    const std::vector<FoliageLayer> layers = readFoliageLayers(config);
    // What each kind draws, by layer; nothing where it's missing.
    std::vector<std::vector<Growing>> kinds;
    for (const FoliageLayer &layer : layers) {
        std::vector<Growing> &out = kinds.emplace_back();
        for (const FoliageKind &kind : layer.kinds) {
            Growing &one = out.emplace_back();
            one.distance = kind.distance;
            const uint32_t name = kind.patch ? kind.patch : kind.model;
            if (const CatalogEntry *entry = _catalog.findHashed(tag(kind.patch ? "entc" : "modl"), name, file)) {
                if (kind.patch)
                    one.patch = patchOf(entry->name, file);
                else
                    one.model = _assets.model(entry->name, file);
            }
            if (one.patch) {
                one.fadeNear = one.patch->plant.fadeNear(kind.distance);
            } else if (one.model) {
                // Models are seen somewhat further than the setting says (0x563617).
                one.fadeNear = kind.distance;
                one.distance = kind.distance * 1.45f;
            } else {
                char text[64];
                std::snprintf(text, sizeof text, "no plant 0x%08x", unsigned(name));
                _assets.report(text);
            }
        }
    }
    const GroundGrid ground(terrain);
    for (const Plant &plant : placePlants(terrain.foliage, layers)) {
        const FoliageKind &kind = layers[plant.layer].kinds[plant.kind];
        Growing one = kinds[plant.layer][plant.kind];
        if (!one.model && !one.patch)
            continue;
        // The ground under it, by three places (0x562b11).
        gfx::Vec3 at{plant.x, ground.height(plant.x, plant.z), plant.z};
        const float back = ground.height(plant.x, plant.z + 4);
        const float left = ground.height(plant.x - 3, plant.z - 3);
        const float right = ground.height(plant.x + 3, plant.z - 3);
        if (one.patch)
            at[1] = (back + left + right) / 3;
        const float level = 1 - kind.upright;
        const gfx::Vec3 up = normalized({(left - right) / 6 * level, 1, ((left + right) / 2 - back) / 7 * level});
        const float turn = one.model ? plant.turn : 0;
        const gfx::Vec3 x = normalized(cross(up, {maths::sin(turn), 0, maths::cos(turn)}));
        const gfx::Vec3 z = cross(x, up);
        const float s = kind.scale;
        one.place = {x[0] * s, x[1] * s, x[2] * s, 0, up[0] * s, up[1] * s, up[2] * s, 0,
                     z[0] * s, z[1] * s, z[2] * s, 0, at[0],     at[1],     at[2],     1};
        // As light as the ground, but never dark (0x563180).
        const float light = ground.light(plant.x, plant.z) + (one.model ? 0.5f : 0.0f);
        const float shade = std::min(1.0f, light * 0.7f + 0.6f);
        for (size_t i = 0; i < 3; ++i)
            one.color[i] = plant.color[i] * shade;
        _plants.push_back(one);
    }
}

Color MapScene::farColor() const {
    const gfx::Vec3 &fog = _sky.hasFar() ? _sky.fog : _sky.nearFog;
    const auto part = [&](size_t i) { return uint8_t(fog[i] * 255); };
    return {part(0), part(1), part(2)};
}

void MapScene::drawGround(const Light &light) {
    for (const Ground &ground : _ground) {
        gfx::Shading shading = light.shading();
        shading.kind = gfx::Shading::Kind::kMix;
        shading.textures = {ground.textures[1], ground.textures[2], _groundDetail};
        shading.mapFromWorld = true;
        for (size_t i = 0; i < kMostPatchTextures; ++i)
            shading.map[i] = {alongX(ground.sizes[i]), alongZ(ground.sizes[i])};
        shading.map[3] = {alongX(_groundCell), alongZ(_groundCell)};
        shading.detailFar = std::min(kMostDetail, _groundCell * 8);
        shading.detailNear = shading.detailFar / 2;
        // All its light is worked out beforehand: the program gives what has
        // such light a black ambient, and no sun (0x5fea74).
        shading.vertexColors = gfx::Shading::VertexColors::kLight;
        shading.vertexLightScale = kGroundLight;
        shading.mostLight = kGroundLight;
        shading.ambientTop = shading.ambientBottom = {};
        shading.sun = {};
        shading.textureAlpha = false;
        gfx::DrawCall call;
        call.mesh = ground.mesh;
        call.indexCount = ground.count;
        call.texture = ground.textures[0];
        call.shading = &shading;
        if (light.fadeFar > 0) {
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        }
        _renderer.draw(call);
    }
}

void MapScene::drawSea(const Light &light) {
    // A texture so many times a unit, moving so many units a second.
    const auto moving = [&](const std::array<float, 2> &tiles, const std::array<float, 2> &speed) {
        return std::array<std::array<float, 4>, 2>{{{tiles[0], 0, 0, tiles[0] * wrapped(speed[0] * light.seconds)},
                                                    {0, tiles[1], 0, tiles[1] * wrapped(speed[1] * light.seconds)}}};
    };
    gfx::Shading shading = light.shading();
    shading.vertexColors = gfx::Shading::VertexColors::kTint;
    shading.ambientTop = shading.ambientBottom = {1, 1, 1};
    shading.sun = {};
    shading.map[0] = moving(_waterLook.tiles, _waterLook.speed);
    if (const size_t count = _glints.size()) {
        const float frame = light.seconds * _waterLook.glintsPerSecond;
        shading.kind = gfx::Shading::Kind::kGlint;
        shading.textures[0] = _glints[size_t(frame) % count];
        shading.textures[1] = _glints[(size_t(frame) + 1) % count];
        shading.glintMix = wrapped(frame);
        shading.map[1] = shading.map[2] = moving(_waterLook.glintTiles, _waterLook.glintSpeed);
        shading.shine = light.sun;
    }
    for (const Sea &sea : _seas) {
        gfx::DrawCall call;
        call.mesh = sea.mesh;
        call.indexCount = sea.count;
        call.texture = _waterTexture;
        call.color = _waterLook.color;
        call.shading = &shading;
        call.state.src = gfx::Blend::kSrcAlpha;
        call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        call.state.depthWrite = false;
        call.state.cull = gfx::Cull::kNone;
        _renderer.draw(call);
    }
}

// The parts of `pass` of what's between `from` and `to` metres off, from the
// furthest on.
void MapScene::drawObjects(const gfx::Vec3 &eye, const Facing &facing, const Light &light, float from, float to,
                           Pass pass, const DrawnModel *Object::*shows) {
    struct Seen {
        int band;
        float away;
        const Object *object;
    };
    std::vector<Seen> seen;
    for (const Object &o : _objects) {
        const DrawnModel *model = o.*shows;
        if (!model)
            continue;
        const gfx::Vec3 centre = gfx::transformPoint(o.place, model->centre);
        const float away = distance(centre, eye);
        if (depthOf(centre, eye, facing) > -model->radius && away + model->radius >= from &&
            away - model->radius <= to * kCorner)
            seen.push_back({bandOf(away), away, &o});
    }
    std::stable_sort(seen.begin(), seen.end(), [](const Seen &a, const Seen &b) {
        if (a.band != b.band)
            return a.band > b.band;
        if (a.object->kind != b.object->kind)
            return a.object->kind < b.object->kind;
        return a.away > b.away;
    });
    for (const auto &[band, away, o] : seen)
        _assets.draw(*(o->*shows), o->place, (o->*shows)->rest, light, pass);
}

void MapScene::drawFar(const gfx::Vec3 &eye, const Facing &facing, const Shown &shown, const Light &light) {
    if (shown.ground && _farGround.mesh) {
        gfx::Shading shading = light.shading();
        shading.ambientTop = shading.ambientBottom = {1, 1, 1};
        shading.sun = {};
        shading.mapFromWorld = true;
        // Half a cell aside, one way along x and the other along z (0x625730).
        const float aside = _farGround.cell / _farGround.size / 2;
        shading.map[0] = {alongX(_farGround.size, aside - 0.5f), alongZ(_farGround.size, -aside - 0.5f)};
        if (_farGround.detail) {
            shading.kind = gfx::Shading::Kind::kDetail;
            shading.textures[0] = _farGround.detail;
            const float size = _farGround.cell / _sky.farDetailScale;
            shading.map[1] = {alongX(size), alongZ(size)};
        }
        gfx::DrawCall call;
        call.mesh = _farGround.mesh;
        call.indexCount = _farGround.count;
        call.texture = _farGround.texture;
        call.shading = &shading;
        _renderer.draw(call);
    }
    if (shown.objects)
        for (const Pass pass : {Pass::kOpaque, Pass::kTranslucent})
            drawObjects(eye, facing, light, _sky.nearFade, _sky.farEnd, pass, &Object::far);
}

void MapScene::drawPlants(const gfx::Vec3 &eye, const Facing &facing, const Light &light) {
    for (auto &[name, patch] : _patches)
        if (patch.mesh)
            if (Error err = _renderer.setMeshVertices(patch.mesh, patch.plant.cards(facing, light.seconds)))
                _assets.report(name + ": " + err.message);
    struct Seen {
        int band;
        float away;
        const Growing *plant;
    };
    std::vector<Seen> seen;
    for (const Growing &plant : _plants) {
        const gfx::Vec3 at{plant.place[12], plant.place[13], plant.place[14]};
        const float radius = plant.patch ? plant.patch->plant.radius() : plant.model->radius * 2;
        const float away = distance(at, eye);
        const float most = light.fadeFar > 0 ? std::min(light.fadeFar, plant.distance) : plant.distance;
        if (depthOf(at, eye, facing) > -radius && away < most + radius)
            seen.push_back({bandOf(away), away, &plant});
    }
    std::stable_sort(seen.begin(), seen.end(), [](const Seen &a, const Seen &b) {
        if (a.band != b.band)
            return a.band > b.band;
        if (a.plant->kind != b.plant->kind)
            return a.plant->kind < b.plant->kind;
        return a.away > b.away;
    });
    for (const auto &[band, away, plant] : seen) {
        Light own = light;
        const bool fades = light.fadeFar > 0;
        own.fadeNear = fades ? std::min(light.fadeNear, plant->fadeNear) : plant->fadeNear;
        own.fadeFar = fades ? std::min(light.fadeFar, plant->distance) : plant->distance;
        if (plant->patch)
            _assets.drawCards(plant->patch->mesh, plant->patch->count, plant->patch->texture, plant->place, own,
                              plant->color);
        else
            _assets.drawPlant(*plant->model, plant->place, own, plant->color);
    }
}

void MapScene::setLamps(const std::vector<gfx::VertexLight> &lamps) {
    _lamps = lamps;
}

void MapScene::draw(const gfx::Vec3 &eye, const Facing &facing, const Shown &shown, float seconds,
                    const Others &others) {
    if (shown.sky)
        for (const Dome &dome : _domes) {
            gfx::Mat4 place = gfx::identity();
            for (size_t i = 0; i < 3; ++i)
                place[12 + i] = eye[i] * dome.movement;
            place[13] += dome.offset * (1 - dome.movement);
            _assets.drawSky(*dome.model, place, shown.air ? _air.sky() : 1);
        }

    Light near;
    near.ambientTop = _sky.ambientTop;
    near.ambientBottom = _sky.ambientBottom;
    near.sun = _sky.sun;
    near.toSun = _sky.toSun;
    near.seconds = seconds;
    if (shown.air)
        _air.shine(near);
    // Two scenes, the far one coarse and fogged; the near one fades out
    // over it.
    if (_sky.hasFar()) {
        Light far = near;
        far.showFrom = _sky.nearFade;
        if (shown.fog) {
            far.fog = _sky.fog;
            far.fogNear = _sky.fogNear;
            far.fogFar = _sky.fogFar;
        }
        drawFar(eye, facing, shown, far);
        _renderer.clearDepth();
        near.fadeNear = _sky.nearFade;
        near.fadeFar = _sky.nearEnd;
    } else if (shown.fog) {
        near.fog = _sky.nearFog;
        near.fogNear = _sky.nearFade;
        near.fogFar = _sky.nearEnd;
    }
    for (const gfx::VertexLight &lamp : _lamps)
        if (size_t(near.lampCount) < near.lamps.size())
            near.lamps[size_t(near.lampCount++)] = lamp;
    addLamps(eye, near);
    if (shown.ground)
        drawGround(near);
    if (shown.objects)
        drawObjects(eye, facing, near, 0, _sky.nearEnd, Pass::kOpaque);
    if (others)
        others(near, Pass::kOpaque);
    if (shown.plants)
        drawPlants(eye, facing, near);
    if (shown.water)
        drawSea(near);
    if (shown.objects)
        drawObjects(eye, facing, near, 0, _sky.nearEnd, Pass::kTranslucent);
    if (shown.air)
        _air.drawFar(eye, facing, near);
    if (others)
        others(near, Pass::kTranslucent);
    if (shown.air)
        _air.drawRain(eye, facing, near);
}

void MapScene::clear() {
    for (const Ground &ground : _ground)
        _renderer.destroyMesh(ground.mesh);
    if (_farGround.mesh)
        _renderer.destroyMesh(_farGround.mesh);
    for (const Sea &sea : _seas)
        _renderer.destroyMesh(sea.mesh);
    _ground.clear();
    _farGround = {};
    _seas.clear();
    _waterLook = {};
    _waterTexture = 0;
    _glints.clear();
    for (const auto &[name, patch] : _patches)
        if (patch.mesh)
            _renderer.destroyMesh(patch.mesh);
    _plants.clear();
    _patches.clear();
    _objects.clear();
    _domes.clear();
    _effects.clear();
    _ownLamps.clear();
    _types.clear();
    _air.clear();
    _assets.clear();
    _world = {};
    _sky = {};
    _middle = {};
}

} // namespace reluva::zero
