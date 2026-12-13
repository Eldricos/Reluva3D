// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/system_info.h"
#include "common/developer.h"
#include "gui/desktop_integration.h"
#include "gui/discord_presence.h"

#include <SDL3/SDL.h>
#include <fstream>

namespace reluva::sysinfo {
namespace {

std::string orNone(const char *value) {
    return value && *value ? value : "none";
}

std::string versionText(int version) {
    return std::to_string(SDL_VERSIONNUM_MAJOR(version)) + "." + std::to_string(SDL_VERSIONNUM_MINOR(version)) + "." +
           std::to_string(SDL_VERSIONNUM_MICRO(version));
}

// SDL names the platform but not its release; Linux distributions say
// theirs in os-release.
std::string systemName() {
    std::string name = SDL_GetPlatform();
#if defined(__linux__)
    std::ifstream release("/etc/os-release");
    for (std::string line; std::getline(release, line);)
        if (line.rfind("PRETTY_NAME=", 0) == 0) {
            auto value = line.substr(12);
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            name += " (" + value + ")";
            break;
        }
#endif
    return name;
}

} // namespace

std::vector<Section> gather(SDL_Renderer *renderer, const std::filesystem::path &dataFolder) {
    std::vector<Section> sections;
    const auto *updates = desktop::updateCheckMissing();
    const auto *presence = discord::missing();
    sections.push_back({"Reluva",
                        {{"Version", desktop::version()},
                         {"Developer keys", kDeveloperKeys ? "built in" : "left out"},
                         {"Update checks", *updates ? updates : "built in"},
                         {"Discord presence", *presence ? presence : "built in"},
                         {"Data folder", dataFolder.string()},
                         {"Portable", desktop::portableMode() ? "yes" : "no"}}});

    sections.push_back({"System",
                        {{"System", systemName()},
                         {"Processor cores", std::to_string(SDL_GetNumLogicalCPUCores())},
                         {"Memory", std::to_string(SDL_GetSystemRAM()) + " MB"},
                         {"SDL", versionText(SDL_GetVersion()) + " (" + orNone(SDL_GetRevision()) + ")"},
                         {"Video driver", orNone(SDL_GetCurrentVideoDriver())},
                         {"Audio driver", orNone(SDL_GetCurrentAudioDriver())}}});

    Section graphics{"Graphics", {}};
    if (renderer) {
        graphics.fields.emplace_back("Renderer", orNone(SDL_GetRendererName(renderer)));
        auto *gpu = static_cast<SDL_GPUDevice *>(
            SDL_GetPointerProperty(SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_GPU_DEVICE_POINTER, nullptr));
        if (gpu) {
            const auto props = SDL_GetGPUDeviceProperties(gpu);
            graphics.fields.emplace_back("GPU driver", orNone(SDL_GetGPUDeviceDriver(gpu)));
            graphics.fields.emplace_back(
                "GPU", orNone(SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, nullptr)));
            graphics.fields.emplace_back(
                "GPU driver version",
                orNone(SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, nullptr)));
        } else {
            graphics.fields.emplace_back("GPU", "none: 3D games can't run");
        }
    }
    int count = 0;
    if (auto *displays = SDL_GetDisplays(&count)) {
        for (int i = 0; i < count; ++i) {
            std::string value = orNone(SDL_GetDisplayName(displays[i]));
            if (const auto *mode = SDL_GetCurrentDisplayMode(displays[i]))
                value += ", " + std::to_string(mode->w) + "x" + std::to_string(mode->h) + " at " +
                         std::to_string(static_cast<int>(mode->refresh_rate + 0.5f)) + " Hz";
            const float scale = SDL_GetDisplayContentScale(displays[i]);
            if (scale > 0)
                value += ", scale " + std::to_string(static_cast<int>(scale * 100 + 0.5f)) + "%";
            graphics.fields.emplace_back("Display " + std::to_string(i + 1), value);
        }
        SDL_free(displays);
    }
    sections.push_back(std::move(graphics));

    Section input{"Controllers", {}};
    if (auto *joysticks = SDL_GetJoysticks(&count)) {
        for (int i = 0; i < count; ++i)
            input.fields.emplace_back(std::to_string(i + 1),
                                      orNone(SDL_GetJoystickNameForID(joysticks[i])) +
                                          (SDL_IsGamepad(joysticks[i]) ? " (gamepad)" : " (joystick)"));
        SDL_free(joysticks);
    }
    if (input.fields.empty())
        input.fields.emplace_back("Connected", "none");
    sections.push_back(std::move(input));
    return sections;
}

std::string text(const std::vector<Section> &sections) {
    std::string out;
    for (const auto &section : sections) {
        if (!out.empty())
            out += '\n';
        out += section.title + "\n";
        for (const auto &[label, value] : section.fields)
            out += "  " + label + ": " + value + "\n";
    }
    return out;
}

std::string hideHome(std::string text, const std::string &home) {
    auto folder = home;
    while (folder.size() > 1 && (folder.back() == '/' || folder.back() == '\\'))
        folder.pop_back();
    if (folder.size() < 2)
        return text;
    for (size_t at = text.find(folder); at != std::string::npos; at = text.find(folder, at + 1)) {
        // Only the whole folder: /home/al isn't in /home/alex.
        const auto after = at + folder.size();
        if (after < text.size() && text[after] != '/' && text[after] != '\\' && text[after] != '\n' &&
            text[after] != ' ' && text[after] != '"' && text[after] != '\'')
            continue;
        text.replace(at, folder.size(), "~");
    }
    return text;
}

} // namespace reluva::sysinfo
