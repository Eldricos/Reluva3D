// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// OpenGL 1.1's tokens as a program passes them (docs/common/graphics/opengl.md):
// the numbers are the interface's, from the OpenGL 1.1 specification's
// tables and the headers that publish them; the names are the tokens'
// own in Reluva's style (GL_TEXTURE_2D is kTexture2d).

#include <cstdint>

namespace reluva::gl {

/** glGetError's codes. */
enum Error : uint32_t {
    kNoError = 0,
    kInvalidEnum = 0x0500,
    kInvalidValue = 0x0501,
    kInvalidOperation = 0x0502,
    kStackOverflow = 0x0503,
    kStackUnderflow = 0x0504,
    kOutOfMemory = 0x0505,
};

/** glBegin's primitives. */
enum Primitive : uint32_t {
    kPoints = 0,
    kLines = 1,
    kLineLoop = 2,
    kLineStrip = 3,
    kTriangles = 4,
    kTriangleStrip = 5,
    kTriangleFan = 6,
    kQuads = 7,
    kQuadStrip = 8,
    kPolygon = 9,
};

/** glEnable's capabilities. */
enum Capability : uint32_t {
    kPointSmooth = 0x0b10,
    kLineSmooth = 0x0b20,
    kLineStipple = 0x0b24,
    kCullFace = 0x0b44,
    kLighting = 0x0b50,
    kColorMaterial = 0x0b57,
    kFog = 0x0b60,
    kDepthTest = 0x0b71,
    kStencilTest = 0x0b90,
    kNormalize = 0x0ba1,
    kAlphaTest = 0x0bc0,
    kDither = 0x0bd0,
    kBlend = 0x0be2,
    kScissorTest = 0x0c11,
    kTexture1d = 0x0de0,
    kTexture2d = 0x0de1,
};

/** Comparison functions (glAlphaFunc, glDepthFunc). */
enum Compare : uint32_t {
    kNever = 0x0200,
    kLess = 0x0201,
    kEqual = 0x0202,
    kLequal = 0x0203,
    kGreater = 0x0204,
    kNotequal = 0x0205,
    kGequal = 0x0206,
    kAlways = 0x0207,
};

/** glBlendFunc's factors. */
enum BlendFactor : uint32_t {
    kZero = 0,
    kOne = 1,
    kSrcColor = 0x0300,
    kOneMinusSrcColor = 0x0301,
    kSrcAlpha = 0x0302,
    kOneMinusSrcAlpha = 0x0303,
    kDstAlpha = 0x0304,
    kOneMinusDstAlpha = 0x0305,
    kDstColor = 0x0306,
    kOneMinusDstColor = 0x0307,
    kSrcAlphaSaturate = 0x0308,
};

/** Faces (glCullFace) and windings (glFrontFace). */
enum Face : uint32_t {
    kFront = 0x0404,
    kBack = 0x0405,
    kFrontAndBack = 0x0408,
    kCw = 0x0900,
    kCcw = 0x0901,
};

/** glShadeModel's models. */
enum Shading : uint32_t {
    kFlat = 0x1d00,
    kSmooth = 0x1d01,
};

/** glMatrixMode's matrices. */
enum MatrixMode : uint32_t {
    kModelview = 0x1700,
    kProjection = 0x1701,
    kTexture = 0x1702,
};

/** glClear's buffers, and glPushAttrib's groups. */
enum Bits : uint32_t {
    kCurrentBit = 0x00000001,
    kPointBit = 0x00000002,
    kLineBit = 0x00000004,
    kPolygonBit = 0x00000008,
    kPolygonStippleBit = 0x00000010,
    kPixelModeBit = 0x00000020,
    kLightingBit = 0x00000040,
    kFogBit = 0x00000080,
    kDepthBufferBit = 0x00000100,
    kAccumBufferBit = 0x00000200,
    kStencilBufferBit = 0x00000400,
    kViewportBit = 0x00000800,
    kTransformBit = 0x00001000,
    kEnableBit = 0x00002000,
    kColorBufferBit = 0x00004000,
    kHintBit = 0x00008000,
    kEvalBit = 0x00010000,
    kListBit = 0x00020000,
    kTextureBit = 0x00040000,
    kScissorBit = 0x00080000,
    kAllAttribBits = 0x000fffff,
};

/** Fog's parameters (glFog) and modes. */
enum Fog : uint32_t {
    kFogDensity = 0x0b62,
    kFogStart = 0x0b63,
    kFogEnd = 0x0b64,
    kFogMode = 0x0b65,
    kFogColor = 0x0b66,
    kFogIndex = 0x0b61,
    kExp = 0x0800,
    kExp2 = 0x0801,
    kLinearFog = 0x2601,
};

/** Pixel formats (glDrawPixels, glTexImage2D) and internal formats. */
enum Format : uint32_t {
    kColorIndex = 0x1900,
    kStencilIndex = 0x1901,
    kDepthComponent = 0x1902,
    kRed = 0x1903,
    kGreen = 0x1904,
    kBlue = 0x1905,
    kAlpha = 0x1906,
    kRgb = 0x1907,
    kRgba = 0x1908,
    kLuminance = 0x1909,
    kLuminanceAlpha = 0x190a,
    kIntensity = 0x8049,
    kBgrExt = 0x80e0,
    kBgraExt = 0x80e1,
};

/** Pixel types. */
enum Type : uint32_t {
    kByte = 0x1400,
    kUnsignedByte = 0x1401,
    kShort = 0x1402,
    kUnsignedShort = 0x1403,
    kInt = 0x1404,
    kUnsignedInt = 0x1405,
    kFloat = 0x1406,
    kBitmap = 0x1a00,
};

/** glPixelStore's parameters. */
enum PixelStore : uint32_t {
    kUnpackSwapBytes = 0x0cf0,
    kUnpackLsbFirst = 0x0cf1,
    kUnpackRowLength = 0x0cf2,
    kUnpackSkipRows = 0x0cf3,
    kUnpackSkipPixels = 0x0cf4,
    kUnpackAlignment = 0x0cf5,
    kPackSwapBytes = 0x0d00,
    kPackLsbFirst = 0x0d01,
    kPackRowLength = 0x0d02,
    kPackSkipRows = 0x0d03,
    kPackSkipPixels = 0x0d04,
    kPackAlignment = 0x0d05,
};

/** glPixelMap's maps. */
enum PixelMap : uint32_t {
    kPixelMapIToI = 0x0c70,
    kPixelMapSToS = 0x0c71,
    kPixelMapIToR = 0x0c72,
    kPixelMapIToG = 0x0c73,
    kPixelMapIToB = 0x0c74,
    kPixelMapIToA = 0x0c75,
    kPixelMapRToR = 0x0c76,
    kPixelMapGToG = 0x0c77,
    kPixelMapBToB = 0x0c78,
    kPixelMapAToA = 0x0c79,
};

/** Texturing: glTexParameter's and glTexEnv's names and values. */
enum Texturing : uint32_t {
    kTextureEnv = 0x2300,
    kTextureEnvMode = 0x2200,
    kTextureEnvColor = 0x2201,
    kModulate = 0x2100,
    kDecal = 0x2101,
    kBlendEnv = 0x0be2, // GL_BLEND, as glTexEnv's mode
    kReplace = 0x1e01,
    kTextureMagFilter = 0x2800,
    kTextureMinFilter = 0x2801,
    kTextureWrapS = 0x2802,
    kTextureWrapT = 0x2803,
    kTextureBorderColor = 0x1004,
    kNearest = 0x2600,
    kLinear = 0x2601,
    kNearestMipmapNearest = 0x2700,
    kLinearMipmapNearest = 0x2701,
    kNearestMipmapLinear = 0x2702,
    kLinearMipmapLinear = 0x2703,
    kRepeat = 0x2901,
    kClamp = 0x2900,
};

} // namespace reluva::gl
