// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Meshes on the GPU: a frame's vertices uploaded once (each vertex and
// texture coordinate pair once per frame), all frames together (uploadMesh)
// or some at a time as they're drawn (MeshFrames), drawn at a frame, or
// between two, by offsetting into them. Shared by the Maps and Meshes pages.

#include "graphics/gfx3d.h"
#include "engines/unreal/formats/mesh.h"

#include <array>
#include <cstdint>
#include <map>
#include <vector>

namespace reluva::unreal {

/** A mesh uploaded with uploadMesh: its frames' vertices and its draws. */
struct GpuMesh {
    gfx::MeshId mesh = 0;
    int32_t frameVertices = 0; // GPU vertices per frame
    int32_t frames = 0;
    /** The triangles of one texture and set of flags, as a range of indices. */
    struct Batch {
        uint32_t firstIndex = 0;
        uint32_t indexCount = 0;
        int32_t textureIndex = 0;
        uint32_t polyFlags = 0;
    };
    std::vector<Batch> batches;
    // Frame 0's extent, after the mesh's own placement (Scale, Origin,
    // RotOrigin), in Unreal's axes.
    Vec3f center{};
    float radius = 1;
};

/**
 * What's done with an imported-model mesh's turn (Mesh::importAxes):
 * nothing (the packed vertices as stored), the turn onto the float copy,
 * or the opposite turn. The opposite is what stands The Fallen's chairs
 * and people up (CM05_Kira); the others are kept for comparing.
 */
enum class MeshTurn { kNone, kFloatCopy, kReverse };
/** How a MeshTurn is described to the user ("turned the opposite way"). */
const char *meshTurnName(MeshTurn turn);

/**
 * What uploading a mesh needs of its triangles alone (each vertex and
 * texture coordinates once, the triangles by texture and flags): the
 * same for every frame, so worked out once for a mesh posed each frame.
 */
struct MeshTopology {
    std::vector<std::pair<int32_t, std::array<float, 2>>> corners;
    std::vector<uint32_t> indices;
    std::vector<GpuMesh::Batch> batches;
};
/** Works out a mesh's MeshTopology (invisible triangles left out). */
Error buildMeshTopology(const Mesh &mesh, MeshTopology &out);

/**
 * The quarter turns about Z that face The Fallen's imported meshes ahead:
 * with only their import turn they face their right, and 3 (three
 * quarters, i.e. a quarter turn back) faces them ahead.
 */
constexpr int kImportYawQuarters = 3;
/**
 * Uploads a mesh; positions are placed by its Scale, Origin and RotOrigin.
 * Imported meshes are also turned about Z by `yawQuarters` quarter turns
 * (each 16384 of yaw).
 */
Error uploadMesh(gfx::Renderer3D &renderer, const Mesh &mesh, GpuMesh &out, MeshTurn turn = MeshTurn::kReverse,
                 int yawQuarters = kImportYawQuarters);
/**
 * The same with its topology already worked out, of these frames' vertices
 * (Mesh::frame), one after another. `reuse`: an upload of as many frames of
 * this mesh to put them in, in place of its own; it's freed if it can't be.
 */
Error uploadMesh(gfx::Renderer3D &renderer, const Mesh &mesh, const MeshTopology &topology,
                 const std::vector<const Vec3f *> &frames, GpuMesh &out, MeshTurn turn = MeshTurn::kReverse,
                 int yawQuarters = kImportYawQuarters, gfx::MeshId reuse = 0);

/**
 * Where a mesh's packed vertex is, as uploadMesh places it (by Scale and
 * Origin, the import turn, RotOrigin), before the actor's own placement;
 * and a point or vector already in the skeleton's units (Scale applied,
 * from the origin: type 2 attachment points, the precomputed places)
 * turned the same way. Unreal's axes.
 */
///@{
Vec3f placeMeshVertex(const Mesh &mesh, const Vec3f &packed, MeshTurn turn = MeshTurn::kReverse,
                      int yawQuarters = kImportYawQuarters);
Vec3f placeMeshScaled(const Mesh &mesh, const Vec3f &v, MeshTurn turn = MeshTurn::kReverse,
                      int yawQuarters = kImportYawQuarters);
///@}

/**
 * Where an actor puts its mesh: Location + PrePivot, turned by Rotation
 * and within it by PreRotate, scaled by DrawScale; then into the
 * renderer's axes (Y negated).
 */
gfx::Mat4 meshPlacement(const Vec3f &location, const Rotator &rotation, float drawScale, const Vec3f &prePivot,
                        const Rotator &preRotate = {});
/**
 * A scale along the mesh's axes before its RotOrigin turns them (The
 * Fallen's AxisScale: CTV_Quad, turned a quarter, is narrowed along its
 * length), for vertices placed as uploadMesh places them: to go after
 * meshPlacement. An imported mesh's own turn comes before: the scripts
 * scale its beams along X as they're drawn.
 */
gfx::Mat4 meshAxisScaling(const Mesh &mesh, const Vec3f &scale);

/** Which frames to draw: between two, `lerp` of the way to the second. */
struct MeshPose {
    int32_t frame = 0;
    int32_t next = 0;
    float lerp = 0;
};
/**
 * An animation `time` seconds in (looping at its rate); a still frame
 * when the rate is 0. Without the animation, frame 0.
 */
MeshPose poseAt(const Mesh &mesh, const MeshAnimSeq *anim, float time, float startFraction = 0);
/**
 * An animation at `fraction` through it (an actor's AnimFrame: below 0
 * while tweening into it, drawn at its first frame); a loop goes on from
 * its last frame back to its first.
 */
MeshPose poseAtFraction(const Mesh &mesh, const MeshAnimSeq *anim, float fraction, bool loop);

/**
 * A mesh's frames on the GPU, uploaded a lot of kLot at a time, each when
 * it's first drawn. The Fallen's characters have thousands of frames and
 * play few: all at once was up to 290 MB, and half a second, as one came
 * into sight.
 */
class MeshFrames {
public:
    static constexpr int32_t kLot = 16;

    /** Works out the mesh's topology; fails if it has no frames, or nothing of it shows. */
    Error open(const Mesh &mesh);
    /**
     * The upload holding `pose`'s two frames, made if there's none; `pose`
     * is changed to where they are in it. Two that no lot has together (a
     * loop's last and first, a tween's) are uploaded for this draw alone:
     * that's added to `spent`, which the caller frees once it's drawn. The
     * mesh may have got more frames since (borrowNamedAnimation).
     */
    Error at(gfx::Renderer3D &renderer, Mesh &mesh, MeshPose &pose, std::vector<GpuMesh> &spent, GpuMesh &out,
             MeshTurn turn = MeshTurn::kReverse, int yawQuarters = kImportYawQuarters);
    /**
     * An upload of one frame posed elsewhere (LayeredPoser's: frameVerts
     * vertices). It's drawn from until nextFrame(), then used again.
     */
    Error posed(gfx::Renderer3D &renderer, const Mesh &mesh, const Vec3f *vertices, GpuMesh &out,
                MeshTurn turn = MeshTurn::kReverse, int yawQuarters = kImportYawQuarters);
    /** Says the frame that drew the posed ones is done. */
    void nextFrame() { _posedUsed = 0; }
    /** Frees them all. */
    void clear(gfx::Renderer3D &renderer);

private:
    MeshTopology _topology;
    std::map<int32_t, GpuMesh> _lots; // by their first frame / kLot; each with the next one's first frame too
    std::vector<gfx::MeshId> _posed;  // as many as a frame has needed; the first _posedUsed are this frame's
    size_t _posedUsed = 0;
};

/** How a mesh is lit: an ambient and a directed light, or its lights per vertex. */
struct MeshLight {
    gfx::Vec3 ambient{1, 1, 1};
    gfx::Vec3 directed{};
    gfx::Vec3 direction{0, 0, 1}; // in the renderer's axes
    /**
     * An actor's: its lights worked out on each vertex as UE1 does
     * (gfx::DrawCall::vertexLights), not the directed light.
     */
    std::vector<gfx::VertexLight> lights;
    bool perVertex = false;
    float scale = 1;
    float specular = 0;
};

/** Distance fog over what's drawn: its colour, full at `distance` (0 none). */
struct MeshFog {
    std::array<float, 3> color{};
    float distance = 0;
    /**
     * In a fog zone: the frame's volume lights (Renderer3D::setVolumeLights)
     * over it too, as over the level's surfaces there.
     */
    bool volumes = false;
};
/**
 * One of the passes of a MultiTexture actor (Look::MultiTexture): its
 * glow (the alpha of a blended pass; else, below 1, how much of its light
 * it keeps, at least 0.01), unlit (the glow times its ColorFilter instead
 * of its light), a texture in place of every skin, environment mapped,
 * pushed out along its normals (the mesh's own units).
 */
struct MeshPass {
    float glow = 1;
    bool second = false; // the second pass (its light scaled by the raw glow, no floor)
    bool unlit = false;
    gfx::Vec3 unlitColor{1, 1, 1};
    gfx::TextureId texture = 0;
    bool envMap = false;
    float fatness = 0;
};
/**
 * Draws a mesh at a pose: `textures` by texture index (0: untextured),
 * `exposure` as the Maps page's; `style` the actor's (actors.h's
 * kStyle...: translucent, modulated and masked apply to the whole mesh, as
 * its polygons' own flags do to them); `fog` and `pass` if any.
 */
void drawMesh(gfx::Renderer3D &renderer, const GpuMesh &mesh, const gfx::Mat4 &placement, const MeshPose &pose,
              const std::vector<gfx::TextureId> &textures, const MeshLight &light, float exposure, uint8_t style = 1,
              const MeshFog *fog = nullptr, const MeshPass *pass = nullptr);
/**
 * The fog pass over a draw already made (opaque or masked): its colour
 * blended over by distance, where that draw left its depth.
 */
void drawFogOver(gfx::Renderer3D &renderer, const gfx::DrawCall &drawn, const MeshFog &fog);
/**
 * The volume lights' glow and fog over a draw already made (opaque or
 * masked), where that draw left its depth: blended One, OneMinusSrcAlpha.
 */
void drawVolumeOver(gfx::Renderer3D &renderer, const gfx::DrawCall &drawn);
/**
 * How dark a shadow is at each point it falls (in the renderer's world):
 * 1 - min(strength / |distance from `light` - reach|, most) of what's there
 * is left (gfx::ColorSource::kShadow).
 */
struct ShadowShade {
    gfx::Vec3 light{};
    float reach = 0;
    float strength = 0;
    float most = 0;
};
/**
 * A mesh's shadow: drawn through `placement` (its placement, then flattened
 * onto the floor) as a colour multiplying what's there, not written to
 * depth. Overlaps darken once with the renderer's StencilMode::kOnce.
 */
void drawMeshShadow(gfx::Renderer3D &renderer, const GpuMesh &mesh, const gfx::Mat4 &placement, const MeshPose &pose,
                    const ShadowShade &shade);
/**
 * Flattens points onto a plane (n.p = d, in the renderer's axes) along the
 * lines from a point light at `light`: what's then drawn there is the
 * shadow it casts.
 */
gfx::Mat4 planarShadow(const gfx::Vec3 &light, const gfx::Vec3 &n, float d);

} // namespace reluva::unreal
