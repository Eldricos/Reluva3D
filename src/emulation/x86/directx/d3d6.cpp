// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirect3DDevice2's and IDirect3DDevice3's own methods, those of DirectX 5
// and 6, on the Direct3D 7 Device: viewports, immediate mode, light states
// and the render states texture stages replaced. And the drawing methods
// DirectX 6 brought that Direct3D 7 kept: strided vertices, vertex buffers'
// ProcessVertices, and whether spheres are in view.

#include "emulation/x86/directx/legacy.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace reluva::x86::dx {

namespace {

// Render states whose meaning Direct3D 7 replaced by texture stages.
enum : uint32_t {
    kRsTextureHandle = 1,
    kRsTextureAddress = 3,
    kRsTextureMag = 17,
    kRsTextureMin = 18,
    kRsBorderColor = 43,
    kRsTextureAddressU = 44,
    kRsTextureAddressV = 45,
};
// Texture stage states (D3DTSS_).
enum : uint32_t {
    kTssColorOp = 1,
    kTssColorArg1 = 2,
    kTssColorArg2 = 3,
    kTssAlphaOp = 4,
    kTssAlphaArg1 = 5,
    kTssAlphaArg2 = 6,
    kTssAddressU = 13,
    kTssAddressV = 14,
    kTssBorderColor = 15,
    kTssMagFilter = 16,
    kTssMinFilter = 17,
    kTssMipFilter = 18,
};

// Light states (D3DLIGHTSTATE_), and the render states Direct3D 7 made them.
constexpr uint32_t kLightStateMaterial = 1;
constexpr uint32_t kLightRenderStates[] = {0, 0, 139, 0, 140, 36, 37, 38, 141};
constexpr uint32_t kRsLighting = 137;
constexpr uint32_t kDoNotLight = 0x10; // D3DDP_DONOTLIGHT

// The planes' share in a flat word: a plane's sphere inside, across it or
// outside, as D3DVIS_ numbers them.
enum class Side : uint32_t { kInside = 0, kAcross = 1, kOutside = 2 };

float asFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// A D3DVERTEXTYPE (VERTEX 1, LVERTEX 2, TLVERTEX 3) as a D3DFVF code.
uint32_t fvfOf(uint32_t vertexType) {
    return vertexType == 1 ? 0x112 : vertexType == 2 ? 0x1e2 : vertexType == 3 ? 0x1c4 : 0;
}

} // namespace

void swapTextureHandles(DirectX::State &s, uint32_t first, uint32_t second) {
    auto a = s.com.shared<Surface>(first);
    auto b = s.com.shared<Surface>(second);
    if (!a || !b)
        return;
    std::swap(a->textureHandle, b->textureHandle);
    if (a->textureHandle)
        s.textureHandles[a->textureHandle] = a;
    if (b->textureHandle)
        s.textureHandles[b->textureHandle] = b;
}

void Device::setLegacyBlend(uint32_t value) {
    auto &stage = stageStates[0];
    // As the DirectX 6 documentation maps the legacy blends to stages:
    // DECAL and COPY the texture; MODULATE its colour times the
    // vertex's, the alpha the texture's if it has one; DECALALPHA the
    // texture over the vertex's colour by its alpha; MODULATEALPHA
    // both modulated; ADD the colours added.
    const bool textureAlpha = textures[0] && (textures[0]->d.format.flags & kPfAlphaPixels);
    stage[kTssColorArg1] = 2; // the texture
    stage[kTssColorArg2] = 0; // the vertex's colour
    stage[kTssAlphaArg1] = 2;
    stage[kTssAlphaArg2] = 0;
    switch (value) {
    case 1: // DECAL
    case 7: // COPY
        stage[kTssColorOp] = 2;
        stage[kTssAlphaOp] = 2;
        break;
    case 3:                      // DECALALPHA
        stage[kTssColorOp] = 13; // BLENDTEXTUREALPHA
        stage[kTssAlphaOp] = 3;
        break;
    case 4: // MODULATEALPHA
        stage[kTssColorOp] = 4;
        stage[kTssAlphaOp] = 4;
        break;
    case 8: // ADD
        stage[kTssColorOp] = 7;
        stage[kTssAlphaOp] = 3;
        break;
    default: // MODULATE
        stage[kTssColorOp] = 4;
        stage[kTssAlphaOp] = textureAlpha ? 2 : 3;
        break;
    }
}

void Device::setLegacyState(uint32_t state, uint32_t value) {
    auto &stage = stageStates[0];
    switch (state) {
    case kRsTextureHandle: { // the texture drawn with, by its handle; 0 for none
        auto it = s->textureHandles.find(value);
        textures[0] = it == s->textureHandles.end() ? nullptr : it->second.lock();
        break;
    }
    case kRsTextureAddress:
        stage[kTssAddressU] = stage[kTssAddressV] = value;
        break;
    case kRsTextureAddressU:
        stage[kTssAddressU] = value;
        break;
    case kRsTextureAddressV:
        stage[kTssAddressV] = value;
        break;
    case kRsBorderColor:
        stage[kTssBorderColor] = value;
        break;
    case kRsTextureMag: // D3DFILTER_NEAREST 1, LINEAR 2...
        stage[kTssMagFilter] = value == 1 || value == 3 || value == 5 ? 1 : 2;
        break;
    case kRsTextureMin: // NEAREST, LINEAR, MIPNEAREST, MIPLINEAR, LINEARMIPNEAREST, LINEARMIPLINEAR
        stage[kTssMinFilter] = value == 1 || value == 3 || value == 4 ? 1 : 2;
        stage[kTssMipFilter] = value <= 2 ? 1 : value == 3 || value == 5 ? 2 : 3;
        break;
    case kRsTextureMapBlend:
        renderStates[state] = value;
        if (textures[0])
            setLegacyBlend(value);
        break;
    default:
        if (state < renderStates.size())
            renderStates[state] = value;
        break;
    }
    // With no texture, the vertex's colour alone; with one again, blended as
    // TEXTUREMAPBLEND says (MODULATE if it never has).
    if (state == kRsTextureHandle) {
        if (textures[0]) {
            setLegacyBlend(renderStates[kRsTextureMapBlend] ? renderStates[kRsTextureMapBlend] : 2);
        } else {
            stage[kTssColorOp] = stage[kTssAlphaOp] = 3; // SELECTARG2: the diffuse colour
            stage[kTssColorArg2] = stage[kTssAlphaArg2] = 0;
        }
    }
}

void Device::enumLegacyFormats(uint32_t callback, uint32_t context) const {
    Cpu &c = s->cpu;
    const uint32_t desc = s->process.memory().alloc(108);
    if (!desc)
        return;
    // "If you use the monochromatic (or ramp) color model, however, you can
    // use only 8-bit textures"; an 8-bit target's come before the others.
    std::vector<PixelFormat> formats;
    if (!ramp)
        formats = textureFormats(DirectX::Formats::kPlain);
    if (hardware)
        std::erase_if(formats, [&](const PixelFormat &f) { return !cardTakes(s->owner, f); });
    if (ramp || targetPalette())
        formats.insert(formats.begin(), rgbFormat(8));
    for (const PixelFormat &f : formats) {
        std::memset(c.memory().data() + desc, 0, 108);
        c.write32(desc, 108);
        c.write32(desc + 4, 0x1000); // DDSD_PIXELFORMAT
        f.write(c, desc + 72);
        uint32_t keepGoing = 0;
        if (Error e = c.call(callback, {desc, context}, keepGoing))
            break;
        if (!keepGoing)
            break;
    }
    s->process.memory().free(desc);
}

// Before a legacy device draws: as its viewport and its lights are now, and
// lit if the vertices have normals, there's a material, and the program
// doesn't say otherwise.
void Device::prepareLegacyDraw(uint32_t fvf, uint32_t flags) {
    if (currentViewport && (_viewportUsed != currentViewport.get() || _viewportChanges != s->viewportChanges)) {
        currentViewport->use(*this);
        _viewportUsed = currentViewport.get();
        _viewportChanges = s->viewportChanges;
    }
    const auto lit = materialOf(*s, _lightStates[kLightStateMaterial]);
    if (lit)
        material = lit->material;
    rampMaterial = lit != nullptr;
    rampShades = lit ? lit->shades : 0;
    renderStates[kRsLighting] = VertexLayout(fvf).normal && lit && !(flags & kDoNotLight) ? 1 : 0;
}

bool Device::readStrided(Cpu &c, uint32_t fvf, uint32_t data, uint32_t count, std::vector<uint8_t> &out) {
    // D3DDRAWPRIMITIVESTRIDEDDATA: an address and a stride each for the
    // position, normal, diffuse, specular and eight texture coordinates.
    const VertexLayout layout(fvf);
    if (!layout.position || !c.valid(data, 96))
        return false;
    struct Part {
        uint32_t entry;
        int at;
        int size;
    };
    std::vector<Part> parts = {{0, 0, layout.position * 4}};
    if (layout.normal)
        parts.push_back({1, layout.normalAt, 12});
    if (layout.diffuse)
        parts.push_back({2, layout.diffuseAt, 4});
    if (layout.specular)
        parts.push_back({3, layout.specularAt, 4});
    for (int i = 0; i < layout.texSets && i < 8; ++i)
        parts.push_back({uint32_t(4 + i), layout.texAt[i], layout.texSize[i] * 4});
    out.assign(size_t(layout.size) * count, 0);
    for (const Part &part : parts) {
        const uint32_t from = c.read32(data + 8 * part.entry);
        const uint32_t stride = c.read32(data + 8 * part.entry + 4);
        for (uint32_t i = 0; i < count; ++i) {
            if (!c.valid(from + stride * i, uint32_t(part.size)))
                return false;
            std::memcpy(out.data() + size_t(layout.size) * i + part.at, c.memory().data() + from + stride * i,
                        size_t(part.size));
        }
    }
    return true;
}

// (type, fvf, data, count, flags), or with indices and their count before
// the flags.
uint32_t Device::drawStrided(Cpu &c, bool indexed) {
    const uint32_t fvf = c.arg(2);
    const uint32_t count = c.arg(4);
    std::vector<uint8_t> vertices;
    if (!count || !readStrided(c, fvf, c.arg(3), count, vertices))
        return kDDErrInvalidParams;
    std::vector<uint32_t> order;
    if (indexed) {
        const uint32_t indices = c.arg(5);
        order.resize(c.arg(6));
        if (!c.valid(indices, uint32_t(2 * order.size())))
            return kDDErrInvalidParams;
        for (uint32_t i = 0; i < order.size(); ++i)
            order[i] = c.read16(indices + 2 * i);
    }
    drawVertices(c.arg(1), fvf, vertices.data(), uint32_t(VertexLayout(fvf).size), count, indexed ? &order : nullptr);
    return kDDOk;
}

// (centres, radii, count, flags, results): each sphere against the view
// volume's six planes, taken from the matrices.
uint32_t Device::sphereVisibility(Cpu &c, bool legacy) const {
    const uint32_t centers = c.arg(1);
    const uint32_t radii = c.arg(2);
    const uint32_t count = c.arg(3);
    const uint32_t out = c.arg(5);
    if (!c.valid(centers, 12 * count) || !c.valid(radii, 4 * count) || !c.valid(out, 4 * count))
        return kDDErrInvalidParams;
    const Matrix m = worldToClip();
    // Left, right, top, bottom, near, far: w + x, w - x, w - y, w + y, z,
    // w - z, each a plane of the program's own space.
    float planes[6][4];
    for (size_t i = 0; i < 4; ++i) {
        const float x = m[4 * i];
        const float y = m[4 * i + 1];
        const float z = m[4 * i + 2];
        const float w = m[4 * i + 3];
        const float by[6] = {w + x, w - x, w - y, w + y, z, w - z};
        for (size_t p = 0; p < 6; ++p)
            planes[p][i] = by[p];
    }
    for (uint32_t i = 0; i < count; ++i) {
        const float x = asFloat(c.read32(centers + 12 * i));
        const float y = asFloat(c.read32(centers + 12 * i + 4));
        const float z = asFloat(c.read32(centers + 12 * i + 8));
        const float radius = asFloat(c.read32(radii + 4 * i));
        uint32_t result = 0;
        uint32_t frustum = 0;
        for (uint32_t p = 0; p < 6; ++p) {
            const float *q = planes[p];
            const float length = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
            const float distance = q[0] * x + q[1] * y + q[2] * z + q[3];
            const Side side = distance < -radius * length  ? Side::kOutside
                              : distance < radius * length ? Side::kAcross
                                                           : Side::kInside;
            frustum = std::max(frustum, uint32_t(side));
            if (!legacy) // D3DVIS_, two bits a plane from the third
                result |= uint32_t(side) << (2 + 2 * p);
            else if (side == Side::kOutside) // D3DSTATUS_CLIPINTERSECTION
                result |= 0x1000u << p;
            else if (side == Side::kAcross) // D3DSTATUS_CLIPUNION
                result |= 1u << p;
        }
        c.write32(out + 4 * i, legacy ? result : result | frustum);
    }
    return kDDOk;
}

uint32_t Device::processVertices(VertexBuffer &to, uint32_t first, uint32_t count, uint32_t fvf,
                                 const uint8_t *vertices, uint32_t stride, uint32_t operations) {
    return processVertices({to.memory, to.fvf, to.count}, first, count, fvf, vertices, stride, operations);
}

uint32_t Device::processVertices(const ProcessedTo &to, uint32_t first, uint32_t count, uint32_t fvf,
                                 const uint8_t *vertices, uint32_t stride, uint32_t operations) {
    const VertexLayout in(fvf);
    const VertexLayout out(to.fvf);
    if (!(operations & 1) || !in.position || in.rhw || !out.rhw || first + count > to.count) // D3DVOP_TRANSFORM
        return kDDErrInvalidParams;
    const uint32_t lighting = renderStates[kRsLighting];
    if (!(operations & 0x400)) // D3DVOP_LIGHT
        renderStates[kRsLighting] = 0;
    const bool lit = renderStates[kRsLighting] != 0;
    _projected = false;
    _stages = 0; // the coordinates are copied below
    std::vector<ClipVertex> v;
    transformAndLight(in, vertices, stride, count, v);
    renderStates[kRsLighting] = lighting;
    for (uint32_t i = 0; i < count; ++i) {
        writeProcessed(to, first + i, v[i], to.copyData || lit);
        if (!to.copyData)
            continue;
        uint8_t *p = s->cpu.memory().data() + to.memory + size_t(out.size) * (first + i);
        for (int t = 0; t < std::min({in.texSets, out.texSets, 8}); ++t)
            std::memcpy(p + out.texAt[t], vertices + size_t(stride) * i + in.texAt[t],
                        size_t(std::min(in.texSize[t], out.texSize[t])) * 4);
    }
    return kDDOk;
}

void Device::writeProcessed(const ProcessedTo &to, uint32_t index, const ClipVertex &v, bool colors) const {
    const VertexLayout out(to.fvf);
    auto packed = [](const Color &k) {
        auto ch = [](float f) { return uint32_t(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f); };
        return ch(k.a) << 24 | ch(k.r) << 16 | ch(k.g) << 8 | ch(k.b);
    };
    uint8_t *p = s->cpu.memory().data() + to.memory + size_t(out.size) * index;
    const bool outside = v.x < -v.w || v.x > v.w || v.y < -v.w || v.y > v.w || v.z < 0 || v.z > v.w;
    const ClipVertex on = v.w != 0 && !(to.keepOutside && outside) ? project(v) : v;
    const float place[4] = {on.x, on.y, on.z, on.w};
    std::memcpy(p, place, 16);
    if (!colors)
        return;
    const uint32_t both[2] = {packed(v.diffuse), packed(v.specular)};
    if (out.diffuse)
        std::memcpy(p + out.diffuseAt, &both[0], 4);
    if (out.specular)
        std::memcpy(p + out.specularAt, &both[1], 4);
}

// Immediate mode: Begin(type, layout, flags) or BeginIndexed(type, layout,
// vertices, count, flags), then Vertex or Index for each, drawn at End.
std::optional<uint32_t> Device::invokeImmediate(std::string_view m, bool third, Cpu &c) {
    if (m == "Begin" || m == "BeginIndexed") {
        if (_begun)
            return kD3DErrInBegin;
        Begun b;
        b.primitive = c.arg(1);
        b.fvf = third ? c.arg(2) : fvfOf(c.arg(2));
        b.indexed = m == "BeginIndexed";
        b.flags = c.arg(b.indexed ? 5 : 3);
        const uint32_t size = uint32_t(VertexLayout(b.fvf).size);
        if (!VertexLayout(b.fvf).position)
            return kD3DErrInvalidVertexType;
        if (b.indexed) {
            const uint32_t bytes = size * c.arg(4);
            if (!c.valid(c.arg(3), bytes))
                return kDDErrInvalidParams;
            const uint8_t *from = c.memory().data() + c.arg(3);
            b.vertices.assign(from, from + bytes);
        }
        _begun = std::move(b);
        return kDDOk;
    }
    if (m != "Vertex" && m != "Index" && m != "End")
        return std::nullopt;
    if (!_begun)
        return kD3DErrNotInBegin;
    const uint32_t size = uint32_t(VertexLayout(_begun->fvf).size);
    if (m == "Vertex") {
        if (!c.valid(c.arg(1), size))
            return kDDErrInvalidParams;
        const uint8_t *from = c.memory().data() + c.arg(1);
        _begun->vertices.insert(_begun->vertices.end(), from, from + size);
    } else if (m == "Index") {
        _begun->indices.push_back(c.arg(1) & 0xffff);
    } else {
        const Begun b = std::move(*_begun);
        _begun.reset();
        prepareLegacyDraw(b.fvf, b.flags);
        drawVertices(b.primitive, b.fvf, b.vertices.data(), size, uint32_t(b.vertices.size() / size),
                     b.indexed ? &b.indices : nullptr);
    }
    return kDDOk;
}

std::optional<uint32_t> Device::invokeLegacyDraw(std::string_view m, bool third, Cpu &c) {
    // Direct3D 2 gives a D3DVERTEXTYPE where 3 gives a D3DFVF code. (type,
    // layout, vertices, count, flags), or with indices and their count
    // before the flags.
    if (m == "DrawPrimitive" || m == "DrawIndexedPrimitive") {
        const bool indexed = m == "DrawIndexedPrimitive";
        const uint32_t fvf = third ? c.arg(2) : fvfOf(c.arg(2));
        if (!VertexLayout(fvf).position)
            return kD3DErrInvalidVertexType;
        prepareLegacyDraw(fvf, c.arg(indexed ? 7 : 5));
        draw(c.arg(1), fvf, c.arg(3), uint32_t(VertexLayout(fvf).size), c.arg(4), indexed ? c.arg(5) : 0,
             indexed ? c.arg(6) : 0);
        return kDDOk;
    }
    if (m == "DrawPrimitiveStrided" || m == "DrawIndexedPrimitiveStrided") {
        const bool indexed = m == "DrawIndexedPrimitiveStrided";
        prepareLegacyDraw(c.arg(2), c.arg(indexed ? 7 : 5));
        return drawStrided(c, indexed);
    }
    // DrawPrimitiveVB(type, buffer, start, count, flags),
    // DrawIndexedPrimitiveVB(type, buffer, indices, index count, flags)
    if (m == "DrawPrimitiveVB" || m == "DrawIndexedPrimitiveVB") {
        const VertexBuffer *vb = s->com.as<VertexBuffer>(c.arg(2));
        if (!vb)
            return kDDErrInvalidParams;
        const uint32_t stride = uint32_t(VertexLayout(vb->fvf).size);
        prepareLegacyDraw(vb->fvf, c.arg(5));
        if (m == "DrawPrimitiveVB")
            draw(c.arg(1), vb->fvf, vb->memory + c.arg(3) * stride, stride, c.arg(4), 0, 0);
        else
            draw(c.arg(1), vb->fvf, vb->memory, stride, vb->count, c.arg(3), c.arg(4));
        return kDDOk;
    }
    if (m == "ComputeSphereVisibility") {
        prepareLegacyDraw(0, 0);
        return sphereVisibility(c, true);
    }
    return invokeImmediate(m, third, c);
}

std::optional<uint32_t> Device::invokeLegacy(const ComInterface &iface, std::string_view m, Cpu &c) {
    const bool third = &iface == &s->interfaces.device3;
    const ComInterface &viewportInterface = third ? s->interfaces.viewport3 : s->interfaces.viewport2;
    if (m == "GetCaps") {
        writeLegacyCaps(c, third ? kDeviceDescSize6 : kDeviceDescSize5, ramp ? DescKind::kRamp : DescKind::kHardware,
                        s->owner);
        return kDDOk;
    }
    if (m == "GetStats") {
        writeNoStats(c, c.arg(1));
        return kDDOk;
    }
    if (m == "EnumTextureFormats" && !third) { // Direct3D 3's gives a DDPIXELFORMAT, as 7's
        enumLegacyFormats(c.arg(1), c.arg(2));
        return kDDOk;
    }
    if (m == "SwapTextureHandles") {
        swapTextureHandles(*s, c.arg(1), c.arg(2));
        return kDDOk;
    }
    if (m == "GetDirect3D") {
        if (!c.valid(c.arg(1), 4) || !s->directDraw)
            return kDDErrInvalidParams;
        ++s->directDraw->refs;
        c.write32(c.arg(1), s->com.pointer(s->directDraw, third ? s->interfaces.direct3d3 : s->interfaces.direct3d2));
        return kDDOk;
    }
    if (m == "GetRenderTarget") {
        ++target->refs;
        c.write32(c.arg(1), s->com.pointer(target, third ? s->interfaces.surface4 : s->interfaces.surface));
        return kDDOk;
    }
    auto self = std::static_pointer_cast<Device>(shared_from_this());
    if (std::optional<uint32_t> r = invokeViewports(self, viewportInterface, m, c))
        return r;
    if (m == "SetCurrentViewport") {
        auto v = s->com.shared<LegacyViewport>(c.arg(1));
        if (!v || std::find(viewports.begin(), viewports.end(), v) == viewports.end())
            return kDDErrInvalidParams;
        currentViewport = v;
        prepareLegacyDraw(0, 0);
        return kDDOk;
    }
    if (m == "GetCurrentViewport") {
        if (!currentViewport)
            return kD3DErrNoCurrentViewport;
        ++currentViewport->refs;
        c.write32(c.arg(1), s->com.pointer(currentViewport, viewportInterface));
        return kDDOk;
    }
    if (m == "SetRenderState") {
        if (!third || c.arg(1) != kRsTextureHandle) // Direct3D 3 has SetTexture instead
            setLegacyState(c.arg(1), c.arg(2));
        if (third && c.arg(1) == kRsTextureMapBlend) // whether or not the texture is set yet
            setLegacyBlend(c.arg(2));
        return kDDOk;
    }
    if (m == "SetLightState" || m == "GetLightState") {
        const uint32_t state = c.arg(1);
        if (!state || state >= _lightStates.size())
            return kDDErrInvalidParams;
        if (m == "GetLightState") {
            c.write32(c.arg(2), _lightStates[state]);
            return kDDOk;
        }
        _lightStates[state] = c.arg(2);
        if (const uint32_t render = kLightRenderStates[state])
            renderStates[render] = c.arg(2);
        return kDDOk;
    }
    if (m == "GetTexture") {
        const auto &t = c.arg(1) < 8 ? textures[c.arg(1)] : nullptr;
        if (t)
            ++t->refs;
        c.write32(c.arg(2), t ? s->com.pointer(t, s->interfaces.texture2) : 0);
        return kDDOk;
    }
    return invokeLegacyDraw(m, third, c);
}

} // namespace reluva::x86::dx
