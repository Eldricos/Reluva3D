// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Direct3D 1, 2 and 3 share that Direct3D 7 did away with: viewports,
// lights and materials as objects, and their D3DDEVICEDESC. Structures are
// the DirectX 5 and 6 SDKs' (d3dcaps.h, d3dtypes.h).

#pragma once

#include "emulation/x86/directx/device.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86::dx {

/** D3DDEVICEDESC's sizes: DirectX 3's, 5's and 6's, each starting as the one before. */
///@{
constexpr uint32_t kDeviceDescSize3 = 172;
constexpr uint32_t kDeviceDescSize5 = 204;
constexpr uint32_t kDeviceDescSize6 = 252;
///@}

/** Whose capabilities a D3DDEVICEDESC has: the hardware's, or a software device's, of either lighting model. */
enum class DescKind { kHardware, kSoftware, kRamp };

/**
 * Writes a D3DDEVICEDESC of `size` bytes at `p`: filled in, or (a software
 * device's hardware description) only its size, as a colour model of 0 is
 * how programs tell the two apart.
 */
void writeLegacyDesc(Cpu &c, uint32_t p, uint32_t size, bool filled, DescKind kind, const DirectX &owner);
/** GetCaps's two D3DDEVICEDESCs, each of the size it says it has, or `size` if that's none of the three. */
void writeLegacyCaps(Cpu &c, uint32_t size, DescKind kind, const DirectX &owner);
/** GetStats: a D3DSTATS of zeros. */
void writeNoStats(Cpu &c, uint32_t p);

/** An IDirect3DMaterial to IDirect3DMaterial3: a D3DMATERIAL, and its handle. */
class LegacyMaterial : public ComObject {
public:
    DirectX::State *s = nullptr;
    Material material;
    uint32_t texture = 0; // hTexture, kept for the program
    uint32_t shades = 0;  // dwRampSize
    uint32_t handle = 0;  // its D3DMATERIALHANDLE, once asked for
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};
/** The material `handle` names, or nullptr. */
std::shared_ptr<LegacyMaterial> materialOf(const DirectX::State &s, uint32_t handle);

/** An IDirect3DLight: a D3DLIGHT or D3DLIGHT2, in use by the viewports it's added to. */
class LegacyLight : public ComObject {
public:
    DirectX::State *s = nullptr;
    std::vector<uint8_t> light; // the structure as given; empty until SetLight
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    /** The light as Direct3D 7's pipeline takes it; off if it isn't set or is inactive. */
    Light converted() const;
};

/**
 * An IDirect3DViewport to IDirect3DViewport3: the area drawn to, the part of
 * the clip volume it shows, its lights, and the background Clear fills it
 * with.
 */
class LegacyViewport : public ComObject {
public:
    DirectX::State *s = nullptr;
    Viewport area; // its depths always 0 to 1: minZ and maxZ below are the volume's
    // The volume (D3DVIEWPORT2): its left, top, width, height and depths,
    // after projection.
    float clipX = -1;
    float clipY = 1;
    float clipWidth = 2;
    float clipHeight = 2;
    float minZ = 0;
    float maxZ = 1;
    bool set = false;
    uint32_t background = 0; // a material handle
    std::shared_ptr<Surface> backgroundDepth;
    std::vector<std::shared_ptr<LegacyLight>> lights;
    std::weak_ptr<Device> device; // the one it's added to
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    /** Sets `d` to draw as the viewport has it: the area, the volume and the lights. */
    void use(Device &d) const;

private:
    uint32_t clear(bool second, Cpu &c) const; // Clear, or Clear2
    uint32_t transformVertices(Cpu &c) const;
};

/**
 * AddViewport, DeleteViewport and NextViewport, of a device whose
 * viewports are `device->viewports`; nothing for any other method.
 */
std::optional<uint32_t> invokeViewports(const std::shared_ptr<Device> &device, const ComInterface &viewport,
                                        std::string_view method, Cpu &c);

/**
 * NextViewport's and NextLight's walk of a list: the one after `reference`
 * (flags 1), the first (2) or the last (4); nullptr past the end.
 */
template<class T>
std::shared_ptr<T> nextOf(const std::vector<std::shared_ptr<T>> &list, const T *reference, uint32_t flags) {
    if (list.empty())
        return nullptr;
    if (flags == 2)
        return list.front();
    if (flags == 4)
        return list.back();
    for (size_t i = 0; i + 1 < list.size(); ++i)
        if (list[i].get() == reference)
            return list[i + 1];
    return nullptr;
}

} // namespace reluva::x86::dx
