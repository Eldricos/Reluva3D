// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game in an area: the module loaded, its area drawn from the camera
// that follows the player (docs/engines/odyssey/games/kotor/systems/camera.md),
// and its objects' scripts run (systems/routines.md).

#include "engines/odyssey/formats/jrl.h"
#include "engines/odyssey/game/area_map.h"
#include "engines/odyssey/game/area_sounds.h"
#include "engines/odyssey/game/container_screen.h"
#include "engines/odyssey/game/dialog_screen.h"
#include "engines/odyssey/game/ingame_menu.h"
#include "engines/odyssey/game/tutorial_windows.h"
#include "engines/odyssey/game/main_interface.h"
#include "engines/odyssey/game/party_screen.h"
#include "engines/odyssey/game/paths.h"
#include "engines/odyssey/render/area.h"
#include "engines/odyssey/render/area_view.h"
#include "engines/odyssey/render/scene.h"
#include "engines/odyssey/world/world.h"

#include "common/events.h"
#include "common/types.h"
#include "graphics/gfx3d.h"

#include <map>
#include <memory>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::odyssey {

class TalkTable;

namespace kotor {
class Resources;
}

/** Where the camera is and the way it looks. */
struct CameraPlace {
    gfx::Vec3 eye{};
    gfx::Vec3 forward{1, 0, 0};
};

/**
 * The camera of a style, turned `yaw` radians anticlockwise from east
 * about the player standing at `feet`: `distance` back from a point
 * `height` above what it follows, tilted `pitch` from straight down.
 */
CameraPlace followCamera(const Area::CameraStyle &style, const gfx::Vec3 &feet, float yaw);

/**
 * The follow camera's eye kept out of walls: lines from above the
 * player's `feet` to four points 0.35 m about `eye` are tried with
 * `hit`, and the eye comes in by the most any falls short, and up a
 * little (systems/camera.md#kept-out-of-walls).
 *
 * @param hit how far along a line, from 0 to 1, it meets something; none
 *            if it meets nothing.
 */
gfx::Vec3 keptOut(const gfx::Vec3 &feet, const gfx::Vec3 &eye,
                  const std::function<std::optional<float>(const gfx::Vec3 &, const gfx::Vec3 &)> &hit);

/** A camera the GIT places, for conversations' lines to look through (systems/conversations.md#cameras). */
struct PlacedCamera {
    int id = -1;
    gfx::Vec3 position{}; ///< On the floor; the eye is `height` above it
    float height = 0;
    float yaw = 0;        ///< Radians anticlockwise from east
    float pitch = 90;     ///< Degrees from straight down
    float viewAngle = 55; ///< Degrees, top to bottom
};

/** A GIT's `CameraList`, in its order. */
std::vector<PlacedCamera> readPlacedCameras(const GFFStruct &git);
/** Where a placed camera looks from, and along. */
CameraPlace placedView(const PlacedCamera &c);
/**
 * A conversation line's shot for CameraAngle 0 to 4, between the
 * speaker's and the listener's camera hooks (systems/conversations.md#cameras):
 * 1 at the speaker's face, 2 over the listener's shoulder, 3 from the
 * side of both, and 0 and 4 from `eye`, turned to the speaker.
 *
 * @param camHeight, targetHeight The line's CamHeightOffset and
 *        TarHeightOffset, in metres: added to the eye's and the aim's heights.
 * @param pullBack Metres angle 1 stands further back: cu_pb_range in
 *        dialoganimations.2da, for the speaker's animation.
 */
CameraPlace dialogShot(uint32_t angle, const gfx::Vec3 &speaker, const gfx::Vec3 &listener, const gfx::Vec3 &eye,
                       float camHeight, float targetHeight, float pullBack);
/**
 * A line's words as the conversation's screen shows them: all of them
 * with the Subtitles option on, and with it off only for a line whose
 * voice isn't heard (conversations.md#subtitles).
 */
std::string subtitle(const std::string &words, bool subtitles, bool voiced);

/** What the player looks like: character creation's choices. */
struct PlayerLook {
    int portrait = -1;       ///< portraits.2da's row; -1 for none drawn
    int classRow = 0;        ///< classes.2da's
    std::vector<int> skills; ///< The player's rank in each, by the scripts' SKILL_ number
    std::string name;        ///< As given; a conversation's <FullName>
};

/** A module played: its area, the player, and the player's camera. */
class AreaPlay {
public:
    /**
     * Loads `module` and its first area, the camera behind where it puts
     * the player.
     *
     * @param keys The controls' keys, in controlTable()'s order.
     * @param arriving The tag of the waypoint or door the player arrives
     *        at, from a door's link; empty, or none of that tag, for the
     *        module's entry.
     */
    Error open(kotor::Resources &resources, const TalkTable *talk, gfx::Renderer3D &renderer, const std::string &module,
               int width, int height, std::vector<int> keys, PlayerLook look = {}, const std::string &arriving = {});
    void close();
    /** Plays the area's sounds on `mixer`; none with nullptr, the first. */
    void setMixer(audio::Mixer *mixer) { _mixer = mixer; }
    /**
     * Draws the area's screens, such as the party selection, with
     * `painter`; with nullptr, the first, a script's party selection takes
     * the members it forces without one.
     */
    void setPainter(GUIPainter *painter) { _painter = painter; }

    void event(const Event &ev);
    /** Lets `seconds` pass. */
    void update(float seconds);
    /** Begins a frame and draws the area into it; the caller ends the frame. */
    void draw();
    /** Draws the main interface, or the screen open over the area, into `overlay`. */
    void drawOverlay(Surface &overlay);
    /** The films the area's scripts asked for since last asked, for the caller to play, in order; cleared. */
    std::vector<std::string> takeFilms();
    /** The feedback the player's been given since the game began, oldest first. */
    const std::vector<std::string> &messages() const { return _messages; }
    /** The main interface; nullptr with no painter, or if its layout didn't read. */
    const MainInterface *mainInterface() const { return _interface.get(); }
    /** The party selection screen while it's open, the world waiting; else nullptr. */
    const PartyScreen *partyScreen() const { return _partyScreen.get(); }

    const Area *area() const { return _area.get(); }
    const CameraPlace &camera() const { return _camera; }
    /** The player as drawn; its model nullptr if it has none. */
    const Area::Placed &player() const { return _player[0]; }
    /** The camera's turn, in radians anticlockwise from east. */
    float yaw() const { return _yaw; }
    /** Where the player stands. */
    const gfx::Vec3 &feet() const { return _feet; }
    /**
     * Opens every closed door tagged `tag`, locked or not, with its sound
     * and OnOpen, as a plot's conversation or fight would: for the tools'
     * walks through a module before those are played.
     * @return How many it opened.
     */
    int openDoor(const std::string &tag);
    /**
     * Tries every closed door tagged `tag` as a click on it would: opens an
     * unlocked one, and runs a locked one's OnFailToOpen.
     * @return How many it opened.
     */
    int tryDoor(const std::string &tag);
    /**
     * Kills each living creature tagged `tag`, as if hurt by all its hit
     * points: the render tool's, past fights before combat is played.
     * @return How many it killed.
     */
    int kill(const std::string &tag);
    /** Runs the player to (x, y) on the floor, as a click there would; false if there's no floor there. */
    bool walkTo(float x, float y);
    /** The places the player's run still has to pass, its end last; empty when not running. */
    const std::vector<PathPoints::Place> &route() const { return _route; }
    /**
     * Runs a script as the object tagged `self`, or the player if empty;
     * false if there's no world, no such object or no such script. For the
     * tools, to run what a conversation would before conversations are.
     */
    bool runScript(const std::string &resref, const std::string &self = {});
    /**
     * Starts the conversation `resref` with the player, owned by the
     * object tagged `owner`, or the player itself for "": for the tools, to
     * show one its area doesn't place. False if none starts.
     */
    bool startConversation(const std::string &resref, const std::string &owner = {});
    /** The party members following the player, as drawn, in the order they joined. */
    size_t followers() const { return _followers.size(); }
    /** Where the `i`th follower stands. */
    const gfx::Vec3 &followerFeet(size_t i) const { return _followers[i].feet; }
    /** Where a door opened leads, for the caller to open next. */
    struct Transition {
        std::string module;
        std::string arriving; ///< open()'s `arriving`.
    };
    /** The module a door leads to, once one that does is opened; none before. */
    const std::optional<Transition> &transition() const { return _transition; }
    /** The area's music, ambient loop and placed sounds. */
    const AreaSounds &sounds() const { return _sounds; }
    /**
     * Runs the one played to the useable placeable or the door tagged `tag`
     * and uses or opens it there, as a click on it does; false if none.
     */
    bool useTagged(const std::string &tag);
    /** The party's items, as the world keeps them. */
    const std::vector<std::string> &inventory() const;
    /** Each area creature playing a script's animation: its tag and the animation's name. */
    std::vector<std::pair<std::string, std::string>> scriptAnimations() const;
    /** Each area creature walking where a script sent it: its tag and where it is. */
    std::vector<std::pair<std::string, gfx::Vec3>> walkers() const;
    /** The Tutorial Popups option, for the next open(). */
    void setTutorialPopups(bool on) { _tutorialPopups = on; }
    /** The Subtitles option. */
    void setSubtitles(bool on) { _subtitles = on; }
    /** The tutorial windows; nullptr with no painter. */
    const TutorialWindows *tutorials() const { return _tutorials.get(); }
    /** The container's screen while one is open; nullptr otherwise. */
    const ContainerScreen *containerScreen() const { return _container.get(); }
    /** The conversation's screen while the world has one going on; nullptr otherwise, or with no painter. */
    const DialogScreen *dialogScreen() const { return _dialog.get(); }
    /** Ends the line shown, as a click does: its replies show, or the one blank one is given. */
    void skipLine();
    /** A voice a line began, and how long it is in seconds. */
    struct Voice {
        std::string resref;
        float seconds = 0;
        size_t lipKeys = 0;   ///< The keys of the LIP moving the speaker's mouth; 0 for none
        std::string talkFrom; ///< The model whose talk animation gives the mouth's shapes
    };
    /** The voices the conversation's lines began since last asked, in order; cleared. */
    std::vector<Voice> takeVoices();
    /** The in-game menus, while they're open; nullptr when not. */
    const InGameMenu *menu() const { return _menu.get(); }
    /**
     * Opens the in-game menus at `page`, as the interface's map and
     * inventory buttons do; false if they can't be.
     */
    bool openMenu(MenuPage page);
    /** The player's items worn and the party's they could wear, as the equipment shows them. */
    EquipmentView equipmentView() const;
    /** What the module leaves for the next: its globals, NPCs available and party; none with no world. */
    std::optional<World::Kept> kept() const;
    /** What the last module left, for the next open() to take; close() keeps it. */
    void carry(World::Kept kept) { _carried = std::move(kept); }
    /** The module's objects as its scripts see them; nullptr if they didn't load. */
    const World *world() const { return _world.get(); }

private:
    bool held(const char *action) const;
    void walk(float seconds);
    void step(float x, float y, float seconds);
    void click(int x, int y);
    void placePlayer();
    void startWorld(kotor::Resources &resources);
    void opened(int door);
    /** Runs a locked door's OnFailToOpen, clicked on and run to. */
    void failedToOpen(int door);
    bool stepOn(gfx::Vec3 &feet, float x, float y, float length) const;
    void takeParty();
    std::array<PartySlot, 9> partySlots(const std::array<int, 2> &forced) const;
    void finishParty(bool chosen);
    void spawnFollowers();
    std::string talkText(const GFFLocString &s) const;
    bool memberTemplate(int npc, GFF &out) const;
    void head(int door, int used);
    std::optional<std::array<float, 2>> leaderOnMap(float &facing) const;
    void runTo(const std::array<float, 3> &goal);
    bool clearWay(const PathPoints::Place &from, const PathPoints::Place &to, float height) const;
    float moveRate(int walkRate, int appearance, bool run);
    std::optional<std::array<float, 3>> floorAt(const gfx::Vec3 &origin, const gfx::Vec3 &ray) const;
    ObjectId placeableId(int placeable) const;
    void use(int placeable);
    ContainerItem itemRow(const std::string &resref) const;
    void closeContainer(bool take);
    void showTutorials();
    void follow(float seconds);
    /** The one played, whose model is _player[0]: the world's leader once takeLead() has caught up. */
    ObjectId controlled() const;
    /** Swaps the world's leader, if a member, into _player[0], and the one played before into their place. */
    void takeLead();
    /** Makes the member shown at a portrait, 2 or 3, the leader. */
    void clickPortrait(int place);
    void removeDestroyed();

    std::unique_ptr<TextureCache> _textures;
    std::unique_ptr<Area> _area;
    std::unique_ptr<AreaView> _view;
    gfx::Renderer3D *_renderer = nullptr;
    int _width = 0;
    int _height = 0;
    std::vector<int> _keys;
    std::vector<int> _down; // the controls' key codes held
    gfx::Vec3 _feet{};
    void equip();
    void showDoorChanges();
    void showFeedback();
    // Shows the world's conversation's line, opening or closing the screen with it.
    void showConversation(float seconds);
    // Plays a line's voice; its length in seconds, 0 if there's none to play.
    float startVoice(const std::string &resref);
    void stopVoice();
    // What the journal's page shows: the world's quests, read against global.jrl.
    JournalView journalView();
    // Moves the speaker's mouth by the voice's LIP of the same name, if both are found.
    void startLips(const std::string &resref, ObjectId speaker);
    void moveLips(float seconds);
    // An animated cut-scene's camera and stunts (conversations.md#animated-cut-scenes).
    void startCut(const Conversation &c);
    float cutLine(const DialogNode &entry);
    void playCut(float seconds);
    void endCut();
    Area::Placed *cutPlaced(ObjectId id);
    static void rest(Area::Placed &p, int animation);
    // Looks through the camera the conversation's line asks for, if it's one that's made.
    void lineCamera();
    void startShot(uint32_t angle, ObjectId speaker, ObjectId listener, const DialogNode &node);
    void turnInLine(ObjectId who, ObjectId toward);
    void look();
    void stopLooks();
    std::optional<gfx::Vec3> cameraHook(ObjectId id);
    void showAnimations();
    void showJumps();
    void showCreated();
    void startWalks();
    void walkCreatures(float seconds);
    void playAnimations(float seconds);
    float animationLength(ObjectId object, int number);
    void dress();
    int _playerAppearance = -1; // appearance.2da's row
    PlayerLook _look;
    std::vector<Area::Placed> _player{1}; // drawn with the area's creatures; then the followers
    struct Follower {
        ObjectId id = kInvalidObject;
        gfx::Vec3 feet{};
        float facing = 0;
        int rest = -1;
        int run = -1;
        float runDistance = 0;
        std::string portrait; // portraits.2da's baseresref
    };
    std::vector<Follower> _followers;                      // _player[1 + i]
    std::vector<std::pair<ObjectId, size_t>> _creatureIds; // the world's creatures, by index in the area's placed()
    // An area creature's animation a script plays, by the world's number.
    struct ScriptPlay {
        size_t placed = 0;
        int animation = -1;
        float time = 0;
        float speed = 1;
        float left = -1; // seconds until it rests; < 0: until another
        bool once = false;
    };
    std::map<ObjectId, ScriptPlay> _scriptPlays;
    // An area creature a script sends somewhere, by the world's number.
    struct Walker {
        size_t placed = 0;
        gfx::Vec3 feet{};
        std::vector<PathPoints::Place> route; // to go through, the last within range
        float range = 0;
        float speed = 0; // metres a second
        int animation = -1;
        float time = 0;
        float left = 0; // seconds until it gives up
    };
    std::map<ObjectId, Walker> _walkers;
    std::map<ObjectId, ObjectId> _looks; // who looks at whom, in conversation
    std::vector<std::string> _messages;  // kept from one module to the next
    float _facing = 0;                   // the player's, radians anticlockwise from east
    float _runRate = 0;                  // metres a second
    float _runDistance = 0;              // metres the run animation goes a loop
    int _rest = -1;                      // the player's animations: at rest, and running
    int _run = -1;
    int _door = -1;                        // the door clicked, run to and opened
    int _used = -1;                        // the placeable clicked, run to and used
    std::array<float, 3> _goal{};          // where the player runs to use it, or to stand
    float _goalLeft = 0;                   // seconds left to get there
    bool _going = false;                   // running to _goal, by _route
    std::vector<PathPoints::Place> _route; // the places still to run through, _goal's last
    PathPoints _paths;
    float _yaw = 0;
    float _time = 0;
    CameraPlace _camera;
    std::unique_ptr<NWScript> _routines;
    std::unique_ptr<World> _world;
    std::vector<ObjectId> _doorIds; // the world's number of each of the area's doors
    kotor::Resources *_resources = nullptr;
    audio::Mixer *_mixer = nullptr;
    AreaSounds _sounds;
    std::optional<Transition> _transition;
    const TalkTable *_talk = nullptr;
    GUIPainter *_painter = nullptr;
    std::unique_ptr<PartyScreen> _partyScreen;
    std::string _partyExit; // the open screen's exit script
    std::unique_ptr<MainInterface> _interface;
    std::string _leaderPortrait;
    ObjectId _controlled = kInvalidObject; // a member played, or none for the player
    std::optional<AreaMap> _map;
    std::optional<World::Kept> _carried;
    std::string _module;                                // in lower case
    std::map<std::string, World::ModuleState> _modules; // those left and kept, by name
    bool _keepsModule = true;                           // by modulesave.2da's IncludeInSave
    std::unique_ptr<ContainerScreen> _container;
    std::unique_ptr<DialogScreen> _dialog;
    uint64_t _dialogLines = 0; // the conversation's lines when the screen's was set
    float _lineLeft = 0;       // seconds before the line ends of itself
    std::vector<PlacedCamera> _placedCameras;
    std::optional<float> _lineViewAngle; // a placed camera's, in degrees, while one is looked through
    // A line's shot for CameraAngle 0 to 4, held to the lines after it
    // that keep it.
    struct Shot {
        uint32_t angle = 0;
        ObjectId speaker = kInvalidObject;
        ObjectId listener = kInvalidObject;
        gfx::Vec3 eye{}; // where the camera was as the line began
        float camHeight = 0;
        float targetHeight = 0;
        float pullBack = 0;
        bool blocked = false; // placed as a 1, a sight line of its own being blocked
    };
    std::optional<Shot> _shot;
    audio::SoundHandle _voice = 0; // the line's voice playing, or 0
    LipSync _lips;                 // its mouth's shapes
    Journal _journal;              // global.jrl, read the first time the menus open
    bool _journalRead = false;
    size_t _lipsPlaced = SIZE_MAX; // the speaker, by index in the area's placed(); SIZE_MAX for none
    // An animated cut-scene's, for the conversation `dialog` while it runs.
    struct CutPlay {
        SceneModel *model = nullptr; // the camera's model, or the stunt that lends its animations
        int animation = -1;          // what it plays: on the camera, or on the participant's model
        float time = 0;
    };
    struct CutStunt {
        CutPlay play;
        std::string participant;
        ObjectId id = kInvalidObject;
        SceneModel *body = nullptr; // the participant's model, lent the stunt's animations
        gfx::Mat4 place{};          // where it stood before
    };
    struct Cut {
        const Dialog *dialog = nullptr;
        CutPlay camera;
        int hook = -1; // camerahook, in the camera's model
        std::vector<CutStunt> stunts;
    };
    std::optional<Cut> _cut;
    float _lipsTime = 0;        // seconds into the voice
    std::vector<Voice> _voices; // begun since takeVoices()
    std::unique_ptr<InGameMenu> _menu;
    std::unique_ptr<TutorialWindows> _tutorials;
    std::vector<int> _tutorialsWaiting; // rows asked for while another was up
    bool _tutorialPopups = true;
    bool _subtitles = true;
    std::vector<bool> _tutorialsShown; // as the last module left them, until the windows open
    ObjectId _containerId = kInvalidObject;
    int _containerPlaceable = -1; // its index in the area's placeables
    void playAt(const std::string &sound, const std::array<float, 3> &at);
};

} // namespace reluva::odyssey
