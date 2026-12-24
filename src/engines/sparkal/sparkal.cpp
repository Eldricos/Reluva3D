// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine: its MetaEngine (its name, recognising and importing
// its games, making an Engine to run one) and its Engine, which plays the
// game's own program in the x86 emulator (host/player.h).

#include "audio/mixer.h"
#include "common/settings.h"
#include "common/stream.h"
#include "engines/engine.h"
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
        GamepadState pad;
        auto pollPads = [&] {
            for (int i = 0; i < x86::Joysticks::kConnectable; ++i)
                player.gamepad(i, joystick && _sys.readGamepad(i, pad) ? &pad : nullptr);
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
                    player.input(ev);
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

private:
    static constexpr int kHelpWidth = 640;
    static constexpr int kHelpHeight = 480;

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
        caps.fpsRestriction = "The game times itself by the clock and draws on its own thread; Reluva shows at "
                              "most 60 of its frames a second.";
        return caps;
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
