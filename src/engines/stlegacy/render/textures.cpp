// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/textures.h"

#include "common/text.h"
#include "image/dds.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

Error loadPicture(const GameFiles &files, const std::string &path, image::Image &out, uint32_t maxSize) {
    out = image::Image{};
    std::vector<uint8_t> bytes;
    if (Error err = files.read(path, bytes))
        return err;
    if (!image::dds::isDds(bytes))
        return image::decode(bytes, out);
    image::dds::Texture tex;
    if (Error err = image::dds::read(bytes, tex))
        return err;
    uint32_t level = 0;
    while (maxSize && level + 1 < tex.levels && (tex.at(0, level).width > maxSize || tex.at(0, level).height > maxSize))
        ++level;
    std::vector<uint8_t> rgba;
    if (Error err = image::dds::decode(bytes, tex, 0, level, rgba))
        return err;
    const image::dds::Level &l = tex.at(0, level);
    out.w = int(l.width);
    // A volume's slices come one under another; the first is enough here.
    out.h = int(l.height);
    rgba.resize(size_t(out.w) * size_t(out.h) * 4);
    out.rgba = std::move(rgba);
    return Error::success();
}

const image::Image *TextureCache::find(const std::string &name) {
    const std::string key = text::toLower(name);
    auto it = _cache.find(key);
    if (it == _cache.end()) {
        std::unique_ptr<image::Image> img;
        // A name may come with its extension: the program's search adds its own.
        std::string bare = name;
        const size_t dot = bare.rfind('.');
        if (dot != std::string::npos && bare.find('/', dot) == std::string::npos)
            bare.resize(dot);
        if (const std::optional<std::string> path = _files.findTexture(bare)) {
            img = std::make_unique<image::Image>();
            if (loadPicture(_files, *path, *img, _maxSize) || img->w == 0)
                img.reset();
        }
        it = _cache.emplace(key, std::move(img)).first;
    }
    return it->second.get();
}

size_t TextureCache::missing() const {
    return size_t(std::count_if(_cache.begin(), _cache.end(), [](const auto &e) { return !e.second; }));
}

} // namespace reluva::stlegacy
