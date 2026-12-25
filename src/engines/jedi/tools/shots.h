// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Pictures of what the game shows, played without a window: for
// reluva-tool's commands.

#include "common/headless_system.h"
#include "image/image.h"

#include <array>
#include <filesystem>

namespace reluva::jedi {

/** A HeadlessSystem that keeps the last picture shown. */
class ShotSystem : public HeadlessSystem {
public:
    void setPalette(const Color *colors, int start, int count) override;
    void updateScreen(const Surface &screen) override;

    /** The picture, with the pointer at (x, y) if it's shown. */
    image::Image picture(int x = 0, int y = 0) const;
    /** Writes it as a PNG. */
    static void write(const std::filesystem::path &file, const image::Image &picture);

protected:
    const std::array<Color, 256> &palette() const { return _palette; }

private:
    std::array<Color, 256> _palette{};
    Surface _screen;
};

} // namespace reluva::jedi
