// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86::rm {

const ComInterface *Device::query(const std::string &iid) {
    if (iid == s->interfaces.device2.iid)
        return &s->interfaces.device2;
    if (iid == s->interfaces.device.iid || iid == kIidObject)
        return &s->interfaces.device;
    return nullptr;
}

std::optional<uint32_t> Device::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "GetWidth")
        return uint32_t(width());
    if (m == "GetHeight")
        return uint32_t(height());
    if (m == "SetQuality" || m == "SetTextureQuality" || m == "SetShades" || m == "SetBufferCount" ||
        m == "SetRenderMode") {
        (m == "SetQuality"          ? quality
         : m == "SetTextureQuality" ? textureQuality
         : m == "SetShades"         ? shades
         : m == "SetBufferCount"    ? bufferCount
                                    : renderMode) = c.arg(1);
        return kRmOk;
    }
    if (m == "GetQuality" || m == "GetTextureQuality" || m == "GetShades" || m == "GetBufferCount" ||
        m == "GetRenderMode")
        return m == "GetQuality"          ? quality
               : m == "GetTextureQuality" ? textureQuality
               : m == "GetShades"         ? shades
               : m == "GetBufferCount"    ? bufferCount
                                          : renderMode;
    if (m == "SetDither") {
        dither = c.arg(1) != 0;
        return kRmOk;
    }
    if (m == "GetDither")
        return uint32_t(dither);
    if (m == "GetColorModel")
        return 2u;                                               // D3DCOLOR_RGB
    if (m == "GetDirect3DDevice" || m == "GetDirect3DDevice2") { // (out), AddRef'd
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        if (d3d) {
            const ComInterface &want = s->dx.interfaces.device2;
            c.write32(c.arg(1), s->dx.com.pointer(d3d, want));
            d3d->refs++;
        } else {
            c.write32(c.arg(1), 0);
        }
        return kRmOk;
    }
    if (m == "AddUpdateCallback") {
        updateCallbacks.emplace_back(c.arg(1), c.arg(2));
        return kRmOk;
    }
    if (m == "DeleteUpdateCallback") {
        const std::pair<uint32_t, uint32_t> cb{c.arg(1), c.arg(2)};
        updateCallbacks.erase(std::remove(updateCallbacks.begin(), updateCallbacks.end(), cb), updateCallbacks.end());
        return kRmOk;
    }
    if (m == "Update") // the program flips its own surfaces
        return kRmOk;
    return std::nullopt;
}

std::optional<uint32_t> PickedArray::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "GetSize")
        return uint32_t(hits.size());
    if (m == "GetPick") { // (index, visual out, frame array out, D3DRMPICKDESC*)
        if (c.arg(1) >= hits.size())
            return kRmErrBadValue;
        const PickHit &h = hits[c.arg(1)];
        if (c.valid(c.arg(2), 4)) {
            const ComInterface *visual = h.visual->query(kIidVisual);
            c.write32(c.arg(2), visual ? s->com.pointer(h.visual, *visual) : 0);
            if (visual)
                h.visual->refs++;
        }
        if (c.valid(c.arg(3), 4)) {
            auto frames = std::make_shared<RmArray>();
            frames->s = s;
            frames->element = &s->interfaces.frame;
            frames->items.assign(h.path.begin(), h.path.end());
            c.write32(c.arg(3), s->com.pointer(frames, s->interfaces.frameArray));
        }
        if (c.valid(c.arg(4), 20)) {
            c.write32(c.arg(4), h.face);
            c.write32(c.arg(4) + 4, uint32_t(h.group));
            for (uint32_t i = 0; i < 3; ++i)
                c.write32(c.arg(4) + 8 + 4 * i, bits(h.position[i]));
        }
        return kRmOk;
    }
    return std::nullopt;
}

const ComInterface *Viewport::query(const std::string &iid) {
    return iid == s->interfaces.viewport.iid || iid == kIidObject ? &s->interfaces.viewport : nullptr;
}

Matrix Viewport::projectionMatrix() const {
    const auto [l, r, b, t] = plane();
    const float n = front;
    const float f = back > front ? back : front * 2;
    if (projection == 1 || projection == 3) // D3DRMPROJECT_ORTHOGRAPHIC, RIGHTHANDORTHOGRAPHIC
        return {2 / (r - l),       0,           0, 0, 0, 2 / (t - b), 0, 0, 0, 0, 1 / (f - n), 0, (l + r) / (l - r),
                (t + b) / (b - t), n / (n - f), 1};
    return {2 * n / (r - l),   0,           0, 0, 0, 2 * n / (t - b), 0, 0, (l + r) / (l - r),
            (t + b) / (b - t), f / (f - n), 1, 0, 0, n * f / (n - f), 0};
}

// The view's edges on the front plane: SetPlane's, or the field's, from
// the middle to the longer side's edge, the shorter side's scaled to
// match (uniformly): LEGO Island's island and build rooms come out as
// in recordings of it only so, 4/3 nearer than with the shorter side.
std::array<float, 4> Viewport::plane() const {
    if (planeSet)
        return {left, right, bottom, top};
    float w = field;
    float h = field;
    if (uniformScaling && width > 0 && height > 0) {
        if (width > height)
            h = field * float(height) / float(width);
        else
            w = field * float(width) / float(height);
    }
    return {-w, w, -h, h};
}

std::optional<uint32_t> Viewport::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "Clear") { // its rectangle, to the camera's scene's background, and its depth
        if (!device || !device->d3d)
            return kRmOk;
        dx::Device &d = *device->d3d;
        const dx::Viewport was = d.viewport;
        d.viewport = {x, y, width, height, 0, 1};
        const uint32_t color = camera ? camera->scene()->background : 0;
        d.clear(0, 0, 0x1 | 0x2, color, 1.0f, 0);
        d.viewport = was;
        return kRmOk;
    }
    if (m == "Render") { // (frame): it and what's in it, seen through the camera
        auto frame = s->com.shared<Frame>(c.arg(1));
        if (!frame)
            return kRmErrBadValue;
        render(*frame);
        return kRmOk;
    }
    if (m == "Pick") { // (x, y, out): what's under a point
        if (!c.valid(c.arg(3), 4))
            return kRmErrBadValue;
        auto picked = std::make_shared<PickedArray>();
        picked->s = s;
        picked->hits = pick(int32_t(c.arg(1)), int32_t(c.arg(2)));
        c.write32(c.arg(3), s->com.pointer(picked, s->interfaces.pickedArray));
        return kRmOk;
    }
    if (m == "Transform") { // (D3DRMVECTOR4D* screen out, D3DVECTOR* world)
        if (!camera || !c.valid(c.arg(1), 16) || !c.valid(c.arg(2), 12))
            return kRmErrBadValue;
        // Homogeneous, the point on the screen (its pixel, and its depth
        // 0 to 1) times w, the clip space's w (inferred: the
        // documentation says only "a four-element homogeneous vector").
        const Vector p = readVector(c, c.arg(2));
        const Matrix all = multiply(inverse(camera->world()), projectionMatrix());
        const float cx = p[0] * all[0] + p[1] * all[4] + p[2] * all[8] + all[12];
        const float cy = p[0] * all[1] + p[1] * all[5] + p[2] * all[9] + all[13];
        const float cz = p[0] * all[2] + p[1] * all[6] + p[2] * all[10] + all[14];
        const float cw = p[0] * all[3] + p[1] * all[7] + p[2] * all[11] + all[15];
        const float out[4] = {(float(x) + float(width) / 2) * cw + cx * float(width) / 2,
                              (float(y) + float(height) / 2) * cw - cy * float(height) / 2, cz, cw};
        for (uint32_t i = 0; i < 4; ++i)
            c.write32(c.arg(1) + 4 * i, bits(out[i]));
        return kRmOk;
    }
    if (m == "InverseTransform") { // (D3DVECTOR* world out, D3DRMVECTOR4D* screen): Transform undone
        if (!camera || width <= 0 || height <= 0 || !c.valid(c.arg(1), 12) || !c.valid(c.arg(2), 16))
            return kRmErrBadValue;
        float h[4];
        for (uint32_t i = 0; i < 4; ++i)
            h[i] = asFloat(c.read32(c.arg(2) + 4 * i));
        const float cw = h[3];
        const float clip[4] = {(h[0] - (float(x) + float(width) / 2) * cw) / (float(width) / 2),
                               ((float(y) + float(height) / 2) * cw - h[1]) / (float(height) / 2), h[2], cw};
        const Matrix back = inverseGeneral(multiply(inverse(camera->world()), projectionMatrix()));
        float r[4];
        for (int j = 0; j < 4; ++j)
            r[j] = clip[0] * back[size_t(j)] + clip[1] * back[size_t(4 + j)] + clip[2] * back[size_t(8 + j)] +
                   clip[3] * back[size_t(12 + j)];
        writeVector(c, c.arg(1), r[3] != 0 ? Vector{r[0] / r[3], r[1] / r[3], r[2] / r[3]} : Vector{r[0], r[1], r[2]});
        return kRmOk;
    }
    if (m == "ForceUpdate")
        return kRmOk;
    if (m == "SetFront" || m == "SetBack" || m == "SetField") {
        (m == "SetFront" ? front : m == "SetBack" ? back : field) = asFloat(c.arg(1));
        return kRmOk;
    }
    if (m == "GetFront" || m == "GetBack" || m == "GetField")
        return returnFloat(c, m == "GetFront" ? front : m == "GetBack" ? back : field);
    if (m == "SetProjection") {
        projection = c.arg(1);
        return kRmOk;
    }
    if (m == "GetProjection")
        return projection;
    if (m == "SetUniformScaling") {
        uniformScaling = c.arg(1) != 0;
        return kRmOk;
    }
    if (m == "GetUniformScaling")
        return uint32_t(uniformScaling);
    if (m == "SetCamera") {
        camera = s->com.shared<Frame>(c.arg(1));
        return camera ? kRmOk : kRmErrBadValue;
    }
    if (m == "GetCamera" || m == "GetDevice") { // (out), AddRef'd
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        std::shared_ptr<ComObject> o;
        const ComInterface *f = nullptr;
        if (m == "GetCamera" && camera)
            o = camera, f = &s->interfaces.frame;
        if (m == "GetDevice" && device)
            o = device, f = &s->interfaces.device;
        c.write32(c.arg(1), o ? s->com.pointer(o, *f) : 0);
        if (o)
            o->refs++;
        return kRmOk;
    }
    if (m == "Configure") { // (x, y, width, height)
        x = int32_t(c.arg(1));
        y = int32_t(c.arg(2));
        width = int32_t(c.arg(3));
        height = int32_t(c.arg(4));
        return kRmOk;
    }
    if (m == "GetX" || m == "GetY" || m == "GetWidth" || m == "GetHeight")
        return uint32_t(m == "GetX" ? x : m == "GetY" ? y : m == "GetWidth" ? width : height);
    if (m == "SetPlane") { // (left, right, bottom, top)
        planeSet = true;
        left = asFloat(c.arg(1));
        right = asFloat(c.arg(2));
        bottom = asFloat(c.arg(3));
        top = asFloat(c.arg(4));
        return kRmOk;
    }
    if (m == "GetPlane") { // (left*, right*, bottom*, top*)
        const std::array<float, 4> p = plane();
        for (int i = 0; i < 4; ++i)
            if (c.valid(c.arg(1 + i), 4))
                c.write32(c.arg(1 + i), bits(p[size_t(i)]));
        return kRmOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::rm
