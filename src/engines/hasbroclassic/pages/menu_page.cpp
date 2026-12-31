// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Menus page: each menu as its script describes it, with its pictures
// and texts in their places, and under it what the script says of a part.
//   Left/Right: previous/next menu   PageUp/PageDown: 10 at a time   Home/End: first/last
//   Up/Down: the part before/after, outlined   A: the parts that aren't active too

#include "engines/hasbroclassic/pages/pages.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::hasbroclassic {

namespace {

constexpr int kButton = 50; // the type of part whose text is black

class MenuPage : public Page {
public:
    MenuPage(Surface &screen, GameFiles &files) : _screen(screen), _files(files) {}

    const char *name() const override { return "Menus"; }
    size_t count() const override { return _files.menus().menus.size(); }
    void activate(uint64_t) override { draw(); }

    void handleKey(uint32_t key, uint64_t) override {
        const int parts = int(menu().parts.size());
        if (key == key::kDown)
            _part = std::min(parts - 1, _part + 1);
        else if (key == key::kUp)
            _part = std::max(-1, _part - 1);
        else if (key == 'a')
            _all = !_all;
        else if (moveBy(key, key::kLeft, key::kRight, 10, int(count()), _menu))
            _part = -1;
        else
            return;
        draw();
    }

    std::string title() const override {
        return "Classic Card Games menus: " + menu().file + " " + std::to_string(menu().id);
    }

private:
    const Menu &menu() const { return _files.menus().menus[size_t(_menu)]; }

    // Picture `index` of the menu's file in its place, if there is one.
    void drawPicture(const PictureFile *file, int index) {
        image::Image img;
        if (!file || index < 0 || file->decode(size_t(index), _files.palette(), img))
            return;
        const PictureInfo &at = file->pictures()[size_t(index)];
        image::blit(_screen, img, at.x, at.y);
    }

    static int placeOf(const MenuPart &part) {
        const int own = part.pictures.empty() ? -1 : part.pictures[0];
        return own >= 0 ? own : part.share;
    }

    void drawText(const PictureFile *file, const MenuPart &part) {
        const auto place = size_t(placeOf(part));
        if (!file || part.text.empty() || place >= file->pictures().size() || part.font < 1 ||
            size_t(part.font) > _files.fonts().size())
            return;
        const PictureInfo &at = file->pictures()[place];
        const Font &font = _files.fonts()[size_t(part.font) - 1];
        font.draw(_screen, at.x + (at.w - font.measure(part.text)) / 2, at.y + (at.h - font.height()) / 2, part.text,
                  part.type == kButton ? std::optional<Color>(Color{}) : std::nullopt);
    }

    void draw() {
        fillRect(_screen, 0, 0, kPageW, kPictureH, {0, 0, 0});
        const Menu &m = menu();
        const std::string fileName = menuPictureFile(m);
        Error why;
        const PictureFile *file = fileName.empty() ? nullptr : _files.pictures("Menu/" + fileName, &why);
        drawPicture(file, m.picture);
        for (const MenuPart &part : m.parts)
            if (part.active || _all) {
                drawPicture(file, part.pictures.empty() ? -1 : part.pictures[0]);
                drawText(file, part);
            }
        drawInfo(_screen,
                 std::to_string(_menu + 1) + "/" + std::to_string(count()) + "   " + m.file + "   menu " +
                     std::to_string(m.id) + ", type " + std::to_string(m.type) + ", area " + std::to_string(m.area) +
                     (fileName.empty() ? ", pictures not known" : ", " + fileName) + ", " +
                     std::to_string(m.parts.size()) + " parts" + (_all ? "   [all shown]" : ""),
                 _part < 0 ? why.message : describe(m.parts[size_t(_part)]));
        if (_part >= 0)
            outline(file, m.parts[size_t(_part)]);
    }

    static std::string describe(const MenuPart &part) {
        std::string pictures;
        for (const int p : part.pictures)
            pictures += (pictures.empty() ? "" : ",") + std::to_string(p);
        return "part " + std::to_string(part.id) + ", type " + std::to_string(part.type) + ", font " +
               std::to_string(part.font) + (part.active ? "" : ", not active") + ", pictures " + pictures + ", share " +
               std::to_string(part.share) + ", sound " + std::to_string(part.sound) + "   " + part.text;
    }

    void outline(const PictureFile *file, const MenuPart &part) {
        const auto place = size_t(placeOf(part));
        if (!file || place >= file->pictures().size())
            return;
        const PictureInfo &at = file->pictures()[place];
        const Color c{255, 255, 0};
        fillRect(_screen, at.x, at.y, at.w, 1, c);
        fillRect(_screen, at.x, at.y + at.h - 1, at.w, 1, c);
        fillRect(_screen, at.x, at.y, 1, at.h, c);
        fillRect(_screen, at.x + at.w - 1, at.y, 1, at.h, c);
    }

    Surface &_screen;
    GameFiles &_files;
    int _menu = 0;
    int _part = -1; // none
    bool _all = false;
};

} // namespace

std::unique_ptr<Page> makeMenuPage(Surface &screen, GameFiles &files) {
    return std::make_unique<MenuPage>(screen, files);
}

} // namespace reluva::hasbroclassic
