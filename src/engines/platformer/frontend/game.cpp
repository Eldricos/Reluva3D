// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/frontend/game.h"

#include "common/fs.h"
#include "common/log.h"
#include "common/text.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "graphics/font.h"

#include <algorithm>
#include <cctype>
#include <ctime>

namespace reluva::platformer {

namespace {

enum MenuId {
    kNewGame = 1,
    kResume,
    kLoad,
    kSave,
    kOptions,
    kStory,
    kScores,
    kEditor,
    kQuit,
    kEndGame,
    kSkillEasy,
    kSkillNormal,
    kSkillHard,
    kSound,
    kMusic,
    kScoreBox,
    kTryAgain,
    kToMap,
    kYes,
    kNo,
    kSlot = 100, // + the slot's number
};

enum MenuKind { kMainMenu = 1, kSkillMenu, kOptionsMenu, kLoadMenu, kSaveMenu, kDiedMenu, kQuitMenu, kEndMenu };
enum NamePurpose { kForSave = 1, kForScore };

constexpr int kCardTicks = 90;
constexpr int kTextLines = 12;
constexpr int kTextColumns = 46;
constexpr size_t kNameLength = 16;

const Color kWhite = {255, 255, 255};
const Color kYellow = {255, 255, 85};
const Color kGrey = {170, 170, 170};
const Color kDim = {85, 85, 255};

std::vector<std::string> wrap(const std::string &text, size_t columns) {
    std::vector<std::string> lines;
    for (const std::string &paragraph : text::split(text, '\n')) {
        std::string line;
        for (const std::string &word : text::split(paragraph, ' ')) {
            if (word.empty())
                continue;
            if (!line.empty() && line.size() + 1 + word.size() > columns) {
                lines.push_back(line);
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
        }
        lines.push_back(line);
    }
    while (!lines.empty() && lines.back().empty())
        lines.pop_back();
    return lines;
}

const char *skillName(int skill) {
    return skill == kEasy ? "Easy" : skill == kHard ? "Hard" : "Normal";
}

void centred(Surface &s, int y, const std::string &text, Color c, int scale = 1) {
    canvas::shadowText(s, (s.w - canvas::textWidth(text, scale)) / 2, y, text, c, scale);
}

// Whether the player's feet at (x, y), in units, would be inside the map and out of its walls (tiles solid all
// round, which can't be walked into): a spot saved before the map was edited may not be.
bool roomOnMap(const World &map, int x, int y) {
    for (int ty = (y - kMapHeight) >> 8; ty <= (y - 1) >> 8; ++ty)
        for (int tx = (x - kMapHalfWidth) >> 8; tx <= (x + kMapHalfWidth - 1) >> 8; ++tx)
            if (map.tileAt(tx, ty).solid == side::kAll)
                return false;
    return true;
}

} // namespace

void loadPreferences(const std::filesystem::path &savePath, Preferences &out) {
    std::string text;
    if (savePath.empty() || !readText(savePath / "settings.ini", text))
        return;
    std::vector<TextSection> sections;
    if (splitSections(text, sections))
        return;
    for (const TextSection &section : sections) {
        if (section.name != "preferences")
            continue;
        for (const std::string &line : section.lines) {
            std::string key;
            std::string value;
            if (!keyValue(line, key, value))
                continue;
            bool *flag = key == "sound"       ? &out.sound
                         : key == "music"     ? &out.music
                         : key == "score_box" ? &out.scoreBox
                                              : nullptr;
            if (flag && (value == "0" || value == "1"))
                *flag = value == "1";
        }
    }
}

void savePreferences(const std::filesystem::path &savePath, const Preferences &prefs) {
    if (savePath.empty())
        return;
    std::error_code ec;
    std::filesystem::create_directories(savePath, ec);
    const std::string text = text::format("[preferences]\nsound=%d\nmusic=%d\nscore_box=%d\n", int(prefs.sound),
                                          int(prefs.music), int(prefs.scoreBox));
    if (const Error e = writeText(savePath / "settings.ini", text))
        log::warning("Platformer: %s", e.message.c_str());
}

Game::Game(System &sys, const GameTarget &target, audio::Mixer *mixer)
    : _sys(sys), _target(target), _dir(target.path), _sounds(mixer, target.path) {
    _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
}

Error Game::open() {
    if (const Error e = loadProject(_dir, _project))
        return e;
    for (const std::string &problem : _art.load(_dir))
        log::warning("Platformer: %s; the engine's own art is used for it", problem.c_str());
    loadPreferences(_target.savePath, _prefs);
    _sounds.setSoundOn(_prefs.sound);
    _sounds.setMusicOn(_prefs.music);
    _input.configure(_target.settings);
    loadScores();
    _sys.setWindowTitle(_project.title);
    if (!_target.resumeSave.empty()) {
        int slot = 0;
        if (_target.resumeSave.rfind("slot", 0) != 0 ||
            !parseNumber(_target.resumeSave.substr(4), slot, 1, kSaveSlots) || !loadSlot(slot))
            return Error::fail("the saved game " + _target.resumeSave + " can't be loaded");
        return Error::success();
    }
    _sounds.music(_project.titleMusic);
    return Error::success();
}

Game::Result Game::run() {
    while (step()) {}
    _sounds.music("");
    return _editor ? Result::kEditor : Result::kQuit;
}

bool Game::step() {
    Event ev;
    while (_sys.pollEvent(ev)) {
        if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
            return false;
        // Typing, the keys are the name's, not the controls'.
        if (_screenNow == Screen::kNameEntry) {
            // The name offered goes at the first key, as a selected one would.
            if (ev.type == EventType::kTextInput) {
                if (_nameOffered)
                    _name.clear();
                _nameOffered = false;
                for (const char *c = ev.text; *c; ++c)
                    if (uint8_t(*c) >= 32 && uint8_t(*c) < 127 && _name.size() < kNameLength)
                        _name += *c;
            } else if (ev.type == EventType::kKeyDown) {
                if (ev.key == key::kBackspace && _nameOffered)
                    _name.clear();
                else if (ev.key == key::kBackspace && !_name.empty())
                    _name.pop_back();
                if (ev.key == key::kBackspace)
                    _nameOffered = false;
                if (ev.key == key::kReturn || ev.key == key::kKpEnter)
                    _nameAccepted = true;
                else if (ev.key == key::kEscape)
                    _nameCancelled = true;
            }
            continue;
        }
        _input.event(ev);
    }
    const uint64_t now = _sys.getMillis();
    if (_last == 0)
        _last = now;
    _behind += (now - _last) * kTicksPerSecond;
    _last = now;
    _millis = now;
    _input.frame(_sys, now);
    update();
    if (_quit)
        return false;
    draw();
    _sys.updateScreen(_screen);
    if (_behind < 1000)
        _sys.delayMillis(2);
    return true;
}

void Game::update() {
    _input.setPlaying(_screenNow == Screen::kPlay);
    // At most five ticks a frame: after a long wait (the window moved, say), the game goes on from where it was.
    int ticks = 0;
    const bool ticking = _screenNow == Screen::kPlay || _screenNow == Screen::kCard || _screenNow == Screen::kTitle;
    while (_behind >= 1000 && ticks < 5) {
        _behind -= 1000;
        ++ticks;
        if (!ticking)
            continue;
        if (_screenNow == Screen::kPlay)
            tickPlay();
        else if (_screenNow == Screen::kCard && --_cardTicks <= 0)
            _screenNow = Screen::kPlay;
    }
    if (_behind >= 5000)
        _behind = 0;

    switch (_screenNow) {
    case Screen::kTitle:
        if (_input.anyPressed())
            openMainMenu();
        break;
    case Screen::kPlay:
        if (_input.menuPressed()) {
            openMainMenu();
        } else if (_input.statusPressed()) {
            _screenNow = Screen::kStatus;
            _sounds.play(Sfx::kMenuPick);
        }
        break;
    case Screen::kCard:
        if (_input.pressed(MenuKey::kAccept) || _input.pressed(MenuKey::kBack))
            _screenNow = Screen::kPlay;
        break;
    case Screen::kStatus:
    case Screen::kMessage:
        if (_input.anyPressed()) {
            _input.clear();
            if (!_menus.empty())
                _screenNow = Screen::kMenu;
            else
                _screenNow = _world ? Screen::kPlay : Screen::kTitle;
        }
        break;
    case Screen::kText:
        if (_input.pressed(MenuKey::kDown))
            _textTop = std::min(_textTop + 1, std::max(0, int(_lines.size()) - kTextLines));
        else if (_input.pressed(MenuKey::kUp))
            _textTop = std::max(_textTop - 1, 0);
        else if (_input.pressed(MenuKey::kAccept) || _input.pressed(MenuKey::kBack)) {
            if (_pending == Pending::kAfterText) {
                _pending = Pending::kNone;
                gameOver(true);
            } else if (_menus.empty()) {
                openMainMenu();
            } else {
                _screenNow = Screen::kMenu;
            }
        }
        break;
    case Screen::kScores:
        if (_input.anyPressed()) {
            _scorePlace = -1;
            if (_menus.empty())
                openMainMenu();
            else
                _screenNow = Screen::kMenu;
        }
        break;
    case Screen::kNameEntry:
        if (_nameAccepted && !_name.empty()) {
            _sys.setTextInput(false);
            finishName();
        } else if (_nameCancelled) {
            _sys.setTextInput(false);
            if (_namePurpose == kForScore) {
                _name = "Player";
                finishName();
            } else {
                _screenNow = Screen::kMenu;
            }
        }
        // Enter on no name does nothing, and isn't kept to end the name at the first letter typed.
        _nameAccepted = false;
        break;
    case Screen::kMenu: {
        if (_menus.empty()) {
            openMainMenu();
            break;
        }
        Menu &menu = _menus.back();
        const int count = int(menu.items.size());
        const auto move = [&](int by) {
            for (int i = 0; i < count; ++i) {
                menu.selected = (menu.selected + by + count) % count;
                if (menu.items[size_t(menu.selected)].enabled)
                    break;
            }
            _sounds.play(Sfx::kMenuMove);
        };
        if (_input.pressed(MenuKey::kUp))
            move(-1);
        else if (_input.pressed(MenuKey::kDown))
            move(1);
        else if (_input.pressed(MenuKey::kAccept)) {
            const Menu chosen = menu;
            const MenuItem &item = chosen.items[size_t(chosen.selected)];
            if (item.enabled) {
                _sounds.play(Sfx::kMenuPick);
                choose(chosen, item);
            }
        } else if (_input.pressed(MenuKey::kBack)) {
            const int kind = menu.kind;
            if (kind == kDiedMenu)
                break;
            _menus.pop_back();
            if (_menus.empty())
                _screenNow = _inGame && _world ? Screen::kPlay : Screen::kTitle;
            _sounds.play(Sfx::kMenuMove);
        }
        break;
    }
    }
}

void Game::openMainMenu() {
    _menus.clear();
    Menu menu;
    menu.kind = kMainMenu;
    menu.title = "Main Menu";
    if (_inGame && _world)
        menu.items.push_back({"Return to Game", kResume});
    menu.items.push_back({"New Game", kNewGame});
    menu.items.push_back({"Load Game", kLoad, !_target.savePath.empty()});
    menu.items.push_back({"Save Game", kSave, _inGame && _world && !_target.savePath.empty()});
    menu.items.push_back({"Options", kOptions});
    menu.items.push_back({"Story", kStory});
    menu.items.push_back({"High Scores", kScores});
    if (_project.editor)
        menu.items.push_back({"Level Editor", kEditor});
    if (_inGame)
        menu.items.push_back({"End Game", kEndGame});
    menu.items.push_back({"Quit", kQuit});
    pushMenu(menu);
}

void Game::pushMenu(Menu menu) {
    while (menu.selected < int(menu.items.size()) - 1 && !menu.items[size_t(menu.selected)].enabled)
        ++menu.selected;
    _menus.push_back(std::move(menu));
    _screenNow = Screen::kMenu;
}

void Game::choose(const Menu &menu, const MenuItem &item) {
    const auto onOff = [](bool on) { return std::string(on ? "On" : "Off"); };
    const auto optionsMenu = [&](int selected) {
        Menu m;
        m.kind = kOptionsMenu;
        m.title = "Options";
        m.items = {{"Sound: " + onOff(_prefs.sound), kSound},
                   {"Music: " + onOff(_prefs.music), kMusic},
                   {"Score Box: " + onOff(_prefs.scoreBox), kScoreBox}};
        m.selected = selected;
        return m;
    };
    const auto slotsMenu = [&](int kind) {
        Menu m;
        m.kind = kind;
        m.title = kind == kLoadMenu ? "Load Game" : "Save Game";
        for (int slot = 1; slot <= kSaveSlots; ++slot) {
            const std::string label = slotLabel(slot);
            m.items.push_back({label.empty() ? "Empty" : label, kSlot + slot, kind == kSaveMenu || !label.empty()});
        }
        return m;
    };
    switch (item.id) {
    case kResume:
        _menus.clear();
        _screenNow = Screen::kPlay;
        break;
    case kNewGame: {
        Menu m;
        m.kind = kSkillMenu;
        m.title = "Choose a Difficulty";
        m.items = {{"Easy", kSkillEasy}, {"Normal", kSkillNormal}, {"Hard", kSkillHard}};
        m.selected = 1;
        pushMenu(m);
        break;
    }
    case kSkillEasy:
    case kSkillNormal:
    case kSkillHard:
        newGame(item.id - kSkillEasy);
        break;
    case kLoad:
        pushMenu(slotsMenu(kLoadMenu));
        break;
    case kSave:
        pushMenu(slotsMenu(kSaveMenu));
        break;
    case kOptions:
        pushMenu(optionsMenu(0));
        break;
    case kSound:
    case kMusic:
    case kScoreBox: {
        if (item.id == kSound)
            _prefs.sound = !_prefs.sound;
        else if (item.id == kMusic)
            _prefs.music = !_prefs.music;
        else
            _prefs.scoreBox = !_prefs.scoreBox;
        _sounds.setSoundOn(_prefs.sound);
        _sounds.setMusicOn(_prefs.music);
        savePreferences(_target.savePath, _prefs);
        _menus.back() = optionsMenu(menu.selected);
        break;
    }
    case kStory: {
        const std::string story = readGameText("story.txt");
        showText("Story", story.empty() ? "This game has no story.txt." : story);
        break;
    }
    case kScores:
        _scorePlace = -1;
        _screenNow = Screen::kScores;
        break;
    case kEditor:
        _editor = true;
        _quit = true;
        break;
    case kEndGame: {
        Menu m;
        m.kind = kEndMenu;
        m.title = "End This Game?";
        m.items = {{"No", kNo}, {"Yes", kYes}};
        pushMenu(m);
        break;
    }
    case kQuit: {
        Menu m;
        m.kind = kQuitMenu;
        m.title = "Quit the Game?";
        m.items = {{"No", kNo}, {"Yes", kYes}};
        pushMenu(m);
        break;
    }
    case kYes:
        if (menu.kind == kQuitMenu) {
            _quit = true;
        } else {
            _inGame = false;
            _world.reset();
            _checkpoint.reset();
            _menus.clear();
            _sounds.music(_project.titleMusic);
            openMainMenu();
        }
        break;
    case kNo:
        _menus.pop_back();
        if (_menus.empty())
            openMainMenu();
        break;
    case kTryAgain:
        _menus.clear();
        restartLevel();
        break;
    case kToMap:
        _menus.clear();
        backToMap();
        break;
    default:
        if (item.id > kSlot) {
            const int slot = item.id - kSlot;
            if (menu.kind == kLoadMenu) {
                if (!loadSlot(slot))
                    showMessage("That saved game can't be loaded.");
            } else {
                const std::string current = slotLabel(slot);
                _nameSlot = slot;
                typeName("Name the saved game:", current.empty() ? _world->level().name : current, kForSave);
            }
        }
        break;
    }
}

void Game::showMessage(const std::string &text) {
    _lines = wrap(text, 40);
    _screenNow = Screen::kMessage;
    _input.clear();
}

void Game::showText(const std::string &title, const std::string &text) {
    _textTitle = title;
    _lines = wrap(text, kTextColumns);
    _textTop = 0;
    _screenNow = Screen::kText;
}

void Game::typeName(const std::string &prompt, const std::string &start, int purpose) {
    _namePrompt = prompt;
    _name = start.substr(0, kNameLength);
    _namePurpose = purpose;
    _nameAccepted = _nameCancelled = false;
    _nameOffered = !_name.empty();
    _screenNow = Screen::kNameEntry;
    _sys.setTextInput(true);
}

void Game::finishName() {
    if (_namePurpose == kForSave) {
        const bool saved = saveSlot(_nameSlot, _name);
        _menus.clear();
        showMessage(saved ? "Game saved." : "The game couldn't be saved.");
        return;
    }
    if (_scorePlace >= 0) {
        _scores.insert(_scores.begin() + _scorePlace, {_name, _progress.score, _progress.goals});
        if (_scores.size() > size_t(kHighScores))
            _scores.resize(size_t(kHighScores));
        saveScores();
    }
    _menus.clear();
    _screenNow = Screen::kScores;
}

std::string Game::readGameText(const std::string &file) const {
    std::string text;
    if (const auto path = fs::findFile(_dir, file))
        readText(*path, text, 1u << 20);
    return text;
}

std::filesystem::path Game::levelPath(const std::string &file) const {
    if (!plainFileName(file))
        return {};
    const auto levels = fs::findDirectory(_dir, kLevelsFolder);
    const auto path = levels ? fs::findFile(*levels, file) : std::nullopt;
    return path ? *path : std::filesystem::path();
}

Carried Game::carriedFromProgress() const {
    Carried c;
    c.score = _progress.score;
    c.nextLife = _progress.nextLife;
    c.lives = _progress.lives;
    c.ammo = _progress.ammo;
    c.drops = _progress.drops;
    c.goals = _progress.goals;
    return c;
}

void Game::takeCarried(const Carried &c) {
    _progress.score = c.score;
    _progress.nextLife = c.nextLife;
    _progress.lives = c.lives;
    _progress.ammo = c.ammo;
    _progress.drops = c.drops;
    _progress.goals = c.goals;
}

void Game::newGame(int skill) {
    _progress = {};
    _progress.skill = skill;
    _progress.lives = std::max(1, _project.lives);
    _progress.ammo = std::max(0, _project.ammo);
    _progress.nextLife = _project.extraLife;
    _inGame = true;
    _menus.clear();
    if (!enter(_project.start, false))
        cantRead("This game's first level, " + _project.start + ", can't be read.");
}

bool Game::enter(const std::string &file, bool fromMap) {
    Level level;
    const std::filesystem::path path = levelPath(file);
    if (path.empty() || loadLevel(path, level, _art.tiles().count())) {
        log::warning("Platformer: the level %s can't be read", file.c_str());
        return false;
    }
    _checkpoint.reset();
    _world.emplace(level, file, _art.tiles(), _project, _progress.skill, carriedFromProgress(), _progress.taken,
                   _progress.done);
    if (level.kind == LevelKind::kMap) {
        const int x = _progress.mapX * kUnit;
        const int y = _progress.mapY * kUnit;
        if (_progress.map == file && (x != 0 || y != 0) && roomOnMap(*_world, x, y))
            _world->placePlayer(x, y);
        _progress.map = file;
        _progress.level.clear();
        _sounds.music(level.music.empty() ? _project.mapMusic : level.music);
        _screenNow = Screen::kPlay;
    } else {
        _progress.level = file;
        _sounds.music(level.music);
        _cardTicks = kCardTicks;
        _screenNow = Screen::kCard;
        if (fromMap)
            _sounds.play(Sfx::kEnter);
    }
    _camera.follow(*_world, kScreenW, kScreenH, true);
    _input.clear();
    return true;
}

void Game::playSounds() {
    for (const Sfx sfx : _world->takeSounds())
        _sounds.play(sfx);
}

void Game::tickPlay() {
    World &world = *_world;
    world.tick(_input.takeControls());
    playSounds();
    if (world.takeCheckpoint())
        _checkpoint = world;
    _camera.follow(world, kScreenW, kScreenH, false);
    const std::string message = world.takeMessage();
    if (!message.empty()) {
        showMessage(message);
        return;
    }
    switch (world.outcome()) {
    case Outcome::kPlaying:
        break;
    case Outcome::kEnter: {
        const std::string level = world.enterLevel();
        _progress.mapX = world.player().x / kUnit;
        _progress.mapY = world.player().y / kUnit;
        takeCarried(world.carried());
        if (!enter(level, true)) {
            enter(_progress.map, false);
            showMessage("The level " + level + " can't be read.");
        }
        break;
    }
    case Outcome::kExited:
        levelDone();
        break;
    case Outcome::kDied:
        died();
        break;
    }
}

void Game::levelDone() {
    const World &world = *_world;
    const std::string file = world.file();
    const bool final = world.level().final;
    const std::string next = world.level().next;
    takeCarried(world.carried());
    _progress.taken = world.taken();
    _progress.done.insert(file);
    _progress.level.clear();
    const bool allGoals = _project.goalCount > 0 && _progress.goals >= _project.goalCount;
    if (final || allGoals) {
        _won = true;
        const std::string ending = readGameText("ending.txt");
        _pending = Pending::kAfterText;
        _world.reset();
        _sounds.music(_project.titleMusic);
        showText("The End", ending.empty() ? "Well done: you have finished " + _project.title + "!" : ending);
        return;
    }
    // A game with a map goes back to it, one without on to the level's next; with neither, it's won. One named that
    // can't be read is the game's fault, and no win.
    const bool toMap = !_progress.map.empty();
    const std::string to = toMap ? _progress.map : next;
    if (!to.empty()) {
        if (!enter(to, false))
            cantRead((toMap ? "The map " : "The level ") + to + " can't be read.");
        return;
    }
    _won = true;
    _pending = Pending::kAfterText;
    _world.reset();
    showText("The End", "Well done: you have finished " + _project.title + "!");
}

void Game::died() {
    const World &dead = *_world;
    // A life is lost from those the level, or its checkpoint, began with.
    const int lives = (_checkpoint ? _checkpoint->carried().lives : _progress.lives) - 1;
    if (lives <= 0) {
        _progress.lives = 0;
        gameOver(false);
        return;
    }
    if (_checkpoint)
        _checkpoint->carried().lives = lives;
    _progress.lives = lives;
    Menu m;
    m.kind = kDiedMenu;
    m.title = "You didn't make it past " + dead.level().name;
    m.items.push_back({"Try Again", kTryAgain});
    if (!_progress.map.empty())
        m.items.push_back({"Back to the Map", kToMap});
    _menus.clear();
    pushMenu(m);
}

void Game::restartLevel() {
    if (_checkpoint) {
        _world = _checkpoint;
        _world->respawn();
        _camera.follow(*_world, kScreenW, kScreenH, true);
        _screenNow = Screen::kPlay;
        _input.clear();
        return;
    }
    const std::string level = _progress.level;
    if (enter(level, false))
        return;
    // Back to the map for another, where there's one.
    _progress.level.clear();
    const std::string message = "The level " + level + " can't be read.";
    if (!_progress.map.empty() && enter(_progress.map, false))
        showMessage(message);
    else
        cantRead(message);
}

void Game::backToMap() {
    _progress.level.clear();
    if (!enter(_progress.map, false))
        cantRead("The map " + _progress.map + " can't be read.");
}

void Game::cantRead(const std::string &message) {
    // The game's fault, not the player's: no game over, and no high score.
    _inGame = false;
    _world.reset();
    _checkpoint.reset();
    _menus.clear();
    _sounds.music(_project.titleMusic);
    showMessage(message);
}

void Game::gameOver(bool won) {
    _world.reset();
    _checkpoint.reset();
    _inGame = false;
    _sounds.music(_project.titleMusic);
    _scorePlace = highScorePlace(_scores, _progress.score);
    if (_scorePlace >= 0) {
        typeName(won ? "Well done! Your name for the high scores:" : "Game over. Your name for the high scores:", "",
                 kForScore);
        return;
    }
    _menus.clear();
    if (!won) {
        showMessage("Game Over");
        return;
    }
    _screenNow = Screen::kScores;
}

std::string Game::slotLabel(int slot) const {
    if (_target.savePath.empty())
        return {};
    std::string text;
    Progress p;
    if (!readText(saveFile(_target.savePath, slot), text, 1u << 20) || parseProgress(text, p))
        return {};
    return p.name.empty() ? "Saved Game" : p.name;
}

bool Game::loadSlot(int slot) {
    std::string text;
    Progress p;
    if (_target.savePath.empty() || !readText(saveFile(_target.savePath, slot), text, 1u << 20) ||
        parseProgress(text, p))
        return false;
    const Progress before = _progress;
    _progress = p;
    _inGame = true;
    _menus.clear();
    const std::string file = p.level.empty() ? p.map : p.level;
    if (!enter(file, false)) {
        _progress = before;
        _inGame = _world.has_value();
        return false;
    }
    return true;
}

bool Game::saveSlot(int slot, const std::string &name) {
    if (_target.savePath.empty() || !_world)
        return false;
    // On the map, from where the player stands; in a level, from its start.
    Progress p = _progress;
    p.name = name;
    p.saved = int64_t(std::time(nullptr));
    if (_world->isMap()) {
        p.mapX = _world->player().x / kUnit;
        p.mapY = _world->player().y / kUnit;
    }
    std::error_code ec;
    std::filesystem::create_directories(saveFile(_target.savePath, slot).parent_path(), ec);
    if (const Error e = writeText(saveFile(_target.savePath, slot), writeProgress(p))) {
        log::warning("Platformer: %s", e.message.c_str());
        return false;
    }
    return true;
}

void Game::loadScores() {
    std::string text;
    if (!_target.savePath.empty() && readText(_target.savePath / "scores.txt", text, 1u << 20))
        _scores = parseHighScores(text);
}

void Game::saveScores() {
    if (_target.savePath.empty())
        return;
    std::error_code ec;
    std::filesystem::create_directories(_target.savePath, ec);
    if (const Error e = writeText(_target.savePath / "scores.txt", writeHighScores(_scores)))
        log::warning("Platformer: %s", e.message.c_str());
}

void Game::draw() {
    Surface &s = _screen;
    if (_world && _screenNow != Screen::kTitle) {
        drawWorld(s, *_world, _art, _camera);
        if (_prefs.scoreBox)
            drawScoreBox(s, *_world, _art);
    } else {
        drawTitle();
    }
    switch (_screenNow) {
    case Screen::kTitle:
        if (_millis / 500 % 2)
            centred(s, 176, "Press a Key", kWhite);
        break;
    case Screen::kMenu:
        if (!_menus.empty())
            drawMenu(_menus.back());
        break;
    case Screen::kStatus:
        drawStatus();
        break;
    case Screen::kMessage:
        drawWindow("", _lines, 0);
        break;
    case Screen::kCard:
        drawWindow("", {"Entering", _world ? _world->level().name : ""}, 0);
        break;
    case Screen::kText: {
        std::vector<std::string> page;
        for (int i = _textTop; i < std::min(int(_lines.size()), _textTop + kTextLines); ++i)
            page.push_back(_lines[size_t(i)]);
        if (int(_lines.size()) > kTextLines)
            page.push_back(text::format("(%d of %d: up and down to read on)",
                                        std::min(_textTop + kTextLines, int(_lines.size())), int(_lines.size())));
        drawWindow(_textTitle, page, kTextColumns);
        break;
    }
    case Screen::kScores:
        drawScores();
        break;
    case Screen::kNameEntry:
        drawWindow(_namePrompt, {_name + (_millis / 400 % 2 ? "_" : " ")}, 40);
        break;
    case Screen::kPlay:
        break;
    }
}

void Game::drawTitle() {
    Surface &s = _screen;
    // Bands of the sky, darker as they go up; then the game's name and the hero.
    const Color bands[] = {{0, 0, 85}, {0, 0, 170}, {85, 85, 255}, {85, 170, 255}};
    for (int i = 0; i < 4; ++i)
        canvas::fill(s, 0, i * 40, s.w, 40, bands[i]);
    for (int x = 0; x < s.w; x += kTileSize) {
        drawTile(s, builtinTiles(), 1, x, 160);
        drawTile(s, builtinTiles(), 2, x, 176);
        drawTile(s, builtinTiles(), 2, x, 192);
    }
    if (const auto path = fs::findFile(_dir, "title.png")) {
        if (const image::Image *picture = _art.backdrop(path->filename().string()))
            canvas::picture(s, *picture, 0, 0, std::min(picture->w, s.w), std::min(picture->h, s.h), 0, 0);
    }
    const std::vector<std::string> title = wrap(_project.title, 17);
    int y = 30;
    for (const std::string &line : title) {
        centred(s, y, line, kYellow, 3);
        y += 30;
    }
    if (!_project.author.empty())
        centred(s, y + 4, "by " + _project.author, kWhite);
    drawSprite(s, _art, "player.stand", 60, 160, false, 2);
    drawSprite(s, _art, "walker0", 260, 160, true, 2);
}

void Game::drawWindow(const std::string &title, const std::vector<std::string> &lines, int width) {
    Surface &s = _screen;
    int columns = width;
    for (const std::string &line : lines)
        columns = std::max(columns, int(line.size()));
    columns = std::max(columns, int(title.size()));
    const int w = std::min(s.w - 8, columns * font::kAdvance + 20);
    const int rows = int(lines.size()) + (title.empty() ? 0 : 2);
    const int h = rows * font::kLineHeight + 16;
    const int x = (s.w - w) / 2;
    const int y = (s.h - h) / 2;
    canvas::panel(s, x, y, w, h);
    int ty = y + 9;
    if (!title.empty()) {
        canvas::text(s, x + (w - canvas::textWidth(title)) / 2, ty, title, kYellow);
        ty += 2 * font::kLineHeight;
    }
    for (const std::string &line : lines) {
        canvas::text(s, x + 10, ty, line, kWhite);
        ty += font::kLineHeight;
    }
}

void Game::drawMenu(const Menu &menu) {
    Surface &s = _screen;
    int columns = int(menu.title.size());
    for (const MenuItem &item : menu.items)
        columns = std::max(columns, int(item.label.size()) + 3);
    const int w = std::min(s.w - 8, columns * font::kAdvance + 24);
    const int h = (int(menu.items.size()) + 2) * font::kLineHeight + 16;
    const int x = (s.w - w) / 2;
    const int y = (s.h - h) / 2;
    canvas::panel(s, x, y, w, h);
    canvas::text(s, x + (w - canvas::textWidth(menu.title)) / 2, y + 9, menu.title, kYellow);
    int ty = y + 9 + 2 * font::kLineHeight;
    for (size_t i = 0; i < menu.items.size(); ++i) {
        const MenuItem &item = menu.items[i];
        const bool here = int(i) == menu.selected;
        if (here)
            drawSprite(s, _art, _millis / 200 % 2 ? "item.drop1" : "item.drop0", x + 14, ty + 9);
        canvas::text(s, x + 24, ty, item.label, !item.enabled ? kDim : here ? kWhite : kGrey);
        ty += font::kLineHeight;
    }
}

void Game::drawStatus() {
    const World &world = *_world;
    const Carried &c = world.carried();
    std::vector<std::string> lines;
    lines.push_back(world.isMap() ? "On the map: " + world.level().name : "In " + world.level().name);
    lines.push_back("");
    lines.push_back(text::format("Score      %lld", static_cast<long long>(c.score)));
    if (_project.extraLife > 0)
        lines.push_back(text::format("Extra life %lld", static_cast<long long>(c.nextLife)));
    lines.push_back(text::format("Lives      %d", c.lives));
    lines.push_back(text::format("Shots      %d", c.ammo));
    if (_project.dropsForLife > 0)
        lines.push_back(text::format("Drops      %d of %d", c.drops, _project.dropsForLife));
    if (_project.goalCount > 0) {
        std::string name = _project.goalName;
        if (!name.empty())
            name[0] = char(std::toupper(uint8_t(name[0])));
        lines.push_back(text::format("%-10s %d of %d", name.c_str(), c.goals, _project.goalCount));
    }
    std::string keys = "Keys      ";
    for (int i = 0; i < kKeyColors; ++i)
        if (world.keys()[size_t(i)] > 0)
            keys += std::string(" ") + kKeyColorNames[i];
    lines.push_back(keys);
    lines.push_back(std::string("Difficulty ") + skillName(_progress.skill));
    drawWindow("Status", lines, 30);
}

void Game::drawScores() {
    std::vector<std::string> lines;
    for (size_t i = 0; i < size_t(kHighScores); ++i) {
        if (i < _scores.size()) {
            const HighScore &h = _scores[i];
            std::string name = h.name.substr(0, kNameLength);
            name.resize(kNameLength, ' ');
            lines.push_back(text::format("%s %s %9lld  %d", int(i) == _scorePlace ? ">" : " ", name.c_str(),
                                         static_cast<long long>(h.score), h.goals));
        } else {
            lines.push_back(" .");
        }
    }
    drawWindow("High Scores", lines, 34);
}

} // namespace reluva::platformer
