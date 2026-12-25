// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sierra's Adventure Game Interpreter: the engine's MetaEngine, and its Engine.

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/agi/controls.h"
#include "engines/agi/detection.h"
#include "engines/agi/game/interpreter.h"
#include "engines/agi/game/sound_output.h"
#include "engines/engine.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr const char *kSoundSetting = "sound_device";
constexpr const char *kTandySound = "tandy";
constexpr const char *kSpeakerSound = "speaker";

SoundDevice soundDevice(const GameTarget &target) {
    const auto chosen = target.settings.find(kSoundSetting);
    const bool speaker = chosen != target.settings.end() && chosen->second == kSpeakerSound;
    return speaker ? SoundDevice::kSpeaker : SoundDevice::kTandy;
}

/** The game running, until the player or the game itself quits. */
class AgiEngine : public Engine, private Host {
public:
    AgiEngine(System &system, const GameTarget &target)
        : _sys(system), _target(target), _controls(target.settings),
          _sound(std::make_shared<SoundOutput>(soundDevice(target))),
          _game(*this, uint16_t(system.getMillis()), soundDevice(target)) {}

    Error run() override {
        if (Error err = _game.open(_target.path))
            return err;
        copySavesOnce(kMotherGooseName, _target.path, _target.savePath);
        _game.setSaves(_target.savePath);
        if (Error err = _sys.initGraphics(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8))
            return err;
        _sys.setPalette(kColours.data(), 0, int(kColours.size()));
        _sys.setWindowTitle("Reluva - " + _target.description);
        _sys.setTextInput(true); // the player's name is typed
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        mixer.playOutput(_sound, audio::SoundType::kMusic);
        // Without anything to play on, the game goes on silently.
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        _next = _sys.getMillis();
        const Error err = _game.run();
        if (heard)
            _sys.stopAudio();
        _sys.setTextInput(false);
        return err;
    }

private:
    bool nextTick(const Surface &screen) override {
        constexpr uint64_t kTick = 1000 / kTicksPerSecond;
        constexpr uint64_t kMostBehind = 4 * kTick;
        constexpr uint64_t kPollEvery = 5;
        _sys.updateScreen(screen);
        _next += kTick;
        // After a hold-up the game goes on from where it was, rather than catch up.
        if (const uint64_t now = _sys.getMillis(); now > _next + kMostBehind)
            _next = now;
        while (takeInput()) {
            const uint64_t now = _sys.getMillis();
            if (now >= _next)
                break;
            _sys.delayMillis(uint32_t(std::min(_next - now, kPollEvery)));
        }
        return !_quit;
    }
    void playSound(const std::shared_ptr<const Sound> &sound) override { _sound->play(sound); }
    void stopSound() override { _sound->stop(); }
    void setQuieter(uint8_t steps) override { _sound->setQuieter(steps); }

    // False when the player is leaving.
    bool takeInput() {
        _controls.setTyping(_game.typing());
        Event event;
        while (_sys.pollEvent(event)) {
            if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                _quit = true;
            else
                _controls.event(event, _game.input());
        }
        std::array<GamepadState, 2> states;
        std::array<const GamepadState *, 2> pads{};
        for (int player = 0; player < 2; ++player)
            if (_sys.readGamepad(player, states[size_t(player)]))
                pads[size_t(player)] = &states[size_t(player)];
        _controls.step(pads, _game.input());
        return !_quit;
    }

    System &_sys;
    GameTarget _target;
    Controls _controls;
    std::shared_ptr<SoundOutput> _sound;
    Interpreter _game;
    uint64_t _next = 0; // when the next tick is due, in milliseconds
    bool _quit = false;
};

/** The engine as the launcher sees it. */
class AgiMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "agi"; }
    const char *name() const override { return "AGI"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMotherGooseId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyGame(motherGooseFiles(), dir);
    }

    // The interpreter: a DOS program, with no icon to find in it.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kMotherGooseId ? std::vector<std::string>{"agi"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMotherGooseId)
            return {};
        const auto found = detect(dir);
        const bool english = !found.empty() && found[0].language == "en";
        return {"Mixed-Up Mother Goose", "", "", english ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kMotherGooseId)
            return caps;
        // Its menus have none: Special holds the sound, the monitor and the joystick.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.resumeRestriction =
            "The game asks who is playing when it starts, and goes on from that child's saved game.";
        caps.pauseRestriction = "Pausing hasn't been tried with this game yet.";
        caps.fpsRestriction = "The game moves in steps of its own, as fast as its Speed menu says.";
        return caps;
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption sound;
        sound.key = kSoundSetting;
        sound.label = "Sound";
        sound.tooltip = "What the sounds are played on. The music is written in three parts, and noises in a fourth: "
                        "a Tandy 1000 plays them all, a PC's speaker only the first.";
        sound.choices = {{kTandySound, "Tandy 1000"}, {kSpeakerSound, "PC Speaker"}};
        return {sound};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kMotherGooseId ? playActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<AgiEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::agi

namespace reluva {

const MetaEngine &agiMetaEngine() {
    static const agi::AgiMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
