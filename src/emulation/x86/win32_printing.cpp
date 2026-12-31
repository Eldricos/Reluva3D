// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Printing, as Microsoft's API documentation describes it on a PC with no
// printer installed: WINSPOOL.DRV lists none, and GDI32 starts nothing.

#include "common/text.h"
#include "emulation/x86/win32.h"

namespace reluva::x86 {

namespace {

constexpr uint32_t kSpError = 0xffffffffu; // SP_ERROR
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorInvalidPrinterName = 1801;

} // namespace

void Win32Process::addPrintingStandIns() {
    const char *g = "GDI32.dll";
    // EnumPrintersA(flags, name, level, buffer, size, needed, returned): succeeds, listing none.
    stdcall("WINSPOOL.DRV", "EnumPrintersA", 7, [](Cpu &c) {
        for (const int count : {5, 6})
            if (c.valid(c.arg(count), 4))
                c.write32(c.arg(count), 0);
        return 1u;
    });
    // CreateDCA(driver, device, port, settings): the display's, or a printer's.
    stdcall(g, "CreateDCA", 4, [this](Cpu &c) {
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
    stdcall(g, "StartDocA", 2, noPrinter);
    stdcall(g, "StartPage", 1, noPrinter);
    stdcall(g, "EndPage", 1, noPrinter);
    stdcall(g, "EndDoc", 1, noPrinter);
}

} // namespace reluva::x86
