// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Windows 3.1's numbers and structures, for the parts of USER and GDI.

#include "emulation/x86/cpu16.h"
#include "graphics/draw.h"

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace reluva::x86 {

/** A coordinate, as 16-bit programs pass them. */
constexpr int signedWord(uint32_t v) {
    return int16_t(uint16_t(v));
}
/** Two words as one LONG, for results and lParam. */
constexpr uint32_t wordPair(int low, int high) {
    return uint32_t(uint16_t(low)) | uint32_t(uint16_t(high)) << 16;
}

/** RECT: left, top, right and bottom, a word each. */
///@{
inline Rect readRect16(const Cpu16 &c, FarPointer at) {
    return {signedWord(c.read16(at)), signedWord(c.read16(at + 2)), signedWord(c.read16(at + 4)),
            signedWord(c.read16(at + 6))};
}
inline void writeRect16(Cpu16 &c, FarPointer at, const Rect &r) {
    c.write16(at, uint16_t(r.left));
    c.write16(at + 2, uint16_t(r.top));
    c.write16(at + 4, uint16_t(r.right));
    c.write16(at + 6, uint16_t(r.bottom));
}
///@}
/** POINT: x and y, a word each. */
///@{
inline Point readPoint16(const Cpu16 &c, FarPointer at) {
    return {signedWord(c.read16(at)), signedWord(c.read16(at + 2))};
}
inline void writePoint16(Cpu16 &c, FarPointer at, Point p) {
    c.write16(at, uint16_t(p.x));
    c.write16(at + 2, uint16_t(p.y));
}
///@}

/** As much of a string as fits, NUL and all; gives its length without the NUL. */
inline uint16_t copyString(Cpu16 &cpu, FarPointer to, uint32_t room, std::string_view s) {
    if (!room || !to)
        return 0;
    const size_t length = std::min<size_t>(s.size(), room - 1);
    uint8_t *at = cpu.at(to, uint32_t(length + 1));
    if (!at)
        return 0;
    std::copy_n(s.begin(), length, at);
    at[length] = 0;
    return uint16_t(length);
}

namespace win16 {

/** Messages (WM_). */
enum Message : uint16_t {
    kCreate = 0x01,
    kDestroy = 0x02,
    kMove = 0x03,
    kSize = 0x05,
    kActivate = 0x06,
    kSetFocus = 0x07,
    kKillFocus = 0x08,
    kEnable = 0x0a,
    kSetText = 0x0c,
    kGetText = 0x0d,
    kGetTextLength = 0x0e,
    kPaint = 0x0f,
    kClose = 0x10,
    kQueryEndSession = 0x11,
    kQuit = 0x12,
    kQueryOpen = 0x13,
    kEraseBackground = 0x14,
    kShowWindow = 0x18,
    kControlColor = 0x19,
    kActivateApp = 0x1c,
    kSetCursor = 0x20,
    kMouseActivate = 0x21,
    kChildActivate = 0x22,
    kGetMinMaxInfo = 0x24,
    kDrawItem = 0x2b,
    kSetFont = 0x30,
    kGetFont = 0x31,
    kWindowPosChanging = 0x46,
    kWindowPosChanged = 0x47,
    kNcCreate = 0x81,
    kNcDestroy = 0x82,
    kNcCalcSize = 0x83,
    kNcHitTest = 0x84,
    kNcPaint = 0x85,
    kNcActivate = 0x86,
    kGetDialogCode = 0x87,
    kNcMouseMove = 0xa0, // the mouse's others follow as their client ones do
    kNcLeftDown = 0xa1,
    kNcLeftDouble = 0xa3,
    kKeyDown = 0x100,
    kKeyUp = 0x101,
    kCharacter = 0x102,
    kSysKeyDown = 0x104,
    kSysKeyUp = 0x105,
    kSysCharacter = 0x106,
    kInitDialog = 0x110,
    kCommand = 0x111,
    kSysCommand = 0x112,
    kTimer = 0x113,
    kHScroll = 0x114,
    kVScroll = 0x115,
    kInitMenu = 0x116,
    kInitMenuPopup = 0x117,
    kMenuSelect = 0x11f,
    kMenuCharacter = 0x120,
    kMouseMove = 0x200,
    kLeftDown = 0x201,
    kLeftUp = 0x202,
    kLeftDouble = 0x203,
    kRightDown = 0x204,
    kMiddleDown = 0x207,
    kMouseLast = 0x209,
    kParentNotify = 0x210,
    kQueryNewPalette = 0x30f,
    kPaletteChanged = 0x311,
    kUser = 0x400,
};

/** Window styles (WS_), and the extended ones that are looked at. */
enum Style : uint32_t {
    kPopup = 0x80000000,
    kChild = 0x40000000,
    kMinimized = 0x20000000,
    kVisible = 0x10000000,
    kDisabled = 0x08000000,
    kClipSiblings = 0x04000000,
    kClipChildren = 0x02000000,
    kMaximized = 0x01000000,
    kCaption = 0x00c00000, // both kBorder and kDialogFrame
    kBorder = 0x00800000,
    kDialogFrame = 0x00400000,
    kVScrollBar = 0x00200000,
    kHScrollBar = 0x00100000,
    kSystemMenu = 0x00080000,
    kThickFrame = 0x00040000,
    kMinimizeBox = 0x00020000, // for a control: starts a group
    kMaximizeBox = 0x00010000, // for a control: Tab stops at it
};
constexpr uint32_t kModalFrameEx = 1;
constexpr uint32_t kNoParentNotifyEx = 4;

/** Selects an edit control's text from one character to another (EM_SETSEL), and a number past any. */
constexpr uint16_t kEditSelect = kUser + 1;
constexpr uint16_t kSelectAll = 0xffff;

/** Hooks (WH_) that are called. */
enum HookKind : int8_t {
    kHookMessageFilter = -1,
    kHookGetMessage = 3,
    kHookCallProcedure = 4,
    kHookCreation = 5, // WH_CBT: windows are about to be made, and so on
};

/** What's under the mouse (HT). */
enum HitTest : int16_t {
    kHitError = -2,
    kHitTransparent = -1,
    kHitNowhere = 0,
    kHitClient = 1,
    kHitCaption = 2,
    kHitSystemMenu = 3,
    kHitSize = 4,
    kHitMenu = 5,
    kHitHScroll = 6,
    kHitVScroll = 7,
    kHitMinimize = 8,
    kHitMaximize = 9,
    kHitLeft = 10, // the borders for sizing, up to the bottom right
    kHitRight = 11,
    kHitTop = 12,
    kHitTopLeft = 13,
    kHitTopRight = 14,
    kHitBottom = 15,
    kHitBottomLeft = 16,
    kHitBottomRight = 17,
    kHitBorder = 18,
};

/** The system menu's commands (SC_). */
enum SystemCommand : uint16_t {
    kCommandSize = 0xf000,
    kCommandMove = 0xf010,
    kCommandMinimize = 0xf020,
    kCommandMaximize = 0xf030,
    kCommandClose = 0xf060,
    kCommandVScroll = 0xf070,
    kCommandHScroll = 0xf080,
    kCommandMouseMenu = 0xf090,
    kCommandKeyMenu = 0xf100,
    kCommandRestore = 0xf120,
    kCommandTaskList = 0xf130,
};

/** SetWindowPos's flags (SWP_), and the places in the order it takes for the front and the back. */
enum PositionFlag : uint16_t {
    kNoSize = 0x01,
    kNoMove = 0x02,
    kNoOrder = 0x04,
    kNoRedraw = 0x08,
    kNoActivate = 0x10,
    kFrameChanged = 0x20,
    kShow = 0x40,
    kHide = 0x80,
};
constexpr uint16_t kFront = 0;
constexpr uint16_t kBack = 1;

/** Virtual keys (VK_). */
enum VirtualKey : uint8_t {
    kKeyLeftButton = 0x01,
    kKeyRightButton = 0x02,
    kKeyMiddleButton = 0x04,
    kKeyBackspace = 0x08,
    kKeyTab = 0x09,
    kKeyEnter = 0x0d,
    kKeyShift = 0x10,
    kKeyControl = 0x11,
    kKeyAlt = 0x12,
    kKeyCapsLock = 0x14,
    kKeyEscape = 0x1b,
    kKeySpace = 0x20,
    kKeyPageUp = 0x21,
    kKeyPageDown = 0x22,
    kKeyEnd = 0x23,
    kKeyHome = 0x24,
    kKeyLeft = 0x25,
    kKeyUpArrow = 0x26,
    kKeyRight = 0x27,
    kKeyDownArrow = 0x28,
    kKeyDelete = 0x2e,
    kKeyF4 = 0x73,
    kKeyF10 = 0x79,
};

/** A menu item's flags (MF_). */
enum MenuFlag : uint16_t {
    kGrayed = 0x001,
    kItemDisabled = 0x002,
    kBitmap = 0x004,
    kChecked = 0x008,
    kSubmenu = 0x010,
    kBarBreak = 0x020,
    kBreak = 0x040,
    kHighlighted = 0x080,
    kOwnerDrawn = 0x100,
    kByPosition = 0x400,
    kSeparator = 0x800,
    kIsSystemMenu = 0x2000,
    kChosenByMouse = 0x8000,
};

/** The colours GetSysColor has (COLOR_). */
enum SystemColor : uint8_t {
    kColorScrollBar,
    kColorDesktop,
    kColorActiveCaption,
    kColorInactiveCaption,
    kColorMenu,
    kColorWindow,
    kColorWindowFrame,
    kColorMenuText,
    kColorWindowText,
    kColorCaptionText,
    kColorActiveBorder,
    kColorInactiveBorder,
    kColorWorkspace,
    kColorHighlight,
    kColorHighlightText,
    kColorButtonFace,
    kColorButtonShadow,
    kColorGrayText,
    kColorButtonText,
    kColorInactiveCaptionText,
    kColorButtonHighlight,
    kSystemColors, // how many
};

/** Scroll messages' codes (`SB_…`), which stand for the bar's parts as well. */
enum ScrollPart {
    kLineUp,
    kLineDown,
    kPageUp,
    kPageDown,
    kThumbPosition,
    kThumbTrack,
    kEndScroll = 8,
};

/** The frame's measures, as Windows' VGA driver has them (GetSystemMetrics). */
///@{
constexpr int kScrollBarSize = 17; // across, and its arrows along it
constexpr int kCaptionHeight = 20; // with the line below or above it
constexpr int kFrameSize = 4;      // a border that can be dragged, or a dialog's
constexpr int kMenuHeight = 18;    // with the line below it
constexpr int kCaptionButton = 18;
constexpr int kIconSize = 32;
constexpr int kSmallestWidth = 100;
constexpr int kSmallestHeight = 28;
///@}

} // namespace win16

} // namespace reluva::x86
