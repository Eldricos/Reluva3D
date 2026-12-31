// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of pictures: those on their own, the sprites, and the
// models' and landscapes' textures.

#include "common/events.h"
#include "engines/factor5/formats/bitmap.h"
#include "engines/factor5/formats/landscape.h"
#include "engines/factor5/formats/materials.h"
#include "engines/factor5/formats/picture.h"
#include "engines/factor5/pages/pages.h"
#include "image/image.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::factor5 {

namespace {

constexpr int kMaxScale = 4;

/** What a file has to show: its pictures, and their names when it gives them. */
struct Pictures {
    std::vector<image::Image> images;
    std::vector<std::string> names;
};

Error load(const GameFile &file, Pictures &out) {
    std::vector<uint8_t> bytes;
    if (Error err = file.archive->read(file.name, bytes))
        return err;
    const auto named = [&out](std::vector<NamedPicture> &pictures) {
        for (NamedPicture &picture : pictures) {
            out.images.push_back(std::move(picture.image));
            out.names.push_back(std::move(picture.name));
        }
    };
    if (file.kind == FileKind::kSprites) {
        std::vector<NamedPicture> sprites;
        if (Error err = parseSprites(bytes, sprites))
            return err;
        named(sprites);
    } else if (file.kind == FileKind::kMaterials) {
        MaterialSet set;
        if (Error err = parseMaterials(bytes, set))
            return err;
        named(set.textures);
    } else if (file.kind == FileKind::kLandscapeTextures) {
        return parseLandscapeTextures(bytes, out.images);
    } else {
        out.images.resize(1);
        if (file.kind == FileKind::kBitmap)
            return parseBitmap(bytes, out.images[0]);
        PixelLayout layout;
        if (file.kind == FileKind::kPicture && !parsePicture(bytes, out.images[0], layout))
            return Error::success();
        return image::decode(bytes, out.images[0]); // most backdrops are JPEGs
    }
    return Error::success();
}

// Each of an image's pixels `scale` times, or one in -scale of them.
image::Image scaled(const image::Image &img, int scale) {
    if (scale == 1)
        return img;
    const auto size = [scale](int side) { return scale > 0 ? side * scale : std::max(1, side / -scale); };
    const auto from = [scale](int at) { return scale > 0 ? at / scale : at * -scale; };
    image::Image out;
    out.w = size(img.w);
    out.h = size(img.h);
    out.rgba.resize(size_t(out.w) * size_t(out.h) * 4);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x)
            std::copy_n(img.pixel(from(x), from(y)), 4, out.pixel(x, y));
    return out;
}

// Draws the images left to right and wrapping, from `first`. @return How
// many of them the page has room for.
size_t drawImages(Surface &screen, const std::vector<image::Image> &images, size_t first, int scale) {
    int x = kViewerGap;
    int y = kViewerGap;
    int row = 0;
    size_t shown = 0;
    for (size_t i = first; i < images.size(); ++i, ++shown) {
        const image::Image img = scaled(images[i], scale);
        if (x + img.w > kViewerW - kViewerGap && x > kViewerGap) {
            x = kViewerGap;
            y += row + kViewerGap;
            row = 0;
        }
        if (y + img.h > kViewerArea && shown > 0)
            break;
        image::blit(screen, img, x, y);
        x += img.w + kViewerGap;
        row = std::max(row, img.h);
    }
    return shown;
}

/** The pictures of some kinds of file, as large as they fit; Up and Down step through a file with many. */
class PicturePage : public Page {
public:
    PicturePage(const ViewerData &data, const char *name, std::initializer_list<FileKind> kinds)
        : _name(name), _files(filesOf(data.files, kinds)) {
        // A model may have materials without a texture among them.
        if (std::find(kinds.begin(), kinds.end(), FileKind::kMaterials) != kinds.end())
            std::erase_if(_files, [](const GameFile &file) {
                Pictures pictures;
                return !load(file, pictures) && pictures.images.empty();
            });
    }

    const char *name() const override { return _name; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, Up/Down: more of the file, B: background"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            _first = 0;
            return true;
        }
        if (pressed == 'b')
            _light = !_light;
        else if (pressed == key::kDown)
            _first += _shown;
        else if (pressed == key::kUp)
            _first -= std::min(_first, std::max<size_t>(_shown, 1));
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        const Color background = _light ? Color{190, 190, 200} : kViewerBackground;
        fillRect(screen, 0, 0, screen.w, screen.h, background);
        const GameFile &file = _files[_index];
        const std::string line = placeText(_index, _files.size(), file.name);
        Pictures pictures;
        if (Error err = load(file, pictures)) {
            drawStatus(screen, line + "  " + err.message);
            return;
        }
        const size_t total = pictures.images.size();
        if (_first >= total)
            _first = 0;
        int scale = kMaxScale;
        for (;; --scale) {
            if (scale == 0)
                scale = -2; // half the size comes after the whole
            fillRect(screen, 0, 0, screen.w, screen.h, background);
            _shown = drawImages(screen, pictures.images, _first, scale);
            const image::Image &img = pictures.images[_first];
            const int over = scale > 0 ? 1 : -scale;
            const int times = std::max(scale, 1);
            const bool fits = img.w * times / over <= kViewerW && img.h * times / over <= kViewerArea;
            if ((fits && _shown == total - _first) || (fits && scale <= 1) || scale <= -16)
                break;
        }
        const image::Image &img = pictures.images[_first];
        std::string info = "  " + std::to_string(img.w) + "x" + std::to_string(img.h);
        if (total > 1)
            info += ", " + std::to_string(_first + 1) + " to " + std::to_string(_first + _shown) + " of " +
                    std::to_string(total);
        if (!pictures.names.empty())
            info += ", " + pictures.names[_first];
        info += scale < 0 ? ", shown 1/" + std::to_string(-scale) : ", shown x" + std::to_string(scale);
        drawStatus(screen, line + info);
    }

private:
    const char *_name;
    std::vector<GameFile> _files;
    size_t _index = 0;
    size_t _first = 0; // of the file's pictures, the first drawn
    size_t _shown = 0;
    bool _light = false;
};

} // namespace

std::vector<std::unique_ptr<Page>> makePicturePages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(std::make_unique<PicturePage>(
        data, "Pictures", std::initializer_list<FileKind>{FileKind::kPicture, FileKind::kImage, FileKind::kBitmap}));
    pages.push_back(
        std::make_unique<PicturePage>(data, "Sprites", std::initializer_list<FileKind>{FileKind::kSprites}));
    pages.push_back(
        std::make_unique<PicturePage>(data, "Textures", std::initializer_list<FileKind>{FileKind::kMaterials}));
    pages.push_back(std::make_unique<PicturePage>(data, "Landscape Textures",
                                                  std::initializer_list<FileKind>{FileKind::kLandscapeTextures}));
    return pages;
}

} // namespace reluva::factor5
