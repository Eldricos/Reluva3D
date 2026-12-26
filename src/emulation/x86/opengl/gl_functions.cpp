// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// OpenGL's functions that a display list can hold: their arguments read
// from the program, and made commands.

#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/gl_words.h"
#include "emulation/x86/opengl/library.h"

#include <algorithm>
#include <cstring>

namespace reluva::x86 {

namespace gl {

namespace {

// The types a function's name ends with, and how many words of the stack
// each takes.
struct Suffix {
    const char *name;
    uint32_t type;
};
constexpr Suffix kSuffixes[] = {{"b", kByte},           {"s", kShort},       {"i", kInt},
                                {"f", kFloat},          {"d", kDouble},      {"ub", kUnsignedByte},
                                {"us", kUnsignedShort}, {"ui", kUnsignedInt}};

// An argument on the stack as a number: narrower types fill a word, whose
// upper part is whatever it was.
double argument(const Arguments &a, uint32_t type, int at) {
    switch (type) {
    case kByte:
        return int8_t(a.u(at));
    case kUnsignedByte:
        return uint8_t(a.u(at));
    case kShort:
        return int16_t(a.u(at));
    case kUnsignedShort:
        return uint16_t(a.u(at));
    case kInt:
        return a.i(at);
    case kUnsignedInt:
        return a.u(at);
    case kFloat:
        return double(a.f(at));
    default:
        return double(a.d(at));
    }
}

uint32_t swapped(uint32_t v, uint32_t bytes) {
    return bytes == 2 ? (v & 0xff) << 8 | (v >> 8 & 0xff) : v << 24 | (v & 0xff00) << 8 | (v >> 8 & 0xff00) | v >> 24;
}

// How a rectangle is laid out in the program's memory.
struct Placed {
    PixelLayout layout;
    uint32_t start = 0;
    uint32_t stride = 0;
    uint64_t reach = 0; // from the start to its last row's end; more than there is, if it can't be
};
Placed placed(const PixelStore &store, uint32_t format, uint32_t type, int width, int height, uint32_t pointer) {
    Placed p;
    p.layout = pixelLayout(format, type, width);
    const uint32_t row = pixelLayout(format, type, store.rowLength > 0 ? store.rowLength : width).rowBytes;
    const auto alignment = uint32_t(store.alignment);
    p.stride = (row + alignment - 1) / alignment * alignment;
    const uint64_t start = pointer + uint64_t(uint32_t(store.skipRows)) * p.stride +
                           uint64_t(uint32_t(store.skipPixels)) * p.layout.groupBytes;
    p.start = uint32_t(start);
    p.reach =
        start > UINT32_MAX ? UINT32_MAX : uint64_t(p.stride) * uint32_t(std::max(height, 1) - 1) + p.layout.rowBytes;
    return p;
}
uint32_t elementBytes(const PixelLayout &l, uint32_t type) {
    return typeSize(type) ? typeSize(type) : l.groupBytes;
}

} // namespace

void appendPixels(std::vector<uint32_t> &words, Cpu &cpu, const PixelStore &store, uint32_t format, uint32_t type,
                  int width, int height, uint32_t pointer) {
    const Placed p = placed(store, format, type, width, height, pointer);
    const size_t size = size_t(p.layout.rowBytes) * size_t(std::max(height, 0));
    const size_t header = words.size();
    if (!pointer || !p.layout.components || width <= 0 || height <= 0 || !cpu.valid(p.start, p.reach)) {
        words.push_back(0);
        return;
    }
    words.resize(header + 1 + (size + 3) / 4);
    words[header] = uint32_t(size);
    auto *to = reinterpret_cast<uint8_t *>(&words[header + 1]);
    const uint8_t *memory = cpu.bytes();
    const uint32_t each = elementBytes(p.layout, type);
    for (int y = 0; y < height; ++y, to += p.layout.rowBytes) {
        const uint8_t *from = memory + p.start + size_t(y) * p.stride;
        if (type == kBitmap) {
            for (int x = 0; x < width; ++x) {
                const int bit = x + store.skipPixels;
                const int shift = store.lsbFirst ? bit % 8 : 7 - bit % 8;
                if (from[bit / 8] >> shift & 1)
                    to[x / 8] |= uint8_t(0x80 >> x % 8);
            }
            continue;
        }
        std::memcpy(to, from, p.layout.rowBytes);
        if (store.swapBytes && each > 1)
            for (uint32_t at = 0; at < p.layout.rowBytes; at += each) {
                uint32_t v = 0;
                std::memcpy(&v, to + at, each);
                v = swapped(v, each);
                std::memcpy(to + at, &v, each);
            }
    }
}

void storePixels(Cpu &cpu, const PixelStore &store, uint32_t format, uint32_t type, int width, int height,
                 const std::vector<uint8_t> &pixels, uint32_t pointer) {
    const Placed p = placed(store, format, type, width, height, pointer);
    if (width <= 0 || height <= 0 || pixels.size() < size_t(p.layout.rowBytes) * size_t(height))
        return;
    if (!cpu.valid(p.start, p.reach))
        return;
    uint8_t *memory = cpu.pixels();
    const uint8_t *from = pixels.data();
    const uint32_t each = elementBytes(p.layout, type);
    for (int y = 0; y < height; ++y, from += p.layout.rowBytes) {
        uint8_t *to = memory + p.start + size_t(y) * p.stride;
        if (type == kBitmap) {
            for (int x = 0; x < width; ++x) {
                const int bit = x + store.skipPixels;
                const auto mask = uint8_t(1 << (store.lsbFirst ? bit % 8 : 7 - bit % 8));
                const bool set = (from[x / 8] >> (7 - x % 8) & 1) != 0;
                to[bit / 8] = uint8_t(set ? to[bit / 8] | mask : to[bit / 8] & ~mask);
            }
            continue;
        }
        std::memcpy(to, from, p.layout.rowBytes);
        if (store.swapBytes && each > 1)
            for (uint32_t at = 0; at < p.layout.rowBytes; at += each) {
                uint32_t v = 0;
                std::memcpy(&v, to + at, each);
                v = swapped(v, each);
                std::memcpy(to + at, &v, each);
            }
    }
    cpu.noteWrite(p.start, uint32_t(p.reach));
}

ParameterShape shapeOf(uint32_t name) {
    switch (name) {
    case kAmbient:
    case kDiffuse:
    case kSpecular:
    case kEmission:
    case kAmbientAndDiffuse:
    case kFogColor:
    case kLightModelAmbient:
    case kTextureEnvColor:
    case kTextureBorderColor:
        return {4, true};
    case kPosition:
    case kObjectPlane:
    case kEyePlane:
        return {4, false};
    case kSpotDirection:
    case kColorIndexes:
    case kDistanceAttenuation:
        return {3, false};
    default:
        return {};
    }
}

} // namespace gl

using gl::Arguments;
using gl::Context;
using gl::Op;
using gl::wordOf;

void OpenGl::State::provideDrawing() {
    // A function whose arguments are words a command takes as they are.
    const auto plain = [this](const char *name, int words, Op op) {
        add(name, words, [words, op](Context &x, const Arguments &a) {
            uint32_t w[16];
            for (int i = 0; i < words; ++i)
                w[i] = a.u(i);
            x.issue(op, std::span(w, size_t(words)));
            return 0u;
        });
    };
    plain("glBegin", 1, Op::kBegin);
    plain("glEnd", 0, Op::kEnd);
    plain("glEvalCoord1f", 1, Op::kEvalCoord1);
    plain("glEvalCoord2f", 2, Op::kEvalCoord2);
    plain("glEvalPoint1", 1, Op::kEvalPoint1);
    plain("glEvalPoint2", 2, Op::kEvalPoint2);
    plain("glEvalMesh1", 3, Op::kEvalMesh1);
    plain("glEvalMesh2", 5, Op::kEvalMesh2);
    plain("glMapGrid1f", 3, Op::kMapGrid1);
    plain("glMapGrid2f", 6, Op::kMapGrid2);
    plain("glCallList", 1, Op::kCallList);
    plain("glListBase", 1, Op::kListBase);
    plain("glEnable", 1, Op::kEnable);
    plain("glDisable", 1, Op::kDisable);
    plain("glMatrixMode", 1, Op::kMatrixMode);
    plain("glPushMatrix", 0, Op::kPushMatrix);
    plain("glPopMatrix", 0, Op::kPopMatrix);
    plain("glRotatef", 4, Op::kRotate);
    plain("glScalef", 3, Op::kScale);
    plain("glTranslatef", 3, Op::kTranslate);
    plain("glColorMaterial", 2, Op::kColorMaterial);
    plain("glShadeModel", 1, Op::kShadeModel);
    plain("glFrontFace", 1, Op::kFrontFace);
    plain("glCullFace", 1, Op::kCullFace);
    plain("glPolygonMode", 2, Op::kPolygonMode);
    plain("glPolygonOffset", 2, Op::kPolygonOffset);
    plain("glLineWidth", 1, Op::kLineWidth);
    plain("glLineStipple", 2, Op::kLineStipple);
    plain("glPointSize", 1, Op::kPointSize);
    plain("glBindTexture", 2, Op::kBindTexture);
    plain("glCopyTexImage2D", 8, Op::kCopyTexImage);
    plain("glCopyTexSubImage2D", 8, Op::kCopyTexSubImage);
    plain("glAlphaFunc", 2, Op::kAlphaFunc);
    plain("glBlendFunc", 2, Op::kBlendFunc);
    plain("glLogicOp", 1, Op::kLogicOp);
    plain("glIndexMask", 1, Op::kIndexMask);
    plain("glDepthFunc", 1, Op::kDepthFunc);
    plain("glStencilFunc", 3, Op::kStencilFunc);
    plain("glStencilMask", 1, Op::kStencilMask);
    plain("glStencilOp", 3, Op::kStencilOp);
    plain("glScissor", 4, Op::kScissor);
    plain("glClear", 1, Op::kClear);
    plain("glClearColor", 4, Op::kClearColor);
    plain("glClearStencil", 1, Op::kClearStencil);
    plain("glClearIndex", 1, Op::kClearIndex);
    plain("glClearAccum", 4, Op::kClearAccum);
    plain("glAccum", 2, Op::kAccum);
    plain("glDrawBuffer", 1, Op::kDrawBuffer);
    plain("glReadBuffer", 1, Op::kReadBuffer);
    plain("glPixelZoom", 2, Op::kPixelZoom);
    plain("glPixelTransferf", 2, Op::kPixelTransfer);
    plain("glCopyPixels", 5, Op::kCopyPixels);
    plain("glPushAttrib", 1, Op::kPushAttrib);
    plain("glPopAttrib", 0, Op::kPopAttrib);
    plain("glHint", 2, Op::kHint);
    plain("glInitNames", 0, Op::kInitNames);
    plain("glLoadName", 1, Op::kLoadName);
    plain("glPushName", 1, Op::kPushName);
    plain("glPopName", 0, Op::kPopName);
    plain("glPassThrough", 1, Op::kPassThrough);

    // Functions of numbers, whole or not, of a type, on the stack or at an
    // address; `rest` is what the coordinates not given are.
    struct Numbers {
        const char *name;
        Op op;
        std::vector<int> counts;
        const char *types; // of kSuffixes, by first letters: "bsifd", and U for the unsigned
        bool fraction;     // whole numbers are fractions (colours, normals)
        bool countInName;
    };
    const Numbers families[] = {
        {"glColor", Op::kColor, {3, 4}, "bsifdU", true, true},
        {"glNormal", Op::kNormal, {3}, "bsifd", true, true},
        {"glVertex", Op::kVertex, {2, 3, 4}, "sifd", false, true},
        {"glTexCoord", Op::kTexCoord, {1, 2, 3, 4}, "sifd", false, true},
        {"glRasterPos", Op::kRasterPos, {2, 3, 4}, "sifd", false, true},
        {"glIndex", Op::kIndex, {1}, "sifd1", false, false},
    };
    for (const Numbers &n : families)
        for (const gl::Suffix &s : gl::kSuffixes) {
            const std::string types = n.types;
            const bool wanted = s.name[1] ? types.find('U') != std::string::npos ||
                                                (types.find('1') != std::string::npos && s.type == gl::kUnsignedByte)
                                          : types.find(s.name[0]) != std::string::npos;
            if (!wanted)
                continue;
            for (const int count : n.counts) {
                const std::string name = n.name + (n.countInName ? std::to_string(count) : "") + s.name;
                const int wide = s.type == gl::kDouble ? 2 : 1;
                // The command's words: a texture's unit, then four coordinates.
                const auto send = [op = n.op, count, fraction = n.fraction, type = s.type](Context &x, auto &&value) {
                    uint32_t w[5] = {0, 0, 0, 0, wordOf(1)};
                    const bool texture = op == Op::kTexCoord;
                    if (!texture)
                        w[3] = wordOf(1), w[4] = 0;
                    uint32_t *to = w + (texture ? 1 : 0);
                    for (int i = 0; i < count; ++i) {
                        const double v = value(i);
                        to[i] = wordOf(float(fraction ? gl::fractionOf(type, v) : v));
                    }
                    const size_t words = texture ? 5 : op == Op::kNormal ? 3 : op == Op::kIndex ? 1 : 4;
                    x.issue(op, std::span<const uint32_t>(w, words));
                };
                add(name, count * wide, [send, wide, type = s.type](Context &x, const Arguments &a) {
                    send(x, [&](int i) { return gl::argument(a, type, i * wide); });
                    return 0u;
                });
                add(name + "v", 1, [send, type = s.type](Context &x, const Arguments &a) {
                    send(x, [&](int i) {
                        return gl::readNumber(a.cpu(), type, a.u(0) + uint32_t(i) * gl::typeSize(type));
                    });
                    return 0u;
                });
            }
        }
    add("glEdgeFlag", 1, [](Context &x, const Arguments &a) {
        x.issue(Op::kEdgeFlag, {a.u(0) & 0xff});
        return 0u;
    });
    add("glEdgeFlagv", 1, [](Context &x, const Arguments &a) {
        x.issue(Op::kEdgeFlag, {a.cpu().read8(a.u(0))});
        return 0u;
    });
    for (const gl::Suffix &s : gl::kSuffixes) {
        if (s.type != gl::kShort && s.type != gl::kInt && s.type != gl::kFloat && s.type != gl::kDouble)
            continue;
        const int wide = s.type == gl::kDouble ? 2 : 1;
        const uint32_t type = s.type;
        add(std::string("glRect") + s.name, 4 * wide, [wide, type](Context &x, const Arguments &a) {
            uint32_t w[4];
            for (int i = 0; i < 4; ++i)
                w[i] = wordOf(float(gl::argument(a, type, i * wide)));
            x.issue(Op::kRect, w);
            return 0u;
        });
        add(std::string("glRect") + s.name + "v", 2, [type](Context &x, const Arguments &a) {
            uint32_t w[4];
            for (int i = 0; i < 4; ++i)
                w[i] = wordOf(float(gl::readNumber(a.cpu(), type, a.u(i / 2) + uint32_t(i % 2) * gl::typeSize(type))));
            x.issue(Op::kRect, w);
            return 0u;
        });
    }

    // The same given as doubles: `first` words as they are, then doubles.
    const auto doubles = [this](const char *name, int count, Op op) {
        add(name, 2 * count, [count, op](Context &x, const Arguments &a) {
            uint32_t w[4];
            for (int i = 0; i < count; ++i)
                w[i] = wordOf(a.d(2 * i));
            x.issue(op, std::span<const uint32_t>(w, size_t(count)));
            return 0u;
        });
    };
    doubles("glEvalCoord1d", 1, Op::kEvalCoord1);
    doubles("glEvalCoord2d", 2, Op::kEvalCoord2);
    doubles("glRotated", 4, Op::kRotate);
    doubles("glScaled", 3, Op::kScale);
    doubles("glTranslated", 3, Op::kTranslate);
    doubles("glDepthRange", 2, Op::kDepthRange);
    doubles("glClearDepth", 1, Op::kClearDepth);
    for (const uint32_t type : {gl::kFloat, gl::kDouble}) {
        const std::string t = type == gl::kFloat ? "f" : "d";
        const auto numbers = [type](const Arguments &a, uint32_t at, uint32_t *to, uint32_t count) {
            for (uint32_t i = 0; i < count; ++i)
                to[i] = wordOf(float(gl::readNumber(a.cpu(), type, at + i * gl::typeSize(type))));
        };
        for (const uint32_t count : {1u, 2u})
            add("glEvalCoord" + std::to_string(count) + t + "v", 1, [numbers, count](Context &x, const Arguments &a) {
                uint32_t w[2];
                numbers(a, a.u(0), w, count);
                x.issue(count == 1 ? Op::kEvalCoord1 : Op::kEvalCoord2, std::span<const uint32_t>(w, count));
                return 0u;
            });
        for (const auto &[name, op] : {std::pair("glLoadMatrix", Op::kLoadMatrix), {"glMultMatrix", Op::kMultMatrix}})
            add(name + t, 1, [numbers, op = op](Context &x, const Arguments &a) {
                uint32_t w[16];
                numbers(a, a.u(0), w, 16);
                x.issue(op, w);
                return 0u;
            });
        // glMap1(target, u1, u2, stride, order, points) and
        // glMap2(target, u1, u2, stride, order, v1, v2, stride, order, points)
        const int wide = type == gl::kDouble ? 2 : 1;
        for (const bool two : {false, true})
            add((two ? "glMap2" : "glMap1") + t, two ? 6 + 4 * wide : 4 + 2 * wide,
                [type, wide, two](Context &x, const Arguments &a) {
                    const uint32_t target = a.u(0);
                    const auto number = [&](int at) { return float(gl::argument(a, type, at)); };
                    const int first = 1 + 2 * wide;
                    const int second = first + 2 + 2 * wide;
                    const int strideU = a.i(first);
                    const int orderU = a.i(first + 1);
                    const float u1 = number(1);
                    const float u2 = number(1 + wide);
                    const float v1 = two ? number(first + 2) : 0;
                    const float v2 = two ? number(first + 2 + wide) : 1;
                    const int strideV = two ? a.i(second) : 0;
                    const int orderV = two ? a.i(second + 1) : 1;
                    const uint32_t points = a.u(two ? second + 2 : first + 2);
                    const int n = gl::mapComponents(target);
                    if (!n || (target >= gl::kMap2Color4) != two)
                        return x.error(gl::kInvalidEnum), 0u;
                    if (u1 == u2 || v1 == v2 || orderU < 1 || orderU > gl::kEvaluatorOrder || orderV < 1 ||
                        orderV > gl::kEvaluatorOrder || strideU < n || (two && strideV < n))
                        return x.error(gl::kInvalidValue), 0u;
                    std::vector<uint32_t> w{target,     wordOf(u1), wordOf(u2),      uint32_t(orderU),
                                            wordOf(v1), wordOf(v2), uint32_t(orderV)};
                    for (int i = 0; i < orderU; ++i)
                        for (int j = 0; j < orderV; ++j)
                            for (int c = 0; c < n; ++c)
                                w.push_back(wordOf(float(gl::readNumber(
                                    a.cpu(), type,
                                    points + uint32_t(i * strideU + j * strideV + c) * gl::typeSize(type)))));
                    x.issue(Op::kMap, w);
                    return 0u;
                });
    }
    add("glMapGrid1d", 5, [](Context &x, const Arguments &a) {
        x.issue(Op::kMapGrid1, {a.u(0), wordOf(a.d(1)), wordOf(a.d(3))});
        return 0u;
    });
    add("glMapGrid2d", 10, [](Context &x, const Arguments &a) {
        x.issue(Op::kMapGrid2, {a.u(0), wordOf(a.d(1)), wordOf(a.d(3)), a.u(5), wordOf(a.d(6)), wordOf(a.d(8))});
        return 0u;
    });
    add("glLoadIdentity", 0, [](Context &x, const Arguments &) {
        uint32_t w[16]{};
        for (size_t i = 0; i < 4; ++i)
            w[5 * i] = wordOf(1);
        x.issue(Op::kLoadMatrix, w);
        return 0u;
    });
    // glOrtho and glFrustum(left, right, bottom, top, near, far)
    for (const bool frustum : {false, true})
        add(frustum ? "glFrustum" : "glOrtho", 12, [frustum](Context &x, const Arguments &a) {
            const float l = a.d(0);
            const float r = a.d(2);
            const float b = a.d(4);
            const float t = a.d(6);
            const float n = a.d(8);
            const float f = a.d(10);
            if (l == r || b == t || n == f || (frustum && (n <= 0 || f <= 0)))
                return x.error(gl::kInvalidValue), 0u;
            gl::Matrix m;
            m.m = {};
            if (frustum) {
                m.m[0] = 2 * n / (r - l);
                m.m[5] = 2 * n / (t - b);
                m.m[8] = (r + l) / (r - l);
                m.m[9] = (t + b) / (t - b);
                m.m[10] = -(f + n) / (f - n);
                m.m[11] = -1;
                m.m[14] = -2 * f * n / (f - n);
            } else {
                m.m[0] = 2 / (r - l);
                m.m[5] = 2 / (t - b);
                m.m[10] = -2 / (f - n);
                m.m[12] = -(r + l) / (r - l);
                m.m[13] = -(t + b) / (t - b);
                m.m[14] = -(f + n) / (f - n);
                m.m[15] = 1;
            }
            uint32_t w[16];
            std::transform(m.m.begin(), m.m.end(), w, wordOf);
            x.issue(Op::kMultMatrix, w);
            return 0u;
        });

    // glCallLists(count, type, lists): the last three types are bytes,
    // the highest first.
    add("glCallLists", 3, [](Context &x, const Arguments &a) {
        const uint32_t type = a.u(1);
        if (a.i(0) < 0)
            return x.error(gl::kInvalidValue), 0u;
        if (type < gl::kByte || type > gl::k4Bytes)
            return x.error(gl::kInvalidEnum), 0u;
        const uint32_t bytes = type >= gl::k2Bytes ? type - gl::k2Bytes + 2 : 0;
        std::vector<uint32_t> names;
        for (uint32_t i = 0; i < a.u(0); ++i) {
            if (!bytes) {
                names.push_back(uint32_t(int64_t(gl::readNumber(a.cpu(), type, a.u(2) + i * gl::typeSize(type)))));
                continue;
            }
            uint32_t name = 0;
            for (uint32_t b = 0; b < bytes; ++b)
                name = name << 8 | a.cpu().read8(a.u(2) + i * bytes + b);
            names.push_back(name);
        }
        x.issue(Op::kCallLists, names);
        return 0u;
    });
    add("glClipPlane", 2, [](Context &x, const Arguments &a) {
        uint32_t w[5] = {a.u(0)};
        for (uint32_t i = 0; i < 4; ++i)
            w[1 + i] = wordOf(float(gl::readNumber(a.cpu(), gl::kDouble, a.u(1) + 8 * i)));
        x.issue(Op::kClipPlane, w);
        return 0u;
    });
    add("glPolygonStipple", 1, [](Context &x, const Arguments &a) {
        std::vector<uint32_t> pixels;
        gl::appendPixels(pixels, a.cpu(), x.client.unpack, gl::kColorIndex, gl::kBitmap, 32, 32, a.u(0));
        if (pixels.size() < 33)
            return 0u;
        // A row's leftmost pixel is its highest bit.
        for (uint32_t &w : pixels)
            w = gl::swapped(w, 4);
        x.issue(Op::kPolygonStipple, std::span<const uint32_t>(pixels).subspan(1));
        return 0u;
    });
    // GLboolean arguments: any byte but 0 is true.
    add("glDepthMask", 1, [](Context &x, const Arguments &a) {
        x.issue(Op::kDepthMask, {a.u(0) & 0xff});
        return 0u;
    });
    add("glColorMask", 4, [](Context &x, const Arguments &a) {
        x.issue(Op::kColorMask, {a.u(0) & 0xff, a.u(1) & 0xff, a.u(2) & 0xff, a.u(3) & 0xff});
        return 0u;
    });
    add("glPixelTransferi", 2, [](Context &x, const Arguments &a) {
        x.issue(Op::kPixelTransfer, {a.u(0), wordOf(float(a.i(1)))});
        return 0u;
    });

    // Parameters by name, one or an address of them: Fog, Light and the
    // like, after `before` other arguments.
    struct Parameters {
        const char *name;
        int before;
        Op op;
        bool doubles;
    };
    for (const Parameters &p : {Parameters{"glFog", 0, Op::kFog, false},
                                {"glLightModel", 0, Op::kLightModel, false},
                                {"glLight", 1, Op::kLight, false},
                                {"glMaterial", 1, Op::kMaterial, false},
                                {"glTexEnv", 1, Op::kTexEnv, false},
                                {"glTexParameter", 1, Op::kTexParameter, false},
                                {"glTexGen", 1, Op::kTexGen, true}}) {
        for (const uint32_t type : {gl::kInt, gl::kFloat, gl::kDouble}) {
            if (type == gl::kDouble && !p.doubles)
                continue;
            const std::string name = std::string(p.name) + (type == gl::kInt ? "i" : type == gl::kFloat ? "f" : "d");
            const int before = p.before;
            const Op op = p.op;
            add(name, before + 1 + (type == gl::kDouble ? 2 : 1), [before, op, type](Context &x, const Arguments &a) {
                if (gl::shapeOf(a.u(before)).count != 1)
                    return x.error(gl::kInvalidEnum), 0u;
                uint32_t w[3];
                for (int i = 0; i <= before; ++i)
                    w[i] = a.u(i);
                w[before + 1] = wordOf(float(gl::argument(a, type, before + 1)));
                x.issue(op, std::span<const uint32_t>(w, size_t(before) + 2));
                return 0u;
            });
            add(name + "v", before + 2, [before, op, type](Context &x, const Arguments &a) {
                uint32_t w[6];
                size_t n = 0;
                for (int i = 0; i <= before; ++i)
                    w[n++] = a.u(i);
                const gl::ParameterShape shape = gl::shapeOf(a.u(before));
                for (uint32_t i = 0; i < shape.count; ++i) {
                    const uint32_t at = a.u(before + 1) + i * gl::typeSize(type);
                    const double v = gl::readNumber(a.cpu(), type, at);
                    w[n++] = wordOf(float(shape.color ? gl::fractionOf(type, v) : v));
                }
                x.issue(op, std::span<const uint32_t>(w, n));
                return 0u;
            });
        }
    }

    // Images. Those of 1D textures are 2D ones a row high. Proxies aren't
    // put in lists.
    const auto image = [](Context &x, const Arguments &a, std::vector<uint32_t> w, int width, int height,
                          uint32_t format, uint32_t type, uint32_t pixels) {
        w.push_back(format);
        w.push_back(type);
        gl::appendPixels(w, a.cpu(), x.client.unpack, format, type, width, height, pixels);
        x.issue(w[0] == gl::kProxyTexture1d || w[0] == gl::kProxyTexture2d ? Op::kProxyTexImage : Op::kTexImage, w);
        return 0u;
    };
    add("glTexImage1D", 8, [image](Context &x, const Arguments &a) {
        return image(x, a, {a.u(0), a.u(1), a.u(2), a.u(3), 1, a.u(4)}, a.i(3), 1, a.u(5), a.u(6), a.u(7));
    });
    add("glTexImage2D", 9, [image](Context &x, const Arguments &a) {
        return image(x, a, {a.u(0), a.u(1), a.u(2), a.u(3), a.u(4), a.u(5)}, a.i(3), a.i(4), a.u(6), a.u(7), a.u(8));
    });
    const auto part = [](Context &x, const Arguments &a, std::vector<uint32_t> w, uint32_t pixels) {
        gl::appendPixels(w, a.cpu(), x.client.unpack, w[6], w[7], int(w[4]), int(w[5]), pixels);
        x.issue(Op::kTexSubImage, w);
        return 0u;
    };
    add("glTexSubImage1D", 7, [part](Context &x, const Arguments &a) {
        return part(x, a, {a.u(0), a.u(1), a.u(2), 0, a.u(3), 1, a.u(4), a.u(5)}, a.u(6));
    });
    add("glTexSubImage2D", 9, [part](Context &x, const Arguments &a) {
        return part(x, a, {a.u(0), a.u(1), a.u(2), a.u(3), a.u(4), a.u(5), a.u(6), a.u(7)}, a.u(8));
    });
    add("glCopyTexImage1D", 7, [](Context &x, const Arguments &a) {
        x.issue(Op::kCopyTexImage, {a.u(0), a.u(1), a.u(2), a.u(3), a.u(4), a.u(5), 1, a.u(6)});
        return 0u;
    });
    add("glCopyTexSubImage1D", 6, [](Context &x, const Arguments &a) {
        x.issue(Op::kCopyTexSubImage, {a.u(0), a.u(1), a.u(2), 0, a.u(3), a.u(4), a.u(5), 1});
        return 0u;
    });
    add("glPrioritizeTextures", 3, [](Context &x, const Arguments &a) {
        for (uint32_t i = 0; i < a.u(0) && a.i(0) > 0; ++i)
            x.issue(Op::kPrioritizeTexture, {a.cpu().read32(a.u(1) + 4 * i), a.cpu().read32(a.u(2) + 4 * i)});
        return 0u;
    });
    // glBitmap(width, height, origin x, y, move x, y, bits)
    add("glBitmap", 7, [](Context &x, const Arguments &a) {
        std::vector<uint32_t> w;
        for (int i = 0; i < 6; ++i)
            w.push_back(a.u(i));
        gl::appendPixels(w, a.cpu(), x.client.unpack, gl::kColorIndex, gl::kBitmap, a.i(0), a.i(1), a.u(6));
        x.issue(Op::kBitmap, w);
        return 0u;
    });
    add("glDrawPixels", 5, [](Context &x, const Arguments &a) {
        std::vector<uint32_t> w{a.u(0), a.u(1), a.u(2), a.u(3)};
        gl::appendPixels(w, a.cpu(), x.client.unpack, a.u(2), a.u(3), a.i(0), a.i(1), a.u(4));
        x.issue(Op::kDrawPixels, w);
        return 0u;
    });
    // glPixelMap(map, size, values): the colours' as fractions.
    for (const auto &[suffix, type] :
         {std::pair("fv", gl::kFloat), {"uiv", gl::kUnsignedInt}, {"usv", gl::kUnsignedShort}})
        add(std::string("glPixelMap") + suffix, 3, [type = type](Context &x, const Arguments &a) {
            const int size = a.i(1);
            if (size < 1 || size > gl::kPixelMapSize ||
                (a.u(0) <= gl::kPixelMapIToA && !std::has_single_bit(unsigned(size))))
                return x.error(gl::kInvalidValue), 0u;
            std::vector<uint32_t> w{a.u(0)};
            const bool index = a.u(0) == gl::kPixelMapIToI || a.u(0) == gl::kPixelMapSToS;
            for (uint32_t i = 0; i < uint32_t(size); ++i) {
                const double v = gl::readNumber(a.cpu(), type, a.u(2) + i * gl::typeSize(type));
                w.push_back(wordOf(float(index ? v : gl::fractionOf(type, v))));
            }
            x.issue(Op::kPixelMap, w);
            return 0u;
        });

    // Vertices from arrays.
    add("glArrayElement", 1, [](Context &x, const Arguments &a) {
        x.arrayElement(a.u(0));
        return 0u;
    });
    add("glDrawArrays", 3, [](Context &x, const Arguments &a) {
        if (a.i(2) < 0)
            return x.error(gl::kInvalidValue), 0u;
        std::vector<uint32_t> order(a.u(2));
        for (uint32_t i = 0; i < a.u(2); ++i)
            order[i] = a.u(1) + i;
        x.drawArrays(a.u(0), order);
        return 0u;
    });
    add("glDrawElements", 4, [](Context &x, const Arguments &a) {
        const uint32_t type = a.u(2);
        if (a.i(1) < 0)
            return x.error(gl::kInvalidValue), 0u;
        if (type != gl::kUnsignedByte && type != gl::kUnsignedShort && type != gl::kUnsignedInt)
            return x.error(gl::kInvalidEnum), 0u;
        std::vector<uint32_t> order(a.u(1));
        for (uint32_t i = 0; i < a.u(1); ++i)
            order[i] = type == gl::kUnsignedByte    ? a.cpu().read8(a.u(3) + i)
                       : type == gl::kUnsignedShort ? a.cpu().read16(a.u(3) + 2 * i)
                                                    : a.cpu().read32(a.u(3) + 4 * i);
        x.drawArrays(a.u(0), order);
        return 0u;
    });
}

} // namespace reluva::x86
