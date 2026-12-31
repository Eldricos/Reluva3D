// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/host/certificates.h"

#include "common/stream.h"
#include "image/image.h"

#include <string>
#include <system_error>

namespace reluva::legochess {

Error keepCertificate(const std::filesystem::path &folder, const std::vector<uint32_t> &pixels, int width, int height,
                      std::filesystem::path &file) {
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    for (int n = 1; n == 1 || std::filesystem::exists(file, ec); ++n)
        file = folder / ("certificate-" + std::to_string(n) + ".png");
    image::Image picture;
    picture.w = width;
    picture.h = height;
    picture.rgba.reserve(pixels.size() * 4);
    for (const uint32_t v : pixels)
        for (const uint32_t part : {v >> 16, v >> 8, v, 0xffu})
            picture.rgba.push_back(uint8_t(part));
    if (!writeFile(file, image::encodePng(picture)))
        return Error::fail("The certificate can't be kept in " + folder.string());
    return Error::success();
}

} // namespace reluva::legochess
