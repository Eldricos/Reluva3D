// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// engine-shot's -orders: the steps read, and run by the mission each
// frame, by unit and place instead of the screen's clicks.

#include "engines/storm3d/play/order_script.h"

#include "common/text.h"
#include "engines/storm3d/play/mission_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace reluva::storm3d {

namespace {

bool number(const std::string &s) {
    char *end = nullptr;
    std::strtod(s.c_str(), &end);
    return !s.empty() && end && *end == '\0';
}

// The words a verb takes after it, at least and at most, and which of
// them are numbers.
struct Shape {
    size_t least;
    size_t most;
    std::vector<size_t> numbers;
};

const std::map<std::string, Shape> &shapes() {
    static const std::map<std::string, Shape> kShapes = {
        {"at", {1, 1, {0}}},          {"wait", {1, 1, {0}}},           {"until near", {4, 5, {1, 2, 3, 4}}},
        {"until dead", {1, 1, {}}},   {"until idle", {1, 1, {}}},      {"until count", {2, 2, {1}}},
        {"until cargo", {2, 2, {1}}}, {"until variable", {2, 2, {1}}}, {"select", {1, 1, {}}},
        {"move", {2, 3, {0, 1}}},     {"attack", {1, 1, {}}},          {"special", {2, 2, {}}},
        {"mine", {1, 1, {}}},         {"build", {1, 3, {1, 2}}},       {"produce", {2, 2, {}}},
        {"hunt", {1, 2, {}}},         {"dismiss", {0, 0, {}}},         {"log", {0, 1000, {}}},
    };
    return kShapes;
}

// "until near" is one verb of two words.
size_t verbLength(const std::vector<std::string> &words) {
    return words.size() > 1 && words[0] == "until" ? 2 : 1;
}

std::string verbOf(const std::vector<std::string> &words) {
    return verbLength(words) == 2 ? words[0] + " " + words[1] : words[0];
}

} // namespace

Error OrderScript::read(const std::string &text) {
    steps.clear();
    next = 0;
    begunAt = -1;
    dismissing = false;
    producing.clear();
    hunters.clear();
    hunted.clear();
    together = false;
    int line = 0;
    for (const std::string &raw : text::split(text, '\n')) {
        ++line;
        std::string s = raw.substr(0, raw.find('#'));
        std::vector<std::string> words;
        for (const std::string &w : text::split(text::trim(s), ' '))
            if (!w.empty())
                words.push_back(w);
        if (words.empty())
            continue;
        const auto shape = shapes().find(verbOf(words));
        if (shape == shapes().end())
            return Error::fail(text::format("orders line %d: no step %s", line, verbOf(words).c_str()));
        const size_t args = words.size() - verbLength(words);
        if (args < shape->second.least || args > shape->second.most)
            return Error::fail(text::format("orders line %d: %s takes %zu to %zu words", line, shape->first.c_str(),
                                            shape->second.least, shape->second.most));
        for (size_t n : shape->second.numbers)
            if (n < args && !number(words[verbLength(words) + n]))
                return Error::fail(
                    text::format("orders line %d: %s isn't a number", line, words[verbLength(words) + n].c_str()));
        if (words[0] == "hunt" && args == 2 && words[2] != "together")
            return Error::fail(text::format("orders line %d: hunt's second word is together", line));
        if (words[0] == "move" && args == 3 && words[3] != "formation")
            return Error::fail(text::format("orders line %d: move's third word is formation", line));
        if (words[0] == "build" && args == 2)
            return Error::fail(text::format("orders line %d: build takes an item, or an item and X Z", line));
        steps.push_back({line, std::move(words)});
    }
    return Error::success();
}

void MissionView::setOrders(const std::string &text) {
    _orderScript.emplace();
    if (Error err = _orderScript->read(text)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        _orderScript.reset();
    }
}

std::vector<int> MissionView::unitsOf(const std::string &spec) const {
    const std::vector<MapScene::Unit> &units = _scene.units();
    auto matches = [&](size_t i, const std::string &w) {
        if (w == "selected")
            return std::find(_selection.begin(), _selection.end(), int(i)) != _selection.end();
        if (w == "ships")
            return units[i].slot == _slot && i < _moves.size() && _moves[i];
        if (w.starts_with("slot"))
            return w.substr(4) == std::to_string(units[i].slot);
        return w == std::to_string(i) || text::equalsIgnoreCase(w, units[i].odf);
    };
    const std::vector<std::string> words = text::split(spec, ',');
    std::vector<int> found;
    for (size_t i = 0; i < units.size() && i < _dead.size(); ++i) {
        if (_dead[i])
            continue;
        bool in = false;
        for (const std::string &w : words)
            if (w.starts_with('-') ? matches(i, w.substr(1)) : matches(i, w))
                in = !w.starts_with('-');
        if (in)
            found.push_back(int(i));
    }
    return found;
}

void MissionView::runOrders() {
    if (!_orderScript)
        return;
    OrderScript &script = *_orderScript;
    if (script.dismissing)
        _objectivesShown = false;
    // A station producing keeps its queue full, quietly: a full queue or
    // a short stock only waits.
    for (const auto &[spec, item] : script.producing)
        for (int station : unitsOf(spec))
            if (_scene.units()[size_t(station)].slot == _slot && _queues[size_t(station)].size() < kMostQueued)
                buildOrdered(size_t(station), item, std::nullopt, [](const std::string &) {});
    runHunt();
    const double now = double(_last) / 1000;
    // Steps that take no time follow one another in the same frame.
    while (script.next < script.steps.size()) {
        const OrderScript::Step &step = script.steps[script.next];
        if (script.begunAt < 0)
            script.begunAt = now;
        if (!runOrder(step, now - script.begunAt))
            return;
        ++script.next;
        script.begunAt = -1;
    }
}

bool MissionView::runOrder(const OrderScript::Step &step, double waited) {
    const std::vector<std::string> &w = step.words;
    const std::vector<MapScene::Unit> &units = _scene.units();
    const double now = double(_last) / 1000;
    auto say = [&](const std::string &what) {
        std::fprintf(stderr, "orders %.2f line %d: %s\n", now, step.line, what.c_str());
    };
    auto num = [](const std::string &s) { return std::strtod(s.c_str(), nullptr); };
    // A unit by index, or the live one of a spec nearest the selection.
    auto unitAt = [&](const std::string &spec) -> int {
        const std::vector<int> them = unitsOf(spec);
        int best = -1;
        double bestDistance = 0;
        for (int i : them) {
            const gfx::Vec3 a =
                _selection.empty() ? units[size_t(i)].middle() : units[size_t(_selection.front())].middle();
            const gfx::Vec3 b = units[size_t(i)].middle();
            const double d = std::hypot(double(a[0] - b[0]), double(a[2] - b[2]));
            if (best < 0 || d < bestDistance) {
                best = i;
                bestDistance = d;
            }
        }
        if (best < 0)
            say("no unit " + spec);
        return best;
    };
    if (w[0] == "at")
        return now >= num(w[1]);
    if (w[0] == "wait")
        return waited >= num(w[1]);
    if (w[0] == "until") {
        if (w[1] == "variable") {
            const std::optional<int32_t> value = _missionScripts ? _missionScripts->variable(w[2]) : std::nullopt;
            return value && *value == int32_t(num(w[3]));
        }
        const std::vector<int> them = unitsOf(w[2]);
        if (w[1] == "dead")
            return them.empty();
        // Waiting on units none of which is left waits on: their loss
        // shouldn't pass for their arrival.
        if (them.empty() && w[1] != "count")
            return false;
        if (w[1] == "count")
            return them.size() >= size_t(num(w[3]));
        if (w[1] == "cargo")
            return std::all_of(them.begin(), them.end(), [&](int i) {
                return std::none_of(_freighters.begin(), _freighters.end(), [&](const Freighter &f) {
                    return f.unit == size_t(i) && double(f.cargo) < num(w[3]);
                });
            });
        if (w[1] == "idle")
            return std::all_of(them.begin(), them.end(), [this](int i) {
                return size_t(i) >= _ships.size() || (!_ships[size_t(i)].goal && _ships[size_t(i)].route.empty());
            });
        const double x = num(w[3]);
        const double z = num(w[4]);
        const double r = num(w[5]);
        const auto near = std::count_if(them.begin(), them.end(), [&](int i) {
            const gfx::Vec3 at = units[size_t(i)].middle();
            return std::hypot(double(at[0]) - x, double(at[2]) - z) <= r;
        });
        return w.size() > 6 ? double(near) >= num(w[6]) : size_t(near) == them.size();
    }
    if (w[0] == "log") {
        std::string text;
        for (size_t i = 1; i < w.size(); ++i)
            text += (i > 1 ? " " : "") + w[i];
        say(text);
        return true;
    }
    if (w[0] == "dismiss") {
        _orderScript->dismissing = true;
        _objectivesShown = false;
        return true;
    }
    if (w[0] == "produce") {
        if (w[2] == "none")
            _orderScript->producing.erase(w[1]);
        else
            _orderScript->producing[w[1]] = w[2];
        return true;
    }
    if (w[0] == "hunt") {
        _orderScript->hunted = w[1] == "none" ? std::string() : w[1];
        _orderScript->hunters = _orderScript->hunted.empty() ? std::vector<int>{} : _selection;
        _orderScript->together = w.size() > 2 && w[2] == "together";
        return true;
    }
    if (w[0] == "select") {
        _selection.clear();
        for (int i : unitsOf(w[1]))
            if (units[size_t(i)].slot == _slot)
                _selection.push_back(i);
        std::string which;
        for (int i : _selection)
            which += (which.empty() ? " " : ",") + std::to_string(i);
        say(text::format("%zu selected", _selection.size()) + which);
        return true;
    }
    if (_selection.empty()) {
        say("nothing selected");
        return true;
    }
    if (w[0] == "move") {
        const float y = size_t(_selection.front()) < _ships.size() ? _ships[size_t(_selection.front())].at[1] : 0;
        sendSelected({float(num(w[1])), y, float(num(w[2]))}, w.size() > 3);
    } else if (w[0] == "attack") {
        if (const int t = unitAt(w[1]); t >= 0 && !attack(t))
            say("none can attack it");
    } else if (w[0] == "special") {
        const int t = unitAt(w[2]);
        if (t < 0)
            return true;
        bool fired = false;
        for (int i : obeying(_selection))
            if (size_t(i) < _specials.size())
                for (Combat::Special &sp : _specials[size_t(i)])
                    if (text::equalsIgnoreCase(sp.weapon, w[1]) && usable(size_t(i), sp)) {
                        fireSpecial(size_t(i), sp, t);
                        fired = true;
                    }
        if (!fired)
            say("none can fire " + w[1]);
    } else if (w[0] == "mine") {
        if (const int t = unitAt(w[1]); t >= 0 && !workFor(t))
            say("no freighter to work for it");
    } else if (w[0] == "build") {
        if (_selection.size() != 1)
            say("build wants one builder selected");
        else
            buildOrdered(size_t(_selection.front()), w[1],
                         w.size() > 2 ? std::optional{std::pair{num(w[2]), num(w[3])}} : std::nullopt, say);
    }
    return true;
}

void MissionView::runHunt() {
    OrderScript &script = *_orderScript;
    if (script.hunted.empty())
        return;
    const std::vector<MapScene::Unit> &units = _scene.units();
    std::vector<int> prey = unitsOf(script.hunted);
    std::erase_if(prey, [&](int i) { return units[size_t(i)].slot == _slot; });
    const auto nearest = [&](const gfx::Vec3 &from) {
        int best = -1;
        double bestDistance = 0;
        for (int t : prey) {
            const gfx::Vec3 b = units[size_t(t)].middle();
            const double d = std::hypot(double(from[0] - b[0]), double(from[2] - b[2]));
            if (best < 0 || d < bestDistance) {
                best = t;
                bestDistance = d;
            }
        }
        return best;
    };
    std::vector<int> idle;
    gfx::Vec3 centre{0, 0, 0};
    int alive = 0;
    for (int h : script.hunters) {
        if (size_t(h) >= _targets.size() || _dead[size_t(h)])
            continue;
        const gfx::Vec3 at = units[size_t(h)].middle();
        centre = {centre[0] + at[0], centre[1] + at[1], centre[2] + at[2]};
        ++alive;
        const int now = _targets[size_t(h)];
        if (now < 0 || _dead[size_t(now)])
            idle.push_back(h);
    }
    if (idle.empty())
        return;
    const std::vector<int> selection = _selection;
    if (script.together) {
        // One quarry for the lot, the one nearest their middle, so a
        // fleet keeps together rather than spreading out one by one.
        const float n = float(alive);
        const int best = nearest({centre[0] / n, centre[1] / n, centre[2] / n});
        if (best >= 0) {
            _selection = idle;
            attack(best);
        }
    } else {
        for (int h : idle) {
            const int best = nearest(units[size_t(h)].middle());
            if (best < 0)
                break;
            _selection = {h};
            attack(best);
        }
    }
    _selection = selection;
}

void MissionView::buildOrdered(size_t builder, const std::string &item,
                               const std::optional<std::pair<double, double>> &at,
                               const std::function<void(const std::string &)> &say) {
    if (builder >= _ships.size())
        return;
    // As the build menu offers it: on the builder's list, and not dark.
    const std::vector<std::string> items = buildListOf(_scene.units()[builder].odf, odfLoader());
    const auto it =
        std::find_if(items.begin(), items.end(), [&](const std::string &s) { return text::equalsIgnoreCase(s, item); });
    if (it == items.end()) {
        std::string list;
        for (const std::string &s : items)
            list += " " + s;
        say(item + " isn't on its list:" + list);
        return;
    }
    const int slot = int(it - items.begin()) + 1;
    const Hud::Unit menu = buildMenuOf(items, odfLoader(), ownedOdfs(), _techTree);
    if (std::none_of(menu.controls.begin(), menu.controls.end(),
                     [slot](const Hud::Unit::Button &b) { return b.slot == slot && b.enabled; })) {
        say(item + " can't be built yet");
        return;
    }
    if (_moves[builder]) {
        if (!at) {
            say("a ship builds at a place: build ITEM X Z");
            return;
        }
        const Footprint footprint = footprintOf(*it, {}, 0).value_or(Footprint{});
        const gfx::Vec3 site{float(at->first), _ships[builder].at[1], float(at->second)};
        if (!placeable(site, footprint, _slot)) {
            say("can't build there");
            return;
        }
        startSite(builder, site, *it, footprint);
        say("building " + *it);
        return;
    }
    if (!_resources || _queues[builder].size() >= kMostQueued) {
        say("its queue is full");
        return;
    }
    _queues[builder].push_back(orderOf(*it, odfLoader()));
    say("queued " + *it);
}

} // namespace reluva::storm3d
