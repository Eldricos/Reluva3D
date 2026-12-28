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

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86::dx {
class LegacyViewport;
}

namespace reluva::x86::rm {

/** D3DRM_OK and the D3DRMERR_ results. */
///@{
constexpr uint32_t kRmOk = 0;
constexpr uint32_t kRmErrBadObject = 0x8876030du;
constexpr uint32_t kRmErrFaceUsed = 0x88760310u;
constexpr uint32_t kRmErrNotFound = 0x88760311u;
constexpr uint32_t kRmErrFileNotFound = 0x88760313u;
constexpr uint32_t kRmErrBadFile = 0x88760314u;
constexpr uint32_t kRmErrBadDevice = 0x88760315u;
constexpr uint32_t kRmErrBadValue = 0x88760316u;
constexpr uint32_t kRmErrPending = 0x8876031cu;
constexpr uint32_t kRmErrNotEnoughData = 0x8876031du;
constexpr uint32_t kRmErrBadPmData = 0x88760325u;
constexpr uint32_t kRmErrBoxNotSet = 0x88760324u;
///@}

/** D3DRMRENDERQUALITY's: Gouraud shaded, and flat; lit and solid. */
///@{
constexpr uint32_t kQualityGouraud = 0x1 | 0x8 | 0x80;
constexpr uint32_t kQualityFlat = 0x8 | 0x80;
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
    ComInterface meshBuilder;
    ComInterface meshBuilder2;
    ComInterface face;
    ComInterface wrap;
    ComInterface animation;
    ComInterface animationSet;
    ComInterface shadow;
    ComInterface userVisual;
    ComInterface progressiveMesh;
    ComInterface interpolator;
    // The arrays, handed out only: never asked for by an IID.
    ComInterface pickedArray;
    ComInterface picked2Array;
    ComInterface deviceArray;
    ComInterface viewportArray;
    ComInterface frameArray;
    ComInterface faceArray;
    ComInterface lightArray;
    ComInterface visualArray;
    ComInterface objectArray;
    Interfaces();
    /** Every interface above, each given its vtable as the object's made. */
    std::vector<ComInterface *> all();
};

class Mesh;

/** What every Retained Mode object has (IDirect3DRMObject): a name, the program's data, callbacks for when it goes. */
class RmObject : public ComObject {
public:
    Direct3DRM::State *s = nullptr;
    std::string name;
    uint32_t appData = 0;
    /** AddDestroyCallback's: a function and its argument. */
    std::vector<std::pair<uint32_t, uint32_t>> destroyCallbacks;

    /** Its class's name, as GetClassName gives it. */
    virtual const char *className() const = 0;
    /** A copy of it, for Clone; null for a kind that isn't copied. */
    virtual std::unique_ptr<RmObject> copy() const { return nullptr; }
    /**
     * What's drawn of it, if it's a kind of mesh; else null. A builder's is
     * made when asked, and kept until the builder changes.
     * @param flat For flat shading: every face with its own normal, if it knows them.
     */
    virtual Mesh *mesh(bool flat);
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
 * is handed out as `element`, or, with none, as a visual, or an object if
 * it's not one.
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
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Light>(*this); }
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
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Material>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** A texture: a DirectDraw surface's pixels, drawn on what it's put on. */
class Texture : public RmObject {
public:
    std::shared_ptr<dx::Surface> surface;
    uint32_t image = 0; // the D3DRMIMAGE it was made from; 0 for one made from a surface
    uint32_t colors = 0;
    uint32_t shades = 0;
    float decalWidth = 1; // model units
    float decalHeight = 1;
    int decalOriginX = 0; // the texture's pixels, from its top-left corner (inferred)
    int decalOriginY = 0;
    uint32_t decalScale = 1;
    uint32_t decalTransparency = 0;
    uint32_t decalTransparentColor = 0;

    /**
     * Makes it from a D3DRMIMAGE, whose pixels are used where they are, as
     * the documentation has it: a program may draw in them.
     * @return D3DRM_OK, or D3DRMERR_BADVALUE if it isn't one it can draw.
     */
    uint32_t initFromImage(Cpu &c, uint32_t address);
    /**
     * Makes it from a picture's file: a BMP, one without its file header
     * (a bitmap resource), or a PPM (P6).
     * @param inverted Its rows bottom to top, as the first IDirect3DRMTexture has them.
     */
    uint32_t initFromFile(Cpu &c, const std::vector<uint8_t> &bytes, bool inverted);
    /** The same, from a file by its name, and from a resource's HRSRC, or module, name and type. */
    ///@{
    uint32_t initFromName(Cpu &c, const std::string &name, bool inverted);
    uint32_t initFromResource(Cpu &c, uint32_t handle, bool inverted);
    uint32_t initFromResource(Cpu &c, uint32_t module, uint32_t resource, uint32_t type);
    ///@}
    /** What's drawn: its surface, or that with the mip levels made for it (GenerateMIPMap). */
    const std::shared_ptr<dx::Surface> &drawn() const { return _levels ? _levels : surface; }

    const char *className() const override { return "Texture"; }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Texture>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    // The image's palette, read again.
    void readPalette(Cpu &c);
    void makeLevels();
    // The image's memory when a file's or a resource's, shared by its clones.
    std::shared_ptr<void> _imageMemory;
    std::shared_ptr<dx::Surface> _levels;
};

/** A box: its smallest and largest corners (a D3DRMBOX). */
struct Box {
    Vector low{};
    Vector high{};
    /** Makes it reach `p` too. */
    void add(const Vector &p);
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
        bool vertexColors = false; // its vertices' colours are drawn, not its own
        uint32_t mapping = 0;
        uint32_t quality = kQualityGouraud;
        std::shared_ptr<Material> material;
        std::shared_ptr<Texture> texture;
        std::vector<uint32_t> faceIds; // each face's number in the builder it's of; none if it's of none
    };
    std::vector<Group> groups;
    bool deviceQuality = false; // drawn at the lower of its quality and the device's, as a builder's is

    Mesh *mesh(bool flat) override;

    const char *className() const override { return "Mesh"; }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Mesh>(*this); }
    const ComInterface *query(const std::string &iid) override;

    /**
     * The box around every group's vertices, made when asked and
     * forgotten when the mesh changes; none if empty.
     */
    const std::optional<Box> &bounds();

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    std::optional<Box> _bounds;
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
    bool wrapU = false; // SetTextureTopology's, for its own texture
    bool wrapV = false;
    uint32_t sortMode = 0;
    uint32_t zbufferMode = 0;
    std::shared_ptr<Material> material;
    // Its motion at each Move, in its parent's terms: how far it goes, and
    // the axis through its own origin it turns about, by an angle in radians.
    Vector velocity{};
    Vector spinAxis{0, 0, 1};
    float spin = 0;
    /** AddMoveCallback's: called as Move comes to the frame, or once it's been to its children. */
    struct MoveCallback {
        uint32_t function = 0;
        uint32_t argument = 0;
        bool after = false;
    };
    std::vector<MoveCallback> moveCallbacks;
    std::optional<Box> box; // SetBox's: with boxEnabled, nothing in the frame is drawn while it's out of view
    bool boxEnabled = false;
    // SetAxes's: which of its directions are its front and its up.
    Vector front{0, 0, 1};
    Vector up{0, 1, 0};
    bool inheritAxes = true;
    // a scene's
    uint32_t background = 0;
    std::shared_ptr<Texture> backgroundImage;
    std::shared_ptr<dx::Surface> backgroundDepth;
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
    /** Its front and up, in its own terms: its own, or its parent's if it inherits them. */
    std::array<Vector, 2> axes() const;
    /** Move: turns and moves it and the frames in it by `delta` of their motions, calling the move callbacks. */
    void move(Cpu &c, float delta);
    /** The box around the meshes in it and its children, in its own terms; none if there are none. */
    std::optional<Box> hierarchyBox();

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    // A reference frame's world transform; with none, the frame's parent's.
    Matrix reference(uint32_t pointer) const;
    Matrix parentWorld() const;
    // Turns it so its front and up point as given, in its parent's terms.
    void orient(const Vector &direction, const Vector &upward);
    void lookAt(const Frame &target, uint32_t referencePointer, uint32_t constraint);
    // Its methods on its motion, and those IDirect3DRMFrame2 adds; nothing for any other.
    std::optional<uint32_t> motionMethod(std::string_view m, Cpu &c);
    std::optional<uint32_t> boxMethod(std::string_view m, Cpu &c);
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
    uint32_t quality = kQualityFlat;
    uint32_t textureQuality = 0; // D3DRMTEXTURE_NEAREST
    uint32_t shades = 32;
    uint32_t bufferCount = 1;
    uint32_t renderMode = 0;
    bool dither = true;
    std::vector<std::pair<uint32_t, uint32_t>> updateCallbacks; // function, argument
    uint32_t trianglesDrawn = 0; // since it was made; those facing away counted, those out of view not
    uint32_t window = 0;         // made from a clipper: the window Update shows its picture in

    const char *className() const override { return "Device"; }
    const ComInterface *query(const std::string &iid) override;
    /** Its surface's size; 0 without one. */
    ///@{
    int width() const { return d3d && d3d->target ? d3d->target->d.width : 0; }
    int height() const { return d3d && d3d->target ? d3d->target->d.height : 0; }
    ///@}
    /** Sets it on a Direct3D device, as the program's pointers name it. */
    uint32_t init(uint32_t direct3d, uint32_t direct3dDevice);
    /**
     * Sets it on a device of its own, of the kind the GUID at `guid` says
     * (none: the default), drawing to a surface.
     */
    uint32_t initFromSurface(Cpu &c, uint32_t guid, const std::shared_ptr<dx::Surface> &surface);
    /** The same, drawing to a surface of its own, which Update shows in the clipper's window. */
    uint32_t initFromClipper(Cpu &c, uint32_t clipper, uint32_t guid, int width, int height);
    /** Update: shows its picture, if it's the device's to show, and calls the update callbacks. */
    void update(Cpu &c);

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
    Vector position{}; // RayPick's: in the ray's frame's terms
    // RayPick's only
    float distance = 0; // along the ray, in lengths of its direction
    float u = 0;
    float v = 0;
    Vector normal{};
    uint32_t color = 0;
};

/** D3DRMMAP_: a texture's coordinates go round in u and v, and are corrected for perspective. */
///@{
constexpr uint32_t kMapWrapU = 1;
constexpr uint32_t kMapWrapV = 2;
constexpr uint32_t kMapPerspective = 4;
///@}

/** A mesh builder's vertices and normals, numbered apart, which its faces share. */
struct Geometry {
    std::vector<Mesh::Vertex> vertices; // without their normals
    std::vector<Vector> normals;
    uint64_t version = 1; // changes with anything drawn: these, or a face
};
/** A face's vertex without a normal: it's drawn with the face's. */
constexpr uint32_t kNoNormal = ~0u;

/** A mesh builder's face; or one made on its own, with vertices of its own until it's added to one. */
class Face : public RmObject {
public:
    /** Its vertex, and that one's normal, by their numbers in the geometry. */
    struct Corner {
        uint32_t vertex;
        uint32_t normal;
    };
    std::vector<Corner> corners;
    std::shared_ptr<Geometry> geometry = std::make_shared<Geometry>();
    bool inMesh = false;
    uint32_t color = 0xffffffff;
    uint32_t mapping = 0; // kMapWrapU and kMapWrapV
    std::shared_ptr<Texture> texture;
    std::shared_ptr<Material> material;

    const char *className() const override { return "Face"; }
    std::unique_ptr<RmObject> copy() const override;
    const ComInterface *query(const std::string &iid) override;
    /** Towards where it's seen from: where its vertices go round clockwise. */
    Vector normal() const;
    /** A corner's normal, or the face's if it has none. */
    Vector normalAt(size_t corner) const;
    /** Takes another's colour, texture, material and topology. */
    void look(const Face &from) {
        color = from.color;
        mapping = from.mapping;
        texture = from.texture;
        material = from.material;
    }

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** An IDirect3DRMMeshBuilder: a mesh whose faces and vertices can each be changed. */
class MeshBuilder : public RmObject {
public:
    std::shared_ptr<Geometry> geometry = std::make_shared<Geometry>();
    std::vector<std::shared_ptr<Face>> faces;
    uint32_t colorSource = 0; // D3DRMCOLORSOURCE: 0 the faces', 1 the vertices'
    bool perspective = false;
    uint32_t quality = kQualityGouraud;

    const char *className() const override { return "MeshBuilder"; }
    std::unique_ptr<RmObject> copy() const override;
    const ComInterface *query(const std::string &iid) override;
    Mesh *mesh(bool flat) override { return &shape(flat); }

    /** A face of its own with no vertices yet. */
    std::shared_ptr<Face> newFace();
    /** Copies of another's faces and vertices; a mesh's, each taken by `to`; and a frame's. */
    ///@{
    void add(const MeshBuilder &from);
    void add(const Mesh &mesh, const Matrix &to);
    void add(Frame &frame);
    ///@}
    /**
     * Each vertex's normal, the mean of its faces'.
     * @param crease The angle, in radians, from which two faces that meet at an edge don't share theirs.
     */
    void generateNormals(std::optional<float> crease);

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    // The mesh it makes, and the geometry's version then; [1] with every
    // face's own normal.
    struct Shape {
        std::unique_ptr<Mesh> mesh;
        uint64_t version = 0;
    };
    Shape _shapes[2];

    // Its methods on its faces, and on its vertices; nothing for any other.
    std::optional<uint32_t> facesMethod(std::string_view m, Cpu &c);
    std::optional<uint32_t> verticesMethod(std::string_view m, Cpu &c);
    uint32_t addFaces(Cpu &c);
    uint32_t getVertices(Cpu &c) const;
    // Vertices the same in everything made one.
    void compact();
    Mesh &shape(bool flat);
};

/** An IDirect3DRMWrap: how texture coordinates are laid over an object. */
class Wrap : public RmObject {
public:
    uint32_t type = 0; // D3DRMWRAPTYPE
    std::shared_ptr<Frame> reference;
    Vector origin{};
    Vector direction{0, 0, 1};
    Vector up{0, 1, 0};
    std::array<float, 2> textureOrigin{};
    std::array<float, 2> textureScale{1, 1};

    const char *className() const override { return "Wrap"; }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Wrap>(*this); }
    const ComInterface *query(const std::string &iid) override;
    /** Init's arguments, read from the call, as CreateWrap's first ones are too. */
    uint32_t init(Cpu &c);

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    std::array<float, 2> coordinates(const Vector &position, const Vector &normal) const;
    // Sets the coordinates of a face's, mesh's or builder's vertices, each taken by `toReference` first.
    uint32_t apply(RmObject *object, const Matrix &toReference) const;
};

/** Keys, in time's order. */
template<class Value>
struct Keys {
    std::vector<float> times;
    std::vector<Value> values;
    /** Adds one, in place of any there at its time. */
    void add(float time, const Value &value) {
        const auto at = std::lower_bound(times.begin(), times.end(), time) - times.begin();
        if (size_t(at) < times.size() && times[size_t(at)] == time) {
            values[size_t(at)] = value;
            return;
        }
        times.insert(times.begin() + at, time);
        values.insert(values.begin() + at, value);
    }
    /** Takes out the one at a time; false if there's none. */
    bool remove(float time) {
        const auto at = std::find(times.begin(), times.end(), time) - times.begin();
        if (size_t(at) == times.size())
            return false;
        times.erase(times.begin() + at);
        values.erase(values.begin() + at);
        return true;
    }
};

/** An animation: a frame's scale, rotation and position at certain times, set to those between as time goes. */
class Animation : public RmObject {
public:
    uint32_t options = 0x1 | 0x4; // D3DRMANIMATION_OPEN, LINEARPOSITION
    std::shared_ptr<Frame> frame;
    Keys<Vector> positions;
    Keys<Vector> scales;
    Keys<Quaternion> rotations;

    const char *className() const override { return "Animation"; }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Animation>(*this); }
    const ComInterface *query(const std::string &iid) override;
    /** Puts its frame where it is at a time. */
    void setTime(float time) const;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** An animation set: animations that share their time. */
class AnimationSet : public RmObject {
public:
    std::vector<std::shared_ptr<Animation>> animations;

    const char *className() const override { return "AnimationSet"; }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<AnimationSet>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** A shadow: a visual's, cast by a light on a plane of the scene. */
class Shadow : public RmObject {
public:
    std::shared_ptr<RmObject> visual;
    std::shared_ptr<Light> light;
    Vector point{};
    Vector normal{0, 1, 0};

    const char *className() const override { return "Shadow"; }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Shadow>(*this); }
    const ComInterface *query(const std::string &iid) override;
    /** Init's arguments, read from the call, as CreateShadow's first ones are too. */
    uint32_t init(Cpu &c);
    /**
     * Adds a mesh's shadow to a group of faces, in the scene's terms.
     * @param world The mesh's place in the scene.
     * @param from Where the light is; or with `directional`, which way it shines.
     */
    void cast(const Mesh &mesh, const Matrix &world, const Vector &from, bool directional, Mesh::Group &onto) const;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** A user visual: drawn by a function of the program's (D3DRMUSERVISUALCALLBACK). */
class UserVisual : public RmObject {
public:
    uint32_t function = 0;
    uint32_t argument = 0;

    const char *className() const override { return "UserVisual"; }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<UserVisual>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/** A progressive mesh: always as one whose data hasn't come, since what its files hold isn't documented. */
class ProgressiveMesh : public RmObject {
public:
    uint32_t quality = kQualityGouraud;
    uint32_t result = kRmOk;      // Load's
    std::vector<uint32_t> events; // RegisterEvents's

    const char *className() const override { return "ProgressiveMesh"; }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;
};

/**
 * An interpolator: has the interfaces of a kind of object besides its own,
 * and keeps the calls made to them as keys, for Interpolate to make on real
 * ones with values between.
 */
class Interpolator : public RmObject {
public:
    /** The calls of one method that differ only in what's blended. */
    struct Chain {
        const ComInterface *iface = nullptr;
        size_t method = 0;
        const char *arguments = ""; // what each is (retained_interpolator.cpp)
        std::vector<uint32_t> same; // those that aren't blended
        Keys<std::vector<float>> keys;
    };
    const char *kind; // "Frame", "Viewport", "Mesh", "Light", "Material", "Texture"
    float index = 0;
    std::vector<Chain> chains;
    std::vector<std::shared_ptr<RmObject>> attached;

    explicit Interpolator(const char *of) : kind(of), _name(std::string(of) + "Interpolator") {}
    const char *className() const override { return _name.c_str(); }
    std::unique_ptr<RmObject> copy() const override { return std::make_unique<Interpolator>(*this); }
    const ComInterface *query(const std::string &iid) override;

protected:
    std::optional<uint32_t> method(std::string_view m, const ComInterface &iface, Cpu &c) override;

private:
    std::string _name;
    bool _busy = false;
    // The interfaces of the kind of object it's for.
    std::vector<const ComInterface *> kinds() const;
    // Whether an object can be attached: one of its kind, or an interpolator.
    bool takes(RmObject &o) const;
    // A call to one of `kinds`, kept.
    uint32_t keep(std::string_view m, const ComInterface &iface, Cpu &c);
    void setIndex(float to);
    // On `object`, or with none on those attached.
    void apply(float at, const std::shared_ptr<RmObject> &object, uint32_t options);
    void call(const Chain &chain, const KeyWeights &w, const std::shared_ptr<RmObject> &to, bool vertexColors) const;
};

/** What the Load methods share of their arguments. */
struct LoadFrom {
    uint32_t source = 0;          // a name, a D3DRMLOADRESOURCE or a D3DRMLOADMEMORY, by the options
    uint32_t which = 0;           // a name or a DWORD's place, by the options
    uint32_t options = 0;         // D3DRMLOAD_
    uint32_t textureFunction = 0; // D3DRMLOADTEXTURECALLBACK
    uint32_t textureArgument = 0;
    std::shared_ptr<Frame> parent; // an animation set's frames'
};
/**
 * The Load methods: makes objects from a .x file (docs/common/x-files.md):
 * a mesh into a builder, a frame, with the frames and meshes in it, as a
 * child of one, or an animation set into one.
 * @return D3DRM_OK or a D3DRMERR_.
 */
///@{
uint32_t loadMesh(const LoadFrom &from, MeshBuilder &into, Direct3DRM::State &s);
uint32_t loadFrame(const LoadFrom &from, const std::shared_ptr<Frame> &into, Direct3DRM::State &s);
uint32_t loadAnimations(const LoadFrom &from, AnimationSet &into, Direct3DRM::State &s);
/** Those of the `count` kinds whose IIDs' addresses are at `kinds`, each handed to `function` with `argument`. */
uint32_t loadObjects(const LoadFrom &from, uint32_t kinds, uint32_t count, uint32_t function, uint32_t argument,
                     Direct3DRM::State &s);
///@}
/**
 * The Save methods: writes a builder, or a frame and what's in it, as a .x file.
 * @param format D3DRMXOFFORMAT: 0 binary, 2 text.
 * @param contents D3DRMSAVEOPTIONS: what's written besides the vertices and faces.
 */
///@{
uint32_t saveMesh(MeshBuilder &mesh, const std::string &path, uint32_t format, uint32_t contents);
uint32_t saveFrame(Frame &frame, const std::string &path, uint32_t format, uint32_t contents);
///@}

/** A frame where it's drawn: its world transform, and the frames from the root down to it. */
struct Placed {
    Frame *frame;
    Matrix world;
    std::vector<Frame *> path;
};
/**
 * `root`, its own transform to where it's placed being `world`, the frames
 * in it, and those made its visuals. In the order they're drawn: a frame,
 * its frames made visuals, then its children, each in the order added, each
 * before what's in it (inferred: the order a scene with translucent faces shows).
 * @param view The world to clip space, to leave out the frames whose boxes
 *        (Frame::box) are out of view, and what's in them; none to have them all.
 */
std::vector<Placed> place(Frame &root, const Matrix &world, const Matrix *view = nullptr);
/** Whether a box, taken to clip space by `m`, is wholly outside the view: all its corners beyond one of its planes. */
bool outside(const Box &box, const Matrix &m);

/** RayPick: what a ray, in `reference`'s terms, meets of the meshes in `root`, nearest first; `flags` D3DRMRAYPICK_. */
std::vector<PickHit> rayPick(Frame &root, const Matrix &reference, const Vector &from, const Vector &direction,
                             uint32_t flags);

/** What a pick found, nearest first (IDirect3DRMPickedArray, and Picked2Array for RayPick's). */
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

    /** Sets it on a device: a rectangle of it, seen through a camera. */
    uint32_t init(uint32_t devicePointer, uint32_t cameraPointer, const std::array<uint32_t, 4> &rectangle);
    /** Its rectangle set to the camera's scene's background, and its depth to the far plane. */
    void clear();
    /** The world to the camera's terms: x right, y up, z ahead. */
    Matrix view() const;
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
    std::shared_ptr<dx::LegacyViewport> _direct3d; // GetDirect3DViewport's, once asked for
    void drawDecal(dx::Device &d, Texture &texture, const Matrix &world, const Matrix &viewProjection) const;
};

/** The Direct3DRM object: it makes the others. */
class Rm : public ComObject {
public:
    Direct3DRM::State *s = nullptr;
    const ComInterface *query(const std::string &iid) override;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;

private:
    // Its methods that make devices, and those on objects of any kind;
    // nothing for any other.
    std::optional<uint32_t> deviceMethod(std::string_view m, const ComInterface &as, Cpu &c) const;
    std::optional<uint32_t> objectsMethod(std::string_view m, Cpu &c) const;
    std::optional<uint32_t> meshMethod(std::string_view m, Cpu &c) const;
    std::shared_ptr<RmObject> makeByClass(const std::string &id) const;
    void tick(Cpu &c, float delta) const;
};

/** d3drm.dll's functions on colours, vectors, quaternions and matrices (retained_functions.cpp). */
void provideFunctions(Win32Process &process);

} // namespace reluva::x86::rm

namespace reluva::x86 {

/** What a Direct3DRM's objects share. */
struct Direct3DRM::State {
    Win32Process &process;
    Cpu &cpu;
    DirectX::State &dx;
    bool closing = false; // the program is over: nothing of its own to call
    ComHost com;
    rm::Interfaces interfaces;
    size_t objectsMade = 0;
    uint32_t defaultTextureColors = 32;
    uint32_t defaultTextureShades = 16;
    std::string searchPath;                         // folders, between semicolons
    std::vector<std::weak_ptr<rm::RmObject>> alive; // the program's, in the order made
    // Those nothing holds any more but whose destroy callbacks are still to
    // be called, which take the object itself.
    std::vector<std::shared_ptr<rm::RmObject>> leaving;
    size_t pruneAt = 64; // how many `alive` may hold before those gone are taken out
    /** The state of an object whose program is `p`'s, on `d`'s devices. */
    State(Win32Process &p, DirectX &d) : process(p), cpu(p.cpu()), dx(d.state()), com(p) {}

    /** A new object of the program's. */
    template<class T>
    std::shared_ptr<T> make() {
        return std::static_pointer_cast<T>(adopt(std::make_unique<T>()));
    }
    /** An object just made, as one of the program's. */
    std::shared_ptr<rm::RmObject> adopt(std::unique_ptr<rm::RmObject> object);
    /** Calls the destroy callbacks of the objects that have gone since it last was. */
    void tellLeaving();
    /** Those of one kind still alive, in the order made. */
    template<class T>
    std::vector<std::shared_ptr<T>> every() const {
        std::vector<std::shared_ptr<T>> found;
        for (const auto &w : alive)
            if (auto o = std::dynamic_pointer_cast<T>(w.lock()))
                found.push_back(std::move(o));
        return found;
    }

    /**
     * Puts an object's pointer where the program asked for it (0 for none),
     * with a reference for the program to release: a new object's first, or
     * one more.
     * @return D3DRM_OK, or D3DRMERR_BADVALUE if `out` isn't memory.
     */
    ///@{
    uint32_t give(uint32_t out, const std::shared_ptr<ComObject> &object, const ComInterface &iface);
    uint32_t giveNew(uint32_t out, const std::shared_ptr<ComObject> &object, const ComInterface &iface);
    ///@}
    /** As give, one of DirectDraw's or Direct3D's objects, whose pointers are the DirectX stand-in's. */
    uint32_t giveDirectX(uint32_t out, const std::shared_ptr<ComObject> &object, const ComInterface &iface);
    /** As give, an array of `items` (IDirect3DRM...Array, `kind`), each handed out as `element`. */
    uint32_t giveArray(uint32_t out, const ComInterface &kind, const ComInterface *element,
                       std::vector<std::shared_ptr<ComObject>> items);
    /** A whole file, found in the current folder or the search path's; nothing if it isn't in any. */
    std::optional<std::vector<uint8_t>> readFile(const std::string &name) const;
    /** A copy of the program's memory there; nothing if it isn't all its own. */
    std::optional<std::vector<uint8_t>> readMemory(uint32_t address, uint32_t size) const;
    /** Calls a function of the program's; what it returns, 0 if it failed. */
    uint32_t call(uint32_t function, const std::vector<uint32_t> &args) const;
    /** The same, its first argument an object, kept for as long as it runs. */
    uint32_t callWith(uint32_t function, const std::shared_ptr<ComObject> &object, const ComInterface &iface,
                      std::vector<uint32_t> args);
};

} // namespace reluva::x86
