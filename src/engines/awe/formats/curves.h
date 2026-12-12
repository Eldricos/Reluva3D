// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/awe/formats/gr2.h"
#include "engines/awe/formats/model.h"

#include <cstdint>
#include <vector>

// Granny's compressed curve formats: a curve's CurveData variant, whose
// header's Format byte names how its knots and controls are stored. They
// are expanded here to the plain B-spline curves Reluva evaluates, giving
// the same values as granny2.dll's GrannyCurveExtractKnotValues, bit for
// bit. See docs/engines/awe/formats/gr2.md ("Compressed curves").

namespace reluva::awe {

/** The Format byte: the index into granny2.dll's table of curve formats. */
enum class CurveFormat : uint8_t {
    kDaKeyframes32f = 0,
    kDaK32fC32f = 1,
    kDaIdentity = 2,
    kDaConstant32f = 3,
    kD3Constant32f = 4,
    kD4Constant32f = 5,
    kDaK16uC16u = 6,
    kDaK8uC8u = 7,
    kD4nK16uC15u = 8,
    kD4nK8uC7u = 9,
    kD3K16uC16u = 10,
    kD3K8uC8u = 11,
    kD9I1K16uC16u = 12,
    kD9I3K16uC16u = 13,
    kD9I1K8uC8u = 14,
    kD9I3K8uC8u = 15,
    // Granny 2.7's (Evil Under the Sun's files).
    kD3I1K32fC32f = 16,
    kD3I1K16uC16u = 17,
    kD3I1K8uC8u = 18,
};
/** The format's name ("D4nK8uC7u"), or "" past the table. */
const char *curveFormatName(uint8_t format);

/**
 * A compressed curve's data as the file stores it. Each format uses some
 * of these members.
 */
struct CurveData {
    uint8_t format = 0;
    uint8_t degree = 0;
    int dimension = 0; // DaIdentity
    // D4n*: ScaleOffsetTableEntries; D3K*, D3I1K*: OneOverKnotScaleTrunc.
    uint16_t packed = 0;
    float oneOverKnotScale = 0; // D4n*
    // D3K*, D3I1K*
    float controlScales[3] = {0, 0, 0};
    float controlOffsets[3] = {0, 0, 0};
    std::vector<float> knots;    // DaK32fC32f
    std::vector<float> controls; // DaK32fC32f, DaConstant32f, D3Constant32f, D4Constant32f
    // D4n*, D3K* and D3I1K*: the knots, then the controls (8- or 16-bit
    // values).
    std::vector<uint16_t> knotsControls;
};

/**
 * Reads a curve (a Curve2 object: PositionCurve...) whose CurveData is
 * one of the formats expandCurve() knows; fails on any other.
 */
Error readCurveData(const Gr2File &file, const Gr2Object &curve, CurveData &out);

/**
 * A curve's knots and controls, as GrannyCurveExtractKnotValues gives
 * them: an identity curve is `identity` at one knot (time 0), a constant
 * one its value at one knot.
 */
Error expandCurve(const CurveData &data, const std::vector<float> &identity, Curve &out,
                  GrannyVersion version = GrannyVersion::k26);

} // namespace reluva::awe
