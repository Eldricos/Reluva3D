// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/console.h"

#include "common/settings.h"
#include "graphics/ega.h"

#include <algorithm>
#include <cstddef>

namespace reluva::keen::vorticons {

namespace {

// The timer chip's rate, and what the games divide it by for a tick (0xbe8c).
constexpr uint64_t kTimerRate = 1193182;
constexpr uint64_t kTimerDivisor = 8192;
// A VGA card's pictures, a thousand seconds of them.
constexpr uint64_t kFrameRate = 70086;
// How long to sleep at most between looks at the keys.
constexpr uint64_t kNap = 5;
constexpr int kFadeFrames = 8;
constexpr const char *kContext = "game";

// What each light makes of a colour, as the card's registers have it (0x6c49).
uint8_t inLight(int color, Light light) {
    const bool bright = color >= 8;
    const int hue = color & 7;
    constexpr int kIntense = 0x18;
    switch (light) {
    case Light::kNormal:
        return uint8_t(bright ? hue | kIntense : hue);
    case Light::kBright:
        return uint8_t(bright ? hue | kIntense : 0);
    case Light::kDim:
        return uint8_t(bright ? hue : 0);
    case Light::kFlash:
        return uint8_t(hue | kIntense);
    case Light::kBlack:
        break;
    }
    return 0;
}

} // namespace

const KeyChoice Console::kDefaultKeys = {scan::kUp,  scan::kPageUp, scan::kRight, scan::kPageDown, scan::kDown,
                                         scan::kEnd, scan::kLeft,   scan::kHome,  scan::kCtrl,     scan::kAlt};

Console::Console(System &system, const std::map<std::string, std::string> &settings,
                 const std::vector<SoundEffect> &sounds, std::function<bool(bool)> quit)
    : _sys(system), _quit(std::move(quit)), _mixer(system.audioRate()) {
    std::vector<input::Action> actions = controlActions();
    for (const input::Action &action : actions) {
        const auto it = settings.find("binding." + action.context + "." + action.id);
        const std::vector<std::string> tokens =
            it == settings.end() ? action.defaultBindings : input::bindings(it->second);
        _bound.insert(_bound.end(), tokens.begin(), tokens.end());
        _actions.push_back({action.id, actionKey(action.id)});
    }
    _resolver.configure(actions, settings);
    _resolver.setContext(kContext);
    for (const SoundEffect &sound : sounds) {
        _sounds.push_back(std::make_shared<audio::Sound>(toSound(sound)));
        _lengths.push_back(int(sound.divisors.size()));
        _priorities.push_back(sound.priority);
    }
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

uint64_t Console::ticksNow() const {
    return _sys.getMillis() * kTimerRate / (kTimerDivisor * 1000);
}

uint32_t Console::clock() const {
    return uint32_t(ticksNow() - _clockStart);
}

void Console::setClock(uint32_t ticks) {
    _clockStart = ticksNow() - ticks;
}

void Console::poll() {
    _resolver.beginFrame();
    Event event;
    while (_sys.pollEvent(event)) {
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
            if (_quit(event.type == EventType::kReturnToLauncher))
                throw GameLeft{};
            continue;
        }
        if (event.type == EventType::kFocusLost)
            _held = {};
        _resolver.event(event);
        const bool isKey = event.type == EventType::kKeyDown || event.type == EventType::kKeyUp;
        if (isKey)
            keyEvent(event);
        // At each, for one let go at once.
        readActions(isKey && _typing);
    }
    readPads();
}

void Console::keyEvent(const Event &event) {
    const uint8_t code = scanCode(event.key);
    const bool down = event.type == EventType::kKeyDown;
    if (!code)
        return;
    // One that's bound does what it's bound to; so does one whose own use an
    // action has taken over.
    const bool taken = input::reservesNativeKey(_bound, event.key) ||
                       std::ranges::find(_actions, code, &ActionState::scanCode) != _actions.end();
    if (!down || _typing || !taken)
        press(code, down);
}

void Console::press(uint8_t code, bool down) {
    _held[code] = down;
    if (down)
        _last = code | 0x80;
}

// No more often than the monitor shows a picture: working out what a pad
// means takes longer than all else that's done at each look.
void Console::readPads() {
    constexpr uint64_t kPicture = 14; // milliseconds
    const uint64_t now = _sys.getMillis();
    if (now < _nextPads)
        return;
    _nextPads = now + kPicture;
    bool any = false;
    for (size_t player = 0; player < _hasPad.size(); ++player) {
        GamepadState pad;
        const bool has = _sys.readGamepad(int(player), pad);
        any = any || has || _hasPad[player];
        _hasPad[player] = has;
        _resolver.controller(int(player), has ? &pad : nullptr);
    }
    if (any)
        readActions(false);
}

void Console::readActions(bool typed) {
    for (ActionState &action : _actions) {
        const bool down = _resolver.value(action.id) != 0;
        if (action.scanCode && down != action.down && !typed)
            press(action.scanCode, down);
        action.down = down;
    }
}

bool Console::acting(std::string_view action) const {
    const auto found = std::ranges::find(_actions, action, &ActionState::id);
    return !_typing && found != _actions.end() && found->down;
}

void Console::waitUntil(uint64_t ms) {
    while (true) {
        poll();
        const uint64_t now = _sys.getMillis();
        if (now >= ms)
            return;
        _sys.delayMillis(uint32_t(std::min(ms - now, kNap)));
    }
}

int Console::step() {
    if (_pace) {
        poll();
        const int ticks = _pace();
        _lastStep += uint32_t(ticks);
        setClock(_lastStep);
        return ticks;
    }
    const uint64_t due = (_clockStart + _lastStep + kLeastTicks) * kTimerDivisor * 1000;
    waitUntil((due + kTimerRate - 1) / kTimerRate);
    const uint32_t now = clock();
    const int ticks = int(std::clamp<int64_t>(int64_t(now) - _lastStep, 0, kMostTicks));
    _lastStep = now;
    return ticks;
}

void Console::frames(int count) {
    const uint64_t now = _sys.getMillis();
    const uint64_t frame = now * kFrameRate / 1000000 + uint64_t(count);
    waitUntil((frame * 1000000 + kFrameRate - 1) / kFrameRate);
}

Controls Console::controls() {
    poll();
    // A key that's bound in the launcher isn't one of the game's own choice.
    const auto chosen = [this](size_t i) { return _held[_choice[i]]; };
    int across = 0;
    int down = 0;
    const auto direction = [&](const char *action, size_t choice, int x, int y) {
        if (!acting(action) && !chosen(choice))
            return;
        // A diagonal key overrules the others; those only add up.
        if (x)
            across = x;
        if (y)
            down = y;
    };
    direction("up", 0, 0, -1);
    direction("right", 2, 1, 0);
    direction("down", 4, 0, 1);
    direction("left", 6, -1, 0);
    direction("up_right", 1, 1, -1);
    direction("up_left", 7, -1, -1);
    direction("down_right", 3, 1, 1);
    direction("down_left", 5, -1, 1);
    constexpr std::array<int, 9> kDirections = {7, 0, 1, 6, Controls::kNoDirection, 2, 5, 4, 3};
    Controls out;
    out.direction = kDirections[size_t((down + 1) * 3 + across + 1)];
    const bool shoot = acting("shoot");
    out.jump = shoot || acting("jump") || chosen(8);
    out.pogo = shoot || acting("pogo") || chosen(9);
    return out;
}

char Console::keyWaiting() const {
    return _last & 0x80 ? keyCharacter(_last & 0x7f) : '\0';
}

void Console::clearKeys() {
    _held = {};
    _last = 0;
}

void Console::play(int sound) {
    const size_t i = size_t(sound - 1);
    if (sound < 1 || i >= _sounds.size())
        return;
    const uint64_t now = ticksNow();
    if (_sound && now < _soundEnd && _priorities[i] < _priorities[size_t(_sound - 1)])
        return;
    _mixer.stop(_handle);
    _sound = sound;
    _soundEnd = now + uint64_t(_lengths[i]);
    _handle = _mixer.play(_sounds[i], audio::SoundType::kEffects, _soundOn ? audio::kMaxVolume : 0);
}

void Console::waitForSound() {
    if (_sound && ticksNow() < _soundEnd)
        waitUntil((_soundEnd * kTimerDivisor * 1000 + kTimerRate - 1) / kTimerRate);
    _sound = 0;
}

void Console::holdSound() {
    const uint64_t now = ticksNow();
    _heldSound = now < _soundEnd ? _sound : 0;
    _soundLeft = _heldSound ? _soundEnd - now : 0;
    _heldHandle = _handle;
    _mixer.setPaused(_heldHandle, true);
    _handle = audio::kNoSound;
    _sound = 0;
}

void Console::releaseSound() {
    _mixer.stop(_handle);
    _handle = _heldHandle;
    _mixer.setPaused(_handle, false);
    _sound = _heldSound;
    _soundEnd = ticksNow() + _soundLeft;
}

void Console::setSoundOn(bool on) {
    _soundOn = on;
    _mixer.setVolume(_handle, on ? audio::kMaxVolume : 0);
    _mixer.setVolume(_heldHandle, on ? audio::kMaxVolume : 0);
}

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

void Console::fadeOut() {
    frames(1);
    for (const Light light : {Light::kNormal, Light::kBright, Light::kDim, Light::kBlack}) {
        setLight(light);
        if (light != Light::kBlack)
            frames(kFadeFrames);
    }
}

void Console::fadeIn() {
    frames(1);
    for (const Light light : {Light::kBlack, Light::kDim, Light::kNormal}) {
        setLight(light);
        if (light != Light::kNormal)
            frames(kFadeFrames);
    }
}

} // namespace reluva::keen::vorticons
