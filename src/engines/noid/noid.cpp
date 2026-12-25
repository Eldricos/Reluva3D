// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's MetaEngine: its releases, its files, and what the
// launcher shows of it.

#include "audio/mixer.h"
#include "common/bytes.h"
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
        _sys.setWindowTitle("Avoid the Noid");
        Console console(_sys, Controls(_target.settings));
        if (Error e = console.open())
            return e;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        const auto device = _target.settings.find(kMusicDevice);
        const bool onSpeaker = device != _target.settings.end() && device->second == kOnSpeaker;
        Session(console, data, uint16_t(_sys.getMillis()), heard ? &mixer : nullptr,
                onSpeaker ? MusicDevice::kSpeaker : MusicDevice::kAdLib)
            .run();
        if (heard)
            _sys.stopAudio();
        return Error::success();
    }

private:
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
        return {{kMusicDevice,
                 "Music Played On",
                 "An AdLib card, or the PC's own speaker as on a PC without one. The game had both.",
                 true,
                 {{kOnAdLib, "AdLib"}, {kOnSpeaker, "PC Speaker"}},
                 false,
                 {}}};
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
        caps.resumeRestriction = "The game has no saves.";
        caps.pauseRestriction = "Not checked with this game yet. Its own pause is Esc.";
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
