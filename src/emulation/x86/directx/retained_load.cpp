// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Load methods: objects made from a .x file's.

#include "common/log.h"
#include "common/x_file.h"
#include "emulation/x86/directx/retained.h"

#include <algorithm>
#include <map>
#include <set>

namespace reluva::x86::rm {

namespace {

// D3DRMLOAD_
constexpr uint32_t kFromResource = 0x1;
constexpr uint32_t kFromMemory = 0x2;
constexpr uint32_t kFromElsewhere = 0x4 | 0x8; // a stream, a URL
constexpr uint32_t kByName = 0x10;
constexpr uint32_t kByPosition = 0x20;
constexpr uint32_t kByGuid = 0x40;
constexpr uint32_t kFirst = 0x80;
constexpr uint32_t kInstanceByReference = 0x100;
constexpr uint32_t kInstanceByCopying = 0x200;

using xfile::Object;

// An object's numbers, taken in order; 0s once they've run out.
class Numbers {
public:
    explicit Numbers(const Object &o) : _from(o.numbers) {}
    double next() {
        if (_at < _from.size())
            return _from[_at++];
        _ranOut = true;
        return 0;
    }
    float real() { return float(next()); }
    uint32_t whole() {
        const double v = next();
        return v >= 0 && v < 4294967296.0 ? uint32_t(v) : ~0u;
    }
    Vector vector() {
        const float x = real();
        const float y = real();
        return {x, y, real()};
    }
    // A count of things of at least `each` numbers: 0 if there aren't so many left.
    uint32_t count(size_t each) {
        const uint32_t n = whole();
        if (n <= (_from.size() - _at) / each)
            return n;
        _ranOut = true;
        return 0;
    }
    bool ranOut() const { return _ranOut; }

private:
    const std::vector<double> &_from;
    size_t _at = 0;
    bool _ranOut = false;
};

class Loader {
public:
    Loader(const LoadFrom &from, Direct3DRM::State &s) : _from(from), _s(s) {}

    // The file read: D3DRM_OK or what's wrong.
    uint32_t open() {
        std::optional<std::vector<uint8_t>> bytes;
        Cpu &c = _s.cpu;
        if (_from.options & kFromElsewhere)
            return kRmErrFileNotFound;
        if (_from.options & kFromResource) { // D3DRMLOADRESOURCE: module, name, type
            if (!c.valid(_from.source, 12))
                return kRmErrBadValue;
            const auto [address, size] =
                _s.process.resource(c.read32(_from.source), c.read32(_from.source + 8), c.read32(_from.source + 4));
            bytes = _s.readMemory(address, size);
            if (!bytes)
                return kRmErrNotFound;
        } else if (_from.options & kFromMemory) { // D3DRMLOADMEMORY: where, size
            if (!c.valid(_from.source, 8))
                return kRmErrBadValue;
            bytes = _s.readMemory(c.read32(_from.source), c.read32(_from.source + 4));
            if (!bytes)
                return kRmErrBadValue;
        } else {
            bytes = _s.readFile(_from.source ? c.string(_from.source) : "");
            if (!bytes)
                return kRmErrFileNotFound;
        }
        if (const Error e = xfile::read(bytes->data(), bytes->size(), _objects)) {
            log::warning("Direct3DRM: %s", e.message.c_str());
            return kRmErrBadFile;
        }
        for (const auto &o : _objects)
            findParents(*o);
        return kRmOk;
    }

    // The file's objects the options name: by name any, by position or
    // else those not in another.
    std::vector<const Object *> chosen() const {
        std::vector<const Object *> all;
        for (const auto &o : _objects)
            all.push_back(o.get());
        Cpu &c = _s.cpu;
        if (_from.options & kByGuid) // objects have none
            return {};
        if (_from.options & kByPosition) {
            const uint32_t at = c.valid(_from.which, 4) ? c.read32(_from.which) : ~0u;
            return at < all.size() ? std::vector{all[at]} : std::vector<const Object *>{};
        }
        if (_from.options & kByName) {
            const std::string name = _from.which ? c.string(_from.which) : "";
            for (const Object *o : inOrder(all))
                if (o->name == name)
                    return {o};
            return {};
        }
        return all;
    }

    // The first of those the options name that's of a type; null if there's none.
    const Object *first(const std::string &type) const {
        for (const Object *o : chosen())
            if (o->type == type)
                return o;
        return nullptr;
    }

    // Those and every one in them, the highest first.
    static std::vector<const Object *> inOrder(std::vector<const Object *> objects) {
        std::set<const Object *> seen(objects.begin(), objects.end());
        for (size_t i = 0; i < objects.size(); ++i) {
            const Object *o = objects[i];
            for (const Object::Part &p : o->parts)
                if (p.object && seen.insert(p.object.get()).second)
                    objects.push_back(p.object.get());
        }
        return objects;
    }

    // Frames with no parent in the file stay without one, though an
    // animation is of them.
    void keepRoots() { _rootsParent = nullptr; }

    std::shared_ptr<MeshBuilder> builder(const Object &o) {
        auto &made = _builders[&o];
        if (!made)
            made = instance<MeshBuilder>(o.name);
        if (made)
            return made;
        made = internal<MeshBuilder>(o.name);
        const auto kept = made;
        fill(*kept, o);
        return kept;
    }

    std::shared_ptr<Frame> frame(const Object &o, const std::shared_ptr<Frame> &parent) {
        std::shared_ptr<Frame> f = (_from.options & kInstanceByReference) ? named<Frame>(o.name) : nullptr;
        const bool fresh = !f;
        if (fresh)
            f = internal<Frame>(o.name);
        _frames[&o] = f;
        if (++_framesMade > kMostFrames) {
            bad = true;
            return f;
        }
        if (parent && !f->parent.lock() && f != parent) {
            f->parent = parent;
            parent->children.push_back(f);
        }
        if (!fresh)
            return f;
        if (const Object *m = o.find("FrameTransformMatrix")) {
            Numbers n(*m);
            for (float &v : f->transform)
                v = n.real();
            bad = bad || n.ranOut();
        }
        for (const Object::Part &p : o.parts) {
            if (!p.object)
                continue;
            if (p.object->type == "Mesh")
                f->visuals.push_back(builder(*p.object));
            else if (p.object->type == "Frame")
                frame(*p.object, f);
        }
        return f;
    }

    std::shared_ptr<Animation> animation(const Object &o) {
        auto &made = _animations[&o];
        if (made)
            return made;
        made = internal<Animation>(o.name);
        const auto a = made;
        for (const Object::Part &p : o.parts) {
            if (!p.object)
                continue;
            Numbers n(*p.object);
            if (p.object->type == "Frame") {
                a->frame = placedFrame(*p.object);
            } else if (p.object->type == "AnimationOptions") {
                const uint32_t closedOrOpen = n.whole() ? 0x1 : 0x2;
                a->options = closedOrOpen | (n.whole() ? 0x4 : 0x8);
            } else if (p.object->type == "AnimationKey") {
                keys(*a, n);
            }
            bad = bad || n.ranOut();
        }
        return a;
    }

    void animationSet(AnimationSet &into, const Object &o) {
        for (const Object::Part &p : o.parts)
            if (p.object && p.object->type == "Animation")
                into.animations.push_back(animation(*p.object));
    }

    // Whichever of the kinds loaded an object is; null for any other.
    std::shared_ptr<RmObject> any(const Object &o) {
        if (o.type == "Mesh")
            return builder(o);
        if (o.type == "Frame")
            return placedFrame(o);
        if (o.type == "Animation")
            return animation(o);
        if (o.type != "AnimationSet")
            return nullptr;
        const auto set = internal<AnimationSet>(o.name);
        animationSet(*set, o);
        return set;
    }

    void fill(MeshBuilder &b, const Object &o) {
        Numbers n(o);
        const uint32_t vertices = n.count(3);
        for (uint32_t i = 0; i < vertices; ++i) {
            Mesh::Vertex v;
            v.position = n.vector();
            v.color = 0xffffffff;
            b.geometry->vertices.push_back(v);
        }
        std::vector<std::shared_ptr<Face>> faces; // the file's, some of which may be no faces at all
        const uint32_t count = n.count(1);
        for (uint32_t i = 0; i < count; ++i) {
            const auto &face = faces.emplace_back(b.newFace());
            for (uint32_t k = n.count(1); k > 0; --k)
                face->corners.push_back({n.whole(), kNoNormal});
            for (const Face::Corner &corner : face->corners)
                if (corner.vertex >= vertices) {
                    face->corners.clear();
                    bad = true;
                    break;
                }
        }
        bad = bad || n.ranOut();
        bool normals = false;
        for (const Object::Part &p : o.parts) {
            if (!p.object)
                continue;
            Numbers of(*p.object);
            const std::string &type = p.object->type;
            if (type == "MeshNormals") {
                normals = true;
                readNormals(*b.geometry, faces, of);
            } else if (type == "MeshTextureCoords") {
                const uint32_t have = std::min(of.count(2), vertices);
                for (uint32_t i = 0; i < have; ++i) {
                    b.geometry->vertices[i].u = of.real();
                    b.geometry->vertices[i].v = of.real();
                }
            } else if (type == "MeshFaceWraps") {
                const uint32_t have = std::min<uint32_t>(of.count(2), uint32_t(faces.size()));
                for (uint32_t i = 0; i < have; ++i) {
                    faces[i]->mapping = of.next() != 0 ? kMapWrapU : 0;
                    faces[i]->mapping |= of.next() != 0 ? kMapWrapV : 0;
                }
            } else if (type == "MeshVertexColors") {
                b.colorSource = 1; // D3DRMCOLOR_FROMVERTEX
                for (uint32_t i = of.count(5); i > 0; --i) {
                    const uint32_t vertex = of.whole();
                    const uint32_t color = readColor(of, true);
                    if (vertex < vertices)
                        b.geometry->vertices[vertex].color = color;
                }
            } else if (type == "MeshMaterialList") {
                readMaterials(faces, *p.object, of);
            }
            bad = bad || of.ranOut();
        }
        if (!normals)
            b.generateNormals(std::nullopt);
        b.geometry->version++;
    }

    // Frames of frames referred to more than once multiply: a few lines can ask for billions.
    static constexpr size_t kMostFrames = 65536;

    bool bad = false; // something in the file isn't whole

private:
    const LoadFrom &_from;
    Direct3DRM::State &_s;
    std::vector<std::shared_ptr<Object>> _objects;
    std::map<const Object *, const Object *> _parents; // each frame in another's
    std::shared_ptr<Frame> _rootsParent = _from.parent;
    std::map<const Object *, std::shared_ptr<MeshBuilder>> _builders;
    std::map<const Object *, std::shared_ptr<Frame>> _frames;
    size_t _framesMade = 0;
    std::map<const Object *, std::shared_ptr<Animation>> _animations;
    struct Look {
        uint32_t color = 0xffffffff;
        std::shared_ptr<Material> material;
        std::shared_ptr<Texture> texture;
    };
    std::map<const Object *, Look> _looks;
    std::map<std::string, std::shared_ptr<Texture>> _textures;

    void findParents(const Object &o) {
        for (const Object::Part &p : o.parts) {
            if (!p.object)
                continue;
            if (o.type == "Frame" && p.object->type == "Frame")
                _parents.try_emplace(p.object.get(), &o);
            if (!p.reference)
                findParents(*p.object);
        }
    }
    // A frame, made with all of the hierarchy it's in.
    std::shared_ptr<Frame> placedFrame(const Object &o) {
        if (const auto it = _frames.find(&o); it != _frames.end())
            return it->second;
        const Object *root = &o;
        for (auto up = _parents.find(root); up != _parents.end(); up = _parents.find(root))
            root = up->second;
        if (!_frames.count(root))
            frame(*root, _rootsParent);
        const auto it = _frames.find(&o);
        return it != _frames.end() ? it->second : frame(o, _rootsParent);
    }

    // One of the program's objects that has the name already.
    template<class T>
    std::shared_ptr<T> named(const std::string &name) const {
        if (!name.empty())
            for (const auto &o : _s.every<T>())
                if (o->name == name)
                    return o;
        return nullptr;
    }
    // The same as the options ask for it: itself, a copy, or none.
    template<class T>
    std::shared_ptr<T> instance(const std::string &name) {
        if (!(_from.options & (kInstanceByReference | kInstanceByCopying)))
            return nullptr;
        const std::shared_ptr<T> found = named<T>(name);
        if (!found || (_from.options & kInstanceByReference))
            return found;
        const auto copied = std::static_pointer_cast<T>(_s.adopt(found->copy()));
        copied->refs = 0;
        copied->destroyCallbacks.clear();
        return copied;
    }
    // A new object, the program not having one yet.
    template<class T>
    std::shared_ptr<T> internal(const std::string &name) {
        const auto o = _s.make<T>();
        o->refs = 0;
        o->name = name;
        return o;
    }

    static uint32_t readColor(Numbers &n, bool alpha) {
        const float r = n.real();
        const float g = n.real();
        const float b = n.real();
        return colorRgb(r, g, b, alpha ? n.real() : 1);
    }

    void readNormals(Geometry &g, const std::vector<std::shared_ptr<Face>> &faces, Numbers &n) {
        const uint32_t normals = n.count(3);
        for (uint32_t i = 0; i < normals; ++i)
            g.normals.push_back(n.vector());
        const uint32_t count = n.count(1);
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t corners = n.count(1);
            for (uint32_t k = 0; k < corners; ++k) {
                const uint32_t normal = n.whole();
                if (i < faces.size() && k < faces[i]->corners.size() && normal < normals)
                    faces[i]->corners[k].normal = normal;
            }
        }
    }

    void readMaterials(const std::vector<std::shared_ptr<Face>> &faces, const Object &list, Numbers &n) {
        std::vector<const Look *> looks;
        for (const Object::Part &p : list.parts)
            if (p.object && p.object->type == "Material")
                looks.push_back(&look(*p.object));
        n.whole(); // how many materials
        const uint32_t count = n.count(1);
        uint32_t which = 0;
        for (size_t i = 0; i < faces.size(); ++i) {
            if (i < count) // the faces beyond the list have its last (inferred: files give one for all)
                which = n.whole();
            if (which >= looks.size())
                continue;
            faces[i]->color = looks[which]->color;
            faces[i]->material = looks[which]->material;
            faces[i]->texture = looks[which]->texture;
        }
    }

    const Look &look(const Object &o) {
        const auto [it, isNew] = _looks.try_emplace(&o);
        Look &l = it->second;
        if (!isNew)
            return l;
        Numbers n(o);
        l.color = readColor(n, true);
        l.material = instance<Material>(o.name);
        if (!l.material) {
            l.material = internal<Material>(o.name);
            l.material->power = n.real();
            l.material->specular = n.vector();
            l.material->emissive = n.vector();
            bad = bad || n.ranOut();
        }
        const Object *texture = o.find("TextureFilename");
        if (!texture) // as some writers spell it (inferred)
            texture = o.find("TextureFileName");
        if (texture && !texture->strings.empty())
            l.texture = textureOf(texture->strings[0]);
        return l;
    }

    // A texture by its file's name: the program's, if it gave a function
    // for them; none if there's no such file, the faces then plain.
    std::shared_ptr<Texture> textureOf(const std::string &name) {
        const auto [it, isNew] = _textures.try_emplace(name);
        std::shared_ptr<Texture> &t = it->second;
        if (!isNew)
            return t;
        t = instance<Texture>(name);
        if (t)
            return t;
        if (_from.textureFunction) {
            const auto length = uint32_t(name.size() + 1);
            const uint32_t memory = _s.process.memory().alloc(length + 4);
            if (!memory)
                return t;
            _s.cpu.writeString(memory + 4, name, length);
            const uint32_t r = _s.call(_from.textureFunction, {memory + 4, _from.textureArgument, memory});
            if (r == kRmOk)
                t = _s.com.shared<Texture>(_s.cpu.read32(memory));
            _s.process.memory().free(memory);
            if (t && t->refs > 0 && --t->refs == 0) // the function's, now the mesh's
                _s.com.release(t.get());
            return t;
        }
        const auto made = internal<Texture>(name);
        made->colors = _s.defaultTextureColors;
        made->shades = _s.defaultTextureShades;
        if (made->initFromName(_s.cpu, name, false) == kRmOk)
            t = made;
        else
            log::warning("Direct3DRM: no texture %s", name.c_str());
        return t;
    }

    void keys(Animation &a, Numbers &n) {
        const uint32_t kind = n.whole();
        for (uint32_t i = n.count(2); i > 0; --i) {
            const float time = n.real();
            const uint32_t count = n.count(1);
            std::array<float, 4> v{};
            for (uint32_t k = 0; k < count; ++k) {
                const float f = n.real();
                if (k < 4)
                    v[k] = f;
            }
            if (kind == 0 && count == 4)
                a.rotations.add(time, {v[0], {v[1], v[2], v[3]}});
            else if (kind == 1 && count == 3)
                a.scales.add(time, {v[0], v[1], v[2]});
            else if (kind == 2 && count == 3)
                a.positions.add(time, {v[0], v[1], v[2]});
        }
    }
};

// What an IID asks for of a .x file: its template's name; empty for none.
std::string typeOf(const std::string &iid, const Interfaces &f) {
    if (iid == f.meshBuilder.iid || iid == f.meshBuilder2.iid)
        return "Mesh";
    if (iid == f.frame.iid || iid == f.frame2.iid)
        return "Frame";
    if (iid == f.animation.iid)
        return "Animation";
    return iid == f.animationSet.iid ? "AnimationSet" : "";
}

} // namespace

uint32_t loadMesh(const LoadFrom &from, MeshBuilder &into, Direct3DRM::State &s) {
    Loader loader(from, s);
    if (const uint32_t r = loader.open())
        return r;
    const Object *o = loader.first("Mesh");
    if (!o)
        return kRmErrNotFound;
    into.geometry = std::make_shared<Geometry>();
    into.faces.clear();
    into.name = o->name;
    loader.fill(into, *o);
    return loader.bad ? kRmErrBadFile : kRmOk;
}

uint32_t loadFrame(const LoadFrom &from, const std::shared_ptr<Frame> &into, Direct3DRM::State &s) {
    Loader loader(from, s);
    if (const uint32_t r = loader.open())
        return r;
    const Object *o = loader.first("Frame");
    if (!o)
        return kRmErrNotFound;
    loader.frame(*o, into);
    return loader.bad ? kRmErrBadFile : kRmOk;
}

uint32_t loadAnimations(const LoadFrom &from, AnimationSet &into, Direct3DRM::State &s) {
    Loader loader(from, s);
    if (const uint32_t r = loader.open())
        return r;
    const Object *o = loader.first("AnimationSet");
    if (!o)
        return kRmErrNotFound;
    into.name = o->name;
    loader.animationSet(into, *o);
    return loader.bad ? kRmErrBadFile : kRmOk;
}

uint32_t loadObjects(const LoadFrom &from, uint32_t kinds, uint32_t count, uint32_t function, uint32_t argument,
                     Direct3DRM::State &s) {
    Cpu &c = s.cpu;
    if (count > 16 || !c.valid(kinds, 4 * count))
        return kRmErrBadValue;
    std::map<std::string, std::string> iids; // by type, as the program gave each
    for (uint32_t i = 0; i < count; ++i) {
        const std::string iid = ComHost::guid(c, c.read32(kinds + 4 * i));
        iids[typeOf(iid, s.interfaces)] = iid;
    }
    iids.erase("");
    Loader loader(from, s);
    if (const uint32_t r = loader.open())
        return r;
    if (iids.count("Frame"))
        loader.keepRoots();
    std::vector<const Object *> objects = loader.chosen();
    if (from.options & (kByName | kByPosition | kByGuid)) {
        if (objects.empty())
            return kRmErrNotFound;
    } else if (from.options & kFirst) {
        const auto it =
            std::find_if(objects.begin(), objects.end(), [&](const Object *o) { return iids.count(o->type) != 0; });
        objects = it == objects.end() ? std::vector<const Object *>{} : std::vector{*it};
    }
    std::vector<std::pair<std::shared_ptr<RmObject>, std::string>> made;
    for (const Object *o : Loader::inOrder(std::move(objects)))
        if (const auto it = iids.find(o->type); it != iids.end())
            made.emplace_back(loader.any(*o), it->second);
    if (loader.bad)
        return kRmErrBadFile;
    const uint32_t guid = s.process.memory().alloc(16);
    if (function && guid)
        for (const auto &[object, iid] : made) {
            ComHost::writeGuid(c, guid, iid);
            s.callWith(function, object, *object->query(kIidObject), {guid, argument});
        }
    s.process.memory().free(guid);
    return kRmOk;
}

} // namespace reluva::x86::rm
