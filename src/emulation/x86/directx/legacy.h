// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 3 and 5's materials, lights and viewports, which Direct3D 6's
// interfaces are too, and the device description they share (d3d5.cpp).

#pragma once

#include "emulation/x86/directx/device.h"

#include <memory>
#include <vector>

namespace reluva::x86::dx {

/** DirectX 6's D3DDEVICEDESC; DirectX 5's is the first 204 bytes, DirectX 3's the first 172. */
constexpr uint32_t kDeviceDescSize6 = 252;

/**
 * Writes a D3DDEVICEDESC of `size` bytes at `p`: filled in, or (a software
 * device's hardware description) only its size, as a colour model of 0 is
 * how programs tell the two apart.
 */
void writeLegacyDesc(Cpu &c, uint32_t p, bool filled, bool hardware, uint32_t size);

/** An IDirect3DMaterial, 2 or 3: a D3DMATERIAL, and its handle. */
class LegacyMaterial : public ComObject {
public:
    DirectX::State *s = nullptr;
    Material material;
    uint32_t handle = 0;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

/**
 * An IDirect3DLight: kept, not lit with (Direct3D 7's lights do the
 * lighting of D3DVERTEX vertices only when a program sets them through
 * the device).
 */
class LegacyLight : public ComObject {
public:
    DirectX::State *s = nullptr;
    std::vector<uint8_t> light;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

/**
 * An IDirect3DViewport, 2 or 3: the area drawn to, the background a Clear
 * fills it with.
 */
class LegacyViewport : public ComObject {
public:
    DirectX::State *s = nullptr;
    Viewport viewport;
    bool set = false;
    uint32_t background = 0;      // a material handle
    std::weak_ptr<Device> device; // the one it was added to
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

} // namespace reluva::x86::dx
