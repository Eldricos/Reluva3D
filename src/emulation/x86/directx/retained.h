// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D Retained Mode's objects, shared by its files (retained_*.cpp and
// d3drm.cpp). Interface layouts, IIDs, structures and constants are the
// DirectX 5 SDK documentation's and headers' (d3drm.h, d3drmobj.h,
// d3drmdef.h): docs/common/x86/d3drm.md.

#pragma once

#include "emulation/x86/com.h"
#include "emulation/x86/directx/d3drm.h"
#include "emulation/x86/directx/device.h"
#include "emulation/x86/directx/retained_math.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86::rm {

/** D3DRM_OK and the D3DRMERR_ results. */
///@{
constexpr uint32_t kRmOk = 0;
constexpr uint32_t kRmErrBadValue = 0x88760313u;
///@}

/** The IIDs asked for other than by the interface they name. */
///@{
extern const char *const kIidObject;
extern const char *const kIidVisual;
///@}

/** Each interface's methods and IID: ComHost::define makes their vtables. */
struct Interfaces {
    ComInterface rm;
    ComInterface rm2;
    ComInterface frame;
    ComInterface frame2;
    ComInterface device;
    ComInterface device2;
    ComInterface viewport;
    ComInterface light;
    ComInterface material;
    ComInterface texture;
    ComInterface texture2;
    ComInterface mesh;
    // Handed out by Pick and the frames' lists only, never asked for by an IID.
    ComInterface pickedArray;
    ComInterface frameArray;
    ComInterface lightArray;
    ComInterface visualArray;
    Interfaces();
    /** Every interface above, each given its vtable as the object's made. */
    std::vector<ComInterface *> all();
};

/** What every Retained Mode object has (IDirect3DRMObject): a name, the program's data, callbacks for when it goes. */
class RmObject : public ComObject {
public:
    Direct3DRM::State *s = nullptr;
    std::string name;
    uint32_t appData = 0;
    std::vector<std::pair<uint32_t, uint32_t>> destroyCallbacks; // function, argument

    /** Its class's name, as GetClassName gives it. */
    virtual const char *className() const = 0;
    /** A copy of it, for Clone; null for a kind that isn't copied. */
    virtual std::shared_ptr<RmObject> copy() const { return nullptr; }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) final;

protected:
    /** One of its own kind's methods, `m`, as ComObject::invoke runs them. */
    virtual std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) = 0;

private:
    // IDirect3DRMObject's methods; nothing for any other.
    std::optional<uint32_t> objectMethod(std::string_view m, Cpu &c);
};

/** Gives a program text as (size*, buffer): the size with its NUL, and the text if there's a buffer it fits. */
uint32_t giveText(Cpu &c, uint32_t size, uint32_t buffer, const std::string &text);

/**
 * An array of objects (IDirect3DRMFrameArray, LightArray, VisualArray):
 * a frame's children, lights or visuals, or a pick's frames. Each element
 * is handed out as `element`, or, with none, as a visual.
 */
class RmArray : public ComObject {
public:
    Direct3DRM::State *s = nullptr;
    const ComInterface *element = nullptr;
    std::vector<std::shared_ptr<ComObject>> items;
    const ComInterface *query(const std::string &) override { return nullptr; }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

/** A light: what it is, its colour, how far it reaches and fades. */
class Light : public RmObject {
public:
    uint32_t type = 0; // D3DRMLIGHT_AMBIENT, POINT, SPOT, DIRECTIONAL, PARALLELPOINT
    uint32_t color = 0xffffffff;
    float range = 256;
    float umbra = 0.4f;
    float penumbra = 0.5f;
    float constant = 1;
    float linear = 0;
    float quadratic = 0;
    uint32_t enableFrame = 0;

    const char *className() const override { return "Light"; }
    std::shared_ptr<RmObject> copy() const override { return std::make_shared<Light>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** A material: how shiny it is, and the colours it reflects and gives off. */
class Material : public RmObject {
public:
    float power = 1;
    Vector specular{1, 1, 1};
    Vector emissive{0, 0, 0};

    const char *className() const override { return "Material"; }
    std::shared_ptr<RmObject> copy() const override { return std::make_shared<Material>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** A texture: a DirectDraw surface's pixels, drawn on what it's put on. */
class Texture : public RmObject {
public:
    std::shared_ptr<dx::Surface> surface;
    uint32_t colors = 0;
    uint32_t shades = 0;
    float decalWidth = 1; // model units
    float decalHeight = 1;
    int decalOriginX = 0; // the texture's pixels, from its top-left corner (inferred)
    int decalOriginY = 0;
    uint32_t decalScale = 1;
    uint32_t decalTransparency = 0;
    uint32_t decalTransparentColor = 0;
    uint64_t changes = 0; // how often the program has called Changed: new pixels or palette
    uint64_t seen = 0;    // `changes` when it was last drawn

    const char *className() const override { return "Texture"; }
    std::shared_ptr<RmObject> copy() const override { return std::make_shared<Texture>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** A mesh: groups of faces, each group its own vertices, colour, quality, material and texture. */
class Mesh : public RmObject {
public:
    /** A D3DRMVERTEX: 36 bytes. */
    struct Vertex {
        Vector position{};
        Vector normal{};
        float u = 0;
        float v = 0;
        uint32_t color = 0;
    };
    /** A group of its faces. */
    struct Group {
        std::vector<Vertex> vertices;
        std::vector<std::vector<uint32_t>> faces; // each face's vertex indices
        uint32_t vertsPerFace = 0;                // 0: each face's count is given before it
        uint32_t color = 0xffffffff;
        uint32_t mapping = 0;
        uint32_t quality = 0x1 | 0x8 | 0x80; // D3DRMRENDER_GOURAUD
        std::shared_ptr<Material> material;
        std::shared_ptr<Texture> texture;
    };
    std::vector<Group> groups;

    const char *className() const override { return "Mesh"; }
    std::shared_ptr<RmObject> copy() const override { return std::make_shared<Mesh>(*this); }
    const ComInterface *query(const std::string &iid) override;

    /**
     * The box around every group's vertices (smallest, largest corner),
     * made when asked and forgotten when the mesh changes; none if empty.
     */
    const std::optional<std::array<Vector, 2>> &bounds();

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    std::optional<std::array<Vector, 2>> _bounds;
    bool _boundsMade = false;
    Group *group(uint32_t id) { return id < groups.size() ? &groups[id] : nullptr; }
};

/**
 * A frame: where its children and visuals are, from its parent; the root
 * of a scene has none. Its transform is its own, its world transform its
 * own times its parent's.
 */
class Frame : public RmObject {
public:
    std::weak_ptr<Frame> parent;
    std::vector<std::shared_ptr<Frame>> children;
    std::vector<std::shared_ptr<ComObject>> visuals;
    std::vector<std::shared_ptr<ComObject>> lights;
    Matrix transform = identity();
    uint32_t color = 0xffffffff;
    uint32_t materialMode = 0; // D3DRMMATERIAL_FROMMESH
    std::shared_ptr<Texture> texture;
    bool wrapU = false; // SetTextureTopology's, kept (not drawn)
    bool wrapV = false;
    uint32_t sortMode = 0;
    uint32_t zbufferMode = 0;
    // a scene's
    uint32_t background = 0;
    float backgroundDepth = 1;
    bool fogEnable = false;
    uint32_t fogColor = 0;
    uint32_t fogMode = 0;
    float fogStart = 0;
    float fogEnd = 1;
    float fogDensity = 1;

    const char *className() const override { return "Frame"; }
    const ComInterface *query(const std::string &iid) override;

    /** Its transform to the world. */
    Matrix world() const;
    /** The root it's in. */
    std::shared_ptr<Frame> scene();

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    // A reference frame's world transform; with none, the frame's parent's.
    Matrix reference(uint32_t pointer) const;
    Matrix parentWorld() const;
    // `m` combined with the transform: replacing it, before it or after it.
    void combine(uint32_t how, const Matrix &m);
    void detach();
};

/** A device: what a viewport draws to, on a Direct3D device and the surface it draws into. */
class Device : public RmObject {
public:
    std::shared_ptr<dx::Device> d3d;
    uint32_t d3dPointer = 0; // the program's IDirect3DDevice2, as it gave it
    uint32_t direct3dPointer = 0;
    uint32_t quality = 0x1 | 0x8 | 0x80; // D3DRMRENDER_GOURAUD: Gouraud, solid, lit
    uint32_t textureQuality = 0;         // D3DRMTEXTURE_NEAREST
    uint32_t shades = 32;
    uint32_t bufferCount = 1;
    uint32_t renderMode = 0;
    bool dither = true;
    std::vector<std::pair<uint32_t, uint32_t>> updateCallbacks; // function, argument

    const char *className() const override { return "Device"; }
    const ComInterface *query(const std::string &iid) override;
    /** Its surface's size; 0 without one. */
    ///@{
    int width() const { return d3d && d3d->target ? d3d->target->d.width : 0; }
    int height() const { return d3d && d3d->target ? d3d->target->d.height : 0; }
    ///@}

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/**
 * What's under a point: a visual, the frames from the root down to the one
 * it's in, the face and group, and the point on the screen (x, y and its
 * depth, 0 to 1).
 */
struct PickHit {
    std::shared_ptr<ComObject> visual;
    std::vector<std::shared_ptr<Frame>> path;
    uint32_t face = 0;
    int32_t group = 0;
    float position[3]{};
};

/** What a pick found, nearest first. */
class PickedArray : public ComObject {
public:
    Direct3DRM::State *s = nullptr;
    std::vector<PickHit> hits;
    const ComInterface *query(const std::string &) override { return nullptr; }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

/** A viewport: a rectangle of a device, seen through a camera frame. */
class Viewport : public RmObject {
public:
    std::shared_ptr<Device> device;
    std::shared_ptr<Frame> camera;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    float front = 1;
    float back = 100;
    float field = 0.5f;
    uint32_t projection = 0; // D3DRMPROJECT_PERSPECTIVE
    bool uniformScaling = true;
    // SetPlane's: the view's edges on the front plane; else from the field.
    bool planeSet = false;
    float left = 0;
    float right = 0;
    float bottom = 0;
    float top = 0;

    const char *className() const override { return "Viewport"; }
    const ComInterface *query(const std::string &iid) override;

    /**
     * The camera's projection onto the front plane (left-handed, looking
     * down its z, y up), as Direct3D takes it: x and y to -1..1 across the
     * view's edges, z to 0..1 from the front plane to the back (inferred).
     */
    Matrix projectionMatrix() const;
    /**
     * Draws the frame, its visuals and its children's, lit by the lights in
     * them, onto the device through Direct3D's pipeline; the device's own
     * states are put back after.
     */
    void render(Frame &root);
    /**
     * Each face of the meshes in the camera's scene under the point, on the
     * screen as render draws it: the nearest face of each visual, nearest first.
     */
    std::vector<PickHit> pick(int px, int py);

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    // The view's edges on the front plane: left, right, bottom, top.
    std::array<float, 4> plane() const;
    void drawDecal(dx::Device &d, Texture &texture, const Matrix &world, const Matrix &viewProjection) const;
};

/** The Direct3DRM object: it makes the others. */
class Rm : public ComObject {
public:
    Direct3DRM::State *s = nullptr;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
};

} // namespace reluva::x86::rm

namespace reluva::x86 {

/** What a Direct3DRM's objects share. */
struct Direct3DRM::State {
    Win32Process &process;
    Cpu &cpu;
    DirectX::State &dx;
    ComHost com;
    rm::Interfaces interfaces;
    size_t made = 0;
    uint32_t defaultTextureColors = 32;
    uint32_t defaultTextureShades = 16;
    std::string searchPath; // folders, between semicolons
    /** The state of an object whose program is `p`'s, on `d`'s devices. */
    State(Win32Process &p, DirectX &d) : process(p), cpu(p.cpu()), dx(d.state()), com(p) {}

    /** A new object of the program's. */
    template<class T>
    std::shared_ptr<T> make() {
        auto o = std::make_shared<T>();
        o->s = this;
        made++;
        return o;
    }
};

} // namespace reluva::x86
