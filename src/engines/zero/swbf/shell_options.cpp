// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"
#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::zero::swbf {

namespace {

constexpr int kLoudest = 10;
constexpr int kCampaigns = 10;

// The sizes the game offers (0x6d50d4).
constexpr std::array<std::array<int, 2>, 6> kResolutions{
    {{800, 600}, {1024, 768}, {1152, 864}, {1280, 960}, {1280, 1024}, {1600, 1200}}};

// Adds a pair of functions to give and set an option that's on or off.
void addSwitch(ScriptHost &host, ShellState &state, const char *get, const char *set, bool Profile::*option) {
    host.add(get, [&state, option](const ScriptArgs &) -> ScriptResults { return {state.player().*option}; });
    host.add(set, [&state, option](const ScriptArgs &args) -> ScriptResults {
        state.player().*option = args.isTrue(0);
        state.player().changed = true;
        return {};
    });
}

void addGameOptions(ScriptHost &host, ShellState &state) {
    addSwitch(host, state, "ScriptCB_IsAutoAimOn", "ScriptCB_SetAutoAimOn", &Profile::autoAim);
    addSwitch(host, state, "ScriptCB_AreHeroesOn", "ScriptCB_SetHeroesOn", &Profile::heroes);
    addSwitch(host, state, "ScriptCB_IsFirstPersonView", "ScriptCB_SetFirstPersonView", &Profile::firstPerson);
    addSwitch(host, state, "ScriptCB_IsMetaAllMapsOn", "ScriptCB_SetMetaAllMapsOn", &Profile::allMetagameMaps);
    host.add("ScriptCB_GetDifficulty",
             [&state](const ScriptArgs &) -> ScriptResults { return {std::clamp(state.player().difficulty, 1, 3)}; });
    host.add("ScriptCB_SetDifficulty", [&state](const ScriptArgs &args) -> ScriptResults {
        const int difficulty = int(args.number(0));
        if (difficulty >= 1 && difficulty <= 3) {
            state.player().difficulty = difficulty;
            state.player().changed = true;
        }
        return {};
    });
    host.add("ScriptCB_GetFriendlyFire",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.player().friendlyFire}; });
    host.add("ScriptCB_SetFriendlyFire", [&state](const ScriptArgs &args) -> ScriptResults {
        // All or nothing; a script that doesn't say means all.
        const int share = args.isNumber(0) ? int(args.number(0)) : 100;
        state.player().friendlyFire = share == 100 ? 100 : 0;
        state.player().changed = true;
        return {};
    });
    // Tips are off, on, or on until each is known.
    host.add("ScriptCB_IsToolTipOn",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.player().toolTips == 1}; });
    host.add("ScriptCB_IsToolTipAuto",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.player().toolTips == 0}; });
    const auto turnTips = [&state](int by) {
        return [&state, by](const ScriptArgs &) -> ScriptResults {
            state.player().toolTips = (state.player().toolTips + by + 3) % 3;
            state.player().changed = true;
            return {1};
        };
    };
    host.add("ScriptCB_NextToolTipState", turnTips(-1));
    host.add("ScriptCB_PrevToolTipState", turnTips(1));
    addAnswer(host, "ScriptCB_ResetToolTips", {});
    host.add("ScriptCB_ResetGameOptionsToDefault", [&state](const ScriptArgs &) -> ScriptResults {
        state.player().resetGame();
        return {};
    });
}

void addProgress(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_GetSPProgress", [&state](const ScriptArgs &args) -> ScriptResults {
        const int campaign = int(args.number(0, 1));
        const auto i = size_t(campaign < 1 || campaign > kCampaigns ? 0 : campaign - 1);
        return {int(state.player().progress[i])};
    });
    host.add("ScriptCB_SetSPProgress", [&state](const ScriptArgs &args) -> ScriptResults {
        const int campaign = int(args.number(0, 1));
        const auto i = size_t(campaign < 1 || campaign > kCampaigns ? 0 : campaign - 1);
        const auto won = uint8_t(std::clamp(int(args.number(1)), 0, 255));
        for (Profile &player : state.players) {
            player.progress[i] = std::max(player.progress[i], won);
            player.changed = true;
        }
        return {};
    });
    host.add("ScriptCB_UnlockableState", [&state](const ScriptArgs &args) -> ScriptResults {
        const int which = std::atoi(args.text(0).c_str()) - 1;
        return {which >= 0 && which < 32 && (state.player().unlocked >> which & 1) != 0};
    });
    host.add("ScriptCB_UnlockUnlockable", [&state](const ScriptArgs &args) -> ScriptResults {
        const int which = std::atoi(args.text(0).c_str()) - 1;
        if (which >= 0 && which < 32 && !state.player().name.empty()) {
            state.player().unlocked |= 1u << which;
            state.player().changed = true;
        }
        return {};
    });
}

void addSoundOptions(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_GetVolumes", [&state](const ScriptArgs &) -> ScriptResults {
        const Profile &p = state.player();
        return {p.music, p.effects, p.voice, kLoudest, p.master};
    });
    host.add("ScriptCB_SetVolumes", [&state](const ScriptArgs &args) -> ScriptResults {
        if (args.count() != 4)
            return {};
        Profile &p = state.player();
        int *const volumes[] = {&p.music, &p.effects, &p.voice, &p.master};
        for (int i = 0; i < 4; ++i)
            *volumes[i] = std::clamp(int(args.number(i)), 0, kLoudest);
        p.changed = true;
        return {};
    });
    host.add("ScriptCB_ResetSoundToDefault", [&state](const ScriptArgs &) -> ScriptResults {
        state.player().resetSound();
        return {};
    });
    // How many speakers, and which mixer: stereo, and the one there is.
    addAnswer(host, "ScriptCB_GetOutputMode", 1);
    addAnswer(host, "ScriptCB_PreviousOutputMode", {});
    addAnswer(host, "ScriptCB_NextOutputMode", {});
    addAnswer(host, "ScriptCB_GetMixConfig", 1);
    addAnswer(host, "ScriptCB_PreviousMixConfig", {});
    addAnswer(host, "ScriptCB_NextMixConfig", {});
    addAnswer(host, "ScriptCB_GetMixConfigChanged", {});
    addAnswer(host, "ScriptCB_GetEAXVersion", 0);
    host.add("ScriptCB_HWSupport", [](const ScriptArgs &) -> ScriptResults { return {{}, {}}; });
    addAnswer(host, "ScriptCB_EffectsEnabled", {});
    addAnswer(host, "ScriptCB_ToggleEffects", {});
    host.add("ScriptCB_GetBassManagement",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.player().bassManagement}; });
    host.add("ScriptCB_SetBassManagement", [&state](const ScriptArgs &args) -> ScriptResults {
        state.player().bassManagement = args.isTrue(0);
        state.player().changed = true;
        return {};
    });
}

void addVideoOptions(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_FillResolutionTable", [&host, &state](const ScriptArgs &) -> ScriptResults {
        ScriptValue list = ScriptValue::table();
        int chosen = 1;
        for (const auto &[width, height] : kResolutions) {
            ScriptValue row = ScriptValue::table();
            row.fields["name"] = text::format("%d x %d", width, height);
            row.fields["resX"] = width;
            row.fields["resY"] = height;
            list.items.push_back(row);
            if (state.player().video.width == width && state.player().video.height == height)
                chosen = int(list.items.size());
        }
        host.setGlobal("ifs_opt_pcvideo_reslistbox_contents", list);
        return {chosen};
    });
    host.add("ScriptCB_FillMultisampleTable", [&host, &state](const ScriptArgs &) -> ScriptResults {
        ScriptValue row = ScriptValue::table();
        row.fields["name"] = state.localize("common.off");
        row.fields["multisampleType"] = 0;
        row.fields["multisampleQuality"] = 0;
        ScriptValue list = ScriptValue::table();
        list.items.push_back(row);
        host.setGlobal("ifs_opt_pcvideo_fsaalistbox_contents", list);
        return {1};
    });
    host.add("ScriptCB_SetResolution", [&state](const ScriptArgs &args) -> ScriptResults {
        VideoOptions &video = state.player().video;
        video.width = int(args.number(0, float(video.width)));
        video.height = int(args.number(1, float(video.height)));
        state.player().changed = true;
        return {};
    });
    host.add("ScriptCB_GetIdealResolution",
             [](const ScriptArgs &) -> ScriptResults { return {kResolutions[1][0], kResolutions[1][1]}; });
    host.add("ScriptCB_GetPCVideoOptions", [&state](const ScriptArgs &) -> ScriptResults {
        const VideoOptions &v = state.player().video;
        return {v.textureDetail, v.textureQuality, v.brightness,      v.contrast,      v.viewDistance,    v.lodDistance,
                v.waterQuality,  v.terrainQuality, v.particleQuality, v.shadowQuality, v.specularQuality, v.bumpMapping,
                v.motionBlur,    v.distortion,     v.windowed,        v.vsync};
    });
    host.add("ScriptCB_GetAutodetectPCVideoOptions", [](const ScriptArgs &) -> ScriptResults {
        const VideoOptions v;
        return {1,
                1,
                v.textureDetail,
                v.textureQuality,
                v.brightness,
                v.contrast,
                v.viewDistance,
                v.lodDistance,
                v.waterQuality,
                v.terrainQuality,
                v.particleQuality,
                v.shadowQuality,
                v.specularQuality,
                v.bumpMapping,
                v.motionBlur,
                v.distortion,
                {},
                {}};
    });
    host.add("ScriptCB_SetPCVideoOptions", [&state](const ScriptArgs &args) -> ScriptResults {
        if (args.count() != 18)
            return {};
        VideoOptions &v = state.player().video;
        int *const numbers[] = {&v.textureDetail,      &v.textureQuality, &v.multisampleType,
                                &v.multisampleQuality, &v.waterQuality,   &v.terrainQuality,
                                &v.particleQuality,    &v.shadowQuality,  &v.specularQuality};
        bool *const switches[] = {&v.bumpMapping, &v.motionBlur, &v.distortion, &v.windowed};
        float *const shares[] = {&v.brightness, &v.contrast, &v.viewDistance, &v.lodDistance};
        int i = 0;
        for (int *number : numbers)
            *number = int(args.number(i++));
        for (bool *on : switches)
            *on = args.isTrue(i++);
        for (float *share : shares)
            *share = args.number(i++);
        v.vsync = args.isTrue(i);
        state.player().changed = true;
        return {};
    });
    addAnswer(host, "ScriptCB_SetPCBrightnessContrast", {});
    addAnswer(host, "ScriptCB_IsPCVideoFixedFunction", {});
    // Every size works here, without multisampling, which isn't offered.
    addAnswer(host, "IsVideoModeSupported", 1);
    host.add("GetMaxScreenSizeForMultisamplingMode",
             [](const ScriptArgs &) -> ScriptResults { return {kResolutions.back()[0], kResolutions.back()[1]}; });
    host.add("GetMaxMultisamplingModeForScreenSize", [](const ScriptArgs &) -> ScriptResults { return {0, 0}; });
}

void addOnlineOptions(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_GetOnlineOpts", [&state](const ScriptArgs &) -> ScriptResults {
        const Profile &p = state.player();
        return {p.appearOffline, p.voiceMask,  p.televisionVolume, p.recordVolume,
                p.playVolume,    p.connection, p.turnsPerSecond,   p.icon};
    });
    host.add("ScriptCB_SetOnlineOpts", [&state](const ScriptArgs &args) -> ScriptResults {
        if (args.count() != 8)
            return {};
        Profile &p = state.player();
        p.appearOffline = args.isTrue(0);
        p.voiceMask = args.isTrue(1);
        int *const numbers[] = {&p.televisionVolume, &p.recordVolume,   &p.playVolume,
                                &p.connection,       &p.turnsPerSecond, &p.icon};
        int i = 2;
        for (int *number : numbers)
            *number = std::clamp(int(args.number(i++)), 0, 255);
        p.connection = std::min(p.connection, 5);
        p.changed = true;
        return {};
    });
    host.add("ScriptCB_GetProfileJoinIP",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.player().joinAddress}; });
    host.add("ScriptCB_SetProfileJoinIP", [&state](const ScriptArgs &args) -> ScriptResults {
        state.player().joinAddress = args.text(0);
        state.player().changed = true;
        return {};
    });
    host.add("ScriptCB_GetGSProfileInfo", [&state](const ScriptArgs &) -> ScriptResults {
        const Profile &p = state.player();
        return {p.account[0], p.account[1], p.account[2], p.accountKept};
    });
    host.add("ScriptCB_SetGSProfileInfo", [&state](const ScriptArgs &args) -> ScriptResults {
        Profile &p = state.player();
        for (int i = 0; i < 3; ++i)
            p.account[size_t(i)] = args.text(i);
        p.accountKept = std::clamp(int(args.number(3)), 0, 2);
        p.changed = true;
        return {};
    });
}

} // namespace

void addOptionFunctions(ScriptHost &host, ShellState &state) {
    addGameOptions(host, state);
    addProgress(host, state);
    addSoundOptions(host, state);
    addVideoOptions(host, state);
    addOnlineOptions(host, state);
}

} // namespace reluva::zero::swbf
