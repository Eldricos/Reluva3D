// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/resource_text.h"

#include "common/text.h"

#include <optional>

namespace reluva {

namespace {

constexpr uint16_t kMenuPopup = 0x10;
constexpr uint16_t kMenuEnd = 0x80;
// DS_SETFONT, which DS_SHELLFONT holds too: the template names a font.
constexpr uint32_t kDialogSetFont = 0x40;

struct Cursor {
    const std::vector<uint8_t> &d;
    size_t at = 0;
    bool failed = false;

    uint16_t u16() {
        if (at + 2 > d.size()) {
            failed = true;
            return 0;
        }
        const auto v = uint16_t(d[at] | d[at + 1] << 8);
        at += 2;
        return v;
    }
    uint32_t u32() {
        const uint32_t low = u16();
        return low | uint32_t(u16()) << 16;
    }
    // A 0-ended UTF-16 string, as UTF-8.
    std::string text() {
        std::vector<uint16_t> units;
        for (uint16_t u; !failed && (u = u16()) != 0;)
            units.push_back(u);
        return text::utf16leToUtf8(units.data(), units.size());
    }
    void align4() { at = (at + 3) & ~size_t(3); }
};

void put16(std::vector<uint8_t> &out, uint32_t v) {
    out.push_back(uint8_t(v));
    out.push_back(uint8_t(v >> 8));
}

void putText(std::vector<uint8_t> &out, std::string_view utf8) {
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t cp = text::nextUtf8(utf8, i);
        if (cp >= 0x10000) {
            put16(out, 0xd800 + ((cp - 0x10000) >> 10));
            put16(out, 0xdc00 + ((cp - 0x10000) & 0x3ff));
        } else {
            put16(out, cp);
        }
    }
    put16(out, 0);
}

void align4(std::vector<uint8_t> &out) {
    while (out.size() % 4)
        out.push_back(0);
}

// A menu's items: the bytes before each text, and the text.
struct MenuItem {
    std::vector<uint8_t> head;
    std::string text;
};

// One level of a menu: items up to the one marked last, a popup's own
// items read after it.
void readMenuLevel(Cursor &c, std::vector<MenuItem> &out, int depth) {
    for (uint16_t flags = 0; !(flags & kMenuEnd) && !c.failed;) {
        const size_t start = c.at;
        flags = c.u16();
        if (!(flags & kMenuPopup))
            c.u16(); // its command
        std::vector<uint8_t> head(c.d.begin() + ptrdiff_t(std::min(start, c.d.size())),
                                  c.d.begin() + ptrdiff_t(std::min(c.at, c.d.size())));
        std::string text = c.text();
        if (c.failed)
            return;
        out.push_back({std::move(head), std::move(text)});
        // Windows' menus nest a few deep; a deeper one is a broken template.
        if (flags & kMenuPopup) {
            if (depth >= 16) {
                c.failed = true;
                return;
            }
            readMenuLevel(c, out, depth + 1);
        }
    }
}

// `header`: the template's bytes before its items.
Error readMenu(const std::vector<uint8_t> &menu, std::vector<uint8_t> &header, std::vector<MenuItem> &out) {
    out.clear();
    Cursor c{menu};
    if (c.u16() != 0)
        return Error::fail("Not a standard menu template");
    c.at += c.u16(); // the header's size past its 4 bytes: 0 for a standard one
    header.assign(menu.begin(), menu.begin() + ptrdiff_t(std::min(c.at, menu.size())));
    readMenuLevel(c, out, 0);
    if (c.failed)
        return Error::fail("The menu template is cut short");
    return Error::success();
}

// A dialog template as pieces: bytes kept as they are, and its strings.
// A string is a number (0xffff and a word) or text; the menu and class
// before the caption are kept whole.
struct DialogPiece {
    std::vector<uint8_t> bytes; // kept, written before the text
    bool text = false;          // a caption or title, given as text
    bool number = false;        // a title given as a number: in bytes
    std::string value;
    bool alignAfter = false; // the next item starts on a 4-byte boundary
};

// The bytes from `from` to the cursor.
std::vector<uint8_t> span(const Cursor &c, size_t from) {
    return {c.d.begin() + ptrdiff_t(std::min(from, c.d.size())), c.d.begin() + ptrdiff_t(std::min(c.at, c.d.size()))};
}

// Past a number or a string.
void skipNumberOrText(Cursor &c) {
    if (c.u16() == 0xffff)
        c.u16();
    else if (!c.failed) {
        c.at -= 2;
        c.text();
    }
}

Error readDialog(const std::vector<uint8_t> &dialog, std::vector<DialogPiece> &out) {
    out.clear();
    Cursor c{dialog};
    const bool extended = c.u16() == 1 && c.u16() == 0xffff;
    c.at = 0;
    size_t from = 0;
    uint32_t style = 0;
    if (extended) {
        c.at = 8; // version, signature, help id
        c.u32();  // extended style
        style = c.u32();
    } else {
        style = c.u32();
        c.u32();
    }
    const uint16_t items = c.u16();
    c.at += 8;           // x, y, cx, cy
    skipNumberOrText(c); // the menu
    skipNumberOrText(c); // the class
    out.push_back({span(c, from), false, false, {}, false});
    out.push_back({{}, true, false, c.text(), false});
    from = c.at;
    if (style & kDialogSetFont) {
        c.u16(); // the point size
        if (extended)
            c.at += 4; // weight, italic, character set
        c.text();      // the face, kept
    }
    out.push_back({span(c, from), false, false, {}, true});
    for (uint16_t i = 0; i < items && !c.failed; ++i) {
        c.align4();
        from = c.at;
        c.at += extended ? 24 : 18; // the fixed fields, to the id's end
        skipNumberOrText(c);        // the class
        out.push_back({span(c, from), false, false, {}, false});
        from = c.at;
        if (c.u16() == 0xffff) {
            c.u16();
            out.push_back({span(c, from), false, true, {}, false});
        } else if (!c.failed) {
            c.at -= 2;
            out.push_back({{}, true, false, c.text(), false});
        }
        from = c.at;
        c.at += c.u16(); // its creation data: the size, then the data
        out.push_back({span(c, from), false, false, {}, true});
    }
    if (c.failed || c.at > dialog.size())
        return Error::fail("The dialog template is cut short");
    return Error::success();
}

// Where a template's places are: each one's x, its byte offset.
struct LayoutPlaces {
    size_t dialog = 0;
    std::vector<size_t> controls;
};

// The predefined classes' numbers (0x80 to 0x85), by their names.
std::string className(Cursor &c) {
    if (c.u16() == 0xffff) {
        static constexpr const char *kNames[] = {"button", "edit", "static", "listbox", "scrollbar", "combobox"};
        const uint16_t number = c.u16();
        return number >= 0x80 && number <= 0x85 ? kNames[number - 0x80] : "#" + std::to_string(number);
    }
    if (c.failed)
        return {};
    c.at -= 2;
    return text::toLower(c.text());
}

Error readLayout(const std::vector<uint8_t> &dialog, DialogLayout &out, LayoutPlaces &places) {
    out = {};
    places = {};
    Cursor c{dialog};
    const bool extended = c.u16() == 1 && c.u16() == 0xffff;
    c.at = extended ? 12 : 0;
    out.style = c.u32();
    c.at = extended ? 16 : 8;
    const uint16_t items = c.u16();
    const auto box = [&c] {
        DialogLayout::Box b;
        b.x = int16_t(c.u16());
        b.y = int16_t(c.u16());
        b.width = int16_t(c.u16());
        b.height = int16_t(c.u16());
        return b;
    };
    places.dialog = c.at;
    out.box = box();
    skipNumberOrText(c); // the menu
    skipNumberOrText(c); // the class
    c.text();            // the caption
    if (out.style & kDialogSetFont) {
        c.u16();
        if (extended)
            c.at += 4;
        c.text();
    }
    for (uint16_t i = 0; i < items && !c.failed; ++i) {
        c.align4();
        DialogLayout::Control control;
        if (extended) {
            c.at += 8; // help id, extended style
            control.style = c.u32();
        } else {
            control.style = c.u32();
            c.u32(); // extended style
        }
        places.controls.push_back(c.at);
        control.box = box();
        control.id = extended ? c.u32() : c.u16();
        control.className = className(c);
        skipNumberOrText(c); // the title
        c.at += c.u16();     // its creation data
        out.controls.push_back(std::move(control));
    }
    if (c.failed || c.at > dialog.size())
        return Error::fail("The dialog template is cut short");
    return Error::success();
}

} // namespace

Error readDialogLayout(const std::vector<uint8_t> &dialog, DialogLayout &out) {
    LayoutPlaces places;
    return readLayout(dialog, out, places);
}

Error writeDialogLayout(const std::vector<uint8_t> &dialog, const DialogLayout &layout, std::vector<uint8_t> &out) {
    DialogLayout was;
    LayoutPlaces places;
    if (Error e = readLayout(dialog, was, places))
        return e;
    if (was.controls.size() != layout.controls.size())
        return Error::fail("The dialog has " + std::to_string(was.controls.size()) + " controls, not " +
                           std::to_string(layout.controls.size()));
    out = dialog;
    const auto put = [&out](size_t at, const DialogLayout::Box &b) {
        for (const int v : {b.x, b.y, b.width, b.height}) {
            out[at++] = uint8_t(v);
            out[at++] = uint8_t(unsigned(v) >> 8);
        }
    };
    put(places.dialog, layout.box);
    for (size_t i = 0; i < layout.controls.size(); ++i)
        put(places.controls[i], layout.controls[i].box);
    return Error::success();
}

Error readMenuText(const std::vector<uint8_t> &menu, std::vector<std::string> &out) {
    std::vector<uint8_t> header;
    std::vector<MenuItem> items;
    if (Error e = readMenu(menu, header, items))
        return e;
    out.clear();
    for (MenuItem &item : items)
        out.push_back(std::move(item.text));
    return Error::success();
}

Error writeMenuText(const std::vector<uint8_t> &menu, const std::vector<std::string> &text, std::vector<uint8_t> &out) {
    std::vector<uint8_t> header;
    std::vector<MenuItem> items;
    if (Error e = readMenu(menu, header, items))
        return e;
    if (items.size() != text.size())
        return Error::fail("The menu has " + std::to_string(items.size()) + " items, not " +
                           std::to_string(text.size()));
    out = header;
    for (size_t i = 0; i < items.size(); ++i) {
        out.insert(out.end(), items[i].head.begin(), items[i].head.end());
        putText(out, text[i]);
    }
    return Error::success();
}

Error readDialogText(const std::vector<uint8_t> &dialog, std::vector<std::string> &out) {
    std::vector<DialogPiece> pieces;
    if (Error e = readDialog(dialog, pieces))
        return e;
    out.clear();
    for (DialogPiece &piece : pieces)
        if (piece.text || piece.number)
            out.push_back(std::move(piece.value));
    return Error::success();
}

Error writeDialogText(const std::vector<uint8_t> &dialog, const std::vector<std::string> &text,
                      std::vector<uint8_t> &out) {
    std::vector<DialogPiece> pieces;
    if (Error e = readDialog(dialog, pieces))
        return e;
    size_t next = 0;
    out.clear();
    bool align = false;
    for (const DialogPiece &piece : pieces) {
        // An item starts on a 4-byte boundary from the template's start.
        if (align && !piece.bytes.empty())
            align4(out);
        align = false;
        out.insert(out.end(), piece.bytes.begin(), piece.bytes.end());
        if (piece.text || piece.number) {
            if (next >= text.size())
                return Error::fail("The dialog has more texts than " + std::to_string(text.size()));
            const std::string &value = text[next++];
            if (piece.number && !value.empty())
                return Error::fail("Text " + std::to_string(next - 1) + " of the dialog is a number");
            if (piece.text)
                putText(out, value);
        }
        align = piece.alignAfter;
    }
    if (next != text.size())
        return Error::fail("The dialog has " + std::to_string(next) + " texts, not " + std::to_string(text.size()));
    return Error::success();
}

namespace {

// A Windows 3 template in pieces: the bytes between its texts, and each
// text (a 0-ended string; a number is 0xff and a word, kept in the bytes).
struct Win3Piece {
    std::vector<uint8_t> bytes;
    std::optional<std::string> text;
    bool number = false;
};

Error readWin3Dialog(const std::vector<uint8_t> &dialog, std::vector<Win3Piece> &out) {
    constexpr uint8_t kIsNumber = 0xff;
    constexpr uint8_t kClassNumber = 0x80;
    constexpr size_t kStyleCountPlace = 13;
    constexpr size_t kPlaceIdStyle = 14;
    out.assign(1, {});
    size_t at = 0;
    bool failed = false;
    const auto copy = [&](size_t bytes) {
        if (at + bytes > dialog.size()) {
            failed = true;
            return;
        }
        out.back().bytes.insert(out.back().bytes.end(), dialog.begin() + std::ptrdiff_t(at),
                                dialog.begin() + std::ptrdiff_t(at + bytes));
        at += bytes;
    };
    // A 0-ended string kept as bytes, for a menu's or class's name.
    const auto skipString = [&] {
        const size_t end = at;
        size_t i = end;
        while (i < dialog.size() && dialog[i] != 0)
            ++i;
        copy(i - end + 1);
    };
    const auto text = [&](bool canBeNumber) {
        if (canBeNumber && at < dialog.size() && dialog[at] == kIsNumber) {
            copy(3);
            out.back().number = true;
            out.emplace_back();
            return;
        }
        size_t end = at;
        while (end < dialog.size() && dialog[end] != 0)
            ++end;
        if (end >= dialog.size()) {
            failed = true;
            return;
        }
        out.back().text = std::string(dialog.begin() + std::ptrdiff_t(at), dialog.begin() + std::ptrdiff_t(end));
        at = end + 1;
        out.emplace_back();
    };
    if (dialog.size() < kStyleCountPlace)
        return Error::fail("The dialog is cut short");
    const uint32_t style = uint32_t(dialog[0] | dialog[1] << 8 | dialog[2] << 16) | uint32_t(dialog[3]) << 24;
    const size_t count = dialog[4];
    copy(kStyleCountPlace);
    // Its menu, by name or number, and its class.
    if (at < dialog.size() && dialog[at] == kIsNumber)
        copy(3);
    else
        skipString();
    skipString();
    text(false);
    if (style & kDialogSetFont) {
        copy(2);
        skipString();
    }
    for (size_t i = 0; i < count && !failed; ++i) {
        copy(kPlaceIdStyle);
        if (at < dialog.size() && dialog[at] >= kClassNumber)
            copy(1);
        else
            skipString();
        text(true);
        if (at >= dialog.size()) {
            failed = true;
            break;
        }
        copy(size_t(dialog[at]) + 1);
    }
    if (failed)
        return Error::fail("The dialog is cut short");
    copy(dialog.size() - at);
    return Error::success();
}

} // namespace

Error readWin3DialogLayout(const std::vector<uint8_t> &dialog, DialogLayout &out) {
    constexpr uint8_t kIsNumber = 0xff;
    constexpr uint8_t kClassNumber = 0x80;
    static constexpr const char *kClasses[] = {"button", "edit", "static", "listbox", "scrollbar", "combobox"};
    out = {};
    size_t at = 0;
    bool failed = false;
    const auto byte = [&]() -> uint8_t {
        if (at >= dialog.size()) {
            failed = true;
            return 0;
        }
        return dialog[at++];
    };
    const auto word = [&] { return uint16_t(byte() | byte() << 8); };
    const auto string = [&] {
        std::string value;
        while (!failed)
            if (const uint8_t c = byte(); c)
                value += char(c);
            else
                break;
        return value;
    };
    // A name, or 0xff and a number.
    const auto name = [&] {
        if (at < dialog.size() && dialog[at] == kIsNumber)
            at += 3;
        else
            string();
    };
    const auto box = [&] {
        DialogLayout::Box b;
        b.x = int16_t(word());
        b.y = int16_t(word());
        b.width = int16_t(word());
        b.height = int16_t(word());
        return b;
    };
    out.style = uint32_t(word()) | uint32_t(word()) << 16;
    const uint8_t count = byte();
    out.box = box();
    name();   // the menu
    string(); // the class
    string(); // the caption
    if (out.style & kDialogSetFont) {
        word();
        string();
    }
    for (uint8_t i = 0; i < count && !failed; ++i) {
        DialogLayout::Control control;
        control.box = box();
        control.id = word();
        control.style = uint32_t(word()) | uint32_t(word()) << 16;
        if (at < dialog.size() && dialog[at] >= kClassNumber) {
            const size_t known = byte() - kClassNumber;
            control.className = known < std::size(kClasses) ? kClasses[known] : "#" + std::to_string(known);
        } else {
            control.className = text::toLower(string());
        }
        name(); // the title
        at += byte();
        out.controls.push_back(std::move(control));
    }
    if (failed || at > dialog.size())
        return Error::fail("The dialog is cut short");
    return Error::success();
}

Error readWin3DialogText(const std::vector<uint8_t> &dialog, std::vector<std::string> &out) {
    std::vector<Win3Piece> pieces;
    if (Error e = readWin3Dialog(dialog, pieces))
        return e;
    out.clear();
    for (const Win3Piece &piece : pieces)
        if (piece.text || piece.number)
            out.push_back(piece.text.value_or(""));
    return Error::success();
}

Error writeWin3DialogText(const std::vector<uint8_t> &dialog, const std::vector<std::string> &text,
                          std::vector<uint8_t> &out) {
    std::vector<Win3Piece> pieces;
    if (Error e = readWin3Dialog(dialog, pieces))
        return e;
    size_t next = 0;
    out.clear();
    for (const Win3Piece &piece : pieces) {
        out.insert(out.end(), piece.bytes.begin(), piece.bytes.end());
        if (!piece.text && !piece.number)
            continue;
        if (next >= text.size())
            return Error::fail("The dialog has more texts than " + std::to_string(text.size()));
        const std::string &value = text[next++];
        if (piece.number && !value.empty())
            return Error::fail("Text " + std::to_string(next - 1) + " of the dialog is a number");
        if (value.find('\0') != std::string::npos)
            return Error::fail("Text " + std::to_string(next - 1) + " of the dialog has a 0 byte");
        if (piece.text) {
            out.insert(out.end(), value.begin(), value.end());
            out.push_back(0);
        }
    }
    if (next != text.size())
        return Error::fail("The dialog has " + std::to_string(next) + " texts, not " + std::to_string(text.size()));
    return Error::success();
}

Error readDialogInit(const std::vector<uint8_t> &init, std::vector<DialogInitEntry> &out) {
    out.clear();
    Cursor c{init};
    for (;;) {
        const uint16_t control = c.u16();
        if (c.failed)
            return Error::fail("The DLGINIT resource is cut short");
        if (control == 0)
            return Error::success();
        DialogInitEntry entry{control, c.u16(), {}};
        const uint32_t size = c.u32();
        if (c.failed || size > init.size() - c.at)
            return Error::fail("The DLGINIT resource is cut short");
        entry.data.assign(init.begin() + ptrdiff_t(c.at), init.begin() + ptrdiff_t(c.at + size));
        c.at += size;
        // The resource compiler ends each line with a 0, counted.
        if (!entry.data.empty() && entry.data.back() == 0)
            entry.data.pop_back();
        out.push_back(std::move(entry));
    }
}

std::vector<uint8_t> writeDialogInit(const std::vector<DialogInitEntry> &entries) {
    std::vector<uint8_t> out;
    for (const DialogInitEntry &entry : entries) {
        put16(out, entry.control);
        put16(out, entry.message);
        const auto size = uint32_t(entry.data.size() + 1);
        put16(out, size);
        put16(out, size >> 16);
        out.insert(out.end(), entry.data.begin(), entry.data.end());
        out.push_back(0);
    }
    put16(out, 0);
    return out;
}

} // namespace reluva
