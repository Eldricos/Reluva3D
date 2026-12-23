// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/client/ref_entity.h"
#include "engines/idtech3/client/scene.h"
#include "engines/idtech3/raven/random.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/render/model_cache.h"
#include "engines/idtech3/render/shader_cache.h"
#include "engines/idtech3/vm/vm_services.h"
#include "engines/idtech3/render/world_renderer.h"

#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::idtech3 {

/**
 * refdef_t's flag for views without the level (the HUD's heads, the
 * menus' models).
 */
constexpr int32_t kNoWorldModel = 1;

/**
 * A value at byte `at` of a structure a program handed over, kept as
 * bytes; 0 where the bytes end.
 */
///@{
int32_t readInt(const std::vector<uint8_t> &bytes, size_t at);
float readFloat(const std::vector<uint8_t> &bytes, size_t at);
gfx::Vec3 readVec(const std::vector<uint8_t> &bytes, size_t at);
///@}

/**
 * Draws what a game program (the client game, the menus) hands over:
 * its 2D pictures, and each RenderScene's view of its entities, polygons
 * and lights, the level with it when the view has it.
 */
class SceneDrawer {
public:
    // The C library's rand() its draws come from (electricity's kinks, the
    // saber's hilt); unset, its own.
    std::function<int32_t()> rand;
    // Electricity shaped as single player's renderer does (raven::spElectricityStrips).
    bool singlePlayerBolts = false;
    // Single player's bolts: how many times each step is split (2 - r_lodbias, 0x4860b0).
    int boltDepth = 2;
    // r_lodbias: single player's lathes are coarser by it (jk2sp.exe 0x486ab8).
    int lodBias = 0;

    /**
     * Drawing with `renderer` and the caches, which must outlive it.
     * @param layout How the game lays out the entities it adds (kept by
     *        reference).
     */
    SceneDrawer(gfx::Renderer3D &renderer, ShaderCache &shaders, ModelCache &models, const RefEntityLayout &layout)
        : _r(renderer), _shaders(shaders), _models(models), _layout(layout) {}
    ~SceneDrawer();
    SceneDrawer(const SceneDrawer &) = delete;
    SceneDrawer &operator=(const SceneDrawer &) = delete;

    /** The program's handles, by which it names models, skins and shaders. */
    struct Handles {
        const HandleTable *models = nullptr;
        const HandleTable *skins = nullptr;
        const HandleTable *shaders = nullptr;
    };
    /**
     * Draws with a program's handles. Each program's handles have their own
     * caches (the game's shader 5 isn't the menus' shader 5): switching
     * keeps the other's.
     */
    void setHandles(const Handles &handles);
    /**
     * Forgets what the handles were loaded as (a new program, or the
     * caches cleared).
     */
    void reset();

    /**
     * Pictures [first, last) over the frame, in the program's screen
     * (screenW x screenH, scaled to the frame); `time` in seconds.
     */
    void drawPictures(const std::vector<Picture> &pictures, size_t first, size_t last, int screenW, int screenH,
                      float time);
    // Pictures whose shader is one of the renderer's materials (the
    // engine's own, as its console), the same way.
    void drawMaterialPictures(const std::vector<Picture> &pictures, int screenW, int screenH, float time);

    /**
     * An RGBA image (cols x rows, rows top first) over (x, y, w, h) of the
     * program's screen: a movie's frame, a saved game's picture.
     */
    void drawImage(const uint8_t *rgba, int cols, int rows, float x, float y, float w, float h, int screenW,
                   int screenH);
    /**
     * Loads the models and skins the program has registered so far, ahead
     * of drawing them (as its loading screen updates, so the loading takes
     * place there, stage by stage, as the original's).
     */
    void preload();
    /**
     * Each frame, before drawing: images' textures from a few frames ago
     * (the GPU done with them) are let go.
     */
    void newFrame();

    /**
     * `view` of `scene`, its rectangle (refdef_t's x, y, width, height in
     * the program's screen) scaled to the frame. With the level (`world`,
     * `grid`) unless the view says it has none; then lit as the original
     * lights models without one. After beginFrame(); `firstView` says
     * whether depths are already clear. `time` in seconds is the shaders'
     * clock; dynamic lights only if `dynamicLights`.
     */
    void drawView(const Scene &scene, const View &view, int screenW, int screenH, float time, bool firstView,
                  WorldRenderer *world, const LightGrid *grid, bool dynamicLights);

    /**
     * Triangles (three vertices each) drawn with `material` over everything
     * else by the next view with the level: the weather. In the world, or
     * with `ownView` in a projection of their own (`viewProj`, from the eye).
     */
    struct WorldEffectBatch {
        int material = -1;
        std::vector<gfx::Vertex> vertices;
        bool ownView = false;
        gfx::Mat4 viewProj{};
    };
    /** The weather to draw (see WorldEffectBatch). */
    void setWorldEffects(std::vector<WorldEffectBatch> batches);
    // Whether the weather waits for drawWorldEffectsOver() rather than
    // being drawn by the next view with the level.
    bool worldEffectsLast = false;
    /**
     * The weather set, drawn as the last view drawn sees it, over all
     * drawn since (the HUD, menus and console).
     */
    void drawWorldEffectsOver(float time);
    // cg_shadows: 2 darkens what models hide from their light, by stencil
    // volumes; 3 lays each model flagged with a shadow plane
    // (refent::kShadowPlane) flat on that plane.
    int shadows = 0;
    // Whether mode 2's models need the shadow plane flag too, as single
    // player's renderer has it (jk2sp.exe 0x474784); multiplayer's casts
    // from every model, as Quake III's (jk2mp.exe 0x477ecc).
    bool volumesNeedPlane = true;
    // The volumes' sort, their stencil shadow shader's: Jedi Outcast's
    // (jk2sp.exe 0x4802a9), or Quake III's 14 (stvoyHM.exe 0x468892,
    // stvoy.exe 0x459604).
    float volumeSort = 19;
    /**
     * This frame's light amplification goggles' fog (null: none), for the
     * views the program rendered with them on (View::laGoggles).
     */
    void setGogglesFog(const ShaderCache::Fog *fog) {
        _gogglesFog = fog ? std::optional<ShaderCache::Fog>(*fog) : std::nullopt;
    }

    /**
     * What the last view drew, for the info line: where from, its models,
     * effects and dynamic lights, and the entities of kinds not drawn.
     */
    ///@{
    const gfx::Vec3 &eye() const { return _eye; }
    size_t placedCount() const { return _placed.size(); }
    size_t effectCount() const { return _effects.size(); }
    size_t lightCount() const { return _lights.size(); }
    int otherEntities() const { return _otherEntities; }
    ///@}
    /**
     * The last view's effects (sprites, beams, marks) by shader, the most
     * first: "name x count, ...", the first four.
     */
    std::string effectSummary() const;
    // What's drawn of the program's entities (the original's
    // r_drawentities, and Reluva's own switch for effects alone).
    bool showModels = true;
    bool showEffects = true;
    // A Ghoul2 instance's models posed for a time (ms), for entities that
    // name one (Jedi Outcast's); unset, they aren't drawn.
    std::function<bool(int32_t instance, int32_t time, std::vector<Ghoul2Pose> &out)> ghoul2Poses;
    /** How many mirror and portal views it has drawn, for the info line. */
    int portalViews() const { return _portalViews; }
    /** The models the last view couldn't draw, by name. */
    const std::set<std::string> &unloadable() const { return _unloadable; }

private:
    void placeEntities(const Scene &scene, const View &view, const LightGrid &grid, float time);
    void addEffect(const std::vector<uint8_t> &entity, const gfx::Vec3 &left, const gfx::Vec3 &up, float time);
    // Jedi Outcast's electricity, into the effect vertices and indices.
    void addRavenBolt(const std::vector<uint8_t> &entity, const gfx::Vec3 &origin);
    void addCylinder(const std::vector<uint8_t> &entity, const gfx::Vec3 &origin);
    void addLathe(const std::vector<uint8_t> &entity, const gfx::Vec3 &origin);
    void addClouds(const std::vector<uint8_t> &entity, const gfx::Vec3 &origin);
    // An effect's vertex, coloured `rgba` (bytes r, g, b, a); its index.
    uint32_t effectVertex(const gfx::Vec3 &pos, float s, float t, const std::array<uint8_t, 4> &rgba);
    void drawEffects(float time, float sortMin, float sortMax);
    // Shadow mode 2: the volumes of the models `casts` picks counted in
    // the stencil, and then what they counted darkened (in a mirror's or
    // portal's view, only inside its mark).
    struct Placed;
    void drawShadowVolumes(const std::function<bool(const Placed &)> &casts, bool throughPortal);
    void drawWorldEffects(float time);
    // Whether a model so flagged casts a volume (0x474770, 0x467546): one
    // not kept in front or flagged with none, with a shadow plane where
    // that's needed.
    bool castsVolume(int32_t flags) const {
        return shadows == 2 && (!volumesNeedPlane || (flags & refent::kShadowPlane)) &&
               !(flags & (refent::kNoShadow | refent::kDepthHack));
    }
    void darkenShadowed(bool throughPortal);
    // A quad over the whole viewport in `state` and `color`.
    void drawViewQuad(const gfx::DrawState &state, const std::array<float, 4> &color);
    std::array<float, 4> entityColor(const std::vector<uint8_t> &entity) const;
    float shaderTime(const std::vector<uint8_t> &entity, float time) const;
    // The animMap frame the entity's skin number picks where it's flagged
    // so, for any model it's drawn with (0x4781f3), or -1 to go by the time.
    int animFrame(const std::vector<uint8_t> &entity) const;
    int modelId(int32_t handle);
    // The level of detail to draw `model` at, where it is in the view.
    int lodLevel(int model, int frame, const gfx::Vec3 &origin) const;
    int material(std::vector<int> &cache, int32_t handle, Lighting lighting);
    void drawQuads(const std::vector<Picture> &pictures, size_t first, size_t last, int screenW, int screenH,
                   float time, const std::function<int(int32_t)> &materialOf);
    void addDynamicLights(PointLight &light, const gfx::Vec3 &at) const;
    // A model's light at `at`: the grid's and the dynamic lights', or
    // under the goggles full.
    PointLight modelLight(const LightGrid &grid, const gfx::Vec3 &at) const;
    // A Ghoul2 entity's models, posed at `viewTime` (ms).
    // False if the instance has no models to draw.
    bool placeGhoul2(const std::vector<uint8_t> &entity, int32_t viewTime, const LightGrid &grid, float time);
    static const std::string &name(const HandleTable *table, int32_t handle);

    gfx::Renderer3D &_r;
    ShaderCache &_shaders;
    ModelCache &_models;
    const RefEntityLayout &_layout;
    Handles _handles;
    std::map<int32_t, int> _modelIds; // the program's model handle -> _models id (-1: can't load)
    // by shader handle; -2 not made yet
    std::vector<int> _pictureMaterials;
    std::vector<int> _effectMaterials;
    int _beamMaterial = -2; // Quake III's beam's (-2 not made yet)
    int beamMaterial();
    // Those of the other programs drawn with, by their shader table.
    struct Caches {
        std::map<int32_t, int> modelIds;
        std::vector<int> pictureMaterials;
        std::vector<int> effectMaterials;
    };
    std::map<const HandleTable *, Caches> _others;
    std::array<std::vector<gfx::TextureId>, 3> _images; // this frame's, then older
    // This view's model entities, ready to draw.
    struct Placed {
        int model = -1;
        int frame = 0;
        int oldFrame = 0;
        float backLerp = 0;
        gfx::Mat4 transform{};
        PointLight light;
        const Skin *skin = nullptr;
        std::string shader; // in place of the model's own, if set
        std::array<float, 4> color{1, 1, 1, 1};
        float shaderTime = 0;   // seconds: when its shader animations start
        int animFrame = -1;     // as ShaderCache::draw's
        bool depthHack = false; // kept in front (the player's weapon)
        // only through mirrors; not through them
        bool thirdPerson = false;
        bool firstPerson = false;
        std::shared_ptr<const Ghoul2Pose> pose; // a Ghoul2 model's, as its game posed it
        // Shadow mode 3's: where its surfaces are laid on the ground.
        bool castsShadow = false;
        gfx::Mat4 shadowTransform{};
        // Shadow mode 2's: its points taken to the entity's space, that
        // to the world, and the light's direction in the entity's space.
        bool castsVolume = false;
        gfx::Mat4 toEntity{};
        gfx::Mat4 entityToWorld{};
        gfx::Vec3 entityLight{};
        // The sphere its fog is picked by (WorldRenderer::fogFor).
        gfx::Vec3 fogCenter{};
        float fogRadius = 0;
    };
    // The level's fog a placed model is in (null: none, or the level has
    // no fog drawn this way).
    const ShaderCache::Fog *fogFor(const Placed &p) const;
    std::vector<Placed> _placed;
    // The level's models (*N) placed this view, with the animMap frame each
    // chose (-1: by the time).
    struct Brush {
        int model = 0;
        gfx::Mat4 transform{};
        int animFrame = -1;
    };
    std::vector<Brush> _brushes;
    // Mirrors' and portals' cameras this view.
    struct PortalEntity {
        gfx::Vec3 origin{};
        gfx::Vec3 oldOrigin{};
        std::array<gfx::Vec3, 3> axes{};
        int32_t frame = 0;
        int32_t oldFrame = 0;
        int32_t skinNum = 0;
    };
    std::vector<PortalEntity> _portalEntities;
    std::vector<uint8_t> _mainRefdef;
    int _portalViews = 0; // drawn so far, for the info line
    void drawLayers(float time, WorldRenderer *world, bool throughPortal);
    void drawPortalView(WorldRenderer &world, const std::array<uint8_t, 32> &areaMask, const gfx::Vec3 &left,
                        float fovY, float aspect, const gfx::Mat4 &mainViewProj, float time);

    // This view's effects (sprites, beams, marks): in one mesh, each with
    // the program's shader handle.
    struct Effect {
        int32_t shader = 0;
        uint32_t firstIndex = 0;
        uint32_t indexCount = 0;
        std::array<float, 4> color{1, 1, 1, 1};
        float shaderTime = 0;
        bool depthHack = false;
        int material = -1; // set when drawn (-1: not drawn)
        bool beam = false; // drawn with beamMaterial()
        // The box its fog is picked by (WorldRenderer::fogForBox), if any.
        bool fogged = false;
        gfx::Vec3 fogLow{};
        gfx::Vec3 fogHigh{};
        bool polygon = false; // a polygon's bounds, picked by fogForBox's `touching`
        float sort = 0;       // its material's
    };
    std::vector<Effect> _effects;
    std::vector<WorldEffectBatch> _worldEffects;
    // The view the layers being drawn are seen from: the main one's, or a
    // mirror's or portal's while its view is drawn.
    std::pair<gfx::Mat4, gfx::Vec3> _layersView{};
    std::array<int, 4> _viewport{}; // the last view's: x, y, width, height in pixels
    gfx::Mat4 _viewProj{};          // the view's, set again after a batch drawn in its own
    gfx::MeshId _effectMesh = 0;    // _effects' vertices, while a view is drawn
    std::vector<gfx::Vertex> _effectVertices;
    std::vector<uint32_t> _effectIndices;
    raven::CrtRandom _ownRandom;
    int32_t nextRandom() { return rand ? rand() : _ownRandom.next(); }
    std::vector<gfx::DynamicLight> _lights; // this view's
    gfx::Vec3 _eye{};
    int32_t _viewTime = 0; // the view being placed: its time (ms)
    float _fovX = 90;      // and its field of view across (degrees)
    std::optional<ShaderCache::Fog> _gogglesFog;
    bool _goggles = false;                       // this view's
    const WorldRenderer *_effectWorld = nullptr; // whose fogs models and effects are in
    gfx::Vec3 _forward{1, 0, 0};
    float _focal = 1;                  // the view's 1 / tan(half its height's angle)
    int _otherEntities = 0;            // entities not drawn (kinds not done yet)
    std::set<std::string> _unloadable; // models this view couldn't draw
};

} // namespace reluva::idtech3
