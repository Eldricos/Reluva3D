// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/nfs2se/controls.h"
#include "common/fs.h"
#include "engines/nfs/nfs3/controls.h"

namespace reluva::nfs::nfs2se {

const std::vector<KeyControl> &keyControls() {
    // config.dat's records are in another order: Shift Up's key changed in
    // the menu was the ninth record's (docs/engines/nfs/games/nfs2se/systems/host.md).
    static const std::vector<KeyControl> kControls = {
        {"steer_left", "Steer Left", 0x4b, 0},   {"steer_right", "Steer Right", 0x4d, 1},
        {"accelerate", "Accelerate", 0x48, 2},   {"brake", "Brake", 0x50, 3},
        {"handbrake", "Handbrake", 0x39, 6},     {"shift_up", "Shift Up", 0x1e, 8},
        {"shift_down", "Shift Down", 0x2c, 9},   {"camera_view", "Camera View", 0x2e, 5},
        {"look_behind", "Look Behind", 0x30, 4}, {"horn", "Horn", 0x23, 7},
    };
    return kControls;
}

namespace {

// The keys the game records as their keypad twins are, as NFS III does:
// Up is 0x48, keypad 8's code (config.dat, its menu calling it "up").
const std::map<uint8_t, const char *> &ownNames() {
    static const std::map<uint8_t, const char *> kNames = {
        {0x48, "up"},  {0x50, "down"},   {0x4b, "left"},     {0x4d, "right"},  {0x47, "home"},
        {0x4f, "end"}, {0x49, "pageup"}, {0x51, "pagedown"}, {0x52, "insert"}, {0x53, "delete"},
    };
    return kNames;
}

} // namespace

std::vector<input::Action> keyboardActions() {
    std::vector<input::Action> actions;
    for (const auto &control : keyControls()) {
        // The scan codes are DirectInput's, NFS III's too.
        input::Action action{control.id, control.label, "keyboard", nfs3::scanTokens(control.scan), false};
        // A key here and on the virtual controller would do both.
        action.conflictContext = "controller";
        action.oneBinding = true;
        for (const auto &[scan, name] : ownNames())
            if (auto pair = nfs3::scanTokens(scan); pair.size() > 1)
                action.boundTogether.push_back(std::move(pair));
        actions.push_back(std::move(action));
    }
    return actions;
}

std::string scanKeyName(uint8_t scan) {
    const auto it = ownNames().find(scan);
    return it != ownNames().end() ? it->second : nfs3::scanKeyName(scan);
}

std::filesystem::path configFile(const std::filesystem::path &install, const std::filesystem::path &overlay) {
    for (const auto *dir : {&overlay, &install})
        if (!dir->empty())
            if (const auto file = fs::findFile(*dir, "FeData/pc/config/config.dat"))
                return *file;
    return {};
}

std::map<std::string, int> readKeys(const std::string &bytes) {
    std::map<std::string, int> keys;
    const bool whole = bytes.size() == kConfigSize;
    for (const auto &control : keyControls()) {
        if (!whole) {
            keys[control.id] = control.scan;
            continue;
        }
        const auto *record = reinterpret_cast<const uint8_t *>(bytes.data()) + kKeysAt + 4 * control.record;
        // 4 is a key's, the only kind seen; its fourth byte the character it types.
        const bool key = record[0] == 4 && record[2] == 0 && !scanKeyName(record[1]).empty();
        keys[control.id] = key ? record[1] : -1;
    }
    return keys;
}

} // namespace reluva::nfs::nfs2se
