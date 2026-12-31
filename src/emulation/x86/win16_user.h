// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/win16.h"
#include "emulation/x86/win16_gdi.h"
#include "graphics/area.h"
#include "graphics/cursor.h"
#include "image/icon.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

/**
 * USER for a 16-bit program: windows that overlap on one screen, their
 * frames, menus, dialogs and messages, as Windows 3.1 has them
 * (docs/common/x86/win16-windows.md). The program is the only one on the
 * screen. The engine passes the player's input in, and is given the chance
 * to show the picture through `pump`.
 */
class Win16User {
public:
    /** Gives `process` USER's functions; both have to outlive this. */
    Win16User(Win16Process &process, Win16Gdi &gdi);
    ~Win16User();
    Win16User(const Win16User &) = delete;
    Win16User &operator=(const Win16User &) = delete;

    // What the engine supplies.

    // Called when the program asks for a message or the time: shows the
    // screen and passes on input there is. With `wait`, there's nothing to do
    // until some comes or a timer is due, in so many milliseconds (-1: none).
    std::function<void(bool wait, int milliseconds)> pump;
    // Milliseconds since Windows started; wraps around.
    std::function<uint32_t()> clock;
    // The pointer to show; nothing for none, an empty one for the usual arrow.
    std::function<void(const std::optional<Cursor> &cursor)> showCursor;
    // Moves the player's pointer.
    std::function<void(Point to)> moveCursor;
    std::function<void()> beep;
    // Shows a help file (WinHelp): its path as the program has it, the command and its number.
    std::function<bool(const std::string &path, uint16_t command, uint32_t data)> help;

    // What the player does, in the screen's pixels.

    /** The mouse moves, or a button (0 left, 1 right, 2 middle) goes down or up where it is. */
    ///@{
    void mouseMove(Point to);
    void mouseButton(int button, bool down);
    ///@}
    /**
     * A key goes down (again, if it's held) or up, by its virtual key and scan code.
     * @param inShortcut For Alt let go: it was held for something outside the
     * program, such as Alt+Tab, so it doesn't open the menu bar.
     */
    void key(uint8_t virtualKey, uint8_t scanCode, bool down, bool inShortcut = false);
    /**
     * Whether keys are Windows' own just now, with a menu or a dialog open
     * or text being typed, rather than the program's.
     */
    bool takesKeys() const;
    /** Asks the program to end, as closing its window does. */
    void close();

    // What the rest of Windows uses.

    // Called when the program asks for a message or the time: posts what has
    // happened, and gives the milliseconds until something may again (-1:
    // nothing will by itself).
    std::function<int()> watch;
    /** Puts a message in the program's queue, for a window or, with 0, for the program itself. */
    void post(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    /** Lets time go by until something is so, or the program is ending, looking every few milliseconds. */
    void waitUntil(const std::function<bool()> &so);
    /** GetTickCount's answer; programs wait by asking for it over and over. */
    uint32_t tickCount();

private:
    using Arguments = Win16Process::Arguments;

    struct Class {
        std::string name;
        uint16_t style = 0;
        FarPointer procedure = 0;
        uint16_t windowExtra = 0;
        uint16_t instance = 0;
        uint16_t icon = 0;
        uint16_t cursor = 0;
        uint16_t background = 0; // a brush, or a system colour's number and 1
        std::string menu;        // a resource's name, or "#" and its number
        std::vector<uint8_t> extra;
    };
    struct ScrollBar {
        int least = 0;
        int most = 100;
        int position = 0;
        int dragged = -1; // where the box is while it's dragged, or -1
        int pressed = -1; // the part held down: a scroll code, or -1
    };
    // What the controls keep.
    struct Control {
        std::vector<std::string> items; // a list box's
        int selected = -1;
        int top = 0;
        int caret = 0; // an edit control's, and the selection's other end
        int anchor = 0;
        int limit = 0x7fff;
        bool pressed = false; // a button's
        uint16_t font = 0;
    };
    struct Dialog {
        uint16_t result = 0;
        bool ended = false;
        uint16_t defaultId = 0; // the button Enter stands for
        uint16_t font = 0;
        Point unit;                                              // a dialog unit's size: 4 across, 8 down
        std::function<void(uint16_t id, uint16_t code)> command; // of a dialog that's Windows' own
    };
    // What a client area of documents' windows keeps.
    struct Documents {
        uint16_t menu = 0;    // where they're listed
        uint16_t firstId = 0; // the first's number
        uint16_t active = 0;
        bool fitting = false; // while fitDocuments() changes the client window's bars
    };
    struct Window {
        uint16_t handle = 0;
        std::shared_ptr<Class> type;
        uint16_t parent = 0; // the desktop for one that isn't a child
        uint16_t owner = 0;
        uint32_t style = 0;
        uint32_t extended = 0;
        uint16_t instance = 0;
        uint16_t menu = 0; // a child's number instead
        uint16_t systemMenu = 0;
        FarPointer procedure = 0;
        std::string text;
        Rect frame;                      // on the screen
        Rect client;                     // on the screen
        Rect normal;                     // the frame before it was minimized or maximized
        std::vector<uint16_t> children;  // from the front
        Area update;                     // of the screen, what has to be painted
        bool erase = false;              // and its background first
        std::optional<uint32_t> drawnAt; // by the program, since it was painted
        std::optional<uint32_t> keptTo;  // what's to be painted waits so long
        bool frameDirty = false;
        bool active = false;                 // as its caption shows
        uint16_t context = 0;                // CS_OWNDC's
        uint16_t lastFocus = 0;              // the child that had it when the window was last active
        uint16_t lastPopup = 0;              // of those it owns, the last that was active
        std::vector<uint8_t> extra;          // the program's own words
        std::array<ScrollBar, 2> scrollBars; // across and down; a SCROLLBAR's is the first
        std::map<std::string, uint16_t> properties;
        std::unique_ptr<Control> control;
        std::unique_ptr<Dialog> dialog;
        std::unique_ptr<Documents> documents;
        bool destroying = false;
    };
    struct Message {
        uint16_t window = 0;
        uint16_t message = 0;
        uint16_t word = 0;
        uint32_t data = 0;
        uint32_t time = 0;
        Point at; // the pointer, on the screen
    };
    // What the player did, not yet given to a window.
    struct Input {
        uint16_t message = 0; // the mouse's client one, or a key's down or up
        uint8_t key = 0;
        uint8_t scan = 0;
        Point at;
        uint32_t time = 0;
        bool inShortcut = false; // key()'s
    };
    // A message made from input, not taken yet, and the keys as they were at it.
    struct Ready {
        Message message;
        std::array<uint8_t, 256> keys{};
    };
    struct Hook {
        uint32_t handle = 0;
        int kind = 0;
        FarPointer procedure = 0;
        uint16_t instance = 0;
    };
    // SetWindowPos's arguments, kept until EndDeferWindowPos.
    struct Placement {
        uint16_t window = 0;
        uint16_t after = 0;
        Rect place;
        uint16_t flags = 0;
    };
    struct Timer {
        uint16_t window = 0;
        uint16_t id = 0;
        uint32_t period = 0; // in the clock's ticks
        uint32_t due = 0;
        FarPointer procedure = 0;
    };
    struct MenuItem {
        uint16_t flags = 0;
        uint16_t id = 0; // or its submenu
        std::string text;
        Rect at; // where it was last drawn, from the menu's corner
    };
    struct Menu {
        std::vector<MenuItem> items;
    };
    struct OpenMenu {
        uint16_t menu = 0;
        uint16_t window = 0; // a popup's own; 0 for the bar
        int selected = -1;
    };
    struct Accelerator {
        uint8_t flags = 0;
        uint16_t key = 0;
        uint16_t command = 0;
    };
    struct Creation {
        uint32_t extended = 0;
        std::string className;
        std::string text;
        uint32_t style = 0;
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        uint16_t parent = 0;
        uint16_t menu = 0;
        uint16_t instance = 0;
        FarPointer parameter = 0;
        // As the program gave them, for WM_CREATE.
        FarPointer textAt = 0;
        FarPointer classAt = 0;
    };
    // Room in the emulated memory for a structure, for as long as this lasts.
    class Block;

    // win16_user.cpp: what doesn't concern windows, and the functions themselves.
    void provide(uint16_t ordinal, std::string_view name, std::initializer_list<uint8_t> sizes,
                 std::function<uint32_t(const Arguments &a)> function);
    void provideMessages();
    void provideWindows();
    void providePainting();
    void provideInput();
    void provideRest();
    void provideWindowWords();
    void provideRects();
    std::string nameAt(FarPointer at) const;
    uint16_t atomOf(const std::string &name);
    uint16_t loadPicture(uint16_t instance, bool cursor, FarPointer name);
    uint16_t loadAccelerators(uint16_t instance, FarPointer name);
    bool translateAccelerator(uint16_t window, uint16_t table, FarPointer message);
    static uint32_t metric(int number, const Surface &screen);
    void setSystemColors(int count, FarPointer which, FarPointer colors);

    // win16_strings.cpp.
    void provideStrings();
    std::string format(FarPointer format, FarPointer arguments) const;
    std::string resourceString(uint16_t instance, uint16_t id);
    std::vector<std::string> linesOf(const Win16Gdi::DeviceContext &dc, const std::string &text, int width);
    int drawText(Win16Gdi::DeviceContext &dc, const std::string &text, Rect &r, uint16_t flags);

    // win16_hooks.cpp.
    void provideHooks();
    uint32_t addHook(int kind, FarPointer procedure, uint16_t instance);
    bool isHooked(int kind) const;
    uint32_t callHooks(int kind, int code, uint16_t word, uint32_t data);
    uint32_t callHook(Hook hook, int code, uint16_t word, uint32_t data);
    bool isFiltered(const Message &m);

    // win16_windows.cpp: the windows there are, and what of them is in sight.
    Window *find(uint16_t handle);
    const Window *find(uint16_t handle) const;
    Window &desktop() { return *_windows.at(kDesktop); }
    uint16_t topLevel(uint16_t handle) const;
    bool isVisible(uint16_t handle) const;
    bool isWithin(uint16_t handle, uint16_t ancestor) const;
    std::shared_ptr<Class> findClass(const std::string &name) const;
    uint16_t registerClass(FarPointer from);
    bool describeClass(const std::string &name, FarPointer to) const;
    void addNativeClass(const char *name, uint16_t style, uint16_t cursor, uint16_t background,
                        uint32_t (Win16User::*procedure)(uint16_t, uint16_t, uint16_t, uint32_t));
    uint16_t createWindow(const Creation &how);
    bool destroyWindow(uint16_t handle);
    bool showWindow(uint16_t handle, uint16_t how);
    bool enableWindow(uint16_t handle, bool enable);
    bool setPosition(uint16_t handle, uint16_t after, Rect place, uint16_t flags);
    void resizeTo(uint16_t handle, uint32_t state);
    void minMaxInfo(Window &w, Point &size, Point &position, Point &least, Point &most);
    void moveFrame(Window &w, const Rect &frame, const Rect &client);
    void bringToTop(uint16_t handle);
    uint16_t windowFrom(Point p) const;
    Area areaOf(const Window &w, const Rect &part) const;
    void expose(uint16_t handle, const Area &area);
    void paintExposed(uint16_t handle);
    void invalidate(uint16_t handle, const Area &area, bool erase, bool withChildren = true);
    void invalidateLater(uint16_t handle, const Area &area, bool erase);
    void validate(uint16_t handle, const Area &area);
    void updateWindow(uint16_t handle);
    void redrawWindow(uint16_t handle, const Area &area, uint16_t flags);
    uint16_t firstToPaint(uint16_t under) const;
    uint16_t contextFor(uint16_t handle, bool whole);
    void locate(Win16Gdi::DeviceContext &dc);
    void releaseContext(uint16_t dc);
    uint16_t beginPaint(uint16_t handle, FarPointer out);
    void endPaint(FarPointer from);
    void scrollWindow(uint16_t handle, int dx, int dy, const Rect *part, const Rect *clip);
    void colorsChanged(uint16_t window);

    // win16_input.cpp: messages, and who gets the input.
    uint32_t send(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint32_t callProcedure(FarPointer procedure, uint16_t instance, const std::vector<uint16_t> &arguments);
    uint32_t dispatch(const Message &m);
    // `leaveInput` leaves the player's keys and clicks that aren't messages yet.
    bool nextMessage(Message &m, uint16_t window, uint16_t first, uint16_t last, bool remove, bool leaveInput = false);
    bool isInputTheMenus() const;
    bool waitMessage(Message &m, uint16_t window, uint16_t first, uint16_t last);
    void writeMessage(FarPointer to, const Message &m);
    Message readMessage(FarPointer from) const;
    bool translateInput(const Input &i, Message &m);
    bool translateMouse(const Input &i, Message &m);
    void translateKey(const Message &m);
    bool nextInput(Input &i, bool whileHeld = false);
    void makeKeyState(const Input &i);
    void takeKeyState(const Input &i);
    uint16_t mouseKeys() const;
    int untilNext();
    void idle(bool wait);
    uint32_t now() const { return clock ? clock() : 0; }
    uint16_t setTimer(uint16_t window, uint16_t id, uint32_t period, FarPointer procedure);
    bool killTimer(uint16_t window, uint16_t id);
    void activate(uint16_t window, bool byMouse);
    void setFocus(uint16_t window);
    void setCapture(uint16_t window) { _capture = window; }
    void setCursor(uint16_t cursor);
    static uint8_t characterOf(uint8_t key, bool shift, bool capsLock);

    // win16_frame.cpp: what Windows does with a window's frame.
    uint32_t defaultProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint32_t systemCommand(uint16_t window, uint16_t command, uint32_t at);
    void frameMouseDown(uint16_t window, uint16_t hit, uint32_t at);
    static int borderOf(const Window &w);
    static bool hasCaption(const Window &w);
    bool hasScrollBar(const Window &w, int bar) const;
    Rect clientOf(const Window &w, const Rect &frame);
    Rect captionOf(const Window &w) const;
    Rect menuBarOf(const Window &w) const;
    Rect scrollBarOf(const Window &w, int bar) const;
    Rect captionButton(const Window &w, int hit) const;
    int hitTest(const Window &w, Point p) const;
    void paintFrame(uint16_t window);
    void drawCaption(Win16Gdi::DeviceContext &dc, const Window &w);
    void drawEdge(Win16Gdi::DeviceContext &dc, const Rect &r, bool pressed);
    void drawArrow(Win16Gdi::DeviceContext &dc, const Rect &r, int direction, uint32_t color, bool shaft = false);
    void drawScrollBar(Win16Gdi::DeviceContext &dc, const Rect &r, bool down, const ScrollBar &bar, bool enabled);
    static Rect scrollBox(const Rect &r, bool down, const ScrollBar &bar);
    static int scrollPart(const Rect &r, bool down, const ScrollBar &bar, Point p);
    void trackScrollBar(uint16_t window, int bar, Point p);
    void redrawScrollBar(uint16_t window, int bar);
    void setScroll(uint16_t window, int bar, std::optional<std::array<int, 2>> range, std::optional<int> position,
                   bool redraw);
    void dragWindow(uint16_t window, uint16_t hit, Point from);
    void trackButton(uint16_t window, uint16_t hit);
    uint32_t color(int which) const { return _colors[size_t(which)]; }

    // win16_menu.cpp.
    void provideMenus();
    Menu *findMenu(uint16_t handle);
    uint16_t addMenu(Menu m);
    uint16_t loadMenu(uint16_t instance, FarPointer name);
    bool readMenu(Menu &out, std::span<const uint8_t> data, size_t &at);
    void destroyMenu(uint16_t handle);
    MenuItem *findItem(uint16_t menu, uint16_t item, uint16_t flags, Menu **owner = nullptr);
    MenuItem itemFrom(uint16_t flags, uint16_t id, FarPointer content) const;
    uint16_t systemMenuOf(uint16_t window);
    int menuBarHeight(const Window &w, int width);
    void drawMenuBar(Win16Gdi::DeviceContext &dc, Window &w);
    void drawMenuItem(Win16Gdi::DeviceContext &dc, const MenuItem &item, const Rect &r, bool bar, bool selected);
    Point layOutPopup(Menu &m);
    uint32_t popupProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint16_t trackMenu(uint16_t window, uint16_t popup, Point at, int barItem, bool fromKeyboard);
    void openPopup(uint16_t window, uint16_t menu, Point at);
    void openSelected(uint16_t window);
    void closePopups(uint16_t window, size_t keep);
    void selectItem(uint16_t window, size_t level, int item);
    int stepItem(const Menu &m, int from, int by) const;
    int itemAt(size_t level, uint16_t window, Point p);
    int itemFor(const Menu &m, uint8_t key) const;
    void keyMenu(uint16_t window, uint8_t key);

    // win16_dialog.cpp.
    void provideDialogs();
    uint16_t createDialog(uint16_t instance, std::span<const uint8_t> data, uint16_t owner, FarPointer procedure,
                          FarPointer parameter, bool modal, const std::function<void(uint16_t window)> &prepare = {});
    uint16_t runDialog(uint16_t instance, std::span<const uint8_t> data, uint16_t owner, FarPointer procedure);
    uint16_t dialogLoop(uint16_t window, uint16_t owner);
    bool dialogKey(uint16_t window, const Message &m);
    uint32_t dialogProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint16_t dialogItem(uint16_t window, uint16_t id) const;
    uint16_t nextTabStop(uint16_t window, uint16_t from, bool back) const;
    uint16_t messageBox(uint16_t owner, const std::string &text, const std::string &title, uint16_t type);
    uint16_t listFiles(uint16_t window, const std::string &spec, uint16_t list, uint16_t shown, uint16_t attributes);
    std::string windowText(uint16_t window) const;
    void setWindowText(uint16_t window, const std::string &text);

    // win16_mdi.cpp.
    void provideDocuments();
    uint16_t documentsOf(uint16_t frame) const;
    std::string captionText(const Window &w) const;
    std::vector<uint16_t> documentsIn(uint16_t client) const;
    void listDocuments(uint16_t client);
    void fitDocuments(uint16_t client);
    void scrollDocuments(uint16_t client, int bar, uint16_t code, int position);
    void activateDocument(uint16_t client, uint16_t document);
    uint16_t createDocument(uint16_t client, FarPointer from);
    uint32_t documentsProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint32_t frameProcedure(uint16_t frame, uint16_t client, uint16_t message, uint16_t word, uint32_t data);
    uint32_t documentProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    bool translateDocumentKey(uint16_t client, const Message &m);

    // win16_commdlg.cpp.
    class FileDialog;
    void provideCommonDialogs();

    // win16_controls.cpp.
    void addControls();
    void drawOwnButton(uint16_t window, uint16_t context, uint16_t action);
    uint32_t buttonProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint32_t staticProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint32_t editProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint32_t listProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    uint32_t scrollBarProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data);
    void notify(uint16_t window, uint16_t code);
    void selectListItem(uint16_t window, int item, bool tell);
    int listLines(const Window &w);
    int lineHeight(const Window &w);
    void redraw(uint16_t window);
    void editKey(Window &w, uint8_t key);
    void editInsert(uint16_t window, const std::string &text);
    std::string withoutMnemonic(const std::string &text, int *underlined = nullptr) const;
    void drawLabel(Win16Gdi::DeviceContext &dc, int x, int y, const std::string &label, uint32_t color);

    static constexpr uint16_t kDesktop = 0x2000;
    static constexpr uint32_t kMessageSize = 18; // MSG's

    Win16Process &_process;
    Win16Gdi &_gdi;
    Cpu16 &_cpu;
    std::map<uint16_t, std::unique_ptr<Window>> _windows;
    std::map<std::string, std::shared_ptr<Class>> _classes; // by name in capitals
    std::map<std::string, uint16_t> _atoms;                 // by name in capitals
    uint16_t _nextAtom = 0xc000;
    std::array<uint32_t, 21> _colors{};

    std::deque<Message> _posted;
    std::deque<Input> _input;
    std::deque<Ready> _ready;
    std::vector<Timer> _timers;
    std::vector<Hook> _hooks; // the last added is called first
    uint32_t _lastHook = 0;
    std::map<uint16_t, std::vector<Placement>> _placements; // by BeginDeferWindowPos's number
    uint32_t _dialogError = 0;                              // CommDlgExtendedError's
    Message _lastMessage;                                   // that the program was given
    std::optional<uint16_t> _quit;
    bool _ending = false; // the program is; nothing more is waited for
    uint16_t _active = 0;
    uint16_t _focus = 0;
    uint16_t _capture = 0;
    uint16_t _cursor = 0;
    Point _pointer;
    std::array<uint8_t, 256> _keys{};     // as of the last message taken: 0x80 down, 1 toggled
    std::array<uint8_t, 256> _keysMade{}; // as of the last made from input
    std::array<uint8_t, 256> _keysNow{};  // as they are
    Input _lastDown;                      // the last button's, for double clicks
    uint16_t _lastDownWindow = 0;
    bool _altAlone = false; // Alt went down, and nothing since
    bool _swapped = false;  // the mouse's buttons

    std::map<uint16_t, Menu> _menus;
    uint16_t _activeAtMenu = 0;       // the active window as the menu opened
    std::vector<OpenMenu> _openMenus; // while one is chosen from
    std::map<uint16_t, std::vector<Accelerator>> _accelerators;
    std::map<uint16_t, image::Icon> _pictures; // icons and cursors
    std::map<std::string, uint16_t> _loaded;   // those, by where they came from
};

} // namespace reluva::x86
