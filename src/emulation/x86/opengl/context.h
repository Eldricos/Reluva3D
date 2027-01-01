// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// OpenGL 1.1 as its specification describes it, but for reading its
// arguments out of a program, which gl_functions.cpp does.

#pragma once

#include "emulation/x86/directx/internal.h"
#include "emulation/x86/directx/glide_draws.h"
#include "emulation/x86/opengl/gl_types.h"

#include <array>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reluva::x86::gl {

/**
 * The commands a display list can hold, with their arguments' words: whole
 * numbers as they are, floating point ones as their bits. Those with pixels
 * have them after: how many bytes, then the bytes, tightly packed.
 */
enum class Op : uint32_t {
    kBegin,
    kEnd,
    kVertex,
    kColor,
    kNormal,
    kTexCoord, // unit, s, t, r, q
    kIndex,
    kEdgeFlag,
    kMaterial, // face, name, values
    kEvalCoord1,
    kEvalCoord2,
    kEvalPoint1,
    kEvalPoint2,
    kEvalMesh1,
    kEvalMesh2,
    kMap,
    kMapGrid1,
    kMapGrid2,
    kRasterPos,
    kRect,
    kCallList,
    kCallLists,
    kListBase,
    kEnable,
    kDisable,
    kMatrixMode,
    kLoadMatrix,
    kMultMatrix,
    kPushMatrix,
    kPopMatrix,
    kRotate,
    kScale,
    kTranslate,
    kViewport,
    kDepthRange,
    kClipPlane, // which, its equation in object coordinates
    kLight,
    kLightModel,
    kColorMaterial,
    kShadeModel,
    kFrontFace,
    kCullFace,
    kPolygonMode,
    kPolygonOffset,
    kPolygonStipple,
    kLineWidth,
    kLineStipple,
    kPointSize,
    kPointParameter,
    kFog,
    kActiveTexture,
    kBindTexture,
    kTexParameter,
    kTexEnv,
    kTexGen,
    kTexImage,      // target, level, internal format, width, height, border, format, type, pixels
    kProxyTexImage, // the same, asking only whether it fits: never in a list
    kTexSubImage,   // target, level, x, y, width, height, format, type, pixels
    kCompressedTexImage,
    kColorTable,    // target, internal format, count, format, type, colours
    kColorSubTable, // target, first, count, format, type, colours
    kCopyTexImage,
    kCopyTexSubImage,
    kPrioritizeTexture,
    kAlphaFunc,
    kBlendFunc,
    kLogicOp,
    kColorMask,
    kIndexMask,
    kDepthFunc,
    kDepthMask,
    kStencilFunc,
    kStencilMask,
    kStencilOp,
    kScissor,
    kClear,
    kClearColor,
    kClearDepth,
    kClearStencil,
    kClearIndex,
    kClearAccum,
    kAccum,
    kDrawBuffer,
    kReadBuffer,
    kPixelZoom,
    kPixelTransfer,
    kPixelMap,
    kBitmap, // width, height, origin, move, pixels
    kDrawPixels,
    kCopyPixels,
    kPushAttrib,
    kPopAttrib,
    kHint,
    kInitNames,
    kLoadName,
    kPushName,
    kPopName,
    kPassThrough,
};

/** What contexts that share their lists share (wglShareLists). */
struct SharedObjects {
    std::map<uint32_t, std::shared_ptr<DisplayList>> lists;
    std::map<uint32_t, std::shared_ptr<Texture>> textures;
    std::vector<uint32_t> palette; // GL_EXT_shared_texture_palette's
};

/** How many numbers a point of an evaluator's (GL_MAP1_COLOR_4 on, GL_MAP2_COLOR_4 on) is; 0 for none. */
int mapComponents(uint32_t target);
/** A number no texture's level has had, by which the GPU's copy knows it's changed. */
uint32_t nextTextureVersion();

/** S3TC blocks (their bytes' count, then those) as 0xAARRGGBB by rows; empty if they don't fit the size. */
std::vector<uint32_t> decodeCompressed(uint32_t format, int width, int height, std::span<const uint32_t> blocks);

/** A pixel rectangle in memory: how its groups are laid out. */
struct PixelLayout {
    int components = 0;    // 0: not a format and type that go together
    uint32_t rowBytes = 0; // packed
    uint32_t groupBytes = 0;
};
/** The layout of `width` pixels of a format and a type; a bitmap's is by bits. */
PixelLayout pixelLayout(uint32_t format, uint32_t type, int width);
/**
 * A rectangle's components one after another, from how many bytes it has
 * and those, as a command holds them; and written again as another type.
 * Indices are as they are, the others fractions.
 */
///@{
std::vector<double> readComponents(std::span<const uint32_t> pixels, int width, int height, uint32_t format,
                                   uint32_t type);
std::vector<uint8_t> writeComponents(const std::vector<double> &components, int width, int height, uint32_t format,
                                     uint32_t type);
///@}

/** A rendering context. */
class Context {
public:
    /** Draws by `device`, whose own state it leaves alone but for its target. */
    Context(DirectX::State &state, std::shared_ptr<dx::Device> device);
    ~Context();

    /** What it draws in; null while it isn't current. */
    void setDrawable(const std::shared_ptr<Drawable> &drawable);
    const std::shared_ptr<Drawable> &drawable() const { return _drawable; }

    /**
     * Does a command, or keeps it in the display list being made. Its
     * errors are kept for glGetError.
     */
    ///@{
    void issue(Op op, std::span<const uint32_t> words);
    void issue(Op op, std::initializer_list<uint32_t> words) { issue(op, std::span(words.begin(), words.size())); }
    ///@}
    /** Notes an error, unless one is waiting already. */
    void error(uint32_t code);
    uint32_t takeError();
    /** Whether it's between glBegin and glEnd, where most functions are an error (noted). */
    bool refusedInside();
    bool inside() const { return _inside; }
    bool compiling() const { return _list != nullptr; }

    void newList(uint32_t name, uint32_t mode);
    void endList();
    uint32_t genLists(int count);
    void deleteLists(uint32_t first, int count);

    /** A texture for each name, made if need be; and a name nobody has. */
    std::shared_ptr<Texture> texture(uint32_t name);
    uint32_t genTexture();
    void deleteTexture(uint32_t name);

    /** glRenderMode's two others: where hits and what's drawn are told, as it's told by its return. */
    ///@{
    uint32_t setRenderMode(uint32_t mode);
    void setSelectBuffer(uint32_t address, uint32_t words);
    void setFeedbackBuffer(uint32_t address, uint32_t values, uint32_t type);
    ///@}

    /** glEnable's answer, or none for what isn't one. */
    std::optional<bool> isEnabled(uint32_t cap) const;
    /**
     * What glGet gives; empty for a name it doesn't know. `asInteger` is
     * how colours and depths go to whole numbers: -1 to 1 to their range.
     */
    std::vector<double> get(uint32_t name, bool asInteger);

    /** Vertices of the program's arrays, by their numbers, as a primitive (glDrawElements, glDrawArrays). */
    void drawArrays(uint32_t mode, const std::vector<uint32_t> &order);
    /** One of them, its attributes set (glArrayElement). */
    void arrayElement(uint32_t index);

    /** A rectangle of the buffer read from, tightly packed in a format and type; from the bottom. */
    std::vector<uint8_t> readPixels(int x, int y, int width, int height, uint32_t format, uint32_t type);
    /** The same of colours given: 0xAARRGGBB, the first row the bottom one. */
    std::vector<uint8_t> packPixels(const std::vector<uint32_t> &argb, int width, int height, uint32_t format,
                                    uint32_t type) const;

    /** Takes the groups of `mask` (glPushAttrib's) from `from`. */
    void restoreAttributes(uint32_t mask, const Attributes &from);

    /** Everything drawn so far reaches the buffers' memory. */
    void finish();
    /** Draws what's waiting to be handed over. */
    void flush();

    /**
     * Made through 3dfx's MiniGL (`3dfxgl.dll`): its strings and texture
     * limit, as its own answer them (docs/common/x86/opengl.md#3dfxs-minigl).
     */
    bool miniGl = false;
    /** The largest side a texture can have: kLargestTexture, or the MiniGL's 256. */
    int largestTexture() const { return miniGl ? kMiniGlLargestTexture : kLargestTexture; }

    Attributes state;
    ClientState client;
    std::shared_ptr<SharedObjects> shared = std::make_shared<SharedObjects>();
    std::map<uint32_t, EvaluatorMap> maps;
    std::array<std::vector<float>, 10> pixelMaps;                    // GL_PIXEL_MAP_I_TO_I on
    std::vector<std::pair<uint32_t, ClientState>> clientStack;       // each with glPushClientAttrib's mask
    std::array<std::array<TextureImage, kTextureLevels>, 2> proxies; // GL_PROXY_TEXTURE_1D, and 2D

    const Matrix &modelview() const { return _modelview.back(); }
    const Matrix &projection() const { return _projection.back(); }
    /** The palette the textures share has changed. */
    void sharedPaletteChanged();
    Texture *boundTexture(uint32_t target);
    std::shared_ptr<dx::Surface> readSurface();
    /**
     * Puts what the Voodoo's pipeline drew into the window's buffers,
     * before they're used another way (GlideDraws::release).
     */
    void releaseGlide();
    /** The colour buffers' format: X888, or 565 in the MiniGL's window. */
    dx::PixelFormat colorFormat() const;
    uint32_t renderMode() const { return _renderMode; }

private:
    void run(Op op, std::span<const uint32_t> w);
    void runList(uint32_t name);
    bool on(Cap cap) const { return state.enabled[size_t(cap)]; }
    bool onUnit(int unit, int which) const { return state.enabled[size_t(Cap::kTexture) + size_t(6 * unit + which)]; }
    void enable(uint32_t cap, bool on);
    void pushAttributes(uint32_t mask);
    void popAttributes();

    // Matrices.
    std::vector<Matrix> &matrices();
    void matrixChanged();

    // Vertices (gl_vertices.cpp).
    Vertex makeVertex(const Vector &object) const;
    void light(const Vector &eye, const Vector &normal, int face, Color &color, Color &secondary) const;
    Vector transformNormal(const Vector &normal) const;
    void setColor(const Color &color);
    void setMaterial(uint32_t face, uint32_t name, std::span<const uint32_t> values);
    void setLight(int light, uint32_t name, std::span<const uint32_t> values);
    void fetch(uint32_t index, Attributes::Current &into, Vector &position) const;
    void rasterPosition(const Vector &object);

    // Primitives (gl_draw.cpp).
    void assemble(uint32_t mode, const std::vector<Vertex> &vertices, const std::vector<uint32_t> &order);
    void triangle(const Vertex &a, const Vertex &b, const Vertex &c, const Vertex &flat, uint32_t edges);
    void line(const Vertex &a, const Vertex &b, const Vertex &flat, bool back, bool restart, uint32_t offset);
    void point(const Vertex &a, bool back, uint32_t offset);
    dx::ClipVertex clipVertex(const Vertex &v, const Vertex &flat, bool back) const;
    dx::TriangleSetup setup() const;
    const dx::TriangleSetup &placing(); // setup's, kept while nothing changes it
    bool clipLine(dx::ClipVertex &a, dx::ClipVertex &b);
    float depthOffset(const std::array<dx::ClipVertex, 3> &t) const;
    // With `picture`, that is put on before the units' textures, in the vertex's colour's place.
    dx::Draw makeDraw(bool textured, const std::shared_ptr<const dx::DecodedTexture> &picture = nullptr);
    float fogAt(float distance) const;
    dx::ClipVertex rasterVertex() const;
    void prepare();
    void clear(uint32_t mask);
    void rectangle(const dx::ClipVertex &from, float width, float height,
                   std::vector<std::array<dx::ClipVertex, 3>> &to) const;
    void submit(const dx::Draw &draw, std::vector<std::array<dx::ClipVertex, 3>> triangles);
    // The buffers drawn in, and one of them; with `release`, what the
    // Voodoo's pipeline drew put in them first.
    std::vector<std::shared_ptr<dx::Surface>> targets(bool release = true);
    std::shared_ptr<dx::Surface> surface(bool front, bool release = true);
    bool drawByGlide(const dx::Draw &draw, const std::vector<std::array<dx::ClipVertex, 3>> &triangles);
    void keepForGlide(const std::shared_ptr<Texture> &t);
    void hit(float depth);
    void endHits();
    void feed(float value);
    void feedVertex(const dx::ClipVertex &v);

    // Textures (gl_textures.cpp).
    void setImage(std::span<const uint32_t> w);
    void setSubImage(std::span<const uint32_t> w);
    void setCompressedImage(std::span<const uint32_t> w);
    void copyImage(std::span<const uint32_t> w);
    void copySubImage(std::span<const uint32_t> w);
    void setTextureParameter(std::span<const uint32_t> w);
    void setEnvironment(std::span<const uint32_t> w);
    void setGenerate(std::span<const uint32_t> w);
    void setColorTable(std::span<const uint32_t> w);
    void setColorSubTable(std::span<const uint32_t> w);
    TextureImage *imageFor(uint32_t target, int level);
    const dx::DecodedTexture *decoded(const std::shared_ptr<Texture> &texture);
    void addStage(dx::Draw &draw, int unit, const dx::DecodedTexture *texture, const Texture &object);

    // Pixels (gl_pixels.cpp).
    // Pixels after a command's words: their bytes' count, and those.
    std::vector<Color> unpackColors(std::span<const uint32_t> pixels, int width, int height, uint32_t format,
                                    uint32_t type) const;
    std::vector<uint32_t> unpackArgb(std::span<const uint32_t> pixels, int width, int height, uint32_t format,
                                     uint32_t type) const;
    // One of a rectangle's numbers a pixel: an index, a depth or a stencil value.
    std::vector<double> unpackSingles(std::span<const uint32_t> pixels, int width, int height, uint32_t type) const;
    void drawPixels(int width, int height, uint32_t format, uint32_t type, std::span<const uint32_t> pixels);
    void placePixels(int width, int height, std::vector<uint32_t> argb);
    void placeDepths(int width, int height, const std::vector<double> &depths);
    void placeStencil(int width, int height, const std::vector<double> &values);
    void copyPixels(int x, int y, int width, int height, uint32_t type);
    void bitmap(std::span<const uint32_t> w);
    void accumulate(uint32_t op, float value);
    std::vector<uint32_t> readColors(int x, int y, int width, int height);
    std::vector<uint32_t> readDepthWords(int x, int y, int width, int height);

    // Evaluators (gl_evaluators.cpp).
    std::optional<Vector> evaluate(uint32_t target, float u, float v, Vector *alongU = nullptr,
                                   Vector *alongV = nullptr) const;
    void evalCoord(float u, std::optional<float> v);
    void evalMesh(std::span<const uint32_t> w);
    void setMap(std::span<const uint32_t> w);

    DirectX::State &_s;
    std::shared_ptr<dx::Device> _device;
    std::shared_ptr<Drawable> _drawable;
    uint32_t _error = 0;

    std::vector<Matrix> _modelview{1};
    std::vector<Matrix> _projection{1};
    std::array<std::vector<Matrix>, kUnits> _textureMatrix{std::vector<Matrix>(1), std::vector<Matrix>(1)};
    // Worked out of them when they've changed.
    mutable bool _normalsStale = true;
    mutable Matrix _normalMatrix;
    mutable float _normalScale = 1; // GL_RESCALE_NORMAL's
    bool _distanceIsW = false;      // clip coordinates' w is the distance ahead of the eye

    bool _inside = false;
    uint32_t _mode = 0;
    std::vector<Vertex> _vertices;
    int _stippleCount = 0; // pixels into the line stipple

    // Triangles for the pixel code, and the draw that takes them, while the
    // state they go through stays the same.
    std::vector<std::array<dx::ClipVertex, 3>> _waiting;
    std::optional<dx::Draw> _draw;
    std::array<int, kUnits> _stageUnits{0, 1}; // the unit each of its stages is
    // Textures by what they were decoded to, for the Voodoo's pipeline.
    struct KeptForGlide {
        std::weak_ptr<const dx::DecodedTexture> decoded;
        dx::GlideTexture texture;
    };
    std::map<const dx::DecodedTexture *, KeptForGlide> _glideTextures;
    std::optional<dx::TriangleSetup> _setup; // for its triangles

    // The textures of the name 0, which each context has of its own.
    std::shared_ptr<Texture> _noTexture1d = std::make_shared<Texture>();
    std::shared_ptr<Texture> _noTexture2d = std::make_shared<Texture>();

    std::vector<std::pair<uint32_t, Attributes>> _attributeStack;

    std::shared_ptr<DisplayList> _list;
    uint32_t _listName = 0;
    bool _executing = false; // GL_COMPILE_AND_EXECUTE
    int _depth = 0;          // of lists calling lists

    uint32_t _renderMode = kRender;
    struct Told {
        uint32_t address = 0;
        uint32_t size = 0; // words
        uint32_t used = 0;
        bool overflowed = false;
    };
    Told _select;
    Told _feedback;
    uint32_t _feedbackType = 0;
    uint32_t _hits = 0;
    std::vector<uint32_t> _names;
    bool _hit = false;
    float _hitNear = 1;
    float _hitFar = 0;
};

} // namespace reluva::x86::gl
