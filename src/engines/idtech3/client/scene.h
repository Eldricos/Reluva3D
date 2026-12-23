// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/formats/md3.h"
#include "engines/idtech3/render/facing_quads.h"
#include "engines/idtech3/vm/qvm.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::idtech3 {

// What the client game and the menus draw, as they hand it over through
// the renderer's calls they share (Quake III's: DrawStretchPic, then
// ClearScene, AddRefEntityToScene, AddPolyToScene, AddLightToScene and
// RenderScene).

/**
 * 2D: a part of a shader stretched over a rectangle of the screen (in
 * 640x480), tinted.
 */
struct Picture {
    float x;
    float y;
    float w;
    float h;
    float s1;
    float t1;
    float s2;
    float t2;
    int32_t shader; // in the program's shaders
    std::array<float, 4> color;
    // Degrees turned about the top-right corner (x + w, y), as the
    // original's DrawRotatePic: clockwise on the screen, y being down.
    float angle = 0;
};

/**
 * An entity added to the scene: its refEntity_t, kept as the 256 bytes
 * from its address, with the size of the memset that cleared it, if one
 * did (how its size was learnt).
 */
struct SceneEntity {
    std::vector<uint8_t> bytes;
    int32_t clearedSize = 0;
};

/**
 * One RenderScene: it draws the entities added since the last ClearScene
 * or RenderScene from its own view (refdef_t, the 112 bytes the client
 * game clears at start-up: Quake III's without its text): the player's,
 * and others such as the HUD's heads and the menus' models, which don't
 * draw the world.
 */
struct View {
    std::vector<uint8_t> refdef;
    // in entities
    size_t firstEntity = 0;
    size_t entityCount = 0;
    // in polys
    size_t firstPoly = 0;
    size_t polyCount = 0;
    // in lights
    size_t firstLight = 0;
    size_t lightCount = 0;
    bool laGoggles = false; // Scene::laGoggles as it was rendered
    // The pictures drawn before it: it goes over them and under the rest,
    // as the original draws in the order asked.
    size_t picturesBefore = 0;
    // The strings its text0 to text7 surfaces show, when the program's
    // view holds them (Jedi Outcast's multiplayer); otherwise Raven's.
    std::optional<DeformTexts> texts;
};

/** A frame's scenes: everything added to them, and each RenderScene's view of it. */
struct Scene {
    std::vector<SceneEntity> entities; // every one added this frame
    /**
     * A polygon added to the scene (AddPolyToScene): shader, vertex count,
     * the vertices' bytes, 24 each as Quake III's polyVert_t.
     */
    struct Poly {
        int32_t shader = 0;
        int32_t vertexCount = 0;
        std::vector<uint8_t> vertices;
    };
    std::vector<Poly> polys;
    /**
     * A light added to the scene (AddLightToScene): origin, intensity,
     * which is the radius it reaches, and colour.
     */
    struct Light {
        std::array<float, 3> origin{};
        float radius = 0;
        std::array<float, 3> color{};
    };
    std::vector<Light> lights;
    std::vector<uint8_t> view; // set by RenderScene: the last one
    int renders = 0;
    std::vector<View> views;  // every RenderScene, in order
    size_t pending = 0;       // entities from here wait for the next RenderScene
    size_t pendingPolys = 0;  // the same for polygons
    size_t pendingLights = 0; // and lights
    // R_LAGoggles called since the program's last ClearScene (single
    // player's light amplification goggles, jk2sp.exe 0x45fa60; its
    // ClearScene, 0x477910, turns them off: the host's to reset).
    bool laGoggles = false;
    // Their fog's green, drawn at each call, and the seconds of the last
    // scene rendered before it, which its thickness swings by.
    float laGogglesGreen = 0.42f;
    float laGogglesTime = 0;

    /**
     * ClearScene: what was added since the last RenderScene is left out of
     * the next (it stays in the frame's lists).
     */
    void clear();
    /**
     * The calls, with the program's memory and arguments. What lies outside
     * its memory is taken as nothing: an entity without bytes, a polygon
     * without vertices, a light at the origin, the last view again.
     * Polygons keep at most 256 vertices. With `withTexts`, refdef_t goes
     * on with Quake III's eight strings of 32 characters, which text0 to
     * text7 show (jk2mp.exe 0x487f84).
     */
    ///@{
    void addEntity(Qvm &vm, int32_t address, int32_t clearedSize);
    void addPoly(Qvm &vm, int32_t shader, int32_t count, int32_t address);
    void addLight(Qvm &vm, int32_t origin, float intensity, float r, float g, float b);
    void render(Qvm &vm, int32_t refdef, size_t picturesSoFar, bool withTexts = false);
    ///@}
    /** The same from bytes already read (native programs' memory); null for none. */
    ///@{
    void addEntity(const uint8_t *bytes, size_t size, int32_t clearedSize);
    void addPoly(int32_t shader, int32_t count, const uint8_t *vertices);
    void addLight(const std::array<float, 3> &origin, float intensity, float r, float g, float b);
    void render(const uint8_t *refdef, size_t picturesSoFar, const DeformTexts *texts = nullptr);
    ///@}
};

/**
 * The eight strings of 32 characters Jedi Outcast's multiplayer refdef_t
 * goes on with, after the 112 bytes Elite Force's has (jk2mp.exe
 * 0x487f84 copies them); none if they aren't in the program's memory.
 */
std::optional<DeformTexts> refdefTexts(Qvm &vm, int32_t refdef);

/**
 * LerpTag (orientation_t*, model, startFrame, endFrame, frac, tagName):
 * `model`'s tag between two frames, the origin and axes blended (the axes
 * renormalised) as the original renderer does, written at `address`. A
 * tag not found is written at the origin, unrotated.
 * @return 1 if the tag was found, else 0 (also when `address` can't be
 *         written, and nothing is).
 */
int32_t writeLerpTag(Qvm &vm, int32_t address, const Md3Model *model, int32_t startFrame, int32_t endFrame, float frac,
                     const std::string &tagName);

/** The same tag as 12 floats (origin, then the three axes); whether found. */
bool lerpTag(const Md3Model *model, int32_t startFrame, int32_t endFrame, float frac, const std::string &tagName,
             std::array<float, 12> &out);

constexpr int32_t kRefdefSize = 112;    // the client game clears this much of cg.refdef
constexpr int32_t kRefEntityKept = 256; // bytes kept of each refEntity_t

} // namespace reluva::idtech3
