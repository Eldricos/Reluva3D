// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Pictures page: every picture of HD.MMP and the CD's Mummy.MMP.
//   Left/Right: previous/next picture   PageUp/PageDown: 10 at a time
//   Home/End: first/last   Up/Down: the other file
//   Z: zoom (1x, 2x, 4x)   B: background (checks, black, white)

#include "engines/scoobydoo/pages/pages.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::scoobydoo {

namespace {

class PicturePage : public Page {
public:
    PicturePage(Surface &screen, GameData &data) : _screen(screen), _data(data) {}

    const char *name() const override { return "pictures"; }

    size_t count() const override {
        size_t n = 0;
        for (const GameFile<PictureFile> &f : _data.pictureFiles())
            n += f.file.pictures().size();
        return n;
    }

    void activate(uint64_t) override { draw(); }

    void handleKey(uint32_t key, uint64_t) override {
        const auto &files = _data.pictureFiles();
        const int n = int(files[size_t(_file)].file.pictures().size());
        switch (key) {
        case key::kRight:
            _picture = std::min(n - 1, _picture + 1);
            break;
        case key::kLeft:
            _picture = std::max(0, _picture - 1);
            break;
        case key::kPageDown:
            _picture = std::min(n - 1, _picture + 10);
            break;
        case key::kPageUp:
            _picture = std::max(0, _picture - 10);
            break;
        case key::kHome:
            _picture = 0;
            break;
        case key::kEnd:
            _picture = n - 1;
            break;
        case key::kDown:
        case key::kUp:
            _file = (_file + (key == key::kDown ? 1 : int(files.size()) - 1)) % int(files.size());
            _picture = 0;
            break;
        case 'z':
            _zoom = _zoom == 4 ? 1 : _zoom * 2;
            break;
        case 'b':
            _background = (_background + 1) % 3;
            break;
        default:
            return;
        }
        draw();
    }

    std::string title() const override { return _title; }

private:
    void draw() {
        if (_background == 0)
            drawCheckerboard(_screen, kPictureH);
        else
            fillRect(_screen, 0, 0, kPageW, kPictureH, _background == 1 ? Color{0, 0, 0} : Color{255, 255, 255});
        const GameFile<PictureFile> &f = _data.pictureFiles()[size_t(_file)];
        const std::string &entryName = f.file.resources().entries()[size_t(_picture)].name;
        const PictureInfo &info = f.file.pictures()[size_t(_picture)];
        Error why;
        const image::Image *img = _data.picture({uint16_t(_picture), f.file.fileNumber()}, &why);
        std::string detail;
        if (!img) {
            detail = why.message;
        } else {
            // The zoom shrunk to fit, the picture in the middle.
            int z = _zoom;
            while (z > 1 && (img->w * z > kPageW || img->h * z > kPictureH))
                z /= 2;
            drawImage(_screen, *img, (kPageW - img->w * z) / 2, (kPictureH - img->h * z) / 2, z);
            detail = std::to_string(img->w) + " by " + std::to_string(img->h) + ", kind " + std::to_string(info.kind) +
                     ", flags " + std::to_string(info.flags) + (info.unpackedSize ? ", packed" : "") +
                     (z > 1 ? ", zoom " + std::to_string(z) + "x" : "");
        }
        drawInfo(_screen,
                 "#" + std::to_string(_picture) + " " + entryName + "   " + std::to_string(_picture + 1) + "/" +
                     std::to_string(f.file.pictures().size()) + " in " + f.name + " (file " +
                     std::to_string(f.file.fileNumber()) + ")",
                 detail);
        _title = "Jinx at the Sphinx pictures: " + f.name + " " + entryName;
    }

    Surface &_screen;
    GameData &_data;
    int _file = 0;
    int _picture = 0;
    int _zoom = 1;
    int _background = 0;
    std::string _title;
};

} // namespace

std::unique_ptr<Page> makePicturePage(Surface &screen, GameData &data) {
    return std::make_unique<PicturePage>(screen, data);
}

} // namespace reluva::scoobydoo
