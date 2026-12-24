// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D into 8-bit surfaces: the palette's entries it takes for the
// colours it draws, which entry each pixel gets, and the Ramp device's
// ramps.

#include "emulation/x86/directx/device.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86::dx {

namespace {

// A palette entry's flags for Direct3D (D3DPAL_), beside GDI's; with
// neither it's D3DPAL_FREE.
constexpr uint8_t kReadOnly = 0x40;
constexpr uint8_t kNotForDirect3D = 0x80; // D3DPAL_RESERVED

// The shades taken for a material that gives none.
constexpr uint32_t kUsualShades = 16;

constexpr uint32_t kBlendDecal = 1; // D3DTBLEND_
constexpr uint32_t kBlendCopy = 7;

int distance(uint32_t a, uint32_t b) {
    int sum = 0;
    for (const int shift : {0, 8, 16}) {
        const int d = int(a >> shift & 255) - int(b >> shift & 255);
        sum += d * d;
    }
    return sum;
}

Color plus(const Color &a, const Color &b, float k) {
    return {a.r + b.r * k, a.g + b.g * k, a.b + b.b * k, a.a};
}

uint32_t packed(const Color &c) {
    auto channel = [](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); };
    return 0xff000000u | channel(c.r) << 16 | channel(c.g) << 8 | channel(c.b);
}

} // namespace

NearestColors::NearestColors(const std::array<uint32_t, 256> &argb, const std::array<bool, 256> &usable) : _argb(argb) {
    for (std::atomic<uint16_t> &n : _near)
        n.store(kNone, std::memory_order_relaxed);
    for (uint32_t i = 0; i < 256; ++i)
        if (usable[i])
            _entries.push_back(uint8_t(i));
    if (_entries.empty()) // nothing it may use: the best there is, all the same
        for (uint32_t i = 0; i < 256; ++i)
            _entries.push_back(uint8_t(i));
    for (const uint8_t entry : _entries) {
        const uint32_t rgb = _argb[entry] & 0xffffff;
        size_t at = slotOf(rgb);
        while (_exact[at] != kNone && (_argb[_exact[at]] & 0xffffff) != rgb)
            at = (at + 1) % kSlots;
        if (_exact[at] == kNone) // of the same colours, the first
            _exact[at] = entry;
    }
}

uint8_t NearestColors::search(uint32_t rgb) const {
    uint8_t best = _entries.front();
    int least = distance(_argb[best], rgb);
    for (const uint8_t entry : _entries)
        if (const int d = distance(_argb[entry], rgb); d < least)
            least = d, best = entry;
    return best;
}

uint8_t NearestColors::operator()(uint32_t argb) const {
    const uint32_t rgb = argb & 0xffffff;
    for (size_t at = slotOf(rgb); _exact[at] != kNone; at = (at + 1) % kSlots)
        if ((_argb[_exact[at]] & 0xffffff) == rgb)
            return uint8_t(_exact[at]);
    // Threads can look for the same one at once, and find the same.
    std::atomic<uint16_t> &near = _near[(rgb >> 9 & 0x7c00) | (rgb >> 6 & 0x3e0) | (rgb >> 3 & 0x1f)];
    uint16_t entry = near.load(std::memory_order_relaxed);
    if (entry == kNone) {
        entry = search((rgb & 0xf8f8f8) | (rgb >> 5 & 0x070707));
        near.store(entry, std::memory_order_relaxed);
    }
    return uint8_t(entry);
}

void Palette::entriesSet(uint32_t start, uint32_t count) {
    std::fill_n(taken.begin() + start, count, false);
    _wanted.clear();
    _nearest.reset();
}

const std::shared_ptr<const NearestColors> &Palette::nearest() {
    if (!_nearest) {
        std::array<bool, 256> usable{};
        for (size_t i = 0; i < 256; ++i)
            usable[i] = taken[i] || ((flags[i] & kReadOnly) && !(flags[i] & kNotForDirect3D));
        _nearest = std::make_shared<NearestColors>(argb, usable);
    }
    return _nearest;
}

void Palette::want(const std::vector<uint64_t> &key, const std::function<std::vector<uint32_t>()> &colors) {
    if (_wanted.size() > 4096) // textures that keep changing
        _wanted.clear();
    if (!_wanted.insert(key).second)
        return;
    std::vector<size_t> free;
    for (size_t i = 256; i-- > 0;)
        if (!taken[i] && !(flags[i] & (kReadOnly | kNotForDirect3D)))
            free.push_back(i);
    if (free.empty())
        return;
    // Near enough for no more to be taken: 4 or so a channel.
    constexpr int kClose = 48;
    std::vector<uint32_t> have;
    for (size_t i = 0; i < 256; ++i)
        if (taken[i] || ((flags[i] & kReadOnly) && !(flags[i] & kNotForDirect3D)))
            have.push_back(argb[i]);
    bool finished = false; // the draws queued, which read the palette
    for (const uint32_t color : colors()) {
        if (free.empty())
            break;
        if (std::any_of(have.begin(), have.end(), [&](uint32_t h) { return distance(h, color) <= kClose; }))
            continue;
        if (!finished)
            s->finishDraws();
        finished = true;
        // An entry that has the colour already, or the first.
        auto at = std::find_if(free.begin(), free.end(),
                               [&](size_t i) { return (argb[i] & 0xffffff) == (color & 0xffffff); });
        if (at == free.end())
            at = free.end() - 1;
        argb[*at] = color | 0xff000000u;
        taken[*at] = true;
        have.push_back(color);
        free.erase(at);
    }
    if (finished)
        _nearest.reset();
}

std::shared_ptr<Palette> Device::targetPalette() const {
    if (!target || !(target->d.format.flags & kPfPaletteIndexed8))
        return nullptr;
    if (target->palette)
        return target->palette;
    const auto primary = s->primary.lock();
    return primary ? primary->palette : nullptr;
}

uint32_t Device::targetValue(uint32_t color) const {
    if (const auto palette = targetPalette())
        return (*palette->nearest())(color);
    return target->d.format.fromArgb(color);
}

void Device::takePalette() {
    _palette = targetPalette();
    _nearest = nullptr;
    if (!_palette)
        return;
    const Surface *texture = textures[0].get();
    if (texture && !(texture->d.format.flags & kPfPaletteIndexed8))
        texture = nullptr;
    if (!ramp) {
        // The colours evenly, as many as there's room for: a cube of them,
        // the brightest first.
        _palette->want({1ull << 32}, [&] {
            const auto room = std::count_if(_palette->flags.begin(), _palette->flags.end(),
                                            [](uint8_t f) { return !(f & (kReadOnly | kNotForDirect3D)); });
            int sides = 6;
            while (sides > 2 && sides * sides * sides > room)
                --sides;
            std::vector<uint32_t> colors;
            for (int i = sides * sides * sides; i-- > 0;)
                colors.push_back(0xff000000u | uint32_t(i / sides / sides * 255 / (sides - 1)) << 16 |
                                 uint32_t(i / sides % sides * 255 / (sides - 1)) << 8 |
                                 uint32_t(i % sides * 255 / (sides - 1)));
            return colors;
        });
    } else {
        const bool unlit = texture && copiesTexture();
        const uint32_t shades = unlit ? 1 : std::clamp(rampMaterial ? rampShades : kUsualShades, 1u, 256u);
        std::vector<uint64_t> key{2ull << 32, shades, texture ? texture->d.memory : 0u,
                                  texture ? texture->d.version : 0};
        for (const float at : {0.0f, 0.75f, 1.0f})
            key.push_back(unlit ? 0 : packed(rampAt(at).first) | uint64_t(packed(rampAt(at).second)) << 32);
        const Palette *from = texture ? texture->palette.get() : nullptr;
        if (from && from != _palette.get()) // changed without the texture's pixels
            for (size_t i = 0; i < 256; i += 2)
                key.push_back(uint64_t(from->argb[i]) << 32 | from->argb[i + 1]);
        _palette->want(key, [&] {
            // Every colour of the texture at the brightest shade, then at
            // the next: what there's no room for is as near as it gets.
            std::vector<uint32_t> of{0xffffffffu};
            if (texture) {
                std::array<bool, 256> used{};
                // With the screen's own palette, all of it: other textures may use the rest.
                used.fill(from == _palette.get());
                for (int y = 0; y < texture->d.height; ++y)
                    for (int x = 0; x < texture->d.width; ++x)
                        used[texture->pixel(x, y) & 255] = true;
                of.clear();
                for (size_t i = 0; i < 256; ++i)
                    if (used[i])
                        of.push_back(from ? from->argb[i] : 0xff000000u | uint32_t(i) * 0x010101u);
            }
            std::vector<uint32_t> colors;
            for (uint32_t shade = shades; shade-- > 0;) {
                const auto [diffuse, specular] =
                    unlit ? std::pair{Color{1, 1, 1, 1}, Color{0, 0, 0, 1}}
                          : rampAt(shades > 1 ? float(shade) / float(shades - 1) : (rampSpecular() ? 0.75f : 1.0f));
                for (const uint32_t c : of)
                    colors.push_back(
                        packed(plus({diffuse.r * float(c >> 16 & 255) / 255, diffuse.g * float(c >> 8 & 255) / 255,
                                     diffuse.b * float(c & 255) / 255, 1},
                                    specular, 1)));
            }
            return colors;
        });
    }
    _nearest = _palette->nearest();
}

bool Device::copiesTexture() const {
    const uint32_t blend = renderStates[kRsTextureMapBlend];
    return textures[0] && (blend == kBlendDecal || blend == kBlendCopy);
}

bool Device::rampSpecular() const {
    return rampMaterial && material.power > 0 &&
           (material.specular.r > 0 || material.specular.g > 0 || material.specular.b > 0);
}

std::pair<Color, Color> Device::rampAt(float shade) const {
    shade = std::clamp(shade, 0.0f, 1.0f);
    if (!rampMaterial)
        return {{shade, shade, shade, 1}, {0, 0, 0, 1}};
    const uint32_t ambient = renderStates[kRsAmbient];
    const float level =
        greyOf({float(ambient >> 16 & 255) / 255, float(ambient >> 8 & 255) / 255, float(ambient & 255) / 255, 1});
    const Color darkest = plus(material.emissive, material.ambient, level);
    const bool shiny = rampSpecular();
    const float diffuse = shiny ? std::min(shade / 0.75f, 1.0f) : shade;
    const float specular = shiny ? std::max(shade - 0.75f, 0.0f) / 0.25f : 0;
    Color c = plus(plus(darkest, darkest, -diffuse), material.diffuse, diffuse);
    c = plus(c, c, -specular);
    return {c, plus({0, 0, 0, 1}, material.specular, specular)};
}

float greyOf(const Color &c) {
    return c.r * 0.299f + c.g * 0.587f + c.b * 0.114f;
}

} // namespace reluva::x86::dx

namespace reluva::x86 {

void DirectX::offerPalettized() {
    rampDevice = true;
    std::vector<Mode> all = {{320, 200, 8}, {320, 240, 8}, {640, 480, 8}, {800, 600, 8}, {1024, 768, 8}};
    for (const Mode &mode : modes)
        if (mode.bits != 8)
            all.push_back(mode);
    modes = std::move(all);
}

} // namespace reluva::x86
