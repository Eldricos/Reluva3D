// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/mdl.h"

#include "common/bytes.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <set>
#include <utility>

namespace reluva::odyssey {

namespace {

// Every offset counts from the end of the 12-byte file header.
constexpr size_t kBase = 12;
// Sizes of the structures, from their pages' tables.
constexpr size_t kGeometryHeader = 80;
constexpr size_t kModelHeader = 88;
constexpr size_t kNodeHeader = 80;
constexpr size_t kMeshHeader = 332;
constexpr size_t kSkinHeader = 100;
constexpr size_t kDanglyHeader = 28;
constexpr size_t kSaberHeader = 20;
constexpr size_t kLightHeader = 92;
constexpr size_t kEmitterHeader = 224;
constexpr size_t kReferenceHeader = 36;
constexpr size_t kFaceBytes = 32;
constexpr size_t kBoxBytes = 40;
constexpr size_t kControllerBytes = 16;
constexpr size_t kEventBytes = 36;
// No model of the game's comes near: its largest tree has 1,060 nodes,
// its largest mesh 9,600 faces. These keep a damaged file from making
// the reader go on for ever.
constexpr size_t kMaxNodes = 65536;
constexpr int kMaxDepth = 256;

// The MDL's bytes after its file header, every read checked. The first
// read that fails is kept as the reason, and every read after it gives 0,
// so the readers stop at their next check of failed().
class Data {
public:
    explicit Data(const std::vector<uint8_t> &bytes) : _p(bytes.data() + kBase), _n(bytes.size() - kBase) {}

    void fail(const std::string &why) const {
        if (_why.empty())
            _why = why;
    }
    bool failed() const { return !_why.empty(); }
    const std::string &why() const { return _why; }

    bool need(size_t at, size_t size, const char *what) const {
        if (failed())
            return false;
        if (at > _n || size > _n - at) {
            fail(std::string(what) + " at " + std::to_string(at) + " runs past the file's end");
            return false;
        }
        return true;
    }
    uint8_t u8(size_t at) const { return need(at, 1, "a byte") ? _p[at] : 0; }
    uint16_t u16(size_t at) const { return need(at, 2, "a number") ? readLE16(_p + at) : 0; }
    int16_t i16(size_t at) const { return int16_t(u16(at)); }
    uint32_t u32(size_t at) const { return need(at, 4, "a number") ? readLE32(_p + at) : 0; }
    float f32(size_t at) const {
        const uint32_t bits = u32(at);
        float f = 0;
        std::memcpy(&f, &bits, 4);
        return f;
    }
    std::array<float, 3> vec3(size_t at) const { return {f32(at), f32(at + 4), f32(at + 8)}; }
    // A name in a fixed field, to its first NUL; `NULL` means none.
    std::string name(size_t at, size_t size) const {
        if (!need(at, size, "a name"))
            return {};
        const char *s = reinterpret_cast<const char *>(_p + at);
        std::string out(s, strnlen(s, size));
        return out == "NULL" ? std::string() : out;
    }
    // A NUL-ended string anywhere.
    std::string string(size_t at) const {
        if (!need(at, 1, "a string"))
            return {};
        const char *s = reinterpret_cast<const char *>(_p + at);
        const void *nul = std::memchr(s, 0, _n - at);
        if (!nul) {
            fail("a string at " + std::to_string(at) + " has no end");
            return {};
        }
        return {s, static_cast<const char *>(nul)};
    }
    // An array: its first entry's offset and its count.
    std::pair<size_t, size_t> array(size_t at, size_t entryBytes, const char *what) const {
        const size_t offset = u32(at);
        const size_t count = u32(at + 4);
        if (count && entryBytes && count > (_n / entryBytes)) {
            fail(std::string(what) + " of " + std::to_string(count) + " can't fit in the file");
            return {0, 0};
        }
        if (!need(offset, count * entryBytes, what))
            return {0, 0};
        return {offset, count};
    }

private:
    const uint8_t *_p;
    size_t _n;
    mutable std::string _why;
};

// The MDX's rows, every read checked; a failure is kept with the MDL's.
class Rows {
public:
    Rows(const std::vector<uint8_t> &bytes, const Data &d) : _b(bytes), _d(d) {}
    float f32(size_t at) const {
        if (_d.failed())
            return 0;
        if (at > _b.size() || _b.size() - at < 4) {
            _d.fail("an MDX row's float at " + std::to_string(at) + " runs past the MDX's end");
            return 0;
        }
        const uint32_t bits = readLE32(_b.data() + at);
        float f = 0;
        std::memcpy(&f, &bits, 4);
        return f;
    }

private:
    const std::vector<uint8_t> &_b;
    const Data &_d;
};

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

std::vector<MDLController> controllers(const Data &d, size_t node) {
    const auto [ctrlAt, count] = d.array(node + 56, kControllerBytes, "a node's controllers");
    const auto [floatsAt, floats] = d.array(node + 68, 4, "a node's controller data");
    std::vector<MDLController> out;
    for (size_t i = 0; i < count; ++i) {
        const size_t c = ctrlAt + i * kControllerBytes;
        MDLController ctrl;
        ctrl.type = d.u32(c);
        const size_t rows = d.u16(c + 6);
        const size_t timeAt = d.u16(c + 8);
        const size_t valueAt = d.u16(c + 10);
        ctrl.columns = d.u8(c + 12);
        // An orientation of 2 columns holds one value a key, a packed
        // rotation (mdl.md, inferred); 0x10 added, three values a column.
        ctrl.packed = ctrl.type == kMDLOrientation && ctrl.columns == 2;
        ctrl.bezier = (ctrl.columns & 0x10) != 0;
        ctrl.width = ctrl.packed ? 1 : size_t(ctrl.columns & 0x0f) * (ctrl.bezier ? 3 : 1);
        if (timeAt + rows > floats || valueAt > floats || ctrl.width * rows > floats - valueAt) {
            d.fail("a controller of type " + std::to_string(ctrl.type) + " runs past its node's data");
            return out;
        }
        for (size_t r = 0; r < rows; ++r)
            ctrl.times.push_back(d.f32(floatsAt + (timeAt + r) * 4));
        for (size_t v = 0; v < ctrl.width * rows; ++v) {
            if (ctrl.packed) {
                ctrl.raw.push_back(d.u32(floatsAt + (valueAt + v) * 4));
                const std::array<float, 4> q = unpackOrientation(ctrl.raw.back());
                ctrl.values.insert(ctrl.values.end(), q.begin(), q.end());
            } else {
                ctrl.values.push_back(d.f32(floatsAt + (valueAt + v) * 4));
            }
        }
        if (ctrl.packed)
            ctrl.width = 4;
        out.push_back(std::move(ctrl));
    }
    return out;
}

void readFaces(const Data &d, size_t mesh, MDLMesh &m, size_t vertices) {
    const auto [at, count] = d.array(mesh + 8, kFaceBytes, "a mesh's faces");
    m.faces.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        const size_t f = at + i * kFaceBytes;
        MDLFace face;
        face.normal = d.vec3(f);
        face.distance = d.f32(f + 12);
        face.material = d.u32(f + 16);
        for (size_t k = 0; k < 3; ++k) {
            face.adjacent[k] = d.i16(f + 20 + 2 * k);
            face.vertices[k] = d.u16(f + 26 + 2 * k);
            if (face.vertices[k] >= vertices) {
                d.fail("a face's vertex " + std::to_string(face.vertices[k]) + " is past the mesh's " +
                       std::to_string(vertices));
                return;
            }
        }
        m.faces.push_back(face);
    }
}

// A mesh's MDX rows: where each part starts in a row, -1 for none.
void readRows(const Data &d, const Rows &rows, size_t mesh, MDLMesh &m, size_t vertices) {
    const uint32_t rowBytes = d.u32(mesh + 252);
    m.rowFlags = d.u32(mesh + 256);
    const int32_t first = int32_t(d.u32(mesh + 324));
    int32_t part[11];
    for (size_t i = 0; i < 11; ++i)
        part[i] = int32_t(d.u32(mesh + 260 + 4 * i));
    // Positions from the MDL: the MDX's too, in every mesh with them, and
    // the only ones a saber has.
    const size_t verticesAt = d.u32(mesh + 328);
    if (vertices) {
        d.need(verticesAt, vertices * 12, "a mesh's vertices");
        for (size_t v = 0; v < vertices; ++v)
            m.positions.push_back(d.vec3(verticesAt + v * 12));
    }
    if (!vertices || rowBytes == 0 || rowBytes == 0xffffffff || first < 0)
        return;
    const auto row = [&](size_t v, int32_t offset) { return size_t(first) + v * rowBytes + size_t(offset); };
    for (size_t v = 0; v < vertices; ++v) {
        if ((m.rowFlags & 0x20) && part[1] >= 0)
            m.normals.push_back(
                {rows.f32(row(v, part[1])), rows.f32(row(v, part[1]) + 4), rows.f32(row(v, part[1]) + 8)});
        if ((m.rowFlags & 0x02) && part[3] >= 0)
            m.uv.push_back({rows.f32(row(v, part[3])), rows.f32(row(v, part[3]) + 4)});
        if ((m.rowFlags & 0x04) && part[4] >= 0)
            m.uv2.push_back({rows.f32(row(v, part[4])), rows.f32(row(v, part[4]) + 4)});
    }
}

void readSkin(const Data &d, const Rows &rows, size_t skin, size_t mesh, MDLMesh &m, size_t vertices) {
    const int32_t first = int32_t(d.u32(mesh + 324));
    const uint32_t rowBytes = d.u32(mesh + 252);
    const size_t weightsAt = d.u32(skin + 12);
    const size_t bonesAt = d.u32(skin + 16);
    // Each slot's node from the bone map, rather than the list at 64,
    // which holds only 16 and 22 skins use more (mdl.md). The map, and
    // Torlack's two arrays of each bone's rest place undone (published),
    // go by a node's place in a walk of the tree; slotsByWalk() turns
    // that into the node.
    const size_t mapAt = d.u32(skin + 20);
    const size_t mapLength = std::min<size_t>(d.u32(skin + 24), kMaxNodes);
    const auto [turnsAt, turns] = d.array(skin + 28, 16, "a skin's bone rotations");
    const auto [movesAt, moves] = d.array(skin + 40, 12, "a skin's bone moves");
    for (size_t walked = 0; walked < mapLength && !d.failed(); ++walked) {
        const float slot = d.f32(mapAt + 4 * walked);
        if (slot < 0 || slot >= 128)
            continue;
        const size_t s = size_t(slot);
        if (m.slotNodes.size() <= s) {
            m.slotNodes.resize(s + 1, kNoNode);
            m.slotTurns.resize(s + 1, {1, 0, 0, 0});
            m.slotMoves.resize(s + 1, {0, 0, 0});
        }
        m.slotNodes[s] = uint16_t(walked);
        if (walked < turns)
            m.slotTurns[s] = {d.f32(turnsAt + 16 * walked), d.f32(turnsAt + 16 * walked + 4),
                              d.f32(turnsAt + 16 * walked + 8), d.f32(turnsAt + 16 * walked + 12)};
        if (walked < moves)
            m.slotMoves[s] = d.vec3(movesAt + 12 * walked);
    }
    if (first < 0)
        return;
    for (size_t v = 0; v < vertices; ++v) {
        const size_t row = size_t(first) + v * rowBytes;
        std::array<float, 4> w{};
        std::array<int8_t, 4> b{};
        for (size_t k = 0; k < 4; ++k) {
            w[k] = rows.f32(row + weightsAt + 4 * k);
            const float slot = rows.f32(row + bonesAt + 4 * k);
            b[k] = slot >= 0 && slot < 128 ? int8_t(slot) : int8_t(-1);
        }
        m.weights.push_back(w);
        m.bones.push_back(b);
    }
}

void readBoxes(const Data &d, size_t at, MDLMesh &m, int depth) {
    if (depth > kMaxDepth || m.boxes.size() >= kMaxNodes) {
        d.fail("an AABB tree is too big or too deep");
        return;
    }
    if (!d.need(at, kBoxBytes, "an AABB box"))
        return;
    const size_t index = m.boxes.size();
    MDLBox box;
    box.least = d.vec3(at);
    box.greatest = d.vec3(at + 12);
    const size_t left = d.u32(at + 24);
    const size_t right = d.u32(at + 28);
    box.face = int32_t(d.u32(at + 32));
    box.plane = d.u32(at + 36);
    m.boxes.push_back(box);
    if (left) {
        m.boxes[index].left = int32_t(m.boxes.size());
        readBoxes(d, left, m, depth + 1);
    }
    if (right) {
        m.boxes[index].right = int32_t(m.boxes.size());
        readBoxes(d, right, m, depth + 1);
    }
}

std::unique_ptr<MDLMesh> readMesh(const Data &d, const Rows &rows, size_t node, uint16_t flags) {
    auto m = std::make_unique<MDLMesh>();
    const size_t mesh = node + kNodeHeader;
    d.need(mesh, kMeshHeader, "a mesh header");
    m->least = d.vec3(mesh + 20);
    m->greatest = d.vec3(mesh + 32);
    m->radius = d.f32(mesh + 44);
    m->centre = d.vec3(mesh + 48);
    m->diffuse = d.vec3(mesh + 60);
    m->ambient = d.vec3(mesh + 72);
    m->texture = d.name(mesh + 88, 32);
    m->lightmap = d.name(mesh + 120, 32);
    m->shadow = d.u8(mesh + 311) != 0;
    m->render = d.u8(mesh + 313) != 0;
    const size_t vertices = d.u16(mesh + 304);
    readFaces(d, mesh, *m, vertices);
    readRows(d, rows, mesh, *m, vertices);
    const size_t after = mesh + kMeshHeader;
    if (flags & kMDLSkin) {
        d.need(after, kSkinHeader, "a skin header");
        readSkin(d, rows, after, mesh, *m, vertices);
    } else if (flags & kMDLDangly) {
        d.need(after, kDanglyHeader, "a dangly mesh's header");
        const auto [at, count] = d.array(after, 4, "a dangly mesh's constraints");
        for (size_t i = 0; i < count; ++i)
            m->constraints.push_back(d.f32(at + 4 * i));
        m->displacement = d.f32(after + 12);
        m->tightness = d.f32(after + 16);
        m->period = d.f32(after + 20);
    } else if (flags & kMDLAABB) {
        if (const size_t root = d.u32(after))
            readBoxes(d, root, *m, 0);
    } else if (flags & kMDLSaber) {
        // A saber's rows are in the MDL, not the MDX: positions, then
        // texture coordinates, then normals, a vertex each (mdl.md).
        d.need(after, kSaberHeader, "a saber's header");
        const size_t positionsAt = d.u32(after);
        const size_t uvAt = d.u32(after + 4);
        const size_t normalsAt = d.u32(after + 8);
        d.need(positionsAt, vertices * 12, "a saber's positions");
        d.need(uvAt, vertices * 8, "a saber's texture coordinates");
        d.need(normalsAt, vertices * 12, "a saber's normals");
        m->positions.clear();
        m->uv.clear();
        m->normals.clear();
        for (size_t v = 0; v < vertices; ++v) {
            m->positions.push_back(d.vec3(positionsAt + v * 12));
            m->uv.push_back({d.f32(uvAt + v * 8), d.f32(uvAt + v * 8 + 4)});
            m->normals.push_back(d.vec3(normalsAt + v * 12));
        }
    }
    return m;
}

std::unique_ptr<MDLLight> readLight(const Data &d, size_t node) {
    auto l = std::make_unique<MDLLight>();
    const size_t at = node + kNodeHeader;
    d.need(at, kLightHeader, "a light header");
    l->flareRadius = d.f32(at);
    const auto [sizesAt, sizes] = d.array(at + 16, 4, "a light's flare sizes");
    const auto [posAt, positions] = d.array(at + 28, 4, "a light's flare positions");
    const auto [shiftAt, shifts] = d.array(at + 40, 12, "a light's flare colour shifts");
    const auto [texAt, textures] = d.array(at + 52, 4, "a light's flare textures");
    for (size_t i = 0; i < sizes; ++i)
        l->flareSizes.push_back(d.f32(sizesAt + 4 * i));
    for (size_t i = 0; i < positions; ++i)
        l->flarePositions.push_back(d.f32(posAt + 4 * i));
    for (size_t i = 0; i < shifts; ++i)
        l->flareColorShifts.push_back(d.vec3(shiftAt + 12 * i));
    for (size_t i = 0; i < textures; ++i)
        l->flareTextures.push_back(d.string(d.u32(texAt + 4 * i)));
    l->priority = d.u32(at + 64);
    l->ambientOnly = d.u32(at + 68) != 0;
    l->dynamicType = d.u32(at + 72);
    l->affectDynamic = d.u32(at + 76) != 0;
    l->shadow = d.u32(at + 80) != 0;
    l->fading = d.u32(at + 88) != 0;
    return l;
}

std::unique_ptr<MDLEmitter> readEmitter(const Data &d, size_t node) {
    auto e = std::make_unique<MDLEmitter>();
    const size_t at = node + kNodeHeader;
    d.need(at, kEmitterHeader, "an emitter header");
    e->xGrid = d.u32(at + 20);
    e->yGrid = d.u32(at + 24);
    e->spaceType = d.u32(at + 28);
    e->update = d.name(at + 32, 32);
    e->render = d.name(at + 64, 32);
    e->blend = d.name(at + 96, 32);
    e->texture = d.name(at + 128, 32);
    e->chunk = d.name(at + 160, 32);
    return e;
}

// A tree of nodes from its root, parents before children, each read once.
void readTree(const Data &d, const Rows *rows, size_t root, const std::vector<std::string> &names,
              std::vector<MDLNode> &out) {
    struct Pending {
        size_t offset;
        int parent;
        int depth;
    };
    std::vector<Pending> todo{{root, -1, 0}};
    std::set<size_t> seen;
    for (size_t i = 0; i < todo.size() && !d.failed(); ++i) {
        const Pending p = todo[i];
        if (!seen.insert(p.offset).second) {
            d.fail("a node at " + std::to_string(p.offset) + " is reached twice");
            return;
        }
        if (out.size() >= kMaxNodes || p.depth > kMaxDepth) {
            d.fail("its tree is too big or too deep");
            return;
        }
        if (!d.need(p.offset, kNodeHeader, "a node"))
            return;
        MDLNode n;
        n.flags = d.u16(p.offset);
        n.supernode = d.u16(p.offset + 2);
        n.number = d.u16(p.offset + 4);
        n.name = n.number < names.size() ? names[n.number] : std::string();
        n.parent = p.parent;
        n.position = d.vec3(p.offset + 16);
        n.orientation = {d.f32(p.offset + 28), d.f32(p.offset + 32), d.f32(p.offset + 36), d.f32(p.offset + 40)};
        n.controllers = controllers(d, p.offset);
        // An animation's nodes hold only controllers: their kinds' headers
        // are the model's.
        if (rows) {
            if (n.flags & kMDLMesh)
                n.mesh = readMesh(d, *rows, p.offset, n.flags);
            else if (n.flags & kMDLLight)
                n.light = readLight(d, p.offset);
            else if (n.flags & kMDLEmitter)
                n.emitter = readEmitter(d, p.offset);
            else if (n.flags & kMDLReference) {
                d.need(p.offset + kNodeHeader, kReferenceHeader, "a reference");
                n.reference = d.name(p.offset + kNodeHeader, 32);
                n.reattachable = d.u32(p.offset + kNodeHeader + 32) != 0;
            }
        }
        const int index = int(out.size());
        if (p.parent >= 0)
            out[size_t(p.parent)].children.push_back(index);
        const auto [childAt, children] = d.array(p.offset + 44, 4, "a node's children");
        for (size_t c = 0; c < children; ++c)
            todo.push_back({d.u32(childAt + 4 * c), index, p.depth + 1});
        out.push_back(std::move(n));
    }
}

} // namespace

std::array<float, 4> unpackOrientation(uint32_t bits) {
    const float x = float(bits & 0x7ff) / 1023.0f - 1;
    const float y = float(bits >> 11 & 0x7ff) / 1023.0f - 1;
    const float z = float(bits >> 22) / 511.0f - 1;
    // The fields' rounding takes a few a little past unit length.
    const float rest = 1 - (x * x + y * y + z * z);
    return {x, y, z, rest > 0 ? std::sqrt(rest) : 0.0f};
}

Error Model::load(const std::vector<uint8_t> &mdl, const std::vector<uint8_t> &mdx) {
    *this = {};
    if (mdl.size() < kBase + kGeometryHeader + kModelHeader + 28)
        return Error::fail("an MDL is at least 208 bytes; this has " + std::to_string(mdl.size()));
    if (readLE32(mdl.data()) != 0)
        return Error::fail("not a binary MDL: its first word isn't 0");
    const Data d(mdl);
    const Rows rows(mdx, d);
    if (d.u8(76) != 2)
        d.fail("its geometry header's type is " + std::to_string(d.u8(76)) + ", not a model's 2");
    _name = d.name(8, 32);
    _classification = d.u8(80);
    _fog = d.u8(83) != 0;
    _animationScale = d.f32(80 + 52);
    _supermodel = d.name(80 + 56, 32);
    const auto [namesAt, nameCount] = d.array(168 + 16, 4, "the names");
    for (size_t i = 0; i < nameCount; ++i)
        _names.push_back(d.string(d.u32(namesAt + 4 * i)));
    readTree(d, &rows, d.u32(40), _names, _nodes);
    // The bone map counts nodes in a depth-first walk, which isn't the
    // order of their numbers in every model: in P_BastilaBB 8 of the
    // torso's 16 bones are another node by number (seen).
    std::vector<uint16_t> walked;
    std::vector<int> todo{0};
    while (!_nodes.empty() && !todo.empty()) {
        const int i = todo.back();
        todo.pop_back();
        walked.push_back(uint16_t(i));
        const auto &children = _nodes[size_t(i)].children;
        for (auto c = children.rbegin(); c != children.rend(); ++c)
            todo.push_back(*c);
    }
    for (MDLNode &n : _nodes)
        if (n.mesh)
            for (uint16_t &node : n.mesh->slotNodes)
                node = node < walked.size() ? walked[node] : kNoNode;
    const auto [animsAt, animCount] = d.array(80 + 8, 4, "the animations");
    for (size_t i = 0; i < animCount && !d.failed(); ++i) {
        const size_t at = d.u32(animsAt + 4 * i);
        if (!d.need(at, kGeometryHeader + 56, "an animation"))
            break;
        if (d.u8(at + 76) != 5) {
            d.fail("an animation's geometry header's type is " + std::to_string(d.u8(at + 76)) + ", not 5");
            break;
        }
        MDLAnimation a;
        a.name = d.name(at + 8, 32);
        a.length = d.f32(at + 80);
        a.transition = d.f32(at + 84);
        a.root = d.name(at + 88, 32);
        const auto [eventsAt, events] = d.array(at + 120, kEventBytes, "an animation's events");
        for (size_t e = 0; e < events; ++e)
            a.events.push_back({d.f32(eventsAt + e * kEventBytes), d.name(eventsAt + e * kEventBytes + 4, 32)});
        readTree(d, nullptr, d.u32(at + 40), _names, a.nodes);
        _animations.push_back(std::move(a));
    }
    if (d.failed()) {
        const std::string why = d.why();
        *this = {};
        return Error::fail(why);
    }
    return {};
}

int Model::find(const std::string &name) const {
    const std::string key = lower(name);
    for (size_t i = 0; i < _nodes.size(); ++i)
        if (lower(_nodes[i].name) == key)
            return int(i);
    return -1;
}

} // namespace reluva::odyssey
