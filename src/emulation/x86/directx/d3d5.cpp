// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// IDirect3D to IDirect3D3, the Direct3D of DirectX 3, 5 and 6, on the same
// DirectDraw object as IDirect3D7, and Direct3D 1's device, execute buffers
// and textures, as the DirectX 5 documentation describes them. Structure
// layouts, opcodes and states are the DirectX 5 SDK's (d3dcaps.h,
// d3dtypes.h). The device draws through a Direct3D 7 Device on the same
// surface.

#include "emulation/x86/directx/legacy.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <string_view>
#include <vector>

namespace reluva::x86::dx {

namespace {

// D3DFINDDEVICERESULT: its size, the device's GUID, its hardware and
// software descriptions.
constexpr uint32_t findResultSize(uint32_t descSize) {
    return 4 + 16 + 2 * descSize;
}

struct DeviceKind5 {
    const char *description;
    const char *name;
    const char *iid;
    bool hardware;
    DescKind software; // what its software description says
};
// Software emulation, then the hardware device, as Direct3D 7's list.
const DeviceKind5 kLegacyDevices[] = {
    {"Microsoft Direct3D Mono (Ramp) Software Emulation", "Ramp Emulation", kIidRampDevice, false, DescKind::kRamp},
    {"Microsoft Direct3D RGB Software Emulation", "RGB Emulation", kIidRgbDevice, false, DescKind::kSoftware},
    {"Microsoft Direct3D Hardware acceleration through Direct3D HAL", "Direct3D HAL", kIidHalDevice, true,
     DescKind::kSoftware},
};

float asFloat1(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t asBits1(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
// Vertex layouts as D3DFVF codes: D3DTLVERTEX, D3DLVERTEX and D3DVERTEX,
// 32 bytes each.
constexpr uint32_t kFvfTlVertex = 0x1c4;
constexpr uint32_t kFvfLVertex = 0x1e2;
constexpr uint32_t kFvfVertex = 0x112;
constexpr uint32_t kVertexSize = 32;
// The vertices PROCESSVERTICES can put in a device's pool.
constexpr uint32_t kPoolVertices = 0x10000;

// An IDirect3DExecuteBuffer: its memory in the process, and what's in it
// (D3DEXECUTEDATA): vertices from an offset, instructions from another.
class ExecuteBuffer : public ComObject {
public:
    DirectX::State *s = nullptr;
    uint32_t memory = 0;
    uint32_t size = 0;
    uint32_t vertexOffset = 0;
    uint32_t vertexCount = 0;
    uint32_t instructionOffset = 0;
    uint32_t instructionLength = 0;
    ~ExecuteBuffer() override {
        if (memory)
            s->process.memory().free(memory);
    }
    const ComInterface *query(const std::string &iid) override {
        return iid == s->interfaces.executeBuffer.iid ? &s->interfaces.executeBuffer : nullptr;
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        // Lock(D3DEXECUTEBUFFERDESC*): size, flags, caps, buffer size, data.
        if (m == "Lock") {
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 20))
                return kDDErrInvalidParams;
            c.write32(p + 4, 0x2 | 0x4); // D3DDEB_BUFSIZE, D3DDEB_LPDATA
            c.write32(p + 12, size);
            c.write32(p + 16, memory);
            return kDDOk;
        }
        // D3DEXECUTEDATA: size, vertex offset, vertex count, instruction
        // offset, instruction length, H-vertex offset, status.
        if (m == "SetExecuteData" || m == "GetExecuteData") {
            const uint32_t p = c.arg(1);
            if (!c.valid(p, 24))
                return kDDErrInvalidParams;
            if (m == "SetExecuteData") {
                vertexOffset = c.read32(p + 4);
                vertexCount = c.read32(p + 8);
                instructionOffset = c.read32(p + 12);
                instructionLength = c.read32(p + 16);
            } else {
                c.write32(p + 4, vertexOffset);
                c.write32(p + 8, vertexCount);
                c.write32(p + 12, instructionOffset);
                c.write32(p + 16, instructionLength);
            }
            return kDDOk;
        }
        if (m == "Unlock" || m == "Initialize" || m == "Validate" || m == "Optimize")
            return kDDOk;
        return std::nullopt;
    }
};

// An IDirect3DDevice: Direct3D 1's, asked of a surface by its device's
// IID. Its execute buffers run through a Direct3D 7 Device on the surface:
// their vertices processed into a pool in the process's memory, their
// triangles drawn from it, their states set on the Device.
class LegacyDevice : public ComObject {
public:
    DirectX::State *s = nullptr;
    std::shared_ptr<Device> device;
    std::string kind; // the device's IID
    std::map<uint32_t, Matrix> matrices;
    uint32_t nextMatrix = 1;
    uint32_t pool = 0;    // kPoolVertices vertices
    uint32_t poolFvf = 0; // the layout of what's in it
    uint32_t indices = 0; // room for the triangles' indices
    uint32_t indexRoom = 0;
    uint32_t status = 0; // D3DSTATUS's dwStatus, for BRANCHFORWARD

    ~LegacyDevice() override {
        if (pool)
            s->process.memory().free(pool);
        if (indices)
            s->process.memory().free(indices);
    }
    const ComInterface *query(const std::string &iid) override {
        return iid == s->interfaces.device1.iid ? &s->interfaces.device1 : nullptr;
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    // Runs a buffer's instructions; with `picking`, drawing nothing and
    // noting the triangles there instead.
    struct Picking {
        int x;
        int y;
    };
    void execute(Cpu &c, ExecuteBuffer &b, const Picking *picking = nullptr);
    void pick(Cpu &c, const ExecuteBuffer &b, const Picking &where, uint32_t at, uint32_t count, uint32_t stride);
    // Pick's finds: where the triangle is in its buffer, and its depth there.
    struct Picked {
        uint32_t offset;
        float z;
    };
    std::vector<Picked> picked;
    // Draws `count` primitives of `type` (1 points, 2 lines, 4 triangles)
    // whose vertex indices are `per` WORDs each, `stride` bytes apart.
    void drawIndexed(Cpu &c, uint32_t type, uint32_t at, uint32_t count, uint32_t stride, uint32_t per);
};

void LegacyDevice::drawIndexed(Cpu &c, uint32_t type, uint32_t at, uint32_t count, uint32_t stride, uint32_t per) {
    if (!count || !poolFvf)
        return;
    const uint32_t n = count * per;
    if (n > indexRoom) {
        if (indices)
            s->process.memory().free(indices);
        indexRoom = std::max(n, 4096u);
        indices = s->process.memory().alloc(indexRoom * 2);
        if (!indices) {
            indexRoom = 0;
            return;
        }
    }
    uint32_t highest = 0;
    for (uint32_t i = 0; i < count; ++i)
        for (uint32_t k = 0; k < per; ++k) {
            const uint16_t v = c.read16(at + i * stride + 2 * k);
            highest = std::max<uint32_t>(highest, v);
            c.write16(indices + 2 * (i * per + k), v);
        }
    if (highest >= kPoolVertices)
        return;
    device->draw(type, poolFvf, pool, kVertexSize, highest + 1, indices, n);
}

// The instructions (D3DINSTRUCTION: opcode, size of each item, count of
// them, the items after it) from the buffer's instruction offset.
void LegacyDevice::pick(Cpu &c, const ExecuteBuffer &b, const Picking &where, uint32_t at, uint32_t count,
                        uint32_t stride) {
    if (!poolFvf)
        return;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t p = at + i * stride;
        const std::array<uint32_t, 3> corners{c.read16(p), c.read16(p + 2), c.read16(p + 4)};
        if (const auto z = device->depthAt(poolFvf, c.memory().data() + pool, kVertexSize, corners, where.x, where.y))
            picked.push_back({p - b.memory, *z});
    }
}

void LegacyDevice::execute(Cpu &c, ExecuteBuffer &b, const Picking *picking) {
    Device &d = *device;
    uint32_t at = b.memory + b.instructionOffset;
    const uint32_t end = at + b.instructionLength;
    if (!c.valid(b.memory, b.size) || b.instructionOffset + b.instructionLength > b.size)
        return;
    const uint32_t vertices = b.memory + b.vertexOffset;
    while (at + 4 <= end) {
        const uint8_t op = c.read8(at);
        const uint32_t size = c.read8(at + 1);
        const uint32_t count = c.read16(at + 2);
        const uint32_t items = at + 4;
        const uint32_t next = items + size * count;
        if (next > end)
            break;
        switch (op) {
        case 1: // POINT: D3DPOINT, a count of vertices and the first
            for (uint32_t i = 0; i < count && !picking; ++i) {
                const uint32_t first = c.read16(items + i * size + 2);
                const uint32_t n = c.read16(items + i * size);
                if (first + n <= kPoolVertices && poolFvf)
                    d.draw(1, poolFvf, pool + first * kVertexSize, kVertexSize, n, 0, 0);
            }
            break;
        case 2: // LINE: D3DLINE, two vertex indices
            if (!picking)
                drawIndexed(c, 2, items, count, size, 2);
            break;
        case 3: // TRIANGLE: D3DTRIANGLE, three vertex indices and flags
            if (picking)
                pick(c, b, *picking, items, count, size);
            else
                drawIndexed(c, 4, items, count, size, 3);
            break;
        case 4: // MATRIXLOAD: D3DMATRIXLOAD, destination and source handles
            for (uint32_t i = 0; i < count; ++i)
                matrices[c.read32(items + i * size)] = matrices[c.read32(items + i * size + 4)];
            break;
        case 5: // MATRIXMULTIPLY: D3DMATRIXMULTIPLY, destination = source 1 x source 2
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t p = items + i * size;
                matrices[c.read32(p)] = multiply(matrices[c.read32(p + 4)], matrices[c.read32(p + 8)]);
            }
            break;
        case 6: // STATETRANSFORM: D3DSTATE, WORLD 1, VIEW 2, PROJECTION 3, and a matrix handle
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t which = c.read32(items + i * size);
                auto it = matrices.find(c.read32(items + i * size + 4));
                if (which >= 1 && which <= 3)
                    d.transforms[which] = it == matrices.end() ? identity() : it->second;
            }
            break;
        case 7: // STATELIGHT: D3DSTATE, MATERIAL 1 (a handle), AMBIENT 2
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t which = c.read32(items + i * size);
                const uint32_t value = c.read32(items + i * size + 4);
                if (which == 1) {
                    const auto m = materialOf(*s, value);
                    if (m) {
                        d.material = m->material;
                        d.rampShades = m->shades;
                    }
                    d.rampMaterial = m != nullptr;
                } else if (which == 2) {
                    d.renderStates[139] = value; // AMBIENT
                }
            }
            break;
        case 8: // STATERENDER: D3DSTATE, a render state and its value
            for (uint32_t i = 0; i < count; ++i)
                d.setLegacyState(c.read32(items + i * size), c.read32(items + i * size + 4));
            break;
        case 9: // PROCESSVERTICES: flags, start, destination, count
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t p = items + i * size;
                const uint32_t flags = c.read32(p);
                const uint32_t start = c.read16(p + 4);
                const uint32_t dest = c.read16(p + 6);
                const uint32_t n = c.read32(p + 8);
                // D3DPROCESSVERTICES_TRANSFORMLIGHT 0, TRANSFORM 1, COPY 2.
                const uint32_t kind = flags & 7;
                poolFvf = kind == 2 ? kFvfTlVertex : kind == 1 ? kFvfLVertex : kFvfVertex;
                d.renderStates[137] = kind == 0 ? 1 : 0; // LIGHTING
                if (dest + n > kPoolVertices || !c.valid(vertices + start * kVertexSize, n * kVertexSize))
                    continue;
                std::memmove(c.memory().data() + pool + dest * kVertexSize,
                             c.memory().data() + vertices + start * kVertexSize, n * kVertexSize);
            }
            break;
        case 10: // TEXTURELOAD: destination and source texture handles
            for (uint32_t i = 0; i < count; ++i) {
                auto to = s->textureHandles.find(c.read32(items + i * size));
                auto from = s->textureHandles.find(c.read32(items + i * size + 4));
                if (to != s->textureHandles.end() && from != s->textureHandles.end())
                    if (auto t = to->second.lock())
                        if (auto f = from->second.lock()) {
                            t->copy(*f, f->bounds(), t->bounds(), false, 0, 0);
                            t->palette = f->palette;
                        }
            }
            break;
        case 11: // EXIT
            return;
        case 12: { // BRANCHFORWARD: D3DBRANCH, mask, value, negate, offset (0: exit)
            const uint32_t mask = c.read32(items);
            const uint32_t value = c.read32(items + 4);
            const bool negate = c.read32(items + 8) != 0;
            const uint32_t offset = c.read32(items + 12);
            if (((status & mask) == value) != negate) {
                if (!offset)
                    return;
                at += offset;
                continue;
            }
            break;
        }
        case 14: // SETSTATUS: D3DSTATUS, flags, status, extent
            status = c.read32(items + 4);
            break;
        default: // SPAN, and anything else, isn't drawn
            break;
        }
        at = next;
    }
}

std::optional<uint32_t> LegacyDevice::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "Initialize")
        return kDDOk;
    if (m == "GetCaps") { // (hardware D3DDEVICEDESC, software D3DDEVICEDESC)
        const bool hardware = kind == kIidHalDevice;
        writeLegacyCaps(c, kDeviceDescSize5,
                        hardware       ? DescKind::kHardware
                        : device->ramp ? DescKind::kRamp
                                       : DescKind::kSoftware,
                        s->owner);
        return kDDOk;
    }
    if (m == "GetStats") {
        writeNoStats(c, c.arg(1));
        return kDDOk;
    }
    // EnumTextureFormats(callback(DDSURFACEDESC*, context), context)
    if (m == "EnumTextureFormats") {
        device->enumLegacyFormats(c.arg(1), c.arg(2));
        return kDDOk;
    }
    // CreateExecuteBuffer(D3DEXECUTEBUFFERDESC*, out, outer): its size at +12.
    if (m == "CreateExecuteBuffer") {
        const uint32_t p = c.arg(1);
        if (!c.valid(p, 20) || !c.valid(c.arg(2), 4))
            return kDDErrInvalidParams;
        auto b = std::make_shared<ExecuteBuffer>();
        b->s = s;
        b->size = c.read32(p + 12);
        b->memory = b->size ? s->process.memory().alloc(b->size) : 0;
        if (!b->memory)
            return kDDErrOutOfMemory;
        c.write32(c.arg(2), s->com.pointer(b, s->interfaces.executeBuffer));
        return kDDOk;
    }
    // Execute(buffer, viewport, flags): drawn within the viewport.
    if (m == "Execute") {
        auto b = s->com.shared<ExecuteBuffer>(c.arg(1));
        auto v = s->com.shared<LegacyViewport>(c.arg(2));
        if (!b)
            return kDDErrInvalidParams;
        if (v)
            v->use(*device);
        execute(c, *b);
        return kDDOk;
    }
    // Pick(buffer, viewport, flags, D3DRECT*): run as Execute would be, for
    // the triangles at the rectangle's first corner.
    if (m == "Pick") {
        auto b = s->com.shared<ExecuteBuffer>(c.arg(1));
        const uint32_t rect = c.arg(4);
        if (!b || !c.valid(rect, 16))
            return kDDErrInvalidParams;
        if (auto v = s->com.shared<LegacyViewport>(c.arg(2)))
            v->use(*device);
        picked.clear();
        const Picking where{int(c.read32(rect)), int(c.read32(rect + 4))};
        execute(c, *b, &where);
        return kDDOk;
    }
    // GetPickRecords(count, D3DPICKRECORD*): opcode, offset, z.
    if (m == "GetPickRecords") {
        const uint32_t count = c.arg(1);
        if (!c.valid(count, 4))
            return kDDErrInvalidParams;
        const uint32_t room = std::min(c.read32(count), uint32_t(picked.size()));
        if (const uint32_t p = c.arg(2)) {
            if (!c.valid(p, 12 * room))
                return kDDErrInvalidParams;
            for (uint32_t i = 0; i < room; ++i) {
                c.write32(p + 12 * i, 3); // D3DOP_TRIANGLE
                c.write32(p + 12 * i + 4, picked[i].offset);
                c.write32(p + 12 * i + 8, asBits1(picked[i].z));
            }
        }
        c.write32(count, uint32_t(picked.size()));
        return kDDOk;
    }
    if (std::optional<uint32_t> r = invokeViewports(device, s->interfaces.viewport, m, c))
        return r;
    if (m == "CreateMatrix") {
        const uint32_t handle = nextMatrix++;
        matrices[handle] = identity();
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), handle);
        return kDDOk;
    }
    if (m == "SetMatrix" || m == "GetMatrix") { // (handle, D3DMATRIX*)
        const uint32_t p = c.arg(2);
        if (!c.valid(p, 64))
            return kDDErrInvalidParams;
        Matrix &mx = matrices[c.arg(1)];
        for (uint32_t i = 0; i < 16; ++i) {
            if (m == "SetMatrix")
                mx[i] = asFloat1(c.read32(p + 4 * i));
            else
                c.write32(p + 4 * i, asBits1(mx[i]));
        }
        return kDDOk;
    }
    if (m == "DeleteMatrix") {
        matrices.erase(c.arg(1));
        return kDDOk;
    }
    if (m == "BeginScene" || m == "EndScene") {
        if (m == "BeginScene" && !s->fpuPreserve)
            c.fpu.control &= ~0x300; // single precision, as Direct3D leaves it
        if (m == "EndScene")
            device->endScene();
        return kDDOk;
    }
    if (m == "GetDirect3D") {
        ++s->directDraw->refs;
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), s->com.pointer(s->directDraw, s->interfaces.direct3d));
        return kDDOk;
    }
    if (m == "SwapTextureHandles") {
        swapTextureHandles(*s, c.arg(1), c.arg(2));
        return kDDOk;
    }
    return std::nullopt;
}

} // namespace

std::shared_ptr<ComObject> Surface::aggregate(const std::string &iid, const ComInterface *&iface) {
    iface = nullptr;
    if (iid != kIidHalDevice && iid != kIidRgbDevice && iid != kIidMmxDevice && iid != kIidRampDevice &&
        iid != kIidRefDevice)
        return nullptr;
    // Drawn into: a surface made for 3D, in an RGB format of 16 or 32 bits,
    // or, in software, of 8.
    const bool palettized = (d.format.flags & kPfPaletteIndexed8) && iid != kIidHalDevice;
    if (!palettized && (!(d.format.flags & kPfRgb) || (d.format.bits != 16 && d.format.bits != 32)))
        return nullptr;
    if (iid == kIidHalDevice && !cardDraws(s->owner, d.format))
        return nullptr;
    if (!legacyDevice) {
        auto l = std::make_shared<LegacyDevice>();
        l->s = s;
        l->kind = iid;
        l->device = std::make_shared<Device>(s, std::static_pointer_cast<Surface>(shared_from_this()));
        l->device->renderStates[22] = 1; // CULLMODE: none, Direct3D 1's default
        l->device->ramp = iid == kIidRampDevice;
        l->device->hardware = iid == kIidHalDevice;
        l->device->onVoodoo = s->onVoodoo && l->device->hardware;
        l->pool = s->process.memory().alloc(kPoolVertices * kVertexSize);
        if (!l->pool)
            return nullptr;
        l->refs = 0; // QueryInterface counts the program's
        legacyDevice = l;
    }
    iface = &s->interfaces.device1;
    return legacyDevice;
}

std::optional<uint32_t> Surface::invokeTexture(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "GetHandle") { // (device, handle out)
        if (!textureHandle) {
            textureHandle = s->nextHandle++;
            s->textureHandles[textureHandle] = std::static_pointer_cast<Surface>(shared_from_this());
        }
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), textureHandle);
        return kDDOk;
    }
    if (m == "Load") { // (source texture): its pixels and palette copied here
        auto from = s->com.shared<Surface>(c.arg(1));
        if (!from)
            return kDDErrInvalidParams;
        copy(*from, from->bounds(), bounds(), false, 0, 0);
        if (from->palette)
            palette = from->palette;
        touched();
        return kDDOk;
    }
    if (m == "Initialize" || m == "PaletteChanged" || m == "Unload")
        return kDDOk;
    return std::nullopt;
}

std::optional<uint32_t> DirectDraw::invoke3d5(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    const bool third = &iface == &s->interfaces.direct3d3;
    const uint32_t descSize = third ? kDeviceDescSize6 : kDeviceDescSize5;
    if (third && (m == "CreateVertexBuffer" || m == "EnumZBufferFormats" || m == "EvictManagedTextures"))
        return invoke3d(iface, index, c); // the same arguments as IDirect3D7's
    if (m == "Initialize")
        return kDDOk;
    // EnumDevices(callback(guid*, description, name, hardware desc*, software desc*, context), context)
    if (m == "EnumDevices") {
        const uint32_t callback = c.arg(1);
        const uint32_t context = c.arg(2);
        const uint32_t guid = s->process.memory().alloc(16 + 2 * descSize + 256);
        const uint32_t hal = guid + 16;
        const uint32_t hel = hal + descSize;
        const uint32_t description = hel + descSize;
        const uint32_t name = description + 128;
        for (const DeviceKind5 &k : kLegacyDevices) {
            const bool rampKind = k.software == DescKind::kRamp;
            if ((k.hardware && emulationOnly) || (rampKind && (third || !s->owner.rampDevice)))
                continue;
            ComHost::writeGuid(c, guid, k.iid);
            writeLegacyDesc(c, hal, descSize, k.hardware, DescKind::kHardware, s->owner);
            writeLegacyDesc(c, hel, descSize, true, k.software, s->owner);
            c.writeString(description, k.description, 128);
            c.writeString(name, k.name, 128);
            uint32_t keepGoing = 0;
            if (Error e = c.call(callback, {guid, description, name, hal, hel, context}, keepGoing))
                break;
            if (!keepGoing)
                break;
        }
        s->process.memory().free(guid);
        return kDDOk;
    }
    // FindDevice(D3DFINDDEVICESEARCH*, D3DFINDDEVICERESULT*): the first
    // device of the GUID asked for (D3DFDS_GUID, 2) and hardware or not
    // (D3DFDS_HARDWARE, 4), as asked.
    if (m == "FindDevice") {
        const uint32_t search = c.arg(1);
        const uint32_t result = c.arg(2);
        if (!c.valid(search, 32) || !c.valid(result, findResultSize(descSize)))
            return kDDErrInvalidParams;
        const uint32_t flags = c.read32(search + 4);
        const bool hardware = c.read32(search + 8) != 0;
        const std::string guid = ComHost::guid(c, search + 16);
        // The colour model (D3DFDS_COLORMODEL, 1): D3DCOLOR_MONO 1 is the Ramp
        // device's alone, which isn't found unless it's asked for.
        const bool mono = (flags & 1) && c.read32(search + 12) == 1;
        for (const DeviceKind5 &k : kLegacyDevices) {
            if (k.software == DescKind::kRamp && (third || !(mono || (flags & 2))))
                continue;
            if ((k.hardware && emulationOnly) || ((flags & 0x2) && guid != k.iid) ||
                ((flags & 0x4) && hardware != k.hardware))
                continue;
            c.write32(result, findResultSize(descSize));
            ComHost::writeGuid(c, result + 4, k.iid);
            writeLegacyDesc(c, result + 20, descSize, k.hardware, DescKind::kHardware, s->owner);
            writeLegacyDesc(c, result + 20 + descSize, descSize, true, k.software, s->owner);
            return kDDOk;
        }
        return kDDErrNotFound;
    }
    // IDirect3D2::CreateDevice(class, render target, out), IDirect3D3's with
    // an outer object after them: the device IDirect3D7 makes, as
    // IDirect3DDevice2 or 3.
    if (m == "CreateDevice") {
        const std::string kind = ComHost::guid(c, c.arg(1));
        std::shared_ptr<Surface> target = s->com.shared<Surface>(c.arg(2));
        const uint32_t out = c.arg(3);
        if (!target || !c.valid(out, 4))
            return kDDErrInvalidParams;
        // The Ramp device isn't Direct3D 3's.
        if (kind != kIidHalDevice && kind != kIidRgbDevice && kind != kIidMmxDevice && kind != kIidRefDevice &&
            (kind != kIidRampDevice || third))
            return kDDErrInvalidParams;
        if (kind == kIidHalDevice && !cardDraws(s->owner, target->d.format))
            return kDDErrInvalidPixelFormat;
        auto device = std::make_shared<Device>(s, target);
        device->hardware = kind == kIidHalDevice;
        device->onVoodoo = s->onVoodoo && device->hardware;
        device->ramp = kind == kIidRampDevice;
        if (!third)
            device->setLegacyState(1, 0); // no texture handle: the vertices' colours, their alpha too
        c.write32(out, s->com.pointer(device, third ? s->interfaces.device3 : s->interfaces.device2));
        return kDDOk;
    }
    // CreateViewport, CreateMaterial, CreateLight(out, outer)
    if (m == "CreateViewport" || m == "CreateMaterial" || m == "CreateLight") {
        if (!c.valid(c.arg(1), 4))
            return kDDErrInvalidParams;
        std::shared_ptr<ComObject> made;
        const ComInterface *f = nullptr;
        const bool second = &iface == &s->interfaces.direct3d2;
        if (m == "CreateViewport") {
            auto v = std::make_shared<LegacyViewport>();
            v->s = s;
            made = v;
            f = third ? &s->interfaces.viewport3 : second ? &s->interfaces.viewport2 : &s->interfaces.viewport;
        } else if (m == "CreateMaterial") {
            auto mat = std::make_shared<LegacyMaterial>();
            mat->s = s;
            made = mat;
            f = third ? &s->interfaces.material3 : second ? &s->interfaces.material2 : &s->interfaces.material;
        } else {
            auto l = std::make_shared<LegacyLight>();
            l->s = s;
            made = l;
            f = &s->interfaces.light;
        }
        c.write32(c.arg(1), s->com.pointer(made, *f));
        return kDDOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::dx
