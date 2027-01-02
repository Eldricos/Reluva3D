// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A module's area: its rooms placed by its layout, their walkmeshes and
// what each sees, and its doors, placeables and creatures placed by its
// GIT, each the model its template's table row names. The game and the
// data viewer's area page draw one (area_view.h); the areas command
// loads them all.

#include "engines/odyssey/formats/bwm.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/formats/vis.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/formats/lip.h"
#include "engines/odyssey/render/scene.h"

#include "graphics/gfx3d.h"

#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::odyssey {

/**
 * The modules in a game folder's modules/: each MOD, and each RIM but a
 * module's _s, in the order Windows lists them.
 */
std::vector<std::string> modulesIn(const std::filesystem::path &root);

/**
 * The animation a placeable rests in by its `AnimationState`, as the
 * program reads it (0x585f03): 0 "default", 1 "open", 2 "close",
 * 3 "dead", 4 "on", 5 "off"; any other "default".
 */
std::string placeableRestAnimation(int64_t animationState);
/**
 * The animation a placeable plays going from resting in `from` to resting
 * in `to`, by the program's rules (0x63790f): empty for none.
 */
std::string placeableChangeAnimation(const std::string &from, const std::string &to);

/**
 * A module's area, its models made in a renderer. The module stays loaded
 * in the search until the caller unloads it; the renderer and the texture
 * cache must outlive what load() makes.
 */
class Area {
public:
    /** A room of the layout. */
    struct Room {
        std::string name;
        std::array<float, 3> position{};
        SceneModel *model = nullptr; // nullptr if it didn't read
        bool lightmapped = false;
        bool walkable = false;          // with a walkmesh: not a sky or a backdrop
        std::array<gfx::Vec3, 2> box{}; // in the area
    };
    /** A door, placeable or creature where the GIT puts it. */
    struct Placed {
        SceneModel *model = nullptr;
        gfx::Mat4 place = gfx::identity();
        int animation = -1;         // what it plays, or -1 for its rest pose
        float animationTime = -1;   // seconds into it; < 0: the frame's time
        SceneModel *head = nullptr; // a creature's, on `hook`
        int hook = -1;
        ObjectLighting lighting;
        bool creature = false;
        TextureCache::Texture texture;      // a creature's body texture, in place of its model's; id 0: none
        const MDLAnimation *talk = nullptr; // the face's shapes while it speaks, on its head or else its body
        LipSync::Mouth mouth;
        NodeTurn look; // its head, turned to whom it speaks with
    };
    /** A room's walkmesh as a see-through mesh. */
    struct WalkmeshMesh {
        gfx::MeshId mesh = 0;
        uint32_t indices = 0;
        size_t faces = 0;
    };

    /** Reads through `resources`, and the talk table, if any, for the area's name. */
    Area(kotor::Resources &resources, const TalkTable *talk) : _resources(resources), _talk(talk) {}
    ~Area() { release(); }
    Area(const Area &) = delete;
    Area &operator=(const Area &) = delete;

    /**
     * Loads a module and the first area its IFO names, with every room,
     * walkmesh and object it can; error() says why nothing was, and
     * problems() what was left out.
     */
    void load(const std::string &module, gfx::Renderer3D &renderer, TextureCache &textures);
    /** Destroys what it made. */
    void release();

    const std::string &error() const { return _error; }
    const std::vector<std::string> &problems() const { return _problems; }
    /** The area's resref, and its name as the ARE gives it. */
    const std::string &area() const { return _area; }
    const std::string &name() const { return _name; }
    const std::vector<Room> &rooms() const { return _rooms; }
    const std::vector<Placed> &placed() const { return _placed; }
    /** A placed object, to pose it. */
    Placed &placedAt(size_t index) { return _placed[index]; }
    const std::vector<WalkmeshMesh> &walkmeshes() const { return _walkmeshes; }
    const Visibility &visibility() const { return _visibility; }
    /** The models it read, each once, by name in lower case. */
    const std::map<std::string, std::unique_ptr<SceneModel>> &models() const { return _models; }
    /** The models it didn't find or read. */
    size_t modelsMissing() const;

    /** The smallest room whose box holds the point across; nullptr if none. */
    const Room *roomAt(const gfx::Vec3 &p) const;
    /** The box of the rooms one can walk in, or of all if none has a walkmesh. */
    std::array<gfx::Vec3, 2> walkableBox() const;
    /**
     * Where the module puts the player, and the way they face across (x, y):
     * module.ifo's Mod_Entry_X to Z and Mod_Entry_Dir_X and Y.
     */
    const gfx::Vec3 &entry() const { return _entry; }
    /** The rooms' lights, in the area. */
    const std::vector<SceneLight> &lights() const { return _lights; }
    /** The ARE's DynAmbientColor: the light on what has no lightmap. */
    const gfx::Vec3 &ambient() const { return _ambient; }
    /** The ARE's fog: SunFog, or MoonFog when IsNight; `far` 0 when it's off. */
    struct Fog {
        gfx::Vec3 color{};
        float near = 0;
        float far = 0;
    };
    const Fog &fog() const { return _fog; }
    /**
     * How much of what's in shadow still shows, 0 to 1: the ARE's
     * ShadowOpacity of 255, as screenshots of the original show (drawing.md).
     */
    float shadowOpacity() const { return _shadowOpacity; }
    /** The grass grown on the walkmeshes' grassy faces, one mesh a room, in the area. */
    const std::vector<WalkmeshMesh> &grass() const { return _grass; }
    /** Its texture: the ARE's Grass_TexName; 0 if none. */
    gfx::TextureId grassTexture() const { return _grassTexture; }
    /** How what isn't a room is lit at `p`: the ambient and the four lights that light it most. */
    ObjectLighting lightingAt(const gfx::Vec3 &p) const;
    const std::array<float, 2> &entryFacing() const { return _entryFacing; }

    /**
     * A creature of an appearance.2da row, as the program builds one
     * (systems/creatures.md): its body and texture by the variations, its
     * head on `headhook`, standing at `position` facing `facing` radians
     * anticlockwise from east. Its model is nullptr if it has none.
     */
    Placed creature(int64_t appearance, int bodyVariation, int textureVariation, const std::array<float, 3> &position,
                    float facing);
    /**
     * Adds to the area a creature its UTC describes, the body its armour
     * gives it, as the GIT's are placed; its index in placed(), or none if
     * it has no model.
     */
    std::optional<size_t> addCreature(const GFFStruct &utc, const std::array<float, 3> &position, float facing);

    /**
     * The height of the ground at (x, y): the face of a room's walkmesh
     * over or under it whose height is nearest `z` and no more than
     * `climb` above it; none if there's no such face or it can't be
     * walked on.
     */
    std::optional<float> groundAt(float x, float y, float z, float climb = 0.6f) const;
    /**
     * The room whose walkmesh face groundAt() stands on there, by its index
     * in rooms(): unlike roomAt(), it finds a room with no model, as a
     * doorway's walkmesh between two areas; none where groundAt() has none.
     */
    std::optional<size_t> roomUnder(float x, float y, float z, float climb = 0.6f) const;

    /**
     * Whether a step across from `from` to `to` meets a door's or a
     * placeable's walkmesh: ends on one of its faces seen from above, or
     * crosses one of their edges, at a height the faces reach.
     */
    bool blocked(const std::array<float, 3> &from, const std::array<float, 3> &to) const;
    /** Whether the straight line from `from` to `to` meets a face a room's model draws. */
    bool sightBlocked(const std::array<float, 3> &from, const std::array<float, 3> &to) const;
    /**
     * How far along the straight line from `from` to `to`, from 0 to 1, it
     * first meets a face a room's model draws or a shut door; none if it
     * meets neither.
     */
    std::optional<float> lineHit(const std::array<float, 3> &from, const std::array<float, 3> &to) const;

    /** A door of the GIT, as placed. */
    struct Door {
        size_t placed = 0; ///< its index in placed()
        std::string tag;
        bool locked = false;
        bool open = false;
        std::array<float, 3> position{};
        /** Where a creature stands to use it, one each side, by its closed walkmesh. */
        std::array<std::array<float, 3>, 2> uses{};
        /** The sound it opens with: placeableobjsnds.2da's `opened`; empty for none. */
        std::string openSound;
        /** The module it leads to, empty for none, and the tag of where there. */
        std::string linkedModule;
        std::string linkedTo;
    };
    const std::vector<Door> &doors() const { return _doors; }
    /** A placeable of the GIT the area could draw. */
    struct Placeable {
        size_t placed = 0; ///< its index in placed()
        std::string tag;
        std::array<float, 3> position{};
        /** Where a creature stands to use it, by its walkmesh's first two points. */
        std::array<std::array<float, 3>, 2> uses{};
        bool useable = false;
    };
    const std::vector<Placeable> &placeables() const { return _placeables; }
    /** The useable placeable the ray from `origin` meets first, by its walkmesh; -1 for none. */
    int placeableAt(const std::array<float, 3> &origin, const std::array<float, 3> &direction) const;
    /** A creature of the GIT the area could draw: its index in placed(), and where the GIT puts it. */
    struct Creature {
        size_t placed = 0;
        std::array<float, 3> position{};
    };
    const std::vector<Creature> &creatures() const { return _creatures; }
    /** Draws a placed object no more: a creature a script has destroyed. */
    void remove(size_t placed);
    /** A waypoint of the GIT: a place and a way to face across (x, y). */
    struct Waypoint {
        std::string tag;
        std::array<float, 3> position{};
        std::array<float, 2> facing{};
        /** Its note on the map, when it has one (HasMapNote) and it's shown (MapNoteEnabled); empty if not. */
        std::string mapNote;
    };
    const std::vector<Waypoint> &waypoints() const { return _waypoints; }
    /**
     * Where a link into this area names, by tag: a waypoint, else a door,
     * the side of it it's walked from; none if no object has the tag.
     */
    std::optional<Waypoint> linkTarget(const std::string &tag) const;
    /**
     * The nearest closed door whose closed walkmesh a ray from `origin`
     * along `direction` meets; -1 for none.
     */
    int doorAt(const std::array<float, 3> &origin, const std::array<float, 3> &direction) const;
    /**
     * Opens a closed door that isn't locked, or, with `evenLocked`, one
     * that is, as a script or a tool would; false if it can't be opened.
     */
    bool openDoor(int door, bool evenLocked = false);
    /** Shows a door already open, its opening not played: one its module was left with open. */
    void setOpened(int door);
    /** Closes an open door, as a script does; false if it isn't open. */
    bool closeDoor(int door);
    /** Locks or unlocks a door. */
    void setLocked(int door, bool locked);
    /**
     * Has a placeable go to rest in `animation`, a name of animations.2da's
     * placeable rows such as "open" or "close", playing the change between
     * first where its model has one; false if it has no such placeable.
     */
    bool playPlaceable(int placeable, const std::string &animation);
    /** The animation a placeable rests in, or is going to rest in: "default", "open" and so on. */
    std::string placeableRest(int placeable) const;
    /** Lets `seconds` pass for the doors opening and the placeables changing. */
    void update(float seconds);

    /** Reads the area's path points, its PTH; false if it has none that reads. */
    bool readPathPoints(GFF &out);
    /** A cell of a table, read through the search once; empty for `****` or none. */
    std::string cell(const std::string &tableName, int64_t row, const char *column);

    /**
     * How the camera follows the player: the ARE's CameraStyle row of
     * camerastyle.2da, as 0x630870 reads it; with no row, the program's
     * own values.
     */
    struct CameraStyle {
        float distance = 6.25f; ///< Metres from what it turns about.
        float pitch = 80;       ///< Degrees from straight down (inferred from its values).
        float height = 3.5f;    ///< Metres raised above the player.
        float viewAngle = 55;   ///< Degrees; 0 in the table is 55.
        float rotation = 0;     ///< Degrees a second it pans (guessed: not traced).
    };
    const CameraStyle &cameraStyle() const { return _cameraStyle; }
    /** A model by name, read the first time it's asked for and kept with the area's; nullptr if it doesn't read. */
    SceneModel *model(const std::string &name);

private:
    bool readGFF(const std::string &resref, uint16_t type, GFF &out);
    const TwoDA &table(const std::string &name);
    void readCameraStyle(int64_t row);
    void loadRooms();
    bool addWalkmesh(const std::string &room);
    void growGrass(const Walkmesh &w, size_t room);
    void loadObjects();
    Placed *place(const std::string &modelName, const std::array<float, 3> &position, float radians);

    kotor::Resources &_resources;
    const TalkTable *_talk;
    gfx::Renderer3D *_renderer = nullptr;
    TextureCache *_textures = nullptr;
    std::string _area;
    std::string _name;
    std::string _error;
    gfx::Vec3 _entry{};
    std::array<float, 2> _entryFacing{1, 0};
    gfx::Vec3 _ambient{};
    Fog _fog;
    float _shadowOpacity = 0;
    CameraStyle _cameraStyle;
    // The ARE's Grass_ fields.
    gfx::TextureId _grassTexture = 0;
    float _grassDensity = 0;
    float _grassSize = 0;
    std::array<float, 4> _grassQuarters{}; // LL, LR, UL, UR
    std::vector<WalkmeshMesh> _grass;
    std::vector<SceneLight> _lights;
    std::vector<std::string> _problems;
    std::map<std::string, std::unique_ptr<SceneModel>> _models; // nullptr if it didn't read
    std::map<std::string, std::unique_ptr<TwoDA>> _tables;
    std::vector<Room> _rooms;
    std::vector<Placed> _placed;
    std::vector<WalkmeshMesh> _walkmeshes;
    // Each room's walkmesh, in the area, and which of its faces can be walked on.
    std::vector<Walkmesh> _ground;
    std::vector<std::array<std::array<float, 3>, 3>> _sight; // the rooms' drawn faces, in the area
    std::vector<std::vector<bool>> _walkable;
    std::vector<size_t> _groundRoom; // each of _ground's rooms, by its index in _rooms
    std::optional<float> ground(float x, float y, float z, float climb, size_t &mesh) const;
    std::optional<float> faceHit(const std::array<float, 3> &from, const std::array<float, 3> &to) const;
    // Doors' and placeables' walkmeshes' faces, placed in the area.
    struct Obstacle {
        std::array<std::array<float, 3>, 3> corners;
        float bottom;
        float top;
    };
    std::vector<Obstacle> _obstacles; // the placeables'
    std::vector<Placeable> _placeables;
    std::vector<std::pair<size_t, size_t>> _placeableFaces; // each one's first in _obstacles, and how many
    std::vector<Door> _doors;
    std::vector<Waypoint> _waypoints;
    std::vector<Creature> _creatures;
    // Each door's walkmesh closed and opened, and how far into opening it is.
    struct DoorState {
        std::vector<Obstacle> shut;
        std::vector<Obstacle> opened;
        int opening = -1;
        int openedPose = -1;
        int closing = -1;
        int closedPose = -1;
        float time = 0;
    };
    std::vector<DoorState> _doorStates;
    struct PlaceableState {
        std::string rest = "default";
        int change = -1; // its animation while changing to `rest`, or -1
        float time = 0;
    };
    std::vector<PlaceableState> _placeableStates; // by placeable
    void restPlaceable(size_t placeable);
    std::vector<Obstacle> obstacles(const std::string &name, uint16_t type, const std::array<float, 16> &place,
                                    std::array<std::array<float, 3>, 2> *uses = nullptr);
    Visibility _visibility;
};

} // namespace reluva::odyssey
