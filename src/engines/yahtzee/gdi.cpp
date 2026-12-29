// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/gdi.h"
#include "engines/yahtzee/ui_fonts.h"

#include "emulation/x86/win32.h"
#include "graphics/draw.h"
#include "graphics/font.h"
#include "common/fs.h"
#include "common/system.h"
#include "common/text.h"
#include "image/bmp.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstring>
#include <map>
#include <optional>
#include <thread>
#include <utility>

namespace reluva::yahtzee {

namespace {

using x86::Cpu;
using x86::KernelObject;
using x86::Win32Process;

struct LogicalPalette : KernelObject {
    std::vector<uint32_t> entries;
};

struct Font : KernelObject {
    uint32_t height = 16;
    font::RasterFont raster = kScoreFont;
};

struct DrawingContext : KernelObject {
    uint32_t palette = 0;
    uint32_t bitmap = 0;
    uint32_t font = 0;
    uint32_t stretchMode = 1;
    uint32_t backgroundMode = 2;
    uint32_t backgroundColor = 0xffffff;
    uint32_t textColor = 0;
    std::array<int, 2> origin{};
    std::optional<Rect> textBounds;
    std::vector<Rect> exclusions;
    std::vector<uint32_t> realizedColors;
    bool display = false;
};

bool excluded(const DrawingContext &dc, int64_t x, int64_t y) {
    return std::any_of(dc.exclusions.begin(), dc.exclusions.end(), [x, y](const Rect &rect) {
        return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
    });
}

constexpr std::array<uint32_t, 3> kRgb555{0x7c00, 0x03e0, 0x001f};
constexpr std::array<uint32_t, 3> kRgb565{0xf800, 0x07e0, 0x001f};

struct Dib {
    int64_t width;
    int64_t height;
    int64_t pitch;
    bool topDown;
    uint16_t bitsPerPixel;
    std::array<uint32_t, 3> masks = kRgb555;
    std::array<std::array<uint8_t, 4>, 256> colors{};
};

uint8_t pixelIndex(const Dib &dib, const uint8_t *row, uint32_t x) {
    if (dib.bitsPerPixel == 8)
        return row[x];
    if (dib.bitsPerPixel == 4)
        return uint8_t((row[x / 2] >> (x % 2 ? 0 : 4)) & 0x0f);
    return uint8_t((row[x / 8] >> (7 - x % 8)) & 1);
}

std::array<uint8_t, 4> rgb16(const uint8_t *src, const std::array<uint32_t, 3> &masks) {
    const uint16_t value = uint16_t(src[0]) | uint16_t(src[1]) << 8;
    const auto channel = [value](uint32_t mask) {
        const int shift = std::countr_zero(mask);
        return uint8_t(((value & mask) >> shift) * 255 / (mask >> shift));
    };
    return {channel(masks[0]), channel(masks[1]), channel(masks[2]), 255};
}

std::array<uint8_t, 4> pixelColor(const Dib &dib, const uint8_t *row, uint32_t x) {
    if (dib.bitsPerPixel == 16)
        return rgb16(row + x * 2, dib.masks);
    if (dib.bitsPerPixel == 24) {
        const uint8_t *bgr = row + x * 3;
        return {bgr[2], bgr[1], bgr[0], 255};
    }
    return dib.colors[pixelIndex(dib, row, x)];
}

struct Bitmap : KernelObject {
    Surface pixels;
    uint16_t bits = 8;
    uint32_t bitsAddress = 0;
    std::optional<Dib> section;
};

void refreshBitmap(const uint8_t *memory, Bitmap &bitmap) {
    if (!bitmap.section)
        return;
    const Dib &dib = *bitmap.section;
    const uint8_t *bits = memory + bitmap.bitsAddress;
    for (int y = 0; y < bitmap.pixels.h; ++y) {
        const uint8_t *src = bits + (dib.topDown ? y : dib.height - y - 1) * dib.pitch;
        uint8_t *dest = bitmap.pixels.row(y);
        for (int x = 0; x < bitmap.pixels.w; ++x) {
            const auto color = pixelColor(dib, src, uint32_t(x));
            std::copy(color.begin(), color.end(), dest + x * 4);
        }
    }
}

std::optional<Dib> readDib(Cpu &cpu, uint32_t info, uint32_t usage, const LogicalPalette *palette) {
    if (!info || !cpu.valid(info, 40) || usage > 1)
        return std::nullopt;
    const uint32_t headerSize = cpu.read32(info);
    const int64_t width = int32_t(cpu.read32(info + 4));
    const int64_t signedHeight = int32_t(cpu.read32(info + 8));
    const int64_t height = signedHeight < 0 ? -signedHeight : signedHeight;
    const uint16_t bitsPerPixel = cpu.read16(info + 14);
    const uint32_t compression = cpu.read32(info + 16);
    constexpr uint32_t kBiBitfields = 3;
    if (headerSize < 40 || width <= 0 || height == 0 || cpu.read16(info + 12) != 1 ||
        (bitsPerPixel != 1 && bitsPerPixel != 4 && bitsPerPixel != 8 &&
         ((bitsPerPixel != 16 && bitsPerPixel != 24) || usage != 0)) ||
        (compression != 0 && (compression != kBiBitfields || bitsPerPixel != 16)))
        return std::nullopt;
    const uint32_t colorsUsed = cpu.read32(info + 32);
    const uint32_t maximumColors = bitsPerPixel <= 8 ? 1u << bitsPerPixel : 0;
    const uint32_t count = colorsUsed ? std::min(colorsUsed, maximumColors) : maximumColors;
    const uint32_t colorBytes = usage == 0 ? 4 : 2;
    if (uint64_t(headerSize) + count * colorBytes > UINT32_MAX || !cpu.valid(info, headerSize + count * colorBytes))
        return std::nullopt;
    Dib dib{width, height, ((width * bitsPerPixel + 31) / 32) * 4, signedHeight < 0, bitsPerPixel};
    if (compression == kBiBitfields) {
        if (!cpu.valid(info, 52))
            return std::nullopt;
        uint32_t used = 0;
        for (uint32_t i = 0; i < dib.masks.size(); ++i) {
            const uint32_t mask = cpu.read32(info + 40 + i * 4);
            if (!mask || mask > 0xffff || (mask & used))
                return std::nullopt;
            dib.masks[i] = mask;
            used |= mask;
        }
    }
    for (uint32_t i = 0; i < dib.colors.size(); ++i) {
        uint32_t rgb = 0;
        if (i < count) {
            const uint32_t entry = info + headerSize + i * colorBytes;
            if (usage == 0) {
                const uint32_t bgr = cpu.read32(entry);
                rgb = (bgr >> 16 & 0xff) | (bgr & 0xff00) | ((bgr & 0xff) << 16);
            } else if (palette) {
                const uint32_t index = cpu.read16(entry);
                if (index < palette->entries.size())
                    rgb = palette->entries[index];
            }
        }
        dib.colors[i] = {uint8_t(rgb), uint8_t(rgb >> 8), uint8_t(rgb >> 16), 255};
    }
    return dib;
}

Color rgbColor(uint32_t value) {
    return {uint8_t(value), uint8_t(value >> 8), uint8_t(value >> 16)};
}

struct Brush : KernelObject {
    explicit Brush(uint32_t rgb) : color(rgbColor(rgb)) {}
    Color color;
};

void fillColor(Surface &surface, Rect bounds, Color color) {
    bounds.clip({0, 0, surface.w, surface.h});
    const std::array<uint8_t, 4> rgba{color.r, color.g, color.b, 255};
    for (int y = bounds.top; y < bounds.bottom; ++y) {
        auto *row = surface.row(y);
        for (int x = bounds.left; x < bounds.right; ++x)
            std::copy(rgba.begin(), rgba.end(), row + x * 4);
    }
}

constexpr Color kDialogFace{192, 192, 192};
constexpr Color kDialogLight{255, 255, 255};
constexpr Color kDialogShadow{96, 96, 96};

void dialogEdge(Surface &surface, Rect area, Color upper, Color lower) {
    fillColor(surface, {area.left, area.top, area.right - 1, area.top + 1}, upper);
    fillColor(surface, {area.left, area.top + 1, area.left + 1, area.bottom - 1}, upper);
    fillColor(surface, {area.left, area.bottom - 1, area.right, area.bottom}, lower);
    fillColor(surface, {area.right - 1, area.top, area.right, area.bottom - 1}, lower);
}

void dialogButton(Surface &surface, Rect area, bool primary) {
    fillColor(surface, area, kDialogFace);
    dialogEdge(surface, area, kDialogLight, kDialogShadow);
    if (primary)
        dialogEdge(surface, {area.left + 1, area.top + 1, area.right - 1, area.bottom - 1}, kDialogShadow,
                   kDialogShadow);
}

} // namespace

std::string captionText(std::string_view label) {
    std::string caption;
    for (size_t i = 0; i < label.size(); ++i) {
        if (label[i] == '&' && (i + 1 == label.size() || label[i + 1] != '&'))
            continue;
        if (label[i] == '&')
            ++i;
        caption += label[i];
    }
    return caption;
}

std::vector<std::string_view> textLines(std::string_view label, const font::RasterFont &raster, int width, bool wrap,
                                        const font::ExtraLetters *letters) {
    const auto measure = [&raster, letters](std::string_view text) {
        return letters ? raster.measure(text, *letters) : raster.measure(text);
    };
    std::vector<std::string_view> lines;
    for (;;) {
        const size_t newline = label.find_first_of("\r\n");
        std::string_view paragraph = label.substr(0, newline);
        while (wrap && !paragraph.empty() && measure(paragraph) > width) {
            size_t fit = 0;
            size_t space = 0;
            int measured = 0;
            for (size_t end = 0; end < paragraph.size();) {
                const size_t start = end;
                const auto code = text::nextUtf8(paragraph, end);
                if (code == ' ' && start <= fit)
                    space = start;
                const int advance = measure(paragraph.substr(start, end - start));
                if (fit && int64_t(measured) + advance > width)
                    break;
                measured += advance;
                fit = end;
            }
            const size_t count = space ? space : fit;
            lines.push_back(paragraph.substr(0, count));
            paragraph.remove_prefix(count);
            const size_t first = paragraph.find_first_not_of(' ');
            paragraph.remove_prefix(std::min(first, paragraph.size()));
        }
        lines.push_back(paragraph);
        if (newline == std::string_view::npos)
            return lines;
        label.remove_prefix(newline + (label.substr(newline, 2) == "\r\n" ? 2 : 1));
    }
}

namespace {

enum class TextAlignment { kLeft, kCenter, kRight };

int pixelCoordinate(int64_t value) {
    return int(std::clamp<int64_t>(value, INT32_MIN, INT32_MAX));
}

int pixelWidth(Rect area) {
    return pixelCoordinate(int64_t(area.right) - area.left);
}

int alignedX(Rect area, int width, TextAlignment alignment) {
    const int space = std::max(0, pixelCoordinate(int64_t(area.right) - area.left - width));
    if (alignment == TextAlignment::kCenter)
        return area.left + space / 2;
    return area.left + (alignment == TextAlignment::kRight ? space : 0);
}

void dialogLabel(Surface &surface, Rect area, std::string_view label, Color ink,
                 TextAlignment alignment = TextAlignment::kLeft, bool multiline = false,
                 const font::RasterFont &raster = kDialogFont) {
    if (area.isEmpty())
        return;
    const auto lines = textLines(label, raster, area.width(), multiline);
    const int height = raster.inkHeight() + (int(lines.size()) - 1) * kDialogLineHeight;
    int y = area.top + std::max(0, (area.height() - height) / 2);
    for (const auto line : lines) {
        raster.draw(surface, alignedX(area, raster.measure(line), alignment), y, line, ink, area);
        y += kDialogLineHeight;
    }
}

std::optional<size_t> popupMenu(System &system, const Surface &display, int x, int y, uint32_t flags,
                                const std::vector<Win32Process::PopupMenuItem> &items, text::CodePage codePage,
                                const std::function<void()> &stop, int fieldWidth = 0, int fieldHeight = 0,
                                size_t selectedItem = size_t(-1)) {
    const bool combo = fieldWidth > 0;
    const bool notice = (flags & 0x14) == 0x14;
    int rowHeight = combo ? 13 : 20;
    constexpr int kPadding = 2;
    constexpr int kComboRows = 5;
    constexpr int kScrollWidth = 15;
    if (items.empty() || display.pixels.empty())
        return std::nullopt;
    std::vector<std::string> labels;
    const int count = int(items.size());
    int width = combo ? fieldWidth : 96;
    for (const auto &item : items) {
        std::string label = text::codePageToUtf8(item.label, codePage);
        if (!combo)
            label = captionText(label);
        const int labelWidth = kDialogFont.measure(label) + (combo ? 8 + (count > kComboRows ? kScrollWidth : 0) : 30);
        width = std::max(width, labelWidth);
        labels.push_back(std::move(label));
    }
    width = std::min(width, notice && display.w > 40 ? display.w - 40 : display.w);
    if (notice)
        for (const auto &label : labels)
            rowHeight = std::max(rowHeight,
                                 int(textLines(label, kDialogFont, width - 30, true).size()) * kDialogLineHeight + 6);
    const int usableRows = std::max(1, (display.h - 2 * kPadding) / rowHeight);
    const int rows = std::min(count, combo ? std::min(kComboRows, usableRows) : usableRows);
    const int height = rows * rowHeight + 2 * kPadding;
    int first = 0;
    x = std::clamp(x - ((flags & 8) ? width : (flags & 4) ? width / 2 : 0), 0, display.w - width);
    if (combo && y + height > display.h && y - fieldHeight >= height)
        y -= fieldHeight + height;
    y = std::clamp(y - ((flags & 0x20) ? height : (flags & 0x10) ? height / 2 : 0), 0, std::max(0, display.h - height));
    const Rect bounds{x, y, x + width, y + height};
    const int right = bounds.right - kPadding - (rows < count ? kScrollWidth : 0);
    const Rect scroll{right, y + 1, bounds.right - 1, bounds.bottom - 1};
    const auto rowAt = [&](int index) {
        const int top = y + kPadding + (index - first) * rowHeight;
        return Rect{x + kPadding, top, right, top + rowHeight};
    };
    const auto enabled = [&](int index) {
        return index >= 0 && index < count && items[size_t(index)].enabled && !items[size_t(index)].separator;
    };
    auto nextEnabled = [&](int current, int step) {
        for (int offset = 0; offset < count; ++offset) {
            current = (current + step + count) % count;
            if (enabled(current))
                return current;
        }
        return -1;
    };
    const auto drawMenu = [&](int selection) {
        Surface frame = display;
        fillColor(frame, bounds, {75, 75, 75});
        const Color face = combo ? Color{255, 255, 255} : Color{211, 211, 211};
        fillColor(frame, {x + 1, y + 1, bounds.right - 1, bounds.bottom - 1}, face);
        for (int index = first; index < first + rows; ++index) {
            const Rect row = rowAt(index);
            const auto &item = items[size_t(index)];
            if (item.separator) {
                fillColor(frame, {row.left + 4, row.top + 9, row.right - 4, row.top + 10}, {119, 119, 119});
                continue;
            }
            if (index == selection)
                fillColor(frame, row, {0, 0, 128});
            const Color ink = index == selection       ? Color{255, 255, 255}
                              : item.enabled || notice ? Color{0, 0, 0}
                                                       : Color{105, 105, 105};
            if (item.checked)
                font::drawText(frame, row.left + 6, row.top + 4, "x", ink);
            dialogLabel(frame, {row.left + (combo ? 3 : 20), row.top, row.right - 3, row.bottom}, labels[size_t(index)],
                        ink, TextAlignment::kLeft, notice);
        }
        if (rows < count) {
            fillColor(frame, scroll, {192, 192, 192});
            const int top = scroll.top + rowHeight;
            const int track = std::max(0, scroll.height() - 2 * rowHeight);
            const int thumb = track * rows / count;
            const int offset = (track - thumb) * first / (count - rows);
            fillColor(frame, {right + 2, top, scroll.right - 1, top + track}, {224, 224, 224});
            fillColor(frame, {right + 2, top + offset, scroll.right - 1, top + offset + thumb}, {128, 128, 128});
            for (int row = 0; row < 4; ++row) {
                const int left = right + 5 + row;
                const int end = scroll.right - 4 - row;
                const int up = scroll.top + 8 - row;
                const int down = scroll.bottom - 9 + row;
                fillColor(frame, {left, up, end, up + 1}, {0, 0, 0});
                fillColor(frame, {left, down, end, down + 1}, {0, 0, 0});
            }
        }
        system.updateScreen(frame);
    };
    const int firstEnabled = nextEnabled(-1, 1);
    int selection = selectedItem < items.size() ? int(selectedItem) : -1;
    if (selection < 0 && nextEnabled(firstEnabled, 1) == firstEnabled)
        selection = firstEnabled;
    const auto reveal = [&] {
        if (selection >= 0)
            first = std::clamp(first, std::max(0, selection - rows + 1), std::min(count - rows, selection));
    };
    reveal();
    bool pressed = false;
    drawMenu(selection);
    std::optional<size_t> result;
    for (Event event;;) {
        if (!system.pollEvent(event)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        const int previous = selection;
        const int previousFirst = first;
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
            stop();
            return std::nullopt;
        }
        if (event.type == EventType::kFocusLost)
            break;
        if (event.type == EventType::kKeyDown) {
            if (event.key == key::kEscape)
                break;
            if ((event.key == key::kReturn || event.key == key::kKpEnter) && selection >= 0) {
                result = size_t(selection);
                break;
            }
            if (event.key == key::kUp)
                selection = nextEnabled(selection < 0 ? 0 : selection, -1);
            else if (event.key == key::kDown)
                selection = nextEnabled(selection, 1);
            else if (event.key == key::kHome)
                selection = firstEnabled;
            else if (event.key == key::kEnd)
                selection = nextEnabled(0, -1);
            reveal();
        }
        if (event.type == EventType::kMouseWheel && rows < count) {
            first = std::clamp(first - event.wheelY, 0, count - rows);
            selection = -1;
        }
        const bool button = event.button == MouseButton::kLeft || ((flags & 2) && event.button == MouseButton::kRight);
        if (event.type == EventType::kMouseMove ||
            (button && (event.type == EventType::kMouseDown || event.type == EventType::kMouseUp))) {
            const int index = first + std::clamp((event.mouseY - y - kPadding) / rowHeight, 0, rows - 1);
            const bool inside = bounds.contains(event.mouseX, event.mouseY);
            const bool scrollHit = rows < count && scroll.contains(event.mouseX, event.mouseY);
            selection = inside && !scrollHit && enabled(index) ? index : -1;
            if (event.type == EventType::kMouseDown) {
                if (!inside)
                    break;
                if (scrollHit) {
                    const int top = scroll.top + rowHeight;
                    const int bottom = scroll.bottom - rowHeight;
                    if (event.mouseY < top)
                        first = std::max(0, first - 1);
                    else if (event.mouseY >= bottom)
                        first = std::min(count - rows, first + 1);
                    else
                        first = (event.mouseY - top) * (count - rows + 1) / (bottom - top);
                }
                pressed = !scrollHit;
            } else if (event.type == EventType::kMouseUp && pressed) {
                if (selection >= 0)
                    result = size_t(selection);
                break;
            }
        }
        if (selection != previous || first != previousFirst)
            drawMenu(selection);
    }
    system.updateScreen(display);
    return result;
}

void showOkDialog(System &system, const Surface &display, std::string_view caption, std::string_view message,
                  const std::function<void()> &stop) {
    constexpr Color kBlack{0, 0, 0};
    constexpr Color kBlue{0, 0, 128};
    constexpr int kPadding = 14;
    constexpr int kTitleHeight = 18;
    constexpr int kButtonWidth = 75;
    constexpr int kButtonHeight = 23;
    const int captionWidth = kDialogTitleFont.measure(caption) + 32;
    const int messageWidth = kDialogFont.measure(message) + 2 * kPadding;
    const int width = std::clamp(std::max(captionWidth, messageWidth), 200, display.w - 32);
    const int lines = int(textLines(message, kDialogFont, width - 2 * kPadding, true).size());
    const int height = kTitleHeight + 3 * kPadding + lines * kDialogLineHeight + kButtonHeight + 4;
    const int x = (display.w - width) / 2;
    const int y = (display.h - height) / 2;
    const Rect box{x, y, x + width, y + height};
    const Rect title{x + 3, y + 3, box.right - 3, y + 3 + kTitleHeight};
    const Rect close{title.right - 17, title.top + 2, title.right - 2, title.bottom - 2};
    const int buttonLeft = (display.w - kButtonWidth) / 2;
    const Rect ok{buttonLeft, box.bottom - kPadding - kButtonHeight, buttonLeft + kButtonWidth, box.bottom - kPadding};
    Surface frame = display;
    fillColor(frame, box, kDialogFace);
    dialogEdge(frame, box, kDialogLight, kBlack);
    dialogEdge(frame, {x + 1, y + 1, box.right - 1, box.bottom - 1}, kDialogFace, kDialogShadow);
    fillColor(frame, title, kBlue);
    dialogLabel(frame, {title.left + 3, title.top, close.left - 3, title.bottom}, caption, kDialogLight,
                TextAlignment::kLeft, false, kDialogTitleFont);
    dialogButton(frame, close, false);
    dialogLabel(frame, close, "×", kBlack, TextAlignment::kCenter);
    dialogLabel(frame, {x + kPadding, title.bottom + kPadding, box.right - kPadding, ok.top - kPadding}, message,
                kBlack, TextAlignment::kCenter, true);
    dialogButton(frame, ok, true);
    dialogLabel(frame, ok, "OK", kBlack, TextAlignment::kCenter);
    system.updateScreen(frame);

    int pressed = 0;
    for (Event event;;) {
        if (!system.pollEvent(event)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
            stop();
            return;
        }
        if (event.type == EventType::kKeyDown && !event.repeat &&
            (event.key == key::kReturn || event.key == key::kKpEnter || event.key == key::kEscape ||
             event.key == key::kSpace))
            break;
        if (event.type == EventType::kFocusLost)
            pressed = 0;
        if (event.button != MouseButton::kLeft)
            continue;
        const Point pointer{event.mouseX, event.mouseY};
        const int button = ok.contains(pointer) ? 1 : close.contains(pointer) ? 2 : 0;
        if (event.type == EventType::kMouseDown)
            pressed = button;
        else if (event.type == EventType::kMouseUp) {
            if (pressed && pressed == button)
                break;
            pressed = 0;
        }
    }
    system.updateScreen(display);
}

// Names are the guest's bytes in `codePage`, as its files are named on the
// host (Win32Process::hostPath): drawn, and typed, in it.
std::optional<std::string> chooseGameFile(System &system, const Surface &display, const std::filesystem::path &saves,
                                          const std::string &extension, bool save, size_t limit,
                                          text::CodePage codePage, const std::function<void()> &stop,
                                          const std::function<std::string(std::string_view)> &say) {
    std::vector<std::string> files;
    constexpr std::string_view kInvalidCharacters = "<>:\"/\\|?*";
    std::error_code error;
    for (auto it = std::filesystem::directory_iterator(saves, error);
         !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
        std::error_code itemError;
        if (!std::filesystem::is_regular_file(it->symlink_status(itemError)))
            continue;
        const auto filename = it->path().filename().string();
        if (text::hasSuffixIgnoreCase(filename, extension) &&
            filename.find_first_of(kInvalidCharacters) == std::string::npos)
            files.push_back(filename);
    }
    std::stable_sort(files.begin(), files.end(), fs::windowsNameLess);
    const int count = int(files.size());
    constexpr int kRows = 6;
    constexpr int kRowHeight = 18;
    const int x = (display.w - 394) / 2;
    const int y = (display.h - 222) / 2;
    const Rect box{x, y, x + 394, y + 222};
    const Rect list{x + 12, y + 34, box.right - 12, y + 34 + kRows * kRowHeight};
    const Rect scrollbar{list.right - 14, list.top, list.right, list.bottom};
    const int maxFirst = std::max(0, count - kRows);
    const int listRight = maxFirst ? scrollbar.left : list.right;
    const Rect field{x + 12, y + 155, box.right - 12, y + 174};
    const Rect cancel{box.right - 172, y + 193, box.right - 94, y + 214};
    const Rect accept{box.right - 90, y + 193, box.right - 12, y + 214};
    constexpr Color kBlack{0, 0, 0};
    constexpr Color kWhite{255, 255, 255};
    constexpr Color kBlue{0, 0, 128};
    std::string name;
    std::string status;
    std::string replace;
    int first = 0;
    int selected = -1;
    size_t cursor = 0;
    bool selectAll = false;
    const auto thumb = [&] {
        const int height = std::max(12, scrollbar.height() * kRows / std::max(1, count));
        const int top = scrollbar.top + (scrollbar.height() - height) * first / std::max(1, maxFirst);
        return Rect{scrollbar.left + 2, top, scrollbar.right - 2, top + height};
    };
    const auto nameChanged = [&] {
        selected = -1;
        replace.clear();
        status.clear();
    };
    const auto draw = [&] {
        Surface frame = display;
        fillColor(frame, box, {212, 212, 212});
        dialogEdge(frame, box, kDialogLight, kDialogShadow);
        fillColor(frame, {x + 2, y + 2, box.right - 2, y + 24}, kBlue);
        dialogLabel(frame, {x + 10, y + 2, box.right - 10, y + 24}, say(save ? "Save Game" : "Load Game"), kWhite,
                    TextAlignment::kLeft, false, kDialogTitleFont);
        fillColor(frame, list, kWhite);
        dialogEdge(frame, {list.left - 1, list.top - 1, list.right + 1, list.bottom + 1}, kDialogShadow, kDialogLight);
        if (files.empty())
            dialogLabel(frame, {list.left + 5, list.top, listRight - 5, list.top + kRowHeight}, say("No saved games"),
                        kBlack);
        for (int i = 0; i < kRows && first + i < count; ++i) {
            const bool active = selected == first + i;
            const int top = list.top + i * kRowHeight;
            if (active)
                fillColor(frame, {list.left, top, listRight, top + kRowHeight}, kBlue);
            dialogLabel(frame, {list.left + 5, top, listRight - 5, top + kRowHeight},
                        text::codePageToUtf8(files[size_t(first + i)], codePage), active ? kWhite : kBlack);
        }
        if (maxFirst) {
            fillColor(frame, scrollbar, {225, 225, 225});
            fillColor(frame, thumb(), {128, 128, 128});
        }
        dialogLabel(frame, {field.left, list.bottom, field.right, field.top}, say("File name"), kBlack);
        fillColor(frame, field, kWhite);
        dialogEdge(frame, field, kDialogShadow, kDialogLight);
        constexpr size_t kShown = 58;
        const size_t start = cursor > kShown ? cursor - kShown : 0;
        const auto visible = std::string_view(name).substr(start, kShown);
        if (selectAll && !visible.empty())
            fillColor(frame,
                      {field.left + 5, field.top + 2, field.left + 5 + int(visible.size()) * font::kAdvance,
                       field.bottom - 2},
                      kBlue);
        constexpr font::RasterFont kFileNameFont{font::kAdvance, 9, font::Spacing::kFixed};
        kFileNameFont.draw(frame, field.left + 5, field.top + 3, text::codePageToUtf8(visible, codePage),
                           selectAll ? kWhite : kBlack, field);
        const int caret = field.left + 5 + int(cursor - start) * font::kAdvance;
        if (!selectAll)
            fillColor(frame, {caret + 1, field.top + 3, caret + 2, field.bottom - 3}, kBlack);
        dialogLabel(frame, {field.left, field.bottom, field.right, cancel.top}, status, kBlack);
        dialogButton(frame, cancel, false);
        dialogButton(frame, accept, true);
        dialogLabel(frame, cancel, say("Cancel"), kBlack, TextAlignment::kCenter);
        const std::string action = say(!replace.empty() ? "Replace" : save ? "Save" : "Load");
        dialogLabel(frame, accept, action, kBlack, TextAlignment::kCenter);
        system.updateScreen(frame);
    };
    const auto select = [&](int index) {
        selected = index;
        name = files[size_t(index)];
        cursor = name.size();
        selectAll = false;
        first = std::clamp(first, std::max(0, index - kRows + 1), index);
        replace.clear();
        status.clear();
    };
    std::optional<std::string> result;
    system.setTextInput(true);
    draw();
    for (Event event;;) {
        if (!system.pollEvent(event)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
            stop();
            break;
        }
        const bool keyDown = event.type == EventType::kKeyDown;
        const bool clicked = event.type == EventType::kMouseUp && event.button == MouseButton::kLeft;
        if ((keyDown && event.key == key::kEscape) || (clicked && cancel.contains(event.mouseX, event.mouseY)))
            break;
        const bool onRow = clicked && list.contains(event.mouseX, event.mouseY) && event.mouseX < listRight;
        const int row = onRow ? first + (event.mouseY - list.top) / kRowHeight : -1;
        const bool doubleClick = !save && row >= 0 && row < count && event.clicks == 2;
        if (row >= 0 && row < count)
            select(row);
        if ((keyDown && !event.repeat && (event.key == key::kReturn || event.key == key::kKpEnter)) ||
            (clicked && event.clicks <= 1 && accept.contains(event.mouseX, event.mouseY)) || doubleClick) {
            std::string file = text::trim(name);
            if (!file.empty() && !text::hasSuffixIgnoreCase(file, extension))
                file += extension;
            if (file.empty() || file.size() + 1 > limit || file == extension || file.front() == '.') {
                status = say("Enter a valid filename.");
            } else {
                const auto path = fs::findFile(saves, file);
                if (!save && !path) {
                    status = say("Choose an existing saved game.");
                    draw();
                    continue;
                }
                if (path)
                    file = path->filename().string();
                if (save && path && replace != file) {
                    status = say("A save with this name already exists.");
                    replace = std::move(file);
                } else {
                    result = std::move(file);
                    break;
                }
            }
        } else if (onRow) {
            // Selection was updated before checking for a double-click.
        } else if (clicked && maxFirst && scrollbar.contains(event.mouseX, event.mouseY)) {
            const auto position = thumb();
            if (event.mouseY < position.top)
                first = std::max(0, first - kRows);
            else if (event.mouseY >= position.bottom)
                first = std::min(maxFirst, first + kRows);
        } else if (event.type == EventType::kMouseWheel) {
            first = std::clamp(first - event.wheelY, 0, maxFirst);
        } else if (clicked && field.contains(event.mouseX, event.mouseY)) {
            const size_t start = cursor > 58 ? cursor - 58 : 0;
            cursor = std::min(name.size(), start + size_t(std::max(0, event.mouseX - field.left - 5) / font::kAdvance));
            selectAll = false;
        } else if (keyDown && count &&
                   (event.key == key::kDown || event.key == key::kUp || event.key == key::kPageUp ||
                    event.key == key::kPageDown)) {
            const int direction = (event.key == key::kDown || event.key == key::kPageDown) ? 1 : -1;
            const int step = (event.key == key::kDown || event.key == key::kUp) ? 1 : kRows;
            select(std::clamp(selected + direction * step, 0, count - 1));
        } else if (keyDown && (event.mods & keymod::kCtrl) && event.key == 'a') {
            selectAll = !name.empty();
        } else if (keyDown && (event.key == key::kLeft || event.key == key::kRight || event.key == key::kHome ||
                               event.key == key::kEnd)) {
            if (event.key == key::kHome || (selectAll && event.key == key::kLeft))
                cursor = 0;
            else if (event.key == key::kEnd || (selectAll && event.key == key::kRight))
                cursor = name.size();
            else if (event.key == key::kLeft && cursor)
                --cursor;
            else if (event.key == key::kRight && cursor < name.size())
                ++cursor;
            selectAll = false;
        } else if (event.type == EventType::kTextInput ||
                   (keyDown && (event.key == key::kBackspace || event.key == key::kDelete))) {
            if (event.type == EventType::kTextInput) {
                const std::string_view input(event.text);
                for (const char typed : text::typedLetters(input, codePage)) {
                    const auto ch = uint8_t(typed);
                    if (kInvalidCharacters.find(char(ch)) != std::string_view::npos)
                        continue;
                    if (selectAll) {
                        name.clear();
                        cursor = 0;
                        selectAll = false;
                    }
                    if (name.size() >= limit)
                        break;
                    name.insert(cursor++, 1, char(ch));
                }
            } else if (selectAll) {
                name.clear();
                cursor = 0;
                selectAll = false;
            } else if (event.key == key::kBackspace && cursor) {
                name.erase(--cursor, 1);
            } else if (event.key == key::kDelete && cursor < name.size()) {
                name.erase(cursor, 1);
            }
            nameChanged();
        } else {
            continue;
        }
        draw();
    }
    system.setTextInput(false);
    system.updateScreen(display);
    return result;
}

} // namespace

std::function<void(std::string_view, std::string_view)>
addGdiSupport(Win32Process &process, std::function<void(const Surface &)> present, std::array<int, 2> &canvasOrigin,
              System *system, const std::filesystem::path &saves, const std::function<void()> &stop,
              const std::function<std::string(std::string_view)> &say) {
    process.paintOnShow = true;
    const char *gdi = "GDI32.dll";
    const char *user = "USER32.dll";
    const uint32_t deleteObject = process.standIn(gdi, "DeleteObject");
    auto display = std::make_shared<Surface>();
    display->create(process.screenWidth, process.screenHeight, PixelFormat::kRGBA32);
    struct Backdrop {
        bool fullBlit = false;
        Surface beforeClear;
    };
    auto backdrop = std::make_shared<Backdrop>();
    auto dialogUnderlays = std::make_shared<std::map<uint32_t, Surface>>();
    process.revealBehindWindow = [&process, display, dialogUnderlays, present, &canvasOrigin](uint32_t handle) {
        const auto saved = dialogUnderlays->extract(handle);
        const auto *window = process.window(handle);
        if (saved.empty() || !window)
            return;
        const int left = window->x - canvasOrigin[0];
        const int top = window->y - canvasOrigin[1];
        Rect bounds{left, top, left + window->width, top + window->height};
        bounds.clip({0, 0, display->w, display->h});
        if (bounds.isEmpty())
            return;
        for (int row = bounds.top; row < bounds.bottom; ++row)
            std::memcpy(display->row(row) + bounds.left * 4, saved.mapped().row(row) + bounds.left * 4,
                        size_t(bounds.width()) * 4);
        if (present)
            present(*display);
    };
    if (system) {
        process.selectPopupMenu = [system, display, &canvasOrigin, &process, stop](const auto &items, int x, int y,
                                                                                   uint32_t flags) {
            return popupMenu(*system, *display, x - canvasOrigin[0], y - canvasOrigin[1], flags, items,
                             process.codePage, stop);
        };
        process.selectComboItem = [system, display, &canvasOrigin, &process, stop](const auto &labels, const auto &area,
                                                                                   size_t selection) {
            std::vector<Win32Process::PopupMenuItem> items;
            items.reserve(labels.size());
            for (const auto &label : labels)
                items.push_back({label, true, false, false});
            return popupMenu(*system, *display, area[0] - canvasOrigin[0], area[1] + area[3] - canvasOrigin[1], 0,
                             items, process.codePage, stop, area[2], area[3], selection);
        };
    }
    const auto fileDialog = [system, display, saves, stop, say, &process](Cpu &cpu, bool save) {
        const uint32_t dialog = cpu.arg(0);
        constexpr uint32_t kOpenFileName95Size = 76;
        if (!system || !dialog || !cpu.valid(dialog, kOpenFileName95Size) || cpu.read32(dialog) < kOpenFileName95Size)
            return 0u;
        const uint32_t file = cpu.read32(dialog + 28);
        const uint32_t capacity = cpu.read32(dialog + 32);
        const uint32_t extensionAddress = cpu.read32(dialog + 60);
        if (!file || capacity < 5 || !cpu.valid(file, capacity) || !extensionAddress || !cpu.valid(extensionAddress, 1))
            return 0u;
        const std::string extension = "." + cpu.string(extensionAddress);
        const auto selected = chooseGameFile(*system, *display, saves, extension, save, std::min(256u, capacity - 3),
                                             process.codePage, stop, say);
        if (process.typedCodePage)
            system->setTextInput(true); // the dialog's typing over, the game's goes on
        if (!selected)
            return 0u;
        const std::string path = "C:\\" + *selected;
        if (!cpu.writeString(file, path, capacity))
            return 0u;
        cpu.write16(dialog + 56, 3); // offset of the filename in the full path
        cpu.write16(dialog + 58, uint16_t(path.size() - extension.size() + 1));
        const uint32_t title = cpu.read32(dialog + 36);
        if (title)
            cpu.writeString(title, *selected, cpu.read32(dialog + 40));
        return 1u;
    };
    process.provideStdcall("COMDLG32.DLL", "GetSaveFileNameA", 1,
                           [fileDialog](Cpu &cpu) { return fileDialog(cpu, true); });
    process.provideStdcall("COMDLG32.DLL", "GetOpenFileNameA", 1,
                           [fileDialog](Cpu &cpu) { return fileDialog(cpu, false); });
    process.provideStdcall("COMDLG32.DLL", "CommDlgExtendedError", 0, [](Cpu &) { return 0u; });
    process.paintStockWindow = [&process, display, backdrop, dialogUnderlays, present, &canvasOrigin](uint32_t handle) {
        const auto *win = process.window(handle);
        const auto area = process.clientArea(handle);
        if (!win || !area || !win->visible)
            return;
        const auto *parent = process.window(win->parent);
        const std::string cls = fs::toLower(win->className);
        const bool dialog = cls == "#32770";
        if (!dialog && (!parent || !parent->visible || parent->className != "#32770"))
            return;
        const uint32_t dialogHandle = dialog ? handle : win->parent;
        if (!dialogUnderlays->contains(dialogHandle)) {
            // A control can paint before its parent. Save the table before either draws.
            const std::string &title = dialog ? win->title : parent->title;
            // Windows keeps the title artwork behind the player dialog
            // (resource 0x178), known by its caption in any language.
            if (title == process.programDialogCaption(0x178) && !backdrop->beforeClear.pixels.empty()) {
                *display = std::exchange(backdrop->beforeClear, Surface{});
            }
            dialogUnderlays->emplace(dialogHandle, *display);
        }
        const int x = (*area)[0] - canvasOrigin[0];
        const int y = (*area)[1] - canvasOrigin[1];
        const int w = (*area)[2];
        const int h = (*area)[3];
        const std::string label = process.textToUtf8(win->title);
        constexpr Color kFace{192, 192, 192};
        constexpr Color kWhite{255, 255, 255};
        constexpr Color kShadow{96, 96, 96};
        constexpr Color kBlack{0, 0, 0};
        if (dialog) {
            const int left = win->x - canvasOrigin[0];
            const int top = win->y - canvasOrigin[1];
            fillColor(*display, {left, top, left + win->width, top + win->height}, kShadow);
            fillColor(*display, {left + 2, top + 2, left + win->width - 2, top + win->height - 2}, kFace);
            dialogEdge(*display, {left, top, left + win->width, top + win->height}, kWhite, kShadow);
            fillColor(*display, {left + 3, top + 3, left + win->width - 3, y - 1}, {0, 0, 128});
            dialogLabel(*display, {left + 6, top + 3, left + win->width - 6, y - 1}, label, kWhite,
                        TextAlignment::kLeft, false, kDialogTitleFont);
        } else if (cls == "combobox" || cls == "edit") {
            constexpr uint32_t kWsDisabled = 0x08000000;
            const bool enabled = !(win->style & kWsDisabled);
            const int fieldHeight = std::min(h, Win32Process::kComboFieldHeight);
            fillColor(*display, {x, y, x + w, y + fieldHeight}, kShadow);
            fillColor(*display, {x + 1, y + 1, x + w - 1, y + fieldHeight - 1}, enabled ? kWhite : kFace);
            dialogEdge(*display, {x, y, x + w, y + fieldHeight}, kShadow, kWhite);
            if (cls == "combobox") {
                const Rect button{x + w - Win32Process::kComboArrowWidth, y + 1, x + w - 1, y + fieldHeight - 1};
                fillColor(*display, button, kFace);
                dialogEdge(*display, button, kWhite, kShadow);
                for (int row = 0; row < 4; ++row)
                    fillColor(*display, {x + w - 14 + row, y + 8 + row, x + w - 6 - row, y + 9 + row},
                              enabled ? kBlack : kShadow);
            }
            const int arrow = cls == "combobox" ? Win32Process::kComboArrowWidth : 1;
            dialogLabel(*display, {x + 4, y + 1, x + w - arrow - 2, y + fieldHeight - 1}, label,
                        enabled ? kBlack : kShadow);
        } else if (cls == "button" && (win->style & 0xf) != 0xb) {
            constexpr uint32_t kWsDisabled = 0x08000000;
            const uint32_t type = win->style & 0xf;
            const Color ink = (win->style & kWsDisabled) ? kShadow : kBlack;
            const auto caption = captionText(label);
            if (type == 7) { // BS_GROUPBOX
                const int top = y + kDialogLineHeight / 2;
                fillColor(*display, {x, top, x + w, top + 1}, kShadow);
                fillColor(*display, {x, top, x + 1, y + h}, kShadow);
                fillColor(*display, {x + w - 1, top, x + w, y + h}, kWhite);
                fillColor(*display, {x, y + h - 1, x + w, y + h}, kWhite);
                if (!caption.empty()) {
                    const int right = std::min(x + w - 1, x + 10 + kDialogFont.measure(caption));
                    fillColor(*display, {x + 4, y, right, y + kDialogLineHeight}, kFace);
                    dialogLabel(*display, {x + 7, y, right - 2, y + kDialogLineHeight}, caption, ink);
                }
            } else if (type == 2 || type == 3 || type == 4 || type == 9) {
                const bool radio = type == 4 || type == 9;
                const int top = y + std::max(1, (h - 12) / 2);
                fillColor(*display, {x, y, x + w, y + h}, kFace);
                if (radio) {
                    constexpr std::array kEdges{3, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 3};
                    for (int row = 0; row < int(kEdges.size()); ++row) {
                        const int inset = kEdges[size_t(row)];
                        fillColor(*display, {x + inset, top + row, x + 12 - inset, top + row + 1}, kShadow);
                        if (row > 0 && row < 11)
                            fillColor(*display, {x + inset + 1, top + row, x + 11 - inset, top + row + 1}, kWhite);
                    }
                    if (win->checkState)
                        fillColor(*display, {x + 4, top + 4, x + 8, top + 8}, ink);
                } else {
                    fillColor(*display, {x, top, x + 12, top + 12}, kShadow);
                    fillColor(*display, {x + 1, top + 1, x + 11, top + 11}, kWhite);
                    if (win->checkState)
                        font::drawText(*display, x + 3, top + 2, "x", ink);
                }
                dialogLabel(*display, {x + 17, y, x + w - 1, y + h}, caption, ink);
            } else {
                dialogButton(*display, {x, y, x + w, y + h}, type == 1 || process.hasFocus(handle));
                dialogLabel(*display, {x + 3, y + 2, x + w - 3, y + h - 2}, caption, ink, TextAlignment::kCenter,
                            (win->style & 0x2000) != 0); // BS_MULTILINE
            }
        } else if (cls == "static" && !label.empty()) {
            const uint32_t type = win->style & 0x1f;
            const auto alignment = type == 1   ? TextAlignment::kCenter
                                   : type == 2 ? TextAlignment::kRight
                                               : TextAlignment::kLeft;
            const auto caption = (win->style & 0x80) ? label : captionText(label); // SS_NOPREFIX
            dialogLabel(*display, {x, y, x + w, y + h}, caption, kBlack, alignment, type <= 2);
        } else {
            return;
        }
        if (process.hasFocus(handle) && (cls == "button" || cls == "combobox" || cls == "edit") && w > 8 && h > 8) {
            const int right = x + w - 4;
            const int bottom = y + std::min(h, cls == "combobox" ? Win32Process::kComboFieldHeight : h) - 4;
            for (int dot = x + 3; dot < right; dot += 2) {
                fillColor(*display, {dot, y + 3, dot + 1, y + 4}, kShadow);
                fillColor(*display, {dot, bottom, dot + 1, bottom + 1}, kShadow);
            }
            for (int dot = y + 5; dot < bottom; dot += 2) {
                fillColor(*display, {x + 3, dot, x + 4, dot + 1}, kShadow);
                fillColor(*display, {right, dot, right + 1, dot + 1}, kShadow);
            }
        }
        if (present)
            present(*display);
    };
    auto defaultBitmap = std::make_shared<Bitmap>();
    defaultBitmap->pixels.create(1, 1, PixelFormat::kRGBA32);
    defaultBitmap->bits = 1;
    const uint32_t defaultHandle = process.addHandle(std::move(defaultBitmap));
    auto defaultPalette = std::make_shared<LogicalPalette>();
    defaultPalette->entries = {0x000000, 0x000080, 0x008000, 0x008080, 0x800000, 0x800080, 0x808000,
                               0xc0c0c0, 0xc0dcc0, 0xf0caa6, 0xf0fbff, 0xa4a0a0, 0x808080, 0x0000ff,
                               0x00ff00, 0x00ffff, 0xff0000, 0xff00ff, 0xffff00, 0xffffff};
    auto screenPalette = std::make_shared<std::vector<uint32_t>>(256);
    for (uint32_t i = 0; i < 256; ++i)
        (*screenPalette)[i] = i * 0x010101;
    std::copy_n(defaultPalette->entries.begin(), 10, screenPalette->begin());
    std::copy_n(defaultPalette->entries.begin() + 10, 10, screenPalette->end() - 10);
    const uint32_t deviceCaps = process.standIn(gdi, "GetDeviceCaps");
    process.provideStdcall(gdi, "GetDeviceCaps", 2,
                           [&process, deviceCaps, stockColors = uint32_t(defaultPalette->entries.size())](Cpu &cpu) {
                               // The high-scores dialog keeps the fixed colours at the two ends of its logical palette (0x41cfe4).
                               constexpr uint32_t kNumColors = 24;
                               if (process.screenBits == 8 && cpu.arg(1) == kNumColors)
                                   return stockColors;
                               uint32_t value = 0;
                               if (Error error = cpu.call(deviceCaps, {cpu.arg(0), cpu.arg(1)}, value))
                                   cpu.abort(error.message);
                               return value;
                           });
    const uint32_t defaultPaletteHandle = process.addHandle(std::move(defaultPalette));
    auto paletteUse = std::make_shared<uint32_t>(1); // SYSPAL_STATIC
    process.provideStdcall(user, "GetDC", 1, [&process, defaultPaletteHandle](Cpu &cpu) {
        auto context = std::make_shared<DrawingContext>();
        if (const uint32_t hwnd = cpu.arg(0)) {
            const auto area = process.clientArea(hwnd);
            if (!area)
                return 0u;
            context->origin = {(*area)[0], (*area)[1]};
            context->textBounds = Rect{0, 0, (*area)[2], (*area)[3]};
            const auto *window = process.window(hwnd);
            constexpr uint32_t kWsClipChildren = 0x02000000;
            constexpr uint32_t kWsClipSiblings = 0x04000000;
            constexpr uint32_t kWsExTransparent = 0x20;
            const auto excludeWindows = [&](uint32_t handle, uint32_t order, Error error) {
                const uint32_t getWindow = process.standIn("USER32.dll", "GetWindow");
                while (!error && handle) {
                    const auto *control = process.window(handle);
                    if (control && control->visible && !(control->exStyle & kWsExTransparent)) {
                        if (const auto bounds = process.clientArea(handle)) {
                            const int left = (*bounds)[0] - context->origin[0];
                            const int top = (*bounds)[1] - context->origin[1];
                            Rect overlap{left, top, left + (*bounds)[2], top + (*bounds)[3]};
                            overlap.clip({0, 0, (*area)[2], (*area)[3]});
                            if (!overlap.isEmpty())
                                context->exclusions.push_back(overlap);
                        }
                    }
                    error = cpu.call(getWindow, {handle, order}, handle);
                }
                if (error)
                    cpu.abort(error.message);
            };
            if (window && (window->style & kWsClipChildren)) {
                uint32_t child = 0;
                Error error = cpu.call(process.standIn("USER32.dll", "GetTopWindow"), {hwnd}, child);
                excludeWindows(child, 2, std::move(error)); // GW_HWNDNEXT
            }
            if (window && (window->style & kWsClipSiblings)) {
                uint32_t sibling = 0;
                Error error = cpu.call(process.standIn("USER32.dll", "GetWindow"), {hwnd, 3}, sibling);
                excludeWindows(sibling, 3, std::move(error)); // GW_HWNDPREV
            }
        }
        context->palette = defaultPaletteHandle;
        context->display = true;
        return process.addHandle(std::move(context));
    });
    process.provideStdcall(user, "ReleaseDC", 2, [&process](Cpu &cpu) {
        const uint32_t handle = cpu.arg(1);
        return process.object<DrawingContext>(handle) && process.closeHandle(handle) ? 1u : 0u;
    });
    process.provideStdcall(gdi, "CreateCompatibleDC", 1, [&process, defaultHandle, defaultPaletteHandle](Cpu &) {
        auto context = std::make_shared<DrawingContext>();
        context->bitmap = defaultHandle;
        context->palette = defaultPaletteHandle;
        return process.addHandle(std::move(context));
    });
    process.provideStdcall(gdi, "DeleteDC", 1, [&process](Cpu &cpu) {
        const uint32_t handle = cpu.arg(0);
        return process.object<DrawingContext>(handle) && process.closeHandle(handle) ? 1u : 0u;
    });
    process.provideStdcall(gdi, "CreateBitmap", 5, [&process](Cpu &cpu) {
        const int32_t width = int32_t(cpu.arg(0));
        const int32_t height = int32_t(cpu.arg(1));
        const uint32_t depth = cpu.arg(3);
        const uint32_t bits = cpu.arg(4);
        if (width <= 0 || height <= 0 || uint64_t(width) * height > cpu.memorySize() / 4 || cpu.arg(2) != 1 ||
            (depth != 8 && depth != 16))
            return 0u;
        const uint32_t pitch = ((uint32_t(width) * depth + 15) / 16) * 2;
        if (bits && !cpu.valid(bits, pitch * uint32_t(height)))
            return 0u;
        auto bitmap = std::make_shared<Bitmap>();
        bitmap->bits = uint16_t(depth);
        bitmap->pixels.create(width, height, PixelFormat::kRGBA32);
        for (int y = 0; y < height; ++y) {
            const uint8_t *src = bits ? cpu.bytes() + bits + uint32_t(y) * pitch : nullptr;
            uint8_t *row = bitmap->pixels.row(y);
            for (int x = 0; x < width; ++x) {
                const uint8_t index = src && depth == 8 ? src[x] : 0;
                const auto color =
                    src && depth == 16 ? rgb16(src + x * 2, kRgb565) : std::array<uint8_t, 4>{index, index, index, 255};
                std::copy(color.begin(), color.end(), row + x * 4);
            }
        }
        return process.addHandle(std::move(bitmap));
    });
    process.provideStdcall(user, "LoadBitmapA", 2, [&process](Cpu &cpu) {
        constexpr const char *kKernel = "KERNEL32.dll";
        const uint32_t module = cpu.arg(0);
        uint32_t handle = 0;
        uint32_t size = 0;
        uint32_t address = 0;
        if (cpu.call(process.standIn(kKernel, "FindResourceA"), {module, cpu.arg(1), 2}, handle) || !handle ||
            cpu.call(process.standIn(kKernel, "SizeofResource"), {module, handle}, size) || !size ||
            cpu.call(process.standIn(kKernel, "LoadResource"), {module, handle}, address) || !address ||
            !cpu.valid(address, size))
            return 0u;
        image::Bitmap decoded;
        if (image::decodeDib(cpu.bytes() + address, size, decoded))
            return 0u;
        auto bitmap = std::make_shared<Bitmap>();
        bitmap->bits = uint16_t(process.screenBits);
        if (decoded.indexed()) {
            bitmap->pixels.create(decoded.surface.w, decoded.surface.h, PixelFormat::kRGBA32);
            for (int y = 0; y < decoded.surface.h; ++y) {
                for (int x = 0; x < decoded.surface.w; ++x) {
                    const uint8_t index = decoded.surface.row(y)[x];
                    uint8_t *pixel = bitmap->pixels.row(y) + 4 * x;
                    decoded.palette.getColor(index, pixel[0], pixel[1], pixel[2]);
                    pixel[3] = 255;
                }
            }
        } else {
            bitmap->pixels = std::move(decoded.surface);
        }
        return process.addHandle(std::move(bitmap));
    });
    process.provideStdcall(gdi, "CreateDIBSection", 6, [&process](Cpu &cpu) {
        const uint32_t out = cpu.arg(3);
        if (!out || !cpu.valid(out, 4) || cpu.arg(4))
            return 0u;
        cpu.write32(out, 0);
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const auto palette = dc ? process.object<LogicalPalette>(dc->palette) : nullptr;
        auto dib = readDib(cpu, cpu.arg(1), cpu.arg(2), palette.get());
        if (!dib || dib->width * dib->height > cpu.memorySize() / 4) {
            cpu.abort("unsupported CreateDIBSection bitmap format");
            return 0u;
        }
        const uint32_t size = uint32_t(dib->pitch * dib->height);
        const uint32_t bits = process.memory().alloc(size);
        if (!bits)
            return 0u;
        std::fill_n(cpu.memory().data() + bits, size, uint8_t(0));
        auto bitmap = std::make_shared<Bitmap>();
        bitmap->pixels.create(int(dib->width), int(dib->height), PixelFormat::kRGBA32);
        bitmap->bits = dib->bitsPerPixel;
        bitmap->section = std::move(dib);
        bitmap->bitsAddress = bits;
        cpu.write32(out, bits);
        return process.addHandle(std::move(bitmap));
    });
    process.provideStdcall(gdi, "SetDIBColorTable", 4, [&process](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const auto bitmap = dc ? process.object<Bitmap>(dc->bitmap) : nullptr;
        const uint32_t first = cpu.arg(1);
        const uint32_t data = cpu.arg(3);
        if (!bitmap || !bitmap->section || bitmap->section->bitsPerPixel > 8 || first >= 256 || !data)
            return 0u;
        const uint32_t count = std::min(cpu.arg(2), 256u - first);
        if (!cpu.valid(data, count * 4))
            return 0u;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t bgr = cpu.read32(data + i * 4);
            bitmap->section->colors[first + i] = {uint8_t(bgr >> 16), uint8_t(bgr >> 8), uint8_t(bgr), 255};
        }
        return count;
    });
    // Drawing operations are synchronous, so there are no buffered operations to flush.
    process.provideStdcall(gdi, "GdiFlush", 0, [](Cpu &) { return 1u; });
    const uint32_t defaultFont = process.addHandle(std::make_shared<Font>());
    process.provideStdcall(gdi, "CreateFontA", 14, [&process](Cpu &cpu) {
        const int64_t height = int32_t(cpu.arg(0));
        const uint32_t width = cpu.arg(1);
        if (height < -32767 || height > 32767 || width > 32767)
            return 0u;
        auto font = std::make_shared<Font>();
        if (height) {
            font->height = uint32_t(height < 0 ? -height : height);
            font->raster.capHeight = std::max(1, int(font->height) * 5 / 7);
            font->raster.advance = std::max(1, (int(font->height) + 1) / 2);
        }
        if (width) {
            font->raster.advance = int(width);
            font->raster.spacing = font::Spacing::kFixed;
        }
        return process.addHandle(std::move(font));
    });
    process.provideStdcall(gdi, "GetTextExtentPointA", 4, [&process, defaultFont](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const uint32_t count = cpu.arg(2);
        const uint32_t out = cpu.arg(3);
        if (!dc || !out || !cpu.valid(out, 8) || (count && !cpu.valid(cpu.arg(1), count)))
            return 0u;
        const auto font = process.object<Font>(dc->font ? dc->font : defaultFont);
        if (!font)
            return 0u;
        int width = 0;
        if (count) {
            const auto *bytes = reinterpret_cast<const char *>(cpu.bytes() + cpu.arg(1));
            width = font->raster.measure(process.textToUtf8(std::string_view(bytes, count)));
        }
        cpu.write32(out, uint32_t(width));
        cpu.write32(out + 4, font->height);
        return 1u;
    });
    process.provideStdcall(gdi, "SelectObject", 2, [&process, defaultFont](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        if (dc && process.object<Font>(cpu.arg(1))) {
            const uint32_t previous = std::exchange(dc->font, cpu.arg(1));
            return previous ? previous : defaultFont;
        }
        if (!dc || dc->display || !process.object<Bitmap>(cpu.arg(1)))
            return 0u;
        return std::exchange(dc->bitmap, cpu.arg(1));
    });
    process.provideStdcall(gdi, "GetObjectA", 3, [&process](Cpu &cpu) {
        const auto bitmap = process.object<Bitmap>(cpu.arg(0));
        const uint32_t out = cpu.arg(2);
        constexpr uint32_t kBitmapSize = 24;
        if (!bitmap)
            return 0u;
        if (!out)
            return kBitmapSize;
        if (cpu.arg(1) < kBitmapSize || !cpu.valid(out, kBitmapSize))
            return 0u;
        cpu.write32(out, 0);
        cpu.write32(out + 4, uint32_t(bitmap->pixels.w));
        cpu.write32(out + 8, uint32_t(bitmap->pixels.h));
        cpu.write32(out + 12, bitmap->section ? uint32_t(bitmap->section->pitch)
                                              : ((uint32_t(bitmap->pixels.w) * bitmap->bits + 15) / 16) * 2);
        cpu.write16(out + 16, 1);
        cpu.write16(out + 18, bitmap->bits);
        cpu.write32(out + 20, bitmap->bitsAddress);
        return kBitmapSize;
    });
    process.provideStdcall(gdi, "GetBitmapBits", 3, [&process](Cpu &cpu) {
        const auto bitmap = process.object<Bitmap>(cpu.arg(0));
        if (!bitmap || bitmap->bits != 16 || bitmap->section)
            return 0u;
        const uint32_t pitch = uint32_t(bitmap->pixels.w) * 2;
        const uint32_t capacity = pitch * uint32_t(bitmap->pixels.h);
        const uint32_t dest = cpu.arg(2);
        if (!dest)
            return capacity;
        const int32_t requested = int32_t(cpu.arg(1));
        if (requested <= 0)
            return 0u;
        const uint32_t count = std::min(uint32_t(requested), capacity);
        if (!cpu.valid(dest, count))
            return 0u;
        uint8_t *out = cpu.pixels() + dest;
        for (uint32_t i = 0; i < count; i += 2) {
            const uint8_t *pixel = bitmap->pixels.row(int(i / pitch)) + (i % pitch) * 2;
            const uint16_t value = uint16_t((pixel[0] >> 3) << 11 | (pixel[1] >> 2) << 5 | (pixel[2] >> 3));
            out[i] = uint8_t(value);
            if (i + 1 < count)
                out[i + 1] = uint8_t(value >> 8);
        }
        return count;
    });
    process.provideStdcall(gdi, "BitBlt", 9, [&process, display, backdrop, present, &canvasOrigin](Cpu &cpu) {
        const auto dest = process.object<DrawingContext>(cpu.arg(0));
        if (!dest)
            return 0u;
        const auto bitmap = process.object<Bitmap>(dest->bitmap);
        Surface *target = dest->display ? display.get() : bitmap ? &bitmap->pixels : nullptr;
        if (!target)
            return 0u;
        constexpr uint32_t kBlackness = 0x00000042;
        constexpr uint32_t kWhiteness = 0x00ff0062;
        constexpr uint32_t kSrcCopy = 0x00cc0020;
        const uint32_t operation = cpu.arg(8);
        if (operation != kBlackness && operation != kWhiteness && operation != kSrcCopy) {
            cpu.abort("unsupported BitBlt raster operation");
            return 0u;
        }
        const int32_t width = int32_t(cpu.arg(3));
        const int32_t height = int32_t(cpu.arg(4));
        // The first full-canvas clear establishes the origin for its child controls (0x40800b).
        const bool wholeCanvas = dest->display && width == display->w && height == display->h;
        if (wholeCanvas && operation == kBlackness) {
            if (std::exchange(backdrop->fullBlit, false))
                backdrop->beforeClear = *display;
            canvasOrigin = dest->origin;
        }
        const auto origin = [&canvasOrigin](const DrawingContext &dc, size_t axis) {
            return dc.display ? int64_t(dc.origin[axis]) - canvasOrigin[axis] : 0;
        };
        const int64_t x = int32_t(cpu.arg(1)) + origin(*dest, 0);
        const int64_t y = int32_t(cpu.arg(2)) + origin(*dest, 1);
        const int left = int(std::clamp<int64_t>(x, 0, target->w));
        const int top = int(std::clamp<int64_t>(y, 0, target->h));
        const int right = int(std::clamp<int64_t>(x + width, 0, target->w));
        const int bottom = int(std::clamp<int64_t>(y + height, 0, target->h));
        const auto clipped = [&](int col, int row) {
            return excluded(*dest, col - origin(*dest, 0), row - origin(*dest, 1));
        };
        if (operation == kSrcCopy) {
            const auto sourceDc = process.object<DrawingContext>(cpu.arg(5));
            if (!sourceDc)
                return 0u;
            const auto sourceBitmap = process.object<Bitmap>(sourceDc->bitmap);
            if (sourceBitmap)
                refreshBitmap(cpu.bytes(), *sourceBitmap);
            const Surface *source = sourceDc->display ? display.get() : sourceBitmap ? &sourceBitmap->pixels : nullptr;
            if (!source)
                return 0u;
            const Surface snapshot = source == target ? *source : Surface{};
            if (source == target)
                source = &snapshot;
            const int64_t sx = int32_t(cpu.arg(6)) + origin(*sourceDc, 0) - x;
            const int64_t sy = int32_t(cpu.arg(7)) + origin(*sourceDc, 1) - y;
            for (int row = top; row < bottom; ++row) {
                for (int col = left; col < right; ++col) {
                    if (sx + col >= 0 && sx + col < source->w && sy + row >= 0 && sy + row < source->h &&
                        !clipped(col, row))
                        std::memcpy(target->row(row) + col * 4, source->row(int(sy + row)) + int(sx + col) * 4, 4);
                }
            }
        } else {
            const uint8_t tone = operation == kBlackness ? 0 : 255;
            const std::array<uint8_t, 4> color{tone, tone, tone, 255};
            for (int row = top; row < bottom; ++row)
                for (int col = left; col < right; ++col)
                    if (!clipped(col, row))
                        std::copy(color.begin(), color.end(), target->row(row) + col * 4);
        }
        if (wholeCanvas && operation == kSrcCopy) {
            backdrop->fullBlit = true;
            backdrop->beforeClear = {};
        }
        if (dest->display && present)
            present(*display);
        return 1u;
    });
    process.provideStdcall(gdi, "SetBkMode", 2, [&process](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const uint32_t mode = cpu.arg(1);
        return dc && (mode == 1 || mode == 2) ? std::exchange(dc->backgroundMode, mode) : 0u;
    });
    process.provideStdcall(gdi, "SetPixel", 4, [&process, display, present, &canvasOrigin](Cpu &cpu) {
        constexpr uint32_t kInvalidColor = 0xffffffffu;
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        if (!dc)
            return kInvalidColor;
        const auto bitmap = process.object<Bitmap>(dc->bitmap);
        Surface *target = dc->display ? display.get() : bitmap ? &bitmap->pixels : nullptr;
        const int64_t x = int32_t(cpu.arg(1));
        const int64_t y = int32_t(cpu.arg(2));
        const int64_t destX = x + (dc->display ? int64_t(dc->origin[0]) - canvasOrigin[0] : 0);
        const int64_t destY = y + (dc->display ? int64_t(dc->origin[1]) - canvasOrigin[1] : 0);
        if (!target || destX < 0 || destY < 0 || destX >= target->w || destY >= target->h || excluded(*dc, x, y))
            return kInvalidColor;
        const Color color = rgbColor(cpu.arg(3));
        const std::array<uint8_t, 4> rgba{color.r, color.g, color.b, 255};
        std::copy(rgba.begin(), rgba.end(), target->row(int(destY)) + int(destX) * 4);
        if (dc->display && present)
            present(*display);
        return cpu.arg(3) & 0xffffff;
    });
    process.provideStdcall(gdi, "SetBkColor", 2, [&process](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        return dc ? std::exchange(dc->backgroundColor, cpu.arg(1)) : 0xffffffffu;
    });
    process.provideStdcall(gdi, "SetTextColor", 2, [&process](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        return dc ? std::exchange(dc->textColor, cpu.arg(1)) : 0xffffffffu;
    });
    const auto outputText = [&process, display, present, &canvasOrigin](const DrawingContext &dc, const Font &font,
                                                                        int64_t x, int64_t y, std::string_view label,
                                                                        std::optional<Rect> clip) {
        const auto bitmap = process.object<Bitmap>(dc.bitmap);
        Surface *dest = dc.display ? display.get() : bitmap ? &bitmap->pixels : nullptr;
        if (!dest)
            return 0u;
        const int64_t dx = dc.display ? int64_t(dc.origin[0]) - canvasOrigin[0] : 0;
        const int64_t dy = dc.display ? int64_t(dc.origin[1]) - canvasOrigin[1] : 0;
        Rect bounds{0, 0, dest->w, dest->h};
        const auto clipLocal = [&](Rect area) {
            bounds.clip({pixelCoordinate(area.left + dx), pixelCoordinate(area.top + dy),
                         pixelCoordinate(area.right + dx), pixelCoordinate(area.bottom + dy)});
        };
        if (dc.textBounds)
            clipLocal(*dc.textBounds);
        if (clip)
            clipLocal(*clip);
        x += dx;
        y += dy;
        if (dc.backgroundMode == 2) {
            Rect background{pixelCoordinate(x), pixelCoordinate(y), pixelCoordinate(x + font.raster.measure(label)),
                            pixelCoordinate(y + font.height)};
            background.clip(bounds);
            fillColor(*dest, background, rgbColor(dc.backgroundColor));
        }
        const int textTop = std::max(0, (int(font.height) - font.raster.capHeight) / 2);
        font.raster.draw(*dest, pixelCoordinate(x), pixelCoordinate(y + textTop), label, rgbColor(dc.textColor),
                         bounds);
        if (dc.display && present)
            present(*display);
        return 1u;
    };
    process.provideStdcall(gdi, "TextOutA", 5, [&process, defaultFont, outputText](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const uint32_t count = cpu.arg(4);
        const uint32_t address = cpu.arg(3);
        if (!dc || !address || !cpu.valid(address, count))
            return 0u;
        const std::string_view label(reinterpret_cast<const char *>(cpu.bytes() + address), count);
        const auto selectedFont = process.object<Font>(dc->font ? dc->font : defaultFont);
        if (!selectedFont)
            return 0u;
        return outputText(*dc, *selectedFont, int32_t(cpu.arg(1)), int32_t(cpu.arg(2)), process.textToUtf8(label), {});
    });
    process.provideStdcall(user, "DrawTextA", 5, [&process, defaultFont, outputText](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const uint32_t address = cpu.arg(1);
        const int count = int32_t(cpu.arg(2));
        const uint32_t rect = cpu.arg(3);
        const uint32_t flags = cpu.arg(4);
        if (!dc || !address || !rect || !cpu.valid(rect, 16) || count < -1 ||
            !cpu.valid(address, count < 0 ? 1 : uint32_t(count)))
            return 0u;
        const auto selected = process.object<Font>(dc->font ? dc->font : defaultFont);
        if (!selected)
            return 0u;
        auto label = process.textToUtf8(cpu.string(address, count < 0 ? 4096 : size_t(count)));
        if (!(flags & 0x800)) // DT_NOPREFIX
            label = captionText(label);
        const bool single = flags & 0x20; // DT_SINGLELINE
        if (single) {
            std::replace(label.begin(), label.end(), '\r', ' ');
            std::replace(label.begin(), label.end(), '\n', ' ');
        }
        const Rect area{int32_t(cpu.read32(rect)), int32_t(cpu.read32(rect + 4)), int32_t(cpu.read32(rect + 8)),
                        int32_t(cpu.read32(rect + 12))};
        const auto &raster = selected->raster;
        const int available = pixelWidth(area);
        const auto lines = textLines(label, raster, available, !single && (flags & 0x10)); // DT_WORDBREAK
        const int height = pixelCoordinate(int64_t(lines.size()) * selected->height);
        if (flags & 0x400) { // DT_CALCRECT
            int width = 0;
            for (const auto line : lines)
                width = std::max(width, raster.measure(line));
            cpu.write32(rect + 8, uint32_t(pixelCoordinate(int64_t(area.left) +
                                                           std::max(width, lines.size() > 1 ? available : 0))));
            cpu.write32(rect + 12, uint32_t(pixelCoordinate(int64_t(area.top) + height)));
            return uint32_t(height);
        }
        const auto alignment = (flags & 1)   ? TextAlignment::kCenter
                               : (flags & 2) ? TextAlignment::kRight
                                             : TextAlignment::kLeft;
        int64_t y = area.top;
        if (single && (flags & 4)) // DT_VCENTER
            y += (int64_t(area.bottom) - area.top - height) / 2;
        else if (single && (flags & 8)) // DT_BOTTOM
            y = int64_t(area.bottom) - height;
        const auto clip = (flags & 0x100) ? std::nullopt : std::optional(area); // DT_NOCLIP
        for (const auto line : lines) {
            if (!outputText(*dc, *selected, alignedX(area, raster.measure(line), alignment), y, line, clip))
                return 0u;
            y += int(selected->height);
        }
        return uint32_t(height);
    });
    process.provideStdcall(gdi, "CreateSolidBrush", 1,
                           [&process](Cpu &cpu) { return process.addHandle(std::make_shared<Brush>(cpu.arg(0))); });
    process.provideStdcall(user, "FillRect", 3, [&process, display, present, &canvasOrigin](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const uint32_t address = cpu.arg(1);
        const uint32_t brush = cpu.arg(2);
        if (!dc || !address || !cpu.valid(address, 16))
            return 0u;
        Color color;
        if (const auto solid = process.object<Brush>(brush)) {
            color = solid->color;
        } else if (brush > 0 && brush <= 31) {
            uint32_t rgb = 0;
            if (Error error = cpu.call(process.standIn("USER32.dll", "GetSysColor"), {brush - 1}, rgb)) {
                cpu.abort(error.message);
                return 0u;
            }
            color = rgbColor(rgb);
        } else if (brush >= 0x28000 && brush <= 0x28004) {
            constexpr uint8_t kStockBrush[] = {255, 192, 128, 64, 0};
            const uint8_t shade = kStockBrush[brush - 0x28000];
            color = {shade, shade, shade};
        } else {
            return 0u;
        }
        const auto bitmap = process.object<Bitmap>(dc->bitmap);
        Surface *dest = dc->display ? display.get() : bitmap ? &bitmap->pixels : nullptr;
        if (!dest)
            return 0u;
        Rect bounds{int32_t(cpu.read32(address)), int32_t(cpu.read32(address + 4)), int32_t(cpu.read32(address + 8)),
                    int32_t(cpu.read32(address + 12))};
        if (dc->display)
            bounds.translate(dc->origin[0] - canvasOrigin[0], dc->origin[1] - canvasOrigin[1]);
        fillColor(*dest, bounds, color);
        if (dc->display && present)
            present(*display);
        return 1u;
    });
    process.provideStdcall(gdi, "SetStretchBltMode", 2, [&process](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const uint32_t mode = cpu.arg(1);
        if (!dc || mode < 1 || mode > 4)
            return 0u;
        return std::exchange(dc->stretchMode, mode);
    });
    process.provideStdcall(
        gdi, "StretchDIBits", 13, [&process, display, &canvasOrigin, present = std::move(present)](Cpu &cpu) {
            const auto dc = process.object<DrawingContext>(cpu.arg(0));
            const uint32_t bits = cpu.arg(9);
            constexpr uint32_t kSrcCopy = 0x00cc0020;
            if (!dc || !bits || cpu.arg(12) != kSrcCopy)
                return 0u;
            const auto palette = process.object<LogicalPalette>(dc->palette);
            const auto dib = readDib(cpu, cpu.arg(10), cpu.arg(11), palette.get());
            if (!dib) {
                cpu.abort("unsupported StretchDIBits bitmap format");
                return 0u;
            }
            const uint64_t bitSize = uint64_t(dib->pitch) * uint64_t(dib->height);
            if (bitSize > UINT32_MAX || !cpu.valid(bits, uint32_t(bitSize)))
                return 0u;
            const auto bitmap = process.object<Bitmap>(dc->bitmap);
            Surface *dest = dc->display ? display.get() : bitmap ? &bitmap->pixels : nullptr;
            const int64_t destWidth = int32_t(cpu.arg(3));
            const int64_t destHeight = int32_t(cpu.arg(4));
            const int64_t sourceWidth = int32_t(cpu.arg(7));
            const int64_t sourceHeight = int32_t(cpu.arg(8));
            if (!dest || destWidth <= 0 || destHeight <= 0 || sourceWidth <= 0 || sourceHeight <= 0)
                return 0u;
            const int64_t left =
                int64_t(int32_t(cpu.arg(1))) + (dc->display ? int64_t(dc->origin[0]) - canvasOrigin[0] : 0);
            const int64_t top =
                int64_t(int32_t(cpu.arg(2))) + (dc->display ? int64_t(dc->origin[1]) - canvasOrigin[1] : 0);
            const int64_t sx = int32_t(cpu.arg(5));
            const int64_t sy = int32_t(cpu.arg(6));
            for (int y = int(std::clamp<int64_t>(top, 0, dest->h)); y < std::min<int64_t>(dest->h, top + destHeight);
                 ++y) {
                int64_t row = (y - top) * sourceHeight / destHeight;
                row = dib->topDown ? sy + row : sy + sourceHeight - row - 1;
                if (row < 0 || row >= dib->height)
                    continue;
                for (int x = int(std::clamp<int64_t>(left, 0, dest->w));
                     x < std::min<int64_t>(dest->w, left + destWidth); ++x) {
                    const int64_t column = sx + (x - left) * sourceWidth / destWidth;
                    if (column < 0 || column >= dib->width)
                        continue;
                    const auto *src = cpu.bytes() + bits + row * dib->pitch;
                    const auto color = pixelColor(*dib, src, uint32_t(column));
                    std::copy(color.begin(), color.end(), dest->row(y) + x * 4);
                }
            }
            if (dc->display && present)
                present(*display);
            return uint32_t(sourceHeight);
        });
    process.provideStdcall(gdi, "SetDIBits", 7, [&process](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const auto bitmap = process.object<Bitmap>(cpu.arg(1));
        const uint32_t bits = cpu.arg(4);
        if (!dc || !bitmap || !bits)
            return 0u;
        const auto palette = process.object<LogicalPalette>(dc->palette);
        const auto dib = readDib(cpu, cpu.arg(5), cpu.arg(6), palette.get());
        if (!dib || dib->width != bitmap->pixels.w || dib->height != bitmap->pixels.h) {
            const uint32_t info = cpu.arg(5);
            std::string message = "unsupported SetDIBits bitmap format";
            if (info && cpu.valid(info, 40)) {
                message +=
                    " header=" + std::to_string(cpu.read32(info)) + " bpp=" + std::to_string(cpu.read16(info + 14)) +
                    " compression=" + std::to_string(cpu.read32(info + 16)) +
                    " width=" + std::to_string(cpu.read32(info + 4)) +
                    " height=" + std::to_string(int32_t(cpu.read32(info + 8))) + " usage=" + std::to_string(cpu.arg(6));
            }
            cpu.abort(message);
            return 0u;
        }
        const uint32_t first = cpu.arg(2);
        if (first >= dib->height)
            return 0u;
        const uint32_t count = std::min(cpu.arg(3), uint32_t(dib->height) - first);
        const int64_t bitSize = dib->pitch * count;
        if (bitSize > UINT32_MAX || !cpu.valid(bits, uint32_t(bitSize)))
            return 0u;
        for (uint32_t row = 0; row < count; ++row) {
            const int destRow = dib->topDown ? int(first + row) : int(dib->height - first - row - 1);
            uint8_t *dest = bitmap->pixels.row(destRow);
            const uint8_t *src = cpu.bytes() + bits + row * dib->pitch;
            for (uint32_t x = 0; x < dib->width; ++x) {
                const auto color = pixelColor(*dib, src, x);
                std::copy(color.begin(), color.end(), dest + x * 4);
            }
        }
        return count;
    });
    process.provideStdcall(gdi, "CreateDIBitmap", 6, [&process](Cpu &cpu) {
        const uint32_t header = cpu.arg(1);
        const uint32_t dc = cpu.arg(0);
        const uint32_t data = cpu.arg(3);
        const uint32_t info = cpu.arg(4);
        const uint32_t usage = cpu.arg(5);
        constexpr uint32_t kCbmInit = 4;
        if (!header || !cpu.valid(header, 40))
            return 0u;
        const int64_t signedHeight = int32_t(cpu.read32(header + 8));
        const uint32_t height = uint32_t(signedHeight < 0 ? -signedHeight : signedHeight);
        uint32_t bitmap = 0;
        constexpr const char *kGdi = "GDI32.dll";
        if (Error error =
                cpu.call(process.standIn(kGdi, "CreateBitmap"), {cpu.read32(header + 4), height, 1, 8, 0}, bitmap)) {
            cpu.abort(error.message);
            return 0u;
        }
        if (bitmap && (cpu.arg(2) & kCbmInit)) {
            uint32_t rows = 0;
            if (Error error =
                    cpu.call(process.standIn(kGdi, "SetDIBits"), {dc, bitmap, 0, height, data, info, usage}, rows)) {
                cpu.abort(error.message);
                return 0u;
            }
            if (rows != height) {
                process.closeHandle(bitmap);
                return 0u;
            }
        }
        return bitmap;
    });
    process.provideStdcall(gdi, "CreatePalette", 1, [&process](Cpu &cpu) {
        const uint32_t address = cpu.arg(0);
        if (!cpu.valid(address, 4) || cpu.read16(address) != 0x300)
            return 0u;
        const uint32_t count = cpu.read16(address + 2);
        if (count > 256 || !cpu.valid(address + 4, count * 4))
            return 0u;
        auto palette = std::make_shared<LogicalPalette>();
        for (uint32_t index = 0; index < count; ++index)
            palette->entries.push_back(cpu.read32(address + 4 + index * 4));
        return process.addHandle(std::move(palette));
    });
    process.provideStdcall(gdi, "SelectPalette", 3, [&process](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        if (!dc || !process.object<LogicalPalette>(cpu.arg(1)))
            return 0u;
        return std::exchange(dc->palette, cpu.arg(1));
    });
    process.provideStdcall(gdi, "RealizePalette", 1, [&process, screenPalette](Cpu &cpu) {
        const auto dc = process.object<DrawingContext>(cpu.arg(0));
        const auto palette = dc ? process.object<LogicalPalette>(dc->palette) : nullptr;
        if (!palette)
            return 0u;
        auto &realized = dc->display ? *screenPalette : dc->realizedColors;
        uint32_t changes = 0;
        if (realized.size() < palette->entries.size())
            realized.resize(palette->entries.size());
        for (size_t i = 0; i < palette->entries.size(); ++i) {
            const uint32_t entry = palette->entries[i];
            if (entry & 0x02000000) // PC_EXPLICIT entries refer to a system index.
                continue;
            const uint32_t color = entry & 0x00ffffff;
            if (realized[i] != color) {
                realized[i] = color;
                ++changes;
            }
        }
        return changes;
    });
    process.provideStdcall(gdi, "GetSystemPaletteEntries", 4, [&process, screenPalette](Cpu &cpu) {
        if (!process.object<DrawingContext>(cpu.arg(0)))
            return 0u;
        if (!cpu.arg(3))
            return uint32_t(screenPalette->size());
        const uint32_t start = cpu.arg(1);
        if (start >= screenPalette->size())
            return 0u;
        const uint32_t count = std::min(cpu.arg(2), uint32_t(screenPalette->size()) - start);
        if (!cpu.valid(cpu.arg(3), count * 4))
            return 0u;
        for (uint32_t i = 0; i < count; ++i)
            cpu.write32(cpu.arg(3) + i * 4, (*screenPalette)[start + i]);
        return count;
    });
    process.provideStdcall(gdi, "GetSystemPaletteUse", 1, [&process, paletteUse](Cpu &cpu) {
        return process.object<DrawingContext>(cpu.arg(0)) ? *paletteUse : 0u;
    });
    process.provideStdcall(gdi, "SetSystemPaletteUse", 2, [&process, paletteUse](Cpu &cpu) {
        const uint32_t use = cpu.arg(1);
        if (!process.object<DrawingContext>(cpu.arg(0)) || use < 1 || use > 3)
            return 0u;
        return std::exchange(*paletteUse, use);
    });
    process.provideStdcall(gdi, "GetPaletteEntries", 4, [&process](Cpu &cpu) {
        const auto palette = process.object<LogicalPalette>(cpu.arg(0));
        if (!palette)
            return 0u;
        if (!cpu.arg(3))
            return uint32_t(palette->entries.size());
        const uint32_t start = cpu.arg(1);
        if (start >= palette->entries.size())
            return 0u;
        const uint32_t count = std::min(cpu.arg(2), uint32_t(palette->entries.size()) - start);
        if (!cpu.valid(cpu.arg(3), count * 4))
            return 0u;
        for (uint32_t i = 0; i < count; ++i)
            cpu.write32(cpu.arg(3) + i * 4, palette->entries[start + i]);
        return count;
    });
    process.provideStdcall(gdi, "SetPaletteEntries", 4, [&process](Cpu &cpu) {
        const auto palette = process.object<LogicalPalette>(cpu.arg(0));
        const uint32_t start = cpu.arg(1);
        if (!palette || start >= palette->entries.size())
            return 0u;
        const uint32_t count = std::min(cpu.arg(2), uint32_t(palette->entries.size()) - start);
        if (!cpu.valid(cpu.arg(3), count * 4))
            return 0u;
        for (uint32_t i = 0; i < count; ++i)
            palette->entries[start + i] = cpu.read32(cpu.arg(3) + i * 4);
        return count;
    });
    process.provideStdcall(
        gdi, "DeleteObject", 1, [&process, deleteObject, defaultHandle, defaultPaletteHandle, defaultFont](Cpu &cpu) {
            if (cpu.arg(0) == defaultHandle || cpu.arg(0) == defaultPaletteHandle || cpu.arg(0) == defaultFont)
                return 1u;
            if (const auto bitmap = process.object<Bitmap>(cpu.arg(0))) {
                if (bitmap->bitsAddress)
                    process.memory().free(bitmap->bitsAddress);
                return process.closeHandle(cpu.arg(0)) ? 1u : 0u;
            }
            if (process.object<LogicalPalette>(cpu.arg(0)) || process.object<Font>(cpu.arg(0)) ||
                process.object<Brush>(cpu.arg(0)))
                return process.closeHandle(cpu.arg(0)) ? 1u : 0u;
            uint32_t result = 0;
            if (Error error = cpu.call(deleteObject, {cpu.arg(0)}, result); error)
                cpu.abort(error.message);
            return result;
        });
    if (!system)
        return {};
    return [system, display, stop](std::string_view caption, std::string_view message) {
        showOkDialog(*system, *display, caption, message, stop);
    };
}

} // namespace reluva::yahtzee
