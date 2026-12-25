// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/media/film_player.h"

#include "common/log.h"
#include "common/random.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::zero {

namespace {

// Whether a name's films come in order (a setting whose name isn't known).
constexpr uint32_t kInOrder = 0x4d5af670;

float shareOf(float time, float length) {
    return length > 0 ? std::clamp(time / length, 0.0f, 1.0f) : 1.0f;
}

InterfaceColor whiteAt(float alpha) {
    return {255, 255, 255, uint8_t(std::lround(alpha * 255))};
}

} // namespace

FilmPlayer::~FilmPlayer() {
    stop();
}

void FilmPlayer::learn(const ConfigItem &settings) {
    for (const ConfigItem &item : settings.items) {
        const ConfigItem *name = item.find("Name");
        if (item.name != hashName("MovieProperties") || !name || name->values.empty())
            continue;
        Properties p;
        if (const ConfigItem *from = item.find("Inherit"); from && !from->values.empty())
            if (const auto it = _names.find(from->values[0]); it != _names.end())
                p = it->second;
        if (const ConfigItem *in = item.find("FadeInTime"))
            p.fadeIn = in->number(0);
        if (const ConfigItem *out = item.find("FadeOutTime"))
            p.fadeOut = out->number(0);
        for (const ConfigItem &setting : item.items)
            if (setting.name == kInOrder)
                p.inOrder = setting.number(0) != 0;
        if (const ConfigItem *list = item.find("SegmentList")) {
            p.parts.clear();
            for (const ConfigItem &part : list->items)
                if (part.values.size() >= 3)
                    p.parts.push_back({part.values[0], part.number(1), part.number(2) < 0});
        }
        _names[name->values[0]] = std::move(p);
    }
}

Error FilmPlayer::open(const std::filesystem::path &file) {
    close();
    return findPacks(file, _packs);
}

void FilmPlayer::close() {
    stop();
    _packs.clear();
}

void FilmPlayer::release(std::unique_ptr<Film> &film) {
    if (!film)
        return;
    _mixer.stop(film->sound);
    if (film->texture)
        _renderer.destroyTexture(film->texture);
    film.reset();
}

void FilmPlayer::stop() {
    release(_film);
    release(_last);
    _name = _next = 0;
}

bool FilmPlayer::start(uint32_t name) {
    const auto it = _names.find(name);
    if (it == _names.end() || it->second.parts.empty())
        return false;
    Properties &p = it->second;
    size_t chosen = 0;
    if (p.inOrder) {
        chosen = p.next % p.parts.size();
        p.next = chosen + 1;
    } else {
        float all = 0;
        for (const Part &part : p.parts)
            all += part.weight;
        float left = random::unit(_random) * all;
        while (chosen + 1 < p.parts.size() && (left -= p.parts[chosen].weight) >= 0)
            ++chosen;
    }
    const Part &part = p.parts[chosen];
    const Pack *pack = nullptr;
    const PackItem *item = nullptr;
    for (const Pack &films : _packs)
        if (!item && films.kind == Pack::Kind::kFilms) {
            pack = &films;
            item = films.find(part.film);
        }
    if (!item)
        return false;
    auto film = std::make_unique<Film>();
    std::vector<uint8_t> bytes;
    Error err = loadPackItem(*pack, *item, bytes);
    if (!err)
        err = film->movie.open(std::move(bytes));
    if (err) {
        log::warning("%s", err.message.c_str());
        return false;
    }
    film->forever = part.forever;
    if (film->movie.audioRate() > 0) {
        film->stream = std::make_shared<audio::SoundStream>(film->movie.audioRate(), film->movie.audioChannels());
        film->sound = _mixer.playStream(film->stream, audio::SoundType::kEffects, 0);
    }
    release(_last);
    _last = std::move(_film);
    if (_last)
        _mixer.stop(_last->sound);
    if (const auto before = _names.find(_name); before != _names.end())
        _fadeOut = before->second.fadeOut;
    _film = std::move(film);
    _fadeIn = p.fadeIn;
    _time = 0;
    _name = name;
    showNext(*_film);
    return true;
}

void FilmPlayer::play(const std::string &name, bool again, const std::string &next, const InterfaceRect &rect) {
    _rect = rect;
    _again = again;
    _next = 0;
    const uint32_t after = next.empty() ? 0 : hashName(next);
    if (start(hashName(name)))
        _next = after;
    else if (after)
        start(after);
}

bool FilmPlayer::isPlayingOrNext(const std::string &name) const {
    return isPlayingNow(name) || (_film && _next && _next == hashName(name));
}

bool FilmPlayer::isPlayingNow(const std::string &name) const {
    return _film && _name == hashName(name);
}

void FilmPlayer::showNext(Film &film) {
    std::vector<int16_t> sound;
    bool more = false;
    Error err = film.movie.nextFrame(more, &sound);
    if (!err && !more && film.forever) {
        film.movie.rewind();
        err = film.movie.nextFrame(more, &sound);
    }
    if (err)
        log::warning("%s", err.message.c_str());
    if (err || !more) {
        film.over = true;
        if (film.stream)
            film.stream->end();
        return;
    }
    ++film.frames;
    if (film.stream && !sound.empty())
        film.stream->push(sound.data(), sound.size());
    film.movie.toRgba(film.pixels);
    if (!film.texture) {
        gfx::TextureParams params;
        params.mipmaps = false;
        params.clamp = true;
        err =
            _renderer.createTexture(film.movie.width(), film.movie.height(), film.pixels.data(), params, film.texture);
    } else {
        gfx::TextureRegion region;
        region.texture = film.texture;
        region.w = film.movie.width();
        region.h = film.movie.height();
        region.rgba = film.pixels.data();
        err = _renderer.updateTextures({region});
    }
    if (err)
        log::warning("%s", err.message.c_str());
}

void FilmPlayer::update(float seconds, float gain) {
    if (!_film)
        return;
    _time += seconds;
    if (_last && _time >= _fadeOut)
        release(_last);
    Film &film = *_film;
    film.time += seconds;
    _mixer.setVolume(film.sound, std::clamp(int(std::lround(gain * float(audio::kMaxVolume))), 0, audio::kMaxVolume));
    const double rate = double(film.movie.rateNumerator()) / double(std::max(1u, film.movie.rateDenominator()));
    // After a stall, only so many at once: the film falls behind instead.
    constexpr int kMostAtOnce = 5;
    const int due = int(double(film.time) * rate) + 1;
    for (int i = 0; i < kMostAtOnce && !film.over && film.frames < due; ++i)
        showNext(film);
    if (film.frames < due)
        film.time = float(double(film.frames) / rate);
    if (!film.over)
        return;
    if (const uint32_t next = std::exchange(_next, 0); next && start(next)) {
        return;
    }
    if (!_again || !start(_name))
        stop();
}

void FilmPlayer::draw(InterfacePainter &painter) const {
    if (_last && _last->texture)
        painter.addPicture(_last->texture, _rect, whiteAt(1 - shareOf(_time, _fadeOut)));
    if (_film && _film->texture)
        painter.addPicture(_film->texture, _rect, whiteAt(shareOf(_time, _fadeIn)));
}

} // namespace reluva::zero
