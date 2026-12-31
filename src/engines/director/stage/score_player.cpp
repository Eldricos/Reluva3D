// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/stage/score_player.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/director/formats/palette.h"
#include "engines/director/formats/sound.h"
#include "engines/director/stage/dissolve.h"

#include <algorithm>

namespace reluva::director {

namespace {

constexpr int kFirstTempo = 15; // until a frame sets one (0x43b4d3)

bool same(MemberRef a, MemberRef b) {
    return a.cast == b.cast && a.member == b.member;
}

std::string named(MemberRef what) {
    return "member " + std::to_string(what.member) + " of cast " + std::to_string(what.cast);
}

} // namespace

Error ScorePlayer::open(const std::filesystem::path &movie, const std::filesystem::path &films) {
    if (Error err = _movie.open(movie))
        return err;
    if (_movie.score().frames().empty() || _movie.stage().width < 1 || _movie.stage().height < 1)
        return Error::fail("has nothing to play");
    _films = films;
    _painter = std::make_unique<Painter>([this](MemberRef what, const Cast *own) { return _movie.find(what, own); });
    _stage.create(_movie.stage().width, _movie.stage().height, PixelFormat::kRGBA32);
    _screen = _stage;
    return Error::success();
}

void ScorePlayer::start(uint64_t now) {
    _tempo = kFirstTempo;
    enter(1, now);
}

void ScorePlayer::goOn(uint64_t now) {
    // More than one frame can be over since the last call. A long time without one isn't made up for.
    constexpr uint64_t kMostLate = 250;
    while (!_ended && isOver(now)) {
        const int next = _next ? _next : _frame + 1;
        _next = 0;
        if (next < 1 || size_t(next) > _movie.score().frames().size()) {
            _ended = true;
            break;
        }
        const uint64_t due = _enteredAt + std::max(uint64_t(1000 / _tempo), uint64_t(_transition.milliseconds));
        const bool waited = current().wait.what != Wait::For::kNothing;
        enter(next, waited || now - due > kMostLate ? now : due);
    }
    bool moved = false;
    for (Channel &channel : _channels)
        if (channel.film && channel.film->goOn(now))
            moved = true;
    if (moved)
        draw();
    if (_transition.milliseconds > 0) {
        const uint64_t gone = now - _enteredAt;
        const int step =
            int(std::min(uint64_t(kDissolveSteps), gone * kDissolveSteps / uint64_t(_transition.milliseconds)));
        if (step != _step || moved)
            dissolve(_before, _stage, step, _screen);
        _step = step;
    } else if (moved) {
        _screen = _stage;
    }
}

void ScorePlayer::stop() {
    _channels.clear();
    for (SoundChannel &sound : _sounds) {
        if (_mixer && sound.playing != audio::kNoSound)
            _mixer->stop(sound.playing);
        sound = {};
    }
    _ended = true;
}

bool ScorePlayer::isOver(uint64_t now) const {
    const uint64_t gone = now - _enteredAt;
    // The frame's time runs from before it is drawn, so a transition is part of it (0x43c781).
    if (gone < uint64_t(1000 / _tempo) || gone < uint64_t(_transition.milliseconds))
        return false;
    const Wait &wait = current().wait;
    switch (wait.what) {
    case Wait::For::kNothing:
        return true;
    case Wait::For::kSeconds:
        return gone >= uint64_t(wait.seconds) * 1000;
    case Wait::For::kClick:
        return false;
    case Wait::For::kCuePoint:
        break;
    }
    // No sound or film read has cue points, so what is waited for is always the end.
    if (wait.channel == -1 || wait.channel == -2) {
        const SoundChannel &sound = _sounds[-1 - wait.channel];
        return sound.what.member == 0 || now >= sound.ends;
    }
    if (wait.channel < 1 || size_t(wait.channel) > _channels.size())
        return true;
    const Channel &channel = _channels[size_t(wait.channel) - 1];
    return !channel.film || channel.film->ended(now);
}

void ScorePlayer::enter(int frame, uint64_t now) {
    _frame = frame;
    _enteredAt = now;
    ++_entered;
    if (current().tempo > 0)
        _tempo = std::min(current().tempo, 1000);
    enterChannels(now);
    beginTransition();
    draw();
    if (_transition.milliseconds > 0)
        dissolve(_before, _stage, 0, _screen);
    else
        _screen = _stage;
    enterSounds(now);
}

void ScorePlayer::enterChannels(uint64_t now) {
    const std::vector<Sprite> &sprites = current().sprites;
    _channels.resize(sprites.size());
    for (size_t i = 0; i < sprites.size(); ++i) {
        Channel &channel = _channels[i];
        if (same(channel.what, sprites[i].what)) {
            ++channel.loopFrame;
            continue;
        }
        channel = {};
        channel.what = sprites[i].what;
        const Member *member = _movie.find(channel.what).member;
        if (!member || member->kind != MemberKind::kDigitalVideo)
            continue;
        const std::optional<std::filesystem::path> file = fs::findFile(_films, member->outside);
        auto film = std::make_unique<Film>();
        const Error err = file ? film->start(*file, _mixer, now) : Error::fail("isn't there");
        if (err)
            report("the film " + member->outside + " " + err.message);
        else
            channel.film = std::move(film);
    }
}

void ScorePlayer::enterSounds(uint64_t now) {
    for (size_t i = 0; i < 2; ++i) {
        SoundChannel &channel = _sounds[i];
        const MemberRef what = current().sounds[i];
        if (same(channel.what, what))
            continue;
        if (_mixer && channel.playing != audio::kNoSound)
            _mixer->stop(channel.playing);
        channel = {what, audio::kNoSound, now};
        const Movie::Found found = _movie.find(what);
        if (what.member == 0)
            continue;
        if (!found.member || found.member->kind != MemberKind::kSound) {
            report("the sound " + named(what) + " isn't there");
            continue;
        }
        auto sound = std::make_shared<audio::Sound>();
        if (Error err =
                readSound(found.cast->media(*found.member, "sndH"), found.cast->media(*found.member, "sndS"), *sound)) {
            report("the sound " + found.member->name + " " + err.message);
            continue;
        }
        if (sound->rate > 0)
            channel.ends = now + uint64_t(sound->frames()) * 1000 / uint64_t(sound->rate);
        if (_mixer)
            channel.playing = _mixer->play(std::move(sound), audio::SoundType::kEffects);
    }
}

void ScorePlayer::beginTransition() {
    _transition = {};
    _step = 0;
    const MemberRef what = current().transition;
    if (what.member == 0)
        return;
    const Movie::Found found = _movie.find(what);
    Transition transition;
    if (!found.member || found.member->kind != MemberKind::kTransition ||
        readTransition(found.member->details, transition)) {
        report("the transition " + named(what) + " can't be read");
        return;
    }
    if (transition.kind != kDissolvePatterns) {
        report("transition " + std::to_string(transition.kind) + " isn't done yet");
        return;
    }
    _transition = transition;
    _before = _screen;
}

void ScorePlayer::draw() {
    constexpr int kMoviePalette = -101;
    const Color color = (*builtInPalette(kMoviePalette))[_movie.stage().color];
    for (size_t at = 0; at < _stage.pixels.size(); at += 4) {
        const uint8_t pixel[4] = {color.r, color.g, color.b, 255};
        std::copy_n(pixel, 4, _stage.pixels.data() + at);
    }
    std::vector<Moving> moving;
    for (const Channel &channel : _channels)
        moving.push_back({channel.loopFrame, channel.film ? &channel.film->picture() : nullptr});
    for (const Undrawn &sprite : _painter->paint(current(), moving, _stage))
        report(named(sprite.what) + ", in frame " + std::to_string(_frame) + ", " + sprite.why);
}

std::optional<int> ScorePlayer::labelled(const std::string &label) const {
    for (const Label &each : _movie.labels())
        if (text::equalsIgnoreCase(each.name, label))
            return each.frame;
    return std::nullopt;
}

void ScorePlayer::report(const std::string &text) {
    if (_reported.insert(text).second)
        _reports.push_back(text);
}

std::vector<std::string> ScorePlayer::takeReports() {
    return std::move(_reports);
}

} // namespace reluva::director
