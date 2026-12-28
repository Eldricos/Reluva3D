// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/game.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/phoenixvr/formats/save.h"
#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/render/panorama.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstddef>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <optional>
#include <utility>

namespace reluva::phoenixvr {

namespace {

// Go_Back's history holds ten warps (+0xa1d8).
constexpr size_t kHistory = 10;

// An angle `t` of the way from one to another, the short way round, within 0 to 2π.
float turnBetween(float from, float to, float t) {
    constexpr float kTwoPi = 6.2831855f;
    const float d = std::remainder(to - from, kTwoPi);
    const float a = std::fmod(from + d * t, kTwoPi);
    return a < 0 ? a + kTwoPi : a;
}

// A chain of Sh_Goto_Warp longer than this is taken for a loop.
constexpr int kMostGotos = 16;

// An argument's value, or `otherwise` if it has none or isn't there, as the
// sprite commands take theirs.
float argOr(Interpreter &in, const Statement &st, size_t i, float otherwise) {
    if (i >= st.args.size())
        return otherwise;
    return in.evaluate(st.args[i]).value_or(otherwise);
}

// The panels whose showing chooses the menus' pointers: the main menu, the general menu, the options, the
// inventory and the letters (0x42b570, 0x429430, 0x42a460, 0x421f90, 0x42a710).
bool setsPointers(int panel) {
    return panel == Panels::kMainMenu || panel == Panels::kGeneralMenu || panel == Panels::kOptions ||
           panel == Panels::kInventory || panel == Panels::kLetters;
}

// The letters, each by its file in data/EN/Sprites/Letters and its sprite's name, which is
// also its variable's (the table at 0x47b950); four show a file under another's name.
constexpr std::array<std::pair<const char *, const char *>, 36> kLetters{{
    {"TEXT_ELIZABETH1", "TEXT_ELIZABETH1"},
    {"TEXT_ELIZABETH2", "TEXT_ELIZABETH2"},
    {"TEXT_NEWS1", "TEXT_NEWS1"},
    {"TEXT_ELIZABETH_PHOTO", "TEXT_ELIZABETH_PHOTO"},
    {"TEXT_NEWS2", "TEXT_NEWS2"},
    {"TEXT_ELIZABETH3", "TEXT_ELIZABETH3"},
    {"TEXT_PROFESSOR", "TEXT_PROFESSOR"},
    {"TEXT_MONTKALF1", "TEXT_MONTKALF1"},
    {"TEXT_CLUE_BEDROOM", "TEXT_CLUE_BEDROOM"},
    {"TEXT_PARKEY", "TEXT_PARKEY"},
    {"TEXT_EDOUARD", "TEXT_EDOUARD"},
    {"TEXT_ARCHEOLOGICAL1", "TEXT_ARCHEOLOGICAL1"},
    {"TEXT_ARCHEOLOGICAL2", "TEXT_ARCHEOLOGICAL2"},
    {"TEXT_REGISTRY_FAKE", "TEXT_REGISTRY_FAKE"},
    {"TEXT_REGISTRY", "TEXT_REGISTRY"},
    {"TEXT_BOOK_1", "TEXT_BOOK_1"},
    {"TEXT_BOOK_2", "TEXT_BOOK_2"},
    {"TEXT_MONTKALF", "TEXT_MONTKALF"},
    {"TEXT_MONTKALF_NOTE1", "TEXT_MONTKALF_NOTE1"},
    {"TEXT_MONTKALF_NOTE2", "TEXT_MONTKALF_NOTE2"},
    {"TEXT_MONTKALF_NOTE3", "TEXT_MONTKALF_NOTE3"},
    {"TEXT_MONTKALF_NOTE4", "TEXT_MONTKALF_NOTE4"},
    {"TEXT_MONTKALF_NOTE5", "TEXT_BOOK_3"},
    {"TEXT_MONTKALF_NOTE6", "TEXT_SMROOM_LETTER"},
    {"TEXT_MONTKALF_NOTE7", "TEXT_BURNING_NOTE"},
    {"TEXT_MONTKALF_ENIGMA", "TEXT_MONTKALF_ENIGMA"},
    {"TEXT_ELIZABETH_NOTE1", "TEXT_TREASURE_BAG"},
    {"TEXT_HALL_ENIGMA", "TEXT_HALL_ENIGMA"},
    {"TEXT_CORR_EXPLANAT1", "TEXT_CORR_EXPLANAT1"},
    {"TEXT_CORR_EXPLANAT2", "TEXT_CORR_EXPLANAT2"},
    {"TEXT_CORR_EXPLANAT3", "TEXT_CORR_EXPLANAT3"},
    {"TEXT_ANUBIS_EXPL", "TEXT_ANUBIS_EXPL"},
    {"TEXT_RECEIPT", "TEXT_RECEIPT"},
    {"TEXT_NOBEL_BOOK", "TEXT_NOBEL_BOOK"},
    {"TEXT_ANONYM", "TEXT_ANONYM"},
    {"TEXT_JP", "TEXT_JP"},
}};

// The level a script is in: `level<n>`'s, from 0; -1 for the game's folder.
int levelNumber(const std::string &level) {
    if (level.size() < 6 || fs::toLower(level.substr(0, 5)) != "level")
        return -1;
    const int n = std::atoi(level.c_str() + 5);
    return n >= 1 && n <= Game::kLevels ? n - 1 : -1;
}

// A file's name, after the folders a saved game's sound has before it.
std::string fileOf(const std::string &path) {
    const size_t cut = path.find_last_of("\\/");
    return cut == std::string::npos ? path : path.substr(cut + 1);
}

// The folder a saved sound's path starts with, all before its `\Level<n>\` (0x47dc8c), if it has one.
std::optional<std::string> rootOf(const std::string &path) {
    const std::string lower = fs::toLower(path);
    for (size_t at = lower.find("\\level"); at != std::string::npos; at = lower.find("\\level", at + 1))
        if (at + 8 < lower.size() && lower[at + 6] >= '1' && lower[at + 6] <= '5' && lower[at + 7] == '\\')
            return path.substr(0, at);
    return std::nullopt;
}

// Whether a name is a short one already: up to eight characters, a dot and up to three, none that a short
// name can't hold.
bool isShortName(const std::string &name) {
    const size_t dot = name.find('.');
    if (name.empty() || dot == 0 || name.find('.', dot == std::string::npos ? dot : dot + 1) != std::string::npos)
        return false;
    const size_t base = dot == std::string::npos ? name.size() : dot;
    const size_t extension = dot == std::string::npos ? 0 : name.size() - dot - 1;
    if (base > 8 || extension > 3 || (dot != std::string::npos && !extension))
        return false;
    return name.find_first_of(" +,;=[]") == std::string::npos;
}

SavedNote noteOf(const Notebook::Entry &entry) {
    SavedNote note;
    const std::tm &t = entry.time;
    note.time = {uint16_t(t.tm_year + 1900), uint16_t(t.tm_mon + 1), uint16_t(t.tm_wday), uint16_t(t.tm_mday),
                 uint16_t(t.tm_hour),        uint16_t(t.tm_min),     uint16_t(t.tm_sec),  0};
    note.message = uint32_t(entry.message);
    return note;
}

std::tm timeOf(const SavedNote &note) {
    std::tm t{};
    t.tm_year = note.time[0] - 1900;
    t.tm_mon = note.time[1] - 1;
    t.tm_wday = note.time[2];
    t.tm_mday = note.time[3];
    t.tm_hour = note.time[4];
    t.tm_min = note.time[5];
    t.tm_sec = note.time[6];
    return t;
}

std::tm localNow() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return local;
}

constexpr float kRadiansPerDegree = 3.14159265f / 180.0f;

// A word read as a whole number as `atoi` reads it, not as a value: the
// message and sound commands take theirs so (0x412782, 0x4132ae).
int atoiArg(const Statement &st, size_t i, int otherwise) {
    return i < st.args.size() ? int(std::strtol(st.args[i].c_str(), nullptr, 10)) : otherwise;
}

std::optional<int> wholeArg(Interpreter &in, const Statement &st, size_t i) {
    const std::optional<float> v = in.evaluate(st.args[i]);
    if (!v)
        in.report(st.line, "unknown token '" + st.args[i] + "'");
    return v ? std::optional<int>(static_cast<int>(*v)) : std::nullopt;
}

// A word's value as the puzzles', the gauge's and the timers' commands take it (0x404d90): the variable of
// that name if there is one, else the number it starts with; no constants.
float valueOf(const Interpreter &in, const std::string &word) {
    return in.variable(word).value_or(float(std::atof(word.c_str())));
}

// Reads the script `name` of the game's folder, whose own folder goes in `folder`.
Error readScript(const std::filesystem::path &game, const std::string &name, std::filesystem::path &folder,
                 Script &script) {
    const std::optional<std::filesystem::path> file = fs::findFile(game, name);
    if (!file)
        return Error::fail("no " + name + " in " + game.string());
    folder = file->parent_path();
    std::vector<uint8_t> bytes;
    if (!readFile(*file, bytes))
        return Error::fail("can't read " + file->string());
    return parseScript(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), script);
}

} // namespace

Error Game::start(const std::filesystem::path &game, const std::string &level, const std::string &script) {
    _game = game;
    _levelNumber = levelNumber(level);
    const std::string name = level.empty() ? script : level + "/" + script;
    if (Error err = readScript(game, name, _level, _script))
        return err;
    if (_script.warps.empty())
        return Error::fail((_level / script).string() + " has no warp");
    _interpreter = Interpreter{};
    _interpreter.load(_script);
    // The game reads each level's variables once, a value not given -1 (0x406280); a level's
    // Save_Context changes them after.
    if (_levelNumber >= 0 && _levelVariables[size_t(_levelNumber)].empty())
        for (const phoenixvr::Variable &v : _script.variables)
            _levelVariables[size_t(_levelNumber)].push_back(
                {v.name, v.value.empty() ? -1.0f : float(std::atof(v.value.c_str()))});
    defineCoreCommands(_interpreter);
    defineCommands();
    _look = Look{};
    _pointers = Pointers{};
    _sprites = Sprites{};
    loadStartSprites();
    _sounds = Sounds(_mixer);
    _sounds.setFolder(_level);
    _looping.clear();
    _music.clear();
    _musicLoops = 0;
    _voice.clear();
    _carried.clear();
    _timers.clear();
    _listeners.clear();
    _contextWarp.clear();
    _viewAfter.reset();
    _messagesRead = _messages.load(game, _colour);
    _quit = false;
    _toMenu = false;
    _panels = Panels{};
    const Error panelsRead = _panels.load(game, _level, _colour);
    // A level starts with the frame and its buttons (0x40b5ea).
    if (!level.empty())
        _panels.show(Panels::kFrame);
    _messageList.clear();
    // The English release's (the language's folder, 0x48b9b4).
    std::vector<uint8_t> bytes;
    if (const auto msgs = fs::findFile(_level, "data/EN/msgs.txt"); msgs && readFile(*msgs, bytes))
        _messageList = parseMessages(bytes);
    _warp = nullptr;
    _history.clear();
    goTo(_script.warps.front().picture);
    goPending();
    if (panelsRead)
        _reports.push_back(panelsRead.message);
    return Error::success();
}

void Game::newGame() {
    _inventory = Inventory{};
    _notebook.clear();
    _puzzles.clear();
    _gauge.hide();
}

void Game::endLevel() {
    if (_resetAtEnd && _levelNumber >= 0) {
        _letterValues = noLetters();
        for (const SavedVariable &v : _levelVariables[size_t(_levelNumber)])
            for (size_t n = 0; n < kLetters.size(); n++)
                if (fs::toLower(v.name) == fs::toLower(kLetters[n].second))
                    _letterValues[n] = v.value;
        _inventory.keepAcrossLevels();
        _notebook.clear();
        _puzzles.clear();
        // With the timers, which the next level's start lets go (0x41c510).
        _gauge.hide();
    }
    _resetAtEnd = true;
}

void Game::defineCommands() {
    Interpreter &in = _interpreter;
    // Sh_Goto_Warp waits for its lines to end, which go on (0x412c40, by its event 3).
    // The last name wins: the event reads one shared buffer when it is handled (0x40d344).
    // A panel's warp shows the panel instead (0x412c40), as the letters are opened.
    in.define("sh_goto_warp", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 1))
            return Flow::kGoOn;
        if (const int panel = Panels::panelOn(st.args[0]); panel >= 0)
            display(panel, true);
        else
            _pending = st.args[0];
        return Flow::kGoOn;
    });
    // Set_Jump_Key(key[, warp]): the key's warp, or none; key 0 clears them all (0x446e20, 0x43f490).
    in.define("set_jump_key", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() != 1 && st.args.size() != 2) {
            i.report(st.line, st.name + " - no parameter expected (1 or 2)");
            return Flow::kGoOn;
        }
        const std::optional<int> key = wholeArg(i, st, 0);
        if (!key)
            return Flow::kGoOn;
        if (*key == 0)
            _jumpKeys.fill({});
        else if (*key > 0 && *key < kKeys)
            _jumpKeys[size_t(*key)] = st.args.size() == 2 ? st.args[1] : "";
        return Flow::kGoOn;
    });
    in.define("goto_warp", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 1))
            return Flow::kGoOn;
        goTo(st.args[0]);
        return Flow::kStop;
    });
    in.define("event", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() != 1 && st.args.size() != 2) {
            i.report(st.line, st.name + " - number of parameters error (1 or 2)");
            return Flow::kGoOn;
        }
        const std::optional<int> n = wholeArg(i, st, 0);
        const std::optional<int> kind = st.args.size() == 2 ? wholeArg(i, st, 1) : std::optional<int>(2);
        // What the test comes to doesn't end the lines Event is in (0x448918).
        if (n && kind)
            i.event(*_warp, *n, *kind);
        return Flow::kGoOn;
    });
    // Call(n): test n's click, as Event(n) runs it (0x4270f0, 0x438fd0). The letters' two tests call
    // each other until they find a letter had, so the depth is kept to something sane.
    in.define("call", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        const std::optional<float> n = i.evaluate(st.args[0]);
        if (!n)
            return Flow::kGoOn;
        if (_calls >= kMostCalls) {
            i.report(st.line, "Call nested more than " + std::to_string(kMostCalls) + " deep; passed over");
            return Flow::kGoOn;
        }
        _calls++;
        i.event(*_warp, int(*n), 2);
        _calls--;
        return Flow::kGoOn;
    });
    in.define("go_back", [this](Interpreter &, const Statement &) {
        _panelEvents.emplace_back();
        return Flow::kStop;
    });
    in.define("set_view_clip", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 2))
            return Flow::kGoOn;
        const std::optional<float> yaw = i.evaluate(st.args[0]);
        const std::optional<float> pitch = i.evaluate(st.args[1]);
        if (yaw && pitch)
            _look.setViewClip(*yaw, *pitch);
        return Flow::kGoOn;
    });
    in.define("cursor_mode", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 1))
            return Flow::kGoOn;
        if (const std::optional<int> mode = wholeArg(i, st, 0); mode && *mode >= 0 && *mode <= 3)
            _look.setDefaultMode(static_cast<PointerMode>(*mode));
        return Flow::kGoOn;
    });
    in.define("cursor_set_speed", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 1))
            return Flow::kGoOn;
        if (const std::optional<int> n = wholeArg(i, st, 0))
            _look.setFollowSensitivity(*n);
        return Flow::kGoOn;
    });
    in.define("load_cursors", [this](Interpreter &i, const Statement &st) {
        if (Error err = loadCursors(_game, _pointers))
            i.report(st.line, err.message);
        return Flow::kGoOn;
    });
    // Sh_Cursor_Set takes its kind by name, anything but `_ON_TEST` as
    // `_ON_IDDLE` (0x413160); Cursor_Set takes a value (0x447f30).
    in.define("sh_cursor_set", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 2))
            return Flow::kGoOn;
        if (const std::optional<int> n = wholeArg(i, st, 1)) {
            choosePointer(st.args[0] == "_ON_TEST" ? Pointers::kOnTest : Pointers::kOnIdle, *n);
        }
        return Flow::kGoOn;
    });
    in.define("cursor_set", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 2))
            return Flow::kGoOn;
        const std::optional<int> kind = wholeArg(i, st, 0);
        const std::optional<int> n = wholeArg(i, st, 1);
        if (kind && n)
            _pointers.choose(*kind, *n);
        return Flow::kGoOn;
    });
    in.define("cursor_load", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() != 2 && st.args.size() != 4) {
            i.report(st.line, st.name + " - number of parameters error (2 or 4)");
            return Flow::kGoOn;
        }
        const std::optional<int> n = wholeArg(i, st, 0);
        std::optional<std::pair<int, int>> hot;
        if (st.args.size() == 4) {
            const std::optional<int> x = wholeArg(i, st, 2);
            const std::optional<int> y = wholeArg(i, st, 3);
            if (!x || !y)
                return Flow::kGoOn;
            hot = std::pair(*x, *y);
        }
        if (!n)
            return Flow::kGoOn;
        if (Error err = loadCursor(_level, *n, st.args[1], hot, _pointers))
            i.report(st.line, err.message);
        return Flow::kGoOn;
    });
    in.define("cursor_close", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 1))
            return Flow::kGoOn;
        if (const std::optional<int> n = wholeArg(i, st, 0))
            _pointers.close(*n);
        return Flow::kGoOn;
    });
    defineSpriteCommands();
    defineMessageCommands();
    defineSoundCommands();
    defineItemCommands();
    defineMenuCommands();
    defineSaveCommands();
    definePuzzleCommands();
    defineGriddlersCommands();
    in.defineUnknown([this](Interpreter &i, const Statement &st) {
        if (_unknown.insert(fs::toLower(st.name)).second)
            i.report(st.line, "'" + st.name + "' isn't known yet, and is passed over");
        return Flow::kGoOn;
    });
}

void Game::defineSpriteCommands() {
    Interpreter &in = _interpreter;
    // Sprite_Load(name, file[, frame[, hotX, hotY]]); with the name alone, the sprite let go (0x447500).
    const auto load = [this](Interpreter &i, const Statement &st, bool numbered) {
        const size_t n = st.args.size();
        if (n == 0 || n == 4 || n > 5 || (numbered && n == 1)) {
            i.report(st.line, st.name + " - number of parameters error");
            return Flow::kGoOn;
        }
        if (n == 1) {
            _sprites.close(st.args[0]);
            return Flow::kGoOn;
        }
        std::optional<int> frame;
        if (n >= 3)
            if (const int f = int(argOr(i, st, 2, -1)); f >= 0)
                frame = f;
        std::optional<std::pair<int, int>> hot;
        if (n == 5) {
            const int x = int(argOr(i, st, 3, -1));
            const int y = int(argOr(i, st, 4, -1));
            if (x != -1 && y != -1)
                hot = std::pair(x, y);
        }
        if (Error err = _sprites.load(_level, st.args[0], st.args[1], frame, hot))
            i.report(st.line, err.message);
        // Sprite_LoadV numbers the name in the variable of that name (0x434639 to 0x43475b).
        if (numbered && !i.setVariable(st.args[0], float(_sprites.number(st.args[0]))))
            i.report(st.line, "unable to set '" + st.args[0] + "'");
        return Flow::kGoOn;
    };
    in.define("sprite_load", [load](Interpreter &i, const Statement &st) { return load(i, st, false); });
    in.define("sprite_loadv", [load](Interpreter &i, const Statement &st) { return load(i, st, true); });

    // Sprite_Warp and Sprite_Screen(slot, sprite, x, y[, first[, last[, loop[, rate]]]]) (0x447850,
    // 0x447630); the V ones name the sprite by Sprite_LoadV's number (0x434820, 0x434a40).
    const auto show = [this](Interpreter &i, const Statement &st, bool inWarp, bool numbered) {
        const size_t n = st.args.size();
        if (n == 0 && inWarp) {
            _sprites.hideWarp();
            return Flow::kGoOn;
        }
        if (n == 0 || n == 2 || n > 8) {
            i.report(st.line, st.name + " - number of parameters error");
            return Flow::kGoOn;
        }
        const std::optional<float> slot = i.evaluate(st.args[0]);
        if (!slot) {
            i.report(st.line, "unknown token '" + st.args[0] + "'");
            return Flow::kGoOn;
        }
        if (n == 1) {
            _sprites.hide(inWarp, int(*slot));
            return Flow::kGoOn;
        }
        Shown place;
        const float unit = inWarp ? kRadiansPerDegree : 1.0f;
        place.x = argOr(i, st, 2, 0) * unit;
        place.y = argOr(i, st, 3, 0) * unit;
        place.first = int(argOr(i, st, 4, 0));
        place.last = int(argOr(i, st, 5, 0));
        place.loop = int(argOr(i, st, 6, -1));
        place.rate = argOr(i, st, 7, 25);
        const std::string name = numbered ? _sprites.numbered(argOr(i, st, 1, -1)) : st.args[1];
        if (!_sprites.show(inWarp, int(*slot), name, place))
            i.report(st.line, "no sprite '" + name + "', or no slot " + st.args[0]);
        return Flow::kGoOn;
    };
    in.define("sprite_warp", [show](Interpreter &i, const Statement &st) { return show(i, st, true, false); });
    in.define("sprite_screen", [show](Interpreter &i, const Statement &st) { return show(i, st, false, false); });
    in.define("sprite_warpv", [show](Interpreter &i, const Statement &st) { return show(i, st, true, true); });
    in.define("sprite_screenv", [show](Interpreter &i, const Statement &st) { return show(i, st, false, true); });

    // SH_Sprite_Cursor(sprite, dx, dy, a, first, c, rate), or with nothing, none (0x412fa0).
    in.define("sh_sprite_cursor", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty()) {
            // Its place and frame too (0x4130c2).
            _pointers.drop();
            _carried.clear();
            _carriedX = _carriedY = _carriedFrame = 0;
            return Flow::kGoOn;
        }
        const Sprite *sprite = _sprites.find(st.args[0]);
        const int frame = int(argOr(i, st, 4, 0));
        if (!sprite || frame < 0 || size_t(frame) >= sprite->frames.size()) {
            i.report(st.line, "no sprite '" + st.args[0] + "'");
            return Flow::kGoOn;
        }
        _carried = st.args[0];
        _carriedX = int(std::lround(argOr(i, st, 1, 0)));
        _carriedY = int(std::lround(argOr(i, st, 2, 0)));
        _carriedFrame = frame;
        _pointers.carry(sprite->frames[size_t(frame)], _carriedX, _carriedY);
        return Flow::kGoOn;
    });

    // Play_Animbloc(animation, variable, value, rate): the picture's animation played at `rate`
    // frames a second, and the variable set to `value` once its last frame is on (0x447410, 0x43c310).
    in.define("play_animbloc", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 2) {
            i.report(st.line, st.name + " - number of parameters error");
            return Flow::kGoOn;
        }
        if (!playAnimation(st.args[0], st.args[1], argOr(i, st, 2, 0), argOr(i, st, 3, 25)))
            i.report(st.line, "no animation '" + st.args[0] + "' in " + _warp->picture);
        return Flow::kGoOn;
    });
    // Stop_Animbloc(animation, _, keep): no script calls it; with `keep` 0 it stops (0x43c4c0).
    in.define("stop_animbloc", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        // The other flag clears only a byte nothing reads (0x43c537).
        if (argOr(i, st, 2, 0) != 0)
            return Flow::kGoOn;
        for (size_t n = 0; n < _animations.size(); n++)
            if (fs::toLower(_animations[n].frames->name) == fs::toLower(st.args[0])) {
                _animations.erase(_animations.begin() + std::ptrdiff_t(n));
                break;
            }
        return Flow::kGoOn;
    });
}

void Game::defineMessageCommands() {
    // Display_Message(n[, seconds[, colour[, font, x, y, width, height]]]) (0x412740): no script
    // gives more than the time, and the font and the place are taken as not given.
    _interpreter.define("display_message", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        const int n = atoiArg(st, 0, 0);
        const MessageShown shown = showMessage(_messageList, n);
        if (shown.kind == MessageShown::Kind::kClear)
            _messages.clear();
        if (shown.kind != MessageShown::Kind::kShow)
            return Flow::kGoOn;
        // Noted with the time it's first shown if it has text, even with the messages off (0x412907).
        if (!shown.text->empty())
            _notebook.add(n - 1, localNow());
        if (!_messagesOn)
            return Flow::kGoOn;
        if (_messagesRead) {
            i.report(st.line, _messagesRead.message);
            _messagesRead = Error::success();
        }
        const float seconds = st.args.size() > 1 ? float(std::strtod(st.args[1].c_str(), nullptr)) : 5.0f;
        _messages.show(*shown.text, seconds, messageColour(atoiArg(st, 2, 0)));
        // Its voice, the one before stopped; most have none, and none is heard (0x412977 to 0x412afe).
        if (!_voice.empty()) {
            _sounds.stop(_voice);
            _looping.erase(fs::toLower(_voice));
        }
        char voice[32];
        std::snprintf(voice, sizeof voice, "data/EN/voice/%04d.wav", n);
        _voice = voice;
        (void)_sounds.play(_voice, 1, audio::SoundType::kSpeech, soundLevel());
        return Flow::kGoOn;
    });
}

void Game::defineSoundCommands() {
    Interpreter &in = _interpreter;
    // Sh_Play_Sound(file[, volume[, loops]]): the volume not used, the options' instead; `loops` 1 if not given and 0
    // over and over; one played over and over isn't started again until it's stopped (0x413270, 0x411a60).
    in.define("sh_play_sound", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        const int loops = atoiArg(st, 2, 1);
        const std::string name = fs::toLower(st.args[0]);
        if (_looping.count(name))
            return Flow::kGoOn;
        if (loops == 0)
            _looping.emplace(name, st.args[0]);
        if (Error err = _sounds.play(st.args[0], loops, audio::SoundType::kEffects, soundLevel()))
            i.report(st.line, err.message);
        return Flow::kGoOn;
    });
    // Play_Sound(file[, volume[, loops]]), the engine's own: the file as named, in the level's folder, the
    // game's working one (0x40b639); the volume in hundredths, 100 and `loops` 1 when not given, not the
    // options'; none kept as played over and over (0x4491f0).
    in.define("play_sound", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        const float volume = st.args.size() > 1 ? valueOf(i, st.args[1]) / 100 : 1.0f;
        const int loops = st.args.size() > 2 ? int(valueOf(i, st.args[2])) : 1;
        const int level = std::clamp(int(volume * float(audio::kMaxVolume)), 0, audio::kMaxBoostVolume);
        if (Error err = _sounds.play(st.args[0], loops, audio::SoundType::kEffects, level))
            i.report(st.line, err.message);
        return Flow::kGoOn;
    });
    in.define("sh_stop_sound", [this](Interpreter &, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        _sounds.stop(st.args[0]);
        _looping.erase(fs::toLower(st.args[0]));
        return Flow::kGoOn;
    });
    // Sh_Play_Music(file[, volume[, loops]]): `loops` 0 if not given; the music it played last
    // isn't started again, even once it's over, until Sh_Stop_Music (0x413530, 0x413620).
    in.define("sh_play_music", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty() || fs::toLower(_music) == fs::toLower(st.args[0]))
            return Flow::kGoOn;
        _music = st.args[0];
        _musicLoops = atoiArg(st, 2, 0);
        if (Error err = _sounds.playMusic(st.args[0], _musicLoops, musicLevel()))
            i.report(st.line, err.message);
        return Flow::kGoOn;
    });
    // Sh_Play_Movie(file[, track]): the level's file; `track` its sound's, 0 if not given (0x4138c0).
    in.define("sh_play_movie", [this](Interpreter &i, const Statement &st) {
        if (!st.args.empty())
            playMovie(i, st.line, _level, st.args[0], atoiArg(st, 1, 0));
        return Flow::kGoOn;
    });
    // Play_Movie(file): the file as named, from the game's folder (0x4473f0).
    in.define("play_movie", [this](Interpreter &i, const Statement &st) {
        if (!st.args.empty())
            playMovie(i, st.line, _game, st.args[0], 0);
        return Flow::kGoOn;
    });
    // Its argument isn't looked at (0x413870).
    in.define("sh_stop_music", [this](Interpreter &, const Statement &) {
        _sounds.stopMusic();
        _music.clear();
        return Flow::kGoOn;
    });
}

bool Game::playAnimation(const std::string &name, const std::string &variable, float value, float rate) {
    if (playing(name))
        return true;
    const VrAnimation *frames = _vr.animation(name);
    if (!frames || frames->frames.empty())
        return false;
    Animation a;
    a.frames = frames;
    a.variable = variable;
    a.value = value;
    a.secondsPerFrame = rate != 0 ? 1.0f / rate : 0.0f;
    // Its first frame goes on at once (0x43c468).
    if (nextFrame(a))
        _animations.push_back(std::move(a));
    return true;
}

void Game::defineItemCommands() {
    Interpreter &in = _interpreter;
    // Add_Item(item, n[, sound]): its name the line n of items.txt; with a third
    // word not 0, noise1.wav (0x411930).
    in.define("add_item", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 2)
            return Flow::kGoOn;
        const std::optional<Inventory::Change> change = _inventory.add(st.args[0], atoiArg(st, 1, 0));
        apply(change);
        if (change && atoiArg(st, 2, 0) != 0)
            if (Error err = _sounds.play("noise1.wav", 1, audio::SoundType::kEffects, soundLevel()))
                i.report(st.line, err.message);
        return Flow::kGoOn;
    });
    // Its number isn't read: 1 (0x411c70).
    in.define("add_invisible_item", [this](Interpreter &, const Statement &st) {
        if (!st.args.empty())
            apply(_inventory.add(st.args[0], 1, Inventory::Added::kInvisible));
        return Flow::kGoOn;
    });
    in.define("remove_item", [this](Interpreter &, const Statement &st) {
        if (!st.args.empty())
            apply(_inventory.remove(st.args[0]));
        return Flow::kGoOn;
    });
    in.define("take_item", [this](Interpreter &, const Statement &st) {
        if (!st.args.empty())
            apply(_inventory.take(st.args[0]));
        return Flow::kGoOn;
    });
    // Use_Item(item[, consume]): `consume` 1 when not given (0x411ea0).
    in.define("use_item", [this](Interpreter &, const Statement &st) {
        if (!st.args.empty())
            apply(_inventory.use(st.args[0], atoiArg(st, 1, 1) != 0));
        return Flow::kGoOn;
    });
    // Its words aren't read: the scripts write `drop_item(I_YELLOW_STICK)` (0x411d60).
    in.define("drop_item", [this](Interpreter &, const Statement &) {
        apply(_inventory.drop());
        return Flow::kGoOn;
    });
    in.define("resurrect_item", [this](Interpreter &, const Statement &st) {
        for (const std::string &name : st.args)
            apply(_inventory.resurrect(name));
        return Flow::kGoOn;
    });
    in.define("name_item", [this](Interpreter &, const Statement &st) {
        if (st.args.size() >= 2 && _inventory.rename(st.args[0], st.args[1]))
            carryHeld();
        return Flow::kGoOn;
    });
    // Cursor_Item(item, state, n): the pointer by the item's state (0x411de0, 0x421700).
    in.define("cursor_item", [this](Interpreter &, const Statement &st) {
        if (st.args.size() < 3)
            return Flow::kGoOn;
        const Item *item = _inventory.find(st.args[0]);
        if (const auto chosen = _pointers.chooseByItem(item ? std::optional<int>(item->state) : std::nullopt,
                                                       atoiArg(st, 1, -1), atoiArg(st, 2, 0)))
            (chosen->first == Pointers::kOnTest ? _shTest : _shIdle) = chosen->second;
        return Flow::kGoOn;
    });
    // Animate_Items(item, animation[, item, animation...][, used]): each animation played if
    // its item is had, or with `used` not 0, used up (0x411f70, 0x421ed0).
    in.define("animate_items", [this](Interpreter &, const Statement &st) {
        const size_t pairs = st.args.size() / 2;
        const bool used = st.args.size() % 2 == 1 && atoiArg(st, st.args.size() - 1, 0) != 0;
        for (size_t p = 0; p < pairs; p++) {
            const Item *item = _inventory.find(st.args[2 * p]);
            if (item && (!used || item->state == (Item::kHad | Item::kUsedUp)))
                playAnimation(st.args[2 * p + 1], "", 1, 25);
        }
        return Flow::kGoOn;
    });
    in.define("lock", [this](Interpreter &, const Statement &) {
        _inventory.setLocked(true);
        return Flow::kGoOn;
    });
    in.define("unlock", [this](Interpreter &, const Statement &) {
        _inventory.setLocked(false);
        return Flow::kGoOn;
    });
    // Display(on[, panel[, 0, button, x, y]]): with all six and the third 0, the
    // panel's button moved, by its middle (0x412080).
    in.define("display", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty() || _panels.current() < 0)
            return Flow::kGoOn;
        const int given = atoiArg(st, 1, 0);
        const int panel = given != 0 ? given : _panels.current();
        if (panel >= Panels::kCount && _unknown.insert("display " + std::to_string(panel)).second)
            i.report(st.line, "panel " + std::to_string(panel) + " isn't known yet");
        const bool on = atoiArg(st, 0, 0) != 0;
        const bool done = display(panel, on);
        if ((done || (on && panel == _panels.current())) && st.args.size() == 6 && atoiArg(st, 2, 1) == 0)
            _panels.moveButton(panel, atoiArg(st, 3, 0), atoiArg(st, 4, 0), atoiArg(st, 5, 0));
        return Flow::kGoOn;
    });
}

void Game::choosePointer(int kind, int n) {
    _pointers.choose(kind, n);
    (kind == Pointers::kOnTest ? _shTest : _shIdle) = n;
}

void Game::menuPointers() {
    choosePointer(Pointers::kOnIdle, 0);
    choosePointer(Pointers::kOnTest, 1);
}

bool Game::display(int panel, bool on) {
    const int was = _panels.current();
    if (on) {
        // While locked no panel is shown; taking one away still is (0x40c487).
        if (_inventory.locked() || !_panels.show(panel))
            return false;
        _sprites.hideScreen();
        _messages.hide();
        if (setsPointers(panel))
            menuPointers();
        // The panel shown before is taken away first, by its event 5, so a menu shown from another goes back
        // to the room on the way, its first lines run again; then a panel with a warp of its own goes to it, by
        // event 3 (0x40c4f4, 0x4277b0).
        if (was >= 0 && !Panels::warpOf(was).empty())
            _panelEvents.emplace_back();
        if (!Panels::warpOf(panel).empty())
            _panelEvents.emplace_back(Panels::warpOf(panel));
        carryForPanel();
        return true;
    }
    // Taking a panel away forgets the panels' press until the next (0x40c5d1): the letters closed with the
    // hand over the frame's bag don't open the inventory.
    _pressLost = _left || _right;
    if (!_panels.hide())
        return false;
    _sprites.hideScreen();
    _messages.hide();
    // And back, by its event 5; the panel under it shown again, by its event 3 (0x40c58d, 0x40c626).
    if (!Panels::warpOf(was).empty())
        _panelEvents.emplace_back();
    if (const int under = _panels.current(); under >= 0 && !Panels::warpOf(under).empty())
        _panelEvents.emplace_back(Panels::warpOf(under));
    carryForPanel();
    return true;
}

void Game::defineMenuCommands() {
    Interpreter &in = _interpreter;
    // The letters' pictures, each by its file and its sprite's name, and each sprite's variable set
    // to what the last level's end kept for it, if anything (0x412650).
    in.define("load_letters", [this](Interpreter &i, const Statement &st) {
        bool reported = false;
        for (const auto &[file, name] : kLetters)
            if (Error err = _sprites.load(_game, name, std::string("data/EN/Sprites/Letters/") + file + ".tga",
                                          std::nullopt, std::nullopt);
                err && !reported) {
                i.report(st.line, err.message);
                reported = true;
            }
        for (size_t n = 0; n < kLetters.size(); n++)
            if (_letterValues[n] >= 0)
                i.setVariable(kLetters[n].second, _letterValues[n]);
        return Flow::kGoOn;
    });
    // Main_Menu: the script ended, and the game back at its menu (0x412390).
    in.define("main_menu", [this](Interpreter &i, const Statement &) {
        _toMenu = true;
        i.endScript();
        return Flow::kStop;
    });
    in.define("exit_game", [this](Interpreter &i, const Statement &) {
        _quit = true;
        i.endScript();
        return Flow::kStop;
    });
}

void Game::defineSaveCommands() {
    Interpreter &in = _interpreter;
    // Not while a game loaded waits, so a level left for it doesn't write over it (0x412400).
    in.define("save_context", [this](Interpreter &, const Statement &) {
        if (!_loadPending)
            saveContext();
        return Flow::kGoOn;
    });
    // Only in the level a game was loaded for, which it then is in (0x412440, 0x40f0c0).
    in.define("load_context", [this](Interpreter &, const Statement &) {
        if (_loadPending && int(_context.level) == _levelNumber)
            loadContext();
        return Flow::kGoOn;
    });
}

void Game::definePuzzleCommands() {
    Interpreter &in = _interpreter;
    // Create_Puzzle(status, mode, steps...) (0x42ff40).
    in.define("create_puzzle", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 3) {
            i.report(st.line, st.name + " - number of parameters error");
            return Flow::kGoOn;
        }
        _puzzles.create(st.args[0], int(valueOf(i, st.args[1])), {st.args.begin() + 2, st.args.end()});
        return Flow::kGoOn;
    });
    // Puzzle_Solution(status, values...): no script has it.
    in.define("puzzle_solution", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 2)
            return Flow::kGoOn;
        std::vector<int> values;
        for (size_t n = 1; n < st.args.size(); n++)
            values.push_back(int(valueOf(i, st.args[n])));
        if (!_puzzles.setSolution(st.args[0], values))
            i.report(st.line, "no puzzle '" + st.args[0] + "'");
        return Flow::kGoOn;
    });
    // Set_Puzzle(step[, value]), the value 1 when not given (0x430480).
    in.define("set_puzzle", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        const int value = st.args.size() >= 2 ? int(valueOf(i, st.args[1])) : 1;
        if (!_puzzles.set(i, st.args[0], value))
            i.report(st.line, "no puzzle has the step '" + st.args[0] + "'");
        return Flow::kGoOn;
    });
    // Item_Puzzle(step, item): the step done if the item is in the hand, which it stays in (0x430480).
    in.define("item_puzzle", [this](Interpreter &i, const Statement &st) {
        if (!checkArgs(i, st, 2))
            return Flow::kGoOn;
        const Item *item = _inventory.find(st.args[1]);
        if (item && item->state == (Item::kHad | Item::kInHand) && !_puzzles.set(i, st.args[0], std::nullopt))
            i.report(st.line, "no puzzle has the step '" + st.args[0] + "'");
        return Flow::kGoOn;
    });
    // Gauge_Show(progress, seconds[, warp]) (0x41c940); Gauge_Hide's words aren't read (0x41cca0).
    in.define("gauge_show", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 2) {
            i.report(st.line, st.name + " - number of parameters error");
            return Flow::kGoOn;
        }
        showGauge(st.args[0], valueOf(i, st.args[1]), st.args.size() >= 3 ? st.args[2] : "");
        return Flow::kGoOn;
    });
    in.define("gauge_hide", [this](Interpreter &, const Statement &) {
        _gauge.hide();
        return Flow::kGoOn;
    });
    // Timer_Start(variable, seconds, target, endEvent, frameEvent) (0x41cb10).
    in.define("timer_start", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 5) {
            i.report(st.line, st.name + " - number of parameters error");
            return Flow::kGoOn;
        }
        _timers.start(i, Timer{st.args[0], valueOf(i, st.args[1]), valueOf(i, st.args[2]), int(valueOf(i, st.args[3])),
                               int(valueOf(i, st.args[4]))});
        return Flow::kGoOn;
    });
    // Listen_Anim(variable, event) (0x402b90): the variable set to 0, and the event run once it isn't, as
    // Play_Animbloc sets its result at its end. Stop_Listen_Anim drops the last of that name (0x402cc0).
    in.define("listen_anim", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 2)
            return Flow::kGoOn;
        _listeners.push_back({st.args[0], int(valueOf(i, st.args[1]))});
        i.setVariable(st.args[0], 0);
        return Flow::kGoOn;
    });
    in.define("stop_listen_anim", [this](Interpreter &, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        for (size_t n = _listeners.size(); n-- > 0;)
            if (_listeners[n].variable == st.args[0]) {
                _listeners.erase(_listeners.begin() + std::ptrdiff_t(n));
                break;
            }
        return Flow::kGoOn;
    });
    // Mouse_Clip: the letter carried (LETTER_NUMBER) put in the board's box under the pointer, or with none
    // the box emptied; the sentence made, LETTER_VICTORY set (0x4139e0, 0x4340a0). The board is game.exe's.
    in.define("mouse_clip", [this](Interpreter &i, const Statement &st) {
        if (!_letterBoard.hasBoxes()) {
            std::vector<uint8_t> exe;
            const std::optional<std::filesystem::path> file = fs::findFile(_game, "game.exe");
            if (!file || !readFile(*file, exe))
                i.report(st.line, "no game.exe in " + _game.string() + " for the letters' board");
            else if (Error err = _letterBoard.read(exe))
                i.report(st.line, err.message);
        }
        placeLetter();
        return Flow::kGoOn;
    });
    in.define("exit_mouse_clip", [this](Interpreter &, const Statement &) {
        _letterBoard.clear();
        return Flow::kGoOn;
    });
    // Console_Message(0, word): the word's value written to the game's report (0x4122c0, its +0xe4); any other
    // first word, nothing. Level 4's hole has three.
    in.define("console_message", [](Interpreter &i, const Statement &st) {
        if (st.args.size() >= 2 && int(std::atof(st.args[0].c_str())) == 0) {
            char text[64];
            std::snprintf(text, sizeof text, " = %.2f", double(valueOf(i, st.args[1])));
            i.report(st.line, "[VAR]: " + st.args[1] + text);
        }
        return Flow::kGoOn;
    });
    in.define("timer_stop", [this](Interpreter &, const Statement &st) {
        if (!st.args.empty())
            _timers.stop(st.args[0]);
        return Flow::kGoOn;
    });
}

void Game::defineGriddlersCommands() {
    Interpreter &in = _interpreter;
    // Griddlers_Open: the grid cleared, and its pieces read from the level's folder (0x41d560). The
    // picture to make is game.exe's own, read from it once.
    in.define("griddlers_open", [this](Interpreter &i, const Statement &st) {
        if (!_griddlers.hasPattern()) {
            std::vector<uint8_t> exe;
            const std::optional<std::filesystem::path> file = fs::findFile(_game, "game.exe");
            if (!file || !readFile(*file, exe))
                i.report(st.line, "no game.exe in " + _game.string() + " for the griddlers' picture");
            else if (Error err = _griddlers.readPattern(exe))
                i.report(st.line, err.message);
        }
        _griddlers.open();
        for (size_t n = 0; n < _pieces.size(); n++) {
            const std::string name = "piece" + std::to_string(n) + ".tga";
            std::vector<uint8_t> data;
            const std::optional<std::filesystem::path> file = fs::findFile(_level, name);
            if (!file || !readFile(*file, data) || decodePicture(data, _pieces[n], _colour))
                i.report(st.line, "Couldn't read " + name);
        }
        return Flow::kGoOn;
    });
    // Its picture's file let go; the sprite stays (0x41d870).
    in.define("griddlers_close", [](Interpreter &, const Statement &) { return Flow::kGoOn; });
    // Griddlers_Click(mode): the right button alone undoes (0x41dee0, 0x41dbc0).
    in.define("griddlers_click", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        const int mode = int(valueOf(i, st.args[0]));
        clickGriddlers(_right && !_left ? Griddlers::kUndo : mode, true);
        return Flow::kGoOn;
    });
    in.define("griddlers_draw", [this](Interpreter &, const Statement &) {
        drawGriddlers();
        return Flow::kGoOn;
    });
    in.define("griddlers_cheat", [this](Interpreter &, const Statement &) {
        _griddlers.cheat([this] { return random(); });
        return Flow::kGoOn;
    });
}

void Game::clickGriddlers(int mode, bool start) {
    const auto place = pointerPlace(_look, kWidth, kHeight);
    if (!place)
        return;
    if (!_griddlers.click(mode, int(place->first), int(place->second), _left || _right, start))
        return;
    drawGriddlers();
    // Solved: test 33, from inside the click (0x41dd9e).
    if (_griddlers.solved() && _warp)
        _interpreter.event(*_warp, 33, 2);
}

void Game::drawGriddlers() {
    // Made afresh and shown by its top left in screen slot 0 (0x41daa0).
    if (Error err = _sprites.add("SPRITE_PIECES", _griddlers.draw(_pieces[0], _pieces[1]), 0, std::pair(0, 0)))
        _reports.push_back(err.message);
    Shown place;
    place.x = Griddlers::kLeft;
    place.y = Griddlers::kTop;
    _sprites.show(false, 0, "SPRITE_PIECES", place);
}

int Game::random() {
    // As MSVCRT's rand(), which game.exe imports and never seeds (it has no srand). The cheat's is its only call
    // (0x41de7c), so the numbers go on from one cheat to the next for as long as the game runs.
    _seed = _seed * 214013u + 2531011u;
    return int((_seed >> 16) & 0x7fff);
}

void Game::loadStartSprites() {
    // The game's own, which the scripts show by name (0x4095d3, 0x40962c); its UserMsg ones have no
    // files in the release. One missing is reported where a script shows it.
    for (const auto &[name, file] : {std::pair{"GameFailed", "data/EN/Sprites/GameFailedTransp.tga"},
                                     std::pair{"Loading", "data/EN/Sprites/Loading.tga"}})
        (void)_sprites.load(_game, name, file, std::nullopt, std::nullopt);
}

void Game::loadGauge() {
    // Its pictures are the game's (0x41c870).
    for (int n = 0; n < Gauge::kFrames; n++) {
        char down[48];
        char appear[64];
        std::snprintf(down, sizeof down, "data/timer/timerdown/gauge%02d.tga", n);
        std::snprintf(appear, sizeof appear, "data/timer/timerappear/CapsuleRotateCrop%04d.tga", n);
        if (Error err = _sprites.load(_game, "gauge", down, n, std::nullopt))
            _reports.push_back(err.message);
        if (Error err = _sprites.load(_game, "gaugeappear", appear, n, std::nullopt))
            _reports.push_back(err.message);
    }
}

void Game::showGauge(const std::string &progress, float seconds, const std::string &warp) {
    if (!_gauge.shown())
        loadGauge();
    _gauge.show(progress, seconds, warp);
    // Its first frame, then its last held until the gauge moves: frames 0 to 0, then back to 10 (0x41c9f5).
    Shown place;
    place.x = Gauge::kX;
    place.y = Gauge::kY;
    place.first = 0;
    place.last = 0;
    place.loop = Gauge::kFrames - 1;
    place.rate = 10;
    _sprites.show(false, Gauge::kSlot, "gaugeappear", place);
}

void Game::stepTimers(float seconds) {
    // As the frame's hook runs them (0x427210). The gauge counts only under the frame, its button or the plain
    // panel, 10 (0x41c5cb): a menu over the game stops it, and so does none at all, −1 (0x47ce18).
    const int panel = _panels.current();
    const bool paused = panel != Panels::kButton && panel != Panels::kFrame && panel != 10;
    const Gauge::Tick tick =
        _gauge.step(_interpreter, seconds, paused, [this](float elapsed) { return torchesCallback(elapsed); });
    if (tick.empty) {
        _sprites.hide(false, Gauge::kSlot);
    } else if (tick.frame) {
        Shown place;
        place.x = Gauge::kX;
        place.y = Gauge::kY;
        place.first = *tick.frame;
        place.last = *tick.frame;
        place.frame = float(*tick.frame);
        _sprites.show(false, Gauge::kSlot, "gauge", place);
    }
    if (tick.full) {
        if (_gauge.warp().empty() && _gauge.event() >= -1)
            _interpreter.event(*_warp, _gauge.event(), 2);
        else if (_pending.empty())
            _pending = _gauge.warp();
    }
    _timers.step(_interpreter, seconds, [this](int n) {
        if (_warp)
            _interpreter.event(*_warp, n, 2);
    });
    stepListeners();
    // The griddlers' drag last (0x41df90).
    if (_griddlers.dragging())
        clickGriddlers(_griddlers.dragMode(), false);
}

void Game::placeLetter() {
    const std::optional<std::pair<float, float>> at = pointerPlace(_look, kWidth, kHeight);
    const int box = at ? _letterBoard.boxAt(int(at->first), int(at->second)) : -1;
    if (box < 0)
        return;
    const int letter = int(_interpreter.variable("LETTER_NUMBER").value_or(-1));
    if (letter < 0) {
        _sprites.hide(false, box);
        _letterBoard.set(box, -1);
    } else {
        // At the box's middle, the letter's sprite named by its number (0x434129).
        const LetterBoard::Box &b = _letterBoard.box(box);
        Shown place;
        place.x = float((b.left + b.right) / 2);
        place.y = float((b.top + b.bottom) / 2);
        place.loop = 0;
        _sprites.show(false, box, std::to_string(letter), place);
        _letterBoard.set(box, letter);
        _interpreter.setVariable("LETTER_NUMBER", -1);
        _pointers.drop();
        _carried.clear();
    }
    if (_letterBoard.solved())
        _interpreter.setVariable("LETTER_VICTORY", 1);
}

void Game::stepListeners() {
    // Only the first whose variable has been set, each frame (0x402a70).
    for (size_t n = 0; n < _listeners.size(); n++) {
        if (_interpreter.variable(_listeners[n].variable).value_or(0) == 0)
            continue;
        const int event = _listeners[n].event;
        _listeners.erase(_listeners.begin() + std::ptrdiff_t(n));
        if (_warp)
            _interpreter.event(*_warp, event, 2);
        return;
    }
}

void Game::saveContext() {
    // A level's (0x40ef50): its variables, the options, the warp the general menu was opened from, the view.
    if (_levelNumber < 0)
        return;
    _context.level = uint32_t(_levelNumber);
    for (SavedVariable &v : _levelVariables[size_t(_levelNumber)])
        v.value = _interpreter.variable(v.name).value_or(-1.0f);
    _contextMessagesOn = _messagesOn;
    _context.musicVolume = _musicVolume;
    _context.soundVolume = _soundVolume;
    _context.filter = uint32_t(_filter);
    if (!_menuWarp.empty())
        _context.warp = _menuWarp;
    _context.yaw = _look.view().yaw;
    _context.pitch = _look.view().pitch;
    _context.zoom = _look.view().fov;
}

void Game::loadContext() {
    // In 0x40f0c0's order; a value below 0 is one not known when saved.
    for (const SavedVariable &v : _levelVariables[_context.level])
        if (v.value >= 0)
            _interpreter.setVariable(v.name, v.value);
    _messagesOn = _contextMessagesOn;
    // The volumes kept for the sounds to come, though their sliders are never shown (0x40f176, 0x40f186).
    _musicVolume = _context.musicVolume;
    _soundVolume = _context.soundVolume;
    _interpreter.setVariable("MUSIC", _context.musicVolume * 100);
    // As the slider would set it, a mode past the last taken as the last (0x403cb5).
    _filter = int(std::min<uint32_t>(_context.filter, 2));
    _shIdle = int(_context.onIdle);
    _shTest = int(_context.onTest);
    _pointers.choose(Pointers::kOnIdle, _shIdle);
    _pointers.choose(Pointers::kOnTest, _shTest);
    _carried = _context.carried;
    const Sprite *sprite = _carried.empty() ? nullptr : _sprites.find(_carried);
    if (sprite && _context.carriedFrame < sprite->frames.size()) {
        _carriedX = int(_context.carriedX);
        _carriedY = int(_context.carriedY);
        _carriedFrame = int(_context.carriedFrame);
        _pointers.carry(sprite->frames[_context.carriedFrame], _carriedX, _carriedY);
    } else {
        _carried.clear();
        _pointers.drop();
    }
    if (!_context.warp.empty()) {
        _contextWarp = _context.warp;
        _viewAfter = ViewAngles{_context.yaw, _context.pitch, 0, _context.zoom};
    }
    // The messages' times only if the level's list is the one saved with.
    if (_context.timesLeft.size() == _messageList.size())
        for (size_t n = 0; n < _messageList.size(); n++)
            if (_messageList[n].counted)
                _messageList[n].timesLeft = _context.timesLeft[n];
    // The sounds and the music by events 10 and 11, after the warp's and the panels' (0x40f2af, 0x40f2be).
    _soundsPending = true;
    if (_context.gauge.shown)
        loadGauge();
    _gauge.restore(_context.gauge);
    _loadPending = false;
    _resetAtEnd = true;
    _interpreter.setVariable("MUSIC_TYPE", 1);
    _interpreter.setVariable("LOADMODE", 1);
}

void Game::restoreSounds() {
    // What plays over and over now stopped, the room gone back to on the way included: only the save's plays.
    for (const auto &looping : _looping)
        _sounds.stop(looping.second);
    _looping.clear();
    for (const SavedSound &sound : _context.sounds) {
        const std::string file = fileOf(sound.path);
        _looping.emplace(fs::toLower(file), file);
        if (Error err = _sounds.play(file, 0, audio::SoundType::kEffects, soundLevel()))
            _reports.push_back(err.message);
    }
    _sounds.stopMusic();
    _music.clear();
    for (const SavedSound &music : _context.music) {
        const std::string file = fileOf(music.path);
        _music = file;
        _musicLoops = int(music.loops);
        if (Error err = _sounds.playMusic(file, _musicLoops, musicLevel()))
            _reports.push_back(err.message);
    }
}

std::string shortWindowsFolder(const std::string &folder) {
    std::string path = folder;
    std::replace(path.begin(), path.end(), '/', '\\');
    if (fs::toLower(path).ends_with("game.exe"))
        path.resize(path.size() - 8);
    std::string out;
    size_t at = 0;
    while (at < path.size()) {
        size_t end = path.find('\\', at);
        if (end == std::string::npos)
            end = path.size();
        const std::string name = path.substr(at, end - at);
        at = end + 1;
        if (name.empty())
            continue;
        if ((out.empty() && name.size() == 2 && name[1] == ':') || isShortName(name)) {
            out += name + "\\";
            continue;
        }
        const size_t dot = name.rfind('.');
        std::string base;
        std::string extension;
        for (size_t i = 0; i < name.size(); i++) {
            const char c = name[i];
            if (c == ' ' || (c == '.' && i != dot))
                continue;
            std::string &to = dot != std::string::npos && i > dot ? extension : base;
            if (c != '.')
                to += std::strchr("+,;=[]", c) ? '_' : char(std::toupper(static_cast<unsigned char>(c)));
        }
        out += base.substr(0, 6) + "~1";
        if (!extension.empty())
            out += "." + extension.substr(0, 3);
        out += "\\";
    }
    return out;
}

void Game::setOriginalFolder(const std::string &windowsFolder) {
    _originalFolderSet = !windowsFolder.empty();
    _soundRoot = _originalFolderSet ? shortWindowsFolder(windowsFolder) : kInstalledRoot;
}

void Game::setSaveFolder(const std::filesystem::path &folder) {
    _saveFolder = folder;
    scanSlots();
}

void Game::scanSlots() {
    for (int n = 0; n < kSaveSlots; n++) {
        _slots[size_t(n)].reset();
        _slotPictures[size_t(n)] = {};
        if (_saveFolder.empty())
            continue;
        const std::string name = "Slot" + std::to_string(n);
        std::vector<uint8_t> data;
        SaveSlot slot;
        if (!readFile(_saveFolder / (name + ".sav"), data) || !readSaveSlot(data, slot))
            continue;
        _slots[size_t(n)] = slot;
        // Its picture by the name in it (0x431bf0); one larger than the screen is damaged, and left out,
        // before it takes the memory: a TGA has its width at 12 and its height at 14.
        const auto file = fs::findFile(_saveFolder, slot.file + ".tga");
        if (file && readFile(*file, data) && data.size() >= 16 && readLE16(&data[12]) <= kWidth &&
            readLE16(&data[14]) <= kHeight)
            (void)decodePicture(data, _slotPictures[size_t(n)], _colour); // none, if it can't be read
    }
}

void Game::takeShot() {
    // The screen as Windows has it (0x40b910), its 5-6-5 widened by repeating the top bits as the screen's
    // is here (so the recordings show; systems/saves.md), made 135 x 120 (0x435ce0): each pixel the average
    // of a block 640 / 135 by 480 / 120 pixels, both rounded down, from the top left, so the screen's last
    // 100 columns are left out. Its alpha is a sum begun at 255 and, the screen having none, not divided:
    // 255 + 16 x 255 kept in a byte.
    constexpr int kBlockWidth = kWidth / kShotWidth;
    constexpr int kBlockHeight = kHeight / kShotHeight;
    constexpr int kBlock = kBlockWidth * kBlockHeight;
    constexpr auto kAlpha = uint8_t((255 + kBlock * 255) & 0xff);
    Surface screen;
    screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
    draw(screen);
    _shot = image::Image{kShotWidth, kShotHeight, std::vector<uint8_t>(size_t(kShotWidth) * kShotHeight * 4)};
    for (int y = 0; y < kShotHeight; y++)
        for (int x = 0; x < kShotWidth; x++) {
            std::array<int, 3> sum{};
            for (int dy = 0; dy < kBlockHeight; dy++) {
                const uint8_t *row = screen.pixels.data() + size_t(y * kBlockHeight + dy) * size_t(screen.pitch);
                for (int dx = 0; dx < kBlockWidth; dx++)
                    for (size_t c = 0; c < 3; c++)
                        sum[c] += row[size_t(x * kBlockWidth + dx) * 4 + c];
            }
            uint8_t *p = _shot.pixel(x, y);
            for (size_t c = 0; c < 3; c++)
                p[c] = uint8_t(sum[c] / kBlock);
            p[3] = kAlpha;
        }
}

SaveGame Game::saved() {
    // 0x40f5e0: the context taken afresh, whatever's waiting.
    apply(_inventory.drop());
    saveContext();
    SaveGame save = _context;
    save.variables = _levelVariables[_context.level];
    save.onTest = uint32_t(_shTest);
    save.onIdle = uint32_t(_shIdle);
    save.carried = _carried;
    save.carriedX = uint32_t(_carriedX);
    save.carriedY = uint32_t(_carriedY);
    save.carriedFrame = uint32_t(_carriedFrame);
    // The game keys its sounds by their path, its folder's, the level's name in its table and the file's
    // (0x413270, 0x47dc8c; 0x47dae8), and finds one by all of it (_stricmp, 0x411a9d): so its folder's as
    // the game would have it, for a save it loads to stop and not start twice what's playing.
    const std::string folder = _soundRoot + "\\Level" + std::to_string(_levelNumber + 1) + "\\";
    save.sounds.clear();
    for (const auto &looping : _looping)
        save.sounds.push_back({folder + looping.second, _soundVolume, 0});
    save.music.clear();
    if (!_music.empty())
        save.music.push_back({folder + _music, _musicVolume, uint32_t(_musicLoops)});
    save.gauge = _gauge.saved();
    save.torches = _torches;
    save.puzzles = _puzzles.saved();
    save.timesLeft.clear();
    for (const Message &m : _messageList)
        save.timesLeft.push_back(m.counted ? m.timesLeft : -1);
    _inventory.save(save.shown, save.hidden);
    save.notebook.clear();
    for (const Notebook::Entry &e : _notebook.entries())
        save.notebook.push_back(noteOf(e));
    return save;
}

Error Game::save(int n) {
    if (_saveFolder.empty())
        return Error::fail("there's no folder to save in");
    if (_levelNumber < 0)
        return Error::fail("a game is saved only in a level");
    SaveGame save = saved();
    // Its user is its place among the games saved, which nothing shows (0x432a80).
    int used = 0;
    for (int m = 0; m < n; m++)
        used += _slots[size_t(m)] ? 1 : 0;
    const std::tm now = localNow();
    save.slot.user = "User" + std::to_string(used);
    save.slot.file = "Slot" + std::to_string(n);
    save.slot.month = uint32_t(now.tm_mon + 1);
    save.slot.day = uint32_t(now.tm_mday);
    save.slot.year = uint32_t(now.tm_year + 1900);
    save.slot.hour = uint32_t(now.tm_hour);
    save.slot.minute = uint32_t(now.tm_min);
    // The picture: the screen where the menu's is dark (0x436ae0), the level and the time on it in white.
    image::Image picture = _shot;
    if (picture.rgba.empty())
        picture = image::Image{kShotWidth, kShotHeight, std::vector<uint8_t>(size_t(kShotWidth) * kShotHeight * 4)};
    const image::Image &menu = _panels.menuClear();
    const auto [mx, my] = Panels::slotMiddle(n);
    for (int y = 0; y < picture.h; y++)
        for (int x = 0; x < picture.w; x++) {
            const int bx = mx - 67 + x;
            const int by = my - 60 + y;
            if (bx < 0 || by < 0 || bx >= menu.w || by >= menu.h)
                continue;
            const uint8_t *b = menu.pixel(bx, by);
            const float a = float((b[0] + b[1] + b[2] + b[3]) / 4);
            const float t = a <= 70 ? 0.0f : a >= 110 ? 1.0f : (a - 70) / 40;
            uint8_t *p = picture.pixel(x, y);
            for (int c = 0; c < 4; c++)
                p[c] = uint8_t(float(p[c]) * (1 - t) + float(b[c]) * t);
        }
    char caption[64];
    std::snprintf(caption, sizeof caption, "Level %d %d/%d/%d %02d:%02d", _levelNumber + 1, save.slot.month,
                  save.slot.day, save.slot.year, save.slot.hour, save.slot.minute);
    drawText(picture, _panels.slotFont(), caption, 0xffffff, 20, 35);
    std::error_code ec;
    std::filesystem::create_directories(_saveFolder, ec);
    if (!writeFile(_saveFolder / (save.slot.file + ".tga"), image::encodeTga(picture, true)) ||
        !writeFile(_saveFolder / (save.slot.file + ".sav"), writeSave(save)))
        return Error::fail("can't write " + (_saveFolder / save.slot.file).string());
    scanSlots();
    return Error::success();
}

Error Game::load(int n) {
    if (n < 0 || n >= kSaveSlots || !_slots[size_t(n)])
        return Error::fail("slot " + std::to_string(n) + " is empty");
    const std::filesystem::path file = _saveFolder / ("Slot" + std::to_string(n) + ".sav");
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return Error::fail("can't read " + file.string());
    SaveGame save;
    if (Error err = readSave(data, save))
        return Error::fail(file.string() + ": " + err.message);
    if (save.level >= uint32_t(kLevels))
        return Error::fail(file.string() + ": no level " + std::to_string(save.level + 1));
    // Its warp has to be one of its level's, or the player would be left in the first, which shows nothing.
    std::filesystem::path folder;
    Script script;
    if (Error err = readScript(_game, "level" + std::to_string(save.level + 1) + "/script.lst", folder, script))
        return Error::fail(file.string() + ": " + err.message);
    if (!save.warp.empty() && !script.warp(save.warp))
        return Error::fail(file.string() + ": no warp '" + save.warp + "' in level " + std::to_string(save.level + 1));
    // The items, the notebook, the puzzles and the torches at once; the rest for Load_Context (0x4103d0).
    _inventory.load(save.shown, save.hidden);
    carryHeld();
    _notebook.clear();
    for (const SavedNote &note : save.notebook)
        _notebook.add(int(note.message), timeOf(note));
    _puzzles.restore(save.puzzles);
    _torches = save.torches;
    _levelVariables[save.level] = save.variables;
    // Its game.exe's folder kept for the saves after it, so that copy of the game knows their sounds.
    std::vector<SavedSound> played = save.sounds;
    played.insert(played.end(), save.music.begin(), save.music.end());
    for (const SavedSound &sound : played)
        if (std::optional<std::string> root = rootOf(sound.path); root && !_originalFolderSet) {
            _soundRoot = *root;
            break;
        }
    _context = std::move(save);
    // The loading menu and the one under it closed (0x41141d).
    display(_panels.current(), false);
    display(_panels.current(), false);
    _loadPending = true;
    _resetAtEnd = false;
    const int to = int(_context.level);
    if (to == _levelNumber) {
        loadContext();
    } else {
        // LoadBack.vr ends the menu's script or the level, and the game goes on to the level loaded.
        _contextWarp = "LoadBack.vr";
        _levelNumber = _levelNumber < 0 ? to : to - 1;
    }
    return Error::success();
}

void Game::playMovie(Interpreter &in, int line, const std::filesystem::path &folder, const std::string &file,
                     int track) {
    const std::optional<std::filesystem::path> found = fs::findFile(folder, file);
    if (!found) {
        in.report(line, "no movie " + file);
        return;
    }
    if (_moviePlayer)
        _moviePlayer(*found, track);
}

void Game::clickButton(const Button &button) {
    const std::string &name = button.name;
    const int panel = _panels.current();
    if (name == "inventory") {
        display(Panels::kInventory, true);
    } else if (name == "notebook") {
        // The frame's notebook opens the general menu, the warp and the screen kept for a save (0x427d00).
        if (_warp)
            _menuWarp = _warp->picture;
        takeShot();
        display(Panels::kGeneralMenu, true);
    } else if (name == "arrow2" || name == "arrow") {
        const bool up = name == "arrow2";
        if (panel == Panels::kNotebook)
            up ? _notebook.previous() : _notebook.next(_notebookEnd);
        else
            _inventory.scrollBy(up ? -1 : 1);
    } else if (name == "b_letters") {
        display(Panels::kLetters, true);
    } else if (name == "b_notes") {
        display(Panels::kNotebook, true);
    } else if (name == "b_options") {
        display(Panels::kOptions, true);
    } else if (name == "b_back" || name == "b_back2" || name == "b_back3") {
        display(panel, false);
    } else if (name == "b_load" || (name == "b_save" && panel == Panels::kGeneralMenu)) {
        // Each shows the slots as they are on the disc (0x4320e0).
        scanSlots();
        display(name == "b_load" ? Panels::kLoad : Panels::kSave, true);
    } else if (name == "check") {
        _messagesOn = !_messagesOn;
    } else if (name == "b_newgame") {
        // LoadBack.vr's End_Script ends the menu's script, and the game starts (0x42b470).
        display(panel, false);
        _pending = "LoadBack.vr";
    } else if (name == "b_credits") {
        playMovie(_interpreter, 0, _game, "credits.4xm", 0); // track 0 (0x42b438)
    } else if (name == "b_quit" || name == "b_quit2") {
        _panels.ask(Ask::kQuit); // 0x4293a0
        menuPointers();          // 0x42bc00
    } else if (name == "b_active") {
        // Each box's OK takes the box away first; leaving closes the window (0x40ac90, 0x40ac10, 0x40ac50).
        const Ask box = _panels.asking();
        _panels.ask(Ask::kNone);
        if (box == Ask::kQuit)
            _quit = true;
        else if (Error err = box == Ask::kSave ? save(_askedSlot) : load(_askedSlot)) {
            _reports.push_back(err.message);
            // The menu stays as it was, which alone would say nothing.
            _messages.show(box == Ask::kSave ? "The game can't be saved."
                                             : "This saved game is damaged and can't be loaded.",
                           5, messageColour(4));
        }
    } else if (name == "b_cancel") {
        _panels.ask(Ask::kNone); // 0x42bb30
    } else if ((panel == Panels::kMainMenu && name == "b_save") || name == "fake") {
        // They have nothing to do: the main menu's save (0x42a780), and the options' boxes for tips (0x429550).
    } else if (_unknown.insert("button " + name).second) {
        _reports.push_back("the " + name + " isn't there yet");
    }
}

void Game::refreshPanels() {
    // The options' refresh puts the slider on the filter's mode (0x42a460).
    _panels.setFilterStep(_filter);
    // Each panel's refresh shows the arrows that have somewhere to go (0x421f90, 0x42c6c0).
    _panels.setShown(Panels::kInventory, "arrow2", _inventory.canScrollUp());
    _panels.setShown(Panels::kInventory, "arrow", _inventory.canScrollDown());
    if (_panels.current() == Panels::kNotebook) {
        _notebookPage = image::Image{Notebook::kWidth, Notebook::kHeight,
                                     std::vector<uint8_t>(size_t(Notebook::kWidth) * Notebook::kHeight * 4)};
        _notebookEnd = drawNotebookPage(_notebookPage, _panels.font(), _notebook, _messageList, _notebook.start());
        reduceAsWritten(_notebookPage, _colour);
    }
    _panels.setShown(Panels::kNotebook, "arrow2", _notebook.page() > 0);
    _panels.setShown(Panels::kNotebook, "arrow", _notebookEnd < _notebook.entries().size());
}

void Game::apply(const std::optional<Inventory::Change> &change) {
    if (!change)
        return;
    _interpreter.setVariable(change->variable, change->value);
    carryHeld();
}

void Game::carryForPanel() {
    // The menus, the letters and the notebook let go of what the pointer carries, a save made there keeping
    // none (0x40c51c, 0x40c62e); the others carry the item in the hand.
    const int panel = _panels.current();
    if (panel == Panels::kGeneralMenu || panel == Panels::kLoad || panel == Panels::kSave ||
        panel == Panels::kLetters || panel == Panels::kNotebook) {
        _pointers.drop();
        _carried.clear();
        _carriedX = _carriedY = _carriedFrame = 0;
        return;
    }
    carryHeld();
}

void Game::carryHeld() {
    // The item in the hand is the sprite carried, 50 right of the pointer and 50 down, as a save keeps it;
    // with none, what was carried is taken off but kept for a save (0x422180, 0x4221f3).
    const Item *held = _inventory.held();
    const Sprite *sprite = held ? _sprites.find(held->name) : nullptr;
    if (held) {
        _carried = held->name;
        _carriedX = _carriedY = 50;
        _carriedFrame = held->frame;
    }
    if (sprite && size_t(held->frame) < sprite->frames.size())
        _pointers.carry(sprite->frames[size_t(held->frame)], 50, 50);
    else if (sprite && !sprite->frames.empty())
        _pointers.carry(sprite->frames[0], 50, 50);
    else
        _pointers.drop();
}

void Game::recordedPointers() {
    _pointers.choose(Pointers::kOnIdle, _shIdle);
    _pointers.choose(Pointers::kOnTest, _shTest);
    const Sprite *sprite = _carried.empty() ? nullptr : _sprites.find(_carried);
    if (sprite && size_t(_carriedFrame) < sprite->frames.size())
        _pointers.carry(sprite->frames[size_t(_carriedFrame)], _carriedX, _carriedY);
    else
        _pointers.drop();
}

bool Game::clickPanel(bool clicked) {
    // The panels' mouse is the buttons held each frame, either of them; let go is held at the frame before
    // and not now (0x437dc0, 0x40b240).
    // In the room, the frame and its button first put back the scripts' pointers and what they carry, so
    // the inventory's hand doesn't stay (0x427f0c, 0x42835c).
    if (_panels.current() == Panels::kFrame || _panels.current() == Panels::kButton)
        recordedPointers();
    if (_pressLost && !_left && !_right)
        _pressLost = false;
    const bool held = (_left || _right) && !_pressLost;
    const bool letGo = _heldBefore && !held;
    _heldBefore = held;
    const auto place = pointerPlace(_look, kWidth, kHeight);
    if (!place)
        return false;
    const int x = int(place->first);
    const int y = int(place->second);
    const int panel = _panels.current();
    if (panel == Panels::kInventory) {
        // Over an item, or with one in the hand, the hand; else the pipe (0x421920). Over a special item, the
        // hand with the wrench; over the parcel, only with nothing in the hand (0x423220, 0x425070).
        const Item *there = _inventory.inSlot(Inventory::slotAt(x, y));
        const bool had = there && there->state == Item::kHad;
        int idle = _inventory.held() || had ? 1 : 0;
        if (had && there->callback != ItemCallback::kNone &&
            (there->callback != ItemCallback::kPackage || !_inventory.held()))
            idle = 4;
        _pointers.choose(Pointers::kOnIdle, idle);
    } else if (panel == Panels::kMainMenu || panel == Panels::kGeneralMenu || panel == Panels::kOptions ||
               panel == Panels::kNotebook || panel == Panels::kLetters || panel == Panels::kLoad ||
               panel == Panels::kSave) {
        // The menus' idle pointer is the pipe, the hand over a button but the options' boxes for tips
        // (0x403a00, 0x429430).
        const Button *b = _panels.buttonAt(x, y);
        _pointers.choose(Pointers::kOnIdle, (b && b->name != "fake") || _panels.onSlider(x, y) ? 1 : 0);
    }
    // The buttons take a click when the mouse is let go over them, the frame after it was pressed at
    // the earliest; the press is theirs (0x404240).
    const bool asking = _panels.asking() != Ask::kNone;
    const bool overButton = _panels.buttonAt(x, y) != nullptr || _panels.onSlider(x, y);
    if (const Button *b = _panels.track(x, y, clicked || held))
        clickButton(*b);
    // The slider's step is the filter's mode (0x42a380: twice its value, rounded).
    _filter = _panels.filterStep();
    // With a box shown, the panel takes no mouse (0x40b28f).
    if (panel != Panels::kLoad && panel != Panels::kSave)
        _slotPressed = {};
    else if (!asking)
        clickSlots(x, y, held);
    if (!asking && letGo && panel == Panels::kInventory && Inventory::slotAt(x, y) >= 0)
        clickInventory(x, y);
    // A press over a button is the panel's (0x40b3d0); any other goes on to the hot spots, the
    // inventory's cells and the slots taking theirs as it's let go.
    return clicked && overButton;
}

void Game::clickSlots(int x, int y, bool held) {
    // A slot takes a click let go over it, pressed on it before; held off it, the press is lost, and
    // let go off it, kept (0x432110).
    const int over = Panels::slotAt(x, y);
    for (int n = 0; n < kSaveSlots; n++) {
        bool &pressed = _slotPressed[size_t(n)];
        if (n != over) {
            if (held)
                pressed = false;
            continue;
        }
        if (held) {
            pressed = true;
            continue;
        }
        if (!pressed)
            continue;
        pressed = false;
        // A used slot asks first; the saving menu saves in an empty one at once, the loading one does
        // nothing with it (0x432e60, 0x433630).
        const int panel = _panels.current();
        if (panel == Panels::kLoad && !_slots[size_t(n)])
            return;
        _askedSlot = n;
        if (_slots[size_t(n)]) {
            _panels.ask(panel == Panels::kSave ? Ask::kSave : Ask::kLoad);
            menuPointers();
        } else if (Error err = save(n))
            _reports.push_back(err.message);
        return;
    }
}

void Game::clickInventory(int x, int y) {
    // An item had that has a callback runs it first, the item in the hand or none given to it; it may take
    // the click, or the item clicked away, and the hand changed takes it too (0x421a2e, 0x423260).
    if (const Item *there = _inventory.inSlot(Inventory::slotAt(x, y));
        !_inventory.locked() && there && there->state == Item::kHad && there->combines != 0) {
        const std::string name = there->name;
        const Item *before = _inventory.held();
        const std::string held = before ? before->name : "";
        const int flags = runCallback(*there);
        if (flags & 2)
            apply(_inventory.remove(name));
        const Item *after = _inventory.held();
        if ((flags & 1) || held != (after ? after->name : ""))
            return;
    }
    apply(_inventory.click(x, y));
}

bool Game::goTo(const std::string &picture) {
    const Warp *to = _script.warp(picture);
    if (!to) {
        _reports.push_back("no warp '" + picture + "' in the script");
        return false;
    }
    if (_warp) {
        _history.insert(_history.begin(), _warp);
        if (_history.size() > kHistory)
            _history.pop_back();
    }
    _warp = to;
    _picture = {};
    _vr = {};
    _animations.clear();
    _sprites.hideWarp();
    _over = false;
    _spots.clear();
    std::vector<uint8_t> bytes;
    const std::optional<std::filesystem::path> vrPath = fs::findFile(_level, to->picture);
    if (!vrPath || !readFile(*vrPath, bytes)) {
        _reports.push_back("no picture " + to->picture);
    } else if (Error err = parseVr(bytes, _vr); err || (err = decodeVrPicture(_vr, _picture, _colour))) {
        _reports.push_back(to->picture + ": " + err.message);
        _picture = {};
        _vr = {};
    }
    // A .tst that isn't there, as the menus' warps name, leaves the warp no hot spots, unreported (0x446c80).
    if (!to->hotSpots.empty())
        if (const std::optional<std::filesystem::path> tst = fs::findFile(_level, to->hotSpots);
            tst && readFile(*tst, bytes))
            if (Error err = parseHotSpots(bytes, _spots))
                _reports.push_back(to->hotSpots + ": " + err.message);
    // A still is seen straight on; a panorama keeps the way the view looked.
    if (still()) {
        ViewAngles view;
        view.fov = _look.view().fov;
        _look.setView(view);
    }
    _look.setViewClip(360, 360);
    _interpreter.enter(*to);
    return true;
}

void Game::goPending() {
    for (int n = 0; n < kMostGotos; n++) {
        if (!_panelEvents.empty()) {
            const std::string to = _panelEvents.front();
            _panelEvents.erase(_panelEvents.begin());
            if (!to.empty()) {
                goTo(to);
                continue;
            }
            if (_history.empty())
                return;
            const Warp *back = _history.front();
            _history.erase(_history.begin());
            _pending.clear();
            const std::vector<const Warp *> rest = _history;
            goTo(back->picture);
            _history = rest; // going back isn't a step to go back from
            continue;
        }
        // A load's warp comes after the panels' ways back, as its events do (0x40d344, 0x41141d);
        // Load_Context's looks where the game did (0x40d421).
        if (!_contextWarp.empty()) {
            const std::string to = std::exchange(_contextWarp, {});
            if (!_warp || fs::toLower(to) != fs::toLower(_warp->picture))
                goTo(to);
            if (_viewAfter) {
                _look.setView(*std::exchange(_viewAfter, std::nullopt));
                _lookBefore = _look;
            }
            continue;
        }
        if (_soundsPending) {
            _soundsPending = false;
            restoreSounds();
            continue;
        }
        if (_pending.empty())
            return;
        // The warp the player is in is loaded again, its first lines run again (0x438af0).
        goTo(std::exchange(_pending, {}));
    }
    _reports.push_back("warps going on to others without end; the last is kept");
    _pending.clear();
}

int Game::spotUnderPointer() const {
    for (size_t n = 0; n < _spots.size(); n++)
        if (_spots[n].contains(_look.pointerYaw(), _look.pointerPitch()))
            return static_cast<int>(n);
    return -1;
}

void Game::step(bool clicked, float seconds) {
    _lookBefore = _look;
    _warpBefore = _warp;
    if (!_warp)
        return;
    _look.step(still(), kWidth, kHeight);
    // The view taken to have moved when any of its angles has, or the warp (0x43ecb0, 0x43f0c0).
    const ViewAngles view = _look.view();
    if (_warp != _lastWarp || view.yaw != _lastView.yaw || view.pitch != _lastView.pitch || view.fov != _lastView.fov)
        _stillFor = 0;
    else
        _stillFor += seconds;
    _lastView = view;
    _lastWarp = _warp;
    jumpKeys();
    std::vector<bool> inside(_spots.size());
    for (size_t n = 0; n < _spots.size(); n++)
        inside[n] = _spots[n].contains(_look.pointerYaw(), _look.pointerPitch());
    // The panel's buttons and the inventory's cells are taken to have a click before the hot spots.
    refreshPanels();
    if (clickPanel(clicked))
        clicked = false;
    refreshPanels();
    const Interpreter::Hovered spots = _interpreter.hover(*_warp, inside, clicked);
    // The sprites come after the hot spots, and a click a hot spot took doesn't reach them (0x43a9f1).
    const std::vector<bool> under =
        _sprites.under(_look.view(), kWidth, kHeight, _look.pointerYaw(), _look.pointerPitch());
    if (spots.flow != Flow::kStop)
        _interpreter.hover(*_warp, under, clicked && !spots.clickTaken, true);
    _over = std::find(inside.begin(), inside.end(), true) != inside.end() ||
            std::find(under.begin(), under.end(), true) != under.end();
    stepTimers(seconds);
    goPending();
    _messages.step(seconds);
    _sprites.step(seconds);
    stepAnimations(seconds);
    _sounds.step();
}

void Game::jumpKeys() {
    // Each frame after the look's keys, a key held with a warp goes there once, as Go_Back for
    // "_BACK" and as Goto_Warp for any other but the warp the player is in, by its name as written
    // (0x43f380, 0x438e00, 0x438af0).
    for (size_t k = 0; k < _keys.size(); k++) {
        if (!_keys[k] || _jumpKeys[k].empty())
            continue;
        _keys[k] = false;
        const std::string to = _jumpKeys[k];
        if (to == "_BACK")
            _panelEvents.emplace_back();
        else if (_warp && to != _warp->picture)
            goTo(to);
    }
}

bool Game::playing(std::string_view name) const {
    for (const Animation &a : _animations)
        if (fs::toLower(a.frames->name) == fs::toLower(name))
            return true;
    return false;
}

bool Game::nextFrame(Animation &animation) {
    if (Error err = applyVrFrame(animation.frames->frames[animation.next], _picture, _colour))
        _reports.push_back(_warp->picture + ": " + err.message);
    animation.next++;
    animation.since = 0;
    if (animation.next < animation.frames->frames.size())
        return true;
    _interpreter.setVariable(animation.variable, animation.value);
    return false;
}

void Game::stepAnimations(float seconds) {
    // At most a frame a step, the time since the last one counted afresh (0x43c550).
    for (size_t i = 0; i < _animations.size();) {
        Animation &a = _animations[i];
        a.since += seconds;
        if (a.since >= a.secondsPerFrame && !nextFrame(a))
            _animations.erase(_animations.begin() + std::ptrdiff_t(i));
        else
            i++;
    }
}

bool Game::filtering() const {
    // Mode 1 waits more than 0.025 s (0x47642c) from the view's last move.
    return _filter == 2 || (_filter == 1 && _stillFor > 0.025f);
}

void Game::draw(Surface &out, float between) const {
    ViewAngles view = _look.view();
    std::optional<std::pair<float, float>> place = pointerPlace(_look, out.w, out.h);
    // Between steps: the view drawn part of the way through the last one, not between two warps nor two ways
    // of pointing, which draw nothing alike; the pointer drawn where the mouse has put it since, not waiting.
    if (between < 1) {
        if (_warpBefore == _warp && _lookBefore.mode() == _look.mode()) {
            const ViewAngles &from = _lookBefore.view();
            view.yaw = turnBetween(from.yaw, view.yaw, between);
            view.pitch = turnBetween(from.pitch, view.pitch, between);
            view.fov = from.fov + (view.fov - from.fov) * between;
        }
        if (place && _look.mode() != PointerMode::kFollow) {
            const auto [x, y] = _look.pointerAhead();
            place = std::pair{(x + 1) * float(out.w) / 2, (y + 1) * float(out.h) / 2};
        }
    }
    if (_picture.rgba.empty()) {
        std::fill(out.pixels.begin(), out.pixels.end(), uint8_t(0));
    } else if (still()) {
        image::blit(out, _picture, 0, 0);
    } else {
        drawPanorama(_picture, view, out, filtering(), _colour);
    }
    // The message is a screen sprite of the game's own, under the scripts' (0x44bf90).
    _sprites.drawWarp(out, view);
    _panels.draw(out, PanelView{_inventory, _sprites, _notebookPage, _messagesOn, _slotPictures});
    _messages.draw(out);
    _sprites.drawScreen(out);
    if (!place)
        return;
    if (const Pointer *pointer = _pointers.shown(_over))
        drawPointer(out, *pointer, place->first, place->second, _colour);
    if (const Carried *carried = _pointers.carried())
        drawCarried(out, *carried, place->first, place->second, _colour);
}

std::vector<std::string> Game::takeReports() {
    std::vector<std::string> out = std::exchange(_reports, {});
    for (std::string &r : _interpreter.takeReports())
        out.push_back(std::move(r));
    return out;
}

} // namespace reluva::phoenixvr
