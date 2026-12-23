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
    if (m == "CreateFrame") { // (parent, out): IDirect3DRMFrame, or Frame2 from IDirect3DRM2
        if (!c.valid(c.arg(2), 4))
            return kRmErrBadValue;
        auto f = s->make<Frame>();
        if (auto p = s->com.shared<Frame>(c.arg(1))) {
            f->parent = p;
            p->children.push_back(f);
        }
        c.write32(c.arg(2), s->com.pointer(f, two ? s->interfaces.frame2 : s->interfaces.frame));
        return kRmOk;
    }
    if (m == "CreateViewport") { // (device, camera, x, y, width, height, out)
        auto device = s->com.shared<Device>(c.arg(1));
        auto camera = s->com.shared<Frame>(c.arg(2));
        if (!device || !camera || !c.valid(c.arg(7), 4))
            return kRmErrBadValue;
        auto v = s->make<Viewport>();
        v->device = device;
        v->camera = camera;
        v->x = int32_t(c.arg(3));
        v->y = int32_t(c.arg(4));
        v->width = int32_t(c.arg(5));
        v->height = int32_t(c.arg(6));
        c.write32(c.arg(7), s->com.pointer(v, s->interfaces.viewport));
        return kRmOk;
    }
    if (m == "CreateLight" || m == "CreateLightRGB") { // (type, colour or r, g, b, out)
        const uint32_t out = c.arg(m == "CreateLight" ? 3 : 5);
        if (!c.valid(out, 4))
            return kRmErrBadValue;
        auto l = s->make<Light>();
        l->type = c.arg(1);
        l->color = m == "CreateLight" ? c.arg(2) : colorRgb(asFloat(c.arg(2)), asFloat(c.arg(3)), asFloat(c.arg(4)));
        c.write32(out, s->com.pointer(l, s->interfaces.light));
        return kRmOk;
    }
    if (m == "CreateMaterial") { // (power, out)
        if (!c.valid(c.arg(2), 4))
            return kRmErrBadValue;
        auto mat = s->make<Material>();
        mat->power = asFloat(c.arg(1));
        c.write32(c.arg(2), s->com.pointer(mat, s->interfaces.material));
        return kRmOk;
    }
    if (m == "CreateTextureFromSurface") { // (surface, out): IDirect3DRMTexture2 from IDirect3DRM2
        auto surface = s->dx.com.shared<dx::Surface>(c.arg(1));
        if (!surface || !c.valid(c.arg(2), 4))
            return kRmErrBadValue;
        auto t = s->make<Texture>();
        t->surface = surface;
        t->colors = s->defaultTextureColors;
        t->shades = s->defaultTextureShades;
        c.write32(c.arg(2), s->com.pointer(t, two ? s->interfaces.texture2 : s->interfaces.texture));
        return kRmOk;
    }
    if (m == "CreateMesh") { // (out)
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        c.write32(c.arg(1), s->com.pointer(s->make<Mesh>(), s->interfaces.mesh));
        return kRmOk;
    }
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
    if (m == "GetSearchPath") { // (size*, buffer): the size with its NUL
        const uint32_t need = uint32_t(s->searchPath.size() + 1);
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        if (c.arg(2)) {
            if (c.read32(c.arg(1)) < need || !c.valid(c.arg(2), need))
                return kRmErrBadValue;
            c.writeString(c.arg(2), s->searchPath, need);
        }
        c.write32(c.arg(1), need);
        return kRmOk;
    }
    if (m == "Tick") // nothing moves by itself here: no move callbacks or velocities yet
        return kRmOk;
    if (m == "CreateDeviceFromD3D") { // (IDirect3D2*, IDirect3DDevice2*, out)
        auto d3d = s->dx.com.shared<dx::Device>(c.arg(2));
        if (!d3d || !c.valid(c.arg(3), 4))
            return kRmErrBadValue;
        auto d = s->make<Device>();
        d->d3d = d3d;
        d->d3dPointer = c.arg(2);
        d->direct3dPointer = c.arg(1);
        c.write32(c.arg(3), s->com.pointer(d, two ? s->interfaces.device2 : s->interfaces.device));
        return kRmOk;
    }
    return std::nullopt;
}

} // namespace rm

using namespace rm;

Direct3DRM::~Direct3DRM() = default;

Direct3DRM::Direct3DRM(Win32Process &process, DirectX &directX) : _s(std::make_unique<State>(process, directX)) {
    State *s = _s.get();
    for (ComInterface *f : s->interfaces.all())
        s->com.define(*f);
    // Direct3DRMCreate(out): an IDirect3DRM.
    process.provideStdcall("d3drm.dll", "Direct3DRMCreate", 1, [s](Cpu &c) -> uint32_t {
        if (!c.valid(c.arg(0), 4))
            return kRmErrBadValue;
        auto rm = std::make_shared<Rm>();
        rm->s = s;
        c.write32(c.arg(0), s->com.pointer(rm, s->interfaces.rm));
        return kRmOk;
    });
    // D3DRMCreateColorRGBA(r, g, b, a): a D3DCOLOR, each part 0 to 1.
    process.provideStdcall("d3drm.dll", "D3DRMCreateColorRGBA", 4, [](Cpu &c) -> uint32_t {
        return colorRgb(asFloat(c.arg(0)), asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
    });
}

size_t Direct3DRM::objectsMade() const {
    return _s->made;
}

} // namespace reluva::x86
