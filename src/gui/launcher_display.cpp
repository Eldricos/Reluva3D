// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Display profiles (common/settings.h): a picture's look kept under a
// name, edited with its preview as controller profiles are.

#include "gui/launcher.h"
#include "gui/launcher_parts.h"

#include "common/settings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <imgui.h>
#include <set>

namespace reluva {

using namespace launcher_parts;

bool launcher_parts::profileNameFree(const std::string &name, const std::vector<std::string> &existing) {
    return !name.empty() && name != "default" && name != "none" &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-") ==
               std::string::npos &&
           std::find(existing.begin(), existing.end(), name) == existing.end();
}

std::vector<GameOption> launcher_parts::graphicsSettings(const GraphicsCapabilities &capabilities) {
    std::vector<GameOption> rows;
    if (capabilities.renderers.size() >= 2) {
        GameOption row{capabilities.rendererKey,
                       "Renderer",
                       "What the game draws with: the renderer its program is told of, or the 3D card it finds. " +
                           capabilities.rendererTooltip,
                       true,
                       {}};
        for (const GraphicsCapabilities::Renderer &r : capabilities.renderers) {
            const char *shared =
                capabilities.rendererKey == settings::kRenderer ? settings::rendererLabel(r.value) : nullptr;
            row.choices.emplace_back(r.value, shared ? shared : r.label);
            if (!r.tooltip.empty())
                row.choiceTooltips[r.value] = r.tooltip;
        }
        rows.push_back(std::move(row));
    }
    if (capabilities.renderScale)
        rows.push_back(
            {settings::kRenderScale,
             "Render Scale",
             "The 3D drawn at this many times the game's size, finer, the picture the same; the 2D "
             "keeps its pixels. As the Window: at the size the picture has in the window. Default: "
             "2x for Jedi Knight, Mysteries of the Sith and Need for Speed III, 1x for the rest.",
             true,
             {{"", "Default"}, {"1", "1x"}, {"2", "2x"}, {"3", "3x"}, {"4", "4x"}, {"window", "As the Window"}}});
    if (capabilities.multisampling)
        rows.push_back({settings::kAntialiasing,
                        "Anti-aliasing",
                        "The edges of the 3D's polygons smoothed by multisampling, as many samples a pixel as the "
                        "graphics card has, at most these. As the Game: as many as its own settings ask for.",
                        true,
                        {{"", "As the Game"}, {"off", "Off"}, {"2", "2x"}, {"4", "4x"}, {"8", "8x"}}});
    if (capabilities.multisampling || capabilities.edgeSmoothing)
        rows.push_back({settings::kEdgeSmoothing,
                        "Edge Smoothing",
                        "The edges of the 3D's polygons smoothed after the picture is drawn, by the shapes their "
                        "steps make, before the 2D over it: cheaper than anti-aliasing, and it reaches edges inside "
                        "textures too. Straight edges and boxes stay sharp.",
                        true,
                        {{"", "Off"}, {"morphological", "Morphological"}}});
    if (capabilities.sharp2D)
        rows.push_back({settings::kSharp2D,
                        "Sharp 2D",
                        "Under a render scale above 1x, the menus, text and gauges the game draws as flat pictures "
                        "are enlarged by the nearest texel, as sharp as at 1x, rather than blurred. Pictures the game "
                        "stretches stay smooth.",
                        true,
                        {{"", "Off"}, {"on", "On"}}});
    if (capabilities.supersampling)
        rows.push_back({settings::kSupersampling,
                        "Supersampling",
                        "The 3D drawn with this many samples each way in every pixel, each pixel their mean, so "
                        "polygons' edges and textures are smoothed. It costs as many times the GPU's work: 4 samples "
                        "at 2x2, 16 at 4x4. Large pictures take fewer.",
                        true,
                        {{"", "Off"}, {"2", "2x2"}, {"3", "3x3"}, {"4", "4x4"}}});
    if (capabilities.dither)
        rows.push_back({settings::kDither,
                        "16-Bit Dithering",
                        "Where the game asks for it, its 3D in 16-bit colour dithered in a fine 4x4 pattern, as "
                        "cards of the time did: smooth shading shows no bands, at the cost of a faint grain. Off, "
                        "each colour is rounded to the nearest of the 16 bits'.",
                        true,
                        {{"", "Off"}, {"game", "As the Game Asks"}}});
    if (!capabilities.textureQuality && !capabilities.textureDetail)
        return rows;
    rows.push_back({settings::kTextureFiltering,
                    "Texture Filtering",
                    "Trilinear: the 3D's mipmapped textures blended between their sizes as well as between "
                    "texels, so no line shows where one size gives way to the next. Textures the game draws "
                    "sharp stay sharp.",
                    true,
                    {{"", "As the Game"}, {"trilinear", "Trilinear"}}});
    if (capabilities.textureQuality)
        rows.push_back({settings::kAnisotropy,
                        "Anisotropic Filtering",
                        "The 3D's mipmapped textures kept sharp when seen at a slant, up to this many samples; Off "
                        "for none, even where the game asks.",
                        true,
                        {{"", "As the Game"}, {"off", "Off"}, {"2", "2x"}, {"4", "4x"}, {"8", "8x"}, {"16", "16x"}}});
    rows.push_back({settings::kLodBias,
                    "Texture Detail",
                    "The 3D's mipmapped textures drawn from a larger size than the game's (sharper, and they may "
                    "shimmer) or a smaller one (softer).",
                    true,
                    {{"0", "As the Game"},
                     {"-0.5", "Slightly Sharper"},
                     {"-1", "Sharper"},
                     {"0.5", "Slightly Softer"},
                     {"1", "Softer"}}});
    return rows;
}

std::vector<GameOption> launcher_parts::displayProfileRows() {
    std::vector<GameOption> rows;
    const auto &keys = settings::lookKeys();
    const std::set<std::string> tens{settings::kBrightness, settings::kContrast};
    const std::set<std::string> fixed{settings::kPixels,      settings::kShaderScaling, settings::kCrtPreset,
                                      settings::kMaskType,    settings::kDoubleScan,    settings::kInterlace,
                                      settings::kRendererLook};
    // The shared rows', in their order, a percentage's as a slider.
    for (const GameOption &o : sharedSettings()) {
        if (std::find_if(keys.begin(), keys.end(), [&](const char *k) { return o.key == k; }) == keys.end())
            continue;
        GameOption row = o;
        if (!fixed.count(o.key)) {
            GameOption::Slider s;
            s.lowest = tens.count(o.key) ? 50 : 0;
            s.highest = tens.count(o.key) ? 200 : 100;
            s.defaultValue = tens.count(o.key) ? 100 : 0;
            s.unit = "%";
            row.slider = s;
            row.choices.clear();
        }
        row.advanced = false;
        rows.push_back(row);
    }
    return rows;
}

void Launcher::drawDisplayProfileSetting(const std::string &section, const std::string &engineId) {
    GameOption profile{settings::kDisplayProfile,
                       "Display Profile",
                       "A look kept under a name, in place of this page's own: its filtering, scanlines, mask, "
                       "curvature, glow and the rest.",
                       true,
                       {{"none", "None"}}};
    for (const auto &name : decodeCollections(_config.get(Config::kGlobalSection, settings::kDisplayProfiles)))
        profile.choices.emplace_back(name, name);
    drawSetting(section, engineId, profile);
    if (ImGui::Button("Manage Display Profiles..."))
        _displayProfilesOpen = true;
}

void Launcher::drawDisplayProfiles() {
    if (!_displayProfilesOpen)
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    if (beginWindow("Display Profiles", &_displayProfilesOpen, WindowSize::kFit, 700 * scale)) {
        auto names = decodeCollections(_config.get(Config::kGlobalSection, settings::kDisplayProfiles));
        ImGui::InputText("New Profile", _newDisplayProfileName, sizeof(_newDisplayProfileName));
        if (ImGui::Button("Create Profile")) {
            const std::string name = _newDisplayProfileName;
            if (!profileNameFree(name, names))
                _status = "Choose a unique profile name using letters, numbers, spaces, hyphens or underscores.";
            else {
                names.push_back(name);
                _editingDisplayProfile = name;
                _config.set(Config::kGlobalSection, settings::kDisplayProfiles, encodeCollections(names));
                // A section holds a key, so the profile's kept while it has none of its own yet.
                _config.set(Config::engineSection("display-profile:" + name), settings::kScanlines, "0");
                if (Error err = _config.save())
                    _status = err.message;
                _newDisplayProfileName[0] = 0;
            }
        }
        if (ImGui::BeginCombo("Edit Profile",
                              _editingDisplayProfile.empty() ? "Select a profile" : _editingDisplayProfile.c_str())) {
            for (const auto &name : names)
                if (ImGui::Selectable(name.c_str(), _editingDisplayProfile == name))
                    _editingDisplayProfile = name;
            ImGui::EndCombo();
        }
        if (std::find(names.begin(), names.end(), _editingDisplayProfile) != names.end()) {
            const auto section = Config::engineSection("display-profile:" + _editingDisplayProfile);
            const auto values = _config.values(section);
            // The look as a game with this profile has it, on the testbed's
            // picture, 4:3 at twice its width, moving as the testbed's does.
            const DisplayOptions look = settings::display(settings::withDisplayProfile({}, values));
            if (SDL_Texture *preview = _sys.drawLookPreview(look, SDL_GetTicks(), 640, 480))
                ImGui::Image((ImTextureID)(intptr_t)preview, ImVec2(640, 480));
            if (!_sys.hasPostStage())
                ImGui::TextWrapped("Without a Vulkan or Metal GPU, only scanlines, the mask and the vignette are "
                                   "shown, here and in games.");
            bool changed = false;
            for (const GameOption &row : displayProfileRows()) {
                const auto stored = values.find(row.key);
                if (row.slider) {
                    int v = sliderValue(*row.slider, stored == values.end() ? "" : stored->second);
                    if (ImGui::SliderInt(row.label.c_str(), &v, row.slider->lowest, row.slider->highest, "%d%%")) {
                        _config.set(section, row.key, std::to_string(v));
                        changed = true;
                    }
                } else {
                    const std::string current = stored == values.end() ? row.choices.front().first : stored->second;
                    const auto shown = std::find_if(row.choices.begin(), row.choices.end(),
                                                    [&](const auto &c) { return c.first == current; });
                    if (ImGui::BeginCombo(row.label.c_str(),
                                          shown == row.choices.end() ? current.c_str() : shown->second.c_str())) {
                        for (const auto &[value, text] : row.choices)
                            if (ImGui::Selectable(text.c_str(), value == current)) {
                                _config.set(section, row.key, value);
                                changed = true;
                            }
                        ImGui::EndCombo();
                    }
                }
                if (ImGui::IsItemHovered() && !row.tooltip.empty())
                    ImGui::SetTooltip("%s", row.tooltip.c_str());
            }
            if (changed)
                if (Error err = _config.save())
                    _status = err.message;
            if (ImGui::Button("Delete Profile..."))
                ImGui::OpenPopup("Delete Display Profile?");
            if (ImGui::BeginPopupModal("Delete Display Profile?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextWrapped("Games with this profile will show their own display settings.");
                if (ImGui::Button("Delete")) {
                    names.erase(std::remove(names.begin(), names.end(), _editingDisplayProfile), names.end());
                    _config.removeSection(section);
                    _config.set(Config::kGlobalSection, settings::kDisplayProfiles, encodeCollections(names));
                    _editingDisplayProfile.clear();
                    if (Error err = _config.save())
                        _status = err.message;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        }
    }
    ImGui::End();
}

} // namespace reluva
