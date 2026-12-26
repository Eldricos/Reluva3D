// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/system.h"
#include "engines/jedi/formats/delta.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/game/transition.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/menus/menu_pad.h"
#include "graphics/palette.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::jedi {

/** Pictures the menus are made of: an ANIM each. */
enum class MenuPictures {
    kAgents,
    kAgentDialogs,
    kEscape,
    kEscapeDialogs,
    kConfiguration,
    kJoystick,
    kMessage,
    kDataPad,
    kCount,
};

/** What the menus write and mark with. */
enum class MenuColor {
    kLine,         // in a list
    kChosenLine,   // the one chosen
    kBar,          // behind it
    kUnfocusedBar, // the same in the list the keys aren't for
    kName,         // a new agent's
    kEdge,         // around it, but for the lower one, which is as the name
    kMessage,
    kCount,
};

/** What a menu draws on. */
class Canvas {
public:
    explicit Canvas(const Font &font) : _font(font) {}

    /** A picture in its place, or moved from there. */
    void draw(const Delta &picture, int x = 0, int y = 0);
    void fill(const Area &area, uint8_t color);
    void write(int x, int y, std::string_view text, uint8_t color);
    /** Pixels made elsewhere, `w` to a row. */
    void put(int x, int y, const std::vector<uint8_t> &pixels, int w);
    /** The same part of another. */
    void copy(const Canvas &from, const Area &area);
    /** All of it in one colour. */
    void clear(uint8_t color) { _pixels.assign(_pixels.size(), color); }

    const std::vector<uint8_t> &pixels() const { return _pixels; }

private:
    const Font &_font;
    std::vector<uint8_t> _pixels = std::vector<uint8_t>(size_t(kScreenWidth) * kScreenHeight);
};

/**
 * What all the menus share: their pictures, letters, colours and keys, the
 * screen and what the player does
 * (docs/engines/jedi/games/darkforces/systems/menus.md).
 */
class MenuScreen {
public:
    /**
     * @param bindings The launcher's settings for the game.
     * @param size The system's screen's, in whose middle menus are shown as large as they fit.
     */
    MenuScreen(System &system, const GameFiles &files, const std::map<std::string, std::string> &bindings = {},
               const ScreenSize &size = {});

    /** Reads the menus' files. */
    Error open();
    const ScreenSize &size() const { return _size; }

    const Font &font() const { return _font; }
    /** At least as many as the menu they are for uses. */
    const std::vector<Delta> &pictures(MenuPictures which) const { return _pictures[size_t(which)]; }
    /** Whether a button, by its number in HOTKEYS.MSG, has this key: Event::key's. */
    bool isKeyOf(uint32_t key, int button) const;

    /** Sets the palette: the menus' own, or a briefing's. */
    ///@{
    void useColors() { useColors(_menuColors); }
    void useColors(const PartialPalette &colors);
    ///@}
    uint8_t color(MenuColor color) const { return _colors[size_t(color)]; }

    /** Shows the pointer, or takes it away. */
    void showPointer(bool shown);
    /** Whether typing comes as EventType::kTextInput. */
    void takeText(bool on) { _system.setTextInput(on); }

    /**
     * The next thing the player did; false if there's none, or they've left.
     * While the pointer is shown, a controller moves it. Where the mouse is and
     * how far it went are in the original's pixels, whatever the screen's size.
     */
    bool poll(Event &event);
    /** Whether the player has left the game: no menu shows any more. */
    bool left() const { return _left; }
    void leave() { _left = true; }

    /** What's behind every menu from now on, a colour for each of the screen's pixels; empty for black. */
    void setBackdrop(std::vector<uint8_t> pixels) { _backdrop = std::move(pixels); }
    bool hasBackdrop() const { return !_backdrop.empty(); }
    /** Shows a menu, or a picture that has the whole screen, if it isn't what's there already. */
    ///@{
    void present(const std::vector<uint8_t> &pixels);
    /** Over the backdrop: the menu drawn twice, on two colours, so that what's unlike isn't the menu's. */
    void present(const std::vector<uint8_t> &onOne, const std::vector<uint8_t> &onOther);
    void presentWhole(const Surface &picture);
    ///@}
    /** Lets a little time pass. */
    void wait() { _system.delayMillis(kPollMillis); }
    /** In milliseconds. */
    uint64_t now() const { return _system.getMillis(); }

private:
    static constexpr uint32_t kPollMillis = 5;

    Error openPictures();
    Error openPointer(const std::vector<uint8_t> &data);
    /** Whether we draw the pointer, or the system does. */
    void drawPointer(bool isOurs);
    /** With the pointer, if it's for us to draw. */
    std::vector<uint8_t> withPointer(const std::vector<uint8_t> &pixels) const;

    System &_system;
    const GameFiles &_files;
    ScreenSize _size;
    Font _font;
    std::array<std::vector<Delta>, size_t(MenuPictures::kCount)> _pictures;
    PartialPalette _menuColors;
    std::array<uint8_t, size_t(MenuColor::kCount)> _colors{};
    uint8_t _black = 0; // the palette's nearest to it
    MenuPad _pad;
    Cursor _pointer;
    Delta _pointerPicture; // for when it isn't the mouse that moves it
    bool _hasPointer = false;
    bool _drawsPointer = false;
    int _pointerX = 0;
    int _pointerY = 0;
    std::vector<Message> _keys;
    std::vector<uint8_t> _backdrop;
    Surface _shown;
    bool _isShown = false;
    bool _left = false;
};

} // namespace reluva::jedi
