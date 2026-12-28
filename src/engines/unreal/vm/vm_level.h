// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A level running its scripts: its actors made into VM objects (each with
// its class's defaults and its own saved properties), the game type
// spawned, the start-up events sent in order, and the world ticked. The
// engine side scripts call into (spawning, destroying, iterating over the
// actors, timers) is in vm_level.cpp, movement in vm_physics.cpp, The
// Fallen's splines in vm_splines.cpp. See docs/engines/unreal/games/ds9fallen/systems/level.md.

#include "common/random.h"
#include "engines/unreal/formats/actors.h"
#include "engines/unreal/game/collision.h"
#include "engines/unreal/formats/dialog_table.h"
#include "engines/unreal/formats/game_save.h"
#include "engines/unreal/formats/font.h"
#include "engines/unreal/formats/mesh.h"
#include "engines/unreal/formats/model.h"
#include "engines/unreal/vm/vm.h"
#include "graphics/made_letters.h"

#include <array>
#include <filesystem>
#include <map>
#include <random>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::unreal {

/**
 * The level's actor list (the Level object's Actors): object references,
 * 0 for empty slots.
 */
Error readLevelActors(const Package &map, std::vector<int32_t> &out);

class ByteWriter;
class PackageWriter;

/** A level running its scripts in a VM (see the top of this file). */
class ScriptLevel {
public:
    /**
     * The level of `map`, run by `vm` (which it registers the engine's
     * natives with, and becomes the level of); both must outlive it.
     */
    ScriptLevel(Vm &vm, const Package &map);
    ~ScriptLevel();

    /** Makes the level's actors. */
    Error load();
    /**
     * Spawns the game type (the LevelInfo's DefaultGameType, else
     * `defaultGame`, "Package.Class") and sends every actor the start-up
     * events: the game's InitGame, then each actor's PreBeginPlay and
     * BeginPlay, then PostBeginPlay, then SetInitialState.
     */
    void beginPlay(const std::string &defaultGame);
    /**
     * A player joining, as the engine logs one in (after beginPlay): the
     * start the game type picks (its FindPlayerStart), the character that
     * start names (The Fallen's CTVE_PlayerStart.Player; else `playerClass`,
     * "Package.Class", the .ini's [URL] Class), spawned by the game type's
     * Login; a viewport and console given to it; then Possess,
     * TravelPostAccept and the game type's PostLogin. nullptr, with
     * `error`, if Login refuses.
     * `portal`: the tag of the start to begin at (a travel URL's
     * "Map/Portal"), else the first.
     */
    VmObject *login(const std::string &playerClass, const std::string &playerName, std::string &error,
                    const std::string &portal = {});
    /** The player's pawn; null before login(). */
    VmObject *player() const { return _player; }

    /**
     * Where a point is in the level: its zone and leaf, found down the
     * level's BSP (the zone and leaf on the point's side of the last node).
     * A PointRegion value (Zone, iLeaf, ZoneNumber).
     */
    Value regionAt(const std::array<float, 3> &point);
    /**
     * Sets an actor's Region from its Location (as the engine does when
     * actors are spawned or move).
     */
    void updateRegion(VmObject *actor);
    /** How many of the editor's actors (cameras, brushes) load() left out. */
    int editorOnly() const { return _editorOnly; }
    /**
     * The renderer drew these zones (bit n, zone n) this frame, the view
     * in `cameraZone` (-1 not known): the zones' render times, which The
     * Fallen's sleep goes by for actors that show nothing of their own.
     * Until a renderer says so, nothing sleeps (a run with no view).
     */
    void zonesRendered(uint64_t zones, int cameraZone = -1);

    /**
     * The player's controls this tick, as the engine's input sets them
     * from the keys held (-1 to 1 each: back/forward, left/right, turning
     * left/right, looking down/up); at full, the .ini's aliases give 300
     * (150 turning).
     */
    struct Controls {
        float forward = 0;
        float strafe = 0;
        float turn = 0;
        float lookUp = 0;
        /**
         * The mouse's movement since the last tick (the input's aMouseX,
         * aMouseY), used up by the next.
         */
        float mouseX = 0;
        float mouseY = 0;
        /**
         * Buttons held: jump (Space: bExtra1, and aUp up), duck (C: bDuck,
         * and aUp down) and fire (bFire). Pressing one also calls its exec
         * function (LevelPlay::press).
         */
        bool jump = false;
        bool duck = false;
        bool fire = false;
    } controls;

    /**
     * Moves the world on: the player's input (PlayerInput) and PlayerTick,
     * each actor's timer, Tick and state code, then its physics
     * (vm_physics.cpp).
     */
    void tick(float seconds);

    /**
     * Movement against the level (vm_physics.cpp). An actor's collision is
     * a cylinder (CollisionRadius, CollisionHeight), a box of those half
     * sizes against the world.
     */
    struct MoveHit {
        float time = 1; // 0-1 of the move made
        std::array<float, 3> normal{};
        VmObject *actor = nullptr; // what stopped it: an actor, or the LevelInfo for the world
        int32_t node = -1;         // the level's BSP node it stopped at, -1 for anything else
        /** Whether it was stopped short. */
        bool hit() const { return time < 1; }
    };
    /**
     * Moves an actor by `delta` until something blocks it (the world if it
     * collides with it, actors and movers that block it), then updates its
     * region (ZoneChange) and what it touches (Touch, UnTouch).
     */
    MoveHit moveActor(VmObject *actor, const std::array<float, 3> &delta);
    /** As moveActor, stepping up ledges and sliding along walls. */
    MoveHit moveSmooth(VmObject *actor, const std::array<float, 3> &delta);
    /** Runs an actor's physics (its Physics) for a time. */
    void physics(VmObject *actor, float seconds);
    /**
     * Whether the level's BSP is in the way from `start` to `end`, short
     * of the last `slack` units (movers aren't counted); not if `end` is
     * in solid space.
     */
    bool worldBetween(const std::array<float, 3> &start, const std::array<float, 3> &end, float slack = 0);
    /** Whether a point is in the level's solid space. */
    bool inSolid(const std::array<float, 3> &point);
    /**
     * A line or box (`extent` its half sizes) traced through the level
     * (and, if `actors`, its actors): what it hit (the LevelInfo for the
     * world; null if nothing), where and facing which way.
     */
    VmObject *trace(VmObject *self, const std::array<float, 3> &start, const std::array<float, 3> &end,
                    const std::array<float, 3> &extent, bool actors, std::array<float, 3> &hitLocation,
                    std::array<float, 3> &hitNormal, int32_t *node = nullptr);
    /**
     * Whether a box at a point is clear of the world and the movers that
     * block (but `self`).
     */
    bool clear(const std::array<float, 3> &point, const std::array<float, 3> &extent, VmObject *self = nullptr);
    /**
     * A new collision size (ResizeActor), its feet kept where they were
     * (alignToFloor) or its top (alignToTop); where it no longer fits,
     * moved to a place nearby that it does (adjustToFit). False, and left as
     * it was, if it can't be.
     */
    bool resize(VmObject *actor, float radius, float height, bool alignToFloor, bool adjustToFit, bool alignToTop);
    /**
     * A pawn's way round what blocks it on its way to its Destination
     * (PickWallAdjust): a step aside, left or right, from which it can go
     * on; its Destination moved there. False if there's none.
     */
    bool pickWallAdjust(VmObject *pawn);
    /**
     * Puts an actor somewhere it fits, near `point` if it doesn't there
     * (as the engine's FindSpot finds it, if it collides with the world;
     * or with bCollideWhenPlacing too when `spawning`); false, and left
     * where it was, if there's nowhere near.
     */
    bool place(VmObject *actor, const std::array<float, 3> &point, bool spawning = false);
    /**
     * FindSpot: `at` moved to where a box of `extent` fits near it, as
     * Engine.dll's ULevel::FindSpot and AdjustSpot do; false if nowhere.
     */
    bool findSpot(const std::array<float, 3> &extent, std::array<float, 3> &at);
    /**
     * A pawn moving or turning towards something until there (latent
     * MoveTo, MoveToward, TurnTo, TurnToward, WaitForLanding,
     * FinishRotation): what it's after.
     */
    struct Goal {
        /** Moving there, turning to it, waiting to land, or finishing a rotation. */
        enum class Kind { kMove, kTurn, kLand, kRotation } kind = Kind::kMove;
        std::array<float, 3> point{};
        VmObject *target = nullptr;
        /**
         * While moving, facing this place or actor rather than the way it
         * goes (StrafeTo, StrafeFacing).
         */
        bool facing = false;
        std::array<float, 3> focus{};
        VmObject *focusActor = nullptr;
        float speed = 1;
        float timeLeft = 10;
        int stateSerial = 0;
    };
    /** Gives a pawn a goal, in place of any it had; a change of its state ends it. */
    void setGoal(VmObject *pawn, const Goal &goal);

    /**
     * The AI's paths (vm_paths.cpp): the level's navigation points, linked
     * by the reach list stored in its Level object (each reach from one
     * point to another: its length, the biggest pawn that fits along it,
     * how it's got along: walking, flying, swimming, jumping...).
     */
    struct ReachSpec {
        int distance = 0;
        VmObject *start = nullptr;
        VmObject *end = nullptr;
        int radius = 0;
        int height = 0;
        int flags = 0;
        bool pruned = false;
    };
    /** The level's navigation points, and the reaches between them. */
    ///@{
    const std::vector<VmObject *> &navigationPoints();
    const std::vector<ReachSpec> &reachSpecs() const { return _reachSpecs; }
    ///@}
    /**
     * The next point on a pawn's way to an actor (or a place), its route in
     * its RouteCache: the goal itself if it can go straight there, none if
     * there's no way.
     */
    VmObject *findPath(VmObject *pawn, VmObject *goal, const std::array<float, 3> *point, bool singlePath = false,
                       bool clear = true);
    /**
     * FindPathTo/Toward as the natives: then the bShootSpecial, SpecialPause
     * and SpecialGoal bookkeeping and a node's SpecialHandling.
     */
    VmObject *findPathNative(VmObject *pawn, VmObject *goal, const std::array<float, 3> *point, bool singlePath,
                             bool clear);
    /**
     * HandleSpecial: what a pawn goes for instead of a node with its own
     * way there (a lift, a door: its SpecialHandling), set as its
     * SpecialGoal.
     */
    VmObject *handleSpecial(VmObject *pawn, VmObject *result);
    /** The route search's state cleared on every navigation point, for a new search by `pawn`. */
    void clearPaths(VmObject *pawn);
    /**
     * Whether a pawn can get to a place, or an actor: the engine's tests
     * (within 800 across, seen from its eyes unless `knowVisible`), and The
     * Fallen's actorReachable, which goes by the paths when the pawn's on
     * them (vm_paths.cpp).
     */
    ///@{
    bool pointReachable(VmObject *pawn, std::array<float, 3> p, bool knowVisible);
    bool actorReachable(VmObject *pawn, VmObject *a);
    bool actorReachableRaw(VmObject *pawn, VmObject *a, bool knowVisible);
    ///@}
    /** GetClosestPathNodeList: the nearest navigation points within `radius`, and how far each is. */
    const std::vector<std::pair<float, VmObject *>> &closestNodes(std::array<float, 3> at, float radius);
    /** Where a pawn's eyes are: BaseEyeHeight over its Location. */
    std::array<float, 3> eyeOf(VmObject *pawn);
    /**
     * A property of an actor read as a float, bool or vector; `otherwise`,
     * false or zero if it has none (or there's no actor). `name` must be a
     * string literal.
     */
    ///@{
    float pf(VmObject *a, const char *name, float otherwise = 0);
    bool pb(VmObject *a, const char *name);
    std::array<float, 3> pv(VmObject *a, const char *name);
    ///@}
    /** Heads or tails, from the barks' own random numbers. */
    bool coinFlip() { return random::below(_barkRandom, 2) == 0; }
    /** Nothing in the world between the two places. */
    bool lineOfSight(VmObject *self, const std::array<float, 3> &from, const std::array<float, 3> &to);
    /**
     * The Fallen's dialogue (vm_dialog.cpp): lines from the game's
     * dialogue tables, picked for this mission and player
     * (FindBestDialogLine) and played (StartDialog), each said for as long
     * as its voice lasts, then the line it leads to.
     */
    const std::vector<DialogLine> &dialogLines();
    /**
     * FindBestDialogLine: the best line for the key the type, tag, speaker
     * (else `caller`'s Speaker_Tag), listener and line number make; its
     * index in `index` (-1 none). Returns how many lines fit the key.
     */
    int findDialogLine(const std::string &type, NameId filterTag, NameId listener, NameId speaker,
                       const std::string &lineId, int &index, VmObject *caller = nullptr);
    /**
     * CTVE_DialogInput.DialogTick: the AI's own lines, each tick (`input`
     * the dialogue input, whose PawnSurrenderOrPray it asks).
     */
    void dialogTick(VmObject *input, float seconds);
    /**
     * StartDialog: a line of `type` (three letters) found as
     * findDialogLine finds it, and said. Returns its thread's number, 0 if
     * no line would do.
     */
    int startDialog(VmObject *self, const std::string &type, NameId filterTag, NameId listener, NameId speaker,
                    const std::string &lineId);
    /** IsDialogThreadPlaying: whether a line of the thread is being said or waiting. */
    bool dialogPlaying(int thread) const;
    /**
     * Whether a line not yet said is a special one: tagged other than with
     * a type, or with a condition (lines numbered 800 and up never are).
     */
    bool dialogLineSpecial(int index);
    /** The lines begun so far, in order (their indexes; the last 256), and when (the level's seconds). */
    ///@{
    const std::vector<int> &linesSaid() const { return _dialogSaid; }
    const std::vector<float> &linesSaidAt() const { return _dialogSaidAt; }
    ///@}
    /** Whether a line's condition is met; one the engine can't test is. */
    bool testCondition(const std::string &condition);
    /** A condition about `actor`: 1 met, 0 not, -1 not one the engine knows. */
    int evalCondition(const std::string &condition, VmObject *actor);
    /** The lines being said now: the speaker's code, the text, the type. */
    struct Subtitle {
        std::string speaker;
        std::string text;
        std::string type;
    };
    /** The Subtitles now. */
    std::vector<Subtitle> subtitles() const;
    /**
     * The HUD (vm_canvas.cpp): each frame, the canvas handed to the
     * player's PreRender and PostRender, and what its natives drew: tiles
     * (a texture's rectangle, in texels, drawn at a rectangle of the
     * screen, in pixels; letters are tiles from their font's pages) and
     * actors drawn over the world (a held weapon, a talker's picture).
     *
     * This is a view: a camera and the rectangle of the screen it's drawn
     * in (the whole screen, or one SetRenderFrame sets: a talker's
     * portrait).
     */
    struct HudView {
        std::array<float, 3> location{};
        std::array<int32_t, 3> rotation{};
        float fov = 90;
        int width = 640;
        int height = 480;
        // the rectangle's top left
        int x = 0;
        int y = 0;
    };
    /** A texture's rectangle drawn at a rectangle of the screen. */
    struct HudTile {
        ObjectRef texture;
        float x = 0;
        float y = 0;
        float w = 0;
        float h = 0;
        float u = 0;
        float v = 0;
        float ul = 0;
        float vl = 0;
        std::array<uint8_t, 3> color{255, 255, 255};
        uint8_t style = 1;       // Actor's ERenderStyle: 1 normal, 2 masked, 3 translucent, 4 modulated
        bool seeThrough = false; // its texture's colour 0 see-through (letters, masked tiles)
        int frame = 0;           // an FliTexture's frame showing (from 1); 0 for any other texture
        std::shared_ptr<const image::Image> image; // drawn in place of a texture: a built letter
    };
    /** An actor drawn over the world, in a view. */
    struct HudActor {
        VmObject *actor = nullptr;
        bool clearZ = false;   // the depth cleared before it
        HudView view;          // the camera and rectangle it's drawn in
        size_t afterTiles = 0; // drawn after this many tiles, over them
        // How it looked as it was asked for (the HUD sets these just for
        // the call: a portrait's fade): draw type, style, glow.
        int drawType = 0;
        int style = 1;
        float scaleGlow = 1;
    };
    /** What the HUD drew in a frame. */
    struct Hud {
        std::vector<HudTile> tiles;
        std::vector<HudActor> actors;
    };
    /**
     * A frame's HUD: the canvas made ready, then the player's PreRender and
     * PostRender and the console's PostRender run with it; what they drew
     * is in hud().
     */
    void renderHud(const HudView &view);
    /**
     * The view DrawActor draws in now, set by SetRenderFrame; whether its
     * depth is still to be cleared (ClearZ) before the next actor.
     */
    ///@{
    HudView &hudFrame() { return _hudFrame; }
    bool &hudFrameClear() { return _hudFrameClear; }
    ///@}
    /**
     * An FliTexture drawn now (on the HUD or in the level): played on by
     * the real time since it was last drawn, as its own properties say
     * (Mode, Rate, FrameNum, FrameTime).
     */
    void fliDrawn(VmObject *texture);
    /** The real clock (seconds; it runs while paused) textures play by. */
    void setRealTime(double now) { _realTime = now; }
    /** What the last renderHud drew, and the view it was given. */
    ///@{
    Hud &hud() { return _hud; }
    const HudView &hudView() const { return _hudView; }
    ///@}
    /**
     * A Font object's pages and characters, read once: a translation pack's
     * of its name (kTranslationFontPackage) where there's one; nullptr if
     * it isn't a package's or doesn't read.
     */
    const Font *fontOf(VmObject *font);
    /** A letter built of a font's own, or made: drawn `raised` rows above where the font's own are. */
    struct BuiltLetter {
        std::shared_ptr<const image::Image> image; // null if it can't be built
        int raised = 0;
    };
    /**
     * A letter `font` hasn't got, built of its own (fontLetters), or else
     * made of a translation's TrueType font (kLettersFontFile, T24).
     */
    BuiltLetter builtLetter(const Font *font, uint32_t letter);
    /** The HUD's Canvas, made when first asked for (null if there's no Canvas class). */
    VmObject *canvas();

    /**
     * The game's text files (vm_documents.cpp): the int folder, and a
     * section of one of its .int files, its keys and values in order
     * (none if there's no such file or section).
     */
    ///@{
    std::string intFolder() const;
    const std::vector<std::pair<std::string, std::string>> *intSection(const std::string &file,
                                                                       const std::string &section);
    ///@}
    /** How the dialogue has gone, for diagnostics. */
    struct DialogStats {
        int started = 0;
        int lines = 0;
        int notFound = 0;
        int unknownConditions = 0;
        int barks = 0;
    } dialog;
    /** How the path searches have gone, for diagnostics. */
    struct PathStats {
        int straight = 0;
        int found = 0;
        int failed = 0;
        // why it failed: no point near the pawn, near the goal, no way between
        int noStart = 0;
        int noEnd = 0;
        int noRoute = 0;
    } paths;

    /**
     * Animation (vm_anim.cpp): PlayAnim and LoopAnim's start (`rate` times
     * the sequence's own speed, after a tween of `tween` seconds),
     * TweenAnim's, whether one's playing or tweening, and a latent
     * FinishAnim's wait for its end.
     * A negative rate is scaled by the actor's speed, never below
     * `minRate` (LoopAnim's MinRate, as `rate` is: times its own speed).
     */
    ///@{
    void startAnim(VmObject *actor, NameId sequence, float rate, float tween, bool loop, float minRate = 0);
    void tweenAnim(VmObject *actor, NameId sequence, float seconds);
    bool animating(VmObject *actor);
    void waitForAnim(VmObject *actor);
    ///@}
    /**
     * While an actor tweens into an animation (AnimFrame below 0): the
     * animation it was showing when the tween began, and where in it.
     */
    struct TweenFrom {
        NameId sequence = 0;
        float frame = 0;
        bool loop = false;
    };
    /** An actor's TweenFrom, or nullptr if it has none. */
    const TweenFrom *tweenFromOf(VmObject *actor) const;

    /**
     * The Fallen's layered animation (vm_anim.cpp, C3DPlayAnim and kin):
     * an animation on part of a skeleton (a group, 'UpperTorso': a bone
     * and those under it; 'LowerTorso': the rest), over the actor's own,
     * fading in and out by its weight; and its face's channels (a frame of
     * Blink, EyeBrows or Phonemes each), set by C3DTweenSkinAnimDelay.
     */
    struct AnimLayer {
        NameId sequence = 0;
        NameId bone = 0;   // where the part starts
        bool rest = false; // the part is the skeleton but that (LowerTorso)
        // as AnimFrame (below 0: tweening into it) and AnimRate
        float frame = 0;
        float rate = 0;
        bool loop = false;
        bool finished = false;
        // how much it shows (0-1), and its change a second
        float weight = 0;
        float weightRate = 0;
        float minRate = 0;           // with a negative rate (scaled by speed), the least it goes at
        std::array<bool, 3> clear{}; // its first bone keeps the actor's own turn in yaw, pitch, roll
        // The layer it replaced, held where it was under this one while
        // this one fades in over it.
        NameId fromSequence = 0;
        float fromFrame = 0;
        float fromWeight = 0;
        bool fromLoop = false;
        /**
         * The pose showing when its fade (in or out) began, each bone in
         * its parent, before IK: Engine.dll blends a fading part's bones
         * from it, held there (in toward the layer, out toward what's
         * under). None if it couldn't be had: then the layer it replaced
         * is held under it instead (fromSequence).
         */
        std::shared_ptr<const std::vector<std::array<float, 12>>> shown;
    };
    /**
     * A face channel, as the engine keeps it (an AnimGroupState after the
     * mesh's own groups): its sequence, frame (seconds into it) and
     * weight; while tweening (C3DTweenSkinAnim), the frame and weight it
     * started from and how far through it is; and a tween asked for to
     * start at its next tick (C3DTweenSkinAnimDelay).
     */
    struct SkinChannel {
        NameId sequence = 0;
        float frame = 0;
        float weight = 1;
        float fromFrame = 0;
        float fromWeight = 0;
        float elapsed = 0;
        float duration = 1;
        bool tweening = false;
        bool pending = false;
        NameId pendingSequence = 0;
        float pendingFrame = 0;
        float pendingWeight = 0;
        float pendingTween = 0;
    };
    /** An actor's face channels by their tags (sk3...), in the order made. */
    using SkinChannels = std::vector<std::pair<NameId, SkinChannel>>;
    /** An actor's layers by group, and its face channels; nullptr if it has none. */
    ///@{
    const std::map<NameId, AnimLayer> *layersOf(VmObject *actor) const;
    const SkinChannels *skinsOf(VmObject *actor) const;
    ///@}
    /**
     * C3DPlayAnim and C3DLoopAnim: as PlayAnim and LoopAnim on a part of
     * the skeleton (the group's, from `bone` if one's given), fading in
     * over `tween`; C3DTweenAnim: the part to the sequence's first frame
     * over `seconds`, then held.
     */
    ///@{
    void playLayer(VmObject *actor, NameId group, NameId sequence, float rate, float tween, bool loop, NameId bone,
                   float minRate = 0, std::array<bool, 3> clear = {});
    void tweenLayer(VmObject *actor, NameId group, NameId sequence, float seconds, NameId bone,
                    std::array<bool, 3> clear = {});
    ///@}
    /**
     * An animation's rate now: a negative one is scaled by the actor's
     * speed, at least `minRate`.
     */
    float rateNow(VmObject *actor, float rate, float minRate);
    /** C3DTweenOutAnim: the group's part fades back to the actor's own animation, and the layer goes. */
    void tweenOutLayer(VmObject *actor, NameId group, float seconds);
    /** Whether the group's layer is playing or fading in. */
    bool layerAnimating(VmObject *actor, NameId group);
    /** The group's layer stops looping: it plays to its end. */
    void stopLayerLooping(VmObject *actor, NameId group);
    /** C3DFinishAnim: a latent wait for the group's layer to end. */
    void waitForLayer(VmObject *actor, NameId group);
    /**
     * C3DPlaySkinAnim: a new face channel, its tag "sk" and its place among
     * the actor's animation groups (from sk3, as the mesh's own groups come
     * first).
     */
    NameId newSkinChannel(VmObject *actor);
    /** How: 0 at once (C3DSetSkinAnim), 1 tweened (C3DTweenSkinAnim), 2 tweened from its next tick (...Delay). */
    void setSkin(VmObject *actor, NameId tag, NameId sequence, float frame, float weight, float tween, int how);
    /** The face channel of that tag removed. */
    void clearSkin(VmObject *actor, NameId tag);
    /**
     * C3DCopySkinAnimState: each of `to`'s channels takes the state of
     * `from`'s of the same tag, if it has one; none made or removed.
     */
    void copySkins(VmObject *to, VmObject *from);

    /** A place, or a direction, in Unreal's space. */
    using Vec = std::array<float, 3>;
    /** A rotator's pitch, yaw and roll. */
    using Rot = std::array<int32_t, 3>;
    /**
     * A bone: in the world, from the actor (unturned), from its parent
     * bone in the world's axes, or its place in its parent bone.
     */
    enum class BonePlace { kWorld, kLocal, kWorldRel, kInParent };
    /**
     * Parts of an actor's mesh where they are now (vm_attach.cpp), in its
     * animation at this tick: one of its bones (C3DGetJointWorldPos), one
     * of its attachment points (C3DGetAttachPtCoords) or places worked out
     * in advance (C3DGetAttachPtCoordsPrecomputed); in the world, or (not
     * `world`) from the actor's own location, unturned. Its layered
     * animations count. False if its mesh has no such part.
     */
    ///@{
    bool boneAt(VmObject *actor, NameId bone, BonePlace place, Vec &location, Rot &rotation);
    bool attachPointAt(VmObject *actor, NameId point, bool precomputed, bool world, Vec &location, Rot &rotation);
    ///@}
    /** Whether an actor's mesh has a bone of that name, and how many attachment points it has. */
    ///@{
    bool hasBone(VmObject *actor, NameId bone);
    int attachPointCount(VmObject *actor);
    ///@}
    /**
     * C3DAttach: `child` kept, from each tick on, with its point `childPoint`
     * on `parent`'s `parentPoint` (a weapon's RightHand in the player's
     * hand); C3DDetach lets it go.
     */
    ///@{
    void attach(VmObject *child, VmObject *parent, NameId parentPoint, NameId childPoint);
    void detach(VmObject *child, VmObject *parent);
    ///@}
    /**
     * What the scripts do to an actor's bones on top of its animations,
     * kept until changed: C3DApplyRotation turns a bone about one of its
     * own axes (degrees), C3DApplyWorldRotation by a rotator in the
     * actor's axes. An IK chain (C3DSetIkTarget...) bends a limb so its
     * hand or foot reaches a place in the world, or turns it to axes
     * there, blended in by a weight, until C3DClearIkTarget. False if
     * there's no such chain.
     */
    ///@{
    void turnBone(VmObject *actor, NameId bone, int axis, float degrees);
    void turnBoneInActor(VmObject *actor, NameId bone, const Rot &rotation);
    bool setIk(VmObject *actor, NameId chain, const Vec *at, const std::array<Vec, 3> *axes, float weight);
    void clearIk(VmObject *actor, NameId chain);
    ///@}
    /**
     * C3DRemoveRotation: the bone's turns (C3DApplyRotation's and
     * C3DApplyWorldRotation's) taken off about those axes.
     */
    void removeBoneTurn(VmObject *actor, NameId bone, bool yaw, bool pitch, bool roll);
    /**
     * C3DApplyIKOnBasePose: whether a chain's IK reaches from the actor's
     * own animation, the layers then over it (else after them).
     */
    void ikOnBase(VmObject *actor, NameId chain, bool onBase);
    /**
     * All of that as the poser takes it, with the actor where it is now
     * (empty if nothing's done to its bones).
     */
    LayeredPoser::Adjust boneAdjust(VmObject *actor);
    /**
     * The poser the level poses an actor's mesh with (its scripts' bone
     * queries), for the drawing to share: it keeps the last pose it made.
     */
    LayeredPoser *poserOf(VmObject *actor);
    /** Movement so far, for diagnostics. */
    struct MovementStats {
        int moves = 0;
        int blockedByWorld = 0;
        int blockedByActors = 0;
        int steps = 0;
        int landings = 0;
        int touches = 0;
        int zoneChanges = 0;
        int refused = 0;       // placed (SetLocation, spawned) where there's no room, nor near
        int spawnsRefused = 0; // of those, spawns, so not made (as SpawnActor fails)
        int gaveUp = 0;        // latent moves (MoveTo...) that timed out short of their goal
    } movement;

    /** The VM, the map's package, and the level's LevelInfo (null before load()). */
    ///@{
    Vm &vm() { return _vm; }
    const Package &map() const { return _map; }
    VmObject *levelInfo() const { return _levelInfo; }
    ///@}
    /**
     * Paused: Level.Pauser set (SetPause: the menus). Time stands still;
     * only the player's PlayerTick and actors with bAlwaysTick (the HUD)
     * run.
     */
    bool paused() const;
    /** The player's console (its viewport's), if it has one. */
    VmObject *console();

    /**
     * Sounds (vm_sound.cpp). What the scripts have asked to play since the
     * page last took them (PlaySound; a dialogue line's voice), and the
     * music.
     */
    struct SoundRequest {
        VmObject *actor = nullptr; // heard from where it is; none: everywhere (a voice)
        ObjectRef sound;
        int slot = 0; // ESoundSlot: 0 none, 5 talk...; one sound a slot an actor
        float volume = 1;
        float radius = 0;
        float pitch = 1;
        bool noOverride = false; // nothing may play over it in its slot
        bool speech = false;     // a voice (its name has DIALOG): at the speech volume
        bool loop = false;       // its name has LOOPING
        /**
         * The actor's sound filter when played (LowPass, HighPass: a
         * filtered sound is mixed flat, and walls in the way quieten it by
         * its ObstructionFactor).
         */
        float lowPass = 0;
        float highPass = 0;
        float obstruction = 0;
        float startSeconds = 0; // where in it to start (a saved game's sounds)
    };
    /** The sounds asked for since the page last took them (it clears the list). */
    std::vector<SoundRequest> &soundRequests() { return _soundRequests; }
    /** A sound played by an actor: its lip-sync (vm_sound.cpp), if it has any. */
    void lipSyncPlay(VmObject *actor, int slot, bool noOverride, const Package *package, int exportIndex);
    /**
     * What's playing as the audio driver's tracker keeps it (a saved game
     * holds it): each sound an actor played, until it's done or replaced.
     */
    ///@{
    void trackSound(const SoundRequest &r, float seconds);
    void trackMusic(VmObject *actor, float startSeconds);
    ///@}
    /** Writes the level as the original saves it (a package: game_save_write.cpp). */
    Error writeGameSave(const std::string &path);
    /** The names and imports a save keeps, by the map's numbering. */
    struct SaveTables {
        bool trim = false;
        std::vector<bool> names;
        std::vector<bool> imports;
    };
    /**
     * One go of writeGameSave: with `collect`, the names and imports the
     * save uses found into `tables` (no file written); without, the save
     * written with only those (if `tables.trim`).
     */
    Error writeSave(const std::string &path, SaveTables &tables, bool collect);
    bool reluvaFormat = false; // save in Reluva's own format instead
    /** Sounds stopped (an actor's slot: a line cut off), for the page. */
    std::vector<std::pair<VmObject *, int>> &soundStops() { return _soundStops; }
    /**
     * The music is the streamed sound the player's CurrentMusic names. One
     * the scripts play (a music trigger's PlaySound) sets it, with its
     * volume and where in it to start (the HUD's StartTimeOffset); each such
     * play counts, so the same track can start again.
     */
    struct Music {
        float volume = 1;
        float startSeconds = 0;
        int serial = 0;
    };
    /** How the music was last started. */
    Music &music() { return _music; }
    /** The Sound the player's CurrentMusic names, or null. */
    VmObject *currentMusic();
    /** The music has played to its end: CurrentMusic back to None, if it's still that. */
    void musicEnded(VmObject *sound);
    /** Whether a Sound is one of The Fallen's streamed (MP3) ones: music. */
    bool streamedSound(VmObject *sound);
    /**
     * The console's sound commands: every sound stopped (KillSound), and
     * the master volume for now (SetMasterVolume; below 0: the setting's).
     */
    ///@{
    bool &killSounds() { return _killSounds; }
    float &masterVolume() { return _masterVolume; }
    ///@}

    /**
     * A saved game (vm_save.cpp), in the folder the page gives: written as
     * the original saves them (or in Reluva's own format, with
     * reluvaFormat), under the game's names: QuickSave.dsa, or the level's
     * title and the seconds played ("Bajoran_Ship_-_Ke'el_Tul-97.dsa").
     * .dss files are listed too.
     */
    struct SaveInfo {
        std::filesystem::path file;
        // the map's name; "QuickSave" or the level's title
        std::string map;
        std::string description;
        int64_t time = 0;    // when, in seconds since 1970
        bool byGame = false; // the original's (a package: the level itself)
    };
    /** Where games are saved and listed (empty: none can be). */
    void setSaveFolder(std::filesystem::path folder) { _saveFolder = std::move(folder); }
    /** A saved game's SaveInfo, Reluva's or the original's. */
    static Error readSaveInfo(const std::filesystem::path &file, SaveInfo &out);
    /** The saved games in the save folder, newest first. */
    std::vector<SaveInfo> savedGames() const;
    /** Discover local resume candidates, excluding unsafe names and damaged package headers. */
    static std::vector<SaveInfo> localResumeSaves(const std::filesystem::path &folder);
    /**
     * Saves the level in Reluva's own format: "QuickSave" to QuickSave.dsa,
     * any other name as the game names its saves.
     */
    Error saveGame(const std::string &name);
    /**
     * The level as a saved game of this map has it, in place of
     * beginPlay() and login().
     */
    Error restore(const std::filesystem::path &file);
    /**
     * A saved game of the original's: the level loaded is the save's own
     * package (bBegunPlay set), so instead of beginPlay and login, this.
     */
    bool savedByGame() const;
    /**
     * Takes up the original's saved game, as its LoadMap does: each actor
     * back in its state, its animation, the dialogue's counts and the
     * sounds playing, then the player logged in again to its saved pawn.
     * nullptr, with `error`, if that fails.
     */
    VmObject *resumeSavedGame(const std::string &playerName, std::string &error);
    /**
     * The console's side (vm_console.cpp): the keys held down (EInputKey
     * codes, for IsKeyDown), and where the game asked to travel
     * (ClientTravel: "CM01a_SW/CM01_A_Sisko01", a map and the start to log
     * in at).
     */
    ///@{
    std::set<int> &keysDown() { return _keysDown; }
    std::string &travel() { return _travel; }
    ///@}
    /**
     * Travelling with the player's things (vm_travel.cpp): ClientTravel's
     * bItems; the player's pawn and inventory written out as the engine's
     * travel text; and the text this level was entered with, put back on
     * the player at login. The Fallen's engine carries the player's
     * GamePlayedTime over any travel too (below 0: none to carry).
     */
    ///@{
    bool &travelItems() { return _travelItems; }
    std::string exportTravel();
    std::string &incomingTravel() { return _incomingTravel; }
    float &carriedPlayedTime() { return _carriedPlayedTime; }
    ///@}
    /** Whether the game asked to quit (ConsoleCommand "Exit"). */
    bool &quitAsked() { return _quitAsked; }
    /**
     * Skipping a cut scene (FastForward): the level run at speed until the
     * game turns it off, when the letterbox goes.
     */
    bool &fastForward() { return _fastForward; }
    /** The game type's actor (null before beginPlay()). */
    VmObject *game() const { return _game; }
    /** The level's actors (not the ghosts); those destroyed this tick stay, marked deleted, until its end. */
    const std::vector<VmObject *> &actors() const { return _actors; }
    /** The level's time: seconds played. */
    float time() const { return _time; }

    /**
     * An actor of a class, as Actor.Spawn makes one: its owner, tag,
     * place; the start-up events sent. nullptr if the class isn't an
     * actor's.
     */
    VmObject *spawn(VmClass *cls, VmObject *owner, NameId tag, const Value *location, const Value *rotation);
    /**
     * The texture of the level's surface a line from start to end meets
     * first; null if it meets none (GetSurfaceTexture: what's underfoot).
     */
    VmObject *surfaceTexture(const std::array<float, 3> &start, const std::array<float, 3> &end);
    /** A surface's texture now (scripts may have swapped it); null if it has none. */
    VmObject *surfaceTextureOf(int surf);
    /**
     * The BSP node whose polygon a line from start to end hits (of the
     * coplanar nodes where it stopped, the one holding the hit point), and
     * where; -1 if none.
     */
    int nodeAt(const std::array<float, 3> &start, const std::array<float, 3> &end, std::array<float, 3> &where);
    /**
     * GetNodeXOffsets: how far the polygon a line hits runs to either side
     * of the hit point along `side` (`lo` as a negative distance). False if
     * nothing was hit.
     */
    bool nodeSideExtent(const std::array<float, 3> &start, const std::array<float, 3> &end,
                        const std::array<float, 3> &side, float &lo, float &hi);
    /** That surface's index in the level's model; -1 if none. */
    int surfaceAt(const std::array<float, 3> &start, const std::array<float, 3> &end);
    /**
     * Textures the scripts have swapped (SetSurfaceTexture): one surface's,
     * or every surface with a texture (bReplaceAllWorld), by its old one.
     * `surfaceSerial` counts the changes.
     */
    struct SurfaceSwaps {
        std::map<int, ObjectRef> surfaces;
        std::map<std::pair<const Package *, int>, ObjectRef> world;
        int serial = 0;
    };
    /** The swaps made so far. */
    const SurfaceSwaps &surfaceSwaps() const { return _surfaceSwaps; }
    /** SetSurfaceTexture: a surface drawn with another texture, or (`wholeWorld`) every surface with its texture. */
    void swapSurfaceTexture(int surf, VmObject *texture, bool wholeWorld);
    /** Destroys an actor as Actor.Destroy does: its Destroyed event, its owner's LostChild, then it's gone. */
    void destroy(VmObject *actor);
    /**
     * Ghosts (MakeGhost): actors taken out of the level for now, not
     * ticked, drawn, collided with or found by AllActors, until made
     * actors again (GhostActors brings them back as it finds them).
     */
    void makeGhost(VmObject *actor, bool ghost);
    /** The actors that are ghosts now. */
    const std::vector<VmObject *> &ghosts() const { return _ghosts; }
    /** How many actors were set aside at the start, placed as ghosts. */
    int placedGhosts() const { return _placedGhosts; }
    /** How many of the actors' strings were set from the map's .int. */
    int localizedSet() const { return _localizedSet; }
    /**
     * The camera the line being said asks for (its table's CAMERA column:
     * "CAM(A:x,y,z,pitch,yaw,roll F:fov D:dist)" in the world, R: the same
     * from the speaker); false if it asks for none of those.
     */
    bool dialogueCamera(std::array<float, 3> &at, std::array<int32_t, 3> &rotation, float &fov, float &dist);
    /**
     * The Fallen's effects (vm_effects.cpp). An actor's copies (its
     * MultiMesh list), in use, in order; each tick they move and age.
     */
    std::vector<VmObject *> multiMeshes(VmObject *actor);
    /** Moves an actor's copies on and ages them, as its physics mode has them (vm_effect_physics.cpp). */
    void moveMultiMeshes(VmObject *actor, float seconds);
    /**
     * The Fallen's physics modes that move the actor itself (trailing its
     * owner, drifting, free flight, fish, interpolation...).
     */
    void fallenPhysics(VmObject *a, int physics, float dt);
    /** Along a path of interpolation points (physPathing), as vm_effect_physics.cpp says. */
    void interpolate(VmObject *a, float dt);
    /**
     * The effects' ticks, each as Engine.dll's for its class (vm_effects.cpp
     * says how): an arc of sparks (CTVE_ChainSpark) and laying it out, a
     * beam's sections (CTVE_BeamFX), sparks (CTVE_Sparks), rain and snow
     * (CTVE_Weather; `fill`: started over, drops at every height).
     */
    ///@{
    void chainSparkTick(VmObject *spark, float seconds);
    void chainSparkUpdate(VmObject *spark);
    void updateBeamSections(VmObject *beam, float seconds);
    void sparkTick(VmObject *sparks, float seconds);
    void weatherTick(VmObject *weather, float seconds, bool fill);
    ///@}
    /**
     * Where the water's surface is on the way from `start` to `end` (the
     * first point where it goes in or out of a water zone); `start` if it
     * doesn't cross one.
     */
    std::array<float, 3> waterLine(const std::array<float, 3> &start, const std::array<float, 3> &end);
    /**
     * Decals stuck to the world: where, facing out which way, their top
     * which way, their texture and its scale.
     */
    struct Decal {
        std::array<float, 3> at{};
        std::array<float, 3> normal{};
        std::array<float, 3> up{};
        ObjectRef texture;
        float scale = 1;
    };
    /**
     * Decal.AttachDecal: the decal stuck to the surface within `distance`
     * behind it, its top along `direction` if that's not zero. The
     * surface's texture, or null if there's none there.
     */
    VmObject *attachDecal(VmObject *decal, float distance, const std::array<float, 3> &direction);
    /** The decal taken off the world. */
    void detachDecal(VmObject *decal) { _decals.erase(decal); }
    /** The decals stuck to the world, by their actor. */
    const std::map<VmObject *, Decal, MadeFirst> &decals() const { return _decals; }
    /**
     * The Fallen's player climbing (vm_climbing.cpp): what's ahead (a
     * wall, a ladder on it, a ledge on top), checked as it walks or falls,
     * and the hanging, climbing and clambering physics.
     *
     * This is where a line or box swept against the world and its movers
     * stopped, and on what.
     */
    struct Sweep {
        float time = 1;
        std::array<float, 3> at{};
        std::array<float, 3> normal{};
        VmObject *actor = nullptr;
        int32_t node = -1; // the level's BSP node hit, -1 for anything else
        /** Whether it hit anything. */
        bool hit() const { return actor != nullptr; }
    };
    /** A move's hit as a sweep's. */
    static Sweep sweepOf(const MoveHit &h) {
        Sweep s;
        s.time = h.time;
        s.normal = h.normal;
        s.actor = h.hit() ? h.actor : nullptr;
        s.node = h.node;
        return s;
    }
    /** A line or box (`extent` its half sizes) swept from `from` to `to`. */
    Sweep sweep(VmObject *a, const std::array<float, 3> &from, const std::array<float, 3> &to,
                const std::array<float, 3> &extent);
    /** A property of the player read as a float; `otherwise` if it has none. */
    float climbFloat(VmObject *a, const char *name, float otherwise);
    /** The player's view axis X (its Rotation, with its pitch). */
    std::array<float, 3> viewX(VmObject *a);
    /** CTVE_PlayerPawn's own default CollisionRadius (as Engine.dll reads it, not the subclass's). */
    float defaultRadius(VmObject *a);
    /**
     * The engine's tests for what's ahead of the player, each as its
     * function in vm_climbing.cpp says: TestStepUp, TestForStrongLedgeFooting,
     * TestForHandHold, TestForHangLedge, TestForLedge, CheckClimbing; the
     * player asked to change to climbing physics; ForceDuck. And the BSP
     * node touching one, and a node's top.
     */
    ///@{
    float testStepUp(VmObject *a, Sweep &hit, float stepHeight, float height, const std::array<float, 3> &start,
                     std::array<float, 3> delta, const std::array<float, 3> &extent);
    int32_t touchingNode(int32_t node, const std::array<float, 3> &normal, const std::array<float, 3> &at, float radius,
                         float height);
    float nodeTop(int32_t node);
    bool strongFooting(VmObject *a, const std::array<float, 3> &normal, const std::array<float, 3> &at);
    bool handHold(VmObject *a, const std::array<float, 3> &normal, const std::array<float, 3> &at);
    bool hangLedge(VmObject *a, const std::array<float, 3> &normal, std::array<float, 3> &at);
    bool testForLedge(VmObject *a, Sweep &hit, const std::array<float, 3> &delta, float *out = nullptr);
    float stepUpOnto(VmObject *a, float rise, const std::array<float, 3> &delta);
    bool checkClimbing(VmObject *a, const std::array<float, 3> &wallNormal, const std::array<float, 3> &dir, bool snap,
                       bool feet, bool chest, bool head);
    bool askClimb(VmObject *a, const std::array<float, 3> &wallNormal, int physics);
    void forceDuck(VmObject *a);
    ///@}
    /** physFalling's catch: a ladder, or a ledge to hang from, met by the player's reaching jump. */
    void climbCheck(VmObject *a, bool falling, float dt);
    /** The hanging, climbing and clambering physics. */
    void climbPhysics(VmObject *a, int physics, float dt);
    /** A pull up ended: the player on the ledge, wherever its animation had got to. */
    void endClamber(VmObject *a);
    /** Moved there at once, the camera's smoothing told (LocationOffset). */
    void setLocation(VmObject *a, const std::array<float, 3> &to);
    /** A pull up onto a ledge under way. */
    struct Clamber {
        std::array<float, 3> from{};
        std::array<float, 3> forward{};
        float ledge = 0;
        float reach = 0;
        float seconds = 0;
        float startFrame = -1;
        float lastFrame = 0;
        float done = 0;
        /** Where it ends: standing on the ledge (`height` the player's half height), past the wall. */
        std::array<float, 3> to(float height) const;
    };
    /**
     * The actors giving light now (a LightType and some brightness): where,
     * and their light's settings, for the lights that move and change
     * while the game runs (a spark's flash, an explosion's, a flashlight).
     */
    struct LitActor {
        VmObject *actor = nullptr;
        std::array<float, 3> location{};
        uint8_t type = 0;
        uint8_t brightness = 0;
        uint8_t hue = 0;
        uint8_t saturation = 255;
        uint8_t radius = 0;
        uint8_t period = 32;
        uint8_t phase = 0;
        uint8_t effect = 0;
        bool isStatic = false; // bStatic
    };
    /** The LitActors now. */
    void litActors(std::vector<LitActor> &out);
    /** A noise the AI may hear (MakeNoise; weapons' and projectiles' sounds). */
    /** A sound played as a noise the AI hears (PlaySound, PlayDummySound). */
    void soundNoise(VmObject *maker, float radius, bool dummy = false);
    /**
     * Whether the player hears a sound played by `source` as far as
     * `radius` (CheckHearSound), its volume lowered through walls.
     */
    bool hearsSound(VmObject *source, float radius, float &volume);
    /** Where the player hears from: its view target, else its camera. */
    bool listenerAt(Vec &at);
    /** A Sound's full name, its package's too, upper case ("MUSIC.TRKS_MOODY_FEAR"); empty if it isn't a package's. */
    static std::string soundName(VmObject *sound);
    /** The noises made and heard, for diagnostics. */
    struct NoiseStats {
        int made = 0;
        int heard = 0;
    } noise;
    /**
     * A script changed an actor's collision (SetCollision): the list of
     * those that collide is made again.
     */
    void collisionChanged() { _collidingDirty = true; }
    /**
     * One actor's tick on its own (ScriptTick: the HUD's portrait, kept
     * going while the game's paused): its scripts and its animation.
     */
    void tickActor(VmObject *actor, float seconds);

private:
    void init(VmObject *actor); // the engine's own properties of a new actor
    void attachViewport();      // the player's viewport and console
    Value *prop(VmObject *a, const char *name) {
        if (!a || !a->cls)
            return nullptr;
        const SlotCached &c = _slotCache[slotHash(a->cls, name)];
        const int slot = c.cls == a->cls && c.name == name ? c.slot : propSlot(a->cls, name);
        return slot >= 0 && size_t(slot) < a->values.size() ? &a->values[size_t(slot)] : nullptr;
    }
    int propSlot(const VmClass *cls, const char *name);
    void updateTouching(VmObject *a);
    void steer(VmObject *pawn, float seconds);
    void rotate(VmObject *a, float seconds);
    void moveBrush(VmObject *mover, float seconds);
    void animate(VmObject *actor, float seconds); // its animation on by a tick
    void endAnimWait(VmObject *actor, bool ended);
    void animateLayers(VmObject *actor, float seconds);
    // A pawn with one of The Fallen's meshes gets UpdateHeadAnimation each
    // tick: where its head looks, and its face (blinks, expressions).
    void updateHead(VmObject *actor);
    std::map<const VmClass *, bool> _pawnClasses;
    std::map<const VmObject *, bool> _c3dMeshes; // mesh objects in The Fallen's layout
    void endLayerWait(VmObject *actor, NameId group);
    std::array<float, 3> extentOf(VmObject *a);
    struct BrushBox {
        // in the brush's own coordinates
        std::array<float, 3> min{};
        std::array<float, 3> max{};
        std::array<float, 3> prePivot{};
        std::array<float, 3> mainScale{1, 1, 1};
        std::array<float, 3> postScale{1, 1, 1};
        float radius = 0;             // how far its brush reaches from where the mover is, however it's turned
        std::shared_ptr<Model> model; // its own BSP, if it has one
        std::shared_ptr<LevelCollision> collision;
    };
    bool brushBox(VmObject *mover, std::array<float, 3> &min, std::array<float, 3> &max);
    // A box swept by `delta` against a mover where it is now: its brush's
    // BSP if it has one, else its box.
    struct MoverSpace;
    bool moverSpace(VmObject *mover, MoverSpace &space);
    void hitWall(VmObject *a, const MoveHit &h);
    // Movement as Engine.dll's (vm_physics.cpp).
    struct ZoneFeel {
        std::array<float, 3> gravity{0, 0, -950};
        std::array<float, 3> velocity{};
        float groundFriction = 8;
        float fluidFriction = 1.2f;
        float terminal = 2500;
        bool water = false;
    };
    ZoneFeel zoneFeel(VmObject *a);
    std::array<float, 3> twoWallAdjust(const std::array<float, 3> &desired, std::array<float, 3> delta,
                                       const std::array<float, 3> &n, const std::array<float, 3> &oldN, float time);
    void calcVelocity(VmObject *a, std::array<float, 3> &v, std::array<float, 3> &accel, float dt, float maxSpeed,
                      float friction, bool fluid, bool brake, bool buoyant, const std::array<float, 3> &gravity);
    void stepUp(VmObject *a, const std::array<float, 3> &gravDir, const std::array<float, 3> &desiredDir,
                std::array<float, 3> delta, const MoveHit &hit);
    int physicsOf(VmObject *a);
    void setBase(VmObject *a, VmObject *base);
    void startZone(VmObject *a);
    void startBase(VmObject *a);
    void startAsSpawned(VmObject *a);
    std::string _options; // the URL's options, for InitGame and Login
    void walkPlayer(VmObject *a, float dt, int iterations = 0);
    void walkPawn(VmObject *a, float dt, int maxIterations, int iterations = 0);
    void startSwimming(VmObject *a, const Vec &from, const Vec &oldVelocity, float tick, float remaining);
    void playerStartSwimming(VmObject *a, const Vec &from);
    void simpleWalk(VmObject *a, float dt);
    void move(VmObject *a, int physics, float dt);
    void pawnRotation(VmObject *a, float dt, const std::array<float, 3> &velocityBefore);
    std::array<float, 3> findWaterLine(const std::array<float, 3> &in, const std::array<float, 3> &out);
    void swimPawn(VmObject *a, float dt, bool fish);
    void swimPlayer(VmObject *a, float dt);
    bool adjustToWaterSurface(VmObject *a, const std::array<float, 3> &from, const std::array<float, 3> &to);
    void measureWaterSurface(VmObject *a);
    float chestOffset(VmObject *a);
    // The water's surface over each swimming player, as last measured
    // (kNoSurface: none above it).
    std::map<VmObject *, float> _waterSurface;
    void landed(VmObject *a, const std::array<float, 3> &n, VmObject *on, float remaining, int iterations = 0);
    void fallPlayer(VmObject *a, float dt);
    void fall(VmObject *a, float dt, int iterations = 0);
    void swimOrFly(VmObject *a, float dt, bool swim);
    void updateBodyRegions(VmObject *a, bool events);
    bool moverNear(VmObject *mover, const std::array<float, 3> &start, const std::array<float, 3> &delta,
                   const std::array<float, 3> &extent);
    bool moverOverlaps(VmObject *mover, const std::array<float, 3> &centre, const std::array<float, 3> &extent);
    bool moverHit(VmObject *mover, const std::array<float, 3> &start, const std::array<float, 3> &delta,
                  const std::array<float, 3> &extent, float &time, std::array<float, 3> &normal);

    Vm &_vm;
    const Package &_map;
    VmObject *_levelInfo = nullptr;
    VmObject *_game = nullptr;
    VmObject *_levelObject = nullptr;
    VmObject *_player = nullptr;
    Model _model;
    bool _hasModel = false;
    std::unique_ptr<LevelCollision> _collision;
    std::map<int, BrushBox> _brushes; // movers' boxes, by export index
    // Property slots by class and name (the address of the name's text:
    // prop() is only given string literals).
    struct SlotKey {
        const VmClass *cls;
        const char *name;
        bool operator==(const SlotKey &) const = default;
    };
    struct SlotHash {
        size_t operator()(const SlotKey &k) const {
            return std::hash<const void *>()(k.cls) * 31 + std::hash<const void *>()(k.name);
        }
    };
    std::unordered_map<SlotKey, int, SlotHash> _slots;
    // In front of it, the most recent by a cheap hash of the two addresses
    // (prop is read millions of times a second).
    struct SlotCached {
        const VmClass *cls = nullptr;
        const char *name = nullptr;
        int slot = -1;
    };
    std::array<SlotCached, 4096> _slotCache{};
    static size_t slotHash(const VmClass *cls, const char *name) {
        return ((reinterpret_cast<uintptr_t>(cls) >> 4) * 0x9e3779b1u ^ reinterpret_cast<uintptr_t>(name)) & 4095;
    }

public:
    /** The slots of the properties collision reads, found once per class (`mover`: a Mover's). */
    struct CollideSlots {
        int location = -1;
        int radius = -1;
        int height = -1;
        int collideActors = -1;
        int blockActors = -1;
        int blockPlayers = -1;
        int isPlayer = -1;
        int owner = -1;
        int base = -1;
        bool mover = false;
    };

private:
    const CollideSlots &collideSlots(VmObject *a);
    std::unordered_map<const VmClass *, CollideSlots> _collideSlots;
    const std::vector<std::pair<VmObject *, const CollideSlots *>> &colliders();
    // Of those, the ones that collide with actors (bCollideActors) as the
    // tick began, with any spawned since and any whose collision a script
    // changed (SetCollision): the moves' loops go through only these.
    const std::vector<std::pair<VmObject *, const CollideSlots *>> &collidingActors();
    std::vector<std::pair<VmObject *, const CollideSlots *>> _colliders;
    int _collidersTick = -1;
    std::vector<std::pair<VmObject *, const CollideSlots *>> _colliding;
    int _collidingTick = -1;
    size_t _collidingCount = 0;
    bool _collidingDirty = true;
    size_t _collidersCount = 0;
    std::map<VmObject *, std::vector<VmObject *>, MadeFirst> _touching;
    std::map<VmObject *, Goal, MadeFirst> _goals;
    std::set<VmObject *, MadeFirst> _fallers;        // falling since a tick before
    std::map<VmObject *, int, MadeFirst> _animWaits; // actors in a latent FinishAnim, by their state serial then
    std::map<VmObject *, std::map<NameId, AnimLayer>, MadeFirst> _layers;
    std::map<VmObject *, SkinChannels, MadeFirst> _skins;
    std::map<VmObject *, TweenFrom> _tweenFrom;
    void noteTweenFrom(VmObject *actor, bool tweening);
    std::map<VmObject *, std::pair<NameId, int>, MadeFirst>
        _layerWaits; // in C3DFinishAnim: the group, the state serial
    struct ActorMesh;
    ActorMesh *actorMesh(VmObject *actor);
    const std::vector<Vec> *posedVertices(VmObject *actor, ActorMesh &mesh); // packed, as this tick has them
    const std::vector<std::array<float, 12>> *posedSkeleton(VmObject *actor, ActorMesh &mesh); // its bones, the same
    std::vector<LayeredPoser::Layer> posedLayers(VmObject *actor, ActorMesh &mesh, std::vector<std::string> &names);
    // The pose an actor shows now, each bone in its parent, its layers on
    // and before IK (a fade's start: AnimLayer::shown).
    std::shared_ptr<const std::vector<std::array<float, 12>>> shownPose(VmObject *actor);
    bool attachFrame(VmObject *actor, ActorMesh &mesh, const MeshAttachPoint &point, Vec &at, std::array<Vec, 3> &axes,
                     std::array<Vec, 3> *raw = nullptr);
    void toWorld(VmObject *actor, Vec &at, std::array<Vec, 3> *axes);
    Vec c3dScale(VmObject *actor);
    void placeAttached();
    std::map<const VmObject *, std::shared_ptr<ActorMesh>> _actorMeshes; // by mesh object
    std::shared_ptr<const std::vector<AnimationSet>> _animationSets;
    std::map<VmObject *, std::pair<int, std::vector<Vec>>> _posed; // each actor's vertices, and which tick's
    std::map<VmObject *, std::pair<int, std::vector<std::array<float, 12>>>> _posedBones; // its bones, the same
    void forgetPose(VmObject *actor);
    struct Attachment {
        VmObject *parent = nullptr;
        NameId parentPoint = 0;
        NameId childPoint = 0;
    };
    std::map<VmObject *, Attachment, MadeFirst> _attachments;
    struct Bends {
        /**
         * One of the scripts' turns this tick, in order (the engine's last
         * until the pose is worked out again: each tick the scripts make
         * them anew).
         */
        struct Op {
            int kind = 0; // 0 own axis, 1 in the actor's axes, 2 removed
            NameId bone = 0;
            int axis = 0;
            float degrees = 0;
            Rot rotation{};
            std::array<bool, 3> remove{}; // pitch, yaw, roll
        };
        std::vector<Op> ops;
        int64_t opsTick = -2;
        /** A limb's IK (`limbs`: 0 left arm, 1 right arm, 2 left leg, 3 right leg). */
        struct Ik {
            bool place = false;
            bool turn = false;
            Vec at{};
            std::array<Vec, 3> axes{};
            float placeWeight = 0;
            float turnWeight = 0;
            bool onBase = false; // reaching from the actor's own animation, under the layers
        };
        std::array<Ik, 4> limbs;
        /**
         * A limb's point in its end bone's axes, and the point's axes in
         * them (none if the mesh hasn't it: the bone itself), as this tick's
         * animation has the hand.
         */
        struct Effector {
            int tick = 0;
            Vec offset{};
            std::array<Vec, 3> axes{Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}};
        };
        std::array<Effector, 4> effectors;
    };
    Bends::Op &newBoneOp(VmObject *actor);
    void clearStaleBoneOps(VmObject *actor);
    std::map<VmObject *, Bends, MadeFirst> _bends;
    void loadPaths();
    Hud _hud;
    HudView _hudView;
    HudView _hudFrame;
    bool _hudFrameClear = false;
    struct Fli {
        int frames = 0;
        float frameSeconds = 1.0f / 30;
        double drawn = 0; // the real time it was last drawn
    };
    void tickFli(VmObject *texture, const Fli &fli, float seconds);
    double _realTime = 0;
    // The node a walk last stepped up against, as Engine.dll keeps it for
    // every walker (0x1054aa40): -2 after any other wall, -1 none.
    int32_t _lastLedgeNode = -2;
    std::map<VmObject *, Fli> _flis;
    VmObject *_canvas = nullptr;
    std::map<std::pair<const Package *, int>, std::shared_ptr<Font>> _fonts;
    struct BuiltLetters {
        FontLetters letters;
        std::shared_ptr<const MadeLetters> made;                        // of the translation's font.ttf; null without
        std::map<uint32_t, std::shared_ptr<const image::Image>> images; // null: not buildable
    };
    std::shared_ptr<ttf::Font> lettersFont(); // the translation's font.ttf, read once; null without
    std::shared_ptr<ttf::Font> _lettersFont;
    bool _lettersFontRead = false;
    std::map<const Font *, BuiltLetters> _builtLetters;
    using IntFile = std::map<std::string, std::vector<std::pair<std::string, std::string>>>; // by section, lower case
    std::map<std::string, IntFile> _intFiles;                                                // by file name, lower case
    // A line being said (or waiting for its speaker), as the engine's
    // dialogue keeps them: its thread, whose dialogue it is (the caller:
    // its conditions, its own lines), who says it and to whom, and how
    // long until it's done.
    struct DialogThread {
        int id = 0;
        int line = 0;
        VmObject *self = nullptr;
        VmObject *speaker = nullptr;
        VmObject *listener = nullptr;
        float seconds = 0;     // its voice's length
        float timeLeft = 0;    // until it's done: voice, pause and a quarter second
        float elapsed = 0;     // since it began
        bool queued = false;   // waiting for its speaker to be free
        bool hudClock = false; // a HUD line: timed while paused too
        int back = -1;         // the RETURNLINE pending in its thread
        std::string backPattern;
        int backFrom = -1;  // the line whose RETURNLINE that is (as the engine keeps it)
        size_t phoneme = 0; // lip-sync: the next mouth shape
    };
    // Each line's engine side: its key (TYPE SPK LST ID MISSION, no
    // listener ___), its type's priority (the tables' Types groups),
    // whether it runs on from the line before, what follows it and what
    // it returns to (resolved once if only one line fits), its tag, event
    // and condition (none if in brackets), and its camera flags (A 1, R 2,
    // C 4, D or T 8, V 16, H 32).
    struct DialogRec {
        std::string key;
        int group = 9;
        bool runOn = false;
        int next = -1;
        int back = -1;
        std::string nextPattern;
        std::string backPattern;
        std::string tag;
        std::string event;
        std::string condition;
        int flags = 0;
    };
    std::vector<DialogRec> _dialogRecs;
    std::vector<int> _dialogOrder; // the lines in key order
    std::vector<std::string> _dialogFaces;
    std::array<std::vector<std::pair<int, std::string>>, 4> _dialogHeaders; // Missions, Types, Speakers, Faces
    std::map<std::string, int> _dialogGroups;                               // a type's priority (1 the most)
    // Lip-sync, as the audio driver does it (vm_sound.cpp): a sound's
    // words and their phonemes (its WAV's phnm chunk), and the sounds
    // playing that have them, each moving its actor's mouth.
    struct LipWord {
        float start = 0;
        float end = 0;
        std::vector<std::pair<uint16_t, float>> phonemes; // IPA letter, start
    };
    std::map<std::pair<const Package *, int>, std::vector<LipWord>> _lipWords;
    const std::vector<LipWord> &lipWordsOf(const Package *package, int exportIndex);
    struct LipChannel {
        VmObject *actor = nullptr;
        int slot = 0;
        bool noOverride = false;
        const std::vector<LipWord> *words = nullptr;
        double start = 0;  // when it began, in level time
        float seconds = 0; // its length
    };
    std::vector<LipChannel> _lipChannels;
    double _lipLast = 0; // the level's time at the last update
    void lipSyncStop(LipChannel &c);
    void lipSyncUpdate();
    std::string playerSpeaker();
    bool missionFits(int index);
    int conditionTerm(const std::vector<std::string> &term, VmObject *actor);
    int bestLine(const std::string &pattern, NameId filterTag, VmObject *caller, int *count);
    // StartLine: 1 started, 2 waiting for its speaker, 0 refused.
    int startLine(int thread, int index, VmObject *caller, int back = -1, const std::string &backPattern = {});
    VmObject *speakerFor(int index, VmObject *caller);
    void endLine(DialogThread &t, bool cut);
    static bool keyFits(const std::string &pattern, const std::string &key, bool strict = false);
    struct PendingLine {
        int thread = 0;
        int line = -1;
        VmObject *caller = nullptr;
        int back = -1;
        std::string backPattern;
    };
    std::vector<PendingLine> _pendingLines; // lines that follow, started after the tick's endings
    void writeLineFields(DialogThread &t);
    // The AI's own lines (CTVE_DialogInput.DialogTick, as the engine's):
    // a type picked from each pawn's state, its line said by it, its
    // conditions about it.
    bool talksToPlayer(VmObject *pawn, float dist, bool noAction);
    void sayOwnLine(VmObject *pawn, const std::string &type, int32_t bit, float dist);
    bool hasDialogLines(const std::string &type, const std::string &speaker);
    int ownLine(VmObject *pawn, const std::string &type);
    void playOwnLine(VmObject *pawn, int index);
    // The path search's state per navigation point (visitedWeight,
    // bEndPoint, previousPath, cost...), kept between searches as the
    // engine keeps it (bClearPaths false reuses it).
    struct NavState {
        int visited = 10000000;
        int bestPathWeight = 0;
        int cost = 0;
        int previous = -1;
        bool endPoint = false;
    };
    std::vector<NavState> _navState;
    std::map<VmObject *, size_t> _navIndex;
    struct ClosestCache {
        bool filled = false;
        std::array<float, 3> center{};
        std::array<float, 3> last{};
        float radius = 0;
        std::vector<std::pair<float, VmObject *>> nodes;
    } _closest;
    MoveHit testMove(VmObject *a, const std::array<float, 3> &delta);
    bool waterAt(const std::array<float, 3> &p);
    int walkMove(VmObject *pawn, std::array<float, 3> delta, float threshold, float &floorZ);
    bool walkReachable(VmObject *pawn, std::array<float, 3> dest, float threshold, VmObject *goal);
    bool reachable(VmObject *pawn, const std::array<float, 3> &dest, float threshold, VmObject *goal);
    bool specFits(VmObject *pawn, const ReachSpec &s);
    const ReachSpec *specAt(VmObject *node, const char *list, int k);
    bool moverAllows(VmObject *pawn, const ReachSpec &s);
    bool canMoveTo(VmObject *pawn, VmObject *from, VmObject *to);
    std::mt19937 _barkRandom{13579};
    std::vector<std::pair<VmObject *, int>> _soundStops;
    struct TrackedSound {
        SoundRequest request;
        float start = 0;
        float seconds = 0;
    };
    std::vector<TrackedSound> _trackedSounds;
    void writeMeshGroups(ByteWriter &b, VmObject *actor);
    void writeMeshAttachments(ByteWriter &b, const VmObject *parent,
                              const std::map<const VmObject *, std::string> &names);
    bool usesC3DMesh(VmObject *actor);
    int _meshStates = 1000;    // new C3D mesh states' numbers (their names)
    VmObject _meshStateMarker; // stands for an actor's new mesh state while it's written
    void writeDialogEngine(ByteWriter &b, PackageWriter &w, const std::function<int32_t(VmObject *)> &refOf);
    VmObject *_musicActor = nullptr;
    float _musicStart = 0;
    void loadDialog();
    VmObject *dialogInput();
    float lineSeconds(const DialogLine &line);
    void beginLine(DialogThread &thread, int index);
    void tickDialog(float seconds);
    bool _dialogLoaded = false;
    std::vector<DialogLine> _dialogLines;
    std::vector<int> _dialogPlays;    // how often each line's been said
    std::vector<int> _dialogSaid;     // the lines begun, in order
    std::vector<float> _dialogSaidAt; // when each was begun
    std::vector<DialogThread> _dialogThreads;
    int _nextDialogThread = 1;
    int _currentThread = 0; // the thread whose line the level's fields show
    int _currentLine = -1;  // the line said last (its camera: GetDialogueCameraData)
    VmObject *_currentSpeaker = nullptr;
    uint32_t _dialogRandom = 1;
    std::map<std::string, float> _dialogSeconds; // each voice's length
    std::vector<ReachSpec> _reachSpecs;
    std::vector<VmObject *> _navigationPoints;
    LayeredPoser::Adjust adjustOf(VmObject *actor, ActorMesh &mesh);
    bool measureEffectors(VmObject *actor, ActorMesh &mesh, Bends &bends, const LayeredPoser::Adjust *adjust);
    int _ticks = 0;
    // One actor's tick (AActor::Tick); false if it did nothing (static,
    // asleep, or put off until its owner has ticked: onto `later`).
    bool tickActor(VmObject *a, float seconds, bool stopped, std::vector<VmObject *> &later);
    // The Fallen's sleep (AActor::Tick's first part): true to skip the
    // tick; and ShutDown, whether it may.
    bool sleeping(VmObject *a);
    bool mayShutDown(VmObject *a, float now, int zone);
    bool _tickedFlag = false;                           // ULevel's, flipped each tick
    std::unordered_map<const VmObject *, bool> _ticked; // each actor's bTicked
    std::array<float, 64> _zoneRenderTime{};
    int _cameraZone = -1;
    int _renderedTick = -100; // the tick a renderer last drew in
    std::mt19937 _sleepRandom{24680};
    int _placedGhosts = 0;
    int _localizedSet = 0;
    std::vector<VmObject *> _movers; // the level's, which traces of the world meet
    int _editorOnly = 0;
    std::vector<VmObject *> _actors;
    std::vector<VmObject *> _ghosts;
    LevelExtras _saved;                                       // a saved game's Level extras (a map's are empty)
    std::map<VmObject *, StateFrame, MadeFirst> _savedFrames; // the state each saved actor was in
    SurfaceSwaps _surfaceSwaps;
    std::map<VmObject *, Decal, MadeFirst> _decals;
    std::map<VmObject *, float> _sparkFlash; // sparks' lights, on for this long yet
    std::map<VmObject *, Clamber> _clambers; // pulls up onto ledges under way
    std::map<VmObject *, float> _copyStarts; // effects' copies: the life each started with
    float copyFloat(VmObject *mm, const char *name, float otherwise = 0);
    std::array<float, 3> copyVec(VmObject *mm, const char *name);
    void setCopyFloat(VmObject *mm, const char *name, float v);
    void setCopyVec(VmObject *mm, const char *name, const std::array<float, 3> &v);
    float copyAge(VmObject *mm);
    float copyAgeBefore(VmObject *mm, float age, float dt);
    bool stepCopy(VmObject *mm, float dt, bool accelerate, bool move, const std::array<float, 3> &extra);
    bool ageCopy(VmObject *mm, float dt);
    float _time = 0;
    std::set<int> _keysDown;
    std::string _travel;
    bool _travelItems = false;
    std::string _incomingTravel;
    float _carriedPlayedTime = -1;
    std::string travelText(const VmProperty &p, const Value &v);
    bool travelValue(const VmProperty &p, const std::string &text, Value &v,
                     const std::map<std::string, VmObject *> &byName);
    std::vector<VmObject *> acceptTravel(const std::string &text);
    bool outOfWorld(VmObject *actor, int physics);
    bool _quitAsked = false;
    bool _fastForward = false;
    std::filesystem::path _saveFolder;
    std::vector<SoundRequest> _soundRequests;
    Music _music;
    std::map<const VmObject *, bool> _streamed;
    bool _killSounds = false;
    float _masterVolume = -1;
};

/**
 * A named saved game's file name before its seconds played: its level's
 * title, at most 64 characters, spaces and what a file's name can't hold
 * as underscores.
 */
std::string savedGameBase(std::string_view title);

/**
 * A setting from a game's .ini ("Engine.Engine", "DefaultGame"); empty if
 * it isn't there.
 */
std::string iniSetting(const PackageSet &packages, std::string_view section, std::string_view key);
/** The same from another .ini in the game's System folder ("User.ini"). */
std::string iniSetting(const PackageSet &packages, std::string_view file, std::string_view section,
                       std::string_view key);
/**
 * The game type a game's levels run with: its .ini's [Engine.Engine]
 * DefaultGame ("DS9.DS9_GameInfo"), else Engine's GameInfo.
 */
std::string defaultGameType(const PackageSet &packages);

/**
 * A level's start, run for what it changes: its scripts' start-up events,
 * a player logging in, and `seconds` of ticks, then each placed actor compared with how it was
 * saved (destroyed, hidden, its draw type, its light's type and
 * brightness). For drawing a level as it looks when play begins.
 */
struct LevelStart {
    ScriptedActors changed;
    /** actors changed each way */
    int removed = 0;
    int hidden = 0;
    int shown = 0;
    int drawTypes = 0;
    int lights = 0;
    double milliseconds = 0;
    size_t errors = 0;
    size_t missingNatives = 0;
    int accessedNone = 0;
    std::string player;     // the player's class, once logged in
    std::string loginError; // why the player couldn't log in, if not
};
Error runLevelStart(const PackageSet &packages, const Package &map, const std::string &defaultGame, float seconds,
                    LevelStart &out);

/**
 * A level's placed actors as they were saved, taken before its start, to
 * tell afterwards what the start changed (as runLevelStart does): for
 * a level started to be played, which needn't be started again to draw.
 */
class LevelStartWatch {
public:
    /** Takes `map`'s placed actors as saved, before `level` starts. */
    LevelStartWatch(ScriptLevel &level, const Package &map);
    /** What changed since, into `out` (its changes and their counts). */
    void finish(LevelStart &out) const;

private:
    struct Was {
        int exportIndex;
        VmObject *actor;
        int drawType;
        int hidden;
        int lightType;
        int lightBrightness;
    };
    Vm &_vm;
    std::vector<Was> _before;
};

/**
 * The natives of Engine's Actor and its subclasses that a level needs
 * (registered once per VM; they work on vm.level).
 */
void registerEngineNatives(Vm &vm);
/**
 * The movement natives (Move, MoveSmooth, SetLocation, Trace, PointCheck,
 * SetPhysics, Pawn's MoveTo and kin): vm_physics.cpp.
 */
void registerMovementNatives(Vm &vm);
/** The Fallen's splines (vm_splines.cpp). */
void registerSplineNatives(Vm &vm);
/** The animation natives (vm_anim.cpp). */
void registerAnimationNatives(Vm &vm);
/** Bones, attachment points and attaching (vm_attach.cpp). */
void registerAttachNatives(Vm &vm);
/** The AI's paths (vm_paths.cpp). */
void registerPathNatives(Vm &vm);
/** The Fallen's dialogue (vm_dialog.cpp). */
void registerDialogNatives(Vm &vm);
/** The Fallen's documents and objectives (vm_documents.cpp). */
void registerDocumentNatives(Vm &vm);
/** The HUD's canvas (vm_canvas.cpp). */
void registerCanvasNatives(Vm &vm);
/** Resolve a console key's observed enum name, without guessing INI spellings. */
std::string consoleInputKeyName(Vm &vm, const VmClass *console, int key);
/** The console's commands, keys and travel (vm_console.cpp). */
void registerConsoleNatives(Vm &vm);
/** The HUD's saved games list (vm_save.cpp). */
void registerSaveNatives(Vm &vm);
/** Sounds and music (vm_sound.cpp). */
void registerSoundNatives(Vm &vm);
/** The Fallen's effects: arcs, beams, decals (vm_effects.cpp). */
void registerEffectNatives(Vm &vm);
/** Their random numbers started again, as each level starts (and Core's). */
void reseedEffectRandom();
void reseedEffectPhysicsRandom();
void reseedCoreRandom();
/** A map's reach list as stored (object references, not yet actors). */
struct RawReachSpec {
    int distance = 0;
    int start = 0;
    int end = 0;
    int radius = 0;
    int height = 0;
    int flags = 0;
    bool pruned = false;
};
Error readReachSpecs(const Package &map, std::vector<RawReachSpec> &out);

} // namespace reluva::unreal
