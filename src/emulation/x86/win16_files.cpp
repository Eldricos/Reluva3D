// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Files, as KERNEL's functions and DOS's interrupt 21h give them, and the
// settings in WIN.INI.

#include "emulation/x86/win16.h"

#include "common/text.h"

#include <algorithm>
#include <fstream>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint16_t kFailed = 0xffff; // what KERNEL's functions give
constexpr const char *kProfile = "C:\\WINDOWS\\WIN.INI";

uint32_t orFailed(int64_t result) {
    return result < 0 ? 0xffffffffu : uint32_t(result);
}

std::string hexByte(uint8_t v) {
    return text::format("%02x", v);
}

// The section a line starts, or nothing.
std::optional<std::string> sectionOf(const std::string &line) {
    const std::string s = text::trim(line);
    if (s.size() < 2 || s.front() != '[' || s.find(']') == std::string::npos)
        return std::nullopt;
    return s.substr(1, s.find(']') - 1);
}

bool isKey(const std::string &line, std::string_view key) {
    const size_t equals = line.find('=');
    return equals != std::string::npos && text::equalsIgnoreCase(text::trim(line.substr(0, equals)), key);
}

} // namespace

int32_t Win16Process::readFile(int handle, FarPointer to, uint16_t size) {
    if (!_files.isOpen(handle))
        return -dos::kBadHandle;
    uint8_t *at = size ? _cpu.at(to, size) : nullptr;
    if (size && !at)
        return -dos::kAccessDenied;
    return _files.read(handle, std::span<uint8_t>(at, size));
}

int32_t Win16Process::writeFile(int handle, FarPointer from, uint16_t size) {
    if (!_files.isOpen(handle))
        return -dos::kBadHandle;
    const uint8_t *at = size ? _cpu.at(from, size) : nullptr;
    if (size && !at)
        return -dos::kAccessDenied;
    return _files.write(handle, std::span<const uint8_t>(at, size));
}

void Win16Process::provideFiles() {
    provide("KERNEL", 81, "_lclose", {2},
            [this](const Arguments &a) { return orFailed(_files.close(a.word(0))) & kFailed; });
    provide("KERNEL", 82, "_lread", {2, 4, 2},
            [this](const Arguments &a) { return orFailed(readFile(a.word(0), a.dword(1), a.word(2))) & kFailed; });
    provide("KERNEL", 83, "_lcreat", {4, 2}, [this](const Arguments &a) {
        return orFailed(_files.open(a.string(0), dos::Files::kReadWrite, true)) & kFailed;
    });
    provide("KERNEL", 84, "_llseek", {2, 4, 2},
            [this](const Arguments &a) { return orFailed(_files.seek(a.word(0), int32_t(a.dword(1)), a.word(2))); });
    provide("KERNEL", 85, "_lopen", {4, 2}, [this](const Arguments &a) {
        return orFailed(_files.open(a.string(0), a.word(1) & 3, false)) & kFailed; // the rest is for sharing
    });
    provide("KERNEL", 86, "_lwrite", {2, 4, 2},
            [this](const Arguments &a) { return orFailed(writeFile(a.word(0), a.dword(1), a.word(2))) & kFailed; });
}

// DOS. The registers are the program's, and so are the results.

bool Win16Process::dos(uint8_t number) {
    constexpr uint8_t kDos = 0x21;
    constexpr uint8_t kMultiplex = 0x2f; // for programs that may be resident: none answers
    if (number == kMultiplex)
        return true;
    if (number != kDos)
        return false;
    const auto function = uint8_t(_cpu.get16(Cpu16::AX) >> 8);
    if (!dosFunction(function))
        _cpu.abort("DOS function " + hexByte(function) + "h isn't supported");
    return true;
}

void Win16Process::dosResult(uint32_t result, int error) {
    _cpu.set16(Cpu16::AX, uint16_t(error ? uint32_t(error) : result));
    _cpu.flags = error ? _cpu.flags | Cpu16::CF : _cpu.flags & ~uint32_t(Cpu16::CF);
}

bool Win16Process::dosFunction(uint8_t function) {
    const uint16_t ax = _cpu.get16(Cpu16::AX);
    const uint16_t bx = _cpu.get16(Cpu16::BX);
    const uint16_t cx = _cpu.get16(Cpu16::CX);
    const uint16_t dx = _cpu.get16(Cpu16::DX);
    const FarPointer dsDx = farPointer(_cpu.segment(Cpu16::DS), dx);
    const auto give = [this](int64_t result) { dosResult(uint32_t(result), result < 0 ? int(-result) : 0); };
    const auto setAl = [this](uint8_t v) { _cpu.set16(Cpu16::AX, uint16_t((_cpu.get16(Cpu16::AX) & 0xff00) | v)); };
    switch (function) {
    case 0x0e: { // set the current drive, and get how many there are
        _files.setDrive(char('A' + (dx & 0xff)));
        setAl(26);
        return true;
    }
    case 0x19: // get the current drive
        setAl(uint8_t(_files.drive() - 'A'));
        return true;
    case 0x25: // set and get an interrupt's vector, which nothing calls
        _vectors[ax & 0xff] = dsDx;
        return true;
    case 0x35:
        _cpu.set16(Cpu16::BX, uint16_t(_vectors[ax & 0xff]));
        _cpu.setSegment(Cpu16::ES, uint16_t(_vectors[ax & 0xff] >> 16));
        return true;
    case 0x30: // version 5.0
        _cpu.set16(Cpu16::AX, 5);
        _cpu.set16(Cpu16::BX, 0);
        _cpu.set16(Cpu16::CX, 0);
        return true;
    case 0x36: // a drive's free space: 512 MB of 1 GB, in clusters of 32 sectors
        _cpu.set16(Cpu16::AX, 32);
        _cpu.set16(Cpu16::BX, 0x8000);
        _cpu.set16(Cpu16::CX, 512);
        _cpu.set16(Cpu16::DX, 0xffff);
        return true;
    case 0x3c:
        give(_files.open(_cpu.string(dsDx), dos::Files::kReadWrite, true));
        return true;
    case 0x3d:
        give(_files.open(_cpu.string(dsDx), ax & 3, false));
        return true;
    case 0x3e:
        give(_files.close(bx));
        return true;
    case 0x3f:
        give(readFile(bx, dsDx, cx));
        return true;
    case 0x40:
        give(writeFile(bx, dsDx, cx));
        return true;
    case 0x41: {
        give(_files.remove(_cpu.string(dsDx)));
        return true;
    }
    case 0x42: {
        const int64_t at = _files.seek(bx, int32_t(uint32_t(cx) << 16 | dx), ax & 0xff);
        give(at);
        if (at >= 0)
            _cpu.set16(Cpu16::DX, uint16_t(at >> 16));
        return true;
    }
    case 0x43: { // attributes: they can be read, and setting them does nothing
        const std::string path = fullPath(_cpu.string(dsDx));
        uint8_t attributes = dos::Files::kArchive;
        const int result = isGivenLibrary(path) ? 0 : _files.attributes(path, attributes);
        if (result == 0 && !(ax & 0xff))
            _cpu.set16(Cpu16::CX, attributes);
        give(result);
        return true;
    }
    case 0x44: { // what a handle is: a file on this drive, or for the standard ones a device
        if (ax & 0xff)
            return false;
        const bool file = _files.isOpen(bx);
        give(file || bx < dos::Files::kFirstHandle ? 0 : -dos::kBadHandle);
        _cpu.set16(Cpu16::DX, file ? uint16_t(_files.drive() - 'A') : uint16_t(0x80));
        return true;
    }
    case 0x3b: { // set the current folder
        give(setFolder(_cpu.string(dsDx)) ? 0 : -dos::kPathNotFound);
        return true;
    }
    case 0x47: { // get it, without its drive and first backslash
        const auto drive = char('A' + (dx & 0xff) - 1);
        std::string folder;
        const std::string &current = _files.folder();
        if ((!(dx & 0xff) || drive == current[0]) && current.size() > 3)
            folder = current.substr(3, current.size() - 4);
        const FarPointer to = farPointer(_cpu.segment(Cpu16::DS), _cpu.get16(Cpu16::SI));
        uint8_t *at = _cpu.at(to, uint32_t(folder.size() + 1));
        if (at) {
            std::ranges::copy(folder, at);
            at[folder.size()] = 0;
        }
        give(at ? 0 : -dos::kAccessDenied);
        return true;
    }
    case 0x4c:
        _exitCode = uint8_t(ax);
        _cpu.abort("the program ended");
        return true;
    case 0x56: {
        give(_files.rename(_cpu.string(dsDx), _cpu.string(farPointer(_cpu.segment(Cpu16::ES), _cpu.get16(Cpu16::DI)))));
        return true;
    }
    default:
        return false;
    }
}

// WIN.INI.

std::vector<std::string> Win16Process::readProfile() const {
    std::vector<std::string> lines;
    const auto host = _files.hostPath(kProfile, false);
    if (!host)
        return lines;
    std::ifstream in(*host, std::ios::binary);
    for (std::string line; std::getline(in, line);) {
        if (line.ends_with('\r'))
            line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

std::string Win16Process::profileString(std::string_view section, std::string_view key) const {
    bool inside = false;
    for (const std::string &line : readProfile()) {
        if (const auto name = sectionOf(line))
            inside = text::equalsIgnoreCase(*name, section);
        else if (inside && isKey(line, key))
            return text::trim(line.substr(line.find('=') + 1));
    }
    return "";
}

bool Win16Process::writeProfile(const std::string &section, const std::string &key, std::optional<std::string> value) {
    std::vector<std::string> lines = readProfile();
    const auto host = _files.hostPath(kProfile, true);
    if (!host)
        return false;
    const auto first = std::ranges::find_if(lines, [&](const std::string &line) {
        const auto name = sectionOf(line);
        return name && text::equalsIgnoreCase(*name, section);
    });
    if (first == lines.end()) {
        if (value) {
            lines.push_back("[" + section + "]");
            lines.push_back(key + "=" + *value);
        }
    } else {
        const auto end = std::find_if(first + 1, lines.end(), [](const std::string &l) { return bool(sectionOf(l)); });
        const auto old = std::find_if(first + 1, end, [&](const std::string &line) { return isKey(line, key); });
        if (key.empty()) // the whole section
            lines.erase(first, end);
        else if (old != end && value)
            *old = key + "=" + *value;
        else if (old != end)
            lines.erase(old);
        else if (value)
            lines.insert(first + 1, key + "=" + *value);
    }
    std::ofstream out(*host, std::ios::binary | std::ios::trunc);
    for (const std::string &line : lines)
        out << line << "\r\n";
    return bool(out);
}

void Win16Process::provideProfiles() {
    provide("KERNEL", 57, "GetProfileInt", {4, 4, 2}, [this](const Arguments &a) {
        const std::string value = profileString(a.string(0), a.string(1));
        return value.empty() ? uint32_t(a.word(2)) : uint32_t(uint16_t(std::strtol(value.c_str(), nullptr, 10)));
    });
    provide("KERNEL", 59, "WriteProfileString", {4, 4, 4}, [this](const Arguments &a) {
        std::optional<std::string> value;
        if (a.dword(1) && a.dword(2))
            value = a.string(2);
        return writeProfile(a.string(0), a.string(1), value) ? 1u : 0u;
    });
}

} // namespace reluva::x86
