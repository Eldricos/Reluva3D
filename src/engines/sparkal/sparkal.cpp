// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine: its MetaEngine (its name, recognising and importing
// its games, making an Engine to run one) and its Engine, which plays the
// game's own program in the x86 emulator (host/player.h).

#include "audio/mixer.h"
#include "common/config.h"
#include "common/native_action_keys.h"
#include "common/native_binding_sync.h"
#include "common/native_key_translation.h"
#include "common/settings.h"
#include "common/stream.h"
#include "engines/engine.h"
#include "engines/sparkal/controls.h"
#include "engines/sparkal/detection.h"
#include "engines/sparkal/file_chooser.h"
#include "engines/sparkal/host/player.h"
#include "graphics/cursor.h"
#include "graphics/help_viewer.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::sparkal {

namespace {

/**
 * The game running: Streets.exe on a thread of its own (host/player.h),
 * its frames shown in the window and the player's input passed on, until
 * it ends or the player leaves. What it writes goes to the target's save
 * folder.
 */
class SparkalEngine : public Engine {
public:
    SparkalEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // The Controls page's keys, kept in step with input.cfg if the
        // target opts in: as play starts, then once it's over.
        auto settings = _target.settings;
        bool blocked = false;
        synchronizeKeys(true, blocked, settings);
        std::map<std::string, std::vector<std::string>> keyboard;
        for (const GameCommand &command : gameCommands())
            if (const auto it = settings.find("binding.keyboard." + std::string(command.id)); it != settings.end())
                keyboard[command.id] = input::bindings(it->second);
        _keys.configure(std::move(keyboard));
        _actionKeys.configure(keyboardActions(), settings);
        if (_keys.active() || _actionKeys.active())
            readNativeKeys();
        const Error err = play();
        if (!err)
            synchronizeKeys(false, blocked, settings);
        return err;
    }

private:
    static constexpr int kHelpWidth = 640;
    static constexpr int kHelpHeight = 480;

    // Entering, the keys both sides then hold leave `settings`: they're the game's.
    void synchronizeKeys(bool entering, bool &blocked, std::map<std::string, std::string> &settings) const {
        if (blocked || !_target.bindingConfig || _target.savePath.empty() ||
            _target.bindingConfig->get(_target.target, "native_binding_sync") != "1")
            return;
        const auto actions = pageActions();
        Config &config = *_target.bindingConfig;
        input::ConfigBindingAdapter launcher(config, _target.target, actions);
        InputConfigBindingAdapter native(_target.savePath, _target.path);
        native.preferOrder(launcher.readBindings());
        if (!input::synchronizeNativeBindings(config, _target.target, actions, native, entering, blocked) || !entering)
            return;
        settings = config.settingsFor(_target.target);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
    }

    // The game's keys as it last wrote them, for the launcher's keys moved
    // onto them.
    void readNativeKeys() {
        auto keys = commandKeys(readGameRecords(_target.savePath, _target.path));
        _actionKeys.setNative(keys);
        _keys.setNative(std::move(keys));
    }

    // A key, through the launcher's keys moved onto the game's; in the
    // menus only a key let go of, so their arrows and Enter are the game's.
    void passKey(Player &player, const Event &ev, bool gameplay) {
        const bool down = ev.type == EventType::kKeyDown;
        if (ev.repeat && _keys.holds(ev.key))
            return;
        std::optional<std::vector<int>> translated;
        if (_keys.active() && (gameplay || !down))
            translated = down ? _keys.press(ev.key, keyVirtualKey(ev.key)) : _keys.release(ev.key);
        if (!translated) {
            player.input(ev);
            return;
        }
        for (const int vk : *translated) {
            Event sent = ev;
            sent.key = virtualKeyKey(vk);
            if (sent.key)
                player.input(sent);
        }
    }

    Error play() {
        // Without an audio device the game still has its sound card, unheard.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        // renderer=3dfx: a Voodoo Graphics board for the game to find, its
        // drives drawn by the Glide stand-in; renderer=opengl: its OpenGL
        // renderer, on the OpenGL stand-in.
        const auto rendererSetting = _target.settings.find("renderer");
        const std::string rendererName = rendererSetting != _target.settings.end() ? rendererSetting->second : "";
        const Renderer renderer = rendererName == "3dfx"     ? Renderer::kGlide
                                  : rendererName == "opengl" ? Renderer::kOpenGl
                                                             : Renderer::kSoftware;
        // glide=software: the 3dfx renderer's pixels drawn in software even
        // where there's a GPU, as NFS's setting of the name.
        const auto glideSetting = _target.settings.find("glide");
        const bool glideOnGpu = glideSetting == _target.settings.end() || glideSetting->second != "software";
        Player player(_target.path, _target.savePath, audioOut ? &mixer : nullptr, renderer, network(), glideOnGpu);
        const auto joystickSetting = _target.settings.find("joystick");
        const bool joystick = joystickSetting == _target.settings.end() || joystickSetting->second != "off";
        // The game's key for a keyboard command bound to a mouse or
        // controller input.
        const input::NativeActionKeys::Send press = [&player](int vk, bool down) {
            Event key;
            key.type = down ? EventType::kKeyDown : EventType::kKeyUp;
            key.key = virtualKeyKey(vk);
            if (key.key)
                player.input(key);
        };
        GamepadState pad;
        auto pollPads = [&] {
            for (int i = 0; i < x86::Joysticks::kConnectable; ++i) {
                const bool connected = joystick && _sys.readGamepad(i, pad);
                if (_actionKeys.active()) {
                    _actionKeys.controller(i, connected ? &pad : nullptr);
                    // A controller's input bound to a command isn't the game's joystick's too.
                    if (connected)
                        input::maskReservedController(pad, _actionKeys.reserved(), {}, 0x3f, ~0u, i);
                }
                player.gamepad(i, connected ? &pad : nullptr);
            }
            if (_actionKeys.active())
                _actionKeys.update(press);
        };
        pollPads();
        int width = 640;
        int height = 480;
        if (Error err = _sys.initGraphics(width, height, PixelFormat::kRGBA32))
            return err;
        _screen.create(width, height, PixelFormat::kRGBA32);
        player.start();
        // The launcher's pause, for focus lost or the Pause key, holds the
        // game's program; refused in a network session. Cleared before the
        // player goes.
        _sys.setPauseHandshake([&player](bool hold) { return player.suspend(hold); });
        _sys.setFocusPauseAllowed(true);
        struct PauseStop {
            System &sys;
            ~PauseStop() {
                sys.setFocusPauseAllowed(false);
                sys.setPauseHandshake({});
            }
        } pauseStop{_sys};
        _sys.updateScreen(_screen); // black while it starts
        _sys.setWindowTitle("Reluva - " + _target.description);
        // The game's pointer, its own arrow (cursor 104), which Windows
        // drew over its frames: here in place of the system's, shown while
        // the game shows it. The system's over Reluva's file box and help,
        // which stand for Windows' own.
        bool pointer = true;
        bool driving = false;
        _sys.setMouseCursorVisible(true);
        uint64_t pictureChanges = 0;
        bool pictureShown = false; // the game's, not the system's
        std::vector<uint32_t> pixels;
        // The game's Open and Save dialogs, Reluva's over its last frame.
        std::optional<FileChooser> chooser;
        Surface shown;
        // The game's help (F1), over the game, which waits while it's open.
        HelpViewer help;
        std::filesystem::path helpLoaded;
        bool helpText = false;
        auto showHelp = [&] {
            if (helpText != help.wantsTextInput()) {
                helpText = help.wantsTextInput();
                _sys.setTextInput(helpText);
            }
            Surface over;
            over.create(kHelpWidth, kHelpHeight, PixelFormat::kRGBA32);
            help.draw(over);
            _sys.updateScreen(over);
        };
        std::optional<std::chrono::steady_clock::time_point> askedToClose;
        while (true) {
            if (!chooser)
                if (auto d = player.fileDialog()) {
                    chooser.emplace(dialogHeading(*d), d->files, d->save, d->name);
                    shown = _screen;
                    _sys.setTextInput(d->save);
                }
            if (!help.isOpen())
                if (auto file = player.helpFile()) {
                    if (Error err = loadHelp(help, *file, helpLoaded)) {
                        std::fprintf(stderr, "%s\n", err.message.c_str());
                        player.helpClosed();
                    } else {
                        // The viewer is drawn at 640 x 480; the game's next
                        // frame sets the screen back to its own size.
                        if (width != kHelpWidth || height != kHelpHeight) {
                            width = kHelpWidth;
                            height = kHelpHeight;
                            if (Error err = _sys.initGraphics(width, height, PixelFormat::kRGBA32))
                                return err;
                            _screen.create(width, height, PixelFormat::kRGBA32);
                        }
                        help.open();
                        _sys.setMouseCursorVisible(true);
                        pointer = true;
                        showHelp();
                    }
                }
            if (const bool shown = player.pointerShown(); shown != pointer && !help.isOpen()) {
                pointer = shown;
                _sys.setMouseCursorVisible(pointer);
            }
            // The launcher's bindings are for driving; the menus have the keys as they are.
            if (const bool now = player.driving(); now != driving) {
                driving = now;
                _actionKeys.setGameplay(driving, press);
            }
            {
                uint64_t changes = 0;
                Cursor picture = player.pointerPicture(changes);
                const bool own = !chooser && !help.isOpen() && !picture.empty();
                if (own != pictureShown || (own && changes != pictureChanges)) {
                    _sys.setMouseCursor(own ? &picture : nullptr);
                    pictureShown = own;
                }
                pictureChanges = changes;
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                // The window closed: the game's window procedure takes it as
                // a wish to quit (0x55428e), the game asks, and if so saves
                // its settings. Reluva asks instead while a file dialog or
                // the help is open, or if the game hasn't ended 10 seconds
                // after.
                if (ev.type == EventType::kQuit && !chooser && !help.isOpen() &&
                    (!askedToClose || std::chrono::steady_clock::now() - *askedToClose > std::chrono::seconds(10))) {
                    player.askToClose();
                    askedToClose = std::chrono::steady_clock::now();
                    continue;
                }
                const bool leaving = ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher;
                if (leaving && confirmQuit(ev.type == EventType::kReturnToLauncher))
                    return Error::success();
                if (leaving)
                    continue;
                if (help.isOpen()) {
                    // Keys and buttons let go of reach the game still, so
                    // none is held when it goes on.
                    if (ev.type == EventType::kKeyUp || ev.type == EventType::kMouseUp)
                        player.input(ev);
                    help.handle(ev);
                    if (help.isOpen()) {
                        if (ev.type != EventType::kMouseMove)
                            showHelp();
                    } else {
                        if (helpText)
                            _sys.setTextInput(false);
                        helpText = false;
                        player.helpClosed();
                        _sys.updateScreen(_screen);
                    }
                } else if (chooser) {
                    chooser->input(ev);
                } else {
                    _actionKeys.event(ev, press);
                    if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp)
                        passKey(player, ev, driving);
                    else if (!_actionKeys.withhold(ev))
                        player.input(ev);
                }
            }
            // The game writes input.cfg as its Controls page's OK is pressed.
            if (_keys.active() || _actionKeys.active()) {
                const auto now = std::chrono::steady_clock::now();
                if (now - _keysRead >= std::chrono::seconds(1)) {
                    _keysRead = now;
                    readNativeKeys();
                }
            }
            if (chooser) {
                if (chooser->open()) {
                    Surface over = shown;
                    chooser->draw(over);
                    _sys.updateScreen(over);
                } else {
                    player.answerFileDialog(chooser->answer());
                    chooser.reset();
                    _sys.setTextInput(false);
                }
            }
            pollPads();
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h) && w > 0 && h > 0) {
                if (w != width || h != height) {
                    width = w;
                    height = h;
                    if (Error err = _sys.initGraphics(width, height, PixelFormat::kRGBA32))
                        return err;
                    _screen.create(width, height, PixelFormat::kRGBA32);
                }
                // 0xAARRGGBB to R, G, B, A in memory
                for (int y = 0; y < h; ++y) {
                    uint8_t *row = _screen.row(y);
                    for (int x = 0; x < w; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * size_t(w) + size_t(x)];
                        row[0] = uint8_t(v >> 16);
                        row[1] = uint8_t(v >> 8);
                        row[2] = uint8_t(v);
                        row[3] = 255;
                    }
                }
                if (!chooser && !help.isOpen())
                    _sys.updateScreen(_screen);
            }
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            bool ended = false;
            std::string error;
            if (player.finished(ended, error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            // The window's events looked at at least every 5 ms.
            player.waitForFrame(std::chrono::milliseconds(5));
        }
    }

    // The help file into `help`, unless it's the one already `loaded`: its
    // Contents (the topics, as there's no .CNT beside it), Index and Find.
    static Error loadHelp(HelpViewer &help, const std::filesystem::path &file, std::filesystem::path &loaded) {
        if (help.loaded() && file == loaded)
            return Error::success();
        std::vector<uint8_t> bytes;
        if (!readFile(file, bytes))
            return Error::fail("Couldn't read " + file.string());
        if (Error err = help.loadBrowser(std::move(bytes), "Streets of SimCity Help", {}))
            return Error::fail(file.string() + ": " + err.message);
        loaded = file;
        return Error::success();
    }

    // What the chooser says it's for: open or save, and in which folder.
    static std::string dialogHeading(const x86::Win32Process::FileDialog &d) {
        std::string folder = d.folder;
        while (!folder.empty() && folder.back() == '\\')
            folder.pop_back();
        folder = folder.substr(folder.find_last_of("\\:") + 1);
        return std::string(d.save ? "Save in " : "Open from ") + (folder.empty() ? d.folder : folder);
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): what the game hasn't saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. Anything since the game was last saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    // Network play over the machine's network: sessions looked for on the
    // local networks and on this machine, and at the host the joinaddress
    // setting names.
    x86::DirectPlay::Network network() {
        x86::DirectPlay::Network n;
        n.open = [this](uint16_t port) {
            std::unique_ptr<net::UdpSocket> socket;
            return _sys.openUdp(port, socket) ? nullptr : std::move(socket);
        };
        n.search.push_back(net::Address::broadcast(x86::kDirectPlayPort));
        for (uint32_t ip : _sys.broadcastAddresses())
            n.search.push_back({ip, x86::kDirectPlayPort});
        n.search.push_back({0x7f000001, x86::kDirectPlayPort});
        if (const auto join = _target.settings.find("joinaddress"); join != _target.settings.end()) {
            const auto [host, port] = net::splitHostPort(join->second, x86::kDirectPlayPort);
            uint32_t ip = 0;
            if (!host.empty() && _sys.resolveHost(host, ip))
                n.search.push_back({ip, port});
        }
        return n;
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    input::NativeKeyTranslation _keys;
    input::NativeActionKeys _actionKeys;
    std::chrono::steady_clock::time_point _keysRead{};
};

/**
 * The engine as the launcher sees it: its name, recognising and
 * importing its games, and making a SparkalEngine to run one.
 */
class SparkalMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "sparkal"; }
    const char *name() const override { return "Sparkal (Maxis)"; }

    // SimCopter is on the same engine (docs/engines/sparkal/README.md).
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kStreetsId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    // An install alone can't be played: the game reads its models and
    // movies from the CD (systems/game-files.md).
    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kStreetsId ? missingCd(dir) : std::string();
    }

    // The program's own icon: an import, like the installer, puts it at the top.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kStreetsId ? std::vector<std::string>{"Streets.exe"} : std::vector<std::string>{};
    }

    // The language comes from detection; only 1.0 is known by its files.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kStreetsId)
            return {};
        return {"Streets of SimCity", "", knownRelease(dir) ? "1.0" : "", ""};
    }

    // The CD's readme, copied beside the program, and the help, which the
    // game opens itself (systems/game-files.md, systems/driving.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kStreetsId)
            return {};
        return {{"ReadMe.txt", "Readme", ""}, {"help/ENGLISH/STREETS.HLP", "Help File", "F1 in the game"}};
    }

    // Its own program runs in the emulator, on a thread of its own, with
    // its own careers and clock (systems/hosting.md).
    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kStreetsId)
            return caps;
        caps.resumeRestriction = "The game keeps its own careers (games\\careers) and loads them from its own "
                                 "menu; it can't be started into one.";
        // Pause/Break holds the game's program, but not in a network session,
        // where the others would wait on it (Player::suspend).
        caps.manualPause = true;
        // Its Controls page's keys are input.cfg's (controls.h); its
        // joystick settings and fixed keys aren't synced.
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kSynced;
        caps.fpsRestriction = "The game times itself by the clock and draws on its own thread; Reluva shows at "
                              "most 60 of its frames a second.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kStreetsId ? keyboardActions() : std::vector<InputAction>{};
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const std::vector<GamePart> parts = findGameParts(source);
        if (parts.empty())
            return {};
        ImportPlan plan;
        plan.game = DetectedGame{id(), kStreetsId, "Streets of SimCity", "en", "windows"};
        for (const GamePart &part : parts)
            addPartToImport(plan, part);
        noteImport(plan);
        plan.addPatchLabel.clear(); // no patch for it is known yet
        plan.addFolderLabel = "Add CD or Installed Game...";
        plan.addFolderTooltip = "Copy the game's CD too (or a copy of it), or the game as its installer left it";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        const std::vector<GamePart> parts = findGameParts(file);
        if (parts.empty()) {
            message = "not Streets of SimCity's CD, nor the game as its installer left it";
            return false;
        }
        const size_t before = plan.files.size();
        for (const GamePart &part : parts)
            addPartToImport(plan, part);
        if (plan.files.size() == before) {
            message = "its files are being copied already";
            return false;
        }
        noteImport(plan);
        return true;
    }

    // The settings the launcher shows for the game; the first choice is the default.
    std::vector<GameOption> engineOptions() const override {
        GameOption joystick;
        joystick.key = "joystick";
        joystick.label = "Game Controller";
        joystick.tooltip = "Connected controllers offered to the game as its joysticks.";
        joystick.choices = {{"on", "Offered to the Game"}, {"off", "Left Out"}};
        GameOption renderer;
        renderer.key = "renderer";
        renderer.label = "Renderer";
        renderer.tooltip = "The game's own software renderer; its 3dfx one on a Voodoo Graphics board, drawn by "
                           "Reluva's Glide stand-in; or its OpenGL one, drawn by Reluva's OpenGL stand-in, "
                           "without fog and with the dashboard's map blank, as the game's OpenGL code draws. "
                           "Both are slower here. The menus are drawn in software whichever is chosen.";
        renderer.choices = {{"software", "Software"}, {"3dfx", "3dfx (Glide)"}, {"opengl", "OpenGL"}};
        GameOption glide;
        glide.key = "glide";
        glide.label = "3dfx Drawn";
        glide.tooltip = "With the 3dfx renderer: the Glide stand-in's pixels drawn on the GPU where there's one "
                        "that can, else on the processor; or always on the processor.";
        glide.choices = {{"gpu", "On the GPU"}, {"software", "On the Processor"}};
        GameOption join;
        join.key = "joinaddress";
        join.label = "Join Address";
        join.tooltip = "For Join Game, a host beyond this network: its address, as host or host:port. Hosts "
                       "on this network and on this computer are found without it.";
        join.text = true;
        return {joystick, renderer, glide, join};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SparkalEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::sparkal

namespace reluva {

const MetaEngine &sparkalMetaEngine() {
    static const sparkal::SparkalMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
