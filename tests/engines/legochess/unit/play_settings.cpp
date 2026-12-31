// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess's unit tests: the launcher's settings for it, and what the
// program is given of them in its registry.

#include "engines/legochess/play_settings.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::legochess;

namespace {

void testDefaults() {
    const PlaySettings none = playSettings({});
    CHECK(none.renderer == Renderer::kDirectX && none.width == 640 && none.height == 480);
    const PlaySettings unknown = playSettings({{"renderer", "opengl"}, {"resolution", "320x200"}});
    CHECK(unknown.renderer == Renderer::kDirectX && unknown.width == 640 && unknown.height == 480);
}

void testChoices() {
    const PlaySettings software = playSettings({{"renderer", "software"}, {"resolution", "1024x768"}});
    CHECK(software.renderer == Renderer::kSoftware && software.width == 1024 && software.height == 768);
    // The Glide plug-in lists nothing larger than 800x600.
    const PlaySettings glide = playSettings({{"renderer", "glide"}, {"resolution", "1024x768"}});
    CHECK(glide.renderer == Renderer::kGlide && glide.width == 800 && glide.height == 600);
}

uint32_t at(const std::vector<uint8_t> &data, size_t offset) {
    uint32_t value = 0;
    for (size_t i = 0; i < 4; ++i)
        value |= uint32_t(data[offset + i]) << (8 * i);
    return value;
}

// The sizes are those the program asks the registry for; it takes a value
// of another size as not there.
void testVideoValues() {
    const auto values = videoValues(playSettings({{"renderer", "glide"}, {"resolution", "800x600"}}));
    CHECK(values.size() == 4);
    const std::vector<std::pair<std::string, size_t>> expected = {
        {"Video Drivers", 584}, {"Video Devices", 1288}, {"Video Settings", 12}, {"Video Mode", 32}};
    for (size_t i = 0; i < expected.size(); ++i)
        CHECK(values[i].first == expected[i].first && values[i].second.size() == expected[i].second);
    const std::vector<uint8_t> &drivers = values[0].second;
    CHECK(at(drivers, 0) == 1 && at(drivers, 4) == 0);
    CHECK(std::string(reinterpret_cast<const char *>(drivers.data()) + 8) == "Glide Custom Driver (KLIB)");
    const std::vector<uint8_t> &mode = values[3].second;
    CHECK(at(mode, 20) == 800 && at(mode, 24) == 600 && at(mode, 28) == 16);
}

} // namespace

static const reluva::test::Suite kSuite("legochess.unit.play_settings",
                                        {
                                            {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                            {"choices", [](const std::filesystem::path &) { testChoices(); }},
                                            {"video values", [](const std::filesystem::path &) { testVideoValues(); }},
                                        });
