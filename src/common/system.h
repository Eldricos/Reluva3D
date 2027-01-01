// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/cursor.h"
#include "common/events.h"
#include "common/frame_pacer.h"
#include "graphics/gfx3d.h"
#include "common/net.h"
#include "common/types.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva {

/**
 * How a game's picture is shown in the window. The defaults are Reluva's
 * own: the window kept as it is, the picture letterboxed into it at any
 * size with sharp pixels, waiting for the display's refresh. Set from the
 * display settings (settings.h) by the frontend before a game starts.
 */
struct DisplayOptions {
    static constexpr int kAutoScale = -1;
    /** How the picture fills the window, unless integerScaling. */
    enum class Fit {
        kLetterbox, ///< as large as fits, its shape kept, with borders
        kStretch,   ///< the whole window, its shape not kept
        kFill       ///< the whole window, its shape kept, its edges cut off
    };
    /** Whole multiples of the picture's pixels, with borders (over fit). */
    enum class Whole {
        kOff,     ///< any size
        kBoth,    ///< a whole multiple across and down, the nearest to its shape
        kVertical ///< a whole multiple down, across any to keep its shape
    };
    /** The shape it's shown at. */
    enum class Aspect {
        kSquare, ///< square pixels
        kAuto,   ///< as the game says (System::setDisplayAspect), else 4:3 for the modes a tube showed so, else square
        k4x3     ///< 4:3, whatever its size
    };
    /** How its pixels are drawn when it's scaled. */
    enum class Pixels {
        kSharp,    ///< each as wide as the next at any scale, their edges blended
        kNearest,  ///< each the nearest: at an uneven scale, some a column or row wider
        kSmooth,   ///< smoothed (linear)
        kPrescaled ///< by the nearest to the largest whole multiple that fits, then smoothed the rest of the way
    };
    std::string fullscreenMode = "borderless"; ///< Desktop or exclusive fullscreen, when fullscreen is active.
    int fpsLimit = 0;                          ///< Zero leaves the engine's presentation rate unchanged.
    FrameRate fpsRate;                         ///< fpsLimit exactly, which is it rounded up (70.086 for 71).
    /// Paced at the display's refresh instead, at most fpsLimit (the engine's highest), and not below fpsLowest.
    bool fpsAsDisplay = false;
    int fpsLowest = 0;
    bool confineMouse = false; ///< Confine the visible pointer while the game has focus.
    bool manualPause = false;  ///< Opt in only after the engine has verified safe pause behaviour.
    int gameSpeed = 100;       ///< percent of real time, 25 to 400, where the engine offers it (offerGameSpeed)
    std::string audioDevice;   ///< Preferred playback device name, empty means system default.
    bool fullscreen = false;   // start in full screen (Alt+Enter still switches)
    int windowScale = 0;       // the window as a multiple of the game's size; 0: as it is;
                               // kAutoScale: 2 where it fits, else 1
    Fit fit = Fit::kLetterbox;
    Whole integerScaling = Whole::kOff;
    Aspect aspect = Aspect::kSquare;
    int overscan = 0; // percent of the picture cut off at each edge, 0 to 10
    int zoom = 100;   // percent of the fitted size, 100 to 400, about the centre
    /** Whether an 8-bit frame's palette is looked up by the renderer rather than the processor: the same picture. */
    bool paletteOnGpu = false;
    /**
     * Whether, with vertical sync on a display of 120 Hz or more, each
     * picture is followed by black refreshes (common/black_frames.h), as a
     * tube's glow fades: sharper motion, a darker picture. Experimental.
     */
    bool blackFrames = false;
    // The GPU post stage's (docs/common/graphics/presentation.md), with a
    // GPU renderer alone; at these defaults it isn't used.
    bool shaderScaling = false; // Sharp by each pixel's area, Smoothed in linear light
    int scanlines = 0;          // percent, 0 to 100
    int brightness = 100;       // percent of the light, 50 to 200
    int contrast = 100;         // percent, 50 to 200
    // The basic tier's, drawn over the picture by blending, on any renderer.
    int mask = 0; // a tube's mask, percent, 0 to 100
    /** A tube's mask (common/crt.h). */
    enum class Mask {
        kGrille, ///< an aperture grille's stripes
        kSlot,   ///< a slot mask's stripes, broken into slots
        kShadow  ///< a shadow mask's dots in triads
    };
    Mask maskType = Mask::kGrille;
    /**
     * A filter for colour vision (common/picture_adjust.h), on light: to
     * show the picture as a colour-blind player sees it, or to correct it
     * for one. The post stage's, else the processor's on 2D frames.
     */
    enum class ColourVision {
        kOff,
        kProtanopia,       ///< corrected for red-blindness
        kDeuteranopia,     ///< corrected for green-blindness
        kTritanopia,       ///< corrected for blue-blindness
        kShowProtanopia,   ///< as red-blindness sees it
        kShowDeuteranopia, ///< as green-blindness sees it
        kShowTritanopia,   ///< as blue-blindness sees it
    };
    ColourVision colourVision = ColourVision::kOff;
    int convergence = 0; // red and blue a percent of a picture pixel either side of green, 0 to 100
    /** Whether a picture line shows as two of the tube's (VGA's 200-line modes). */
    enum class DoubleScan { kOff, kOn, kAuto };
    DoubleScan doubleScan = DoubleScan::kOff;
    int curvature = 0;           // the tube's bulge, percent, 0 to 100 (the post stage's)
    int corners = 0;             // the tube's corners rounded, percent, 0 to 100 (the post stage's)
    int bloom = 0;               // bright parts' glow, percent, 0 to 100 (the post stage's)
    int halation = 0;            // the tube glass's wide glow, percent, 0 to 100 (the post stage's)
    int composite = 0;           // colour blurred as a composite signal's, percent, 0 to 100 (the post stage's)
    int persistence = 0;         // the phosphors' afterglow, percent, 0 to 100 (the post stage's)
    bool interlace = false;      // a field of lines a frame, the others last frame's (the post stage's)
    bool voodooLook = false;     // a 3dfx Voodoo's 16 bits, dither and video filter on the picture (the post stage's)
    int vignette = 0;            // the corners darkened, percent, 0 to 100
    bool screenshotGame = false; // screenshots as the game drew its picture, not as the window shows it
    bool recordUncompressed = false; ///< recordings' frames as DIBs, not Motion JPEG
    int recordingFps = 30;           ///< 25, 30, 50 or 60
    Pixels pixels = Pixels::kSharp;
    bool pauseOnFocusLoss = true; // suspend gameplay when the window loses focus
    bool titleLanguage = false;
    bool titleVersion = false;
    bool titleFps = false;
    bool vsync = true;          // wait for the display's refresh
    bool adaptiveVsync = false; // but not when a frame is late, where the renderer offers it

    /** Compared field by field: equal to DisplayOptions{} when nothing is set. */
    bool operator==(const DisplayOptions &) const = default;
};

/**
 * The player's say over a 3D renderer's drawing (the Graphics page,
 * docs/common/graphics/graphics-options.md), for engines drawing through
 * gfx::Renderer3D; at these defaults, each is as the game asks.
 */
struct GraphicsOptions {
    int samples = 0;        // multisampling: 0 as the game, 1 none, else up to this many a pixel (2, 4, 8)
    bool trilinear = false; // mipmapped textures filtered between texels and between levels
    int anisotropy = 0;     // 0 as the game, 1 none, else mipmapped textures' anisotropy up to this (2 to 16)
    float lodBias = 0;      // added to every mipmapped texture's level: below 0 sharper, above softer (-2 to 2)
    int renderScale = 0;    // the 3D drawn this many times the game's size (1 to 4); 0 the game's own, kAsTheWindow
    int supersampling = 1;  // hosted Direct3D on the GPU: each pixel this many samples each way, their mean (1 to 4)
    bool edgeSmoothing = false; // the 3D's edges smoothed after it's drawn, before the 2D over it (morphological)
    bool sharp2D = false; // the game's 2D drawn in 3D (gfx::DrawCall::flat2D) by the nearest texel under a render scale
    bool dither = false;  // hosted Direct3D's 16-bit targets dithered where the game asks (DirectX::dither)
    static constexpr int kAsTheWindow = -1; // the picture's size in the window

    bool operator==(const GraphicsOptions &) const = default;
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
    /**
     * As initGraphics(), with kRGBA32 frames of width x height pixels for
     * a picture the game has as logicalWidth x logicalHeight: drawn finer
     * (init3DScaled's, for 2D frames). The picture is shown as one of the
     * logical size, and the mouse comes in its pixels. Fails where the
     * backend can't, with nothing changed: the caller shows its frames at
     * their logical size then.
     */
    virtual Error initGraphicsScaled(int width, int height, int logicalWidth, int logicalHeight, PixelFormat format) {
        (void)width;
        (void)height;
        (void)logicalWidth;
        (void)logicalHeight;
        (void)format;
        return Error::fail("Scaled 2D frames are not available");
    }
    /**
     * A gamma ramp for the 2D frames shown from now on (red's 256 values,
     * green's, blue's, 0-65535, as DirectDraw's), applied as they're
     * presented; nullptr: none.
     * @return Whether it's applied; false: the caller applies it to its frames.
     */
    virtual bool setGammaRamp(const uint16_t *ramp) { return ramp == nullptr; }
    /**
     * Which pixels of the 2D frames shown from now on edge smoothing may
     * change (GraphicsOptions::edgeSmoothing): a byte a pixel of the
     * picture (its logical size), non-zero where it may, so what the
     * processor drew over the 3D stays sharp. Empty: none smoothed.
     * @return Whether the frames are smoothed: false with edge smoothing
     *         off, or where the backend has no way to (no GPU post stage).
     */
    virtual bool setFrameMask(const std::vector<uint8_t> &mask, int width, int height) {
        (void)mask;
        (void)width;
        (void)height;
        return false;
    }
    /** The window's title. */
    virtual void setWindowTitle(const std::string &title) = 0;
    /**
     * The shape the game's picture was made to be seen at, across over
     * down (4/3.0f for a 4:3 screen); 0: none said. The player's aspect
     * setting uses it when it's auto. Kept until it's said again or the
     * game ends.
     */
    virtual void setDisplayAspect(float aspect) { (void)aspect; }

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
    /**
     * As init3D(), with frames of width x height pixels for a picture the
     * game has as logicalWidth x logicalHeight: drawn finer, at a scale.
     * The picture is shown as one of the logical size (its shape, the
     * window's multiples, overscan, the scanlines), and the mouse comes in
     * its pixels. Without a backend of its own, the frames at their size.
     */
    virtual Error init3DScaled(int width, int height, int logicalWidth, int logicalHeight, gfx::Renderer3D *&out) {
        (void)logicalWidth;
        (void)logicalHeight;
        return init3D(width, height, out);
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
    /** The player's graphics settings, for the 3D renderers init3D() makes from now on. */
    virtual void setGraphicsOptions(const GraphicsOptions &options) { (void)options; }
    /**
     * Whether the frames from now on come with their renderer's own look
     * already (a Glide card's video filter, say), so the presenter adds
     * none of the renderer looks of its own over them. The looks of the
     * tube are the player's either way.
     */
    virtual void setFrameLooked(bool looked) { (void)looked; }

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
    /**
     * Whether the engine follows the player's Game Speed (gameSpeed): the
     * Slower and Faster shortcuts change it, and the sound plays at it.
     * Off again before the engine's done.
     */
    virtual void offerGameSpeed(bool offered) { (void)offered; }
    /** The Game Speed, a factor on real time; 1 while not offered. Any thread. */
    virtual double gameSpeed() const { return 1; }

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
