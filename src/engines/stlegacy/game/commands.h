// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The player's commands as the interface takes them: the free camera the
// pointer turns, the object under its crosshair, the target key's timer,
// the interface's boxes as its files lay them out, the context menu, and
// where the default command sends the player's craft. See
// docs/engines/stlegacy/systems/native-game.md (The player's commands).

#include "common/xml.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

class GameFiles;

/** The interface's own space, which its files lay out in and input scripts give points in. */
constexpr float kInterfaceW = 1600;
constexpr float kInterfaceH = 1200;
/** The display the program draws the game at by default, as the hosted run has it (the camera's +0x250, +0x254). */
constexpr int kDisplayW = 1024;
constexpr int kDisplayH = 768;

/** A box in the interface's space. */
struct UiBox {
    float left = 0;
    float top = 0;
    float right = 0;
    float bottom = 0;

    bool contains(float x, float y) const { return x >= left && x < right && y >= top && y < bottom; }
};

/**
 * Where a Region element puts its box within its parent's: x and y from
 * the parent's least edge (xDef "min", the default), its middle ("center")
 * or in from its far edge ("max"); u and v the size ("len", the default),
 * or in from the far edge ("max"). `base`, a template's Region, gives what
 * `region` doesn't. Worked out from the boxes the program draws.
 * @return Nothing for a definition not known here, such as "minPct".
 */
std::optional<UiBox> placeRegion(const UiBox &parent, const xml::Element *region, const xml::Element *base = nullptr);

/**
 * The box of an interface file's element by its name, through the Regions
 * of the elements it is in, the whole screen the outermost's parent; an
 * element with no Region of its own or its template's is as big as its
 * parent. `rootRegion`, when given, stands for the outermost's own.
 * @return Nothing when no element has the name or a Region can't be placed.
 */
std::optional<UiBox> layoutOf(const xml::Element &root, std::string_view name,
                              const xml::Element *rootRegion = nullptr);

/** The first element of a tag and a name, the root's own or one in it at any depth; null for none. */
const xml::Element *findElement(const xml::Element &root, std::string_view tag, std::string_view name);

/** An interface file read: windows-1252 when it says nothing; false when it isn't there or isn't XML. */
bool readInterfaceFile(const GameFiles &files, const std::string &path, xml::Document &doc);

/** A point of the interface's space on the display, as the hosted run's window has it: truncated. */
int displayX(float x);
int displayY(float y);

/** The free camera's direction, in degrees: yaw about y from +z towards +x, pitch up from level. */
struct FreeCamera {
    float yaw = 0;
    float pitch = 0;
};

/** How far the free camera turns for a pixel of the pointer's on the display, either way: measured. */
constexpr float kTurnPerPixel = 0.2532f;

/** The free camera turned by a move of the pointer's, in display pixels: right turns right, up up. */
void turnCamera(FreeCamera &camera, int dx, int dy);
/** Its direction as a unit vector. */
std::array<float, 3> cameraForward(const FreeCamera &camera);
/** The camera looking along a direction; level along +z for none. */
FreeCamera cameraAlong(const std::array<float, 3> &direction);

/** What the crosshair is seen through. */
struct CrosshairView {
    std::array<float, 3> eye = {0, 0, 0};
    FreeCamera camera;
    /** The vertical field of view, in radians: cfg_CameraFOV. */
    float fovY = 0.9f;
    int width = kDisplayW;
    int height = kDisplayH;
};

/** An object the crosshair can pick. */
struct Pickable {
    int32_t id = 0;
    std::array<float, 3> at = {0, 0, 0};
    float radius = 0;
};

/**
 * The object under the crosshair (0x547070): of those whose sphere, seen
 * on the display, comes within `reticule` pixels of its middle, the
 * nearest the middle, a later one taking a tie; one behind the eye is a
 * display's width further off. 0 for none.
 */
int32_t pickUnderCrosshair(const CrosshairView &view, float reticule, const std::vector<Pickable> &objects);

/**
 * The target key (ui/controls.xml's FreeTargeting and CommandTimer modes):
 * let go within the timer's time, the default command; held to it, the
 * context menu, which letting go closes.
 */
class TargetKey {
public:
    enum class Event {
        kNone,
        kCommand,  // let go before the timer ran out: the default command
        kMenu,     // the timer ran out held: the context menu opens
        kMenuShut, // let go with the menu open
    };

    /** @param hold the timer's time, in seconds: its UIAnimation's end */
    explicit TargetKey(float hold = 0.4f) : _hold(hold) {}

    Event press();
    Event release();
    /** The timer moved on by `seconds` while it's held. */
    Event step(float seconds);
    bool held() const { return _held; }
    bool menu() const { return _menu; }

private:
    float _hold;
    float _timer = 0;
    bool _held = false;
    bool _menu = false;
};

/**
 * Where the default command sends the player's craft for a friendly or
 * neutral craft (0x4cf1b0 to 0x4cf2a9): beside it, the two spheres apart,
 * on the side towards the player's; the target's own position when the
 * two are at one place (0x4083c0 gives no direction then).
 */
std::array<float, 3> besideTarget(const std::array<float, 3> &player, float playerRadius,
                                  const std::array<float, 3> &target, float targetRadius);

/**
 * Where the command to go to an object puts its goal from the object
 * (0x446930 to 0x4469fc): towards the player's craft, the two spheres a
 * quarter more apart, at least 300 (0x736c1c); none when the two are at
 * one place.
 */
std::array<float, 3> commandOffset(const std::array<float, 3> &player, float playerRadius,
                                   const std::array<float, 3> &target, float targetRadius);

/** What the context menu's rules ask of the object it's opened on. */
struct MenuTarget {
    bool playerTeam = false;
    bool friendly = false;
    bool enemy = false;
    bool craft = false;
    bool planet = false;
    bool station = false;
    /** How far it is from the player's craft, middle to middle. */
    float range = 0;
};

/** A button of the context menu, as hud/context_menu.xml lays it out with the menu open. */
struct MenuButton {
    std::string name;
    UiBox box;
    /** Its command's AI_COMMAND, and that's type: "doUse" and "Scan". */
    std::string command;
    std::string type;
};

/**
 * The context menu (ui/hud/context_menu.xml): its buttons where they are
 * once its opening animation is done, the menu at the screen's middle,
 * and the rules for which it offers.
 */
class ContextMenu {
public:
    /** Reads it from its file's root; false when its layout can't be worked out. */
    bool read(const xml::Element &root);
    /** The button offered for `target` that has the point; null for none. */
    const MenuButton *at(float x, float y, const MenuTarget &target) const;
    /**
     * Whether the menu offers a button for `target`: each Include of its
     * rules matched and no Exclude, each a match when all it names is so.
     * A rule with something not known here doesn't match.
     */
    bool offers(std::string_view button, const MenuTarget &target) const;

    const std::vector<MenuButton> &buttons() const { return _buttons; }

private:
    std::vector<MenuButton> _buttons;
    // Its ContextRules, a rule a button's name.
    xml::Element _rules;
};

} // namespace reluva::stlegacy
