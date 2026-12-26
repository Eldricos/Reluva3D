// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/items.h"

#include "engines/jedi/world/weapon.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>

namespace reluva::jedi {

namespace {

struct ItemKind {
    const char *name; // as levels have it; none for one that only enemies leave
    const char *look;
    int message = 0;
    std::optional<Thing> thing{};
    std::optional<Supply> supply{};
    int amount = 0;
    /** Of a weapon. */
    ///@{
    int weapon = Weapon::kFist;
    int messageAgain = 0; // when the player has it
    ///@}
    int goal = -1;
    bool isBonus = false;
};

// The sector that hears of each thing a mission is about when it's found.
constexpr const char *kGoalSector = "COMPLETE";

constexpr Thing codeNumber(int code) {
    return Thing(int(Thing::kFirstCode) + code);
}

// 0x30e8a, and the files' names from 0xe65b0 on.
constexpr ItemKind kItems[] = {
    {.name = "PLANS", .look = "IDPLANS.WAX", .message = 400, .thing = Thing::kPlans, .goal = 0},
    {.name = "PHRIK", .look = "IPHRIK.WAX", .message = 401, .thing = Thing::kPhrik, .goal = 1},
    {.name = "NAVA", .look = "INAVA.WAX", .message = 402, .thing = Thing::kNava, .goal = 2},
    {.name = "DT_WEAPON", .look = "IDTGUN.WAX", .message = 405, .thing = Thing::kDarkTrooperWeapon, .goal = 5},
    {.name = "DATATAPE", .look = "IDATA.FME", .message = 406, .thing = Thing::kDataTape, .goal = 4},
    {.name = "RIFLE",
     .look = "IST-GUNI.FME",
     .message = 100,
     .thing = Thing::kRifle,
     .supply = Supply::kEnergy,
     .amount = 15,
     .weapon = Weapon::kRifle,
     .messageAgain = 101},
    {.name = "AUTOGUN",
     .look = "IAUTOGUN.FME",
     .message = 103,
     .thing = Thing::kRepeater,
     .supply = Supply::kPower,
     .amount = 30,
     .weapon = Weapon::kRepeater,
     .messageAgain = 104},
    {.name = "MORTAR",
     .look = "IMORTAR.FME",
     .message = 105,
     .thing = Thing::kMortar,
     .supply = Supply::kShells,
     .amount = 3,
     .weapon = Weapon::kMortar,
     .messageAgain = 106},
    {.name = "FUSION",
     .look = "IFUSION.FME",
     .message = 107,
     .thing = Thing::kFusionCutter,
     .supply = Supply::kPower,
     .amount = 50,
     .weapon = Weapon::kFusionCutter,
     .messageAgain = 108},
    {.name = "CONCUSSION",
     .look = "ICONCUS.FME",
     .message = 110,
     .thing = Thing::kConcussionRifle,
     .supply = Supply::kPower,
     .amount = 100,
     .weapon = Weapon::kConcussionRifle,
     .messageAgain = 111},
    {.name = "CANNON",
     .look = "ICANNON.FME",
     .message = 112,
     .thing = Thing::kCannon,
     .supply = Supply::kPlasma,
     .amount = 30,
     .weapon = Weapon::kCannon,
     .messageAgain = 113},
    {.name = "ENERGY", .look = "IENERGY.FME", .message = 200, .supply = Supply::kEnergy, .amount = 15},
    {.name = "POWER", .look = "IPOWER.FME", .message = 201, .supply = Supply::kPower, .amount = 10},
    {.name = "PLASMA", .look = "IPLAZMA.FME", .message = 202, .supply = Supply::kPlasma, .amount = 20},
    {.name = "DETONATOR", .look = "IDET.FME", .message = 203, .supply = Supply::kDetonators, .amount = 1},
    {.name = "DETONATORS", .look = "IDETS.FME", .message = 204, .supply = Supply::kDetonators, .amount = 5},
    {.name = "SHELL", .look = "ISHELL.FME", .message = 205, .supply = Supply::kShells, .amount = 1},
    {.name = "SHELLS", .look = "ISHELLS.FME", .message = 206, .supply = Supply::kShells, .amount = 5},
    {.name = "MINE", .look = "IMINE.FME", .message = 207, .supply = Supply::kMines, .amount = 1},
    {.name = "MINES", .look = "IMINES.FME", .message = 208, .supply = Supply::kMines, .amount = 5},
    {.name = "MISSILE", .look = "IMSL.FME", .message = 209, .supply = Supply::kMissiles, .amount = 1},
    {.name = "MISSILES", .look = "IMSLS.FME", .message = 210, .supply = Supply::kMissiles, .amount = 5},
    {.name = "SHIELD", .look = "IARMOR.WAX", .message = 114, .supply = Supply::kShields, .amount = 20},
    {.name = "RED", .look = "IKEYR.FME", .message = 300, .thing = Thing::kRedKey, .isBonus = true},
    {.name = "YELLOW", .look = "IKEYY.FME", .message = 301, .thing = Thing::kYellowKey, .isBonus = true},
    {.name = "BLUE", .look = "IKEYB.FME", .message = 302, .thing = Thing::kBlueKey, .isBonus = true},
    {.name = "GOGGLES",
     .look = "IGOGGLES.FME",
     .message = 303,
     .thing = Thing::kGoggles,
     .supply = Supply::kBattery,
     .amount = kOne,
     .isBonus = true},
    {.name = "CLEATS", .look = "ICLEATS.FME", .message = 304, .thing = Thing::kCleats, .isBonus = true},
    {.name = "MASK",
     .look = "IMASK.FME",
     .message = 305,
     .thing = Thing::kMask,
     .supply = Supply::kBattery,
     .amount = kOne,
     .isBonus = true},
    {.name = "BATTERY", .look = "IBATTERY.FME", .message = 211, .supply = Supply::kBattery, .amount = kOne},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 501, .thing = codeNumber(0)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 502, .thing = codeNumber(1)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 503, .thing = codeNumber(2)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 504, .thing = codeNumber(3)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 505, .thing = codeNumber(4)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 506, .thing = codeNumber(5)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 507, .thing = codeNumber(6)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 508, .thing = codeNumber(7)},
    {.name = nullptr, .look = "DET_CODE.FME", .message = 509, .thing = codeNumber(8)},
    {.name = "INVINCIBLE", .look = "IINVINC.WAX", .message = 306, .isBonus = true},
    {.name = "SUPERCHARGE", .look = "ICHARGE.FME", .message = 307, .isBonus = true},
    {.name = "REVIVE", .look = "IREVIVE.WAX", .message = 308, .isBonus = true},
    {.name = "LIFE", .look = "ILIFE.WAX", .message = 310, .isBonus = true},
    {.name = "MEDKIT", .look = "IMEDKIT.FME", .message = 311, .supply = Supply::kHealth, .amount = 20},
    {.name = "PILE", .look = "IPILE.FME", .message = 312, .goal = 6},
};
static_assert(std::size(kItems) == size_t(Item::kKinds));

constexpr Fixed kItemHeight = kOne / 4;
constexpr Fixed kFlash = 15 * kOne;

} // namespace

int Items::make(int item) {
    const ItemKind &kind = kItems[size_t(item)];
    SceneObject object;
    _stage.scene.dress(object, _stage.scene.lookOf(kind.look));
    object.type = SceneObject::kItem;
    object.height = kItemHeight;
    object.itemKind = item;
    // What a mission needs: its goals, but for the pile, and the codes (0x316ce to 0x31937).
    object.lasts = (kind.goal >= 0 && kind.thing) || (kind.thing && *kind.thing >= Thing::kFirstCode);
    const int made = _stage.scene.addObject(std::move(object));
    _animations.start(made, 0);
    return made;
}

void Items::take(int object) {
    SceneObject &taken = _stage.object(object);
    // One a frame: it waits for the next with this one in hand (0x31f57).
    if (_stage.state.dead || !_taken.empty())
        return;
    int item = taken.itemKind;
    if (item == Item::kNone) {
        const auto named = std::ranges::find_if(
            kItems, [&taken](const ItemKind &kind) { return kind.name && taken.item == kind.name; });
        if (named == std::end(kItems))
            return;
        item = int(named - std::begin(kItems));
    }
    if (!isTaken(item))
        return;
    taken.radius = 0;
    const ItemKind &kind = kItems[size_t(item)];
    _stage.host.playSound(kind.isBonus ? "bonus.voc" : kind.goal >= 0 ? "complete.voc" : "key.voc");
    _stage.state.blue = kFlash;
    _stage.scene.moveObject(object, -1);
    _taken.push_back(object);
}

void Items::remove(int object) const {
    _stage.remove(object);
}

void Items::run() {
    for (const int object : _taken)
        remove(object);
    _taken.clear();
}

// What only fills up is left where it is when there's no room for it.
bool Items::isTaken(int item) {
    const ItemKind &kind = kItems[size_t(item)];
    MissionState &state = _stage.state;
    Belongings &carried = state.carried;
    const bool hadIt = kind.thing && carried.has(*kind.thing);
    const bool isSupply = kind.supply && !kind.isBonus;
    if (isSupply) {
        if ((hadIt || !kind.thing) && carried.isFull(*kind.supply))
            return false;
        if (item == Item::kShield && state.protection != MissionState::Protection::kNone)
            return false;
    }
    const auto isEmptyHanded = [&](int weapon, Supply supply) {
        return carried.weapon == weapon && kind.supply == supply && !kind.thing && carried.count(supply) == 0;
    };
    const bool showsDetonator = isEmptyHanded(Weapon::kDetonator, Supply::kDetonators);
    const bool showsMine = isEmptyHanded(Weapon::kMine, Supply::kMines);
    if (kind.supply)
        carried.change(*kind.supply, kind.amount);
    if (kind.thing)
        carried.give(*kind.thing);
    if (kind.weapon != Weapon::kFist && !hadIt)
        state.nextWeapon = kind.weapon;
    if (showsDetonator || showsMine)
        _effects.showAgain();

    switch (item) {
    case Item::kCleats:
        state.worn.cleats = true;
        break;
    case Item::kInvincible:
        _effects.protect();
        break;
    case Item::kSuperCharge:
        _effects.charge();
        break;
    case Item::kRevive:
        if (carried.isFull(Supply::kHealth) && carried.isFull(Supply::kShields))
            return false;
        _effects.revive();
        break;
    case Item::kPile:
        giveBack();
        break;
    case Item::kLife:
        if (carried.lives >= Belongings::kMostLives)
            return false;
        ++carried.lives;
        break;
    default:
        break;
    }
    _stage.host.showMessage(hadIt && kind.messageAgain != 0 ? kind.messageAgain : kind.message);
    if (kind.goal >= 0) {
        state.itemGoals[size_t(kind.goal)] = true;
        _stage.machinery.tellNamed(kGoalSector, {});
    }
    return true;
}

// 0x2a7d4
void Items::giveBack() {
    MissionState &state = _stage.state;
    if (!state.taken)
        return;
    const Belongings back = *std::exchange(state.taken, std::nullopt);
    Belongings &carried = state.carried;
    for (size_t i = 0; i < back.things.size(); ++i)
        carried.things[i] = carried.things[i] || back.things[i];
    for (size_t i = 0; i < size_t(Supply::kShields); ++i)
        carried.change(Supply(i), back.supplies[i]);
    carried.things[size_t(Thing::kNava)] = false;
    // Not the one they had in hand, but the highest there was.
    if (carried.highestWeapon != carried.weapon)
        state.nextWeapon = carried.highestWeapon;
}

} // namespace reluva::jedi
