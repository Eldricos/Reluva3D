// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/game.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/render/panorama.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace reluva::phoenixvr {

namespace {

// Go_Back's history holds ten warps (+0xa1d8).
constexpr size_t kHistory = 10;

// A chain of Sh_Goto_Warp longer than this is taken for a loop.
constexpr int kMostGotos = 16;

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
    in.defineUnknown([this](Interpreter &i, const Statement &st) {
        if (_unknown.insert(fs::toLower(st.name)).second)
            i.report(st.line, "'" + st.name + "' isn't known yet, and is passed over");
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
    _spots.clear();
    std::vector<uint8_t> bytes;
    VrFile vr;
    const std::optional<std::filesystem::path> vrPath = fs::findFile(_level, to->picture);
    if (!vrPath || !readFile(*vrPath, bytes)) {
        _reports.push_back("no picture " + to->picture);
    } else if (Error err = parseVr(bytes, vr); err || (err = decodeVrPicture(vr, _picture))) {
        _reports.push_back(to->picture + ": " + err.message);
        _picture = {};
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

void Game::step(bool clicked) {
    if (!_warp)
        return;
    _look.step(still(), kWidth, kHeight);
    std::vector<bool> inside(_spots.size());
    for (size_t n = 0; n < _spots.size(); n++)
        inside[n] = _spots[n].contains(_look.pointerYaw(), _look.pointerPitch());
    _interpreter.hover(*_warp, inside, clicked);
    goPending();
}

void Game::draw(Surface &out) const {
    if (_picture.rgba.empty()) {
        std::fill(out.pixels.begin(), out.pixels.end(), uint8_t(0));
    } else if (still()) {
        image::blit(out, _picture, 0, 0);
    } else {
        drawPanorama(_picture, _look.view(), out);
    }
    const auto place = pointerPlace(_look, out.w, out.h);
    if (!place)
        return;
    if (const Pointer *pointer = _pointers.shown(spotUnderPointer() >= 0))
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
