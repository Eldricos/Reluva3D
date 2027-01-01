// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/game/objects.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/words.h"
#include "engines/platformer/game/world.h"

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace reluva::platformer {

const char *const kKeyColorNames[kKeyColors] = {"red", "blue", "green", "yellow"};

namespace {

// Properties several types share.
PropSpec skillProp() {
    return {"skill", "Skill", PropKind::kChoice, "easy", {"easy", "normal", "hard"}};
}
PropSpec facingProp() {
    return {"dir", "Facing", PropKind::kChoice, "left", {"left", "right"}};
}
PropSpec idProp() {
    return {"id", "Name", PropKind::kText, ""};
}
PropSpec colorProp(const char *fallback) {
    return {"color", "Colour", PropKind::kChoice, fallback, {"red", "blue", "green", "yellow"}};
}
PropSpec onProp(const char *fallback) {
    return {"on", "At First", PropKind::kChoice, fallback, {"off", "on"}};
}
PropSpec ticksProp() {
    return {"ticks", "Ticks Back", PropKind::kNumber, "0", {}, 0, 6000};
}
// An item's set: the Collection it counts towards.
PropSpec setProp() {
    return {"set", "Collection", PropKind::kLink, ""};
}
// A door's or holder's card, one of game.ini's items, asked for in place of a key gem: offered only in a game with items.
PropSpec itemProp() {
    return {"item", "Needs Card", PropKind::kText, ""};
}
PropSpec stompProp() {
    return {"stomp", "Pogo Stuns", PropKind::kChoice, "off", {"off", "on"}};
}
// An enemy a shot stuns: its shots, its points, what it works once stunned.
std::vector<PropSpec> stunnedProps(bool facing, const char *shots, const char *points) {
    std::vector<PropSpec> props;
    if (facing)
        props.push_back(facingProp());
    props.push_back({"shots", "Shots to Stun", PropKind::kNumber, shots, {}, 1, 50});
    props.push_back({"points", "Points", PropKind::kNumber, points, {}, 0, 100000});
    props.push_back(stompProp());
    props.push_back({"target", "Target", PropKind::kLink, ""});
    props.push_back({"boss", "Health Bar", PropKind::kChoice, "off", {"off", "on"}});
    props.push_back(setProp());
    props.push_back(skillProp());
    return props;
}

// The pickups a box can hold, and "none" for an empty one.
const std::vector<const char *> kBoxHolds = {"none",    "points", "drop",      "life",   "ammo",  "key", "goal",
                                             "ability", "health", "health_up", "weapon", "boost", "item"};
// A box's own properties: the rest of its line are its pickup's.
const char *const kBoxOwn[] = {"holds", "open", "hits", "after", "target", "set", "id"};

std::vector<ObjectSpec> makeSpecs() {
    const std::vector<const char *> kDirections = {"left",     "right",     "up",         "down", "up-left",
                                                   "up-right", "down-left", "down-right", "stop"};
    return {
        {"start",
         "Player Start",
         "Player",
         Where::kBoth,
         false,
         1,
         1,
         "player.stand",
         "Where the player starts: one in each level and map",
         {}},
        {"checkpoint",
         "Checkpoint",
         "Player",
         Where::kLevel,
         false,
         1,
         2,
         "checkpoint.off",
         "Touched, the player starts here again after losing a life, the level as it was then",
         {}},
        {"exit",
         "Exit Door",
         "Player",
         Where::kLevel,
         false,
         1,
         2,
         "exit",
         "Up at it leaves the level, finished; it can lead somewhere of its own, mark a name done for gates, and be "
         "hidden till a switch shows it",
         {{"to", "Leads To", PropKind::kLevel, "", {}, 0, 0, true},
          {"arrive", "Arrive At", PropKind::kText, ""},
          {"mark", "Marks Done", PropKind::kText, ""},
          idProp(),
          {"hidden", "Hidden", PropKind::kChoice, "no", {"no", "yes"}}}},
        {"sign",
         "Message Sign",
         "Player",
         Where::kBoth,
         false,
         1,
         1,
         "sign",
         "Up at it shows its message",
         {{"text", "Message", PropKind::kText, "Hello!", {}, 0, 0, false, true}}},

        {"points",
         "Points",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.100",
         "Worth its points when collected",
         {{"value", "Points", PropKind::kChoice, "100", {"100", "200", "500", "1000", "2000", "5000"}},
          skillProp(),
          setProp()}},
        {"drop",
         "Drop",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.drop0",
         "Enough of them make an extra life (game.ini's drops_for_life)",
         {skillProp(), setProp()}},
        {"life",
         "Extra Life",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.life",
         "One more life",
         {skillProp(), setProp()}},
        {"ammo",
         "Ammo",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.ammo",
         "Shots for the blaster",
         {{"amount", "Shots", PropKind::kNumber, "5", {}, 1, 99}, skillProp(), setProp()}},
        {"key",
         "Key Gem",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.key.red",
         "Opens a door of its colour, or fills a holder",
         {colorProp("red"), setProp()}},
        {"goal",
         "Goal Item",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.goal0",
         "Collect game.ini's goal_count of them to win; each is taken once",
         {setProp()}},
        {"ability",
         "Power-Up",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.ability.swim",
         "Taken, the player can swim, use the pogo stick or shoot from then on, if game.ini's Abilities don't start "
         "with it",
         {{"ability", "Gives", PropKind::kChoice, "swim", {"swim", "pogo", "shoot"}},
          {"text", "Message", PropKind::kText, "", {}, 0, 0, false, true},
          setProp()}},
        // Those of a game with health, weapons or boosts: the editor offers each only in such a game.
        {"health",
         "Health",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.health",
         "Gives health back, in a game with health (game.ini's health)",
         {{"amount", "Health", PropKind::kNumber, "1", {}, 1, 99}, skillProp(), setProp()}},
        {"health_up",
         "Health Up",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.health_up",
         "More health for the rest of the game, up to game.ini's max_health; the player who takes it is made whole",
         {{"amount", "More Health", PropKind::kNumber, "1", {}, 1, 10}, setProp()}},
        {"weapon",
         "Weapon",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.weapon.blaster",
         "One of the game's weapons (game.ini's [weapon]) and shots for it; one new to the player is put in hand",
         {{"weapon", "Weapon", PropKind::kText, ""},
          // Unset, the weapon's own Pickup Gives.
          {"amount", "Shots", PropKind::kNumber, "", {}, 0, 99},
          skillProp(),
          setProp()}},
        {"boost",
         "Boost",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.boost.invincible",
         "For a while: invincible, a higher jump, more speed or double points, as game.ini's boosts allow",
         {{"boost", "Gives", PropKind::kChoice, "invincible", {"invincible", "jump", "speed", "points"}},
          {"seconds", "Seconds", PropKind::kNumber, "10", {}, 1, 120},
          skillProp(),
          setProp()}},
        {"item",
         "Item to Carry",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.carry.bomb",
         "One of the game's items (game.ini's [item]): carried, up to its most, and used with Use Item",
         {{"item", "Item", PropKind::kText, ""},
          // Unset, the item's own Pickup Gives.
          {"amount", "Count", PropKind::kNumber, "", {}, 1, 99},
          skillProp(),
          setProp()}},
        // Those of a game whose game.ini's objects has them: the editor offers each only in such a game.
        {"box",
         "Item Box",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "box",
         "A crate, solid till it's opened as set; then it gives what it holds, and works its target",
         {{"holds", "Holds", PropKind::kChoice, "none", kBoxHolds},
          {"open", "Opened By", PropKind::kChoice, "any", {"any", "shot", "head", "pogo", "bomb"}},
          {"hits", "Hits to Open", PropKind::kNumber, "1", {}, 1, 20},
          {"after", "Once Opened", PropKind::kChoice, "breaks", {"breaks", "stays"}},
          {"target", "Target", PropKind::kLink, ""},
          setProp(),
          skillProp()}},
        {"word",
         "Bonus Word",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "word",
         "Unseen in play: its Bonus Letters, all taken in its order, give its bonus and work its target",
         {idProp(),
          {"word", "Word", PropKind::kText, "BONUS"},
          {"bonus", "Bonus", PropKind::kNumber, "10000", {}, 0, 1000000},
          {"each", "Points Each", PropKind::kNumber, "100", {}, 0, 100000},
          {"life", "Extra Life", PropKind::kChoice, "off", {"off", "on"}},
          {"target", "Target", PropKind::kLink, ""}}},
        {"letter",
         "Bonus Letter",
         "Items",
         Where::kLevel,
         false,
         1,
         1,
         "item.letter",
         "One letter of a Bonus Word, worth its Points Each; all taken in the word's order give its bonus",
         {{"word", "Word", PropKind::kLink, ""},
          {"index", "Letter", PropKind::kNumber, "1", {}, 1, kMaxWordLetters},
          skillProp()}},

        {"walker", "Walker", "Enemies", Where::kLevel, false, 1, 1, "walker0",
         "Walks to and fro, turning at walls and edges; a shot stuns it", stunnedProps(true, "1", "100")},
        {"hopper", "Hopper", "Enemies", Where::kLevel, false, 1, 1, "hopper0",
         "Hops towards the player; a shot stuns it", stunnedProps(true, "1", "200")},
        {"flyer", "Flyer", "Enemies", Where::kLevel, false, 1, 1, "flyer0",
         "Flies in waves, drifting towards the player; a shot stuns it", stunnedProps(true, "1", "200")},
        {"charger", "Charger", "Enemies", Where::kLevel, false, 1, 1, "charger0",
         "Walks, and charges at a player it sees ahead; a shot stuns it", stunnedProps(true, "2", "500")},
        {"dropper", "Dropper", "Enemies", Where::kLevel, false, 1, 1, "dropper0",
         "Clings to a ceiling and drops on a player below; a shot stuns it", stunnedProps(false, "1", "200")},
        {"guard",
         "Guard",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "guard0",
         "Walks to and fro and can't be stunned: shots only stop it a moment",
         {facingProp(), skillProp()}},
        {"enemy",
         "Game's Enemy",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "",
         "One of the enemy types the game makes of the engine's parts, in game.ini",
         {{"kind", "Type", PropKind::kText, ""},
          facingProp(),
          // Unset, each is the type's own.
          {"shots", "Shots to Stun", PropKind::kNumber, "", {}, 1, 50},
          {"points", "Points", PropKind::kNumber, "", {}, 0, 100000},
          {"stomp", "Pogo Stuns", PropKind::kChoice, "", {"off", "on"}},
          {"target", "Target", PropKind::kLink, ""},
          {"boss", "Health Bar", PropKind::kChoice, "", {"off", "on"}},
          setProp(),
          skillProp()}},
        {"shooter",
         "Shooter",
         "Enemies",
         Where::kLevel,
         false,
         1,
         1,
         "shooter",
         "Fixed, firing darts in its direction",
         {{"dir", "Fires", PropKind::kChoice, "left", {"left", "right", "up", "down"}},
          {"interval", "Ticks Between", PropKind::kNumber, "120", {}, 20, 6000},
          skillProp()}},

        {"platform",
         "Moving Platform",
         "Platforms",
         Where::kLevel,
         false,
         2,
         1,
         "platform",
         "Moves until an arrow turns it; a switch can stop and start it; it can carry a lamp in a dark level",
         {idProp(),
          onProp("on"),
          {"dir", "Moving", PropKind::kChoice, "right", kDirections},
          {"speed", "Speed", PropKind::kNumber, "12", {}, 1, 64},
          {"light", "Lamp", PropKind::kNumber, "0", {}, 0, kMaxLight}}},
        {"arrow",
         "Platform Arrow",
         "Platforms",
         Where::kBoth,
         false,
         1,
         1,
         "",
         "A platform, or on a map a wanderer, reaching it moves its way after (unseen in play)",
         {{"dir", "Points", PropKind::kChoice, "up", kDirections}}},
        {"fallplat",
         "Falling Platform",
         "Platforms",
         Where::kLevel,
         false,
         2,
         1,
         "fallplat",
         "Sinks while stood on, and comes back up after",
         {}},

        {"switch",
         "Switch",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "switch.off",
         "Up at it or a shot, as set, switches its target: a bridge, a door, a platform, a zapper, a light or the "
         "darkness",
         {{"target", "Target", PropKind::kLink, ""},
          {"by", "Worked By", PropKind::kChoice, "up", {"up", "shot", "either"}},
          ticksProp()}},
        {"plate",
         "Floor Plate",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "plate.up",
         "Stood on by the player or a stunned enemy, switches its target; let up, switches it back",
         {{"target", "Target", PropKind::kLink, ""}, ticksProp()}},
        {"bridge",
         "Bridge",
         "Mechanisms",
         Where::kLevel,
         true,
         4,
         1,
         "",
         "The front tiles in its area come and go with a switch",
         {idProp(), onProp("off")}},
        {"secret",
         "Secret Area",
         "Mechanisms",
         Where::kLevel,
         true,
         3,
         2,
         "",
         "Its tiles drawn in front that do nothing else go once the player comes in, and it counts as found",
         {}},
        {"counter",
         "Collection",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "counter",
         "Unseen in play: once all whose Collection it is are taken, beaten, opened or destroyed, it works its "
         "target, once",
         {idProp(),
          {"target", "Target", PropKind::kLink, ""},
          {"text", "Message", PropKind::kText, "", {}, 0, 0, false, true},
          {"count", "Shows Count", PropKind::kChoice, "off", {"off", "on"}},
          {"secret", "A Secret", PropKind::kChoice, "off", {"off", "on"}}}},
        {"holder",
         "Gem Holder",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "holder.empty",
         "Takes a key gem of its colour, or the card it asks for, and opens its target",
         {colorProp("red"), {"target", "Target", PropKind::kLink, ""}, itemProp()}},
        {"door",
         "Door",
         "Mechanisms",
         Where::kLevel,
         true,
         1,
         3,
         "",
         "The front tiles in its area open: touched with a key gem of its colour or the card it asks for, or by a "
         "switch, a plate or a holder",
         {idProp(),
          {"color", "Key", PropKind::kChoice, "none", {"none", "red", "blue", "green", "yellow"}},
          itemProp()}},
        {"zapper",
         "Zapper Beam",
         "Mechanisms",
         Where::kLevel,
         true,
         1,
         4,
         "",
         "A beam fatal to touch, on and off in turn; a switch stops and starts it",
         {idProp(),
          onProp("on"),
          {"on_ticks", "Ticks On", PropKind::kNumber, "90", {}, 1, 6000},
          {"off_ticks", "Ticks Off", PropKind::kNumber, "90", {}, 0, 6000},
          {"delay", "Ticks Late", PropKind::kNumber, "0", {}, 0, 6000}}},
        {"device",
         "Device",
         "Mechanisms",
         Where::kLevel,
         true,
         2,
         2,
         "device",
         "A machine to shoot or bomb its hits' worth; destroyed, it works its target and counts for its Collection",
         {{"hits", "Hits", PropKind::kNumber, "5", {}, 1, 99},
          {"by", "Harmed By", PropKind::kChoice, "either", {"shot", "bomb", "either"}},
          {"touch", "Touch", PropKind::kChoice, "safe", {"safe", "harms"}},
          {"points", "Points", PropKind::kNumber, "500", {}, 0, 100000},
          {"boss", "Health Bar", PropKind::kChoice, "off", {"off", "on"}},
          {"target", "Target", PropKind::kLink, ""},
          setProp(),
          skillProp()}},

        {"light",
         "Light",
         "Effects",
         Where::kBoth,
         false,
         1,
         1,
         "light",
         "Lights a dark level round it, as far as its Reach; named, a switch turns it off and on",
         {{"radius", "Reach", PropKind::kNumber, "48", {}, 8, kMaxLight}, idProp(), onProp("on"), skillProp()}},
        {"darkness",
         "Darkness",
         "Effects",
         Where::kLevel,
         false,
         1,
         1,
         "darkness",
         "While it's on, the level is as dark as it's set; a switch turns it off, lighting the whole level, and on",
         {idProp(), onProp("on")}},
        // Scripted events, of a game whose game.ini's objects has them: each is worked as a switch's target is.
        {"trigger",
         "Trigger Area",
         "Events",
         Where::kLevel,
         true,
         2,
         3,
         "",
         "Unseen in play: a player coming into it works its target, the first time only or each time",
         {{"target", "Target", PropKind::kLink, ""},
          {"repeat", "Works", PropKind::kChoice, "once", {"once", "each time"}},
          skillProp()}},
        {"spawner",
         "Spawner",
         "Events",
         Where::kLevel,
         false,
         1,
         1,
         "",
         "Unseen in play: while it's on, brings in enemies of its type here, one so many ticks after another; once "
         "all it brings are beaten, works its target",
         {idProp(),
          onProp("off"),
          {"kind", "Type", PropKind::kText, "walker"},
          facingProp(),
          {"count", "How Many", PropKind::kNumber, "5", {}, 0, 100},
          {"every", "Ticks Between", PropKind::kNumber, "90", {}, 10, 6000},
          {"most", "Most at Once", PropKind::kNumber, "3", {}, 1, 20},
          {"near", "Player Within", PropKind::kNumber, "0", {}, 0, 100},
          {"target", "Target", PropKind::kLink, ""},
          skillProp()}},
        {"shake",
         "Screen Shake",
         "Events",
         Where::kLevel,
         false,
         1,
         1,
         "",
         "Unseen in play: worked, the view shakes for its ticks; nothing of the play moves",
         {idProp(),
          {"ticks", "Ticks", PropKind::kNumber, "40", {}, 1, 600},
          {"strength", "Strength", PropKind::kNumber, "3", {}, 1, 8}}},
        {"flood",
         "Rising Liquid",
         "Events",
         Where::kLevel,
         true,
         4,
         4,
         "",
         "Water or lava filling its area up to a top that moves between the area's bottom and its top; worked, it "
         "moves the other way",
         {idProp(),
          {"liquid", "Liquid", PropKind::kChoice, "water", {"water", "lava"}},
          {"start", "Starts", PropKind::kChoice, "empty", {"empty", "full"}},
          onProp("off"),
          {"speed", "Speed", PropKind::kNumber, "4", {}, 1, 64},
          skillProp()}},
        {"crusher",
         "Crusher",
         "Events",
         Where::kLevel,
         true,
         2,
         2,
         "",
         "A solid block that drops till it meets the floor or its Reach, crushing what's under it, then goes back up: "
         "over and over while it's on, or once each time it's worked",
         {idProp(),
          onProp("on"),
          {"cycle", "Drops", PropKind::kChoice, "repeat", {"repeat", "once"}},
          {"down", "Drop Speed", PropKind::kNumber, "48", {}, 1, 128},
          {"up", "Rise Speed", PropKind::kNumber, "8", {}, 1, 64},
          {"wait_top", "Ticks Up", PropKind::kNumber, "60", {}, 0, 6000},
          {"wait_bottom", "Ticks Down", PropKind::kNumber, "30", {}, 0, 6000},
          {"reach", "Reach", PropKind::kNumber, "0", {}, 0, 100},
          skillProp()}},
        {"scroll",
         "Auto-Scroll",
         "Events",
         Where::kLevel,
         true,
         40,
         13,
         "",
         "Worked, or on from the start, the view moves its way across its area till it reaches the area's end, "
         "pushing the players on; one caught against a wall is crushed",
         {idProp(),
          onProp("off"),
          {"dir", "Way", PropKind::kChoice, "right", {"left", "right", "up", "down"}},
          {"speed", "Speed", PropKind::kNumber, "8", {}, 1, 64},
          skillProp()}},
        {"crate",
         "Crate",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "crate",
         "A block a player pushes by walking into it: it falls, is stood on, presses floor plates, and is broken by a "
         "crusher",
         {skillProp()}},
        {"rope",
         "Rope",
         "Mechanisms",
         Where::kLevel,
         false,
         1,
         1,
         "",
         "Hangs from the top of its tile: Up takes hold, left and right swing it, jump lets go with the swing's speed",
         {{"length", "Length", PropKind::kNumber, "5", {}, 1, 32}, skillProp()}},
        {"entrance",
         "Level Entrance",
         "World Map",
         Where::kMap,
         false,
         1,
         1,
         "entrance",
         "Jump or shoot on it to play its level",
         {{"level", "Level", PropKind::kLevel, ""},
          {"replay", "Replay", PropKind::kChoice, "no", {"no", "yes"}},
          idProp()}},
        {"gate",
         "Gate",
         "World Map",
         Where::kMap,
         true,
         1,
         1,
         "",
         "Its front tiles go once all it needs is done: its level, more levels or exits' marks, a count of levels, "
         "goal items",
         {{"level", "Opened By", PropKind::kLevel, "", {}, 0, 0, true},
          {"needs", "Also Needs", PropKind::kText, ""},
          {"levels_done", "Levels Done", PropKind::kNumber, "0", {}, 0, 1000},
          {"goals", "Goal Items", PropKind::kNumber, "0", {}, 0, 10000},
          {"ability", "Ability", PropKind::kChoice, "none", {"none", "swim", "pogo", "shoot"}}}},
        {"wanderer",
         "Wanderer",
         "World Map",
         Where::kMap,
         false,
         1,
         1,
         "wanderer0",
         "Walks to and fro along a path, turned by arrows; met, it sends the player back to the last entrance, or "
         "plays its level and is gone once it's done",
         {{"dir", "Moving", PropKind::kChoice, "right", kDirections},
          {"speed", "Speed", PropKind::kNumber, "8", {}, 0, 64},
          {"level", "Plays Level", PropKind::kLevel, "", {}, 0, 0, true}}},
        {"blocker",
         "Blocker",
         "World Map",
         Where::kMap,
         false,
         1,
         1,
         "blocker",
         "Stands in the way until all it needs is done, as a gate does; beside it, a jump shows its message",
         {{"level", "Leaves After", PropKind::kLevel, "", {}, 0, 0, true},
          {"needs", "Also Needs", PropKind::kText, ""},
          {"levels_done", "Levels Done", PropKind::kNumber, "0", {}, 0, 1000},
          {"goals", "Goal Items", PropKind::kNumber, "0", {}, 0, 10000},
          {"ability", "Ability", PropKind::kChoice, "none", {"none", "swim", "pogo", "shoot"}},
          {"text", "Message", PropKind::kText, "", {}, 0, 0, false, true}}},
        {"teleport",
         "Teleporter",
         "Mechanisms",
         Where::kBoth,
         false,
         1,
         1,
         "teleport0",
         "Takes the player to its target teleporter: on a map, jumped on; in a level, Up at it or touched, as set",
         {idProp(),
          {"target", "Target", PropKind::kLink, ""},
          {"by", "Worked By", PropKind::kChoice, "up", {"up", "touch"}, 0, 0, false, false, Where::kLevel}}},
    };
}

// The enemies a shot stuns, which can work a target once stunned.
bool stunnable(const std::string &type) {
    return type == "walker" || type == "hopper" || type == "flyer" || type == "charger" || type == "dropper" ||
           type == "enemy";
}

// The scripted events a target can be: each is worked as a switch's target is.
bool eventType(const std::string &type) {
    return type == "spawner" || type == "shake" || type == "flood" || type == "crusher" || type == "scroll";
}

// The engine's own enemies a Spawner brings by name.
bool spawnable(const std::string &kind) {
    return kind == "walker" || kind == "hopper" || kind == "flyer" || kind == "charger" || kind == "dropper" ||
           kind == "guard";
}

// What's wrong with a scripted event that its line and the level's tiles tell: one that never does anything, and a
// crusher with no room. `switched` is whether anything works it.
std::vector<std::string> eventProblems(const Level &level, const LevelObject &o, const std::string &the,
                                       bool switched) {
    std::vector<std::string> problems;
    const bool on = objectProp(o, "on") == "on";
    int w = 0;
    int h = 0;
    objectSize(o, w, h);
    if (o.type == "spawner") {
        if (!on && !switched)
            problems.push_back(the + " is off, and nothing works it, so it never brings any");
        if (objectNumber(o, "count", 5) == 0 && !o.prop("target").empty())
            problems.push_back(the + " has no end to what it brings (How Many 0), so its target is never worked");
        if (objectProp(o, "kind") == "guard" && !o.prop("target").empty())
            problems.push_back(the + " brings guards, which are never beaten, so its target is never worked");
    } else if (o.type == "shake" && !switched) {
        problems.push_back(the + " is worked by nothing, so it never shakes");
    } else if (o.type == "flood" && !on && !switched && objectProp(o, "start") == "empty") {
        problems.push_back(the + " starts empty and still, and nothing works it, so it's never seen");
    } else if (o.type == "crusher") {
        if ((objectProp(o, "cycle") == "once" || !on) && !switched)
            problems.push_back(the + " waits to be worked, and nothing works it, so it never drops");
        bool wall = false;
        for (int y = o.y; y < o.y + h; ++y)
            for (int x = o.x; x < o.x + w; ++x)
                wall = wall || level.tile(kFrontPlane, x, y) != 0;
        bool floor = false;
        for (int x = o.x; x < o.x + w && o.y + h < level.height; ++x)
            floor = floor || level.tile(kFrontPlane, x, o.y + h) != 0;
        if (wall)
            problems.push_back(the + " has front tiles in its area: it's drawn over them, and they may stop what it "
                                     "should crush");
        else if (floor)
            problems.push_back(the + " has tiles right under it, which may leave it no room to drop");
    } else if (o.type == "scroll") {
        const bool across = objectProp(o, "dir") == "left" || objectProp(o, "dir") == "right";
        const int along = across ? w * kTileSize : h * kTileSize;
        const int levelAlong = (across ? level.width : level.height) * kTileSize;
        if (along <= std::min(across ? 320 : 200, levelAlong))
            problems.push_back(the + text::format("'s area is no longer than the view along its way (%d pixels), so "
                                                  "it has nowhere to go",
                                                  across ? 320 : 200));
        if (!on && !switched)
            problems.push_back(the + " is off, and nothing works it, so it never starts");
    }
    return problems;
}

// Whether a value is one a property can have: a choice among its own, a number in its range; any for the rest.
bool allowed(const PropSpec &prop, const std::string &value) {
    int number = 0;
    switch (prop.kind) {
    case PropKind::kNumber:
        return parseNumber(value, number, prop.min, prop.max);
    case PropKind::kChoice:
        return std::find(prop.choices.begin(), prop.choices.end(), value) != prop.choices.end();
    default:
        return true;
    }
}

// What's wrong with what a switch, plate, holder or enemy works, if anything: one it can't switch, or a door it would
// switch back, which can't shut again once open.
std::string switchProblem(const LevelObject &object, const ObjectSpec &spec, const std::string &at,
                          const std::string &targetType) {
    const ObjectSpec *target = findObjectSpec(targetType);
    const std::string label = target ? target->label : targetType;
    if (targetType != "bridge" && targetType != "door" && targetType != "platform" && targetType != "zapper" &&
        targetType != "light" && targetType != "darkness" && targetType != "exit" && !eventType(targetType))
        return std::string("The ") + spec.label + at + "'s target is a " + label + ", which it can't switch";
    const bool back = object.type == "plate" || (object.type == "switch" && objectNumber(object, "ticks") > 0);
    if (back && targetType == "door")
        return std::string("The ") + spec.label + at +
               " opens its Door for good: a door can't shut again, but a Bridge's tiles can come back";
    if (back && targetType == "exit")
        return std::string("The ") + spec.label + at + " shows its Exit Door for good: once shown, it stays";
    return {};
}

// What's wrong with a game's enemy, which only the game knows: a type it hasn't, properties its type doesn't take.
std::vector<std::string> enemyObjectProblems(const Project &project, const LevelObject &object) {
    const std::string kind = objectProp(object, "kind");
    const std::string at = " at " + std::to_string(object.x) + "," + std::to_string(object.y);
    if (kind.empty())
        return {};
    const int index = enemyTypeIndex(project, kind);
    if (index < 0) {
        std::vector<std::string> names;
        for (const EnemyType &type : project.enemies)
            names.push_back(type.name);
        const std::string near = nearestName(kind, names);
        return {"The Game's Enemy" + at + " is of the type " + kind +
                ", which game.ini doesn't make, so it isn't in the level" +
                (near.empty() ? std::string() : " (" + near + "?)")};
    }
    const EnemyType &type = project.enemies[size_t(index)];
    std::vector<std::string> problems;
    if (type.shots == 0)
        for (const char *key : {"shots", "points", "stomp", "boss", "target", "set"})
            if (object.props.count(key))
                problems.push_back("The " + type.shownName() + at + " sets " +
                                   findPropSpec(*findObjectSpec("enemy"), key)->label +
                                   ", which does nothing: its type is never stunned");
    return problems;
}

// What's wrong with game.ini's health and boosts that it can still hold: what's set for health in a game without it,
// and a boost's number for a boost it hasn't.
std::vector<std::string> playerProblems(const Project &project) {
    std::vector<std::string> problems;
    const Project defaults;
    if (project.health == 0) {
        const auto unused = [&](const std::string &what) {
            problems.push_back(what + ", which does nothing in a game without health (health=0): every hit kills");
        };
        if (project.maxHealth != defaults.maxHealth)
            unused("max_health is set");
        if (project.hazardDamage != defaults.hazardDamage)
            unused("hazard_damage is set");
        for (const char *key : {"knock_back", "knock_up", "hurt_ticks"}) {
            const Tuning t;
            const int was = std::string_view(key) == "knock_back" ? t.knockBack
                            : std::string_view(key) == "knock_up" ? t.knockUp
                                                                  : t.hurtTicks;
            const int now = std::string_view(key) == "knock_back" ? project.tuning.knockBack
                            : std::string_view(key) == "knock_up" ? project.tuning.knockUp
                                                                  : project.tuning.hurtTicks;
            if (now != was)
                unused(std::string("[player]'s ") + key + " is set");
        }
        for (size_t i = 0; i < project.skills.size(); ++i)
            if (project.skills[i].extraHealth != kSkillDefaults[i].extraHealth)
                unused(std::string("[") + (i == 0 ? "easy" : i == 1 ? "normal" : "hard") + "]'s extra_health is set");
        for (const EnemyType &type : project.enemies)
            for (const auto &[key, value, fallback] :
                 {std::tuple{"damage", type.damage, 1}, std::tuple{"dart_damage", type.dartDamage, 1}})
                if (value != fallback)
                    unused("The enemy type " + type.name + " sets " + key);
    } else if (project.maxHealth < project.health) {
        problems.push_back(text::format("max_health is %d, less than health, %d: a Health Up gives nothing",
                                        project.maxHealth, project.health));
    }
    for (const char *key : {"boost_jump", "boost_walk"}) {
        const bool jump = std::string_view(key) == "boost_jump";
        const int value = jump ? project.tuning.boostJump : project.tuning.boostWalk;
        if (value != (jump ? Tuning().boostJump : Tuning().boostWalk) &&
            !(project.boosts & (1 << ((jump ? kBoostJump : kBoostSpeed) - 1))))
            problems.push_back(std::string("[player]'s ") + key + " is set, which does nothing: boosts has no " +
                               (jump ? "jump" : "speed"));
    }
    return problems;
}

// What's wrong with a game's health, weapon, boost or item in a level, or a card a door or holder asks for, which
// only the game knows.
std::vector<std::string> itemProblems(const Project &project, const LevelObject &object) {
    const std::string at = " at " + std::to_string(object.x) + "," + std::to_string(object.y);
    const ObjectSpec *spec = findObjectSpec(object.type);
    if (!spec)
        return {};
    const std::string the = std::string("The ") + spec->label + at;
    if ((object.type == "box" || object.type == "device" || object.type == "word" || object.type == "letter" ||
         object.type == "trigger" || object.type == "crate" || object.type == "rope" || eventType(object.type)) &&
        !objectOffered(object.type, project)) {
        const std::string name = object.type == "word" ? "letter" : object.type;
        return {the + " is in a game whose game.ini's objects hasn't " + name + ", so it isn't in the level"};
    }
    if (const std::string kind = objectProp(object, "kind");
        object.type == "spawner" && !spawnable(kind) && enemyTypeIndex(project, kind) < 0) {
        std::vector<std::string> names = {"walker", "hopper", "flyer", "charger", "dropper", "guard"};
        for (const EnemyType &type : project.enemies)
            names.push_back(type.name);
        const std::string near = nearestName(kind, names);
        return {the + " brings " + (kind.empty() ? std::string("no Type") : kind) +
                ", which is neither the engine's enemy nor one game.ini makes, so it brings none" +
                (near.empty() ? std::string() : " (" + near + "?)")};
    }
    // Not the engine's, its type is one the game makes: one it doesn't is said of above.
    if (const std::string kind = objectProp(object, "kind");
        object.type == "spawner" && !spawnable(kind) && !object.prop("target").empty() &&
        project.enemies[size_t(enemyTypeIndex(project, kind))].shots == 0)
        return {the + " brings " + kind + ", which is never stunned (shots 0), so its target is never worked"};
    // What a box holds is said of as that pickup alone would be, as the box's.
    if (object.type == "box") {
        const LevelObject inner = boxContents(object);
        const ObjectSpec *held = findObjectSpec(inner.type);
        std::vector<std::string> problems;
        if (!held || !boxCanHold(inner.type))
            return {};
        const std::string alone = std::string("The ") + held->label + at;
        for (std::string &problem : itemProblems(project, inner))
            problems.push_back(the + "'s " + held->label + problem.substr(alone.size()));
        return problems;
    }
    if ((object.type == "health" || object.type == "health_up") && project.health == 0)
        return {the + " does nothing in a game without health (game.ini's health), so it isn't in the level"};
    if (object.type == "health_up" && project.maxHealth <= project.health)
        return {the + " can give no more health: game.ini's max_health is no more than its health"};
    if (object.type == "weapon") {
        const std::string name = objectProp(object, "weapon");
        if (name.empty())
            return {the + " has no Weapon: it isn't in the level"};
        if (weaponIndex(project, name) < 0) {
            std::vector<std::string> names;
            for (const Weapon &w : project.weapons)
                names.push_back(w.name);
            const std::string near = nearestName(name, names);
            return {the + " is of the weapon " + name + ", which game.ini doesn't make, so it isn't in the level" +
                    (near.empty() ? std::string() : " (" + near + "?)")};
        }
        const Weapon &w = project.weapons[size_t(weaponIndex(project, name))];
        if (w.unlimited && object.props.count("amount"))
            return {the + " sets Shots, which does nothing: " + w.shownName() + " never runs out"};
    }
    if (object.type == "boost") {
        const std::string boost = objectProp(object, "boost");
        if (!(project.boosts & (1 << (boostByName(boost) - 1))))
            return {the + " gives " + boost + ", which game.ini's boosts doesn't have, so it isn't in the level"};
    }
    const auto nearItem = [&](const std::string &name) {
        std::vector<std::string> names;
        for (const ItemType &item : project.items)
            names.push_back(item.name);
        const std::string near = nearestName(name, names);
        return near.empty() ? std::string() : " (" + near + "?)";
    };
    if (object.type == "item") {
        const std::string name = objectProp(object, "item");
        if (name.empty())
            return {the + " has no Item: it isn't in the level"};
        if (itemIndex(project, name) < 0)
            return {the + " is of the item " + name + ", which game.ini doesn't make, so it isn't in the level" +
                    nearItem(name)};
    }
    // A door's or holder's card: one of the game's items whose use is to open what asks for it.
    if (const std::string card = objectProp(object, "item");
        (object.type == "door" || object.type == "holder") && !card.empty()) {
        const int at = itemIndex(project, card);
        if (at < 0)
            return {the + " asks for " + card + ", which game.ini doesn't make, so it never opens" + nearItem(card)};
        if (project.items[size_t(at)].use != ItemUse::kCard)
            return {the + " asks for " + card + ", whose use is " + kItemUseNames[int(project.items[size_t(at)].use)] +
                    ", not card, so it never opens"};
    }
    return {};
}

// What's wrong with a box that its line alone tells: its pickup's properties, as that pickup's would be, and one that
// does nothing once open. An empty one that breaks still opens the way.
std::vector<std::string> boxProblems(const LevelObject &box, const std::string &the) {
    std::vector<std::string> problems;
    const LevelObject inner = boxContents(box);
    if (const ObjectSpec *held = findObjectSpec(inner.type); held && inner.type != "none") {
        for (const auto &[key, value] : inner.props) {
            const PropSpec *prop = findPropSpec(*held, key);
            if (prop && !allowed(*prop, value)) {
                const std::string used = objectProp(inner, key);
                problems.push_back(the + "'s " + held->label + " can't have " + prop->label + " \"" + value +
                                   "\": the game uses " + (used.empty() ? std::string("its type's") : used));
            }
        }
    } else if (box.prop("target").empty() && box.prop("set").empty() && objectProp(box, "after") == "stays") {
        problems.push_back(the + " holds nothing, works no target, is in no Collection and stays once opened, so "
                                 "opening it does nothing");
    }
    return problems;
}

// What's wrong with a Bonus Word: its letters, which name it as their Word, by their places in the level's objects.
std::vector<std::string> wordProblems(const Level &level, const LevelObject &word, const std::string &the,
                                      const std::vector<int> &letters) {
    std::vector<std::string> problems;
    const std::vector<std::string> spelt = splitLetters(wordLetters(word));
    if (spelt.empty())
        return {the + " has no letters in its Word, so it gives nothing"};
    if (splitLetters(objectProp(word, "word")).size() > spelt.size())
        problems.push_back(
            the + text::format("'s Word is longer than %d letters: those past it are left off", kMaxWordLetters));
    if (word.prop("id").empty())
        problems.push_back(the + " has no Name, so no letter can be of it");
    std::vector<int> count(spelt.size(), 0);
    std::set<std::string> skills;
    for (const int i : letters) {
        const LevelObject &letter = level.objects[size_t(i)];
        const int at = objectNumber(letter, "index", 1) - 1;
        if (at >= 0 && at < int(spelt.size()))
            ++count[size_t(at)];
        skills.insert(objectProp(letter, "skill"));
    }
    for (size_t i = 0; i < spelt.size(); ++i) {
        if (count[i] == 0)
            problems.push_back(the + text::format(" has no Bonus Letter for its letter %d, %s, so it can't be spelt",
                                                  int(i) + 1, spelt[i].c_str()));
        else if (count[i] > 1)
            problems.push_back(the + text::format(" has %d Bonus Letters for its letter %d, %s: it needs them all, "
                                                  "in either order",
                                                  count[i], int(i) + 1, spelt[i].c_str()));
    }
    if (skills.size() > 1)
        problems.push_back(the + "'s letters aren't all at one Skill: where some are left out, it's spelt without "
                                 "them");
    return problems;
}

} // namespace

const std::vector<ObjectSpec> &objectSpecs() {
    static const std::vector<ObjectSpec> kSpecs = makeSpecs();
    return kSpecs;
}

bool objectOffered(std::string_view type, const Project &project) {
    if (type == "health" || type == "health_up")
        return project.health > 0;
    if (type == "weapon")
        return !project.weapons.empty();
    if (type == "boost")
        return project.boosts != 0;
    if (type == "item")
        return !project.items.empty();
    if (type == "box")
        return (project.objects & kExtraBox) != 0;
    if (type == "device")
        return (project.objects & kExtraDevice) != 0;
    if (type == "word" || type == "letter")
        return (project.objects & kExtraLetter) != 0;
    for (int i = 3; i < kExtraObjects; ++i)
        if (type == kExtraObjectNames[i])
            return (project.objects & (1 << i)) != 0;
    return true;
}

bool boxCanHold(std::string_view type) {
    return type != "none" && std::find(kBoxHolds.begin(), kBoxHolds.end(), type) != kBoxHolds.end();
}

LevelObject boxContents(const LevelObject &box) {
    LevelObject inner = box;
    inner.type = objectProp(box, "holds");
    for (const char *key : kBoxOwn)
        inner.props.erase(key);
    return inner;
}

std::string wordLetters(const LevelObject &word) {
    std::string letters = text::toUpperWesternUtf8(objectProp(word, "word"));
    letters.resize(text::utf8PrefixBytes(letters, size_t(kMaxWordLetters)));
    return letters;
}

std::vector<std::string> splitLetters(std::string_view word) {
    std::vector<std::string> letters;
    for (size_t i = 0; i < word.size();) {
        const size_t from = i;
        text::nextUtf8(word, i);
        letters.emplace_back(word.substr(from, i - from));
    }
    return letters;
}

const LevelObject *letterWord(const Level &level, const LevelObject &letter) {
    const std::string id = letter.prop("word");
    for (const LevelObject &o : level.objects)
        if (!id.empty() && o.type == "word" && o.prop("id") == id)
            return &o;
    return nullptr;
}

std::string letterOf(const Level &level, const LevelObject &letter) {
    const LevelObject *word = letterWord(level, letter);
    if (!word)
        return {};
    const std::vector<std::string> letters = splitLetters(wordLetters(*word));
    const int at = objectNumber(letter, "index", 1) - 1;
    return at >= 0 && at < int(letters.size()) ? letters[size_t(at)] : std::string();
}

const ObjectSpec *findObjectSpec(std::string_view type) {
    for (const ObjectSpec &spec : objectSpecs())
        if (type == spec.type)
            return &spec;
    return nullptr;
}

const PropSpec *findPropSpec(const ObjectSpec &spec, std::string_view key) {
    for (const PropSpec &prop : spec.props)
        if (key == prop.key)
            return &prop;
    return nullptr;
}

std::string objectProp(const LevelObject &object, const std::string &key) {
    const ObjectSpec *spec = findObjectSpec(object.type);
    const PropSpec *prop = spec ? findPropSpec(*spec, key) : nullptr;
    const auto it = object.props.find(key);
    if (it == object.props.end())
        return prop ? prop->fallback : "";
    if (!prop || allowed(*prop, it->second))
        return it->second;
    int number = 0;
    if (prop->kind == PropKind::kNumber &&
        parseNumber(it->second, number, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()))
        return std::to_string(std::clamp(number, prop->min, prop->max));
    return prop->fallback;
}

int objectNumber(const LevelObject &object, const std::string &key, int fallback) {
    int value = 0;
    return parseNumber(objectProp(object, key), value, -1000000, 1000000) ? value : fallback;
}

int abilitiesGiven(const Level &level) {
    int given = 0;
    for (const LevelObject &object : level.objects) {
        // One in a box gives it once the box is open.
        const LevelObject pickup = object.type == "box" ? boxContents(object) : object;
        if (pickup.type == "ability" && level.kind == LevelKind::kLevel)
            given |= abilityBit(objectProp(pickup, "ability"));
    }
    return given;
}

bool propHere(const PropSpec &prop, LevelKind kind) {
    return prop.where == Where::kBoth || (prop.where == Where::kMap) == (kind == LevelKind::kMap);
}

void objectSize(const LevelObject &object, int &w, int &h) {
    const ObjectSpec *spec = findObjectSpec(object.type);
    if (spec && !spec->area) {
        w = spec->w;
        h = spec->h;
    } else {
        w = std::max(1, object.w);
        h = std::max(1, object.h);
    }
}

bool objectAtSkill(const LevelObject &object, int skill) {
    const std::string at = objectProp(object, "skill");
    const int needs = at == "hard" ? kHard : at == "normal" ? kNormal : kEasy;
    return skill >= needs;
}

bool markName(std::string_view name) {
    return plainFileName(name) && !text::toLower(std::string(name)).ends_with(".lvl");
}

int levelsDone(const std::set<std::string> &done) {
    return int(std::count_if(done.begin(), done.end(), [](const std::string &name) { return !markName(name); }));
}

std::vector<std::string> gateNeeds(const LevelObject &gate) {
    std::vector<std::string> names;
    if (const std::string level = objectProp(gate, "level"); !level.empty())
        names.push_back(level);
    std::string needs = objectProp(gate, "needs");
    std::replace(needs.begin(), needs.end(), ',', ' ');
    for (const std::string &name : text::split(needs, ' '))
        if (!name.empty())
            names.push_back(name);
    return names;
}

bool gateOpen(const LevelObject &gate, const std::set<std::string> &done, int goals, int abilities) {
    const std::vector<std::string> names = gateNeeds(gate);
    const int levels = objectNumber(gate, "levels_done");
    const int items = objectNumber(gate, "goals");
    const int ability = abilityBit(objectProp(gate, "ability"));
    if (names.empty() && levels == 0 && items == 0 && ability == 0)
        return false;
    return std::all_of(names.begin(), names.end(), [&](const std::string &name) { return done.count(name) > 0; }) &&
           levelsDone(done) >= levels && goals >= items && (abilities & ability) == ability;
}

int keyColor(std::string_view name) {
    for (int i = 0; i < kKeyColors; ++i)
        if (name == kKeyColorNames[i])
            return i;
    return -1;
}

bool parseDirection(std::string_view name, Direction &out) {
    static const struct {
        const char *name;
        Direction d;
    } kNames[] = {{"left", {-1, 0}},      {"right", {1, 0}},      {"up", {0, -1}},
                  {"down", {0, 1}},       {"up-left", {-1, -1}},  {"up-right", {1, -1}},
                  {"down-left", {-1, 1}}, {"down-right", {1, 1}}, {"stop", {0, 0}}};
    for (const auto &n : kNames)
        if (name == n.name) {
            out = n.d;
            return true;
        }
    return false;
}

std::vector<Problem> checkLevel(const Level &level, const std::function<bool(const std::string &)> &levelExists) {
    std::vector<Problem> problems;
    const auto add = [&](std::string text, int object = -1) {
        Problem problem{{}, std::move(text), object};
        if (object >= 0) {
            problem.x = level.objects[size_t(object)].x;
            problem.y = level.objects[size_t(object)].y;
        }
        problems.push_back(std::move(problem));
    };
    std::set<std::string> ids;
    std::map<std::string, std::string> typeOf; // by id, the first of a name
    std::set<std::pair<int, int>> goals;
    std::set<std::string> keys;                      // the colours of the level's key gems
    std::set<std::string> worked;                    // the ids a switch, plate, holder, collection or enemy works
    std::set<std::string> sets;                      // the ids items name as their Collection
    std::map<std::string, std::vector<int>> letters; // by the Word they name, the Bonus Letters, by their places
    int starts = 0;
    for (size_t i = 0; i < level.objects.size(); ++i) {
        const LevelObject &object = level.objects[i];
        if (object.type == "start")
            ++starts;
        // A saved game knows a goal item by its tile, one in a box too.
        const bool goal = object.type == "goal" || (object.type == "box" && objectProp(object, "holds") == "goal");
        if (goal && !goals.insert({object.x, object.y}).second)
            add("Two Goal Items are at " + std::to_string(object.x) + "," + std::to_string(object.y) +
                    ", which saved games can't tell apart",
                int(i));
        if (const LevelObject pickup = object.type == "box" ? boxContents(object) : object; pickup.type == "key")
            keys.insert(objectProp(pickup, "color"));
        if (object.type == "switch" || object.type == "plate" || object.type == "holder" || object.type == "counter" ||
            object.type == "box" || object.type == "device" || object.type == "word" || object.type == "trigger" ||
            object.type == "spawner" || stunnable(object.type))
            worked.insert(object.prop("target"));
        if (object.type == "letter")
            letters[object.prop("word")].push_back(int(i));
        if (const std::string set = object.prop("set"); !set.empty())
            sets.insert(set);
        const std::string id = object.prop("id");
        if (!id.empty() && !ids.insert(id).second)
            add("Two objects are named " + id, int(i));
        typeOf.emplace(id, object.type);
    }
    if (starts == 0)
        add("It has no Player Start");
    if (starts > 1)
        add("It has more than one Player Start: the first is used");
    for (size_t i = 0; i < level.objects.size(); ++i) {
        const LevelObject &object = level.objects[i];
        const int index = int(i);
        const ObjectSpec *spec = findObjectSpec(object.type);
        const std::string at = " at " + std::to_string(object.x) + "," + std::to_string(object.y);
        if (!spec) {
            add("The engine has no object called " + object.type + at, index);
            continue;
        }
        const std::string the = std::string("The ") + spec->label + at;
        const bool here =
            spec->where == Where::kBoth || (spec->where == Where::kMap) == (level.kind == LevelKind::kMap);
        if (!here)
            add(std::string("A ") + spec->label + " does nothing in a " +
                    (level.kind == LevelKind::kMap ? "map" : "level") + at,
                index);
        if (object.type == "light" && level.effects.dark == 0)
            add(the + " lights nothing: the level isn't dark", index);
        if (object.type == "darkness" && level.effects.dark == 0)
            add(the + " does nothing: the level isn't dark", index);
        if (object.type == "platform" && objectNumber(object, "light") > 0 && level.effects.dark == 0)
            add(the + "'s Lamp lights nothing: the level isn't dark", index);
        // Named or not, one nothing switches stays as it starts.
        const bool switched = !object.prop("id").empty() && worked.count(object.prop("id"));
        if (object.type == "light" && objectProp(object, "on") == "off" && !switched)
            add(the + " is off, and nothing switches it on, so it never lights", index);
        if (object.type == "darkness" && !switched)
            add(the + " is switched by nothing, so the level stays as it starts", index);
        for (const PropSpec &prop : spec->props) {
            const std::string value = object.prop(prop.key);
            if (here && object.props.count(prop.key) && !propHere(prop, level.kind))
                add(the + " sets " + prop.label + ", which does nothing in a " +
                        (level.kind == LevelKind::kMap ? "map" : "level"),
                    index);
            if (object.props.count(prop.key) && !allowed(prop, value)) {
                const std::string used = objectProp(object, prop.key);
                add(the + " can't have " + prop.label + " \"" + value + "\": the game uses " +
                        (used.empty() ? std::string("its type's") : used),
                    index);
            }
            if (prop.kind == PropKind::kLink && !value.empty() && !ids.count(value))
                add(the + "'s target " + value + " isn't there", index);
            // An enemy need work nothing, an item be in no set, and a teleporter's way may be one way; a collection's
            // message or its being a secret can be all it's for, a box's what it holds, a device's its points, and a
            // word's its bonus. A letter's word is said of below.
            const std::string_view key = prop.key;
            if (prop.kind == PropKind::kLink && value.empty() && object.type != "teleport" && !stunnable(object.type) &&
                key != "set" && key != "word" && object.type != "counter" && object.type != "box" &&
                object.type != "device" && object.type != "word" && object.type != "spawner")
                add(the + " has no target", index);
            const auto target = typeOf.find(value);
            const bool linked = prop.kind == PropKind::kLink && !value.empty() && target != typeOf.end();
            if (linked && key == "set") {
                if (target->second != "counter")
                    add(the + "'s Collection " + value + " isn't a Collection, so " +
                            (stunnable(object.type)    ? "beating it"
                             : object.type == "box"    ? "opening it"
                             : object.type == "device" ? "destroying it"
                                                       : "taking it") +
                            " counts for nothing",
                        index);
            } else if (linked && key == "word") {
                if (target->second != "word")
                    add(the + "'s Word " + value + " isn't a Bonus Word, so it isn't in the level", index);
            } else if (linked && object.type != "teleport") {
                if (std::string problem = switchProblem(object, *spec, at, target->second); !problem.empty())
                    add(std::move(problem), index);
            }
            if (prop.kind == PropKind::kLevel && (value.empty() ? !prop.optional : !levelExists(value)))
                add(the + "'s level " + (value.empty() ? "isn't set" : value + " isn't in the game"), index);
        }
        // A gate's other names are levels or exits' marks, which only the game as a whole knows.
        if (object.type == "gate" || object.type == "blocker") {
            const std::vector<std::string> needs = gateNeeds(object);
            if (needs.empty() && objectNumber(object, "levels_done") == 0 && objectNumber(object, "goals") == 0 &&
                abilityBit(objectProp(object, "ability")) == 0)
                add(the + (object.type == "gate" ? " needs nothing to open" : " needs nothing to leave") +
                        ", so it never does",
                    index);
            for (size_t n = objectProp(object, "level").empty() ? 0 : 1; n < needs.size(); ++n)
                if (!markName(needs[n]) && !levelExists(needs[n]))
                    add(the + " needs " + needs[n] + ", which isn't a level in the game", index);
        }
        if (object.type == "enemy" && objectProp(object, "kind").empty())
            add(the + " has no Type: it isn't in the level", index);
        if (const std::string set = object.prop("set");
            (object.type == "guard" || object.type == "shooter") && !set.empty())
            add(the + " is in the Collection " + set + ", but it's never beaten, so it isn't counted", index);
        if (object.type == "box")
            for (const std::string &problem : boxProblems(object, the))
                add(problem, index);
        if (object.type == "letter" && object.prop("word").empty())
            add(the + " has no Word, so it isn't in the level", index);
        if (const LevelObject *word = object.type == "letter" ? letterWord(level, object) : nullptr;
            word && letterOf(level, object).empty())
            add(the + text::format(" is letter %d, but its word, %s, has %d, so it isn't in the level",
                                   objectNumber(object, "index", 1), wordLetters(*word).c_str(),
                                   int(splitLetters(wordLetters(*word)).size())),
                index);
        if (object.type == "word")
            for (const std::string &problem : wordProblems(level, object, the, letters[object.prop("id")]))
                add(problem, index);
        if (eventType(object.type))
            for (const std::string &problem : eventProblems(level, object, the, switched))
                add(problem, index);
        // A teleporter goes only to another; one without a target is where others arrive.
        if (const std::string to = object.prop("target"); object.type == "teleport" && !to.empty()) {
            const auto target = typeOf.find(to);
            if (to == object.prop("id"))
                add(the + "'s target is itself, so it takes the player nowhere", index);
            else if (target != typeOf.end() && target->second != "teleport")
                add(the + "'s target " + to + " isn't a Teleporter, so it takes the player nowhere", index);
        }
        if (const std::string mark = objectProp(object, "mark");
            object.type == "exit" && !mark.empty() && !markName(mark))
            add(the + " marks " + mark +
                    " done, which can't be a mark: letters, digits, '-', '_' and '.', and not ending in .lvl",
                index);
        // A door is opened by a key gem of its colour or by what works it; a holder only by a gem.
        const std::string color = objectProp(object, "color");
        const bool workedBy = !object.prop("id").empty() && worked.count(object.prop("id"));
        // One that asks for a card takes no gem: only the game knows its items (checkGame).
        const bool card = !object.prop("item").empty() && (object.type == "door" || object.type == "holder");
        if (!card && object.type == "door" && !workedBy && color == "none")
            add(the + " takes no key gem, and no switch, plate, holder or enemy opens it", index);
        else if (!card && object.type == "door" && !workedBy && !keys.count(color))
            add(the + " takes a " + color +
                    " key gem, but the level has none, and no switch, plate, holder or enemy opens it",
                index);
        if (object.type == "holder" && !card && !keys.count(color))
            add(the + " takes a " + color + " key gem, but the level has none", index);
        // A collection none of whose items is there is done as the level starts, so it might as well not be.
        if (object.type == "counter" && !sets.count(object.prop("id")))
            add(the + " has no items: none has it as its Collection, so it's done as the level starts", index);
        if (object.type == "counter" && object.prop("target").empty() && objectProp(object, "text").empty() &&
            objectProp(object, "secret") != "on")
            add(the + " has no target, no message and isn't a secret, so it does nothing once its items are taken",
                index);
        if (object.type == "exit" && objectProp(object, "hidden") == "yes" &&
            (object.prop("id").empty() || !worked.count(object.prop("id"))))
            add(the + " is hidden, and no switch, plate, holder, collection or enemy shows it", index);
        if (object.type == "door" || object.type == "bridge" || object.type == "gate") {
            int w = 0;
            int h = 0;
            objectSize(object, w, h);
            bool tiles = false;
            for (int y = object.y; y < object.y + h; ++y)
                for (int x = object.x; x < object.x + w; ++x)
                    tiles = tiles || level.tile(kFrontPlane, x, y) != 0;
            if (!tiles)
                add(the + " has no front tiles in its area to " + (object.type == "bridge" ? "switch" : "open"), index);
        }
    }
    if (level.kind == LevelKind::kLevel) {
        bool exits = false;
        for (const LevelObject &object : level.objects)
            exits = exits || object.type == "exit";
        if (!exits)
            add("It has no Exit Door");
    }
    if (!level.next.empty() && !levelExists(level.next))
        add("The next level, " + level.next + ", isn't in the game");
    return problems;
}

std::vector<Problem> checkGame(const Project &project, const std::vector<std::pair<std::string, Level>> &levels,
                               const std::function<bool(const std::string &)> &hasFile, const std::string &folder) {
    std::vector<Problem> problems;
    const auto has = [&](std::string_view in, const std::string &file) {
        return plainFileName(file) && hasFile(!in.empty() ? std::string(in) + "/" + file : file);
    };
    const auto levelExists = [&](const std::string &file) { return has(folder, file); };
    // By their names in lower case, as the game finds a level whatever the case it's named in.
    std::map<std::string, const Level *> byFile;
    for (const auto &[file, level] : levels)
        byFile.emplace(text::toLower(file), &level);

    if (!levelExists(project.start))
        problems.push_back({{}, "game.ini: the start level, " + project.start + ", isn't in " + folder + "/"});
    for (const auto &[what, file] : {std::pair{"title", &project.titleMusic}, {"map", &project.mapMusic}})
        if (!file->empty() && !has(kMusicFolder, *file))
            problems.push_back({{}, std::string("game.ini: the ") + what + " music, " + *file + ", isn't in music/"});

    for (const EnemyType &type : project.enemies)
        for (std::string &problem : enemyTypeProblems(type))
            problems.push_back({{}, "game.ini: " + problem});
    for (std::string &problem : enemyTypesProblems(project))
        problems.push_back({{}, "game.ini: " + problem});
    for (const Weapon &weapon : project.weapons)
        for (std::string &problem : weaponProblems(weapon))
            problems.push_back({{}, "game.ini: " + problem});
    for (std::string &problem : playerProblems(project))
        problems.push_back({{}, "game.ini: " + problem});
    for (const ItemType &item : project.items) {
        for (std::string &problem : itemTypeProblems(item))
            problems.push_back({{}, "game.ini: " + problem});
        if (project.health == 0 && item.use == ItemUse::kHeal)
            problems.push_back(
                {{},
                 "game.ini: The item " + item.name + " heals, which does nothing in a game without health (health=0)"});
        if (project.health == 0 && item.use == ItemUse::kBomb && item.selfDamage > 0)
            problems.push_back({{},
                                "game.ini: The item " + item.name +
                                    " hurts players, and in a game without health (health=0) its blast kills them"});
    }

    // What exits mark done, and the goal items and levels a gate can count.
    std::set<std::string> marks;
    int goals = 0;
    int playable = 0;
    int given = project.abilities; // what the game starts with, and what its levels' power-ups give
    std::set<std::string> carried; // the items the levels' pickups give
    for (const auto &[file, level] : levels) {
        playable += level.kind == LevelKind::kLevel ? 1 : 0;
        given |= abilitiesGiven(level);
        for (const LevelObject &object : level.objects) {
            goals += object.type == "goal" || (object.type == "box" && objectProp(object, "holds") == "goal") ? 1 : 0;
            if (const LevelObject pickup = object.type == "box" ? boxContents(object) : object;
                pickup.type == "item" && level.kind == LevelKind::kLevel)
                carried.insert(objectProp(pickup, "item"));
            if (object.type == "exit" && markName(objectProp(object, "mark")))
                marks.insert(objectProp(object, "mark"));
        }
    }
    // Whether a map has an object of a name, for where an exit puts the player.
    const auto named = [](const Level &map, const std::string &id) {
        return std::any_of(map.objects.begin(), map.objects.end(),
                           [&](const LevelObject &o) { return o.prop("id") == id; });
    };
    // The maps each level is played from, by its name in lower case: those with an entrance or a wanderer that
    // plays it, and those of a level whose exit leads on to it, as the game goes back to the map it came from.
    std::map<std::string, std::vector<const Level *>> fromMaps;
    for (const auto &entry : levels) {
        const Level &map = entry.second;
        if (map.kind != LevelKind::kMap)
            continue;
        std::vector<std::string> todo;
        for (const LevelObject &o : map.objects)
            if (o.type == "entrance" || o.type == "wanderer")
                todo.push_back(text::toLower(objectProp(o, "level")));
        std::set<std::string> seen;
        while (!todo.empty()) {
            const std::string name = todo.back();
            todo.pop_back();
            const auto found = byFile.find(name);
            if (found == byFile.end() || found->second->kind != LevelKind::kLevel || !seen.insert(name).second)
                continue;
            fromMaps[name].push_back(&map);
            for (const LevelObject &o : found->second->objects)
                if (o.type == "exit" && !objectProp(o, "to").empty())
                    todo.push_back(text::toLower(objectProp(o, "to")));
        }
    }
    bool wins = false;
    for (const auto &entry : levels) {
        const std::string &file = entry.first;
        const Level &level = entry.second;
        const auto add = [&](std::string text, int object = -1) {
            Problem problem{file, std::move(text), object};
            if (object >= 0) {
                problem.x = level.objects[size_t(object)].x;
                problem.y = level.objects[size_t(object)].y;
            }
            problems.push_back(std::move(problem));
        };
        for (Problem &problem : checkLevel(level, levelExists)) {
            problem.level = file;
            problems.push_back(std::move(problem));
        }
        if (!level.music.empty() && !has(kMusicFolder, level.music))
            add("Its music, " + level.music + ", isn't in music/");
        for (const Backdrop &b : level.backdrops)
            if (!has("", b.file))
                add("Its backdrop, " + b.file + ", isn't in the game's folder");
        wins = wins || (level.kind == LevelKind::kLevel && level.final);
        for (size_t i = 0; i < level.objects.size(); ++i) {
            const LevelObject &object = level.objects[i];
            if (object.type == "enemy")
                for (std::string &problem : enemyObjectProblems(project, object))
                    add(std::move(problem), int(i));
            std::vector<std::string> itemFaults = itemProblems(project, object);
            // A card the game makes, which no level gives: what asks for it never opens.
            if (const std::string card = objectProp(object, "item");
                itemFaults.empty() && (object.type == "door" || object.type == "holder") && !card.empty() &&
                !carried.count(card))
                itemFaults.push_back(std::string("The ") + (object.type == "door" ? "Door" : "Gem Holder") + " at " +
                                     std::to_string(object.x) + "," + std::to_string(object.y) + " asks for " + card +
                                     ", but no Item to Carry in the game gives it, so it never opens");
            for (std::string &problem : itemFaults)
                add(std::move(problem), int(i));
            const std::string at = " at " + std::to_string(object.x) + "," + std::to_string(object.y);
            const std::string the = std::string("The ") +
                                    (object.type == "gate"      ? "Gate"
                                     : object.type == "blocker" ? "Blocker"
                                                                : "Exit Door") +
                                    at;
            // An ability the game starts with is had already wherever its power-up is, so the power-up is never there.
            if (const std::string ability = objectProp(object, "ability");
                object.type == "ability" && (project.abilities & abilityBit(ability)))
                add("The Power-Up" + at + " gives " + ability +
                        ", which the game starts with (game.ini's abilities), so it's never there",
                    int(i));
            if (object.type == "switch" && objectProp(object, "by") == "shot" && !(given & kAbilityShoot))
                add("The Switch" + at +
                        " is worked by a shot alone, but the game doesn't start with shoot and no Power-Up gives it",
                    int(i));
            // A box or a device that only what the game hasn't opens or harms.
            const bool bombs = std::any_of(project.items.begin(), project.items.end(),
                                           [](const ItemType &item) { return item.use == ItemUse::kBomb; });
            const std::string by = object.type == "box"      ? objectProp(object, "open")
                                   : object.type == "device" ? objectProp(object, "by")
                                                             : std::string();
            const std::string what =
                object.type == "box" ? "The Item Box" + at + " is opened by " : "The Device" + at + " is harmed by ";
            if ((by == "shot" || by == "pogo") && !(given & (by == "shot" ? kAbilityShoot : kAbilityPogo)))
                add(what + (by == "shot" ? "a shot" : "the pogo stick") + " alone, but the game doesn't start with " +
                        by + " and no Power-Up gives it",
                    int(i));
            if (by == "bomb" && !bombs)
                add(what + "a bomb alone, but game.ini makes no item whose use is bomb", int(i));
            if (const std::string ability = objectProp(boxContents(object), "ability");
                object.type == "box" && objectProp(object, "holds") == "ability" &&
                (project.abilities & abilityBit(ability)))
                add("The Item Box" + at + " holds a Power-Up that gives " + ability +
                        ", which the game starts with (game.ini's abilities), so it holds nothing",
                    int(i));
            if (const std::string arrive = objectProp(object, "arrive"); object.type == "exit" && !arrive.empty()) {
                // Where it puts the player is on the map it leads to, else on any map it's entered from.
                const std::string to = objectProp(object, "to");
                const auto target = byFile.find(text::toLower(to));
                bool there = false;
                if (!to.empty() && target != byFile.end() && target->second->kind == LevelKind::kLevel)
                    add(the + " arrives at " + arrive + ", but leads to a level, not a map", int(i));
                else if (!to.empty())
                    there = target == byFile.end() || named(*target->second, arrive);
                else if (const auto maps = fromMaps.find(text::toLower(file)); maps != fromMaps.end())
                    there = std::any_of(maps->second.begin(), maps->second.end(),
                                        [&](const Level *map) { return named(*map, arrive); });
                if (!there && (to.empty() || target == byFile.end() || target->second->kind == LevelKind::kMap))
                    add(the + " arrives at " + arrive + ", which isn't the name of anything on the map it goes to",
                        int(i));
            }
            if (object.type != "gate" && object.type != "blocker")
                continue;
            // A map has no exit, so it's never done, and a gate it opens stays shut. An entrance to one is never
            // marked, which is right for one that goes from map to map.
            for (const std::string &need : gateNeeds(object)) {
                const auto found = byFile.find(text::toLower(need));
                if (found != byFile.end() && found->second->kind == LevelKind::kMap)
                    add(the + " needs " + need + ", a world map, which can't be finished", int(i));
                else if (markName(need) && !marks.count(need))
                    add(the + " needs " + need + ", which no Exit Door marks done", int(i));
            }
            if (const int n = objectNumber(object, "levels_done"); n > playable)
                add(the + text::format(" needs %d levels done, but the game has %d", n, playable), int(i));
            if (const int n = objectNumber(object, "goals"); n > goals)
                add(the + text::format(" needs %d goal items, but the levels have %d", n, goals), int(i));
            if (const std::string ability = objectProp(object, "ability");
                abilityBit(ability) != 0 && !(given & abilityBit(ability)))
                add(the + " needs the ability " + ability +
                        ", which the game doesn't start with and no Power-Up gives, so it never " +
                        (object.type == "gate" ? "opens" : "leaves"),
                    int(i));
        }
    }
    if (project.goalCount > goals)
        problems.push_back(
            {{},
             text::format("game.ini: goal_count is %d, but the levels have %d Goal Item%s, so collecting them can't "
                          "win the game",
                          project.goalCount, goals, goals == 1 ? "" : "s")});

    // What the game reaches from its start: a level's next, a map's entrances. Once on a map, a level finished goes
    // back to it; without one, a level finished goes on to its next, and with none the game ends.
    std::set<std::string> reached; // in lower case
    std::vector<std::string> todo = {project.start};
    bool map = false;
    while (!todo.empty()) {
        const std::string file = text::toLower(todo.back());
        todo.pop_back();
        const auto found = byFile.find(file);
        if (found == byFile.end() || !reached.insert(file).second)
            continue;
        const Level &level = *found->second;
        map = map || level.kind == LevelKind::kMap;
        if (level.kind == LevelKind::kLevel && !level.next.empty())
            todo.push_back(level.next);
        for (const LevelObject &object : level.objects) {
            if (level.kind == LevelKind::kMap && object.type == "entrance")
                todo.push_back(objectProp(object, "level"));
            if (level.kind == LevelKind::kLevel && object.type == "exit" && !objectProp(object, "to").empty())
                todo.push_back(objectProp(object, "to"));
        }
    }
    if (map && project.goalCount == 0 && !wins)
        problems.push_back({{},
                            "Nothing wins the game: with a world map, a level finished goes back to it, so a level "
                            "needs Wins Game, or game.ini a goal_count"});
    // An exit that leads somewhere of its own goes on whatever the level's next.
    const auto endsGame = [](const Level &level) {
        bool exits = false;
        bool plain = false;
        for (const LevelObject &o : level.objects)
            if (o.type == "exit") {
                exits = true;
                plain = plain || objectProp(o, "to").empty();
            }
        return !exits || plain;
    };
    if (!map)
        for (const auto &[file, level] : levels)
            if (reached.count(text::toLower(file)) && level.kind == LevelKind::kLevel && level.next.empty() &&
                !level.final && endsGame(level))
                problems.push_back({file, "It has no Next Level and doesn't win the game, so finishing it ends the "
                                          "game without ending.txt"});
    return problems;
}

std::vector<std::string> stampProblems(const std::string &name, const Stamp &stamp, int tiles) {
    std::vector<std::string> problems;
    if (stamp.tiles) {
        bool past = false;
        int highest = 0;
        for (const auto &plane : stamp.piece.planes)
            for (const uint16_t t : plane)
                if (t >= tiles) {
                    past = true;
                    highest = std::max(highest, int(t));
                }
        if (past)
            problems.push_back(text::format("The stamp %s has tiles past tiles.png's %d, up to tile %d, so it can't "
                                            "be pasted",
                                            name.c_str(), tiles, highest));
    }
    std::set<std::string> unknown;
    for (const LevelObject &o : stamp.piece.objects)
        if (!findObjectSpec(o.type))
            unknown.insert(o.type);
    for (const std::string &type : unknown)
        problems.push_back("The stamp " + name + " has an object of a type the engine doesn't know, " + type);
    return problems;
}

std::vector<Problem> roomProblems(const Level &level, const TileSet &tiles) {
    std::vector<Problem> problems;
    const bool map = level.kind == LevelKind::kMap;
    const int halfWidth = map ? kMapHalfWidth : kPlayerHalfWidth;
    const int height = map ? kMapHeight : kPlayerHeight;
    // A slope is a floor, stepped onto from beside it.
    const auto blocks = [&](int tx, int ty) {
        const TileInfo &info = tiles.at(level.tile(kFrontPlane, tx, ty));
        return map ? info.solid != 0
                   : (info.solid & (side::kBottom | side::kLeft | side::kRight)) != 0 && info.slope == Slope::kNone;
    };
    std::set<std::string> arrivedAt;      // the teleporters' targets
    std::set<std::pair<int, int>> boxes;  // the Item Boxes' tiles, walls till they're opened
    std::set<std::pair<int, int>> crates; // and the crates', where they start
    for (const LevelObject &object : level.objects) {
        if (object.type == "teleport" && !object.prop("target").empty())
            arrivedAt.insert(object.prop("target"));
        if (object.type == "box" && !map)
            boxes.insert({object.x, object.y});
        if (object.type == "crate" && !map)
            crates.insert({object.x, object.y});
    }
    for (size_t i = 0; i < level.objects.size(); ++i) {
        const LevelObject &object = level.objects[i];
        const std::string at = " at " + std::to_string(object.x) + "," + std::to_string(object.y);
        // A crate in a wall is stuck there; one with walls or boxes at both sides where it comes to rest can't be
        // pushed. It falls first, onto a tile's top, a ladder's, a box or another crate; out of the level, it's gone.
        if (object.type == "crate" && !map && level.inside(object.x, object.y)) {
            const auto floor = [&](int ty) {
                const TileInfo &info = tiles.at(level.tile(kFrontPlane, object.x, ty));
                const bool ladderTop =
                    info.kind == TileKind::kLadder &&
                    (ty == 0 || tiles.at(level.tile(kFrontPlane, object.x, ty - 1)).kind != TileKind::kLadder);
                return (info.solid & side::kTop) || ladderTop || boxes.count({object.x, ty}) > 0 ||
                       crates.count({object.x, ty}) > 0;
            };
            int rest = object.y;
            while (rest + 1 < level.height && !floor(rest + 1))
                ++rest;
            const auto wall = [&](int tx) {
                return tx < 0 || tx >= level.width || blocks(tx, rest) || boxes.count({tx, rest}) > 0;
            };
            if (blocks(object.x, object.y))
                problems.push_back(
                    {{}, "The Crate" + at + " is in a solid tile, so it can't move", int(i), object.x, object.y});
            else if (rest + 1 < level.height && wall(object.x - 1) && wall(object.x + 1))
                problems.push_back({{},
                                    "The Crate" + at + " has walls at both sides, so it can't be pushed",
                                    int(i),
                                    object.x,
                                    object.y});
        }
        // A rope swings those on it through nothing solid: one hanging into walls can't be held there.
        if (object.type == "rope" && !map && level.inside(object.x, object.y)) {
            const int length = std::clamp(objectNumber(object, "length", 5), 1, 32);
            int into = -1;
            for (int ty = object.y; into < 0 && ty < std::min(level.height, object.y + length); ++ty)
                if (tiles.at(level.tile(kFrontPlane, object.x, ty)).solid & (side::kLeft | side::kRight))
                    into = ty;
            if (into >= 0)
                problems.push_back({{},
                                    "The Rope" + at + " hangs into a wall at " + std::to_string(object.x) + "," +
                                        std::to_string(into) + ", where nobody can hold it",
                                    int(i),
                                    object.x,
                                    object.y});
        }
        // A box over a solid tile leaves it there once open, and what it holds comes out inside it.
        if (object.type == "box" && !map && level.inside(object.x, object.y) && blocks(object.x, object.y))
            problems.push_back({{},
                                "The Item Box at " + std::to_string(object.x) + "," + std::to_string(object.y) +
                                    " is over a solid tile, which is still there once it's opened",
                                int(i),
                                object.x,
                                object.y});
        const char *how = nullptr;
        if (object.type == "start")
            how = "start";
        else if (object.type == "checkpoint" && !map)
            how = "come back";
        else if (object.type == "teleport" && !object.prop("id").empty() && arrivedAt.count(object.prop("id")))
            how = "arrive";
        if (!how)
            continue;
        // As World puts them: the middle of its tile across, their feet at its foot; a checkpoint's is two tiles high.
        const int x = object.x * kTileUnits + kTileUnits / 2;
        const int y = (object.y + (object.type == "checkpoint" ? 2 : 1)) * kTileUnits;
        bool walled = false;
        bool boxed = false;
        bool crated = false;
        for (int ty = std::max(0, (y - height) >> 8); ty <= (y - 1) >> 8; ++ty)
            for (int tx = (x - halfWidth) >> 8; tx <= (x + halfWidth - 1) >> 8; ++tx) {
                walled = walled || (level.inside(tx, ty) && blocks(tx, ty));
                boxed = boxed || boxes.count({tx, ty}) > 0;
                crated = crated || crates.count({tx, ty}) > 0;
            }
        if (!walled && !boxed && !crated)
            continue;
        const ObjectSpec *spec = findObjectSpec(object.type);
        problems.push_back({{},
                            std::string("The ") + spec->label + " at " + std::to_string(object.x) + "," +
                                std::to_string(object.y) + " has " +
                                (walled  ? "solid tiles"
                                 : boxed ? "an Item Box"
                                         : "a Crate") +
                                " where the player stands, so they " + how + " in a wall",
                            int(i),
                            object.x,
                            object.y});
    }
    return problems;
}

namespace {

// The levels of one folder of a game's, checked with an episode's settings: checkGame and each level's roomProblems.
std::vector<Problem> checkLevelsFolder(const std::filesystem::path &dir, const Project &project, const TileSet &tiles,
                                       const std::string &folder, const std::string &openFile, const Level *open,
                                       int *levelCount) {
    std::vector<Problem> problems;
    std::vector<std::string> files;
    const auto levelsDir = fs::findDirectory(dir, folder);
    std::error_code ec;
    if (levelsDir)
        for (const auto &entry : std::filesystem::directory_iterator(*levelsDir, ec)) {
            const std::string name = entry.path().filename().string();
            if (entry.is_regular_file(ec) && text::toLower(entry.path().extension().string()) == ".lvl" &&
                plainFileName(name))
                files.push_back(name);
        }
    // The open level in place of its file, whatever case it was opened in, so that it isn't checked twice.
    std::string openName = openFile;
    if (open) {
        const auto listed = std::find_if(files.begin(), files.end(), [&](const std::string &f) {
            return text::toLower(f) == text::toLower(openFile);
        });
        if (listed == files.end())
            files.push_back(openFile);
        else
            openName = *listed;
    }
    std::stable_sort(files.begin(), files.end());
    if (levelCount)
        *levelCount = int(files.size());
    std::vector<std::pair<std::string, Level>> levels;
    for (const std::string &file : files) {
        if (open && file == openName) {
            levels.emplace_back(file, *open);
            continue;
        }
        std::string contents;
        Level level;
        if (!readText(*levelsDir / file, contents))
            problems.push_back({file, "It can't be read"});
        else if (const Error e = parseLevel(contents, level, tiles.count()))
            problems.push_back({file, "It can't be read: " + e.message});
        else
            levels.emplace_back(file, std::move(level));
    }
    const std::string openPath = folder + "/" + openFile;
    const auto hasFile = [&](const std::string &path) {
        return fs::findFile(dir, path).has_value() || (open && text::toLower(path) == text::toLower(openPath));
    };
    for (Problem &problem : checkGame(project, levels, hasFile, folder))
        problems.push_back(std::move(problem));
    for (const auto &[file, level] : levels)
        for (Problem &problem : roomProblems(level, tiles)) {
            problem.level = file;
            problems.push_back(std::move(problem));
        }
    return problems;
}

} // namespace

std::vector<Problem> checkGameFolder(const std::filesystem::path &dir, const Project &project, const TileSet &tiles,
                                     const std::string &openFile, const Level *open, int *levelCount, int openEpisode) {
    std::vector<Problem> problems;
    for (const std::string &file : badlyNamedFiles(dir, &project))
        problems.push_back({{}, badFileName(file)});
    const int episodes = int(project.episodes.size());
    if (episodes == 0) {
        for (Problem &problem : checkLevelsFolder(dir, project, tiles, kLevelsFolder, openFile, open, levelCount))
            problems.push_back(std::move(problem));
    } else {
        const std::string openFolder = text::toLower(levelsFolder(project, openEpisode));
        // Each episode's, then: what every one of them says of the game is the game's, said once; the rest is theirs.
        std::vector<std::vector<Problem>> found(static_cast<size_t>(episodes));
        std::map<std::string, int> counted; // the game's problems by their sentences, and how many episodes say each
        std::set<std::string> folders;
        int count = 0;
        for (int i = 0; i < episodes; ++i) {
            const std::string folder = levelsFolder(project, i);
            const bool here = open && text::toLower(folder) == openFolder;
            int n = 0;
            found[size_t(i)] = checkLevelsFolder(dir, episodeProject(project, i), tiles, folder, here ? openFile : "",
                                                 here ? open : nullptr, &n);
            if (folders.insert(text::toLower(folder)).second)
                count += n;
            std::set<std::string> said;
            for (const Problem &problem : found[size_t(i)])
                if (problem.level.empty() && said.insert(problem.text).second)
                    ++counted[problem.text];
        }
        if (levelCount)
            *levelCount = count;
        std::set<std::string> gameSaid;
        // Levels of a folder two episodes share are said of the first of them.
        std::set<std::tuple<std::string, std::string, std::string, int>> levelSaid;
        for (int i = 0; i < episodes; ++i)
            for (Problem &problem : found[size_t(i)]) {
                if (problem.level.empty() && counted[problem.text] == episodes) {
                    if (gameSaid.insert(problem.text).second)
                        problems.push_back(std::move(problem));
                    continue;
                }
                if (!problem.level.empty() &&
                    !levelSaid
                         .insert({text::toLower(levelsFolder(project, i)), problem.level, problem.text, problem.object})
                         .second)
                    continue;
                problem.episode = project.episodes[size_t(i)].id;
                problems.push_back(std::move(problem));
            }
        for (std::string &problem : episodeProblems(project))
            problems.push_back({{}, "game.ini: " + problem});
        for (const Episode &e : project.episodes) {
            const auto add = [&](const std::string &text) {
                Problem problem{{}, "game.ini: the episode " + e.id + "'s " + text};
                problem.episode = e.id;
                problems.push_back(std::move(problem));
            };
            if (!e.levels.empty() && !fs::findDirectory(dir, levelsFolder(project, episodeIndex(project, e.id))))
                add("folder, " + levelsFolder(project, episodeIndex(project, e.id)) + "/, isn't there");
            for (const auto &[what, file] :
                 {std::pair{"picture", &e.picture}, {"story", &e.story}, {"ending", &e.ending}})
                if (!file->empty() && !fs::findFile(dir, *file))
                    add(std::string(what) + ", " + *file + ", isn't in the game's folder");
        }
    }
    for (const std::string &file : badlyNamedStamps(dir))
        problems.push_back({{},
                            std::string(kStampsFolder) + "/" + file +
                                " isn't listed: a stamp's name is up to 32 letters, digits, - and _"});
    for (const std::string &name : stampNames(dir)) {
        Stamp stamp;
        if (const Error e = loadStamp(dir, name, stamp))
            problems.push_back({{}, "T" + e.message.substr(1)});
        else
            for (std::string &problem : stampProblems(name, stamp, tiles.count()))
                problems.push_back({{}, std::move(problem)});
    }
    for (std::string &problem : languageProblems(dir))
        problems.push_back({{}, std::move(problem)});
    return problems;
}

} // namespace reluva::platformer
