// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The computer that episodes 4 and 5 run on, as they see it: its clock, its
// keyboard, its speaker, its AdLib and its monitor. See
// docs/engines/keen/systems/galaxy-steps.md.

#include "audio/mixer.h"
#include "common/system.h"
#include "engines/keen/galaxy/audio.h"
#include "engines/keen/galaxy/controls.h"
#include "engines/keen/galaxy/page.h"
#include "engines/keen/keyboard.h"
#include "engines/keen/monitor.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::galaxy {

/** What the monitor makes of the colours: a fade's steps. */
enum class Light : uint8_t { kBlack, kDim, kBright, kNormal, kPale, kWhite };

/** What plays the sounds. */
enum class SoundCard : uint8_t { kNone, kSpeaker, kAdLib };

/** The keys the player can choose, in the order the program has them. */
struct KeyChoice {
    uint8_t jump = scan::kCtrl;
    uint8_t pogo = scan::kAlt;
    std::array<uint8_t, 8> directions = {scan::kHome,  scan::kUp,  scan::kPageUp, scan::kLeft,
                                         scan::kRight, scan::kEnd, scan::kDown,   scan::kPageDown};
    uint8_t shoot = scan::kSpace;
};

/** The computer. Everything that takes time waits here, and hears the player meanwhile. */
class Console {
public:
    /** Ticks of the game's clock that a step takes at least, and at most. */
    ///@{
    static constexpr int kLeastTicks = 2;
    static constexpr int kMostTicks = 5;
    ///@}

    /**
     * @param settings The game's, as GameTarget::settings has them.
     * @param audio    It has to outlive the console.
     * @param quit     Asks whether to leave after all; given whether to go to the launcher.
     */
    Console(System &system, const std::map<std::string, std::string> &settings, const Audio &audio,
            std::function<bool(bool)> quit);
    ~Console();
    Console(const Console &) = delete;
    Console &operator=(const Console &) = delete;

    /** Sets the screen up. */
    Error start();

    // Time.

    /** The game's clock, in ticks of 70.09 a second. */
    ///@{
    uint32_t clock() const { return uint32_t(ticksNow() - _clockStart); }
    void restartClock(uint32_t ticks);
    ///@}
    /** The hundredths of the second that it is. */
    int hundredths() const { return int(_sys.getMillis() / 10 % 100); }
    /** Waits until the next step is due, and gives how many ticks it takes. */
    int step();
    /** The same for a demo's, which all take three. */
    void demoStep();
    /** Has the next step begin now, after something that isn't the level's. */
    void skipTime();
    /** The clock as it was when the last step began. */
    uint32_t lastStep() const { return _lastStep; }
    /** Waits for the monitor's next `count` pictures, 70 a second. */
    void frames(int count);
    /** Has each step's ticks come from `pace` instead of the time: to play a list of keys. */
    void setPace(std::function<int()> pace) { _pace = std::move(pace); }

    // Keys.

    /** The key pressed since forgetKeys(), by its scan code: a launcher's control's too. 0 for none. */
    uint8_t key() const { return _keyboard.last(); }
    /** Every key is taken as let go until it's pressed again. */
    void forgetKeys() { _keyboard.clear(); }
    /** Waits until a key's pressed. */
    void waitForKey();
    /** The same, and has it stay in key(). */
    void untilKey();
    /** The same for some ticks at most; whether one was. */
    bool waitForKey(int ticks);
    /** The player's controls now. */
    Controls controls();
    /** Whether the key to shoot with is held. */
    bool shooting() const;
    /** The keys, for who asks for one by itself. */
    Keyboard &keyboard() { return _keyboard; }
    /** What the player chose in the game's own panel, besides the launcher's controls. */
    ///@{
    const KeyChoice &keyChoice() const { return _choice; }
    void setKeyChoice(const KeyChoice &choice) { _choice = choice; }
    ///@}

    // Sound.

    /** Starts a sound, unless a more important one is playing. */
    void play(int sound);
    /** Waits until none plays. */
    void waitForSound();
    /** Ends the one playing. */
    void stopSound();
    /** Plays a song over and over; none for a number there isn't. */
    void startSong(int song);
    /** Ends the one playing. */
    void stopSong();
    /** What plays the sounds, and whether songs are heard. */
    ///@{
    SoundCard soundCard() const { return _card; }
    bool quiet() const { return _quiet; } ///< An AdLib's sounds are.
    void setSoundCard(SoundCard card, bool quiet = false);
    bool musicOn() const { return _musicOn; }
    void setMusicOn(bool on);
    ///@}

    // The monitor.

    /** Shows a page, in the light last set. */
    void show(const Page &page);
    /** How bright the picture is. */
    ///@{
    void setLight(Light light);
    Light light() const { return _light; }
    ///@}
    /** Has the card make other colours, as its registers have them, until the next light. */
    void setColors(std::span<const uint8_t> registers);
    /** The colour of the border round the picture, 0 to 15 (0x1d149). */
    ///@{
    void setBorder(uint8_t color) { _monitor.setBorder(color); }
    uint8_t border() const { return _monitor.border(); }
    ///@}
    /** Goes to black by steps, or back from it. */
    ///@{
    void fadeOut();
    void fadeIn();
    ///@}

private:
    uint64_t ticksNow() const;
    void waitForClock(uint32_t ticks);

    const std::shared_ptr<const audio::Sound> &made(size_t sound);

    System &_sys;
    Monitor _monitor;
    Keyboard _keyboard;
    std::function<int()> _pace;

    uint64_t _clockStart = 0; // the ticks at which the game's clock was 0
    uint32_t _lastStep = 0;

    KeyChoice _choice;

    const Audio &_audio;
    audio::Mixer _mixer;
    SoundCard _card = SoundCard::kAdLib;
    bool _quiet = false;
    bool _musicOn = true;
    // The sound playing, by the time: the same whether anything is heard or not.
    std::array<std::vector<std::shared_ptr<const audio::Sound>>, 3> _sounds; // for each card, and a quiet AdLib
    audio::SoundHandle _handle = audio::kNoSound;
    int _sound = -1;
    uint64_t _soundEnd = 0; // in milliseconds
    audio::SoundHandle _songHandle = audio::kNoSound;
    int _song = -1;
    bool _hasOutput = false;

    Light _light = Light::kBlack;
};

/** The launcher's Game Controls for episodes 4 and 5 (keys.cpp). */
std::vector<ControlKey> controlKeys();

} // namespace reluva::keen::galaxy
