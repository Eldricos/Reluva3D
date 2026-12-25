// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Pictures page: every picture of every file, and the sprites on a
// background that shows where they're clear.
//   Left/Right: picture   PageUp/PageDown: 10 at a time   Home/End: first/last
//   Up/Down: file   B: background

#include "engines/noid/pages/pages.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::noid {

namespace {

constexpr int kMostZoom = 4;
constexpr Color kBackgrounds[] = {{90, 90, 120}, {0, 0, 0}, {255, 255, 255}};

class PicturePage : public Page {
public:
    PicturePage(Surface &screen, const GameData &data) : _screen(screen), _data(data) {}

    const char *name() const override { return "Pictures"; }
    void activate(uint64_t) override { draw(); }

    void handleKey(uint32_t key, uint64_t) override {
        const int files = int(_data.pictures.size()) + 2;
        switch (key) {
        case key::kRight:
            ++_picture;
            break;
        case key::kLeft:
            --_picture;
            break;
        case key::kPageDown:
            _picture += 10;
            break;
        case key::kPageUp:
            _picture -= 10;
            break;
        case key::kHome:
            _picture = 0;
            break;
        case key::kEnd:
            _picture = count() - 1;
            break;
        case key::kDown:
            _file = (_file + 1) % files;
            _picture = 0;
            break;
        case key::kUp:
            _file = (_file + files - 1) % files;
            _picture = 0;
            break;
        case 'b':
            _background = (_background + 1) % std::size(kBackgrounds);
            break;
        default:
            return;
        }
        _picture = std::clamp(_picture, 0, std::max(0, count() - 1));
        draw();
    }

private:
    // The sprites' files come after the pictures'; null for those.
    const PictureFile *file() const {
        return size_t(_file) < _data.pictures.size() ? &_data.pictures[size_t(_file)] : nullptr;
    }
    const std::vector<Sprite> &sprites() const {
        return size_t(_file) == _data.pictures.size() ? _data.player : _data.noids;
    }
    int count() const { return int(file() ? file()->pictures.size() : sprites().size()); }

    void draw() {
        fillRect(_screen, 0, 0, kPageW, kViewH, kBackgrounds[_background]);
        const std::string name =
            file() ? file()->name : (size_t(_file) == _data.pictures.size() ? "MAN.XXZ" : "NOID.XXZ");
        std::string what = "nothing in it";
        if (count()) {
            const Picture &picture = file() ? file()->pictures[size_t(_picture)] : sprites()[size_t(_picture)].picture;
            const int zoom = std::clamp(std::min(kPageW / picture.w, kViewH / picture.h), 1, kMostZoom);
            const int x = (kPageW - picture.w * zoom) / 2;
            const int y = (kViewH - picture.h * zoom) / 2;
            if (file())
                drawPicture(_screen, picture, x, y, zoom);
            else
                drawSprite(_screen, sprites()[size_t(_picture)], x, y, zoom);
            what = "picture " + std::to_string(_picture) + " of 0 to " + std::to_string(count() - 1) + ", " +
                   std::to_string(picture.w) + " by " + std::to_string(picture.h);
        }
        drawInfo(_screen, name + ": " + what,
                 "Left/Right: picture   Up/Down: file   Home/End: first/last   B: background   Tab: page");
    }

    Surface &_screen;
    const GameData &_data;
    int _file = 0;
    int _picture = 0;
    size_t _background = 0;
};

} // namespace

std::unique_ptr<Page> makePicturePage(Surface &screen, const GameData &data) {
    return std::make_unique<PicturePage>(screen, data);
}

} // namespace reluva::noid
