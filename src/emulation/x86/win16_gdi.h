// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/win16.h"
#include "graphics/area.h"
#include "graphics/shapes.h"
#include "graphics/system_palette.h"
#include "graphics/windows_font.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace reluva::x86 {

/**
 * GDI for a 16-bit program: drawing on a display of 256 colours
 * (docs/common/x86/win16-windows.md). It gives the program the functions
 * themselves; Win16User, which shares the screen out to windows, makes the
 * device contexts and draws frames, menus and controls with the methods.
 */
class Win16Gdi {
public:
    /** With a screen of this size. `process` has to outlive this. */
    Win16Gdi(Win16Process &process, int width, int height);
    Win16Gdi(const Win16Gdi &) = delete;
    Win16Gdi &operator=(const Win16Gdi &) = delete;

    /** What the display shows: its pixels, and the colours they stand for. */
    ///@{
    const Surface &screen() const { return _screen; }
    const SystemPalette &palette() const { return _palette; }
    ///@}
    /** Whether either has changed since this was last asked. */
    bool takeChanged() { return std::exchange(_changed, false); }

    // Device contexts.

    /** Colours as COLORREFs, 0x00bbggrr, 0x0100nnnn or 0x02bbggrr; handles are GDI objects'. */
    struct State {
        uint16_t pen = 0;
        uint16_t brush = 0;
        uint16_t font = 0;
        uint16_t palette = 0;
        uint16_t bitmap = 0; // what a context in memory draws on
        uint32_t textColor = 0;
        uint32_t backColor = 0xffffff;
        bool opaque = true; // the background behind text
        uint16_t align = 0; // SetTextAlign's
        uint16_t mapperFlags = 0;
        int rop = kCopyPen;       // SetROP2's, for lines and shapes
        int stretch = 1;          // SetStretchBltMode's
        Point at;                 // MoveTo's
        std::optional<Area> clip; // the program's own, in pixels from the context's origin
        Point windowOrigin;       // the unit that's at the pixel viewportOrigin
        Point viewportOrigin;
    };
    /** Somewhere to draw: a part of the screen, or a bitmap in memory. */
    struct DeviceContext {
        uint16_t window = 0;       // whose; Win16User's
        bool inMemory = false;     // on its bitmap, not on the screen
        bool wholeWindow = false;  // its frame too
        std::optional<Area> limit; // of the screen, what has to be painted: BeginPaint's
        Point origin;              // its (0, 0) on the screen or the bitmap
        Area visible;              // of either, what it may draw on
        uint32_t layout = 0;       // what that was worked out for
        bool background = false;   // its palette gives way to others
        State state;
        std::vector<State> saved;
    };
    /** Makes a context as GetDC gives it, or gives one back. */
    ///@{
    uint16_t createContext();
    void deleteContext(uint16_t handle) { _contexts.erase(handle); }
    ///@}
    /** One by its handle, its visible part brought up to date; null if it isn't one. */
    DeviceContext *context(uint16_t handle);
    // Works out a context's origin and visible part, when layoutChanged()
    // has been called since they were.
    std::function<void(DeviceContext &dc)> locate;
    /** Windows have moved. */
    void layoutChanged() { ++_layout; }
    // The display's colours have changed, for the palette of a window.
    std::function<void(uint16_t window)> colorsChanged;
    /** The program has drawn in a window, not while painting it. */
    std::function<void(uint16_t window)> drawnOn;

    // Drawing for Win16User: in a context's own units, with colours as above.

    /** Fills a rectangle with a colour. */
    void fill(DeviceContext &dc, const Rect &r, uint32_t color);
    /** Fills it with a brush's. */
    void fillWithBrush(DeviceContext &dc, const Rect &r, uint16_t brush);
    /** A one-pixel outline just inside it. */
    void frame(DeviceContext &dc, const Rect &r, uint32_t color);
    /** Swaps each pixel's colour for its opposite. */
    void invert(DeviceContext &dc, const Rect &r);
    /** Text in the context's font, its top left at (x, y), with nothing behind it. */
    void text(DeviceContext &dc, int x, int y, std::string_view text, uint32_t color);
    /** A picture's pixels, except those that are see-through. */
    void picture(DeviceContext &dc, int x, int y, int width, int height, std::span<const uint8_t> rgba);
    /** Moves the pixels of `from`, on the screen, by (dx, dy). */
    void scroll(const Area &from, int dx, int dy);

    /** Keeps what the program draws to a rectangle as well. */
    static void clip(DeviceContext &dc, const Rect &r);

    /** A text's size in a context's font. */
    Point measure(const DeviceContext &dc, std::string_view text);

    /** The handles of the objects Windows has for everyone, GetStockObject's. */
    static constexpr uint16_t stock(uint16_t number) { return uint16_t(kFirstStock + number); }
    static constexpr uint16_t kNullBrush = 5;
    static constexpr uint16_t kSystemFont = 13;

    // Regions, for USER's functions.

    /** A region's pixels, or null if the handle isn't one's. */
    Area *region(uint16_t handle);
    /** What GDI says of one: 1 with nothing in it, 2 a rectangle, 3 more. */
    static uint16_t complexity(const Area &a);

private:
    static constexpr uint16_t kFirstStock = 0x40;
    static constexpr int kCopyPen = 13; // R2_COPYPEN

    struct Pen {
        shapes::PenStyle style = shapes::PenStyle::kSolid;
        int width = 1;
        uint32_t color = 0;
    };
    // Pixels as the display has them, a byte each: its slots, or in one of
    // two colours 0 for the text's and 1 for the background's.
    struct Bitmap {
        Surface pixels;
        bool mono = false;
    };
    struct Brush {
        bool null = false;
        uint32_t color = 0;
        std::shared_ptr<const Bitmap> pattern = {}; // 8 by 8, instead of the colour
    };
    // A character's pixels, a byte each.
    struct Glyph {
        int width = 0;
        std::vector<uint8_t> pixels;
    };
    // LOGFONT: what a program asks for.
    struct FontRequest {
        std::array<int, 5> numbers{}; // height, width, two angles, and weight
        // Italic, underlined, struck out, the character set, three choices
        // of precision and quality, and the pitch with the family.
        std::array<uint8_t, 8> bytes{};
        std::string face;
    };
    struct Font {
        FontRequest request;
        WindowsFont::Metrics metrics;
        std::shared_ptr<const WindowsFont> own; // null: drawn from Reluva's own font
        std::map<uint8_t, Glyph> glyphs;        // made as they're used
    };
    struct Palette {
        std::vector<uint32_t> entries; // with their flags on top
        std::vector<uint8_t> slots;    // where they are, once it's realized
    };
    struct FontFile {
        std::string path;
        std::vector<std::shared_ptr<const WindowsFont>> fonts;
    };
    using Object = std::variant<Pen, Brush, Font, Palette, Area, Bitmap>;
    // A brush's or a pen's colours where a context draws.
    struct Ink {
        bool none = false;
        const Surface *pattern = nullptr; // 8 by 8 from the target's corner, or the first colour alone
        std::array<uint8_t, 256> colors{};

        uint8_t at(int x, int y) const { return colors[pattern ? pattern->row(y & 7)[x & 7] : 0]; }
    };
    // ExtTextOut's rectangle, filled before the text, or all that shows of it.
    struct TextBox {
        Rect rect;
        bool fills = false;
        bool clips = false;
    };
    // The part of a DIB that a program's pointers and numbers give.
    struct Dib {
        FarPointer info = 0;
        FarPointer bits = 0;
        int width = 0;
        int height = 0;
        int depth = 0; // bits a pixel
        size_t colors = 0;
        bool indices = false; // its colours are the palette's by number
    };

    void provideObjects();
    void provideContexts();
    void provideDrawing();
    void provideText();
    void providePalettes();
    void provideBitmaps();
    void addStock();

    // win16_gdi.cpp.
    uint16_t addObject(Object o);
    template<typename T>
    T *object(uint16_t handle) {
        const auto found = _objects.find(handle);
        return found == _objects.end() ? nullptr : std::get_if<T>(&found->second);
    }
    uint32_t select(uint16_t dc, uint16_t handle);
    uint32_t describe(uint16_t handle, uint16_t room, FarPointer to);
    void fitToBitmap(DeviceContext &dc);
    // The pixels a context draws on.
    Surface &targetOf(const DeviceContext &dc);
    void drawn(const DeviceContext &dc) {
        if (dc.inMemory)
            return;
        _changed = true;
        if (dc.window && !dc.limit && drawnOn)
            drawnOn(dc.window);
    }
    bool isMono(const DeviceContext &dc);
    // From a context's units to pixels of what it draws on, and back to
    // pixels from its origin and to units.
    static Point toTarget(const DeviceContext &dc, Point p);
    static Rect toTarget(const DeviceContext &dc, const Rect &r);
    static Point toUnits(const DeviceContext &dc, Point p);
    static Point toPixels(const DeviceContext &dc, Point p);
    void drawOutline(DeviceContext &dc, std::vector<Point> points, bool closed);
    void drawInside(DeviceContext &dc, const std::vector<Point> &points);
    void combine(DeviceContext &dc, const Rect &r, uint16_t brush, uint8_t op);
    Ink inkOf(const DeviceContext &dc, uint16_t brush);

    // win16_bitmaps.cpp.
    uint16_t makeBitmap(int width, int height, bool mono);
    uint16_t loadBitmap(uint16_t instance, FarPointer name);
    void copyBits(Bitmap &to, FarPointer bits) const;
    bool readHuge(FarPointer from, uint32_t offset, std::span<uint8_t> out) const;
    bool readDib(Dib &out, FarPointer info, FarPointer bits, bool indices);
    std::vector<uint8_t> slotsOf(const DeviceContext &dc, const Dib &dib, bool mono);
    bool dibRow(const Dib &dib, int row, const std::vector<uint8_t> &slots, std::vector<uint8_t> &out) const;
    uint32_t setDibitsToDevice(const Win16Process::Arguments &a);
    uint32_t setDibits(const DeviceContext &dc, Bitmap &to, const Dib &dib, int firstRow, int rows);
    uint32_t stretchDibits(const Win16Process::Arguments &a);
    void put(DeviceContext &to, const Rect &where, const Surface &from, const Rect &part, uint8_t op);
    void blit(DeviceContext &to, const Rect &where, const DeviceContext &from, const Rect &part, uint8_t op);

    // win16_text.cpp.
    Font makeFont(FontRequest request) const;
    Font &fontOf(const DeviceContext &dc);
    const Glyph &glyph(Font &font, uint8_t character);
    int width(Font &font, std::string_view text);
    void drawText(DeviceContext &dc, Point at, std::string_view text, uint8_t slot, std::span<const int> advances = {});
    void textOut(DeviceContext &dc, Point at, std::string_view text, const TextBox &box, std::span<const int> advances);
    uint32_t addFonts(const std::string &path);
    bool removeFonts(const std::string &path);

    // What stands for a colour where a context draws, or in a bitmap of two colours.
    uint8_t slotOf(const DeviceContext &dc, uint32_t color) { return slotOf(dc, color, isMono(dc)); }
    uint8_t slotOf(const DeviceContext &dc, uint32_t color, bool mono);
    uint8_t ownSlot(uint32_t rgb) const;
    uint32_t realize(uint16_t handle);
    Area clipOf(const DeviceContext &dc);
    void draw(DeviceContext &dc, const shapes::Region &region, const Ink &ink);

    Win16Process &_process;
    Surface _screen;
    SystemPalette _palette;
    bool _changed = true;
    uint32_t _layout = 1;
    std::map<uint16_t, Object> _objects;
    std::map<uint16_t, DeviceContext> _contexts;
    std::vector<FontFile> _fontFiles; // AddFontResource's
};

} // namespace reluva::x86
