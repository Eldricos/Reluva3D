// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Pictures page: every picture of the game's files, in its colours.
//   Left/Right: previous/next   Home/End: first/last   Up/Down: file
//   Page Up/Page Down: previous/next set in the file, or 10 on
//   Z: size   B: see-through, over checks, or as it is

#include "engines/carmen/pages/pages.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::carmen {

namespace {

constexpr int kLargestScale = 4;
constexpr int kCheck = 8;

class PicturePage : public Page {
public:
    explicit PicturePage(const GameData &data) : _data(data) {
        for (const Resource &resource : data.resources())
            if (resource.kind == ResourceKind::kPicture)
                _pictures.push_back(resource);
    }

    const char *name() const override { return "Pictures"; }

    void handleKey(uint32_t key) override {
        if (_pictures.empty() || stepThrough(key, int(_pictures.size()), _current))
            return;
        switch (key) {
        case key::kUp:
        case key::kDown:
            skip(key == key::kDown, [](const Resource &a, const Resource &b) { return a.file == b.file; });
            break;
        case key::kPageUp:
        case key::kPageDown:
            if (!_pictures[size_t(_current)].set) {
                const int by = key == key::kPageDown ? 10 : -10;
                _current = std::clamp(_current + by, 0, int(_pictures.size()) - 1);
                break;
            }
            skip(key == key::kPageDown,
                 [](const Resource &a, const Resource &b) { return a.file == b.file && a.set == b.set; });
            break;
        case 'z':
            _scale = _scale == kLargestScale ? 1 : _scale * 2;
            break;
        case 'b':
            _seeThrough = !_seeThrough;
            break;
        default:
            break;
        }
    }

    void draw(Surface &screen) override {
        for (int y = 0; y < kViewH; y += kCheck)
            for (int x = 0; x < kPageW; x += kCheck) {
                const uint8_t v = (x / kCheck + y / kCheck) % 2 ? 96 : 72;
                fillRect(screen, {x, y, x + kCheck, std::min(kViewH, y + kCheck)}, {v, v, v});
            }
        if (_pictures.empty()) {
            drawInfo(screen, "No pictures", "");
            return;
        }
        const Resource &resource = _pictures[size_t(_current)];
        Picture picture;
        std::string about;
        if (Error err = readPicture(_data.bytes(resource), picture)) {
            about = err.message;
        } else {
            int scale = _scale;
            while (scale > 1 && (picture.width * scale > kPageW || picture.height * scale > kViewH))
                scale /= 2;
            drawImage(screen, toImage(picture, _data.colorsOf(resource), _seeThrough),
                      (kPageW - picture.width * scale) / 2, (kViewH - picture.height * scale) / 2, scale);
            about = std::to_string(picture.width) + " x " + std::to_string(picture.height) +
                    (picture.bits == 1 ? ", a shape" : "") + ", packing " + std::to_string(picture.packing) +
                    ", shown " + std::to_string(scale) + "x" + (_seeThrough ? ", see-through" : "");
        }
        drawInfo(screen,
                 std::string(dataFileName(resource.file)) + " " + std::to_string(resource.id) +
                     (resource.set ? ", in set " + std::to_string(resource.set) : "") + "   " +
                     std::to_string(_current + 1) + "/" + std::to_string(_pictures.size()) + "   " + about,
                 "Left/Right: picture   Page Up/Down: set   Up/Down: file   Z: size   B: see-through   Tab: next page");
    }

private:
    // To the first picture that isn't alike the current one, that way, or the first of those before it.
    template<typename Alike>
    void skip(bool on, Alike alike) {
        const auto same = [&](int a, int b) { return alike(_pictures[size_t(a)], _pictures[size_t(b)]); };
        const int from = _current;
        const int last = int(_pictures.size()) - 1;
        if (on) {
            while (_current < last && same(_current, from))
                ++_current;
            if (same(_current, from))
                _current = from;
            return;
        }
        while (_current > 0 && same(_current, from))
            --_current;
        while (_current > 0 && same(_current - 1, _current))
            --_current;
    }

    const GameData &_data;
    std::vector<Resource> _pictures;
    int _current = 0;
    int _scale = 2;
    bool _seeThrough = false;
};

} // namespace

std::unique_ptr<Page> makePicturePage(const GameData &data) {
    return std::make_unique<PicturePage>(data);
}

} // namespace reluva::carmen
