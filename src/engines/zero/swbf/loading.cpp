// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/loading.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/formats/textures.h"
#include "engines/zero/formats/ucfb.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace reluva::zero::swbf {

namespace {

// Settings whose names aren't known, by their hash (0x50df00).
constexpr uint32_t kTimes = 0xb32f0201;
constexpr uint32_t kSunWay = 0xe1907cf6;
constexpr uint32_t kMarks = 0x9d5b100a;

constexpr float kStep = 0.05f;      // seconds: it's drawn no oftener (0x50d3b0)
constexpr float kCornerInset = 150; // pixels from the right and bottom edges
constexpr float kDiskTurn = 0.2f;   // radians a second, and the smaller one the other way
constexpr float kSmallDisk = 0.72f; // of its size
constexpr int kMarkCount = 30;      // around the ring
constexpr float kRingRadius = 55;   // pixels
constexpr float kMarksPerSecond = 12;
constexpr float kMarkFade = 0.95f;         // what's left of a mark's light at the next one
constexpr float kPlanetDepth = 0.0546875f; // so near the eye that its size of 1 is 18 pixels
constexpr float kPlanetTurn = 0.4f;        // degrees a step
constexpr float kHeadingScale = 0.8f;
constexpr float kSettled = 0.001f; // the frame's as good as there
constexpr InterfaceColor kWhite{255, 255, 255, 255};
constexpr InterfaceColor kLoadingColor{200, 200, 255, 255}; // 0x6dc5b0

const ConfigItem *findHashed(const ConfigItem &settings, uint32_t name) {
    const auto it = std::find_if(settings.items.begin(), settings.items.end(),
                                 [name](const ConfigItem &i) { return i.name == name; });
    return it == settings.items.end() ? nullptr : &*it;
}

std::string textIn(const ConfigItem &settings, std::string_view name) {
    const ConfigItem *item = settings.find(name);
    return item ? item->text(0) : std::string();
}

std::array<float, 3> colorIn(const ConfigItem &settings, std::string_view name, const std::array<float, 3> &without) {
    const ConfigItem *item = settings.find(name);
    if (!item)
        return without;
    std::array<float, 3> color{};
    for (size_t i = 0; i < color.size(); ++i)
        color[i] = std::clamp(item->number(i), 0.0f, 255.0f) / 255;
    return color;
}

// Around an axis, which needn't be a unit long.
gfx::Mat4 turnedAround(const std::array<float, 3> &axis, float angle) {
    const float length = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    const float x = axis[0] / length;
    const float y = axis[1] / length;
    const float z = axis[2] / length;
    const float s = maths::sin(angle);
    const float c = maths::cos(angle);
    const float t = 1 - c;
    return {x * x * t + c,
            x * y * t + z * s,
            x * z * t - y * s,
            0, // x
            x * y * t - z * s,
            y * y * t + c,
            y * z * t + x * s,
            0, // y
            x * z * t + y * s,
            y * z * t - x * s,
            z * z * t + c,
            0, // z
            0,
            0,
            0,
            1};
}

size_t fileOf(const Catalog &catalog, const std::string &map) {
    const std::string wanted = "load/" + fs::toLower(map) + ".lvl";
    for (size_t i = 0; i < catalog.files().size(); ++i)
        if (fs::toLower(fs::normalizeDosPath(catalog.files()[i])) == wanted)
            return i;
    return 0;
}

} // namespace

LoadingSettings readLoading(const ConfigItem &settings, const std::string &map) {
    LoadingSettings out;
    if (const ConfigItem *display = settings.find("LoadDisplay")) {
        if (const ConfigItem *times = findHashed(*display, kTimes)) {
            out.still = times->number(0);
            out.growing = times->number(1);
        }
        out.ambient = colorIn(*display, "AmbientColor", out.ambient);
        out.sun = colorIn(*display, "SunColor", out.sun);
        if (const ConfigItem *sun = findHashed(*display, kSunWay))
            out.sunWay = {sun->number(0), sun->number(1), sun->number(2)};
        if (const ConfigItem *frame = display->find("ZoomSelectorTextures"))
            for (size_t i = 0; i < out.frame.size(); ++i)
                out.frame[i] = frame->text(i);
        out.disk = textIn(*display, "RotatingDisk");
        if (const ConfigItem *marks = findHashed(*display, kMarks))
            for (size_t i = 0; i < marks->values.size(); ++i)
                out.marks.push_back(marks->text(i));
        out.trackDown = textIn(*display, "YTrackingSound");
        out.trackAcross = textIn(*display, "XTrackingSound");
        out.zoom = textIn(*display, "ZoomSound");
        out.arrive = textIn(*display, "TransitionSound");
    }
    for (const ConfigItem &world : settings.items) {
        if (world.name != hashName("World") || fs::toLower(world.text(0)) != fs::toLower(map))
            continue;
        for (const ConfigItem &item : world.items) {
            if (item.name == hashName("PlanetInfo")) {
                out.planetName = item.text(0);
                out.planet = item.text(1);
            } else if (item.name == hashName("PlanetLevel")) {
                const float left = item.number(2);
                const float top = item.number(3);
                out.levels.push_back({item.text(1), {left, top, left + item.number(4), top + item.number(5)}});
            }
        }
    }
    return out;
}

LoadingZoom::LoadingZoom(std::vector<InterfaceRect> places, float still, float growing)
    : _places(std::move(places)), _still(still), _growing(growing), _over(_places.empty()) {
}

LoadingZoom::Sound LoadingZoom::step(float seconds) {
    if (_over)
        return Sound::kNone;
    // By 0x50bb40.
    _time += seconds;
    const InterfaceRect &to = _places[_level];
    if (_time < _still) {
        // Down first, then across, by a growing share of what's left each step.
        const float half = _still / 2;
        const bool down = _time < half;
        const float share = (down ? _time : _time - half) / half;
        const auto move = [share](float &from, float target) {
            const float before = from;
            from += (target - from) * share;
            return std::abs(from - before) > kSettled;
        };
        bool moving = false;
        if (down) {
            moving = move(_frame.top, to.top);
            move(_frame.bottom, to.bottom);
        } else {
            moving = move(_frame.left, to.left);
            move(_frame.right, to.right);
        }
        return !moving ? Sound::kNone : down ? Sound::kDown : Sound::kAcross;
    }
    if (_time <= _still + _growing && _level + 1 < _places.size()) {
        const float share = (_time - _still) / _growing;
        _frame = {to.left - to.left * share, to.top - to.top * share, to.right + (1 - to.right) * share,
                  to.bottom + (1 - to.bottom) * share};
        _grown = share;
        _ending = _level + 2 == _places.size();
        return std::exchange(_zoomed, true) ? Sound::kNone : Sound::kZoom;
    }
    if (_level + 1 < _places.size())
        ++_level;
    else
        _ending = true;
    _over = std::exchange(_ending, false);
    _time = 0;
    _grown = 0;
    _zoomed = false;
    _frame = {0, 0, 1, 1};
    return Sound::kArrive;
}

LoadingScreen::LoadingScreen(gfx::Renderer3D &renderer, SoundPlayer &sounds, const Catalog &catalog,
                             const std::string &map, const std::function<std::u16string(const std::string &)> &localize)
    : _renderer(renderer), _sounds(sounds), _catalog(catalog), _file(fileOf(catalog, map)), _assets(renderer, catalog),
      _fonts(catalog, _file), _painter(renderer, _assets, catalog, _file) {
    for (const CatalogEntry &entry : _catalog.entries()) {
        LoadedChunk chunk;
        ConfigItem settings;
        if (entry.tag == tag("load") && !_catalog.load(entry, chunk) && !readConfig(chunk.chunk(), settings))
            _settings = readLoading(settings, map);
    }
    std::vector<InterfaceRect> places;
    for (const LoadingSettings::Level &level : _settings.levels) {
        const auto [width, height] = sizeOf(level.texture);
        const InterfaceRect &next = level.next;
        // Half a pixel in, to where the picture's pixels are.
        places.push_back({(next.left - 0.5f) / width, (next.top - 0.5f) / height, (next.right - 0.5f) / width,
                          (next.bottom - 0.5f) / height});
    }
    _zoom = LoadingZoom(std::move(places), _settings.still, _settings.growing);
    addCorner(localize);
}

std::array<float, 2> LoadingScreen::sizeOf(const std::string &texture) const {
    const CatalogEntry *entry = _catalog.find(tag("tex_"), texture, _file);
    LoadedChunk chunk;
    Texture read;
    if (entry && !_catalog.load(*entry, chunk) && !readTexture(chunk.chunk(), read) && !read.images.empty())
        return {float(read.images[0].width), float(read.images[0].height)};
    return {1, 1};
}

InterfaceImage &LoadingScreen::addImage(const std::string &texture, float scale) {
    auto image = std::make_unique<InterfaceImage>();
    const auto [width, height] = sizeOf(texture);
    image->texture = texture;
    image->rect = {-width * scale / 2, -height * scale / 2, width * scale / 2, height * scale / 2};
    return static_cast<InterfaceImage &>(_corner.add(std::move(image)));
}

void LoadingScreen::addCorner(const std::function<std::u16string(const std::string &)> &localize) {
    _corner.screenX = 1 - kCornerInset / _painter.width();
    _corner.screenY = 1 - kCornerInset / _painter.height();
    constexpr float kTilt = 55 * std::numbers::pi_v<float> / 180;
    _corner.matrix = turnedAround({0.2f, -0.4f, -0.088f}, kTilt); // 0x50b895

    _disks = {&addImage(_settings.disk, 1), &addImage(_settings.disk, kSmallDisk)};
    for (int i = 0; i < kMarkCount && !_settings.marks.empty(); ++i) {
        const size_t which = random::below(_random, uint32_t(_settings.marks.size()));
        InterfaceImage &image = addImage(_settings.marks[which], 1);
        const float angle = float(i) * 2 * std::numbers::pi_v<float> / float(kMarkCount);
        image.rotate(0, 0, angle * 180 / std::numbers::pi_v<float>);
        image.setPosition(maths::cos(angle) * kRingRadius, maths::sin(angle) * kRingRadius);
        _marks.push_back({&image, 0});
    }
    if (!_settings.planet.empty()) {
        auto planet = std::make_unique<InterfaceModel>();
        planet->model = _settings.planet;
        planet->depth = kPlanetDepth;
        planet->speed = kPlanetTurn;
        planet->lit = true;
        _planet = static_cast<InterfaceModel *>(&_corner.add(std::move(planet)));
    }
    auto loading = std::make_unique<InterfaceText>();
    loading->font = _fonts.find("gamefont_large");
    loading->text = localize("common.loading");
    loading->across = InterfaceText::Across::kCentre;
    loading->down = InterfaceText::Down::kBottom;
    loading->color = kLoadingColor;
    loading->setPosition(3, 10);
    _corner.add(std::move(loading));

    auto heading = std::make_unique<InterfaceText>();
    heading->font = _fonts.find("gamefont_large");
    heading->text = _settings.planetName.empty() ? std::u16string() : localize(_settings.planetName);
    heading->scaleX = heading->scaleY = kHeadingScale;
    _heading.add(std::move(heading));

    Light light;
    light.ambientTop = light.ambientBottom = _settings.ambient;
    light.sun = _settings.sun;
    light.toSun = {-_settings.sunWay[0], -_settings.sunWay[1], -_settings.sunWay[2]};
    _painter.setLight(light);
}

void LoadingScreen::turnRing(float seconds) {
    _turn += seconds * kMarksPerSecond;
    if (_turn < 1 || _marks.empty())
        return;
    _turn -= 1;
    _mark = (_mark + 1) % _marks.size();
    for (Mark &mark : _marks)
        mark.light *= kMarkFade;
    _marks[_mark].light = 1;
    for (const Mark &mark : _marks) {
        const auto light = uint8_t(255 * mark.light);
        mark.image->color = {light, light, light, 255};
    }
}

void LoadingScreen::step(float seconds) {
    turnRing(seconds);
    const float turn = kDiskTurn * seconds * 180 / std::numbers::pi_v<float>;
    _disks[0]->rotate(0, 0, turn);
    _disks[1]->rotate(0, 0, -turn);
    if (_planet)
        _planet->turn += _planet->speed;

    const LoadingZoom::Sound sound = _zoom.step(seconds);
    for (const auto &[kind, name] : {std::pair(LoadingZoom::Sound::kDown, &_settings.trackDown),
                                     std::pair(LoadingZoom::Sound::kAcross, &_settings.trackAcross)}) {
        if (sound != kind)
            _sounds.stop(*name);
        else if (!_sounds.isPlaying(*name))
            _sounds.play(*name);
    }
    if (sound == LoadingZoom::Sound::kZoom)
        _sounds.play(_settings.zoom);
    if (sound == LoadingZoom::Sound::kArrive)
        _sounds.play(_settings.arrive);
}

void LoadingScreen::update(float seconds) {
    _waiting += seconds;
    if (_waiting < kStep)
        return;
    step(std::exchange(_waiting, 0));
}

void LoadingScreen::drawFrame(const InterfaceRect &rect, float alpha) {
    const InterfaceColor color{255, 255, 255, uint8_t(255 * alpha)};
    const auto &[across, down, corner] = _settings.frame;
    const auto [width, height] = sizeOf(corner);
    const float x = width / 2;
    const float y = height / 2;
    // Lines over the whole screen, but for a corner where they cross.
    const std::array<float, 4> columns{0, rect.left, rect.right, _painter.width()};
    const std::array<float, 4> rows{0, rect.top, rect.bottom, _painter.height()};
    const auto piece = [&](const std::array<float, 4> &edges, size_t i, float half) {
        return std::array<float, 2>{edges[i] + (i > 0 ? half : 0), edges[i + 1] - (i < 2 ? half : 0)};
    };
    for (const float row : {rect.top, rect.bottom})
        for (size_t i = 0; i < 3; ++i) {
            const auto [from, to] = piece(columns, i, x);
            _painter.addPicture(across, {from, row - y, to, row + y}, color);
        }
    for (const float column : {rect.left, rect.right}) {
        for (size_t i = 0; i < 3; ++i) {
            const auto [from, to] = piece(rows, i, y);
            _painter.addPicture(down, {column - x, from, column + x, to}, color);
        }
        for (const float row : {rect.top, rect.bottom})
            _painter.addPicture(corner, {column - x, row - y, column + x, row + y}, color);
    }
}

void LoadingScreen::arrive() {
    constexpr float kStep = 0.05f;
    while (!_zoom.isOver())
        _zoom.step(kStep);
}

Error LoadingScreen::draw() {
    _renderer.beginFrame(gfx::identity(), {}, {0, 0, 0});
    _painter.begin();
    const float width = _painter.width();
    const float height = _painter.height();
    const float shown = _zoom.isOver() ? 0 : _zoom.isEnding() ? 1 - _zoom.grown() : 1;
    if (!_settings.levels.empty()) {
        const LoadingSettings::Level &level = _settings.levels[_zoom.level()];
        _painter.addPicture(level.texture, {0, 0, width, height}, kWhite);
        const InterfaceRect &part = _zoom.frame();
        const InterfaceRect frame{part.left * width, part.top * height, part.right * width, part.bottom * height};
        if (_zoom.grown() > 0) {
            const auto [across, down] = sizeOf(level.texture);
            const InterfaceRect &next = level.next;
            _painter.addPicture(level.texture, frame, kWhite,
                                {next.left / across, next.top / down, next.right / across, next.bottom / down});
            _painter.addPicture(_settings.levels[_zoom.level() + 1].texture, frame,
                                {255, 255, 255, uint8_t(255 * _zoom.grown())});
        }
        if (shown > 0)
            drawFrame(frame, shown);
    }
    _heading.visible = shown > 0;
    _heading.color[3] = uint8_t(255 * shown);
    if (_planet) {
        _planet->visible = shown > 0;
        _planet->color[3] = uint8_t(255 * shown);
    }
    _painter.add(_corner);
    _painter.add(_heading);
    const Error err = _painter.end();
    _renderer.endFrame(nullptr);
    return err;
}

} // namespace reluva::zero::swbf
