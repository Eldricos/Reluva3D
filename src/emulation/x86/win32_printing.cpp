// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Printing, as Microsoft's API documentation describes it. On a PC with no
// printer installed WINSPOOL.DRV lists none, and GDI32 starts nothing; with
// usePrinter() there's one, whose pages are pictures.

#include "common/text.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/win32_gdi_era.h"
#include "graphics/standard_fonts.h"
#include "graphics/truetype.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr const char *kGdi = "GDI32.dll";
constexpr uint32_t kSpError = 0xffffffffu; // SP_ERROR
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorInvalidPrinterName = 1801;
constexpr uint32_t kErrorInsufficientBuffer = 122;
constexpr uint32_t kErrorInvalidLevel = 124;
constexpr uint32_t kPrinterInfo2Bytes = 84;
constexpr int kBold = 600; // FW_SEMIBOLD
constexpr uint32_t kTransparent = 1;

// Calls the stand-in there was before, with the same arguments.
uint32_t forward(Cpu &c, uint32_t before, int args) {
    std::vector<uint32_t> values;
    for (int i = 0; i < args; ++i)
        values.push_back(c.arg(i));
    uint32_t result = 0;
    if (Error e = c.call(before, values, result))
        c.abort(e.message);
    return result;
}

// A string of a PRINTER_INFO_2, by where its pointer is.
struct InfoText {
    uint32_t offset;
    std::string text;
};

} // namespace

/** A printer, the contexts that print on it, and what they've begun. */
struct Win32Process::Printing {
    explicit Printing(Win32Process &owner, Printer about) : process(owner), printer(std::move(about)) {}

    /** What a context prints. */
    struct Job {
        std::string document;
        bool started = false; // StartDocA's
        int pages = 0;
        uint32_t block = 0; // the page's pixels; 0 between pages
    };

    /** Takes over from, and adds to, the stand-ins there are. */
    ///@{
    void addSpooler();
    void addDocuments();
    void addCaps();
    void addText();
    ///@}

    /** A context's, or null if it isn't a printer's. */
    Job *jobOf(uint32_t dc) {
        const auto it = jobs.find(dc);
        return it == jobs.end() ? nullptr : &it->second;
    }
    /** Forgets the page begun. */
    void dropPage(uint32_t dc, Job &job) const;
    /** The font selected, and its size for ttf::Font. */
    std::pair<ttf::Font *, float> fontOf(uint32_t dc);

    Win32Process &process;
    Printer printer;
    std::map<uint32_t, Job> jobs; // by context
    std::map<ttf::StandardFont, ttf::Font> fonts;
};

void Win32Process::usePrinter(Printer printer) {
    if (_printing)
        return;
    _printing = std::make_shared<Printing>(*this, std::move(printer));
    _printing->addSpooler();
    _printing->addDocuments();
    _printing->addCaps();
    _printing->addText();
}

void Win32Process::Printing::dropPage(uint32_t dc, Job &job) const {
    if (job.block)
        process._arena->free(job.block);
    job.block = 0;
    process.deviceContext(dc).target.reset();
}

std::pair<ttf::Font *, float> Win32Process::Printing::fontOf(uint32_t dc) {
    const auto found = process._fonts.find(process.deviceContext(dc).font);
    const GdiFont asked = found == process._fonts.end() ? GdiFont() : found->second;
    const auto which = text::toLower(asked.face).starts_with("times") ? ttf::StandardFont::kTimesNewRoman
                       : asked.weight >= kBold                        ? ttf::StandardFont::kArialBold
                                                                      : ttf::StandardFont::kArial;
    ttf::Font &font = fonts[which];
    if (!font.loaded() && ttf::loadStandardFont(which, font))
        return {nullptr, 0.0f};
    // sizeForPoints() is for a screen of 96 pixels an inch.
    return {&font, asked.em ? font.sizeForPoints(float(asked.em) * 72 / 96) : float(asked.height)};
}

void Win32Process::Printing::addSpooler() {
    // EnumPrintersA(flags, name, level, buffer, size, needed, returned): the printer, whatever is asked for.
    process.stdcall("WINSPOOL.DRV", "EnumPrintersA", 7, [this](Cpu &c) {
        const uint32_t buffer = c.arg(3);
        for (const int count : {5, 6})
            if (c.valid(c.arg(count), 4))
                c.write32(c.arg(count), 0);
        if (c.arg(2) != 2) {
            process.setLastError(kErrorInvalidLevel);
            return 0u;
        }
        // PRINTER_INFO_2: its name, port, driver, print processor and data type; no DEVMODE.
        const std::array<InfoText, 5> texts = {
            {{4, printer.name}, {12, "FILE:"}, {16, printer.name}, {36, "WinPrint"}, {40, "RAW"}}};
        uint32_t needed = kPrinterInfo2Bytes;
        for (const InfoText &t : texts)
            needed += uint32_t(t.text.size()) + 1;
        if (c.valid(c.arg(5), 4))
            c.write32(c.arg(5), needed);
        if (c.arg(4) < needed || !c.valid(buffer, needed)) {
            process.setLastError(kErrorInsufficientBuffer);
            return 0u;
        }
        for (uint32_t i = 0; i < kPrinterInfo2Bytes; i += 4)
            c.write32(buffer + i, 0);
        uint32_t at = buffer + kPrinterInfo2Bytes;
        for (const InfoText &t : texts) {
            c.write32(buffer + t.offset, at);
            c.writeString(at, t.text, uint32_t(t.text.size()) + 1);
            at += uint32_t(t.text.size()) + 1;
        }
        c.write32(buffer + 52, 0x44); // Attributes: PRINTER_ATTRIBUTE_DEFAULT, _LOCAL
        if (c.valid(c.arg(6), 4))
            c.write32(c.arg(6), 1);
        return 1u;
    });
    process.stdcall(kGdi, "CreateDCA", 4, [this, before = process.provided(kGdi, "CreateDCA")](Cpu &c) {
        if (c.arg(1) && text::equalsIgnoreCase(c.string(c.arg(1)), printer.name)) {
            const uint32_t dc = process._nextGdiObject++;
            process._deviceContexts[dc] = {};
            jobs[dc] = {};
            return dc;
        }
        return forward(c, before, 4);
    });
    process.stdcall(kGdi, "DeleteDC", 1, [this, before = process.provided(kGdi, "DeleteDC")](Cpu &c) {
        if (Job *job = jobOf(c.arg(0))) {
            dropPage(c.arg(0), *job);
            jobs.erase(c.arg(0));
        }
        return forward(c, before, 1);
    });
}

void Win32Process::Printing::addDocuments() {
    const auto refused = [this] {
        process.setLastError(kErrorInvalidHandle);
        return kSpError;
    };
    // StartDocA(dc, DOCINFOA*): the job's number, here always 1.
    process.stdcall(kGdi, "StartDocA", 2, [this, refused](Cpu &c) {
        Job *job = jobOf(c.arg(0));
        if (!job || job->started || !c.valid(c.arg(1), 12))
            return refused();
        const uint32_t name = c.read32(c.arg(1) + 4);
        *job = {};
        job->document = name ? c.string(name) : std::string();
        job->started = true;
        return 1u;
    });
    process.stdcall(kGdi, "StartPage", 1, [this, refused](Cpu &c) {
        Job *job = jobOf(c.arg(0));
        if (!job || !job->started || job->block)
            return refused();
        GdiBitmapObject page =
            process.makeBitmap(printer.width, printer.height, 32, false, {0xff0000, 0xff00, 0xff}, {}, 0);
        if (!page.block)
            return refused();
        job->block = page.block;
        for (uint32_t i = 0; i < uint32_t(printer.width) * uint32_t(printer.height); ++i)
            c.write32(page.block + 4 * i, 0xffffff);
        process.deviceContext(c.arg(0)).target = std::move(page.bitmap);
        return 1u;
    });
    process.stdcall(kGdi, "EndPage", 1, [this, refused](Cpu &c) {
        Job *job = jobOf(c.arg(0));
        if (!job || !job->block)
            return refused();
        std::vector<uint32_t> pixels(size_t(printer.width) * size_t(printer.height));
        for (size_t i = 0; i < pixels.size(); ++i)
            pixels[i] = c.read32(job->block + uint32_t(4 * i)) & 0xffffff;
        dropPage(c.arg(0), *job);
        ++job->pages;
        if (printer.printed)
            printer.printed(job->document, job->pages, pixels, printer.width, printer.height);
        return 1u;
    });
    const auto end = [this, refused](Cpu &c) {
        Job *job = jobOf(c.arg(0));
        if (!job || !job->started)
            return refused();
        dropPage(c.arg(0), *job);
        job->started = false;
        return 1u;
    };
    process.stdcall(kGdi, "EndDoc", 1, end);
    process.stdcall(kGdi, "AbortDoc", 1, end);
}

void Win32Process::Printing::addCaps() {
    process.stdcall(kGdi, "GetDeviceCaps", 2, [this, before = process.provided(kGdi, "GetDeviceCaps")](Cpu &c) {
        if (!jobOf(c.arg(0)))
            return forward(c, before, 2);
        const auto millimetres = [this](int dots) {
            return uint32_t(std::lround(double(dots) * 25.4 / printer.dotsPerInch));
        };
        switch (c.arg(1)) {
        case 2:
            return 2u; // TECHNOLOGY: DT_RASPRINTER
        case 4:
            return millimetres(printer.width); // HORZSIZE
        case 6:
            return millimetres(printer.height); // VERTSIZE
        case 8:
        case 110:
            return uint32_t(printer.width); // HORZRES, PHYSICALWIDTH
        case 10:
        case 111:
            return uint32_t(printer.height); // VERTRES, PHYSICALHEIGHT
        case 12:
            return 32u; // BITSPIXEL
        case 14:
            return 1u; // PLANES
        case 24:
            return ~0u; // NUMCOLORS
        case 38:
            return 0x2e99u; // RASTERCAPS: as the era's display's
        case 88:
        case 90:
            return uint32_t(printer.dotsPerInch); // LOGPIXELSX, LOGPIXELSY
        default:
            return 0u;
        }
    });
}

void Win32Process::Printing::addText() {
    // TextOutA(dc, x, y, text, count)
    process.stdcall(kGdi, "TextOutA", 5, [this, before = process.provided(kGdi, "TextOutA")](Cpu &c) {
        const Job *job = jobOf(c.arg(0));
        if (!job)
            return forward(c, before, 5);
        const uint32_t count = std::min(c.arg(4), 4096u);
        DeviceContext &dc = process.deviceContext(c.arg(0));
        const auto [font, size] = fontOf(c.arg(0));
        if (!font || !dc.target || !c.valid(c.arg(3), count))
            return 0u;
        const std::string words =
            text::windows1252ToUtf8({reinterpret_cast<const char *>(c.bytes()) + c.arg(3), count});
        const GdiBitmap &page = *dc.target;
        const int width = font->width(words, size);
        const int height = int(std::lround(size));
        const Point at = EraGdi::placeText(dc, int32_t(c.arg(1)), int32_t(c.arg(2)), width, height, font->ascent(size));
        const Rect onPage = EraGdi::area(dc);
        const Rect r{std::max(at.x, onPage.left), std::max(at.y, onPage.top), std::min(at.x + width, onPage.right),
                     std::min(at.y + height, onPage.bottom)};
        if (r.left >= r.right || r.top >= r.bottom)
            return 1u;
        // Drawn over what's on the page there, for its edges to blend into.
        Surface part;
        part.create(r.right - r.left, r.bottom - r.top, PixelFormat::kRGBA32);
        const auto everyDot = [&](const auto &each) {
            for (int y = 0; y < part.h; ++y)
                for (int x = 0; x < part.w; ++x)
                    each(r.left + x, r.top + y, part.row(y) + 4 * size_t(x));
        };
        everyDot([&](int x, int y, uint8_t *dot) {
            const uint32_t v = dc.backMode == kTransparent ? page.colorOf(gdi::readPixel(c, page, x, y)) : dc.backColor;
            dot[0] = uint8_t(v);
            dot[1] = uint8_t(v >> 8);
            dot[2] = uint8_t(v >> 16);
            dot[3] = 255;
        });
        const uint32_t ink = dc.textColor;
        font->draw(part, at.x - r.left, at.y - r.top, words, size,
                   {uint8_t(ink), uint8_t(ink >> 8), uint8_t(ink >> 16)});
        everyDot([&](int x, int y, const uint8_t *dot) {
            const uint32_t v = uint32_t(dot[0]) | uint32_t(dot[1]) << 8 | uint32_t(dot[2]) << 16;
            gdi::writePixel(c, page, x, y, page.pixelOf(v));
        });
        return 1u;
    });
    // (dc, text, count, SIZE*)
    for (const char *name : {"GetTextExtentPoint32A", "GetTextExtentPointA"})
        process.stdcall(kGdi, name, 4, [this, before = process.provided(kGdi, name)](Cpu &c) {
            if (!jobOf(c.arg(0)))
                return forward(c, before, 4);
            const uint32_t count = std::min(c.arg(2), 4096u);
            const auto [font, size] = fontOf(c.arg(0));
            if (!font || !c.valid(c.arg(1), count) || !c.valid(c.arg(3), 8))
                return 0u;
            const std::string words =
                text::windows1252ToUtf8({reinterpret_cast<const char *>(c.bytes()) + c.arg(1), count});
            c.write32(c.arg(3), uint32_t(font->width(words, size)));
            c.write32(c.arg(3) + 4, uint32_t(std::lround(size)));
            return 1u;
        });
}

void Win32Process::addPrintingStandIns() {
    // EnumPrintersA(flags, name, level, buffer, size, needed, returned): succeeds, listing none.
    stdcall("WINSPOOL.DRV", "EnumPrintersA", 7, [](Cpu &c) {
        for (const int count : {5, 6})
            if (c.valid(c.arg(count), 4))
                c.write32(c.arg(count), 0);
        return 1u;
    });
    // CreateDCA(driver, device, port, settings): the display's, or a printer's.
    stdcall(kGdi, "CreateDCA", 4, [this](Cpu &c) {
        for (const int name : {0, 1})
            if (c.arg(name) && text::equalsIgnoreCase(c.string(c.arg(name)), "display"))
                return callStandIn("USER32.dll", "GetDC", {0});
        setLastError(kErrorInvalidPrinterName);
        return 0u;
    });
    // StartDocA(dc, document), and the others of a dc: none is a printer's.
    const auto noPrinter = [this](Cpu &) {
        setLastError(kErrorInvalidHandle);
        return kSpError;
    };
    stdcall(kGdi, "StartDocA", 2, noPrinter);
    stdcall(kGdi, "StartPage", 1, noPrinter);
    stdcall(kGdi, "EndPage", 1, noPrinter);
    stdcall(kGdi, "EndDoc", 1, noPrinter);
}

} // namespace reluva::x86
