// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <utility>

namespace reluva::stawayteam {

/**
 * Something a player does to the game on a map: every click, key and
 * button that orders, chooses, uses or sets something becomes one, which
 * MapScreen::apply carries out. The program sends its players' actions
 * to the host as messages so (0x482ca0, docs/engines/stawayteam/systems/network.md#a-mission-over-the-network);
 * Reluva's commands are the same for a game alone.
 */
struct Command {
    enum class Kind : uint8_t {
        kMoveClick,    // the Move Button let go at (x, y): a = Shift held, b = Ctrl held
        kActionClick,  // the Action Button let go at (x, y)
        kChoose,       // officer a, alone or with b added or taken away
        kChooseAll,    // the whole team
        kChooseBox,    // those in the box (x, y) to (x2, y2), a its BoxMode
        kChooseMelded, // the enemy in a mind meld
        kOrder,        // the chosen walking to (x, y), a running
        kOrderMelded,  // the melded enemy walking to (x, y)
        kAttack,       // the chosen shooting enemy a
        kUseItem,      // the chosen officer's item used at (x, y)
        kSetMove,      // the chosen moving so: a 0 walking, 1 running, 2 crouching
        kCycleMove,    // the chosen officer's movement on to the next
        kChooseItem,   // officer a's item b chosen
        kStepItem,     // officer a's item, b along (1 or -1)
        kItemKey,      // an item's own key: text the item, for the chosen who have it
        kToggleStun,
        kToggleCharge,
        kToggleOverload,
        kDetonate,
        kBreakMeld,
        kCancelOrders,
        kPressVision, // the vision button
        kVisionKey,   // Toggle Vision Cones: from choosing to off
        kCycleVision, // the next enemy's sight, a back to the one before
        kPause,       // time stopped or started again
        kListen,      // the sound cones shown or not
        kSkip,        // Skip In-game Movie: the camera script playing on to its end
        kNumberKey,   // the number key for officer a: them chosen, or shown if they're the one chosen
        kStoreGroup,  // the chosen kept as group a
        kRecallGroup, // group a chosen again
    };

    Kind kind = Kind::kChooseAll;
    int player = 0; // whose: 0 the host's, then the players who've joined
    int a = 0;
    int b = 0;
    float x = 0.0f; // on the map
    float y = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    std::string text;

    bool operator==(const Command &) const = default;

    static Command moveClick(float x, float y, bool add, bool sprint) {
        return {Kind::kMoveClick, 0, add, sprint, x, y, 0.0f, 0.0f, {}};
    }
    static Command actionClick(float x, float y) { return at(Kind::kActionClick, x, y); }
    static Command choose(int officer, bool add = false) { return {Kind::kChoose, 0, officer, add, 0, 0, 0, 0, {}}; }
    static Command chooseAll() { return {Kind::kChooseAll, 0, 0, 0, 0, 0, 0, 0, {}}; }
    static Command chooseBox(float x0, float y0, float x1, float y1, int mode = 0) {
        return {Kind::kChooseBox, 0, mode, 0, x0, y0, x1, y1, {}};
    }
    static Command chooseMelded() { return {Kind::kChooseMelded, 0, 0, 0, 0, 0, 0, 0, {}}; }
    static Command order(float x, float y, bool sprint = false) { return {Kind::kOrder, 0, sprint, 0, x, y, 0, 0, {}}; }
    static Command orderMelded(float x, float y) { return at(Kind::kOrderMelded, x, y); }
    static Command attack(int enemy) { return {Kind::kAttack, 0, enemy, 0, 0, 0, 0, 0, {}}; }
    static Command useItem(float x, float y) { return at(Kind::kUseItem, x, y); }
    static Command setMove(int move) { return {Kind::kSetMove, 0, move, 0, 0, 0, 0, 0, {}}; }
    static Command cycleMove() { return {Kind::kCycleMove, 0, 0, 0, 0, 0, 0, 0, {}}; }
    static Command chooseItem(int officer, int item) { return {Kind::kChooseItem, 0, officer, item, 0, 0, 0, 0, {}}; }
    static Command stepItem(int officer, int step) { return {Kind::kStepItem, 0, officer, step, 0, 0, 0, 0, {}}; }
    static Command itemKey(std::string item) { return {Kind::kItemKey, 0, 0, 0, 0, 0, 0, 0, std::move(item)}; }
    static Command numberKey(int officer) { return {Kind::kNumberKey, 0, officer, 0, 0, 0, 0, 0, {}}; }
    static Command storeGroup(int group) { return {Kind::kStoreGroup, 0, group, 0, 0, 0, 0, 0, {}}; }
    static Command recallGroup(int group) { return {Kind::kRecallGroup, 0, group, 0, 0, 0, 0, 0, {}}; }
    static Command cycleVision(bool back) { return {Kind::kCycleVision, 0, back, 0, 0, 0, 0, 0, {}}; }
    /** One of the kinds that carry nothing: a switch, a button. */
    static Command plain(Kind kind) { return {kind, 0, 0, 0, 0, 0, 0, 0, {}}; }

private:
    static Command at(Kind kind, float x, float y) { return {kind, 0, 0, 0, x, y, 0, 0, {}}; }
};

} // namespace reluva::stawayteam
