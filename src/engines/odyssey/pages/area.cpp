// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/pages/area.h"

#include "engines/odyssey/formats/bwm.h"
#include "engines/odyssey/formats/lyt.h"
#include "engines/odyssey/formats/resource_type.h"

#include "common/fs.h"
#include "common/maths.h"

#include <algorithm>
#include <cctype>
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
        // Whether a night area takes the moon's fields isn't traced (guessed).
        const char *const prefix = are.root().getInt("IsNight") ? "Moon" : "Sun";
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
    _tables.clear();
    _visibility = Visibility();
    _area.clear();
    _name.clear();
    _error.clear();
    _entry = {};
    _entryFacing = {1, 0};
    _ambient = {};
    _fog = {};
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
            for (const MDLNode &n : r.model->model().nodes())
                r.lightmapped = r.lightmapped || (n.mesh && !n.mesh->lightmap.empty());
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
    return true;
}

// The doors, placeables and creatures, each by its template: a door's
// GenericType row of genericdoors.2da, a placeable's Appearance row of
// placeables.2da, a creature's Appearance_Type row of appearance.2da
// with its head from heads.2da on its `headhook`. How the game picks a
// creature's body and head isn't traced: the viewer's choice (guessed).
void Area::loadObjects() {
    GFF git;
    if (!readGFF(_area, kGITType, git))
        return;
    const GFFStruct &root = git.root();
    for (const GFFStruct &d : root.getList("Door List")) {
        GFF utd;
        if (!readGFF(d.getString("TemplateResRef"), resourceTypeOf("utd"), utd))
            continue;
        place(cell("genericdoors", utd.root().getInt("GenericType", -1), "modelname"),
              {d.getFloat("X"), d.getFloat("Y"), d.getFloat("Z")}, d.getFloat("Bearing"));
    }
    for (const GFFStruct &p : root.getList("Placeable List")) {
        GFF utp;
        if (!readGFF(p.getString("TemplateResRef"), resourceTypeOf("utp"), utp))
            continue;
        place(cell("placeables", utp.root().getInt("Appearance", -1), "modelname"),
              {p.getFloat("X"), p.getFloat("Y"), p.getFloat("Z")}, p.getFloat("Bearing"));
    }
    for (const GFFStruct &c : root.getList("Creature List")) {
        GFF utc;
        if (!readGFF(c.getString("TemplateResRef"), resourceTypeOf("utc"), utc))
            continue;
        const int64_t row = utc.root().getInt("Appearance_Type", -1);
        std::string body = cell("appearance", row, "race");
        if (cell("appearance", row, "modeltype") == "B") {
            const int64_t variation = std::clamp<int64_t>(utc.root().getInt("BodyVariation", 1), 1, 10);
            const std::string column = std::string("model") + char('a' + variation - 1);
            std::string b = cell("appearance", row, column.c_str());
            if (b.empty())
                b = cell("appearance", row, "modela");
            if (!b.empty())
                body = b;
        }
        // Facing the way of (XOrientation, YOrientation), the models
        // looking along +y at rest (guessed).
        const float facing = maths::atan2(c.getFloat("YOrientation"), c.getFloat("XOrientation")) - kPi / 2;
        Placed *placed =
            place(body, {c.getFloat("XPosition"), c.getFloat("YPosition"), c.getFloat("ZPosition")}, facing);
        if (!placed)
            continue;
        placed->animation = placed->model->findAnimation("pause1");
        const std::string headRow = cell("appearance", row, "normalhead");
        if (!headRow.empty()) {
            int64_t h = -1;
            for (const char ch : headRow)
                h = std::isdigit(uint8_t(ch)) ? (h < 0 ? 0 : h) * 10 + (ch - '0') : h;
            const int hook = placed->model->model().find("headhook");
            SceneModel *head = model(cell("heads", h, "head"));
            if (head && hook >= 0) {
                placed->head = head;
                placed->hook = hook;
            }
        }
    }
}

Area::Placed *Area::place(const std::string &modelName, const std::array<float, 3> &position, float radians) {
    SceneModel *m = model(modelName);
    if (!m)
        return nullptr;
    _placed.push_back({m, placement(position, radians), -1, nullptr, -1, {}});
    return &_placed.back();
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
