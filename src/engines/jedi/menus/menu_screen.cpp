// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/menus/menu_screen.h"

#include "engines/jedi/enlarged.h"
#include "engines/jedi/formats/archives.h"

#include <algorithm>
#include <limits>

namespace reluva::jedi {

namespace {

constexpr const char *kMenuArchive = "menu.lfd";
constexpr const char *kAgentArchive = "agentmnu.lfd";
constexpr const char *kColors = "menu.PLTT";
constexpr const char *kKeyList = "HOTKEYS.MSG";
constexpr int kPointerSize = 16;

struct PictureFile {
    const char *archive;
    const char *name;
    size_t least; // how many its menu uses
};

// By MenuPictures.
constexpr PictureFile kPictureFiles[] = {
    {kAgentArchive, "agentmnu.ANIM", 14}, {kAgentArchive, "agentdlg.ANIM", 12}, {kMenuArchive, "escmenu.ANIM", 11},
    {kMenuArchive, "yesno.ANIM", 11},     {kMenuArchive, "config.ANIM", 52},    {kMenuArchive, "joycalib.ANIM", 11},
    {kMenuArchive, "okaydlg.ANIM", 4},    {kMenuArchive, "pda.ANIM", 32},
};
static_assert(std::size(kPictureFiles) == size_t(MenuPictures::kCount));

// By MenuColor but for the messages', which the palette has at a fixed place:
// the original asks for these and takes the palette's nearest (0xb26e6).
constexpr Color kWantedColors[] = {{126, 126, 126}, {255, 255, 255}, {0, 126, 0},
                                   {0, 84, 0},      {168, 168, 168}, {84, 84, 84}};
constexpr int kMessageColor = 15;

Error openArchive(const GameFiles &files, const char *name, LfdArchive &out) {
    const auto *path = files.findLfd(name);
    return path ? out.open(*path) : Error::fail(std::string(name) + " isn't there");
}

template<typename Files, typename Parse, typename Out>
Error read(const Files &from, const char *name, Parse parse, Out &out) {
    std::vector<uint8_t> data;
    Error err = from.read(name, data);
    if (!err)
        err = parse(data, out);
    return err ? Error::fail(std::string(name) + ": " + err.message) : err;
}

Colors vgaOf(const PartialPalette &colors) {
    Colors vga{};
    for (size_t i = 0; i < colors.colors.size() && (size_t(colors.first) + i) * 3 < vga.size(); ++i) {
        const size_t entry = (size_t(colors.first) + i) * 3;
        vga[entry] = colors.colors[i].r >> 2;
        vga[entry + 1] = colors.colors[i].g >> 2;
        vga[entry + 2] = colors.colors[i].b >> 2;
    }
    return vga;
}

} // namespace

void Canvas::draw(const Delta &picture, int x, int y) {
    picture.draw(_pixels, kScreenWidth, kScreenHeight, {x, y, std::nullopt});
}

void Canvas::fill(const Area &area, uint8_t color) {
    const int left = std::max(area.left, 0);
    const int right = std::min(area.right, kScreenWidth);
    for (int y = std::max(area.top, 0); y < std::min(area.bottom, kScreenHeight) && left < right; ++y)
        std::fill_n(&_pixels[size_t(y) * kScreenWidth + size_t(left)], right - left, color);
}

void Canvas::write(int x, int y, std::string_view text, uint8_t color) {
    for (const char c : text) {
        const Font::Glyph *glyph = _font.find(c);
        if (!glyph)
            continue;
        for (int row = 0; row < _font.height; ++row)
            for (int column = 0; column < glyph->w; ++column)
                if (glyph->pixels[size_t(row) * size_t(glyph->w) + size_t(column)])
                    fill({x + column, y + row, x + column + 1, y + row + 1}, color);
        x += glyph->w + 1;
    }
}

void Canvas::put(int x, int y, const std::vector<uint8_t> &pixels, int w) {
    for (size_t i = 0; i < pixels.size(); ++i) {
        const int column = x + int(i) % w;
        const int row = y + int(i) / w;
        if (column >= 0 && column < kScreenWidth && row >= 0 && row < kScreenHeight)
            _pixels[size_t(row) * kScreenWidth + size_t(column)] = pixels[i];
    }
}

void Canvas::copy(const Canvas &from, const Area &area) {
    const int left = std::max(area.left, 0);
    const int right = std::min(area.right, kScreenWidth);
    for (int y = std::max(area.top, 0); y < std::min(area.bottom, kScreenHeight) && left < right; ++y) {
        const size_t at = size_t(y) * kScreenWidth + size_t(left);
        std::copy_n(&from._pixels[at], right - left, &_pixels[at]);
    }
}

MenuScreen::MenuScreen(System &system, const GameFiles &files, const std::map<std::string, std::string> &bindings,
                       const ScreenSize &size)
    : _system(system), _files(files), _size(size), _pad(bindings) {
}

Error MenuScreen::open() {
    if (Error err = openPictures())
        return err;
    return read(_files, kKeyList, parseMessages, _keys);
}

Error MenuScreen::openPictures() {
    LfdArchive menus;
    LfdArchive agents;
    if (Error err = openArchive(_files, kMenuArchive, menus))
        return err;
    if (Error err = openArchive(_files, kAgentArchive, agents))
        return err;
    for (size_t i = 0; i < _pictures.size(); ++i) {
        const PictureFile &file = kPictureFiles[i];
        if (Error err = read(file.archive == kMenuArchive ? menus : agents, file.name, parseAnimation, _pictures[i]))
            return err;
        if (_pictures[i].size() < file.least)
            return Error::fail(std::string(file.name) + ": some of its pictures are missing");
    }
    if (Error err = read(menus, "font8.FONT", parseMenuFont, _font))
        return err;
    if (Error err = read(menus, kColors, parsePartialPalette, _menuColors))
        return err;
    Delta &pointer = _pointerPicture;
    if (Error err = read(menus, "cursor.DELT", parseDelta, pointer))
        return err;

    Palette palette;
    palette.loadVga(vgaOf(_menuColors).data());
    // The original draws it with whatever palette there is, but all of them
    // have its colours alike.
    _pointer.w = _pointer.h = kPointerSize;
    _pointer.rgba.assign(size_t(kPointerSize) * kPointerSize * 4, 0);
    for (const Delta::Run &run : pointer.runs) {
        for (size_t i = 0; i < run.count; ++i) {
            const int x = run.x + int(i);
            if (x < 0 || x >= kPointerSize || run.y < 0 || run.y >= kPointerSize)
                continue;
            const Color c = palette.colors()[pointer.pixels[run.first + i]];
            std::ranges::copy(std::array<uint8_t, 4>{c.r, c.g, c.b, 255}, _pointer.pixel(x, run.y));
        }
    }
    _pointer = cursor::scaled(_pointer, float(_size.scale));
    return Error::success();
}

bool MenuScreen::isKeyOf(uint32_t key, int button) const {
    const auto keys = std::ranges::find(_keys, button, &Message::number);
    if (keys == _keys.end())
        return false;
    const std::string_view text = keys->text;
    for (size_t i = 0; i < text.size(); ++i) {
        // One that isn't a letter is its number, as in "<27>".
        uint32_t listed = uint8_t(text[i]);
        const size_t end = text[i] == '<' ? text.find('>', i) : std::string_view::npos;
        if (end != std::string_view::npos) {
            listed = 0;
            for (++i; i < end; ++i)
                listed = listed * 10 + uint32_t(text[i] - '0');
        }
        if (listed == key)
            return true;
    }
    return false;
}

void MenuScreen::useColors(const PartialPalette &colors) {
    const Colors vga = vgaOf(colors);
    Palette palette;
    palette.loadVga(vga.data());
    _system.setPalette(palette.colors().data(), 0, 256);
    _isShown = false;

    const auto nearestTo = [&vga](const Color &wanted) {
        uint8_t found = 0;
        int nearest = std::numeric_limits<int>::max();
        for (int entry = 0; entry < 256; ++entry) {
            const int r = vga[size_t(entry) * 3] - (wanted.r >> 2);
            const int g = vga[size_t(entry) * 3 + 1] - (wanted.g >> 2);
            const int b = vga[size_t(entry) * 3 + 2] - (wanted.b >> 2);
            const int distance = r * r + g * g + b * b;
            if (distance < nearest) {
                nearest = distance;
                found = uint8_t(entry);
            }
        }
        return found;
    };
    for (size_t i = 0; i < std::size(kWantedColors); ++i)
        _colors[i] = nearestTo(kWantedColors[i]);
    _black = nearestTo({});
    _colors[size_t(MenuColor::kMessage)] = kMessageColor;
}

void MenuScreen::showPointer(bool shown) {
    _hasPointer = shown;
    _drawsPointer = false;
    _pad.release();
    _system.setMouseCursor(shown ? &_pointer : nullptr);
    _system.setMouseCursorVisible(shown);
    // The mouse stays in the window in a mission, and is free in the menus.
    _system.setMouseConfinementAllowed(!shown);
}

void MenuScreen::drawPointer(bool isOurs) {
    if (_drawsPointer == isOurs)
        return;
    _drawsPointer = isOurs;
    _isShown = false;
    _system.setMouseCursorVisible(!isOurs);
}

bool MenuScreen::poll(Event &event) {
    if (_left)
        return false;
    if (!_system.pollEvent(event)) {
        if (!_hasPointer)
            return false;
        GamepadState pad;
        const bool isThere = _system.readGamepad(pad);
        _pad.read(isThere ? &pad : nullptr, now());
        if (!_pad.poll(event))
            return false;
        if (event.type == EventType::kMouseMove) {
            drawPointer(true);
            _pointerX = event.mouseX;
            _pointerY = event.mouseY;
        }
        return true;
    }
    event.mouseX = (event.mouseX - _size.left()) / _size.scale;
    event.mouseY /= _size.scale;
    event.moveX /= float(_size.scale);
    event.moveY /= float(_size.scale);
    if (_hasPointer) {
        _pad.handle(event);
        if (event.type == EventType::kMouseMove)
            drawPointer(false);
    }
    _left = event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher;
    if (event.type == EventType::kKeyDown && event.key == key::kKpEnter)
        event.key = key::kReturn;
    return !_left;
}

std::vector<uint8_t> MenuScreen::withPointer(const std::vector<uint8_t> &pixels) const {
    std::vector<uint8_t> all = pixels;
    if (_drawsPointer)
        _pointerPicture.draw(all, kScreenWidth, kScreenHeight, {_pointerX, _pointerY, std::nullopt});
    return all;
}

void MenuScreen::present(const std::vector<uint8_t> &pixels) {
    Surface screen;
    screen.create(_size.w(), _size.h(), PixelFormat::kCLUT8);
    putInMiddle(withPointer(pixels), _size, _black, screen);
    presentWhole(screen);
}

void MenuScreen::present(const std::vector<uint8_t> &onOne, const std::vector<uint8_t> &onOther) {
    const std::vector<uint8_t> one = withPointer(onOne);
    const std::vector<uint8_t> other = withPointer(onOther);
    Surface screen;
    screen.create(_size.w(), _size.h(), PixelFormat::kCLUT8);
    std::copy_n(_backdrop.begin(), std::min(_backdrop.size(), screen.pixels.size()), screen.pixels.begin());
    const int left = (_size.width - kScreenWidth) / 2;
    for (int y = 0; y < kScreenHeight; ++y) {
        for (int x = 0; x < kScreenWidth; ++x) {
            const size_t at = size_t(y) * kScreenWidth + size_t(x);
            if (one[at] == other[at])
                putPixel(screen, _size.scale, left + x, y, one[at]);
        }
    }
    presentWhole(screen);
}

void MenuScreen::presentWhole(const Surface &picture) {
    if (_isShown && _shown.pixels == picture.pixels)
        return;
    _shown = picture;
    _isShown = true;
    _system.updateScreen(_shown);
}

} // namespace reluva::jedi
