// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The computer that episodes 1 to 3 run on, as they see it: its clock, its
// keyboard, its speaker and its monitor. See
// docs/engines/keen/systems/vorticons-steps.md.

#include "audio/mixer.h"
#include "common/input_actions.h"
#include "common/system.h"
#include "engines/keen/vorticons/page.h"
#include "engines/keen/vorticons/sounds.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::keen::vorticons {

/** Thrown when the player leaves the game, wherever it waits; the engine's run() catches it. */
struct GameLeft {};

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

/** A PC keyboard's numbers for its keys (its scan codes), those that the games ask for. */
namespace scan {
constexpr uint8_t kEscape = 0x01;
constexpr uint8_t kBackspace = 0x0e;
constexpr uint8_t kTab = 0x0f;
constexpr uint8_t kT = 0x14;
constexpr uint8_t kO = 0x18;
constexpr uint8_t kEnter = 0x1c;
constexpr uint8_t kCtrl = 0x1d;
constexpr uint8_t kD = 0x20;
constexpr uint8_t kG = 0x22;
constexpr uint8_t kLeftShift = 0x2a;
constexpr uint8_t kC = 0x2e;
constexpr uint8_t kAlt = 0x38;
constexpr uint8_t kSpace = 0x39;
constexpr uint8_t kF1 = 0x3b;
constexpr uint8_t kF2 = 0x3c;
constexpr uint8_t kF3 = 0x3d;
constexpr uint8_t kF4 = 0x3e;
constexpr uint8_t kF5 = 0x3f;
constexpr uint8_t kHome = 0x47;
constexpr uint8_t kUp = 0x48;
constexpr uint8_t kPageUp = 0x49;
constexpr uint8_t kLeft = 0x4b;
constexpr uint8_t kRight = 0x4d;
constexpr uint8_t kEnd = 0x4f;
constexpr uint8_t kDown = 0x50;
constexpr uint8_t kPageDown = 0x51;
} // namespace scan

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
    bool held(uint8_t scanCode) const { return _held[scanCode]; }
    /** The last key pressed, 0 after clearKeys(). */
    uint8_t lastKey() const { return _last & 0x7f; }
    /** The character of a key pressed and not yet taken, 1 for one without, or 0 if there's none. */
    char keyWaiting() const;
    /** Takes it. */
    void takeKey() { _last &= 0x7f; }
    /** While the player types, a key is only its own, whatever the launcher has it do. */
    void setTyping(bool on) { _typing = on; }
    /** Forgets every key. */
    void clearKeys();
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
    /** Goes to black by steps, or back from it. */
    ///@{
    void fadeOut();
    void fadeIn();
    ///@}

private:
    uint64_t ticksNow() const;
    void waitUntil(uint64_t ms);
    void poll();
    void keyEvent(const Event &event);
    void press(uint8_t scanCode, bool down);
    /** @param typed Whether a key has just been typed, which then isn't an action's. */
    void readActions(bool typed);
    void readPads();
    bool acting(std::string_view action) const;

    System &_sys;
    std::function<bool(bool)> _quit;
    std::function<int()> _pace;

    uint64_t _clockStart = 0; // the ticks at which the game's clock was 0
    uint32_t _lastStep = 0;

    input::Resolver _resolver;
    std::vector<std::string> _bound; // every input that's bound to an action
    /** One of the launcher's controls, as it was when an input last changed. */
    struct ActionState {
        std::string id;
        uint8_t scanCode; // the key it presses, or 0
        bool down = false;
    };
    std::vector<ActionState> _actions;
    std::array<bool, 2> _hasPad = {};
    uint64_t _nextPads = 0; // when they're read again, in milliseconds
    std::array<bool, 128> _held = {};
    uint8_t _last = 0; // the scan code, with 0x80 until it's taken
    bool _typing = false;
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

    Surface _screen;
    Light _light = Light::kBlack;
};

/** The launcher's Game Controls for episodes 1 to 3 (keys.cpp). */
std::vector<input::Action> controlActions();

/** The key that an action of theirs presses; 0 for a direction or a button. */
uint8_t actionKey(const std::string &action);

/** A key's scan code by its number in events; 0 for one that an old keyboard hasn't got. */
uint8_t scanCode(uint32_t key);

/** What the games' own table has for a key: its character in lower case, 1 for a key without, or 0. */
char keyCharacter(uint8_t scanCode);

/** A letter as a capital; anything else as it is. */
constexpr char upperCase(char c) {
    return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
}

} // namespace reluva::keen::vorticons
