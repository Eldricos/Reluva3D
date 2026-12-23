// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

namespace reluva::x86::rm {

const ComInterface *Texture::query(const std::string &iid) {
    if (iid == s->interfaces.texture2.iid)
        return &s->interfaces.texture2;
    if (iid == s->interfaces.texture.iid || iid == kIidVisual || iid == kIidObject)
        return &s->interfaces.texture;
    return nullptr;
}

std::optional<uint32_t> Texture::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "InitFromSurface") {
        surface = s->dx.com.shared<dx::Surface>(c.arg(1));
        return surface ? kRmOk : kRmErrBadValue;
    }
    if (m == "Changed") { // (pixels changed, palette changed)
        changes++;
        if (surface)
            surface->touched();
        return kRmOk;
    }
    if (m == "SetColors" || m == "SetShades" || m == "SetDecalScale" || m == "SetDecalTransparency" ||
        m == "SetDecalTransparentColor") {
        (m == "SetColors"              ? colors
         : m == "SetShades"            ? shades
         : m == "SetDecalScale"        ? decalScale
         : m == "SetDecalTransparency" ? decalTransparency
                                       : decalTransparentColor) = c.arg(1);
        return kRmOk;
    }
    if (m == "GetColors" || m == "GetShades" || m == "GetDecalScale" || m == "GetDecalTransparency" ||
        m == "GetDecalTransparentColor")
        return m == "GetColors"              ? colors
               : m == "GetShades"            ? shades
               : m == "GetDecalScale"        ? decalScale
               : m == "GetDecalTransparency" ? decalTransparency
                                             : decalTransparentColor;
    if (m == "SetDecalSize" || m == "SetDecalOrigin") { // (width or x, height or y), D3DVALUEs or longs
        if (m == "SetDecalSize") {
            decalWidth = asFloat(c.arg(1));
            decalHeight = asFloat(c.arg(2));
        } else {
            decalOriginX = int32_t(c.arg(1));
            decalOriginY = int32_t(c.arg(2));
        }
        return kRmOk;
    }
    if (m == "GetDecalSize" || m == "GetDecalOrigin") { // (D3DVALUE* or LONG* each)
        const bool size = m == "GetDecalSize";
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), size ? bits(decalWidth) : uint32_t(decalOriginX));
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), size ? bits(decalHeight) : uint32_t(decalOriginY));
        return kRmOk;
    }
    if (m == "GetImage") // a texture made from a surface has no D3DRMIMAGE
        return 0u;
    return std::nullopt;
}

} // namespace reluva::x86::rm
