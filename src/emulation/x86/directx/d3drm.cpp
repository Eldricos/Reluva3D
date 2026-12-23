// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/d3drm.h"

#include "emulation/x86/com.h"
#include "emulation/x86/directx/retained.h"

#include <string_view>

namespace reluva::x86 {

namespace rm {

const ComInterface *Rm::query(const std::string &iid) {
    if (iid == s->interfaces.rm.iid)
        return &s->interfaces.rm;
    if (iid == s->interfaces.rm2.iid)
        return &s->interfaces.rm2;
    return nullptr;
}

std::optional<uint32_t> Rm::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const bool two = &iface == &s->interfaces.rm2;
    const Interfaces &f = s->interfaces;
    if (m == "CreateFrame") { // (parent, out)
        auto frame = s->make<Frame>();
        if (auto p = s->com.shared<Frame>(c.arg(1))) {
            frame->parent = p;
            p->children.push_back(frame);
        }
        return s->giveNew(c.arg(2), frame, two ? f.frame2 : f.frame);
    }
    if (m == "CreateViewport") { // (device, camera, x, y, width, height, out)
        auto v = s->make<Viewport>();
        const uint32_t r = v->init(c.arg(1), c.arg(2), {c.arg(3), c.arg(4), c.arg(5), c.arg(6)});
        return r == kRmOk ? s->giveNew(c.arg(7), v, f.viewport) : r;
    }
    if (m == "CreateLight") { // (type, colour, out)
        auto l = s->make<Light>();
        l->type = c.arg(1);
        l->color = c.arg(2);
        return s->giveNew(c.arg(3), l, f.light);
    }
    if (m == "CreateLightRGB") { // (type, r, g, b, out)
        auto l = s->make<Light>();
        l->type = c.arg(1);
        l->color = colorRgb(asFloat(c.arg(2)), asFloat(c.arg(3)), asFloat(c.arg(4)));
        return s->giveNew(c.arg(5), l, f.light);
    }
    if (m == "CreateMaterial") { // (power, out)
        auto mat = s->make<Material>();
        mat->power = asFloat(c.arg(1));
        return s->giveNew(c.arg(2), mat, f.material);
    }
    if (m == "CreateTextureFromSurface") { // (surface, out)
        auto surface = s->dx.com.shared<dx::Surface>(c.arg(1));
        if (!surface)
            return kRmErrBadValue;
        auto t = s->make<Texture>();
        t->surface = surface;
        t->colors = s->defaultTextureColors;
        t->shades = s->defaultTextureShades;
        return s->giveNew(c.arg(2), t, two ? f.texture2 : f.texture);
    }
    if (m == "CreateTexture" || m == "LoadTexture" || m == "LoadTextureFromResource") { // (what of, out)
        auto t = s->make<Texture>();
        t->colors = s->defaultTextureColors;
        t->shades = s->defaultTextureShades;
        if (m == "LoadTextureFromResource" && two) { // (module, name, type, out)
            const uint32_t r = t->initFromResource(c, c.arg(1), c.arg(2), c.arg(3));
            return r == kRmOk ? s->giveNew(c.arg(4), t, f.texture2) : r;
        }
        const uint32_t r = m == "CreateTexture" ? t->initFromImage(c, c.arg(1))
                           : m == "LoadTexture" ? t->initFromName(c, c.arg(1) ? c.string(c.arg(1)) : "", !two)
                                                : t->initFromResource(c, c.arg(1), true);
        return r == kRmOk ? s->giveNew(c.arg(2), t, two ? f.texture2 : f.texture) : r;
    }
    if (m == "CreateMeshBuilder")
        return s->giveNew(c.arg(1), s->make<MeshBuilder>(), two ? f.meshBuilder2 : f.meshBuilder);
    if (m == "CreateAnimation")
        return s->giveNew(c.arg(1), s->make<Animation>(), f.animation);
    if (m == "CreateAnimationSet")
        return s->giveNew(c.arg(1), s->make<AnimationSet>(), f.animationSet);
    if (m == "Load") // (source, what of it, IIDs, how many, options, function, argument, textures', argument, parent)
        return loadObjects({c.arg(1), c.arg(2), c.arg(5), c.arg(8), c.arg(9), s->com.shared<Frame>(c.arg(10))},
                           c.arg(3), c.arg(4), c.arg(6), c.arg(7), *s);
    if (auto r = meshMethod(m, c))
        return r;
    if (m == "SetDefaultTextureColors" || m == "SetDefaultTextureShades") {
        (m == "SetDefaultTextureColors" ? s->defaultTextureColors : s->defaultTextureShades) = c.arg(1);
        return kRmOk;
    }
    if (m == "SetSearchPath" || m == "AddSearchPath") { // a list of folders, between semicolons
        const std::string path = c.arg(1) ? c.string(c.arg(1)) : "";
        if (m == "SetSearchPath" || s->searchPath.empty())
            s->searchPath = path;
        else if (!path.empty())
            s->searchPath += ";" + path;
        return kRmOk;
    }
    if (m == "GetSearchPath")
        return giveText(c, c.arg(1), c.arg(2), s->searchPath);
    if (m == "Tick") {
        tick(c, asFloat(c.arg(1)));
        return kRmOk;
    }
    if (auto r = deviceMethod(m, two ? f.device2 : f.device, c))
        return r;
    if (auto r = objectsMethod(m, c))
        return r;
    return std::nullopt;
}

// The scenes moved, each device's viewports drawn, and what's drawn shown.
void Rm::tick(Cpu &c, float delta) const {
    for (const auto &frame : s->every<Frame>())
        if (!frame->parent.lock())
            frame->move(c, delta);
    for (const auto &device : s->every<Device>()) {
        for (const auto &v : s->every<Viewport>())
            if (v->device == device && v->camera) {
                v->clear();
                v->render(*v->camera->scene());
            }
        device->update(c);
    }
}

std::optional<uint32_t> Rm::deviceMethod(std::string_view m, const ComInterface &as, Cpu &c) const {
    if (m == "CreateDevice") // "Not implemented on the Windows platform"
        return kENotImpl;
    auto d = [this] { return s->make<Device>(); };
    auto given = [&](const std::shared_ptr<Device> &device, uint32_t r, int out) {
        return r == kRmOk ? s->giveNew(c.arg(out), device, as) : r;
    };
    if (m == "CreateDeviceFromD3D") { // (IDirect3D*, IDirect3DDevice*, out)
        const auto device = d();
        return given(device, device->init(c.arg(1), c.arg(2)), 3);
    }
    if (m == "CreateDeviceFromSurface") { // (GUID, DirectDraw, surface, out)
        const auto device = d();
        return given(device, device->initFromSurface(c, c.arg(1), s->dx.com.shared<dx::Surface>(c.arg(3))), 4);
    }
    if (m == "CreateDeviceFromClipper") { // (clipper, GUID, width, height, out)
        const auto device = d();
        return given(device, device->initFromClipper(c, c.arg(1), c.arg(2), int32_t(c.arg(3)), int32_t(c.arg(4))), 5);
    }
    if (m == "GetDevices") {
        const auto devices = s->every<Device>();
        return s->giveArray(c.arg(1), s->interfaces.deviceArray, &s->interfaces.device,
                            {devices.begin(), devices.end()});
    }
    return std::nullopt;
}

std::optional<uint32_t> Rm::meshMethod(std::string_view m, Cpu &c) const {
    const Interfaces &f = s->interfaces;
    if (m == "CreateMesh")
        return s->giveNew(c.arg(1), s->make<Mesh>(), f.mesh);
    if (m == "CreateFace")
        return s->giveNew(c.arg(1), s->make<Face>(), f.face);
    if (m == "CreateWrap") { // (Init's, out)
        const auto wrap = s->make<Wrap>();
        const uint32_t r = wrap->init(c);
        return r == kRmOk ? s->giveNew(c.arg(16), wrap, f.wrap) : r;
    }
    return std::nullopt;
}

std::optional<uint32_t> Rm::objectsMethod(std::string_view m, Cpu &c) const {
    if (m == "GetNamedObject") { // (name, out): the first of the name; none, and it's still D3DRM_OK
        const std::string name = c.arg(1) ? c.string(c.arg(1)) : "";
        for (const auto &o : s->every<RmObject>())
            if (!name.empty() && o->name == name)
                return s->give(c.arg(2), o, *o->query(kIidObject));
        return s->give(c.arg(2), nullptr, s->interfaces.rm);
    }
    if (m == "EnumerateObjects") { // (function, argument): the program releases each
        for (const auto &o : s->every<RmObject>()) {
            o->refs++;
            s->callWith(c.arg(1), o, *o->query(kIidObject), {c.arg(2)});
        }
        return kRmOk;
    }
    if (m == "CreateObject") { // (class, outer, interface, out)
        const std::shared_ptr<RmObject> o = makeByClass(ComHost::guid(c, c.arg(1)));
        if (!o)
            return kClassNotRegistered;
        const ComInterface *as = o->query(ComHost::guid(c, c.arg(3)));
        return as ? s->giveNew(c.arg(4), o, *as) : kENoInterface;
    }
    return std::nullopt;
}

std::shared_ptr<RmObject> Rm::makeByClass(const std::string &id) const {
    // CLSID_CDirect3DRMDevice to CLSID_CDirect3DRMTexture are 4fa3568e to 4fa35695.
    const std::string tail = "-623f-11cf-ac4a-0000c03825a1}";
    if (id == "{4fa3568e" + tail)
        return s->make<Device>();
    if (id == "{4fa3568f" + tail)
        return s->make<Viewport>();
    if (id == "{4fa35690" + tail)
        return s->make<Frame>();
    if (id == "{4fa35691" + tail)
        return s->make<Mesh>();
    if (id == "{4fa35692" + tail)
        return s->make<MeshBuilder>();
    if (id == "{4fa35693" + tail)
        return s->make<Face>();
    if (id == "{4fa35696" + tail)
        return s->make<Wrap>();
    if (id == "{4fa35694" + tail)
        return s->make<Light>();
    if (id == "{4fa35695" + tail)
        return s->make<Texture>();
    if (id == "{4fa35697" + tail)
        return s->make<Material>();
    if (id == "{4fa35698" + tail)
        return s->make<Animation>();
    if (id == "{4fa35699" + tail)
        return s->make<AnimationSet>();
    return nullptr;
}

} // namespace rm

using namespace rm;

Direct3DRM::~Direct3DRM() {
    _s->closing = true;
}

Direct3DRM::Direct3DRM(Win32Process &process, DirectX &directX) : _s(std::make_unique<State>(process, directX)) {
    State *s = _s.get();
    s->com.released = [s] { s->tellLeaving(); };
    for (ComInterface *f : s->interfaces.all())
        s->com.define(*f);
    // Direct3DRMCreate(out): an IDirect3DRM.
    process.provideStdcall("d3drm.dll", "Direct3DRMCreate", 1, [s](Cpu &c) -> uint32_t {
        auto rm = std::make_shared<Rm>();
        rm->s = s;
        return s->giveNew(c.arg(0), rm, s->interfaces.rm);
    });
    provideFunctions(process);
}

size_t Direct3DRM::objectsMade() const {
    return _s->objectsMade;
}

} // namespace reluva::x86
