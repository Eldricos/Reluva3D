// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The extensions' functions, by their specifications in Khronos's
// registry. Programs get them by wglGetProcAddress.

#include "emulation/x86/opengl/gl_memory.h"
#include "emulation/x86/opengl/gl_words.h"
#include "emulation/x86/opengl/library.h"

#include <bit>

namespace reluva::x86 {

std::string gl::extensionNames() {
    std::string all;
    for (const char *name : {"GL_ARB_multitexture",
                             "GL_ARB_point_parameters",
                             "GL_ARB_texture_compression",
                             "GL_ARB_texture_env_add",
                             "GL_ARB_texture_env_combine",
                             "GL_EXT_abgr",
                             "GL_EXT_bgra",
                             "GL_EXT_compiled_vertex_array",
                             "GL_EXT_copy_texture",
                             "GL_EXT_draw_range_elements",
                             "GL_EXT_packed_pixels",
                             "GL_EXT_paletted_texture",
                             "GL_EXT_point_parameters",
                             "GL_EXT_polygon_offset",
                             "GL_EXT_rescale_normal",
                             "GL_EXT_separate_specular_color",
                             "GL_EXT_shared_texture_palette",
                             "GL_EXT_stencil_wrap",
                             "GL_EXT_subtexture",
                             "GL_EXT_texture",
                             "GL_EXT_texture_compression_s3tc",
                             "GL_EXT_texture_edge_clamp",
                             "GL_EXT_texture_env_add",
                             "GL_EXT_texture_env_combine",
                             "GL_EXT_texture_object",
                             "GL_EXT_vertex_array",
                             "GL_SGIS_texture_edge_clamp",
                             "WGL_EXT_extensions_string",
                             "WGL_EXT_swap_control"})
        // A space after each: programs look for a name with it.
        all += std::string(name) + " ";
    return all;
}

using gl::Arguments;
using gl::Context;
using gl::Op;
using gl::wordOf;

void OpenGl::State::provideExtensions() {
    // GL_ARB_multitexture
    add(
        "glActiveTextureARB", 1,
        [](Context &x, const Arguments &a) { return x.issue(Op::kActiveTexture, {a.u(0)}), 0u; }, true);
    add(
        "glClientActiveTextureARB", 1,
        [](Context &x, const Arguments &a) {
            if (a.u(0) - gl::kTexture0 >= uint32_t(gl::kUnits))
                return x.error(gl::kInvalidEnum), 0u;
            x.client.activeTexture = int(a.u(0) - gl::kTexture0);
            return 0u;
        },
        true);
    for (const auto &[suffix, type] :
         {std::pair("s", gl::kShort), {"i", gl::kInt}, {"f", gl::kFloat}, {"d", gl::kDouble}})
        for (int count = 1; count <= 4; ++count) {
            const std::string name = "glMultiTexCoord" + std::to_string(count) + suffix;
            const auto send = [count](Context &x, uint32_t target, auto &&value) {
                uint32_t w[5] = {target - gl::kTexture0, 0, 0, 0, wordOf(1)};
                for (int i = 0; i < count; ++i)
                    w[1 + i] = wordOf(float(value(i)));
                x.issue(Op::kTexCoord, w);
                return 0u;
            };
            const int wide = type == gl::kDouble ? 2 : 1;
            add(
                name + "ARB", 1 + count * wide,
                [send, type = type, wide](Context &x, const Arguments &a) {
                    return send(x, a.u(0), [&](int i) {
                        const int at = 1 + i * wide;
                        return type == gl::kShort ? double(int16_t(a.u(at)))
                               : type == gl::kInt ? double(a.i(at))
                                                  : double(type == gl::kFloat ? a.f(at) : a.d(at));
                    });
                },
                true);
            add(
                name + "vARB", 2,
                [send, type = type](Context &x, const Arguments &a) {
                    return send(x, a.u(0), [&](int i) {
                        return gl::readNumber(a.cpu(), type, a.u(1) + uint32_t(i) * gl::typeSize(type));
                    });
                },
                true);
        }

    // GL_EXT_compiled_vertex_array: the arrays are read as they're drawn,
    // locked or not.
    add(
        "glLockArraysEXT", 2,
        [](Context &x, const Arguments &a) {
            if (a.i(0) < 0 || a.i(1) <= 0)
                return x.error(gl::kInvalidValue), 0u;
            if (x.client.lockCount)
                return x.error(gl::kInvalidOperation), 0u;
            x.client.lockFirst = a.i(0), x.client.lockCount = a.i(1);
            return 0u;
        },
        true);
    add(
        "glUnlockArraysEXT", 0,
        [](Context &x, const Arguments &) {
            if (!x.client.lockCount)
                return x.error(gl::kInvalidOperation), 0u;
            x.client.lockFirst = x.client.lockCount = 0;
            return 0u;
        },
        true);
    // GL_EXT_draw_range_elements: glDrawElements with the least and the
    // greatest index after the mode.
    add(
        "glDrawRangeElementsEXT", 6,
        [this](Context &x, const Arguments &a) {
            if (a.u(2) < a.u(1))
                return x.error(gl::kInvalidValue), 0u;
            const uint32_t draw = process.provided(gl::kDll, "glDrawElements");
            uint32_t result = 0;
            if (Error e = a.cpu().call(draw, {a.u(0), a.u(3), a.u(4), a.u(5)}, result))
                a.cpu().abort(e.message);
            return 0u;
        },
        true);

    // GL_EXT_point_parameters, and ARB's
    for (const char *suffix : {"EXT", "ARB"}) {
        add(
            std::string("glPointParameterf") + suffix, 2,
            [](Context &x, const Arguments &a) { return x.issue(Op::kPointParameter, {a.u(0), a.u(1)}), 0u; }, true);
        add(
            std::string("glPointParameterfv") + suffix, 2,
            [](Context &x, const Arguments &a) {
                std::vector<uint32_t> w{a.u(0)};
                for (uint32_t i = 0; i < gl::shapeOf(a.u(0)).count; ++i)
                    w.push_back(a.cpu().read32(a.u(1) + 4 * i));
                x.issue(Op::kPointParameter, w);
                return 0u;
            },
            true);
    }

    // GL_EXT_paletted_texture: glColorTableEXT(target, internal format,
    // count, format, type, colours), and part of one from `start`.
    add(
        "glColorTableEXT", 6,
        [](Context &x, const Arguments &a) {
            std::vector<uint32_t> w{a.u(0), a.u(1), a.u(2), a.u(3), a.u(4)};
            gl::appendPixels(w, a.cpu(), x.client.unpack, a.u(3), a.u(4), a.i(2), 1, a.u(5));
            x.issue(Op::kColorTable, w);
            return 0u;
        },
        true);
    add(
        "glColorSubTableEXT", 6,
        [](Context &x, const Arguments &a) {
            std::vector<uint32_t> w{a.u(0), a.u(1), a.u(2), a.u(3), a.u(4)};
            gl::appendPixels(w, a.cpu(), x.client.unpack, a.u(3), a.u(4), a.i(2), 1, a.u(5));
            x.issue(Op::kColorSubTable, w);
            return 0u;
        },
        true);
    const auto tableOf = [](Context &x, uint32_t target) -> const std::vector<uint32_t> * {
        if (target == gl::kSharedTexturePalette)
            return &x.shared->palette;
        const gl::Texture *t = x.boundTexture(target);
        return t ? &t->palette : nullptr;
    };
    add(
        "glGetColorTableEXT", 4,
        [tableOf](Context &x, const Arguments &a) {
            const std::vector<uint32_t> *table = tableOf(x, a.u(0));
            if (!table || !gl::pixelLayout(a.u(1), a.u(2), 1).components)
                return x.error(gl::kInvalidEnum), 0u;
            const int count = int(table->size());
            gl::storePixels(a.cpu(), x.client.pack, a.u(1), a.u(2), count, 1,
                            x.packPixels(*table, count, 1, a.u(1), a.u(2)), a.u(3));
            return 0u;
        },
        true);
    for (const auto &[suffix, kind] : {std::pair("iv", gl::Kind::kInt), {"fv", gl::Kind::kFloat}})
        add(
            std::string("glGetColorTableParameter") + suffix + "EXT", 3,
            [tableOf, kind = kind](Context &x, const Arguments &a) {
                const std::vector<uint32_t> *table = tableOf(x, a.u(0));
                const uint32_t name = a.u(1);
                if (!table || name < gl::kColorTableFormat || name > gl::kColorTableIntensitySize)
                    return x.error(gl::kInvalidEnum), 0u;
                const double value = name == gl::kColorTableFormat                          ? double(gl::kRgba)
                                     : name == gl::kColorTableWidth                         ? double(table->size())
                                     : name < gl::kColorTableRedSize + 4 && !table->empty() ? 8
                                                                                            : 0;
                gl::writeNumbers(a.cpu(), kind, a.u(2), {value});
                return 0u;
            },
            true);

    // GL_ARB_texture_compression: glCompressedTexImage2DARB(target, level,
    // internal format, width, height, border, size, data)
    const auto bytes = [](std::vector<uint32_t> &w, Cpu &c, uint32_t size, uint32_t from) {
        if (!from || !c.valid(from, size))
            return false;
        const size_t at = w.size();
        w.push_back(size);
        w.resize(at + 1 + (size + 3) / 4);
        std::memcpy(&w[at + 1], c.memory().data() + from, size);
        return true;
    };
    add(
        "glCompressedTexImage2DARB", 8,
        [bytes](Context &x, const Arguments &a) {
            std::vector<uint32_t> w{a.u(0), a.u(1), a.u(2), a.u(3), a.u(4), a.u(5)};
            if (!bytes(w, a.cpu(), a.u(6), a.u(7)))
                return x.error(gl::kInvalidValue), 0u;
            x.issue(Op::kCompressedTexImage, w);
            return 0u;
        },
        true);
    // glCompressedTexSubImage2DARB(target, level, x, y, width, height, format, size, data)
    add(
        "glCompressedTexSubImage2DARB", 9,
        [bytes](Context &x, const Arguments &a) {
            std::vector<uint32_t> w;
            const std::vector<uint32_t> argb = bytes(w, a.cpu(), a.u(7), a.u(8))
                                                   ? gl::decodeCompressed(a.u(6), a.i(4), a.i(5), w)
                                                   : std::vector<uint32_t>();
            if (argb.empty())
                return x.error(gl::kInvalidValue), 0u;
            std::vector<uint32_t> words{a.u(0),
                                        a.u(1),
                                        a.u(2),
                                        a.u(3),
                                        a.u(4),
                                        a.u(5),
                                        gl::kBgra,
                                        gl::kUnsignedByte,
                                        uint32_t(argb.size() * 4)};
            words.insert(words.end(), argb.begin(), argb.end());
            x.issue(Op::kTexSubImage, words);
            return 0u;
        },
        true);
    add(
        "glGetCompressedTexImageARB", 3,
        [](Context &x, const Arguments &a) {
            const gl::Texture *t = x.boundTexture(a.u(0));
            if (!t)
                return x.error(gl::kInvalidEnum), 0u;
            if (a.u(1) >= uint32_t(gl::kTextureLevels))
                return x.error(gl::kInvalidValue), 0u;
            const std::vector<uint8_t> &blocks = t->levels[a.u(1)].blocks;
            if (blocks.empty())
                return x.error(gl::kInvalidOperation), 0u;
            if (!a.cpu().valid(a.u(2), uint32_t(blocks.size())))
                return 0u;
            std::memcpy(a.cpu().memory().data() + a.u(2), blocks.data(), blocks.size());
            a.cpu().noteWrite(a.u(2), uint32_t(blocks.size()));
            return 0u;
        },
        true);

    // GL_EXT_vertex_array's pointers have how many vertices there are
    // before the pointer.
    for (const auto &[name, before] : {std::pair("glVertexPointer", 3),
                                       {"glColorPointer", 3},
                                       {"glTexCoordPointer", 3},
                                       {"glNormalPointer", 2},
                                       {"glIndexPointer", 2},
                                       {"glEdgeFlagPointer", 1}})
        add(
            std::string(name) + "EXT", before + 2,
            [this, core = std::string(name), before = before](Context &, const Arguments &a) {
                std::vector<uint32_t> given;
                for (int i = 0; i < before; ++i)
                    given.push_back(a.u(i));
                given.push_back(a.u(before + 1));
                uint32_t result = 0;
                if (Error e = a.cpu().call(process.provided(gl::kDll, core), given, result))
                    a.cpu().abort(e.message);
                return 0u;
            },
            true);
    // GL_EXT_polygon_offset gives the bias as a depth, not in the depth
    // buffer's steps.
    add(
        "glPolygonOffsetEXT", 2,
        [](Context &x, const Arguments &a) {
            x.issue(Op::kPolygonOffset, {a.u(0), wordOf(a.f(1) * float(0xffffff))});
            return 0u;
        },
        true);
    // What OpenGL 1.1 took in as it was.
    for (const char *name :
         {"glArrayElement", "glDrawArrays", "glGetPointerv", "glBindTexture", "glGenTextures", "glDeleteTextures",
          "glIsTexture", "glPrioritizeTextures", "glAreTexturesResident", "glTexSubImage1D", "glTexSubImage2D",
          "glCopyTexImage1D", "glCopyTexImage2D", "glCopyTexSubImage1D", "glCopyTexSubImage2D"})
        alias(std::string(name) + "EXT", name);
}

} // namespace reluva::x86
