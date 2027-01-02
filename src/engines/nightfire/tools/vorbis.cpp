// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's James Bond 007: Nightfire command that measures how the
// music decoded natively (nightfire::VorbisFile's decoder, stb_vorbis)
// differs from the game's own vorbisfile.dll's, run in the emulator, on
// the install's music files (docs/engines/nightfire/KNOWN_DIFFERENCES.md).

#include "audio/compressed.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using x86::Cpu;

// What a decoder gave: the stream's channels, rate and length as it says
// them, and its 16-bit samples, interleaved.
struct Decoded {
    int channels = 0;
    int rate = 0;
    int64_t total = 0; // frames, by the stream's own count
    std::vector<int16_t> samples;
    double seconds = 0; // the wall clock's, decoding
    std::string error;
};

uint32_t dllExport(const x86::Win32Process::Module &m, const char *name) {
    return m.exportAddress(name);
}

// The game's vorbisfile.dll, with the vorbis.dll and ogg.dll it imports,
// in an emulator of its own, reading `file` through callbacks of ours.
Decoded emulated(const std::filesystem::path &install, const std::vector<uint8_t> &file) {
    Decoded d;
    const auto start = std::chrono::steady_clock::now();
    Cpu cpu(64u << 20);
    x86::Win32Process process(cpu);
    process.useHostThreads(); // the stand-ins the DLLs' C runtime asks for: TLS, critical sections
    x86::addMsvcrt(process);
    const x86::Win32Process::Module *vorbisfile = nullptr;
    for (const char *name : {"ogg.dll", "vorbis.dll", "vorbisfile.dll"}) {
        std::vector<uint8_t> bytes;
        const auto path = fs::findFile(install, name);
        const x86::Win32Process::Module *m = nullptr;
        if (!path || !readFile(*path, bytes)) {
            d.error = std::string("no ") + name;
            return d;
        }
        Error e = process.load(name, bytes, m);
        if (!e && m)
            e = process.attach(*m);
        if (e || !m) {
            d.error = std::string("can't load ") + name + ": " + e.message;
            return d;
        }
        vorbisfile = m;
    }
    size_t at = 0;
    // read_func(ptr, size, nmemb, datasource): items read.
    const uint32_t read = cpu.addNative("read", [&](Cpu &c) {
        const uint32_t size = c.arg(1);
        const uint64_t want = uint64_t(size) * c.arg(2);
        const auto n = size_t(std::min<uint64_t>(want, file.size() - at));
        if (size && n && c.valid(c.arg(0), n)) {
            std::copy_n(file.begin() + std::ptrdiff_t(at), n, c.toWrite(c.arg(0), uint32_t(n)));
            at += n;
        }
        c.reg[Cpu::EAX] = size ? uint32_t(n / size) : 0;
        return 0u;
    });
    // seek_func(datasource, offset (64 bits), whence): 0, or -1.
    const uint32_t seek = cpu.addNative("seek", [&](Cpu &c) {
        const auto offset = int64_t(uint64_t(c.arg(1)) | uint64_t(c.arg(2)) << 32);
        const int64_t from = c.arg(3) == 1 ? int64_t(at) : c.arg(3) == 2 ? int64_t(file.size()) : 0;
        const int64_t to = from + offset;
        const bool fits = to >= 0 && to <= int64_t(file.size());
        if (fits)
            at = size_t(to);
        c.reg[Cpu::EAX] = fits ? 0 : 0xffffffffu;
        return 0u;
    });
    const uint32_t close = cpu.addNative("close", [](Cpu &c) {
        c.reg[Cpu::EAX] = 0;
        return 0u;
    });
    const uint32_t tell = cpu.addNative("tell", [&](Cpu &c) {
        c.reg[Cpu::EAX] = uint32_t(at);
        return 0u;
    });
    x86::Arena &memory = process.memory();
    const uint32_t vf = memory.alloc(0x1000);
    const uint32_t buffer = memory.alloc(4096);
    const uint32_t bitstream = memory.alloc(4);
    uint32_t result = 0;
    // A datasource of 1: the DLL takes one of 0 as none, and won't seek.
    if (Error e = cpu.call(dllExport(*vorbisfile, "ov_open_callbacks"), {1, vf, 0, 0, read, seek, close, tell}, result);
        e || result) {
        d.error = "ov_open_callbacks failed: " + (e ? e.message : std::to_string(int32_t(result)));
        return d;
    }
    uint32_t info = 0;
    if (!cpu.call(dllExport(*vorbisfile, "ov_info"), {vf, 0xffffffffu}, info) && info) {
        d.channels = int(cpu.read32(info + 4));
        d.rate = int(cpu.read32(info + 8));
    }
    if (!cpu.call(dllExport(*vorbisfile, "ov_pcm_total"), {vf, 0xffffffffu}, result))
        d.total = int64_t(uint64_t(result) | uint64_t(cpu.reg[Cpu::EDX]) << 32);
    const uint32_t ovRead = dllExport(*vorbisfile, "ov_read");
    while (true) {
        if (cpu.call(ovRead, {vf, buffer, 4096, 0, 2, 1, bitstream}, result)) {
            d.error = "ov_read failed";
            break;
        }
        const auto n = int32_t(result);
        if (n == 0)
            break;
        if (n < 0) // a hole in the data: on to what follows, as a player goes on
            continue;
        for (int32_t i = 0; i + 1 < n; i += 2)
            d.samples.push_back(int16_t(cpu.read16(buffer + uint32_t(i))));
    }
    cpu.call(dllExport(*vorbisfile, "ov_clear"), {vf}, result);
    d.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return d;
}

Decoded native(const std::vector<uint8_t> &file) {
    Decoded d;
    const auto start = std::chrono::steady_clock::now();
    audio::VorbisStream stream;
    if (Error e = stream.open(file)) {
        d.error = e.message;
        return d;
    }
    d.channels = stream.channels();
    d.rate = stream.rate();
    d.total = int64_t(stream.frames());
    std::vector<int16_t> piece(4096 * size_t(d.channels));
    while (const size_t got = stream.read(piece.data(), 4096))
        d.samples.insert(d.samples.end(), piece.begin(), piece.begin() + std::ptrdiff_t(got * size_t(d.channels)));
    d.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return d;
}

// Each music file, or those named, decoded both ways: the formats and
// lengths, and the samples' differences where both have them.
int cmdVorbisCompare(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool nightfire vorbis-compare <install> [file under it]...\n");
        return 2;
    }
    const std::filesystem::path install = argv[2];
    std::vector<std::filesystem::path> files;
    for (int a = 3; a < argc; ++a)
        files.push_back(install / argv[a]);
    if (files.empty()) {
        std::error_code ec;
        for (const auto &entry : std::filesystem::recursive_directory_iterator(install, ec)) {
            const std::string path = fs::toLower(entry.path().lexically_relative(install).generic_string());
            if (entry.is_regular_file() && path.find("/sound/music/") != std::string::npos &&
                entry.path().extension() != "" && fs::toLower(entry.path().extension().string()) == ".ogg")
                files.push_back(entry.path());
        }
        std::stable_sort(files.begin(), files.end());
    }
    if (files.empty()) {
        std::fprintf(stderr, "no music files in the install\n");
        return 1;
    }
    int failed = 0;
    uint64_t samples = 0;
    uint64_t differing = 0;
    double squares = 0;
    int peak = 0;
    double emulatedSeconds = 0;
    double nativeSeconds = 0;
    std::printf("%-44s %8s %8s %10s %10s %10s %6s %8s\n", "file", "channels", "rate", "emulated", "native", "samples",
                "peak", "rms");
    for (const std::filesystem::path &path : files) {
        std::vector<uint8_t> file;
        const std::string name = path.lexically_relative(install).generic_string();
        if (!readFile(path, file)) {
            std::printf("%s: can't be read\n", name.c_str());
            ++failed;
            continue;
        }
        const Decoded e = emulated(install, file);
        const Decoded n = native(file);
        if (!e.error.empty() || !n.error.empty()) {
            std::printf("%s: %s%s\n", name.c_str(), e.error.empty() ? "" : ("emulated: " + e.error + " ").c_str(),
                        n.error.empty() ? "" : ("native: " + n.error).c_str());
            ++failed;
            continue;
        }
        const size_t both = std::min(e.samples.size(), n.samples.size());
        int filePeak = 0;
        double fileSquares = 0;
        for (size_t i = 0; i < both; ++i) {
            const int diff = std::abs(int(e.samples[i]) - int(n.samples[i]));
            filePeak = std::max(filePeak, diff);
            fileSquares += double(diff) * diff;
            differing += diff ? 1 : 0;
        }
        samples += both;
        squares += fileSquares;
        peak = std::max(peak, filePeak);
        emulatedSeconds += e.seconds;
        nativeSeconds += n.seconds;
        const bool same = e.channels == n.channels && e.rate == n.rate && e.samples.size() == n.samples.size() &&
                          e.total == n.total && int64_t(e.samples.size()) == e.total * e.channels;
        failed += same ? 0 : 1;
        std::printf("%-44s %3d %3d %4d %4d %10lld %10lld %10zu %6d %8.3f%s\n", name.c_str(), e.channels, n.channels,
                    e.rate / 100, n.rate / 100, static_cast<long long>(e.total), static_cast<long long>(n.total), both,
                    filePeak, both ? std::sqrt(fileSquares / double(both)) : 0.0, same ? "" : "  DIFFERENT");
    }
    std::printf("%zu files, %d with a different format or length; %llu samples compared, %llu differing, peak "
                "difference %d, RMS %.4f (of 32768); decoding took %.1f seconds emulated, %.2f native\n",
                files.size(), failed, static_cast<unsigned long long>(samples),
                static_cast<unsigned long long>(differing), peak, samples ? std::sqrt(squares / double(samples)) : 0.0,
                emulatedSeconds, nativeSeconds);
    return failed ? 1 : 0;
}

const Commands kCommands(
    "nightfire",
    {
        {"vorbis-compare", "<install> [file]...",
         "decode the install's music (or the files named, under it) with the game's vorbisfile.dll in the "
         "emulator and natively, as the host does, and say how they differ: channels, rate (in hundreds of Hz), "
         "frames by each one's count, the samples compared, and their peak and RMS difference. Fails if a format "
         "or length differs",
         cmdVorbisCompare},
    });

} // namespace
