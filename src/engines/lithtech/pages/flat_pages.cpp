// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's flat pages: Pictures, Sprites, Fonts and Courses.

#include "engines/lithtech/pages/viewers.h"

#include "graphics/font.h"
#include "image/pcx.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <utility>

namespace reluva::lithtech {

namespace {

constexpr int kTop = 3 * font::kLineHeight; // below the words
constexpr Color kWrong{255, 120, 120};
constexpr Color kQuiet{160, 160, 160};

std::string sized(const image::Image &picture) {
    return std::to_string(picture.w) + " x " + std::to_string(picture.h);
}

// The folder a file is in, ending in '/'.
std::string folderOf(const std::string &file) {
    return file.substr(0, file.rfind('/') + 1);
}

class PicturePage : public Page {
public:
    explicit PicturePage(ViewContext &context) : Page(context, "Pictures", {".DTX", ".PCX", ".PSD"}) {}

protected:
    void show() override {
        setTitle();
        clear();
        std::vector<uint8_t> data;
        Error err = load(data);
        Texture texture;
        image::Image picture;
        const bool isTexture = file().ends_with(".DTX");
        if (!err)
            err = isTexture ? readTexture(data, texture) : image::decode(data, picture);
        if (isTexture)
            picture = texture.sizes[0];
        if (words())
            line(0, file());
        if (err) {
            line(1, err.message, kWrong);
            return;
        }
        std::string about = sized(picture);
        if (isTexture) {
            char text[100];
            std::snprintf(text, sizeof text, "; kind %#x, flags %#x%s", unsigned(texture.kind), texture.flags,
                          texture.alpha ? "; see-through (A)" : "");
            about += text;
        }
        if (words())
            line(1, about, kQuiet);
        Surface &screen = _context.screen;
        const int h = screen.h - kTop;
        if (!isTexture || !_sizes) {
            drawPicture(screen, picture, 0, kTop, screen.w, h, _seeThrough);
            return;
        }
        for (int i = 0; i < int(texture.sizes.size()); ++i)
            drawPicture(screen, texture.sizes[size_t(i)], (i % 2) * screen.w / 2, kTop + (i / 2) * h / 2, screen.w / 2,
                        h / 2, _seeThrough);
    }

    void key(uint32_t pressed) override {
        if (pressed == 's')
            _sizes = !_sizes;
        else if (pressed == 'a')
            _seeThrough = !_seeThrough;
        else
            return;
        show();
    }

private:
    bool _sizes = false;
    bool _seeThrough = true;
};

class SpritePage : public Page {
public:
    explicit SpritePage(ViewContext &context) : Page(context, "Sprites", {".SPR"}) {}

    void update(uint64_t now) override {
        if (_sprite.textures.empty())
            return;
        const uint64_t step = 1000 / std::max<uint32_t>(_sprite.rate, 1);
        if (!_stopped && now >= _next) {
            _next = now + std::max<uint64_t>(step, 1);
            _at = (_at + 1) % _sprite.textures.size();
            draw();
        }
    }

protected:
    void show() override {
        setTitle();
        _at = 0;
        _next = _context.sys.getMillis() + 1000 / std::max<uint32_t>(_sprite.rate, 1);
        _error.clear();
        std::vector<uint8_t> data;
        Error err = load(data);
        if (!err)
            err = readSprite(data, _sprite);
        if (err) {
            _sprite = Sprite{};
            _error = err.message;
        }
        draw();
    }

    void key(uint32_t pressed) override {
        if (pressed == 'p')
            _stopped = !_stopped;
    }

private:
    void draw() {
        clear();
        if (words())
            line(0, file() + ": " + std::to_string(_sprite.textures.size()) + " textures, " +
                        std::to_string(_sprite.rate) + " a second");
        if (_sprite.textures.empty()) {
            line(1, _error, kWrong);
            return;
        }
        const std::string &path = _sprite.textures[_at];
        image::Image picture;
        const Error err = readPicture(_context.files, path, picture);
        if (words() || err)
            line(1, std::to_string(_at + 1) + ": " + path + (err ? ": " + err.message : ""), err ? kWrong : kQuiet);
        if (!err)
            drawPicture(_context.screen, picture, 0, kTop, _context.screen.w, _context.screen.h - kTop);
    }

    Sprite _sprite;
    std::string _error;
    size_t _at = 0;
    uint64_t _next = 0;
    bool _stopped = false;
};

class FontPage : public Page {
public:
    explicit FontPage(ViewContext &context) : Page(context, "Fonts", {".PCF"}) {}

protected:
    void show() override {
        setTitle();
        clear();
        std::vector<uint8_t> data;
        Font font;
        Error err = load(data);
        if (!err)
            err = readFont(data, font);
        image::Image strip;
        if (!err)
            err = readStrip(font, strip);
        if (words())
            line(0, file());
        if (err) {
            line(1, err.message, kWrong);
            return;
        }
        std::string every;
        for (int c = 0; c < 256; ++c)
            if (font.letters[size_t(c)].width)
                every += char(c);
        if (words())
            line(1,
                 font.picture + ": " + std::to_string(every.size()) + " letters, " + std::to_string(font.height) +
                     " high, a space " + std::to_string(font.space) + " wide",
                 kQuiet);
        int y = drawWrapped(font, strip, every, kTop);
        y = drawWrapped(font, strip, "The quick brown fox jumps over the lazy dog.", y + int(font.height));
        drawWrapped(font, strip, "0123456789", y + int(font.height));
    }

private:
    // The picture of the letters, with what isn't drawn see-through.
    Error readStrip(const Font &font, image::Image &out) const {
        std::vector<uint8_t> data;
        if (Error err = _context.files.read(folderOf(file()) + font.picture, data))
            return err;
        std::vector<uint8_t> indices;
        if (Error err = image::decodePcx(data, out, &indices))
            return err;
        for (size_t i = 0; i < indices.size(); ++i)
            if (indices[i] == font.clear)
                out.rgba[i * 4 + 3] = 0;
        return Error::success();
    }

    // Returns the first row below it.
    int drawWrapped(const Font &font, const image::Image &strip, const std::string &text, int y) {
        Surface &screen = _context.screen;
        int x = 0;
        for (const char c : text) {
            const Font::Letter &letter = font.letters[uint8_t(c)];
            const int width = letter.width ? int(letter.width) : int(font.space);
            if (x + width > screen.w) {
                x = 0;
                y += int(font.height) + 2;
            }
            if (letter.width) {
                image::Image one;
                one.w = width;
                one.h = strip.h;
                one.rgba.resize(size_t(one.w) * size_t(one.h) * 4);
                for (int row = 0; row < one.h; ++row)
                    for (int column = 0; column < one.w && letter.x + column < strip.w; ++column)
                        std::copy_n(strip.pixel(letter.x + column, row), 4, one.pixel(column, row));
                image::blit(screen, one, x, y);
            }
            x += width;
        }
        return y + int(font.height) + 2;
    }
};

class CoursePage : public Page {
public:
    explicit CoursePage(ViewContext &context) : Page(context, "Courses", {".DEF"}) {}

protected:
    void show() override {
        setTitle();
        clear();
        std::vector<uint8_t> data;
        std::vector<CourseValue> values;
        Error err = load(data);
        if (!err)
            err = readCourse(data, values);
        line(0, file());
        if (err) {
            line(1, err.message, kWrong);
            return;
        }
        int row = 2;
        std::string logo;
        for (const auto &[name, value] : values) {
            line(row++, name + ": " + value);
            if (name == "logo")
                logo = "/" + archivePath(value);
        }
        // Only its name is given; the game knows the folder.
        for (const std::string &name : _context.files.list())
            if (!logo.empty() && name.ends_with(logo)) {
                image::Image picture;
                const int top = (row + 3) * font::kLineHeight;
                line(row + 1, name, kQuiet);
                if (!readPicture(_context.files, name, picture))
                    drawPicture(_context.screen, picture, 0, top, _context.screen.w, _context.screen.h - top);
                break;
            }
    }
};

} // namespace

Error readPicture(const RezArchive &files, const std::string &path, image::Image &out) {
    std::vector<uint8_t> data;
    if (Error err = files.read(path, data))
        return err;
    if (!archivePath(path).ends_with(".DTX"))
        return image::decode(data, out);
    Texture texture;
    if (Error err = readTexture(data, texture))
        return err;
    out = std::move(texture.sizes[0]);
    return Error::success();
}

void drawPicture(Surface &screen, const image::Image &picture, int x, int y, int w, int h, bool seeThrough) {
    if (picture.w <= 0 || picture.h <= 0)
        return;
    const float scale = std::min({float(w) / float(picture.w), float(h) / float(picture.h), 4.0f});
    const int width = std::max(1, int(float(picture.w) * scale));
    const int height = std::max(1, int(float(picture.h) * scale));
    const int left = x + (w - width) / 2;
    const int top = y + (h - height) / 2;
    for (int row = std::max(0, -top); row < height && top + row < screen.h; ++row)
        for (int column = std::max(0, -left); column < width && left + column < screen.w; ++column) {
            const uint8_t *from = picture.pixel(column * picture.w / width, row * picture.h / height);
            uint8_t *to = screen.row(top + row) + size_t(left + column) * 4;
            const int check = (column / 8 + row / 8) % 2 ? 100 : 60;
            const int opaque = seeThrough ? from[3] : 255;
            for (int c = 0; c < 3; ++c)
                to[c] = uint8_t((from[c] * opaque + check * (255 - opaque)) / 255);
            to[3] = 255;
        }
}

std::unique_ptr<Page> makePicturePage(ViewContext &context) {
    return std::make_unique<PicturePage>(context);
}

std::unique_ptr<Page> makeSpritePage(ViewContext &context) {
    return std::make_unique<SpritePage>(context);
}

std::unique_ptr<Page> makeFontPage(ViewContext &context) {
    return std::make_unique<FontPage>(context);
}

std::unique_ptr<Page> makeCoursePage(ViewContext &context) {
    return std::make_unique<CoursePage>(context);
}

} // namespace reluva::lithtech
