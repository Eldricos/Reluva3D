// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/conquest.h"
#include "engines/zero/interface/painter.h"
#include "engines/zero/swbf/battle_map.h"

#include <array>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** Gives the game's text for a key; nothing without one. */
using FindText = std::function<std::optional<std::u16string>(const std::string &)>;

/** What texts call things, by the names of their classes and sides. */
class BattleNames {
public:
    /** Both must outlive it. @param world "naboo1". */
    BattleNames(FindText find, const Conquest &conquest, std::string world);

    std::u16string text(const std::string &key) const;
    /** "rep_inf_clone_trooper"'s; the class's name if it has no text. */
    std::u16string unit(const std::string &type) const;
    std::u16string weapon(const std::string &type) const;
    /** Whether a weapon has a text. */
    bool hasWeapon(const std::string &type) const;
    std::u16string side(int team) const;
    /** Its text's key. */
    std::string sideKey(int team) const;
    std::u16string post(int number) const;
    /** One of the battle's soldiers, by the names their side has, or the name of who plays them. */
    std::u16string soldier(int character) const;
    /** Has people's names, where others play; it gives nothing for the computer's. */
    void setPeople(std::function<std::u16string(int character)> people) { _people = std::move(people); }

private:
    size_t countOf(const std::string &list) const;

    FindText _find;
    const Conquest &_conquest;
    std::string _world;
    std::function<std::u16string(int)> _people;
    mutable std::map<std::string, size_t> _counts;
};

/**
 * What's shown over a battle: health, weapons, the reinforcements, the map,
 * what the player aims with, and messages
 * (docs/engines/zero/games/swbf/systems/hud.md).
 */
class BattleHud {
public:
    /** Everything given must outlive it. @param file The map's. */
    BattleHud(const Catalog &catalog, size_t file, const Battle &battle, const Conquest &conquest,
              const MissionSetup &setup, const BattleNames &names);

    /** Goes on after the battle has, with what happened in it, as the player sees it. */
    void update(float seconds, int team, int player, const std::vector<BattleEvent> &events,
                const std::vector<ConquestEvent> &news);
    /** The reinforcements, which are always shown. */
    void drawBattle(InterfacePainter &painter, int team);
    /** Who killed whom, and which posts were taken; not shown while choosing (0x51b81a). */
    void drawMessages(InterfacePainter &painter);
    /** What's shown while the player's on the map. @param zoomed Whether they look through their weapon's scope. @param map With the map in the corner. */
    void drawSoldier(InterfacePainter &painter, const Fighter &self, int character, bool zoomed, bool map);
    /** The map, for this player. */
    /** Whether it's played on easy, when the map shows the enemies. */
    void setEasy(bool easy) { _map.setEasy(easy); }
    void drawMap(InterfacePainter &painter, const BattleMap::Viewer &viewer);
    /** That the player left the battlefield, for `seconds` now. */
    void drawOutside(InterfacePainter &painter, float seconds);
    /** Shows a line among the messages. */
    void tell(const std::u16string &text);
    /** Shows what somebody says to everyone, or to their own side. */
    void tellSaid(const std::u16string &name, const std::u16string &text, bool toTeam);
    /** Shows that somebody came or went. */
    void tellPerson(const std::u16string &name, bool came);
    /** A name on the screen over somebody. */
    struct Label {
        std::u16string name;
        float x = 0;
        float y = 0;
        int team = 0;
    };
    void drawNames(InterfacePainter &painter, const std::vector<Label> &labels, int team);
    /** Whether somebody's to be sent away, being voted on. */
    void drawVote(InterfacePainter &painter, const std::u16string &name, int yes, int seconds);
    /** What the player's writing to the others. */
    void drawTyping(InterfacePainter &painter, const std::u16string &text, bool toTeam);
    /** That the battle waits, and why. */
    void drawWaiting(InterfacePainter &painter, const std::u16string &text);
    /** Who won, over the middle of the screen. */
    void drawResult(InterfacePainter &painter, bool won);
    const BattleMap &map() const { return _map; }

private:
    struct Message {
        std::u16string text;
        InterfaceColor color{};
        float left = 0;
    };

    void addMessage(std::u16string text, const InterfaceColor &color);
    void dropMessage();
    InterfaceText &addText(InterfaceObject &to, const char *font, const std::u16string &text, float x, float y,
                           const InterfaceColor &color);
    void drawHealth(InterfacePainter &painter, const Fighter &self) const;
    void drawWeapons(InterfacePainter &painter, const Fighter &self);
    void drawWeapon(InterfaceObject &to, const Weapon &weapon, size_t place);
    void drawHits(InterfacePainter &painter);
    void takeNews(const ConquestEvent &event, int team);

    const Battle &_battle;
    const Conquest &_conquest;
    const MissionSetup &_setup;
    const BattleNames &_names;
    InterfaceFonts _fonts;
    BattleMap _map;
    std::deque<Message> _messages; // the oldest first
    float _scroll = 0;             // how much of a line they've still to move up
    std::array<float, 4> _hits{};  // how much of each side's still shows: right, below, left, above
    float _hurt = 0;               // how much the health still flashes
    float _seconds = 0;
};

} // namespace reluva::zero::swbf
