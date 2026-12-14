// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Scenes page's inventory: an item in hand used on a hotspot or a
// character (0x41c050, Text\uselist.txt), and items combined
// (Text\combinelist.txt, 0x418cf0). See docs/engines/awe/games/motoe/systems/script.md.

#include "engines/awe/game/scene_page.h"

#include "common/fs.h"
#include "engines/awe/formats/tables.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace reluva::awe {

namespace {

std::string unquoted(std::string s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        s = s.substr(1, s.size() - 2);
    return s;
}

// "a, b, c": the names, lower case.
std::vector<std::string> names(const std::string &list) {
    std::vector<std::string> out;
    for (const Command &c : parseCommands(unquoted(list)))
        if (!c.words.empty())
            out.push_back(fs::toLower(c.words[0]));
    return out;
}

} // namespace

const Table &ScenePage::itemTable(const char *file) const {
    Table &t = _itemTables[file];
    if (t.headings.empty()) {
        std::vector<uint8_t> data;
        const InventoryRules rules = _ctx.game ? _ctx.game->inventory : InventoryRules{};
        if (!_ctx.files.read(std::string("text/") + file, data))
            t = rules.readCharacters && std::string_view(file) == rules.characters
                    ? rules.readCharacters(decodeText(data))
                    : parseTable(decodeText(data));
    }
    return t;
}

bool ScenePage::useItem(const std::string &item, const Ac2Record &target) {
    // In hand (state 3) while the target's scripts are looked at; what
    // matches runs as the inventory's scripts do (0x419f20).
    const std::string name = fs::toLower(item);
    if (_state.held != name) {
        if (!_state.itemAvailable(name))
            return false;
        holdItem(name);
    }
    auto release = [&](int to) {
        // The one in hand.
        if (GameState::Item *i = _state.findItem(name, {3}))
            i->state = to;
        _state.held.clear();
    };
    // The first of its conditional scripts whose condition has "use" in it
    // and holds (0x40e7e0 in use mode): the item is used up, unless the
    // script has "restore this".
    if (const Ac2Value *alternatives = target.field("listB"))
        for (const auto &[condition, run] : alternatives->pairs)
            if (fs::toLower(condition).find("use") != std::string::npos && testCondition(condition, _state)) {
                release(fs::toLower(run).find("restore this") != std::string::npos ? 2 : 4);
                logScript("use " + name + ": " + run);
                _scriptObject = &target;
                runFromInventory(run, false);
                return true;
            }
    // A character, Antoinette among them (NPCX or PCXX, 0x41c0bb): uselist's
    // row for the item and its model ("antoinette" in
    // ...\antoinette_model.gr2), if its condition holds (0x41c4b0).
    if (target.tag == "NPCX" || target.tag == "PCXX") {
        const InventoryRules rules = _ctx.game ? _ctx.game->inventory : InventoryRules{};
        const Table &t = itemTable(rules.characters);
        const std::string model = fs::toLower(target.text("file"));
        for (size_t r = 0; r < t.rows.size(); r++) {
            if (fs::toLower(unquoted(t.cell(r, 0))) != name || !isModel(model, fs::toLower(unquoted(t.cell(r, 1)))) ||
                !testCondition(unquoted(t.cell(r, 2)), _state))
                continue;
            release(4);
            logScript("use " + name + ": " + unquoted(t.cell(r, 3)));
            runFromInventory(unquoted(t.cell(r, 3)), false);
            return true;
        }
    }
    // Nothing for it: Antoinette says so, and the item stays in hand.
    logScript("use " + name + ": (can't)");
    runFromInventory(_ctx.game ? _ctx.game->inventory.cantUse : InventoryRules().cantUse, true);
    return false;
}

bool ScenePage::isModel(const std::string &model, const std::string &who) const {
    // The character's model by its name, or one it also goes by (And Then
    // There Were None's brentknit for brent: 0x4194f0).
    if (model.find(who + "_model") != std::string::npos)
        return true;
    for (const auto &[name, other] : _dialogue->rules().speakerElse)
        if (who == name && model.find(std::string(other) + "_model") != std::string::npos)
            return true;
    return false;
}

std::vector<std::vector<std::string>> ScenePage::examinable() const {
    return _overlay ? _overlay->examinable() : std::vector<std::vector<std::string>>{};
}

bool ScenePage::examineItems(const std::vector<std::string> &items) {
    if (!_overlay)
        return false;
    if (!_runner->idle())
        _runner->clear();
    releaseHeld();
    return _overlay->examine(items);
}

bool ScenePage::combineItems(const std::vector<std::string> &parts) {
    if (_overlay) {
        // The game's own inventory's way (And Then There Were None's tray).
        if (!_runner->idle())
            _runner->clear();
        releaseHeld();
        return _overlay->combine(parts);
    }
    // As the combine page does with the parts in its boxes (0x418a50).
    for (std::string &box : _ui.boxes)
        box.clear();
    for (size_t i = 0; i < parts.size() && i < 4; i++)
        _ui.boxes[i] = fs::toLower(parts[i]);
    return combine();
}

std::vector<std::vector<std::string>> ScenePage::combinations() {
    // Each row of combinelist.txt that can be combined now: its parts all
    // in the bag, its condition holding.
    std::vector<std::vector<std::string>> out;
    const Table &t = itemTable(_ctx.game ? _ctx.game->inventory.combinations : InventoryRules().combinations);
    for (size_t r = 0; r < t.rows.size(); r++) {
        const std::vector<std::string> want = names(t.cell(r, 0));
        if (want.size() < 2 || want.size() > 4 || std::atoi(unquoted(t.cell(r, 3)).c_str()) == 0 ||
            !testCondition(unquoted(t.cell(r, 4)), _state))
            continue;
        if (std::all_of(want.begin(), want.end(), [&](const std::string &p) { return _state.itemAvailable(p); }))
            out.push_back(want);
    }
    return out;
}

std::vector<std::string> ScenePage::decombinable() {
    // Each row's Result, in the bag, with Can Decombine and its condition
    // holding (0x418be0).
    std::vector<std::string> out;
    const Table &t = itemTable(_ctx.game ? _ctx.game->inventory.combinations : InventoryRules().combinations);
    for (size_t r = 0; r < t.rows.size(); r++) {
        const std::string result = fs::toLower(unquoted(t.cell(r, 1)));
        if (std::atoi(unquoted(t.cell(r, 2)).c_str()) != 0 && _state.itemAvailable(result) &&
            testCondition(unquoted(t.cell(r, 4)), _state) && std::find(out.begin(), out.end(), result) == out.end())
            out.push_back(result);
    }
    return out;
}

bool ScenePage::decombineItem(const std::string &item) {
    if (_overlay)
        return combineItems({item});
    for (std::string &box : _ui.boxes)
        box.clear();
    _ui.boxes[4] = fs::toLower(item);
    return combine();
}

std::vector<std::string> ScenePage::itemsFor(size_t i) {
    // The items its conditional scripts ask to be used on it ("use
    // waterglass"), or uselist.txt has for it, that Poirot has.
    std::vector<std::string> out;
    const std::vector<const Ac2Record *> objects = clickableObjects();
    if (i >= objects.size())
        return out;
    if (const Ac2Value *alternatives = objects[i]->field("listB"))
        for (const auto &[condition, run] : alternatives->pairs) {
            const std::string c = fs::toLower(condition);
            for (size_t at = c.find("use "); at != std::string::npos; at = c.find("use ", at + 4)) {
                if (at > 0 && std::isalpha(uint8_t(c[at - 1])))
                    continue;
                std::string item = c.substr(at + 4);
                item = item.substr(0, item.find_first_of(" ,|)"));
                if (_state.itemAvailable(item) && std::find(out.begin(), out.end(), item) == out.end())
                    out.push_back(item);
            }
        }
    if (objects[i]->tag == "NPCX" || objects[i]->tag == "PCXX") {
        const Table &t = itemTable(_ctx.game ? _ctx.game->inventory.characters : InventoryRules().characters);
        const std::string model = fs::toLower(objects[i]->text("file"));
        for (size_t r = 0; r < t.rows.size(); r++) {
            const std::string item = fs::toLower(unquoted(t.cell(r, 0)));
            if (isModel(model, fs::toLower(unquoted(t.cell(r, 1)))) && _state.itemAvailable(item) &&
                std::find(out.begin(), out.end(), item) == out.end())
                out.push_back(item);
        }
    }
    return out;
}

std::vector<std::string> ScenePage::usableItems(size_t i) {
    std::vector<std::string> out;
    const std::vector<const Ac2Record *> objects = clickableObjects();
    if (i >= objects.size())
        return out;
    for (const std::string &item : itemsFor(i))
        if (canUseOn(item, *objects[i]))
            out.push_back(item);
    return out;
}

bool ScenePage::useOn(const std::string &item, size_t i) {
    // The item picked up and clicked on the object.
    const std::vector<const Ac2Record *> objects = clickableObjects();
    if (i >= objects.size())
        return false;
    if (!_runner->idle())
        _runner->clear();
    releaseHeld();
    _runner->setFromCharacter(objects[i]->tag == "NPCX");
    if (objects[i]->tag == "NPCX")
        resumeAfter(*objects[i]);
    return useItem(item, *objects[i]);
}

} // namespace reluva::awe
