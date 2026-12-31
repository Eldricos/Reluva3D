// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/scene/image_map.h"

#include "common/fs.h"
#include "engines/tgb/script/objects.h"
#include "engines/tgb/script/values.h"

#include <algorithm>

namespace reluva::tgb {

void ImageMap::onAdd(Machine &machine) {
    // Its file's name becomes one of the program's names. The game's list
    // shows an item called "key" as "Key" because its picture was named first.
    const std::string file = value(machine, "imageName");
    machine.names().add(std::string_view(file).substr(file.rfind('/') + 1));
}

std::shared_ptr<const image::Image> ImageMap::picture(Machine &machine, Resources &resources) const {
    return resources.picture(value(machine, "imageName"));
}

ImageMap::Cells ImageMap::cells(Machine &machine, const image::Image &picture) const {
    const Cells whole{1, 1, picture.w, picture.h};
    if (fs::toLower(value(machine, "imageMode")) != "cell")
        return whole;
    const int width = textInteger(value(machine, "cellWidth"));
    const int height = textInteger(value(machine, "cellHeight"));
    if (width <= 0 || height <= 0 || width > picture.w || height > picture.h)
        return whole;
    return {picture.w / width, picture.h / height, width, height};
}

uint32_t ImageMap::frameCount(Machine &machine, Resources &resources) const {
    const auto picture = this->picture(machine, resources);
    if (!picture)
        return 0;
    const Cells cells = this->cells(machine, *picture);
    return uint32_t(cells.columns) * uint32_t(cells.rows);
}

ImageMap::Frame ImageMap::frame(Machine &machine, Resources &resources, uint32_t number) const {
    Frame frame{picture(machine, resources), {}};
    if (!frame.picture)
        return frame;
    const Cells cells = this->cells(machine, *frame.picture);
    const int at = int(std::min(number, uint32_t(cells.columns * cells.rows - 1)));
    const int left = at % cells.columns * cells.width;
    const int top = at / cells.columns * cells.height;
    frame.part = Rect(left, top, left + cells.width, top + cells.height);
    return frame;
}

const ImageMap *findImageMap(Machine &machine, const std::string &name) {
    return name.empty() ? nullptr : dynamic_cast<const ImageMap *>(machine.objects().find(name));
}

} // namespace reluva::tgb
