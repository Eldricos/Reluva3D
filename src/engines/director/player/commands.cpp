// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What scripts can call that isn't theirs, nor a function of values alone.

#include "common/fs.h"
#include "common/log.h"
#include "common/random.h"
#include "common/text.h"
#include "engines/director/formats/bitmap.h"
#include "engines/director/player/numbers.h"
#include "engines/director/player/player.h"
#include "graphics/cursor.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::director {

namespace {

const Value &argument(const std::vector<Value> &arguments, size_t at) {
    static const Value kNone;
    return at < arguments.size() ? arguments[at] : kNone;
}

bool isSymbol(const Value &value, const char *name) {
    const auto *symbol = value.as<Symbol>();
    return symbol && text::equalsIgnoreCase(symbol->name, name);
}

} // namespace

bool Player::call(const std::string &name, Arguments &arguments, Value &result) {
    if (callStage(name, arguments, result))
        return true;
    const int shown = _dialogs.shown();
    for (ScriptLibrary *library : _setup.libraries) {
        if (!library->call(name, arguments, result))
            continue;
        const std::string notice = library->takeNotice();
        if (!notice.empty())
            _dialogs.ask(_score->screen(), _setup.title, notice, {"OK"});
        afterBox(shown);
        return true;
    }
    return false;
}

bool Player::callStage(const std::string &name, const Arguments &arguments, Value &result) {
    const Value &first = argument(arguments, 0);
    const uint64_t now = _sys.getMillis();
    if (name == "go") {
        goTo(arguments);
    } else if (name == "updatestage") {
        updateStage();
    } else if (name == "member") {
        if (const std::optional<MemberRef> found = member(arguments))
            result = *found;
        else
            _lingo.fail("there's no member " + first.text());
    } else if (name == "the number of member") {
        const std::optional<MemberRef> found = member(arguments);
        result = found ? toNumber(*found) : -1; // (0x493f08)
    } else if (name == "marker") {
        // No label is no frame, 0 (inferred): the game asks for one it hasn't after a victory.
        const auto *label = first.as<std::string>();
        result = label ? _score->labelled(*label).value_or(0) : frameOf(*_score, first);
    } else if (name == "puppetsound") {
        puppetSound(arguments);
    } else if (name == "sound" && isSymbol(first, "stop")) {
        _score->stopSound(argument(arguments, 1).number());
    } else if (name == "soundbusy") {
        result = _score->soundBusy(first.number(), now);
    } else if (name == "puppettransition") {
        // One of no time shows the stage as it is, as the updateStage after it does (inferred).
        if (argument(arguments, 1).number() != 0)
            log::warning("director: puppetTransition isn't done yet, but for one of no time");
    } else if (name == "cursor") {
        setCursor(first);
    } else if (name == "ticks") {
        getOwn("ticks", result);
    } else if (name == "random") {
        const int32_t most = first.number();
        result = most > 0 ? int32_t(random::below(_random, uint32_t(most))) + 1 : 0;
    } else if (name == "open") {
        openOther(first.text());
    } else if (name == "quit") {
        leave();
    } else if (name != "preloadmember" && name != "unload") { // these two only move memory about
        return false;
    }
    return true;
}

int Player::frameOf(const ScorePlayer &score, const Value &where) {
    if (const auto *label = where.as<std::string>()) {
        if (const std::optional<int> frame = score.labelled(*label))
            return *frame;
        _lingo.fail("there's no frame labelled " + *label);
        return 0;
    }
    const std::vector<Label> &labels = score.movie().labels();
    if (isSymbol(where, "next")) {
        int frame = 0;
        for (const Label &label : labels)
            if (label.frame > score.frame() && (frame == 0 || label.frame < frame))
                frame = label.frame;
        return frame ? frame : score.frame();
    }
    if (isSymbol(where, "previous")) {
        // The label before the one it is at or after.
        int last = 0;
        int before = 0;
        for (const Label &label : labels)
            if (label.frame <= score.frame())
                last = std::max(last, label.frame);
        for (const Label &label : labels)
            if (label.frame < last)
                before = std::max(before, label.frame);
        return before ? before : std::max(last, 1);
    }
    return where.number();
}

void Player::goTo(const Arguments &arguments) {
    // Held while it runs, since what it runs can go to another.
    std::shared_ptr<ScorePlayer> score = _score;
    std::shared_ptr<MovieScripts> scripts = _scripts;
    const std::string name = argument(arguments, 1).text();
    if (!name.empty())
        if (Error err = openMovie(name, score, scripts))
            return _lingo.fail(err.message);
    const int frame = frameOf(*score, argument(arguments, 0));
    if (_lingo.ending())
        return;
    if (score != _score)
        changeMovie(score, std::move(scripts));
    ++_moves;
    score->go(frame, _sys.getMillis());
    if (score->ended())
        _over = true;
}

void Player::changeMovie(std::shared_ptr<ScorePlayer> score, std::shared_ptr<MovieScripts> scripts) {
    const std::shared_ptr<ScorePlayer> last = std::exchange(_score, std::move(score));
    last->stop();
    for (const std::string &text : last->takeReports())
        log::warning("director: %s", text.c_str());
    _scripts = std::move(scripts);
    _lingo.setScripts(_scripts);
    _score->setMixer(_setup.mixer);
    _score->setListener(this);
    _attached.clear();
    _frameScripts = {};
    _under = {};
    _pressed = {};
    _withinAt = 0;
}

void Player::updateStage() {
    // The original took what it needed to draw. In a recording of Battlegammon a piece, which moves a pixel with each
    // update, goes 1,600 pixels a second.
    constexpr int64_t kUpdateMicros = 625;
    constexpr int64_t kMicrosAMilli = 1000;
    constexpr int64_t kMostBehindMillis = 50;
    takeEvents();
    // What the script did since the last update took its own time: one that waits has nothing to make up for.
    const int64_t since = int64_t(_sys.getMillis() - _updatedAt) * kMicrosAMilli;
    _ahead = _ahead < 0 ? std::min<int64_t>(_ahead + since, 0) : std::max<int64_t>(_ahead - since, 0);
    _ahead += kUpdateMicros;
    while (!_over && _ahead >= kMicrosAMilli) {
        const uint64_t before = _sys.getMillis();
        waitAMilli();
        _ahead -= int64_t(_sys.getMillis() - before) * kMicrosAMilli;
    }
    // Where showing took longer, as with a display that is waited for, the updates it was too late for aren't shown, so
    // that nothing moves slower for it.
    const bool isLate = _ahead < 0;
    const uint64_t began = _sys.getMillis();
    const std::shared_ptr<ScorePlayer> score = _score; // its scripts can go to another
    score->updateStage(began);
    if (!isLate) {
        show();
        _ahead -= std::min(int64_t(_sys.getMillis() - began), kMostBehindMillis) * kMicrosAMilli;
    }
    _updatedAt = _sys.getMillis();
}

std::optional<MemberRef> Player::member(const Arguments &arguments, std::optional<MemberKind> kind) {
    const Value &what = argument(arguments, 0);
    const int cast = argument(arguments, 1).number();
    if (const auto *known = what.as<MemberRef>())
        return *known;
    const auto *name = what.as<std::string>();
    if (!name) {
        MemberRef found = fromNumber(what.number());
        if (cast > 0)
            found.cast = cast;
        return found;
    }
    const std::vector<Movie::LinkedCast> &casts = movie().casts();
    for (size_t i = 0; i < casts.size(); ++i) {
        if (cast > 0 && size_t(cast) != i + 1)
            continue;
        for (const Member &each : casts[i].cast->members())
            if ((!kind || each.kind == *kind) && text::equalsIgnoreCase(each.name, *name))
                return MemberRef{int(i) + 1, each.number};
    }
    return std::nullopt;
}

void Player::puppetSound(const Arguments &arguments) {
    const int channel = argument(arguments, 0).number();
    const Value &what = argument(arguments, 1);
    if (!what.as<std::string>() && what.number() == 0 && !what.as<MemberRef>())
        return _score->releaseSound(channel);
    // Of the members of a name it finds the sound (0x493f2a): a film loop has the same.
    const std::optional<MemberRef> sound = member({what}, MemberKind::kSound);
    if (!sound)
        return _lingo.fail("there's no sound " + what.text());
    _score->puppetSound(channel, *sound, _sys.getMillis());
}

void Player::setCursor(const Value &what) {
    const auto *list = what.as<std::shared_ptr<List>>();
    if (!list || (*list)->items.size() < 2) {
        const Value number = list && !(*list)->items.empty() ? (*list)->items[0] : what;
        if (number.number() != 0)
            log::warning("director: cursor %d isn't there yet", int(number.number()));
        _cursor = {};
        return _sys.setMouseCursor(nullptr);
    }
    // Two pictures of black and white: what is black, and what isn't see-through.
    Bitmap pictures[2];
    for (size_t i = 0; i < 2; ++i) {
        const Movie::Found found = movie().find(fromNumber((*list)->items[i].number()));
        if (!found.member) // -1, of one that isn't there: the cursor stays (inferred)
            return;
        if (found.member->kind != MemberKind::kBitmap ||
            readBitmap(found.member->details, found.cast->media(*found.member, "BITD"), pictures[i]) ||
            pictures[i].depth != 1)
            return _lingo.fail("a cursor's picture can't be read");
    }
    const Bitmap &picture = pictures[0];
    const Bitmap &mask = pictures[1];
    Cursor cursor;
    cursor.w = picture.width;
    cursor.h = picture.height;
    cursor.hotX = std::clamp(picture.registrationX, 0, std::max(cursor.w - 1, 0));
    cursor.hotY = std::clamp(picture.registrationY, 0, std::max(cursor.h - 1, 0));
    cursor.rgba.assign(size_t(cursor.w) * size_t(cursor.h) * 4, 0);
    for (int y = 0; y < cursor.h; ++y) {
        for (int x = 0; x < cursor.w; ++x) {
            const bool black = picture.pixels.row(y)[x] != 0;
            const bool solid = x < mask.width && y < mask.height && mask.pixels.row(y)[x] != 0;
            uint8_t *pixel = cursor.pixel(x, y);
            std::fill_n(pixel, 3, uint8_t(black ? 0 : 255));
            pixel[3] = black || solid ? 255 : 0;
        }
    }
    _cursor = std::move(cursor);
    _sys.setMouseCursor(_cursor.empty() ? nullptr : &_cursor);
}

void Player::openOther(const std::string &command) {
    // The only program the scripts read start: Windows' help, with the file's name after it.
    static const std::string kHelp = "WinHelp ";
    if (command.size() <= kHelp.size() || !text::equalsIgnoreCase(command.substr(0, kHelp.size()), kHelp))
        return _lingo.fail("another program is to be started, " + command);
    const std::string name = command.substr(kHelp.size());
    const std::optional<std::filesystem::path> file = fs::findFile(_setup.folder, name);
    const std::string stem = name.substr(0, name.find_last_of('.'));
    const int shown = _dialogs.shown();
    const Error err = file ? _dialogs.help(_score->screen(), *file, fs::findFile(_setup.folder, stem + ".cnt"))
                           : Error::fail(name + " isn't there");
    if (err)
        _lingo.fail(err.message);
    afterBox(shown);
}

} // namespace reluva::director
