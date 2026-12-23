// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Loco: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine, which runs the game's own
// program (docs/engines/legoloco/systems/running.md).

#include "engines/engine.h"
#include "engines/legoloco/host/controls.h"
#include "engines/legoloco/host/player.h"

#include "audio/mixer.h"
#include "common/detection.h"
#include "common/fs.h"
#include "common/meeting.h"
#include "common/portmap.h"
#include "common/settings.h"
#include "common/verify.h"
#include "engines/legoloco/formats/resource_file.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace reluva::legoloco {

namespace {

// The releases it recognises, as `reluva --hash <files...>` prints them.
// The CD and an install have the same layout, and the installer copies the
// same files whichever of the CD's nine languages is chosen (it writes the
// choice into Exe/LEGO.INI), so the one entry stands for all of them.
// Its settings: a meeting server ("host" or "host:port", set in the
// config file: the game has nowhere to type it), and whether to ask the
// router for the port while hosting ("1" or "0").
constexpr const char *kMeetingServer = "meeting_server";
constexpr const char *kMapPort = "map_port";
// The desktop the game fills: "1024x768" (as it was played, its boards
// fitting it), "800x600" (its least, the boards scrolled) or "1280x1024"
// (a bigger board, the first layout in its middle, as recordings show).
constexpr const char *kDesktop = "desktop";
// The text's font: "arial" (the player's own Arial where it's installed,
// else Liberation Sans) or "liberation" (always Liberation Sans).
constexpr const char *kFont = "font";
// Windows' colours: "98" (its standard scheme, of the game's time) or "xp"
// (Windows XP's blue, as in a recording of the original).
constexpr const char *kColours = "colours";
// Whether searches also find the original program's games, on Windows,
// and the original can join ours ("1" or "0"), by DirectPlay 4's own
// protocol.
constexpr const char *kFindOriginal = "find_original";
// The season, whatever the date: "" (the date's), or one of the words the
// game's command line takes ("Easter", "Desert", "Halloween", "Winter",
// "XMas").
constexpr const char *kSeason = "season";

const std::vector<GameVariant> kVariants = {
    {"legoloco",
     "LEGO Loco (1.0.18.2)",
     "en",
     "windows",
     {{"Exe/Loco.exe", "695dd274531337b1b600fd55f8f51482", 1117696},
      {"art-res/resource.RFH", "e7f73852368fbd30ca42b6d527b25242", 85647}}},
};

// The same files by name alone, for Verify Game Files on a copy whose
// hashes aren't kVariants' (another release, or files damaged): then
// only being there is checked.
const std::vector<GameVariant> kFallback = {
    {"legoloco",
     "LEGO Loco (unknown release)",
     "",
     "windows",
     {{"Exe/Loco.exe", "", -1}, {"art-res/resource.RFH", "", -1}}},
};

// The CD setup's languages, its default first (setup.lid), each with the
// word it writes into Exe/LEGO.INI's `[Locale] Language=` (setup.ins) and
// loco.exe reads (0x4463c0).
struct SetupLanguage {
    const char *code;
    const char *word;
};
constexpr SetupLanguage kSetupLanguages[] = {{"en", "ENGLISH"},   {"da", "DANISH"},  {"nl", "DUTCH"},
                                             {"fr", "FRENCH"},    {"de", "GERMAN"},  {"it", "ITALIAN"},
                                             {"no", "NORWEGIAN"}, {"es", "SPANISH"}, {"sv", "SWEDISH"}};

std::string trimmed(std::string s) {
    const auto space = [](unsigned char c) { return std::isspace(c) != 0; };
    s.erase(std::find_if_not(s.rbegin(), s.rend(), space).base(), s.end());
    s.erase(s.begin(), std::find_if_not(s.begin(), s.end(), space));
    return s;
}

// The language the installer chose, from Exe/LEGO.INI's `[Locale]
// Language=`, as a language code; "" where it says none, as on the CD.
std::string installedLanguage(const std::filesystem::path &dir) {
    const auto ini = fs::findFile(dir, "Exe/LEGO.INI");
    if (!ini)
        return {};
    std::ifstream in(*ini);
    bool locale = false;
    std::string line;
    while (std::getline(in, line)) {
        line = trimmed(line);
        if (!line.empty() && line.front() == '[') {
            locale = fs::toLower(line) == "[locale]";
            continue;
        }
        const size_t eq = line.find('=');
        if (!locale || eq == std::string::npos || fs::toLower(trimmed(line.substr(0, eq))) != "language")
            continue;
        const std::string word = fs::toLower(trimmed(line.substr(eq + 1)));
        for (const SetupLanguage &language : kSetupLanguages)
            if (word == fs::toLower(language.word))
                return language.code;
        return {};
    }
    return {};
}

// The game's own files, by name: on the CD and in an install alike.
bool hasGame(const std::filesystem::path &dir) {
    return fs::findFile(dir, "Exe/Loco.exe") && fs::findFile(dir, "art-res/resource.RFH");
}

// The CD: its setup beside the game's files.
bool isCd(const std::filesystem::path &dir) {
    return fs::findFile(dir, "SETUP.EXE") && fs::findFile(dir, "data1.cab");
}

// What the CD's setup copies, by the file list in its data1.cab: Exe,
// art-res and Video whole, but for the layout BUSYTOWN.SAV, which the list
// leaves out; the licences and LEGO.ICO from the top. Not the setup,
// DirectX or Winsock 2's installer.
bool setupCopies(const std::string &relative) {
    const std::string name = fs::toLower(relative);
    const size_t slash = name.find('/');
    if (slash == std::string::npos)
        return name == "directx media license.txt" || name == "eula.doc" || name == "license.doc" ||
               name == "license.txt" || name == "lego.ico";
    const std::string top = name.substr(0, slash);
    return top == "exe" || top == "video" || (top == "art-res" && name != "art-res/savegame/busytown.sav");
}

// The CD's Exe/LEGO.INI with the language chosen, as its setup leaves it
// (setup.ins). The folders it names stay the CD's: the engine names its
// own as the game runs (GameProcess::writeIni).
std::string withLanguage(const std::filesystem::path &cd, const char *word) {
    std::string ini;
    if (const auto file = fs::findFile(cd, "Exe/LEGO.INI")) {
        std::ifstream in(*file, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), {});
    }
    std::string out;
    bool locale = false;
    for (size_t at = 0; at < ini.size();) {
        size_t end = ini.find('\n', at);
        end = end == std::string::npos ? ini.size() : end + 1;
        const std::string line = ini.substr(at, end - at);
        at = end;
        const std::string bare = trimmed(line);
        if (!bare.empty() && bare.front() == '[')
            locale = fs::toLower(bare) == "[locale]";
        if (!locale)
            out += line;
    }
    if (!out.empty() && out.back() != '\n')
        out += "\r\n";
    return out + "[Locale]\r\nLanguage=" + word + "\r\n";
}

// What Import Game offers beside the plan: no patch (none is known), and
// the game's other half, the CD or an install.
void importLabels(ImportPlan &plan) {
    plan.addPatchLabel.clear();
    plan.addFolderLabel = "Add CD or Installed Game...";
    plan.addFolderTooltip = "Copy the game's CD too, or a folder its setup installed it to: the files the plan "
                            "lacks are taken from it";
}

/**
 * The game running: its own program, loco.exe (Player), its frames shown
 * and its sound played, the player's mouse and keys passed on.
 */
class LegolocoEngine : public Engine {
public:
    LegolocoEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (!fs::findFile(_target.path, "Exe/Loco.exe"))
            return Error::fail("LEGO Loco's program, Exe/Loco.exe, isn't in " + _target.path.string());
        // Without an audio device nothing plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        _audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, _audioOut};
        return play();
    }

private:
    // The game, until it ends or the player leaves. It draws its own
    // pointer (a hand) where the mouse is; the system's shows Windows'
    // when the game shows that.
    Error play() {
        Player player(_target.path, _target.savePath, _audioOut ? _mixer.get() : nullptr, network());
        int width = 1024;
        int height = 768;
        if (const auto it = _target.settings.find(kDesktop); it != _target.settings.end()) {
            if (it->second == "800x600")
                width = 800, height = 600;
            else if (it->second == "1280x1024")
                width = 1280, height = 1024;
        }
        player.setDesktop(width, height);
        const auto setting = [&](const char *key, const char *otherwise) {
            const auto it = _target.settings.find(key);
            return it == _target.settings.end() ? std::string(otherwise) : it->second;
        };
        player.setLook(setting(kColours, "98") == "xp" ? x86::Gdi::ColourScheme::kWindowsXp
                                                       : x86::Gdi::ColourScheme::kWindows98,
                       setting(kFont, "arial") == "arial");
        player.setSeason(setting(kSeason, ""));
        // A postcard's attachment is picked, or saved, in the system's own
        // dialog; a web page the game asks for, opened if the player agrees.
        player.chooseFile = [this](const x86::Win32Process::FileRequest &request,
                                   std::function<void(std::optional<std::filesystem::path>)> done) {
            FileChoice choice;
            choice.save = request.save;
            choice.title = request.title;
            choice.suggested = request.name;
            for (const auto &[name, patterns] : request.filters)
                choice.filters.emplace_back(name, extensions(patterns));
            _sys.chooseFile(choice, std::move(done));
        };
        player.openUrl = [this](const std::string &url) { return _sys.openUrl(url); };
        player.minimize = [this] { _sys.minimizeWindow(); };
        // The game's windowed mode is Reluva's own window, not a frame
        // drawn inside it.
        player.switchWindow = [this] { _sys.toggleFullscreen(); };
        // Any input the player binds moves the pointer, clicks, or presses
        // the game's keys (host/controls.cpp).
        input::PointerInput<Player> controls(controlLayout(), _target.settings);
        player.start();
        // Losing focus, or Pause, holds the program and its clock, which
        // run on a thread of their own; except in a network game, which
        // the other players' copies go on with.
        struct PauseScope {
            System &sys;
            Player &player;
            ~PauseScope() {
                sys.setPauseHandshake({});
                sys.setFocusPauseAllowed(true);
                player.pause(false);
            }
        } pauseScope{_sys, player};
        _sys.setPauseHandshake([&player](bool suspend) { return player.pause(suspend); });
        bool networkGame = false;
        Cursor pointer;
        bool pointerShown = false;
        auto screen = [&] {
            _sys.initGraphics(width, height, PixelFormat::kRGBA32);
            _screen.create(width, height, PixelFormat::kRGBA32);
            _sys.setMouseCursorVisible(pointerShown);
            controls.setBounds(width, height);
        };
        screen();
        _sys.updateScreen(_screen); // black while it starts
        std::vector<uint32_t> pixels;
        while (true) {
            Event ev;
            if (const bool now = player.inNetworkGame(); now != networkGame) {
                networkGame = now;
                _sys.setFocusPauseAllowed(!networkGame);
            }
            while (_sys.pollEvent(ev)) {
                if ((ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) &&
                    !confirmQuit(ev.type == EventType::kReturnToLauncher))
                    continue;
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                controls.event(player, ev);
                // Controls lets go of what's held; the game still hears it's back.
                if (ev.type == EventType::kFocusGained)
                    player.input(ev);
            }
            controls.update(_sys, player, _sys.getMillis());
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h)) {
                if (w != width || h != height) {
                    width = w, height = h;
                    screen();
                }
                // 0xAARRGGBB to R, G, B, A in memory.
                for (int y = 0; y < height; ++y) {
                    uint8_t *row = _screen.row(y);
                    for (int x = 0; x < width; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * size_t(width) + size_t(x)];
                        row[0] = uint8_t(v >> 16), row[1] = uint8_t(v >> 8), row[2] = uint8_t(v), row[3] = 255;
                    }
                }
                _sys.updateScreen(_screen);
            }
            player.serve();
            if (player.pointer(pointer, pointerShown)) {
                _sys.setMouseCursor(pointerShown ? &pointer : nullptr);
                _sys.setMouseCursorVisible(pointerShown);
            }
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            bool ended = false;
            std::string error;
            if (player.finished(ended, error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            _sys.delayMillis(5);
        }
    }

    // A filter's Windows patterns ("*.bmp;*.dib", "*.*") as the extensions
    // a system's dialog takes ("bmp;dib", "*").
    static std::string extensions(const std::string &patterns) {
        std::string out;
        size_t at = 0;
        while (at <= patterns.size()) {
            const size_t end = std::min(patterns.find(';', at), patterns.size());
            std::string one = patterns.substr(at, end - at);
            const size_t dot = one.rfind('.');
            one = dot == std::string::npos ? one : one.substr(dot + 1);
            if (one.empty() || one.find('*') != std::string::npos)
                return "*";
            out += (out.empty() ? "" : ";") + one;
            at = end + 1;
        }
        return out.empty() ? "*" : out;
    }

    // Its network games over the system's UDP sockets: a search goes to
    // each network's broadcast address, to this machine's own copies, and
    // to the meeting server if one's set.
    std::shared_ptr<x86::DirectPlay4::Network> network() {
        auto network = std::make_shared<x86::DirectPlay4::Network>();
        System &sys = _sys;
        network->open = [&sys](uint16_t port) {
            std::unique_ptr<net::UdpSocket> socket;
            sys.openUdp(port, socket);
            return socket;
        };
        network->broadcast = _sys.broadcastAddresses();
        network->broadcast.push_back(0xffffffffu);
        network->broadcast.push_back(0x7f000001u);
        const auto setting = [&](const char *key) {
            auto it = _target.settings.find(key);
            return it == _target.settings.end() ? std::string() : it->second;
        };
        if (const std::string meeting = setting(kMeetingServer); !meeting.empty()) {
            const auto [host, port] = net::splitHostPort(meeting, net::kMeetingPort);
            net::Address at;
            at.port = port;
            if (net::parseAddress(meeting, net::kMeetingPort, at) || _sys.resolveHost(host, at.ip))
                network->meeting = at;
            else
                std::fprintf(stderr, "LEGO Loco: can't find the meeting server %s\n", meeting.c_str());
        }
        if (setting(kFindOriginal) == "1")
            network->tcp = _sys.sockets();
        if (setting(kMapPort) != "0")
            network->mapPort = [&sys](uint16_t port) -> std::shared_ptr<void> {
                return std::make_shared<net::PortMapper>(net::PortMapper::through(sys), port);
            };
        return network;
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): the player is asked, as a layout not saved
    // would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running. A layout not saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    std::unique_ptr<audio::Mixer> _mixer;
    bool _audioOut = false;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a LegolocoEngine to run one.
 */
class LegolocoMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "legoloco"; }
    const char *name() const override { return "LEGO Loco"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), kVariants, dir);
        const std::string language = installedLanguage(dir);
        for (auto &game : found)
            if (!language.empty())
                game.language = language;
        return found;
    }

    // From the CD, a plan for each of its setup's languages, English first:
    // the files its setup copies, and its LEGO.INI saying the language.
    // From an install, the folder whole, the player's own layouts and
    // postcards with it.
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        if (!hasGame(source))
            return {};
        DetectedGame game{id(), id(), "LEGO Loco", "en", "windows"};
        if (const std::vector<DetectedGame> found = detect(source); !found.empty())
            game = found[0];
        else if (const std::string language = installedLanguage(source); !language.empty())
            game.language = language; // another release's files: their language all the same
        if (!isCd(source)) {
            ImportPlan plan;
            plan.game = game;
            addFolderToImport(plan, source);
            plan.notes.push_back("The game as its setup installed it, with the layouts and postcards kept there.");
            importLabels(plan);
            return {plan};
        }
        std::vector<ImportPlan> plans;
        for (const SetupLanguage &language : kSetupLanguages) {
            ImportPlan plan;
            plan.game = game;
            plan.game.language = language.code;
            ImportPlan::File setting({}, "Exe/LEGO.INI", 0);
            setting.text = withLanguage(source, language.word);
            setting.size = setting.text->size();
            plan.files.push_back(setting);
            addFolderToImport(plan, source, {}, {}, setupCopies);
            plan.notes.push_back("The CD's game files, as its setup copies them; not the setup or DirectX.");
            importLabels(plan);
            plans.push_back(std::move(plan));
        }
        return plans;
    }

    // The game's other half: the files the plan lacks, from its CD (those
    // its setup copies) or from an install (everything).
    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        if (!hasGame(file)) {
            message = "not LEGO Loco's CD, nor a folder its setup installed it to";
            return false;
        }
        const size_t added =
            isCd(file) ? addFolderToImport(plan, file, {}, {}, setupCopies) : addFolderToImport(plan, file);
        if (added == 0) {
            message = "its files are being copied already";
            return false;
        }
        plan.notes.push_back(std::to_string(added) + " more files from " + file.filename().string() + ".");
        return true;
    }

    // The program's own icon (the LEGO logo), then the LEGO.ICO the CD and
    // an install keep in art-res/cursors and at their root.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != id())
            return {};
        return {"Exe/Loco.exe", "art-res/cursors/LEGO.ICO", "LEGO.ICO"};
    }

    // The language comes with detection, from Exe/LEGO.INI; the version
    // only where the files are there to say it.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != id())
            return {};
        return {"LEGO Loco", "", detect(dir).empty() ? "" : "1.0.18.2", ""};
    }

    // What loco.exe can't start or play without: the program and resource
    // file detection knows by hash, the resource file read back whole, the
    // date-based surprises, and the movies and music it plays. Not the layouts, the
    // screen saver's boards or the post bag, which a player's own games
    // change.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto files = releaseChecks(kVariants, kFallback, gameId, dir);
        const FileTest resources = archiveTest([](const std::filesystem::path &rfd, std::unique_ptr<Archive> &out) {
            auto file = std::make_unique<ResourceFile>();
            Error err = file->open(rfd.parent_path());
            out = std::move(file);
            return err;
        });
        files.push_back({"art-res/resource.RFD", resources});
        for (const char *name : {"art-res/EE.INI", "Video/LocoIntr.avi", "art-res/video/IgSpin.avi",
                                 "art-res/video/legospin.avi", "art-res/video/music.wav"})
            files.push_back({name, {}});
        return verifyFiles(dir, files);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != id())
            return caps;
        // LEGO.INI has a mouse setting, no keys; there's no controls menu.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        // The controls take SDL's joystick events as they come, and poll the pads.
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.resumeRestriction = "The game loads its layouts from its own menu; Reluva can't start it in one.";
        // Pause/Break holds the program as losing focus does; not in a
        // network game, where play() forbids both.
        caps.manualPause = true;
        caps.fpsRestriction = "The game keeps its own pace, a step every 28 milliseconds; a frame cap wouldn't "
                              "change how fast it plays.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == id() ? controlActions() : std::vector<InputAction>{};
    }

    std::vector<GameOption> engineOptions() const override {
        return {{kDesktop,
                 "Screen Size",
                 "The size of the game's screen. It was made for 1024 by 768, where its boards fit; at 800 by\n"
                 "600 they scroll; at 1280 by 1024 the board is bigger, the layouts in its middle.",
                 true,
                 {{"1024x768", "1024 × 768"}, {"800x600", "800 × 600"}, {"1280x1024", "1280 × 1024"}}},
                {kFont,
                 "Text Font",
                 "The font the game's text is drawn in. It asks for Arial: your own, where it's installed, is\n"
                 "as the original; Liberation Sans, built in, is as wide.",
                 true,
                 {{"arial", "Arial If Installed"}, {"liberation", "Liberation Sans"}}},
                {kColours,
                 "Windows Colours",
                 "Windows' own colours, where the game shows them (the name box's selection, the window's\n"
                 "frame): Windows 98's, of the game's time, or Windows XP's.",
                 true,
                 {{"98", "Windows 98"}, {"xp", "Windows XP"}}},
                {kSeason,
                 "Season",
                 "The game dresses for the time of year: Easter in April, the desert in June, Halloween,\n"
                 "winter and Christmas in December. Choose one to have it whatever the date.",
                 true,
                 {{"", "As the Date Says"},
                  {"Easter", "Easter"},
                  {"Desert", "Desert"},
                  {"Halloween", "Halloween"},
                  {"Winter", "Winter"},
                  {"XMas", "Christmas"}}},
                {kFindOriginal,
                 "Find Games of the Original on Windows",
                 "Also find network games hosted by the original LEGO Loco, on Windows, and let it join\n"
                 "yours, by DirectPlay's own protocol. Not yet seen working against Windows itself.",
                 false,
                 {}},
                {kMapPort,
                 "Open the Port on the Router When Hosting",
                 "When hosting a network game, ask the router (UPnP or NAT-PMP) to pass the game's port on to\n"
                 "this computer, so players across the Internet can reach it directly.",
                 true,
                 {}}};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<LegolocoEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::legoloco

namespace reluva {

const MetaEngine &legolocoMetaEngine() {
    static const legoloco::LegolocoMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
