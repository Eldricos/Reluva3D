// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/agents.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/menus/menu.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace reluva::jedi {

/** The menu of agents, and of the missions the one chosen may play. */
class AgentMenu : public Menu {
public:
    /** The agents and missions have to outlive it. */
    AgentMenu(MenuScreen &screen, Agents &agents, const std::vector<LevelEntry> &missions);

    /**
     * Shows it, with an agent chosen by the place in the file. Which one
     * goes on a mission, their Agent::mission(); nothing to leave the game.
     * It can be shown again, and then the arrows are for the list they were.
     */
    std::optional<size_t> choose(size_t agent);

protected:
    void draw(Canvas &canvas) const override;
    void act(int button) override;
    bool pressKey(uint32_t key, uint16_t mods) override;
    void pressMouse(int x, int y) override;

private:
    static constexpr int kBegin = 1;

    // The agent in a line of the list, and the one chosen.
    ///@{
    Agent &at(int line) { return _agents[_order[size_t(line)]]; }
    const Agent &at(int line) const { return _agents[_order[size_t(line)]]; }
    ///@}
    int agentCount() const;
    int missionCount() const;
    void sort(size_t agent);
    void addAgent();
    void removeAgent();
    void chooseLine(int line);
    void drawBar(Canvas &canvas, const Delta &list, int line, bool focused) const;

    Agents &_agents;
    const std::vector<LevelEntry> &_missions;
    std::array<size_t, std::tuple_size_v<Agents>> _order{}; // of the agents in the list, the empty ones last
    int _line = 0;                                          // the agent chosen, in the list
    bool _isChoosingMission = false;                        // the arrows are for the missions
};

/** Asks for a new agent's name. */
class NameDialog : public Menu {
public:
    NameDialog(MenuScreen &screen, const Menu *under);

    /** The name, or nothing if there's to be no agent. */
    std::optional<std::string> ask();

protected:
    void draw(Canvas &canvas) const override;
    void act(int button) override;
    bool pressKey(uint32_t key, uint16_t mods) override;
    void type(char letter) override;

private:
    std::string _name;
};

} // namespace reluva::jedi
