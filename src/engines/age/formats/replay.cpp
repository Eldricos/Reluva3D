// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The replay file: "RLVRPLY", a version byte, the start (strings as a
// length byte and their bytes, numbers little-endian), the frames, the
// marks.

#include "common/save_replace.h"
#include "common/text.h"
#include "engines/age/formats/replay.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <fstream>
#include <sstream>

namespace reluva::age {

namespace {

constexpr char kMagic[] = "RLVRPLY";
constexpr uint8_t kVersion = 4; // 2: conditions; 3: controller axes; 4: direct gear and clutch

class Out {
public:
    void u8(uint8_t v) { bytes.push_back(v); }
    void u16(uint16_t v) {
        u8(uint8_t(v));
        u8(uint8_t(v >> 8));
    }
    void u32(uint32_t v) {
        u16(uint16_t(v));
        u16(uint16_t(v >> 16));
    }
    void f32(float v) {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        u32(u);
    }
    void str(const std::string &s) {
        const size_t n = std::min<size_t>(s.size(), 255);
        u8(uint8_t(n));
        bytes.insert(bytes.end(), s.begin(), s.begin() + std::ptrdiff_t(n));
    }
    std::vector<uint8_t> bytes;
};

class In {
public:
    explicit In(const std::vector<uint8_t> &d) : data(d) {}
    uint8_t u8() {
        if (at >= data.size()) {
            ok = false;
            return 0;
        }
        return data[at++];
    }
    uint16_t u16() {
        const auto low = u8();
        return uint16_t(low | u8() << 8);
    }
    uint32_t u32() {
        const auto low = u16();
        return uint32_t(low) | uint32_t(u16()) << 16;
    }
    float f32() {
        const uint32_t u = u32();
        float v;
        std::memcpy(&v, &u, 4);
        return v;
    }
    std::string str() {
        const size_t n = u8();
        if (at + n > data.size()) {
            ok = false;
            return {};
        }
        std::string s(data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + n));
        at += n;
        return s;
    }
    const std::vector<uint8_t> &data;
    size_t at = 0;
    bool ok = true;
};

} // namespace

float Replay::duration() const {
    double t = 0;
    for (const ReplayFrame &f : frames)
        t += f.dt;
    return float(t);
}

std::vector<uint8_t> encodeReplay(const Replay &r) {
    Out o;
    for (const char *c = kMagic; *c; ++c)
        o.u8(uint8_t(*c));
    o.u8(kVersion);
    o.str(r.name);
    o.str(r.city);
    o.u8(uint8_t(r.kind));
    o.u16(uint16_t(r.race));
    o.u8(uint8_t(r.level));
    o.str(r.car);
    o.u8(uint8_t(r.paint));
    o.u8(r.autoReverse ? 1 : 0);
    o.f32(r.steerRate);
    o.f32(r.pedestrians);
    o.u8(r.changed ? 1 : 0);
    for (int v : {r.laps, r.opponents, r.timeOfDay, r.weather, r.cops})
        o.u8(uint8_t(v));
    o.f32(r.traffic);
    o.f32(r.peds);
    o.u32(uint32_t(r.frames.size()));
    for (const ReplayFrame &f : r.frames) {
        o.f32(f.dt);
        o.u16(f.keys);
        o.u8(uint8_t(f.shift));
        o.u8(f.flags);
        o.u8(uint8_t(f.padSteer));
        o.u8(f.padThrottle);
        o.u8(f.padBrake);
        o.u8(uint8_t(f.requestedGear));
        o.f32(f.clutch);
        o.f32(f.clutchThreshold);
    }
    o.u32(uint32_t(r.marks.size()));
    for (const Vec3 &m : r.marks)
        for (float v : m)
            o.f32(v);
    return o.bytes;
}

Error decodeReplay(const std::vector<uint8_t> &data, Replay &out) {
    In in(data);
    for (const char *c = kMagic; *c; ++c)
        if (in.u8() != uint8_t(*c))
            return Error::fail("not a Reluva replay");
    const uint8_t version = in.u8();
    if (version < 1 || version > kVersion)
        return Error::fail("a replay of another version");
    Replay r;
    r.name = in.str();
    r.city = in.str();
    r.kind = in.u8();
    r.race = in.u16();
    r.level = in.u8();
    r.car = in.str();
    r.paint = in.u8();
    r.autoReverse = in.u8() != 0;
    r.steerRate = in.f32();
    r.pedestrians = in.f32();
    if (version >= 2) {
        r.changed = in.u8() != 0;
        r.laps = in.u8();
        r.opponents = in.u8();
        r.timeOfDay = in.u8();
        r.weather = in.u8();
        r.cops = in.u8();
        r.traffic = in.f32();
        r.peds = in.f32();
    }
    if (r.level > 1) // amateur or professional
        return Error::fail("a replay of no level there is");
    if (!std::isfinite(r.steerRate) || !std::isfinite(r.pedestrians) || !std::isfinite(r.traffic) ||
        !std::isfinite(r.peds))
        return Error::fail("invalid replay conditions");
    const uint32_t frames = in.u32();
    const size_t frameSize = version >= 4 ? 20 : version >= 3 ? 11 : 8;
    if (!in.ok || frames > (data.size() - in.at) / frameSize)
        return Error::fail("a replay cut short");
    r.frames.resize(frames);
    for (ReplayFrame &f : r.frames) {
        f.dt = in.f32();
        if (!std::isfinite(f.dt) || f.dt < 0 || f.dt > 0.1f)
            return Error::fail("invalid replay frame duration");
        f.keys = in.u16();
        f.shift = int8_t(in.u8());
        f.flags = in.u8();
        if (version >= 3) {
            f.padSteer = int8_t(in.u8());
            f.padThrottle = in.u8();
            f.padBrake = in.u8();
        }
        if (version >= 4) {
            f.requestedGear = int8_t(in.u8());
            f.clutch = in.f32();
            f.clutchThreshold = in.f32();
            if (f.requestedGear < -1 || f.requestedGear > 8 || !std::isfinite(f.clutch) || f.clutch < 0 ||
                f.clutch > 1 || !std::isfinite(f.clutchThreshold) || f.clutchThreshold < 0 || f.clutchThreshold > 1)
                return Error::fail("invalid replay transmission controls");
        } else
            f.flags &= ~kReplayDirectGear;
    }
    const uint32_t marks = in.u32();
    if (!in.ok || marks > (data.size() - in.at) / 12)
        return Error::fail("a replay cut short");
    r.marks.resize(marks);
    for (Vec3 &m : r.marks)
        for (float &v : m) {
            v = in.f32();
            if (!std::isfinite(v))
                return Error::fail("invalid replay position mark");
        }
    if (!in.ok)
        return Error::fail("a replay cut short");
    out = std::move(r);
    return Error::success();
}

std::filesystem::path replayFolder(const std::filesystem::path &saveFolder) {
    return saveFolder / "replays";
}

std::string replayFileName(const std::string &name) {
    std::string out;
    for (size_t i = 0; i < name.size();) {
        const size_t start = i;
        const uint32_t c = text::nextUtf8(name, i);
        // A letter past ASCII is one with another case, or ß: kept, so
        // Šárka and Žárka aren't the same file.
        const bool letter =
            c < 0x80 ? std::isalnum(int(c)) != 0 || c == ' ' || c == '-' || c == '_'
                     : c != 0xfffd && (text::toLowerLetter(c) != c || text::toUpperLetter(c) != c || c == 0xdf);
        if (letter)
            out.append(name, start, i - start);
        else
            out += '_';
    }
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    return (out.empty() ? std::string("replay") : out) + ".rpl";
}

namespace {

// The replay's file: its name is UTF-8, which a path from a std::string
// on Windows would read in the system's code page.
std::filesystem::path replayFile(const std::filesystem::path &saveFolder, const std::string &name) {
    const std::string file = replayFileName(name);
    return replayFolder(saveFolder) / std::filesystem::path(std::u8string(file.begin(), file.end()));
}

} // namespace

Error saveReplay(const std::filesystem::path &saveFolder, const Replay &replay) {
    if (saveFolder.empty())
        return Error::fail("no save folder");
    const auto file = replayFile(saveFolder, replay.name);
    const auto bytes = encodeReplay(replay);
    return replaceSaveFile(file, bytes) ? Error::success() : Error::fail("can't write " + file.string());
}

Error loadReplay(const std::filesystem::path &file, Replay &out) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail("can't read " + file.string());
    const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return decodeReplay(data, out);
}

std::vector<ReplayEntry> listReplays(const std::filesystem::path &saveFolder) {
    std::vector<ReplayEntry> out;
    std::error_code ec;
    if (saveFolder.empty())
        return out;
    for (const auto &e : std::filesystem::directory_iterator(replayFolder(saveFolder), ec)) {
        if (e.path().extension() != ".rpl")
            continue;
        Replay r;
        if (loadReplay(e.path(), r))
            continue;
        out.push_back({e.path(), r.name, r.city, r.kind, r.race, r.duration()});
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const ReplayEntry &a, const ReplayEntry &b) { return a.name < b.name; });
    return out;
}

Error renameReplay(const std::filesystem::path &saveFolder, const ReplayEntry &entry, const std::string &name) {
    Replay r;
    if (Error err = loadReplay(entry.file, r))
        return err;
    const auto destination = replayFile(saveFolder, name);
    std::error_code ec;
    if (destination != entry.file) {
        const auto status = std::filesystem::symlink_status(destination, ec);
        if (std::filesystem::exists(status) || (ec && ec != std::errc::no_such_file_or_directory))
            return Error::fail("replay destination already exists or is unavailable");
    }
    r.name = name;
    if (Error err = saveReplay(saveFolder, r))
        return err;
    if (destination != entry.file && !std::filesystem::remove(entry.file, ec))
        return Error::fail("replay copied but original could not be removed");
    return Error::success();
}

Error deleteReplay(const ReplayEntry &entry) {
    std::error_code ec;
    return std::filesystem::remove(entry.file, ec) ? Error::success()
                                                   : Error::fail("can't delete " + entry.file.string());
}

} // namespace reluva::age
