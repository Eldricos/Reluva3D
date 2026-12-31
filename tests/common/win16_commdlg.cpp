// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// COMMDLG's windows for opening and saving files, for 16-bit programs, as a
// player uses them: typing, choosing from the lists, and being asked before a
// file is replaced.
//
//   reluva-tests common.unit.win16_commdlg

#include "tests/support/test.h"
#include "tests/support/win16_watched.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::x86::win16;
using test::Long;
using x86::FarPointer;
namespace stdfs = std::filesystem;

// The dialog's controls, by the numbers in Windows' DLGS.H.
constexpr int kName = 0x480;
constexpr int kFiles = 0x460;
constexpr int kFolders = 0x461;
constexpr int kTypes = 0x470;
constexpr int kFolderText = 0x440;

enum Flag : uint32_t {
    kAskToReplace = 0x2,
    kKeepFolder = 0x8,
    kShowHelp = 0x10,
    kHasHook = 0x20,
    kHasTemplate = 0x40,
    kOtherExtension = 0x400,
    kHasToExist = 0x1000,
};

/** A program in C:\GAME, whose files are in a folder here, and what it asks for. */
struct Asking : test::Win16Watched {
    stdfs::path folder;
    FarPointer request = room(72);
    FarPointer path = room(80);
    FarPointer title = room(16);
    uint16_t owner = 0;

    explicit Asking(const stdfs::path &tmp) : Win16Watched({}, Point(640, 480)), folder(tmp) {
        stdfs::create_directories(folder / "FARMS" / "OLD");
        for (const char *name : {"ONE.SFM", "two.sfm", "READ.ME", "FARMS/BEST.SFM"})
            std::ofstream(folder / name) << "x";
        process.mapPath = [this](const std::string &whole, bool forWriting) -> std::optional<stdfs::path> {
            if (!whole.starts_with("C:\\GAME"))
                return std::nullopt;
            std::string rest = whole.substr(7);
            std::ranges::replace(rest, '\\', '/');
            const stdfs::path host = folder.string() + rest;
            return forWriting || stdfs::exists(host) ? std::optional(host) : std::nullopt;
        };
        addWatched("Watched");
        owner = create("Watched", "", kPopup | kVisible, Rect(0, 0, 320, 240));
        settle();
        cpu.write32(request, 72);
        cpu.write16(request + 4, owner);
        cpu.write16(request + 6, instance());
        static constexpr char kFilters[] = "Farms (*.sfm)\0*.sfm\0Notes\0*.me;*.txt\0";
        const FarPointer filters = room(sizeof(kFilters));
        std::memcpy(cpu.at(filters, sizeof(kFilters)), kFilters, sizeof(kFilters));
        cpu.write32(request + 8, filters);
        cpu.write32(request + 20, 1);
        cpu.write32(request + 24, path);
        cpu.write32(request + 28, 80);
        cpu.write32(request + 32, title);
        cpu.write32(request + 36, 16);
        cpu.write32(request + 56, text("sfm"));
    }
    void setFlags(uint32_t flags) { cpu.write32(request + 48, flags); }
    uint16_t open() { return uint16_t(call("COMMDLG", "GetOpenFileName", Long{request})); }
    uint16_t save() { return uint16_t(call("COMMDLG", "GetSaveFileName", Long{request})); }

    // While it's open.
    uint16_t window() { return userCall("GetActiveWindow"); }
    std::string item(int id) {
        const FarPointer s = room(60);
        userCall("GetDlgItemText", window(), id, Long{s}, 60);
        return cpu.string(s);
    }
    std::string list(int id) {
        const auto ask = [&](int message, int word, uint32_t data) {
            return call("USER", "SendDlgItemMessage", window(), id, int(kUser) + message, word, Long{data});
        };
        std::string all;
        const FarPointer s = room(60);
        for (int i = 0; i < int(ask(12, 0, 0)); ++i) {
            ask(10, i, s);
            all += (all.empty() ? "" : " ") + cpu.string(s);
        }
        return all;
    }
    void type(const std::string &s) {
        for (const char c : s) {
            const bool dot = c == '.';
            press(dot ? uint8_t(0xbe) : c == '\\' ? uint8_t(0xdc) : uint8_t(c));
        }
        press(kKeyEnter);
    }
    /** Clicks a line of a list, or twice. */
    void pick(int id, int line, bool twice) {
        const Rect r = rectOf(userCall("GetDlgItem", window(), id));
        const Point at(r.left + 10, r.top + 1 + 8 + line * 16);
        click(at);
        if (twice)
            click(at);
        time += 1000;
    }
};

void testOpening(const stdfs::path &tmp) {
    Asking d(tmp);
    // What it shows, and a name typed without its extension.
    d.steps = {[&] {
        CHECK(d.titleOf(d.window()) == "Open" && d.item(kName) == "*.sfm" && d.item(kFolderText) == "c:\\game");
        CHECK(d.list(kFiles) == "one.sfm two.sfm" && d.list(kFolders) == "[..] [farms]");
        CHECK(d.list(kTypes) == "Farms (*.sfm) Notes");
        d.type("ONE");
    }};
    CHECK(d.open() == 1 && d.cpu.string(d.path) == "c:\\game\\one.sfm" && d.cpu.string(d.title) == "one.sfm");
    CHECK(d.cpu.read16(d.request + 52) == 8 && d.cpu.read16(d.request + 54) == 12);
    CHECK(!(d.cpu.read32(d.request + 48) & kOtherExtension) && d.userCall("GetActiveWindow") == d.owner);

    // By the lists: into a folder, and a file there; the folder's the current
    // one after, unless the program asks for it to stay.
    d.cpu.write8(d.path, 0);
    d.setFlags(kKeepFolder);
    d.steps = {[&] { d.pick(kFolders, 1, true); },
               [&] {
                   CHECK(d.item(kFolderText) == "c:\\game\\farms" && d.list(kFolders) == "[..] [old]");
                   d.pick(kFiles, 0, false);
               },
               [&] {
                   CHECK(d.item(kName) == "best.sfm");
                   d.pick(kFiles, 0, true);
               }};
    CHECK(d.open() == 1 && d.cpu.string(d.path) == "c:\\game\\farms\\best.sfm" &&
          d.process.fullPath(".") == "C:\\GAME");

    // Another kind of file, which the program finds out; then a pattern and a
    // folder typed, and Esc.
    d.cpu.write8(d.path, 0);
    d.steps = {[&] { d.pick(kTypes, 1, false); },
               [&] {
                   CHECK(d.item(kName) == "*.me;*.txt" && d.list(kFiles) == "read.me");
                   d.pick(kFiles, 0, true);
               }};
    CHECK(d.open() == 1 && d.cpu.read32(d.request + 20) == 2 && d.cpu.read32(d.request + 48) & kOtherExtension);
    d.cpu.write32(d.request + 20, 1);
    d.cpu.write8(d.path, 0);
    d.setFlags(0);
    d.steps = {[&] { d.type("FARMS"); },
               [&] {
                   CHECK(d.item(kFolderText) == "c:\\game\\farms" && d.item(kName) == "*.sfm");
                   d.press(kKeyEscape);
               }};
    CHECK(d.open() == 0 && d.call("COMMDLG", "CommDlgExtendedError") == 0);
    CHECK(d.process.fullPath(".") == "C:\\GAME\\FARMS" && d.cpu.string(d.path).empty());

    // A file that has to be there, and a name DOS can't have: each is told
    // and asked again.
    d.setFlags(kHasToExist);
    d.steps = {[&] { d.type("NONE"); }, [&] { d.press(kKeyEnter); }, [&] { d.type("MUCHTOOLONG"); },
               [&] { d.press(kKeyEnter); }, [&] { d.press(kKeyEscape); }};
    CHECK(d.open() == 0 && d.steps.empty());
}

void testSaving(const stdfs::path &tmp) {
    Asking d(tmp);
    d.setFlags(kAskToReplace);
    std::strcpy(reinterpret_cast<char *>(d.cpu.at(d.path, 80)), "new.sfm");
    d.cpu.write32(d.request + 44, d.text("Keep the farm"));
    d.steps = {[&] {
        CHECK(d.titleOf(d.window()) == "Keep the farm" && d.item(kName) == "new.sfm");
        d.press(kKeyEnter);
    }};
    CHECK(d.save() == 1 && d.cpu.string(d.path) == "c:\\game\\new.sfm");
    // One that's there is replaced only by a yes.
    d.steps = {[&] { d.type("ONE.SFM"); }, [&] { d.press('N'); }, [&] { d.type("TWO.SFM"); }, [&] { d.press('Y'); }};
    CHECK(d.save() == 1 && d.cpu.string(d.path) == "c:\\game\\two.sfm" && d.steps.empty());
}

// The program's function is the dialog's too, and may refuse what's chosen.
void testHook(const stdfs::path &tmp) {
    Asking d(tmp);
    const uint16_t isNameOk = d.userCall("RegisterWindowMessage", "commdlg_FileNameOK");
    const uint16_t helps = d.userCall("RegisterWindowMessage", "commdlg_help");
    int started = 0;
    int asked = 0;
    d.cpu.write32(d.request + 64, d.procedure([&](uint16_t, uint16_t m, uint16_t, uint32_t l) -> uint32_t {
        started += m == kInitDialog && l == d.request;
        if (m != isNameOk)
            return 0;
        CHECK(l == d.request && d.cpu.string(d.title) == (asked ? "two.sfm" : "one.sfm"));
        return ++asked == 1;
    }));
    d.setFlags(kHasHook | kShowHelp);
    d.steps = {[&] {
                   const Rect help = d.rectOf(d.userCall("GetDlgItem", d.window(), 0x40e));
                   d.click(Point(help.left + 5, help.top + 5));
               },
               [&] {
                   CHECK(d.last(helps).window == d.owner && d.last(helps).data == d.request);
                   d.userCall("SetFocus", d.userCall("GetDlgItem", d.window(), kName));
                   d.call("USER", "SendDlgItemMessage", d.window(), kName, int(kUser) + 1, 0, Long{0xffff0000});
                   d.type("ONE");
               },
               [&] {
                   d.call("USER", "SendDlgItemMessage", d.window(), kName, int(kUser) + 1, 0, Long{0xffff0000});
                   d.type("TWO");
               }};
    CHECK(d.open() == 1 && started == 1 && asked == 2 && d.steps.empty());
}

void testErrors(const stdfs::path &tmp) {
    Asking d(tmp);
    d.cpu.write32(d.request + 28, 8);
    d.steps = {[&] { d.type("ONE"); }};
    CHECK(d.open() == 0 && d.call("COMMDLG", "CommDlgExtendedError") == 0x3003 && d.cpu.read16(d.path) == 16);
    d.cpu.write32(d.request, 70);
    CHECK(d.open() == 0 && d.call("COMMDLG", "CommDlgExtendedError") == 1);
    d.cpu.write32(d.request, 72);

    const auto title = [&d](const char *path, int size) {
        return x86::signedWord(uint16_t(d.call("COMMDLG", "GetFileTitle", path, Long{d.title}, size)));
    };
    CHECK(title("c:\\game\\one.sfm", 16) == 0 && d.cpu.string(d.title) == "one.sfm");
    CHECK(title("c:\\game\\one.sfm", 7) == 8 && title("c:\\game\\", 16) < 0 && title("*.sfm", 16) < 0);

    d.setFlags(kHasTemplate);
    uint32_t result = 0;
    CHECK(d.tryCall(result, "COMMDLG", "GetOpenFileName", Long{d.request}));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.win16_commdlg", {
                                                                         {"opening", testOpening},
                                                                         {"saving", testSaving},
                                                                         {"hook", testHook},
                                                                         {"errors", testErrors},
                                                                     });
