// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/resources.h"
#include "engines/tgb/script/machine.h"
#include "graphics/draw.h"

#include <cstdint>
#include <memory>
#include <string>

namespace reluva::tgb {

/** t2dImageMapDatablock: a picture that sprites and particles show, whole or in cells of one size. */
class ImageMap : public Object {
public:
    using Object::Object;

    /** One of its frames; the picture is null if it can't be read. */
    struct Frame {
        std::shared_ptr<const image::Image> picture;
        Rect part;
    };
    void onAdd(Machine &machine) override;

    uint32_t frameCount(Machine &machine, Resources &resources) const;
    /** By number, along the first row and then the next; past the last there's none, and the last is given. */
    Frame frame(Machine &machine, Resources &resources, uint32_t number) const;

private:
    /** Rows of cells; one of all the picture if it isn't in cells. */
    struct Cells {
        int columns = 1;
        int rows = 1;
        int width = 0;
        int height = 0;
    };
    Cells cells(Machine &machine, const image::Image &picture) const;
    std::shared_ptr<const image::Image> picture(Machine &machine, Resources &resources) const;
    std::string value(Machine &machine, const char *name) const {
        return field(machine, machine.names().add(name), {});
    }
};

/** By its name in the scripts; null for none. */
const ImageMap *findImageMap(Machine &machine, const std::string &name);

} // namespace reluva::tgb
