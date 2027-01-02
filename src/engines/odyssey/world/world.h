// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A module's objects as scripts see them, and the routines that scripts
// call on them: what each object holds (its local variables and its queue
// of actions), the game's global variables, the code held for later, and
// the events sent. Only time passes; nothing moves, fights or talks, and
// a routine not written yet is counted and gives back its type's nothing
// (systems/routines.md).

#include "engines/odyssey/formats/dlg.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/script/machine.h"
#include "engines/odyssey/world/objects.h"

#include <array>
#include <set>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace reluva::odyssey {

/** A place: a position, a facing and an area, as `location` holds it (engine structure 2). */
struct Location : EngineValue {
    std::array<float, 3> position{};
    float facing = 0; ///< In degrees, anticlockwise from east, as `Location()` takes it.
    ObjectId area = kInvalidObject;

    bool equals(const EngineValue &other) const override;
};

/** An effect (engine structure 0): only `EffectDeath`'s and `EffectDamage`'s are made. */
struct ScriptEffect : EngineValue {
    enum class Kind { kDeath, kDamage };
    Kind kind = Kind::kDeath;
    int amount = 0; ///< A damage's hit points.

    bool equals(const EngineValue &other) const override;
};

/** An event sent to an object (engine structure 1): only `EventUserDefined`'s are made. */
struct ScriptEvent : EngineValue {
    int number = 0; ///< What `GetUserDefinedEventNumber()` gives.

    bool equals(const EngineValue &other) const override;
};

/** An action waiting in an object's queue. */
struct QueuedAction {
    uint16_t routine = 0; ///< What filled it: ActionDoCommand or an Action routine.
    std::vector<ScriptCall::Argument> arguments;
    std::optional<ScriptSituation> code; ///< ActionDoCommand's.
};

/**
 * A conversation going on (systems/conversations.md): the line it's on,
 * who says it to whom, and the replies the player may give.
 */
/**
 * How the program chooses a shot for a line whose CameraAngle is 0: from a
 * table of 19, walked from a place, in a direction and by a step its
 * resref's hash gives (0x59ecf0), one place for every entry and reply sent
 * (0x5a141b); its first line takes 2 (0x5a1481).
 */
class ShotWalk {
public:
    ShotWalk() = default;
    explicit ShotWalk(const std::string &resref);
    /** The angle a line is shot from, given its own, and the walk's next place. */
    uint32_t next(uint32_t angle);

private:
    uint32_t _at = 0;
    uint32_t _step = 1;
    bool _forward = false;
    bool _first = true;
};

struct Conversation {
    std::string resref;
    std::shared_ptr<const Dialog> dialog;
    ObjectId owner = kInvalidObject; ///< Its scripts run as this object
    ObjectId with = kInvalidObject;  ///< The one spoken to: GetPCSpeaker's
    size_t entry = 0;                ///< Into dialog->entries()
    ObjectId speaker = kInvalidObject;
    ObjectId listener = kInvalidObject;
    /** Into dialog->replies(), those the entry's links offer now, in order; none if it ends here. */
    std::vector<size_t> replies;
    ShotWalk shots;
    uint32_t angle = 0;      ///< The entry's CameraAngle, or for 0 the one the walk chose
    uint32_t replyAngle = 0; ///< The same for the replies offered, by the first's
    uint64_t lines = 0;      ///< How many entries it has been on, so a new one can be told from the last
    bool paused = false;     ///< By ActionPauseConversation, until ActionResumeConversation
};

struct GameObject;
/** How the log names an object: its kind, tag and number; "nothing" for nullptr. */
std::string describe(const GameObject *o);

/** tutorial.2da's row for ShowTutorialWindow's number, by 0x547020; -1 for one it has none for. */
int tutorialRowOf(int window);

/** An object as scripts see it. */
struct GameObject {
    WorldObject info;
    std::array<bool, 64> booleans{};    ///< GetLocalBoolean's, 0 to 63 as nwscript.nss says.
    std::map<int32_t, int32_t> numbers; ///< GetLocalNumber's.
    std::deque<QueuedAction> actions;
    double busyUntil = 0; ///< When the action under way ends, in the world's seconds.
    bool commandable = true;
    /** A trigger's: the creatures in its outline. */
    std::vector<ObjectId> inside;
    /** Taken out by DestroyObject: find() no longer gives it. */
    bool destroyed = false;
    /** A door's: opened, and GetLastOpenedBy's, who last opened it. */
    bool open = false;
    ObjectId openedBy = kInvalidObject;
    /** SetListening's and SetListenPattern's: each pattern by its number. */
    bool listening = false;
    std::map<int32_t, std::string> listenPatterns;
    /** SetMinOneHP's, and SetIsDestroyable's three. */
    bool minOneHP = false;
    bool destroyable = true;
    bool raiseable = true;
    bool selectableWhenDead = false;
    /** A creature's: its hit points came to nothing. */
    bool dead = false;
    /** Going where a move action sends it: busy until it's there. */
    bool moving = false;
    /** An item's: who holds it, and the INVENTORY_SLOT_ it's worn in; -1 for carried. */
    ObjectId holder = kInvalidObject;
    int slot = -1;
};

/** How long an object's animation for a script's ANIMATION_ number lasts, in seconds; < 0 if it has none. */
using AnimationLength = std::function<float(ObjectId object, int number)>;

/** Gives a compiled script by resref; nullptr if there's none. */
using ScriptLoader = std::function<std::shared_ptr<const NCSScript>(const std::string &resref)>;

/**
 * A module's objects and the routines scripts call on them. The routines
 * written are in routines.cpp; any other is counted in notWritten().
 */
class World : public ScriptHost {
public:
    World(const NWScript &routines, ScriptLoader loadScript);

    /** The game's global variables, as globalcat.2da names them: each Boolean and Number 0 at first. */
    void setGlobals(const TwoDA &catalogue);
    /** Takes a module's objects, replacing any. */
    void load(const ModuleObjects &objects);
    /** Adds the player, a creature, where the module's IFO puts them; its number. */
    ObjectId addPlayer(const std::array<float, 3> &position, const std::array<float, 3> &facing);
    /**
     * The player's class, classes.2da's row, at level 1, their rank in each
     * skill by SKILL_ number, and their GENDER_ number.
     */
    void describePlayer(int classRow, std::vector<int> skills, int gender = 0);
    /**
     * The object a conversation's line names: OWNER and PLAYER its two
     * sides, else the first with that tag; kInvalidObject for none, or
     * with no conversation.
     */
    ObjectId participant(const std::string &name);
    /** Where the party members' templates are read from. */
    void setBlueprints(BlueprintReader read) { _blueprints = std::move(read); }

    /** How many party members there can be, besides the player: nwscript.nss's NPC_ numbers 0 to 8. */
    static constexpr int kNPCs = 9;
    /** What ShowPartySelectionGUI asked for. */
    struct PartySelection {
        std::string exitScript;            ///< Run once the party is chosen.
        std::array<int, 2> forced{-1, -1}; ///< NPC numbers that must be in it; -1 for none.
    };
    /** The party selection asked for since the last call; none if none was. */
    std::optional<PartySelection> takePartySelection();
    /** The tutorial.2da rows ShowTutorialWindow asked for since this was last called, in order. */
    std::vector<int> takeTutorials();
    /** SetTutorialWindowsEnabled's: false holds every tutorial window back. */
    bool tutorialsEnabled() const { return _tutorialsEnabled; }
    /** Whether a script has made NPC `npc` one that can join. */
    bool available(int npc) const;
    /**
     * Makes NPC `npc` a party member, from the template it was made
     * available by, a metre behind the player; its number, or
     * kInvalidObject if it isn't available or its template can't be had.
     * One already in the party is given again.
     */
    ObjectId addPartyMember(int npc);
    /** Takes NPC `npc` out of the party; false if they weren't in it. */
    bool removePartyMember(int npc);
    /** The template NPC `npc` was made available by; empty if they aren't. */
    const std::string &availableTemplate(int npc) const;
    /**
     * Makes NPC `npc` one that can join, from the template `resref`, read
     * at once so that they can join in another module; false for a number
     * out of range or no resref. One whose template can't be read is
     * still made available, and read again as they join.
     */
    bool makeAvailable(int npc, const std::string &resref);
    /** Makes NPC `npc` one that can't join; one in the party stays in it. False if they weren't available. */
    bool removeAvailable(int npc);
    /** The UTC NPC `npc` was made available from; nullptr if it wasn't read. */
    const GFF *availableBlueprint(int npc) const;
    /** What a module left keeps of each object of its own. */
    struct ObjectState {
        std::array<bool, 64> booleans{};
        std::map<int32_t, int32_t> numbers;
        std::vector<std::string> items;
        bool destroyed = false;
        bool open = false;
        bool locked = false;
    };
    /** A module as it was left: its own objects, the module's and its GIT's, in load()'s order. */
    struct ModuleState {
        std::vector<ObjectState> objects;
    };
    ModuleState moduleState() const;
    /**
     * Puts the module's own objects as `state` left them, after load() and
     * before start(true); a state of another module's length is put as far
     * as both go.
     */
    void restoreModule(const ModuleState &state);
    /** Marks a door opened, as the area opens it. */
    void setOpen(ObjectId door, ObjectId by);
    /** A change scripts made to a door, for the area to show. */
    struct DoorChange {
        enum class Kind { kOpen, kClose, kLock, kUnlock };
        ObjectId door = kInvalidObject;
        Kind kind = Kind::kOpen;
    };
    /** An animation a script has an object play, for the area to show. */
    struct AnimationPlay {
        ObjectId object = kInvalidObject;
        int number = -1;    ///< The scripts' ANIMATION_ number; -1 to stop the one playing
        float speed = 1;    ///< Times its own
        float seconds = -1; ///< How long it plays before the rest pose comes back; < 0 until another
    };
    /** The animations asked for since last asked, in order; cleared. */
    std::vector<AnimationPlay> takeAnimations() { return std::exchange(_animations, {}); }
    /** Where an animation's length comes from; without one, each lasts no time. */
    void setAnimationLength(AnimationLength length) { _animationLength = std::move(length); }
    /** Where a script sends a creature, for the area to walk it there. */
    struct MoveOrder {
        ObjectId object = kInvalidObject;
        std::array<float, 3> to{};
        bool run = false;
        float range = 0;    ///< How near is there, in metres
        float timeout = -1; ///< Seconds it may take, a forced move's; < 0 for no limit of the script's
        bool stop = false;  ///< The move under way given up, by ClearAllActions
    };
    /** The moves asked for since last asked, in order; cleared. */
    std::vector<MoveOrder> takeMoves() { return std::exchange(_moves, {}); }
    /**
     * Whether the area walks the creatures moves send: with it, a mover is
     * busy until arrived() is called; without, each is put there at once.
     */
    void setMovesShown(bool shown) { _movesShown = shown; }
    /** A creature's move is over: it's there, or it gave up. */
    void arrived(ObjectId creature);
    /**
     * What the program tells the player, by its feedback's kind (0x5f9010):
     * 50 an item the party gained, 51 one it lost, 38 a member who joined.
     */
    struct Feedback {
        int kind = 0;
        std::string item;                 ///< The item's resref, for 50 and 51
        ObjectId member = kInvalidObject; ///< For 38
    };
    /** The feedback since last asked, in order; cleared. */
    std::vector<Feedback> takeFeedback() { return std::exchange(_feedback, {}); }
    /** How much of the screen a script's fade covers now, 0 to 1, and in what colour, 0 to 1 each. */
    struct Fade {
        float amount = 0;
        std::array<float, 3> colour{};
    };
    Fade fade() const;
    /** The films PlayMovie asked for since last asked, by resref, in order; cleared. */
    std::vector<std::string> takeFilms() { return std::exchange(_films, {}); }
    /** SetReturnStrref's: whether the map offers the return, and its two strings' numbers. */
    struct ReturnOffer {
        bool shown = false;
        int32_t text = 0;
        int32_t query = 0;
    };
    const ReturnOffer &returnOffer() const { return _returnOffer; }
    /** The objects a script has turned since last asked, in order, each once; cleared. */
    std::vector<ObjectId> takeTurned() { return std::exchange(_turned, {}); }
    /** Puts a creature at once at a place, facing as it says, dropping what it was doing. */
    void jump(ObjectId creature, const Location &to);
    /**
     * Makes a creature of the UTC `resref` at a place, facing as it says,
     * and runs its OnSpawn script; invalid if its template can't be read.
     */
    ObjectId createCreature(const std::string &resref, const Location &at);
    /** The creatures createCreature() has made since last asked, in order; cleared. */
    std::vector<ObjectId> takeCreated() { return std::exchange(_created, {}); }
    /** The creatures jumped since last asked, in order; cleared. Each is among the turned too. */
    std::vector<ObjectId> takeJumped() { return std::exchange(_jumped, {}); }
    /** Turns an object to a direction on the ground, with nothing shown: the area turns it too. */
    void face(ObjectId id, const std::array<float, 3> &direction);
    /** Whether SetLockOrientationInDialog keeps it from turning to whom it speaks with. */
    bool orientationLocked(ObjectId id) const { return _lockedTurns.count(id) != 0; }
    /** Whether SetLockHeadFollowInDialog keeps its head from following them. */
    bool headLocked(ObjectId id) const { return _lockedHeads.count(id) != 0; }
    /** The doors' changes since last asked, in the order made; cleared. */
    std::vector<DoorChange> takeDoorChanges() { return std::exchange(_doorChanges, {}); }
    /** What the game keeps from one module to the next. */
    struct Kept {
        std::map<std::string, int32_t> globals; ///< By name in lower case
        std::array<std::string, kNPCs> available;
        std::array<std::shared_ptr<const GFF>, kNPCs> templates; ///< Each one's UTC, read as they were made available
        std::vector<int> party;                                  ///< NPC numbers, in the order they joined
        std::vector<std::string> inventory;                      ///< The party's items, as inventory() gives them
        std::map<int, std::string> equipped;                     ///< The player's, as equipped() gives them
        std::vector<bool> tutorialsShown; ///< By tutorial.2da's row, which have shown; the area's to fill
        bool tutorialsEnabled = true;
        /** Each module left that modulesave.2da keeps, by its name in lower case; the area's to fill. */
        std::map<std::string, ModuleState> modules;
    };
    /** The party's items, each an item's resref, in the order they were had. */
    const std::vector<std::string> &inventory() const { return _inventory; }
    /** The items the player wears, each an item's resref, by the scripts' INVENTORY_SLOT_ number. */
    const std::map<int, std::string> &equipped() const { return _equipped; }
    /** Whether a script changed what the player wears since last asked; cleared. */
    bool takeWornChanged() { return std::exchange(_wornChanged, false); }
    /**
     * Puts the party's item at `index` of inventory() on the player in
     * `slot`, and what was there back in the inventory, at the end;
     * false if there's no such item.
     */
    bool equip(int slot, size_t index);
    /**
     * Takes every item `container` holds into the party's, then runs its
     * OnInvDisturbed as it with the player as the one disturbing it, if
     * any was taken; how many were taken.
     */
    size_t takeItems(ObjectId container);
    /** What this module leaves for the next. */
    Kept kept() const;
    /**
     * Takes what the last module left: its globals over this one's, the
     * NPCs available, and the party, each member made again from their
     * template behind the player, as addPartyMember() makes them. Call it
     * after load() and addPlayer(), before start().
     */
    void restore(const Kept &kept);
    /** The party besides the player, in the order they joined, as (NPC number, object). */
    const std::vector<std::pair<int, ObjectId>> &party() const { return _party; }

    /**
     * Runs the scripts the module runs as it starts (systems/routines.md):
     * the module's Mod_OnModLoad, each creature's ScriptSpawn, then the
     * area's OnEnter and the module's Mod_OnClientEntr with the player
     * entering; then everything they leave to do at once. A module come
     * back to (`returning`) runs neither Mod_OnModLoad nor the spawns.
     */
    void start(bool returning = false);
    /**
     * Lets `seconds` pass, a tick at a time: runs the held code that falls
     * due, when it does, and what it leaves to do.
     */
    void advance(float seconds);
    /**
     * Moves a creature to `to`. Each trigger whose outline, seen from
     * above, it comes into or leaves then runs its ScriptOnEnter or
     * ScriptOnExit, the creature the one entering or exiting, and what
     * they leave to do is done.
     */
    void moveTo(ObjectId creature, const std::array<float, 3> &to);
    /**
     * Starts the conversation `resref` with `owner` speaking to `with`, on
     * the first start whose script says true; `resref` "" is the owner's
     * own. False, and none started, if one is going on, the DLG can't be
     * had, or no start's script says true.
     */
    bool startConversation(ObjectId owner, ObjectId with, const std::string &resref);
    /** The conversation going on; nullptr if none. */
    const Conversation *conversation() const { return _conversation ? &*_conversation : nullptr; }
    /**
     * Gives the reply at `index` of conversation()->replies: runs its
     * script, then goes on to the first entry its links offer, or ends the
     * conversation if none does. With no replies, ends it.
     */
    void chooseReply(size_t index);
    /** Ends the conversation, running its abort script, not its end one, if `aborted`. */
    void endConversation(bool aborted = false);

    /** How long an action not written yet takes, and time's step: Reluva's own. */
    static constexpr double kTick = 0.05;

    /**
     * Runs a script as `self`, `entering` being GetEnteringObject's and GetExitingObject's;
     * false if there's no such script or it stopped at a fault (logged).
     */
    bool runScript(const std::string &resref, ObjectId self, ObjectId entering = kInvalidObject, int userEvent = 0,
                   int scriptVar = -1);

    void callRoutine(ScriptCall &call) override;

    /** Each script run and each fault, a line each. */
    const std::vector<std::string> &log() const { return _log; }
    /** The routines called that aren't written, and how often, by name. */
    const std::map<std::string, size_t> &notWritten() const { return _notWritten; }
    /** How many calls each routine has had, written or not, by name. */
    const std::map<std::string, size_t> &calls() const { return _calls; }

    GameObject *find(ObjectId id);
    const std::vector<std::unique_ptr<GameObject>> &objects() const { return _objects; }
    /** Takes `damage` from a creature, which dies at none left; none or less does nothing. */
    void damage(ObjectId creature, int damage);
    ObjectId player() const { return _player; }
    /** The one played: a member SetPartyLeader or a portrait's click made the leader, else the player. */
    ObjectId leader() const;
    /**
     * Makes NPC `npc` the leader, or the player for -1 (NPC_PLAYER).
     * @return False if `npc` isn't in the party.
     */
    bool setLeader(int npc);
    ObjectId module() const { return _module; }
    ObjectId area() const { return _area; }
    /** Seconds since start(). */
    double time() const { return _time; }
    /** A global Boolean or Number's value; 0 for a name the catalogue lacks. */
    int32_t global(const std::string &name) const;

    /** A quest's state, the ID of the journal entry it's at; 0 if it has none (systems/journal.md). */
    uint32_t journalState(const std::string &quest) const;
    /**
     * Puts a quest at `state`, as AddJournalQuestEntry does: not to a lower
     * one unless `allowLower`.
     * @return whether its state changed.
     */
    bool setJournalState(const std::string &quest, uint32_t state, bool allowLower = false);
    /** Takes a quest out of the journal. */
    void removeJournalState(const std::string &quest);
    /** Each quest given a state, by its tag in lower case. */
    const std::map<std::string, uint32_t> &journal() const { return _journal; }
    /** The quests in the journal, by tag in lower case, in the order they were first given a state. */
    const std::vector<std::string> &journalOrder() const { return _journalOrder; }

    /** The names of the routines written. */
    static std::vector<std::string> written();

    /** The seed of Random() and the like, so that a run can be had again. */
    void seed(uint32_t s) { _random.seed(s); }

private:
    friend struct Routines;

    // What the script running was started for.
    struct Context {
        ObjectId self = kInvalidObject;
        ObjectId entering = kInvalidObject;
        int userEvent = 0;
        int scriptVar = -1;
    };
    struct Held {
        double at = 0;
        uint64_t order = 0;
        ScriptSituation code;
    };
    struct Sent {
        ObjectId to = kInvalidObject;
        int number = 0;
    };

    void hold(ScriptSituation code, ObjectId self, float seconds);
    void resume(const ScriptSituation &code);
    void settle();
    void runFirstAction(GameObject &o);
    bool runDoorAction(const std::string &name, const GameObject &doer, const QueuedAction &a);
    bool runItemAction(const std::string &name, const QueuedAction &a);
    bool runAnimation(const std::string &name, GameObject &o, const QueuedAction &a);
    bool runMove(const std::string &name, GameObject &o, const QueuedAction &a);
    bool runAttack(const std::string &name, GameObject &o, const QueuedAction &a);
    bool runJump(const std::string &name, GameObject &o, const QueuedAction &a);
    bool runConversationAction(const std::string &name, GameObject &o, const QueuedAction &a);
    bool condition(const std::string &resref, ObjectId self);
    void enterLine(size_t entry);
    void playLineAnimations(const DialogNode &line);
    ObjectId byTag(const std::string &tag, ObjectId otherwise);
    std::vector<std::string> *carried(ObjectId holder);
    std::map<int, std::string> *worn(ObjectId holder);
    ObjectId item(ObjectId holder, int slot, const std::string &resref);
    bool held(const GameObject &item);
    const std::string &itemTag(const std::string &resref);
    const Context &context() const;

    const NWScript &_routines;
    ScriptLoader _loadScript;
    ScriptMachine _machine;
    std::vector<std::function<void(World &, ScriptCall &)>> _written; // by routine number; empty if not
    std::vector<std::unique_ptr<GameObject>> _objects;
    ObjectId _module = kInvalidObject;
    ObjectId _area = kInvalidObject;
    ObjectId _player = kInvalidObject;
    std::map<std::string, int32_t> _globals;  // by name in lower case
    std::map<std::string, uint32_t> _journal; // by quest tag in lower case
    std::vector<std::string> _journalOrder;
    std::vector<Held> _held;
    // A cut-scene attack's blow, due at `at`.
    struct Hit {
        double at = 0;
        ObjectId target = kInvalidObject;
        int result = 0;
        int damage = 0;
    };
    std::vector<Hit> _hits;
    uint64_t _heldCount = 0;
    std::vector<Sent> _sent;
    std::vector<Context> _contexts;
    double _time = 0;
    std::mt19937 _random{0};
    std::vector<std::string> _log;
    std::map<std::string, size_t> _notWritten;
    std::map<std::string, size_t> _calls;
    std::map<std::string, std::shared_ptr<const NCSScript>> _scripts; // by resref in lower case
    BlueprintReader _blueprints;
    std::vector<std::string> _inventory;
    std::map<int, std::string> _equipped;
    std::vector<DoorChange> _doorChanges;
    bool _wornChanged = false;
    std::vector<AnimationPlay> _animations;
    std::vector<ObjectId> _turned;
    std::vector<ObjectId> _jumped;
    std::vector<ObjectId> _created;
    std::set<ObjectId> _lockedTurns;
    std::set<ObjectId> _lockedHeads;
    // The fade SetGlobalFadeIn or Out last asked for: what it covered when
    // asked, held until `start`, then going from all of it (in) or none of
    // it (out) over `length` seconds.
    struct FadeOrder {
        bool out = false;
        double start = 0;
        float length = 0;
        float before = 0;
        std::array<float, 3> colour{};
    };
    FadeOrder _fade;
    std::vector<std::string> _films;
    std::vector<Feedback> _feedback;
    ReturnOffer _returnOffer;
    std::vector<MoveOrder> _moves;
    std::optional<Conversation> _conversation;
    uint64_t _conversationLines = 0;
    bool _movesShown = false;
    AnimationLength _animationLength;
    std::map<std::string, std::string> _itemTags;             // by resref, as the UTI gives
    std::map<ObjectId, size_t> _nextItem;                     // GetNextItemInInventory's, by holder
    std::array<std::shared_ptr<const GFF>, kNPCs> _templates; // each available one's UTC, if it read
    std::array<std::string, kNPCs> _available;                // each NPC's template; empty if not available
    std::vector<std::pair<int, ObjectId>> _party;             // besides the player
    ObjectId _leader = kInvalidObject;                        // a member leading, or none for the player
    std::optional<PartySelection> _partySelection;
    std::vector<int> _tutorials;
    bool _tutorialsEnabled = true;
    size_t _own = 0; // how many of _objects are the module's own, from load()
};

} // namespace reluva::odyssey
