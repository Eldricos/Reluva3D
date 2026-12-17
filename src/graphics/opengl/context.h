// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A clean-room OpenGL 1.1 rendering context in software
// (docs/common/graphics/opengl.md), from the OpenGL 1.1 specification: the
// state a program sets, glBegin and glEnd's primitives taken through the
// matrices, clipped and drawn, textures, glDrawPixels and the fragment
// operations, into a Framebuffer: the buffers of the window it draws in,
// which outlive the context. Only the part of OpenGL that programs Reluva
// runs have asked for is carried out; the rest is listed in the page.

#include "graphics/opengl/gl_defs.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::gl {

/** A window's buffers' bits per component, as its pixel format gives them. */
struct BufferFormat {
    int redBits = 5;
    int greenBits = 6;
    int blueBits = 5;
    int alphaBits = 0;
    int depthBits = 16;
    bool doubleBuffer = true;
};

/**
 * A window's colour buffers and depth buffer, in window coordinates: (0, 0)
 * the bottom left pixel. Colours are kept as 8-bit R, G, B, A, each held to
 * the format's bits; a format without alpha bits reads alpha as 1.
 */
class Framebuffer {
public:
    Framebuffer(BufferFormat format, int width, int height);

    const BufferFormat &format() const { return _format; }
    int width() const { return _width; }
    int height() const { return _height; }
    /** Sizes it anew, cleared to black and the farthest depth, if the size differs. */
    void resize(int width, int height);
    /** Swaps the front and back buffers; a single-buffered one has the one. */
    void swap();
    /** The front buffer as kRGBA32, its top row first. */
    void present(Surface &out) const;

    /** Buffer 0 is the front, 1 the back (the front again if single-buffered). */
    ///@{
    uint32_t colour(int buffer, int x, int y) const { return _colour[index(buffer)][at(x, y)]; }
    void setColour(int buffer, int x, int y, const std::array<float, 4> &rgba);
    ///@}
    /** A pixel's colour as 0-1 values. */
    std::array<float, 4> colourOf(int buffer, int x, int y) const;
    /** The depth buffer, 0 to 2^depthBits - 1; nothing if the format has none. */
    ///@{
    uint32_t depth(int x, int y) const { return _depth.empty() ? 0 : _depth[at(x, y)]; }
    void setDepth(int x, int y, uint32_t d) {
        if (!_depth.empty())
            _depth[at(x, y)] = d;
    }
    uint32_t maxDepth() const { return _format.depthBits > 0 ? (1u << _format.depthBits) - 1 : 0; }
    ///@}
    /** Fills the buffer's colour, or the depth buffer, with one value. */
    ///@{
    void clearColour(int buffer, const std::array<float, 4> &rgba);
    void clearDepth(uint32_t d);
    ///@}

private:
    size_t at(int x, int y) const { return size_t(y) * size_t(_width) + size_t(x); }
    int index(int buffer) const { return _format.doubleBuffer ? (buffer == 0 ? _front : 1 - _front) : 0; }
    uint32_t pack(const std::array<float, 4> &rgba) const;

    BufferFormat _format;
    int _width = 0;
    int _height = 0;
    int _front = 0;
    std::array<std::vector<uint32_t>, 2> _colour; // R, G, B, A bytes from the lowest
    std::vector<uint32_t> _depth;
};

/**
 * An OpenGL 1.1 rendering context: its state, and the calls a program
 * makes, each named after its gl function without the prefix (glBegin is
 * begin()). Calls that the specification refuses set error() and do
 * nothing else, as there. Drawing goes to the framebuffer that
 * makeCurrent() gives.
 */
class Context {
public:
    Context();

    /**
     * Starts drawing into `fb`, which has to outlive the drawing; null
     * stops. The first time, the viewport is set to its size, as making a
     * context current does.
     */
    void makeCurrent(Framebuffer *fb);
    Framebuffer *framebuffer() const { return _fb; }

    /** Logs what isn't carried out, once each. */
    std::function<void(const std::string &)> log;

    /** glGetError: the first error since the last call, then kNoError. */
    uint32_t getError();

    /** glEnable, glDisable, glIsEnabled. */
    ///@{
    void enable(uint32_t cap) { setEnabled(cap, true); }
    void disable(uint32_t cap) { setEnabled(cap, false); }
    bool isEnabled(uint32_t cap) const;
    ///@}

    /** glBegin, glEnd and what goes between. */
    ///@{
    void begin(uint32_t mode);
    void end();
    void vertex(float x, float y, float z = 0, float w = 1);
    void color(float r, float g, float b, float a = 1);
    void texCoord(float s, float t, float r = 0, float q = 1);
    ///@}

    /** The matrices. Each is column-major, as glLoadMatrix takes it. */
    ///@{
    void matrixMode(uint32_t mode);
    void loadIdentity();
    void loadMatrix(const std::array<float, 16> &m);
    void multMatrix(const std::array<float, 16> &m);
    void pushMatrix();
    void popMatrix();
    void ortho(double left, double right, double bottom, double top, double nearVal, double farVal);
    void frustum(double left, double right, double bottom, double top, double nearVal, double farVal);
    void translate(float x, float y, float z);
    void scale(float x, float y, float z);
    void rotate(float degrees, float x, float y, float z);
    const std::array<float, 16> &matrix(uint32_t mode) const;
    ///@}

    void viewport(int x, int y, int width, int height);
    void depthRange(double nearVal, double farVal);

    void clearColor(float r, float g, float b, float a);
    void clearDepth(double depth);
    void clear(uint32_t mask);

    void shadeModel(uint32_t mode);
    void blendFunc(uint32_t src, uint32_t dst);
    void alphaFunc(uint32_t func, float ref);
    void depthFunc(uint32_t func);
    void depthMask(bool write);
    void cullFace(uint32_t face);
    void frontFace(uint32_t mode);
    void lineWidth(float width);
    void pointSize(float size);

    /** glFogf and glFogi (one value), glFogfv (kFogColor's four). */
    ///@{
    void fog(uint32_t pname, float value);
    void fogv(uint32_t pname, const float *values);
    ///@}

    /** Texturing. */
    ///@{
    void bindTexture(uint32_t target, uint32_t name);
    void deleteTexture(uint32_t name);
    void texParameter(uint32_t target, uint32_t pname, float value);
    void texEnv(uint32_t target, uint32_t pname, float value);
    /**
     * glTexImage2D, `pixels` the program's (unpacked by pixelStore()'s
     * unpack settings), `available` bytes of it there; null with
     * `available` 0 gives the image undefined contents, as there.
     */
    void texImage2d(uint32_t target, int level, int internalFormat, int width, int height, int border, uint32_t format,
                    uint32_t type, const uint8_t *pixels, size_t available);
    /** The bytes texImage2d() and drawPixels() read for that size of image. */
    size_t imageBytes(int width, int height, uint32_t format, uint32_t type) const;
    ///@}

    /** Pixels. */
    ///@{
    void pixelStore(uint32_t pname, int value);
    void pixelMap(uint32_t map, int size, const float *values);
    void rasterPos(float x, float y, float z = 0, float w = 1);
    void drawPixels(int width, int height, uint32_t format, uint32_t type, const uint8_t *pixels, size_t available);
    ///@}

    /** glPushAttrib and glPopAttrib. */
    ///@{
    void pushAttrib(uint32_t mask);
    void popAttrib();
    ///@}

    /** glFlush and glFinish: drawing here is done as it's called. */
    void flush() {}

    /** How many primitives were drawn (after clipping), for tests and the host tool. */
    uint64_t primitivesDrawn() const { return _primitivesDrawn; }

private:
    struct Vec4 {
        float x = 0;
        float y = 0;
        float z = 0;
        float w = 1;
    };
    using Matrix = std::array<float, 16>;
    using Colour = std::array<float, 4>;

    // A vertex after the matrices: clip coordinates and what's interpolated.
    struct Vertex {
        Vec4 clip;
        Colour colour{};
        Vec4 tex;
        float distance = 0; // fog's
    };
    // A vertex in window coordinates, ready to be drawn.
    struct WindowVertex {
        float x = 0;
        float y = 0;
        float z = 0;     // 0-1, after glDepthRange
        float invW = 1;  // 1 / clip w, for perspective-correct values
        Colour colour{}; // already over w, as are tex and distance
        Vec4 tex;
        float distance = 0;
    };
    struct RasterPosition {
        bool valid = true;
        float x = 0;
        float y = 0;
        float z = 0;
        Colour colour{1, 1, 1, 1};
        Vec4 tex;
        float distance = 0;
    };
    struct TextureImage {
        int width = 0;
        int height = 0;
        uint32_t base = kRgba; // which components it has: kAlpha, kLuminance... kRgba
        std::vector<Colour> texels;
    };
    struct TextureObject {
        std::vector<TextureImage> levels;
        uint32_t minFilter = kNearestMipmapLinear;
        uint32_t magFilter = kLinear;
        uint32_t wrapS = kRepeat;
        uint32_t wrapT = kRepeat;
        Colour border{0, 0, 0, 0};
    };
    // The state glPushAttrib saves, all of it; popAttrib puts back the groups asked for.
    struct State {
        std::map<uint32_t, bool> enabled;
        Colour colour{1, 1, 1, 1};
        Vec4 tex;
        RasterPosition raster;
        uint32_t shadeModel = kSmooth;
        uint32_t blendSrc = kOne;
        uint32_t blendDst = kZero;
        uint32_t alphaFunc = kAlways;
        float alphaRef = 0;
        uint32_t depthFunc = kLess;
        bool depthMask = true;
        double clearDepth = 1;
        Colour clearColour{0, 0, 0, 0};
        uint32_t cullFace = kBack;
        uint32_t frontFace = kCcw;
        float lineWidth = 1;
        float pointSize = 1;
        uint32_t fogMode = kExp;
        float fogDensity = 1;
        float fogStart = 0;
        float fogEnd = 1;
        Colour fogColour{0, 0, 0, 0};
        int viewportX = 0;
        int viewportY = 0;
        int viewportWidth = 0;
        int viewportHeight = 0;
        double depthNear = 0;
        double depthFar = 1;
        uint32_t matrixMode = kModelview;
        uint32_t texture = 0; // the name bound to kTexture2d
        uint32_t texEnvMode = kModulate;
        Colour texEnvColour{0, 0, 0, 0};
    };
    struct PixelUnpack {
        bool swapBytes = false;
        bool lsbFirst = false;
        int rowLength = 0;
        int skipRows = 0;
        int skipPixels = 0;
        int alignment = 4;
    };

    void setError(uint32_t error);
    void setEnabled(uint32_t cap, bool on);
    void note(const std::string &what);
    std::vector<Matrix> &stack();
    Matrix &top() { return stack().back(); }

    // Vertices to window coordinates; primitives clipped and drawn (raster.cpp).
    Vertex transform(const Vec4 &object) const;
    WindowVertex toWindow(const Vertex &v) const;
    void assemble();
    void polygon(std::vector<Vertex> vertices, const Colour *flat);
    void line(Vertex a, Vertex b, const Colour *flat);
    void point(const Vertex &v);
    void triangle(const WindowVertex &a, const WindowVertex &b, const WindowVertex &c, const Colour *flat);
    void lineFragments(const WindowVertex &a, const WindowVertex &b, const Colour *flat);
    bool cullsFront(float area) const;

    // A fragment's colour from its texture, fog, then the per-fragment
    // operations into the framebuffer. lod is the texture's level of
    // detail (lambda).
    struct Fragment {
        int x = 0;
        int y = 0;
        float z = 0;
        Colour colour{};
        float s = 0;
        float t = 0;
        float lod = 0;
        float distance = 0;
    };
    void fragment(Fragment f);
    bool texturing() const;
    // What fragment() does, worked out once for each primitive by prepare().
    struct Active {
        const TextureObject *texture = nullptr; // null when not texturing
        bool fog = false;
        bool alphaTest = false;
        bool depthTest = false;
        bool blend = false;
    };
    void prepare();
    Colour sample(const TextureObject &t, float s, float t2, float lod) const;
    Colour texel(const TextureObject &t, const TextureImage &image, int i, int j) const;
    Colour sampleLevel(const TextureObject &t, const TextureImage &image, uint32_t filter, float s, float t2) const;
    bool complete(const TextureObject &t) const;
    Colour applyTexEnv(const Colour &fragment, const Colour &texel, uint32_t base) const;
    float fogFactor(float distance) const;
    static bool compare(uint32_t func, float a, float b);
    Colour blend(const Colour &src, const Colour &dst) const;

    // Unpacks an image the program gave as RGBA (an index through the
    // pixel maps); false if the format or type isn't carried out.
    bool unpack(int width, int height, uint32_t format, uint32_t type, const uint8_t *pixels, std::vector<Colour> &out,
                const char *function);
    bool validFormat(uint32_t format, uint32_t type, const char *function);

    Framebuffer *_fb = nullptr;
    bool _madeCurrent = false;
    uint32_t _error = kNoError;
    std::set<std::string> _noted;

    State _state;
    std::vector<std::pair<uint32_t, State>> _attribStack;
    std::vector<Matrix> _modelview;
    std::vector<Matrix> _projection;
    std::vector<Matrix> _textureMatrix;
    PixelUnpack _unpack;
    std::map<uint32_t, std::vector<float>> _pixelMaps;
    std::map<uint32_t, TextureObject> _textures; // 0 is the default texture

    bool _inBegin = false;
    uint32_t _mode = 0;
    std::vector<Vertex> _vertices;
    uint64_t _primitivesDrawn = 0;
    Active _active;
};

} // namespace reluva::gl
