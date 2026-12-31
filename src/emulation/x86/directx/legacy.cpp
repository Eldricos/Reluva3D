// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/legacy.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace reluva::x86::dx {

namespace {

float asFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t asBits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
Color readColor(Cpu &c, uint32_t p) {
    return {asFloat(c.read32(p)), asFloat(c.read32(p + 4)), asFloat(c.read32(p + 8)), asFloat(c.read32(p + 12))};
}
uint32_t argbOf(const Color &v) {
    auto ch = [](float f) { return uint32_t(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return ch(v.a) << 24 | ch(v.r) << 16 | ch(v.g) << 8 | ch(v.b);
}

// D3DLIGHT's size; D3DLIGHT2 has its flags after it.
constexpr uint32_t kLightSize = 76;
constexpr uint32_t kLightActive = 0x1;
constexpr uint32_t kLightNoSpecular = 0x2;

} // namespace

void writeLegacyDesc(Cpu &c, uint32_t p, uint32_t size, bool filled, DescKind kind, const DirectX &owner) {
    const DirectX::Formats formats = owner.formats;
    const bool hardware = kind == DescKind::kHardware;
    const uint32_t model = kind == DescKind::kRamp ? 1 : 2;
    const GraphicsCard *card = hardware ? owner.card : nullptr; // the software devices are Microsoft's
    const bool only16 = card && card->only16;
    std::memset(c.memory().data() + p, 0, size);
    c.write32(p, size);
    if (!filled)
        return;
    c.write32(p + 4, 0x7ff); // every field below is valid
    c.write32(p + 8, model); // D3DCOLOR_MONO or RGB
    // FLOATTLVERTEX, execute buffers, TL vertices and textures in system and
    // video memory, DrawPrimitive with TL vertices, rendering after a flip
    c.write32(p + 12, 0x1 | 0x10 | 0x20 | 0x40 | 0x80 | 0x100 | 0x200 | 0x400 | 0x800 | (hardware ? 0x80000 : 0));
    c.write32(p + 16, 8); // D3DTRANSFORMCAPS: size, CLIP
    c.write32(p + 20, 1);
    c.write32(p + 24, 1);                                    // clipping
    c.write32(p + 28, 16);                                   // D3DLIGHTINGCAPS: size
    c.write32(p + 32, 0x1 | 0x2 | 0x4);                      // point, spot, directional
    c.write32(p + 36, 3 - model);                            // D3DLIGHTINGMODEL_MONO 2 or RGB 1
    c.write32(p + 40, 8);                                    // lights
    writePrimCaps(c, p + 44);                                // lines
    writePrimCaps(c, p + 100, owner.antialiasing > 0, card); // triangles
    // Render target depths: 16, 32, and 8 in software, where it's offered.
    c.write32(p + 156, only16 ? 0x400 : 0x400 | 0x100 | (!hardware && owner.rampDevice ? 0x800 : 0));
    c.write32(p + 160, only16 ? 0x400 : 0x400 | 0x200 | 0x100); // Z buffer depths: 16, 24, 32
    c.write32(p + 168, 0xffff);                                 // vertices in an execute buffer
    if (size < kDeviceDescSize5)
        return;
    c.write32(p + 172, 1);
    c.write32(p + 176, 1);
    const uint32_t largest = card ? card->largestTexture : 2048;
    c.write32(p + 180, largest);
    c.write32(p + 184, largest);
    if (size < kDeviceDescSize6)
        return;
    c.write32(p + 204, 8192);                              // texture repeat
    c.write32(p + 208, card ? card->largestAspect : 2048); // aspect ratio
    c.write32(p + 212, 1);                                 // anisotropy
    c.write32(p + 236, only16 ? 0 : stencilCaps(formats));
    c.write32(p + 240, 8); // FVF: 8 texture coordinate sets
    c.write32(p + 244, textureOpCaps(formats));
    c.write16(p + 248, card ? card->textures : 8); // blend stages
    c.write16(p + 250, card ? card->textures : 8); // simultaneous textures
}

void writeLegacyCaps(Cpu &c, uint32_t size, DescKind kind, const DirectX &owner) {
    for (int i = 1; i <= 2; ++i) {
        const uint32_t p = c.arg(i);
        if (!c.valid(p, 4))
            continue;
        const uint32_t given = c.read32(p);
        const bool known = given == kDeviceDescSize3 || given == kDeviceDescSize5 || given == kDeviceDescSize6;
        const uint32_t bytes = known ? given : size;
        if (c.valid(p, bytes)) // the hardware's, then software's
            writeLegacyDesc(c, p, bytes, i == 2 || kind == DescKind::kHardware,
                            i == 1                    ? DescKind::kHardware
                            : kind == DescKind::kRamp ? kind
                                                      : DescKind::kSoftware,
                            owner);
    }
}

void writeNoStats(Cpu &c, uint32_t p) {
    if (!c.valid(p, 4))
        return;
    const uint32_t size = std::min(c.read32(p), 64u);
    if (size > 4 && c.valid(p, size))
        std::memset(c.memory().data() + p + 4, 0, size - 4);
}

// Materials.

std::shared_ptr<LegacyMaterial> materialOf(const DirectX::State &s, uint32_t handle) {
    auto it = s.materialHandles.find(handle);
    return it == s.materialHandles.end() ? nullptr : std::dynamic_pointer_cast<LegacyMaterial>(it->second.lock());
}

const ComInterface *LegacyMaterial::query(const std::string &iid) {
    for (const ComInterface *f : {&s->interfaces.material, &s->interfaces.material2, &s->interfaces.material3})
        if (iid == f->iid)
            return f;
    return nullptr;
}

std::optional<uint32_t> LegacyMaterial::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    // D3DMATERIAL: size, diffuse, ambient, specular, emissive (D3DCOLORVALUEs), power.
    if (m == "SetMaterial" || m == "GetMaterial") {
        const uint32_t p = c.arg(1);
        if (!c.valid(p, 72))
            return kDDErrInvalidParams;
        const bool whole = c.read32(p) >= 80 && c.valid(p, 80); // with its texture and ramp
        if (m == "SetMaterial") {
            material.diffuse = readColor(c, p + 4);
            material.ambient = readColor(c, p + 20);
            material.specular = readColor(c, p + 36);
            material.emissive = readColor(c, p + 52);
            material.power = asFloat(c.read32(p + 68));
            texture = whole ? c.read32(p + 72) : 0;
            shades = whole ? c.read32(p + 76) : 0;
        } else {
            const Color *colors[4] = {&material.diffuse, &material.ambient, &material.specular, &material.emissive};
            for (uint32_t i = 0; i < 4; ++i) {
                c.write32(p + 4 + 16 * i, asBits(colors[i]->r));
                c.write32(p + 8 + 16 * i, asBits(colors[i]->g));
                c.write32(p + 12 + 16 * i, asBits(colors[i]->b));
                c.write32(p + 16 + 16 * i, asBits(colors[i]->a));
            }
            c.write32(p + 68, asBits(material.power));
            if (whole) {
                c.write32(p + 72, texture);
                c.write32(p + 76, shades);
            }
        }
        return kDDOk;
    }
    if (m == "GetHandle") { // (device, handle out)
        if (!handle) {
            handle = s->nextHandle++;
            s->materialHandles[handle] = shared_from_this();
        }
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), handle);
        return kDDOk;
    }
    if (m == "Initialize" || m == "Reserve" || m == "Unreserve")
        return kDDOk;
    return std::nullopt;
}

// Lights.

const ComInterface *LegacyLight::query(const std::string &iid) {
    return iid == s->interfaces.light.iid ? &s->interfaces.light : nullptr;
}

std::optional<uint32_t> LegacyLight::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "SetLight" || m == "GetLight") { // D3DLIGHT, its size first
        const uint32_t p = c.arg(1);
        const uint32_t size = c.valid(p, 4) ? std::min(c.read32(p), 128u) : 0;
        if (size < kLightSize || !c.valid(p, size))
            return kDDErrInvalidParams;
        if (m == "SetLight") {
            light.assign(c.memory().data() + p, c.memory().data() + p + size);
            ++s->viewportChanges;
        } else if (!light.empty()) {
            std::memcpy(c.memory().data() + p + 4, light.data() + 4, std::min<size_t>(size, light.size()) - 4);
        }
        return kDDOk;
    }
    if (m == "Initialize")
        return kDDOk;
    return std::nullopt;
}

// D3DLIGHT: size, type, colour, position, direction, range, falloff, three
// attenuations, theta, phi; D3DLIGHT2's flags.
Light LegacyLight::converted() const {
    Light l;
    if (light.size() < kLightSize)
        return l;
    auto word = [&](size_t at) {
        uint32_t v;
        std::memcpy(&v, light.data() + at, 4);
        return v;
    };
    auto real = [&](size_t at) { return asFloat(word(at)); };
    const uint32_t flags = light.size() >= kLightSize + 4 ? word(kLightSize) : kLightActive;
    l.enabled = (flags & kLightActive) != 0;
    l.type = word(4);
    l.diffuse = {real(8), real(12), real(16), real(20)};
    if (!(flags & kLightNoSpecular))
        l.specular = l.diffuse;
    for (size_t i = 0; i < 3; ++i) {
        l.position[i] = real(24 + 4 * i);
        l.direction[i] = real(36 + 4 * i);
    }
    l.range = real(48);
    l.falloff = real(52);
    l.att0 = real(56), l.att1 = real(60), l.att2 = real(64);
    l.theta = real(68), l.phi = real(72);
    l.attenuationByRange = true;
    return l;
}

// Viewports.

const ComInterface *LegacyViewport::query(const std::string &iid) {
    for (const ComInterface *f : {&s->interfaces.viewport3, &s->interfaces.viewport2, &s->interfaces.viewport})
        if (iid == f->iid)
            return f;
    return nullptr;
}

void LegacyViewport::use(Device &d) const {
    if (set)
        d.viewport = area;
    // The volume's part shown brought to the whole of Direct3D 7's: -1 to 1
    // across and up, 0 to 1 deep.
    const float depth = maxZ - minZ;
    d.clipVolume = {2 / clipWidth,
                    0,
                    0,
                    0,
                    0,
                    2 / clipHeight,
                    0,
                    0,
                    0,
                    0,
                    1 / depth,
                    0,
                    -2 * clipX / clipWidth - 1,
                    1 - 2 * clipY / clipHeight,
                    -minZ / depth,
                    1};
    d.lights.clear();
    for (uint32_t i = 0; i < lights.size(); ++i)
        d.lights[i] = lights[i]->converted();
}

uint32_t LegacyViewport::clear(bool second, Cpu &c) const {
    auto d = device.lock();
    if (!d)
        return kD3DErrViewportHasNoDevice;
    // Clear(count, D3DRECTs, flags): D3DCLEAR_TARGET 1 to the background
    // material's diffuse colour, D3DCLEAR_ZBUFFER 2 to the far plane.
    // Clear2 adds the colour, the depth and the stencil value.
    uint32_t flags = c.arg(3) & 3;
    uint32_t color = 0;
    float z = 1;
    uint32_t stencil = 0;
    if (second) {
        flags = c.arg(3) & 7;
        color = c.arg(4);
        z = asFloat(c.arg(5));
        stencil = c.arg(6);
    } else if (auto material = materialOf(*s, background)) {
        color = argbOf(material->material.diffuse);
    }
    const Viewport before = d->viewport;
    if (set)
        d->viewport = area;
    d->clear(c.arg(1), c.arg(2), flags, color, z, stencil);
    d->viewport = before;
    return kDDOk;
}

// TransformVertices(count, D3DTRANSFORMDATA*, flags, off screen out).
// D3DTRANSFORMDATA: size, the vertices in and their size, those out and
// theirs, D3DHVERTEXes out, which planes to clip by, then what came of it:
// the planes every vertex is outside, those any is, and their extent on the
// screen (a D3DRECT).
uint32_t LegacyViewport::transformVertices(Cpu &c) const {
    const uint32_t count = c.arg(1);
    const uint32_t data = c.arg(2);
    const bool clipped = (c.arg(3) & 1) != 0; // D3DTRANSFORM_CLIPPED; else 2, UNCLIPPED
    const uint32_t offscreen = c.arg(4);
    auto d = device.lock();
    if (!d)
        return kD3DErrViewportHasNoDevice;
    if (!c.valid(data, 52))
        return kDDErrInvalidParams;
    const uint32_t in = c.read32(data + 4);
    const uint32_t inSize = c.read32(data + 8);
    const uint32_t to = c.read32(data + 12);
    const uint32_t toSize = c.read32(data + 16);
    const uint32_t homogeneous = c.read32(data + 20);
    if (!count || !c.valid(in, inSize * (count - 1) + 12) || !c.valid(to, toSize * (count - 1) + 16) ||
        (clipped && !c.valid(homogeneous, 16 * count)))
        return kDDErrInvalidParams;
    use(*d);
    uint32_t all = ~0u;
    uint32_t any = 0;
    float extent[4] = {1e30f, 1e30f, -1e30f, -1e30f};
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t p = in + inSize * i;
        const ClipVertex v = d->transformed(asFloat(c.read32(p)), asFloat(c.read32(p + 4)), asFloat(c.read32(p + 8)));
        // D3DCLIP_: left 1, right 2, top 4, bottom 8, front 16, back 32.
        const uint32_t outside = (v.x < -v.w ? 1 : 0) | (v.x > v.w ? 2 : 0) | (v.y > v.w ? 4 : 0) |
                                 (v.y < -v.w ? 8 : 0) | (v.z < 0 ? 16 : 0) | (v.z > v.w ? 32 : 0);
        all &= outside;
        any |= outside;
        if (clipped) { // D3DHVERTEX: its flags, and x, y and z before the division
            const uint32_t h = homogeneous + 16 * i;
            c.write32(h, outside);
            c.write32(h + 4, asBits(v.x));
            c.write32(h + 8, asBits(v.y));
            c.write32(h + 12, asBits(v.z));
        }
        if (v.w == 0 || (clipped && outside))
            continue;
        const ClipVertex on = d->project(v);
        const float values[4] = {on.x, on.y, on.z, on.w};
        for (uint32_t k = 0; k < 4; ++k)
            c.write32(to + toSize * i + 4 * k, asBits(values[k]));
        extent[0] = std::min(extent[0], on.x), extent[1] = std::min(extent[1], on.y);
        extent[2] = std::max(extent[2], on.x), extent[3] = std::max(extent[3], on.y);
    }
    if (clipped) {
        c.write32(data + 28, all);
        c.write32(data + 32, any);
    }
    if (extent[0] <= extent[2])
        for (uint32_t k = 0; k < 4; ++k)
            c.write32(data + 36 + 4 * k, uint32_t(int32_t(extent[k])));
    if (c.valid(offscreen, 4))
        c.write32(offscreen, clipped ? all : 0);
    return kDDOk;
}

std::optional<uint32_t> LegacyViewport::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    // D3DVIEWPORT: size, x, y, width, height, scale x and y, max x and y,
    // min and max z. D3DVIEWPORT2: size, x, y, width, height, the clip
    // volume's x, y, width and height, min and max z. The older one's
    // volume is centred, as much as its scales leave in the area.
    if (m == "SetViewport" || m == "SetViewport2") {
        const uint32_t p = c.arg(1);
        if (!c.valid(p, 44))
            return kDDErrInvalidParams;
        area.x = int(c.read32(p + 4));
        area.y = int(c.read32(p + 8));
        area.width = int(c.read32(p + 12));
        area.height = int(c.read32(p + 16));
        float f[4];
        for (uint32_t i = 0; i < 4; ++i)
            f[i] = asFloat(c.read32(p + 20 + 4 * i));
        if (m == "SetViewport") {
            clipWidth = f[0] > 0 ? float(area.width) / f[0] : 2;
            clipHeight = f[1] > 0 ? float(area.height) / f[1] : 2;
            clipX = -clipWidth / 2;
            clipY = clipHeight / 2;
        } else {
            clipX = f[0], clipY = f[1], clipWidth = f[2], clipHeight = f[3];
        }
        if (clipWidth <= 0 || clipHeight <= 0)
            clipX = -1, clipY = 1, clipWidth = 2, clipHeight = 2;
        minZ = asFloat(c.read32(p + 36));
        maxZ = asFloat(c.read32(p + 40));
        if (maxZ <= minZ)
            minZ = 0, maxZ = 1;
        set = true;
        ++s->viewportChanges;
        return kDDOk;
    }
    if (m == "GetViewport" || m == "GetViewport2") {
        const uint32_t p = c.arg(1);
        if (!c.valid(p, 44))
            return kDDErrInvalidParams;
        c.write32(p + 4, uint32_t(area.x));
        c.write32(p + 8, uint32_t(area.y));
        c.write32(p + 12, uint32_t(area.width));
        c.write32(p + 16, uint32_t(area.height));
        const float first[4] = {float(area.width) / clipWidth, float(area.height) / clipHeight, clipWidth / 2,
                                clipHeight / 2};
        const float second[4] = {clipX, clipY, clipWidth, clipHeight};
        for (uint32_t i = 0; i < 4; ++i)
            c.write32(p + 20 + 4 * i, asBits(m == "GetViewport" ? first[i] : second[i]));
        c.write32(p + 36, asBits(minZ));
        c.write32(p + 40, asBits(maxZ));
        return kDDOk;
    }
    if (m == "SetBackground") {
        background = c.arg(1);
        return kDDOk;
    }
    if (m == "GetBackground") {
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), background);
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), background ? 1 : 0);
        return kDDOk;
    }
    if (m == "SetBackgroundDepth" || m == "SetBackgroundDepth2") {
        backgroundDepth = s->com.shared<Surface>(c.arg(1));
        return kDDOk;
    }
    if (m == "GetBackgroundDepth" || m == "GetBackgroundDepth2") { // (surface out, whether there's one out)
        const ComInterface &f = m == "GetBackgroundDepth" ? s->interfaces.surface : s->interfaces.surface4;
        if (backgroundDepth)
            ++backgroundDepth->refs;
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), backgroundDepth ? s->com.pointer(backgroundDepth, f) : 0);
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), backgroundDepth ? 1 : 0);
        return kDDOk;
    }
    if (m == "Clear" || m == "Clear2")
        return clear(m == "Clear2", c);
    if (m == "TransformVertices")
        return transformVertices(c);
    if (m == "AddLight") {
        auto light = s->com.shared<LegacyLight>(c.arg(1));
        if (!light)
            return kDDErrInvalidParams;
        if (std::find(lights.begin(), lights.end(), light) == lights.end()) {
            ++light->refs;
            lights.push_back(light);
        }
        ++s->viewportChanges;
        return kDDOk;
    }
    if (m == "DeleteLight") {
        auto light = s->com.shared<LegacyLight>(c.arg(1));
        if (!light || !std::erase(lights, light))
            return kDDErrInvalidParams;
        if (light->refs > 1) // the program's own stays
            --light->refs;
        ++s->viewportChanges;
        return kDDOk;
    }
    if (m == "NextLight") { // (light, out, flags)
        auto next = nextOf(lights, s->com.as<LegacyLight>(c.arg(1)), c.arg(3));
        if (!c.valid(c.arg(2), 4))
            return kDDErrInvalidParams;
        if (next)
            ++next->refs;
        c.write32(c.arg(2), next ? s->com.pointer(next, s->interfaces.light) : 0);
        return kDDOk;
    }
    if (m == "LightElements")
        return kDDErrUnsupported;
    if (m == "Initialize")
        return kDDOk;
    return std::nullopt;
}

std::optional<uint32_t> invokeViewports(const std::shared_ptr<Device> &device, const ComInterface &viewport,
                                        std::string_view m, Cpu &c) {
    DirectX::State *s = device->s;
    auto &viewports = device->viewports;
    if (m == "AddViewport") {
        auto v = s->com.shared<LegacyViewport>(c.arg(1));
        if (!v)
            return kDDErrInvalidParams;
        if (std::find(viewports.begin(), viewports.end(), v) == viewports.end()) {
            ++v->refs;
            viewports.push_back(v);
        }
        v->device = device;
        return kDDOk;
    }
    if (m == "DeleteViewport") {
        auto v = s->com.shared<LegacyViewport>(c.arg(1));
        if (!v || !std::erase(viewports, v))
            return kDDErrInvalidParams;
        if (device->currentViewport == v)
            device->currentViewport = nullptr;
        v->device.reset();
        if (v->refs > 1) // the program's own stays
            --v->refs;
        return kDDOk;
    }
    if (m == "NextViewport") { // (viewport, out, flags)
        if (!c.valid(c.arg(2), 4))
            return kDDErrInvalidParams;
        auto next = nextOf(viewports, s->com.as<LegacyViewport>(c.arg(1)), c.arg(3));
        if (next)
            ++next->refs;
        c.write32(c.arg(2), next ? s->com.pointer(next, viewport) : 0);
        return kDDOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::dx
