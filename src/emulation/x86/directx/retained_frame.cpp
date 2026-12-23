// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86::rm {

const ComInterface *Frame::query(const std::string &iid) {
    if (iid == s->interfaces.frame2.iid)
        return &s->interfaces.frame2;
    if (iid == s->interfaces.frame.iid || iid == kIidVisual || iid == kIidObject)
        return &s->interfaces.frame;
    return nullptr;
}

Matrix Frame::world() const {
    Matrix m = transform;
    for (auto p = parent.lock(); p; p = p->parent.lock())
        m = multiply(m, p->transform);
    return m;
}

std::shared_ptr<Frame> Frame::scene() {
    std::shared_ptr<Frame> f = std::static_pointer_cast<Frame>(shared_from_this());
    while (auto p = f->parent.lock())
        f = p;
    return f;
}

Matrix Frame::reference(uint32_t pointer) const {
    if (Frame *ref = s->com.as<Frame>(pointer))
        return ref->world();
    const auto p = parent.lock();
    return p ? p->world() : identity();
}

Matrix Frame::parentWorld() const {
    const auto p = parent.lock();
    return p ? p->world() : identity();
}

void Frame::combine(uint32_t how, const Matrix &m) {
    if (how == 0)
        transform = m;
    else if (how == 1)
        transform = multiply(m, transform);
    else
        transform = multiply(transform, m);
}

void Frame::detach() {
    if (auto p = parent.lock()) {
        auto &list = p->children;
        list.erase(std::remove_if(list.begin(), list.end(), [this](const auto &f) { return f.get() == this; }),
                   list.end());
    }
    parent.reset();
}

std::optional<uint32_t> Frame::method(std::string_view m, const ComInterface &iface, Cpu &c) {
    auto vectorAt = [&](int first) {
        return Vector{asFloat(c.arg(first)), asFloat(c.arg(first + 1)), asFloat(c.arg(first + 2))};
    };
    if (m == "GetChildren" || m == "GetLights" || m == "GetVisuals") { // (array out)
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        auto array = std::make_shared<RmArray>();
        array->s = s;
        const ComInterface *kind = &s->interfaces.visualArray;
        if (m == "GetChildren") {
            array->element = &s->interfaces.frame;
            array->items.assign(children.begin(), children.end());
            kind = &s->interfaces.frameArray;
        } else if (m == "GetLights") {
            array->element = &s->interfaces.light;
            array->items = lights;
            kind = &s->interfaces.lightArray;
        } else {
            array->items = visuals;
        }
        c.write32(c.arg(1), s->com.pointer(array, *kind));
        return kRmOk;
    }
    if (m == "AddChild") {
        auto child = s->com.shared<Frame>(c.arg(1));
        if (!child)
            return kRmErrBadValue;
        // It keeps where it is in the world.
        const Matrix was = child->world();
        child->detach();
        child->parent = std::static_pointer_cast<Frame>(shared_from_this());
        child->transform = multiply(was, inverse(world()));
        children.push_back(child);
        return kRmOk;
    }
    if (m == "DeleteChild") {
        auto child = s->com.shared<Frame>(c.arg(1));
        if (!child || child->parent.lock().get() != this)
            return kRmErrBadValue;
        child->transform = child->world();
        child->detach();
        return kRmOk;
    }
    if (m == "AddVisual" || m == "AddLight") {
        ComObject *o = s->com.object(c.arg(1));
        if (!o)
            return kRmErrBadValue;
        (m == "AddVisual" ? visuals : lights).push_back(o->shared_from_this());
        return kRmOk;
    }
    if (m == "DeleteVisual" || m == "DeleteLight") {
        ComObject *o = s->com.object(c.arg(1));
        auto &list = m == "DeleteVisual" ? visuals : lights;
        list.erase(std::remove_if(list.begin(), list.end(), [o](const auto &v) { return v.get() == o; }), list.end());
        return kRmOk;
    }
    if (m == "GetParent" || m == "GetScene") { // (out): AddRef'd, as COM hands out
        std::shared_ptr<Frame> f = m == "GetParent" ? parent.lock() : scene();
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        uint32_t p = 0;
        if (f) {
            p = s->com.pointer(f, iface);
            f->refs++;
        }
        c.write32(c.arg(1), p);
        return kRmOk;
    }
    if (m == "AddTransform") { // (combine, D3DRMMATRIX4D)
        Matrix t;
        for (uint32_t i = 0; i < 16; ++i)
            t[i] = asFloat(c.read32(c.arg(2) + 4 * i));
        combine(c.arg(1), t);
        return kRmOk;
    }
    if (m == "AddTranslation" || m == "AddScale") { // (combine, x, y, z)
        const Vector v = vectorAt(2);
        Matrix t = identity();
        if (m == "AddTranslation") {
            t[12] = v[0], t[13] = v[1], t[14] = v[2];
        } else {
            t[0] = v[0], t[5] = v[1], t[10] = v[2];
        }
        combine(c.arg(1), t);
        return kRmOk;
    }
    if (m == "AddRotation") { // (combine, x, y, z, theta)
        combine(c.arg(1), rotation(vectorAt(2), asFloat(c.arg(5))));
        return kRmOk;
    }
    if (m == "GetTransform") { // (D3DRMMATRIX4D out): its own
        if (!c.valid(c.arg(1), 64))
            return kRmErrBadValue;
        for (uint32_t i = 0; i < 16; ++i)
            c.write32(c.arg(1) + 4 * i, bits(transform[i]));
        return kRmOk;
    }
    if (m == "SetPosition") { // (reference, x, y, z)
        const Vector at = transformPoint(transformPoint(vectorAt(2), reference(c.arg(1))), inverse(parentWorld()));
        transform[12] = at[0], transform[13] = at[1], transform[14] = at[2];
        return kRmOk;
    }
    if (m == "GetPosition") { // (reference, out)
        const Vector here = {world()[12], world()[13], world()[14]};
        writeVector(c, c.arg(2), transformPoint(here, inverse(reference(c.arg(1)))));
        return kRmOk;
    }
    if (m == "SetOrientation") { // (reference, direction xyz, up xyz): its z and y axes
        const Matrix toParent = multiply(reference(c.arg(1)), inverse(parentWorld()));
        const Vector z = normalized(transformDirection(vectorAt(2), toParent));
        Vector y = transformDirection(vectorAt(5), toParent);
        const Vector x = normalized(cross(y, z));
        y = cross(z, x);
        const Vector axes[3] = {x, y, z};
        for (int r = 0; r < 3; ++r)
            for (int k = 0; k < 3; ++k)
                transform[size_t(r * 4 + k)] = axes[r][size_t(k)];
        return kRmOk;
    }
    if (m == "GetOrientation") { // (reference, direction out, up out)
        const Matrix toRef = multiply(world(), inverse(reference(c.arg(1))));
        writeVector(c, c.arg(2), normalized(transformDirection({0, 0, 1}, toRef)));
        writeVector(c, c.arg(3), normalized(transformDirection({0, 1, 0}, toRef)));
        return kRmOk;
    }
    if (m == "Transform" || m == "InverseTransform") { // (out, in): the frame's coordinates and the world's
        const Matrix w = m == "Transform" ? world() : inverse(world());
        writeVector(c, c.arg(1), transformPoint(readVector(c, c.arg(2)), w));
        return kRmOk;
    }
    if (m == "SetColor" || m == "SetColorRGB") {
        color = m == "SetColor"
                    ? c.arg(1)
                    : 0xff000000u | uint32_t(std::clamp(asFloat(c.arg(1)), 0.0f, 1.0f) * 255.0f + 0.5f) << 16 |
                          uint32_t(std::clamp(asFloat(c.arg(2)), 0.0f, 1.0f) * 255.0f + 0.5f) << 8 |
                          uint32_t(std::clamp(asFloat(c.arg(3)), 0.0f, 1.0f) * 255.0f + 0.5f);
        return kRmOk;
    }
    if (m == "GetColor")
        return color;
    if (m == "SetTexture") { // (texture, or none)
        texture = s->com.shared<Texture>(c.arg(1));
        return kRmOk;
    }
    if (m == "GetTexture") { // (out), AddRef'd
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        c.write32(c.arg(1), texture ? s->com.pointer(texture, s->interfaces.texture) : 0);
        if (texture)
            texture->refs++;
        return kRmOk;
    }
    if (m == "SetTextureTopology") { // (wrap u, wrap v)
        wrapU = c.arg(1) != 0;
        wrapV = c.arg(2) != 0;
        return kRmOk;
    }
    if (m == "GetTextureTopology") {
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), uint32_t(wrapU));
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), uint32_t(wrapV));
        return kRmOk;
    }
    if (m == "SetMaterialMode" || m == "SetSortMode" || m == "SetZbufferMode") {
        (m == "SetMaterialMode" ? materialMode : m == "SetSortMode" ? sortMode : zbufferMode) = c.arg(1);
        return kRmOk;
    }
    if (m == "GetMaterialMode" || m == "GetSortMode" || m == "GetZbufferMode")
        return m == "GetMaterialMode" ? materialMode : m == "GetSortMode" ? sortMode : zbufferMode;
    if (m == "SetSceneBackground" || m == "SetSceneBackgroundRGB") {
        background = m == "SetSceneBackground"
                         ? c.arg(1)
                         : 0xff000000u | uint32_t(std::clamp(asFloat(c.arg(1)), 0.0f, 1.0f) * 255.0f + 0.5f) << 16 |
                               uint32_t(std::clamp(asFloat(c.arg(2)), 0.0f, 1.0f) * 255.0f + 0.5f) << 8 |
                               uint32_t(std::clamp(asFloat(c.arg(3)), 0.0f, 1.0f) * 255.0f + 0.5f);
        return kRmOk;
    }
    if (m == "GetSceneBackground")
        return background;
    if (m == "SetSceneBackgroundDepth") {
        backgroundDepth = asFloat(c.arg(1));
        return kRmOk;
    }
    if (m == "SetSceneFogEnable" || m == "SetSceneFogColor" || m == "SetSceneFogMode") {
        if (m == "SetSceneFogEnable")
            fogEnable = c.arg(1) != 0;
        else
            (m == "SetSceneFogColor" ? fogColor : fogMode) = c.arg(1);
        return kRmOk;
    }
    if (m == "SetSceneFogParams") { // (start, end, density)
        fogStart = asFloat(c.arg(1));
        fogEnd = asFloat(c.arg(2));
        fogDensity = asFloat(c.arg(3));
        return kRmOk;
    }
    if (m == "GetSceneFogEnable" || m == "GetSceneFogColor" || m == "GetSceneFogMode")
        return m == "GetSceneFogEnable" ? uint32_t(fogEnable) : m == "GetSceneFogColor" ? fogColor : fogMode;
    return std::nullopt;
}

} // namespace reluva::x86::rm
