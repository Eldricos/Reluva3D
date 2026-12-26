// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/menus/agent_menu.h"

#include "common/fs.h"

#include <algorithm>
#include <numeric>

namespace reluva::jedi {

namespace {

// The buttons.
constexpr int kNew = 100;
constexpr int kRemove = 110;
constexpr int kQuit = 120;
constexpr int kBeginMission = 130;
constexpr int kTakeName = 140;
constexpr int kNoName = 150;

// The pictures that only say where a list, or a name, goes.
constexpr size_t kAgentList = 9;
constexpr size_t kMissionList = 10;
constexpr size_t kNamePlace = 11;
// The letters of the difficulties, the first of them, and where the first line's goes.
constexpr size_t kLetters = 11;
constexpr int kLettersUp = -20;

constexpr size_t kNameWindow = 2;

constexpr int kMargin = 4;
constexpr int kLineHeight = 8;
constexpr int kNameMargin = 3;

// The caret is there for 32 ticks of the original's timer, and as long not.
constexpr uint64_t kCaretMillis = 220;
constexpr int kCaretWidth = 6;
constexpr int kCaretDown = 11;

} // namespace

// 0x9062b
AgentMenu::AgentMenu(MenuScreen &screen, Agents &agents, const std::vector<LevelEntry> &missions)
    : Menu(screen, MenuPictures::kAgents, nullptr), _agents(agents), _missions(missions) {
    _buttons = {{.number = kNew, .up = 2, .down = 1},
                {.number = kRemove, .up = 4, .down = 3},
                {.number = kQuit, .up = 6, .down = 5},
                {.number = kBeginMission, .up = 8, .down = 7}};
}

std::optional<size_t> AgentMenu::choose(size_t agent) {
    for (Agent &a : _agents)
        a.setMission(std::max(std::min({a.mission(), a.reached(), int(_missions.size())}), 1));
    std::iota(_order.begin(), _order.end(), size_t(0));
    sort(std::min(agent, _agents.size() - 1));
    button(kNew).shown = true;
    if (agentCount() == 0)
        addAgent();
    if (run() != kBegin)
        return std::nullopt;
    return _order[size_t(_line)];
}

int AgentMenu::agentCount() const {
    return int(std::ranges::count_if(_agents, [](const Agent &a) { return !a.empty(); }));
}

int AgentMenu::missionCount() const {
    return std::clamp(at(_line).reached(), 0, int(_missions.size()));
}

// 0x905b4. One stays chosen, whatever line it comes to.
void AgentMenu::sort(size_t agent) {
    std::ranges::stable_sort(_order, [this](size_t a, size_t b) {
        if (_agents[a].empty() || _agents[b].empty())
            return !_agents[a].empty();
        return fs::toLower(_agents[a].name()) < fs::toLower(_agents[b].name());
    });
    chooseLine(int(std::ranges::find(_order, agent) - _order.begin()));
}

// 0x8fcc9
void AgentMenu::chooseLine(int line) {
    _line = line < agentCount() ? line : 0;
}

void AgentMenu::draw(Canvas &canvas) const {
    Menu::draw(canvas);

    const Delta &agents = pictures()[kAgentList];
    drawBar(canvas, agents, _line, !_isChoosingMission);
    for (int i = 0; i < agentCount(); ++i)
        canvas.write(agents.left + kMargin, agents.top + kMargin + i * kLineHeight, at(i).name(),
                     _screen.color(i == _line ? MenuColor::kChosenLine : MenuColor::kLine));

    const Agent &agent = at(_line);
    const Delta &missions = pictures()[kMissionList];
    const int chosen = std::max(agent.mission() - 1, 0);
    drawBar(canvas, missions, chosen, _isChoosingMission);
    for (int i = 0; i < missionCount(); ++i) {
        canvas.write(missions.left + kMargin, missions.top + kMargin + i * kLineHeight, _missions[size_t(i)].title,
                     _screen.color(i == chosen ? MenuColor::kChosenLine : MenuColor::kLine));
        if (i + 1 < agent.reached())
            canvas.draw(pictures()[kLetters + size_t(agent.finishedAt(i + 1))], 0, kLettersUp + i * kLineHeight);
    }
}

void AgentMenu::drawBar(Canvas &canvas, const Delta &list, int line, bool focused) const {
    const int top = list.top + kMargin + line * kLineHeight;
    canvas.fill({list.left, top - 1, list.right + 1, top + kLineHeight},
                _screen.color(focused ? MenuColor::kBar : MenuColor::kUnfocusedBar));
}

// 0x8ffe0
void AgentMenu::act(int button) {
    if (button == kNew) {
        addAgent();
    } else if (button == kRemove) {
        removeAgent();
    } else if (button == kQuit) {
        if (Question(_screen, Question::About::kQuit, this).ask())
            end(0);
    } else if (button == kBeginMission) {
        const Agent &agent = at(_line);
        if (!agent.empty() && agent.mission() <= agent.reached())
            end(kBegin);
    }
}

void AgentMenu::addAgent() {
    const auto place = std::ranges::find_if(_order, [this](size_t i) { return _agents[i].empty(); });
    if (place == _order.end())
        return;
    const size_t agent = *place;
    if (const std::optional<std::string> name = NameDialog(_screen, this).ask()) {
        _agents[agent].start(*name);
        sort(agent);
    }
    button(kNew).shown = agentCount() < int(_agents.size());
}

void AgentMenu::removeAgent() {
    if (!Question(_screen, Question::About::kRemoveAgent, this).ask())
        return;
    const int line = _line;
    at(_line).remove();
    sort(_order[size_t(_line)]);
    chooseLine(line);
    _isChoosingMission = false;
    button(kNew).shown = true;
}

// 0x90240
bool AgentMenu::pressKey(uint32_t key, uint16_t /*mods*/) {
    if (key == key::kLeft || key == key::kRight || key == key::kTab) {
        _isChoosingMission = !_isChoosingMission;
        return true;
    }
    if (key != key::kUp && key != key::kDown)
        return false;
    const int by = key == key::kUp ? -1 : 1;
    if (_isChoosingMission)
        at(_line).setMission(std::clamp(at(_line).mission() + by, 1, std::max(missionCount(), 1)));
    else
        chooseLine(std::clamp(_line + by, 0, std::max(agentCount() - 1, 0)));
    return true;
}

// A line is where its bar would be, from a row above its letters on.
void AgentMenu::pressMouse(int x, int y) {
    const auto lineAt = [y](const Delta &list) {
        const int down = y - (list.top + kMargin - 1);
        return down < 0 ? -1 : down / kLineHeight;
    };
    const Delta &agents = pictures()[kAgentList];
    const Delta &missions = pictures()[kMissionList];
    if (isInside(agents, x, y)) {
        _isChoosingMission = false;
        if (const int line = lineAt(agents); line >= 0 && line < agentCount())
            chooseLine(line);
    } else if (isInside(missions, x, y)) {
        _isChoosingMission = true;
        if (const int line = lineAt(missions); line >= 0 && line < missionCount())
            at(_line).setMission(line + 1);
    }
}

// 0xaaebc
NameDialog::NameDialog(MenuScreen &screen, const Menu *under) : Menu(screen, MenuPictures::kAgentDialogs, under) {
    _buttons = {{.number = kNoName, .up = 7, .down = 8}, {.number = kTakeName, .up = 9, .down = 10}};
}

std::optional<std::string> NameDialog::ask() {
    _screen.takeText(true);
    const bool taken = run() != 0;
    _screen.takeText(false);
    // A name of blanks is none (0xaabe2).
    if (!taken || _name.find_first_not_of(' ') == std::string::npos)
        return std::nullopt;
    return _name;
}

void NameDialog::draw(Canvas &canvas) const {
    canvas.draw(pictures()[kNameWindow]);
    drawButtons(canvas);
    const Delta &place = pictures()[kNamePlace];
    const uint8_t color = _screen.color(MenuColor::kName);
    canvas.fill({place.left, place.top, place.right + 1, place.bottom}, _screen.color(MenuColor::kEdge));
    canvas.fill({place.left, place.bottom, place.right + 1, place.bottom + 1}, color);
    canvas.fill({place.left + 1, place.top + 1, place.right, place.bottom}, 0);
    canvas.write(place.left + kNameMargin, place.top + kNameMargin, _name, color);
    if (_screen.now() / kCaretMillis % 2)
        return;
    const int x = place.left + kMargin + _screen.font().width(_name);
    canvas.fill({x, place.top + kCaretDown, x + kCaretWidth, place.top + kCaretDown + 1}, color);
}

void NameDialog::act(int button) {
    end(button == kTakeName ? 1 : 0);
}

bool NameDialog::pressKey(uint32_t key, uint16_t /*mods*/) {
    if (key != key::kBackspace && key != key::kDelete)
        return false;
    if (!_name.empty())
        _name.pop_back();
    return true;
}

void NameDialog::type(char letter) {
    if (letter >= ' ' && letter <= '~' && _name.size() < Agent::kNameLength)
        _name += letter;
}

} // namespace reluva::jedi
