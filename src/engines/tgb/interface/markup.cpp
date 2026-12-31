// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/markup.h"

#include "common/fs.h"
#include "engines/tgb/interface/control.h"
#include "engines/tgb/interface/interface.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <utility>

namespace reluva::tgb {

namespace {

// A tag's name and what it's given, "font" with "Arial" and "14".
struct Tag {
    std::string name;
    std::vector<std::string> values;
    size_t length = 0; // of all of it in the text

    std::string value(size_t index) const { return index < values.size() ? values[index] : ""; }
};

std::optional<Tag> readTag(std::string_view text) {
    const size_t end = text.find('>');
    if (text.empty() || text[0] != '<' || end == std::string_view::npos)
        return std::nullopt;
    Tag tag;
    tag.length = end + 1;
    std::string_view inside = text.substr(1, end - 1);
    const size_t colon = inside.find(':');
    tag.name = fs::toLower(inside.substr(0, colon));
    while (colon != std::string_view::npos && !inside.empty()) {
        inside.remove_prefix(std::min(inside.find(':'), inside.size() - 1) + 1);
        const size_t next = inside.find(':');
        tag.values.emplace_back(inside.substr(0, next));
        if (next == std::string_view::npos)
            break;
    }
    return tag;
}

// "rrggbb", and perhaps "aa".
Colour hexColour(const std::string &text) {
    constexpr size_t kPlain = 6;
    const uint32_t value = uint32_t(std::strtoul(text.c_str(), nullptr, 16));
    const uint32_t whole = text.size() > kPlain ? value : value << 8 | 0xff;
    return {uint8_t(whole >> 24), uint8_t(whole >> 16), uint8_t(whole >> 8), uint8_t(whole)};
}

class Layout {
public:
    Layout(int width, const PageStart &start) : _start(start), _width(width) {
        _style.font = start.font;
        _style.colour = start.colour;
        _style.linkColour = start.linkColour;
        _style.justify = start.justify;
        startLine();
    }

    TextPage run(std::string_view text) {
        size_t at = 0;
        while (at < text.size()) {
            if (text[at] == '\n') {
                endLine();
                at++;
            } else if (text[at] == '\t') {
                toNextStop();
                at++;
            } else {
                const std::optional<Tag> tag = readTag(text.substr(at));
                if (tag && apply(*tag)) {
                    at += tag->length;
                    continue;
                }
                // One it doesn't know is text, but still starts a piece of its own.
                const size_t end = std::min(text.find_first_of("<\n\t", at + 1), text.size());
                place(text.substr(at, end - at));
                at = end;
            }
        }
        endLine();
        _page.height = _top;
        for (const TextPage::Picture &picture : _page.pictures)
            _page.height = std::max(_page.height, picture.area.bottom);
        return std::move(_page);
    }

private:
    struct Style {
        const Font *font = nullptr;
        Colour colour;
        int justify = 0;
        int left = 0;
        int right = 0;
        Point shadow;
        Colour shadowColour;
        Colour linkColour;
        bool isLink = false;
    };
    // Pieces next to each other, moved together to the side that they go by.
    struct Run {
        size_t first;
        int left; // of the room it's in
        int right;
        int justify;
    };

    static int widthOf(const Font &font, std::string_view text) {
        // The program leaves the last letter out as it measures a piece, so
        // that the next starts over it.
        return textWidth(font, text.substr(0, text.size() - 1));
    }

    bool apply(const Tag &tag) {
        const std::string first = tag.value(0);
        if (tag.name == "font") {
            if (const Font *const font = _start.findFont(first, textInteger(tag.value(1))))
                _style.font = font;
        } else if (tag.name == "color") {
            _style.colour = hexColour(first);
        } else if (tag.name == "just") {
            const std::string side = fs::toLower(first);
            _style.justify = side == "right" ? Profile::kRight : side == "center" ? Profile::kCenter : Profile::kLeft;
            closeRun();
        } else if (tag.name == "shadow") {
            _style.shadow = {textInteger(first), textInteger(tag.value(1))};
        } else if (tag.name == "shadowcolor") {
            _style.shadowColour = hexColour(first);
        } else if (tag.name == "linkcolor") {
            _style.linkColour = hexColour(first);
        } else if (tag.name == "a" || tag.name == "/a") {
            _style.isLink = tag.name == "a";
        } else if (tag.name == "bitmap") {
            placePicture(first);
        } else if (tag.name == "spush") {
            _kept.push_back(_style);
        } else if (tag.name == "spop") {
            if (!_kept.empty()) {
                _style = _kept.back();
                _kept.pop_back();
            }
        } else if (tag.name == "br") {
            endLine();
        } else if (tag.name == "lmargin" || tag.name == "lmargin%") {
            _style.left = tag.name.back() == '%' ? textInteger(first) * _width / 100 : textInteger(first);
            _pen = std::max(_pen, _style.left);
        } else if (tag.name == "rmargin" || tag.name == "rmargin%") {
            _style.right = tag.name.back() == '%' ? textInteger(first) * _width / 100 : textInteger(first);
        } else if (tag.name == "tab") {
            _stops.clear();
            for (size_t at = 0; at < first.size(); at = std::min(first.find(',', at), first.size() - 1) + 1)
                _stops.push_back(textInteger(std::string_view(first).substr(at)));
        } else {
            return false;
        }
        return true;
    }

    // Where the room on this line goes to from the pen, which moves over a picture that it's on.
    int roomEnd() {
        int end = _width - _style.right;
        bool hasMoved = true;
        while (hasMoved) {
            hasMoved = false;
            for (const TextPage::Picture &picture : _page.pictures) {
                const Rect &area = picture.area;
                if (_top < area.top || _top >= area.bottom || _pen < area.left || _pen >= area.right)
                    continue;
                _pen = area.right;
                closeRun();
                hasMoved = true;
            }
        }
        for (const TextPage::Picture &picture : _page.pictures) {
            const Rect &area = picture.area;
            if (_top >= area.top && _top < area.bottom && area.left > _pen)
                end = std::min(end, area.left);
        }
        return end;
    }

    void place(std::string_view text) {
        if (!_style.font)
            return;
        while (!text.empty()) {
            const int end = roomEnd();
            const size_t fits = charactersWithin(*_style.font, text, end - _pen);
            size_t count = fits;
            const bool endsAtSpace = fits < text.size() && text[fits] == ' ';
            if (fits < text.size() && !endsAtSpace) {
                const size_t space = text.substr(0, fits).rfind(' ');
                count = space == std::string_view::npos ? 0 : space + 1;
                // A word that nothing could go in front of is broken where the room ends.
                if (!count && !_isRoomUsed)
                    count = fits;
            }
            if (count)
                add(text.substr(0, count), end);
            if (count == text.size())
                return;
            // The space that a line ends at isn't shown.
            text.remove_prefix(count + (endsAtSpace ? 1 : 0));
            if (end < _width - _style.right) {
                _pen = end; // on to the other side of a picture
                closeRun();
                continue;
            }
            const bool isStuck = !count && !endsAtSpace && !_isRoomUsed;
            endLine();
            if (isStuck && !isBesidePicture())
                return;
        }
    }

    bool isBesidePicture() const {
        return std::any_of(_page.pictures.begin(), _page.pictures.end(),
                           [&](const TextPage::Picture &picture) { return _top <= picture.area.bottom; });
    }

    void add(std::string_view text, int end) {
        if (!_run)
            _run = {_line.size(), _pen, end, _style.justify};
        TextPage::Piece piece;
        piece.at.x = _pen;
        piece.text = std::string(text);
        piece.font = _style.font;
        piece.colour = _style.isLink ? _style.linkColour : _style.colour;
        piece.isLink = _style.isLink;
        piece.shadow = _style.shadow;
        piece.shadowColour = _style.shadowColour;
        _line.push_back(std::move(piece));
        _pen += widthOf(*_style.font, text);
        _isRoomUsed = true;
    }

    void placePicture(const std::string &name) {
        const std::shared_ptr<const image::Image> image = _start.findPicture(name);
        if (!image)
            return;
        roomEnd();
        _page.pictures.push_back({Rect(_pen, _top, _pen + image->w, _top + image->h), image});
        _pen += image->w;
        closeRun();
    }

    void toNextStop() {
        const auto next = std::find_if(_stops.begin(), _stops.end(), [&](int stop) { return stop > _pen; });
        if (next != _stops.end())
            _pen = *next;
        closeRun();
    }

    void closeRun() {
        _isRoomUsed = false;
        if (!_run)
            return;
        const TextPage::Piece &last = _line.back();
        const int width = last.at.x + widthOf(*last.font, last.text) - _line[_run->first].at.x;
        const int spare = _run->right - _run->left - width;
        const int by = _run->justify == Profile::kRight ? spare : _run->justify == Profile::kCenter ? spare / 2 : 0;
        for (size_t n = _run->first; n < _line.size(); n++)
            _line[n].at.x += by;
        _run.reset();
    }

    void startLine() {
        _line.clear();
        _pen = _style.left;
        _isRoomUsed = false;
    }

    void endLine() {
        closeRun();
        // All stand on one line, under the highest of them.
        int foot = 0;
        int height = 0;
        for (const TextPage::Piece &piece : _line) {
            foot = std::max(foot, piece.font->foot);
            height = std::max(height, piece.font->lineHeight);
        }
        if (_line.empty() && _style.font)
            height = _style.font->lineHeight;
        for (TextPage::Piece &piece : _line) {
            piece.at.y = _top + foot - piece.font->foot;
            _page.pieces.push_back(std::move(piece));
        }
        _top += height;
        startLine();
    }

    const PageStart &_start;
    int _width;
    Style _style;
    std::vector<Style> _kept;
    std::vector<int> _stops;
    TextPage _page;
    std::vector<TextPage::Piece> _line;
    std::optional<Run> _run;
    int _pen = 0;
    int _top = 0;
    bool _isRoomUsed = false; // whether there's a piece before the pen, with nothing between them
};

/** GuiMLTextCtrl: a page of text with tags. */
class MarkupControl : public Control {
public:
    using Control::Control;

    static void describe(Fields &fields) {
        fields.add("lineSpacing", &MarkupControl::_lineSpacing);
        fields.add("allowColorChars", &MarkupControl::_takesColours);
        fields.add("maxChars", &MarkupControl::_mostCharacters);
        fields.add("deniedSound", &MarkupControl::_deniedSound);
        // What it's made with, and no other: setText leaves it as it is.
        fields.add("text", {[](const Object &object, std::string_view) {
                                return static_cast<const MarkupControl &>(object)._first;
                            },
                            [](Object &object, std::string_view, const std::string &value) {
                                auto &control = static_cast<MarkupControl &>(object);
                                control._first = value;
                                if (!control.id())
                                    control.setText(value);
                            }});
    }

    void setText(const std::string &text) {
        _text = _mostCharacters >= 0 ? text.substr(0, size_t(_mostCharacters)) : text;
        _isLaidOut = false;
    }
    void addText(const std::string &text) { setText(_text + text); }
    const std::string &text() const { return _text; }

    std::string value() const override { return _text; }
    void setValue(const std::string &value) override { setText(value); }

    void resize(Point position, Point extent) override {
        _isLaidOut = _isLaidOut && extent.x == this->extent().x;
        Control::resize(position, extent);
    }

    void layOutNow() {
        const Profile *const looks = profile();
        if (!looks)
            return;
        Resources &resources = interface().resources();
        PageStart start;
        start.font = looks->font();
        start.colour = looks->fontColours[Profile::kText];
        start.linkColour = looks->fontColours[Profile::kLink];
        start.findFont = [&](const std::string &name, int size) { return resources.font(name, size); };
        start.findPicture = [&](const std::string &name) { return resources.picture(name); };
        _page = layOut(_text, extent().x, start);
        _isLaidOut = true;
        Control::resize(position(), {extent().x, _page.height});
    }

    void draw(Painter &painter, Point at) override {
        // Its new size counts from the next time it's drawn.
        if (!_isLaidOut)
            layOutNow();
        const Profile *const looks = profile();
        _page.draw(painter, at, looks && _takesColours ? &looks->fontColours : nullptr);
        drawChildren(painter, at);
    }

private:
    std::string _first;
    std::string _text;
    int _lineSpacing = 2;
    bool _takesColours = false;
    int _mostCharacters = -1;
    Name _deniedSound = nullptr;
    TextPage _page;
    bool _isLaidOut = false;
};

} // namespace

void TextPage::draw(Painter &painter, Point at, const TextColours *colours) const {
    for (const Picture &picture : pictures) {
        Rect area = picture.area;
        area.translate(at.x, at.y);
        painter.picture(*picture.image, area);
    }
    for (const Piece &piece : pieces) {
        const Point place(at.x + piece.at.x, at.y + piece.at.y);
        if (piece.shadow.x || piece.shadow.y)
            painter.text(*piece.font, place.x + piece.shadow.x, place.y + piece.shadow.y, piece.text,
                         piece.shadowColour);
        const int end = painter.text(*piece.font, place.x, place.y, piece.text, piece.colour, colours);
        const int line = place.y + piece.font->foot + 2;
        if (piece.isLink)
            painter.fill(Rect(place.x, line, end, line + 1), piece.colour);
    }
}

TextPage layOut(std::string_view text, int width, const PageStart &start) {
    return Layout(width, start).run(text);
}

void addMarkup(Interface &interface) {
    interface.addClass<MarkupControl>("GuiMLTextCtrl", "GuiControl");
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(MarkupControl &, const Arguments &)> &run) {
        interface.addMethod<MarkupControl>("GuiMLTextCtrl", name, least, most, run);
    };
    add("setText", 1, 1, [](MarkupControl &c, const Arguments &a) -> Answer {
        c.setText(a[0]);
        return {};
    });
    add("addText", 1, 2, [](MarkupControl &c, const Arguments &a) -> Answer {
        c.addText(a[0]);
        return {};
    });
    add("getText", 0, 0, [](MarkupControl &c, const Arguments &) -> Answer { return c.text(); });
    add("forceReflow", 0, 0, [](MarkupControl &c, const Arguments &) -> Answer {
        c.layOutNow();
        return {};
    });
}

} // namespace reluva::tgb
