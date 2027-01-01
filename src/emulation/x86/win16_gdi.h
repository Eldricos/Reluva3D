// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/text.h"
#include "common/types.h"
#include "emulation/x86/win16.h"
#include "graphics/area.h"
#include "graphics/font.h"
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
    /**
     * The code page of the program's text, for its letters past ASCII: a
     * translation's, set before anything is drawn. Fonts of the program's
     * own have Windows-1252's; with another code page those letters are
     * Reluva's font's.
     */
    text::CodePage codePage = text::CodePage::kWindows1252;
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
        uint32_t textColor = 0;
        uint32_t backColor = 0xffffff;
        bool opaque = true; // the background behind text
        uint16_t align = 0; // SetTextAlign's
        uint16_t mapperFlags = 0;
        Point at;                 // MoveTo's
        std::optional<Area> clip; // the program's own, from the context's origin
    };
    /** Somewhere to draw: always a part of the screen. */
    struct DeviceContext {
        uint16_t window = 0;       // whose; Win16User's
        bool wholeWindow = false;  // its frame too
        std::optional<Area> limit; // of the screen, what has to be painted: BeginPaint's
        Point origin;              // its (0, 0) on the screen
        Area visible;              // of the screen, what it may draw on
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

    // Drawing for Win16User: in a context's pixels from its origin, with colours as above.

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

    /** A text's size in a context's font. */
    Point measure(const DeviceContext &dc, std::string_view text);
    /**
     * How wide `text` (bytes in `page`) is in Reluva's own system font, as
     * measure gives it for a control with no font of its own.
     */
    static int systemFontWidth(std::string_view text, text::CodePage page);
    /** The system font's line, in pixels. */
    static constexpr int kSystemHeight = 16;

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

    struct Pen {
        shapes::PenStyle style = shapes::PenStyle::kSolid;
        int width = 1;
        uint32_t color = 0;
    };
    struct Brush {
        bool null = false;
        uint32_t color = 0;
    };
    // A character's pixels, a byte each.
    struct Glyph {
        int width = 0;
        std::vector<uint8_t> pixels;
    };
    struct Font {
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
    using Object = std::variant<Pen, Brush, Font, Palette, Area>;

    void provideObjects();
    void provideContexts();
    void provideDrawing();
    void provideText();
    void providePalettes();
    void provideBitmaps();
    void addStock();

    uint16_t addObject(Object o);
    template<typename T>
    T *object(uint16_t handle) {
        const auto found = _objects.find(handle);
        return found == _objects.end() ? nullptr : std::get_if<T>(&found->second);
    }
    uint32_t select(uint16_t dc, uint16_t handle);
    Font makeFont(int height, int weight, bool italic, bool underline, bool strikeOut, uint8_t pitch,
                  const std::string &face) const;
    static WindowsFont::Metrics ownMetrics(int height, uint8_t pitch, const std::string &face);
    static font::RasterFont ownRaster(const WindowsFont::Metrics &m);
    Font &fontOf(const DeviceContext &dc);
    const Glyph &glyph(Font &font, uint8_t character) const;
    int width(Font &font, std::string_view text);
    uint32_t addFonts(const std::string &path);
    bool removeFonts(const std::string &path);

    uint8_t slotOf(const DeviceContext &dc, uint32_t color);
    std::vector<uint8_t> slotsOf(const DeviceContext &dc, FarPointer table, size_t count, bool indices);
    uint32_t realize(uint16_t handle);
    Area clipOf(const DeviceContext &dc) const;
    void draw(const Area &clip, const shapes::Region &region, uint8_t slot);
    void drawText(DeviceContext &dc, int x, int y, std::string_view text, uint8_t slot);
    uint32_t textOut(DeviceContext &dc, int x, int y, std::string_view text);
    uint32_t setDibits(const Win16Process::Arguments &a);
    bool readHuge(FarPointer from, uint32_t offset, std::span<uint8_t> out) const;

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
