// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once
#include "common/pause_clock.h"
#include "common/picture_adjust.h"
#include "common/frame_pacer.h"
#include "backends/platform/sdl3/sdl_indexed_picture.h"
#include "backends/platform/sdl3/sdl_look_preview.h"
#include "backends/platform/sdl3/sdl_presenter.h"

#include "common/system.h"
#include "common/settings.h"
#include "common/shortcuts.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <mutex>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace reluva::avi {
class Recorder;
}

namespace reluva {

class SdlGpuRenderer;

/**
 * The System on SDL 3: one window, drawn with SDL's renderer (on a GPU
 * device of its own where there is one, which 3D needs), its sound, input,
 * game controller and the operating system's sockets.
 */
class SdlSystem : public System {
public:
    SdlSystem();
    ~SdlSystem() override;
    SdlSystem(const SdlSystem &) = delete;
    SdlSystem &operator=(const SdlSystem &) = delete;

    /**
     * Starts SDL and opens the window and its renderer. Without a sound
     * device it still succeeds (startAudio says so later); without a GPU
     * device, with no 3D.
     */
    Error init();

    /** The window and its renderer, for the launcher, which draws with ImGui directly on SDL. */
    ///@{
    SDL_Window *window() const { return _window; }
    SDL_Renderer *renderer() const { return _renderer; }
    /**
     * The launcher's preview of a display look: the testbed's pattern at
     * `ms` milliseconds as a w x h window would show it with `options`.
     * The texture is the system's, good until the next call; null without
     * a renderer.
     */
    SDL_Texture *drawLookPreview(const DisplayOptions &options, uint64_t ms, int w, int h);
    /** Whether looks that need the GPU post stage can be shown. */
    bool hasPostStage() const { return _post != nullptr; }
    /** Where the game's picture is in the window now (for tools reading the window back). */
    PictureLayout pictureLayout() const { return _presenter.layout(_renderer); }
    /**
     * The game's picture as drawn since this was last called or a frame
     * presented (screenshot_source=game's), the caller's to destroy; null if
     * none. For tools that take the place of the frame's own before-present.
     */
    SDL_Surface *takeGamePicture() {
        SDL_Surface *s = _presenter.readPicture(_renderer);
        _presenter.endFrame();
        return s;
    }
    ///@}
    /**
     * Drops the game's picture, sound and display settings, and gives the
     * window back to the launcher as it was.
     */
    void resetForLauncher();
    /** Configure shared normalized gamepad calibration for this game session. */
    void setControllerProfile(int player, const settings::ControllerProfile &profile, std::string device);
    /** The device a player's automatic choice takes first, by its key; ignored with a device chosen. */
    void setAutomaticDevicePreference(int player, const std::string &key);
    /** The device the automatic choice last took, by its key; empty with a device chosen. */
    std::string automaticDevicePreference(int player) const;
    /** Configure explicit auxiliary devices for a player; empty disables a role. */
    void setAuxiliaryDevices(int player, std::string pedals, std::string shifter,
                             const settings::PedalProfile &calibration = {});
    /** Connected gamepads and wheels, optionally including other raw joysticks for inspection. */
    static std::vector<std::pair<std::string, std::string>> controllerDevices(bool includeAuxiliary = false);
    /** Read physical axes/buttons without opening haptics or modifying player assignments. */
    static bool inspectController(const std::string &device, std::vector<float> &axes, uint32_t &buttons,
                                  uint64_t *instance = nullptr);
    /** What previewController keeps of a device from one sample to the next. */
    struct ControllerPreview {
        std::string key;
        SDL_JoystickID instance = 0;
        int steering = -1;
        int accelerator = -1;
        int brake = -1;
        int clutch = -1;
        int axisCount = 0;
        int pedalAxis[2] = {-1, -1};
        float rest[32] = {};
        GamepadState uncalibrated;
    };
    /** Preview a primary device using gameplay calibration, without opening force effects. */
    static bool previewController(const std::string &device, const settings::ControllerProfile &profile,
                                  GamepadState &out, ControllerPreview &history);
    /** What forces a device says it can give. */
    struct ForceCapabilities {
        bool connected = false;
        bool rumble = false;
        bool haptic = false;
        bool constant = false;
        bool spring = false;
        bool damper = false;
        bool sine = false;
        bool square = false;
        bool autoCentre = false;
        bool gain = false;
        int effectSlots = 0;
        std::string inspectionError;
    };
    /** Query capabilities without creating or running effects. */
    static ForceCapabilities inspectForceCapabilities(const std::string &device);
    /** Explicit, bounded diagnostic pulse. Returns a driver error or an empty string on start. */
    std::string startForceTest(const std::string &device, const settings::ControllerProfile &profile);
    /** Ends the diagnostic pulse, if there's one. */
    void stopForceTest();
    /** Ends the pulse when its time is up, its device has gone or the window lost the focus; call it each frame. */
    void updateForceTest();
    /** Whether a diagnostic pulse is running. */
    bool forceTestActive() const { return bool(_forceTest); }
    /** A device's force warnings, its last test, and how its handles stand. */
    struct ForceReport {
        uint32_t warnings = 0;
        std::string testStatus;
        bool liveHandle = false;
        bool hapticOpen = false;
        bool hapticPending = false;
        bool retrySuspended = false;
        bool diagnosticHandle = false;
        bool rumbleStopPending = false;
        uint64_t hapticRetryMs = 0;
        uint64_t channelRetryMs[6] = {};
    };
    /** Session warning history plus a read-only snapshot of currently owned connected handles. */
    ForceReport forceReport(const std::string &device) const;
    /** Forgets a device's warnings and test. */
    void clearForceReport(const std::string &device);
    /** Report a connected device with a pressed button, excluding ambiguous simultaneous presses. */
    static std::string identifyController();
    /** Inspect explicit primary hardware mappings without modifying player assignments. */
    static std::vector<std::pair<std::string, std::string>>
    primaryBindingAliases(const std::string &device, int player, const settings::ControllerProfile &profile,
                          const settings::PedalProfile &auxiliary);
    /** Enable frame capture in the target's managed screenshot directory; empty disables it. */
    void setScreenshotDirectory(std::filesystem::path path);
    /** Where the Record shortcut's recordings go; empty: the shortcut's the game's. */
    void setRecordingDirectory(std::filesystem::path path);
    /** Whether a recording is going. */
    bool isRecording() const;
    /** The game's in-game shortcuts (until the launcher's again: the defaults). */
    void setShortcuts(const shortcuts::Table &table) { _shortcuts = table; }
    /**
     * True once the user closed the window during a game (and didn't take
     * it back when confirmQuit asked).
     */
    bool quitRequested() const { return _quitRequested; }

    // System's.
    Error initGraphics(int width, int height, PixelFormat format) override;
    Error initGraphicsScaled(int width, int height, int logicalWidth, int logicalHeight, PixelFormat format) override;
    /** In the post stage, so only where there's one (SDL's GPU renderer). */
    bool setGammaRamp(const uint16_t *ramp) override;
    bool setFrameMask(const std::vector<uint8_t> &mask, int width, int height) override;
    void setPalette(const Color *colors, int start, int count) override;
    void updateScreen(const Surface &surface) override;
    void setWindowTitle(const std::string &title) override;
    /** Frontend-owned title; engine title calls cannot overwrite it during gameplay. */
    void setGameWindowTitle(std::string name, std::string expansion, std::string language, std::string version);
    /** At the player's render scale (setGraphicsOptions). */
    Error init3D(int width, int height, gfx::Renderer3D *&out) override;
    Error init3DScaled(int width, int height, int logicalWidth, int logicalHeight, gfx::Renderer3D *&out) override;
    bool pollEvent(Event &event) override;
    void setRawJoystickEvents(bool raw) override;
    bool normalizedJoystickEvents() const override { return !_rawJoystickEvents; }
    bool joystickEventSample(int player, GamepadState &out) const override;
    void setJoystickEventPlayers(int players) override;
    void setTextInput(bool on) override;
    void setMouseCursorVisible(bool visible) override;
    void setMouseCursor(const Cursor *cursor) override;
    void setVideoMode(int width, int height, bool fullscreen) override;
    void minimizeWindow() override;
    bool desktopMode(int &width, int &height, int &bits) override;
    void setRelativeMouse(bool on) override;
    void setMouseConfinementAllowed(bool allowed) override {
        _confinementAllowed = allowed;
        refreshMouseConfinement();
    }
    bool readGamepad(GamepadState &out) override;
    bool readGamepad(int index, GamepadState &out) override;
    void setGamepadForce(const GamepadForce &force) override;
    void setGamepadForce(int index, const GamepadForce &force) override;
    void setWheelPedals(int index, int accelerator, int brake) override;
    void setWheelPedals(int accelerator, int brake) override;
    bool confirmQuit(const std::string &text, bool toLauncher, const std::string &caption) override;
    void showError(const std::string &title, const std::string &text) override;
    /** Recover after a cancelled native modal dialog; also usable by other platform dialogs. */
    void recoverModalInput();
    void setDisplayOptions(const DisplayOptions &options) override;
    void setGraphicsOptions(const GraphicsOptions &options) override { _graphics = options; }
    void setFrameLooked(bool looked) override { _presenter.setFrameLooked(looked); }
    void setDisplayAspect(float aspect) override;
    void setFocusPauseScreen(FocusPauseScreen mode) override { _focusScreen = mode; }
    void setFocusPauseAllowed(bool allowed) override { _focusPauseAllowed = allowed; }
    void setFrameLimitAllowed(bool allowed) override {
        if (_frameLimitAllowed != allowed) {
            _frameLimitAllowed = allowed;
            _framePacer.reset();
        }
    }
    void offerGameSpeed(bool offered) override;
    double gameSpeed() const override;
    void setPauseHandshake(const std::function<bool(bool)> &handshake) override { _pauseHandshake = handshake; }
    uint64_t getMillis() const override;
    /** How long games have been paused in all, which getMillis() leaves out. */
    uint64_t focusPausedMillis() const;
    void delayMillis(uint32_t ms) override;
    Error startAudio(AudioCallback callback) override;
    int audioDeviceChannels() const override;
    Error startAudioChannels(int channels, AudioCallback callback) override;
    void stopAudio() override;
    int audioRate() const override { return kAudioRate; }
    Error openUdp(uint16_t port, std::unique_ptr<net::UdpSocket> &out) override;
    bool resolveHost(const std::string &host, uint32_t &ip) override;
    std::vector<uint32_t> broadcastAddresses() override;
    bool httpExchange(const net::Address &to, const std::string &request, std::string &response, uint32_t &localIp,
                      int timeoutMs) override;
    std::vector<uint32_t> gateways() override;
    std::shared_ptr<net::Sockets> sockets() override;

private:
    static constexpr int kAudioRate = 44100;
    static void SDLCALL audioThunk(void *userdata, SDL_AudioStream *stream, int additional, int total);
    void release3D();
    // The game's picture, width x height, shown as _display says: scaled
    // into the window (and the window sized, if asked).
    void applyPresentation(int width, int height);
    // initGraphics()'s, the frames width x height for a picture logicalWidth x logicalHeight.
    Error initPicture(int width, int height, int logicalWidth, int logicalHeight, PixelFormat format);
    // The game's cursor (setMouseCursor) made again for how the picture is
    // scaled now: as the system's pointer, or drawn by us (software).
    void refreshCursor();
    void releaseCursor();
    // The software cursor drawn at the mouse, in the picture's coordinates.
    void drawSoftwareCursor();
    void drawFocusOverlay();
    void updateGameWindowTitle();
    void recordPresentedFrame();
    // Black frames after a new picture (common/black_frames.h): how many
    // the display and settings call for now, and presenting them.
    int blackFrameCount() const;
    /** The rate the shared cap paces presents at now: the chosen one, or the display's. */
    FrameRate pacedRate() const;
    /** Vertical sync as the display settings ask, adaptive where the renderer takes it. */
    void applyVsync();
    void presentBlackFrames();
    int _blackFramesSaid = -1;  // the count last logged, so a change is said once
    bool _adaptiveSaid = false; // that the renderer refused adaptive vertical sync, logged once
    void captureRequestedFrame();
    void recordFrame(); // the game's picture, when a recording's frame is due
    void startRecording();
    void stopRecording();
    std::filesystem::path _screenshotDirectory;
    bool _screenshotRequested = false;
    std::filesystem::path _recordingDirectory;
    // Made with the system, so the audio thread can always hand it sound.
    std::unique_ptr<avi::Recorder> _recorder;
    uint64_t _recordLastNs = 0; // the last recorded present, 0 after a pause
    double _recordUs = 0;       // the recording's clock: real time at the Game Speed
    shortcuts::Table _shortcuts;
    shortcuts::Toast _toast;
    bool _toastOnScreen = false; // the last picture presented had it
    // What a shortcut asks; false if it can't be now (as a key for the game).
    bool runShortcut(shortcuts::Action action);
    void drawToast();
    // The game's last picture shown again, with the cursor and the toast.
    void presentAgain();
    void refreshMouseConfinement();
    void applyFullscreen(bool enabled, int width = 0, int height = 0);
    SDL_AudioDeviceID selectedAudioDevice() const;
    settings::ControllerProfile _controllerProfile[2];
    settings::AnalogueFilter _analogueFilter[2];
    void filterControllerSample(int player, GamepadState &out);
    std::string _controllerDevice[2];
    std::string _lastAutomaticDevice[2]; ///< Remember automatic assignments until configuration changes.
    std::string _auxiliaryDevice[2][2];
    settings::PedalProfile _pedalProfile[2];
    SDL_Joystick *_auxiliaryJoystick[2][2] = {};
    bool _auxiliaryArmed[2][2] = {};
    bool readAuxiliary(int player, GamepadState &out);
    void closeAuxiliary();
    bool _confinementAllowed = true;
    bool _manualPaused = false;
    FramePacer _framePacer;
    bool _frameLimitAllowed = true;
    void presentPausedFrame();
    bool waitForFocus(Event &out);

    SDL_Window *_window = nullptr;
    // The controller (sdl_controller.cpp): the first pad connected, or else
    // the first wheel, opened when asked for; its forces.
    struct Controller;
    std::unique_ptr<Controller> _controller;
    std::unique_ptr<Controller> _forceTest;
    uint64_t _forceTestDeadline = 0;
    std::map<std::string, ForceReport> _forceReports;
    void retainForceReport(const Controller &controller);
    void closeController();
    void closePrimary();
    bool ensurePrimaryController();
    void suspendControllerInput();
    bool controllerInputAllowed() const;
    bool _controllerFocusLost = false;
    uint16_t deliveredModifiers() const;
    std::set<SDL_Keycode> _deliveredKeys;
    bool _altInShortcut = false; // the Alt held was used for Alt+Enter
    std::set<uint8_t> _deliveredMouseButtons;
    void clearNativeInput() {
        _deliveredKeys.clear();
        _altInShortcut = false;
        _deliveredMouseButtons.clear();
    }
    static void readState(Controller &c, GamepadState &out,
                          const settings::ControllerProfile &profile); // a pad's, or a wheel's by its axes
    // A controller's forces: its haptics or rumble opened, a force given,
    // the rumble sent again before it runs out; and its devices closed.
    static void openForces(Controller &c);
    static void retryHapticOpen(Controller &c);
    static void applyForce(Controller &c, const GamepadForce &f);
    static void resendRumble(Controller &c);
    static void closeDevices(Controller &c);
    // The second (readGamepad(1)): the next pad connected, or else a wheel,
    // with forces of its own (setGamepadForce(1, ...)).
    std::unique_ptr<Controller> _second;
    int _secondAccelerator = -1; // its pedals as set (setWheelPedals(1, ...)), kept as it comes and goes
    int _secondBrake = -1;
    void closeSecond();
    bool _rawJoystickEvents = true;
    GamepadState _eventPad[2];
    bool _eventPadConnected[2] = {};
    int _joystickEventPlayers = 1;
    void releaseControllerForces();
    static void stopForces(Controller &c);
    std::vector<Event> _controllerEvents;
    void sampleControllerEvents();
    void refreshControllerMapping(SDL_JoystickID id);
    void invalidateNormalizedEvents(int player);
    void closeRawJoystick();
    void openRawJoystick();
    SDL_Joystick *_joystick = nullptr; // selected legacy player-one event source
    SDL_JoystickID _joystickId = 0;
    bool _rawJoystickArmed = false;
    void armRawJoystick();
    bool _relativeMouse = false; // held by setRelativeMouse, held again when the window changes
    SDL_Renderer *_renderer = nullptr;
    SDL_GPUDevice *_gpu = nullptr; // set when _renderer runs on SDL's GPU API, which 3D needs
    std::unique_ptr<SdlGpuRenderer> _renderer3d;
    GraphicsOptions _graphics;   // given to each renderer init3D() makes
    bool _frameAsWindow = false; // the 3D frame follows the picture's size in the window
    void fitFrameToWindow();
    SDL_Texture *_gameTexture = nullptr;
    SDL_Texture *_maskTexture = nullptr; // setFrameMask's, red 255 where it may be smoothed
    std::vector<uint8_t> _mask;          // as last uploaded
    int _gameW = 0;
    int _gameH = 0;
    PixelFormat _gameFormat = PixelFormat::kCLUT8;
    uint32_t _palette[256] = {}; // RGBA32, byte order R,G,B,A, adjusted (_adjustment)
    Color _colors[256] = {};     // as the game set them
    // Brightness, contrast and colour vision on the processor, where
    // there's no post stage to do them; none where there is.
    PictureAdjustment _adjustment;
    // Game Speed: the setting's, then the shortcuts'; followed only while
    // the engine offers it. The engine's threads read it.
    std::atomic<bool> _speedOffered{false};
    std::atomic<int> _speedPercent{100};
    std::vector<uint32_t> _convertBuffer;        // CLUT8 -> RGBA32 staging
    std::unique_ptr<SdlIndexedPicture> _indexed; // with palette_on_gpu, what fills _gameTexture
    bool _indexedFailed = false;
    void releaseGameTexture();
    void adjustOnProcessor(); // _adjustment from _display, and the palette through it
    void applyGameSpeed();    // the sound's pace to _speedPercent, where it's offered
    bool _quitRequested = false;

    std::optional<Cursor> _cursor;    // the game's, as it gave it
    SDL_Cursor *_sdlCursor = nullptr; // it as the system's pointer
    // the scales _sdlCursor was made at, across and down
    float _sdlCursorScaleX = 0;
    float _sdlCursorScaleY = 0;
    bool _softwareCursor = false; // drawn by us instead (_cursorTexture)
    SDL_Texture *_cursorTexture = nullptr;
    bool _cursorVisible = true; // setMouseCursorVisible
    bool _mouseInside = false;  // the mouse is over the window
    // in the picture's coordinates
    float _mouseX = 0;
    float _mouseY = 0;
    uint64_t _lastPresent = 0; // when the 2D picture was last shown (ms)
    FocusPauseScreen _focusScreen = FocusPauseScreen::kDimmed;
    bool _focusPauseAllowed = true;
    bool _focusPaused = false;
    bool _focusLostPending = false;
    // A cancelled native dialog is an input boundary even on platforms
    // that do not send window focus notifications for message boxes.
    int _modalRecovery = 0;
    mutable std::mutex _pauseClockMutex;
    PauseClock _pauseClock;
    std::function<bool(bool)> _pauseHandshake;
    std::string _titleName;
    std::string _titleExpansion;
    std::string _titleLanguage;
    std::string _titleVersion;
    std::string _lastWindowTitle;
    std::string _fallbackGameTitle;
    uint64_t _pauseFailureUntil = 0;
    uint64_t _fpsSampleStart = 0;
    unsigned _fpsFrames = 0;
    unsigned _titleFps = 0;
    bool _fpsReady = false;
    DisplayOptions _display; // the game's; the launcher's are the defaults
    SdlPresenter _presenter;
    std::unique_ptr<SdlPost> _post; // on the GPU renderer alone
    std::unique_ptr<SdlBasicLook> _basic;
    std::unique_ptr<SdlLookPreview> _lookPreview; // the launcher's, made when it's first asked for
    // the window's size before a game resized it
    int _launcherW = 0;
    int _launcherH = 0;

    SDL_AudioStream *_audioStream = nullptr;
    AudioCallback _audioCallback;
    int _audioChannels = 2;
    std::vector<int16_t> _audioBuffer; // audio thread only
};

} // namespace reluva
