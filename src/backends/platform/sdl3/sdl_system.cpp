// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_system.h"
#include "backends/platform/sdl3/sdl_controller.h"
#include "backends/graphics/sdl3/sdl_gpu.h"
#include "backends/networking/sockets/socket_net.h"
#include "common/black_frames.h"

#include "image/image.h"
#include "video/recorder.h"

#include <fstream>
#include <ctime>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace reluva {

namespace {

uint32_t packRgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    const uint8_t bytes[4] = {r, g, b, a};
    uint32_t v;
    std::memcpy(&v, bytes, 4);
    return v;
}

uint32_t translateKey(SDL_Keycode k) {
    if (k >= 'A' && k <= 'Z')
        return k - 'A' + 'a';
    if (k < 128)
        return k; // SDL keycodes match ASCII for printable keys
    switch (k) {
    case SDLK_UP:
        return key::kUp;
    case SDLK_DOWN:
        return key::kDown;
    case SDLK_LEFT:
        return key::kLeft;
    case SDLK_RIGHT:
        return key::kRight;
    case SDLK_INSERT:
        return key::kInsert;
    case SDLK_HOME:
        return key::kHome;
    case SDLK_END:
        return key::kEnd;
    case SDLK_PAGEUP:
        return key::kPageUp;
    case SDLK_PAGEDOWN:
        return key::kPageDown;
    case SDLK_LSHIFT:
        return key::kLShift;
    case SDLK_RSHIFT:
        return key::kRShift;
    case SDLK_LCTRL:
        return key::kLCtrl;
    case SDLK_RCTRL:
        return key::kRCtrl;
    case SDLK_LALT:
        return key::kLAlt;
    case SDLK_RALT:
        return key::kRAlt;
    default:
        break;
    }
    if (k >= SDLK_F1 && k <= SDLK_F12)
        return key::kF1 + (k - SDLK_F1);
    // The keypad's keys keep their own codes with NumLock off too (SDL3
    // reports KP_8, not Up), so engines can use them as keys of their own.
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9)
        return key::kKp0 + 1 + (k - SDLK_KP_1);
    if (k == SDLK_KP_0)
        return key::kKp0;
    if (k == SDLK_KP_PERIOD)
        return key::kKpPeriod;
    if (k == SDLK_KP_ENTER)
        return key::kKpEnter;
    if (k == SDLK_KP_PLUS)
        return key::kKpPlus;
    if (k == SDLK_KP_MINUS)
        return key::kKpMinus;
    if (k == SDLK_KP_MULTIPLY)
        return key::kKpMultiply;
    if (k == SDLK_KP_DIVIDE)
        return key::kKpDivide;
    return key::kUnknown;
}

// As translateKey, with the keys only Reluva's shortcuts take.
uint32_t shortcutKey(SDL_Keycode k) {
    if (k == SDLK_PAUSE)
        return key::kPause;
    if (k == SDLK_PRINTSCREEN)
        return key::kPrintScreen;
    return translateKey(k);
}

uint16_t shortcutModifiers(SDL_Keymod mod) {
    return uint16_t((mod & SDL_KMOD_SHIFT ? keymod::kShift : 0) | (mod & SDL_KMOD_CTRL ? keymod::kCtrl : 0) |
                    (mod & SDL_KMOD_ALT ? keymod::kAlt : 0));
}

MouseButton translateButton(uint8_t b) {
    switch (b) {
    case SDL_BUTTON_LEFT:
        return MouseButton::kLeft;
    case SDL_BUTTON_RIGHT:
        return MouseButton::kRight;
    case SDL_BUTTON_MIDDLE:
        return MouseButton::kMiddle;
    default:
        return MouseButton::kNone;
    }
}

} // namespace

SdlSystem::SdlSystem() : _recorder(std::make_unique<avi::Recorder>()) {
}

SDL_Texture *SdlSystem::drawLookPreview(const DisplayOptions &options, uint64_t ms, int w, int h) {
    if (!_renderer)
        return nullptr;
    if (!_lookPreview)
        _lookPreview = std::make_unique<SdlLookPreview>(_renderer, _post.get(), _basic.get());
    return _lookPreview->draw(options, ms, w, h);
}

SdlSystem::~SdlSystem() {
    stopForceTest();
    closeAuxiliary();
    closeController();
    stopAudio();
    release3D();
    releaseCursor();
    releaseGameTexture();
    if (_joystick)
        SDL_CloseJoystick(_joystick);
    _presenter.setPost(nullptr);
    _presenter.setBasicLook(nullptr);
    _lookPreview.reset();
    _post.reset(); // its render state and textures are the renderer's
    _basic.reset();
    if (_renderer)
        SDL_DestroyRenderer(_renderer);
    if (_gpu)
        SDL_DestroyGPUDevice(_gpu);
    if (_window)
        SDL_DestroyWindow(_window);
    SDL_Quit();
}

Error SdlSystem::init() {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
        return Error::fail(std::string("SDL_Init failed: ") + SDL_GetError());
    // No sound card shouldn't stop anyone playing; startAudio() reports it.
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        SDL_Log("Audio unavailable: %s", SDL_GetError());

    _window = SDL_CreateWindow("Reluva", 1280, 800, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!_window)
        return Error::fail(std::string("SDL_CreateWindow failed: ") + SDL_GetError());

    // The renderer runs on a GPU device of our own when it can, so engines
    // can draw 3D on the same device (init3D). Asking SDL for a particular
    // renderer (SDL_RENDER_DRIVER) other than "gpu" skips this.
    const char *driver = SDL_GetHint(SDL_HINT_RENDER_DRIVER);
    if (!driver || std::strcmp(driver, "gpu") == 0) {
        _gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
        if (_gpu) {
            _renderer = SDL_CreateGPURenderer(_gpu, _window);
            if (!_renderer) {
                SDL_DestroyGPUDevice(_gpu);
                _gpu = nullptr;
            }
        }
        if (!_gpu)
            SDL_Log("No GPU device, so no 3D: %s", SDL_GetError());
    }
    if (!_renderer)
        _renderer = SDL_CreateRenderer(_window, nullptr);
    if (!_renderer)
        return Error::fail(std::string("SDL_CreateRenderer failed: ") + SDL_GetError());
    applyVsync();
    if (_gpu)
        _post = SdlPost::create(_renderer, _gpu);
    _basic = std::make_unique<SdlBasicLook>(_renderer);
    _presenter.setPost(_post.get());
    _presenter.setBasicLook(_basic.get());

    SDL_Log("Video driver: %s, renderer: %s%s%s%s%s", SDL_GetCurrentVideoDriver(), SDL_GetRendererName(_renderer),
            _gpu ? ", GPU driver: " : "", _gpu ? SDL_GetGPUDeviceDriver(_gpu) : "", _gpu ? ", device: " : "",
            _gpu ? SDL_GetStringProperty(SDL_GetGPUDeviceProperties(_gpu), SDL_PROP_GPU_DEVICE_NAME_STRING, "?") : "");
    return Error::success();
}

void SdlSystem::release3D() {
    _renderer3d.reset();
}

Error SdlSystem::init3D(int width, int height, gfx::Renderer3D *&out) {
    const int scale = std::max(1, _graphics.renderScale);
    const Error made = init3DScaled(width * scale, height * scale, width, height, out);
    // As the window: made at the game's size, then the picture's in the window.
    _frameAsWindow = !made && _graphics.renderScale == GraphicsOptions::kAsTheWindow;
    fitFrameToWindow();
    return made;
}

// The frame at the size the whole picture has in the window: at least the
// game's, and no larger than the GPU's textures are sure to be.
void SdlSystem::fitFrameToWindow() {
    if (!_frameAsWindow || !_renderer3d)
        return;
    const PictureLayout l = _presenter.layout(_renderer);
    if (l.empty() || l.source.w <= 0 || l.source.h <= 0)
        return;
    const int w = _renderer3d->width();
    const int h = _renderer3d->height();
    constexpr int kLargest = 8192;
    const int fw = std::clamp(int(l.dest.w * float(w) / l.source.w + 0.5f), w, kLargest);
    const int fh = std::clamp(int(l.dest.h * float(h) / l.source.h + 0.5f), h, kLargest);
    _renderer3d->setFrameSize(fw, fh);
}

Error SdlSystem::init3DScaled(int width, int height, int logicalWidth, int logicalHeight, gfx::Renderer3D *&out) {
    _frameAsWindow = false;
    out = nullptr;
    release3D();
    if (!_gpu)
        return Error::fail("3D rendering needs a GPU with Vulkan or Metal support");
    releaseGameTexture();
    _gameW = _gameH = 0;
    auto r = std::make_unique<SdlGpuRenderer>(_gpu, _renderer);
    r->setScaleMode(SdlPresenter::scaleMode(_display.pixels));
    if (Error err =
            r->init(logicalWidth > 0 ? logicalWidth : width, logicalHeight > 0 ? logicalHeight : height, width, height))
        return err;
    r->setGraphicsOptions(_graphics);
    _framePacer.reset();
    _renderer3d = std::move(r);
    _renderer3d->setDrawPicture([this](SDL_Texture *t) { _presenter.draw(_renderer, t); });
    _renderer3d->setBeforePresent([this] {
        if (_focusPaused)
            drawFocusOverlay();
        else {
            drawSoftwareCursor();
            captureRequestedFrame();
            recordFrame();
            drawToast();
            recordPresentedFrame();
        }
        _presenter.endFrame();
    });
    _renderer3d->setAfterPresent([this] { presentBlackFrames(); });
    // The presenter cuts a larger frame in proportion (SdlPresenter::draw).
    applyPresentation(logicalWidth > 0 ? logicalWidth : width, logicalHeight > 0 ? logicalHeight : height);
    out = _renderer3d.get();
    return Error::success();
}

void SdlSystem::resetForLauncher() {
    stopForceTest();
    setAuxiliaryDevices(0, {}, {});
    setAuxiliaryDevices(1, {}, {});
    closeController();
    closeSecond();
    _rawJoystickEvents = true;
    _joystickEventPlayers = 1;
    for (int i = 0; i < 2; ++i) {
        _eventPad[i] = {};
        _eventPadConnected[i] = false;
    }
    _controllerEvents.clear();
    _controllerProfile[0] = {};
    _controllerProfile[1] = {};
    _controllerDevice[0].clear();
    _controllerDevice[1].clear();
    _lastAutomaticDevice[0].clear();
    _lastAutomaticDevice[1].clear();
    setWheelPedals(0, -1, -1);
    setWheelPedals(1, -1, -1);
    _screenshotDirectory.clear();
    _screenshotRequested = false;
    setRecordingDirectory({});
    _titleName.clear();
    _lastWindowTitle.clear();
    _fallbackGameTitle.clear();
    _pauseFailureUntil = 0;
    _fpsReady = false;
    _fpsFrames = 0;
    _focusPaused = false;
    _focusLostPending = false;
    _manualPaused = false;
    _modalRecovery = 0;
    _controllerFocusLost = false;
    clearNativeInput();
    _framePacer.reset();
    _confinementAllowed = true;
    SDL_SetWindowMouseGrab(_window, false);
    _focusPauseAllowed = true;
    _frameLimitAllowed = true;
    _pauseHandshake = {};
    _focusScreen = FocusPauseScreen::kDimmed;
    _presenter.setFrameLooked(false);
    {
        std::lock_guard lock(_pauseClockMutex);
        _pauseClock.resume(SDL_GetTicks());
    }
    // Keep the cumulative offset so getMillis never goes backwards across games.
    stopAudio();
    SDL_StopTextInput(_window);
    _cursor.reset();
    releaseCursor();
    _cursorVisible = true;
    SDL_ShowCursor();
    _relativeMouse = false;
    SDL_SetWindowRelativeMouseMode(_window, false);
    SDL_SetWindowFullscreen(_window, false);
    // The display settings were the game's: the launcher has Reluva's own,
    // and its window back as it was.
    if (!(_display == DisplayOptions{}))
        SDL_SetRenderVSync(_renderer, 1);
    _display = DisplayOptions{};
    _speedOffered = false;
    _speedPercent = 100;
    applyGameSpeed();
    _graphics = GraphicsOptions{};
    _presenter = SdlPresenter{};
    _presenter.setPost(_post.get());
    _presenter.setBasicLook(_basic.get());
    _shortcuts = shortcuts::Table{};
    _toast = shortcuts::Toast{};
    _toastOnScreen = false;
    if (_launcherW > 0) {
        SDL_SetWindowSize(_window, _launcherW, _launcherH);
        _launcherW = _launcherH = 0;
    }
    release3D();
    releaseGameTexture();
    _gameW = _gameH = 0;
    SDL_SetRenderLogicalPresentation(_renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetWindowTitle(_window, "Reluva");
}

Error SdlSystem::initGraphicsScaled(int width, int height, int logicalWidth, int logicalHeight, PixelFormat format) {
    if (format != PixelFormat::kRGBA32 || logicalWidth <= 0 || logicalHeight <= 0 || width < logicalWidth ||
        height < logicalHeight)
        return Error::fail("Scaled 2D frames need RGBA32, at least the picture's size");
    return initPicture(width, height, logicalWidth, logicalHeight, format);
}

bool SdlSystem::setGammaRamp(const uint16_t *ramp) {
    if (!ramp) {
        _presenter.setRamp({});
        return true;
    }
    if (!_post)
        return false;
    std::vector<float> values(768);
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = float(ramp[i]) / 65535.0f;
    _presenter.setRamp(std::move(values));
    return true;
}

bool SdlSystem::setFrameMask(const std::vector<uint8_t> &mask, int width, int height) {
    const bool smoothing = _graphics.edgeSmoothing && _post && _gameTexture && !mask.empty() &&
                           mask.size() == size_t(width) * size_t(height);
    if (!smoothing) {
        _presenter.setSmoothable(nullptr);
        return false;
    }
    if (!_maskTexture || _maskTexture->w != width || _maskTexture->h != height) {
        if (_maskTexture)
            SDL_DestroyTexture(_maskTexture);
        _maskTexture = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height);
        _mask.clear();
        if (!_maskTexture) {
            _presenter.setSmoothable(nullptr);
            return false;
        }
    }
    // Sent only when it changes: a HUD seldom does.
    if (mask != _mask) {
        std::vector<uint32_t> words(mask.size());
        for (size_t i = 0; i < mask.size(); ++i)
            words[i] = mask[i] ? packRgba(255, 255, 255, 255) : packRgba(0, 0, 0, 255);
        SDL_UpdateTexture(_maskTexture, nullptr, words.data(), width * 4);
        _mask = mask;
    }
    _presenter.setSmoothable(_maskTexture);
    return true;
}

Error SdlSystem::initGraphics(int width, int height, PixelFormat format) {
    return initPicture(width, height, width, height, format);
}

Error SdlSystem::initPicture(int width, int height, int logicalWidth, int logicalHeight, PixelFormat format) {
    _framePacer.reset();
    release3D();
    releaseGameTexture();
    _indexedFailed = false;
    // On the GPU renderer, which looks 8-bit textures' colours up in its
    // shader, the frame is expanded into the picture by it, which is then
    // a render target; anywhere else, or if that can't be made, the
    // processor does it.
    if (format == PixelFormat::kCLUT8 && _display.paletteOnGpu && _gpu && SdlIndexedPicture::native(_renderer)) {
        _gameTexture = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, width, height);
        if (_gameTexture)
            _indexed = std::make_unique<SdlIndexedPicture>(_renderer, width, height);
        if (!_indexed || !_indexed->ok()) {
            SDL_Log("Palette on the GPU unavailable, the processor's instead: %s", SDL_GetError());
            releaseGameTexture();
        }
    }
    if (!_gameTexture)
        _gameTexture = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!_gameTexture)
        return Error::fail(std::string("SDL_CreateTexture failed: ") + SDL_GetError());
    SDL_SetTextureScaleMode(_gameTexture, SdlPresenter::scaleMode(_display.pixels));

    _gameW = width;
    _gameH = height;
    _gameFormat = format;
    _convertBuffer.assign(_indexed ? 0 : static_cast<size_t>(width) * height, 0);
    for (int i = 0; i < 256; ++i) {
        _colors[i] = {};
        _palette[i] = packRgba(0, 0, 0, 255);
    }
    adjustOnProcessor();

    applyPresentation(logicalWidth, logicalHeight);
    return Error::success();
}

void SdlSystem::applyPresentation(int width, int height) {
    _presenter.setPicture(width, height);
    _presenter.setOptions(_display);
    // The window as a multiple of the game's size, at its shape, when asked
    // and it fits on the screen (not in full screen, nor when the player
    // maximised it).
    const Uint64 flags = SDL_GetWindowFlags(_window);
    if (_display.windowScale != 0 && !(flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED))) {
        SDL_Rect usable{};
        if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(_window), &usable)) {
            int scale = _display.windowScale == DisplayOptions::kAutoScale ? 2 : _display.windowScale;
            int wantW = 0;
            int wantH = 0;
            _presenter.windowSize(scale, wantW, wantH);
            while (scale > 1 && (wantW > usable.w || wantH > usable.h))
                _presenter.windowSize(--scale, wantW, wantH);
            int w = 0;
            int h = 0;
            SDL_GetWindowSize(_window, &w, &h);
            if (wantW > 0 && (w != wantW || h != wantH)) {
                if (_launcherW == 0) {
                    _launcherW = w;
                    _launcherH = h;
                }
                SDL_SetWindowSize(_window, wantW, wantH);
                SDL_SyncWindow(_window);
            }
        }
    }
    // The presenter scales the picture and maps the mouse, not SDL.
    SDL_SetRenderLogicalPresentation(_renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    refreshCursor();
}

void SdlSystem::setDisplayAspect(float aspect) {
    _presenter.setGameAspect(aspect);
    if (_presenter.active())
        applyPresentation(_presenter.width(), _presenter.height());
}

void SdlSystem::setDisplayOptions(const DisplayOptions &options) {
    _display = options;
    _presenter.setOptions(options);
    adjustOnProcessor();
    _speedPercent = options.gameSpeed;
    applyGameSpeed();
    _framePacer.reset();
    refreshMouseConfinement();
    applyVsync();
    if (_window && options.fullscreen && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN)) {
        applyFullscreen(true);
        SDL_SyncWindow(_window);
    }
}

void SdlSystem::adjustOnProcessor() {
    _adjustment = _post ? PictureAdjustment() : PictureAdjustment(_display);
    for (int i = 0; i < 256; ++i) {
        const Color c = _adjustment.apply(_colors[i]);
        _palette[i] = packRgba(c.r, c.g, c.b, 255);
    }
}

void SdlSystem::setPalette(const Color *colors, int start, int count) {
    for (int i = 0; i < count && start + i < 256; ++i) {
        _colors[start + i] = colors[i];
        const Color c = _adjustment.apply(colors[i]);
        _palette[start + i] = packRgba(c.r, c.g, c.b, 255);
    }
    if (_indexed)
        _indexed->setColors(colors, start, count);
}

void SdlSystem::releaseGameTexture() {
    _indexed.reset();
    _presenter.setSmoothable(nullptr);
    if (_maskTexture)
        SDL_DestroyTexture(_maskTexture);
    _maskTexture = nullptr;
    _mask.clear();
    if (_gameTexture)
        SDL_DestroyTexture(_gameTexture);
    _gameTexture = nullptr;
}

void SdlSystem::updateScreen(const Surface &surface) {
    if (!_gameTexture || surface.w != _gameW || surface.h != _gameH || surface.format != _gameFormat)
        return;

    if (_indexed) {
        // A refusal leaves the last frame showing; it would be the same each frame, so it's said once.
        if (!_indexed->draw(surface, _gameTexture) && !_indexedFailed) {
            SDL_Log("Palette on the GPU failed: %s", SDL_GetError());
            _indexedFailed = true;
        }
    } else if (surface.format == PixelFormat::kCLUT8) {
        for (int y = 0; y < surface.h; ++y) {
            const uint8_t *src = surface.row(y);
            uint32_t *dst = _convertBuffer.data() + static_cast<size_t>(y) * _gameW;
            for (int x = 0; x < surface.w; ++x)
                dst[x] = _palette[src[x]];
        }
        SDL_UpdateTexture(_gameTexture, nullptr, _convertBuffer.data(), _gameW * 4);
    } else if (!_adjustment.none()) {
        _convertBuffer.resize(static_cast<size_t>(_gameW) * _gameH);
        for (int y = 0; y < surface.h; ++y) {
            uint32_t *dst = _convertBuffer.data() + static_cast<size_t>(y) * _gameW;
            std::memcpy(dst, surface.row(y), static_cast<size_t>(surface.w) * 4);
            _adjustment.applyRgba(reinterpret_cast<uint8_t *>(dst), size_t(surface.w));
        }
        SDL_UpdateTexture(_gameTexture, nullptr, _convertBuffer.data(), _gameW * 4);
    } else {
        SDL_UpdateTexture(_gameTexture, nullptr, surface.pixels.data(), surface.pitch);
    }

    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    _presenter.draw(_renderer, _gameTexture);
    drawSoftwareCursor();
    captureRequestedFrame();
    recordFrame();
    drawToast();
    recordPresentedFrame();
    SDL_RenderPresent(_renderer);
    presentBlackFrames();
    _presenter.endFrame();
    _lastPresent = SDL_GetTicks();
}

void SdlSystem::setWindowTitle(const std::string &title) {
    if (_titleName.empty()) {
        _fallbackGameTitle = title;
        updateGameWindowTitle();
    }
}

void SdlSystem::setGameWindowTitle(std::string name, std::string expansion, std::string language, std::string version) {
    _titleName = std::move(name);
    _titleExpansion = std::move(expansion);
    _titleLanguage = std::move(language);
    _titleVersion = std::move(version);
    _lastWindowTitle.clear();
    _fpsSampleStart = SDL_GetTicks();
    _fpsFrames = 0;
    _fpsReady = false;
    updateGameWindowTitle();
}

void SdlSystem::updateGameWindowTitle() {
    if (!_window || (_titleName.empty() && _fallbackGameTitle.empty()))
        return;
    std::string title = _titleName.empty() ? _fallbackGameTitle : _titleName;
    if (!_titleExpansion.empty())
        title += " - " + _titleExpansion;
    if (_display.titleLanguage && !_titleLanguage.empty())
        title += " - " + _titleLanguage;
    if (_display.titleVersion && !_titleVersion.empty())
        title += " - Version " + _titleVersion;
    if (_pauseFailureUntil && SDL_GetTicks() < _pauseFailureUntil)
        title += " - Pause unavailable (game still running)";
    if (_focusPaused)
        title += _manualPaused ? " - Paused (Pause/Break to resume)" : " - Paused (focus lost)";
    if (!_focusPaused && _display.titleFps && _fpsReady && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN))
        title += " - " + std::to_string(_titleFps) + " FPS";
    if (title != _lastWindowTitle) {
        SDL_SetWindowTitle(_window, title.c_str());
        _lastWindowTitle = std::move(title);
    }
}

void SdlSystem::setScreenshotDirectory(std::filesystem::path path) {
    _screenshotDirectory = std::move(path);
    _screenshotRequested = false;
}

bool SdlSystem::runShortcut(shortcuts::Action action) {
    using shortcuts::Action;
    const uint64_t now = SDL_GetTicks();
    switch (action) {
    case Action::kFullscreen: {
        const bool fs = SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN;
        applyFullscreen(!fs, _gameW, _gameH);
        updateGameWindowTitle();
        _altInShortcut = true;
        return true;
    }
    case Action::kScreenshot:
        if (_screenshotDirectory.empty())
            return false;
        if (!_focusPaused && !_focusLostPending)
            _screenshotRequested = true;
        return true;
    case Action::kNextPixels: {
        using Pixels = DisplayOptions::Pixels;
        const Pixels next = _display.pixels == Pixels::kSharp     ? Pixels::kNearest
                            : _display.pixels == Pixels::kNearest ? Pixels::kSmooth
                            : _display.pixels == Pixels::kSmooth  ? Pixels::kPrescaled
                                                                  : Pixels::kSharp;
        _display.pixels = next;
        if (_gameTexture)
            SDL_SetTextureScaleMode(_gameTexture, SdlPresenter::scaleMode(next));
        if (_renderer3d)
            _renderer3d->setScaleMode(SdlPresenter::scaleMode(next));
        _sdlCursorScaleX = _sdlCursorScaleY = 0; // made again, smoothed or not
        refreshCursor();
        _toast.show(next == Pixels::kSharp     ? "Pixels: Sharp"
                    : next == Pixels::kNearest ? "Pixels: Nearest"
                    : next == Pixels::kSmooth  ? "Pixels: Smoothed"
                                               : "Pixels: Prescaled",
                    now);
        presentAgain();
        return true;
    }
    case Action::kNextAspect: {
        using Aspect = DisplayOptions::Aspect;
        const Aspect next = _display.aspect == Aspect::kSquare ? Aspect::kAuto
                            : _display.aspect == Aspect::kAuto ? Aspect::k4x3
                                                               : Aspect::kSquare;
        _display.aspect = next;
        _presenter.setOptions(_display);
        refreshCursor();
        _toast.show(next == Aspect::kSquare ? "Aspect: Square Pixels"
                    : next == Aspect::kAuto ? "Aspect: Auto"
                                            : "Aspect: 4:3",
                    now);
        presentAgain();
        return true;
    }
    case Action::kRecord:
        if (_recordingDirectory.empty())
            return false;
        if (_recorder->recording())
            stopRecording();
        else
            startRecording();
        presentAgain();
        return true;
    case Action::kSlower:
    case Action::kFaster:
        if (!_speedOffered) {
            _toast.show("Game Speed: not offered for this game", now);
        } else {
            _speedPercent = shortcuts::nextSpeed(_speedPercent, action == Action::kFaster);
            applyGameSpeed();
            _toast.show("Game Speed: " + std::to_string(_speedPercent.load()) + "%", now);
        }
        presentAgain();
        return true;
    default:
        // Returning to the launcher and pausing are the event loop's.
        return false;
    }
}

void SdlSystem::drawToast() {
    const std::string *text = _toast.visible(SDL_GetTicks());
    _toastOnScreen = text != nullptr;
    if (text)
        _presenter.drawToast(_renderer, *text);
}

void SdlSystem::presentAgain() {
    _presenter.markRedraw();
    if (_renderer3d) {
        _renderer3d->presentLastFrame();
        return;
    }
    if (!_gameTexture || !_renderer)
        return;
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    _presenter.draw(_renderer, _gameTexture);
    drawSoftwareCursor();
    drawToast();
    SDL_RenderPresent(_renderer);
    _presenter.endFrame();
    _lastPresent = SDL_GetTicks();
}

namespace {

// An SDL readback as an opaque RGBA picture; false if it can't be.
bool surfaceImage(SDL_Surface *raw, image::Image &frame) {
    if (raw->w <= 0 || raw->h <= 0 || uint64_t(raw->w) * raw->h > 64ULL * 1024 * 1024)
        return false;
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> rgba(SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32),
                                                                     SDL_DestroySurface);
    if (!rgba)
        return false;
    frame.w = rgba->w;
    frame.h = rgba->h;
    const size_t rowBytes = static_cast<size_t>(frame.w) * 4;
    frame.rgba.resize(rowBytes * frame.h);
    for (int y = 0; y < frame.h; ++y)
        std::memcpy(frame.rgba.data() + rowBytes * y,
                    static_cast<const uint8_t *>(rgba->pixels) + size_t(rgba->pitch) * y, rowBytes);
    for (size_t i = 3; i < frame.rgba.size(); i += 4)
        frame.rgba[i] = 255;
    return true;
}

} // namespace

void SdlSystem::captureRequestedFrame() {
    if (!_screenshotRequested)
        return;
    _screenshotRequested = false;
    if (_focusPaused || _focusLostPending || _screenshotDirectory.empty())
        return;
    try {
        // Read the composed backbuffer before present, or the game's own
        // picture; never capture a concealed pause frame.
        SDL_Surface *raw =
            _display.screenshotGame ? _presenter.readPicture(_renderer) : SDL_RenderReadPixels(_renderer, nullptr);
        if (!raw) {
            SDL_Log("Screenshot readback failed: %s", SDL_GetError());
            _toast.show("Screenshot Failed", SDL_GetTicks());
            return;
        }
        std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> source(raw, SDL_DestroySurface);
        image::Image frame;
        if (!surfaceImage(raw, frame))
            return;
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::create_directories(_screenshotDirectory, ec);
        if (ec || !fs::is_directory(fs::symlink_status(_screenshotDirectory, ec)) || ec)
            return;
        const auto stem = "screenshot-" + std::to_string(std::time(nullptr)) + "-" + std::to_string(SDL_GetTicksNS());
        const auto file = _screenshotDirectory / (stem + ".png");
        const auto temp = _screenshotDirectory / (stem + ".part");
        if (fs::exists(file, ec) || ec || fs::exists(temp, ec) || ec)
            return;
        const auto bytes = image::encodePng(frame);
        std::ofstream out(temp, std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.close();
        if (!out || bytes.empty()) {
            fs::remove(temp, ec);
            SDL_Log("Screenshot write failed");
            _toast.show("Screenshot Failed", SDL_GetTicks());
            return;
        }
        fs::rename(temp, file, ec);
        if (ec) {
            fs::remove(temp, ec);
            SDL_Log("Screenshot publication failed");
            _toast.show("Screenshot Failed", SDL_GetTicks());
            return;
        }
        SDL_Log("Screenshot saved: %s", file.string().c_str());
        _toast.show("Screenshot Saved", SDL_GetTicks());
    } catch (const std::exception &err) {
        SDL_Log("Screenshot failed: %s", err.what());
        _toast.show("Screenshot Failed", SDL_GetTicks());
    }
}

void SdlSystem::setRecordingDirectory(std::filesystem::path path) {
    if (_recorder->recording())
        stopRecording();
    _recordingDirectory = std::move(path);
}

bool SdlSystem::isRecording() const {
    return _recorder->recording();
}

void SdlSystem::startRecording() {
    avi::Recorder::Options options;
    options.directory = _recordingDirectory;
    options.stem = "recording-" + std::to_string(std::time(nullptr)) + "-" + std::to_string(SDL_GetTicksNS());
    options.codec = _display.recordUncompressed ? avi::Writer::Codec::kUncompressed : avi::Writer::Codec::kMjpeg;
    options.fps = uint32_t(_display.recordingFps);
    options.audioRate = kAudioRate;
    _recordUs = 0;
    _recordLastNs = 0;
    if (Error err = _recorder->start(options)) {
        SDL_Log("Recording failed: %s", err.message.c_str());
        _toast.show("Recording Failed", SDL_GetTicks());
        return;
    }
    SDL_Log("Recording to %s", _recordingDirectory.string().c_str());
    _toast.show("Recording", SDL_GetTicks());
}

void SdlSystem::stopRecording() {
    const avi::Recorder::Result result = _recorder->stop();
    for (const auto &file : result.files)
        SDL_Log("Recording saved: %s", file.string().c_str());
    if (result.dropped)
        SDL_Log("Recording: %u of %u frames shown again, as coding them fell behind", result.dropped, result.frames);
    if (!result.error.empty())
        SDL_Log("Recording failed: %s", result.error.c_str());
    _toast.show(!result.error.empty()  ? "Recording Failed"
                : result.files.empty() ? "Recording: Nothing Shown"
                                       : "Recording Saved",
                SDL_GetTicks());
}

void SdlSystem::recordFrame() {
    if (!_recorder->recording())
        return;
    if (_focusPaused || _focusLostPending) {
        _recordLastNs = 0; // the pause isn't in the recording
        return;
    }
    const uint64_t now = SDL_GetTicksNS();
    // A long wait between frames (loading, a dialog) is kept, up to a second.
    if (_recordLastNs)
        _recordUs += double(std::min<uint64_t>(now - _recordLastNs, 1000000000)) / 1000.0 * gameSpeed();
    _recordLastNs = now;
    const auto at = uint64_t(_recordUs);
    if (!_recorder->wants(at))
        return;
    SDL_Surface *raw = _presenter.readPicture(_renderer);
    if (!raw)
        return;
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> source(raw, SDL_DestroySurface);
    image::Image frame;
    if (surfaceImage(raw, frame))
        _recorder->frame(std::move(frame), at);
}

int SdlSystem::blackFrameCount() const {
    if (!_display.blackFrames || !_display.vsync || _display.adaptiveVsync || _focusPaused || !_window || !_renderer)
        return 0;
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(_window));
    // At the display's rate there's no cap to keep near: the default's.
    return mode ? black_frames::count(mode->refresh_rate, _display.fpsAsDisplay ? 0 : _display.fpsLimit) : 0;
}

FrameRate SdlSystem::pacedRate() const {
    if (!_display.fpsAsDisplay)
        return _display.fpsRate;
    const SDL_DisplayMode *mode = _window ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(_window)) : nullptr;
    if (!mode)
        return {};
    FrameRate rate{uint32_t(std::max(mode->refresh_rate_numerator, 0)),
                   uint32_t(std::max(mode->refresh_rate_denominator, 0))};
    // Drivers that give only the rounded rate: it in thousandths.
    if (!rate && mode->refresh_rate > 0)
        rate = {uint32_t(mode->refresh_rate * 1000 + 0.5f), 1000};
    return rateWithin(rate, _display.fpsLowest, _display.fpsLimit);
}

void SdlSystem::applyVsync() {
    if (!_renderer)
        return;
    if (_display.vsync && _display.adaptiveVsync) {
        if (SDL_SetRenderVSync(_renderer, SDL_RENDERER_VSYNC_ADAPTIVE))
            return;
        if (!_adaptiveSaid)
            SDL_Log("Adaptive vertical sync: not offered by the %s renderer (%s), so vertical sync",
                    SDL_GetRendererName(_renderer), SDL_GetError());
        _adaptiveSaid = true;
    }
    SDL_SetRenderVSync(_renderer, _display.vsync ? 1 : 0);
}

void SdlSystem::presentBlackFrames() {
    const int black = blackFrameCount();
    if (_display.blackFrames && black != _blackFramesSaid) {
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(_window));
        const double hz = mode ? mode->refresh_rate : 0;
        if (black)
            SDL_Log("Black frames: %d after each picture at %.2f Hz, %.2f pictures a second", black, hz,
                    black_frames::shownRate(hz, black));
        else
            SDL_Log("Black frames: none at %.2f Hz%s", hz, _display.vsync ? "" : ", without vertical sync");
        _blackFramesSaid = black;
    }
    SdlPresenter::presentBlack(_renderer, black);
}

void SdlSystem::recordPresentedFrame() {
    // With black frames, their presents pace the game, each waiting for a refresh.
    if (!_focusPaused && _frameLimitAllowed && _display.fpsLimit > 0 && blackFrameCount() == 0) {
        const FrameRate rate = pacedRate();
        const auto wait = _framePacer.wait(SDL_GetTicksNS(), rate);
        if (wait)
            SDL_DelayPrecise(wait);
        _framePacer.submitted(SDL_GetTicksNS(), rate);
    }
    if (_titleName.empty() || !_display.titleFps || _focusPaused)
        return;
    ++_fpsFrames;
    const auto now = SDL_GetTicks();
    const auto elapsed = now - _fpsSampleStart;
    if (elapsed >= 1000) {
        _titleFps = static_cast<unsigned>((uint64_t(_fpsFrames) * 1000 + elapsed / 2) / elapsed);
        _fpsReady = true;
        _fpsSampleStart = now;
        _fpsFrames = 0;
        updateGameWindowTitle();
    }
}

void SdlSystem::drawFocusOverlay() {
    if (_focusScreen == FocusPauseScreen::kNormal)
        return;
    if (_focusScreen == FocusPauseScreen::kBlack) {
        SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
        SDL_RenderClear(_renderer);
        return;
    }
    SDL_BlendMode previous = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(_renderer, &previous);
    SDL_SetRenderDrawBlendMode(_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 160);
    SDL_RenderFillRect(_renderer, nullptr);
    SDL_SetRenderDrawBlendMode(_renderer, previous);
}

void SdlSystem::presentPausedFrame() {
    _presenter.markRedraw();
    if (_renderer3d) {
        _renderer3d->presentLastFrame();
        return;
    }
    if (!_renderer)
        return;
    SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
    SDL_RenderClear(_renderer);
    if (_gameTexture && _focusScreen != FocusPauseScreen::kBlack)
        _presenter.draw(_renderer, _gameTexture);
    drawFocusOverlay();
    SDL_RenderPresent(_renderer);
    _presenter.endFrame();
}

bool SdlSystem::waitForFocus(Event &out) {
    // The engine already received FocusLost, so it can release held input.
    _focusLostPending = false;
    bool acknowledged = true;
    if (_pauseHandshake) {
        try {
            acknowledged = _pauseHandshake(true);
        } catch (const std::exception &err) {
            SDL_Log("Pause handshake failed: %s", err.what());
            acknowledged = false;
        } catch (...) {
            acknowledged = false;
        }
    }
    if (!acknowledged) {
        // Cancel even a partially completed request before restoring input.
        if (_pauseHandshake) {
            try {
                if (!_pauseHandshake(false)) {
                    out = Event{};
                    out.type = EventType::kReturnToLauncher;
                    return true;
                }
            } catch (...) {
                SDL_Log("Could not cancel game suspension request");
                out = Event{};
                out.type = EventType::kReturnToLauncher;
                return true;
            }
        }
        _pauseFailureUntil = SDL_GetTicks() + 3000;
        updateGameWindowTitle();
        _manualPaused = false;
        SDL_Log("Game worker did not acknowledge suspension; gameplay continues");
        _controllerFocusLost = _window && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS);
        if (_controllerFocusLost)
            return false;
        out = Event{};
        out.type = EventType::kFocusGained;
        return true;
    }
    _pauseFailureUntil = 0;
    {
        std::lock_guard lock(_pauseClockMutex);
        _pauseClock.suspend(SDL_GetTicks());
    }
    _focusPaused = true;
    updateGameWindowTitle();
    if (_audioStream)
        SDL_PauseAudioStreamDevice(_audioStream);
    if (_window) {
        SDL_SetWindowRelativeMouseMode(_window, false);
        SDL_SetWindowMouseGrab(_window, false);
    }
    suspendControllerInput();
    presentPausedFrame();
    bool quit = false;
    bool returnToLauncher = false;
    SDL_Event ev;
    while (_manualPaused ||
           (_window && _display.pauseOnFocusLoss && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS))) {
        if (!SDL_WaitEventTimeout(&ev, 50))
            continue;
        if (ev.type == SDL_EVENT_QUIT || (ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && _window &&
                                          ev.window.windowID == SDL_GetWindowID(_window))) {
            quit = true;
            break;
        }
        if (_window) {
            const auto window = SDL_GetWindowFromEvent(&ev);
            if (window && window != _window)
                continue;
        }
        if (ev.type == SDL_EVENT_WINDOW_EXPOSED || ev.type == SDL_EVENT_WINDOW_RESIZED ||
            ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || ev.type == SDL_EVENT_WINDOW_RESTORED)
            presentPausedFrame();
        const auto action = ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat
                                ? _shortcuts.match(shortcutKey(ev.key.key), shortcutModifiers(ev.key.mod))
                                : std::nullopt;
        if (action == shortcuts::Action::kReturnToLauncher) {
            returnToLauncher = true;
            break;
        }
        if (_manualPaused && action == shortcuts::Action::kPause) {
            _manualPaused = false;
            updateGameWindowTitle();
        }
        // Gameplay input is deliberately discarded while suspended.
    }
    {
        std::lock_guard lock(_pauseClockMutex);
        _pauseClock.resume(SDL_GetTicks());
    }
    _focusPaused = false;
    _manualPaused = false;
    _controllerFocusLost = _window && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS);
    _framePacer.reset();
    _fpsSampleStart = SDL_GetTicks();
    _fpsFrames = 0;
    _fpsReady = false;
    updateGameWindowTitle();
    if (_audioStream)
        SDL_ResumeAudioStreamDevice(_audioStream);
    if (_pauseHandshake) {
        try {
            if (!_pauseHandshake(false))
                returnToLauncher = true;
        } catch (...) {
            SDL_Log("Game worker failed to resume; returning to launcher");
            returnToLauncher = true;
        }
    }
    if (_window && _relativeMouse && !quit && !returnToLauncher && !_controllerFocusLost)
        SDL_SetWindowRelativeMouseMode(_window, true);
    if (!quit && !returnToLauncher && !_controllerFocusLost)
        refreshMouseConfinement();
    out = Event{};
    if (quit) {
        _quitRequested = true;
        out.type = EventType::kQuit;
    } else if (returnToLauncher) {
        out.type = EventType::kReturnToLauncher;
    } else {
        if (_controllerFocusLost)
            return false;
        out.type = EventType::kFocusGained;
    }
    return true;
}

void SdlSystem::setRawJoystickEvents(bool raw) {
    if (_rawJoystickEvents == raw)
        return;
    // Mode transitions must not replay controls held in the old mode.
    suspendControllerInput();
    _rawJoystickEvents = raw;
    closeRawJoystick();
    _controllerEvents.clear();
    for (int i = 0; i < 2; ++i) {
        _eventPad[i] = {};
        _eventPadConnected[i] = false;
    }
    for (int player = 0; player < 2; ++player) {
        Event released{};
        released.type = EventType::kJoyRemoved;
        released.joyPlayer = player;
        _controllerEvents.push_back(released);
    }
}

void SdlSystem::setJoystickEventPlayers(int players) {
    const int next = std::clamp(players, 1, 2);
    if (next == _joystickEventPlayers)
        return;
    // Player one is unchanged by adding or removing player two.
    invalidateNormalizedEvents(1);
    _joystickEventPlayers = next;
    closeSecond();
    for (auto &armed : _auxiliaryArmed[1])
        armed = false;
    _analogueFilter[1].reset();
}

bool SdlSystem::joystickEventSample(int player, GamepadState &out) const {
    out = {};
    if (_rawJoystickEvents || !controllerInputAllowed() || player < 0 || player >= _joystickEventPlayers ||
        !_eventPadConnected[player])
        return false;
    out = _eventPad[player];
    return true;
}

void SdlSystem::sampleControllerEvents() {
    if (_rawJoystickEvents)
        return;
    for (int player = 0; player < _joystickEventPlayers; ++player) {
        auto &previousPad = _eventPad[player];
        auto &wasConnected = _eventPadConnected[player];
        GamepadState current;
        const bool connected = controllerInputAllowed() && readGamepad(player, current);
        if (!connected) {
            if (wasConnected) {
                Event e{};
                e.joyPlayer = player;
                e.type = EventType::kJoyRemoved;
                _controllerEvents.push_back(e);
            }
            wasConnected = false;
            previousPad = {};
            continue;
        }
        if (wasConnected && settings::controllerSourceChanged(previousPad, current)) {
            Event e{};
            e.joyPlayer = player;
            e.type = EventType::kJoyRemoved;
            _controllerEvents.push_back(e);
            previousPad = {};
            wasConnected = false;
        }
        for (int i = 0; i < 6; ++i) {
            const int value = static_cast<int>(std::lround(std::clamp(current.axes[i], -1.0f, 1.0f) * 32767));
            const int previous = static_cast<int>(std::lround(std::clamp(previousPad.axes[i], -1.0f, 1.0f) * 32767));
            if (!wasConnected || value != previous) {
                Event e{};
                e.joyPlayer = player;
                e.type = EventType::kJoyAxis;
                e.joyAxis = i;
                e.joyValue = value;
                _controllerEvents.push_back(e);
            }
        }
        for (int i = 0; i < kPadButtons; ++i) {
            const bool down = (current.buttons & (1u << i)) != 0;
            const bool previous = (previousPad.buttons & (1u << i)) != 0;
            if (down != previous) {
                Event e{};
                e.joyPlayer = player;
                e.type = down ? EventType::kJoyButtonDown : EventType::kJoyButtonUp;
                e.joyButton = i;
                _controllerEvents.push_back(e);
            }
        }
        auto hat = [](uint32_t buttons) {
            return uint8_t(((buttons & (1u << kPadUp)) ? joyhat::kUp : 0) |
                           ((buttons & (1u << kPadDown)) ? joyhat::kDown : 0) |
                           ((buttons & (1u << kPadLeft)) ? joyhat::kLeft : 0) |
                           ((buttons & (1u << kPadRight)) ? joyhat::kRight : 0));
        };
        if (hat(current.buttons) != hat(previousPad.buttons)) {
            Event e{};
            e.joyPlayer = player;
            e.type = EventType::kJoyHat;
            e.joyHat = hat(current.buttons);
            _controllerEvents.push_back(e);
        }
        previousPad = current;
        wasConnected = true;
    }
}

uint16_t SdlSystem::deliveredModifiers() const {
    uint16_t mods = 0;
    if (_deliveredKeys.count(SDLK_LSHIFT) || _deliveredKeys.count(SDLK_RSHIFT))
        mods |= keymod::kShift;
    if (_deliveredKeys.count(SDLK_LCTRL) || _deliveredKeys.count(SDLK_RCTRL))
        mods |= keymod::kCtrl;
    if (_deliveredKeys.count(SDLK_LALT) || _deliveredKeys.count(SDLK_RALT))
        mods |= keymod::kAlt;
    return mods;
}

bool SdlSystem::pollEvent(Event &out) {
    // Taken away when its time is up, though the game shows nothing new.
    if (_toastOnScreen && !_focusPaused && !_toast.visible(SDL_GetTicks()))
        presentAgain();
    if (_pauseFailureUntil && SDL_GetTicks() >= _pauseFailureUntil) {
        _pauseFailureUntil = 0;
        updateGameWindowTitle();
    }
    if (_modalRecovery) {
        out = {};
        if (_modalRecovery == 2) {
            _modalRecovery = 1;
            out.type = EventType::kFocusLost;
            return true;
        }
        _modalRecovery = 0;
        _controllerFocusLost = _window && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS);
        if (!_controllerFocusLost) {
            out.type = EventType::kFocusGained;
            return true;
        }
    }
    if (_focusLostPending) {
        _focusLostPending = false;
        if (_focusPauseAllowed && (_manualPaused || (_display.pauseOnFocusLoss && _window &&
                                                     !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS))))
            return waitForFocus(out);
        if (_manualPaused) {
            _manualPaused = false;
            if (!_controllerFocusLost) {
                out = Event{};
                out.type = EventType::kFocusGained;
                return true;
            }
        }
    }
    // Configuration changes may have closed the raw source between polls.
    // Deliver its release before opening or forwarding input from a replacement.
    if (_rawJoystickEvents && !_controllerEvents.empty() && controllerInputAllowed()) {
        out = _controllerEvents.front();
        _controllerEvents.erase(_controllerEvents.begin());
        return true;
    }
    // Deliver device-loss notification before selecting a replacement.
    if (_joystick && !SDL_JoystickConnected(_joystick)) {
        closeRawJoystick();
        if (_rawJoystickEvents) {
            out = Event{};
            out.type = EventType::kJoyRemoved;
            return true;
        }
    }
    openRawJoystick();
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        // Ignore events belonging to auxiliary windows, not the game window.
        if (_window) {
            const auto window = SDL_GetWindowFromEvent(&ev);
            if (window && window != _window)
                continue;
        }
        if (_renderer) {
            SDL_ConvertEventToRenderCoordinates(_renderer, &ev);
            _presenter.mapEvent(_renderer, ev);
        }
        out = Event{};
        // FocusLost is a release boundary for engines. Do not forward
        // gameplay input queued while unfocused, even without auto-pause.
        if (_controllerFocusLost &&
            (ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_KEY_UP || ev.type == SDL_EVENT_MOUSE_MOTION ||
             ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP ||
             ev.type == SDL_EVENT_MOUSE_WHEEL || ev.type == SDL_EVENT_TEXT_INPUT))
            continue;
        switch (ev.type) {
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_QUIT:
            _quitRequested = true;
            out.type = EventType::kQuit;
            return true;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            // A repeat belongs to its original press, not a newly held
            // modifier. A shortcut takes its key's first down, with exactly
            // its modifiers; the game isn't sent it, so the filter below
            // drops its repeats and its up.
            const bool fresh = ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat && !_deliveredKeys.count(ev.key.key);
            if (fresh) {
                if (const auto action = _shortcuts.match(shortcutKey(ev.key.key), deliveredModifiers())) {
                    if (*action == shortcuts::Action::kReturnToLauncher) {
                        out.type = EventType::kReturnToLauncher;
                        return true;
                    }
                    if (*action == shortcuts::Action::kPause && _display.manualPause) {
                        if (!_focusPauseAllowed)
                            continue;
                        _manualPaused = true;
                        clearNativeInput();
                        suspendControllerInput();
                        _focusLostPending = true;
                        out.type = EventType::kFocusLost;
                        return true;
                    }
                    if (runShortcut(*action))
                        continue;
                }
            }
            if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.repeat && !_deliveredKeys.count(ev.key.key))
                    continue;
                if (!_deliveredKeys.insert(ev.key.key).second && !ev.key.repeat)
                    continue;
            } else if (!_deliveredKeys.erase(ev.key.key)) {
                continue;
            }
            out.type = ev.type == SDL_EVENT_KEY_DOWN ? EventType::kKeyDown : EventType::kKeyUp;
            out.key = translateKey(ev.key.key);
            out.mods = deliveredModifiers();
            out.repeat = ev.key.repeat;
            if (ev.key.key == SDLK_LALT || ev.key.key == SDLK_RALT) {
                // SDL lets go of the keys before it says the focus went, as on Alt+Tab.
                const bool away = _window && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS);
                const bool used = std::exchange(_altInShortcut, false) || away;
                out.inShortcut = used && ev.type == SDL_EVENT_KEY_UP;
            }
            return true;
        }
        case SDL_EVENT_MOUSE_MOTION:
            _mouseX = ev.motion.x;
            _mouseY = ev.motion.y;
            _mouseInside = true;
            // A cursor we draw moves only when the picture is shown again:
            // show the last one again, not more often than the display can.
            if (_softwareCursor && _cursorVisible && !_relativeMouse && _gameTexture && !_renderer3d &&
                SDL_GetTicks() - _lastPresent >= 8) {
                SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
                SDL_RenderClear(_renderer);
                presentAgain();
            }
            out.type = EventType::kMouseMove;
            out.mouseX = static_cast<int>(ev.motion.x);
            out.mouseY = static_cast<int>(ev.motion.y);
            out.moveX = ev.motion.xrel;
            out.moveY = ev.motion.yrel;
            out.mods = deliveredModifiers();
            return true;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                if (!_deliveredMouseButtons.insert(ev.button.button).second)
                    continue;
            } else if (!_deliveredMouseButtons.erase(ev.button.button))
                continue;
            out.type = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? EventType::kMouseDown : EventType::kMouseUp;
            out.button = translateButton(ev.button.button);
            out.mouseX = static_cast<int>(ev.button.x);
            out.mouseY = static_cast<int>(ev.button.y);
            out.clicks = ev.button.clicks;
            out.mods = deliveredModifiers();
            return true;
        case SDL_EVENT_MOUSE_WHEEL:
            out.type = EventType::kMouseWheel;
            out.wheelY = ev.wheel.integer_y;
            if (ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
                out.wheelY = -out.wheelY;
            return true;
        case SDL_EVENT_JOYSTICK_ADDED:
            openRawJoystick();
            break;
        case SDL_EVENT_GAMEPAD_REMAPPED:
            refreshControllerMapping(ev.gdevice.which);
            if (_rawJoystickEvents && _joystick && ev.gdevice.which == _joystickId) {
                _rawJoystickArmed = false;
                out.type = EventType::kJoyRemoved;
                return true;
            }
            break;
        case SDL_EVENT_JOYSTICK_REMOVED:
            // A normalized batch can still contain presses from the old
            // source. Invalidate only players whose sample used that device.
            if (!_rawJoystickEvents) {
                for (int player = 0; player < 2; ++player) {
                    const auto &pad = _eventPad[player];
                    if (_eventPadConnected[player] &&
                        (pad.deviceInstance == ev.jdevice.which || pad.pedals.deviceInstance == ev.jdevice.which ||
                         pad.shifter.deviceInstance == ev.jdevice.which))
                        invalidateNormalizedEvents(player);
                }
            }
            if (_joystick && ev.jdevice.which == _joystickId) {
                closeRawJoystick();
                if (_rawJoystickEvents) {
                    out.type = EventType::kJoyRemoved;
                    return true;
                }
            }
            break;
        case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
        case SDL_EVENT_JOYSTICK_BUTTON_UP:
            if (!_rawJoystickEvents)
                break;
            if (!controllerInputAllowed() || !_rawJoystickArmed || !_joystick || ev.jbutton.which != _joystickId)
                break;
            out.type = ev.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN ? EventType::kJoyButtonDown : EventType::kJoyButtonUp;
            out.joyButton = ev.jbutton.button;
            return true;
        case SDL_EVENT_JOYSTICK_AXIS_MOTION:
            if (!_rawJoystickEvents)
                break;
            if (!controllerInputAllowed() || !_rawJoystickArmed || !_joystick || ev.jaxis.which != _joystickId)
                break;
            out.type = EventType::kJoyAxis;
            out.joyAxis = ev.jaxis.axis;
            out.joyValue = ev.jaxis.value;
            return true;
        case SDL_EVENT_JOYSTICK_HAT_MOTION:
            if (!_rawJoystickEvents)
                break;
            if (!controllerInputAllowed() || !_rawJoystickArmed || !_joystick || ev.jhat.which != _joystickId ||
                ev.jhat.hat != 0)
                break;
            out.type = EventType::kJoyHat;
            out.joyHat = uint8_t((ev.jhat.value & SDL_HAT_UP ? joyhat::kUp : 0) |
                                 (ev.jhat.value & SDL_HAT_RIGHT ? joyhat::kRight : 0) |
                                 (ev.jhat.value & SDL_HAT_DOWN ? joyhat::kDown : 0) |
                                 (ev.jhat.value & SDL_HAT_LEFT ? joyhat::kLeft : 0));
            return true;
        case SDL_EVENT_TEXT_INPUT:
            if (!ev.text.text)
                break;
            out.type = EventType::kTextInput;
            SDL_strlcpy(out.text, ev.text.text, sizeof out.text);
            return true;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (_controllerFocusLost)
                break;
            _controllerFocusLost = true;
            clearNativeInput();
            suspendControllerInput();
            SDL_SetWindowMouseGrab(_window, false);
            if (_display.pauseOnFocusLoss && _focusPauseAllowed)
                _focusLostPending = true;
            out.type = EventType::kFocusLost;
            return true;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            if (!_controllerFocusLost)
                break;
            _controllerFocusLost = false;
            refreshMouseConfinement();
            if (_relativeMouse) {
                SDL_SetWindowRelativeMouseMode(_window, false);
                SDL_SetWindowRelativeMouseMode(_window, true);
            }
            out.type = EventType::kFocusGained;
            return true;
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
            // The window changed under a held mouse: hold it again, as some
            // systems let it go.
            if (_relativeMouse) {
                SDL_SetWindowRelativeMouseMode(_window, false);
                SDL_SetWindowRelativeMouseMode(_window, true);
            }
            refreshCursor(); // the picture's scale may have changed
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            refreshCursor();
            fitFrameToWindow();
            break;
        case SDL_EVENT_WINDOW_MOUSE_ENTER:
            _mouseInside = true;
            break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            _mouseInside = false;
            break;
        default:
            break; // ignore everything else
        }
    }
    // Arm only after draining queued events, so held or stale events from
    // before the neutral sample cannot leak into the newly armed device.
    if (_rawJoystickEvents)
        armRawJoystick();
    if (!controllerInputAllowed()) {
        suspendControllerInput();
        return false;
    }
    if (_controllerEvents.empty())
        sampleControllerEvents();
    if (!_controllerEvents.empty()) {
        out = _controllerEvents.front();
        _controllerEvents.erase(_controllerEvents.begin());
        return true;
    }
    return false;
}

void SdlSystem::setTextInput(bool on) {
    if (on)
        SDL_StartTextInput(_window);
    else
        SDL_StopTextInput(_window);
}

void SdlSystem::setMouseCursorVisible(bool visible) {
    _cursorVisible = visible;
    // A cursor we draw keeps the system's pointer hidden.
    if (visible && !_softwareCursor)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
}

void SdlSystem::setMouseCursor(const Cursor *cursor) {
    if (!cursor || cursor->empty()) {
        if (!_cursor)
            return;
        _cursor.reset();
        releaseCursor();
        setMouseCursorVisible(_cursorVisible);
        return;
    }
    if (_cursor && *_cursor == *cursor)
        return; // games often set the same one again
    _cursor = *cursor;
    // A new picture: made again, whatever the scale.
    _sdlCursorScaleX = _sdlCursorScaleY = 0;
    if (_cursorTexture) {
        SDL_DestroyTexture(_cursorTexture);
        _cursorTexture = nullptr;
    }
    refreshCursor();
}

void SdlSystem::releaseCursor() {
    if (_sdlCursor) {
        SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(_sdlCursor);
        _sdlCursor = nullptr;
    }
    _sdlCursorScaleX = _sdlCursorScaleY = 0;
    if (_cursorTexture) {
        SDL_DestroyTexture(_cursorTexture);
        _cursorTexture = nullptr;
    }
    _softwareCursor = false;
}

void SdlSystem::refreshCursor() {
    if (!_cursor || !_window || !_renderer)
        return;
    // How many of the window's pixels a game pixel takes now, and how many
    // of its points (the system's pointer is sized in points; a second
    // picture gives it the pixels on high-density screens).
    const PictureLayout layout = _presenter.layout(_renderer);
    const float scaleX = layout.scaleX();
    const float scaleY = layout.scaleY();
    float density = SDL_GetWindowPixelDensity(_window);
    if (!(density > 0))
        density = 1;

    // RELUVA_SOFTWARE_CURSOR=1 draws it ourselves, to try that path.
    const char *forced = SDL_getenv("RELUVA_SOFTWARE_CURSOR");
    const bool software = forced && *forced && std::strcmp(forced, "0") != 0;
    if (!software) {
        if (_sdlCursor && _sdlCursorScaleX == scaleX && _sdlCursorScaleY == scaleY)
            return;
        const bool smooth = _display.pixels == DisplayOptions::Pixels::kSmooth;
        const Cursor points = cursor::scaled(*_cursor, scaleX / density, scaleY / density, smooth);
        SDL_Surface *surface = SDL_CreateSurfaceFrom(points.w, points.h, SDL_PIXELFORMAT_RGBA32,
                                                     const_cast<uint8_t *>(points.rgba.data()), points.w * 4);
        Cursor pixels;
        SDL_Surface *dense = nullptr;
        if (surface && density != 1) {
            pixels = cursor::scaled(*_cursor, scaleX, scaleY, smooth);
            dense = SDL_CreateSurfaceFrom(pixels.w, pixels.h, SDL_PIXELFORMAT_RGBA32, pixels.rgba.data(), pixels.w * 4);
            if (dense)
                SDL_AddSurfaceAlternateImage(surface, dense);
        }
        SDL_Cursor *made = surface ? SDL_CreateColorCursor(surface, points.hotX, points.hotY) : nullptr;
        if (dense)
            SDL_DestroySurface(dense);
        if (surface)
            SDL_DestroySurface(surface);
        if (made) {
            SDL_SetCursor(made);
            if (_sdlCursor)
                SDL_DestroyCursor(_sdlCursor);
            _sdlCursor = made;
            _sdlCursorScaleX = scaleX;
            _sdlCursorScaleY = scaleY;
            if (_cursorTexture) {
                SDL_DestroyTexture(_cursorTexture);
                _cursorTexture = nullptr;
            }
            _softwareCursor = false;
            setMouseCursorVisible(_cursorVisible);
            return;
        }
        SDL_Log("The game's cursor can't be the system's pointer (%s): drawing it", SDL_GetError());
    }
    // Drawn by us, over the picture, scaled with it.
    if (_sdlCursor) {
        SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(_sdlCursor);
        _sdlCursor = nullptr;
        _sdlCursorScaleX = _sdlCursorScaleY = 0;
    }
    if (!_cursorTexture) {
        _cursorTexture =
            SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, _cursor->w, _cursor->h);
        if (_cursorTexture) {
            SDL_UpdateTexture(_cursorTexture, nullptr, _cursor->rgba.data(), _cursor->w * 4);
            SDL_SetTextureBlendMode(_cursorTexture, SDL_BLENDMODE_BLEND);
        }
    }
    if (_cursorTexture)
        SDL_SetTextureScaleMode(_cursorTexture, SdlPresenter::scaleMode(_display.pixels));
    _softwareCursor = true;
    if (!_mouseInside)
        _mouseInside = SDL_GetMouseFocus() == _window;
    setMouseCursorVisible(_cursorVisible);
}

void SdlSystem::drawSoftwareCursor() {
    if (!_softwareCursor || !_cursorTexture || !_cursor || !_cursorVisible || !_mouseInside || _relativeMouse)
        return;
    // On the picture's whole pixels, scaled with it.
    const PictureLayout layout = _presenter.layout(_renderer);
    float x = 0;
    float y = 0;
    layout.toWindow(std::floor(_mouseX), std::floor(_mouseY), x, y);
    // On a curved tube, where that point of the picture shows; the cursor's
    // drawn flat about it.
    _presenter.bend(_renderer, x, y, false);
    x -= float(_cursor->hotX) * layout.scaleX();
    y -= float(_cursor->hotY) * layout.scaleY();
    const SDL_FRect dst{x, y, float(_cursor->w) * layout.scaleX(), float(_cursor->h) * layout.scaleY()};
    SDL_RenderTexture(_renderer, _cursorTexture, nullptr, &dst);
}

void SdlSystem::setVideoMode(int width, int height, bool fullscreen) {
    if (!_window)
        return;
    // Fullscreen at the desktop's own mode (null), which needs no mode switch.
    const bool wasFullscreen = (SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (fullscreen != wasFullscreen) {
        applyFullscreen(fullscreen, width, height);
    }
    SDL_Rect usable{};
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(_window, &w, &h);
    if (!fullscreen && (w != width || h != height) &&
        SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(_window), &usable) && width <= usable.w &&
        height <= usable.h && !(SDL_GetWindowFlags(_window) & SDL_WINDOW_MAXIMIZED))
        SDL_SetWindowSize(_window, width, height);
    // The changes happen in their own time on some systems: wait, so the
    // mouse is held by the window as it ends up.
    SDL_SyncWindow(_window);
    if (_relativeMouse)
        SDL_SetWindowRelativeMouseMode(_window, true);
}

bool SdlSystem::desktopMode(int &width, int &height, int &bits) {
    SDL_DisplayID display = _window ? SDL_GetDisplayForWindow(_window) : 0;
    if (!display)
        display = SDL_GetPrimaryDisplay();
    const SDL_DisplayMode *mode = display ? SDL_GetDesktopDisplayMode(display) : nullptr;
    if (!mode || mode->w <= 0 || mode->h <= 0)
        return false;
    width = mode->w;
    height = mode->h;
    // In memory: 32 for the usual XRGB8888 (SDL_BITSPERPIXEL's 24 bits of
    // colour in 4 bytes), 16 for RGB565, 15 for XRGB1555.
    bits = SDL_BYTESPERPIXEL(mode->format) == 4 ? 32 : int(SDL_BITSPERPIXEL(mode->format));
    return bits > 0;
}

void SdlSystem::applyFullscreen(bool enabled, int width, int height) {
    if (enabled && _display.fullscreenMode == "exclusive") {
        SDL_DisplayMode mode{};
        const auto display = SDL_GetDisplayForWindow(_window);
        const auto *desktop = SDL_GetDesktopDisplayMode(display);
        if (desktop &&
            SDL_GetClosestFullscreenDisplayMode(display, width > 0 ? width : desktop->w,
                                                height > 0 ? height : desktop->h, 0.0f, true, &mode) &&
            SDL_SetWindowFullscreenMode(_window, &mode) && SDL_SetWindowFullscreen(_window, true))
            return;
    }
    SDL_SetWindowFullscreenMode(_window, nullptr);
    SDL_SetWindowFullscreen(_window, enabled);
}

void SdlSystem::refreshMouseConfinement() {
    if (_window)
        SDL_SetWindowMouseGrab(_window, _display.confineMouse && _confinementAllowed && !_relativeMouse &&
                                            !_focusPaused && (SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS));
}

void SdlSystem::setRelativeMouse(bool on) {
    _relativeMouse = on;
    if (_window)
        SDL_SetWindowRelativeMouseMode(_window, on);
    refreshMouseConfinement();
}

// A message box of the window's: the mouse is let go while it shows.
void SdlSystem::showError(const std::string &title, const std::string &text) {
    if (_window)
        SDL_SetWindowRelativeMouseMode(_window, false);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), text.c_str(), _window);
}

bool SdlSystem::confirmQuit(const std::string &text, bool toLauncher, const std::string &caption) {
    clearNativeInput();
    suspendControllerInput();
    const bool held = _relativeMouse;
    if (_window && held)
        SDL_SetWindowRelativeMouseMode(_window, false);
    if (_window)
        SDL_SetWindowMouseGrab(_window, false);
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Keep playing"},
        {0, 1, toLauncher ? "Return to launcher" : "Quit"},
    };
    const char *title = caption.empty() ? (toLauncher ? "Return to the launcher?" : "Quit Reluva?") : caption.c_str();
    const SDL_MessageBoxData box{SDL_MESSAGEBOX_WARNING, _window, title,  text.c_str(),
                                 SDL_arraysize(buttons), buttons, nullptr};
    int chosen = 0;
    if (!SDL_ShowMessageBox(&box, &chosen))
        chosen = 1; // no box to show: quit, as without asking
    const bool quit = chosen == 1;
    if (!quit) {
        _quitRequested = false;
        recoverModalInput();
        if (_window && held)
            SDL_SetWindowRelativeMouseMode(_window, true);
        refreshMouseConfinement();
    }
    return quit;
}

void SdlSystem::recoverModalInput() {
    // The native dialog may consume focus changes or leave its input
    // queued. Preserve device/window management and quit events, but
    // never let the dialog's presses reach the resumed game.
    SDL_PumpEvents();
    for (const auto type :
         {SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP, SDL_EVENT_TEXT_INPUT, SDL_EVENT_MOUSE_MOTION,
          SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP, SDL_EVENT_MOUSE_WHEEL, SDL_EVENT_JOYSTICK_AXIS_MOTION,
          SDL_EVENT_JOYSTICK_BUTTON_DOWN, SDL_EVENT_JOYSTICK_BUTTON_UP, SDL_EVENT_JOYSTICK_HAT_MOTION,
          SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_WINDOW_FOCUS_GAINED})
        SDL_FlushEvent(type);
    clearNativeInput();
    suspendControllerInput();
    _focusLostPending = false;
    _modalRecovery = 2;
}

uint64_t SdlSystem::getMillis() const {
    std::lock_guard lock(_pauseClockMutex);
    return _pauseClock.time(SDL_GetTicks());
}

uint64_t SdlSystem::focusPausedMillis() const {
    std::lock_guard lock(_pauseClockMutex);
    return _pauseClock.paused(SDL_GetTicks());
}

void SdlSystem::delayMillis(uint32_t ms) {
    SDL_Delay(ms);
}

void SDLCALL SdlSystem::audioThunk(void *userdata, SDL_AudioStream *stream, int additional, int) {
    auto *self = static_cast<SdlSystem *>(userdata);
    const int frameBytes = self->_audioChannels * static_cast<int>(sizeof(int16_t));
    const int frames = additional / frameBytes;
    if (frames <= 0)
        return;
    self->_audioBuffer.resize(static_cast<size_t>(frames) * size_t(self->_audioChannels));
    self->_audioCallback(self->_audioBuffer.data(), frames);
    self->_recorder->sound(self->_audioBuffer.data(), size_t(frames), self->_audioChannels);
    SDL_PutAudioStreamData(stream, self->_audioBuffer.data(), frames * frameBytes);
}

Error SdlSystem::startAudio(AudioCallback callback) {
    return startAudioChannels(2, std::move(callback));
}

SDL_AudioDeviceID SdlSystem::selectedAudioDevice() const {
    if (_display.audioDevice.empty())
        return SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    int count = 0;
    SDL_AudioDeviceID selected = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    if (auto *devices = SDL_GetAudioPlaybackDevices(&count)) {
        for (int i = 0; i < count; ++i) {
            const char *name = SDL_GetAudioDeviceName(devices[i]);
            if (name && _display.audioDevice == name) {
                selected = devices[i];
                break;
            }
        }
        SDL_free(devices);
    }
    return selected;
}

int SdlSystem::audioDeviceChannels() const {
    SDL_AudioSpec spec{};
    if (!SDL_GetAudioDeviceFormat(selectedAudioDevice(), &spec, nullptr) || spec.channels <= 0)
        return 2;
    return spec.channels;
}

Error SdlSystem::startAudioChannels(int channels, AudioCallback callback) {
    stopAudio();
    if (channels < 1 || channels > 8)
        return Error::fail("Cannot open audio with " + std::to_string(channels) + " channels");
    _audioCallback = std::move(callback);
    _audioChannels = channels;
    const SDL_AudioSpec spec{SDL_AUDIO_S16, channels, kAudioRate};
    const auto device = selectedAudioDevice();
    _audioStream = SDL_OpenAudioDeviceStream(device, &spec, audioThunk, this);
    if (!_audioStream && device != SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK)
        _audioStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, audioThunk, this);
    if (!_audioStream) {
        _audioCallback = nullptr;
        return Error::fail(std::string("Cannot open audio: ") + SDL_GetError());
    }
    applyGameSpeed();
    SDL_ResumeAudioStreamDevice(_audioStream);
    return Error::success();
}

void SdlSystem::offerGameSpeed(bool offered) {
    _speedOffered = offered;
    applyGameSpeed();
}

double SdlSystem::gameSpeed() const {
    return _speedOffered ? double(_speedPercent) / 100.0 : 1.0;
}

void SdlSystem::applyGameSpeed() {
    // The mixer's asked for the sound as the game's clock runs, so what
    // the game plays keeps to it; its pitch moves with it.
    if (_audioStream && !SDL_SetAudioStreamFrequencyRatio(_audioStream, float(gameSpeed())))
        SDL_Log("Game Speed: the sound's pace can't be set: %s", SDL_GetError());
}

void SdlSystem::stopAudio() {
    if (_audioStream) {
        SDL_DestroyAudioStream(_audioStream); // stops the callback before returning
        _audioStream = nullptr;
    }
    _audioCallback = nullptr;
}

Error SdlSystem::openUdp(uint16_t port, std::unique_ptr<net::UdpSocket> &out) {
    std::string error;
    out = net::openSystemUdp(port, error);
    return out ? Error::success() : Error::fail(error);
}

bool SdlSystem::resolveHost(const std::string &host, uint32_t &ip) {
    return net::resolveSystemHost(host, ip);
}

void SdlSystem::minimizeWindow() {
    if (_window)
        SDL_MinimizeWindow(_window);
}

std::vector<uint32_t> SdlSystem::broadcastAddresses() {
    return net::systemBroadcastAddresses();
}

bool SdlSystem::httpExchange(const net::Address &to, const std::string &request, std::string &response,
                             uint32_t &localIp, int timeoutMs) {
    return net::systemHttpExchange(to, request, response, localIp, timeoutMs);
}

std::vector<uint32_t> SdlSystem::gateways() {
    return net::systemGateways();
}

std::shared_ptr<net::Sockets> SdlSystem::sockets() {
    static const std::shared_ptr<net::Sockets> kShared = net::systemSockets();
    return kShared;
}

} // namespace reluva
