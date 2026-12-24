// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The registry the game reads, by its installer's script (setup.inx):
// docs/engines/starfighter/systems/running.md.

#include "engines/starfighter/host/registry.h"

#include "emulation/x86/win32.h"

#include <cstdint>

namespace reluva::starfighter {

namespace {

constexpr const char *kRoot =
    "HKEY_LOCAL_MACHINE\\SOFTWARE\\LucasArts Entertainment Company LLC\\Star Wars Starfighter\\1.0";
constexpr uint32_t kDword = 4; // REG_DWORD

struct TextValue {
    const char *key; // under kRoot; "" for it
    const char *name;
    const char *value;
};
struct NumberValue {
    const char *key;
    const char *name;
    uint32_t value;
};

// Classes are named by the library that has them and their number in it;
// with no library, by one of those always loaded.
constexpr TextValue kTexts[] = {
    {"", "MultiMonitor", "false"},
    {"", "DebugFont", "default"},
    {"", "ExitUIOnL1", "true"},
    {"", "GameArc", "starfighter.game"},
    {"InputDevices", "ExclusiveMouse", "True"},
    {"InputDevices", "Windows 9x", "LECDXInput, 11001, 11007, 11004"},
    {"InputDevices", "Windows NT 5", "LECDXInput, 11001, 11007, 11004"},
    {"InputDevices", "Controller", "Custom"},
    {"InputDevices", "Flip Y", "False"},
    {"Music", "", ",23009"},
    {"Renderers", "", "Direct3D"},
    {"Renderers\\Direct3D", "Description", "DirectX 8 Renderer"},
    {"Renderers\\Direct3D", "Windows 9x", "LECDirect3D, 12011"},
    {"Renderers\\Direct3D", "Windows NT 5", "LECDirect3D, 12011"},
    {"Resources", "AutoCacheFlush", "True"},
    {"Sound", "", "LECMiles, 23007"},
    {"Streaming", "", "LECMiles, 23008"},
    {"UI", "", ",22010"},
    {"UI", "Language", "english"},
    {"UI", "InitArgs", "True"},
    {"UI", "MainArgs", "sfui_pc.swf, true"},
    {"UI", "Music", "UI"},
    {"UI", "UIOnStart", "True"},
    {"UI", "ExitUIOnL1", "True"},
    {"Video", "", ",30003"},
};

constexpr uint32_t kUnbound = 255; // a button or an axis with nothing on it

constexpr NumberValue kNumbers[] = {
    {"", "DebugLines", 35},
    {"InputDevices", "Mouse Sensitivity", 50},
    {"InputDevices", "NumJoysticks", 1},
    {"InputDevices", "NumMouses", 1},
    {"InputDevices", "NumKeyboards", 1},
    // A joystick's buttons, by the console controller's names.
    {"InputDevices", "btn_x", 0},
    {"InputDevices", "btn_o", 1},
    {"InputDevices", "btn_r2", 2},
    {"InputDevices", "btn_l2", 3},
    {"InputDevices", "btn_joyr", 4},
    {"InputDevices", "btn_down", 5},
    {"InputDevices", "btn_right", 6},
    {"InputDevices", "btn_r1", 7},
    {"InputDevices", "btn_triangle", kUnbound},
    {"InputDevices", "btn_square", kUnbound},
    {"InputDevices", "btn_left", kUnbound},
    {"InputDevices", "btn_up", kUnbound},
    {"InputDevices", "btn_l1", kUnbound},
    {"InputDevices", "btn_joyl", kUnbound},
    {"InputDevices", "btn_select", kUnbound},
    {"InputDevices", "btn_start", kUnbound},
    {"InputDevices", "AxisBoostBrake", kUnbound},
    {"InputDevices", "AxisRoll", kUnbound},
    {"InputDevices", "AxisYaw", 0},
    {"InputDevices", "AxisPitch", 1},
    {"Renderers\\Direct3D", "DefaultColorDepth", 32},
    {"Renderers\\Direct3D", "DefaultWindowed", 0},
    {"Renderers\\Direct3D", "DefaultAdapter", 0},
    {"Resources", "MaxCache", 8 << 20},
};

// The keys, as DirectInput's codes: progkey_0 and on.
constexpr uint32_t kKeys[] = {57, 45, 32, 46, 16,  2,   3,   4,   5,   255, 31, 255,
                              17, 1,  41, 82, 255, 203, 205, 208, 200, 19,  18};

} // namespace

void installRegistry(x86::Win32Process &process, const std::string &gameFolder, DisplaySize display) {
    const auto keyOf = [](const std::string &key) { return key.empty() ? kRoot : kRoot + ("\\" + key); };
    const auto text = [&](const std::string &key, const std::string &name, const std::string &value) {
        process.setRegistryString(keyOf(key), name, value);
    };
    const auto number = [&](const std::string &key, const std::string &name, uint32_t v) {
        process.setRegistryValue(keyOf(key), name, kDword,
                                 {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)});
    };
    for (const TextValue &v : kTexts)
        text(v.key, v.name, v.value);
    for (const NumberValue &v : kNumbers)
        number(v.key, v.name, v.value);
    for (uint32_t i = 0; i < std::size(kKeys); ++i)
        number("InputDevices", "progkey_" + std::to_string(i), kKeys[i]);

    text("", "Install Path", gameFolder.substr(0, gameFolder.rfind('\\')));
    for (const char *name : {"GameDir", "Install Game Path", "ClassLibs"})
        text("", name, gameFolder);
    text("", "Packages", gameFolder + "\\english.pak;" + gameFolder + "\\resource.pak");
    const std::string streams = gameFolder + "\\Streams\\";
    text("Streaming", "StreamDirs", streams + "Music;" + streams + "Dialog;" + streams + "Cine");
    text("Video", "VideoDirs", streams + "Video");
    number("Renderers\\Direct3D", "DefaultWidth", uint32_t(display.width));
    number("Renderers\\Direct3D", "DefaultHeight", uint32_t(display.height));
}

} // namespace reluva::starfighter
