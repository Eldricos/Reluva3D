// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/ui/play_page.h"

#include "common/fs.h"
#include "common/net.h"
#include "graphics/glide/pipeline.h"
#include "image/image.h"
#include "engines/nfs/host/game_host.h"
#include "engines/nfs/ui/page_draw.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <cstdlib>
#include <cstring>

namespace reluva::nfs {

using namespace page;

namespace {

// THRASH frames waiting to be drawn, at most, in vertices: two or three
// of a race's. More are dropped, oldest first: drawing them all would take
// longer each time, and most frames draw the whole screen anyway.
constexpr size_t kMaxQueuedVertices = 150000;
// A frame with this many vertices is taken to draw the whole screen.
constexpr size_t kWholeFrameVertices = 1000;
// How long a notice of the players' files stays over the game.
constexpr uint64_t kNoticeMs = 10000;

// The virtual buttons 1 to 11, as the pad's buttons the host gives for them.
constexpr GamepadButton kButtonOrder[] = {kPadSouth,        kPadEast,          kPadWest, kPadNorth,
                                          kPadLeftShoulder, kPadRightShoulder, kPadBack, kPadStart,
                                          kPadLeftStick,    kPadRightStick,    kPadGuide};

// Player 2's inputs: pad2:, axis2:, clutch:2 and the like.
bool secondPlayerToken(const std::string &token) {
    const auto colon = token.find(':');
    return colon != std::string::npos && colon > 0 &&
           (token[colon - 1] == '2' || (token.compare(0, colon, "clutch") == 0 && token.substr(colon + 1) == "2"));
}

// The controller's outputs given by actions bound in Reluva (`overrides`),
// over what the controller itself gives: the axes, buttons and hat.
void applyOverrides(GamepadState &state, const input::Resolver &resolver, const std::set<std::string> &overrides) {
    auto axis = [&](const char *id, int index, float low) {
        if (overrides.count(id))
            state.axes[index] = std::clamp(resolver.value(id), low, 1.0f);
    };
    axis("steering", 0, -1.0f);
    if (overrides.count("steer_left") || overrides.count("steer_right")) {
        const float left =
            overrides.count("steer_left") ? std::abs(resolver.value("steer_left")) : std::max(0.0f, -state.axes[0]);
        const float right =
            overrides.count("steer_right") ? std::abs(resolver.value("steer_right")) : std::max(0.0f, state.axes[0]);
        state.axes[0] = std::clamp(right - left, -1.0f, 1.0f);
    }
    axis("stick_y", 1, -1.0f);
    axis("rotation_x", 2, -1.0f);
    axis("rotation_y", 3, -1.0f);
    axis("brake", 4, 0.0f);
    axis("accelerator", 5, 0.0f);
    for (int b = 0; b < 11; ++b) {
        const auto id = "button" + std::to_string(b);
        if (overrides.count(id)) {
            state.buttons &= ~(1u << kButtonOrder[b]);
            if (resolver.value(id) != 0)
                state.buttons |= 1u << kButtonOrder[b];
        }
    }
    for (int d = 0; d < 4; ++d) {
        const auto id = "hat" + std::to_string(d);
        if (overrides.count(id)) {
            state.buttons &= ~(1u << (kPadUp + d));
            if (resolver.value(id) != 0)
                state.buttons |= 1u << (kPadUp + d);
        }
    }
}

// Where the game's writes go: the save folder's "game", or, without one,
// beside the install.
std::filesystem::path writtenFolder(const GameFolders &folders, const std::filesystem::path &saveFolder) {
    return saveFolder.empty() ? folders.install / "reluva-save" : saveFolder / "game";
}

// Reluva's keys as GameHost names them; empty for those the game isn't
// given.
std::string keyName(uint32_t k) {
    if (k >= 'a' && k <= 'z')
        return std::string(1, char(k));
    if ((k >= '0' && k <= '9') || k == '.' || k == ',' || k == '-' || k == '/' || k == ';')
        return std::string(1, char(k));
    if (k >= key::kF1 && k < key::kF1 + 10)
        return "f" + std::to_string(k - key::kF1 + 1);
    if (k >= key::kKp0 && k <= key::kKp0 + 9) // NFS III steers, accelerates and brakes on them
        return "kp" + std::to_string(k - key::kKp0);
    switch (k) {
    case key::kReturn:
    case key::kKpEnter:
        return "enter";
    case key::kEscape:
        return "esc";
    case key::kSpace:
        return "space";
    case key::kBackspace:
        return "backspace";
    case key::kUp:
        return "up";
    case key::kDown:
        return "down";
    case key::kLeft:
        return "left";
    case key::kRight:
        return "right";
    case key::kHome:
        return "home";
    case key::kEnd:
        return "end";
    case key::kPageUp:
        return "pageup";
    case key::kPageDown:
        return "pagedown";
    case key::kInsert:
        return "insert";
    case key::kDelete:
        return "delete";
    case key::kLShift:
    case key::kRShift:
        return "shift";
    case key::kLCtrl:
    case key::kRCtrl:
        return "ctrl";
    case key::kLAlt:
    case key::kRAlt:
        return "alt";
    default:
        return "";
    }
}

// The game plays its movies (320x240) in its 640x480 mode on every other
// line, leaving the lines between black: as it looked then. Those lines
// filled with the one above, if every odd line is black and some even one
// isn't; false for any other frame (a menu's picture, the game's 3D).
bool fillMovieLines(Surface &frame) {
    if (frame.h < 2 || frame.w <= 0)
        return false;
    bool picture = false;
    for (int y = 0; y < frame.h; ++y) {
        const uint8_t *row = frame.row(y);
        bool black = true;
        for (int x = 0; x < frame.w && black; ++x)
            black = !(row[4 * x] | row[4 * x + 1] | row[4 * x + 2]);
        if (y % 2 && !black)
            return false;
        picture = picture || (y % 2 == 0 && !black);
    }
    if (!picture)
        return false;
    for (int y = 1; y < frame.h; y += 2)
        std::memcpy(frame.row(y), frame.row(y - 1), size_t(frame.w) * 4);
    return true;
}

} // namespace

PlayPage::PlayPage(GameFolders folders, std::filesystem::path saveFolder, audio::Mixer *mixer, int renderScale,
                   bool smoothTextures, bool offerJoystick, bool forceFeedback, std::string wheelPedals, bool network,
                   bool fillMovies, std::string serial, std::string modem, bool glide, bool direct3d,
                   bool glideSoftware, std::string glideDll, std::string glideBoard)
    : _folders(std::move(folders)), _saveFolder(std::move(saveFolder)), _mixer(mixer), _offerJoystick(offerJoystick),
      _forceFeedback(forceFeedback), _smoothTextures(smoothTextures), _network(network), _serial(std::move(serial)),
      _modem(std::move(modem)), _fillMovies(fillMovies), _wheelPedals(std::move(wheelPedals)),
      _renderScale(std::clamp(renderScale, 1, 4)), _glide(glide), _glideSoftware(glideSoftware),
      _glideDll(std::move(glideDll)), _glideBoard(std::move(glideBoard)), _direct3d(direct3d && !glide) {
    _gpuDraw.scale = _renderScale;
    _gpuDraw.nearest = !smoothTextures;
    // A debugging aid: the GPU's frames written beside the software
    // rasterizer's of the same page flip, at the game's size, every so often.
    if (const char *folder = std::getenv("RELUVA_NFS_COMPARE")) {
        _compareFolder = folder;
        _renderScale = 1;
        _gpuDraw.scale = 1;
    }
}

PlayPage::~PlayPage() {
    stopForces();
    if (_mixer && _sound != audio::kNoSound)
        _mixer->stop(_sound); // the stream reads the host's memory
    if (_sys) {
        _sys->setFocusPauseAllowed(false);
        _sys->setPauseHandshake({});
    }
    if (_host) {
        _host->process().closeSuspension();
        _host->process().requestExit();
    }
    if (_thread.joinable())
        _thread.join();
    // NFS III's copy of a race's music off the CD, made again as each race
    // loads (formats/mus.md, Which stream): up to 15 MB in every backup.
    if (_program == "nfs3.exe") {
        const auto overlay = writtenFolder(_folders, _saveFolder);
        std::error_code ec;
        if (const auto music = fs::findFile(overlay, "GameData/temp.mus"))
            std::filesystem::remove(*music, ec);
    }
}

void PlayPage::say(const std::string &line) {
    std::lock_guard<std::mutex> lock(_mutex);
    _lines.push_back(line);
    while (_lines.size() > 20)
        _lines.pop_front();
}

std::vector<input::Action> PlayPage::inputActions() {
    std::vector<input::Action> actions = {{"steering", "Steering (X Axis)", "controller", {"axis:0"}, true},
                                          {"steer_left", "Steer Left", "steering directions", {}, true},
                                          {"steer_right", "Steer Right", "steering directions", {}, true},
                                          {"brake", "Brake", "controller", {"axis:4"}, true},
                                          {"accelerator", "Accelerator", "controller", {"axis:5"}, true},
                                          {"stick_y", "Stick Y (Non-wheel)", "controller", {"axis:1"}, true},
                                          {"rotation_x", "X Rotation", "controller", {"axis:2"}, true},
                                          {"rotation_y", "Y Rotation", "controller", {"axis:3"}, true}};
    const char *names[] = {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp",
                           "GamepadL1",       "GamepadR1",        "GamepadBack",     "GamepadStart",
                           "GamepadL3",       "GamepadR3",        "GamepadGuide"};
    for (int b = 0; b < 11; ++b)
        actions.push_back({"button" + std::to_string(b),
                           "Virtual Button " + std::to_string(b + 1) + " (Assign in Game)",
                           "controller",
                           {std::string("pad:") + names[b]},
                           false});
    const char *directions[] = {"Up", "Down", "Left", "Right"};
    for (int d = 0; d < 4; ++d)
        actions.push_back({"hat" + std::to_string(d),
                           std::string("Hat ") + directions[d],
                           "controller",
                           {std::string("pad:GamepadDpad") + directions[d]},
                           false});
    // The twelfth DirectInput button was advertised but unused. It can
    // carry a clutch switch or another physical shifter button.
    actions.push_back({"button11", "Virtual Button 12 (Assign in Game)", "controller", {}, false});
    for (auto &action : actions) {
        action.conflictContext = "controller";
        if (action.id == "steering" || action.id == "steer_left" || action.id == "steer_right")
            action.conflictGroup = "steering";
    }
    return actions;
}

void PlayPage::configureInput(const std::map<std::string, std::string> &settings) {
    _transmission = settings::transmissionProfile(settings, 0);
    _gearSelector.reset();
    _acceptedGear = {};
    auto declarations = inputActions();
    _drivingOverrides.clear();
    _reservedNativeBindings.clear();
    _second.overrides.clear();
    _second.reserved.clear();
    std::map<std::string, std::string> overrides;
    std::map<std::string, std::string> secondOverrides;
    auto secondDeclarations = declarations;
    for (size_t i = 0; i < declarations.size(); ++i) {
        auto &a = declarations[i];
        const auto key = "binding." + a.context + "." + a.id;
        if (const auto it = settings.find(key); it != settings.end()) {
            // Each player's inputs drive that player's joystick.
            std::vector<std::string> first;
            std::vector<std::string> second;
            for (const auto &token : input::bindings(it->second))
                (secondPlayerToken(token) ? second : first).push_back(token);
            if (!settings::transmissionReservesButton(_transmission, a.id) && (!first.empty() || second.empty())) {
                _drivingOverrides.insert(a.id);
                _reservedNativeBindings.insert(_reservedNativeBindings.end(), first.begin(), first.end());
                overrides["binding.controller." + a.id] = input::encodeBindings(first);
                a.exclusive = true;
            }
            if (!second.empty()) {
                _second.overrides.insert(a.id);
                _second.reserved.insert(_second.reserved.end(), second.begin(), second.end());
                secondOverrides["binding.controller." + a.id] = input::encodeBindings(second);
                secondDeclarations[i].exclusive = true;
            }
        }
        a.context = "controller";
        secondDeclarations[i].context = "controller";
    }
    _second.input.configure(secondDeclarations, secondOverrides);
    _second.input.setContext("controller");
    declarations.erase(
        std::remove_if(declarations.begin(), declarations.end(),
                       [&](const auto &a) { return settings::transmissionReservesButton(_transmission, a.id); }),
        declarations.end());
    _drivingInput.configure(declarations, overrides);
    _drivingInput.setContext("controller");
    std::map<std::string, std::vector<std::string>> keyboard;
    for (const auto &token :
         _keyActions.configure(settings, nfs2se() ? nfs2se::keyboardActions() : nfs3::keyboardActions()))
        // The game's joystick doesn't also get a controller's.
        (secondPlayerToken(token) ? _second.reserved : _reservedNativeBindings).push_back(token);
    const auto bound = [&](const char *id) {
        if (const auto it = settings.find("binding.keyboard." + std::string(id)); it != settings.end())
            keyboard[id] = input::bindings(it->second);
    };
    if (nfs2se())
        for (const auto &control : nfs2se::keyControls())
            bound(control.id);
    else
        for (const auto &control : nfs3::keyControls())
            bound(control.id);
    _keyTranslation.configure(std::move(keyboard));
    readNativeKeys();
}

void PlayPage::readNativeKeys() {
    if (!_keyTranslation.active())
        return;
    const auto overlay = writtenFolder(_folders, _saveFolder);
    std::ifstream in(nfs2se() ? nfs2se::configFile(_folders.install, overlay)
                              : nfs3::configFile(_folders.install, overlay, false),
                     std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::map<std::string, int> keys;
    // NFS III's unreadable, the launcher's keys go nowhere and the game's
    // stay as they are; NFS II SE's gives its defaults, which it then plays with.
    if (nfs2se())
        keys = nfs2se::readKeys(bytes);
    else
        nfs3::readKeys(bytes, keys);
    std::map<std::string, std::vector<int>> native;
    _nativeKeys.clear();
    for (const auto &[id, scan] : keys)
        if (scan >= 0) {
            native[id] = {scan};
            _nativeKeys[id] = scan;
        }
    _keyTranslation.setNative(std::move(native));
}

void PlayPage::releaseInput() {
    _gearSelector.reset();
    _acceptedGear = {};
    _drivingInput.clear();
    _inputArmed = false;
    _second.input.clear();
    _second.armed = false;
    if (_host && _running) {
        for (const auto &name : _heldKeys)
            _host->queueKey(name, false);
        if (_leftMouseHeld)
            _host->queueMouseButton(false);
        GamepadState neutral;
        neutral.wheel = _primaryWheel;
        _host->setJoystick(neutral);
    }
    _heldKeys.clear();
    _keyTranslation.releaseAll();
    for (const uint8_t scan : _keyActions.releaseAll())
        if (_host && _running)
            _host->queueKey(nfs3::scanKeyName(scan), false);
    _leftMouseHeld = false;
    _mouseLeftX = _mouseLeftY = 0;
    stopForces();
}

GamepadState PlayPage::mappedController(const GamepadState &primary, bool connected) {
    GamepadState state = primary;
    state.wheel = _primaryWheel;
    state.forceFeedback = connected && _primaryForceFeedback;
    input::BindingAliases eventAliases;
    if (_sys && _sys->normalizedJoystickEvents()) {
        for (int player = 0; player < 2; ++player)
            input::addNormalizedEventAliases(eventAliases, player);
    }
    _drivingInput.setBindingAliases(eventAliases);
    _drivingInput.controller(0, connected ? &primary : nullptr);
    _drivingInput.controller(1, nullptr); // player 2's are _second's
    if (!_inputFocused || !connected || !primary.inputReady) {
        state = {};
        state.wheel = _primaryWheel;
        _inputArmed = false;
        _gearSelector.reset();
        _acceptedGear = {};
        _drivingInput.clear();
        return state;
    }
    bool neutral = state.buttons == 0;
    for (float v : state.axes)
        neutral &= std::abs(v) < .15f;
    for (const auto &id : _drivingOverrides)
        neutral &= std::abs(_drivingInput.value(id)) < .15f;
    if (!_inputArmed)
        _inputArmed = neutral;
    if (!_inputArmed) {
        state = {};
        state.wheel = _primaryWheel;
        return state;
    }
    // Mask native outputs only; the resolver and transmission retain the original sample.
    input::maskReservedController(state, _reservedNativeBindings, eventAliases);
    applyOverrides(state, _drivingInput, _drivingOverrides);
    // H-pattern mode explicitly reserves guest buttons 1–9 and 12.
    // Other buttons and POV keep their native/remapped values. The guest
    // must bind direct gears; the advertised device layout stays unchanged.
    state.virtualButtons = _drivingOverrides.count("button11") && _drivingInput.value("button11") != 0 ? 1u << 11 : 0;
    if (_transmission.mode == settings::TransmissionMode::kHPattern) {
        auto selection = _gearSelector.update(_transmission, primary.shifter, 8);
        if (!selection.valid || selection.gear == 0) {
            _acceptedGear = {};
        } else if (!_acceptedGear.valid || _acceptedGear.gear != selection.gear) {
            _acceptedGear = {};
            if (!_transmission.clutchRequired ||
                (std::isfinite(primary.clutch) && primary.clutch >= _transmission.clutchThreshold))
                _acceptedGear = selection;
        }
        const uint32_t buttons = settings::transmissionButtons(_transmission, _acceptedGear, primary.clutch);
        for (int b = 0; b < 9; ++b) {
            state.buttons &= ~(1u << kButtonOrder[b]);
            if (buttons & (1u << b))
                state.buttons |= 1u << kButtonOrder[b];
        }
        state.virtualButtons = buttons & (1u << 11);
    }
    return state;
}

GamepadState PlayPage::mappedSecond(const GamepadState &sample, bool connected) {
    _second.input.controller(0, nullptr);
    _second.input.controller(1, connected ? &sample : nullptr);
    GamepadState state = sample;
    state.forceFeedback = false;
    if (!_inputFocused || !connected || !sample.inputReady) {
        _second.armed = false;
        _second.input.clear();
        return {};
    }
    // As player 1's: nothing until the controller has been seen at rest.
    bool neutral = state.buttons == 0;
    for (float v : state.axes)
        neutral &= std::abs(v) < .15f;
    for (const auto &id : _second.overrides)
        neutral &= std::abs(_second.input.value(id)) < .15f;
    _second.armed = _second.armed || neutral;
    if (!_second.armed)
        return {};
    input::maskReservedController(state, _second.reserved, {}, 0x3f, ~0u, 1);
    applyOverrides(state, _second.input, _second.overrides);
    state.virtualButtons = _second.overrides.count("button11") && _second.input.value("button11") != 0 ? 1u << 11 : 0;
    return state;
}

void PlayPage::activate(System &sys) {
    _sys = &sys;
    _inputFocused = true;
    _inputArmed = false;
    // The GPU if there is one: asked for each time the page is shown (the
    // engine puts the framebuffer back when it's left). Whether the game
    // draws for it is decided once, when it starts.
    const bool starting = !_host && _result.empty(); // started once; a failed start stays reported
    if ((starting || _gpu) && !_glide && drawsThrash()) {
        gfx::Renderer3D *renderer = nullptr;
        if (!sys.init3D(640 * _renderScale, 480 * _renderScale, renderer) && renderer) {
            _gpu = _gpu || starting;
            _gpuDraw.setRenderer(renderer);
        } else {
            _gpuDraw.setRenderer(nullptr);
        }
    }
    if (starting)
        start();
    sys.setFocusPauseAllowed(false);
    if (_host && _running) {
        // Not while racing others over a link: they'd wait on this copy, and
        // drop it (the game's readme, Multiplayer Drop-Out).
        sys.setPauseHandshake([this](bool suspend) {
            if (!_host)
                return !suspend;
            if (suspend && _network && _host->linkedPlay())
                return false;
            if (suspend) {
                releaseInput();
                return _running && _host->process().suspendExecution(std::chrono::milliseconds(500));
            }
            _host->process().resumeExecution();
            return true;
        });
        sys.setFocusPauseAllowed(true);
    }
    // The game draws its own pointer, moved by the mouse's moves: the
    // window holds the mouse while the page is shown.
    sys.setRelativeMouse(true);
    // With a translation, names are typed in its letters, by the player's
    // own keyboard layout (GameHost::queueText).
    if (_folders.typedCodePage)
        sys.setTextInput(true);
}

void PlayPage::deactivate() {
    if (_sys) {
        _sys->setFocusPauseAllowed(false);
        _sys->setPauseHandshake({});
    }
    if (_host)
        _host->process().resumeExecution();
    releaseInput();
    _inputFocused = false;
    _gpuDraw.setRenderer(nullptr);
    stopForces();
    if (_sys) {
        _sys->setRelativeMouse(false);
        if (_folders.typedCodePage)
            _sys->setTextInput(false);
    }
    _mouseLeftX = _mouseLeftY = 0;
}

void PlayPage::stopForces() {
    if (_sys && _forceShown)
        _sys->setGamepadForce({});
    _force = {};
    _forceShown = false;
    _forceSentMs = 0;
}

void PlayPage::passForces() {
    if (!_inputFocused || !_inputArmed || !_primaryConnected || !_padOffered || !_primaryForceFeedback ||
        !_forceFeedback || !_sys || !_host) {
        stopForces();
        return;
    }
    if (!_running) {
        stopForces();
        return;
    }
    const GamepadForce f = _host->gamepadForce();
    const auto now = _sys->getMillis();
    // Refresh unchanged requests periodically so a transient driver failure,
    // remapping or rearming cannot permanently suppress an active effect.
    if (_forceShown && f == _force && now - _forceSentMs < 250)
        return;
    _sys->setGamepadForce(f);
    _force = f;
    _forceShown = true;
    _forceSentMs = now;
}

void PlayPage::start() {
    if (_host)
        return;
    // NFS III's Voodoo 2 renderer on Glide if asked; NFS II SE's 3dfx
    // program always, on the Voodoo Graphics it was made for unless
    // another board is named; its software program never.
    if (drawsGlide()) {
        _glide = true;
        if (_glideBoard.empty())
            _glideBoard = "voodoo1";
    } else if (!drawsThrash()) {
        _glide = false;
    }
    GameHost::Options options;
    // The game plays its movies itself (its player runs in the
    // interpreter like the rest).
    options.program = _program;
    options.programFile = _programFile;
    options.commandLine = _program;
    if (_program.starts_with("nfs2se"))
        options.driveLabel = "NFS2SE";
    options.saveFolder = writtenFolder(_folders, _saveFolder);
    options.nativeThrash = true;
    options.pointSampled = !_smoothTextures;
    options.positionalUpdates = _positionalUpdates;
    // Told it has a Voodoo 2, the game draws its sky and fog (it fogs only
    // for 3dfx cards); the drawing is still Reluva's. Or, told of d3da.dll,
    // it takes its Direct3D path, drawn as d3da's device draws.
    options.presentedRenderer = _direct3d ? "d3da.dll" : "voodoo2a.dll";
    options.gpuThrash = _gpu;
    // Or the game's own Glide renderer on Reluva's Glide: on the GPU if
    // there is one, unless the software reference is asked for.
    options.glide = _glide;
    options.glideGpu = _glideSoftware ? 0 : 1;
    options.glideDll = _glideDll;
    options.glideBoard = _glideBoard;
    // A Voodoo Rush shares its memory with the desktop its window is on:
    // this machine's, unless reluva.ini's glideboard= names one
    // (glide::setDesktop; one the Rush couldn't have had is made one it
    // could, and said so).
    const std::string boardName = _glideBoard.substr(0, _glideBoard.find(','));
    int desktopW = 0;
    int desktopH = 0;
    int desktopBits = 0;
    if (_glide && (boardName == "rush" || boardName == "sst96") && _glideBoard.find(",desktop=") == std::string::npos &&
        _sys && _sys->desktopMode(desktopW, desktopH, desktopBits)) {
        const std::string spec = _glideBoard + ",desktop=" + std::to_string(desktopW) + "x" + std::to_string(desktopH) +
                                 "x" + std::to_string(desktopBits);
        glide::Board board;
        bool clamped = false;
        const bool taken = glide::boardByName(spec, board, &clamped); // false for a depth it can't take
        if (taken)
            options.glideBoard = spec;
        if (taken && clamped)
            say("The Voodoo Rush's desktop: " + std::to_string(desktopW) + "x" + std::to_string(desktopH) + " at " +
                std::to_string(desktopBits) + " bits here, " + std::to_string(board.desktopWidth) + "x" +
                std::to_string(board.desktopHeight) + " at " + std::to_string(board.desktopBits) +
                " on the Rush (one it could have had)");
    }
    options.gpuAndSoftware = _gpu && !_compareFolder.empty();
    // A program without THRASH draws through DirectDraw: nothing to stand
    // in for.
    if (!drawsThrash()) {
        options.nativeThrash = false;
        options.presentedRenderer.clear();
        options.gpuThrash = false;
    }
    if (_network && _sys) {
        options.contentFingerprint = _contentFingerprint;
        options.sameContentOnly = _sameContentOnly;
        options.onContentNotice = [this](const std::string &line) {
            std::lock_guard<std::mutex> lock(_mutex);
            _notice = line;
            _noticeNew = true;
        };
        options.sockets = _sys->sockets();
        options.serial = _serial;
        options.modem = _modem;
        for (size_t at = 0; at < _broadcast.size();) {
            size_t end = _broadcast.find(',', at);
            if (end == std::string::npos)
                end = _broadcast.size();
            const std::string host = _broadcast.substr(at, end - at);
            net::Address address;
            uint32_t ip = 0;
            if (net::parseAddress(host, 0, address))
                options.broadcastTo.push_back(address.ip);
            else if (!host.empty() && _sys->resolveHost(host, ip))
                options.broadcastTo.push_back(ip);
            at = end + 1;
        }
    }
    // A controller connected now is offered to the game as a joystick (it
    // looks for them once, as it starts).
    // A wheel as one (its pedals together on Y), and its forces if it can
    // give them (force feedback, or a pad's rumble).
    if (_offerJoystick && _sys) {
        int accelerator = -1;
        int brake = -1;
        if (std::sscanf(_wheelPedals.c_str(), "%d,%d", &accelerator, &brake) == 2)
            _sys->setWheelPedals(accelerator, brake);
        if (_sys->readGamepad(_pad)) {
            options.joystick = _pad.name.empty() ? (_pad.wheel ? "Wheel" : "Gamepad") : _pad.name;
            options.joystickWheel = _pad.wheel;
            options.forceFeedback = _pad.forceFeedback && _forceFeedback;
            _padOffered = true;
            _primaryConnected = true;
            _primaryWheel = _pad.wheel;
            _primaryForceFeedback = _pad.forceFeedback;
            _primaryInstance = _pad.deviceInstance;
            // NFS III: player 2's, if the launcher gives one, as the second
            // (the game numbers its joysticks as they're enumerated, 0x436980).
            GamepadState second;
            if (_program == "nfs3.exe" && _sys->readGamepad(1, second) &&
                second.deviceInstance != _pad.deviceInstance) {
                options.joystick2 = second.name.empty() ? (second.wheel ? "Wheel 2" : "Gamepad 2") : second.name;
                options.joystick2Wheel = second.wheel;
                _second.pad.wheel = second.wheel;
                _second.offered = true;
            }
        }
    }
    _host = std::make_unique<GameHost>(_folders, options);
    _host->log = [this](const std::string &line) { say(line); };
    _host->onFrame = [this](const Surface &frame) {
        std::lock_guard<std::mutex> lock(_mutex);
        _frame = frame;
        if (_fillMovies)
            fillMovieLines(_frame);
        if (!_gpu) {
            ++_statGameFrames;
            _statInstructions = _host->cpu().executed();
            _statOwn = _host->thrash().lastOwn;
            _statTimer = _host->thrash().lastTimer;
        }
        _newFrame = true;
        _thrashLatest = false;
        if (_gpu && _compareFolder.empty()) { // DirectDraw's picture (in GPU mode, the only frames here)
            _primary = _frame;
            _primaryShown = true;
        }
    };
    _host->onThrashFrame = [this](nfs3::ThrashFrame &&frame) {
        std::lock_guard<std::mutex> lock(_mutex);
        // A flip copies its rectangle to the screen, leaving the rest: what
        // DirectDraw drew stays outside it until a flip covers everything.
        if (_primaryShown) {
            const int x0 = std::max(frame.flip[0], 0);
            const int y0 = std::max(frame.flip[1], 0);
            const int x1 = std::min(frame.flip[2], _primary.w);
            const int y1 = std::min(frame.flip[3], _primary.h);
            if (x0 <= 0 && y0 <= 0 && x1 >= _primary.w && y1 >= _primary.h)
                _primaryShown = false;
            else
                for (int y = y0; y < y1; ++y)
                    for (int x = x0; x < x1; ++x)
                        _primary.row(y)[x * 4 + 3] = 0;
        }
        ++_statGameFrames;
        _statInstructions = _host->cpu().executed();
        _statOwn = _host->thrash().lastOwn;
        _statTimer = _host->thrash().lastTimer;
        Pending p{std::move(frame), nullptr};
        if (!_compareFolder.empty())
            p.software = std::make_shared<const Surface>(_frame); // drawn at the same flip, just before
        _pending.push_back(std::move(p));
        // Too much waiting (the page not shown, say): the oldest dropped,
        // its texture changes kept for the frame after. Counted in vertices,
        // not frames: a loading screen sends dozens of small ones that each
        // add to the last, and those are all wanted.
        size_t queued = 0;
        for (const Pending &q : _pending)
            queued += q.frame.vertices.size();
        while (_pending.size() > 1 && queued > kMaxQueuedVertices) {
            queued -= _pending.front().frame.vertices.size();
            Pending &next = _pending[1];
            if (!next.frame.resetTextures) {
                next.frame.resetTextures = _pending.front().frame.resetTextures;
                auto &older = _pending.front().frame.textures;
                next.frame.textures.insert(next.frame.textures.begin(), std::make_move_iterator(older.begin()),
                                           std::make_move_iterator(older.end()));
            }
            _pending.pop_front();
            ++_statDropped;
        }
        _thrashLatest = true;
    };
    if (Error err = _host->load()) {
        _result = "Couldn't start the game: " + err.message;
        _host.reset();
        return;
    }
    if (_mixer)
        _sound = _mixer->playOutput(_host->soundStream(), audio::SoundType::kEffects);
    _running = true;
    _thread = std::thread([this] {
        uint32_t exitCode = 0;
        const Error err = _host->run(exitCode);
        std::lock_guard<std::mutex> lock(_mutex);
        _result =
            err ? "The game stopped: " + err.message : "The game ended (exit code " + std::to_string(exitCode) + ")";
        _exited = !err; // the player left it: back to the launcher
        _running = false;
    });
}

Error PlayPage::failure() const {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_running || _exited || _result.empty())
        return Error::success();
    return Error::fail(_result);
}

void PlayPage::handleEvent(const Event &ev) {
    if (ev.type == EventType::kFocusLost) {
        _inputFocused = false;
        releaseInput();
        return;
    }
    if (ev.type == EventType::kFocusGained) {
        _inputFocused = true;
        releaseInput();
        return;
    }
    if (!_host || !_running || !_inputFocused)
        return;
    _drivingInput.event(ev);
    _keyActions.input().event(ev);
    switch (ev.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        if (ev.repeat)
            return;
        const bool down = ev.type == EventType::kKeyDown;
        std::optional<std::vector<int>> translated;
        if (_keyTranslation.active())
            translated = down ? _keyTranslation.press(ev.key, nfs3::keyScan(ev.key)) : _keyTranslation.release(ev.key);
        if (translated) {
            for (const int scan : *translated) {
                const auto sent = nfs2se() ? nfs2se::scanKeyName(uint8_t(scan)) : nfs3::scanKeyName(uint8_t(scan));
                if (down)
                    _heldKeys.insert(sent);
                else
                    _heldKeys.erase(sent);
                _host->queueKey(sent, down);
            }
            break;
        }
        const std::string name = keyName(ev.key);
        if (!name.empty()) {
            if (ev.type == EventType::kKeyDown)
                _heldKeys.insert(name);
            else
                _heldKeys.erase(name);
            _host->queueKey(name, ev.type == EventType::kKeyDown);
        }
        break;
    }
    case EventType::kTextInput:
        _host->queueText(ev.text);
        break;
    case EventType::kMouseMove: {
        // DirectInput's mouse moves by how far it went, as the mouse does
        // here: the window holds it (System::setRelativeMouse), the game
        // drawing its own pointer. Fractions are kept for the next move.
        _mouseLeftX += ev.moveX;
        _mouseLeftY += ev.moveY;
        const int dx = int(_mouseLeftX);
        const int dy = int(_mouseLeftY);
        _mouseLeftX -= float(dx);
        _mouseLeftY -= float(dy);
        if (dx || dy)
            _host->queueMouseMove(dx, dy);
        break;
    }
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        if (ev.button == MouseButton::kLeft) {
            _leftMouseHeld = ev.type == EventType::kMouseDown;
            _host->queueMouseButton(_leftMouseHeld);
        }
        break;
    default:
        break;
    }
}

void PlayPage::pollGamepad() {
    if (!_padOffered || !_sys || !_host || !_running)
        return;
    GamepadState primary;
    const bool connected = _sys->readGamepad(primary);
    if (connected != _primaryConnected || primary.deviceInstance != _primaryInstance ||
        primary.forceFeedback != _primaryForceFeedback || !primary.inputReady) {
        _primaryConnected = connected;
        _primaryInstance = primary.deviceInstance;
        _primaryForceFeedback = connected && primary.forceFeedback;
        _inputArmed = false;
        _gearSelector.reset();
        _acceptedGear = {};
        stopForces();
    }
    _keyActions.input().controller(0, connected && _inputFocused ? &primary : nullptr);
    const GamepadState state = mappedController(primary, connected);
    _drivingInput.beginFrame();
    auto same = [](const GamepadState &a, const GamepadState &b) {
        return a.buttons == b.buttons && a.virtualButtons == b.virtualButtons && a.wheel == b.wheel &&
               std::equal(a.axes, a.axes + 6, b.axes);
    };
    if (!same(state, _pad)) {
        _pad = state;
        _host->setJoystick(state);
    }
    if (!_second.offered)
        return;
    GamepadState sample;
    const bool secondConnected = _sys->readGamepad(1, sample);
    _keyActions.input().controller(1, secondConnected && _inputFocused ? &sample : nullptr);
    GamepadState second = mappedSecond(sample, secondConnected);
    second.wheel = _second.pad.wheel;
    _second.input.beginFrame();
    if (!same(second, _second.pad)) {
        _second.pad = second;
        _host->setJoystick(second, 0, true);
    }
}

// The keys come from config.dat, which the game rewrites (readNativeKeys).
void PlayPage::pollKeyActions() {
    if (_keyActions.empty() || !_host || !_running)
        return;
    for (const auto &[scan, down] : _keyActions.update(_nativeKeys, _inputFocused))
        _host->queueKey(nfs2se() ? nfs2se::scanKeyName(scan) : nfs3::scanKeyName(scan), down);
}

bool PlayPage::tick(uint64_t nowMs) {
    // The game writes its keys at a race's start and as it exits.
    if (_keyTranslation.active() && nowMs - _nativeKeysReadMs >= 1000) {
        _nativeKeysReadMs = nowMs;
        readNativeKeys();
    }
    pollGamepad();
    pollKeyActions();
    passForces();
    reportSpeed(nowMs);
    std::lock_guard<std::mutex> lock(_mutex);
    // Until the first frame, the log shows how start-up is going.
    return _newFrame || _frame.pixels.empty() || !_running;
}

void PlayPage::draw(Surface &screen) {
    std::lock_guard<std::mutex> lock(_mutex);
    _newFrame = false;
    if (!_frame.pixels.empty() && _running) {
        // The game's frames are the screen's size (640x480): copied as they are.
        for (int y = 0; y < std::min(screen.h, _frame.h); ++y)
            std::memcpy(screen.row(y), _frame.row(y), size_t(std::min(screen.w, _frame.w)) * 4);
        return;
    }
    drawStatus(screen);
}

void PlayPage::drawStatus(Surface &screen) {
    clear(screen);
    text(screen, kMargin, 8, "Need for Speed III", kTitleColor);
    text(screen, kMargin, screen.h - font::kLineHeight - 4, _keysLine, kLabelColor);
    int y = 8 + font::kLineHeight * 2;
    if (!_result.empty()) {
        text(screen, kMargin, y, _result, kWarnColor);
        y += font::kLineHeight * 2;
    } else {
        text(screen, kMargin, y, "Starting " + _program + "...", kTextColor);
        y += font::kLineHeight * 2;
    }
    for (const std::string &line : _lines) {
        text(screen, kMargin, y, line, kLabelColor);
        y += font::kLineHeight;
    }
}

void PlayPage::drawNotice(Surface &screen, const std::string &line) const {
    // Wrapped by words to the screen, on a band of its own at the top.
    const std::vector<std::string> lines =
        font::wrapWords(line, size_t((std::max)(1, (screen.w - 2 * kMargin) / font::kAdvance)));
    fill(screen, 0, 0, screen.w, int(lines.size()) * font::kLineHeight + 8, kBackground);
    for (size_t i = 0; i < lines.size(); ++i)
        text(screen, kMargin, 4 + int(i) * font::kLineHeight, lines[i], kWarnColor);
}

void PlayPage::reportSpeed(uint64_t nowMs) {
    // Every 5 seconds, on the console: how fast the game runs and how much
    // of it is shown, for telling a slow interpreter from frames lost on
    // the way to the screen.
    if (!_statFrom) {
        _statFrom = nowMs;
        return;
    }
    if (nowMs - _statFrom < 5000 || !_running)
        return;
    const double seconds = double(nowMs - _statFrom) / 1000.0;
    const uint64_t instructions = _statInstructions;
    const uint64_t own = _statOwn;
    const uint64_t timer = _statTimer;
    const uint64_t frames = _statGameFrames;
    const uint64_t run = instructions - _statLastInstructions;
    // Where the instructions went: the game's main thread, its timer
    // thread, and the rest (its other threads).
    const uint64_t ownRun = own - std::min(own, _statLastOwn);
    const uint64_t timerRun = timer - std::min(timer, _statLastTimer);
    auto share = [run](uint64_t n) { return run ? 100.0 * double(n) / double(run) : 0.0; };
    if (!drawsThrash()) {
        // Its frames are DirectDraw's: each update of the screen, which a
        // frame may take several of (NFS II SE copies a race's in strips).
        std::printf("Play: the screen updated %.1f times a second at %.1f million instructions a second\n",
                    double(frames) / seconds, double(run) / seconds / 1e6);
    } else {
        std::printf("Play: the game made %.1f frames a second at %.1f million instructions a second (%.2f million a "
                    "frame: main thread %.0f%%, timer %.0f%%, others %.0f%%); %s drew %.1f a second (%.1f not needed, "
                    "%.1f dropped), shown %.1f times a second\n",
                    double(frames) / seconds, double(run) / seconds / 1e6,
                    frames ? double(run) / double(frames) / 1e6 : 0.0, share(ownRun), share(timerRun),
                    share(run - std::min(run, ownRun + timerRun)), _gpu ? "the GPU" : "software",
                    double(_statDrawn) / seconds, double(_statSkipped) / seconds, double(_statDropped) / seconds,
                    double(_statShown) / seconds);
    }
    std::fflush(stdout);
    _statFrom = nowMs;
    _statLastInstructions = instructions;
    _statLastOwn = own;
    _statLastTimer = timer;
    _statGameFrames = _statDropped = 0;
    _statDrawn = _statSkipped = _statShown = 0;
}

void PlayPage::update(uint64_t nowMs) {
    pollGamepad();
    pollKeyActions();
    passForces();
    reportSpeed(nowMs);
    std::deque<Pending> frames;
    Surface overlay;
    bool thrash = false;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        frames.swap(_pending);
        thrash = _thrashLatest && _running;
        if (thrash && _primaryShown)
            overlay = _primary;
        if (!thrash) {
            // A DirectDraw frame (a movie's) or, before the first and after
            // the game ends, how it's going: shown over the last frame.
            if (!_frame.pixels.empty() && _running) {
                overlay = _frame;
            } else {
                overlay.create(640, 480, PixelFormat::kRGBA32);
                drawStatus(overlay);
            }
        }
        _newFrame = false;
        if (_noticeNew) {
            _noticeNew = false;
            _noticeUntil = nowMs + kNoticeMs;
        }
        if (nowMs < _noticeUntil) {
            if (overlay.pixels.empty())
                overlay.create(640, 480, PixelFormat::kRGBA32); // clear: the game's picture shows through
            drawNotice(overlay, _notice);
        }
    }
    const Surface *over = overlay.pixels.empty() ? nullptr : &overlay;
    // Nothing new: what was drawn shown again (drawing a frame twice would
    // blend its translucent parts twice).
    if (frames.empty() || !thrash) {
        for (const Pending &p : frames)
            _gpuDraw.updateTextures(p.frame);
        _gpuDraw.draw(nfs3::ThrashFrame{}, over);
        return;
    }
    // A frame of many vertices draws the whole screen (a menu's, a race's):
    // those before the last of them needn't be drawn, only their textures
    // taken. The small ones after it may add to it (a loading screen's
    // progress bar), so they are.
    size_t from = 0;
    for (size_t i = 0; i < frames.size(); ++i)
        if (frames[i].frame.vertices.size() >= kWholeFrameVertices)
            from = i;
    for (size_t i = 0; i < from; ++i)
        _gpuDraw.updateTextures(frames[i].frame);
    frames.erase(frames.begin(), frames.begin() + std::ptrdiff_t(from));
    _statSkipped += from;
    _statDrawn += frames.size();
    ++_statShown;
    std::vector<const nfs3::ThrashFrame *> list;
    bool compare = false;
    for (const Pending &p : frames) {
        list.push_back(&p.frame);
        compare = compare || (!_compareFolder.empty() && p.software && ++_newFrames % 60 == 0);
    }
    if (compare)
        _gpuDraw.captureNext();
    _gpuDraw.draw(list, over);
    std::vector<uint8_t> rgba;
    const Pending &last = frames.back();
    if (compare && last.software && _gpuDraw.capture(rgba)) {
        std::error_code ec;
        std::filesystem::create_directories(_compareFolder, ec);
        auto write = [](const std::filesystem::path &path, int w, int h, const std::vector<uint8_t> &pixels) {
            image::Image img;
            img.w = w;
            img.h = h;
            img.rgba = pixels;
            const std::vector<uint8_t> tga = image::encodeTga(img);
            if (std::FILE *f = std::fopen(path.string().c_str(), "wb")) {
                std::fwrite(tga.data(), 1, tga.size(), f);
                std::fclose(f);
            }
        };
        char name[32];
        std::snprintf(name, sizeof name, "%04d", _compared++);
        write(_compareFolder / (std::string("gpu") + name + ".tga"), last.frame.width, last.frame.height, rgba);
        write(_compareFolder / (std::string("cpu") + name + ".tga"), last.software->w, last.software->h,
              last.software->pixels);
    }
}

std::unique_ptr<PlayPage> makePlayPage(const GameFolders &folders, const std::filesystem::path &saveFolder,
                                       audio::Mixer *mixer, const std::map<std::string, std::string> &settings,
                                       const std::filesystem::path &program) {
    auto setting = [&](const char *key) {
        auto it = settings.find(key);
        return it == settings.end() ? std::string() : it->second;
    };
    const std::string scale = setting("renderscale");
    auto play = std::make_unique<PlayPage>(
        folders, saveFolder, mixer, scale.empty() ? 2 : std::atoi(scale.c_str()), setting("texturefilter") != "point",
        setting("joystick") != "off", setting("forcefeedback") != "off", setting("wheelpedals"),
        setting("network") != "off", setting("movielines") != "keep", setting("serial"), setting("modem"),
        setting("renderer") == "glide", setting("renderer") == "direct3d", setting("glide") == "software",
        setting("glidedll"), setting("glideboard"));
    play->setPositionalUpdates(setting("positionalupdates") == "on");
    play->setBroadcast(setting("broadcast"));
    if (!program.empty()) {
        // By its name in lower case (the CD's is NFS2SEA.EXE); from where
        // it is unless that's the install.
        std::string name = program.filename().string();
        for (char &ch : name)
            ch = char(std::tolower(static_cast<unsigned char>(ch)));
        play->setProgram(name, program.parent_path() == folders.install ? std::filesystem::path() : program);
    }
    // After the program: its keys are its game's.
    play->configureInput(settings);
    return play;
}

} // namespace reluva::nfs
