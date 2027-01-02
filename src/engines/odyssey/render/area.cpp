// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/render/area.h"

#include "engines/odyssey/formats/bwm.h"
#include "engines/odyssey/formats/lyt.h"
#include "engines/odyssey/formats/resource_type.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"

#include <algorithm>
#include <charconv>
#include <random>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <set>
#include <system_error>

namespace reluva::odyssey {

namespace {

const uint16_t kIFOType = resourceTypeOf("ifo");
const uint16_t kAREType = resourceTypeOf("are");
const uint16_t kGITType = resourceTypeOf("git");
const uint16_t kLYTType = resourceTypeOf("lyt");
const uint16_t kVISType = resourceTypeOf("vis");
const uint16_t kWOKType = resourceTypeOf("wok");
const uint16_t kPWKType = resourceTypeOf("pwk");
const uint16_t kDWKType = resourceTypeOf("dwk");

// Whether the segments ab and cd cross, seen from above.
bool crosses(const std::array<float, 3> &a, const std::array<float, 3> &b, const std::array<float, 3> &c,
             const std::array<float, 3> &d) {
    const auto side = [](const std::array<float, 3> &p, const std::array<float, 3> &q, const std::array<float, 3> &r) {
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0]);
    };
    const float d1 = side(c, d, a);
    const float d2 = side(c, d, b);
    const float d3 = side(a, b, c);
    const float d4 = side(a, b, d);
    return ((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0)) && d1 != 0 && d2 != 0 && d3 != 0 && d4 != 0;
}

// Whether p lies on the triangle, seen from above.
bool over(const std::array<std::array<float, 3>, 3> &t, const std::array<float, 3> &p) {
    const auto side = [&](size_t i) {
        const auto &a = t[i];
        const auto &b = t[(i + 1) % 3];
        return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
    };
    const float s0 = side(0);
    const float s1 = side(1);
    const float s2 = side(2);
    return (s0 > 0 && s1 > 0 && s2 > 0) || (s0 < 0 && s1 < 0 && s2 < 0);
}
const uint16_t kTwoDAType = resourceTypeOf("2da");

constexpr float kPi = 3.14159265f;

} // namespace

std::vector<std::string> modulesIn(const std::filesystem::path &root) {
    std::vector<std::string> out;
    const auto dir = fs::findDirectory(root, "modules");
    if (!dir)
        return out;
    std::set<std::string> seen;
    std::error_code ec;
    for (auto it = std::filesystem::directory_iterator(*dir, ec); !ec && it != std::filesystem::directory_iterator();
         it.increment(ec)) {
        const std::string ext = fs::toLower(it->path().extension().string());
        const std::string stem = it->path().stem().string();
        if ((ext == ".rim" || ext == ".mod") &&
            !(stem.size() > 2 && fs::toLower(stem.substr(stem.size() - 2)) == "_s") &&
            seen.insert(fs::toLower(stem)).second)
            out.push_back(stem);
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const std::string &a, const std::string &b) { return fs::windowsNameLess(a, b); });
    return out;
}

void Area::load(const std::string &module, gfx::Renderer3D &renderer, TextureCache &textures) {
    release();
    _renderer = &renderer;
    _textures = &textures;
    if (Error err = _resources.loadModule(module)) {
        _error = err.message;
        return;
    }
    GFF ifo;
    if (!readGFF("module", kIFOType, ifo) || ifo.root().getList("Mod_Area_list").empty()) {
        _error = "module.ifo names no area";
        return;
    }
    _area = ifo.root().getList("Mod_Area_list")[0].getString("Area_Name");
    const GFFStruct &top = ifo.root();
    _entry = {top.getFloat("Mod_Entry_X"), top.getFloat("Mod_Entry_Y"), top.getFloat("Mod_Entry_Z")};
    _entryFacing = {top.getFloat("Mod_Entry_Dir_X", 1), top.getFloat("Mod_Entry_Dir_Y")};
    GFF are;
    if (readGFF(_area, kAREType, are)) {
        const GFFLocString n = are.root().getLocString("Name");
        if (!n.substrings.empty())
            _name = n.substrings[0].text;
        else if (_talk && n.strRef < _talk->size())
            _name = std::string(_talk->entry(n.strRef).text);
        // Red in the low byte, as in Neverwinter Nights' areas (published).
        const auto rgb = [](int64_t v) {
            const auto c = uint32_t(v);
            return gfx::Vec3{float(c & 0xff) / 255, float((c >> 8) & 0xff) / 255, float((c >> 16) & 0xff) / 255};
        };
        _ambient = rgb(are.root().getInt("DynAmbientColor"));
        _shadowOpacity = std::clamp(float(are.root().getInt("ShadowOpacity")) / 255.0f, 0.0f, 1.0f);
        readCameraStyle(are.root().getInt("CameraStyle"));
        // Whether a night area takes the moon's fields isn't traced (guessed).
        const char *const prefix = are.root().getInt("IsNight") ? "Moon" : "Sun";
        const GFFStruct &top = are.root();
        const std::string grass = top.getString("Grass_TexName");
        if (!grass.empty() && _textures) {
            _grassTexture = _textures->get(grass).id;
            _grassDensity = top.getFloat("Grass_Density");
            _grassSize = top.getFloat("Grass_QuadSize");
            _grassQuarters = {top.getFloat("Grass_Prob_LL"), top.getFloat("Grass_Prob_LR"),
                              top.getFloat("Grass_Prob_UL"), top.getFloat("Grass_Prob_UR")};
        }
        if (are.root().getInt((std::string(prefix) + "FogOn").c_str())) {
            _fog.color = rgb(are.root().getInt((std::string(prefix) + "FogColor").c_str()));
            _fog.near = are.root().getFloat((std::string(prefix) + "FogNear").c_str());
            _fog.far = are.root().getFloat((std::string(prefix) + "FogFar").c_str());
        }
    }
    loadRooms();
    loadObjects();
    for (Placed &p : _placed)
        // At about a person's middle, above where it stands (guessed).
        p.lighting = lightingAt({p.place[12], p.place[13], p.place[14] + 1});
}

// Which lights the game gives an object, and how it ranks them, aren't
// traced: any of the rooms', those that light it most where it stands, a
// light marked ambient-only adding to the ambient (guessed). No room
// light of the Endar Spire's is marked as affecting dynamic objects, so
// that mark isn't what lets one light them (drawing.md).
ObjectLighting Area::lightingAt(const gfx::Vec3 &p) const {
    ObjectLighting out;
    out.ambient = _ambient;
    std::vector<std::pair<float, const SceneLight *>> ranked;
    for (const SceneLight &l : _lights) {
        if (l.radius <= 0)
            continue;
        const float d2 = (l.position[0] - p[0]) * (l.position[0] - p[0]) +
                         (l.position[1] - p[1]) * (l.position[1] - p[1]) +
                         (l.position[2] - p[2]) * (l.position[2] - p[2]);
        const float near = 1 - d2 / (l.radius * l.radius);
        if (near <= 0)
            continue;
        if (l.ambientOnly) {
            for (size_t k = 0; k < 3; ++k)
                out.ambient[k] += l.color[k] * near;
            continue;
        }
        ranked.emplace_back(near * (l.color[0] + l.color[1] + l.color[2]), &l);
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    // Its shadow from the strongest light that casts them (guessed).
    for (const auto &[strength, l] : ranked)
        if (l->shadow) {
            out.casts = true;
            out.shadowFrom = l->position;
            break;
        }
    for (const auto &[strength, l] : ranked) {
        if (out.count == int(out.lights.size()))
            break;
        gfx::VertexLight &v = out.lights[size_t(out.count++)];
        v.position = l->position;
        // Hardly fading inside its radius, as the original's doors show
        // (guessed); the renderer fades a light as 1 - (d / radius)^2.
        v.radius = l->radius * 4;
        v.color = l->color;
    }
    return out;
}

void Area::release() {
    _rooms.clear();
    _placed.clear();
    _models.clear();
    if (_renderer)
        for (const WalkmeshMesh &w : _walkmeshes)
            _renderer->destroyMesh(w.mesh);
    _walkmeshes.clear();
    _ground.clear();
    _walkable.clear();
    _groundRoom.clear();
    _obstacles.clear();
    _placeables.clear();
    _placeableFaces.clear();
    _doors.clear();
    _waypoints.clear();
    _creatures.clear();
    _doorStates.clear();
    _placeableStates.clear();
    if (_renderer)
        for (const WalkmeshMesh &g : _grass)
            _renderer->destroyMesh(g.mesh);
    _grass.clear();
    _grassTexture = 0;
    _grassDensity = _grassSize = 0;
    _tables.clear();
    _visibility = Visibility();
    _area.clear();
    _name.clear();
    _error.clear();
    _entry = {};
    _entryFacing = {1, 0};
    _ambient = {};
    _fog = {};
    _shadowOpacity = 0;
    _cameraStyle = {};
    _lights.clear();
    _problems.clear();
}

size_t Area::modelsMissing() const {
    return size_t(std::count_if(_models.begin(), _models.end(), [](const auto &m) { return !m.second; }));
}

std::array<gfx::Vec3, 2> Area::walkableBox() const {
    std::array<gfx::Vec3, 2> box{};
    bool any = false;
    const bool anyWalkable = std::any_of(_rooms.begin(), _rooms.end(), [](const Room &r) { return r.walkable; });
    for (const Room &r : _rooms) {
        if (!r.model || (anyWalkable && !r.walkable))
            continue;
        for (size_t k = 0; k < 3; ++k) {
            box[0][k] = any ? std::min(box[0][k], r.box[0][k]) : r.box[0][k];
            box[1][k] = any ? std::max(box[1][k], r.box[1][k]) : r.box[1][k];
        }
        any = true;
    }
    return box;
}

// A model, read once for the area; nullptr if it doesn't read.
SceneModel *Area::model(const std::string &name) {
    if (name.empty() || name == "****")
        return nullptr;
    const std::string key = fs::toLower(name);
    if (auto it = _models.find(key); it != _models.end())
        return it->second.get();
    auto m = std::make_unique<SceneModel>();
    if (Error err = m->load(_resources, name, *_renderer, *_textures)) {
        _problems.push_back(err.message);
        m.reset();
    }
    return (_models[key] = std::move(m)).get();
}

bool Area::readGFF(const std::string &resref, uint16_t type, GFF &out) {
    std::vector<uint8_t> bytes;
    if (Error err = _resources.read(resref, type, bytes)) {
        _problems.push_back(err.message);
        return false;
    }
    if (Error err = out.read(bytes)) {
        _problems.push_back(resourceName(resref, type) + ": " + err.message);
        return false;
    }
    return true;
}

void Area::readCameraStyle(int64_t row) {
    const TwoDA &t = table("camerastyle");
    if (row < 0 || size_t(row) >= t.rows())
        return;
    const auto number = [&](const char *column, float otherwise) {
        const std::string v = cell("camerastyle", row, column);
        float f = 0;
        return std::from_chars(v.data(), v.data() + v.size(), f).ec == std::errc() ? f : otherwise;
    };
    CameraStyle &c = _cameraStyle;
    c.distance = number("distance", c.distance);
    c.pitch = number("pitch", c.pitch);
    c.height = number("height", c.height);
    c.viewAngle = number("viewangle", 0);
    if (c.viewAngle == 0)
        c.viewAngle = 55;
    c.rotation = number("rotation", c.rotation);
}

const TwoDA &Area::table(const std::string &name) {
    auto &t = _tables[name];
    if (!t) {
        t = std::make_unique<TwoDA>();
        std::vector<uint8_t> bytes;
        if (_resources.read(name, kTwoDAType, bytes) || t->parse(bytes))
            _problems.push_back(name + ".2da doesn't read");
    }
    return *t;
}

std::string Area::cell(const std::string &tableName, int64_t row, const char *column) {
    const TwoDA &t = table(tableName);
    if (row < 0 || size_t(row) >= t.rows())
        return {};
    const std::string_view v = t.cell(size_t(row), column);
    return v == "****" ? std::string() : std::string(v);
}

void Area::loadRooms() {
    std::vector<uint8_t> bytes;
    Layout layout;
    if (Error err = _resources.read(_area, kLYTType, bytes)) {
        _error = err.message;
        return;
    }
    if (Error err = layout.parse(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()))) {
        _error = _area + ".lyt: " + err.message;
        return;
    }
    if (!_resources.read(_area, kVISType, bytes))
        _visibility = Visibility(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
    for (const Layout::Placed &p : layout.rooms) {
        Room r;
        r.name = p.model;
        r.position = p.position;
        r.model = model(p.model);
        if (r.model) {
            for (const SceneLight &l : r.model->lights(placement(p.position, 0.0f)))
                _lights.push_back(l);
            const auto &b = r.model->bounds();
            for (size_t k = 0; k < 3; ++k) {
                r.box[0][k] = b[0][k] + p.position[k];
                r.box[1][k] = b[1][k] + p.position[k];
            }
            const std::vector<MDLNode> &nodes = r.model->model().nodes();
            for (size_t i = 0; i < nodes.size(); ++i) {
                const MDLMesh *mesh = nodes[i].mesh.get();
                r.lightmapped = r.lightmapped || (mesh && !mesh->lightmap.empty());
                if (!mesh || !mesh->render)
                    continue;
                const gfx::Mat4 m = r.model->nodeMatrix(int(i));
                for (const MDLFace &f : mesh->faces) {
                    std::array<std::array<float, 3>, 3> corners{};
                    bool inside = true;
                    for (size_t k = 0; k < 3; ++k) {
                        if (f.vertices[k] >= mesh->positions.size()) {
                            inside = false;
                            break;
                        }
                        const auto &v = mesh->positions[f.vertices[k]];
                        for (size_t j = 0; j < 3; ++j)
                            corners[k][j] = m[j] * v[0] + m[4 + j] * v[1] + m[8 + j] * v[2] + m[12 + j] + p.position[j];
                    }
                    if (inside)
                        _sight.push_back(corners);
                }
            }
        }
        r.walkable = addWalkmesh(p.model);
        _rooms.push_back(r);
    }
}

// A room's walkmesh, already in the area's coordinates (bwm.md), as a
// see-through mesh: walkable faces green, the rest red.
bool Area::addWalkmesh(const std::string &room) {
    std::vector<uint8_t> bytes;
    Walkmesh w;
    if (_resources.read(room, kWOKType, bytes) || w.load(bytes) || w.faces.empty())
        return false;
    const TwoDA &surfaces = table("surfacemat");
    std::vector<gfx::Vertex> vertices;
    std::vector<uint32_t> indices;
    for (size_t f = 0; f < w.faces.size(); ++f) {
        const bool walk = w.materials[f] < surfaces.rows() && surfaces.cell(w.materials[f], "walk") == "1";
        for (const uint32_t v : w.faces[f]) {
            gfx::Vertex out{};
            for (size_t k = 0; k < 3; ++k)
                out.pos[k] = w.vertices[v][k];
            out.normal[2] = 1;
            out.color[0] = walk ? 60 : 230;
            out.color[1] = walk ? 230 : 60;
            out.color[2] = 60;
            out.color[3] = 110;
            indices.push_back(uint32_t(vertices.size()));
            vertices.push_back(out);
        }
    }
    gfx::MeshId id = 0;
    if (!_renderer->createMesh(vertices, indices, id))
        _walkmeshes.push_back({id, uint32_t(indices.size()), w.faces.size()});
    growGrass(w, _rooms.size());
    std::vector<bool> walkable(w.faces.size());
    for (size_t f = 0; f < w.faces.size(); ++f)
        walkable[f] = w.materials[f] < surfaces.rows() && surfaces.cell(w.materials[f], "walk") == "1";
    _ground.push_back(std::move(w));
    _walkable.push_back(std::move(walkable));
    _groundRoom.push_back(_rooms.size());
    return true;
}

// How the game places its grass isn't traced (guessed): on each face whose
// surfacemat.2da row has `grass` 1, Grass_Density upright squares of
// Grass_QuadSize a square metre, each turned at random and showing one
// quarter of the texture, picked by the Grass_Prob_ fields. The draws are
// seeded by the room, so the same grass grows each time.
void Area::growGrass(const Walkmesh &w, size_t room) {
    if (!_grassTexture || _grassDensity <= 0 || _grassSize <= 0)
        return;
    const TwoDA &surfaces = table("surfacemat");
    std::mt19937 draws(uint32_t(room) + 1);
    const float quarterSum = _grassQuarters[0] + _grassQuarters[1] + _grassQuarters[2] + _grassQuarters[3];
    std::vector<gfx::Vertex> vertices;
    std::vector<uint32_t> indices;
    for (size_t f = 0; f < w.faces.size(); ++f) {
        if (w.materials[f] >= surfaces.rows() || surfaces.cell(w.materials[f], "grass") != "1")
            continue;
        const auto &a = w.vertices[w.faces[f][0]];
        const auto &b = w.vertices[w.faces[f][1]];
        const auto &c = w.vertices[w.faces[f][2]];
        const std::array<float, 3> ab{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const std::array<float, 3> ac{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const float cx = ab[1] * ac[2] - ab[2] * ac[1];
        const float cy = ab[2] * ac[0] - ab[0] * ac[2];
        const float cz = ab[0] * ac[1] - ab[1] * ac[0];
        const float area = std::sqrt(cx * cx + cy * cy + cz * cz) / 2;
        // The whole squares, and one more as likely as what's left over.
        const float wanted = area * _grassDensity;
        auto count = uint32_t(wanted);
        if (random::unit(draws) < wanted - float(count))
            ++count;
        for (uint32_t q = 0; q < count; ++q) {
            float s = random::unit(draws);
            float t = random::unit(draws);
            if (s + t > 1) {
                s = 1 - s;
                t = 1 - t;
            }
            const float turn = random::between(draws, 0.0f, 2 * kPi);
            float pick = random::unit(draws) * quarterSum;
            size_t quarter = 0;
            while (quarter < 3 && pick >= _grassQuarters[quarter]) {
                pick -= _grassQuarters[quarter];
                ++quarter;
            }
            // Lower quarters are the image's lower half; v runs down it.
            const float u0 = (quarter & 1) ? 0.5f : 0.0f;
            const float v0 = (quarter & 2) ? 0.0f : 0.5f;
            const float half = _grassSize / 2;
            const float dx = maths::cos(turn) * half;
            const float dy = maths::sin(turn) * half;
            const std::array<float, 3> at{a[0] + s * ab[0] + t * ac[0], a[1] + s * ab[1] + t * ac[1],
                                          a[2] + s * ab[2] + t * ac[2]};
            const auto first = uint32_t(vertices.size());
            for (int corner = 0; corner < 4; ++corner) {
                const float side = (corner & 1) ? 1.0f : -1.0f;
                const bool top = corner >= 2;
                gfx::Vertex v{};
                v.pos[0] = at[0] + side * dx;
                v.pos[1] = at[1] + side * dy;
                v.pos[2] = at[2] + (top ? _grassSize : 0.0f);
                v.normal[2] = 1;
                v.uv[0] = u0 + ((corner & 1) ? 0.5f : 0.0f);
                v.uv[1] = v0 + (top ? 0.0f : 0.5f);
                v.color[0] = v.color[1] = v.color[2] = v.color[3] = 255;
                vertices.push_back(v);
            }
            for (const uint32_t i : {0u, 1u, 3u, 0u, 3u, 2u})
                indices.push_back(first + i);
        }
    }
    gfx::MeshId id = 0;
    if (!indices.empty() && !_renderer->createMesh(vertices, indices, id))
        _grass.push_back({id, uint32_t(indices.size()), indices.size() / 6});
}

// The doors, placeables and creatures, each by its template: a door's
// GenericType row of genericdoors.2da, a placeable's Appearance row of
// placeables.2da, a creature's Appearance_Type row of appearance.2da with
// its BodyVariation and TextureVar, or its body armour's, as the player's
// (AreaPlay::dress).
void Area::loadObjects() {
    GFF git;
    if (!readGFF(_area, kGITType, git))
        return;
    const GFFStruct &root = git.root();
    for (const GFFStruct &d : root.getList("Door List")) {
        GFF utd;
        if (!readGFF(d.getString("TemplateResRef"), resourceTypeOf("utd"), utd))
            continue;
        const int genericType = utd.root().getInt("GenericType", -1);
        const std::string modelName = cell("genericdoors", genericType, "modelname");
        const std::array<float, 3> position{d.getFloat("X"), d.getFloat("Y"), d.getFloat("Z")};
        const Placed *placed = place(modelName, position, d.getFloat("Bearing"));
        if (!placed)
            continue;
        // A door's walkmeshes are its model's name and 0, 1 or 2, the
        // first a wall across the doorway and the others thin walls where
        // each way open leaves the door (bwm.md): so 0 for a closed door,
        // and 1 opened, the way `opening1` swings it (inferred).
        Door door;
        door.placed = _placed.size() - 1;
        door.tag = d.getString("Tag");
        door.locked = utd.root().getInt("Locked", 0) != 0;
        door.open = d.getInt("OpenState", utd.root().getInt("OpenState", 0)) != 0;
        door.position = position;
        door.linkedModule = fs::toLower(d.getString("LinkedToModule"));
        door.linkedTo = d.getString("LinkedTo");
        // Its type's SoundAppType, a row of placeableobjsnds.2da, as the
        // program reads them to open it (0x57e9bf to 0x57ea4f).
        const std::string sounds = cell("genericdoors", genericType, "soundapptype");
        if (!sounds.empty())
            door.openSound = cell("placeableobjsnds", std::atoi(sounds.c_str()), "opened");
        DoorState state;
        door.uses = {position, position};
        state.shut = obstacles(modelName + "0", kDWKType, placed->place, &door.uses);
        state.opened = obstacles(modelName + "1", kDWKType, placed->place);
        state.opening = placed->model->findAnimation("opening1");
        state.openedPose = placed->model->findAnimation("opened1");
        state.closing = placed->model->findAnimation("closing1");
        state.closedPose = placed->model->findAnimation("closed");
        if (door.open) {
            _placed.back().animation = state.openedPose;
            _placed.back().animationTime = 0;
        }
        _doors.push_back(door);
        _doorStates.push_back(std::move(state));
    }
    for (const GFFStruct &w : root.getList("WaypointList")) {
        Waypoint &added = _waypoints.emplace_back();
        added.tag = w.getString("Tag");
        added.position = {w.getFloat("XPosition"), w.getFloat("YPosition"), w.getFloat("ZPosition")};
        added.facing = {w.getFloat("XOrientation"), w.getFloat("YOrientation")};
        if (w.getInt("HasMapNote") != 0 && w.getInt("MapNoteEnabled") != 0) {
            const GFFLocString note = w.getLocString("MapNote");
            if (!note.substrings.empty())
                added.mapNote = note.substrings[0].text;
            else if (_talk && note.strRef < _talk->size())
                added.mapNote = std::string(_talk->entry(note.strRef).text);
        }
    }
    for (const GFFStruct &p : root.getList("Placeable List")) {
        GFF utp;
        if (!readGFF(p.getString("TemplateResRef"), resourceTypeOf("utp"), utp))
            continue;
        const std::string modelName = cell("placeables", utp.root().getInt("Appearance", -1), "modelname");
        if (const Placed *placed =
                place(modelName, {p.getFloat("X"), p.getFloat("Y"), p.getFloat("Z")}, p.getFloat("Bearing"))) {
            Placeable pl;
            pl.placed = _placed.size() - 1;
            pl.tag = utp.root().getString("Tag");
            if (p.find("Tag"))
                pl.tag = p.getString("Tag");
            pl.position = {p.getFloat("X"), p.getFloat("Y"), p.getFloat("Z")};
            pl.useable = utp.root().getInt("Useable") != 0;
            // `Open` set wins over AnimationState (0x585ec7 to 0x585f0b).
            PlaceableState state;
            state.rest =
                utp.root().getInt("Open") != 0 ? "open" : placeableRestAnimation(utp.root().getInt("AnimationState"));
            _placeableStates.push_back(std::move(state));
            std::vector<Obstacle> more = obstacles(modelName, kPWKType, placed->place, &pl.uses);
            _placeableFaces.emplace_back(_obstacles.size(), more.size());
            _obstacles.insert(_obstacles.end(), more.begin(), more.end());
            _placeables.push_back(std::move(pl));
            restPlaceable(_placeables.size() - 1);
        }
    }
    for (const GFFStruct &c : root.getList("Creature List")) {
        GFF utc;
        if (!readGFF(c.getString("TemplateResRef"), resourceTypeOf("utc"), utc))
            continue;
        const GFFStruct &u = utc.root();
        int body = int(u.getInt("BodyVariation", 1));
        int texture = int(u.getInt("TextureVar", 1));
        // The body's slot is 1, its bit in Equip_ItemList's struct types 2
        // (inferred: so Carth's call shows him in his jacket, as a recording
        // of the game shows).
        for (const GFFStruct &item : u.getList("Equip_ItemList")) {
            GFF uti;
            if (item.type() == 2 && readGFF(item.getString("EquippedRes"), resourceTypeOf("uti"), uti) &&
                cell("baseitems", uti.root().getInt("BaseItem", -1), "modeltype") == "1") {
                body = int(uti.root().getInt("BodyVariation", 1));
                texture = int(uti.root().getInt("TextureVar", 1));
            }
        }
        Placed placed = creature(u.getInt("Appearance_Type", -1), body, texture,
                                 {c.getFloat("XPosition"), c.getFloat("YPosition"), c.getFloat("ZPosition")},
                                 maths::atan2(c.getFloat("YOrientation"), c.getFloat("XOrientation")));
        if (placed.model) {
            _creatures.push_back(
                {_placed.size(), {c.getFloat("XPosition"), c.getFloat("YPosition"), c.getFloat("ZPosition")}});
            _placed.push_back(std::move(placed));
        }
    }
}

void Area::remove(size_t placed) {
    if (placed < _placed.size()) {
        _placed[placed].model = nullptr;
        _placed[placed].head = nullptr;
    }
}

// The body is the row's Model<letter>, the letter A for a body variation
// of 1 to J for 10 (clamped), and else modela; its texture TEX<letter> and
// the texture variation in two digits, or 01 if that isn't found
// (0x694160 to 0x694394). A row that isn't modeltype B takes its `race`
// model (guessed: how the program takes those isn't traced). The head is
// heads.2da's row normalhead names.
Area::Placed Area::creature(int64_t appearance, int bodyVariation, int textureVariation,
                            const std::array<float, 3> &position, float facing) {
    Placed placed;
    const char letter = char('a' + std::clamp(bodyVariation, 1, 10) - 1);
    std::string body = cell("appearance", appearance, "race");
    if (cell("appearance", appearance, "modeltype") == "B") {
        std::string b = cell("appearance", appearance, (std::string("model") + letter).c_str());
        if (b.empty())
            b = cell("appearance", appearance, "modela");
        if (!b.empty())
            body = b;
    }
    placed.model = model(body);
    if (!placed.model)
        return placed;
    // The models look along +y at rest (guessed).
    placed.place = placement(position, facing - kPi / 2);
    placed.creature = true;
    placed.animation = placed.model->findAnimation("pause1");
    const std::string tex = cell("appearance", appearance, (std::string("tex") + letter).c_str());
    if (!tex.empty() && _textures) {
        char number[16];
        std::snprintf(number, sizeof(number), "%02d", std::max(1, textureVariation));
        // As the program asks, a TGA or a TPC (0x694340, 0x69435a). With
        // neither, the model's own textures (guessed): Zaalbar's and some
        // Sith soldiers' rows name textures the game hasn't.
        const auto found = [&](const std::string &name) {
            return _resources.has(name, resourceTypeOf("tga")) || _resources.has(name, resourceTypeOf("tpc"));
        };
        std::string name = fs::toLower(tex + number);
        if (!found(name))
            name = fs::toLower(tex + "01");
        if (found(name))
            placed.texture = _textures->get(name);
    }
    const std::string headRow = cell("appearance", appearance, "normalhead");
    if (!headRow.empty()) {
        int64_t h = -1;
        for (const char ch : headRow)
            h = std::isdigit(uint8_t(ch)) ? (h < 0 ? 0 : h) * 10 + (ch - '0') : h;
        const int hook = placed.model->model().find("headhook");
        SceneModel *head = model(cell("heads", h, "head"));
        if (head && hook >= 0) {
            placed.head = head;
            placed.hook = hook;
        }
    }
    return placed;
}

Area::Placed *Area::place(const std::string &modelName, const std::array<float, 3> &position, float radians) {
    SceneModel *m = model(modelName);
    if (!m)
        return nullptr;
    Placed p;
    p.model = m;
    p.place = placement(position, radians);
    _placed.push_back(std::move(p));
    return &_placed.back();
}

// A walkmesh of a door or a placeable is in the object's own coordinates,
// as its model is, moved by its fifth point (inferred: a footlocker's lies
// about its middle, a door's across the doorway, and a sliding door's
// opened walls only beside the doorway once moved). Its faces are
// obstacles whatever their material, all 7, nonwalk, in those read.
std::vector<Area::Obstacle> Area::obstacles(const std::string &name, uint16_t type, const std::array<float, 16> &place,
                                            std::array<std::array<float, 3>, 2> *uses) {
    std::vector<Obstacle> out;
    std::vector<uint8_t> bytes;
    Walkmesh w;
    if (name.empty() || _resources.read(fs::toLower(name), type, bytes) || w.load(bytes))
        return out;
    const auto placedAt = [&](const std::array<float, 3> &v) {
        std::array<float, 3> r{};
        for (size_t k = 0; k < 3; ++k)
            r[k] = place[k] * v[0] + place[4 + k] * v[1] + place[8 + k] * v[2] + place[12 + k];
        return r;
    };
    // The third and fourth points, the first and second moved by the
    // fifth, one each side of the door (bwm.md).
    // A placeable's are its first two (bwm.md, guessed).
    if (uses && type == kPWKType)
        *uses = {placedAt(w.points[0]), placedAt(w.points[1])};
    else if (uses)
        *uses = {placedAt(w.points[2]), placedAt(w.points[3])};
    for (auto &v : w.vertices)
        for (size_t k = 0; k < 3; ++k)
            v[k] += w.points[4][k];
    for (const auto &face : w.faces) {
        Obstacle o{};
        o.bottom = 1e30f;
        o.top = -1e30f;
        for (size_t i = 0; i < 3; ++i) {
            o.corners[i] = placedAt(w.vertices[face[i]]);
            o.bottom = std::min(o.bottom, o.corners[i][2]);
            o.top = std::max(o.top, o.corners[i][2]);
        }
        out.push_back(o);
    }
    return out;
}

namespace {

// How far along the ray it meets the triangle; < 0 if it doesn't.
float hit(const std::array<float, 3> &o, const std::array<float, 3> &d, const std::array<std::array<float, 3>, 3> &t) {
    const auto sub = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return std::array<float, 3>{a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    };
    const auto cross = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return std::array<float, 3>{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    };
    const auto dot = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    };
    const std::array<float, 3> e1 = sub(t[1], t[0]);
    const std::array<float, 3> e2 = sub(t[2], t[0]);
    const std::array<float, 3> p = cross(d, e2);
    const float det = dot(e1, p);
    if (std::fabs(det) < 1e-9f)
        return -1;
    const std::array<float, 3> s = sub(o, t[0]);
    const float u = dot(s, p) / det;
    if (u < 0 || u > 1)
        return -1;
    const std::array<float, 3> q = cross(s, e1);
    const float v = dot(d, q) / det;
    if (v < 0 || u + v > 1)
        return -1;
    return dot(e2, q) / det;
}

} // namespace

// Picked by the closed walkmesh, the wall across the doorway, rather than
// the model's meshes (guessed: how the program picks isn't traced).
int Area::doorAt(const std::array<float, 3> &origin, const std::array<float, 3> &direction) const {
    int best = -1;
    float nearest = 0;
    for (size_t i = 0; i < _doors.size(); ++i) {
        if (_doors[i].open)
            continue;
        for (const Obstacle &o : _doorStates[i].shut) {
            const float t = hit(origin, direction, o.corners);
            if (t > 0 && (best < 0 || t < nearest)) {
                best = int(i);
                nearest = t;
            }
        }
    }
    return best;
}

// By the footprint its walkmesh gives, which is flat on the floor in the
// footlocker's (guessed: the program's picking isn't traced).
int Area::placeableAt(const std::array<float, 3> &origin, const std::array<float, 3> &direction) const {
    int best = -1;
    float nearest = 0;
    for (size_t i = 0; i < _placeables.size(); ++i) {
        if (!_placeables[i].useable)
            continue;
        const auto [first, count] = _placeableFaces[i];
        for (size_t f = first; f < first + count; ++f) {
            const float t = hit(origin, direction, _obstacles[f].corners);
            if (t > 0 && (best < 0 || t < nearest)) {
                best = int(i);
                nearest = t;
            }
        }
    }
    return best;
}

// Waypoints before doors (guessed: the program's two lookups by
// LinkedToFlags, at 0x53e121, aren't traced; flags of 1 and 2 both name
// waypoints in the game's links).
std::optional<Area::Waypoint> Area::linkTarget(const std::string &tag) const {
    const std::string want = fs::toLower(tag);
    for (const Waypoint &w : _waypoints)
        if (fs::toLower(w.tag) == want)
            return w;
    for (const Door &d : _doors)
        if (fs::toLower(d.tag) == want)
            return Waypoint{d.tag, d.uses[0], {}};
    return std::nullopt;
}

bool Area::openDoor(int door, bool evenLocked) {
    if (door < 0 || size_t(door) >= _doors.size() || _doors[size_t(door)].open ||
        (_doors[size_t(door)].locked && !evenLocked))
        return false;
    Door &d = _doors[size_t(door)];
    DoorState &s = _doorStates[size_t(door)];
    d.open = true;
    s.time = 0;
    Placed &p = _placed[d.placed];
    p.animation = s.opening >= 0 ? s.opening : s.openedPose;
    p.animationTime = 0;
    return true;
}

bool Area::closeDoor(int door) {
    if (door < 0 || size_t(door) >= _doors.size() || !_doors[size_t(door)].open)
        return false;
    Door &d = _doors[size_t(door)];
    DoorState &s = _doorStates[size_t(door)];
    d.open = false;
    s.time = 0;
    Placed &p = _placed[d.placed];
    p.animation = s.closing >= 0 ? s.closing : s.closedPose;
    p.animationTime = 0;
    return true;
}

void Area::setLocked(int door, bool locked) {
    if (door >= 0 && size_t(door) < _doors.size())
        _doors[size_t(door)].locked = locked;
}

bool Area::readPathPoints(GFF &out) {
    return readGFF(_area, resourceTypeOf("pth"), out);
}

void Area::setOpened(int door) {
    if (door < 0 || size_t(door) >= _doors.size())
        return;
    Door &d = _doors[size_t(door)];
    DoorState &s = _doorStates[size_t(door)];
    d.open = true;
    Placed &p = _placed[d.placed];
    if (s.openedPose >= 0) {
        p.animation = s.openedPose;
        p.animationTime = 0;
    } else if (s.opening >= 0) {
        s.time = p.model->animations()[size_t(s.opening)].animation->length;
        p.animation = s.opening;
        p.animationTime = s.time;
    }
}

std::string placeableRestAnimation(int64_t animationState) {
    static const char *const kRests[] = {"default", "open", "close", "dead", "on", "off"};
    return animationState >= 0 && animationState < 6 ? kRests[animationState] : "default";
}

// The program weighs the change out of `from` first and into `to` last,
// so into `to` wins; going on and off are each other's reverse.
std::string placeableChangeAnimation(const std::string &from, const std::string &to) {
    if (from == to)
        return {};
    std::string change;
    if (from == "open")
        change = "open2close";
    else if (from == "off")
        change = "off2on";
    else if (from == "on")
        change = "on2off";
    if (to == "open")
        change = "close2open";
    else if (to == "off")
        change = "on2off";
    else if (to == "on")
        change = "off2on";
    else if (to == "dead")
        change = "die";
    return change;
}

// A rest its model lacks falls back to "default", then to its rest pose.
void Area::restPlaceable(size_t placeable) {
    PlaceableState &s = _placeableStates[placeable];
    Placed &p = _placed[_placeables[placeable].placed];
    if (!p.model)
        return;
    int rest = p.model->findAnimation(s.rest);
    if (rest < 0)
        rest = p.model->findAnimation("default");
    s.change = -1;
    p.animation = rest;
    p.animationTime = -1;
}

bool Area::playPlaceable(int placeable, const std::string &animation) {
    if (placeable < 0 || size_t(placeable) >= _placeables.size())
        return false;
    PlaceableState &s = _placeableStates[size_t(placeable)];
    if (s.rest == animation)
        return true;
    const std::string change = placeableChangeAnimation(s.rest, animation);
    s.rest = animation;
    Placed &p = _placed[_placeables[size_t(placeable)].placed];
    const int played = p.model && !change.empty() ? p.model->findAnimation(change) : -1;
    if (played < 0) {
        restPlaceable(size_t(placeable));
        return true;
    }
    s.change = played;
    s.time = 0;
    p.animation = played;
    p.animationTime = 0;
    return true;
}

std::string Area::placeableRest(int placeable) const {
    if (placeable < 0 || size_t(placeable) >= _placeableStates.size())
        return {};
    return _placeableStates[size_t(placeable)].rest;
}

// A door plays `opening1` once, then holds `opened1`, and closing plays
// `closing1`, then holds `closed` (inferred: by their names; `opened1`
// and `closed` are poses of no length).
void Area::update(float seconds) {
    for (size_t i = 0; i < _doors.size(); ++i) {
        DoorState &s = _doorStates[i];
        Placed &p = _placed[_doors[i].placed];
        const int playing = _doors[i].open ? s.opening : s.closing;
        const int after = _doors[i].open ? s.openedPose : s.closedPose;
        if (playing < 0 || p.animation != playing)
            continue;
        s.time += seconds;
        const float length = p.model->animations()[size_t(playing)].animation->length;
        if (s.time >= length) {
            p.animation = after >= 0 ? after : playing;
            p.animationTime = after >= 0 ? 0 : length;
        } else {
            p.animationTime = s.time;
        }
    }
    for (size_t i = 0; i < _placeableStates.size(); ++i) {
        PlaceableState &s = _placeableStates[i];
        Placed &p = _placed[_placeables[i].placed];
        if (s.change < 0 || !p.model || p.animation != s.change)
            continue;
        s.time += seconds;
        if (s.time >= p.model->animations()[size_t(s.change)].animation->length)
            restPlaceable(i);
        else
            p.animationTime = s.time;
    }
}

// A placeable's walkmesh lies flat on the floor, so it's met from the
// floor to two metres up (guessed); the creature is taken as a point.
bool Area::blocked(const std::array<float, 3> &from, const std::array<float, 3> &to) const {
    const auto meets = [&](const std::vector<Obstacle> &list) {
        for (const Obstacle &o : list) {
            if (to[2] + 0.5f < o.bottom || to[2] > o.top + 2.0f)
                continue;
            if (over(o.corners, to))
                return true;
            for (size_t i = 0; i < 3; ++i)
                if (crosses(from, to, o.corners[i], o.corners[(i + 1) % 3]))
                    return true;
        }
        return false;
    };
    if (meets(_obstacles))
        return true;
    for (size_t i = 0; i < _doors.size(); ++i)
        if (meets(_doors[i].open ? _doorStates[i].opened : _doorStates[i].shut))
            return true;
    return false;
}

// The program's test meets the scene's models, skipping the two in the
// conversation (0x456840, 0x46b990); only the rooms' drawn faces are
// tried here (guessed: which of a model's meshes it meets isn't traced).
bool Area::sightBlocked(const std::array<float, 3> &from, const std::array<float, 3> &to) const {
    return faceHit(from, to).has_value();
}

std::optional<float> Area::faceHit(const std::array<float, 3> &from, const std::array<float, 3> &to) const {
    const std::array<float, 3> d{to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    const auto sub = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return std::array<float, 3>{a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    };
    const auto cross = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return std::array<float, 3>{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    };
    const auto dot = [](const std::array<float, 3> &a, const std::array<float, 3> &b) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    };
    std::optional<float> nearest;
    for (const auto &face : _sight) {
        const std::array<float, 3> e1 = sub(face[1], face[0]);
        const std::array<float, 3> e2 = sub(face[2], face[0]);
        const std::array<float, 3> p = cross(d, e2);
        const float det = dot(e1, p);
        if (std::abs(det) < 1e-9f)
            continue;
        const std::array<float, 3> t = sub(from, face[0]);
        const float u = dot(t, p) / det;
        if (u < 0 || u > 1)
            continue;
        const std::array<float, 3> q = cross(t, e1);
        const float v = dot(d, q) / det;
        if (v < 0 || u + v > 1)
            continue;
        const float along = dot(e2, q) / det;
        if (along > 0 && along < 1 && (!nearest || along < *nearest))
            nearest = along;
    }
    return nearest;
}

// A shut door is met where the line crosses one of its walkmesh's edges,
// seen from above, at a height the door's walking test takes (blocked):
// a door's model isn't among the rooms' faces (guessed).
std::optional<float> Area::lineHit(const std::array<float, 3> &from, const std::array<float, 3> &to) const {
    std::optional<float> nearest = faceHit(from, to);
    const float dx = to[0] - from[0];
    const float dy = to[1] - from[1];
    for (size_t i = 0; i < _doors.size(); ++i) {
        if (_doors[i].open)
            continue;
        for (const Obstacle &o : _doorStates[i].shut)
            for (size_t k = 0; k < 3; ++k) {
                const std::array<float, 3> &a = o.corners[k];
                const std::array<float, 3> &b = o.corners[(k + 1) % 3];
                if (!crosses(from, to, a, b))
                    continue;
                const float ex = b[0] - a[0];
                const float ey = b[1] - a[1];
                const float denominator = dx * ey - dy * ex;
                if (denominator == 0)
                    continue;
                const float along = ((a[0] - from[0]) * ey - (a[1] - from[1]) * ex) / denominator;
                const float z = from[2] + along * (to[2] - from[2]);
                if (z + 0.5f < o.bottom || z > o.top + 2.0f)
                    continue;
                if (!nearest || along < *nearest)
                    nearest = along;
            }
    }
    return nearest;
}

// Every face is tried, the point taken in each by its corners' weights
// across (x, y); the nearest is the ground if it's walkable, and an
// obstacle if not, as where a bed stands the floor goes on under it
// (guessed: how the program finds the face, by the box tree or the faces'
// neighbours, isn't traced).
std::optional<float> Area::groundAt(float x, float y, float z, float climb) const {
    size_t mesh = 0;
    return ground(x, y, z, climb, mesh);
}

std::optional<size_t> Area::roomUnder(float x, float y, float z, float climb) const {
    size_t mesh = 0;
    if (!ground(x, y, z, climb, mesh))
        return std::nullopt;
    return _groundRoom[mesh];
}

std::optional<float> Area::ground(float x, float y, float z, float climb, size_t &mesh) const {
    std::optional<float> best;
    bool walkable = false;
    for (size_t m = 0; m < _ground.size(); ++m) {
        const Walkmesh &w = _ground[m];
        for (size_t f = 0; f < w.faces.size(); ++f) {
            const auto &a = w.vertices[w.faces[f][0]];
            const auto &b = w.vertices[w.faces[f][1]];
            const auto &c = w.vertices[w.faces[f][2]];
            const float d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
            if (d == 0)
                continue;
            const float u = ((b[1] - c[1]) * (x - c[0]) + (c[0] - b[0]) * (y - c[1])) / d;
            const float v = ((c[1] - a[1]) * (x - c[0]) + (a[0] - c[0]) * (y - c[1])) / d;
            if (u < 0 || v < 0 || u + v > 1)
                continue;
            const float h = u * a[2] + v * b[2] + (1 - u - v) * c[2];
            if (h > z + climb)
                continue;
            if (!best || std::fabs(h - z) < std::fabs(*best - z)) {
                best = h;
                walkable = _walkable[m][f];
                mesh = m;
            }
        }
    }
    return walkable ? best : std::nullopt;
}

// The smallest room whose box holds the point across; nullptr if none.
const Area::Room *Area::roomAt(const gfx::Vec3 &p) const {
    const Room *best = nullptr;
    float bestArea = 0;
    for (const Room &r : _rooms) {
        if (!r.model || p[0] < r.box[0][0] || p[0] > r.box[1][0] || p[1] < r.box[0][1] || p[1] > r.box[1][1])
            continue;
        const float area = (r.box[1][0] - r.box[0][0]) * (r.box[1][1] - r.box[0][1]);
        if (!best || area < bestArea) {
            best = &r;
            bestArea = area;
        }
    }
    return best;
}

} // namespace reluva::odyssey
