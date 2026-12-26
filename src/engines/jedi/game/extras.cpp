// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/extras.h"

namespace reluva::jedi {

namespace {

constexpr const char *kPictureSize = "picture_size";
constexpr const char *kWidescreen = "widescreen";
constexpr const char *kFrameRate = "frame_rate";

/** As wide as such a screen is for its 200 rows. */
struct Width {
    const char *value;
    int pixels;
};
constexpr Width kWidths[] = {{"16:9", 356}, {"21:9", 474}};

std::string valueOf(const std::map<std::string, std::string> &settings, const char *key) {
    const auto found = settings.find(key);
    return found == settings.end() ? "" : found->second;
}

} // namespace

std::vector<GameOption> extraOptions() {
    GameOption size{kPictureSize,
                    "Picture Size",
                    "How finely the levels are drawn: at the game's own 320x200, to the pixel as it was, or in as "
                    "many more pixels. The menus, the cut scenes and the gauges are enlarged as they are.",
                    true,
                    {{"1", "As the Game (320x200)"},
                     {"2", "2x (640x400)"},
                     {"3", "3x (960x600)"},
                     {"4", "4x (1280x800)"},
                     {"6", "6x (1920x1200)"}},
                    false,
                    ""};
    GameOption wide{kWidescreen,
                    "Widescreen",
                    "The levels drawn for a wider screen, seeing more at the sides and as tall as before. The menus "
                    "and cut scenes stay as wide as they are, in the middle.",
                    true,
                    {{"off", "Off (16:10)"}, {"16:9", "16:9"}, {"21:9", "21:9"}},
                    false,
                    ""};
    GameOption rate{kFrameRate,
                    "Frame Rate",
                    "As the game: up to 73 frames a second. Or pictures between those, as many as the display shows "
                    "with VSync on, for smoother movement; what's shown is then a 70th of a second later. The game "
                    "itself runs the same.",
                    true,
                    {{"game", "As the Game (Up To 73)"}, {"display", "As the Display"}},
                    false,
                    ""};
    return {size, wide, rate};
}

ScreenSize screenSizeOf(const std::map<std::string, std::string> &settings) {
    ScreenSize size;
    const std::string scale = valueOf(settings, kPictureSize);
    for (const char *offered : {"2", "3", "4", "6"})
        if (scale == offered)
            size.scale = offered[0] - '0';
    const std::string shape = valueOf(settings, kWidescreen);
    for (const Width &width : kWidths)
        if (shape == width.value)
            size.width = width.pixels;
    return size;
}

bool isSmooth(const std::map<std::string, std::string> &settings) {
    return valueOf(settings, kFrameRate) == "display";
}

} // namespace reluva::jedi
