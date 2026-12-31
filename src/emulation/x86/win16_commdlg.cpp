// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// COMMDLG: the windows that ask for a file.

#include "emulation/x86/win16_block.h"

#include "common/text.h"

#include <algorithm>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr const char *kModule = "COMMDLG";

// Where an OPENFILENAME has its fields.
enum Field : uint32_t {
    kOwner = 4,
    kInstance = 6,
    kFilter = 8, // names and patterns by turns
    kFilterIndex = 20,
    kFile = 24,
    kFileRoom = 28,
    kFileTitle = 32,
    kFileTitleRoom = 36,
    kFolder = 40,
    kTitle = 44,
    kFlags = 48,
    kNameOffset = 52,
    kExtensionOffset = 54,
    kDefaultExtension = 56,
    kHook = 64,
};
constexpr uint32_t kRequestSize = 72;

enum Flag : uint32_t {
    kReadOnly = 0x1,
    kAskToReplace = 0x2,
    kKeepFolder = 0x8,
    kShowHelp = 0x10,
    kHasHook = 0x20,
    kUnsupported = 0x22c0, // templates of the program's own, many files at once, and asking to make one
    kOtherExtension = 0x400,
    kHasToExist = 0x1000,
};

constexpr uint32_t kWrongSize = 1; // CommDlgExtendedError's
constexpr uint32_t kNoRoom = 0x3003;

// The controls, by the numbers programs know them by.
constexpr uint16_t kIdOk = 1;
constexpr uint16_t kIdCancel = 2;
constexpr uint16_t kIdHelp = 0x40e;
constexpr uint16_t kIdFolder = 0x440;
constexpr uint16_t kIdFiles = 0x460;
constexpr uint16_t kIdFolders = 0x461;
constexpr uint16_t kIdTypes = 0x470;
constexpr uint16_t kIdName = 0x480;

constexpr uint16_t kListAdd = kUser + 1;
constexpr uint16_t kListClear = kUser + 5;
constexpr uint16_t kListSelect = kUser + 7;
constexpr uint16_t kSelected = 1; // what lists tell
constexpr uint16_t kDoubleClicked = 2;

// Up to 8 characters, and up to 3 after a dot.
bool isDosName(std::string_view name) {
    constexpr std::string_view kNotAllowed = " \"/\\[]:|<>+=;,*?";
    const size_t dot = name.find('.');
    const std::string_view extension = dot == std::string_view::npos ? "" : name.substr(dot + 1);
    return !name.empty() && std::min(dot, name.size()) - 1 < 8 && extension.size() <= 3 &&
           extension.find('.') == std::string_view::npos && name.find_first_of(kNotAllowed) == std::string_view::npos;
}

// Where a path's name starts.
size_t nameIn(std::string_view path) {
    return path.find_last_of("\\/:") + 1;
}

} // namespace

// GetOpenFileName's window, or GetSaveFileName's.
class Win16User::FileDialog {
public:
    FileDialog(Win16User &user, FarPointer request, bool isSaving)
        : _user(user), _process(user._process), _cpu(user._cpu), _request(request), _isSaving(isSaving) {}

    // Whether the player chose one.
    bool run();

private:
    std::string text(uint32_t field) const {
        const FarPointer at = _cpu.read32(_request + field);
        return at ? _cpu.string(at) : std::string();
    }
    uint32_t flags() const { return _cpu.read32(_request + kFlags); }

    std::vector<uint8_t> layOut() const;
    void readFilters();
    void fill();
    void list(uint16_t id, const std::vector<std::string> &items);
    std::string selected(uint16_t id) const;
    bool open(const std::string &folder);
    void command(uint16_t id, uint16_t code);
    void accept(const std::string &path);
    bool allows(const std::string &name);
    bool write(const std::string &name);
    void end(bool chosen);
    uint16_t ask(const std::string &name, const char *text, uint16_t type);
    void setName(const std::string &name);
    void selectName();

    Win16User &_user;
    Win16Process &_process;
    Cpu16 &_cpu;
    FarPointer _request;
    bool _isSaving;
    uint16_t _window = 0;
    std::string _title;
    std::vector<std::pair<std::string, std::string>> _filters;
    std::string _pattern;
};

// As a program's own dialog is laid out in its resources.
std::vector<uint8_t> Win16User::FileDialog::layOut() const {
    enum Class : uint8_t { kButton = 0x80, kEdit, kStatic, kList };
    constexpr uint32_t kShown = kChild | kVisible;
    constexpr uint32_t kTabStop = kMaximizeBox;                                    // the same bit, for controls
    constexpr uint32_t kListStyle = kShown | kTabStop | kBorder | kVScrollBar | 1; // it tells what's selected
    std::vector<uint8_t> out;
    const auto words = [&](std::initializer_list<uint32_t> values) {
        for (const uint32_t v : values) {
            out.push_back(uint8_t(v));
            out.push_back(uint8_t(v >> 8));
        }
    };
    const auto string = [&](const std::string &s) { out.insert(out.end(), s.c_str(), s.c_str() + s.size() + 1); };
    uint8_t count = 0;
    const auto control = [&](Class type, uint16_t id, uint32_t style, Rect at, const char *label) {
        words(
            {uint32_t(at.left), uint32_t(at.top), uint32_t(at.width()), uint32_t(at.height()), id, style, style >> 16});
        out.push_back(type);
        string(label);
        out.push_back(0); // no data of its own
        ++count;
    };
    constexpr uint32_t kStyle = kPopup | kCaption | kSystemMenu | 0x80; // with a dialog's frame
    words({kStyle, kStyle >> 16});
    out.push_back(0);
    words({20, 16, 264, 146});
    words({0}); // neither a menu nor a class
    string(_title);
    control(kStatic, 0xffff, kShown, {6, 6, 96, 16}, "File &Name:");
    control(kEdit, kIdName, kShown | kTabStop | kBorder, {6, 16, 98, 29}, "");
    control(kList, kIdFiles, kListStyle, {6, 32, 98, 108}, "");
    control(kStatic, 0xffff, kShown, {106, 6, 198, 16}, "&Directories:");
    control(kList, kIdFolders, kListStyle, {106, 32, 198, 108}, "");
    control(kStatic, kIdFolder, kShown | 0x80, {106, 18, 198, 28}, ""); // its '&'s are letters
    control(kStatic, 0xffff, kShown, {6, 112, 198, 122}, "List Files of &Type:");
    control(kList, kIdTypes, kListStyle, {6, 122, 198, 140}, "");
    control(kButton, kIdOk, kShown | kTabStop | 1, {206, 6, 256, 20}, "OK");
    control(kButton, kIdCancel, kShown | kTabStop, {206, 24, 256, 38}, "Cancel");
    if (flags() & kShowHelp)
        control(kButton, kIdHelp, kShown | kTabStop, {206, 46, 256, 60}, "&Help");
    out[4] = count;
    return out;
}

void Win16User::FileDialog::readFilters() {
    FarPointer at = _cpu.read32(_request + kFilter);
    const auto next = [&] {
        const std::string s = _cpu.string(at);
        at += uint32_t(s.size() + 1);
        return s;
    };
    while (at && _cpu.read8(at)) {
        const std::string name = next();
        _filters.emplace_back(name, next());
    }
}

void Win16User::FileDialog::list(uint16_t id, const std::vector<std::string> &items) {
    const uint16_t box = _user.dialogItem(_window, id);
    _user.send(box, kListClear, 0, 0);
    for (const std::string &item : items) {
        Block block(_process, uint32_t(item.size() + 1));
        copyString(_cpu, block.at(), uint32_t(item.size() + 1), item);
        _user.send(box, kListAdd, 0, block.at());
    }
}

void Win16User::FileDialog::setName(const std::string &name) {
    _user.setWindowText(_user.dialogItem(_window, kIdName), name);
    selectName();
}

// So that what's typed takes its place.
void Win16User::FileDialog::selectName() {
    _user.send(_user.dialogItem(_window, kIdName), kEditSelect, 0, wordPair(0, kSelectAll));
}

uint16_t Win16User::FileDialog::ask(const std::string &name, const char *text, uint16_t type) {
    const uint16_t answer = _user.messageBox(_window, name + '\n' + text, _title, type);
    _user.setFocus(_user.dialogItem(_window, kIdName));
    selectName();
    return answer;
}

// The current folder's files that match, and the folders in it.
void Win16User::FileDialog::fill() {
    const std::string folder = _process.fullPath(".");
    const std::string inside = folder.ends_with('\\') ? folder : folder + '\\';
    std::vector<std::string> files;
    for (const std::string &pattern : text::split(_pattern, ';'))
        for (const Win16Process::Listed &listed : _process.list(inside + text::trim(pattern)))
            if (!listed.isFolder)
                files.push_back(text::toLower(listed.name));
    std::ranges::stable_sort(files);
    files.erase(std::unique(files.begin(), files.end()), files.end());
    std::vector<std::string> folders;
    if (inside != folder)
        folders.emplace_back("[..]");
    for (const Win16Process::Listed &listed : _process.list(inside + "*.*"))
        if (listed.isFolder)
            folders.push_back('[' + text::toLower(listed.name) + ']');
    list(kIdFiles, files);
    list(kIdFolders, folders);
    _user.setWindowText(_user.dialogItem(_window, kIdFolder), text::toLower(folder));
}

std::string Win16User::FileDialog::selected(uint16_t id) const {
    const Window *box = _user.find(_user.dialogItem(_window, id));
    const int item = box && box->control ? box->control->selected : -1;
    return item >= 0 ? box->control->items[size_t(item)] : std::string();
}

bool Win16User::FileDialog::open(const std::string &folder) {
    const std::string drive = _process.fullPath(".").substr(0, 2);
    if (!_process.fullPath(folder).starts_with(drive) || !_process.setFolder(folder))
        return false;
    fill();
    return true;
}

void Win16User::FileDialog::command(uint16_t id, uint16_t code) {
    const std::string folder = selected(kIdFolders);
    switch (id) {
    case kIdOk:
        if (_user._focus == _user.dialogItem(_window, kIdFolders) && !folder.empty())
            open(folder.substr(1, folder.size() - 2));
        else
            accept(text::trim(_user.windowText(_user.dialogItem(_window, kIdName))));
        break;
    case kIdCancel:
        end(false);
        break;
    case kIdHelp: // for the owner, by a message that has a name
        _user.send(_cpu.read16(_request + kOwner), _user.atomOf("commdlg_help"), _window, _request);
        break;
    case kIdFiles:
        if (code == kSelected && !selected(kIdFiles).empty())
            setName(selected(kIdFiles));
        else if (code == kDoubleClicked)
            accept(selected(kIdFiles));
        break;
    case kIdFolders:
        if (code == kDoubleClicked && !folder.empty())
            open(folder.substr(1, folder.size() - 2));
        break;
    case kIdTypes:
        if (code == kSelected) {
            const Window *types = _user.find(_user.dialogItem(_window, kIdTypes));
            const int chosen = types->control->selected;
            _cpu.write32(_request + kFilterIndex, uint32_t(chosen + 1));
            _pattern = _filters[size_t(chosen)].second;
            setName(text::toLower(_pattern));
            fill();
        }
        break;
    default:
        break;
    }
}

// What the player typed: a pattern, a folder to go to, or a file.
void Win16User::FileDialog::accept(const std::string &path) {
    if (path.empty())
        return;
    if (open(path)) {
        setName(text::toLower(_pattern));
        return;
    }
    const size_t start = nameIn(path);
    std::string name = path.substr(start);
    std::string folder = path.substr(0, start);
    if (folder.size() > 1 && folder.back() != ':' && folder[folder.size() - 2] != ':')
        folder.pop_back();
    const bool isPattern = name.find_first_of("*?") != std::string::npos;
    if (!isPattern && !isDosName(name)) {
        ask(name, "This isn't a valid file name.", 0);
        return;
    }
    if (!folder.empty() && !open(folder)) {
        ask(folder, "This directory can't be found.", 0);
        return;
    }
    if (isPattern) {
        _pattern = name;
        fill();
        return;
    }
    if (const std::string extension = text(kDefaultExtension);
        !extension.empty() && name.find('.') == std::string::npos)
        name += '.' + extension.substr(0, 3);
    if (allows(name) && write(name))
        end(true);
}

bool Win16User::FileDialog::allows(const std::string &name) {
    const std::vector<Win16Process::Listed> found = _process.list(name);
    const bool isThere = !found.empty() && !found[0].isFolder;
    if (!_isSaving && flags() & kHasToExist && !isThere) {
        ask(name, "This file can't be found.", 0);
        return false;
    }
    constexpr uint16_t kAskYesNo = 4;
    constexpr uint16_t kYes = 6;
    return !_isSaving || !(flags() & kAskToReplace) || !isThere ||
           ask(name, "This file already exists. Replace it?", kAskYesNo) == kYes;
}

// Puts it in the program's structure, and asks the program's function about
// it. False if that says no.
bool Win16User::FileDialog::write(const std::string &name) {
    const std::string folder = text::toLower(_process.fullPath("."));
    const std::string path = (folder.ends_with('\\') ? folder : folder + '\\') + name;
    const FarPointer file = _cpu.read32(_request + kFile);
    if (path.size() >= _cpu.read32(_request + kFileRoom)) {
        _cpu.write16(file, uint16_t(path.size() + 1));
        _user._dialogError = kNoRoom;
        end(false);
        return false;
    }
    copyString(_cpu, file, _cpu.read32(_request + kFileRoom), path);
    if (const FarPointer title = _cpu.read32(_request + kFileTitle))
        copyString(_cpu, title, _cpu.read32(_request + kFileTitleRoom), name);
    const size_t dot = path.find('.', path.size() - name.size());
    const std::string extension = dot == std::string::npos ? "" : path.substr(dot + 1);
    _cpu.write16(_request + kNameOffset, uint16_t(path.size() - name.size()));
    _cpu.write16(_request + kExtensionOffset, uint16_t(dot == std::string::npos ? 0 : dot + 1));
    const bool isOther = !text::equalsIgnoreCase(extension, text(kDefaultExtension));
    const uint32_t others = flags() & ~uint32_t(kReadOnly | kOtherExtension);
    _cpu.write32(_request + kFlags, isOther ? others | kOtherExtension : others);
    if (!(flags() & kHasHook))
        return true;
    return !uint16_t(_user.callProcedure(
        _cpu.read32(_request + kHook), _cpu.read16(_request + kInstance),
        {_window, _user.atomOf("commdlg_FileNameOK"), 0, uint16_t(_request >> 16), uint16_t(_request)}));
}

void Win16User::FileDialog::end(bool chosen) {
    if (const Window *w = _user.find(_window)) {
        w->dialog->result = chosen;
        w->dialog->ended = true;
    }
}

bool Win16User::FileDialog::run() {
    _user._dialogError = 0;
    if (_cpu.read32(_request) != kRequestSize) {
        _user._dialogError = kWrongSize;
        return false;
    }
    if (flags() & kUnsupported) {
        _cpu.abort("A file window with a layout of the program's own, for many files or that makes them isn't "
                   "supported");
        return false;
    }
    readFilters();
    const uint32_t index = _cpu.read32(_request + kFilterIndex);
    const size_t type = index && index <= _filters.size() ? index - 1 : 0;
    _pattern = _filters.empty() ? "*.*" : _filters[type].second;
    _title = text(kTitle).empty() ? (_isSaving ? "Save As" : "Open") : text(kTitle);
    const std::string before = _process.fullPath(".");
    if (const std::string folder = text(kFolder); !folder.empty())
        _process.setFolder(folder);
    std::string name = text(kFile);
    if (const size_t start = nameIn(name)) {
        _process.setFolder(name.substr(0, std::max<size_t>(start - 1, 1)));
        name.erase(0, start);
    }
    if (name.find_first_of("*?") != std::string::npos)
        _pattern = name;

    const uint16_t owner = _cpu.read16(_request + kOwner);
    const FarPointer hook = flags() & kHasHook ? _cpu.read32(_request + kHook) : 0;
    const auto prepare = [&](uint16_t window) {
        _window = window;
        std::vector<std::string> types;
        for (const auto &[label, pattern] : _filters)
            types.push_back(label);
        list(kIdTypes, types);
        _user.send(_user.dialogItem(window, kIdTypes), kListSelect, uint16_t(type), 0);
        setName(name.empty() ? text::toLower(_pattern) : name);
        fill();
        _user.find(window)->lastFocus = _user.dialogItem(window, kIdName);
        _user.find(window)->dialog->command = [this](uint16_t id, uint16_t code) { command(id, code); };
    };
    const uint16_t window =
        _user.createDialog(_cpu.read16(_request + kInstance), layOut(), owner, hook, _request, true, prepare);
    const bool chosen = window && _user.dialogLoop(window, owner);
    if (flags() & kKeepFolder)
        _process.setFolder(before);
    return chosen;
}

void Win16User::provideCommonDialogs() {
    _process.provide(kModule, 1, "GetOpenFileName", {4},
                     [this](const Arguments &a) -> uint32_t { return FileDialog(*this, a.dword(0), false).run(); });
    _process.provide(kModule, 2, "GetSaveFileName", {4},
                     [this](const Arguments &a) -> uint32_t { return FileDialog(*this, a.dword(0), true).run(); });
    _process.provide(kModule, 26, "CommDlgExtendedError", {}, [this](const Arguments &) { return _dialogError; });
    // 0, or how much room there has to be; below 0 for what isn't a file's path.
    _process.provide(kModule, 27, "GetFileTitle", {4, 4, 2}, [this](const Arguments &a) -> uint32_t {
        const std::string path = a.string(0);
        const std::string title = path.substr(nameIn(path));
        if (title.empty() || title.find_first_of("*[]") != std::string::npos)
            return uint16_t(-1);
        if (title.size() >= a.word(2))
            return uint32_t(title.size() + 1);
        copyString(_cpu, a.dword(1), a.word(2), title);
        return 0;
    });
}

} // namespace reluva::x86
