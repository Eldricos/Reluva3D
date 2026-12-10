// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <functional>

// A level being played: its scripts run live (vm_level.h) with a player
// logged in, ticked in fixed steps as real time passes, steered by the
// controls, seen from where the game's own PlayerCalcView puts the camera.
// The Maps page draws it; reluva-tool ue-play drives it without a window.
// See docs/engines/unreal/games/ds9fallen/systems/playing.md.

#include "common/input_actions.h"
#include "engines/unreal/formats/actors.h"
#include "engines/unreal/formats/package_set.h"
#include "engines/unreal/vm/vm.h"
#include "engines/unreal/vm/vm_level.h"

#include <array>
#include <map>
#include <optional>
#include <set>
#include <memory>
#include <utility>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::unreal {

/** Expand pipe-separated native input commands using lowercase alias names.
 * Expansion is bounded to retain the existing interpreter's recursion limit.
 */
std::vector<std::string> expandInputCommands(const std::string &binding,
                                             const std::map<std::string, std::string> &aliases);

/** Return an action ID only for an explicitly allowed standalone command.
 * Aliases and compound commands are opaque, even if expansion looks simple.
 * Command and alias lookup keys must be lowercase.
 */
std::string standaloneInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases,
                                  const std::map<std::string, std::string> &commands);

/** Match a complete native expression against an explicitly approved action table.
 * Lookup keys are lowercase, with outer spaces removed from each command.
 * Reject aliases, empty segments and control characters.
 */
std::string exactInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases,
                             const std::map<std::string, std::string> &expressions);

/** Classify candidate movement expressions with documented axis magnitudes.
 * This is not a retail binding inventory or a runtime dispatcher.
 */
std::string movementInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases);

/** Classify candidate button/exec expressions with complete documented effects.
 * Candidate magnitudes follow the existing ScriptLevel runtime, not retail INI evidence.
 */
std::string buttonInputAction(const std::string &binding, const std::map<std::string, std::string> &aliases);

/** Read an effective native key setting, distinguishing absence from an empty value.
 * The VM resolves inherited settings; this is not a target-local storage snapshot.
 */
std::optional<std::string> nativeInputSetting(Vm &vm, const std::string &key);

/** Candidate inventory only; opaque keys prevent complete action snapshots. */
struct CandidateInputInventory {
    std::map<std::string, std::vector<std::string>> actions;
    std::set<std::string> opaque;
    std::set<std::string> empty;
};
/** Classify effective entries without inferring an unbound action from absence. */
CandidateInputInventory classifyInputInventory(const std::map<std::string, Vm::InputEntry> &entries,
                                               const std::map<std::string, std::string> &aliases);

/** Read Aliases[n] definitions from one [Engine.Input] section, by lowercase name.
 * Rejects malformed definitions rather than skipping them. */
bool parseInputAliases(const std::map<std::string, std::string> &settings, std::map<std::string, std::string> &out);

/** Diagnostic special-key observations, never a writable candidate inventory. */
struct ObservedSpecialInventory {
    std::map<std::string, std::string> actions;
    std::set<std::string> opaque;
    std::set<std::string> empty;
};

/** Recheck native evidence and classify the five unambiguous shared tokens.
 * @param aliases Empty, or the caller's view of the effective alias definitions;
 *                classification always uses the definitions read back now.
 */
bool classifyObservedSpecialInventory(Vm &vm, const VmClass *console, const std::map<std::string, std::string> &aliases,
                                      ObservedSpecialInventory &out);

/** Resolve an observed physical key with the effective aliases; explicit empty is
 * distinct from unsupported, and unreadable alias definitions reject the key. */
std::optional<std::string> observedSpecialAction(Vm &vm, const VmClass *console, uint32_t key);

/** Reversible dry-run changes, not authorization to write native settings. */
struct ObservedSpecialMove {
    std::map<std::string, std::string> changes;
    std::map<std::string, std::string> restore;
};

/** Stage one exact local expression onto an observed, explicitly empty special key. */
bool stageObservedSpecialMove(Vm &vm, const VmClass *console, const std::map<int, std::string> &expectedNames,
                              const std::map<std::string, Vm::InputEntry> &expected, std::string_view source,
                              std::string_view destination, ObservedSpecialMove &out);

/** Convert a candidate inventory only when the caller has verified complete key coverage.
 * Opaque entries, invalid alternatives or unknown actions reject the entire snapshot.
 */
bool candidateBindingSnapshot(const CandidateInputInventory &inventory, const std::set<std::string> &actions,
                              bool complete, std::map<std::string, std::vector<std::string>> &out);

/** Stage a candidate replacement using an existing exact expression as the template.
 * No storage is modified; output contains only changed physical keys.
 */
bool stageCandidateReplacement(const std::map<std::string, Vm::InputEntry> &entries,
                               const std::map<std::string, std::string> &aliases, const std::string &action,
                               const std::vector<std::string> &tokens, std::map<std::string, std::string> &out);

/** Stage coordinated replacements, releasing all changed actions before assigning keys. */
bool stageCandidateReplacements(const std::map<std::string, Vm::InputEntry> &entries,
                                const std::map<std::string, std::string> &aliases,
                                const std::map<std::string, std::vector<std::string>> &requests,
                                std::map<std::string, std::string> &out,
                                const std::map<std::string, std::string> &templates = {});

/** Experimental native adapter preflight; coverage must be established by the caller. */
class CandidateBindingPreflight {
public:
    CandidateBindingPreflight(Vm &vm, std::set<std::string> actions, std::map<std::string, std::string> aliases,
                              bool complete);
    /** Read a complete candidate snapshot, or leave output unchanged on rejection. */
    bool read(std::map<std::string, std::vector<std::string>> &out) const;
    /** Compare the expected snapshot and stage only target-local replacements. */
    bool stage(const std::map<std::string, std::vector<std::string>> &expected,
               const std::map<std::string, std::vector<std::string>> &changes,
               std::map<std::string, Vm::InputEntry> &entries, std::map<std::string, std::string> &writes,
               std::map<std::string, std::string> &templates) const;
    /** Track only metadata added by the acknowledged native transaction. */
    void setPendingTemplates(std::map<std::string, std::string> templates);
    /** Adopt committed metadata or discard rolled-back additions. */
    void finishTemplates(bool committed);

private:
    Vm &_vm;
    std::set<std::string> _actions;
    std::map<std::string, std::string> _aliases;
    bool _complete;
    std::map<std::string, std::string> _templates;
    std::map<std::string, std::string> _pendingTemplates;
    bool templatesUnchanged(const std::map<std::string, Vm::InputEntry> &entries) const;
    std::map<std::string, Vm::InputEntry> _aliasEntries;
    bool _aliasesObserved = false;
    bool aliasesUnchanged(const std::map<std::string, Vm::InputEntry> &entries) const;
};

/** Experimental adapter for explicitly verified candidate coverage, not a production capability. */
class CandidateNativeBindingAdapter : public input::NativeBindingAdapter {
public:
    CandidateNativeBindingAdapter(Vm &vm, std::vector<input::Action> actions,
                                  std::map<std::string, std::string> aliases, bool complete);
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;
    bool rollbackBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &previous) override;
    void finishTransaction() override;

private:
    Vm &_vm;
    CandidateBindingPreflight _preflight;
    std::map<std::string, std::string> _actionKeys;
    bool _validActions = true;
    bool translate(const input::BindingSnapshot &qualified, input::BindingSnapshot &bare) const;
    input::BindingSnapshot _before;
    bool _recoveryRequired = false;
};

/** Track native script button ownership independently of binding edits. */
class NativeButtonOwners {
public:
    /** Update a normalized button/key pair and return the remaining held state. */
    bool update(const std::string &button, const std::string &key, bool down) {
        if (down) {
            _owners[button].insert(key);
            return true;
        }
        const auto found = _owners.find(button);
        if (found == _owners.end())
            return false;
        found->second.erase(key);
        if (!found->second.empty())
            return true;
        _owners.erase(found);
        return false;
    }

private:
    std::map<std::string, std::set<std::string>> _owners;
};

/** A level being played (see the top of this file). */
class LevelPlay {
public:
    static constexpr float kTick = 1.0f / 30; // seconds a tick moves the level on

    /** Sets the level's scripts up; start() starts it. `packages` and `map` must outlive it. */
    LevelPlay(const PackageSet &packages, const Package &map);
    /**
     * Starts the level and logs a player in (as the .ini's [URL] says), at
     * the start tagged `portal` if one is given; or, given a saved game of
     * this map, carries on from it. `saveFolder`: where its games are
     * saved and listed; `configFolder`: where its settings are written.
     * Given `changes`, what the start changed in the placed actors goes
     * there, as runLevelStart tells it (with no ticks run).
     */
    Error start(const std::string &portal = {}, const std::filesystem::path &saved = {},
                const std::filesystem::path &saveFolder = {}, const std::filesystem::path &configFolder = {},
                LevelStart *changes = nullptr);

    /**
     * Moves the level on by `seconds` of real time, in whole ticks: at
     * most `maxTicks` at once, so when the scripts can't keep up the game
     * runs slower than real time rather than falling ever further behind. Returns ticks executed.
     */
    int advance(float seconds, int maxTicks = 4, const std::function<void()> &afterFirstTick = {});
    /** The controls held now, for the page to set. */
    ScriptLevel::Controls &controls() { return _level->controls; }
    /** A key bound to an exec function pressed: the player's Jump, Fire... */
    void press(const char *exec);
    /**
     * A key pressed or let go ("2", "F1"), as the player's .ini binds it
     * ([Engine.Input] in User.ini, else DefUser.ini: "2=Rifle"): the exec
     * functions it names, the buttons it holds. False if it's bound to none.
     */
    bool pressKey(const std::string &key, bool down = true);
    /**
     * Run a binding as pressKey runs a key's, for a launcher action: on the
     * press `binding` (an alias name, say) is expanded and kept under `owner`;
     * the release replays that snapshot. Owners share pressKey's namespace,
     * so name them apart from keys ("action:strafe").
     */
    bool pressCommand(const std::string &owner, const std::string &binding, bool down);
    /**
     * The game's binding of a key, read now from [Engine.Input].
     * @param inputKey An EInputKey, named by the game's own Console.
     * @return Empty for a key the game names but leaves unbound; nullopt for
     *         one it doesn't name (no Console, or not in its enum).
     */
    std::optional<std::string> keyBinding(int inputKey);
    /** The movement, jump, duck or fire action a binding is, read through the game's aliases; else empty. */
    std::string bindingAction(const std::string &binding);
    /** Release native commands held by the current input context. */
    void releaseNativeKeys();
    /**
     * A key going down or up as the engine first hands it on: to the
     * console's KeyEvent (`inputKey` an EInputKey: 13 Enter, 27 Escape, 37
     * to 40 the arrows, 0x70 F1...). The Fallen's console gives the arrows
     * and Enter to the HUD while its menus show. True if it took the key;
     * otherwise it's the bindings' (pressKey).
     */
    bool consoleKey(int inputKey, bool down);
    /** The game paused (Level.Pauser set: the menus). */
    bool paused() const;
    /**
     * The game's UWindow windows open (the options): the console's
     * Root.bUWindowActive; the mouse is theirs then.
     */
    bool windowsOpen() const;
    /**
     * Where the mouse is (in the screen's pixels) for those windows: the
     * console's MouseX and MouseY.
     */
    void consoleMouse(float x, float y);
    /**
     * The game's menu showing (the player's bShowMenu): the keys are all
     * the game's then.
     */
    bool menuShowing() const;
    /**
     * Where the game asked to travel ("CM01a_SW/CM01_A_Sisko01": a map,
     * then the start to begin at), once: empty after.
     */
    std::string takeTravel();
    /** The game asked to quit (its menu's Quit). */
    bool quitAsked() const;
    /** The HUD told of something (HudEvent: 1010, no game to quick load). */
    void hudEvent(int code);

    /**
     * Sounds, for the page to play (level_audio.cpp): what the scripts
     * asked for since last time, and where an actor is now (false once
     * it's gone).
     */
    ///@{
    std::vector<ScriptLevel::SoundRequest> takeSounds();
    bool locationOf(VmObject *actor, Vec3f &out);
    ///@}
    /** Its Velocity (false once it's gone). */
    bool velocityOf(VmObject *actor, Vec3f &out);
    /**
     * The listener's velocity, as the audio driver takes it: the player's
     * ViewTarget's, else the player's own.
     */
    Vec3f viewerVelocity();
    /**
     * The reverb where the listener is, as the driver sets it from the
     * zone: in water room 22 at 0.5, else the zone's ZoneRoomType at its
     * ZoneRoomFactor (room 0: none).
     */
    struct Room {
        int type = 0;
        float level = 0;
    };
    /** The Room at a point. */
    Room roomAt(const Vec3f &at);
    /**
     * Whether the level's walls (its BSP, not movers) stand between two
     * points, short of the last 24 units to `to`.
     */
    bool wallBetween(const Vec3f &from, const Vec3f &to);
    /** An actor's AmbientSound, at the loudness its settings give it. */
    struct Ambient {
        VmObject *actor = nullptr;
        ObjectRef sound;
        bool streamed = false; // one of the MP3s (at the music volume)
        bool music = false;    // named MUSIC: heard alike everywhere in range, faded in and out
        Vec3f at{};
        float radius = 0;
        float volume = 0;
        float pitch = 1;
    };
    /** Every actor's ambient sound now (those at no volume left out). */
    void ambientSounds(std::vector<Ambient> &out);
    /** The music: the Sound the player's CurrentMusic names, or null. */
    VmObject *currentMusic() { return _level->currentMusic(); }
    /** Whether a Sound is one of The Fallen's streamed (MP3) ones. */
    bool streamed(VmObject *sound) { return _level->streamedSound(sound); }
    /** The sounds stopped since last time (an actor and its slot). */
    std::vector<std::pair<VmObject *, int>> takeSoundStops() { return std::exchange(_level->soundStops(), {}); }
    /** How the music was last started (ScriptLevel::Music). */
    const ScriptLevel::Music &music() { return _level->music(); }
    /** The music has played to its end: CurrentMusic goes back to None, if it's still that. */
    void musicEnded(VmObject *sound) { _level->musicEnded(sound); }
    /**
     * The audio settings (the .ini's AudioDevice: MasterVolume,
     * SFXVolume, MusicVolume, SpeechVolume 0-255; UseStereo,
     * ReverseStereo) as the options leave them; the master volume as
     * SetMasterVolume has it for now (0-255; else the setting's).
     */
    ///@{
    std::string audioSetting(const std::string &key);
    float masterVolume();
    ///@}
    /** Whether the console's KillSound asked for every sound stopped since last time. */
    bool takeKillSounds();

    /**
     * Where the camera is, as the game puts it each frame
     * (PlayerCalcView): behind the player, or a cut scene's camera.
     */
    struct View {
        Vec3f location{};
        Rotator rotation;
        float fov = 90;            // degrees across
        bool letterbox = false;    // the HUD's black bars (a cut scene)
        VmObject *actor = nullptr; // whose eyes, if anyone's
    };
    /** Where the camera is now; a default View with no player. */
    View view();

    /** How an actor looks, as its properties say now. */
    struct Look {
        Vec3f location{};
        Vec3f prePivot{};
        Rotator rotation;
        Rotator preRotate; // a mesh's turn within Rotation
        float drawScale = 1;
        Vec3f axisScale{1, 1, 1}; // AxisScale: a mesh stretched along its own axes
        /**
         * bParticles: a mesh drawn as its Texture at each of its vertices,
         * placed as if DrawScale were 1 (DrawScale sizes the sprites);
         * with bRandomFrame, each vertex's texture is one of MultiSkins.
         */
        bool particles = false;
        bool randomFrame = false;
        int drawType = 0; // 1 sprite, 2 mesh, 3 brush...
        bool hidden = false;
        ObjectRef mesh;
        ObjectRef skin;
        ObjectRef texture;
        std::array<ObjectRef, 8> multiSkins{};
        std::string animSequence;
        float animFrame = 0;
        float animRate = 0;
        bool animLoop = false;
        /** Tweening into it (animFrame below 0): what it's tweening from. */
        std::string tweenFrom;
        float tweenFromFrame = 0;
        bool tweenFromLoop = false;
        uint8_t style = 1;
        float scaleGlow = 1;
        std::array<float, 3> colorFilter{1, 1, 1}; // ColorFilter: a sprite's tint
        uint8_t ambientGlow = 0; // AmbientGlow: added to the zone's ambient light on it (255: pulsing)
        /**
         * The Fallen's MultiTexture: drawn twice, its own skins in one style
         * and glow, then MultiTextureTwo over them in another (bMultiTextureOn).
         */
        struct MultiTexture {
            bool on = false;
            bool envMap = false;
            ObjectRef two;
            uint8_t oneStyle = 1;
            uint8_t twoStyle = 1;
            uint8_t twoFatness = 128;
            float oneGlow = 1;
            float twoGlow = 1;
            bool oneUnlit = false;
            bool twoUnlit = false;
            std::array<float, 3> colorFilter{1, 1, 1};
        } multi;
        float specular = 1;         // Specular: its highlights' strength
        bool unlit = false;         // bUnlit: as bright as its ScaleGlow, not the light where it is
        bool renderInitial = false; // bMultiMeshRenderInitial: drawn itself as well as its copies
        /** The Fallen's layered animations on parts of it (C3DPlayAnim). */
        struct Layer {
            std::string anim;
            std::string bone;
            bool rest = false; // the part is all but the bone and those under it
            float frame = 0;
            float weight = 0;
            std::array<bool, 3> clear{}; // its first bone keeps the actor's own yaw, pitch, roll
            bool loop = false;
            std::string group; // its animation group's name (FullBody, LowerTorso, UpperTorso)
            // Fading: the pose showing when the fade began, and whether out.
            std::shared_ptr<const std::vector<std::array<float, 12>>> from{};
            bool fadingOut = false;
        };
        std::vector<Layer> layers;
        /**
         * Its face's channels away from the neutral face (C3DSetSkinAnim:
         * Blink, EyeBrows, Phonemes), seconds into each.
         */
        struct Face {
            std::string anim;
            float seconds = 0;
            float weight = 0;
            // a tween's cross-fade
            float fromSeconds = 0;
            float fromWeight = 0;
            float mix = 1;
        };
        std::vector<Face> faces;
        /** What its scripts do to its bones on top (a back bent, a hand on a gun). */
        LayeredPoser::Adjust adjust;
    };
    /** An actor's Look now; false if it's gone. */
    bool look(VmObject *actor, Look &out);
    /**
     * Whether an actor may be seen: not hidden, and in one of `zones` (a
     * bit for each of the level's zones seen) if its zone is known. Cheap,
     * to pass over the rest before look().
     */
    bool mayBeSeen(VmObject *actor, uint64_t zones);
    /**
     * The Fallen's distance fog where `at` is: its zone's DistanceFogging
     * (units to full fog; 0 none) and DistanceFogColor (0-1).
     */
    float distanceFog(const Vec3f &at, std::array<float, 3> &color);
    /**
     * The lights drawing a corona (bCorona): where, its texture (the
     * actor's Skin, else its Texture), DrawScale, and its zone (-1 not
     * known). Hidden or not: a light actor is hidden, its corona isn't.
     */
    struct Corona {
        VmObject *actor = nullptr;
        Vec3f location{};
        ObjectRef texture; // its Skin
        float drawScale = 1;
        int zone = -1;
        uint8_t hue = 0;
        uint8_t saturation = 255;
        float radius = 0;     // its light's, world units (25 x (LightRadius + 1))
        bool isStatic = true; // bStatic: one of the level's own lights
        int32_t ref = 0;      // its export (object reference) in the level, 0 if spawned
    };
    /** Every light drawing a corona now. */
    void coronas(std::vector<Corona> &out);
    /**
     * One of an actor's copies (The Fallen's MultiMesh: particles, sparks, a
     * beam's sections), drawn as the actor is, in its own place, turned and
     * scaled (AxisScale, along its own axes), glowing and in its style;
     * with its own texture, for sprites.
     */
    struct Copy {
        Vec3f location{};
        Vec3f axisScale{1, 1, 1};
        Rotator rotation;
        float drawScale = 1;
        float scaleGlow = 1;
        std::array<float, 3> colorFilter{1, 1, 1};
        ObjectRef texture;
        uint8_t style = 1;
    };
    /**
     * An actor's copies. False if it has no list of them (it's drawn as
     * itself); with one, it's drawn as its copies only, even none yet,
     * unless it asks to be drawn as well (renderInitial).
     */
    bool copies(VmObject *actor, std::vector<Copy> &out);
    /**
     * The decals stuck to the world (Decal.AttachDecal), and their size:
     * their texture's, by their scale.
     */
    std::vector<ScriptLevel::Decal> decals() const;
    /**
     * It was drawn this frame (its LastRenderTime: The Fallen's heads and
     * faces only move on pawns drawn in the last few seconds).
     */
    void drawn(VmObject *actor);
    /** The zones drawn this frame (bit n, zone n), the view in `cameraZone`. */
    void zonesDrawn(uint64_t zones, int cameraZone) { _level->zonesRendered(zones, cameraZone); }
    /**
     * It's about to be drawn: C3DPreRender, as The Fallen's engine sends
     * (the player's weapon works out its tip and the crosshair).
     */
    void preRender(VmObject *actor);

    /** The VM running the scripts, and the level in it. */
    ///@{
    Vm &vm() { return *_vm; }
    ScriptLevel &level() { return *_level; }
    ///@}
    /** The player's pawn; null if none logged in. */
    VmObject *player() const { return _player; }
    /**
     * The live actor an object reference in the level's package names
     * (a placed light...); null if none or destroyed.
     */
    VmObject *actorAt(int32_t ref);
    /** The map's package. */
    const Package &map() const { return _map; }
    /** Why logging the player in failed; empty if it didn't. */
    const std::string &loginError() const { return _loginError; }
    /** Seconds played, and real seconds not yet played (when it's slower than real time). */
    ///@{
    float time() const { return _time; }
    float behind() const { return _behind; }
    ///@}
    /** The player's Health (0 with no player). */
    int health();
    /**
     * The level's title (from its .int, as CTVE_Document sets it) and its
     * objectives that are active now (LevelInfo's Objective_State 0).
     */
    ///@{
    std::string title();
    std::vector<std::string> activeObjectives();
    ///@}
    /** The name of the state the player's pawn is in ("none" if none). */
    std::string playerState();

    /** A key's binding in [Engine.Input] by its name ("W", "Ctrl"); empty if it has none. */
    std::string inputSetting(const std::string &key) const;

private:
    ObjectRef refOf(const Value *v) const;
    void refreshInputAliases();
    NativeButtonOwners _buttonOwners;
    std::map<std::string, std::vector<std::string>> _pressedCommands;
    std::map<std::string, std::string> _aliases; // the input aliases, by name (lower case)
    // Where each property look() reads is in a class's values, found
    // once per class (looking properties up by name for every actor every
    // frame took as long as the scripts' ticks).
    enum Field {
        kLocation,
        kPrePivot,
        kRotation,
        kDrawScale,
        kDrawType,
        kHidden,
        kMeshField,
        kSkin,
        kTexture,
        kMultiSkins,
        kAnimSequence,
        kAnimFrame,
        kAnimRate,
        kAnimLoop,
        kStyle,
        kScaleGlow,
        kLastRenderTime,
        kUnlit,
        kRenderInitial,
        kRegion,
        kAmbientSoundField,
        kSoundRadius,
        kSoundVolume,
        kSoundPitch,
        kCoronaField,
        kAmbientGlow,
        kSpecularField,
        kMultiTextureOn,
        kPreRotate,
        kAxisScale,
        kParticles,
        kRandomFrame,
        kFieldCount
    };
    const std::array<int, kFieldCount> &slotsOf(const VmClass *cls);
    int _regionZoneField = -1; // ZoneNumber's place in PointRegion
    std::unordered_map<const VmClass *, std::array<int, kFieldCount>> _slots;
    struct AmbientKind {
        bool known = false;
        bool keypoint = false;
    };
    std::unordered_map<const VmClass *, AmbientKind> _ambientKinds;
    std::array<NameId, kFieldCount> _names{};
    NameId _actorName = 0;

    const PackageSet &_packages;
    const Package &_map;
    std::unique_ptr<Vm> _vm;
    std::unique_ptr<ScriptLevel> _level;
    struct WallKey {
        std::array<uint32_t, 6> bits;
        bool operator==(const WallKey &o) const { return bits == o.bits; }
    };
    struct WallHash {
        size_t operator()(const WallKey &k) const {
            size_t h = 1469598103934665603ull;
            for (uint32_t b : k.bits)
                h = (h ^ b) * 1099511628211ull;
            return h;
        }
    };
    std::unordered_map<WallKey, bool, WallHash> _walls; // wallBetween's answers
    VmObject *_player = nullptr;
    std::string _loginError;
    float _time = 0;
    float _owed = 0;
    float _behind = 0;
};

} // namespace reluva::unreal
