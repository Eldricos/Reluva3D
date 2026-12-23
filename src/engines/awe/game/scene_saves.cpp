// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Scenes page's saved games: the game's save format (savegame.h), its
// menus (Menu.InGame, Menu.Save, Menu.Load) and their save and load
// screens, quick saves, and restoring a save. See
// docs/engines/awe/games/motoe/systems/saves.md.

#include "common/save_replace.h"
#include "engines/awe/game/scene_page.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/awe/ui/dialogue_box.h"
#include "engines/awe/game/story.h"
#include "engines/awe/formats/tables.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>

namespace reluva::awe {

namespace {

bool readAll(const std::filesystem::path &file, std::vector<uint8_t> &out) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

bool writeAll(const std::filesystem::path &file, const std::vector<uint8_t> &data) {
    return replaceSaveFile(file, data);
}

// A slot's files.
std::string slotName(int slot) {
    return "slot" + std::to_string(slot);
}

} // namespace

std::vector<SavedGameInfo> ScenePage::localSaves(const GameTarget &target) {
    std::vector<SavedGameInfo> saves;
    const auto *game = findGame(target.gameId);
    if (!game || !game->playable || target.savePath.empty())
        return saves;
    const std::string extension = fs::toLower(game->saves.extension);
    namespace disk = std::filesystem;
    std::error_code ec;
    const auto folder = target.savePath / "Saved.Games";
    if (!disk::is_directory(disk::symlink_status(folder, ec)) || ec)
        return saves;
    for (disk::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const auto id = it->path().filename().string();
        const auto lower = fs::toLower(id);
        if (!lower.ends_with(extension))
            continue;
        const auto stem = lower.substr(0, lower.size() - extension.size());
        const bool slot = stem.starts_with("slot") && stem.size() > 4 && stem.size() <= 10 &&
                          std::all_of(stem.begin() + 4, stem.end(), [](char c) { return c >= '0' && c <= '9'; });
        if (!slot && stem != "quick" && (!game->saves.last || stem != game->saves.last))
            continue;
        std::error_code statusError;
        if (!disk::is_regular_file(it->symlink_status(statusError)) || statusError)
            continue;
        const auto size = it->file_size(statusError);
        if (statusError || size == 0 || size > 16 * 1024 * 1024)
            continue;
        std::vector<uint8_t> data;
        SaveGame save;
        if (!readAll(it->path(), data) || readSaveGame(data, save, game->saves.layout) || save.scene.empty() ||
            save.location.empty())
            continue;
        const auto time = it->last_write_time(statusError);
        if (statusError)
            continue;
        saves.push_back(
            {id, save.description.empty() ? id : save.description,
             std::chrono::duration_cast<std::chrono::seconds>((time - std::filesystem::file_time_type::clock::now()) +
                                                              std::chrono::system_clock::now().time_since_epoch())
                 .count()});
    }
    std::sort(saves.begin(), saves.end(), [](const auto &a, const auto &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.id < b.id;
    });
    return saves;
}

std::string ScenePage::saveExtension() const {
    return _ctx.game ? _ctx.game->saves.extension : ".ac2";
}

SaveLayout ScenePage::saveLayout() const {
    return _ctx.game ? _ctx.game->saves.layout : SaveLayout{};
}

std::filesystem::path ScenePage::savesFolder() const {
    // Reluva's own folder for the game, where the game's Saved.Games is
    // kept (the files are the game's: either can read the other's).
    return _ctx.savePath.empty() ? std::filesystem::path("Saved.Games") : _ctx.savePath / "Saved.Games";
}

std::string ScenePage::interfaceText(const std::string &tag) {
    if (_interfaceTexts.empty()) {
        std::vector<uint8_t> data;
        if (!_ctx.files.read("text/interface.txt", data) && decodeText(data).find('\t') == std::string::npos) {
            // And Then There Were None's: "tag=text" lines.
            const std::string text = decodeText(data);
            size_t at = 0;
            while (at < text.size()) {
                const size_t end = std::min(text.find('\n', at), text.size());
                std::string line = text.substr(at, end - at);
                at = end + 1;
                while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                    line.pop_back();
                if (const size_t eq = line.find('='); eq != std::string::npos)
                    _interfaceTexts[fs::toLower(line.substr(0, eq))] = line.substr(eq + 1);
            }
        } else if (!data.empty()) {
            const Table t = parseTable(decodeText(data));
            const int text = t.column("Text");
            const int translation = t.column("Translation");
            for (size_t r = 0; r < t.rows.size(); r++) {
                const std::string &tr = t.cell(r, translation);
                _interfaceTexts[fs::toLower(t.cell(r, 0))] = tr.empty() || tr == "0" ? t.cell(r, text) : tr;
            }
        }
        _interfaceTexts[""] = "";
    }
    const auto it = _interfaceTexts.find(fs::toLower(tag));
    return it == _interfaceTexts.end() ? tag : it->second;
}

SaveGame ScenePage::captureSave(const std::string &description) const {
    // 0x411230: what the game writes, from Reluva's state. Saved from a
    // menu, the game scene the menus return to is the one saved.
    SaveGame s;
    s.description = description;
    const std::time_t now = std::time(nullptr);
    if (const std::tm *tm = std::localtime(&now)) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%02d:%02d", tm->tm_hour, tm->tm_min);
        s.time = buf;
        std::snprintf(buf, sizeof buf, "%02d-%02d-%02d", tm->tm_mon + 1, tm->tm_mday, (tm->tm_year - 100) % 100);
        s.date = buf;
    }
    auto value = [&](const char *n) {
        const auto it = _state.values.find(n);
        return it == _state.values.end() ? 0 : it->second;
    };
    s.timeOfDay = value("time"), s.weather = value("weather"), s.moving = value("moving");
    // The scene: its path as the game writes it.
    const bool inMenu = inMenuScene();
    std::string path = inMenu ? _gameScene : savedPath();
    std::replace(path.begin(), path.end(), '/', '\\');
    s.scene = path;
    std::string file = fs::toLower(fileNameOf(path));
    {
        const std::string lower = fs::toLower(path);
        const size_t from = lower.find('\\') + 1;
        s.location = lower.substr(from, lower.find('\\', from) - from);
    }
    int major = 1;
    int minor = 1;
    if (parseActName(_state.act, major, minor, !_ctx.game || _ctx.game->flow.actLetters))
        s.actMajor = major, s.actMinor = minor;
    if (const ActRow *row = _story->row()) {
        s.act.preLoad = row->preLoad, s.act.location = row->location, s.act.postLoad = row->postLoad;
        s.act.completion = row->completion, s.act.event = row->event;
        s.act.completion2 = row->completion2, s.act.completion3 = row->completion3;
        s.act.music = "sound\\music\\" + row->music;
        s.act.weather = row->weather, s.act.timeOfDay = row->time, s.act.moving = row->moving;
    }
    // The player where it stands (or stood, saved from a menu); the
    // characters where they are, by scene and model, the scene's own in
    // the places they had if it was left before.
    NameList<SaveGame::Placement> npcs = _npcPositions;
    if (!inMenu) {
        for (const Character &c : _characters) {
            SaveGame::Placement p{{c.x, c.y, c.z}, {0, c.rotY, 0}};
            const std::string key = fileNameOf(path) + "|" + fileNameOf(c.name);
            if (c.player)
                s.player = p;
            else if (!c.record)
                continue;
            else if (const auto kept = npcs.find(key); kept != npcs.end())
                kept->second = p;
            else
                npcs.tryEmplace(key, p);
        }
    } else if (const auto kept = _positions.find(file); kept != _positions.end()) {
        s.player = SaveGame::Placement{{kept->second[0], 0, kept->second[1]}, {0, kept->second[2], 0}};
    }
    for (const auto &[key, p] : npcs) {
        const size_t bar = key.find('|');
        s.positions.push_back({key.substr(0, bar), key.substr(bar + 1), p});
    }
    for (const auto &[name, v] : _state.tags)
        s.tags.emplace_back(name, v);
    for (const auto &[name, v] : _state.timers)
        s.timers.emplace_back(name, v);
    s.clock = _state.clock;
    for (const auto &[name, v] : _state.texts)
        s.texts.emplace_back(name, v);
    for (const auto &[key, progress] : _state.talks) {
        // talkKey: "name|act|part|thread".
        SaveGame::Talk k;
        size_t a = key.find('|');
        size_t b = key.find('|', a + 1);
        size_t c = key.find('|', b + 1);
        k.name = key.substr(0, a);
        k.act = key.substr(a + 1, b - a - 1);
        k.part = std::atoi(key.c_str() + b + 1);
        k.thread = std::atoi(key.c_str() + c + 1);
        k.status = progress.status;
        k.nest = progress.nest;
        s.talks.push_back(std::move(k));
    }
    // Each item with its slot and page (0x41c730): passports at 0, 0,
    // fingerprint cards on page 0 in their row's slot.
    s.itemPage = _state.itemPage;
    const InventoryRules rules = _ctx.game ? _ctx.game->inventory : InventoryRules{};
    for (const GameState::Item &i : _state.items) {
        if (!rules.cards) {
            // The game's own numbers for the states (And Then There Were
            // None's: 0x412e9f), its pages of 12.
            s.items.push_back(
                {i.name, rules.saveStates[size_t(std::clamp(i.state, 0, 7))], i.slot, i.slot / rules.perPage});
            continue;
        }
        const int slot = i.state == 6 ? printRow(i.name) : i.state == 5 ? 0 : i.slot;
        s.items.push_back({i.name, i.state, slot, i.state == 5 || i.state == 6 ? 0 : slot / 16});
    }
    return s;
}

bool ScenePage::preload(const std::filesystem::path &file, bool fromGame) {
    // 0x411c60: nothing changes if the file can't be read.
    std::vector<uint8_t> data;
    if (fromGame ? bool(_ctx.files.read(file.generic_string(), data)) : !readAll(file, data)) {
        logScript("    (no saved game " + file.generic_string() + ")");
        return false;
    }
    return preloadData(data, file.generic_string());
}

bool ScenePage::preloadData(const std::vector<uint8_t> &data, const std::string &what) {
    auto save = std::make_unique<SaveGame>();
    if (Error e = readSaveGame(data, *save, saveLayout())) {
        logScript("    (" + what + ": " + e.message + ")");
        return false;
    }
    // The story state afresh (as "reset"), then the save's lists.
    _state.tags.clear();
    _state.texts.clear();
    _state.timers.clear();
    _state.items.clear();
    _state.talks.clear();
    _positions.clear();
    _npcPositions.clear();
    _keptCharacters.clear();
    _boxOpenedHere = false;
    for (const auto &[name, v] : save->tags)
        _state.tags[name] = v;
    for (const auto &[name, v] : save->timers)
        _state.timers.emplace_back(fs::toLower(name), v);
    _state.clock = save->clock;
    for (const auto &[name, v] : save->texts)
        _state.texts[name] = v;
    for (const SaveGame::Talk &k : save->talks)
        _state.talks.tryEmplace(talkKey(k.name, k.act, k.part, k.thread), TalkProgress{k.status, k.nest});
    _state.held.clear();
    const InventoryRules rules = _ctx.game ? _ctx.game->inventory : InventoryRules{};
    for (const SaveGame::Item &i : save->items) {
        if (!rules.cards) {
            // Back from the game's numbers; one in hand to the bag.
            int st = 4;
            for (int k = 7; k >= 1; k--)
                if (rules.saveStates[size_t(k)] == i.state)
                    st = k;
            addItem(_state, i.name, st == 3 ? 2 : st, i.slot);
            continue;
        }
        // Each as saved, in its slot (one in hand back in the bag).
        addItem(_state, i.name, i.state == 3 ? 2 : i.state, i.state == 5 || i.state == 6 ? -1 : i.slot);
    }
    _state.itemPage = std::max(0, save->itemPage);
    _state.fresh.clear();
    for (const SaveGame::Position &p : save->positions)
        _npcPositions.tryEmplace(p.scene + "|" + p.character, p.at);
    _restoring = std::move(save);
    logScript("  (saved game \"" + _restoring->description + "\": act " +
              actName(_restoring->actMajor, _restoring->actMinor) + ", " + fileNameOf(_restoring->scene) + ")");
    return true;
}

void ScenePage::finishRestore() {
    // 0x422da0: the saved globals, the saved scene at walk point -1 with
    // the player where it was.
    SaveGame &s = *_restoring;
    _state.values["time"] = s.timeOfDay;
    _state.values["weather"] = s.weather;
    _state.values["moving"] = s.moving;
    std::string scene = fs::toLower(fileNameOf(s.scene));
    if (s.player)
        _positions[scene] = {s.player->position[0], s.player->position[2], s.player->rotation[1]};
    _gameScene.clear();
    _previousMenu.clear();
    const std::string stem = scene.size() > 4 ? scene.substr(0, scene.size() - 4) : scene;
    // Its events don't run (it's still restoring as it's entered).
    changeScene(stem, -1);
    _restoring.reset();
    _dialogueAct = "-";
    loadDialogue();
    if (_resumeInProgress) {
        _resumeInProgress = false;
        if (!_error.empty() || _state.scene != scene)
            _resumeError = Error::fail("Could not restore saved scene: " + scene);
    }
}

namespace {

// A save's thumbnail, as the three games' D3DX shrink with its default
// filter (euts.exe 0x43642e, motoe.exe 0x43533e, ac.exe 0x42c02e passes
// -1), fitted to a screen of Evil Under the Sun and the save it made:
// each pixel weighs 6 by 6 of the frame's, 1 7 8 8 7 1 each way, one past
// its block of 4 on each side and wrapping round at the edges, then this
// ordered grid's dither, by the thumbnail's pixel. All but the values
// exactly on a level's edge come out the same; of those, the game's
// floats round a third of them down.
void shrinkForSave(const image::Image &from, image::Image &to) {
    static constexpr int kGrid[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    static constexpr int kTaps[6] = {1, 7, 8, 8, 7, 1};
    const bool byFour = from.w == 4 * to.w && from.h == 4 * to.h;
    for (int y = 0; y < to.h; y++)
        for (int x = 0; x < to.w; x++) {
            // Out of 1024 by the taps, or of 1024 by the pixels' mean
            // otherwise.
            int sum[3] = {};
            int weight = 1024;
            if (byFour) {
                for (int j = 0; j < 6; j++) {
                    const int v = (4 * y - 1 + j + from.h) % from.h;
                    for (int i = 0; i < 6; i++) {
                        const int u = (4 * x - 1 + i + from.w) % from.w;
                        for (int c = 0; c < 3; c++)
                            sum[c] += kTaps[j] * kTaps[i] * from.pixel(u, v)[c];
                    }
                }
            } else {
                const int x0 = x * from.w / to.w;
                const int x1 = std::max(x0 + 1, (x + 1) * from.w / to.w);
                const int y0 = y * from.h / to.h;
                const int y1 = std::max(y0 + 1, (y + 1) * from.h / to.h);
                for (int v = y0; v < y1; v++)
                    for (int u = x0; u < x1; u++)
                        for (int c = 0; c < 3; c++)
                            sum[c] += 1024 * from.pixel(u, v)[c];
                weight *= (x1 - x0) * (y1 - y0);
            }
            // The mean plus (15.5 - g) / 16, cut off.
            const int64_t dither = int64_t(weight) * (31 - 2 * kGrid[y % 4][x % 4]) / 32;
            for (int c = 0; c < 3; c++)
                to.pixel(x, y)[c] = uint8_t(std::min<int64_t>(255, (sum[c] + dither) / weight));
        }
}

} // namespace

bool ScenePage::inMenuScene() const {
    // Orient Express's menus are "menu.<name>"; And Then There Were None's
    // in Interface/Scenes.
    if (_state.scene.rfind("menu.", 0) == 0)
        return true;
    return !_names.empty() && fs::toLower(_names[size_t(_index)]).rfind("interface/scenes/", 0) == 0;
}

std::string ScenePage::savedPath() const {
    std::string path = _names.empty() ? std::string() : _names[size_t(_index)];
    std::replace(path.begin(), path.end(), '/', '\\');
    return path;
}

bool ScenePage::atMainMenu() const {
    return _location == (_ctx.game ? _ctx.game->flow.mainMenu : GameFlow().mainMenu);
}

void ScenePage::openMenu(const std::string &name) {
    // 0x423c00: from the game, the scene to come back to; from a menu, that
    // menu.
    const bool inMenu = inMenuScene();
    if (inMenu) {
        _previousMenu = _state.scene.substr(0, _state.scene.size() - 4);
    } else {
        _previousMenu.clear();
        if (!_names.empty())
            _gameScene = _names[size_t(_index)];
    }
    const std::string format = _ctx.game ? _ctx.game->flow.menu : GameFlow().menu;
    const size_t at = format.find("%s");
    changeScene(format.substr(0, at) + name + format.substr(at + 2), 1);
}

void ScenePage::previous(bool toScene) {
    // "previous scene": back to the game; "previous": to the menu before,
    // if any (0x40a5d9).
    if (!toScene && !_previousMenu.empty()) {
        const std::string menu = _previousMenu;
        _previousMenu.clear();
        changeScene(menu, 1);
        return;
    }
    if (_gameScene.empty())
        return;
    const std::string file = fs::toLower(fileNameOf(_gameScene));
    changeScene(file.substr(0, file.size() - 4), -1);
}

bool ScenePage::quickSave() {
    const SaveGame s = captureSave("");
    if (!writeAll(savesFolder() / ("quick" + saveExtension()), writeSaveGame(s, saveLayout())))
        return false;
    // 0x4168c0: the message for 1.5 s; its text, once set, stays.
    _messageTime = 1.5f;
    if (_message.empty())
        _message = interfaceText("ingamemenu2");
    logScript("  (" + _message + ": quick" + saveExtension() + ")");
    draw();
    return true;
}

void ScenePage::saveLast() {
    // "savelast" (ac.exe 0x40cdf9): saved as F2 saves (0x412e60), with
    // nothing shown; "lastgame" holds from then on.
    if (_ctx.game && _ctx.game->saves.last &&
        writeAll(savesFolder() / (std::string(_ctx.game->saves.last) + saveExtension()),
                 writeSaveGame(captureSave(""), saveLayout())))
        _state.values["lastgame"] = 1;
}

void ScenePage::drawMessage() {
    // 0x415511: the placard centred, its foot at y 766, the text in the
    // middle of it 2 pixels down, in the "location descriptions" font and
    // the "navigation text" colour (font 0, colour 3).
    const image::Image &placard = picture("interface/placard.tga");
    const int top = 766 - placard.h;
    if (placard.w)
        image::blitOver(_ctx.screen, placard, (frameW() - placard.w) / 2, top);
    const TextStyle *style = _ctx.fonts ? _ctx.fonts->style("location descriptions") : nullptr;
    if (!style || !style->font)
        return;
    const int w = style->width(_message);
    const int h = style->font->lineHeight(style->pixels);
    _ctx.fonts->draw(_ctx.screen, *style, (frameW() - w) / 2, (placard.h - h) / 2 + top + 2, _message,
                     _ctx.fonts->colour("navigation text", {230, 170, 75}));
}

bool ScenePage::gameKey(uint32_t key, bool ctrl) {
    // 0x4164e0. Escape and Enter first press the hotspot that has them
    // for its key (0x436110): the menus' Resume, OK and Cancel (the
    // options screen's OK has VK_ENTER, which matches nothing, so Enter
    // does nothing there). In the save or load screen the rest are the
    // typed name.
    const bool inMenu = inMenuScene();
    if (hotspotKey(key))
        return true;
    if (_optionsMenu)
        return true;
    if (_slots) {
        slotKey(key);
        draw();
        return true;
    }
    if (developerKey(key, ctrl))
        return true;
    // The rest wait for a conversation to end (euts.exe 0x419531 ->
    // 0x43e6b0, motoe.exe 0x416654): Escape opens no menu over it, whose
    // script would end the one that started the talk.
    if (_dialogue->active() && (!_ctx.game || _ctx.game->flow.keysWaitForTalk))
        return true;
    // And Then There Were None's wait for the game to be idle, as for a
    // click (its test 0x416a80): none in an act's title, a fade or a
    // locked script, whose end a menu's script would take.
    if (_ctx.game && _ctx.game->flow.keysWhenIdle) {
        if (_dialogue->active()) {
            if (key == key::kEscape) {
                _dialogue->escape();
                return true;
            }
        } else if (!canAct()) {
            return true;
        }
    }
    bool escaped = false;
    if (key == key::kEscape) {
        if (atMainMenu()) {
            _runner->run("yesno quit2 0");
        } else if (inMenu) {
            // A menu without a hotspot for it: back to the game.
            _runner->run("fade out, previous scene, fade in");
        } else {
            key = 'p';
            escaped = true;
        }
    }
    // Escape's in-game menu comes before the Ctrl test; I, F2 and F3
    // skip it (euts.exe 0x4196ae).
    const bool letters =
        (!_ctx.game || _ctx.game->flow.letterKeys) && !(ctrl && _ctx.game && _ctx.game->flow.lettersWithoutCtrl);
    if (((key == 'p' && (letters || escaped)) || (letters && (key == 's' || key == 'l'))) && !inMenu && !atMainMenu() &&
        _location.find("menu") == std::string::npos) {
        // 0x417080: the item in hand put back, the view kept for a
        // thumbnail, then the menu. And Then There Were None's also puts
        // its close-up away (0x416fa3).
        releaseHeld();
        endFresh();
        if (_overlay)
            _overlay->dismiss(false);
        if (_renderer)
            _grabDue = true;
        else
            _grab = image::Image{frameW(), frameH(), _ctx.screen.pixels};
        _runner->clear();
        for (Character &c : _characters)
            if (c.player)
                c.path.clear();
        // Evil Under the Sun's puts its drop-down up first (0x419fcf).
        _runner->run(std::string(dropDown() ? "fade out, topmenu hide, menu " : "fade out, menu ") +
                     (key == 'p'   ? "ingame"
                      : key == 's' ? "save"
                                   : "load") +
                     ", fade in");
        return true;
    }
    if (key == key::kF1 + 1) {
        // F2: a quick save, out of the menus.
        if (!atMainMenu() && !inMenu)
            quickSave();
        return true;
    }
    if (key == key::kF1 + 2) {
        // F3: the quick save, loaded, out of the menus (euts.exe 0x4197f0,
        // after the menu tests at 0x419669; Orient Express's 0x4167b7).
        if (!atMainMenu() && !inMenu && _location.find("menu") == std::string::npos &&
            std::filesystem::exists(savesFolder() / ("quick" + saveExtension()))) {
            _runner->clear();
            _runner->run("fade out, preload quick, load, fade in");
        }
        return true;
    }
    return key == key::kEscape;
}

// The save and load screens.

void ScenePage::openSlots(bool save) {
    _slots = std::make_unique<SlotMenu>();
    SlotMenu &m = *_slots;
    m.save = save;
    // Slots run from 0 with no gaps.
    while (std::filesystem::exists(savesFolder() / (slotName(m.count) + saveExtension())))
        m.count++;
    // Save: on a new slot; load: on the newest.
    const int at = save ? m.count : std::max(0, m.count - 1);
    m.page = at - at % 3;
    m.row = at % 3;
    refreshSlots();
}

void ScenePage::refreshSlots() {
    SlotMenu &m = *_slots;
    for (int r = 0; r < 3; r++) {
        SlotMenu::Row &row = m.rows[r];
        row = SlotMenu::Row();
        const int slot = m.page + r;
        std::vector<uint8_t> data;
        if (slot < m.count && readAll(savesFolder() / (slotName(slot) + saveExtension()), data) &&
            !readSaveHeader(data, row.description, row.date, row.time, saveLayout())) {
            row.exists = true;
            std::vector<uint8_t> bmp;
            if (readAll(savesFolder() / (slotName(slot) + ".bmp"), bmp))
                image::decode(bmp, row.thumbnail);
        }
    }
    // The name: the picked slot's, or none for a new one.
    if (m.save)
        m.name = m.rows[m.row].exists ? m.rows[m.row].description : std::string();
}

bool ScenePage::slotCondition(const std::string &word) const {
    // 0x435290 save, 0x424a50 load.
    if (!_slots)
        return false;
    const SlotMenu &m = *_slots;
    const int last = m.save ? m.count : m.count - 1;
    if (!m.save && m.count == 0)
        return false;
    if (word == "up")
        return m.page > 0;
    if (word == "down")
        return m.page + 2 < last;
    return !m.save; // load: "action load"
}

void ScenePage::slotAction(const std::string &word, const std::string &second) {
    SlotMenu &m = *_slots;
    const int last = m.save ? m.count : m.count - 1;
    if (word == "up" && m.page > 0) {
        m.page -= 3, m.row = 2;
        m.sinceClick = 0; // a click soon after a scroll is a double one (0x4258f0)
    } else if (word == "down") {
        m.page += 3;
        m.sinceClick = 0;
        m.row = 0;
        if (m.page < last) {
            m.row = 1;
            if (m.page + 1 < last)
                m.row = 2;
        }
    } else if (word == "save" && m.save) {
        const int slot = std::min(m.page + m.row, m.count);
        const std::filesystem::path file = savesFolder() / (slotName(slot) + saveExtension());
        if (second != "confirmed" && std::filesystem::exists(file)) {
            // Over an old one: "Overwrite?", the rest of OK's script dropped.
            _runner->clear();
            _yesNo = std::make_unique<YesNo>();
            _yesNo->text = interfaceText("over");
            _yesNo->kind = 2;
            return;
        }
        if (!writeAll(file, writeSaveGame(captureSave(m.name), saveLayout()))) {
            logScript("  (save failed: " + slotName(slot) + ")");
            return;
        }
        if (_grab.w > 0) {
            // The thumbnail: the view as the menu was opened, shrunk.
            image::Image t;
            t.w = slotLayout().thumbnailSize[0], t.h = slotLayout().thumbnailSize[1];
            t.rgba.resize(size_t(t.w) * t.h * 4);
            shrinkForSave(_grab, t);
            writeAll(savesFolder() / (slotName(slot) + ".bmp"), encodeBmp24(t.w, t.h, t.rgba));
        }
        logScript("  (saved " + slotName(slot) + ": \"" + m.name + "\")");
        return;
    } else if (word == "load" && !m.save) {
        preload(savesFolder() / (slotName(m.page + m.row) + saveExtension()), false);
        return;
    } else {
        return;
    }
    refreshSlots();
}

bool ScenePage::slotClick(int x, int y) {
    SlotMenu &m = *_slots;
    for (int r = 0; r < 3; r++) {
        const SlotLayout l = slotLayout();
        if (x < l.left || x >= l.right || y < l.rows[size_t(r)] || y >= l.rows[size_t(r)] + l.height)
            continue;
        const int slot = m.page + r;
        if (m.save ? slot > m.count : slot >= m.count)
            return true;
        if (r == m.row && m.sinceClick < 0.33f) {
            // A double click is OK: the picked row clicked within a third
            // of a second of the last click, the screen opening or a
            // scroll (0x4258f0).
            gameKey(key::kReturn);
            return true;
        }
        if (r != m.row) {
            m.row = r;
            if (m.save)
                m.name = m.rows[r].exists ? m.rows[r].description : std::string();
        }
        m.sinceClick = 0;
        draw();
        return true;
    }
    return false;
}

void ScenePage::slotKey(uint32_t key) {
    // 0x434ee0 (euts.exe 0x435fd0): A-Z (as capitals), digits from
    // either row and space, up to 31 and 125 pixels; Backspace or Delete
    // take the last off.
    SlotMenu &m = *_slots;
    if (!m.save)
        return;
    if (key == key::kBackspace || key == key::kDelete) {
        if (!m.name.empty())
            m.name.pop_back();
        return;
    }
    char c = 0;
    if (key < 128 && std::isalpha(int(key)))
        c = char(std::toupper(int(key)));
    else if (key < 128 && (std::isdigit(int(key)) || key == ' '))
        c = char(key);
    else if (key >= key::kKp0 && key < key::kKp0 + 10)
        c = char('0' + (key - key::kKp0)); // 0x436053
    if (!c || m.name.size() >= 31)
        return;
    m.name += c;
    const TextStyle *style = _ctx.fonts ? _ctx.fonts->style("save, load, and options screens") : nullptr;
    if (style && style->font && style->width(m.name) > 125)
        m.name.pop_back();
}

SlotLayout ScenePage::slotLayout() const {
    return _ctx.game ? _ctx.game->saves.screen : SlotLayout{};
}

void ScenePage::drawSlots() {
    // 0x434b90, 0x4245e0 (the rows' tops at 0x490b98): three rows: the thumbnail (dimmed unless picked),
    // the name in the middle, the date and time at the foot; where, the
    // game's (SlotLayout).
    const SlotMenu &m = *_slots;
    const SlotLayout l = slotLayout();
    const TextStyle *style = _ctx.fonts ? _ctx.fonts->style(l.font) : nullptr;
    const Color picked = l.picked ? dialogueColour(l.picked)
                         : _ctx.fonts
                             ? _ctx.fonts->colour("save, load, and options selected (argb format)", {255, 220, 130})
                             : Color{255, 220, 130};
    const Color other = l.other      ? dialogueColour(l.other)
                        : _ctx.fonts ? _ctx.fonts->colour("save, load, and options grayed out", {230, 170, 75})
                                     : Color{230, 170, 75};
    for (int r = 0; r < 3; r++) {
        const SlotMenu::Row &row = m.rows[r];
        const int top = l.rows[size_t(r)];
        const bool on = r == m.row;
        if (row.thumbnail.w) {
            image::Image t = row.thumbnail;
            if (!on)
                for (size_t i = 3; i < t.rgba.size(); i += 4)
                    t.rgba[i] = 92;
            image::blitOver(_ctx.screen, t, l.thumbnail, top + 1);
        }
        if (!style || !style->font)
            continue;
        const int h = style->font->lineHeight(style->pixels);
        std::string main;
        Color colour = other;
        if (m.save && on) {
            main = m.name;
            colour = picked;
        } else if (!row.exists && m.page + r >= m.count) {
            // Past the saves (euts.exe 0x435de8, motoe.exe 0x434cf4); a
            // save among them that can't be read shows no name.
            main = l.empty ? l.empty : interfaceText("empty");
        } else {
            main = row.description;
            colour = on && !m.save ? picked : other;
        }
        const int w = style->width(main);
        _ctx.fonts->draw(_ctx.screen, *style, l.name - w / 2, top + (l.height - h) / 2, main, colour);
        // The caret just after the name, while the blink has it on
        // (0x434c91).
        if (m.save && on && _caretOn)
            _ctx.fonts->draw(_ctx.screen, *style, l.name + w - w / 2, top + (l.height - h) / 2, "|", colour);
        if (row.exists) {
            _ctx.fonts->draw(_ctx.screen, *style, l.date, top + l.height - h, row.date, on ? picked : other);
            _ctx.fonts->draw(_ctx.screen, *style, l.timeEnd - style->width(row.time), top + l.height - h, row.time,
                             on ? picked : other);
        }
    }
    // The glow on the picked row, last, over its thumbnail and text
    // (euts.exe 0x435fbc, 0x425d61).
    if (m.save || m.count > 0) {
        const image::Image &glow = picture(m.save ? l.glowSave : l.glowLoad);
        if (glow.w)
            image::blitOver(_ctx.screen, glow, l.left, l.rows[size_t(m.row)]);
    }
}

YesNoLayout ScenePage::yesNoLayout() const {
    return _ctx.game ? _ctx.game->yesNo : YesNoLayout{};
}

void ScenePage::drawYesNo() {
    // interface\mainmenuwin.tga centred on the screen; the question
    // centred across above Yes and No, which are in the highlighted colour
    // when the mouse is over them; where, the game's (YesNoLayout). The
    // code's box has OK and Cancel lower, and between them and the
    // question what's typed, centred, the caret blinking after it.
    const image::Image &box = picture("interface/mainmenuwin.tga");
    if (box.w)
        image::blitOver(_ctx.screen, box, (frameW() - box.w) / 2, (frameH() - box.h) / 2);
    const YesNoLayout l = yesNoLayout();
    const TextStyle *style = _ctx.fonts->style(l.font);
    if (!style || !style->font)
        return;
    const Color plain = l.plain ? dialogueColour(l.plain) : _ctx.fonts->colour("popup menu text", {255, 230, 230});
    const Color lit =
        l.lit ? dialogueColour(l.lit) : _ctx.fonts->colour("highlighted popup menu text", {255, 255, 255});
    const int lineH = style->font->lineHeight(style->pixels);
    const int qw = style->width(_yesNo->text);
    _ctx.fonts->draw(_ctx.screen, *style, (frameW() - qw) / 2, l.questionFoot - lineH, _yesNo->text, plain);
    const bool code = _yesNo->kind == 3;
    if (code) {
        const int y = (frameH() - lineH) / 2;
        const int tw = style->width(_yesNo->typed);
        if (!_yesNo->typed.empty())
            _ctx.fonts->draw(_ctx.screen, *style, (frameW() - tw) / 2, y, _yesNo->typed, plain);
        const image::Image &caret = picture("elements/interface/menus/cutouts/caret.tga");
        if (_caretOn && caret.w)
            image::blitOver(_ctx.screen, caret,
                            _yesNo->typed.empty() ? frameW() / 2 - caret.w / 2 : (frameW() - tw) / 2 + tw, y);
    }
    const std::string words[2] = {interfaceText(code ? "ok" : "yes"), interfaceText(code ? "cancel" : "no")};
    for (int i = 0; i < 2; i++)
        _yesNo->w[i] = style->width(words[i]), _yesNo->h[i] = lineH;
    const int m = std::max(_yesNo->w[0], _yesNo->w[1]);
    _yesNo->x[0] = (m - _yesNo->w[0]) / 2 - m + l.yesEnd;
    _yesNo->x[1] = (m - _yesNo->w[1]) / 2 + l.noStart;
    _yesNo->drawn = true;
    const int x[2] = {code ? (m - _yesNo->w[0]) / 2 - m + l.okEnd : _yesNo->x[0],
                      code ? (m - _yesNo->w[1]) / 2 + l.cancelStart : _yesNo->x[1]};
    for (int i = 0; i < 2; i++)
        _ctx.fonts->draw(_ctx.screen, *style, x[i], code ? l.codeRow : l.row, words[i],
                         _yesNo->highlighted == i ? lit : plain);
}

int ScenePage::yesNoAt(int x, int y) const {
    // Each word's own box, edges included, from the row's top.
    if (!_yesNo || !_yesNo->drawn)
        return -1;
    const int row = _yesNo->kind == 3 ? yesNoLayout().codeRow : yesNoLayout().row;
    for (int i = 0; i < 2; i++)
        if (x >= _yesNo->x[i] && x <= _yesNo->x[i] + _yesNo->w[i] && y >= row && y <= row + _yesNo->h[i])
            return i;
    return -1;
}

void ScenePage::yesNoKey(uint32_t key) {
    // Escape, or No's first letter, puts the box away; Enter, or Yes's,
    // answers it with the click. The code's box takes letters, digits and
    // spaces, up to 31 and 225 pixels, and Backspace and Delete take the
    // last off (motoe.exe 0x432790, euts.exe 0x4341b0).
    const YesNoLayout l = yesNoLayout();
    const bool code = _yesNo->kind == 3;
    const auto initial = [&](const char *tag) {
        const std::string w = interfaceText(tag);
        return l.initials && !code && !w.empty() && key < 128 &&
               std::tolower(int(key)) == std::tolower(static_cast<unsigned char>(w[0]));
    };
    if (key == key::kEscape || initial("no"))
        return answer(false);
    if (key == key::kReturn || initial("yes")) {
        playSound(l.click);
        return answer(true);
    }
    if (!code)
        return;
    std::string &typed = _yesNo->typed;
    if (key == key::kBackspace || key == key::kDelete) {
        if (!typed.empty())
            typed.pop_back();
    } else if (typed.size() < 31 && key < 128 && (std::isalnum(int(key)) || key == key::kSpace)) {
        // Typed as the key's code: capitals.
        typed += char(std::toupper(int(key)));
        const TextStyle *style = _ctx.fonts ? _ctx.fonts->style(l.font) : nullptr;
        if (style && style->width(typed) > 225)
            typed.pop_back();
    }
    draw();
}

void ScenePage::answer(bool yes) {
    // 0 quits the program, 1 the game (the game's script), 2 overwrites the
    // save, 3 checks the code (motoe.exe 0x432cb1, ac.exe 0x42a910).
    const int kind = _yesNo->kind;
    const std::string typed = _yesNo->typed;
    _yesNo.reset();
    draw();
    if (!yes)
        return;
    if (kind == 3) {
        // The developers' code, in any case (euts.exe 0x434725). Then the
        // scene's objects are tested again, as "update" does (0x437370,
        // motoe.exe 0x436280), so what "master" shows is shown at once.
        const char *code = _ctx.game ? _ctx.game->developer.code : nullptr;
        if (code && fs::toLower(typed) == code) {
            _developer.on = true;
            _state.values["master"] = 0;
            retestObjects();
            draw();
        }
        return;
    }
    _runner->clear();
    if (kind == 0)
        _runner->run("fade out, quit");
    else if (kind == 1)
        _runner->run(yesNoLayout().toMenu);
    else
        _runner->run("action save confirmed, fade out, previous, fade in");
}

} // namespace reluva::awe
