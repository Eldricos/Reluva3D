// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/pages/viewers.h"

#include "engines/paganitzu/formats/files.h"
#include "engines/paganitzu/formats/picture_library.h"

#include <array>
#include <cstdio>
#include <utility>

namespace reluva::paganitzu {

PicturePage::PicturePage(const Part &part, const std::filesystem::path &dir) {
    constexpr int kAcross = 10;
    for (int number = 1;; ++number) {
        std::array<char, 16> extension{};
        std::snprintf(extension.data(), extension.size(), ".%03d", number);
        const auto content = contentOf(part.number, extension.data());
        if (!content)
            break;
        const std::string name = std::string(part.prefix) + extension.data();
        std::vector<uint8_t> file;
        if (!readPartFile(part, dir, extension.data(), file))
            continue;
        if (content == Content::kEgaPictures || content == Content::kCgaPictures) {
            const Display display = content == Content::kEgaPictures ? Display::kEga : Display::kCga;
            std::vector<Surface> pictures;
            if (!readPictures(file, display, pictures))
                _pictures.push_back({name, pictureSheet(pictures, kAcross), display});
        } else if (PictureLibrary library; content == Content::kPictureLibrary && !library.open(std::move(file))) {
            for (const PictureLibrary::Entry &entry : library.entries()) {
                Surface picture;
                if (!library.read(entry, picture))
                    _pictures.push_back({name + " " + entry.name, std::move(picture),
                                         library.isCga(entry) ? Display::kCga : Display::kEga});
            }
        }
    }
}

void PicturePage::draw(Surface &screen) const {
    const Picture &shown = _pictures[_current];
    drawPicture(screen, shown.picture, shown.display);
    drawHeading(screen, std::to_string(_current + 1) + "/" + std::to_string(count()) + "  " + shown.name + "  " +
                            std::to_string(shown.picture.w) + "x" + std::to_string(shown.picture.h) +
                            (shown.display == Display::kCga ? ", CGA" : ", EGA"));
    drawKeys(screen, "Left/Right: picture");
}

} // namespace reluva::paganitzu
