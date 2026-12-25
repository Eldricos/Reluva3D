// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's page of the levels as they're drawn in the game, with a
// camera that goes anywhere in them.

#include "common/events.h"
#include "engines/jedi/pages/pages.h"
#include "engines/jedi/world/renderer.h"
#include "engines/jedi/world/scene.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

namespace {

constexpr int kTurn = kFullTurn / 32;
constexpr int kTilt = kFullTurn / 64;
constexpr int kMostTilt = kFullTurn / 8;
constexpr Fixed kStep = 4 * kOne;
// How many steps at once it takes to get through what's in no sector: a
// wall, or a door that's closed.
constexpr int kStepsThrough = 8;

// The picture at the size of a screen of the time, 4 by 3.
constexpr int kPictureW = 768;
constexpr int kPictureH = 576;

/** The .lev files with what their .o places in them, seen from within. */
class ViewPage : public FilePage {
public:
    explicit ViewPage(const ViewerData &data) : FilePage(data, data.filesOf({"lev"})) {}

    const char *name() const override { return "Views"; }
    const char *keys() const override {
        return "Left/Right, W/S: go, A/D: turn, R/F: up and down, T/G: look up and down, 1-3: difficulty";
    }

protected:
    Error load(const std::vector<uint8_t> & /*bytes*/) override {
        const std::string level = file().name.substr(0, file().name.rfind('.'));
        if (Error err = loadScene(data().files, level, _difficulty, _scene))
            return err;
        _camera = cameraAtStart(_scene);
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        const Vector3 ahead = {multiply(sine(_camera.yaw), kStep), 0, multiply(cosine(_camera.yaw), kStep)};
        switch (pressed) {
        case 'w':
            go(ahead);
            return true;
        case 's':
            go(Vector3() - ahead);
            return true;
        case 'r':
            go({0, -kOne, 0});
            return true;
        case 'f':
            go({0, kOne, 0});
            return true;
        case 'a':
        case 'd':
            _camera.yaw = (_camera.yaw + (pressed == 'd' ? kTurn : -kTurn)) & (kFullTurn - 1);
            return true;
        case 't':
        case 'g':
            _camera.pitch = std::clamp(_camera.pitch + (pressed == 't' ? kTilt : -kTilt), -kMostTilt, kMostTilt);
            return true;
        case '1':
        case '2':
        case '3': {
            _difficulty = int(pressed - '0');
            const Camera camera = _camera;
            const bool loaded = !load({});
            _camera = camera;
            return loaded;
        }
        default:
            return false;
        }
    }

    void drawFile(Surface &screen) override {
        Surface picture;
        picture.create(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8);
        SceneRenderer(_scene).draw(_camera, picture);
        for (int y = 0; y < kPictureH; ++y)
            for (int x = 0; x < kPictureW; ++x) {
                const int from = y * kScreenHeight / kPictureH * kScreenWidth + x * kScreenWidth / kPictureW;
                fillRect(screen, (screen.w - kPictureW) / 2 + x, y, 1, 1,
                         colorOf(_scene.palette, picture.pixels[size_t(from)]));
            }
    }

    std::string more() const override {
        return ", in sector " + std::to_string(_camera.sector) + ", difficulty " + std::to_string(_difficulty);
    }

private:
    void go(const Vector3 &step) {
        Vector3 place = _camera.place;
        for (int i = 0; i < kStepsThrough; ++i) {
            place = place + step;
            const int sector = _scene.sectorAt(place);
            if (sector < 0)
                continue;
            _camera.place = place;
            _camera.sector = sector;
            return;
        }
    }

    Scene _scene;
    Camera _camera;
    int _difficulty = 1;
};

} // namespace

std::unique_ptr<Page> makeViewPage(const ViewerData &data) {
    return std::make_unique<ViewPage>(data);
}

} // namespace reluva::jedi
