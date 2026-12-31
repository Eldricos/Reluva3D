// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Dialogs from a program's templates, and message boxes.

#include "emulation/x86/win16_block.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <span>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr const char *kDialogClass = "#32770";
constexpr uint16_t kDialogResource = 5;
constexpr uint16_t kDialogExtra = 30;  // DLGWINDOWEXTRA: what its procedure answers, which that is, and more
constexpr size_t kDialogAnswer = 0;    // DWL_MSGRESULT
constexpr size_t kDialogProcedure = 4; // DWL_DLGPROC
constexpr uint32_t kSetsFont = 0x40;   // DS_
constexpr uint32_t kModalFrame = 0x80;
constexpr uint16_t kIdOk = 1;
constexpr uint16_t kIdCancel = 2;
constexpr uint32_t kGroup = kMinimizeBox; // the same bits, for controls
constexpr uint32_t kTabStop = kMaximizeBox;
constexpr Point kDialogUnit(8, 16);         // the system font's: 4 units across, 8 down
constexpr uint32_t kIsDefaultButton = 0x10; // WM_GETDLGCODE's
constexpr uint32_t kIsButton = 0x20;
constexpr uint32_t kTakesArrows = 1;
constexpr uint32_t kTakesSelection = 8;
constexpr uint32_t kTakesCharacters = 0x80;

// A template's fields in turn; past its end they're 0 and empty.
class Reader {
public:
    explicit Reader(std::span<const uint8_t> data) : _data(data) {}
    uint8_t byte() { return _at < _data.size() ? _data[_at++] : uint8_t(0); }
    uint16_t word() {
        const uint8_t low = byte();
        return uint16_t(low | byte() << 8);
    }
    uint32_t dword() {
        const uint16_t low = word();
        return low | uint32_t(word()) << 16;
    }
    std::string string() {
        std::string s;
        while (const uint8_t c = byte())
            s += char(c);
        return s;
    }
    // A name, or after 0xff a number, as "#1".
    std::string name() {
        constexpr uint8_t kIsNumber = 0xff;
        if (_at < _data.size() && _data[_at] == kIsNumber) {
            ++_at;
            return '#' + std::to_string(word());
        }
        return string();
    }
    // A control's class: one of Windows' own by its number, or a name.
    std::string controlClass() {
        constexpr uint8_t kFirst = 0x80;
        constexpr const char *kNames[] = {"BUTTON", "EDIT", "STATIC", "LISTBOX", "SCROLLBAR", "COMBOBOX"};
        if (_at >= _data.size() || _data[_at] < kFirst)
            return string();
        const size_t which = byte() - kFirst;
        return which < std::size(kNames) ? kNames[which] : std::string();
    }
    void skip(size_t bytes) { _at += bytes; }

private:
    std::span<const uint8_t> _data;
    size_t _at = 0;
};

} // namespace

std::string Win16User::windowText(uint16_t window) const {
    const Window *w = find(window);
    return w ? w->text : std::string();
}

void Win16User::setWindowText(uint16_t window, const std::string &text) {
    Block block(_process, uint32_t(text.size() + 1));
    if (uint8_t *at = _cpu.at(block.at(), uint32_t(text.size() + 1)))
        std::copy_n(text.c_str(), text.size() + 1, at);
    send(window, kSetText, 0, block.at());
}

uint16_t Win16User::dialogItem(uint16_t window, uint16_t id) const {
    const Window *w = find(window);
    if (w)
        for (const uint16_t child : w->children)
            if (find(child)->menu == id)
                return child;
    return 0;
}

// A template: a style, the number of controls, a place and size in dialog
// units, a menu, a class, a title and a font; then each control. One that's
// `modal` is a window of its own, shown by dialogLoop. `prepare` is called
// before the procedure hears that there's a dialog.
uint16_t Win16User::createDialog(uint16_t instance, std::span<const uint8_t> data, uint16_t owner, FarPointer procedure,
                                 FarPointer parameter, bool modal,
                                 const std::function<void(uint16_t window)> &prepare) {
    if (data.empty())
        return 0;
    Reader r(data);
    const uint32_t style = r.dword();
    const int count = r.byte();
    const auto units = [&r] {
        const int x = signedWord(r.word()) * kDialogUnit.x / 4;
        const int y = signedWord(r.word()) * kDialogUnit.y / 8;
        const int width = r.word() * kDialogUnit.x / 4;
        const int height = r.word() * kDialogUnit.y / 8;
        return Rect(x, y, x + width, y + height);
    };
    Rect place = units();
    const std::string menu = r.name();
    const std::string className = r.name();
    const std::string title = r.string();
    if (style & kSetsFont) {
        r.word(); // its size: drawn in the system font all the same
        r.string();
    }
    if (!menu.empty() || !className.empty()) {
        _cpu.abort("A dialog with a menu or a class of its own isn't supported");
        return 0;
    }
    // The size is the inside's, the place from the owner's.
    Window frame;
    frame.style = style;
    frame.extended = style & kModalFrame ? kModalFrameEx : 0;
    const int border = borderOf(frame);
    const Window *above = find(owner);
    const bool child = !modal && style & kChild;
    if (above && !child)
        place.translate(above->client.left, above->client.top);
    const int width = place.width() + 2 * border;
    const int height = place.height() + 2 * border + (hasCaption(frame) ? kCaptionHeight - 1 : 0);
    if (!child) { // all of it on the screen
        const Surface &screen = _gdi.screen();
        place.left = std::clamp(place.left, 0, std::max(0, screen.w - width));
        place.top = std::clamp(place.top, 0, std::max(0, screen.h - height));
    }
    const uint16_t window = createWindow({.extended = frame.extended,
                                          .className = kDialogClass,
                                          .text = title,
                                          .style = (modal ? (style | kPopup) & ~kChild : style) & ~kVisible,
                                          .x = place.left,
                                          .y = place.top,
                                          .width = width,
                                          .height = height,
                                          .parent = owner,
                                          .instance = instance});
    if (!window)
        return 0;
    find(window)->dialog = std::make_unique<Dialog>();
    writeLE32(&find(window)->extra[kDialogProcedure], procedure);
    for (int i = 0; i < count && find(window); ++i) {
        const Rect at = units();
        const uint16_t id = r.word();
        const uint32_t controlStyle = r.dword();
        const std::string controlClass = r.controlClass();
        const std::string text = r.name();
        r.skip(r.byte()); // the control's own data
        const uint16_t control = createWindow({.className = controlClass,
                                               .text = text,
                                               .style = controlStyle | kChild,
                                               .x = at.left,
                                               .y = at.top,
                                               .width = at.width(),
                                               .height = at.height(),
                                               .parent = window,
                                               .menu = id,
                                               .instance = instance});
        if (!control) {
            _cpu.abort("A dialog's control of class \"" + controlClass + "\" isn't supported");
            return 0;
        }
        if (find(window) && send(control, kGetDialogCode, 0, 0) & kIsDefaultButton)
            find(window)->dialog->defaultId = id;
    }
    if (find(window) && prepare)
        prepare(window);
    if (!find(window))
        return 0;
    const uint16_t first = nextTabStop(window, 0, false);
    if (send(window, kInitDialog, first, parameter) && find(window) && first) {
        find(window)->lastFocus = first;
        if (send(first, kGetDialogCode, 0, 0) & kTakesSelection)
            send(first, kEditSelect, 0, wordPair(0, kSelectAll));
    } else if (find(window) && isWithin(_focus, window)) {
        find(window)->lastFocus = _focus;
    }
    if (!modal && style & kVisible && find(window))
        showWindow(window, child ? 8 : 1);
    return find(window) ? window : uint16_t(0);
}

uint16_t Win16User::runDialog(uint16_t instance, std::span<const uint8_t> data, uint16_t owner, FarPointer procedure) {
    constexpr uint16_t kFailed = 0xffff;
    const uint16_t window = createDialog(instance, data, owner, procedure, 0, true);
    return window ? dialogLoop(window, owner) : kFailed;
}

// Until EndDialog. Its owner can't be used meanwhile.
uint16_t Win16User::dialogLoop(uint16_t window, uint16_t owner) {
    owner = topLevel(owner);
    const bool disabled = find(owner) && find(owner)->style & kDisabled;
    if (!disabled)
        enableWindow(owner, false);
    const auto running = [&] { return find(window) && !find(window)->dialog->ended; };
    if (running())
        showWindow(window, 1);
    if (running() && !isWithin(_focus, window))
        setFocus(find(window)->lastFocus ? find(window)->lastFocus : window);
    Message m;
    while (running() && waitMessage(m, 0, 0, 0)) {
        if (m.message == kQuit) { // for the program's own loop
            _quit = m.word;
            break;
        }
        if (isFiltered(m))
            continue;
        if (!isWithin(m.window, window) || !dialogKey(window, m)) {
            translateKey(m);
            dispatch(m);
        }
    }
    const uint16_t result = find(window) ? find(window)->dialog->result : uint16_t(0);
    if (!disabled) {
        enableWindow(owner, true);
        if (_active == window)
            activate(owner, false);
    }
    destroyWindow(window);
    return result;
}

uint16_t Win16User::nextTabStop(uint16_t window, uint16_t from, bool back) const {
    const std::vector<uint16_t> &all = find(window)->children;
    const int count = int(all.size());
    const auto found = std::ranges::find(all, from);
    int at = found == all.end() ? (back ? 0 : -1) : int(found - all.begin());
    for (int i = 0; i < count; ++i) {
        at = (at + (back ? count - 1 : 1)) % count;
        const Window *c = find(all[size_t(at)]);
        if (c->style & kTabStop && c->style & kVisible && !(c->style & kDisabled))
            return c->handle;
    }
    return 0;
}

// The keys that mean something in any dialog. False if this one doesn't.
bool Win16User::dialogKey(uint16_t window, const Message &m) {
    const auto focusOn = [&](uint16_t control) {
        setFocus(control);
        if (find(control) && send(control, kGetDialogCode, 0, 0) & kTakesSelection)
            send(control, kEditSelect, 0, wordPair(0, kSelectAll));
    };
    if (m.message == kKeyDown) {
        const uint32_t code = send(m.window, kGetDialogCode, 0, 0);
        const bool shift = _keys[kKeyShift] & 0x80;
        switch (m.word) {
        case kKeyTab:
            if (const uint16_t next = nextTabStop(window, _focus, shift))
                focusOn(next);
            return true;
        case kKeyEnter:
        case kKeyEscape: {
            const Dialog *d = find(window)->dialog.get();
            uint16_t id = m.word == kKeyEscape ? kIdCancel : d ? d->defaultId : uint16_t(0);
            const Window *focused = find(_focus);
            if (m.word == kKeyEnter && focused && code & (kIsButton | kIsDefaultButton))
                id = focused->menu;
            if (!id)
                id = kIdOk;
            const Window *button = find(dialogItem(window, id));
            if (!button || !(button->style & kDisabled))
                send(window, kCommand, id, wordPair(button ? button->handle : 0, 0));
            return true;
        }
        case kKeyLeft:
        case kKeyUpArrow:
        case kKeyRight:
        case kKeyDownArrow: {
            if (code & kTakesArrows)
                return false;
            // To the next of its group, round to the first.
            const std::vector<uint16_t> &all = find(window)->children;
            const auto at = std::ranges::find(all, _focus);
            if (at == all.end())
                return true;
            auto first = at;
            while (first != all.begin() && !(find(*first)->style & kGroup))
                --first;
            auto last = at + 1;
            while (last != all.end() && !(find(*last)->style & kGroup))
                ++last;
            const auto size = last - first;
            const bool back = m.word == kKeyLeft || m.word == kKeyUpArrow;
            const uint16_t next = first[(at - first + (back ? size - 1 : 1)) % size];
            if (!(find(next)->style & kDisabled))
                focusOn(next);
            return true;
        }
        default:
            if (code & kTakesCharacters || !characterOf(uint8_t(m.word), false, false))
                return false;
            break;
        }
    } else if (m.message != kSysKeyDown || !(m.data & 1u << 29)) {
        return false;
    }
    // A control's underlined letter, with Alt where letters are typed: a
    // button is pressed; from a label, it's what comes after that gets the
    // focus.
    const std::vector<uint16_t> all = find(window)->children;
    for (size_t i = 0; i < all.size(); ++i) {
        const Window *c = find(all[i]);
        if (c->type->name == "EDIT" || c->type->name == "LISTBOX")
            continue;
        int underlined = -1;
        const std::string text = withoutMnemonic(c->text, &underlined);
        if (underlined < 0 || std::toupper(uint8_t(text[size_t(underlined)])) != std::toupper(m.word))
            continue;
        if (c->type->name == "BUTTON") {
            setFocus(all[i]);
            notify(all[i], 0);
        } else if (i + 1 < all.size()) {
            focusOn(all[i + 1]);
        }
        return true;
    }
    return false;
}

// DefDlgProc: the program's procedure first, then what it left.
uint32_t Win16User::dialogProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    Window *w = find(window);
    if (!w)
        return 0;
    if (const FarPointer procedure = readLE32(&w->extra[kDialogProcedure])) {
        // These it answers itself, others with the window's own long: WM_CTLCOLOR,
        // WM_VKEYTOITEM, WM_CHARTOITEM, WM_QUERYDRAGICON and WM_COMPAREITEM.
        constexpr std::array<uint16_t, 5> kAnswering = {kControlColor, 0x2e, 0x2f, 0x37, 0x39};
        const uint32_t answer =
            callProcedure(procedure, w->instance, {window, message, word, uint16_t(data >> 16), uint16_t(data)});
        if (message == kInitDialog || (answer & 0xffff && std::ranges::find(kAnswering, message) != kAnswering.end()))
            return answer;
        w = find(window);
        if (!w)
            return 0;
        if (answer & 0xffff)
            return readLE32(&w->extra[kDialogAnswer]);
    }
    switch (message) {
    case kCommand:
        if (w->dialog && w->dialog->command)
            w->dialog->command(word, uint16_t(data >> 16));
        return 0;
    case kClose:
        post(window, kCommand, kIdCancel, wordPair(dialogItem(window, kIdCancel), 0));
        return 0;
    case win16::kSetFocus:
        return 0;
    case kEraseBackground: { // in the colour it gives itself
        constexpr uint32_t kIsDialog = 4;
        const auto brush = uint16_t(send(window, kControlColor, word, wordPair(window, kIsDialog)));
        w = find(window);
        Win16Gdi::DeviceContext *dc = _gdi.context(word);
        if (!w || !dc || !brush)
            return defaultProcedure(window, message, word, data);
        _gdi.fillWithBrush(*dc, Rect(0, 0, w->client.width(), w->client.height()), brush);
        return 1;
    }
    default:
        return defaultProcedure(window, message, word, data);
    }
}

uint16_t Win16User::messageBox(uint16_t owner, const std::string &text, const std::string &title, uint16_t type) {
    // Buttons by the type's low bits: their numbers are what's given back.
    static const std::vector<std::vector<uint16_t>> kKinds = {{1}, {1, 2}, {3, 4, 5}, {6, 7, 2}, {6, 7}, {4, 2}};
    constexpr const char *kLabels[] = {"", "OK", "Cancel", "&Abort", "&Retry", "&Ignore", "&Yes", "&No"};
    constexpr int kMargin = 16;
    constexpr int kButtonWidth = 80;
    constexpr int kButtonHeight = 26;
    const std::vector<uint16_t> &buttons = kKinds[std::min<size_t>(type & 0xf, kKinds.size() - 1)];
    const size_t chosen = std::min<size_t>(type >> 8 & 3, buttons.size() - 1);
    const Surface &screen = _gdi.screen();

    // As wide as its longest line, up to most of the screen.
    const uint16_t context = _gdi.createContext();
    const Win16Gdi::DeviceContext &dc = *_gdi.context(context);
    const int most = screen.w * 5 / 8;
    int wide = 0;
    int lines = 0;
    for (const std::string &line : text::split(text, '\n')) {
        const int width = _gdi.measure(dc, line).x;
        wide = std::max(wide, std::min(width, most));
        lines += 1 + width * 9 / 8 / most; // room for words that don't fill a line
    }
    const int titleWide = _gdi.measure(dc, title).x + 2 * kCaptionButton;
    const int lineHeight = _gdi.measure(dc, "X").y;
    _gdi.deleteContext(context);
    const int row = int(buttons.size()) * (kButtonWidth + kMargin) - kMargin;
    const int inside = std::max({wide, row, titleWide}) + 2 * kMargin;
    const int tall = lines * lineHeight + kButtonHeight + 3 * kMargin;
    const int width = inside + 2 * kFrameSize;
    const int height = tall + 2 * kFrameSize + kCaptionHeight - 1;
    const uint16_t instance = _process.program() ? _process.program()->instance : uint16_t(0);
    const uint16_t window = createWindow({.extended = kModalFrameEx,
                                          .className = kDialogClass,
                                          .text = title.empty() ? "Error" : title,
                                          .style = kPopup | kCaption | kSystemMenu,
                                          .x = (screen.w - width) / 2,
                                          .y = (screen.h - height) / 2,
                                          .width = width,
                                          .height = height,
                                          .parent = owner,
                                          .instance = instance});
    if (!window)
        return 0;
    find(window)->dialog = std::make_unique<Dialog>();
    Dialog &d = *find(window)->dialog;
    d.defaultId = buttons[chosen];
    d.command = [&d, buttons](uint16_t id, uint16_t code) {
        if (code)
            return;
        const bool there = std::ranges::find(buttons, id) != buttons.end();
        if (!there && buttons.size() > 1)
            return; // Esc, where there's no Cancel
        d.result = there ? id : buttons[0];
        d.ended = true;
    };
    constexpr uint32_t kNoPrefix = 0x80;
    createWindow({.className = "STATIC",
                  .text = text,
                  .style = kChild | kVisible | kNoPrefix,
                  .x = kMargin,
                  .y = kMargin,
                  .width = inside - 2 * kMargin,
                  .height = lines * lineHeight,
                  .parent = window,
                  .menu = 0xffff,
                  .instance = instance});
    int x = (inside - row) / 2;
    for (const uint16_t id : buttons) {
        const uint16_t button = createWindow({.className = "BUTTON",
                                              .text = kLabels[id],
                                              .style = kChild | kVisible | kTabStop | (id == d.defaultId ? 1u : 0u),
                                              .x = x,
                                              .y = tall - kMargin - kButtonHeight,
                                              .width = kButtonWidth,
                                              .height = kButtonHeight,
                                              .parent = window,
                                              .menu = id,
                                              .instance = instance});
        if (id == d.defaultId)
            find(window)->lastFocus = button;
        x += kButtonWidth + kMargin;
    }
    return dialogLoop(window, owner);
}

// DlgDirList: a folder's files that match go in a list, and it becomes the
// current one, shown in a label.
uint16_t Win16User::listFiles(uint16_t window, const std::string &spec, uint16_t list, uint16_t shown,
                              uint16_t attributes) {
    constexpr uint16_t kFolders = 0x10;
    constexpr uint16_t kDrives = 0x4000;
    constexpr uint16_t kOnlyThose = 0x8000;
    constexpr uint16_t kReset = kUser + 5;
    constexpr uint16_t kInsert = kUser + 2;
    const size_t slash = spec.find_last_of("\\/:");
    std::string pattern = slash == std::string::npos ? spec : spec.substr(slash + 1);
    std::string folder = slash == std::string::npos ? "." : spec.substr(0, slash + 1);
    if (pattern.empty())
        pattern = "*.*";
    if (!_process.setFolder(folder))
        return 0;
    folder = _process.fullPath(".");
    std::vector<std::string> files;
    std::vector<std::string> others;
    if (!(attributes & kOnlyThose))
        for (const Win16Process::Listed &listed : _process.list(folder + '\\' + pattern))
            if (!listed.isFolder)
                files.push_back(listed.name);
    for (const Win16Process::Listed &listed : _process.list(folder + "\\*.*"))
        if (listed.isFolder)
            others.push_back('[' + listed.name + ']');
    if (!(attributes & kFolders))
        others.clear();
    else if (folder.size() > 3)
        others.emplace(others.begin(), "[..]");
    files.insert(files.end(), others.begin(), others.end());
    if (attributes & kDrives)
        files.push_back("[-" + text::toLower(folder.substr(0, 1)) + "-]");
    if (const uint16_t box = dialogItem(window, list)) {
        send(box, kReset, 0, 0);
        for (const std::string &name : files) {
            Block block(_process, uint32_t(name.size() + 1));
            if (uint8_t *at = _cpu.at(block.at(), uint32_t(name.size() + 1)))
                std::copy_n(name.c_str(), name.size() + 1, at);
            send(box, kInsert, 0xffff, block.at());
        }
    }
    if (const uint16_t label = shown ? dialogItem(window, shown) : uint16_t(0))
        setWindowText(label, text::toLower(folder));
    return 1;
}

void Win16User::provideDialogs() {
    addNativeClass(kDialogClass, 8, 0x7f00, kColorWindow + 1, &Win16User::dialogProcedure);
    findClass(kDialogClass)->windowExtra = kDialogExtra;
    provide(87, "DialogBox", {2, 4, 2, 4}, [this](const Arguments &a) -> uint32_t {
        return runDialog(a.word(0), _process.resource(a.word(0), kDialogResource, a.dword(1)), a.word(2), a.dword(3));
    });
    // From a template in memory, by its handle.
    provide(218, "DialogBoxIndirect", {2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        const uint32_t size = _process.globalSize(a.word(1));
        const uint8_t *from = _cpu.at(farPointer(a.word(1), 0), size);
        const std::vector<uint8_t> copy(from, from ? from + size : from);
        return runDialog(a.word(0), copy, a.word(2), a.dword(3));
    });
    // One that the program's own loop gives its messages to.
    provide(89, "CreateDialog", {2, 4, 2, 4}, [this](const Arguments &a) -> uint32_t {
        return createDialog(a.word(0), _process.resource(a.word(0), kDialogResource, a.dword(1)), a.word(2), a.dword(3),
                            0, false);
    });
    provide(90, "IsDialogMessage", {2, 4}, [this](const Arguments &a) -> uint32_t {
        const Message m = readMessage(a.dword(1));
        if (!find(a.word(0)) || !isWithin(m.window, a.word(0)))
            return 0;
        if (!isFiltered(m) && !dialogKey(a.word(0), m)) {
            translateKey(m);
            dispatch(m);
        }
        return 1;
    });
    provide(228, "GetNextDlgTabItem", {2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        return find(a.word(0)) ? nextTabStop(a.word(0), a.word(1), a.word(2) != 0) : 0;
    });
    provide(88, "EndDialog", {2, 2}, [this](const Arguments &a) -> uint32_t {
        Window *w = find(a.word(0));
        if (!w || !w->dialog)
            return 0;
        w->dialog->result = a.word(1);
        w->dialog->ended = true;
        return 1;
    });
    provide(1, "MessageBox", {2, 4, 4, 2}, [this](const Arguments &a) -> uint32_t {
        return messageBox(a.word(0), a.string(1), a.string(2), a.word(3));
    });
    provide(91, "GetDlgItem", {2, 2},
            [this](const Arguments &a) -> uint32_t { return dialogItem(a.word(0), a.word(1)); });
    provide(92, "SetDlgItemText", {2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        send(dialogItem(a.word(0), a.word(1)), kSetText, 0, a.dword(2));
        return 0;
    });
    provide(93, "GetDlgItemText", {2, 2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        return send(dialogItem(a.word(0), a.word(1)), kGetText, a.word(3), a.dword(2));
    });
    provide(101, "SendDlgItemMessage", {2, 2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        return send(dialogItem(a.word(0), a.word(1)), a.word(2), a.word(3), a.dword(4));
    });
    // The path it's given becomes the pattern alone.
    provide(100, "DlgDirList", {2, 4, 2, 2, 2}, [this](const Arguments &a) -> uint32_t {
        const std::string spec = a.string(1);
        if (!listFiles(a.word(0), spec, a.word(2), a.word(3), a.word(4)))
            return 0;
        const size_t slash = spec.find_last_of("\\/:");
        const std::string pattern = slash == std::string::npos ? spec : spec.substr(slash + 1);
        if (uint8_t *to = _cpu.at(a.dword(1), uint32_t(pattern.size() + 1)))
            std::copy_n(pattern.c_str(), pattern.size() + 1, to);
        return 1;
    });
    // What's selected in such a list, without its brackets; whether it had some.
    provide(99, "DlgDirSelect", {2, 4, 2}, [this](const Arguments &a) -> uint32_t {
        const Window *list = find(dialogItem(a.word(0), a.word(2)));
        if (!list || !list->control || list->control->selected < 0)
            return 0;
        std::string name = list->control->items[size_t(list->control->selected)];
        const bool folder = name.starts_with('[');
        if (name.starts_with("[-"))
            name = name.substr(2, 1) + ':';
        else if (folder)
            name = name.substr(1, name.size() - 2) + '\\';
        if (uint8_t *to = _cpu.at(a.dword(1), uint32_t(name.size() + 1)))
            std::copy_n(name.c_str(), name.size() + 1, to);
        return folder;
    });
}

} // namespace reluva::x86
