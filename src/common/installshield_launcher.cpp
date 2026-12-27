// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Laid out as Star Trek: Legacy's patches have it, worked out from their
// files: see docs/common/installshield-launcher.md.

#include "common/installshield_launcher.h"

#include "common/bytes.h"
#include "common/fs.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <system_error>

namespace reluva {

namespace {

constexpr char kMagic[] = "InstallShield";
constexpr size_t kHeaderSize = 0x2e;
constexpr size_t kNameSize = 260;
constexpr size_t kEntrySize = 0x138; // the name, flags, a 0, the size and 40 bytes of 0
constexpr uint32_t kObscured = 6;
// The obscuring's key runs over the name, mixed with these four bytes in
// turn, and starts again every 1,024 bytes of the file.
constexpr std::array<uint8_t, 4> kMix = {0xec, 0xca, 0x79, 0xf8};
constexpr size_t kKeyRun = 1024;
// The headers read to find the sections' end: a PE's are in its first 4 KiB.
constexpr size_t kPeHeaders = 4096;

Error readAt(std::ifstream &in, uint64_t at, uint8_t *out, size_t n) {
    in.clear();
    in.seekg(std::streamoff(at));
    if (!in.read(reinterpret_cast<char *>(out), std::streamsize(n)))
        return Error::fail("The launcher is cut short");
    return Error::success();
}

// Where the program's sections end in the file: its carried files are after.
Error programEnd(std::ifstream &in, uint64_t size, uint64_t &end) {
    std::vector<uint8_t> h(size_t(std::min<uint64_t>(size, kPeHeaders)));
    if (Error e = readAt(in, 0, h.data(), h.size()))
        return e;
    if (h.size() < 0x40 || h[0] != 'M' || h[1] != 'Z')
        return Error::fail("Not a Windows program");
    const uint32_t pe = readLE32(h.data() + 0x3c);
    if (pe > h.size() - 24 || std::memcmp(h.data() + pe, "PE\0\0", 4) != 0)
        return Error::fail("Not a Windows program");
    const uint16_t sections = readLE16(h.data() + pe + 6);
    const size_t table = size_t(pe) + 24 + readLE16(h.data() + pe + 20);
    if (table + size_t(sections) * 40 > h.size())
        return Error::fail("Not a Windows program Reluva reads");
    end = 0;
    for (size_t s = 0; s < sections; ++s) {
        const uint8_t *section = h.data() + table + s * 40;
        end = std::max(end, uint64_t(readLE32(section + 20)) + readLE32(section + 16));
    }
    return Error::success();
}

// Undoes the obscuring of a file's bytes, `data` from its start: each
// byte's halves swapped, then XORed with the key.
void reveal(std::string_view name, uint8_t *data, size_t size) {
    std::vector<uint8_t> key(name.size());
    for (size_t k = 0; k < key.size(); ++k)
        key[k] = uint8_t(uint8_t(name[k]) ^ kMix[k % kMix.size()]);
    for (size_t i = 0; i < size; ++i) {
        const auto swapped = uint8_t(data[i] << 4 | data[i] >> 4);
        data[i] = swapped ^ key[(i % kKeyRun) % key.size()];
    }
}

} // namespace

long InstallShieldLauncher::find(std::string_view name) const {
    const std::string want = fs::toLower(std::string(name));
    for (size_t i = 0; i < files.size(); ++i)
        if (fs::toLower(files[i].name) == want)
            return long(i);
    return -1;
}

Error readInstallShieldLauncher(const std::filesystem::path &exe, InstallShieldLauncher &out) {
    out = InstallShieldLauncher{exe, {}};
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(exe, ec);
    std::ifstream in(exe, std::ios::binary);
    if (ec || !in)
        return Error::fail("Couldn't read " + exe.string());
    uint64_t at = 0;
    if (Error e = programEnd(in, size, at))
        return e;
    std::array<uint8_t, kHeaderSize> header{};
    if (at > size || size - at < kHeaderSize)
        return Error::fail("Not an InstallShield launcher");
    if (Error e = readAt(in, at, header.data(), header.size()))
        return e;
    if (std::memcmp(header.data(), kMagic, sizeof kMagic) != 0)
        return Error::fail("Not an InstallShield launcher");
    const uint16_t count = readLE16(header.data() + 0x0e);
    at += kHeaderSize;
    for (uint16_t i = 0; i < count; ++i) {
        std::array<uint8_t, kEntrySize> entry{};
        if (size - at < kEntrySize)
            return Error::fail("The launcher's list of files is cut short");
        if (Error e = readAt(in, at, entry.data(), entry.size()))
            return e;
        InstallShieldLauncherFile f;
        const auto *name = reinterpret_cast<const char *>(entry.data());
        f.name.assign(name, strnlen(name, kNameSize));
        f.flags = readLE32(entry.data() + kNameSize);
        f.size = readLE32(entry.data() + kNameSize + 8);
        f.offset = at + kEntrySize;
        if (f.name.empty() || f.name.size() == kNameSize || size - f.offset < f.size)
            return Error::fail("The launcher's list of files is damaged");
        at = f.offset + f.size;
        out.files.push_back(std::move(f));
    }
    return Error::success();
}

Error extractInstallShieldLauncherFile(const InstallShieldLauncher &launcher, size_t index, std::vector<uint8_t> &out) {
    out.clear();
    if (index >= launcher.files.size())
        return Error::fail("No such file in the launcher");
    const InstallShieldLauncherFile &f = launcher.files[index];
    if (f.flags != kObscured)
        return Error::fail("The launcher's " + f.name + " is stored in a way Reluva doesn't read");
    std::ifstream in(launcher.path, std::ios::binary);
    out.resize(f.size);
    if (!in || readAt(in, f.offset, out.data(), out.size())) {
        out.clear();
        return Error::fail("Couldn't read the launcher's " + f.name);
    }
    reveal(f.name, out.data(), out.size());
    return Error::success();
}

} // namespace reluva
