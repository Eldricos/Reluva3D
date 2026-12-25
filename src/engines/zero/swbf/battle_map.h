// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/conquest.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/interface/objects.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** How a team takes another, as the HUD and map colour it (0x4fd620). */
InterfaceColor colorOf(const MissionSetup &setup, int viewer, int team);

/** The name a map's file has for its world, "naboo1", which its texts and pictures go by. */
std::string worldNameOf(const Catalog &catalog, size_t file);

/**
 * The map in a battle: in the HUD's corner around the player, whole over the
 * screen, or beside the classes to choose from
 * (docs/engines/zero/games/swbf/systems/hud.md).
 */
class BattleMap {
public:
    /** Where it's shown. */
    enum class Size : uint8_t { kCorner, kWhole, kChoosing };

    /** What the player has to do with it. */
    struct Viewer {
        int team = 1;
        int character = -1;
        int post = -1; ///< One they've chosen.
        Size size = Size::kCorner;
    };

    /** All must outlive it. @param file The map's. */
    BattleMap(const Catalog &catalog, const Battle &battle, const Conquest &conquest, const MissionSetup &setup,
              size_t file);

    /** On easy it always shows the enemies. */
    void setEasy(bool easy) { _isEasy = easy; }
    /** Goes on, with what has happened. */
    void update(float seconds, const std::vector<BattleEvent> &events);
    /** What to draw; it lasts until the next time. */
    const InterfaceObject &draw(const Viewer &viewer);
    /** The post at a place on the screen, as last drawn; -1 for none. */
    int postAt(float x, float y, float width, float height) const;

private:
    // Which part of the world shows, and how it's turned.
    struct Window {
        float x = 0;
        float z = 0;
        float half = 1;   // metres
        float across = 1; // pixels
        bool round = true;
    };
    std::array<float, 2> placeOn(const Window &window, const gfx::Vec3 &at) const;
    // How much one of a team shows who shot last when these seconds are left of kShows.
    uint8_t alphaOf(const Viewer &viewer, int team, float left) const;
    void addPicture(InterfaceObject &to, const Window &window) const;
    void addIcon(InterfaceObject &to, const std::string &texture, const std::array<float, 2> &at, float size,
                 const InterfaceColor &color, const std::optional<gfx::Vec3> &facing = {}) const;
    void addSoldiers(InterfaceObject &to, const Window &window, const Viewer &viewer) const;
    void addVehicles(InterfaceObject &to, const Window &window, const Viewer &viewer) const;
    void addPosts(InterfaceObject &to, const Window &window, const Viewer &viewer) const;

    const Battle &_battle;
    const Conquest &_conquest;
    const MissionSetup &_setup;
    bool _isEasy = false;
    std::string _picture;
    std::array<float, 3> _world{}; // its picture's middle, and half how far it goes, in metres
    std::unique_ptr<InterfaceAnchor> _anchor;
    InterfaceObject *_turned = nullptr;
    Window _window;
    float _seconds = 0;
    std::vector<float> _shot; // each fighter's, by number: seconds they still show to their enemies
};

} // namespace reluva::zero::swbf
