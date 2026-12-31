// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/formats/draw_order.h"

#include "common/text.h"

#include <cstdlib>
#include <iterator>
#include <vector>

namespace reluva::terraglyph {

namespace {

// The characters the loader stands at y - 200 (0x469720); a name may end
// in "_" and one more letter, which it drops first (0x409254).
constexpr const char *kCharacters[] = {
    "NARRATOR", "DAPHNE", "FRED", "SCOOBY", "SHAGGY", "VELMA", "ARTIE",  "JENNY",  "SHERIFF",  "ICDOUBLE",
    "GUMMY",    "DONKEY", "BRAD", "EWAN",   "MARIA",  "JANE",  "WIZARD", "JESTER", "PRINCESS", "UNICYCLE",
};

bool isCharacter(const std::string &name) {
    std::string base = name;
    if (base.size() > 2 && base[base.size() - 2] == '_')
        base.resize(base.size() - 2);
    if (text::equalsIgnoreCase(name, "OBJ_GHOST"))
        return true;
    for (const char *c : kCharacters)
        if (text::equalsIgnoreCase(base, std::string("OBJ_") + c))
            return true;
    return false;
}

// What atoi makes of it, or `fallback` when it isn't a number.
int number(const std::string &value, int fallback) {
    if (value.empty())
        return fallback;
    const int n = std::atoi(value.c_str());
    return n == 0 && value[0] != '0' ? fallback : n;
}

struct RoomSlot {
    const char *room;
    const char *object;
    DrawSlot slot;
};

// Objects whose rooms' own code makes them, where the key or the parent
// differ from what their kind would give. The knights' and the wizard's
// games make their own pieces in place of the file's, and aren't here.
constexpr RoomSlot kRoomSlots[] = {
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_P1", {true, 0}}, // 0x426a80
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_P2", {true, 0}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_P3", {true, 0}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_P4", {true, 0}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_SP1", {true, 0}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_SP2", {true, 0}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_SP3", {true, 0}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_SP4", {true, 0}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_DOOR", {true, -1}},
    {"ROOM_P01_Drawbridge", "OBJ_P01_DRAWBRIDGE_OVERLAY", {true, 0}},
    {"ROOM_P05_Gardeners_House", "OBJ_P05_GARDENERS_HOUSE_DOOR", {true, 0}},         // 0x4121e1
    {"ROOM_P07_Royal_Gallery", "OBJ_P07_ROYAL_GALLERY_HOTSPOT1", {true, -200}},      // 0x41692e
    {"ROOM_P07_Royal_Gallery", "OBJ_P07_ROYAL_GALLERY_MIRROR", {true, 1}},           // 0x41699e
    {"ROOM_P08_Magic_Mirror_Room", "OBJ_P08_MAGIC_MIRROR_ROOM_HOTSPOT5", {true, 0}}, // 0x4150d5
    {"ROOM_P08_Magic_Mirror_Room", "OBJ_P08_TO_WIZARDS_SKULL", {true, -500}},        // 0x415157
    {"ROOM_P10_Throne_Room", "OBJ_P10_TO_P19", {true, -1}},                          // 0x417c6f
    {"ROOM_P11_Room_Of_Doors", "OBJ_P11_ROD_DINING_ROOM_DOOR", {true, -1000}},       // 0x415fab
    {"ROOM_P12_Dining_Room", "OBJ_INV_BURGER", {false, 1}},                          // 0x40ff3b
    {"ROOM_P12_Dining_Room", "OBJ_P12_DINING_ROOM_MUG", {false, 1000}},              // 0x40ffa8
    {"ROOM_P12_Dining_Room", "OBJ_P12_DINING_ROOM_HOTSPOT2", {false, 10000}},        // 0x410009
    {"ROOM_P12_Dining_Room", "OBJ_P12_DINING_ROOM_HOTSPOT3", {false, 1}},            // 0x410038
    {"ROOM_P12_Dining_Room", "OBJ_P12_DINING_ROOM_HOTSPOT4", {false, 2}},            // 0x410068
    {"ROOM_P14_Arena2", "OBJ_INV_MIRROR", {true, -480}},                             // 0x40e179
    {"ROOM_P14_Arena2", "OBJ_P14_ARENA2_POLE", {true, 0}},                           // 0x40e232
    {"ROOM_P14_Arena2", "OBJ_P14_ARENA2_SHIELD", {true, 0}},                         // 0x40e2c5
    {"ROOM_P22_Well_In_Maze", "OBJ_P22_WELL_ROPE", {true, 0}},                       // 0x42cbfd
    {"ROOM_P23_Maze_Center", "OBJ_P23_MAZE_CENTER_WATER", {true, -1500}},            // 0x42a2fb
    {"ROOM_P25_Wizards_Library", "OBJ_P25_WIZARDS_LIBRARY_UNDERLAY", {true, -1001}}, // 0x42d68f
    {"ROOM_P29_Princess_Bedroom", "OBJ_P29_PRINCESS_BEDROOM_HOTSPOT1", {true, 300}}, // 0x41563f
    {"ROOM_P44_Fountain_Closeup", "OBJ_PIRANHA", {true, -1}},                        // 0x429cf1
    {"ROOM_P44_Fountain_Closeup", "OBJ_SHAGGY_P44_GRAB_TOKENS", {false, 100}},       // 0x429f56
    {"ROOM_Brad_SPOOKY", "OBJ_BRADARMOR_BODY", {false, -10}},                        // 0x41ec08
    {"ROOM_Brad_SPOOKY", "OBJ_BRADARMOR_HEADS", {false, -9}},                        // 0x41ec70
    {"ROOM_Brad_SPOOKY", "OBJ_BRADARMOR_MOUTHS", {false, -8}},                       // 0x41ecde
    {"ROOM_Brad_SPOOKIER", "OBJ_BRADARMOR_BODY", {false, -10}},
    {"ROOM_Brad_SPOOKIER", "OBJ_BRADARMOR_HEADS", {false, -9}},
    {"ROOM_Brad_SPOOKIER", "OBJ_BRADARMOR_MOUTHS", {false, -8}},
    {"ROOM_Brad_SPOOKTACULAR", "OBJ_BRADARMOR_BODY", {false, -10}},
    {"ROOM_Brad_SPOOKTACULAR", "OBJ_BRADARMOR_HEADS", {false, -9}},
    {"ROOM_Brad_SPOOKTACULAR", "OBJ_BRADARMOR_MOUTHS", {false, -8}},
    {"ROOM_Options", "OBJ_OPTIONS_SWORDS", {false, 5000}}, // 0x408139
    {"ROOM_Ghost_Spot", "OBJ_TITLE_SHAGGY", {false, 1}},   // 0x4205f2
    {"ROOM_Ghost_Spot", "OBJ_TITLE_VELMA", {false, 1}},
    {"ROOM_Ghost_Spot", "OBJ_TITLE_FRED", {false, 1}},
    {"ROOM_Ghost_Spot", "OBJ_TITLE_SCOOBY", {false, 1}},
    {"ROOM_Ghost_Spot", "OBJ_TITLE_DAPHNE", {false, -1}},   // 0x42066f
    {"ROOM_Title_Screen", "OBJ_TITLE_SCOOBY", {false, 1}},  // 0x4265c5
    {"ROOM_Title_Screen", "OBJ_TITLE_DAPHNE", {false, -1}}, // 0x426637
    {"ROOM_Title_Screen", "OBJ_TITLE_LEGAL", {false, 100}}, // 0x4266aa
};

// Brad's armour pieces, made at the room's top level, are restacked once
// the room has loaded (0x41f2f2): piece n, the one whose animation ends
// in n, is listed at n - 1, and the first listed is in front at the
// count's key, the last at 1. A list for each difficulty (0x41eec6).
struct ArmourStack {
    const char *room;
    const char *object;
    std::vector<int> pieces; // front first, each piece's number less 1
};

const ArmourStack kArmourStacks[] = {
    {"ROOM_Brad_SPOOKY", "OBJ_BRADARMOR_EASY", {0, 2, 4, 5, 1, 3}},
    {"ROOM_Brad_SPOOKIER", "OBJ_BRADARMOR_MED", {2, 1, 6, 4, 3, 7, 0, 5}},
    {"ROOM_Brad_SPOOKTACULAR", "OBJ_BRADARMOR_HARD", {1, 2, 3, 8, 5, 4, 0, 9, 7, 6}},
};

// The number an animation's name ends in, or -1.
int trailingNumber(const std::string &name) {
    size_t at = name.size();
    while (at > 0 && name[at - 1] >= '0' && name[at - 1] <= '9')
        at--;
    return at == name.size() ? -1 : std::atoi(name.c_str() + at);
}

bool armourSlot(const std::string &room, const ArtPlacement &placed, DrawSlot &out) {
    for (const ArmourStack &s : kArmourStacks) {
        if (!text::equalsIgnoreCase(room, s.room) || !text::equalsIgnoreCase(placed.object, s.object))
            continue;
        const int piece = trailingNumber(placed.animation) - 1;
        for (size_t i = 0; i < s.pieces.size(); i++)
            if (s.pieces[i] == piece) {
                out = {false, int32_t(s.pieces.size() - i)};
                return true;
            }
        // A piece the list doesn't name keeps the key it's made with (0x41dafa).
        out = {false, 10};
        return true;
    }
    return false;
}

// A child list as the program keeps one (0x431c70): highest key first,
// and one with a key already there after those that have it.
struct Child {
    int32_t key;
    size_t index;
};

void insert(std::vector<Child> &list, Child child) {
    auto at = list.begin();
    while (at != list.end() && at->key >= child.key)
        ++at;
    list.insert(at, child);
}

} // namespace

DrawSlot drawSlot(const std::string &room, const ArtPlacement &placed, const ObjectIni &objects) {
    if (DrawSlot armour; armourSlot(room, placed, armour))
        return armour;
    for (const RoomSlot &r : kRoomSlots)
        if (text::equalsIgnoreCase(room, r.room) && text::equalsIgnoreCase(placed.object, r.object))
            return r.slot;
    // By kind, as the loader builds them (0x408f90, 0x409206).
    switch (objects.kind(placed.object)) {
    case ObjectKind::kInventory:
        return {true, -100};
    case ObjectKind::kRequires:
        return {true, 0};
    case ObjectKind::kExit:
        return {true, -1000};
    case ObjectKind::kClickable:
        // The background is layer 0, and no room has a picture for another,
        // so any other layer leaves the object to the room (0x408eec).
        return {number(objects.get(placed.object, "layer"), -1) <= 0,
                number(objects.get(placed.object, "priority"), 0)};
    default:
        break;
    }
    if (isCharacter(placed.object))
        return {true, int32_t(placed.y) - 200};
    return {false, 0};
}

std::vector<size_t> drawOrder(const std::string &room, const std::vector<ArtPlacement> &placements,
                              const ObjectIni &objects) {
    // The room's list starts with the background (0x436c00); the objects
    // follow in the file's order.
    std::vector<Child> inRoom{{kBackgroundKey, kBackgroundPicture}};
    std::vector<Child> inBackground;
    for (size_t i = 0; i < placements.size(); i++) {
        const DrawSlot slot = drawSlot(room, placements[i], objects);
        insert(slot.inBackground ? inBackground : inRoom, {slot.key, i});
    }
    // The renderer takes the list front first, and each picture covers what
    // comes after it. An object goes in front of its parent if its key is
    // at least the parent's, else behind (0x431d30).
    std::vector<size_t> frontFirst;
    for (const Child &c : inRoom) {
        if (c.index != kBackgroundPicture) {
            frontFirst.push_back(c.index);
            continue;
        }
        for (const Child &b : inBackground)
            if (b.key >= kBackgroundKey)
                frontFirst.push_back(b.index);
        frontFirst.push_back(kBackgroundPicture);
        for (const Child &b : inBackground)
            if (b.key < kBackgroundKey)
                frontFirst.push_back(b.index);
    }
    return {frontFirst.rbegin(), frontFirst.rend()};
}

} // namespace reluva::terraglyph
