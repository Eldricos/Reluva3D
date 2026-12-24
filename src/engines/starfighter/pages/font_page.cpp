// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Fonts page: each font's letters, set out as the game's text would be.

#include "common/text.h"
#include "engines/starfighter/formats/tables.h"
#include "engines/starfighter/pages/pages.h"

#include <cmath>

namespace reluva::starfighter {

namespace {

class FontPage : public Page {
public:
    FontPage(Surface &screen, const GameData &data) : Page(screen, data) {
        for (const GameData::File *file : data.filesEnding(".font")) {
            _files.push_back(file);
            _names.push_back(file->name);
        }
    }

    const char *name() const override { return "Fonts"; }

protected:
    Error load(size_t index, uint64_t) override {
        std::string text;
        if (Error err = data().readText(*_files[index], text))
            return err;
        if (Error err = readFont(text, _font))
            return err;
        _pictures.clear();
        for (const std::string &name : _font.pictures) {
            std::vector<uint8_t> bytes;
            const GameData::File *file = data().find(name);
            if (!file)
                return Error::fail(name + " isn't in the packfiles");
            if (Error err = data().read(*file, bytes))
                return err;
            if (Error err = image::decode(bytes, _pictures.emplace_back()))
                return Error::fail(name + ": " + err.message);
        }
        return Error::success();
    }

    void draw(Surface &view, uint64_t, std::string &line1, std::string &) override {
        fillRect(view, 0, 0, view.w, view.h, {40, 44, 60});
        int x = 8;
        int y = 8;
        for (const Font::Letter &letter : _font.letters) {
            const image::Image &img = _pictures[letter.picture];
            const int left = int(std::lround(letter.left * float(img.w)));
            const int top = int(std::lround(letter.top * float(img.h)));
            const int w = int(std::lround(letter.right * float(img.w))) - left;
            const int h = int(std::lround(letter.bottom * float(img.h))) - top;
            if (x + w > view.w - 8) {
                x = 8;
                y += _font.height + 4;
            }
            x += letter.before;
            if (w > 0 && h > 0 && left >= 0 && top >= 0 && left + w <= img.w && top + h <= img.h) {
                image::Image piece{w, h, {}};
                piece.rgba.reserve(size_t(w) * size_t(h) * 4);
                for (int row = 0; row < h; ++row)
                    piece.rgba.insert(piece.rgba.end(), img.pixel(left, top + row),
                                      img.pixel(left, top + row) + size_t(w) * 4);
                image::blit(view, piece, x, y);
            }
            x += letter.width + letter.after;
        }
        line1 = text::format("%d high, %zu letters, %zu pictures", _font.height, _font.letters.size(),
                             _font.pictures.size());
    }

private:
    std::vector<const GameData::File *> _files;
    Font _font;
    std::vector<image::Image> _pictures;
};

} // namespace

std::unique_ptr<Page> makeFontPage(Surface &screen, const GameData &data) {
    return std::make_unique<FontPage>(screen, data);
}

} // namespace reluva::starfighter
