// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/resources.h"

#include "common/fs.h"
#include "engines/tgb/formats/picture.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace reluva::tgb {

namespace {

const char *const kFontFolder = "common/data/fonts/";

bool endsWith(std::string_view text, std::string_view end) {
    return text.size() >= end.size() && text.substr(text.size() - end.size()) == end;
}

} // namespace

std::shared_ptr<const image::Image> Resources::picture(std::string_view name) {
    const std::string key = fs::toLower(name);
    const auto known = _pictures.find(key);
    if (known != _pictures.end())
        return known->second;
    return _pictures[key] = key.empty() ? nullptr : readPicture(name);
}

std::shared_ptr<const image::Image> Resources::readPicture(std::string_view name) const {
    // In the order that the program tries them (0x6e35fc), without .gif and .bmp, which the game has none of.
    constexpr std::string_view kExtensions[] = {"", ".jpg", ".png", ".xpng"};
    for (const std::string_view extension : kExtensions) {
        const std::string file = std::string(name) + std::string(extension);
        const std::string lower = fs::toLower(file);
        if (!endsWith(lower, ".jpg") && !endsWith(lower, ".png") && !endsWith(lower, ".xpng"))
            continue;
        std::optional<std::vector<uint8_t>> data = _files.read(file);
        if (!data)
            continue;
        auto read = std::make_shared<image::Image>();
        if (!decodePicture(std::move(*data), _key, *read))
            return read;
    }
    return nullptr;
}

const Font *Resources::font(const std::string &name, int size) {
    std::unique_ptr<Font> &kept = _fonts[{fs::toLower(name), size}];
    if (kept)
        return kept.get();
    // The original has Windows draw a font, or a letter, that the game doesn't
    // bring. Ours is from the one nearest in size, of the same name or else of
    // the first there is.
    kept = readFont(name, size);
    for (const std::string &wanted : {name, std::string("Arial")})
        for (const int nearest : sizesOf(wanted, size)) {
            const std::unique_ptr<Font> other = readFont(wanted, nearest);
            if (!other)
                continue;
            if (!kept)
                kept = std::make_unique<Font>(*other);
            else
                kept->addMissing(*other);
        }
    return kept.get();
}

std::vector<int> Resources::sizesOf(const std::string &name, int size) const {
    std::vector<int> sizes;
    const std::string start = kFontFolder + name + " ";
    for (const std::string &file : _files.matching(start + "*.uft"))
        // Not of one whose name only starts like it, "Arial Bold".
        if (const int found = std::atoi(file.c_str() + std::min(start.size(), file.size())); found > 0)
            sizes.push_back(found);
    std::stable_sort(sizes.begin(), sizes.end(),
                     [size](int a, int b) { return std::abs(a - size) < std::abs(b - size); });
    return sizes;
}

std::unique_ptr<Font> Resources::readFont(const std::string &name, int size) const {
    const std::optional<std::vector<uint8_t>> data =
        _files.read(kFontFolder + name + " " + std::to_string(size) + " (ansi).uft");
    auto font = std::make_unique<Font>();
    if (!data || font->read(*data))
        return nullptr;
    return font;
}

} // namespace reluva::tgb
