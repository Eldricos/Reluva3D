// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Scenes page driven by a tool instead of a player (reluva-tool
// awe game-run): a game started at an act or a developer's save, moved on by a
// player who only waits, skips the movies and takes the first choice, and
// the scene's hotspots tried one by one. What it logs is how the acts are
// checked; see docs/engines/awe/games/motoe/systems/acts.md.

#include "engines/awe/game/scene_page.h"

#include "common/fs.h"
#include "engines/awe/formats/savegame.h"
#include "engines/awe/game/story.h"

#include <algorithm>
#include <utility>

namespace reluva::awe {

void ScenePage::startAt(const std::string &where) {
    // As a new game, but straight to the act ("act 04a" as 03A's Event
    // has it) or the save ("preload slot7, load, fade in" as the load screen does).
    // "new": a new game as the program starts one, at the main menu;
    // "save:slot0" a player's save, as the load screen loads it.
    newGame();
    _autoChoices.clear();
    const std::string w = fs::toLower(where);
    if (w == "new")
        return;
    _runner->clear();
    if (w.rfind("save:", 0) == 0) {
        preload(savesFolder() / (w.substr(5) + saveExtension()), false);
        _runner->run("load, fade in");
    } else if (w.rfind("slot", 0) == 0)
        _runner->run("preload " + w + ", load, fade in");
    else
        _runner->run("act " + w);
}

std::string ScenePage::autoplay() {
    if (_overlay)
        _overlay->dismiss(true);
    if (_yesNo) {
        _yesNo.reset();
        return "yes/no box closed";
    }
    if (_movie) {
        const std::string name = _movieName;
        if (const bink::Movie *m = _movie->movie(); m && _movie->fps() > 0)
            _skippedMovieSeconds += (double(m->frameCount()) - double(_movie->next())) / _movie->fps();
        endMovie();
        return "movie " + name + " skipped";
    }
    if (_dialogue->active()) {
        if (_dialogue->choosing() && _dialogue->ready()) {
            // The tool's pick, else the first choice taken least often so
            // far: the first, unless it's offered again and again (a wrong
            // answer that can be tried once more), so every one is tried in
            // turn.
            const int n = int(_dialogue->choices().size());
            int pick = -1;
            if (chooser) {
                std::vector<std::string> texts;
                for (const DialogueManager::Choice &c : _dialogue->choices())
                    texts.push_back(c.text);
                pick = chooser(texts);
                if (pick >= n)
                    pick = -1;
            }
            const bool picked = pick >= 0;
            for (int i = 0; i < n && !picked; i++)
                if (pick < 0 || _autoChoices[_dialogue->choices()[size_t(i)].text] <
                                    _autoChoices[_dialogue->choices()[size_t(pick)].text])
                    pick = i;
            if (pick < 0)
                return {};
            const std::string text = _dialogue->choices()[size_t(pick)].text;
            if (!_dialogue->choose(pick))
                return {};
            _autoChoices[text]++;
            return "choice " + std::to_string(pick + 1) + " of " + std::to_string(n) + ": " + text;
        }
        if (cutLines)
            _dialogue->choose(-1); // the line cut short, once it can be
    }
    return {};
}

ScenePage::GameStatus ScenePage::status() const {
    GameStatus s;
    s.scene = _state.scene;
    s.act = _state.act;
    s.idle = _runner->idle();
    s.event = _runner->current();
    s.talking = _dialogue->active();
    s.movie = _movie != nullptr;
    s.loading = _load.state != 0 || _story->loading();
    s.puzzle = puzzleActive() || _slots || _optionsMenu;
    s.fading = _fade != _fadeTarget;
    return s;
}

std::vector<const Ac2Record *> ScenePage::clickableObjects() const {
    // The hotspots, characters and pictures (items lying about: And Then
    // There Were None's are ITEMs; Evil Under the Sun's Arlena floating
    // off the beach is a BINK) a player could click now, in the
    // scene's order: shown, with something to run, and an outline or a
    // rectangle the pick can find; and Antoinette, whom items can be used
    // on (uselist.txt).
    std::vector<const Ac2Record *> out;
    for (const Ac2Record *o : _scene.objects()) {
        const bool picture = o->tag == "2DOB" || o->tag == "ITEM" || o->tag == "BINK";
        if ((o->tag != "SPOT" && o->tag != "NPCX" && o->tag != "PCXX" && !picture) || !objectShown(*o))
            continue;
        if (!scripted(*o) && o->tag != "PCXX")
            continue;
        const Ac2Value *outline = o->field("listD");
        int l;
        int t;
        int r;
        int b;
        if (picture && !(outline && outline->numbers.size() >= 3) && !objectRect(*o, l, t, r, b))
            continue;
        out.push_back(o);
    }
    return out;
}

std::vector<std::string> ScenePage::clickables() const {
    // Their names, or their pictures' or models' files.
    std::vector<std::string> out;
    for (const Ac2Record *o : clickableObjects()) {
        const Ac2Record *hot = o->part("HOTS");
        std::string name = !o->text("name").empty() ? o->text("name") : hot ? hot->text("name") : "";
        if (name.empty() && !o->text("file").empty())
            name = fs::toLower(fileNameOf(o->text("file")));
        if (name.empty())
            name = o->tag + "@" + std::to_string(o->i("left")) + "," + std::to_string(o->i("top"));
        out.push_back(name);
    }
    return out;
}

bool ScenePage::scripted(const Ac2Record &o) {
    const Ac2Value *alternatives = o.field("listB");
    return !o.text("script").empty() || (alternatives && !alternatives->pairs.empty());
}

bool ScenePage::clickRuns(size_t i) const {
    const std::vector<const Ac2Record *> objects = clickableObjects();
    return i < objects.size() && scripted(*objects[i]);
}

bool ScenePage::pointFor(size_t i, int &x, int &y) const {
    const std::vector<const Ac2Record *> objects = clickableObjects();
    if (i >= objects.size())
        return false;
    const Ac2Record *target = objects[i];
    // Where the game's mouse can be (handleEvent: x to 1004, y to 748, or
    // 758 in a conversation).
    const int maxX = 1004;
    const int maxY = _dialogue->active() ? 758 : 748;
    auto scan = [&](int left, int top, int right, int bottom, int step) {
        for (int sy = std::max(top, 0); sy < std::min(bottom, maxY + 1); sy += step)
            for (int sx = std::max(left, 0); sx < std::min(right, maxX + 1); sx += step)
                if (pickAllowed(sx, sy) && !(_overlay && _overlay->covers(sx, sy)) && pickAt(sx, sy) == target) {
                    x = sx, y = sy;
                    return true;
                }
        return false;
    };
    // Only its own rectangle or outline can be hit (0x40ef70); a
    // character without either by its bones, about where it stands.
    // (The outline when it has one: 0x40efa9.)
    int l;
    int t;
    int r;
    int b;
    if (const Ac2Value *outline = target->field("listD"); outline && outline->numbers.size() >= 3) {
        l = frameW(), t = frameH(), r = 0, b = 0;
        for (const auto &[ux, uy] : outline->numbers) {
            const int px = int32_t(ux);
            const int py = int32_t(uy);
            l = std::min(l, px), r = std::max(r, px), t = std::min(t, py), b = std::max(b, py);
        }
        return scan(l, t, r + 1, b + 1, 2);
    }
    if (objectRect(*target, l, t, r, b))
        return scan(l, t, r + 1, b + 1, 2);
    if (target->tag != "NPCX" && target->tag != "PCXX")
        return false;
    for (const Character &c : _characters)
        if (c.record == target)
            if (const Ac2Record *camr = _scene.camera()) {
                const float feet[3] = {c.x, c.y, c.z};
                float fx;
                float fy;
                if (SceneCamera::fromRecord(*camr).project(feet, frameW(), frameH(), fx, fy) &&
                    scan(int(fx) - 200, int(fy) - 500, int(fx) + 200, int(fy) + 20, 2))
                    return true;
            }
    return scan(0, 0, frameW(), frameH(), 4);
}

bool ScenePage::pointFor(size_t i, int &x, int &y, const std::string &holding) {
    // Only what the pick sees of the hand (itemInHand), and put back.
    const std::string was = std::exchange(_state.held, holding);
    const bool found = std::as_const(*this).pointFor(i, x, y);
    _state.held = was;
    return found;
}

bool ScenePage::click(size_t i) {
    _frame++;
    const std::vector<const Ac2Record *> objects = clickableObjects();
    if (i >= objects.size())
        return false;
    if (!_runner->idle())
        _runner->clear();
    releaseHeld(); // a click with nothing in hand
    _runner->setFromCharacter(objects[i]->tag == "NPCX");
    if (objects[i]->tag == "NPCX")
        resumeAfter(*objects[i]);
    runScript(*objects[i]);
    return true;
}

std::vector<uint8_t> ScenePage::saveToMemory(const std::string &name) const {
    return writeSaveGame(captureSave(name), saveLayout());
}

bool ScenePage::loadFromMemory(const std::vector<uint8_t> &data) {
    // As the load screen loads a save: "preload", then "load, fade in";
    // from the load screen, so it's the menu that's left, not the game's
    // scene (whose "met them here" tags would go to 2: 0x423daa).
    newGame();
    const GameFlow flow = _ctx.game ? _ctx.game->flow : GameFlow();
    const std::string format = flow.menu;
    const size_t at = format.find("%s");
    const std::string file = "/" + format.substr(0, at) + "load" + format.substr(at + 2) + flow.scenes;
    for (size_t i = 0; i < _names.size(); i++) {
        const std::string n = fs::toLower(_names[i]);
        if (n.size() >= file.size() && n.compare(n.size() - file.size(), file.size(), file) == 0)
            _index = int(i);
    }
    _runner->clear();
    _autoChoices.clear();
    // Nor are the scene's characters left: the load screen's scene went
    // in their place, and their routines would otherwise run on into the
    // loaded game (the beach gull's "tag nogull01").
    _characters.clear();
    if (!preloadData(data, "the save in memory"))
        return false;
    _runner->run("load, fade in");
    return true;
}

std::vector<std::string> ScenePage::flippableItems() {
    // The examine page's eye (0x41a860): an item with a back to look at
    // and an Examine Event for it; Evil Under the Sun's magnifier, an
    // Examine Event that canMagnify lets run with no back too (the birding
    // book's).
    std::vector<std::string> out;
    const std::string examined = _ui.examined;
    const bool back = _ui.back;
    for (const std::string &item : bagItems()) {
        if (itemInfo(item).event.size() <= 1)
            continue;
        _ui.examined = item;
        _ui.back = false;
        if (windows() ? canMagnify() : !itemPicture(item, "ex2").empty())
            out.push_back(item);
    }
    _ui.examined = examined;
    _ui.back = back;
    return out;
}

bool ScenePage::flipItem(const std::string &item) {
    const std::vector<std::string> items = flippableItems();
    if (std::find(items.begin(), items.end(), item) == items.end())
        return false;
    if (!_runner->idle())
        _runner->clear();
    releaseHeld();
    _ui.examined = item;
    _ui.back = true;
    playSound("discovery");
    runFromInventory(itemInfo(item).event, true);
    return true;
}

std::vector<int> ScenePage::travelCars() {
    // The bar's cars (0x4177f0) a click would go to now: allowed, and not
    // the one Poirot is in. Evil Under the Sun's drop-down instead: the
    // portrait (slot 1), to the flat and back, and the stopwatch (slot 4)
    // where it would time a walk; its windows are the tools' own actions.
    std::vector<int> out;
    if (!interfaceOn() || _overlay)
        return out;
    if (dropDown()) {
        if (dropSlotOn(1))
            out.push_back(1);
        if (dropSlotOn(4) && _ctx.game->stopwatch &&
            _ctx.game->stopwatch(_state, _state.scene).find("gen_timing") != std::string::npos)
            out.push_back(4);
        return out;
    }
    for (int car = 1; car <= 5; car++)
        if (carOn(car) && !inCar(car))
            out.push_back(car);
    return out;
}

bool ScenePage::travel(int car) {
    const std::vector<int> cars = travelCars();
    if (std::find(cars.begin(), cars.end(), car) == cars.end())
        return false;
    if (!_runner->idle())
        _runner->clear();
    releaseHeld();
    if (dropDown())
        dropClick(car);
    else
        _runner->run("fade out, scene " + carScene(car) + " 0, fade in");
    return true;
}

std::vector<std::pair<std::string, std::string>> ScenePage::matchingPrints() {
    std::vector<std::pair<std::string, std::string>> out;
    for (const GameState::Item &card : _state.items)
        if (const std::string &b = card.name; card.state == 6 && printRow(b) == 1) {
            const std::string a = fs::toLower(itemInfo(b).flipped);
            if (_state.itemState(a) == 6 && printRow(a) == 0 && !_state.tags.count(a + "=" + b))
                out.emplace_back(a, b);
        }
    return out;
}

bool ScenePage::comparePrintCards(const std::string &person, const std::string &thing) {
    // Each row's card shown (0x41e2e0 compares the two shown), then the
    // magnifier.
    std::vector<std::string> rows[2];
    for (const GameState::Item &i : _state.items)
        if (i.state == 6)
            rows[printRow(i.name)].push_back(i.name);
    const auto a = std::find(rows[0].begin(), rows[0].end(), person);
    const auto b = std::find(rows[1].begin(), rows[1].end(), thing);
    if (a == rows[0].end() || b == rows[1].end())
        return false;
    if (!_runner->idle())
        _runner->clear();
    releaseHeld();
    _ui.printAt[0] = int(a - rows[0].begin());
    _ui.printAt[1] = int(b - rows[1].begin());
    comparePrints();
    return true;
}

} // namespace reluva::awe
