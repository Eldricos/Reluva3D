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

std::array<Vector, 2> Frame::axes() const {
    const Frame *from = this;
    for (std::shared_ptr<Frame> p; from->inheritAxes; from = p.get()) {
        p = from->parent.lock();
        if (!p)
            return {Vector{0, 0, 1}, Vector{0, 1, 0}};
    }
    return {from->front, from->up};
}

void Frame::orient(const Vector &direction, const Vector &upward) {
    const auto [ahead, above] = axes();
    const Matrix from = basis(ahead, above);
    const Matrix to = basis(direction, upward);
    for (size_t r = 0; r < 3; ++r)
        for (size_t k = 0; k < 3; ++k)
            transform[r * 4 + k] = from[r] * to[k] + from[4 + r] * to[4 + k] + from[8 + r] * to[8 + k];
}

void Frame::lookAt(const Frame &target, uint32_t referencePointer, uint32_t constraint) {
    const Matrix toReference = inverse(reference(referencePointer));
    const Matrix here = world();
    const Matrix there = target.world();
    const Vector from = transformPoint({here[12], here[13], here[14]}, toReference);
    const Vector to = transformPoint({there[12], there[13], there[14]}, toReference);
    const Vector z = normalized({to[0] - from[0], to[1] - from[1], to[2] - from[2]});
    if (z == Vector{})
        return;
    // "Use only x and y rotations" (D3DRMCONSTRAIN_Z) leaves its x level
    // with the reference's y; "only x and z" (Y) leaves its x, and "only y
    // and z" (X) its y, square to the reference's z.
    Vector y{0, 1, 0};
    if (constraint == 1 || constraint == 2) {
        const Vector side = cross({0, 0, 1}, z);
        const bool turnsX = constraint == 1;
        const bool straight = side == Vector{};
        const float sign = side[turnsX ? 0 : 1] < 0 ? -1.0f : 1.0f; // the least turned of the two
        if (turnsX) {
            const Vector x = straight ? Vector{1, 0, 0} : Vector{side[0] * sign, side[1] * sign, side[2] * sign};
            y = cross(z, normalized(x));
        } else if (!straight) {
            y = {side[0] * sign, side[1] * sign, side[2] * sign};
        }
    }
    const Matrix toParent = multiply(reference(referencePointer), inverse(parentWorld()));
    orient(transformDirection(z, toParent), transformDirection(y, toParent));
}

void Frame::move(Cpu &c, float delta) {
    const std::shared_ptr<Frame> self = std::static_pointer_cast<Frame>(shared_from_this());
    auto tell = [&](bool after) {
        const std::vector<MoveCallback> callbacks = moveCallbacks; // one may take itself off
        for (const MoveCallback &m : callbacks)
            if (m.after == after)
                s->callWith(m.function, self, s->interfaces.frame, {m.argument, bits(delta)});
    };
    if (spin != 0) {
        const Vector at{transform[12], transform[13], transform[14]};
        transform = multiply(transform, rotation(spinAxis, spin * delta));
        transform[12] = at[0], transform[13] = at[1], transform[14] = at[2];
    }
    for (size_t k = 0; k < 3; ++k)
        transform[12 + k] += velocity[k] * delta;
    tell(false);
    const std::vector<std::shared_ptr<Frame>> now = children;
    for (const auto &child : now)
        child->move(c, delta);
    tell(true);
}

std::optional<Box> Frame::hierarchyBox() {
    std::optional<Box> whole;
    const std::vector<Placed> placed = place(*this, identity());
    for (const Placed &p : placed)
        for (const auto &v : p.frame->visuals) {
            auto *o = dynamic_cast<RmObject *>(v.get());
            const Mesh *mesh = o ? o->mesh(false) : nullptr;
            if (!mesh)
                continue;
            for (const Mesh::Group &g : mesh->groups)
                for (const Mesh::Vertex &vertex : g.vertices) {
                    const Vector at = transformPoint(vertex.position, p.world);
                    if (!whole)
                        whole = Box{at, at};
                    whole->add(at);
                }
        }
    return whole;
}

std::optional<uint32_t> Frame::motionMethod(std::string_view m, Cpu &c) {
    if (m == "AddMoveCallback" || m == "AddMoveCallback2") { // (function, argument, and D3DRMCALLBACK_)
        moveCallbacks.push_back({c.arg(1), c.arg(2), m == "AddMoveCallback2" && (c.arg(3) & 1) != 0});
        return kRmOk;
    }
    if (m == "DeleteMoveCallback") {
        const auto same = [&](const MoveCallback &b) { return b.function == c.arg(1) && b.argument == c.arg(2); };
        moveCallbacks.erase(std::remove_if(moveCallbacks.begin(), moveCallbacks.end(), same), moveCallbacks.end());
        return kRmOk;
    }
    if (m == "Move") {
        move(c, asFloat(c.arg(1)));
        return kRmOk;
    }
    if (m == "SetVelocity" || m == "SetRotation") { // (reference, x, y, z, with its rotation's, or the angle)
        const Vector v = transformDirection({asFloat(c.arg(2)), asFloat(c.arg(3)), asFloat(c.arg(4))},
                                            multiply(reference(c.arg(1)), inverse(parentWorld())));
        if (m == "SetRotation") {
            spinAxis = v;
            spin = asFloat(c.arg(5));
        } else {
            // Turning about its own origin moves the origin nowhere, so
            // its rotation, asked for, adds nothing.
            velocity = v;
        }
        return kRmOk;
    }
    if (m == "GetVelocity" || m == "GetRotation") { // (reference, vector out, with its rotation's, or the angle out)
        const Matrix toReference = multiply(parentWorld(), inverse(reference(c.arg(1))));
        writeVector(c, c.arg(2), transformDirection(m == "GetVelocity" ? velocity : spinAxis, toReference));
        if (m == "GetRotation" && c.valid(c.arg(3), 4))
            c.write32(c.arg(3), bits(spin));
        return kRmOk;
    }
    if (m == "LookAt") { // (target, reference, D3DRMFRAMECONSTRAINT)
        const auto target = s->com.shared<Frame>(c.arg(1));
        if (!target)
            return kRmErrBadObject;
        lookAt(*target, c.arg(2), c.arg(3));
        return kRmOk;
    }
    if (m == "SetQuaternion") { // (reference, D3DRMQUATERNION)
        if (!c.valid(c.arg(2), 16))
            return kRmErrBadValue;
        const Matrix turned =
            multiply(multiply(matrixOf(readQuaternion(c, c.arg(2))), reference(c.arg(1))), inverse(parentWorld()));
        for (size_t r = 0; r < 3; ++r)
            for (size_t k = 0; k < 3; ++k)
                transform[r * 4 + k] = turned[r * 4 + k];
        return kRmOk;
    }
    return std::nullopt;
}

std::optional<uint32_t> Frame::boxMethod(std::string_view m, Cpu &c) {
    if (m == "SetBox") {
        if (!c.valid(c.arg(1), 24))
            return kRmErrBadValue;
        const Box b{readVector(c, c.arg(1)), readVector(c, c.arg(1) + 12)};
        for (size_t k = 0; k < 3; ++k)
            if (b.low[k] > b.high[k])
                return kRmErrBadValue;
        box = b;
        return kRmOk;
    }
    if (m == "GetBox" || m == "GetHierarchyBox") {
        const std::optional<Box> b = m == "GetBox" ? box : hierarchyBox();
        if (!b && m == "GetBox")
            return kRmErrBoxNotSet;
        writeVector(c, c.arg(1), b ? b->low : Vector{});
        writeVector(c, c.arg(1) + 12, b ? b->high : Vector{});
        return kRmOk;
    }
    if (m == "SetBoxEnable") {
        if (c.arg(1) && !box)
            return kRmErrBoxNotSet;
        boxEnabled = c.arg(1) != 0;
        return kRmOk;
    }
    if (m == "GetBoxEnable")
        return uint32_t(boxEnabled);
    if (m == "SetAxes") { // (front xyz, up xyz)
        front = {asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3))};
        up = {asFloat(c.arg(4)), asFloat(c.arg(5)), asFloat(c.arg(6))};
        // Its own from here, or setting them would do nothing by default.
        inheritAxes = false;
        return kRmOk;
    }
    if (m == "GetAxes") {
        const auto [ahead, above] = axes();
        writeVector(c, c.arg(1), ahead);
        writeVector(c, c.arg(2), above);
        return kRmOk;
    }
    if (m == "SetInheritAxes") {
        inheritAxes = c.arg(1) != 0;
        return kRmOk;
    }
    if (m == "GetInheritAxes")
        return uint32_t(inheritAxes);
    if (m == "RayPick") { // (reference, D3DRMRAY: direction, position; flags, array out)
        if (!c.valid(c.arg(2), 24))
            return kRmErrBadValue;
        const Frame *ref = s->com.as<Frame>(c.arg(1));
        auto picked = std::make_shared<PickedArray>();
        picked->s = s;
        picked->hits = rayPick(*this, ref ? ref->world() : identity(), readVector(c, c.arg(2) + 12),
                               readVector(c, c.arg(2)), c.arg(3));
        return s->giveNew(c.arg(4), picked, s->interfaces.picked2Array);
    }
    return std::nullopt;
}

std::optional<uint32_t> Frame::method(std::string_view m, const ComInterface &iface, Cpu &c) {
    if (auto r = motionMethod(m, c))
        return r;
    if (auto r = boxMethod(m, c))
        return r;
    auto vectorAt = [&](int first) {
        return Vector{asFloat(c.arg(first)), asFloat(c.arg(first + 1)), asFloat(c.arg(first + 2))};
    };
    if (m == "GetChildren" || m == "GetLights" || m == "GetVisuals") { // (array out)
        const Interfaces &f = s->interfaces;
        if (m == "GetChildren")
            return s->giveArray(c.arg(1), f.frameArray, &f.frame, {children.begin(), children.end()});
        return m == "GetLights" ? s->giveArray(c.arg(1), f.lightArray, &f.light, lights)
                                : s->giveArray(c.arg(1), f.visualArray, nullptr, visuals);
    }
    if (m == "Load") // (source, what of it, options, textures' function, argument)
        return loadFrame({c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), nullptr},
                         std::static_pointer_cast<Frame>(shared_from_this()), *s);
    if (m == "Save") // (name, format, what)
        return saveFrame(*this, c.arg(1) ? c.string(c.arg(1)) : "", c.arg(2), c.arg(3));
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
    if (m == "GetParent" || m == "GetScene")
        return s->give(c.arg(1), m == "GetParent" ? parent.lock() : scene(), iface);
    if (m == "AddTransform") { // (combine, D3DRMMATRIX4D)
        combine(c.arg(1), readMatrix(c, c.arg(2)));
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
        writeMatrix(c, c.arg(1), transform);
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
    if (m == "SetOrientation") { // (reference, direction xyz, up xyz): its front and up
        const Matrix toParent = multiply(reference(c.arg(1)), inverse(parentWorld()));
        orient(transformDirection(vectorAt(2), toParent), transformDirection(vectorAt(5), toParent));
        return kRmOk;
    }
    if (m == "GetOrientation") { // (reference, direction out, up out)
        const Matrix toRef = multiply(world(), inverse(reference(c.arg(1))));
        const auto [ahead, upward] = axes();
        writeVector(c, c.arg(2), normalized(transformDirection(ahead, toRef)));
        writeVector(c, c.arg(3), normalized(transformDirection(upward, toRef)));
        return kRmOk;
    }
    if (m == "Transform" || m == "InverseTransform") { // (out, in): the frame's coordinates and the world's
        const Matrix w = m == "Transform" ? world() : inverse(world());
        writeVector(c, c.arg(1), transformPoint(readVector(c, c.arg(2)), w));
        return kRmOk;
    }
    if (m == "SetColor" || m == "SetColorRGB") {
        color = m == "SetColor" ? c.arg(1) : colorRgb(asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
        return kRmOk;
    }
    if (m == "GetColor")
        return color;
    if (m == "SetTexture") { // (texture, or none)
        texture = s->com.shared<Texture>(c.arg(1));
        return kRmOk;
    }
    if (m == "GetTexture")
        return s->give(c.arg(1), texture, s->interfaces.texture);
    if (m == "SetMaterial") { // (material, or none)
        material = s->com.shared<Material>(c.arg(1));
        return kRmOk;
    }
    if (m == "GetMaterial")
        return s->give(c.arg(1), material, s->interfaces.material);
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
        background =
            m == "SetSceneBackground" ? c.arg(1) : colorRgb(asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
        return kRmOk;
    }
    if (m == "GetSceneBackground")
        return background;
    if (m == "SetSceneBackgroundDepth") {
        backgroundDepth = s->dx.com.shared<dx::Surface>(c.arg(1));
        return kRmOk;
    }
    if (m == "GetSceneBackgroundDepth")
        return s->giveDirectX(c.arg(1), backgroundDepth, s->dx.interfaces.surface);
    if (m == "SetSceneBackgroundImage") { // (texture, or none)
        backgroundImage = s->com.shared<Texture>(c.arg(1));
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
    if (m == "GetSceneFogParams") {
        const float values[3] = {fogStart, fogEnd, fogDensity};
        for (int i = 0; i < 3; ++i)
            if (c.valid(c.arg(1 + i), 4))
                c.write32(c.arg(1 + i), bits(values[i]));
        return kRmOk;
    }
    if (m == "GetSceneFogEnable" || m == "GetSceneFogColor" || m == "GetSceneFogMode")
        return m == "GetSceneFogEnable" ? uint32_t(fogEnable) : m == "GetSceneFogColor" ? fogColor : fogMode;
    return std::nullopt;
}

} // namespace reluva::x86::rm
