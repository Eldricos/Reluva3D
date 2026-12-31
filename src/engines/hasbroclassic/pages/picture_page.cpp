// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Pictures page: every picture of every .obj and .spr file, at its
// place on the screen.
//   Left/Right: previous/next picture   PageUp/PageDown: 10 at a time   Home/End: first/last
//   Up/Down: the file before/after
//   Space: play the file's pictures one after another   Z: twice the size, in the middle

#include "engines/hasbroclassic/pages/pages.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::hasbroclassic {

namespace {

constexpr uint64_t kStep = 100; // milliseconds a picture is shown when they're played, chosen to look at

class PicturePage : public Page {
public:
    PicturePage(Surface &screen, GameFiles &files) : _screen(screen), _files(files) {}

    const char *name() const override { return "Pictures"; }
    size_t count() const override { return _files.pictureFiles().size(); }
    void activate(uint64_t) override { draw(); }
    void deactivate() override { _playing = false; }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int files = int(count());
        if (key == key::kDown || key == key::kUp) {
            _file = (_file + (key == key::kDown ? 1 : files - 1)) % files;
            _picture = 0;
        } else if (key == key::kSpace) {
            _playing = !_playing;
            _shown = nowMs;
        } else if (key == 'z') {
            _twice = !_twice;
        } else if (!moveBy(key, key::kLeft, key::kRight, 10, pictures(), _picture)) {
            return;
        }
        draw();
    }

    void update(uint64_t nowMs) override {
        if (!_playing || nowMs - _shown < kStep || pictures() == 0)
            return;
        _shown = nowMs;
        _picture = (_picture + 1) % pictures();
        draw();
    }

    std::string title() const override { return "Classic Card Games pictures: " + path(); }

private:
    const std::string &path() const { return _files.pictureFiles()[size_t(_file)]; }

    int pictures() {
        const PictureFile *file = _files.pictures(path());
        return file ? int(file->pictures().size()) : 0;
    }

    void draw() {
        for (int y = 0; y < kPictureH; y += 8)
            for (int x = 0; x < kPageW; x += 8) {
                const uint8_t v = ((x / 8 + y / 8) & 1) ? 96 : 72;
                fillRect(_screen, x, y, 8, 8, {v, v, v});
            }
        const std::string where = path() + "   file " + std::to_string(_file + 1) + "/" + std::to_string(count());
        Error why;
        const PictureFile *file = _files.pictures(path(), &why);
        if (!file || file->pictures().empty()) {
            drawInfo(_screen, where, file ? "no pictures" : why.message);
            return;
        }
        const PictureInfo &at = file->pictures()[size_t(_picture)];
        image::Image img;
        why = file->decode(size_t(_picture), _files.palette(), img);
        if (_twice && at.w * 2 <= kPageW && at.h * 2 <= kPictureH)
            drawTwice(img, (kPageW - at.w * 2) / 2, (kPictureH - at.h * 2) / 2);
        else
            image::blit(_screen, img, at.x, at.y);
        drawInfo(_screen, where,
                 "picture " + std::to_string(_picture) + " of " + std::to_string(file->pictures().size()) + ", " +
                     std::to_string(at.w) + " by " + std::to_string(at.h) + " at " + std::to_string(at.x) + ", " +
                     std::to_string(at.y) + "   " + why.message);
    }

    void drawTwice(const image::Image &img, int x, int y) {
        for (int py = 0; py < img.h; ++py)
            for (int px = 0; px < img.w; ++px)
                if (const uint8_t *p = img.pixel(px, py); p[3])
                    fillRect(_screen, x + px * 2, y + py * 2, 2, 2, {p[0], p[1], p[2]});
    }

    Surface &_screen;
    GameFiles &_files;
    int _file = 0;
    int _picture = 0;
    bool _twice = false;
    bool _playing = false;
    uint64_t _shown = 0; // when the picture was, as they're played
};

} // namespace

std::unique_ptr<Page> makePicturePage(Surface &screen, GameFiles &files) {
    return std::make_unique<PicturePage>(screen, files);
}

} // namespace reluva::hasbroclassic
