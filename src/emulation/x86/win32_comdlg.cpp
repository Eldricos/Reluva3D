// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// comdlg32's Open and Save dialogs, as Microsoft documents OPENFILENAME:
// the files the dialog would list, its filter's, put to the host
// (Win32Process::fileDialog), whose answer is written back as Windows
// would. Hooks and templates aren't run; neither is a dialog of Windows'.

#include "emulation/x86/win32.h"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace reluva::x86 {

namespace {

// OPENFILENAMEA, as Windows 95 has it (76 bytes; later Windows' is longer).
constexpr uint32_t kStructSize = 76;
constexpr uint32_t kFilter = 12;
constexpr uint32_t kFilterIndex = 24;
constexpr uint32_t kFile = 28;
constexpr uint32_t kMaxFile = 32;
constexpr uint32_t kFileTitle = 36;
constexpr uint32_t kMaxFileTitle = 40;
constexpr uint32_t kInitialDir = 44;
constexpr uint32_t kTitle = 48;
constexpr uint32_t kFileOffset = 56;
constexpr uint32_t kFileExtension = 58;
constexpr uint32_t kDefaultExtension = 60;
constexpr uint32_t kBufferTooSmall = 0x3003; // FNERR_BUFFERTOOSMALL

// The filter's patterns for the type chosen (nFilterIndex, from 1; the
// first for 0): "Cities\0*.sc2;*.cty\0...\0\0" gives *.sc2 and *.cty.
std::vector<std::string> patternsOf(Cpu &c, uint32_t filter, uint32_t index) {
    std::vector<std::string> pairs;
    for (uint32_t at = filter; filter && c.valid(at, 1) && c.read8(at) && pairs.size() < 64;) {
        pairs.push_back(c.string(at));
        at += uint32_t(pairs.back().size()) + 1;
    }
    const size_t which = 2 * (index ? size_t(index) - 1 : 0) + 1;
    if (which >= pairs.size())
        return {"*.*"};
    std::vector<std::string> patterns;
    const std::string &list = pairs[which];
    for (size_t at = 0; at <= list.size();) {
        size_t end = list.find(';', at);
        if (end == std::string::npos)
            end = list.size();
        if (end > at)
            patterns.push_back(list.substr(at, end - at));
        at = end + 1;
    }
    return patterns;
}

} // namespace

void Win32Process::addFileDialogStandIns() {
    auto dialog = std::make_shared<uint32_t>(0); // CommDlgExtendedError's
    const auto answer = [this, dialog](Cpu &c, bool save) -> uint32_t {
        *dialog = 0;
        const uint32_t o = c.arg(0);
        if (!o || !c.valid(o, kStructSize) || c.read32(o) < kStructSize)
            return 0;
        const uint32_t file = c.read32(o + kFile);
        const uint32_t capacity = c.read32(o + kMaxFile);
        if (!file || !capacity || !c.valid(file, capacity))
            return 0;
        FileDialog d;
        d.save = save;
        if (const uint32_t title = c.read32(o + kTitle))
            d.title = c.string(title);
        // It opens in lpstrInitialDir, else where the name it's given is,
        // else the current folder.
        std::string start = c.string(file, capacity);
        std::string folder;
        if (const size_t slash = start.find_last_of("\\/"); slash != std::string::npos) {
            folder = start.substr(0, slash + 1);
            start.erase(0, slash + 1);
        } else if (const uint32_t initial = c.read32(o + kInitialDir)) {
            folder = c.string(initial);
        }
        d.folder = fullPath(folder.empty() ? "." : folder);
        if (d.folder.empty() || d.folder.back() != '\\')
            d.folder += '\\';
        // A name with wildcards is what the dialog lists, in place of the
        // filter's (Streets of SimCity's filter is cut short, 0x4a8dba).
        std::vector<std::string> patterns;
        if (start.find_first_of("*?") != std::string::npos)
            patterns.push_back(start);
        else
            d.name = start;
        if (patterns.empty())
            patterns = patternsOf(c, c.read32(o + kFilter), c.read32(o + kFilterIndex));
        if (const auto host = mapPath ? mapPath(d.folder, false) : std::nullopt) {
            std::error_code ec;
            for (std::filesystem::directory_iterator it(*host, ec), end; !ec && it != end; it.increment(ec)) {
                std::error_code typeError;
                if (!it->is_regular_file(typeError))
                    continue;
                const std::string name = it->path().filename().string();
                if (std::any_of(patterns.begin(), patterns.end(),
                                [&](const std::string &p) { return windowsWildcard(p, name); }))
                    d.files.push_back(name);
            }
        }
        std::sort(d.files.begin(), d.files.end());
        const std::optional<std::string> chosen = fileDialog ? fileDialog(d) : std::nullopt;
        if (!chosen || chosen->empty())
            return 0; // Cancel: CommDlgExtendedError 0
        std::string path = chosen->find(':') != std::string::npos ? *chosen : d.folder + *chosen;
        const size_t nameAt = path.find_last_of('\\') + 1;
        // A name without an extension gets lpstrDefExt's.
        if (const uint32_t extension = c.read32(o + kDefaultExtension);
            extension && path.find('.', nameAt) == std::string::npos)
            if (const std::string e = c.string(extension); !e.empty())
                path += "." + e;
        if (path.size() + 1 > capacity) {
            c.write16(file, uint16_t(path.size() + 1)); // as Windows: the size wanted
            *dialog = kBufferTooSmall;
            return 0;
        }
        c.writeString(file, path, capacity);
        const size_t dot = path.find('.', nameAt);
        c.write16(o + kFileOffset, uint16_t(nameAt));
        c.write16(o + kFileExtension, uint16_t(dot == std::string::npos ? path.size() : dot + 1));
        // With nMaxFileTitle 0 the title is written all the same: Streets
        // of SimCity's dialog gives 0 for its buffer (0x5137f2) and hands
        // the title to players joining (0x4a8e46), so Windows 95's must
        // have written it (inferred).
        if (const uint32_t title = c.read32(o + kFileTitle)) {
            const std::string name = path.substr(nameAt);
            const uint32_t room = c.read32(o + kMaxFileTitle);
            c.writeString(title, name, room ? room : uint32_t(name.size() + 1));
        }
        return 1;
    };
    stdcall("comdlg32.dll", "GetOpenFileNameA", 1, [answer](Cpu &c) { return answer(c, false); });
    stdcall("comdlg32.dll", "GetSaveFileNameA", 1, [answer](Cpu &c) { return answer(c, true); });
    stdcall("comdlg32.dll", "CommDlgExtendedError", 0, [dialog](Cpu &) { return *dialog; });
}

} // namespace reluva::x86
