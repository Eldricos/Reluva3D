// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/stage/score_player.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/director/formats/field.h"
#include "engines/director/formats/palette.h"
#include "engines/director/formats/sound.h"
#include "engines/director/stage/dissolve.h"

#include <algorithm>
#include <map>
#include <utility>

namespace reluva::director {

namespace {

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
    const MovieFile &own = _movie.casts().front().cast->file();
    if (const uint32_t list = own.find("Fmap")) {
        std::map<int, std::string> fonts;
        if (Error err = readFonts(own.data(list), fonts))
            return err;
        _painter->setFonts(std::move(fonts));
    }
    _stage.create(_movie.stage().width, _movie.stage().height, PixelFormat::kRGBA32);
    _screen = _stage;
    return Error::success();
}

void ScorePlayer::start(uint64_t now) {
    enter(1, now);
    show(now);
}

void ScorePlayer::goOn(uint64_t now) {
    show(now);
    // More than one frame can be over since the last call. A long time without one isn't made up for.
    constexpr uint64_t kMostLate = 250;
    while (!_ended && isOver(now)) {
        const uint64_t due = _enteredAt + std::max(uint64_t(1000 / _tempo), uint64_t(_transition.milliseconds));
        const bool waited = current().wait.what != Wait::For::kNothing;
        if (!waited && now - due <= kMostLate)
            _due = due;
        const uint64_t entered = _entered;
        if (_listener)
            _listener->frameEnds();
        if (!_ended && _entered == entered) {
            const int next = _next ? _next : _frame + 1;
            _next = 0;
            enter(next, now);
        }
        _due.reset();
        show(now);
    }
    if (_ended)
        return;
    bool moved = false;
    for (Channel &channel : _channels)
        if (channel.film && channel.film->goOn(now))
            moved = true;
    if (moved)
        draw();
    compose(now, moved);
}

void ScorePlayer::go(int frame, uint64_t now) {
    enter(frame, now);
    if (_ended || !_listener)
        return;
    _told = true;
    _listener->frameEntered();
}

void ScorePlayer::updateStage(uint64_t now) {
    if (_fresh)
        return show(now);
    for (Channel &channel : _channels) {
        ++channel.loopFrame;
        if (channel.film)
            channel.film->goOn(now);
    }
    draw();
    compose(now, true);
}

void ScorePlayer::compose(uint64_t now, bool changed) {
    if (_transition.milliseconds <= 0) {
        if (changed) {
            _screen = _stage;
            ++_drawn;
        }
        return;
    }
    const int step =
        int(std::min(uint64_t(kDissolveSteps), gone(now) * kDissolveSteps / uint64_t(_transition.milliseconds)));
    if (step != _step || changed) {
        dissolve(_before, _stage, step, _screen);
        ++_drawn;
    }
    _step = step;
}

void ScorePlayer::stop() {
    _channels.clear();
    for (SoundChannel &sound : _sounds) {
        silence(sound);
        sound = {};
    }
    _ended = true;
}

bool ScorePlayer::isOver(uint64_t now) const {
    const uint64_t gone = this->gone(now);
    if (_fresh)
        return false;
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
    if (frame < 1 || size_t(frame) > _movie.score().frames().size()) {
        _ended = true;
        return;
    }
    const uint32_t scriptBefore = _frame ? current().scriptAttached : 0;
    _frame = frame;
    _enteredAt = _due.value_or(now);
    _due.reset();
    _next = 0;
    ++_entered;
    if (_scriptBegan == 0 || current().scriptAttached != scriptBefore)
        _scriptBegan = _entered;
    if (current().tempo > 0)
        _tempo = std::min(current().tempo, 1000);
    enterChannels(_enteredAt);
    _transition = {};
    _fresh = true;
    _told = false;
}

void ScorePlayer::show(uint64_t now) {
    if (!_fresh || _ended)
        return;
    _fresh = false;
    if (_listener)
        _listener->frameBegins();
    if (_fresh || _ended) // its scripts went elsewhere
        return;
    beginTransition();
    draw();
    if (_transition.milliseconds > 0)
        dissolve(_before, _stage, 0, _screen);
    else
        _screen = _stage;
    ++_drawn;
    enterSounds(now);
    if (_told || !_listener)
        return;
    _told = true;
    _listener->frameEntered();
}

void ScorePlayer::enterChannels(uint64_t now) {
    const std::vector<Sprite> &sprites = current().sprites;
    _channels.resize(sprites.size());
    for (size_t i = 0; i < sprites.size(); ++i) {
        Channel &channel = _channels[i];
        Sprite next = sprites[i];
        const Sprite &last = channel.live.sprite;
        const bool goesOn = channel.live.began != 0 && next.attached == last.attached &&
                            (next.attached != 0 || same(next.what, channel.scored));
        channel.scored = next.what;
        if (!goesOn) {
            channel.ownMember = channel.ownX = channel.ownY = false;
            channel.live.began = _entered;
        }
        if (channel.ownMember) {
            next.what = last.what;
            next.width = last.width;
            next.height = last.height;
        }
        if (channel.ownX)
            next.x = last.x;
        if (channel.ownY)
            next.y = last.y;
        channel.live.sprite = next;
        followMember(channel, now);
    }
}

void ScorePlayer::followMember(Channel &channel, uint64_t now) {
    const MemberRef what = channel.live.sprite.what;
    if (same(channel.playing, what)) {
        ++channel.loopFrame;
        return;
    }
    channel.playing = what;
    channel.loopFrame = 0;
    channel.film.reset();
    const Member *member = _movie.find(what).member;
    if (!member || member->kind != MemberKind::kDigitalVideo)
        return;
    const std::optional<std::filesystem::path> file = fs::findFile(_films, member->outside);
    auto film = std::make_unique<Film>();
    const Error err = file ? film->start(*file, _mixer, now) : Error::fail("isn't there");
    if (err)
        report("the film " + member->outside + " " + err.message);
    else
        channel.film = std::move(film);
}

ScorePlayer::Channel *ScorePlayer::channel(int number) {
    return number < 1 || size_t(number) > _channels.size() ? nullptr : &_channels[size_t(number) - 1];
}

const LiveSprite *ScorePlayer::sprite(int channel) const {
    return channel < 1 || size_t(channel) > _channels.size() ? nullptr : &_channels[size_t(channel) - 1].live;
}

void ScorePlayer::setMember(int channel, MemberRef what, uint64_t now) {
    Channel *found = this->channel(channel);
    if (!found)
        return;
    found->ownMember = true;
    if (same(found->live.sprite.what, what))
        return;
    found->live.sprite.what = what;
    const LoopArea size = _painter->ownSize(what);
    found->live.sprite.width = size.width;
    found->live.sprite.height = size.height;
    followMember(*found, now);
}

void ScorePlayer::setX(int channel, int x) {
    if (Channel *found = this->channel(channel)) {
        found->ownX = true;
        found->live.sprite.x = x;
    }
}

void ScorePlayer::setY(int channel, int y) {
    if (Channel *found = this->channel(channel)) {
        found->ownY = true;
        found->live.sprite.y = y;
    }
}

void ScorePlayer::setVisible(int channel, bool visible) {
    if (Channel *found = this->channel(channel))
        found->live.visible = visible;
}

bool ScorePlayer::isAt(int channel, int x, int y) {
    const LiveSprite *found = sprite(channel);
    return found && found->visible && !found->sprite.empty() && _painter->covers(found->sprite, x, y);
}

void ScorePlayer::silence(SoundChannel &channel) {
    if (_mixer && channel.playing != audio::kNoSound)
        _mixer->stop(channel.playing);
    channel.playing = audio::kNoSound;
    channel.ends = 0;
}

void ScorePlayer::enterSounds(uint64_t now) {
    for (size_t i = 0; i < 2; ++i)
        if (!_sounds[i].puppet && !same(_sounds[i].what, current().sounds[i]))
            play(_sounds[i], current().sounds[i], now);
}

void ScorePlayer::puppetSound(int channel, MemberRef what, uint64_t now) {
    if (channel < 1 || channel > 2)
        return;
    _sounds[channel - 1].puppet = true;
    play(_sounds[channel - 1], what, now);
}

void ScorePlayer::stopSound(int channel) {
    if (channel == 1 || channel == 2)
        silence(_sounds[channel - 1]);
}

void ScorePlayer::releaseSound(int channel) {
    stopSound(channel);
    if (channel != 1 && channel != 2)
        return;
    // What the score has there now was heard already, or never will be.
    _sounds[channel - 1].puppet = false;
    if (!_ended)
        _sounds[channel - 1].what = current().sounds[channel - 1];
}

bool ScorePlayer::soundBusy(int channel, uint64_t now) const {
    return (channel == 1 || channel == 2) && now < _sounds[channel - 1].ends;
}

void ScorePlayer::play(SoundChannel &channel, MemberRef what, uint64_t now) {
    silence(channel);
    channel.what = what;
    if (what.member == 0)
        return;
    const Movie::Found found = _movie.find(what);
    if (!found.member || found.member->kind != MemberKind::kSound)
        return report("the sound " + named(what) + " isn't there");
    auto sound = std::make_shared<audio::Sound>();
    if (Error err =
            readSound(found.cast->media(*found.member, "sndH"), found.cast->media(*found.member, "sndS"), *sound))
        return report("the sound " + found.member->name + " " + err.message);
    if (sound->rate > 0)
        channel.ends = now + uint64_t(sound->frames()) * 1000 / uint64_t(sound->rate);
    if (_mixer)
        channel.playing = _mixer->play(std::move(sound), audio::SoundType::kEffects);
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
    uint8_t *const first = _stage.row(0);
    for (int x = 0; x < _stage.w; ++x) {
        uint8_t *pixel = first + ptrdiff_t(x) * 4;
        pixel[0] = color.r;
        pixel[1] = color.g;
        pixel[2] = color.b;
        pixel[3] = 255;
    }
    for (int y = 1; y < _stage.h; ++y)
        std::copy_n(first, size_t(_stage.w) * 4, _stage.row(y));
    std::vector<Moving> moving;
    Frame frame;
    for (const Channel &channel : _channels) {
        moving.push_back({channel.loopFrame, channel.film ? &channel.film->picture() : nullptr});
        frame.sprites.push_back(channel.live.visible ? channel.live.sprite : Sprite());
    }
    for (const Undrawn &sprite : _painter->paint(frame, moving, _stage))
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
