// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/play_settings.h"

#include <algorithm>
#include <cstddef>

namespace reluva::legochess {

namespace {

// A renderer by the names the program lists it under.
struct Names {
    const char *driver;
    const char *device;
};

Names namesOf(Renderer renderer) {
    switch (renderer) {
    case Renderer::kGlide:
        return {"Glide Custom Driver (KLIB)", "Hardware Acceleration Through Native Plug-In"};
    case Renderer::kSoftware:
        return {"Krisalis Software Driver (KLIB)", "Software ARGB Rendering Through Native Plug-In"};
    case Renderer::kDirectX:
        break;
    }
    // Direct3D's own name for its hardware device, after the maker's.
    return {"D3D 4MB+", "Microsoft Direct3D Hardware acceleration through Direct3D HAL"};
}

// A list of the program's as it saves it: how many entries there are,
// which is chosen, and the entries, each a name and then numbers. With
// only one entry it isn't the list the program makes now, so it looks
// for the chosen one by its name (0x448cb8, 0x448d8d) and asks nothing
// of the numbers.
std::vector<uint8_t> listOf(const char *name, size_t size) {
    std::vector<uint8_t> out(size);
    out[0] = 1;
    const std::string text = name;
    std::copy(text.begin(), text.end(), out.begin() + 8);
    return out;
}

void put32(std::vector<uint8_t> &out, size_t at, uint32_t value) {
    for (size_t i = 0; i < 4; ++i)
        out[at + i] = uint8_t(value >> (8 * i));
}

} // namespace

PlaySettings playSettings(const std::map<std::string, std::string> &settings) {
    PlaySettings out;
    if (const auto it = settings.find("renderer"); it != settings.end())
        out.renderer = it->second == "glide"      ? Renderer::kGlide
                       : it->second == "software" ? Renderer::kSoftware
                                                  : Renderer::kDirectX;
    if (const auto it = settings.find("resolution"); it != settings.end()) {
        if (it->second == "1024x768" && out.renderer != Renderer::kGlide) {
            out.width = 1024;
            out.height = 768;
        } else if (it->second == "800x600" || it->second == "1024x768") {
            out.width = 800;
            out.height = 600;
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::vector<uint8_t>>> videoValues(const PlaySettings &settings) {
    const Names names = namesOf(settings.renderer);
    // The sizes the program reads (0x448b6e to 0x448bce).
    std::vector<uint8_t> mode(32);
    put32(mode, 20, uint32_t(settings.width));
    put32(mode, 24, uint32_t(settings.height));
    put32(mode, 28, 16); // bits a pixel: all it offers
    // As its configuration leaves them: full screen, then two it always sets.
    std::vector<uint8_t> flags(12);
    put32(flags, 4, 1);
    put32(flags, 8, 1);
    return {{"Video Drivers", listOf(names.driver, 584)},
            {"Video Devices", listOf(names.device, 1288)},
            {"Video Settings", flags},
            {"Video Mode", mode}};
}

} // namespace reluva::legochess
