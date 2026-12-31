// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// glGet: the OpenGL 1.1 specification's tables 6.4 to 6.25.

#include "emulation/x86/opengl/context.h"

#include <algorithm>

namespace reluva::x86::gl {

std::vector<double> Context::get(uint32_t name, bool asInteger) {
    using List = std::vector<double>;
    const auto fraction = [&](float v) { return asInteger ? (double(v) * 4294967295.0 - 1) / 2 : double(v); };
    const auto color = [&](const Color &c) { return List{fraction(c.r), fraction(c.g), fraction(c.b), fraction(c.a)}; };
    const auto vector = [](const Vector &v) { return List{double(v[0]), double(v[1]), double(v[2]), double(v[3])}; };
    const auto matrix = [](const Matrix &m) { return List(m.m.begin(), m.m.end()); };
    const Attributes &s = state;
    const auto unit = size_t(s.texture.active);
    const auto coordinates = size_t(client.activeTexture);
    const auto one = [](auto v) { return List{double(v)}; };
    const auto store = [&](const PixelStore &p, uint32_t which) {
        const int values[] = {p.swapBytes, p.lsbFirst, p.rowLength, p.skipRows, p.skipPixels, p.alignment};
        return one(values[which]);
    };
    if (const auto enabled = isEnabled(name))
        return one(*enabled);
    if (name >= kPixelMapIToISize && name <= kPixelMapAToASize)
        return one(pixelMaps[name - kPixelMapIToISize].size());
    if (name >= kUnpackSwapBytes && name <= kUnpackAlignment)
        return store(client.unpack, name - kUnpackSwapBytes);
    if (name >= kPackSwapBytes && name <= kPackAlignment)
        return store(client.pack, name - kPackSwapBytes);
    if (name >= kPerspectiveCorrectionHint && name <= kFogHint)
        return one(s.hints[name - kPerspectiveCorrectionHint]);
    if (name >= kGreenScale && name <= kAlphaBias) {
        const uint32_t at = name - kGreenScale;
        return one((at % 2 ? s.pixel.bias : s.pixel.scale)[1 + at / 2]);
    }
    switch (name) {
    case kCurrentColor:
        return color(s.current.color);
    case kCurrentIndex:
        return one(s.current.index);
    case kCurrentNormal:
        return {fraction(s.current.normal[0]), fraction(s.current.normal[1]), fraction(s.current.normal[2])};
    case kCurrentTextureCoords:
        return vector(s.current.tex[unit]);
    case kCurrentRasterPosition:
        return vector(s.current.raster);
    case kCurrentRasterDistance:
        return one(s.current.rasterDistance);
    case kCurrentRasterColor:
        return color(s.current.rasterColor);
    case kCurrentRasterIndex:
        return one(s.current.rasterIndex);
    case kCurrentRasterTextureCoords:
        return vector(s.current.rasterTex[unit]);
    case kCurrentRasterPositionValid:
        return one(s.current.rasterValid);
    case kEdgeFlag:
        return one(s.current.edge);

    case kVertexArraySize:
        return one(client.vertex.size);
    case kVertexArrayType:
        return one(client.vertex.type);
    case kVertexArrayStride:
        return one(client.vertex.stride);
    case kNormalArrayType:
        return one(client.normal.type);
    case kNormalArrayStride:
        return one(client.normal.stride);
    case kColorArraySize:
        return one(client.color.size);
    case kColorArrayType:
        return one(client.color.type);
    case kColorArrayStride:
        return one(client.color.stride);
    case kIndexArrayType:
        return one(client.index.type);
    case kIndexArrayStride:
        return one(client.index.stride);
    case kTextureCoordArraySize:
        return one(client.tex[coordinates].size);
    case kTextureCoordArrayType:
        return one(client.tex[coordinates].type);
    case kTextureCoordArrayStride:
        return one(client.tex[coordinates].stride);
    case kEdgeFlagArrayStride:
        return one(client.edge.stride);

    case kModelviewMatrix:
        return matrix(modelview());
    case kProjectionMatrix:
        return matrix(projection());
    case kTextureMatrix:
        return matrix(_textureMatrix[unit].back());
    case kViewport:
        return {double(s.viewport.x), double(s.viewport.y), double(s.viewport.width), double(s.viewport.height)};
    case kDepthRange:
        return {fraction(s.viewport.near), fraction(s.viewport.far)};
    case kModelviewStackDepth:
        return one(_modelview.size());
    case kProjectionStackDepth:
        return one(_projection.size());
    case kTextureStackDepth:
        return one(_textureMatrix[unit].size());
    case kMatrixMode:
        return one(s.transform.mode);

    case kFogColor:
        return color(s.fog.color);
    case kFogIndex:
        return one(s.fog.index);
    case kFogDensity:
        return one(s.fog.density);
    case kFogStart:
        return one(s.fog.start);
    case kFogEnd:
        return one(s.fog.end);
    case kFogMode:
        return one(s.fog.mode);
    case kShadeModel:
        return one(s.lighting.shade);
    case kColorMaterialParameter:
        return one(s.lighting.colorMode);
    case kColorMaterialFace:
        return one(s.lighting.colorFace);
    case kLightModelAmbient:
        return color(s.lighting.ambient);
    case kLightModelLocalViewer:
        return one(s.lighting.localViewer);
    case kLightModelTwoSide:
        return one(s.lighting.twoSided);
    case kLightModelColorControl:
        return one(s.lighting.separateSpecular ? kSeparateSpecularColor : kSingleColor);

    case kPointSize:
        return one(s.point.size);
    case kPointSizeMin:
        return one(s.point.least);
    case kPointSizeMax:
        return one(s.point.most);
    case kPointFadeThresholdSize:
        return one(s.point.fade);
    case kDistanceAttenuation:
        return List(s.point.attenuation.begin(), s.point.attenuation.end());
    case kLineWidth:
        return one(s.line.width);
    case kLineStipplePattern:
        return one(s.line.pattern);
    case kLineStippleRepeat:
        return one(s.line.factor);
    case kCullFaceMode:
        return one(s.polygon.cull);
    case kFrontFace:
        return one(s.polygon.front);
    case kPolygonMode:
        return {double(s.polygon.mode[0]), double(s.polygon.mode[1])};
    case kPolygonOffsetFactor:
        return one(s.polygon.factor);
    case kPolygonOffsetUnits:
        return one(s.polygon.units);

    case kTextureBinding1d:
        return one(s.texture.units[unit].name1d);
    case kTextureBinding2d:
        return one(s.texture.units[unit].name2d);
    case kActiveTexture:
        return one(kTexture0 + uint32_t(unit));
    case kClientActiveTexture:
        return one(kTexture0 + uint32_t(coordinates));
    case kMaxTextureUnits:
        return one(kUnits);
    case kTextureCompressionHint:
        return one(s.hints[5]);
    case kNumCompressedTextureFormats:
        return one(4);
    case kCompressedTextureFormats:
        return {double(kCompressedRgbS3tcDxt1), double(kCompressedRgbaS3tcDxt1), double(kCompressedRgbaS3tcDxt3),
                double(kCompressedRgbaS3tcDxt5)};

    case kScissorBox:
        return {double(s.scissor.x), double(s.scissor.y), double(s.scissor.width), double(s.scissor.height)};
    case kAlphaTestFunc:
        return one(s.color.alphaFunc);
    case kAlphaTestRef:
        return {fraction(s.color.alphaRef)};
    case kStencilFunc:
        return one(s.stencil.func);
    case kStencilValueMask:
        return one(s.stencil.read);
    case kStencilRef:
        return one(s.stencil.ref);
    case kStencilFail:
        return one(s.stencil.fail);
    case kStencilPassDepthFail:
        return one(s.stencil.depthFail);
    case kStencilPassDepthPass:
        return one(s.stencil.pass);
    case kStencilWritemask:
        return one(s.stencil.write);
    case kStencilClearValue:
        return one(s.stencil.clear);
    case kDepthFunc:
        return one(s.depth.func);
    case kDepthWritemask:
        return one(s.depth.mask);
    case kDepthClearValue:
        return {fraction(s.depth.clear)};
    case kBlendSrc:
        return one(s.color.source);
    case kBlendDst:
        return one(s.color.destination);
    case kLogicOpMode:
        return one(s.color.logicOp);
    case kDrawBuffer:
        return one(s.color.drawBuffer);
    case kIndexWritemask:
        return one(s.color.indexMask);
    case kColorWritemask:
        return {double(s.color.mask[0]), double(s.color.mask[1]), double(s.color.mask[2]), double(s.color.mask[3])};
    case kColorClearValue:
        return color(s.color.clear);
    case kIndexClearValue:
        return one(s.color.indexClear);
    case kAccumClearValue:
        return color(s.accumClear);

    case kMapColor:
        return one(s.pixel.mapColor);
    case kMapStencil:
        return one(s.pixel.mapStencil);
    case kIndexShift:
        return one(s.pixel.indexShift);
    case kIndexOffset:
        return one(s.pixel.indexOffset);
    case kRedScale:
        return one(s.pixel.scale[0]);
    case kRedBias:
        return one(s.pixel.bias[0]);
    case kDepthScale:
        return one(s.pixel.depthScale);
    case kDepthBias:
        return one(s.pixel.depthBias);
    case kZoomX:
        return one(s.pixel.zoomX);
    case kZoomY:
        return one(s.pixel.zoomY);
    case kReadBuffer:
        return one(s.pixel.readBuffer);

    case kMap1GridDomain:
        return List(s.evaluators.domain1.begin(), s.evaluators.domain1.end());
    case kMap2GridDomain:
        return List(s.evaluators.domain2.begin(), s.evaluators.domain2.end());
    case kMap1GridSegments:
        return one(s.evaluators.segments1);
    case kMap2GridSegments:
        return {double(s.evaluators.segments2[0]), double(s.evaluators.segments2[1])};

    case kListBase:
        return one(s.listBase);
    case kListIndex:
        return one(_list ? _listName : 0);
    case kListMode:
        return one(!_list ? 0 : _executing ? kCompileAndExecute : kCompile);
    case kAttribStackDepth:
        return one(_attributeStack.size());
    case kClientAttribStackDepth:
        return one(clientStack.size());
    case kNameStackDepth:
        return one(_names.size());
    case kRenderMode:
        return one(_renderMode);
    case kSelectionBufferSize:
        return one(_select.size);
    case kFeedbackBufferSize:
        return one(_feedback.size);
    case kFeedbackBufferType:
        return one(_feedbackType);
    case kSelectionBufferPointer:
        return one(_select.address);
    case kFeedbackBufferPointer:
        return one(_feedback.address);

    case kMaxListNesting:
        return one(kListDepth);
    case kMaxAttribStackDepth:
    case kMaxClientAttribStackDepth:
        return one(kAttributeDepth);
    case kMaxModelviewStackDepth:
        return one(kMatrixDepth);
    case kMaxProjectionStackDepth:
    case kMaxTextureStackDepth:
        return one(kSmallMatrixDepth);
    case kMaxNameStackDepth:
        return one(kNameDepth);
    case kMaxLights:
        return one(kLights);
    case kMaxClipPlanes:
        return one(kClipPlanes);
    case kMaxTextureSize:
        return one(largestTexture());
    case kMaxPixelMapTable:
        return one(kPixelMapSize);
    case kMaxEvalOrder:
        return one(kEvaluatorOrder);
    case kMaxViewportDims:
        return {4096, 4096};
    case kArrayElementLockFirst:
        return one(client.lockFirst);
    case kArrayElementLockCount:
        return one(client.lockCount);
    case kMaxElementsVertices:
    case kMaxElementsIndices:
        return one(65536);
    case kSubpixelBits:
        return one(4);
    case kPointSizeRange:
    case kLineWidthRange:
        return {1, 64};
    case kPointSizeGranularity:
    case kLineWidthGranularity:
        return one(1);

    // The MiniGL's window has a Voodoo's 5:6:5 and 16 bits of depth, and no stencil.
    case kRedBits:
    case kBlueBits:
        return one(_drawable && _drawable->miniGl ? 5 : 8);
    case kGreenBits:
        return one(_drawable && _drawable->miniGl ? 6 : 8);
    case kStencilBits:
        return one(_drawable && _drawable->miniGl ? 0 : 8);
    case kDepthBits:
        return one(_drawable && _drawable->miniGl ? 16 : 24);
    case kAccumRedBits:
    case kAccumGreenBits:
    case kAccumBlueBits:
    case kAccumAlphaBits:
        return one(16);
    case kAlphaBits:
    case kIndexBits:
    case kAuxBuffers:
    case kStereo:
    case kIndexMode:
        return one(0);
    case kRgbaMode:
        return one(1);
    case kDoublebuffer:
        return one(_drawable && _drawable->doubled);
    default:
        return {};
    }
}

} // namespace reluva::x86::gl
