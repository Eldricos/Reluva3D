// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/opengl/context.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace reluva::gl {

namespace {

// A component of `bits` widened back to 8 bits, so a stored pixel reads as
// the value its buffer holds.
uint32_t quantise(float v, int bits) {
    if (bits <= 0)
        return 255;
    const int top = (1 << std::min(bits, 8)) - 1;
    const int q = int(std::lround(std::clamp(v, 0.0f, 1.0f) * float(top)));
    return uint32_t(std::lround(float(q) * 255.0f / float(top)));
}

// The group glPushAttrib saves an enable in, besides kEnableBit.
uint32_t enableGroup(uint32_t cap) {
    switch (cap) {
    case kAlphaTest:
    case kBlend:
    case kDither:
        return kColorBufferBit;
    case kFog:
        return kFogBit;
    case kDepthTest:
        return kDepthBufferBit;
    case kTexture1d:
    case kTexture2d:
        return kTextureBit;
    case kCullFace:
        return kPolygonBit;
    case kLighting:
    case kColorMaterial:
        return kLightingBit;
    case kLineSmooth:
    case kLineStipple:
        return kLineBit;
    case kPointSmooth:
        return kPointBit;
    case kScissorTest:
        return kScissorBit;
    case kStencilTest:
        return kStencilBufferBit;
    case kNormalize:
        return kTransformBit;
    default:
        return 0;
    }
}

std::array<float, 16> identity() {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

// The base internal format a texture's internalformat names (the
// specification's tables 3.15 and 3.16); 0 if none.
uint32_t baseFormat(int internalFormat) {
    const auto f = uint32_t(internalFormat);
    if (f == 1 || f == kLuminance || (f >= 0x803f && f <= 0x8042))
        return kLuminance;
    if (f == 2 || f == kLuminanceAlpha || (f >= 0x8043 && f <= 0x8048))
        return kLuminanceAlpha;
    if (f == 3 || f == kRgb || f == 0x2a10 || (f >= 0x804f && f <= 0x8053))
        return kRgb;
    if (f == 4 || f == kRgba || (f >= 0x8055 && f <= 0x805b))
        return kRgba;
    if (f == kAlpha || (f >= 0x803b && f <= 0x803e))
        return kAlpha;
    if (f >= kIntensity && f <= 0x804d)
        return kIntensity;
    return 0;
}

int components(uint32_t format) {
    switch (format) {
    case kColorIndex:
    case kStencilIndex:
    case kDepthComponent:
    case kRed:
    case kGreen:
    case kBlue:
    case kAlpha:
    case kLuminance:
        return 1;
    case kLuminanceAlpha:
        return 2;
    case kRgb:
    case kBgrExt:
        return 3;
    case kRgba:
    case kBgraExt:
        return 4;
    default:
        return 0;
    }
}

int typeSize(uint32_t type) {
    switch (type) {
    case kByte:
    case kUnsignedByte:
        return 1;
    case kShort:
    case kUnsignedShort:
        return 2;
    case kInt:
    case kUnsignedInt:
    case kFloat:
        return 4;
    default:
        return 0;
    }
}

bool isPowerOfTwo(int v) {
    return v > 0 && (v & (v - 1)) == 0;
}

} // namespace

Framebuffer::Framebuffer(BufferFormat format, int width, int height) : _format(format) {
    resize(width, height);
}

void Framebuffer::resize(int width, int height) {
    if (width == _width && height == _height && !_colour[0].empty())
        return;
    _width = std::max(width, 0);
    _height = std::max(height, 0);
    const size_t n = size_t(_width) * size_t(_height);
    const uint32_t black = pack({0, 0, 0, 0});
    _colour[0].assign(n, black);
    _colour[1].assign(_format.doubleBuffer ? n : 0, black);
    _depth.assign(_format.depthBits > 0 ? n : 0, maxDepth());
    _front = 0;
}

void Framebuffer::swap() {
    if (_format.doubleBuffer)
        _front = 1 - _front;
}

uint32_t Framebuffer::pack(const std::array<float, 4> &rgba) const {
    return quantise(rgba[0], _format.redBits) | quantise(rgba[1], _format.greenBits) << 8 |
           quantise(rgba[2], _format.blueBits) << 16 | quantise(rgba[3], _format.alphaBits) << 24;
}

void Framebuffer::setColour(int buffer, int x, int y, const std::array<float, 4> &rgba) {
    _colour[index(buffer)][at(x, y)] = pack(rgba);
}

std::array<float, 4> Framebuffer::colourOf(int buffer, int x, int y) const {
    const uint32_t c = colour(buffer, x, y);
    return {float(c & 0xff) / 255.0f, float(c >> 8 & 0xff) / 255.0f, float(c >> 16 & 0xff) / 255.0f,
            float(c >> 24) / 255.0f};
}

void Framebuffer::clearColour(int buffer, const std::array<float, 4> &rgba) {
    auto &b = _colour[index(buffer)];
    std::fill(b.begin(), b.end(), pack(rgba));
}

void Framebuffer::clearDepth(uint32_t d) {
    std::fill(_depth.begin(), _depth.end(), d);
}

void Framebuffer::present(Surface &out) const {
    out.create(_width, _height, PixelFormat::kRGBA32);
    const auto &front = _colour[index(0)];
    for (int y = 0; y < _height; ++y) {
        uint8_t *row = out.row(_height - 1 - y);
        for (int x = 0; x < _width; ++x) {
            const uint32_t c = front[at(x, y)];
            row[x * 4] = uint8_t(c);
            row[x * 4 + 1] = uint8_t(c >> 8);
            row[x * 4 + 2] = uint8_t(c >> 16);
            row[x * 4 + 3] = 255;
        }
    }
}

Context::Context() : _modelview{identity()}, _projection{identity()}, _textureMatrix{identity()} {
    for (uint32_t cap :
         {kPointSmooth, kLineSmooth, kLineStipple, kCullFace, kLighting, kColorMaterial, kFog, kDepthTest, kStencilTest,
          kNormalize, kAlphaTest, kBlend, kScissorTest, kTexture1d, kTexture2d})
        _state.enabled[cap] = false;
    _state.enabled[kDither] = true; // the only capability on at first
    // Each pixel map starts with one entry, 0.
    for (uint32_t map = kPixelMapIToI; map <= kPixelMapAToA; ++map)
        _pixelMaps[map] = {0.0f};
    _textures[0] = {};
}

void Context::makeCurrent(Framebuffer *fb) {
    _fb = fb;
    if (fb && !_madeCurrent) {
        _madeCurrent = true;
        _state.viewportWidth = fb->width();
        _state.viewportHeight = fb->height();
    }
}

void Context::setError(uint32_t error) {
    if (_error == kNoError)
        _error = error;
}

uint32_t Context::getError() {
    if (_inBegin) {
        setError(kInvalidOperation);
        return kNoError;
    }
    return std::exchange(_error, kNoError);
}

void Context::note(const std::string &what) {
    if (_noted.insert(what).second && log)
        log("OpenGL: " + what);
}

void Context::setEnabled(uint32_t cap, bool on) {
    if (_inBegin)
        return setError(kInvalidOperation);
    auto it = _state.enabled.find(cap);
    if (it == _state.enabled.end())
        return setError(kInvalidEnum);
    it->second = on;
    if (on && (cap == kLighting || cap == kStencilTest || cap == kScissorTest || cap == kLineStipple ||
               cap == kLineSmooth || cap == kPointSmooth || cap == kTexture1d))
        note("glEnable " + std::to_string(cap) + " isn't carried out: drawn as if off");
}

bool Context::isEnabled(uint32_t cap) const {
    auto it = _state.enabled.find(cap);
    return it != _state.enabled.end() && it->second;
}

void Context::begin(uint32_t mode) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (mode > kPolygon)
        return setError(kInvalidEnum);
    _inBegin = true;
    _mode = mode;
    _vertices.clear();
}

void Context::end() {
    if (!_inBegin)
        return setError(kInvalidOperation);
    _inBegin = false;
    assemble();
    _vertices.clear();
}

void Context::vertex(float x, float y, float z, float w) {
    // Outside glBegin a vertex is "undefined"; nothing is drawn.
    if (_inBegin)
        _vertices.push_back(transform({x, y, z, w}));
}

void Context::color(float r, float g, float b, float a) {
    _state.colour = {r, g, b, a};
}

void Context::texCoord(float s, float t, float r, float q) {
    _state.tex = {s, t, r, q};
}

std::vector<Context::Matrix> &Context::stack() {
    switch (_state.matrixMode) {
    case kProjection:
        return _projection;
    case kTexture:
        return _textureMatrix;
    default:
        return _modelview;
    }
}

const std::array<float, 16> &Context::matrix(uint32_t mode) const {
    switch (mode) {
    case kProjection:
        return _projection.back();
    case kTexture:
        return _textureMatrix.back();
    default:
        return _modelview.back();
    }
}

void Context::matrixMode(uint32_t mode) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (mode != kModelview && mode != kProjection && mode != kTexture)
        return setError(kInvalidEnum);
    _state.matrixMode = mode;
}

void Context::loadIdentity() {
    if (_inBegin)
        return setError(kInvalidOperation);
    top() = identity();
}

void Context::loadMatrix(const std::array<float, 16> &m) {
    if (_inBegin)
        return setError(kInvalidOperation);
    top() = m;
}

void Context::multMatrix(const std::array<float, 16> &m) {
    if (_inBegin)
        return setError(kInvalidOperation);
    const Matrix a = top();
    Matrix &c = top();
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            double sum = 0;
            for (int k = 0; k < 4; ++k)
                sum += double(a[k * 4 + row]) * double(m[col * 4 + k]);
            c[col * 4 + row] = float(sum);
        }
}

void Context::pushMatrix() {
    if (_inBegin)
        return setError(kInvalidOperation);
    // The specification's least depths: 32 model-view matrices, 2 of the others.
    const size_t most = _state.matrixMode == kModelview ? 32 : 2;
    if (stack().size() >= most)
        return setError(kStackOverflow);
    stack().push_back(top());
}

void Context::popMatrix() {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (stack().size() <= 1)
        return setError(kStackUnderflow);
    stack().pop_back();
}

void Context::ortho(double left, double right, double bottom, double top, double nearVal, double farVal) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (left == right || bottom == top || nearVal == farVal)
        return setError(kInvalidValue);
    Matrix m{};
    m[0] = float(2 / (right - left));
    m[5] = float(2 / (top - bottom));
    m[10] = float(-2 / (farVal - nearVal));
    m[12] = float(-(right + left) / (right - left));
    m[13] = float(-(top + bottom) / (top - bottom));
    m[14] = float(-(farVal + nearVal) / (farVal - nearVal));
    m[15] = 1;
    multMatrix(m);
}

void Context::frustum(double left, double right, double bottom, double top, double nearVal, double farVal) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (nearVal <= 0 || farVal <= 0 || left == right || bottom == top || nearVal == farVal)
        return setError(kInvalidValue);
    Matrix m{};
    m[0] = float(2 * nearVal / (right - left));
    m[5] = float(2 * nearVal / (top - bottom));
    m[8] = float((right + left) / (right - left));
    m[9] = float((top + bottom) / (top - bottom));
    m[10] = float(-(farVal + nearVal) / (farVal - nearVal));
    m[11] = -1;
    m[14] = float(-2 * farVal * nearVal / (farVal - nearVal));
    multMatrix(m);
}

void Context::translate(float x, float y, float z) {
    Matrix m = identity();
    m[12] = x;
    m[13] = y;
    m[14] = z;
    multMatrix(m);
}

void Context::scale(float x, float y, float z) {
    Matrix m = identity();
    m[0] = x;
    m[5] = y;
    m[10] = z;
    multMatrix(m);
}

void Context::rotate(float degrees, float x, float y, float z) {
    const double len = std::sqrt(double(x) * x + double(y) * y + double(z) * z);
    if (len == 0)
        return multMatrix(identity());
    const double ux = x / len;
    const double uy = y / len;
    const double uz = z / len;
    const double a = double(degrees) * 3.14159265358979323846 / 180.0;
    const double c = std::cos(a);
    const double s = std::sin(a);
    const double t = 1 - c;
    Matrix m = identity();
    m[0] = float(t * ux * ux + c);
    m[1] = float(t * ux * uy + s * uz);
    m[2] = float(t * ux * uz - s * uy);
    m[4] = float(t * ux * uy - s * uz);
    m[5] = float(t * uy * uy + c);
    m[6] = float(t * uy * uz + s * ux);
    m[8] = float(t * ux * uz + s * uy);
    m[9] = float(t * uy * uz - s * ux);
    m[10] = float(t * uz * uz + c);
    multMatrix(m);
}

void Context::viewport(int x, int y, int width, int height) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (width < 0 || height < 0)
        return setError(kInvalidValue);
    // Held to Reluva's largest viewport, 2048 by 2048.
    _state.viewportX = x;
    _state.viewportY = y;
    _state.viewportWidth = std::min(width, 2048);
    _state.viewportHeight = std::min(height, 2048);
}

void Context::depthRange(double nearVal, double farVal) {
    if (_inBegin)
        return setError(kInvalidOperation);
    _state.depthNear = std::clamp(nearVal, 0.0, 1.0);
    _state.depthFar = std::clamp(farVal, 0.0, 1.0);
}

void Context::clearColor(float r, float g, float b, float a) {
    if (_inBegin)
        return setError(kInvalidOperation);
    _state.clearColour = {std::clamp(r, 0.0f, 1.0f), std::clamp(g, 0.0f, 1.0f), std::clamp(b, 0.0f, 1.0f),
                          std::clamp(a, 0.0f, 1.0f)};
}

void Context::clearDepth(double depth) {
    if (_inBegin)
        return setError(kInvalidOperation);
    _state.clearDepth = std::clamp(depth, 0.0, 1.0);
}

void Context::clear(uint32_t mask) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (mask & ~(kColorBufferBit | kDepthBufferBit | kStencilBufferBit | kAccumBufferBit))
        return setError(kInvalidValue);
    if (!_fb)
        return;
    // Into the buffer drawn to: the back one of a double-buffered window.
    if (mask & kColorBufferBit)
        _fb->clearColour(1, _state.clearColour);
    if (mask & kDepthBufferBit)
        _fb->clearDepth(uint32_t(std::lround(_state.clearDepth * double(_fb->maxDepth()))));
}

void Context::shadeModel(uint32_t mode) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (mode != kFlat && mode != kSmooth)
        return setError(kInvalidEnum);
    _state.shadeModel = mode;
}

void Context::blendFunc(uint32_t src, uint32_t dst) {
    if (_inBegin)
        return setError(kInvalidOperation);
    auto valid = [](uint32_t f, bool source) {
        if (f == kZero || f == kOne || (f >= kSrcAlpha && f <= kOneMinusDstAlpha))
            return true;
        if (f == kDstColor || f == kOneMinusDstColor || f == kSrcAlphaSaturate)
            return source;
        return (f == kSrcColor || f == kOneMinusSrcColor) && !source;
    };
    if (!valid(src, true) || !valid(dst, false))
        return setError(kInvalidEnum);
    _state.blendSrc = src;
    _state.blendDst = dst;
}

void Context::alphaFunc(uint32_t func, float ref) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (func < kNever || func > kAlways)
        return setError(kInvalidEnum);
    _state.alphaFunc = func;
    _state.alphaRef = std::clamp(ref, 0.0f, 1.0f);
}

void Context::depthFunc(uint32_t func) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (func < kNever || func > kAlways)
        return setError(kInvalidEnum);
    _state.depthFunc = func;
}

void Context::depthMask(bool write) {
    if (_inBegin)
        return setError(kInvalidOperation);
    _state.depthMask = write;
}

void Context::cullFace(uint32_t face) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (face != kFront && face != kBack && face != kFrontAndBack)
        return setError(kInvalidEnum);
    _state.cullFace = face;
}

void Context::frontFace(uint32_t mode) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (mode != kCw && mode != kCcw)
        return setError(kInvalidEnum);
    _state.frontFace = mode;
}

void Context::lineWidth(float width) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (!(width > 0))
        return setError(kInvalidValue);
    _state.lineWidth = width;
}

void Context::pointSize(float size) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (!(size > 0))
        return setError(kInvalidValue);
    _state.pointSize = size;
}

void Context::fog(uint32_t pname, float value) {
    if (_inBegin)
        return setError(kInvalidOperation);
    switch (pname) {
    case kFogMode: {
        const auto mode = uint32_t(value);
        if (mode != kLinearFog && mode != kExp && mode != kExp2)
            return setError(kInvalidEnum);
        _state.fogMode = mode;
        return;
    }
    case kFogDensity:
        if (value < 0)
            return setError(kInvalidValue);
        _state.fogDensity = value;
        return;
    case kFogStart:
        _state.fogStart = value;
        return;
    case kFogEnd:
        _state.fogEnd = value;
        return;
    case kFogIndex:
        return; // colour index mode's; an RGBA window has no use for it
    default:
        return setError(kInvalidEnum);
    }
}

void Context::fogv(uint32_t pname, const float *values) {
    if (pname != kFogColor)
        return fog(pname, values[0]);
    if (_inBegin)
        return setError(kInvalidOperation);
    for (int i = 0; i < 4; ++i)
        _state.fogColour[size_t(i)] = std::clamp(values[i], 0.0f, 1.0f);
}

void Context::bindTexture(uint32_t target, uint32_t name) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (target != kTexture2d) {
        if (target == kTexture1d)
            note("glBindTexture GL_TEXTURE_1D isn't carried out");
        return setError(kInvalidEnum);
    }
    // A name not used before is made then, as glGenTextures needn't have given it.
    _textures.try_emplace(name);
    _state.texture = name;
}

void Context::deleteTexture(uint32_t name) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (name == 0)
        return;
    _textures.erase(name);
    if (_state.texture == name)
        _state.texture = 0;
}

void Context::texParameter(uint32_t target, uint32_t pname, float value) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (target != kTexture2d)
        return setError(kInvalidEnum);
    TextureObject &t = _textures[_state.texture];
    const auto v = uint32_t(value);
    switch (pname) {
    case kTextureMinFilter:
        if (v != kNearest && v != kLinear && (v < kNearestMipmapNearest || v > kLinearMipmapLinear))
            return setError(kInvalidEnum);
        t.minFilter = v;
        return;
    case kTextureMagFilter:
        if (v != kNearest && v != kLinear)
            return setError(kInvalidEnum);
        t.magFilter = v;
        return;
    case kTextureWrapS:
    case kTextureWrapT:
        if (v != kRepeat && v != kClamp)
            return setError(kInvalidEnum);
        (pname == kTextureWrapS ? t.wrapS : t.wrapT) = v;
        return;
    default:
        return setError(kInvalidEnum);
    }
}

void Context::texEnv(uint32_t target, uint32_t pname, float value) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (target != kTextureEnv || pname != kTextureEnvMode)
        return setError(kInvalidEnum);
    const auto mode = uint32_t(value);
    if (mode != kModulate && mode != kDecal && mode != kBlendEnv && mode != kReplace)
        return setError(kInvalidEnum);
    _state.texEnvMode = mode;
}

bool Context::validFormat(uint32_t format, uint32_t type, const char *function) {
    if (!components(format))
        return setError(kInvalidEnum), false;
    if (type == kBitmap) {
        if (format != kColorIndex && format != kStencilIndex)
            return setError(kInvalidEnum), false;
        note(std::string(function) + " GL_BITMAP isn't carried out");
        return false;
    }
    if (!typeSize(type))
        return setError(kInvalidEnum), false;
    return true;
}

size_t Context::imageBytes(int width, int height, uint32_t format, uint32_t type) const {
    const int n = components(format);
    const int s = typeSize(type);
    if (width <= 0 || height <= 0 || !n || !s)
        return 0;
    const size_t perRow = size_t(_unpack.rowLength > 0 ? _unpack.rowLength : width) * size_t(n);
    const size_t a = size_t(_unpack.alignment);
    // Rows start at multiples of the alignment, when it's more than an element.
    const size_t rowBytes = size_t(s) >= a ? perRow * size_t(s) : (size_t(s) * perRow + a - 1) / a * a;
    return size_t(_unpack.skipRows) * rowBytes + size_t(_unpack.skipPixels) * size_t(n) * size_t(s) +
           size_t(height - 1) * rowBytes + size_t(width) * size_t(n) * size_t(s);
}

bool Context::unpack(int width, int height, uint32_t format, uint32_t type, const uint8_t *pixels,
                     std::vector<Colour> &out, const char *function) {
    const int n = components(format);
    const int s = typeSize(type);
    if (format == kStencilIndex || format == kDepthComponent) {
        note(std::string(function) + " of stencil or depth isn't carried out");
        return false;
    }
    const size_t perRow = size_t(_unpack.rowLength > 0 ? _unpack.rowLength : width) * size_t(n);
    const size_t a = size_t(_unpack.alignment);
    const size_t rowBytes = size_t(s) >= a ? perRow * size_t(s) : (size_t(s) * perRow + a - 1) / a * a;
    const uint8_t *start =
        pixels + size_t(_unpack.skipRows) * rowBytes + size_t(_unpack.skipPixels) * size_t(n) * size_t(s);
    // One element: a 0-1 colour component, or an index as it is.
    auto element = [&](const uint8_t *p, bool index) -> double {
        uint8_t b[4];
        std::memcpy(b, p, size_t(s));
        if (_unpack.swapBytes && s > 1)
            std::reverse(b, b + s);
        switch (type) {
        case kUnsignedByte:
            return index ? b[0] : b[0] / 255.0;
        case kByte:
            return index ? double(int8_t(b[0])) : (2.0 * int8_t(b[0]) + 1) / 255.0;
        case kUnsignedShort: {
            uint16_t v;
            std::memcpy(&v, b, 2);
            return index ? v : v / 65535.0;
        }
        case kShort: {
            int16_t v;
            std::memcpy(&v, b, 2);
            return index ? double(v) : (2.0 * v + 1) / 65535.0;
        }
        case kUnsignedInt: {
            uint32_t v;
            std::memcpy(&v, b, 4);
            return index ? double(v) : v / 4294967295.0;
        }
        case kInt: {
            int32_t v;
            std::memcpy(&v, b, 4);
            return index ? double(v) : (2.0 * v + 1) / 4294967295.0;
        }
        default: {
            float v;
            std::memcpy(&v, b, 4);
            return v;
        }
        }
    };
    out.assign(size_t(width) * size_t(height), Colour{0, 0, 0, 1});
    const auto &mr = _pixelMaps[kPixelMapIToR];
    const auto &mg = _pixelMaps[kPixelMapIToG];
    const auto &mb = _pixelMaps[kPixelMapIToB];
    const auto &ma = _pixelMaps[kPixelMapIToA];
    for (int j = 0; j < height; ++j) {
        const uint8_t *row = start + size_t(j) * rowBytes;
        for (int i = 0; i < width; ++i) {
            const uint8_t *p = row + size_t(i) * size_t(n) * size_t(s);
            Colour &c = out[size_t(j) * size_t(width) + size_t(i)];
            if (format == kColorIndex) {
                // Index shift and offset are 0 here (glPixelTransfer isn't
                // there); an index to RGBA goes through the I_TO maps, each
                // a power of two in size, the index masked to it.
                const auto index = int64_t(std::floor(element(p, true)));
                auto look = [index](const std::vector<float> &m) {
                    return m[size_t(uint64_t(index) & (m.size() - 1))];
                };
                c = {look(mr), look(mg), look(mb), look(ma)};
                continue;
            }
            float v[4];
            for (int k = 0; k < n; ++k)
                v[k] = float(element(p + size_t(k) * size_t(s), false));
            switch (format) {
            case kRed:
                c = {v[0], 0, 0, 1};
                break;
            case kGreen:
                c = {0, v[0], 0, 1};
                break;
            case kBlue:
                c = {0, 0, v[0], 1};
                break;
            case kAlpha:
                c = {0, 0, 0, v[0]};
                break;
            case kLuminance:
                c = {v[0], v[0], v[0], 1};
                break;
            case kLuminanceAlpha:
                c = {v[0], v[0], v[0], v[1]};
                break;
            case kRgb:
                c = {v[0], v[1], v[2], 1};
                break;
            case kBgrExt:
                c = {v[2], v[1], v[0], 1};
                break;
            case kBgraExt:
                c = {v[2], v[1], v[0], v[3]};
                break;
            default:
                c = {v[0], v[1], v[2], v[3]};
                break;
            }
            for (float &x : c)
                x = std::clamp(x, 0.0f, 1.0f);
        }
    }
    return true;
}

void Context::texImage2d(uint32_t target, int level, int internalFormat, int width, int height, int border,
                         uint32_t format, uint32_t type, const uint8_t *pixels, size_t available) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (target != kTexture2d)
        return setError(kInvalidEnum);
    const uint32_t base = baseFormat(internalFormat);
    // Reluva's largest texture is 1024 by 1024, so its levels are 0-10.
    if (level < 0 || level > 10 || !base || (border != 0 && border != 1))
        return setError(kInvalidValue);
    if (!isPowerOfTwo(width - 2 * border) || !isPowerOfTwo(height - 2 * border) || width - 2 * border > 1024 ||
        height - 2 * border > 1024)
        return setError(kInvalidValue);
    if (format == kStencilIndex || format == kDepthComponent)
        return setError(kInvalidEnum);
    if (!validFormat(format, type, "glTexImage2D"))
        return;
    if (border)
        note("glTexImage2D with a border isn't carried out: the border is left out");
    TextureImage image;
    image.width = width - 2 * border;
    image.height = height - 2 * border;
    image.base = base;
    std::vector<Colour> rgba;
    if (pixels && available >= imageBytes(width, height, format, type)) {
        if (!unpack(width, height, format, type, pixels, rgba, "glTexImage2D"))
            return;
    } else {
        if (pixels)
            note("glTexImage2D's pixels aren't all in the program's memory: left undefined");
        rgba.assign(size_t(width) * size_t(height), Colour{0, 0, 0, 1});
    }
    image.texels.resize(size_t(image.width) * size_t(image.height));
    for (int j = 0; j < image.height; ++j)
        for (int i = 0; i < image.width; ++i) {
            const Colour &c = rgba[size_t(j + border) * size_t(width) + size_t(i + border)];
            Colour &t = image.texels[size_t(j) * size_t(image.width) + size_t(i)];
            // Only the base format's components are kept: L is R, I is R.
            switch (base) {
            case kAlpha:
                t = {0, 0, 0, c[3]};
                break;
            case kLuminance:
            case kIntensity:
                t = {c[0], c[0], c[0], base == kIntensity ? c[0] : 1.0f};
                break;
            case kLuminanceAlpha:
                t = {c[0], c[0], c[0], c[3]};
                break;
            case kRgb:
                t = {c[0], c[1], c[2], 1};
                break;
            default:
                t = c;
                break;
            }
        }
    TextureObject &t = _textures[_state.texture];
    if (t.levels.size() <= size_t(level))
        t.levels.resize(size_t(level) + 1);
    t.levels[size_t(level)] = std::move(image);
}

void Context::pixelStore(uint32_t pname, int value) {
    if (_inBegin)
        return setError(kInvalidOperation);
    switch (pname) {
    case kUnpackSwapBytes:
        _unpack.swapBytes = value != 0;
        return;
    case kUnpackLsbFirst:
        _unpack.lsbFirst = value != 0;
        return;
    case kUnpackRowLength:
    case kUnpackSkipRows:
    case kUnpackSkipPixels:
        if (value < 0)
            return setError(kInvalidValue);
        (pname == kUnpackRowLength  ? _unpack.rowLength
         : pname == kUnpackSkipRows ? _unpack.skipRows
                                    : _unpack.skipPixels) = value;
        return;
    case kUnpackAlignment:
        if (value != 1 && value != 2 && value != 4 && value != 8)
            return setError(kInvalidValue);
        _unpack.alignment = value;
        return;
    case kPackAlignment:
        if (value != 1 && value != 2 && value != 4 && value != 8)
            return setError(kInvalidValue);
        return; // for reading pixels back, which isn't carried out
    case kPackSwapBytes:
    case kPackLsbFirst:
    case kPackRowLength:
    case kPackSkipRows:
    case kPackSkipPixels:
        if (value < 0 && pname != kPackSwapBytes && pname != kPackLsbFirst)
            return setError(kInvalidValue);
        return;
    default:
        return setError(kInvalidEnum);
    }
}

void Context::pixelMap(uint32_t map, int size, const float *values) {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (map < kPixelMapIToI || map > kPixelMapAToA)
        return setError(kInvalidEnum);
    // Reluva's largest pixel map has 4096 entries; an index's maps are a
    // power of two in size.
    const bool indexed = map <= kPixelMapIToA;
    if (size < 1 || size > 4096 || (indexed && !isPowerOfTwo(size)))
        return setError(kInvalidValue);
    std::vector<float> &m = _pixelMaps[map];
    m.assign(values, values + size);
    if (map >= kPixelMapIToR)
        for (float &v : m)
            v = std::clamp(v, 0.0f, 1.0f);
}

void Context::pushAttrib(uint32_t mask) {
    if (_inBegin)
        return setError(kInvalidOperation);
    // The specification's least depth.
    if (_attribStack.size() >= 16)
        return setError(kStackOverflow);
    _attribStack.emplace_back(mask, _state);
}

void Context::popAttrib() {
    if (_inBegin)
        return setError(kInvalidOperation);
    if (_attribStack.empty())
        return setError(kStackUnderflow);
    const auto [mask, saved] = std::move(_attribStack.back());
    _attribStack.pop_back();
    State &s = _state;
    for (auto &[cap, on] : s.enabled)
        if (mask & (kEnableBit | enableGroup(cap)))
            on = saved.enabled.at(cap);
    if (mask & kCurrentBit) {
        s.colour = saved.colour;
        s.tex = saved.tex;
        s.raster = saved.raster;
    }
    if (mask & kPointBit)
        s.pointSize = saved.pointSize;
    if (mask & kLineBit)
        s.lineWidth = saved.lineWidth;
    if (mask & kPolygonBit) {
        s.cullFace = saved.cullFace;
        s.frontFace = saved.frontFace;
    }
    if (mask & kLightingBit)
        s.shadeModel = saved.shadeModel;
    if (mask & kFogBit) {
        s.fogMode = saved.fogMode;
        s.fogDensity = saved.fogDensity;
        s.fogStart = saved.fogStart;
        s.fogEnd = saved.fogEnd;
        s.fogColour = saved.fogColour;
    }
    if (mask & kDepthBufferBit) {
        s.depthFunc = saved.depthFunc;
        s.depthMask = saved.depthMask;
        s.clearDepth = saved.clearDepth;
    }
    if (mask & kViewportBit) {
        s.viewportX = saved.viewportX;
        s.viewportY = saved.viewportY;
        s.viewportWidth = saved.viewportWidth;
        s.viewportHeight = saved.viewportHeight;
        s.depthNear = saved.depthNear;
        s.depthFar = saved.depthFar;
    }
    if (mask & kTransformBit)
        s.matrixMode = saved.matrixMode;
    if (mask & kColorBufferBit) {
        s.alphaFunc = saved.alphaFunc;
        s.alphaRef = saved.alphaRef;
        s.blendSrc = saved.blendSrc;
        s.blendDst = saved.blendDst;
        s.clearColour = saved.clearColour;
    }
    if (mask & kTextureBit) {
        s.texture = _textures.count(saved.texture) ? saved.texture : 0;
        s.texEnvMode = saved.texEnvMode;
        s.texEnvColour = saved.texEnvColour;
    }
}

} // namespace reluva::gl
