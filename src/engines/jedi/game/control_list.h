// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::jedi {

/** What a player's hands can do in a mission, as the launcher's Game Controls lists it. */
enum class Control : uint8_t {
    // Done for as long as they're held.
    kForward,
    kBackward,
    kTurnLeft,
    kTurnRight,
    kStrafeLeft,
    kStrafeRight,
    kStrafeMode,
    kSpeedMode,
    kSlowMode,
    kFirePrimary,
    kFireSecondary,
    kJump,
    kCrouch,
    kNudge,
    kViewUp,
    kViewDown,
    kCentreView,
    kMoveMap,
    kMapUp,
    kMapDown,
    kMapLeft,
    kMapRight,
    kZoomIn,
    kZoomOut,
    // By how far a stick or the mouse goes.
    kTurn,
    kWalk,
    kStep,
    kLook,
    // Done once each time.
    kWeapon1,
    kWeapon10 = kWeapon1 + 9,
    kLastWeapon,
    kPreviousWeapon,
    kNextWeapon,
    kStowWeapon,
    kMountWeapons,
    kDataPad,
    kGoggles,
    kCleats,
    kMask,
    kHeadlight,
    kHeadMoves,
    kStatusDisplay,
    kMap,
    kMapLayers,
    kLayerUp,
    kLayerDown,
    kSmallerScreen,
    kLargerScreen,
    kMenu,
    kCount
};
constexpr size_t kControls = size_t(Control::kCount);

/** A control, and where JEDI.CFG has it (docs/engines/jedi/games/darkforces/formats/jedi-cfg.md). */
struct ControlInfo {
    static constexpr int kNowhere = -1;

    Control control;
    const char *id; ///< the launcher's settings name it by this
    const char *label;
    /** Its places among the actions of the keyboard, the mouse and the joystick. */
    ///@{
    int key = kNowhere;
    int mouse = kNowhere;
    int joystick = kNowhere;
    ///@}
    /** What it's done with at first, by the launcher's names, parted by semicolons. */
    const char *defaults = "";
};
/** Every one, by Control's order. */
std::span<const ControlInfo> controlList();
inline const ControlInfo &infoOf(Control control) {
    return controlList()[size_t(control)];
}
inline bool isAnalogue(Control control) {
    return control >= Control::kTurn && control <= Control::kLook;
}
inline bool isHeld(Control control) {
    return control < Control::kTurn;
}

/** The same as the launcher takes them. */
std::vector<input::Action> controlActions();
/** What the launcher's settings call a control's inputs. */
std::string bindingKeyOf(const ControlInfo &info);

/** The launcher's names of the key with a scan code, which the game can't tell apart; none if it has no name. */
std::vector<std::string> keyNames(uint8_t scanCode);
/** The scan code of the key these name, or 0 if they aren't one key's. */
uint8_t scanCodeOf(const std::vector<std::string> &names);

} // namespace reluva::jedi
