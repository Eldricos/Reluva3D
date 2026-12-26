// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/cut_scenes.h"

#include "engines/jedi/enlarged.h"

#include "audio/fm_synth.h"
#include "common/events.h"
#include "common/log.h"
#include "graphics/palette.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr const char *kList = "CUTSCENE.LST";
constexpr const char *kMoreSounds[] = {"bigsfx.lfd", "jedisfx.lfd"};
constexpr int kCrawlScene = 30;

// The original's timer, whose clock for the films counts two a tick, and
// how many of the clock's a frame lasts at each speed from 4 to 20 (0x9d0c0).
constexpr double kTimerMillis = 1000 * 8192 / 1193182.0;
constexpr int kSlowest = 4;
constexpr int kFastest = 20;
constexpr int kFrameClocks[] = {42, 49, 40, 35, 31, 28, 25, 23, 20, 19, 17, 16, 15, 14, 13, 12, 12};
// A VGA's picture in 320 by 200.
constexpr double kDisplayMillis = 1000 / 70.086;

constexpr int kPollMillis = 5;

audio::MidiPlayer::MakeSynth orFm(audio::MidiPlayer::MakeSynth makeSynth) {
    if (makeSynth)
        return makeSynth;
    return [](int rate) { return std::make_unique<audio::FMSynth>(rate); };
}

// How long a frame lasts, in the clock's own.
int clocksOf(int speed) {
    return kFrameClocks[std::clamp(speed, kSlowest, kFastest) - kSlowest];
}

// The same in whole ticks.
int ticksOf(int speed) {
    return (clocksOf(speed) + 1) / 2;
}

} // namespace

CutScenes::CutScenes(System &system, const GameFiles &files, audio::Mixer *mixer,
                     audio::MidiPlayer::MakeSynth makeSynth, const ScreenSize &size)
    : _system(system), _files(files), _mixer(mixer),
      _player(std::make_shared<audio::ImusePlayer>(orFm(std::move(makeSynth)))), _music(files, *_player),
      _sounds(mixer), _size(size), _started(system.getMillis()) {
    _surface.create(_size.w(), _size.h(), PixelFormat::kCLUT8);
    _player->setSpeed(kImuseSpeed);
    if (_mixer)
        _playerHandle = _mixer->playOutput(_player, audio::SoundType::kMusic);
}

CutScenes::~CutScenes() {
    if (_mixer)
        _mixer->stop(_playerHandle);
}

Error CutScenes::open() {
    std::vector<uint8_t> data;
    if (Error err = _files.read(kList, data))
        return err;
    if (Error err = parseCutScenes(data, _scenes))
        return Error::fail(std::string(kList) + ": " + err.message);
    if (Error err = _music.open())
        return err;
    for (const char *name : kMoreSounds)
        if (const auto *path = _files.findLfd(name))
            return _moreSounds.open(*path);
    return Error::success();
}

void CutScenes::setVolumes(int sounds, int music) {
    _sounds.setAllVolume(sounds);
    _musicVolume = music;
}

bool CutScenes::play(int first) {
    _wish = Wish::kNone;
    _pad.release();
    size_t failed = 0; // in a row: a list can go round in a circle
    for (int number = first; number > 0 && _wish != Wish::kLeave && failed < _scenes.size();) {
        const auto scene = std::ranges::find(_scenes, number, &CutScene::number);
        if (scene == _scenes.end())
            break;
        failed = playScene(*scene) ? 0 : failed + 1;
        number = _wish == Wish::kSkip ? scene->skip : scene->next;
    }
    _sounds.stop();
    _player->stop();
    return _wish != Wish::kLeave;
}

// 0x9d2ba. False if it can't be played.
bool CutScenes::playScene(const CutScene &scene) {
    _wish = Wish::kNone;
    _current = scene.number;
    if (scene.music > 0)
        _music.setSequence(scene.music);
    FilmPlayer film;
    if (Error err = openFilm(scene, film)) {
        log::warning("Cut scene %d: %s", scene.number, err.message.c_str());
        return false;
    }
    _player->setVolume(std::clamp(scene.volume * _musicVolume / 100, 0, audio::kImuseMaxVolume));
    while (!film.finished() && _wish == Wish::kNone) {
        // What is heard is a frame ahead of the picture: the original gets
        // each frame ready before it waits for its time.
        film.next(_screen.colors);
        for (const FilmPlayer::SoundCommand &command : film.sounds())
            _sounds.obey(command);
        if (film.cue())
            _music.cue(*film.cue());
        waitForFrame(ticksOf(scene.speed));
        show(film);
        poll();
    }
    _sounds.close();
    // Each scene takes the screen to show the last frame as it was drawn, not
    // as it was shown (0x9fb95): stars of `rob1` stay on in `jabba1`.
    _screen.assumed = film.picture().pixels;
    return true;
}

Error CutScenes::openFilm(const CutScene &scene, FilmPlayer &film) {
    const std::filesystem::path *path = _files.findLfd(scene.archive);
    if (!path)
        return Error::fail(scene.archive + " isn't there");
    LfdArchive archive;
    if (Error err = archive.open(*path))
        return err;
    // What the ticks make a frame longer than it should be holds the text up.
    std::optional<int> crawlLag;
    if (scene.number == kCrawlScene)
        crawlLag = ticksOf(scene.speed) * 2 - clocksOf(scene.speed);
    if (Error err = film.open(archive, scene.film, crawlLag))
        return err;
    return _sounds.open(film.film(), {&archive, &_moreSounds});
}

// 0xc8519. What a frame took too long is lost, not made up for.
void CutScenes::waitForFrame(int ticks) {
    waitUntil(double(_lastFrame + ticks) * kTimerMillis);
    _lastFrame = std::max(_lastFrame + ticks, int64_t(now() / kTimerMillis));
}

void CutScenes::show(const FilmPlayer &film) {
    Transition transition(_screen.colors, film.picture(), film.cut());
    // Each change of the colours takes a refresh of the original's display.
    // One that's slower here misses some steps, but never the last.
    double refresh = std::floor(now() / kDisplayMillis) * kDisplayMillis;
    while (!transition.done()) {
        const bool colorsChanged = transition.step(_screen);
        if (colorsChanged)
            refresh += kDisplayMillis;
        if (!transition.done() && (!colorsChanged || now() > refresh))
            continue;
        if (colorsChanged)
            waitUntil(refresh);
        present();
    }
}

void CutScenes::present() {
    Palette palette;
    palette.loadVga(_screen.colors.data());
    _system.setPalette(palette.colors().data(), 0, 256);
    const auto &colors = palette.colors();
    const auto darkest = std::ranges::min_element(colors, {}, [](const Color &c) { return c.r + c.g + c.b; });
    putInMiddle(_screen.pixels, _size, uint8_t(darkest - colors.begin()), _surface);
    _system.updateScreen(_surface);
}

void CutScenes::waitUntil(double millis) {
    for (;;) {
        poll();
        const double time = now();
        _sounds.advance((time - _heard) / 1000);
        _heard = time;
        if (time >= millis || _wish == Wish::kLeave)
            return;
        _system.delayMillis(uint32_t(std::min(std::ceil(millis - time), double(kPollMillis))));
    }
}

void CutScenes::poll() {
    Event event;
    while (_wish != Wish::kLeave && _system.pollEvent(event)) {
        _pad.handle(event);
        obey(event);
    }
    GamepadState pad;
    const bool isThere = _system.readGamepad(pad);
    _pad.read(isThere ? &pad : nullptr, _system.getMillis());
    while (_wish != Wish::kLeave && _pad.poll(event))
        obey(event);
}

// 0x9c6ed. The scene ends once the frame has been shown.
void CutScenes::obey(const Event &event) {
    if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
        _wish = Wish::kLeave;
    } else if (event.type == EventType::kKeyDown && !event.repeat) {
        if (event.key == key::kReturn || event.key == key::kEscape)
            _wish = Wish::kSkip;
        else if (event.key == key::kSpace)
            _wish = Wish::kNext;
    } else if (event.type == EventType::kMouseDown) {
        if (event.button == MouseButton::kRight)
            _wish = Wish::kSkip;
        else if (event.button == MouseButton::kLeft)
            _wish = Wish::kNext;
    }
}

} // namespace reluva::jedi
