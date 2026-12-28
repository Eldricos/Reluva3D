// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sith: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine, which plays the retail
// program (JK.EXE, JKM.EXE) in the x86 emulator (host/player.h).

#include "audio/mixer.h"
#include "common/content_patch.h"
#include "common/content_script.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/content_network.h"
#include "common/verify.h"
#include "common/input_actions.h"
#include "common/native_binding_sync.h"
#include "common/native_key_translation.h"
#include "engines/sith/controls.h"
#include "engines/engine.h"
#include "engines/sith/content.h"
#include "engines/sith/folders.h"
#include "engines/sith/formats/gob.h"
#include "engines/sith/games.h"
#include "engines/sith/host/player.h"
#include "engines/sith/action_keys.h"
#include "engines/sith/virtual_joystick_mapping.h"
#include "engines/sith/import.h"
#include "engines/sith/render/scene_gpu.h"
#include "engines/sith/translation.h"
#include "graphics/font.h"
#include "graphics/gfx3d.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::sith {

namespace {

// The *same files* option, a list: as engineOptions shows it and network reads it.
GameOption sameFilesOption() {
    GameOption o;
    o.key = kSameFilesOption;
    o.label = "Network Play: Only Players with the Same Files";
    o.tooltip = "Players with other mods, another order of them or another release of the game are "
                "told of; with this on, they're turned away. Only copies of Reluva can tell.";
    o.choices = {{"off", "Off"}, {"on", "On"}};
    return o;
}

/**
 * The game running: its program on a thread of its own, its frames shown in the
 * window and the player's input passed on, until it ends or the player
 * leaves. What it writes goes to the target's save folder.
 */
class SithEngine : public Engine {
public:
    SithEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // The game's keys, kept in step with the player's file if the
        // target opts in: as play starts, then once it's over.
        auto settings = _target.settings;
        bool blocked = false;
        synchronizeKeys(true, blocked, settings);
        std::map<std::string, std::vector<std::string>> keyboard;
        for (const auto &function : keyFunctions(_target.gameId))
            if (const auto it = settings.find("binding.keyboard." + std::string(function.id)); it != settings.end())
                keyboard[function.id] = input::bindings(it->second);
        _keys.configure(std::move(keyboard));
        _actionKeys.configure(keyboardActions(_target.gameId), settings);
        if (_keys.active() || _actionKeys.active())
            readNativeKeys();
        const Error err = play();
        if (!err)
            synchronizeKeys(false, blocked, settings);
        return err;
    }

private:
    // Entering, the keys both sides then hold leave `settings`: they're the game's.
    void synchronizeKeys(bool entering, bool &blocked, std::map<std::string, std::string> &settings) const {
        if (blocked || keyFunctions(_target.gameId).empty() || !_target.bindingConfig || _target.savePath.empty() ||
            _target.bindingConfig->get(_target.target, "native_binding_sync") != "1")
            return;
        const auto actions = keyboardActions(_target.gameId);
        Config &config = *_target.bindingConfig;
        input::ConfigBindingAdapter launcher(config, _target.target, actions);
        PlayerBindingAdapter native(_target.savePath, findFolders(_target.path, _target.settings).install,
                                    _target.gameId);
        native.preferOrder(launcher.readBindings());
        if (!input::synchronizeNativeBindings(config, _target.target, actions, native, entering, blocked,
                                              _target.savePath) ||
            !entering)
            return;
        settings = config.settingsFor(_target.target);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
    }

    // The player's keys as the game last wrote them, for the launcher's
    // keys moved onto them.
    void readNativeKeys() {
        std::ifstream in(playerFile(_target.savePath, findFolders(_target.path, _target.settings).install),
                         std::ios::binary);
        auto keys = readPlayerKeys(std::string(std::istreambuf_iterator<char>(in), {}), _target.gameId);
        _actionKeys.setNative(keys);
        _keys.setNative(std::move(keys));
    }

    // A key in play, through the launcher's keys moved onto the game's.
    void passKey(Player &player, const Event &ev, bool gameplay) {
        const bool down = ev.type == EventType::kKeyDown;
        if (ev.repeat && _keys.holds(ev.key))
            return;
        std::optional<std::vector<int>> translated;
        if (_keys.active() && (gameplay || !down))
            translated = down ? _keys.press(ev.key, keyScan(ev.key)) : _keys.release(ev.key);
        if (!translated) {
            player.input(ev);
            return;
        }
        for (const int scan : *translated) {
            Event sent = ev;
            sent.key = scanKey(scan);
            if (sent.key)
                player.input(sent);
        }
    }

    Error play() {
        // The retail executable runs independently of the frontend event pump.
        // Do not suspend only the frontend while its virtual machine continues.
        // Both are given back as they were for the launcher when play ends.
        struct WindowPolicy {
            System &sys;
            ~WindowPolicy() {
                sys.setFocusPauseAllowed(true);
                sys.setMouseConfinementAllowed(true);
            }
        } windowPolicy{_sys};
        _sys.setFocusPauseAllowed(false);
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
        // A mod profile's folders, over the install as drive C.
        GameFolders folders = findFolders(_target.path, _target.settings);
        std::vector<std::string> unmet;
        ContentFolderStart content;
        if (Error e = startContent(_target, content, &unmet))
            return e;
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        // A translation's tables, written where the profile keeps its own
        // (hidden from the game), read over the mods'. Without a profile's,
        // the tools name a pack.
        const auto pack = _target.settings.find("translation-pack");
        if (_target.content || pack != _target.settings.end()) {
            std::vector<std::string> told;
            const std::filesystem::path folder =
                (_target.savePath.empty() ? std::filesystem::temp_directory_path() / "reluva-sith"
                                          : _target.savePath / ".reluva-cache") /
                "translation";
            const std::filesystem::path packFolder = pack == _target.settings.end() ? "" : pack->second;
            if (Error e = translateFiles(_target.path, _target.content.get(), packFolder, folder, content.layers, &told,
                                         &folders.typedCodePage))
                return e;
            for (const std::string &line : told)
                log::warning("%s", line.c_str());
        }
        folders.layers = std::move(content.layers);
        folders.patches = std::move(content.patches);
        // What follows the program's name, as a shortcut on Windows would
        // give it: `commandline` (reluva.ini; -windowGUI...), and the level
        // select's -devMode.
        // With a translation, what's typed comes in its letters, by the
        // player's own keyboard layout (Win32Process::typed).
        struct TypingOff {
            System *system;
            ~TypingOff() {
                if (system)
                    system->setTextInput(false);
            }
        } typingOff{folders.typedCodePage ? &_sys : nullptr};
        if (typingOff.system)
            _sys.setTextInput(true);
        Player player(std::move(folders), _target.savePath, audioOut ? &mixer : nullptr, network(),
                      gameCommandLine(_target.settings));
        // The controllers, if they're offered: the game's two joysticks.
        const auto joystickSetting = _target.settings.find("joystick");
        const bool joystick = joystickSetting == _target.settings.end() || joystickSetting->second != "off";
        // A wheel's pedal axes where they aren't found ("accelerator,brake",
        // set in reluva.ini): wheelpedals the first's, wheel2pedals the second's.
        for (int i = 0; i < x86::Joysticks::kConnectable; ++i) {
            const auto pedals = _target.settings.find(i == 0 ? "wheelpedals" : "wheel2pedals");
            int accelerator = -1;
            int brake = -1;
            if (pedals != _target.settings.end() &&
                std::sscanf(pedals->second.c_str(), "%d,%d", &accelerator, &brake) == 2)
                _sys.setWheelPedals(i, accelerator, brake);
        }
        VirtualJoystickMapping mapping(_target.settings);
        // A controller's input bound to a Keyboard action isn't the game's joystick's too.
        mapping.reserve(_actionKeys.reserved());
        // The game's key for a Keyboard action bound to a mouse or controller input.
        const ActionKeys::Send press = [&](int scan, bool down) {
            Event key;
            key.type = down ? EventType::kKeyDown : EventType::kKeyUp;
            key.key = scanKey(scan);
            if (key.key)
                player.input(key);
        };
        auto pollPad = [&] {
            mapping.sample(_sys, player, joystick);
            if (!_actionKeys.active())
                return;
            for (int i = 0; i < 2; ++i) {
                GamepadState pad;
                const bool connected = joystick && _sys.readGamepad(i, pad);
                _actionKeys.controller(i, connected ? &pad : nullptr);
            }
            _actionKeys.update(press);
        };
        pollPad();
        // `drawing` gpu: the game's Direct3D scenes drawn on the GPU, its 2D
        // over them; in software, as the game's own, without a GPU.
        const auto drawing = _target.settings.find("drawing");
        const bool wantGpu = drawing != _target.settings.end() && drawing->second == "gpu";
        // `renderscale` (1 to 4): the GPU's picture this many times the
        // game's size.
        int scale = 2;
        if (const auto s = _target.settings.find("renderscale"); s != _target.settings.end())
            scale = std::clamp(std::atoi(s->second.c_str()), 1, 4);
        // `antialiasing` (off, 2 or 4): the GPU's samples a pixel, as many
        // of them as the device has.
        int samples = 4;
        if (const auto a = _target.settings.find("antialiasing"); a != _target.settings.end())
            samples = a->second == "off" ? 1 : std::clamp(std::atoi(a->second.c_str()), 1, 4);
        // `widescreen` (16:9, 16:10 or 21:9): the game played that wide at
        // its 480 lines, its view widened to fill it.
        int wide = 0;
        if (const auto w = _target.settings.find("widescreen"); w != _target.settings.end())
            wide = wideWidth(w->second);
        player.setWidescreen(wide);
        int width = wide ? wide : 640;
        int height = 480;
        // Where the game's frame is in the screen, a 4:3 one in widescreen.
        int frameX = 0;
        bool gpu = false;
        auto screen = [&] {
            _scenes.setRenderer(nullptr);
            gfx::Renderer3D *renderer = nullptr;
            if (wantGpu && !_sys.init3D(width * scale, height * scale, renderer) && renderer) {
                gpu = true;
                renderer->setMultisampling(samples);
                _scenes.setRenderer(renderer);
            } else {
                gpu = false;
                log::warnIfFailed(_sys.initGraphics(width, height, PixelFormat::kRGBA32), "no picture");
            }
            _screen.create(width, height, PixelFormat::kRGBA32);
        };
        screen();
        struct RendererGone {
            SceneGpu &scenes;
            ~RendererGone() { scenes.setRenderer(nullptr); }
        } rendererGone{_scenes};
        // Asked for once: the game can't change how it's drawn as it goes.
        player.keepScenes(gpu);
        // `framerate`: game, 60 frames a second, the world moved as the
        // game moves it (more than 20 ms apart, so about every other
        // frame); or 60, 75, 85 or 100, the world moved at each.
        int framesPerSecond = 60;
        bool everyFrame = false;
        if (const auto r = _target.settings.find("framerate"); r != _target.settings.end() && r->second != "game") {
            framesPerSecond = std::clamp(std::atoi(r->second.c_str()), 60, 100);
            everyFrame = true;
        }
        player.setPacing(framesPerSecond, everyFrame);
        player.start();
        const auto networkSetting = _target.settings.find("network");
        const bool offline = networkSetting != _target.settings.end() && networkSetting->second == "off";
        struct PauseScope {
            System &sys;
            Player &player;
            ~PauseScope() {
                sys.setFocusPauseAllowed(false);
                sys.setPauseHandshake({});
                player.pause(false);
            }
        } pauseScope{_sys, player};
        if (offline) {
            _sys.setPauseHandshake([&](bool suspend) { return player.pause(suspend); });
            _sys.setFocusPauseAllowed(true);
        }
        // black while it starts
        if (gpu)
            _scenes.draw(nullptr, _screen);
        else
            _sys.updateScreen(_screen);
        _sys.setWindowTitle("Reluva - " + _target.description);
        // The menus show the system's pointer, which the game moves; in
        // play the mouse turns the view, so the window holds it.
        bool pointer = true;
        _sys.setMouseCursorVisible(true);
        // The menus' pointer is free to leave the window; play holds it.
        _sys.setMouseConfinementAllowed(false);
        std::vector<uint32_t> pixels;
        std::shared_ptr<const x86::DirectX::Scene> scene;
        while (true) {
            if (const bool shown = player.pointerShown(); shown != pointer) {
                pointer = shown;
                mapping.setGameplay(!pointer);
                _actionKeys.setGameplay(!pointer, press);
                _sys.setRelativeMouse(!pointer);
                _sys.setMouseCursorVisible(pointer);
                _sys.setMouseConfinementAllowed(!pointer);
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool leaving = ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher;
                if (leaving && confirmQuit(ev.type == EventType::kReturnToLauncher))
                    return Error::success();
                if (leaving)
                    continue;
                // The mouse in the GPU's frame, larger than the game's, put
                // back into the game's pixels; its movement too, which
                // comes scaled the same way, so the view turns as fast.
                if (gpu && scale > 1) {
                    ev.mouseX /= scale;
                    ev.mouseY /= scale;
                    ev.moveX /= float(scale);
                    ev.moveY /= float(scale);
                }
                if (frameX)
                    ev.mouseX = std::clamp(ev.mouseX - frameX, 0, width - 2 * frameX - 1);
                mapping.event(ev);
                _actionKeys.event(ev, press);
                if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp)
                    passKey(player, ev, !pointer);
                else if (!_actionKeys.withhold(ev))
                    player.input(ev);
            }
            // The game writes the player's file as it changes its controls.
            if (_keys.active() || _actionKeys.active()) {
                const auto now = std::chrono::steady_clock::now();
                if (now - _keysRead >= std::chrono::seconds(1)) {
                    _keysRead = now;
                    readNativeKeys();
                }
            }
            pollPad();
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h, scene)) {
                // In widescreen the game's menus and cut scenes, 640 by 480,
                // stay in the middle of the wide screen, black beside them.
                const bool boxed = wide && h == 480 && w < wide && !scene;
                frameX = boxed ? (wide - w) / 2 : 0;
                if ((boxed ? wide : w) != width || h != height) {
                    width = boxed ? wide : w;
                    height = h;
                    screen();
                }
                if (boxed)
                    for (int y = 0; y < height; ++y)
                        for (uint8_t *row = _screen.row(y), *end = row + size_t(width) * 4; row < end; row += 4)
                            row[0] = row[1] = row[2] = 0, row[3] = 255;
                // 0xAARRGGBB to R, G, B, A in memory: the alpha 0 where the
                // scene shows through.
                for (int y = 0; y < h; ++y) {
                    uint8_t *row = _screen.row(y) + size_t(frameX) * 4;
                    for (int x = 0; x < w; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * size_t(w) + size_t(x)];
                        row[0] = uint8_t(v >> 16);
                        row[1] = uint8_t(v >> 8);
                        row[2] = uint8_t(v);
                        row[3] = gpu && scene ? uint8_t(v >> 24) : 255;
                    }
                }
                drawNotice();
                if (gpu)
                    _scenes.draw(scene.get(), _screen);
                else
                    _sys.updateScreen(_screen);
            }
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            bool ended = false;
            std::string error;
            if (player.finished(ended, error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            // Until the game's next frame, shown as soon as it comes; the
            // window's events are looked at between, at most 5 ms apart.
            player.waitForFrame(std::chrono::milliseconds(5));
        }
    }

private:
    // A widescreen setting's mode's width, at 480 lines; 0 for none.
    static int wideWidth(const std::string &aspect) {
        if (aspect == "16:9")
            return 854;
        if (aspect == "16:10")
            return 768;
        if (aspect == "21:9")
            return 1120;
        return 0;
    }

    // Multiplayer over the machine's network: sessions looked for on the
    // local networks and on this machine, and at the host the joinaddress
    // setting names.
    x86::DirectPlay::Network network() {
        x86::DirectPlay::Network n;
        const auto setting = _target.settings.find("network");
        if (setting != _target.settings.end() && setting->second == "off")
            return n;
        n.open = [this](uint16_t port) {
            std::unique_ptr<net::UdpSocket> socket;
            return _sys.openUdp(port, socket) ? nullptr : std::move(socket);
        };
        n.search.push_back(net::Address::broadcast(x86::kDirectPlayPort));
        for (uint32_t ip : _sys.broadcastAddresses())
            n.search.push_back({ip, x86::kDirectPlayPort});
        n.search.push_back({0x7f000001, x86::kDirectPlayPort});
        // What this copy plays, in its joins (P6.3): a player with other
        // files is told of, over the picture; with same_files, turned away.
        const ContentNetwork content = contentNetwork(_target, sameFilesOption());
        n.fingerprint = content.fingerprint;
        n.sameFilesOnly = content.sameFilesOnly;
        n.otherFiles = [this](const std::string &line) {
            log::warning("Network play: %s", line.c_str());
            const std::lock_guard lock(_noticeMutex);
            _notice = line;
            _noticeUntil = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        };
        if (const auto join = _target.settings.find("joinaddress"); join != _target.settings.end()) {
            const auto [host, port] = net::splitHostPort(join->second, x86::kDirectPlayPort);
            uint32_t ip = 0;
            if (!host.empty() && _sys.resolveHost(host, ip))
                n.search.push_back({ip, port});
        }
        return n;
    }

    // The notice of another player's files, on a band at the top of the
    // screen for its while.
    void drawNotice() {
        std::string line;
        {
            const std::lock_guard lock(_noticeMutex);
            if (std::chrono::steady_clock::now() >= _noticeUntil)
                return;
            line = _notice;
        }
        constexpr int kMargin = 8;
        const auto lines = font::wrapWords(line, size_t((std::max)(1, (_screen.w - 2 * kMargin) / font::kAdvance)));
        const int band = (std::min)(_screen.h, int(lines.size()) * font::kLineHeight + 8);
        for (int y = 0; y < band; ++y)
            for (uint8_t *row = _screen.row(y), *end = row + size_t(_screen.w) * 4; row < end; row += 4)
                row[0] = 16, row[1] = 20, row[2] = 32, row[3] = 255;
        for (size_t i = 0; i < lines.size(); ++i)
            font::drawText(_screen, kMargin, 4 + int(i) * font::kLineHeight, lines[i], Color{255, 120, 100});
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): what the game hasn't saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. Anything since the game was last saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    std::mutex _noticeMutex;
    std::string _notice;
    std::chrono::steady_clock::time_point _noticeUntil{};
    input::NativeKeyTranslation _keys;
    ActionKeys _actionKeys;
    std::chrono::steady_clock::time_point _keysRead{};
    Surface _screen;
    SceneGpu _scenes;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, importing it from its CDs, and making a SithEngine to
 * run one.
 */
class SithMetaEngine : public MetaEngine {
    // The game whose program is in the install, or the target's own.
    static const GameInfo &installedGame(const GameTarget &target) {
        if (const GameInfo *game = gameInstalled(target.path))
            return *game;
        const GameInfo *named = findGame(target.gameId);
        return named ? *named : games().front();
    }

public:
    const char *id() const override { return "sith"; }
    const char *name() const override { return "Sith"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId == "jk")
            return {"JK.EXE"};
        if (gameId == "mots")
            return {"JKM.EXE"};
        return {};
    }
    bool runsSeveralGames() const override { return true; }

    // In the install's own folder, by listings of a retail install of each
    // (docs/engines/sith/games/*/README.md). The import doesn't copy them.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId == "jk")
            return {{"README.TXT", "Readme", ""}, {"Jedi.doc", "Troubleshooting Guide", ""}};
        if (gameId == "mots")
            return {{"README.TXT", "Readme", ""},
                    {"Sith.doc", "Troubleshooting Guide", ""},
                    {"License.txt", "License", ""}};
        return {};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(dir); }

    // Mods are folders read over the install, which the game finds loose
    // files in before its archives; it has no mods of its own to switch
    // between. A translation's text is written into copies of its string
    // tables, read the same way.
    ContentSupport contentSupport() const override { return {true, false, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        if (!gameInstalled(target.path))
            return Error::fail("No JK.EXE or JKM.EXE in " + target.path.string());
        std::vector<ContentFolderLayer> layers;
        for (const std::filesystem::path &folder : over)
            layers.push_back({folder, {}});
        files = textFiles(target.path, layers);
        adapter = translationAdapter();
        return Error::success();
    }
    // A mod may patch the program (P6.7) and have a script (P6.8), once
    // the player has agreed.
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentPatchCapability);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget &target, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewPatches(session, installedGame(target), target.path, review);
            e || (e = reviewContentScripts(session, scriptLimits().scriptBytes, review)))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return sith::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        return sith::contentLayout(installedGame(target));
    }

    // The table knows only the unpatched US releases, both 1.0.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        const GameInfo *game = findGame(gameId);
        if (!game)
            return {};
        const auto known = detectFromTable(id(), detectionTable(), dir);
        const bool release =
            std::any_of(known.begin(), known.end(), [&](const DetectedGame &g) { return g.gameId == gameId; });
        return {game->title, "", release ? "1.0" : "", ""};
    }

    // The release's files, and every archive the game reads its data from
    // (sith::GameFiles opens each in these two folders).
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(sith::detectionTable(), sith::fallbackTable(), gameId, dir);
        for (const char *folder : {"Resource", "Episode"})
            for (auto &check : filesIn(dir, folder, {".gob", ".goo"}, archiveTest<sith::GobArchive>()))
                checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    // Without copies of its CDs the game can't be finished, or for
    // Mysteries of the Sith started; the folder's settings may name them.
    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        const GameFolders folders = findFolders(dir, settings);
        if (!folders.game || gameInstalled(dir) != folders.game || gameId != folders.game->gameId)
            return {};
        return missingDiscs(folders);
    }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        const GameFolders folders = findFolders(dir, {});
        if (!folders.game || gameInstalled(dir) != folders.game || gameId != folders.game->gameId)
            return {};
        return missingMusic(folders);
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return sith::planImport(source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &folder, std::string &message) const override {
        return sith::addToImport(plan, folder, message);
    }

    // The settings the launcher shows for the game; the first choice is
    // the default.
    std::vector<GameOption> engineOptions() const override {
        GameOption joystick;
        joystick.key = "joystick";
        joystick.label = "Game Controller";
        joystick.tooltip = "Connected controllers offered to the game as its joysticks, two at most.";
        joystick.choices = {{"on", "Offered to the Game"}, {"off", "Left Out"}};
        GameOption drawing;
        drawing.key = "drawing";
        drawing.label = "3D Drawing";
        drawing.tooltip = "The game's Direct3D drawn in software, as the game draws it itself; or on the "
                          "graphics card, its menus and gauges over it.";
        drawing.choices = {{"software", "In Software"}, {"gpu", "On the Graphics Card"}};
        GameOption size;
        size.key = "renderscale";
        size.label = "Picture Size";
        size.tooltip = "With the 3D on the graphics card, the game's 640x480 (wider in widescreen) drawn at this "
                       "many times its size: the same picture with finer 3D. The menus and gauges are enlarged "
                       "as they are.";
        size.choices = {
            {"2", "2x (1280x960)"}, {"1", "1x (640x480)"}, {"3", "3x (1920x1440)"}, {"4", "4x (2560x1920)"}};
        GameOption smoothing;
        smoothing.key = "antialiasing";
        smoothing.label = "Anti-aliasing";
        smoothing.tooltip = "With the 3D on the graphics card, the edges of its polygons smoothed by "
                            "multisampling, as far as the card can.";
        smoothing.choices = {{"4", "4x"}, {"2", "2x"}, {"off", "Off"}};
        GameOption rate;
        rate.key = "framerate";
        rate.label = "Frame Rate";
        rate.tooltip = "As the game: 60 frames a second, its world moved only every other one. Or that many "
                       "frames a second, its world moved at each (100 at most, the game's limit). A display "
                       "slower than the rate shows no more than its own.";
        rate.choices = {{"game", "As the Game"}, {"60", "60"}, {"75", "75"}, {"85", "85"}, {"100", "100"}};
        GameOption widescreen;
        widescreen.key = "widescreen";
        widescreen.label = "Widescreen";
        widescreen.tooltip = "The game played on a wider screen, seeing more at the sides, as tall as it is at 4:3; "
                             "its menus and cut scenes stay 4:3 in the middle. On the graphics card it plays through "
                             "Direct3D; in software, by the game's own renderer, or through Direct3D if its Setup's "
                             "3D acceleration is on.";
        widescreen.choices = {{"off", "Off (4:3)"}, {"16:9", "16:9"}, {"16:10", "16:10"}, {"21:9", "21:9"}};
        GameOption levels;
        levels.key = "levelselect";
        levels.label = "Level Select";
        levels.tooltip = "The game's own debug menus, as its -devMode option shows them: (Debug) on Single Player, "
                         "to start any level of any episode; Setup's Advanced display settings; in Mysteries of "
                         "the Sith, the Cutscenes button.";
        levels.choices = {{"off", "Off"}, {"on", "On"}};
        GameOption network;
        network.key = "network";
        network.label = "Network Play";
        network.tooltip = "On: multiplayer over the network, and the game never pauses, even when its window loses "
                          "focus, as a game on the network can't wait. Off: no multiplayer, and Pause/Break or "
                          "leaving the window pauses it.";
        network.choices = {{"on", "On"}, {"off", "Off (Local Pause Available)"}};
        return {joystick, drawing, size, smoothing, rate, widescreen, levels, network, sameFilesOption()};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "jk" || gameId == "mots";
        caps.manualPause = caps.actionBindings;
        if (caps.actionBindings) {
            caps.joystickEventMode = JoystickEventMode::kRaw;
            caps.nativeControls = NativeControls::kSynced;
        }
        caps.resumeRestriction = "Reluva runs the game's own program; load saved games from its own menu.";
        // Offered, but only offline (Player::pause): the reason says so.
        caps.pauseRestriction = "Pausing, with Pause/Break or by leaving the window, works only with the Network "
                                "Play setting Off.";
        caps.fpsRestriction = "The game's own Frame Rate setting paces it; a second limit on top would upset the "
                              "game's timing.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        if (!gameplayCapabilities(gameId).actionBindings)
            return {};
        std::vector<InputAction> actions = joystickActions();
        std::vector<InputAction> keys = keyboardActions(gameId);
        actions.insert(actions.end(), keys.begin(), keys.end());
        return actions;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SithEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::sith

namespace reluva {

const MetaEngine &sithMetaEngine() {
    static const sith::SithMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
