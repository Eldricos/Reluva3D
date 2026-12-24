// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/com.h"

#include <cstdint>

namespace reluva::x86 {

/** The A3D interfaces a program can ask the A3D object for, each version's root adding to the one before. */
enum class A3dVersion : uint8_t { k1, k12, k2Beta, k2, k3 };

/**
 * The root interface of a version (IA3d, IA3d2, IA3d3, IA3d4, IA3d5). The
 * first two are DirectSound's object's too, made by the class of A3D 1.
 */
ComInterface a3dRoot(A3dVersion version);
ComInterface a3dListener();
ComInterface a3dList();
ComInterface a3dMaterial();
/** The geometry and the source, A3D 2's or A3D 3's, which adds methods and renames some of the source's. */
///@{
ComInterface a3dGeometry(bool version3);
ComInterface a3dSource(bool version3);
///@}

/** A source's method by the name A3D 2 has for it. */
const char *a3dSourceMethod(const char *name);

/** A3DCAPS_SOFTWARE's version for the newest A3D there was. */
constexpr uint32_t kA3dNewestVersion = 30;

/** Error codes, of the header's A3DERROR_ names. */
///@{
constexpr uint32_t a3dError(uint32_t code) {
    return 0x80040000u | code;
}
constexpr uint32_t kA3dInvalidBeginMode = a3dError(29);
constexpr uint32_t kA3dUnimplemented = a3dError(55);
constexpr uint32_t kA3dFeatureNotRequested = a3dError(61);
constexpr uint32_t kA3dFeatureNotSupported = a3dError(62);
constexpr uint32_t kA3dListClosed = a3dError(72);
constexpr uint32_t kA3dEndBeforeBegin = a3dError(73);
///@}

} // namespace reluva::x86
