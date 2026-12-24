// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/legacy.h"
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

uint32_t Device::init(uint32_t direct3d, uint32_t direct3dDevice) {
    d3d = s->dx.com.shared<dx::Device>(direct3dDevice);
    d3dPointer = direct3dDevice;
    direct3dPointer = direct3d;
    return d3d ? kRmOk : kRmErrBadValue;
}

uint32_t Device::initFromSurface(Cpu &c, uint32_t guid, const std::shared_ptr<dx::Surface> &surface) {
    if (!surface)
        return kRmErrBadValue;
    if (guid) {
        const std::string kind = ComHost::guid(c, guid);
        const char *const kinds[] = {dx::kIidHalDevice, dx::kIidRgbDevice, dx::kIidMmxDevice, dx::kIidRefDevice,
                                     dx::kIidRampDevice};
        if (std::none_of(std::begin(kinds), std::end(kinds), [&](const char *k) { return kind == k; }))
            return kRmErrBadDevice;
    }
    d3d = std::make_shared<dx::Device>(&s->dx, surface);
    d3d->setLegacyState(1, 0); // as Direct3D 2 makes one: no texture handle
    return kRmOk;
}

uint32_t Device::initFromClipper(Cpu &c, uint32_t clipper, uint32_t guid, int w, int h) {
    const auto *clip = s->dx.com.as<dx::Clipper>(clipper);
    if (!clip || w <= 0 || h <= 0)
        return kRmErrBadValue;
    const int depth = s->dx.bits ? s->dx.bits : s->process.screenBits;
    const auto picture =
        s->dx.makeSurface(w, h, dx::rgbFormat(depth), {dx::kCapsOffscreenPlain | dx::kCaps3DDevice, 0, 0, 0});
    const auto z = s->dx.makeSurface(w, h, dx::zFormat(16), {dx::kCapsZBuffer, 0, 0, 0});
    if (!picture || !z)
        return kEOutOfMemory;
    picture->attached.push_back(z);
    const uint32_t r = initFromSurface(c, guid, picture);
    if (r == kRmOk)
        window = clip->window;
    return r;
}

void Device::update(Cpu &c) {
    if (window && d3d) {
        d3d->finishDraws();
        const dx::Surface &picture = *d3d->target;
        std::vector<uint32_t> pixels(size_t(width()) * size_t(height()));
        for (int y = 0; y < height(); ++y)
            for (int x = 0; x < width(); ++x)
                pixels[size_t(y) * size_t(width()) + size_t(x)] = picture.argb(x, y);
        s->dx.presentWindow(window, pixels.data(), width(), height());
    }
    if (updateCallbacks.empty())
        return;
    const uint32_t changed = s->process.memory().alloc(16); // a D3DRECT: the whole of it
    if (!changed)
        return;
    c.write32(changed, 0);
    c.write32(changed + 4, 0);
    c.write32(changed + 8, uint32_t(width()));
    c.write32(changed + 12, uint32_t(height()));
    const std::vector<std::pair<uint32_t, uint32_t>> callbacks = updateCallbacks; // one may take itself off
    for (const auto &[function, argument] : callbacks)
        s->callWith(function, shared_from_this(), s->interfaces.device, {argument, 1, changed});
    s->process.memory().free(changed);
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
        return 2u; // D3DCOLOR_RGB
    if (m == "GetDirect3DDevice")
        return s->giveDirectX(c.arg(1), d3d, s->dx.interfaces.device1);
    if (m == "GetDirect3DDevice2")
        return s->giveDirectX(c.arg(1), d3d, s->dx.interfaces.device2);
    if (m == "AddUpdateCallback") {
        updateCallbacks.emplace_back(c.arg(1), c.arg(2));
        return kRmOk;
    }
    if (m == "DeleteUpdateCallback") {
        const std::pair<uint32_t, uint32_t> cb{c.arg(1), c.arg(2)};
        updateCallbacks.erase(std::remove(updateCallbacks.begin(), updateCallbacks.end(), cb), updateCallbacks.end());
        return kRmOk;
    }
    if (m == "Update") {
        update(c);
        return kRmOk;
    }
    if (m == "GetTrianglesDrawn")
        return trianglesDrawn;
    if (m == "GetWireframeOptions") // lines are drawn as any triangle is: those facing away and hidden ones not
        return 0x1u | 0x2u;         // D3DRMWIREFRAME_CULL, HIDDENLINE
    if (m == "GetViewports") {
        std::vector<std::shared_ptr<ComObject>> mine;
        for (const auto &v : s->every<Viewport>())
            if (v->device.get() == this)
                mine.push_back(v);
        return s->giveArray(c.arg(1), s->interfaces.viewportArray, &s->interfaces.viewport, std::move(mine));
    }
    if (m == "Init") // "Not implemented on the Windows platform"
        return kENotImpl;
    if (m == "InitFromD3D" || m == "InitFromD3D2")
        return init(c.arg(1), c.arg(2));
    if (m == "InitFromSurface") // (GUID, DirectDraw, surface)
        return initFromSurface(c, c.arg(1), s->dx.com.shared<dx::Surface>(c.arg(3)));
    if (m == "InitFromClipper") // (clipper, GUID, width, height)
        return initFromClipper(c, c.arg(1), c.arg(2), int32_t(c.arg(3)), int32_t(c.arg(4)));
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
        const ComInterface *visual = h.visual->query(kIidVisual);
        if (c.arg(2) && visual)
            s->give(c.arg(2), h.visual, *visual);
        if (c.arg(3))
            s->giveArray(c.arg(3), s->interfaces.frameArray, &s->interfaces.frame, {h.path.begin(), h.path.end()});
        const uint32_t desc = c.arg(4);
        const bool second = &iface == &s->interfaces.picked2Array; // D3DRMPICKDESC2: more after the position
        if (!c.valid(desc, second ? 44 : 20))
            return desc ? kRmErrBadValue : kRmOk;
        c.write32(desc, h.face);
        c.write32(desc + 4, uint32_t(h.group));
        writeVector(c, desc + 8, h.position);
        if (second) {
            c.write32(desc + 20, bits(h.u));
            c.write32(desc + 24, bits(h.v));
            writeVector(c, desc + 28, h.normal);
            c.write32(desc + 40, h.color);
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

uint32_t Viewport::init(uint32_t devicePointer, uint32_t cameraPointer, const std::array<uint32_t, 4> &rectangle) {
    device = s->com.shared<Device>(devicePointer);
    camera = s->com.shared<Frame>(cameraPointer);
    if (!device || !camera)
        return kRmErrBadValue;
    x = int32_t(rectangle[0]);
    y = int32_t(rectangle[1]);
    width = int32_t(rectangle[2]);
    height = int32_t(rectangle[3]);
    return kRmOk;
}

Matrix Viewport::view() const {
    const Matrix toCamera = inverse(camera->world());
    const auto [ahead, above] = camera->axes();
    const bool rightHanded = projection == 2 || projection == 3; // D3DRMPROJECT_RIGHTHANDPERSPECTIVE, ORTHOGRAPHIC
    if (!rightHanded && ahead == Vector{0, 0, 1} && above == Vector{0, 1, 0})
        return toCamera;
    // Its front and up from the camera's axes; its right is on the other
    // side of them in a right-handed space.
    const Matrix axes = basis(ahead, above);
    const float side = rightHanded ? -1.0f : 1.0f;
    return multiply(toCamera, {axes[0] * side, axes[4], axes[8], 0, axes[1] * side, axes[5], axes[9], 0, axes[2] * side,
                               axes[6], axes[10], 0, 0, 0, 0, 1});
}

void Viewport::clear() {
    if (!device || !device->d3d)
        return;
    dx::Device &d = *device->d3d;
    const std::shared_ptr<Frame> scene = camera ? camera->scene() : nullptr;
    const dx::Viewport was = d.viewport;
    d.viewport = {x, y, width, height, 0, 1};
    d.clear(0, 0, 0x1 | 0x2, scene ? scene->background : 0, 1.0f, 0);
    d.viewport = was;
    if (!scene)
        return;
    // Over that, the scene's picture and its depths, each stretched to fit.
    const dx::Rect to{x, y, x + width, y + height};
    if (scene->backgroundImage && scene->backgroundImage->surface) {
        d.finishDraws();
        const dx::Surface &image = *scene->backgroundImage->drawn();
        d.target->copy(image, image.bounds(), to, false, 0, 0);
        d.target->touched();
    }
    if (scene->backgroundDepth && d.depth) {
        d.finishDraws();
        d.depth->copy(*scene->backgroundDepth, scene->backgroundDepth->bounds(), to, false, 0, 0);
        d.depth->touched();
    }
}

std::optional<uint32_t> Viewport::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "Clear") { // its rectangle, to the camera's scene's background, and its depth
        clear();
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
        auto picked = std::make_shared<PickedArray>();
        picked->s = s;
        picked->hits = pick(int32_t(c.arg(1)), int32_t(c.arg(2)));
        return s->giveNew(c.arg(3), picked, s->interfaces.pickedArray);
    }
    if (m == "Transform") { // (D3DRMVECTOR4D* screen out, D3DVECTOR* world)
        if (!camera || !c.valid(c.arg(1), 16) || !c.valid(c.arg(2), 12))
            return kRmErrBadValue;
        // Homogeneous, the point on the screen (its pixel, and its depth
        // 0 to 1) times w, the clip space's w (inferred: the
        // documentation says only "a four-element homogeneous vector").
        const Vector p = readVector(c, c.arg(2));
        const Matrix all = multiply(view(), projectionMatrix());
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
        const Matrix back = inverseGeneral(multiply(view(), projectionMatrix()));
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
    if (m == "GetCamera")
        return s->give(c.arg(1), camera, s->interfaces.frame);
    if (m == "GetDevice")
        return s->give(c.arg(1), device, s->interfaces.device);
    if (m == "Init") // (device, camera, x, y, width, height)
        return init(c.arg(1), c.arg(2), {c.arg(3), c.arg(4), c.arg(5), c.arg(6)});
    if (m == "GetDirect3DViewport") { // (out): Direct3D's own, set to its rectangle
        if (!device || !device->d3d)
            return kRmErrBadValue;
        if (!_direct3d) {
            _direct3d = std::make_shared<dx::LegacyViewport>();
            _direct3d->s = &s->dx;
            _direct3d->device = device->d3d;
            device->d3d->viewports.push_back(_direct3d);
        }
        _direct3d->area = {x, y, width, height, 0, 1};
        _direct3d->set = true;
        return s->giveDirectX(c.arg(1), _direct3d, s->dx.interfaces.viewport);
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
