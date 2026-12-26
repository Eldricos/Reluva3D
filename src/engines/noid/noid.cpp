// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's MetaEngine: its releases, its files, and what the
// launcher shows of it.

#include "audio/mixer.h"
#include "common/bytes.h"
#include "common/developer.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/verify.h"
#include "common/zip.h"
#include "engines/engine.h"
#include "engines/noid/formats/packed.h"
#include "engines/noid/formats/program.h"
#include "engines/noid/game/session.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::noid {

namespace {

constexpr const char *kGameId = "noid";
constexpr const char *kProgram = "NOID.EXE";
constexpr const char *kMusic = "MDIDF.BIN";
constexpr int64_t kProgramSize = 106292; // version 1.1's

// What plays the music, by its setting.
constexpr const char *kMusicDevice = "music_device";
constexpr const char *kOnAdLib = "adlib";
constexpr const char *kOnSpeaker = "speaker";

// The graphics card that it's drawn for, by its setting.
constexpr const char *kGraphicsCard = "graphics_card";
constexpr const char *kOnEga = "ega";
constexpr const char *kOnCga = "cga";
constexpr const char *kOnHercules = "hercules";

// Developer settings.
constexpr const char *kCheatKeys = "cheat_keys";
constexpr const char *kStartFloor = "start_floor";

// By the program alone, so that a copy with other files missing is still
// known, and Verify Game Files can name them.
const std::vector<GameVariant> kVariants = {
    {kGameId, "Avoid the Noid (1.1, EGA)", "en", "dos", {{kProgram, "7ef3e10a8d33104c521bd29832537ee2", kProgramSize}}},
};

// Releases not listed yet, by their files alone; used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Avoid the Noid (unknown release)",
     "",
     "dos",
     {{kProgram, "", -1}, {"MAN.XXZ", "", -1}, {"NOID.XXZ", "", -1}}},
};

// Version 1.1's packed files, by the names in its program. Each has a
// CRC-32 of its own.
constexpr std::array kPacked = {
    "BACKGR.XYZ",  "BNOID.XYZ",  "BONUS.XYZ",  "CLUEBOX.XYZ", "COMPUTER.XYZ", "CREDITS.XYZ",  "FINAL.XYZ",
    "FINALD.XYZ",  "FLOOR0.XYZ", "FLOOR1.XYZ", "FLOOR2.XYZ",  "FLOOR3.XYZ",   "FLOOR4.XYZ",   "FLOOR5.XYZ",
    "FLOOR6.XYZ",  "FLOOR7.XYZ", "FLOOR8.XYZ", "FLOOR9.XYZ",  "FONT.XYZ",     "GAMEOVER.XYZ", "GROUND.XYZ",
    "HELPSCR.XYZ", "KEYBOX.XYZ", "MAN.XXZ",    "NOID.XXZ",    "NTITLE.XYZ",   "ROOF.XYZ"};

// Its others, which have none, by the whole file's.
constexpr std::pair<const char *, uint32_t> kPlain[] = {
    {kProgram, 0x25383b9b}, {"PHONE.XYZ", 0x6cccc678}, {"SOUNDS.SND", 0x1749dbfe}, {"LAUGH2", 0x1c87a050}};

std::string testPacked(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> unpacked;
    return readFile(file, bytes) ? unpack(bytes, unpacked).message : "can't be read";
}

std::string testMusic(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    std::vector<std::vector<uint8_t>> parts;
    return readFile(file, bytes) ? unpackBank(bytes, parts).message : "can't be read";
}

FileTest testPlain(uint32_t crc) {
    return [crc](const std::filesystem::path &file) -> std::string {
        std::vector<uint8_t> bytes;
        if (!readFile(file, bytes))
            return "can't be read";
        return crc32(bytes.data(), bytes.size()) == crc ? "" : "damaged";
    };
}

// An unlisted release's program: a DOS one, as long as its header says (its
// last 512-byte page's bytes, none for a whole one, and how many pages).
// One just as long as version 1.1's is taken for that, damaged where
// detection looks.
std::string testProgram(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes) || bytes.size() < 28 || readLE16(bytes.data()) != 0x5a4d) // "MZ"
        return "isn't a DOS program";
    const size_t last = readLE16(&bytes[2]);
    const size_t pages = readLE16(&bytes[4]);
    if (bytes.size() + (last ? 512 - last : 0) < pages * 512)
        return "cut short";
    return bytes.size() == kProgramSize ? "as long as version 1.1's, but not the same" : "";
}

std::vector<DetectedGame> detectIn(const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable("noid", kVariants, dir);
    return found.empty() ? detectFromTable("noid", kFallback, dir) : found;
}

/** The game, from its title to the player leaving. */
class NoidEngine : public Engine {
public:
    NoidEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        GameData data;
        if (Error e = loadGameData(_target.path, data))
            return e;
        const std::string card = setting(kGraphicsCard);
        drawFor(data, card == kOnCga ? Card::kCga : card == kOnHercules ? Card::kHercules : Card::kEga);
        _sys.setWindowTitle("Avoid the Noid");
        const bool cheats = developerMode() && setting(kCheatKeys) == "1";
        Console console(_sys, Controls(_target.settings, cheats));
        if (Error e = console.open(data.card))
            return e;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        const std::string start = developerMode() ? setting(kStartFloor) : "";
        Session(console, data, uint16_t(_sys.getMillis()), heard ? &mixer : nullptr,
                setting(kMusicDevice) == kOnSpeaker ? MusicDevice::kSpeaker : MusicDevice::kAdLib)
            .run(start.empty() ? std::nullopt : std::optional(std::clamp(std::atoi(start.c_str()), kStreet, kRoof)));
        if (heard)
            _sys.stopAudio();
        return Error::success();
    }

private:
    std::string setting(const char *key) const {
        const auto it = _target.settings.find(key);
        return it == _target.settings.end() ? "" : it->second;
    }

    System &_sys;
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class NoidMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "noid"; }
    const char *name() const override { return "Avoid the Noid"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectIn(dir); }

    // Version 1.1 has every file checked. Another release may have others,
    // so only those it's found by are.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return Error::fail("Not a game of this engine's");
        std::vector<FileCheck> checks;
        if (detectFromTable(id(), kVariants, dir).empty()) {
            checks = {{kProgram, testProgram}, {"MAN.XXZ", testPacked}, {"NOID.XXZ", testPacked}};
        } else {
            for (const auto &[name, crc] : kPlain)
                checks.push_back({name, testPlain(crc)});
            for (const char *name : kPacked)
                checks.push_back({name, testPacked});
            checks.push_back({kMusic, testMusic});
        }
        return verifyFiles(dir, checks);
    }

    // It holds no icon, as DOS had none, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const bool known = !detectFromTable(id(), kVariants, dir).empty();
        return {"Avoid the Noid", "", known ? "1.1" : "", known ? "English" : ""};
    }

    std::vector<GameOption> engineOptions() const override {
        std::vector<GameOption> options = {
            {kGraphicsCard,
             "Graphics Card",
             "An EGA with 16 colors, a CGA with four, or a Hercules in black and white. The game draws for each.",
             true,
             {{kOnEga, "EGA"}, {kOnCga, "CGA"}, {kOnHercules, "Hercules"}},
             false,
             {}},
            {kMusicDevice,
             "Music Played On",
             "An AdLib card, or the PC's own speaker as on a PC without one. The game had both.",
             true,
             {{kOnAdLib, "AdLib"}, {kOnSpeaker, "PC Speaker"}},
             false,
             {}}};
        // For studying it (docs/engines/noid/systems/controls.md); in developer mode only.
        if (!developerMode())
            return options;
        std::vector<std::pair<std::string, std::string>> floors = {{"", "The Title, as the Game Does"}};
        for (int floor = kStreet + 1; floor < kRoof; ++floor)
            floors.emplace_back(std::to_string(floor), "Floors " + std::to_string(floor * kStoreys - 2) + "-" +
                                                           std::to_string(floor * kStoreys));
        floors.emplace_back(std::to_string(kRoof), "The Roof");
        options.push_back({kCheatKeys,
                           "Developer: Cheat Keys",
                           "The game's own: Alt+K gives a key, Alt+N a Noid Avoider and Alt+M a pizza, and 000 opens\n"
                           "floor 29's door.",
                           false,
                           {},
                           false,
                           {}});
        options.push_back({kStartFloor, "Developer: Start At", "Where the game starts", true, floors, false, {}});
        return options;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? controlActions() : std::vector<InputAction>{};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly; // its keys are fixed (0525:00eb)
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.manualPause = true;
        caps.resumeRestriction = "The game has no saves.";
        caps.fpsRestriction = "The game moves 9.1 times a second, by the PC's clock.";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NoidEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::noid

namespace reluva {

const MetaEngine &noidMetaEngine() {
    static const noid::NoidMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
