// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How the game's libraries draw, by address, and what's changed in each:
// docs/engines/starfighter/systems/graphics.md. Addresses are from a
// library's start.

#include "engines/starfighter/host/picture.h"

#include "common/fs.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "engines/engine.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace reluva::starfighter {

namespace {

constexpr const char *kResolution = "resolution";
constexpr const char *kWidescreen = "widescreen";
constexpr const char *kSmoothing = "antialiasing";

/** A size there is to choose, by its 4:3 name. */
struct Size {
    const char *name;
    int height;
};
constexpr Size kSizes[] = {{"640x480", 480},  {"800x600", 600},    {"1024x768", 768},
                           {"1280x960", 960}, {"1440x1080", 1080}, {"1920x1440", 1440}};

/** A shape there is to choose. */
struct Shape {
    const char *name;
    const char *label;
    int width;
    int height;
};
// 21:9 screens are nearer 64:27 (2560x1080).
constexpr Shape kShapes[] = {
    {"off", "Off (4:3)", 4, 3}, {"16:9", "16:9", 16, 9}, {"16:10", "16:10", 16, 10}, {"21:9", "21:9", 64, 27}};

constexpr int kWidest = 4096; // Direct3D 8's here

constexpr int kMenuWidth = 640;
constexpr int kMenuHeight = 480;

// LEC3DEngine.dll: CFrustum::Setup, and RenderScenegraphs's calls of it for
// the sky's view and the world's.
constexpr uint32_t kSetupFrustum = 0x2a3b0;
constexpr uint32_t kSetupCalls[] = {0x3e22d, 0x3e2d7};
// LECDirect3D.dll: StartUIMode's width and height, SetView's call of
// SetViewport, and PlayMovieFrame's of the back buffer's UnlockRect.
constexpr uint32_t kMenuWidthAt = 0xc085;
constexpr uint32_t kMenuHeightAt = 0xc08c;
constexpr uint32_t kSetViewportCall = 0xe536;
constexpr uint32_t kUnlockCall = 0x12e4;
constexpr uint32_t kMovie = 0x9a39c; // the Bink movie playing: its width and height first

// A view (CView): its field of view across, in radians, and its height over
// its width.
constexpr uint8_t kFieldOfView = 0x78;
constexpr uint8_t kAspect = 0x7c;
constexpr float kNormalAspect = 0.75f;

/** Machine code to be put in the game's memory. */
class Code {
public:
    Code &bytes(std::initializer_list<uint8_t> all) {
        _bytes.insert(_bytes.end(), all);
        return *this;
    }
    Code &word(uint32_t v) {
        for (int shift = 0; shift < 32; shift += 8)
            _bytes.push_back(uint8_t(v >> shift));
        return *this;
    }
    Code &word(int v) { return word(uint32_t(v)); }
    Code &word(float v) { return word(std::bit_cast<uint32_t>(v)); }
    /** A call or jump (E8 or E9) to an address, once it's known where the code goes. */
    Code &branch(uint8_t opcode, uint32_t to) {
        _bytes.push_back(opcode);
        _branches.push_back({_bytes.size(), to});
        return word(0);
    }
    /** @return Where it was put; 0 if there's no room. */
    uint32_t place(x86::Win32Process &process) const {
        const uint32_t at = process.memory().alloc(uint32_t(_bytes.size()));
        if (!at)
            return 0;
        x86::Cpu &cpu = process.cpu();
        for (size_t i = 0; i < _bytes.size(); ++i)
            cpu.write8(at + uint32_t(i), _bytes[i]);
        for (const auto &[offset, to] : _branches)
            cpu.write32(at + uint32_t(offset), to - (at + uint32_t(offset) + 4));
        return at;
    }

private:
    std::vector<uint8_t> _bytes;
    std::vector<std::pair<size_t, uint32_t>> _branches; // where in it, and to what
};

void writeCall(x86::Cpu &cpu, uint32_t at, uint32_t to) {
    cpu.write8(at, 0xe8);
    cpu.write32(at + 1, to - (at + 5));
}

uint32_t mix(uint32_t a, uint32_t b, uint32_t part) { // part of 256
    const uint32_t odd = 0x00ff00ff;
    const uint32_t low = ((a & odd) * (256 - part) + (b & odd) * part) >> 8 & odd;
    const uint32_t high = ((a >> 8 & odd) * (256 - part) + (b >> 8 & odd) * part) & ~odd;
    return low | high;
}

// A picture in the top left corner of 32-bit pixels made to fill `to`, as
// far as its own height is of a menu's, black below it.
void enlarge(uint8_t *pixels, uint32_t pitch, DisplaySize from, DisplaySize to) {
    std::vector<uint32_t> source(size_t(from.width) * size_t(from.height));
    for (int y = 0; y < from.height; ++y)
        std::memcpy(&source[size_t(y) * size_t(from.width)], pixels + size_t(y) * pitch, size_t(from.width) * 4);
    std::vector<uint32_t> across(size_t(to.width) * 2);
    std::vector<uint32_t> row(size_t(to.width));
    int have = -1;
    // Positions in 256ths of a source pixel, from its middle.
    const auto position = [](int at, int size, int sourceSize) {
        const int64_t p = (int64_t(at) * 2 + 1) * sourceSize * 128 / size - 128;
        return int(std::clamp<int64_t>(p, 0, int64_t(sourceSize - 1) * 256));
    };
    const int height = std::min(to.height, from.height * to.height / kMenuHeight);
    for (int y = 0; y < height; ++y) {
        const int down = position(y, height, from.height);
        const int line = down >> 8;
        if (line != have) {
            for (int i = 0; i < 2; ++i) {
                const uint32_t *in = &source[size_t(std::min(line + i, from.height - 1)) * size_t(from.width)];
                for (int x = 0; x < to.width; ++x) {
                    const int p = position(x, to.width, from.width);
                    across[size_t(i * to.width + x)] =
                        mix(in[p >> 8], in[std::min((p >> 8) + 1, from.width - 1)], uint32_t(p & 255));
                }
            }
            have = line;
        }
        for (int x = 0; x < to.width; ++x)
            row[size_t(x)] = mix(across[size_t(x)], across[size_t(to.width + x)], uint32_t(down & 255));
        std::memcpy(pixels + size_t(y) * pitch, row.data(), row.size() * 4);
    }
    for (int y = height; y < to.height; ++y)
        std::memset(pixels + size_t(y) * pitch, 0, row.size() * 4);
}

} // namespace

Picture Picture::chosen(const std::map<std::string, std::string> &settings) {
    const auto value = [&settings](const char *key) {
        const auto it = settings.find(key);
        return it == settings.end() ? std::string() : it->second;
    };
    Picture picture;
    for (const Size &size : kSizes)
        if (value(kResolution) == size.name)
            picture.shown.height = size.height;
    Shape shape = kShapes[0];
    for (const Shape &other : kShapes)
        if (value(kWidescreen) == other.name)
            shape = other;
    picture.shown.width = picture.shown.height * shape.width / shape.height & ~3;
    if (value(kSmoothing) == "on" && picture.shown.width * 2 <= kWidest)
        picture.samples = 2;
    return picture;
}

std::vector<GameOption> Picture::options() {
    GameOption resolution;
    resolution.key = kResolution;
    resolution.label = "Resolution";
    resolution.tooltip = "The size the game draws at, as at 4:3: in widescreen it's as tall, and wider. Larger ones "
                         "need a graphics card, or a fast processor.";
    for (const Size &size : kSizes)
        resolution.choices.push_back({size.name, size.name});
    GameOption widescreen;
    widescreen.key = kWidescreen;
    widescreen.label = "Widescreen";
    widescreen.tooltip = "Missions on a wider screen, seeing more at the sides, as tall as at 4:3. The instruments, "
                         "the menus and the films stay 4:3, in the middle.";
    for (const Shape &shape : kShapes)
        widescreen.choices.push_back({shape.name, shape.label});
    GameOption smoothing;
    smoothing.key = kSmoothing;
    smoothing.label = "Anti-aliasing";
    smoothing.tooltip = "Missions drawn twice as wide and twice as tall as they're shown, and averaged, which smooths "
                        "edges and fine detail. It's four times the work. Pictures over 2048 across are too large "
                        "for it, and are shown without.";
    smoothing.choices = {{"off", "Off"}, {"on", "2x2"}};
    return {resolution, widescreen, smoothing};
}

DisplaySize Picture::menus() const {
    return {shown.height * 4 / 3 & ~1, shown.height};
}

void Picture::offer(x86::DirectX &directX) const {
    directX.fillSides = wide();
    for (const DisplaySize size : {menus(), drawn()})
        if (std::none_of(directX.modes.begin(), directX.modes.end(), [&](const x86::DirectX::Mode &mode) {
                return mode.width == size.width && mode.height == size.height;
            }))
            for (const int bits : {16, 32})
                directX.modes.push_back({size.width, size.height, bits});
}

bool Picture::adapt(x86::Win32Process &process, const std::string &name, uint32_t base) const {
    const std::string library = fs::toLower(name);
    if (library == "lec3dengine.dll")
        return !wide() || widenWorld(process, base);
    if (library == "lecdirect3d.dll")
        return resizeMenus(process, base) && (!wide() || placeViews(process, base));
    return true;
}

bool Picture::resizeMenus(x86::Win32Process &process, uint32_t base) const {
    x86::Cpu &cpu = process.cpu();
    const DisplaySize size = menus();
    if (size == DisplaySize{kMenuWidth, kMenuHeight})
        return true;
    if (cpu.read32(base + kMenuWidthAt) != uint32_t(kMenuWidth) ||
        cpu.read32(base + kMenuHeightAt) != uint32_t(kMenuHeight) || cpu.read32(base + kUnlockCall) != 0x51ff088b ||
        cpu.read8(base + kUnlockCall + 4) != 0x28)
        return false;
    // The movie's frame is in the back buffer, locked: its place at [ebp - 4], its pitch at [ebp - 8].
    const uint32_t enlarging = cpu.addNative("LECDirect3D.dll movie to the menus' size", [base, size](x86::Cpu &c) {
        const uint32_t frame = c.reg[x86::Cpu::EBP];
        const uint32_t pixels = c.read32(frame - 4);
        const uint32_t pitch = c.read32(frame - 8);
        const uint32_t movie = c.read32(base + kMovie);
        const DisplaySize from = {int(c.read32(movie)), int(c.read32(movie + 4))};
        if (from.width > 0 && from.height > 0 && from.width < size.width && from.height < size.height &&
            pitch >= uint32_t(size.width) * 4 && c.valid(pixels, pitch * uint32_t(size.height)))
            enlarge(c.memory().data() + pixels, pitch, from, size);
        return 0u;
    });
    if (!enlarging)
        return false;
    Code code;
    code.branch(0xe8, enlarging);
    code.bytes(
        {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x08, 0xff, 0x61, 0x28}); // mov eax, [esp+4]; mov ecx, [eax]; jmp [ecx+28h]
    const uint32_t at = code.place(process);
    if (!at)
        return false;
    writeCall(cpu, base + kUnlockCall, at);
    cpu.write32(base + kMenuWidthAt, uint32_t(size.width));
    cpu.write32(base + kMenuHeightAt, uint32_t(size.height));
    return true;
}

bool Picture::widenWorld(x86::Win32Process &process, uint32_t base) const {
    x86::Cpu &cpu = process.cpu();
    for (const uint32_t call : kSetupCalls)
        if (cpu.read8(base + call) != 0xe8 || call + 5 + cpu.read32(base + call + 1) != kSetupFrustum)
            return false;
    const uint32_t numbers = process.memory().alloc(8);
    if (!numbers)
        return false;
    const float wider = float(shown.width) * kNormalAspect / float(shown.height);
    cpu.write32(numbers, std::bit_cast<uint32_t>(0.5f));
    cpu.write32(numbers + 4, std::bit_cast<uint32_t>(wider));
    // The tangent of half the field of view, times as much as it's wider than 4:3.
    Code code;
    code.bytes({0x8b, 0x44, 0x24, 0x04});                               // mov eax, [esp + 4]
    code.bytes({0xd9, 0x40, kFieldOfView, 0xd8, 0x0d}).word(numbers);   // fld [eax + 78h]; fmul [numbers]
    code.bytes({0xd9, 0xf2, 0xdd, 0xd8, 0xd8, 0x0d}).word(numbers + 4); // fptan; fstp st; fmul [numbers + 4]
    code.bytes({0xd9, 0xe8, 0xd9, 0xf3, 0xd8, 0xc0});                   // fld1; fpatan; fadd st, st
    code.bytes({0xd9, 0x58, kFieldOfView});                             // fstp [eax + 78h]
    code.bytes({0xc7, 0x40, kAspect}).word(float(shown.height) / float(shown.width)); // mov [eax + 7ch], aspect
    code.branch(0xe9, base + kSetupFrustum);
    const uint32_t at = code.place(process);
    if (!at)
        return false;
    for (const uint32_t call : kSetupCalls)
        writeCall(cpu, base + call, at);
    return true;
}

bool Picture::placeViews(x86::Win32Process &process, uint32_t base) const {
    x86::Cpu &cpu = process.cpu();
    const uint32_t call = base + kSetViewportCall;
    if (cpu.read32(call) != 0x00a091ff || cpu.read16(call + 4) != 0) // call [ecx + 0a0h]
        return false;
    const DisplaySize whole = drawn();
    const int middle = whole.height * 4 / 3 & ~1;
    // The viewport (x, y, width, height) is at edx, the view at esi: the whole
    // display for one widenWorld has widened, else the 4:3 middle.
    Code code;
    code.bytes({0xc7, 0x02}).word(0);                                                 // mov [edx], 0
    code.bytes({0xc7, 0x42, 0x04}).word(0);                                           // mov [edx + 4], 0
    code.bytes({0xc7, 0x42, 0x08}).word(whole.width);                                 // mov [edx + 8], width
    code.bytes({0xc7, 0x42, 0x0c}).word(whole.height);                                // mov [edx + 12], height
    code.bytes({0x81, 0x7e, kAspect}).word(float(shown.height) / float(shown.width)); // cmp [esi + 7ch], aspect
    code.bytes({0x74, 0x0d});                                                         // je past the next two
    code.bytes({0xc7, 0x02}).word((whole.width - middle) / 2);                        // mov [edx], left
    code.bytes({0xc7, 0x42, 0x08}).word(middle);                                      // mov [edx + 8], width
    code.bytes({0xff, 0xa1}).word(0xa0);                                              // jmp [ecx + 0a0h]
    const uint32_t at = code.place(process);
    if (!at)
        return false;
    writeCall(cpu, call, at);
    cpu.write8(call + 5, 0x90); // nop
    return true;
}

void Picture::average(std::vector<uint32_t> &pixels, int &width, int &height) const {
    if (samples != 2 || DisplaySize{width, height} != drawn())
        return;
    const size_t across = size_t(width);
    for (size_t y = 0; y < size_t(shown.height); ++y) {
        const uint32_t *above = &pixels[y * 2 * across];
        const uint32_t *below = above + across;
        uint32_t *out = &pixels[y * size_t(shown.width)]; // before what it's made of
        for (size_t x = 0; x < size_t(shown.width); ++x) {
            const uint32_t a = above[x * 2];
            const uint32_t b = above[x * 2 + 1];
            const uint32_t c = below[x * 2];
            const uint32_t d = below[x * 2 + 1];
            const uint32_t odd = 0x00ff00ff;
            const uint32_t low = ((a & odd) + (b & odd) + (c & odd) + (d & odd) + 0x00020002) >> 2 & odd;
            const uint32_t high =
                ((a >> 8 & odd) + (b >> 8 & odd) + (c >> 8 & odd) + (d >> 8 & odd) + 0x00020002) >> 2 & odd;
            out[x] = low | high << 8;
        }
    }
    width = shown.width;
    height = shown.height;
    pixels.resize(size_t(width) * size_t(height));
}

} // namespace reluva::starfighter
