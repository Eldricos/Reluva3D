// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// COMDLG32's Open and Save As dialogs, as Microsoft documents their
// OPENFILENAMEA: the engine is asked for the file (Win32Process::chooseFile),
// and the program told of it. A program's own additions to the dialog, its
// hook and template, aren't run.

#include "emulation/x86/win32.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace reluva::x86 {

namespace {

constexpr uint32_t kStructureSize = 0x01;       // CDERR_STRUCTSIZE
constexpr uint32_t kBufferTooSmall = 0x3003;    // FNERR_BUFFERTOOSMALL
constexpr uint32_t kNoChangeDirectory = 0x0008; // OFN_NOCHANGEDIR

// OPENFILENAMEA's fields, by offset, and its size on Windows 95 to NT 4.
constexpr uint32_t kFilter = 12;
constexpr uint32_t kFilterIndex = 24;
constexpr uint32_t kFile = 28;
constexpr uint32_t kFileRoom = 32;
constexpr uint32_t kFileTitle = 36;
constexpr uint32_t kFileTitleRoom = 40;
constexpr uint32_t kFolder = 44;
constexpr uint32_t kTitle = 48;
constexpr uint32_t kFlags = 52;
constexpr uint32_t kNameOffset = 56;      // 16 bits
constexpr uint32_t kExtensionOffset = 58; // 16 bits
constexpr uint32_t kDefaultExtension = 60;
constexpr uint32_t kSize = 76;

} // namespace

void Win32Process::addXpFileDialogCalls() {
    const char *d = "COMDLG32.dll";
    auto error = std::make_shared<uint32_t>(0);
    const auto ask = [this, error](Cpu &c, bool save) {
        *error = 0;
        const uint32_t at = c.arg(0);
        if (!c.valid(at, kSize) || c.read32(at) < kSize) {
            *error = kStructureSize;
            return 0u;
        }
        const auto textAt = [&](uint32_t field) {
            const uint32_t address = c.read32(at + field);
            return address ? c.string(address) : std::string();
        };
        FileDialog dialog;
        dialog.save = save;
        dialog.title = textAt(kTitle);
        dialog.folder = textAt(kFolder);
        dialog.file = textAt(kFile);
        dialog.extension = textAt(kDefaultExtension);
        dialog.filter = c.read32(at + kFilterIndex);
        // Pairs of text, an empty one after the last.
        for (uint32_t p = c.read32(at + kFilter); p && c.valid(p, 1) && c.read8(p);) {
            const std::string name = c.string(p);
            p += uint32_t(name.size() + 1);
            const std::string patterns = c.string(p);
            p += uint32_t(patterns.size() + 1);
            dialog.filters.emplace_back(name, patterns);
        }
        const std::optional<std::string> chosen = chooseFile ? chooseFile(dialog) : std::nullopt;
        if (!chosen || chosen->empty())
            return 0u;
        std::string path = fullPath(*chosen);
        const size_t name = path.find_last_of('\\') + 1;
        size_t dot = path.find('.', name) == std::string::npos ? std::string::npos : path.find_last_of('.');
        if (dot == std::string::npos && !dialog.extension.empty()) {
            dot = path.size();
            path += "." + dialog.extension;
        }
        const uint32_t file = c.read32(at + kFile);
        const uint32_t room = c.read32(at + kFileRoom);
        if (file && (path.size() >= room || !c.valid(file, room))) {
            // The room it needs goes in the buffer's first two bytes.
            if (room >= 2 && c.valid(file, 2))
                c.write16(file, uint16_t(path.size() + 1));
            *error = kBufferTooSmall;
            return 0u;
        }
        if (file)
            c.writeString(file, path, room);
        if (const uint32_t title = c.read32(at + kFileTitle), size = c.read32(at + kFileTitleRoom); title && size)
            c.writeString(title, path.substr(name), size);
        c.write16(at + kNameOffset, uint16_t(name));
        c.write16(at + kExtensionOffset, uint16_t(dot == std::string::npos ? 0 : dot + 1));
        if (!(c.read32(at + kFlags) & kNoChangeDirectory))
            setCurrentFolder(path.substr(0, name));
        return 1u;
    };
    addMissing(d, "GetOpenFileNameA", 1, [ask](Cpu &c) { return ask(c, false); });
    addMissing(d, "GetSaveFileNameA", 1, [ask](Cpu &c) { return ask(c, true); });
    addMissing(d, "CommDlgExtendedError", 0, [error](Cpu &) { return *error; });
}

} // namespace reluva::x86
