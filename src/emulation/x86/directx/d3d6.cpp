// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirect3DDevice3's own methods, as the DirectX 6 documentation describes
// them: the device is Direct3D 7's, and most of its methods are the same
// as IDirect3DDevice7's of the same name. These are the ones that differ:
// Direct3D 5's device descriptions, viewports and light states, the
// textures as IDirect3DTexture2, and the vertex buffers' indexed draw.

#include "emulation/x86/directx/legacy.h"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace reluva::x86::dx {

namespace {

// D3DDP_DONOTLIGHT: the draw's vertices aren't lit, though they have normals.
constexpr uint32_t kDpDoNotLight = 0x10;
constexpr uint32_t kFvfNormal = 0x10;

// D3DNEXT_NEXT, HEAD and TAIL, for NextViewport.
constexpr uint32_t kNextNext = 1;
constexpr uint32_t kNextHead = 2;
constexpr uint32_t kNextTail = 4;

// Direct3D 6 has no LIGHTING state: a draw lights its vertices if they
// have normals, unless its flags say not to.
bool lit(uint32_t fvf, uint32_t flags) {
    return (fvf & kFvfNormal) && !(flags & kDpDoNotLight);
}

} // namespace

std::optional<uint32_t> Device::invoke3(std::string_view m, Cpu &c) {
    // GetCaps(hardware D3DDEVICEDESC*, software D3DDEVICEDESC*): each its
    // size first, as the program's version has it.
    if (m == "GetCaps") {
        for (uint32_t i : {1, 2}) {
            const uint32_t p = c.arg(int(i));
            if (!c.valid(p, 4))
                continue;
            const uint32_t size = std::min(c.read32(p), kDeviceDescSize6);
            if (size >= 4 && c.valid(p, size))
                writeLegacyDesc(c, p, true, i == 1, size);
        }
        return kDDOk;
    }
    if (m == "GetStats") { // D3DSTATS: size, then counts, all 0
        const uint32_t p = c.arg(1);
        if (c.valid(p, 4)) {
            const uint32_t size = std::min(c.read32(p), 64u);
            if (size > 4 && c.valid(p, size))
                std::memset(c.memory().data() + p + 4, 0, size - 4);
        }
        return kDDOk;
    }
    if (m == "AddViewport") {
        auto v = s->com.shared<LegacyViewport>(c.arg(1));
        if (!v)
            return kDDErrInvalidParams;
        v->device = std::static_pointer_cast<Device>(shared_from_this());
        if (std::find(viewports.begin(), viewports.end(), v) == viewports.end())
            viewports.push_back(v);
        return kDDOk;
    }
    if (m == "DeleteViewport") {
        auto v = s->com.shared<LegacyViewport>(c.arg(1));
        if (!v)
            return kDDErrInvalidParams;
        std::erase(viewports, v);
        if (currentViewport == v)
            currentViewport = nullptr;
        v->device.reset();
        return kDDOk;
    }
    // NextViewport(viewport, out, flags): the one after it, or the first or
    // last; 0 past the end.
    if (m == "NextViewport") {
        const uint32_t out = c.arg(2);
        if (!c.valid(out, 4))
            return kDDErrInvalidParams;
        std::shared_ptr<ComObject> next;
        if (c.arg(3) & kNextHead) {
            next = viewports.empty() ? nullptr : viewports.front();
        } else if (c.arg(3) & kNextTail) {
            next = viewports.empty() ? nullptr : viewports.back();
        } else if (c.arg(3) & kNextNext) {
            auto v = s->com.shared<LegacyViewport>(c.arg(1));
            auto it = std::find(viewports.begin(), viewports.end(), v);
            if (it != viewports.end() && ++it != viewports.end())
                next = *it;
        }
        c.write32(out, next ? s->com.pointer(next, s->interfaces.viewport3) : 0);
        return kDDOk;
    }
    // SetCurrentViewport(viewport): one added to the device, drawn in from now.
    if (m == "SetCurrentViewport") {
        auto v = s->com.shared<LegacyViewport>(c.arg(1));
        if (!v || std::find(viewports.begin(), viewports.end(), v) == viewports.end())
            return kDDErrInvalidParams;
        currentViewport = v;
        if (v->set)
            viewport = v->viewport;
        return kDDOk;
    }
    if (m == "GetCurrentViewport") {
        if (!c.valid(c.arg(1), 4))
            return kDDErrInvalidParams;
        if (!currentViewport)
            return kDDErrGeneric;
        ++currentViewport->refs;
        c.write32(c.arg(1), s->com.pointer(currentViewport, s->interfaces.viewport3));
        return kDDOk;
    }
    if (m == "GetDirect3D") {
        if (!c.valid(c.arg(1), 4) || !s->directDraw)
            return kDDErrInvalidParams;
        ++s->directDraw->refs;
        c.write32(c.arg(1), s->com.pointer(s->directDraw, s->interfaces.direct3d3));
        return kDDOk;
    }
    if (m == "GetRenderTarget") {
        if (!c.valid(c.arg(1), 4))
            return kDDErrInvalidParams;
        ++target->refs;
        c.write32(c.arg(1), s->com.pointer(target, s->interfaces.surface4));
        return kDDOk;
    }
    if (m == "SetRenderState") {
        legacyRenderState(c.arg(1), c.arg(2));
        return kDDOk;
    }
    if (m == "SetLightState") {
        setLightState(c.arg(1), c.arg(2));
        return kDDOk;
    }
    if (m == "GetLightState") {
        if (!c.valid(c.arg(2), 4))
            return kDDErrInvalidParams;
        c.write32(c.arg(2), c.arg(1) < lightStates.size() ? lightStates[c.arg(1)] : 0);
        return kDDOk;
    }
    // GetTexture(stage, out): as IDirect3DTexture2, the surface's own.
    if (m == "GetTexture") {
        if (!c.valid(c.arg(2), 4))
            return kDDErrInvalidParams;
        const std::shared_ptr<Surface> t = c.arg(1) < 8 ? textures[c.arg(1)] : nullptr;
        if (t)
            ++t->refs;
        c.write32(c.arg(2), t ? s->com.pointer(t, s->interfaces.texture2) : 0);
        return kDDOk;
    }
    // DrawIndexedPrimitiveVB(type, buffer, indices, index count, flags):
    // indices into the whole buffer.
    if (m == "DrawIndexedPrimitiveVB") {
        VertexBuffer *vb = s->com.as<VertexBuffer>(c.arg(2));
        if (!vb)
            return kDDErrInvalidParams;
        renderStates[137] = lit(vb->fvf, c.arg(5)) ? 1 : 0; // LIGHTING
        draw(c.arg(1), vb->fvf, vb->memory, uint32_t(VertexLayout(vb->fvf).size), vb->count, c.arg(3), c.arg(4));
        return kDDOk;
    }
    // The other draws are Direct3D 7's, lit as Direct3D 6 lights them.
    if (m == "DrawPrimitive" || m == "DrawPrimitiveStrided")
        renderStates[137] = lit(c.arg(2), c.arg(5)) ? 1 : 0;
    else if (m == "DrawIndexedPrimitive" || m == "DrawIndexedPrimitiveStrided")
        renderStates[137] = lit(c.arg(2), c.arg(7)) ? 1 : 0;
    else if (m == "DrawPrimitiveVB")
        if (const VertexBuffer *vb = s->com.as<VertexBuffer>(c.arg(2)))
            renderStates[137] = lit(vb->fvf, c.arg(5)) ? 1 : 0;
    return std::nullopt;
}

} // namespace reluva::x86::dx
