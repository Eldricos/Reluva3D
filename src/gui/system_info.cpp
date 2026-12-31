// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/system_info.h"
#include "common/developer.h"
#include "gui/desktop_integration.h"
#include "gui/discord_presence.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <string_view>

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
                         {"Developer Mode", !kDeveloperKeys   ? "left out of this build"
                                            : developerMode() ? "on"
                                                              : "off"},
                         {"Update Checks", *updates ? updates : "built in"},
                         {"Discord Presence", *presence ? presence : "built in"},
                         {"Data Folder", dataFolder.string()},
                         {"Portable", desktop::portableMode() ? "yes" : "no"}}});

    sections.push_back({"System",
                        {{"System", systemName()},
                         {"Processor Cores", std::to_string(SDL_GetNumLogicalCPUCores())},
                         {"Memory", std::to_string(SDL_GetSystemRAM()) + " MB"},
                         {"SDL", versionText(SDL_GetVersion()) + " (" + orNone(SDL_GetRevision()) + ")"},
                         {"Video Driver", orNone(SDL_GetCurrentVideoDriver())},
                         {"Audio Driver", orNone(SDL_GetCurrentAudioDriver())}}});

    Section graphics{"Graphics", {}};
    if (renderer) {
        graphics.fields.emplace_back("Renderer", orNone(SDL_GetRendererName(renderer)));
        auto *gpu = static_cast<SDL_GPUDevice *>(
            SDL_GetPointerProperty(SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_GPU_DEVICE_POINTER, nullptr));
        if (gpu) {
            const auto props = SDL_GetGPUDeviceProperties(gpu);
            graphics.fields.emplace_back("GPU Driver", orNone(SDL_GetGPUDeviceDriver(gpu)));
            graphics.fields.emplace_back(
                "GPU", orNone(SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, nullptr)));
            graphics.fields.emplace_back(
                "GPU Driver Version",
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
    const auto separator = [](char c) { return c == '/' || c == '\\'; };
    // Windows paths are written with either slash and in any case.
    const auto same = [&](char a, char b) {
        return separator(a)
                   ? separator(b)
                   : std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    };
    // Only whole names: /home/al isn't in /home/alex.
    const auto ends = [&](const std::string &in, size_t at) {
        return at == in.size() || !std::isalnum(static_cast<unsigned char>(in[at]));
    };
    const auto replace = [&](const std::string &in, const std::string &what, const std::string &with,
                             bool afterSeparator) {
        std::string out;
        size_t at = 0;
        while (at < in.size()) {
            const bool found =
                in.size() - at >= what.size() &&
                std::equal(what.begin(), what.end(), in.begin() + static_cast<std::ptrdiff_t>(at), same) &&
                ends(in, at + what.size()) && (!afterSeparator || (at > 0 && separator(in[at - 1])));
            if (found) {
                out += with;
                at += what.size();
            } else {
                out += in[at++];
            }
        }
        return out;
    };
    text = replace(text, folder, "~", false);
    // The account name, as the home folder's own name, also names folders
    // outside it: removable drives at /run/media/<name>, other users' paths.
    const auto slash = folder.find_last_of("/\\");
    const auto account = slash == std::string::npos ? std::string() : folder.substr(slash + 1);
    if (account.size() >= 2)
        text = replace(text, account, "<user>", true);
    return text;
}

std::string settingsText(const std::map<std::string, std::string> &settings, const std::set<std::string> &secrets) {
    const auto launcherState = [](const std::string &key) {
        for (const char *prefix :
             {"library_", "filter_", "launcher_", "last_selected", "sidebar_", "update_", "column_", "discord_"})
            if (key.rfind(prefix, 0) == 0)
                return true;
        return false;
    };
    std::string text;
    for (const auto &[key, value] : settings)
        if (!launcherState(key) && !secrets.count(key))
            text += "  " + key + " = " + value + "\n";
    return text;
}

std::string report(const std::vector<Section> &sections, const std::vector<ReportPart> &parts,
                   const std::string &home) {
    std::string out = "Reluva diagnostic report\n\n" + text(sections);
    for (const auto &part : parts) {
        out += "\n" + part.title + "\n";
        out += part.text.empty() ? "  (none)\n" : part.text;
        if (out.back() != '\n')
            out += '\n';
    }
    return hideHome(std::move(out), home);
}

Error saveReport(const std::filesystem::path &folder, const std::string &text, std::time_t when,
                 std::filesystem::path *written) {
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (ec)
        return Error::fail("Cannot make " + folder.string() + ": " + ec.message());
    char stamp[32] = "0000-00-00_00-00-00";
    if (const auto *local = std::localtime(&when))
        std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", local);
    const std::string base = std::string("reluva-report-") + stamp;
    auto path = folder / (base + ".txt");
    for (int n = 2; std::filesystem::exists(std::filesystem::symlink_status(path, ec)); ++n)
        path = folder / (base + "-" + std::to_string(n) + ".txt");
    std::ofstream out(path, std::ios::binary);
    out << text;
    out.close();
    if (!out)
        return Error::fail("Cannot write " + path.string());
    if (written)
        *written = path;
    return Error::success();
}

} // namespace reluva::sysinfo
