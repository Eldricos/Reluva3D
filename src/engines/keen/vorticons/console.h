// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The computer that episodes 1 to 3 run on, as they see it: its clock, its
// keyboard, its speaker and its monitor. See
// docs/engines/keen/systems/vorticons-steps.md.

#include "audio/mixer.h"
#include "common/system.h"
#include "engines/keen/keyboard.h"
#include "engines/keen/monitor.h"
#include "engines/keen/vorticons/page.h"
#include "engines/keen/vorticons/sounds.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

/** What the player wants, as the keys or a joystick have it. */
struct Controls {
    static constexpr int kNoDirection = 8;
    int direction = kNoDirection; ///< Clockwise from 0, up.
    bool jump = false;
    bool pogo = false;

    /** Whether either button is held. */
    bool button() const { return jump || pogo; }
    /** -1 for up or down with left, or left; 1 for the same with right; else 0. */
    int sideways() const { return direction >= 1 && direction <= 3 ? 1 : direction >= 5 && direction <= 7 ? -1 : 0; }
    /** -1 for any direction upwards, 1 for any downwards; else 0. */
    int upOrDown() const { return direction == 7 || direction <= 1 ? -1 : direction >= 3 && direction <= 5 ? 1 : 0; }
};

/** What the monitor makes of the colours. */
enum class Light {
    kNormal,
    kBright, ///< Only the bright ones, a fade's first step.
    kDim,    ///< The bright ones as the dark ones, the rest black: a dark room, or a fade's second step.
    kBlack,
    kFlash, ///< All of them as their bright ones: a camera's.
};

/** The keys the games let the player choose, by number: directions as Controls has them, then the two buttons. */
using KeyChoice = std::array<uint8_t, 10>;

/** The computer. Everything that takes time waits here, and hears the player meanwhile. */
class Console {
public:
    /** Ticks of the game's clock that a step takes at least, and at most. */
    ///@{
    static constexpr int kLeastTicks = 6;
    static constexpr int kMostTicks = 15;
    ///@}

    /**
     * @param settings The game's, as GameTarget::settings has them.
     * @param sounds   As the game counts them, from 1.
     * @param quit     Asks whether to leave after all; given whether to go to the launcher.
     */
    Console(System &system, const std::map<std::string, std::string> &settings, const std::vector<SoundEffect> &sounds,
            std::function<bool(bool)> quit);
    ~Console();
    Console(const Console &) = delete;
    Console &operator=(const Console &) = delete;

    /** Sets the screen up. */
    Error start();

    // Time.

    /** The game's clock, in ticks of 145.65 a second, which it sets back at times. */
    ///@{
    uint32_t clock() const;
    void setClock(uint32_t ticks);
    ///@}
    /** Waits until the next step is due, and gives how many ticks it takes. */
    int step();
    /** Has the next step counted from now. */
    void restartStep() { _lastStep = clock(); }
    /** Waits for the monitor's next `count` pictures, 70 a second. */
    void frames(int count);
    /** The clock as it was when the last step began. */
    uint32_t lastStep() const { return _lastStep; }
    /** Has each step's ticks come from `pace` instead of the time: to play a list of keys. */
    void setPace(std::function<int()> pace) { _pace = std::move(pace); }

    // Keys.

    /** The player's controls now. */
    Controls controls();
    /** Whether a key is down, until clearKeys(). */
    bool held(uint8_t scanCode) const { return _keyboard.held(scanCode); }
    /** The last key pressed, 0 after clearKeys(). */
    uint8_t lastKey() const { return _keyboard.last(); }
    /** The character of a key pressed and not yet taken, 1 for one without, or 0 if there's none. */
    char keyWaiting() const { return _keyboard.waiting(); }
    /** Takes it. */
    void takeKey() { _keyboard.take(); }
    /** While the player types, a key is only its own, whatever the launcher has it do. */
    void setTyping(bool on) { _keyboard.setTyping(on); }
    /** Forgets every key. */
    void clearKeys() { _keyboard.clear(); }
    /** What the player chose in the game's own window, besides the launcher's controls. */
    ///@{
    const KeyChoice &keyChoice() const { return _choice; }
    void setKeyChoice(const KeyChoice &choice) { _choice = choice; }
    static const KeyChoice kDefaultKeys;
    ///@}

    // Sound.

    /** Starts a sound, unless a more important one is playing. */
    void play(int sound);
    /** Waits until none plays. */
    void waitForSound();
    /** Holds the sound playing while a window is open, or lets it go on. */
    ///@{
    void holdSound();
    void releaseSound();
    ///@}
    /** Whether sounds are heard; they take their time either way. */
    ///@{
    bool soundOn() const { return _soundOn; }
    void setSoundOn(bool on);
    ///@}

    /** Tells the player of something that went wrong outside the game. */
    void showError(const std::string &title, const std::string &text) { _sys.showError(title, text); }

    // The monitor.

    /** Shows a page, in the light last set. */
    void show(const Page &page);
    /** The light it's all shown in, from now on. */
    ///@{
    void setLight(Light light);
    Light light() const { return _light; }
    ///@}
    /** Has the border round the picture be brown, or its usual cyan; so it is again with each light. */
    void setBorderLit(bool lit) { _monitor.setBorder(lit ? kLitBorder : kUsualBorder); }
    /** Goes to black by steps, or back from it. */
    ///@{
    void fadeOut();
    void fadeIn();
    ///@}

private:
    // The registers' values that every table of colours ends with (0x6c49), and that a flash has.
    static constexpr uint8_t kUsualBorder = 3;
    static constexpr uint8_t kLitBorder = 0xe;

    uint64_t ticksNow() const;

    System &_sys;
    Monitor _monitor;
    Keyboard _keyboard;
    std::function<int()> _pace;

    uint64_t _clockStart = 0; // the ticks at which the game's clock was 0
    uint32_t _lastStep = 0;

    KeyChoice _choice = kDefaultKeys;

    // The sound playing, by the time: the same whether anything is heard or not.
    std::vector<std::shared_ptr<const audio::Sound>> _sounds;
    std::vector<int> _lengths; // in ticks
    std::vector<uint8_t> _priorities;
    audio::Mixer _mixer;
    audio::SoundHandle _handle = audio::kNoSound;
    int _sound = 0; // counted from 1; 0 for none
    uint64_t _soundEnd = 0;
    uint64_t _soundLeft = 0; // of one held
    int _heldSound = 0;
    audio::SoundHandle _heldHandle = audio::kNoSound;
    bool _soundOn = true;
    bool _hasOutput = false;

    Light _light = Light::kBlack;
};

/** The launcher's Game Controls for episodes 1 to 3 (keys.cpp). */
std::vector<ControlKey> controlKeys();

} // namespace reluva::keen::vorticons
