// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/console.h"

#include "common/settings.h"
#include "graphics/ega.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

// The timer chip's rate, and how much of it goes by in a tick: 8 of a song's.
constexpr uint64_t kTimerRate = 1193182;
constexpr uint64_t kTickClocks = uint64_t(kSongClocks) * 8;
// A VGA card's pictures, a thousand seconds of them.
constexpr uint64_t kFrameRate = 70086;
constexpr int kFadeFrames = 6;

// What each light makes of a colour, as the card's registers have it (0x33d24).
uint8_t inLight(int color, Light light) {
    const bool bright = color >= 8;
    const int hue = color & 7;
    constexpr int kIntense = 0x18;
    constexpr int kWhite = 0x1f;
    switch (light) {
    case Light::kDim:
        return uint8_t(bright ? hue : 0);
    case Light::kBright:
        return uint8_t(bright ? hue | kIntense : 0);
    case Light::kNormal:
        return uint8_t(bright ? hue | kIntense : hue);
    case Light::kPale:
        return uint8_t(bright ? kWhite : hue);
    case Light::kWhite:
        return kWhite;
    case Light::kBlack:
        break;
    }
    return 0;
}

// The time at which so many ticks have gone by, in milliseconds.
uint64_t millisAt(uint64_t ticks) {
    return (ticks * kTickClocks * 1000 + kTimerRate - 1) / kTimerRate;
}

// The same sound at three quarters of its level (0x1899a).
AdLibSound quieter(AdLibSound sound) {
    constexpr uint8_t kSoftest = 0x3f;
    uint8_t &level = sound.instrument[3];
    const auto loudness = uint8_t(kSoftest - level);
    level = uint8_t(kSoftest - (loudness / 2 + loudness / 4));
    return sound;
}

} // namespace

Console::Console(System &system, const std::map<std::string, std::string> &settings, const Audio &audio,
                 std::function<bool(bool)> quit)
    : _sys(system), _keyboard(system, controlKeys(), settings, std::move(quit)), _audio(audio),
      _mixer(system.audioRate()) {
    for (auto &sounds : _sounds)
        sounds.resize(audio.speaker.size());
    _mixer.setMasterVolume(settings::volume(settings, settings::kMasterVolume));
    _hasOutput = !audio::startMixerOutput(_sys, _mixer);
}

Console::~Console() {
    if (_hasOutput)
        _sys.stopAudio();
}

Error Console::start() {
    // A 4:3 monitor's.
    _sys.setPixelHeight(1.2F);
    if (Error err = _sys.initGraphics(Page::kScreenWidth, Page::kScreenHeight, PixelFormat::kCLUT8))
        return err;
    _screen.create(Page::kScreenWidth, Page::kScreenHeight, PixelFormat::kCLUT8);
    setLight(Light::kBlack);
    return Error::success();
}

// Time.

uint64_t Console::ticksNow() const {
    return _sys.getMillis() * kTimerRate / (kTickClocks * 1000);
}

void Console::restartClock(uint32_t ticks) {
    _clockStart = ticksNow() - ticks;
    _lastStep = ticks;
}

void Console::waitForClock(uint32_t ticks) {
    _keyboard.waitUntil(millisAt(_clockStart + ticks));
}

int Console::step() {
    if (_pace) {
        _keyboard.poll();
        const int ticks = _pace();
        _lastStep += uint32_t(ticks);
        _clockStart = ticksNow() - _lastStep;
        return ticks;
    }
    waitForClock(_lastStep + kLeastTicks);
    const uint32_t now = clock();
    const int ticks = int(now - _lastStep);
    _lastStep = now;
    if (ticks <= kMostTicks)
        return ticks;
    // The rest is lost.
    restartClock(now);
    return kMostTicks;
}

void Console::demoStep() {
    constexpr int kTicks = 3;
    if (_pace) {
        step();
        return;
    }
    waitForClock(_lastStep + kTicks);
    _lastStep += kTicks;
    // One that's late isn't caught up with.
    if (clock() > _lastStep + kTicks)
        restartClock(_lastStep);
}

void Console::skipTime() {
    if (!_pace)
        _lastStep = clock();
}

void Console::frames(int count) {
    const uint64_t frame = _sys.getMillis() * kFrameRate / 1000000 + uint64_t(count);
    _keyboard.waitUntil((frame * 1000000 + kFrameRate - 1) / kFrameRate);
}

// Keys.

void Console::waitForKey() {
    untilKey();
    forgetKeys();
}

void Console::untilKey() {
    while (!key())
        frames(1);
}

bool Console::waitForKey(int ticks) {
    const uint64_t end = ticksNow() + uint64_t(ticks);
    while (!key() && ticksNow() < end)
        frames(1);
    return key() != 0;
}

Controls Console::controls() {
    _keyboard.poll();
    // The launcher's controls press the keys that the game starts with.
    const KeyChoice first;
    const auto held = [this](uint8_t launchers, uint8_t chosen) {
        return _keyboard.held(launchers) || _keyboard.held(chosen);
    };
    int x = 0;
    int y = 0;
    // The corners first: a direction of its own overrules them.
    std::array<bool, 8> on{};
    for (size_t i = 0; i < on.size(); ++i)
        on[i] = held(first.directions[i], _choice.directions[i]);
    enum { kUpLeft, kUp, kUpRight, kLeft, kRight, kDownLeft, kDown, kDownRight };
    if (on[kUpLeft])
        x = y = -1;
    else if (on[kUpRight])
        x = 1, y = -1;
    else if (on[kDownLeft])
        x = -1, y = 1;
    else if (on[kDownRight])
        x = y = 1;
    if (on[kUp])
        y = -1;
    else if (on[kDown])
        y = 1;
    if (on[kLeft])
        x = -1;
    else if (on[kRight])
        x = 1;
    return {x, y, held(first.jump, _choice.jump), held(first.pogo, _choice.pogo)};
}

bool Console::shooting() const {
    return _keyboard.held(KeyChoice{}.shoot) || _keyboard.held(_choice.shoot);
}

// Sound.

// Made when it's first asked for: all of them would take seconds.
const std::shared_ptr<const audio::Sound> &Console::made(size_t sound) {
    std::shared_ptr<const audio::Sound> &made = _sounds[_card == SoundCard::kSpeaker ? 0 : _quiet ? 2 : 1][sound];
    if (made)
        return made;
    if (_card == SoundCard::kSpeaker)
        made = std::make_shared<const audio::Sound>(toSound(_audio.speaker[sound]));
    else
        made =
            std::make_shared<const audio::Sound>(toSound(_quiet ? quieter(_audio.adLib[sound]) : _audio.adLib[sound]));
    return made;
}

void Console::play(int sound) {
    const auto i = size_t(sound);
    if (_card == SoundCard::kNone || i >= _audio.speaker.size())
        return;
    const uint64_t now = _sys.getMillis();
    if (_sound >= 0 && now < _soundEnd && _audio.speaker[i].priority < _audio.speaker[size_t(_sound)].priority)
        return;
    _mixer.stop(_handle);
    _sound = sound;
    _soundEnd = now + uint64_t(_audio.speaker[i].notes.size()) * kSoundClocks * 1000 / kTimerRate;
    if (_hasOutput)
        _handle = _mixer.play(made(i), audio::SoundType::kEffects);
}

void Console::waitForSound() {
    if (_sound >= 0 && _sys.getMillis() < _soundEnd)
        _keyboard.waitUntil(_soundEnd);
    _sound = -1;
}

void Console::stopSound() {
    _mixer.stop(_handle);
    _sound = -1;
}

void Console::startSong(int song) {
    stopSong();
    _song = song;
    if (!_musicOn || song < 0 || size_t(song) >= _audio.songs.size())
        return;
    // Not owned: the data outlives the console.
    const std::shared_ptr<const Song> notes(std::shared_ptr<const Song>(), &_audio.songs[size_t(song)]);
    _songHandle = _mixer.play(std::make_shared<SongStream>(notes, _sys.audioRate()), audio::SoundType::kMusic);
}

void Console::stopSong() {
    _mixer.stop(_songHandle);
    _song = -1;
}

void Console::setSoundCard(SoundCard card, bool quiet) {
    stopSound();
    _card = card;
    _quiet = quiet;
}

void Console::setMusicOn(bool on) {
    if (on == _musicOn)
        return;
    const int song = _song;
    stopSong();
    _musicOn = on;
    startSong(song);
}

// The monitor.

void Console::show(const Page &page) {
    for (int y = 0; y < Page::kScreenHeight; ++y)
        std::copy_n(page.shownRow(y), Page::kScreenWidth, _screen.row(y));
    _sys.updateScreen(_screen);
}

void Console::setLight(Light light) {
    _light = light;
    std::array<Color, ega::kColors> palette;
    for (size_t i = 0; i < palette.size(); ++i)
        palette[i] = ega::registerColor(inLight(int(i), light));
    _sys.setPalette(palette.data(), 0, int(palette.size()));
    _sys.updateScreen(_screen);
}

void Console::setColors(std::span<const uint8_t> registers) {
    std::array<Color, ega::kColors> palette;
    for (size_t i = 0; i < palette.size(); ++i)
        palette[i] = ega::registerColor(registers[i]);
    _sys.setPalette(palette.data(), 0, int(palette.size()));
    _sys.updateScreen(_screen);
}

void Console::fadeOut() {
    for (const Light light : {Light::kNormal, Light::kBright, Light::kDim, Light::kBlack}) {
        setLight(light);
        frames(kFadeFrames);
    }
}

void Console::fadeIn() {
    for (const Light light : {Light::kBlack, Light::kDim, Light::kBright, Light::kNormal}) {
        setLight(light);
        frames(kFadeFrames);
    }
}

} // namespace reluva::keen::galaxy
