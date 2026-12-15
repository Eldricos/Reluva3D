// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/game.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/render/panorama.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <optional>
#include <utility>

namespace reluva::phoenixvr {

namespace {

// Go_Back's history holds ten warps (+0xa1d8).
constexpr size_t kHistory = 10;

// A chain of Sh_Goto_Warp longer than this is taken for a loop.
constexpr int kMostGotos = 16;

// An argument's value, or `otherwise` if it has none or isn't there, as the
// sprite commands take theirs.
float argOr(Interpreter &in, const Statement &st, size_t i, float otherwise) {
    if (i >= st.args.size())
        return otherwise;
    return in.evaluate(st.args[i]).value_or(otherwise);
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

} // namespace

Error Game::start(const std::filesystem::path &game, const std::string &level) {
    _game = game;
    const std::optional<std::filesystem::path> file = fs::findFile(game, level + "/script.lst");
    if (!file)
        return Error::fail("no " + level + "/script.lst in " + game.string());
    _level = file->parent_path();
    std::vector<uint8_t> bytes;
    if (!readFile(*file, bytes))
        return Error::fail("can't read " + file->string());
    if (Error err = parseScript(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), _script))
        return err;
    if (_script.warps.empty())
        return Error::fail(file->string() + " has no warp");
    _interpreter = Interpreter{};
    _interpreter.load(_script);
    defineCoreCommands(_interpreter);
    defineCommands();
    _look = Look{};
    _pointers = Pointers{};
    _sprites = Sprites{};
    _sounds = Sounds(_mixer);
    _sounds.setFolder(_level);
    _looping.clear();
    _music.clear();
    _voice.clear();
    _messagesRead = _messages.load(game);
    _messageList.clear();
    // The English release's (the language's folder, 0x48b9b4).
    if (const auto msgs = fs::findFile(_level, "data/EN/msgs.txt"); msgs && readFile(*msgs, bytes))
        _messageList = parseMessages(bytes);
    _warp = nullptr;
    _history.clear();
    goTo(_script.warps.front().picture);
    goPending();
    return Error::success();
}

void Game::defineCommands() {
    Interpreter &in = _interpreter;
    // Sh_Goto_Warp waits for its lines to end, which go on (0x412c40, by its event 3).
    in.define("sh_goto_warp", [this](Interpreter &i, const Statement &st) {
        if (checkArgs(i, st, 1) && _pending.empty())
            _pending = st.args[0];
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
    in.define("go_back", [this](Interpreter &, const Statement &) {
        _goBack = true;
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
        if (const std::optional<int> n = wholeArg(i, st, 1))
            _pointers.choose(st.args[0] == "_ON_TEST" ? Pointers::kOnTest : Pointers::kOnIdle, *n);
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
            _pointers.drop();
            return Flow::kGoOn;
        }
        const Sprite *sprite = _sprites.find(st.args[0]);
        const int frame = int(argOr(i, st, 4, 0));
        if (!sprite || frame < 0 || size_t(frame) >= sprite->frames.size()) {
            i.report(st.line, "no sprite '" + st.args[0] + "'");
            return Flow::kGoOn;
        }
        _pointers.carry(sprite->frames[size_t(frame)], int(std::lround(argOr(i, st, 1, 0))),
                        int(std::lround(argOr(i, st, 2, 0))));
        return Flow::kGoOn;
    });

    // Play_Animbloc(animation, variable, value, rate): the picture's animation played at `rate`
    // frames a second, and the variable set to `value` once its last frame is on (0x447410, 0x43c310).
    in.define("play_animbloc", [this](Interpreter &i, const Statement &st) {
        if (st.args.size() < 2) {
            i.report(st.line, st.name + " - number of parameters error");
            return Flow::kGoOn;
        }
        if (playing(st.args[0]))
            return Flow::kGoOn;
        const VrAnimation *frames = _vr.animation(st.args[0]);
        if (!frames || frames->frames.empty()) {
            i.report(st.line, "no animation '" + st.args[0] + "' in " + _warp->picture);
            return Flow::kGoOn;
        }
        Animation a;
        a.frames = frames;
        a.variable = st.args[1];
        a.value = argOr(i, st, 2, 0);
        const float rate = argOr(i, st, 3, 25);
        a.secondsPerFrame = rate != 0 ? 1.0f / rate : 0.0f;
        // Its first frame goes on at once (0x43c468).
        if (nextFrame(a))
            _animations.push_back(std::move(a));
        return Flow::kGoOn;
    });
    // Stop_Animbloc(animation, _, keep): no script calls it; with `keep` 0 it stops (0x43c4c0).
    in.define("stop_animbloc", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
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
        (void)_sounds.play(_voice, 1, audio::SoundType::kSpeech);
        return Flow::kGoOn;
    });
}

void Game::defineSoundCommands() {
    Interpreter &in = _interpreter;
    // Sh_Play_Sound(file[, volume[, loops]]): the volume not used, `loops` 1 if not given and 0
    // over and over; one played over and over isn't started again until it's stopped (0x413270, 0x411a60).
    in.define("sh_play_sound", [this](Interpreter &i, const Statement &st) {
        if (st.args.empty())
            return Flow::kGoOn;
        const int loops = atoiArg(st, 2, 1);
        const std::string name = fs::toLower(st.args[0]);
        if (_looping.count(name))
            return Flow::kGoOn;
        if (loops == 0)
            _looping.insert(name);
        if (Error err = _sounds.play(st.args[0], loops))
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
        if (st.args.empty() || _music == fs::toLower(st.args[0]))
            return Flow::kGoOn;
        _music = fs::toLower(st.args[0]);
        if (Error err = _sounds.playMusic(st.args[0], atoiArg(st, 2, 0)))
            i.report(st.line, err.message);
        return Flow::kGoOn;
    });
    // Its argument isn't looked at (0x413870).
    in.define("sh_stop_music", [this](Interpreter &, const Statement &) {
        _sounds.stopMusic();
        _music.clear();
        return Flow::kGoOn;
    });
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
    } else if (Error err = parseVr(bytes, _vr); err || (err = decodeVrPicture(_vr, _picture))) {
        _reports.push_back(to->picture + ": " + err.message);
        _picture = {};
        _vr = {};
    }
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
        if (_goBack) {
            _goBack = false;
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
        if (_pending.empty())
            return;
        const std::string to = std::exchange(_pending, {});
        if (_warp && fs::toLower(to) == fs::toLower(_warp->picture))
            continue;
        goTo(to);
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
    if (!_warp)
        return;
    _look.step(still(), kWidth, kHeight);
    std::vector<bool> inside(_spots.size());
    for (size_t n = 0; n < _spots.size(); n++)
        inside[n] = _spots[n].contains(_look.pointerYaw(), _look.pointerPitch());
    const Interpreter::Hovered spots = _interpreter.hover(*_warp, inside, clicked);
    // The sprites come after the hot spots, and a click a hot spot took doesn't reach them (0x43a9f1).
    const std::vector<bool> under =
        _sprites.under(_look.view(), kWidth, kHeight, _look.pointerYaw(), _look.pointerPitch());
    if (spots.flow != Flow::kStop)
        _interpreter.hover(*_warp, under, clicked && !spots.clickTaken, true);
    _over = std::find(inside.begin(), inside.end(), true) != inside.end() ||
            std::find(under.begin(), under.end(), true) != under.end();
    goPending();
    _messages.step(seconds);
    _sprites.step(seconds);
    stepAnimations(seconds);
}

bool Game::playing(std::string_view name) const {
    for (const Animation &a : _animations)
        if (fs::toLower(a.frames->name) == fs::toLower(name))
            return true;
    return false;
}

bool Game::nextFrame(Animation &animation) {
    if (Error err = applyVrFrame(animation.frames->frames[animation.next], _picture))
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

void Game::draw(Surface &out) const {
    if (_picture.rgba.empty()) {
        std::fill(out.pixels.begin(), out.pixels.end(), uint8_t(0));
    } else if (still()) {
        image::blit(out, _picture, 0, 0);
    } else {
        drawPanorama(_picture, _look.view(), out);
    }
    // The message is a screen sprite of the game's own, under the scripts' (0x44bf90).
    _sprites.drawWarp(out, _look.view());
    _messages.draw(out);
    _sprites.drawScreen(out);
    const auto place = pointerPlace(_look, out.w, out.h);
    if (!place)
        return;
    if (const Pointer *pointer = _pointers.shown(_over))
        drawPointer(out, *pointer, place->first, place->second);
    if (const Carried *carried = _pointers.carried())
        drawCarried(out, *carried, place->first, place->second);
}

std::vector<std::string> Game::takeReports() {
    std::vector<std::string> out = std::exchange(_reports, {});
    for (std::string &r : _interpreter.takeReports())
        out.push_back(std::move(r));
    return out;
}

} // namespace reluva::phoenixvr
