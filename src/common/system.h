// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/cursor.h"
#include "common/events.h"
#include "graphics/gfx3d.h"
#include "common/net.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva {

/** A file for the player to pick, for a game's Open or Save dialog (System::chooseFile). */
struct FileChoice {
    bool save = false;
    std::string title; ///< empty for the system's own
    /** What's offered: each a name and its extensions ("bmp;dib", or "*" for any). */
    std::vector<std::pair<std::string, std::string>> filters;
    std::filesystem::path suggested; ///< where to start, and for saving the name; empty for none
};

/**
 * How a game's picture is shown in the window. The defaults are Reluva's
 * own: the window kept as it is, the picture letterboxed into it at any
 * size with sharp pixels, waiting for the display's refresh. Set from the
 * display settings (settings.h) by the frontend before a game starts.
 */
struct DisplayOptions {
    static constexpr int kAutoScale = -1;
    std::string fullscreenMode = "borderless"; ///< Desktop or exclusive fullscreen, when fullscreen is active.
    int fpsLimit = 0;                          ///< Zero leaves the engine's presentation rate unchanged.
    bool confineMouse = false;                 ///< Confine the visible pointer while the game has focus.
    bool manualPause = false;                  ///< Opt in only after the engine has verified safe pause behaviour.
    std::string audioDevice;                   ///< Preferred playback device name, empty means system default.
    bool fullscreen = false;                   // start in full screen (Alt+Enter still switches)
    int windowScale = 0;                       // the window as a multiple of the game's size; 0: as it is;
                                               // kAutoScale: 2 where it fits, else 1
    bool integerScaling = false;               // whole multiples only, with borders
    bool smooth = false;                       // smoothed (linear) instead of sharp pixels, when scaled
    bool pauseOnFocusLoss = true;              // suspend gameplay when the window loses focus
    bool titleLanguage = false;
    bool titleVersion = false;
    bool titleFps = false;
    bool vsync = true; // wait for the display's refresh

    /** Compared field by field: equal to DisplayOptions{} when nothing is set. */
    bool operator==(const DisplayOptions &) const = default;
};

/** How the engine's last frame is presented during automatic focus pause. */
enum class FocusPauseScreen { kNormal, kDimmed, kBlack };

/**
 * Everything an engine may ask of the platform: the window, input, time,
 * sound and the network. Engines never include SDL (or any other backend)
 * headers; they go through this interface so the backend can be swapped or
 * extended (GPU rendering, consoles, web...), and so tests can run an
 * engine on HeadlessSystem.
 *
 * Called from the engine's thread, but where noted. The calls that aren't
 * pure virtual are optional: their defaults do without (no 3D, no network,
 * no controller), and a backend overrides those it can do.
 */
class System {
public:
    virtual ~System() = default;

    // Graphics.

    /** Sets up a game framebuffer of the given size, which is scaled to the window. */
    virtual Error initGraphics(int width, int height, PixelFormat format) = 0;
    /** Sets `count` colours of a kCLUT8 framebuffer's palette, from index `start`. */
    virtual void setPalette(const Color *colors, int start, int count) = 0;
    /** Copies the surface to the screen and presents it. */
    virtual void updateScreen(const Surface &surface) = 0;
    /** The window's title. */
    virtual void setWindowTitle(const std::string &title) = 0;

    // 3D graphics (optional).

    /**
     * Switches to GPU rendering of width x height frames, scaled to the
     * window like the framebuffer. `out` stays valid, and its textures and
     * meshes alive, until the next initGraphics() or init3D() or the engine
     * ends; updateScreen() does nothing meanwhile. Fails (out = nullptr)
     * when the backend or the machine can't render 3D.
     */
    virtual Error init3D(int width, int height, gfx::Renderer3D *&out) {
        (void)width;
        (void)height;
        out = nullptr;
        return Error::fail("3D rendering is not available");
    }

    // Input, and the window.

    /** Opt into unmodified physical joystick events. The default preserves legacy behaviour. */
    virtual void setRawJoystickEvents(bool raw) { (void)raw; }
    /** Whether joystick events are synthesized from normalized controller samples. */
    virtual bool normalizedJoystickEvents() const { return false; }
    /** Controller sample associated with the normalized event batch, without advancing polling state. */
    virtual bool joystickEventSample(int player, GamepadState &out) const {
        (void)player;
        out = {};
        return false;
    }
    /** Opt into calibrated events for both players; older adapters receive player one only. */
    virtual void setJoystickEventPlayers(int players) { (void)players; }

    /** The next event that has come, without waiting; false when there's none. */
    virtual bool pollEvent(Event &event) = 0;
    /** Whether typed text arrives as TextInput events (off by default). */
    virtual void setTextInput(bool on) { (void)on; }
    /**
     * Whether the system's mouse pointer shows over the game (for games
     * that draw their own).
     */
    virtual void setMouseCursorVisible(bool visible) { (void)visible; }
    /**
     * The game's own mouse pointer (graphics/cursor.h) in place of the
     * system's; nullptr goes back to the system's. Shown while the pointer
     * is (setMouseCursorVisible), over the game's 2D or 3D picture, scaled
     * as the picture is; the next initGraphics() or init3D() keeps it.
     * Backends without a pointer ignore it. The cursor is copied.
     */
    virtual void setMouseCursor(const Cursor *cursor) { (void)cursor; }
    /**
     * Whether the mouse is held by the window, hidden, for looking around:
     * MouseMove events then carry only how far it moved (moveX, moveY).
     */
    virtual void setRelativeMouse(bool on) { (void)on; }
    /**
     * Puts the system's mouse pointer at a place in the picture, as when a
     * controller moves a game's pointer, so the two stay together. Ignored
     * while the mouse is relative or the window isn't focused.
     * @param x,y in the picture's pixels, as MouseMove events give them.
     */
    virtual void warpMouse(int x, int y) {
        (void)x;
        (void)y;
    }
    /**
     * The first game controller connected, if any: false when there's none.
     * A racing wheel counts too, when no pad is connected (see GamepadState).
     */
    virtual bool readGamepad(GamepadState &out) {
        (void)out;
        return false;
    }
    /**
     * Controller `index`: 0 is readGamepad's, 1 the next pad connected or
     * else a racing wheel other than the first, for a game with a second
     * player's joystick; false when there's none.
     */
    virtual bool readGamepad(int index, GamepadState &out) {
        if (index == 0)
            return readGamepad(out);
        out = GamepadState{};
        return false;
    }
    /**
     * The forces the controller readGamepad gives is to give, until called
     * again: a wheel's motor, or a pad's rumble (roughly: its pushes and
     * vibration). A GamepadForce{} stops them.
     */
    virtual void setGamepadForce(const GamepadForce &force) { (void)force; }
    /** The forces controller `index` (readGamepad(index, ...)) is to give: 0 is setGamepadForce's. */
    virtual void setGamepadForce(int index, const GamepadForce &force) {
        if (index == 0)
            setGamepadForce(force);
    }
    /**
     * For a wheel SDL has no layout for: which of its axes are the
     * accelerator and brake (-1 for either: the first two, after the wheel,
     * that rest at an end of their travel).
     */
    virtual void setWheelPedals(int accelerator, int brake) { (void)accelerator, (void)brake; }
    /** The pedals of controller `index`'s wheel (readGamepad(index, ...)): 0 is setWheelPedals's. */
    virtual void setWheelPedals(int index, int accelerator, int brake) {
        if (index == 0)
            setWheelPedals(accelerator, brake);
    }
    /**
     * The window for a game's video mode: the whole screen, or a window of
     * width x height (when it fits on the screen; the frame is letterboxed
     * in whatever size the window is).
     */
    virtual void setVideoMode(int width, int height, bool fullscreen) { (void)width, (void)height, (void)fullscreen; }
    /** Puts the window away (minimises it), for a game's own minimise button. */
    virtual void minimizeWindow() {}
    /** Switches the window between the whole screen and a window, as Alt+Enter does, for a game's own switch. */
    virtual void toggleFullscreen() {}
    /**
     * The desktop's own mode, on the display the window is on (or the
     * primary): its size and bits per pixel. False when not known.
     */
    virtual bool desktopMode(int &width, int &height, int &bits) {
        (void)width, (void)height, (void)bits;
        return false;
    }
    /**
     * After a Quit event (or, with `toLauncher`, a ReturnToLauncher one):
     * asks the player whether to leave after all, showing `text`. An empty
     * `caption` uses the backend's default title. True to leave; false keeps
     * the game going and the event is forgotten. Without a way to ask, leaves.
     */
    virtual bool confirmQuit(const std::string &text, bool toLauncher = false, const std::string &caption = {}) {
        (void)text, (void)toLauncher, (void)caption;
        return true;
    }
    /**
     * Shows the system's own Open or Save dialog. `done` is called once,
     * with the file picked, or nothing (cancelled, or no dialog to show):
     * maybe before this returns, maybe on another thread, and maybe only
     * while events are polled. Without a dialog, nothing at once.
     */
    virtual void chooseFile(const FileChoice &choice, std::function<void(std::optional<std::filesystem::path>)> done) {
        (void)choice;
        const auto answer = std::move(done);
        answer(std::nullopt);
    }
    /**
     * Asks the player whether to open `url` in their web browser, and
     * opens it if they say yes. True if it was opened; without a way to
     * ask, false.
     */
    virtual bool openUrl(const std::string &url) {
        (void)url;
        return false;
    }
    /**
     * Tells the player a game stopped because of an error, showing `text`
     * under `title`, and waits for them to read it. Without a way to show
     * it, nothing: the launcher's status line still says it.
     */
    virtual void showError(const std::string &title, const std::string &text) { (void)title, (void)text; }
    /**
     * How the picture is shown (the player's display settings): taken up by
     * the next initGraphics() or init3D(); vsync at once. Backends without a
     * window ignore it.
     */
    virtual void setDisplayOptions(const DisplayOptions &options) { (void)options; }

    /** Change the paused display policy at any point, e.g. black for a timed puzzle.
     * The backend defaults to dimmed and resets the policy between games.
     */
    virtual void setFocusPauseScreen(FocusPauseScreen mode) { (void)mode; }
    /** Multiplayer or other real-time modes may temporarily forbid automatic pausing. */
    virtual void setFocusPauseAllowed(bool allowed) { (void)allowed; }
    /** Temporarily bypass a user presentation cap in timing-sensitive modes. */
    virtual void setFrameLimitAllowed(bool allowed) { (void)allowed; }
    /** Optional worker handshake: true requests suspension, false releases it.
     * A failed request leaves gameplay running. Clear before destroying the worker.
     */
    virtual void setPauseHandshake(const std::function<bool(bool)> &handshake) { (void)handshake; }

    /** Engines may release ordinary cursor confinement during menus or dialogs. */
    virtual void setMouseConfinementAllowed(bool allowed) { (void)allowed; }

    // Time.

    /**
     * Milliseconds since some fixed point, never going back; and waiting.
     * A game's clock is these, so HeadlessSystem can run it faster than
     * real time.
     */
    ///@{
    virtual uint64_t getMillis() const = 0;
    virtual void delayMillis(uint32_t ms) = 0;
    ///@}

    // Audio.

    /**
     * Fills `frames` stereo frames of interleaved signed 16-bit samples at
     * audioRate(). It runs on the audio thread: anything it shares with the
     * engine's thread needs a lock or an atomic.
     */
    using AudioCallback = std::function<void(int16_t *out, int frames)>;
    /** Starts stereo output, `callback` filling it, until stopAudio(). */
    virtual Error startAudio(AudioCallback callback) = 0;
    /** Stops the output; the callback isn't called after this returns. */
    virtual void stopAudio() = 0;
    /** The output's sample rate, in frames a second. */
    virtual int audioRate() const = 0;
    /** How many channels the default playback device has (2 when unknown). */
    virtual int audioDeviceChannels() const { return 2; }
    /**
     * As startAudio, with `channels` interleaved samples a frame in SDL's
     * orders (4: FL FR BL BR; 6: FL FR FC LFE BL BR). Backends that can't
     * open more than stereo fail for other counts.
     */
    virtual Error startAudioChannels(int channels, AudioCallback callback) {
        if (channels == 2)
            return startAudio(std::move(callback));
        return Error::fail("Only stereo audio output is available");
    }

    // Network (optional).

    /**
     * A UDP socket on `port` (0: any), for games played over a network;
     * fails when the backend has none.
     */
    virtual Error openUdp(uint16_t port, std::unique_ptr<net::UdpSocket> &out) {
        (void)port;
        out = nullptr;
        return Error::fail("The network is not available");
    }
    /** A host's name (or a.b.c.d) as its IPv4 address; false if not found. */
    virtual bool resolveHost(const std::string &host, uint32_t &ip) {
        (void)host;
        (void)ip;
        return false;
    }
    /**
     * The broadcast address of each network the machine is on (255.255.255.255
     * reaches only one of them when there are several).
     */
    virtual std::vector<uint32_t> broadcastAddresses() { return {}; }
    /**
     * For asking a router to pass a port on (common/portmap.h): one HTTP
     * exchange over TCP, and the default gateways. Called from a thread of
     * its own; none without a network.
     */
    ///@{
    virtual bool httpExchange(const net::Address & /*to*/, const std::string & /*request*/, std::string & /*response*/,
                              uint32_t & /*localIp*/, int /*timeoutMs*/) {
        return false;
    }
    virtual std::vector<uint32_t> gateways() { return {}; }
    ///@}
    /**
     * The machine's sockets, TCP and UDP, for a game's own socket calls
     * (net::Sockets); null when there's no network.
     */
    virtual std::shared_ptr<net::Sockets> sockets() { return nullptr; }
};

} // namespace reluva
