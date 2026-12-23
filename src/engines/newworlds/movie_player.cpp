// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/movie_player.h"

#include "engines/newworlds/paths.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>

namespace reluva::newworlds {

namespace {

std::optional<std::vector<uint8_t>> readWhole(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in)
        return std::nullopt;
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

double fpsOf(const bink::Movie& m) {
    return m.rateDenominator() ? double(m.rateNumerator()) / m.rateDenominator() : 0;
}

} // namespace

MoviePlayer::MoviePlayer(System& sys, Surface& screen, audio::Mixer* mixer, std::filesystem::path gameDir)
    : sys_(sys), screen_(screen), mixer_(mixer), dir_(std::move(gameDir)) {}

MoviePlayer::~MoviePlayer() { stop(); }

std::optional<std::filesystem::path> MoviePlayer::find(const std::filesystem::path& dir, std::string_view name) {
    if (auto p = fs::findFile(dir, "movies/" + std::string(name)))
        return p;
    return fs::findFile(dir, name);
}

int MoviePlayer::play(std::initializer_list<std::string_view> names) {
    int found = 0;
    for (std::string_view n : names)
        if (auto p = find(dir_, n)) {
            queue_.push_back(*p);
            ++found;
        }
    if (found && !open_)
        active_ = startNext(sys_.getMillis());
    return found;
}

void MoviePlayer::stop() {
    queue_.clear();
    endMovie();
    active_ = false;
}

void MoviePlayer::endMovie() {
    if (mixer_ && sound_ != audio::kNoSound)
        mixer_->stop(sound_);
    sound_ = audio::kNoSound;
    open_ = false;
}

bool MoviePlayer::startNext(uint64_t nowMs) {
    endMovie();
    while (!queue_.empty()) {
        const std::filesystem::path p = queue_.front();
        queue_.pop_front();
        auto bytes = readWhole(p);
        movie_ = bink::Movie();
        if (!bytes || movie_.open(std::move(*bytes)))
            continue; // unreadable: on to the next
        open_ = true;
        startMs_ = lastClockMs_ = nowMs;
        lastClock_ = 0;
        userPaused_ = false; // a fresh run of the player
        rgba_.assign(size_t(movie_.width()) * movie_.height() * 4, 0);
        if (mixer_ && movie_.audioRate() > 0) {
            // The soundtrack decoded whole, ahead of the frames (which then
            // skip it); bad audio leaves the movie silent.
            auto track = std::make_shared<audio::Sound>();
            if (!movie_.decodeAllAudio(track->samples)) {
                track->rate = movie_.audioRate();
                track->channels = movie_.audioChannels();
                mixer_->stopType(audio::SoundType::kMusic);
                sound_ = mixer_->play(std::move(track), audio::SoundType::kMusic);
                mixer_->setPaused(sound_, focusPaused_);
            }
        }
        for (int y = 0; y < screen_.h; ++y)
            std::memset(screen_.row(y), 0, size_t(screen_.pitch));
        return true;
    }
    return false;
}

// Seconds into the movie: its sound's position while it plays, else the
// time since it started (or since the sound's last reading).
double MoviePlayer::clock(uint64_t nowMs) {
    if (mixer_ && sound_ != audio::kNoSound && mixer_->isPlaying(sound_)) {
        lastClock_ = mixer_->position(sound_) / movie_.audioRate();
        lastClockMs_ = nowMs;
        return lastClock_;
    }
    return lastClock_ + double(nowMs - lastClockMs_) / 1000.0;
}

void MoviePlayer::handleEvent(const Event& ev) {
    if (!active_)
        return;
    const bool was = paused();
    if (ev.type == EventType::kFocusLost)
        focusPaused_ = true;
    else if (ev.type == EventType::kFocusGained)
        focusPaused_ = false;
    else if (ev.type == EventType::kKeyDown && !ev.repeat) {
        if (ev.key == key::kEscape || ev.key == '.' || ev.key == key::kKpPeriod) {
            active_ = startNext(sys_.getMillis());
            return;
        }
        if (ev.key == key::kSpace)
            userPaused_ = !userPaused_;
        else if (ev.key == key::kReturn || ev.key == key::kKpEnter)
            userPaused_ = false;
    }
    if (paused() != was) {
        // The clock holds while paused, and the sound with it.
        const uint64_t now = sys_.getMillis();
        if (paused())
            lastClock_ = clock(now);
        lastClockMs_ = now;
        if (mixer_ && sound_ != audio::kNoSound)
            mixer_->setPaused(sound_, paused());
    }
}

void MoviePlayer::update(uint64_t nowMs) {
    if (!active_ || paused())
        return;
    const double t = clock(nowMs);
    const double fps = fpsOf(movie_);
    const uint32_t frames = movie_.frameCount();
    // Every frame up to the one due is decoded (each builds on the last);
    // only the last is shown.
    const uint32_t due = std::min<uint32_t>(frames, uint32_t(t * fps) + 1);
    bool fresh = false;
    while (uint32_t(movie_.frameNumber() + 1) < due) {
        bool more = false;
        if (movie_.nextFrame(more) || !more) {
            active_ = startNext(nowMs); // bad data: on to the next movie
            return;
        }
        fresh = true;
    }
    if (fresh)
        draw();
    const bool soundDone = !mixer_ || sound_ == audio::kNoSound || !mixer_->isPlaying(sound_);
    if (uint32_t(movie_.frameNumber() + 1) >= frames && t * fps >= frames && soundDone)
        active_ = startNext(nowMs);
}

void MoviePlayer::draw() {
    movie_.toRgba(rgba_);
    // Centred, cropped to the screen.
    const int w = std::min(movie_.width(), screen_.w), h = std::min(movie_.height(), screen_.h);
    const int sx = (movie_.width() - w) / 2, sy = (movie_.height() - h) / 2;
    const int dx = (screen_.w - w) / 2, dy = (screen_.h - h) / 2;
    for (int y = 0; y < h; ++y)
        std::memcpy(screen_.row(dy + y) + dx * 4, rgba_.data() + (size_t(sy + y) * movie_.width() + sx) * 4,
                    size_t(w) * 4);
}

} // namespace reluva::newworlds
