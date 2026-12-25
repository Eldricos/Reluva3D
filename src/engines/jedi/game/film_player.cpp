// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/film_player.h"

#include <algorithm>
#include <limits>
#include <numeric>

namespace reluva::jedi {

namespace {

constexpr const char *kCrawlingText = "textcraw.DELT";

} // namespace

void FilmPlayer::Actor::Number::add(const Number &by) {
    part += by.part;
    whole += by.whole + part / 256;
    part %= 256;
}

Error FilmPlayer::open(const Archive &archive, const std::string &name, std::optional<int> crawlLag) {
    *this = {};
    _crawlLag = crawlLag.value_or(0);
    std::vector<uint8_t> data;
    const auto read = [&](const std::string &file) {
        Error err = archive.read(file, data);
        return err ? Error::fail(archive.describe() + ": " + file + ": " + err.message) : err;
    };
    const auto refuse = [&](const std::string &file, const Error &err) {
        return Error::fail(archive.describe() + ": " + file + ": " + err.message);
    };
    if (Error err = read(name + ".FILM"))
        return err;
    if (Error err = parseFilm(data, _film))
        return refuse(name + ".FILM", err);
    for (const Film::Part &part : _film.parts) {
        Actor &actor = _actors.emplace_back();
        actor.part = &part;
        const bool animated = part.kind == Film::Kind::kAnimation;
        if (part.kind != Film::Kind::kPicture && part.kind != Film::Kind::kPalette && !animated)
            continue;
        if (Error err = read(part.file))
            return err;
        Error err;
        if (part.kind == Film::Kind::kPalette)
            err = parsePartialPalette(data, actor.colors);
        else if (animated)
            err = parseAnimation(data, actor.frames);
        else
            err = parseDelta(data, actor.frames.emplace_back());
        if (err)
            return refuse(part.file, err);
        actor.left = std::numeric_limits<int>::max();
        actor.right = std::numeric_limits<int>::min();
        for (const Delta &frame : actor.frames) {
            actor.left = std::min(actor.left, frame.left);
            actor.right = std::max(actor.right, frame.right);
        }
        actor.crawls = crawlLag && part.file == kCrawlingText;
        if (actor.crawls)
            _crawl.emplace(actor.frames.front());
    }
    // Each goes behind those there already, while their layers are the same.
    _order.resize(_actors.size());
    std::iota(_order.rbegin(), _order.rend(), size_t(0));
    return Error::success();
}

void FilmPlayer::next(const Colors &shown) {
    _sounds.clear();
    _cue.reset();
    _cut = {};
    // A film starts from black, whatever was there (0xccef4).
    if (_frame == 0)
        _picture.colors = {};
    else
        _picture.colors = shown;
    for (Actor &actor : _actors) {
        if (_frame > 0)
            move(actor);
        const auto &commands = actor.part->commands;
        for (; actor.next < commands.size() && commands[actor.next].frame == _frame; ++actor.next)
            obey(actor, commands[actor.next]);
    }
    std::ranges::fill(_picture.pixels, uint8_t(0));
    _picture.drawn.clear();
    std::ranges::stable_sort(_order, [this](size_t a, size_t b) { return _actors[a].layer > _actors[b].layer; });
    for (const size_t i : _order)
        draw(_actors[i]);
    ++_frame;
}

// 0xa7b1e, 0xa7d3a
void FilmPlayer::move(Actor &actor) const {
    actor.x.add(actor.speedX);
    actor.y.add(actor.speedY);
    if (actor.part->kind != Film::Kind::kAnimation || actor.frames.empty())
        return;
    actor.frame.add(actor.frameSpeed);
    const auto count = int(actor.frames.size());
    actor.frame.whole = (actor.frame.whole % count + count) % count;
}

// 0xcddcb, 0xcd95e, 0xcdc12, 0xce105
void FilmPlayer::obey(Actor &actor, const Film::Command &command) {
    const auto &v = command.values;
    if (actor.part->kind == Film::Kind::kSound) {
        _sounds.push_back({&actor.part->file, &command});
        return;
    }
    if (actor.part->kind == Film::Kind::kView) {
        if (command.code == Film::kCut)
            _cut = {v[0], v[1]};
        return;
    }
    if (actor.part->kind == Film::Kind::kPalette) {
        if (command.code == Film::kSetPalette)
            for (size_t i = 0; i < actor.colors.colors.size(); ++i) {
                const Color &c = actor.colors.colors[i];
                const size_t entry = (size_t(actor.colors.first) + i) * 3;
                _picture.colors[entry] = c.r >> 2;
                _picture.colors[entry + 1] = c.g >> 2;
                _picture.colors[entry + 2] = c.b >> 2;
            }
        return;
    }
    switch (command.code) {
    case Film::kMove:
        actor.x = {v[0], v[2]};
        actor.y = {v[1], v[3]};
        break;
    case Film::kSpeed:
        actor.speedX = {v[0], v[2]};
        actor.speedY = {v[1], v[3]};
        break;
    case Film::kLayer:
        actor.layer = v[0];
        break;
    case Film::kFrame:
        actor.frame = {v[0], v[1]};
        break;
    case Film::kAnimate:
        actor.frameSpeed = {v[0], v[1]};
        break;
    case Film::kCue:
        // One of a picture's does nothing; 0 neither, and below it stops the music.
        if (actor.part->kind == Film::Kind::kCustom && v[0] != 0)
            _cue = std::max(v[0], 0);
        break;
    case Film::kShow:
        actor.shown = v[0] != 0;
        break;
    case Film::kFlip:
        actor.flipped = v[0] != 0;
        break;
    default:
        break;
    }
}

void FilmPlayer::draw(Actor &actor) {
    if (!actor.shown)
        return;
    if (actor.crawls) {
        actor.y.part += _crawlLag; // 0xcf1d5
        _crawl->draw(_picture.pixels, actor.y.whole);
        _picture.drawn.push_back({0, 0, kScreenWidth - 1, kScreenHeight - 1});
        return;
    }
    const int number = actor.frame.whole;
    if (number < 0 || size_t(number) >= actor.frames.size())
        return;
    const Delta &frame = actor.frames[size_t(number)];
    DeltaPlacement at{actor.x.whole, actor.y.whole, {}};
    Area area{frame.left, frame.top, frame.right + 1, frame.bottom + 1};
    if (actor.flipped) {
        const int mirror = actor.left + actor.right;
        at.mirror = mirror;
        area.left = mirror - frame.right;
        area.right = mirror - frame.left + 1;
    }
    frame.draw(_picture.pixels, kScreenWidth, kScreenHeight, at);
    _picture.drawn.push_back({area.left + at.x, area.top + at.y, area.right + at.x, area.bottom + at.y});
}

} // namespace reluva::jedi
