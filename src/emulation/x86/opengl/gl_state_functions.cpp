// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// OpenGL's functions a display list can't hold: those that ask, and those
// for what's kept on the program's side.

#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/library.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86 {

namespace gl {

void writeNumbers(Cpu &cpu, Kind kind, uint32_t address, const std::vector<double> &values, bool color) {
    for (size_t i = 0; i < values.size(); ++i) {
        const double v = values[i];
        if (kind == Kind::kDouble) {
            const auto bits = std::bit_cast<uint64_t>(v);
            cpu.write32(address + uint32_t(8 * i), uint32_t(bits));
            cpu.write32(address + uint32_t(8 * i + 4), uint32_t(bits >> 32));
        } else if (kind == Kind::kFloat) {
            cpu.write32(address + uint32_t(4 * i), std::bit_cast<uint32_t>(float(v)));
        } else {
            cpu.write32(address + uint32_t(4 * i),
                        uint32_t(int64_t(std::floor((color ? (v * 4294967295.0 - 1) / 2 : v) + 0.5))));
        }
    }
}

namespace {

using List = std::vector<double>;

List numbers(const Color &c) {
    return {double(c.r), double(c.g), double(c.b), double(c.a)};
}
List numbers(const Vector &v) {
    return {double(v[0]), double(v[1]), double(v[2]), double(v[3])};
}
List one(double v) {
    return {v};
}

// What each of the glGets of a thing's parameters gives; empty for a name
// it hasn't.
List lightValue(const Context &x, uint32_t light, uint32_t name) {
    if (light - kLight0 >= uint32_t(kLights))
        return {};
    const Light &l = x.state.lighting.lights[light - kLight0];
    switch (name) {
    case kAmbient:
        return numbers(l.ambient);
    case kDiffuse:
        return numbers(l.diffuse);
    case kSpecular:
        return numbers(l.specular);
    case kPosition:
        return numbers(l.position);
    case kSpotDirection:
        return {double(l.direction[0]), double(l.direction[1]), double(l.direction[2])};
    case kSpotExponent:
        return one(double(l.exponent));
    case kSpotCutoff:
        return one(double(l.cutoff));
    case kConstantAttenuation:
        return one(double(l.constant));
    case kLinearAttenuation:
        return one(double(l.linear));
    case kQuadraticAttenuation:
        return one(double(l.quadratic));
    default:
        return {};
    }
}

List materialValue(const Context &x, uint32_t face, uint32_t name) {
    if (face != kFront && face != kBack)
        return {};
    const Material &m = x.state.lighting.materials[face == kBack];
    switch (name) {
    case kAmbient:
        return numbers(m.ambient);
    case kDiffuse:
        return numbers(m.diffuse);
    case kSpecular:
        return numbers(m.specular);
    case kEmission:
        return numbers(m.emission);
    case kShininess:
        return one(double(m.shininess));
    case kColorIndexes:
        return {double(m.indexes[0]), double(m.indexes[1]), double(m.indexes[2])};
    default:
        return {};
    }
}

List environmentValue(const Context &x, uint32_t target, uint32_t name) {
    const Unit &u = x.state.texture.units[size_t(x.state.texture.active)];
    if (target != kTextureEnv)
        return {};
    if (name == kTextureEnvMode)
        return one(u.environment);
    if (name == kTextureEnvColor)
        return numbers(u.color);
    if (name == kCombineRgb || name == kCombineAlpha)
        return one((name == kCombineRgb ? u.rgb : u.alpha).mode);
    if (name == kRgbScale || name == kAlphaScale)
        return one(double((name == kRgbScale ? u.rgb : u.alpha).scale));
    if (name >= kSource0Rgb && name <= kSource2Rgb)
        return one(u.rgb.source[name - kSource0Rgb]);
    if (name >= kSource0Alpha && name <= kSource2Alpha)
        return one(u.alpha.source[name - kSource0Alpha]);
    if (name >= kOperand0Rgb && name <= kOperand2Rgb)
        return one(u.rgb.operand[name - kOperand0Rgb]);
    if (name >= kOperand0Alpha && name <= kOperand2Alpha)
        return one(u.alpha.operand[name - kOperand0Alpha]);
    return {};
}

List generateValue(const Context &x, uint32_t coordinate, uint32_t name) {
    if (coordinate < kS || coordinate > kQ)
        return {};
    const TexGen &g = x.state.texture.units[size_t(x.state.texture.active)].generate[coordinate - kS];
    if (name == kTextureGenMode)
        return one(g.mode);
    if (name == kObjectPlane)
        return numbers(g.object);
    return name == kEyePlane ? numbers(g.eye) : List{};
}

List textureValue(Context &x, uint32_t target, uint32_t name) {
    const Texture *t = x.boundTexture(target);
    if (!t)
        return {};
    switch (name) {
    case kTextureMinFilter:
        return one(t->minFilter);
    case kTextureMagFilter:
        return one(t->magFilter);
    case kTextureWrapS:
        return one(t->wrapS);
    case kTextureWrapT:
        return one(t->wrapT);
    case kTextureBorderColor:
        return numbers(t->border);
    case kTexturePriority:
        return one(double(t->priority));
    case kTextureResident:
        return one(1);
    default:
        return {};
    }
}

List levelValue(Context &x, uint32_t target, int level, uint32_t name) {
    if (level < 0 || level >= kTextureLevels)
        return {};
    const TextureImage *l = nullptr;
    if (target == kProxyTexture1d || target == kProxyTexture2d)
        l = &x.proxies[target - kProxyTexture1d][size_t(level)];
    else if (const Texture *t = x.boundTexture(target))
        l = &t->levels[size_t(level)];
    if (!l)
        return {};
    const bool any = l->width > 0;
    const bool colors = any && (l->base == kRgb || l->base == kRgba);
    switch (name) {
    case kTextureWidth:
        return one(l->width + 2 * l->border);
    case kTextureHeight:
        return one(l->height + 2 * (l->height > 1 ? l->border : 0));
    case kTextureBorder:
        return one(l->border);
    case kTextureInternalFormat:
        return one(l->internalFormat);
    case kTextureRedSize:
    case kTextureGreenSize:
    case kTextureBlueSize:
        return one(colors ? 8 : 0);
    case kTextureAlphaSize:
        return one(any && (l->base == kRgba || l->base == kAlpha || l->base == kLuminanceAlpha) ? 8 : 0);
    case kTextureLuminanceSize:
        return one(any && (l->base == kLuminance || l->base == kLuminanceAlpha) ? 8 : 0);
    case kTextureIntensitySize:
        return one(any && l->base == kIntensity ? 8 : 0);
    case kTextureCompressed:
        return one(!l->blocks.empty());
    case kTextureCompressedImageSize:
        return one(double(l->blocks.size()));
    default:
        return {};
    }
}

} // namespace

} // namespace gl

using gl::Arguments;
using gl::Context;
using gl::Kind;

void OpenGl::State::provideState() {
    add("glGetError", 0, [](Context &x, const Arguments &) { return x.inside() ? 0u : x.takeError(); });
    // Drawn so far is only shown by these if it's drawn on the front.
    for (const char *name : {"glFlush", "glFinish"})
        add(name, 0, [this](Context &x, const Arguments &) {
            if (x.refusedInside())
                return 0u;
            x.flush();
            if (const auto d = x.drawable(); d && d->frontDrawn) {
                x.finish();
                show(*d, d->front);
            }
            return 0u;
        });
    add("glNewList", 2, [](Context &x, const Arguments &a) { return x.newList(a.u(0), a.u(1)), 0u; });
    add("glEndList", 0, [](Context &x, const Arguments &) { return x.endList(), 0u; });
    add("glGenLists", 1, [](Context &x, const Arguments &a) { return x.genLists(a.i(0)); });
    add("glDeleteLists", 2, [](Context &x, const Arguments &a) { return x.deleteLists(a.u(0), a.i(1)), 0u; });
    add("glIsList", 1, [](Context &x, const Arguments &a) { return uint32_t(x.shared->lists.count(a.u(0))); });

    add("glGenTextures", 2, [](Context &x, const Arguments &a) {
        if (a.i(0) < 0)
            return x.error(gl::kInvalidValue), 0u;
        for (uint32_t i = 0; i < a.u(0) && !x.refusedInside(); ++i)
            a.cpu().write32(a.u(1) + 4 * i, x.genTexture());
        return 0u;
    });
    add("glDeleteTextures", 2, [](Context &x, const Arguments &a) {
        if (a.i(0) < 0)
            return x.error(gl::kInvalidValue), 0u;
        for (uint32_t i = 0; i < a.u(0) && !x.refusedInside(); ++i)
            x.deleteTexture(a.cpu().read32(a.u(1) + 4 * i));
        return 0u;
    });
    // One generated isn't a texture until it's bound.
    add("glIsTexture", 1, [](Context &x, const Arguments &a) {
        const auto t = x.shared->textures.find(a.u(0));
        return t != x.shared->textures.end() && t->second->target ? 1u : 0u;
    });
    add("glAreTexturesResident", 3, [](Context &x, const Arguments &a) {
        for (uint32_t i = 0; i < a.u(0) && a.i(0) > 0; ++i)
            if (!x.shared->textures.count(a.cpu().read32(a.u(1) + 4 * i)))
                return x.error(gl::kInvalidValue), 0u;
        return 1u; // all of them, which `residences` isn't written for
    });

    add("glRenderMode", 1,
        [](Context &x, const Arguments &a) { return x.refusedInside() ? 0u : x.setRenderMode(a.u(0)); });
    add("glSelectBuffer", 2, [](Context &x, const Arguments &a) { return x.setSelectBuffer(a.u(1), a.u(0)), 0u; });
    add("glFeedbackBuffer", 3,
        [](Context &x, const Arguments &a) { return x.setFeedbackBuffer(a.u(2), a.u(0), a.u(1)), 0u; });

    // Vertex arrays: size, type, stride, pointer, those without a size or
    // a type as they are.
    const auto place = [](Context &x, gl::Array &array, int size, uint32_t type, int stride, uint32_t pointer) {
        if (stride < 0)
            return x.error(gl::kInvalidValue), 0u;
        if (!gl::typeSize(type))
            return x.error(gl::kInvalidEnum), 0u;
        array = {array.enabled, size, type, stride, pointer};
        return 0u;
    };
    add("glVertexPointer", 4, [place](Context &x, const Arguments &a) {
        if (a.i(0) < 2 || a.i(0) > 4)
            return x.error(gl::kInvalidValue), 0u;
        return place(x, x.client.vertex, a.i(0), a.u(1), a.i(2), a.u(3));
    });
    add("glNormalPointer", 3,
        [place](Context &x, const Arguments &a) { return place(x, x.client.normal, 3, a.u(0), a.i(1), a.u(2)); });
    add("glColorPointer", 4, [place](Context &x, const Arguments &a) {
        if (a.i(0) < 3 || a.i(0) > 4)
            return x.error(gl::kInvalidValue), 0u;
        return place(x, x.client.color, a.i(0), a.u(1), a.i(2), a.u(3));
    });
    add("glIndexPointer", 3,
        [place](Context &x, const Arguments &a) { return place(x, x.client.index, 1, a.u(0), a.i(1), a.u(2)); });
    add("glTexCoordPointer", 4, [place](Context &x, const Arguments &a) {
        if (a.i(0) < 1 || a.i(0) > 4)
            return x.error(gl::kInvalidValue), 0u;
        return place(x, x.client.tex[size_t(x.client.activeTexture)], a.i(0), a.u(1), a.i(2), a.u(3));
    });
    add("glEdgeFlagPointer", 2, [place](Context &x, const Arguments &a) {
        return place(x, x.client.edge, 1, gl::kUnsignedByte, a.i(0), a.u(1));
    });
    for (const bool on : {true, false})
        add(on ? "glEnableClientState" : "glDisableClientState", 1, [on](Context &x, const Arguments &a) {
            gl::ClientState &c = x.client;
            switch (a.u(0)) {
            case gl::kVertexArray:
                c.vertex.enabled = on;
                break;
            case gl::kNormalArray:
                c.normal.enabled = on;
                break;
            case gl::kColorArray:
                c.color.enabled = on;
                break;
            case gl::kIndexArray:
                c.index.enabled = on;
                break;
            case gl::kTextureCoordArray:
                c.tex[size_t(c.activeTexture)].enabled = on;
                break;
            case gl::kEdgeFlagArray:
                c.edge.enabled = on;
                break;
            default:
                x.error(gl::kInvalidEnum);
                break;
            }
            return 0u;
        });
    // glInterleavedArrays(format, stride, pointer): the specification's
    // table 2.5, whose colours of 4 bytes are followed by the next at once.
    add("glInterleavedArrays", 3, [](Context &x, const Arguments &a) {
        struct Layout {
            int tex;
            int color; // of floats; -4 for 4 bytes
            bool normal;
            int vertex;
        };
        constexpr Layout kLayouts[] = {{0, 0, false, 2}, {0, 0, false, 3},  {0, -4, false, 2}, {0, -4, false, 3},
                                       {0, 3, false, 3}, {0, 0, true, 3},   {0, 4, true, 3},   {2, 0, false, 3},
                                       {4, 0, false, 4}, {2, -4, false, 3}, {2, 3, false, 3},  {2, 0, true, 3},
                                       {2, 4, true, 3},  {4, 4, true, 4}};
        const uint32_t which = a.u(0) - gl::kV2f;
        if (which >= std::size(kLayouts))
            return x.error(gl::kInvalidEnum), 0u;
        if (a.i(1) < 0)
            return x.error(gl::kInvalidValue), 0u;
        const Layout &l = kLayouts[which];
        const uint32_t colorAt = uint32_t(l.tex) * 4;
        const uint32_t normalAt = colorAt + (l.color < 0 ? 4 : uint32_t(l.color) * 4);
        const uint32_t vertexAt = normalAt + (l.normal ? 12 : 0);
        const int stride = a.i(1) ? a.i(1) : int(vertexAt) + l.vertex * 4;
        const uint32_t p = a.u(2);
        gl::ClientState &c = x.client;
        gl::Array &tex = c.tex[size_t(c.activeTexture)];
        c.edge.enabled = c.index.enabled = tex.enabled = c.color.enabled = c.normal.enabled = false;
        if (l.tex)
            tex = {true, l.tex, gl::kFloat, stride, p};
        if (l.color)
            c.color = {true, std::abs(l.color), l.color < 0 ? gl::kUnsignedByte : gl::kFloat, stride, p + colorAt};
        if (l.normal)
            c.normal = {true, 3, gl::kFloat, stride, p + normalAt};
        c.vertex = {true, l.vertex, gl::kFloat, stride, p + vertexAt};
        return 0u;
    });
    add("glPushClientAttrib", 1, [](Context &x, const Arguments &a) {
        if (x.clientStack.size() >= gl::kAttributeDepth)
            return x.error(gl::kStackOverflow), 0u;
        x.clientStack.push_back({a.u(0), x.client});
        return 0u;
    });
    add("glPopClientAttrib", 0, [](Context &x, const Arguments &) {
        if (x.clientStack.empty())
            return x.error(gl::kStackUnderflow), 0u;
        const auto [mask, old] = x.clientStack.back();
        x.clientStack.pop_back();
        gl::ClientState now = old;
        if (!(mask & gl::kClientPixelStoreBit))
            now.pack = x.client.pack, now.unpack = x.client.unpack;
        if (!(mask & gl::kClientVertexArrayBit)) {
            const gl::PixelStore pack = now.pack;
            const gl::PixelStore unpack = now.unpack;
            now = x.client;
            now.pack = pack, now.unpack = unpack;
        }
        x.client = now;
        return 0u;
    });
    for (const bool whole : {true, false})
        add(whole ? "glPixelStorei" : "glPixelStoref", 2, [whole](Context &x, const Arguments &a) {
            const int v = whole ? a.i(1) : int(std::lround(a.f(1)));
            const uint32_t name = a.u(0);
            const bool unpack = name >= gl::kUnpackSwapBytes && name <= gl::kUnpackAlignment;
            if (!unpack && (name < gl::kPackSwapBytes || name > gl::kPackAlignment))
                return x.error(gl::kInvalidEnum), 0u;
            gl::PixelStore &p = unpack ? x.client.unpack : x.client.pack;
            const uint32_t which = name - (unpack ? gl::kUnpackSwapBytes : gl::kPackSwapBytes);
            if (which >= 2 && (v < 0 || (which == 5 && v != 1 && v != 2 && v != 4 && v != 8)))
                return x.error(gl::kInvalidValue), 0u;
            if (which == 0)
                p.swapBytes = v != 0;
            else if (which == 1)
                p.lsbFirst = v != 0;
            else
                (which == 2 ? p.rowLength : which == 3 ? p.skipRows : which == 4 ? p.skipPixels : p.alignment) = v;
            return 0u;
        });

    // glGet, as each type; booleans are bytes.
    add("glGetBooleanv", 2, [](Context &x, const Arguments &a) {
        const std::vector<double> v = x.get(a.u(0), false);
        if (v.empty())
            x.error(gl::kInvalidEnum);
        for (size_t i = 0; i < v.size(); ++i)
            a.cpu().write8(a.u(1) + uint32_t(i), v[i] != 0);
        return 0u;
    });
    for (const auto &[name, kind] :
         {std::pair("glGetIntegerv", Kind::kInt), {"glGetFloatv", Kind::kFloat}, {"glGetDoublev", Kind::kDouble}})
        add(name, 2, [kind = kind](Context &x, const Arguments &a) {
            const std::vector<double> v = x.get(a.u(0), kind == Kind::kInt);
            if (v.empty())
                x.error(gl::kInvalidEnum);
            gl::writeNumbers(a.cpu(), kind, a.u(1), v);
            return 0u;
        });
    add("glIsEnabled", 1, [](Context &x, const Arguments &a) {
        const auto on = x.isEnabled(a.u(0));
        if (!on)
            x.error(gl::kInvalidEnum);
        return on.value_or(false) ? 1u : 0u;
    });
    add("glGetPointerv", 2, [](Context &x, const Arguments &a) {
        const gl::ClientState &c = x.client;
        uint32_t at = 0;
        switch (a.u(0)) {
        case gl::kVertexArrayPointer:
            at = c.vertex.pointer;
            break;
        case gl::kNormalArrayPointer:
            at = c.normal.pointer;
            break;
        case gl::kColorArrayPointer:
            at = c.color.pointer;
            break;
        case gl::kIndexArrayPointer:
            at = c.index.pointer;
            break;
        case gl::kTextureCoordArrayPointer:
            at = c.tex[size_t(c.activeTexture)].pointer;
            break;
        case gl::kEdgeFlagArrayPointer:
            at = c.edge.pointer;
            break;
        case gl::kSelectionBufferPointer:
        case gl::kFeedbackBufferPointer:
            at = uint32_t(x.get(a.u(0), true)[0]);
            break;
        default:
            return x.error(gl::kInvalidEnum), 0u;
        }
        a.cpu().write32(a.u(1), at);
        return 0u;
    });
    using Ask = std::vector<double> (*)(Context &, uint32_t, uint32_t);
    struct Getter {
        const char *name;
        Ask ask;
        bool doubles;
    };
    for (const Getter &g :
         {Getter{"glGetLight", [](Context &x, uint32_t t, uint32_t n) { return gl::lightValue(x, t, n); }, false},
          {"glGetMaterial", [](Context &x, uint32_t t, uint32_t n) { return gl::materialValue(x, t, n); }, false},
          {"glGetTexEnv", [](Context &x, uint32_t t, uint32_t n) { return gl::environmentValue(x, t, n); }, false},
          {"glGetTexGen", [](Context &x, uint32_t t, uint32_t n) { return gl::generateValue(x, t, n); }, true},
          {"glGetTexParameter", gl::textureValue, false}})
        for (const auto &[suffix, kind] : {std::pair("iv", Kind::kInt), {"fv", Kind::kFloat}, {"dv", Kind::kDouble}}) {
            if (kind == Kind::kDouble && !g.doubles)
                continue;
            add(std::string(g.name) + suffix, 3, [ask = g.ask, kind = kind](Context &x, const Arguments &a) {
                const std::vector<double> v = ask(x, a.u(0), a.u(1));
                if (v.empty())
                    x.error(gl::kInvalidEnum);
                gl::writeNumbers(a.cpu(), kind, a.u(2), v, gl::shapeOf(a.u(1)).color);
                return 0u;
            });
        }
    for (const auto &[suffix, kind] : {std::pair("iv", Kind::kInt), {"fv", Kind::kFloat}})
        add(std::string("glGetTexLevelParameter") + suffix, 4, [kind = kind](Context &x, const Arguments &a) {
            const std::vector<double> v = gl::levelValue(x, a.u(0), a.i(1), a.u(2));
            if (v.empty())
                x.error(gl::kInvalidEnum);
            gl::writeNumbers(a.cpu(), kind, a.u(3), v);
            return 0u;
        });
    add("glGetClipPlane", 2, [](Context &x, const Arguments &a) {
        if (a.u(0) - gl::kClipPlane0 >= uint32_t(gl::kClipPlanes))
            return x.error(gl::kInvalidEnum), 0u;
        gl::writeNumbers(a.cpu(), Kind::kDouble, a.u(1),
                         gl::numbers(x.state.transform.planes[a.u(0) - gl::kClipPlane0]));
        return 0u;
    });
    for (const auto &[suffix, kind] : {std::pair("iv", Kind::kInt), {"fv", Kind::kFloat}, {"dv", Kind::kDouble}})
        add(std::string("glGetMap") + suffix, 3, [kind = kind](Context &x, const Arguments &a) {
            const auto found = x.maps.find(a.u(0));
            const bool two = a.u(0) >= gl::kMap2Color4;
            if (!gl::mapComponents(a.u(0)))
                return x.error(gl::kInvalidEnum), 0u;
            const gl::EvaluatorMap m = found == x.maps.end() ? gl::EvaluatorMap{} : found->second;
            std::vector<double> v;
            if (a.u(1) == gl::kCoeff)
                v.assign(m.points.begin(), m.points.end());
            else if (a.u(1) == gl::kOrder)
                v = two ? std::vector<double>{double(m.orderU), double(m.orderV)} : gl::one(m.orderU);
            else if (a.u(1) == gl::kDomain)
                v = {double(m.u1), double(m.u2)};
            else
                return x.error(gl::kInvalidEnum), 0u;
            if (a.u(1) == gl::kDomain && two)
                v.push_back(double(m.v1)), v.push_back(double(m.v2));
            gl::writeNumbers(a.cpu(), kind, a.u(2), v);
            return 0u;
        });
    for (const auto &[suffix, type] :
         {std::pair("fv", gl::kFloat), {"uiv", gl::kUnsignedInt}, {"usv", gl::kUnsignedShort}})
        add(std::string("glGetPixelMap") + suffix, 2, [type = type](Context &x, const Arguments &a) {
            const uint32_t which = a.u(0) - gl::kPixelMapIToI;
            if (which >= x.pixelMaps.size())
                return x.error(gl::kInvalidEnum), 0u;
            const bool index = which < 2;
            for (uint32_t i = 0; i < x.pixelMaps[which].size(); ++i) {
                const float v = x.pixelMaps[which][i];
                if (type == gl::kFloat)
                    a.cpu().write32(a.u(1) + 4 * i, std::bit_cast<uint32_t>(v));
                else if (type == gl::kUnsignedInt)
                    a.cpu().write32(a.u(1) + 4 * i, uint32_t(double(v) * (index ? 1 : 4294967295.0)));
                else
                    a.cpu().write16(a.u(1) + 2 * i, uint16_t(v * (index ? 1 : 65535)));
            }
            return 0u;
        });
    add("glGetPolygonStipple", 1, [](Context &x, const Arguments &a) {
        std::vector<uint8_t> rows;
        for (const uint32_t row : x.state.stipple)
            for (int shift = 24; shift >= 0; shift -= 8)
                rows.push_back(uint8_t(row >> shift));
        gl::storePixels(a.cpu(), x.client.pack, gl::kColorIndex, gl::kBitmap, 32, 32, rows, a.u(0));
        return 0u;
    });
    // The MiniGL's are its own (3dfxgl.dll's glGetString, 0x10003820), kept
    // apart from the others'.
    add("glGetString", 1, [this](Context &x, const Arguments &a) {
        const uint32_t key = a.u(0) | (x.miniGl ? kMiniGlStrings : 0);
        switch (a.u(0)) {
        case gl::kVendor:
            return text(key, x.miniGl ? "3Dfx Interactive Inc." : "Reluva");
        case gl::kRenderer:
            return text(key, x.miniGl ? "3Dfx Interactive Voodoo(tm)" : "Reluva OpenGL");
        case gl::kVersion:
            return text(key, x.miniGl ? "1.1" : "1.1.0");
        case gl::kExtensions:
            return text(key, x.miniGl ? "3DFX_set_global_palette WGL_EXT_swap_control GL_EXT_paletted_texture "
                                        "GL_EXT_shared_texture_palette"
                                      : gl::extensionNames());
        default:
            return x.error(gl::kInvalidEnum), 0u;
        }
    });

    // glReadPixels(x, y, width, height, format, type, pixels)
    add("glReadPixels", 7, [](Context &x, const Arguments &a) {
        if (x.refusedInside())
            return 0u;
        if (a.i(2) < 0 || a.i(3) < 0)
            return x.error(gl::kInvalidValue), 0u;
        if (!gl::pixelLayout(a.u(4), a.u(5), a.i(2)).components)
            return x.error(gl::kInvalidEnum), 0u;
        if (a.u(4) == gl::kColorIndex)
            return x.error(gl::kInvalidOperation), 0u;
        gl::storePixels(a.cpu(), x.client.pack, a.u(4), a.u(5), a.i(2), a.i(3),
                        x.readPixels(a.i(0), a.i(1), a.i(2), a.i(3), a.u(4), a.u(5)), a.u(6));
        return 0u;
    });
    // glGetTexImage(target, level, format, type, pixels): a luminance or
    // an intensity comes back as red alone.
    add("glGetTexImage", 5, [](Context &x, const Arguments &a) {
        const gl::Texture *t = x.boundTexture(a.u(0));
        if (!t || a.u(2) == gl::kColorIndex || a.u(2) == gl::kStencilIndex || a.u(2) == gl::kDepthComponent)
            return x.error(gl::kInvalidEnum), 0u;
        if (a.i(1) < 0 || a.i(1) >= gl::kTextureLevels)
            return x.error(gl::kInvalidValue), 0u;
        const gl::TextureImage &l = t->levels[a.u(1)];
        if (!gl::pixelLayout(a.u(2), a.u(3), l.width).components)
            return x.error(gl::kInvalidEnum), 0u;
        std::vector<uint32_t> argb = l.argb;
        for (uint32_t &v : argb) {
            if (l.base == gl::kIntensity)
                v |= 0xff000000u;
            if (l.base == gl::kAlpha)
                v &= 0xff000000u;
            else if (l.base == gl::kLuminance || l.base == gl::kLuminanceAlpha || l.base == gl::kIntensity)
                v &= 0xffff0000u;
        }
        argb.resize(size_t(l.width) * size_t(l.height));
        gl::storePixels(a.cpu(), x.client.pack, a.u(2), a.u(3), l.width, l.height,
                        x.packPixels(argb, l.width, l.height, a.u(2), a.u(3)), a.u(4));
        return 0u;
    });
}

} // namespace reluva::x86
