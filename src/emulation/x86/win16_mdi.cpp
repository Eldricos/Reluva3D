// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows for documents (MDI): a frame, a client area in it, and in that the
// documents' windows, one of them active.

#include "emulation/x86/win16_block.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr int kMostListed = 9; // in the menu of windows

// What a program asks of the client window (WM_MDI).
enum DocumentMessage : uint16_t {
    kMdiCreate = 0x220,
    kMdiDestroy = 0x221,
    kMdiActivate = 0x222,
    kMdiRestore = 0x223,
    kMdiNext = 0x224,
    kMdiMaximize = 0x225,
    kMdiTile = 0x226,
    kMdiCascade = 0x227,
    kMdiArrange = 0x228,
    kMdiGetActive = 0x229,
    kMdiSetMenu = 0x230,
};

constexpr uint16_t kNextWindow = 0xf040; // SC_NEXTWINDOW, and the one before
constexpr uint16_t kPreviousWindow = 0xf050;
constexpr uint32_t kAnyStyle = 1; // MDIS_ALLCHILDSTYLES

// ShowWindow's.
constexpr uint16_t kShowMaximized = 3;
constexpr uint16_t kShowRestored = 9;

} // namespace

// The client window among a frame's children, or 0.
uint16_t Win16User::documentsOf(uint16_t frame) const {
    if (const Window *w = find(frame))
        for (const uint16_t child : w->children)
            if (find(child)->documents)
                return child;
    return 0;
}

// What a frame's caption says: with the document's name if that fills it.
std::string Win16User::captionText(const Window &w) const {
    const Window *client = find(documentsOf(w.handle));
    const Window *active = client ? find(client->documents->active) : nullptr;
    if (!active || !(active->style & kMaximized) || active->text.empty())
        return w.text;
    return w.text + " - [" + active->text + ']';
}

// The documents in the order they were made, which their numbers follow.
std::vector<uint16_t> Win16User::documentsIn(uint16_t client) const {
    std::vector<uint16_t> all;
    if (const Window *w = find(client))
        for (const uint16_t child : w->children)
            if (!find(child)->destroying)
                all.push_back(child);
    std::ranges::stable_sort(all, {}, [this](uint16_t child) { return find(child)->menu; });
    return all;
}

// Numbers them again, and lists them in the menu of windows under a line.
void Win16User::listDocuments(uint16_t client) {
    const Window *w = find(client);
    if (!w || !w->documents)
        return;
    const Documents &d = *w->documents;
    Menu *m = findMenu(d.menu);
    if (m) {
        const auto first = std::ranges::find_if(m->items, [&](const MenuItem &i) {
            return !(i.flags & (kSubmenu | kSeparator)) && i.id >= d.firstId && i.id < d.firstId + kMostListed;
        });
        if (first != m->items.end())
            m->items.erase(first == m->items.begin() ? first : first - 1, m->items.end());
    }
    int number = 0;
    for (const uint16_t child : documentsIn(client)) {
        Window *document = find(child);
        document->menu = uint16_t(d.firstId + number++);
        if (!m || number > kMostListed || !(document->style & kVisible))
            continue;
        if (number == 1)
            m->items.push_back({kSeparator, 0, "", {}});
        const uint16_t checked = child == d.active ? kChecked : 0;
        m->items.push_back({checked, document->menu, '&' + std::to_string(number) + ' ' + document->text, {}});
    }
}

// Gives the client window the scroll bars its style allows, each only while a
// document reaches out of sight that way.
void Win16User::fitDocuments(uint16_t client) {
    Window *w = find(client);
    if (!w || w->documents->fitting || !(w->style & (kHScrollBar | kVScrollBar)))
        return;
    Rect reach; // from the client area's corner
    const Window *active = find(w->documents->active);
    if (!active || !(active->style & kMaximized))
        for (const uint16_t child : w->children)
            if (const Window *c = find(child); c->style & kVisible) {
                Rect frame = c->frame;
                frame.translate(-w->client.left, -w->client.top);
                reach = Rect(std::min(reach.left, frame.left), std::min(reach.top, frame.top),
                             std::max(reach.right, frame.right), std::max(reach.bottom, frame.bottom));
            }
    // A bar takes room, which may make the other one needed.
    const int bar = kScrollBarSize - (borderOf(*w) ? 1 : 0);
    int width = w->client.width() + (hasScrollBar(*w, 1) ? bar : 0);
    int height = w->client.height() + (hasScrollBar(*w, 0) ? bar : 0);
    bool across = false;
    bool down = false;
    for (int i = 0; i < 2; ++i) {
        if (!across && w->style & kHScrollBar && (reach.left < 0 || reach.right > width)) {
            across = true;
            height -= bar;
        }
        if (!down && w->style & kVScrollBar && (reach.top < 0 || reach.bottom > height)) {
            down = true;
            width -= bar;
        }
    }
    w->documents->fitting = true;
    setScroll(client, 0, std::array{0, across ? std::max(reach.right, width) - reach.left - width : 0}, -reach.left,
              true);
    if (find(client))
        setScroll(client, 1, std::array{0, down ? std::max(reach.bottom, height) - reach.top - height : 0}, -reach.top,
                  true);
    if (w = find(client); w)
        w->documents->fitting = false;
}

// A bar of the client window's was used: every document moves.
void Win16User::scrollDocuments(uint16_t client, int bar, uint16_t code, int position) {
    constexpr int kLine = kCaptionHeight;
    const Window *w = find(client);
    const ScrollBar &b = w->scrollBars[size_t(bar)];
    const int page = bar ? w->client.height() : w->client.width();
    int to = b.position;
    switch (code) {
    case kLineUp:
        to -= kLine;
        break;
    case kLineDown:
        to += kLine;
        break;
    case kPageUp:
        to -= page;
        break;
    case kPageDown:
        to += page;
        break;
    case kThumbPosition:
        to = position;
        break;
    default:
        return;
    }
    const int by = b.position - std::clamp(to, b.least, b.most);
    if (!by)
        return;
    scrollWindow(client, bar ? 0 : by, bar ? by : 0, nullptr, nullptr);
    fitDocuments(client);
}

// The one that was active is told first, and then the new one. A new one
// fills the client area if the last did.
void Win16User::activateDocument(uint16_t client, uint16_t document) {
    constexpr uint16_t kInPlace = kNoMove | kNoSize | kNoActivate;
    Window *w = find(client);
    if (!w || w->documents->active == document)
        return;
    const uint16_t before = std::exchange(w->documents->active, document);
    const uint16_t frame = w->parent;
    const bool filled = find(before) && find(before)->style & kMaximized;
    if (find(before)) {
        send(before, kNcActivate, 0, 0);
        send(before, kMdiActivate, 0, wordPair(document, before));
        if (filled && find(document) && find(before))
            showWindow(before, kShowRestored);
    }
    if (find(document)) {
        setPosition(document, kFront, {}, kInPlace);
        if (filled && find(document))
            showWindow(document, kShowMaximized);
        if (_active == topLevel(client)) {
            send(document, kNcActivate, 1, 0);
            setFocus(client);
        }
        send(document, kMdiActivate, 1, wordPair(document, before));
    }
    listDocuments(client);
    if (filled)
        send(frame, kNcPaint, 1, 0);
}

// From an MDICREATESTRUCT: the class, title, instance, place, style and a parameter.
uint16_t Win16User::createDocument(uint16_t client, FarPointer from) {
    // Shown too: a program that leaves these to Windows has no way to ask for that.
    constexpr uint32_t kUsual = kChild | kVisible | kClipSiblings | kClipChildren | kSystemMenu | kCaption |
                                kThickFrame | kMinimizeBox | kMaximizeBox;
    constexpr int kUseDefault = -0x8000;
    const Window *w = find(client);
    const auto number = [&](uint32_t offset) { return signedWord(_cpu.read16(from + offset)); };
    const FarPointer className = _cpu.read32(from);
    const FarPointer title = _cpu.read32(from + 4);
    uint32_t style = _cpu.read32(from + 18);
    // SimFarm's have their own styles, not to be kept off each other among
    // them, and draw as if they were (the farm runs under its map).
    style |= w->style & kAnyStyle ? kChild | kClipSiblings : kUsual;
    const size_t count = documentsIn(client).size();
    Rect place(number(10), number(12), number(10) + number(14), number(12) + number(16));
    if (number(10) == kUseDefault) { // each a caption lower and to the right
        constexpr int kSteps = 8;
        const int step = int(count % kSteps) * (kFrameSize + kCaptionHeight - 1);
        place.translate(step - place.left, step - place.top);
    }
    const Point size(number(14) == kUseDefault ? w->client.width() * 3 / 4 : number(14),
                     number(14) == kUseDefault ? w->client.height() * 3 / 4 : number(16));
    const uint16_t document = createWindow({.className = nameAt(className),
                                            .text = title ? _cpu.string(title) : std::string(),
                                            .style = style,
                                            .x = place.left,
                                            .y = place.top,
                                            .width = size.x,
                                            .height = size.y,
                                            .parent = client,
                                            .menu = uint16_t(w->documents->firstId + count),
                                            .instance = _cpu.read16(from + 8),
                                            .parameter = from,
                                            .textAt = title,
                                            .classAt = className});
    if (!document || !find(client))
        return 0;
    if (style & kVisible)
        activateDocument(client, document);
    listDocuments(client);
    return document;
}

// MDICLIENT's procedure.
uint32_t Win16User::documentsProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    Window *w = find(window);
    if (!w)
        return 0;
    if (message == kNcCreate) { // CLIENTCREATESTRUCT: a menu, and the first document's number
        const FarPointer about = _cpu.read32(data);
        w->documents = std::make_unique<Documents>();
        w->documents->menu = _cpu.read16(about);
        w->documents->firstId = _cpu.read16(about + 2);
        for (ScrollBar &bar : w->scrollBars) // nothing's out of reach yet
            bar.most = 0;
        return defaultProcedure(window, message, word, data);
    }
    if (!w->documents)
        return defaultProcedure(window, message, word, data);
    Documents &d = *w->documents;
    switch (message) {
    case kMdiCreate:
        return createDocument(window, data);
    case kMdiDestroy: {
        if (!isWithin(word, window) || word == window)
            return 0;
        if (d.active == word) {
            uint16_t next = 0;
            for (const uint16_t child : w->children)
                if (child != word && find(child)->style & kVisible && !next)
                    next = child;
            activateDocument(window, next);
        }
        destroyWindow(word);
        listDocuments(window);
        return 0;
    }
    case kMdiActivate:
        if (isWithin(word, window) && word != window)
            activateDocument(window, word);
        return 0;
    case kMdiRestore:
        showWindow(word, kShowRestored);
        return 0;
    case kMdiMaximize:
        showWindow(word, kShowMaximized);
        return 0;
    case kMdiNext: {
        const std::vector<uint16_t> all = documentsIn(window);
        const auto at = std::ranges::find(all, word ? word : d.active);
        if (at == all.end())
            return 0;
        const auto step = data ? all.size() - 1 : 1;
        activateDocument(window, all[(size_t(at - all.begin()) + step) % all.size()]);
        return 0;
    }
    case kMdiTile:
    case kMdiCascade:
    case kMdiArrange:
        _cpu.abort("Tiling, cascading and arranging the windows in a window isn't supported");
        return 0;
    case kMdiGetActive: {
        const Window *active = find(d.active);
        return wordPair(d.active, active && active->style & kMaximized);
    }
    case kMdiSetMenu: { // the frame's, and the one of windows, in it
        Window *frame = find(w->parent);
        const uint16_t before = frame->menu;
        if (const auto menu = uint16_t(data))
            frame->menu = menu;
        if (const auto menu = uint16_t(data >> 16))
            d.menu = menu;
        listDocuments(window);
        return before;
    }
    case kParentNotify:
        // A click anywhere in a document makes it the active one.
        if (word >= kLeftDown && word <= kMouseLast) {
            const Point at(signedWord(data) + w->client.left, signedWord(data >> 16) + w->client.top);
            const auto clicked = std::ranges::find_if(w->children, [&](uint16_t child) {
                return find(child)->style & kVisible && find(child)->frame.contains(at);
            });
            if (clicked != w->children.end() && *clicked != d.active)
                bringToTop(*clicked);
        }
        return 0;
    case win16::kSetFocus:
        if (const Window *active = find(d.active); active && !(active->style & kMinimized))
            setFocus(d.active);
        return 0;
    case win16::kSize:
        if (const Window *active = find(d.active); active && active->style & kMaximized) {
            Window &document = *find(d.active);
            const Rect normal = document.normal;
            document.style &= ~kMaximized;
            resizeTo(d.active, kMaximized);
            if (Window *again = find(d.active))
                again->normal = normal;
        }
        fitDocuments(window);
        return 0;
    case kHScroll:
    case kVScroll:
        scrollDocuments(window, message == kVScroll, word, signedWord(data));
        return 0;
    default:
        return defaultProcedure(window, message, word, data);
    }
}

// DefFrameProc.
uint32_t Win16User::frameProcedure(uint16_t frame, uint16_t client, uint16_t message, uint16_t word, uint32_t data) {
    const Window *w = find(client);
    if (!w || !w->documents)
        return defaultProcedure(frame, message, word, data);
    const Documents &d = *w->documents;
    switch (message) {
    case kCommand: {
        const std::vector<uint16_t> all = documentsIn(client);
        if (word >= d.firstId && word < d.firstId + all.size())
            activateDocument(client, all[size_t(word - d.firstId)]);
        return 0;
    }
    case kNcActivate:
        send(d.active, kNcActivate, word, 0);
        return defaultProcedure(frame, message, word, data);
    case win16::kSetFocus:
        setFocus(client);
        return 0;
    case win16::kSize:
        if (const Window *f = find(frame); f && !(f->style & kMinimized))
            setPosition(client, 0, Rect(0, 0, f->client.width(), f->client.height()), kNoOrder | kNoActivate);
        return 0;
    default:
        return defaultProcedure(frame, message, word, data);
    }
}

// DefMDIChildProc.
uint32_t Win16User::documentProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    const Window *w = find(window);
    const Window *client = w ? find(w->parent) : nullptr;
    if (!client || !client->documents)
        return defaultProcedure(window, message, word, data);
    const uint16_t parent = w->parent;
    const uint16_t frame = client->parent;
    switch (message) {
    case kSetText: {
        const uint32_t result = defaultProcedure(window, message, word, data);
        listDocuments(parent);
        if (w->style & kMaximized)
            send(frame, kNcPaint, 1, 0);
        return result;
    }
    case win16::kSetFocus:
        activateDocument(parent, window);
        return 0;
    case kChildActivate:
        activateDocument(parent, window);
        return 0;
    case kClose:
        send(parent, kMdiDestroy, window, 0);
        return 0;
    case kGetMinMaxInfo: { // its frame is out of sight, around the client area
        const int border = borderOf(*w);
        const int caption = hasCaption(*w) ? kCaptionHeight - 1 : 0;
        writePoint16(_cpu, data + 4,
                     Point(client->client.width() + 2 * border, client->client.height() + 2 * border + caption));
        writePoint16(_cpu, data + 8, Point(-border, -border - caption));
        return 0;
    }
    case win16::kSize:
        send(frame, kNcPaint, 1, 0);
        return defaultProcedure(window, message, word, data);
    case kSysCommand:
        if ((word & 0xfff0) == kNextWindow || (word & 0xfff0) == kPreviousWindow) {
            send(parent, kMdiNext, window, (word & 0xfff0) == kPreviousWindow);
            return 0;
        }
        return defaultProcedure(window, message, word, data);
    default:
        return defaultProcedure(window, message, word, data);
    }
}

// Ctrl+F4 closes the active document, and Ctrl+F6 or Ctrl+Tab goes to another.
bool Win16User::translateDocumentKey(uint16_t client, const Message &m) {
    constexpr uint8_t kKeyF6 = 0x75;
    const Window *w = find(client);
    const auto held = [this](uint8_t key) { return bool(_keys[key] & 0x80); };
    if (!w || !w->documents || !w->documents->active || m.message != kKeyDown || !held(kKeyControl) || held(kKeyAlt))
        return false;
    if (m.word == kKeyF4)
        post(w->documents->active, kSysCommand, kCommandClose, 0);
    else if (m.word == kKeyF6 || m.word == kKeyTab)
        post(w->documents->active, kSysCommand, held(kKeyShift) ? kPreviousWindow : kNextWindow, 0);
    else
        return false;
    return true;
}

void Win16User::provideDocuments() {
    addNativeClass("MDICLIENT", 0, 0x7f00, kColorWorkspace + 1, &Win16User::documentsProcedure);
    provide(445, "DefFrameProc", {2, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        return frameProcedure(a.word(0), a.word(1), a.word(2), a.word(3), a.dword(4));
    });
    provide(447, "DefMDIChildProc", {2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        return documentProcedure(a.word(0), a.word(1), a.word(2), a.dword(3));
    });
    provide(451, "TranslateMDISysAccel", {2, 4}, [this](const Arguments &a) -> uint32_t {
        return translateDocumentKey(a.word(0), readMessage(a.dword(1)));
    });
}

} // namespace reluva::x86
