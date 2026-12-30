// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's X-Wing command for playing the game as Reluva does, by the
// engine itself, with a window that's only kept as pictures and input from a
// script (docs/engines/xwing/games/xwa/systems/hosting.md).

#include "audio/sound.h"
#include "audio/wav.h"
#include "backends/networking/sockets/socket_net.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/headless_system.h"
#include "common/random.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/engine.h"
#include "engines/registry.h"
#include "engines/xwing/detection.h"
#include "engines/xwing/tools/script.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
namespace xwing = reluva::xwing;

// A window's renderer, which also says each time a frame is finished
// (`shown`), giving it with its overlay over it where `wanted` says so,
// else null.
class KeptRenderer : public reluva::gfx::Renderer3D {
public:
    std::function<bool()> wanted;
    std::function<void(const reluva::Surface *)> shown;
    Renderer3D *to = nullptr;

    reluva::Error createTexture(int width, int height, const uint8_t *rgba, const reluva::gfx::TextureParams &params,
                                reluva::gfx::TextureId &out) override {
        return to->createTexture(width, height, rgba, params, out);
    }
    void destroyTexture(reluva::gfx::TextureId id) override { to->destroyTexture(id); }
    reluva::Error createMesh(const std::vector<reluva::gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                             reluva::gfx::MeshId &out) override {
        return to->createMesh(vertices, indices, out);
    }
    reluva::Error createIndexedMesh(reluva::gfx::MeshId vertices, const std::vector<uint32_t> &indices,
                                    reluva::gfx::MeshId &out) override {
        return to->createIndexedMesh(vertices, indices, out);
    }
    reluva::Error setMeshIndices(reluva::gfx::MeshId id, const std::vector<uint32_t> &indices) override {
        return to->setMeshIndices(id, indices);
    }
    reluva::Error setMeshVertices(reluva::gfx::MeshId id, const std::vector<reluva::gfx::Vertex> &vertices) override {
        return to->setMeshVertices(id, vertices);
    }
    void destroyMesh(reluva::gfx::MeshId id) override { to->destroyMesh(id); }
    int width() const override { return to->width(); }
    int height() const override { return to->height(); }
    std::string deviceName() const override { return to->deviceName(); }
    void beginFrame(const reluva::gfx::Mat4 &viewProj, const reluva::gfx::Vec3 &eye, reluva::Color clear) override {
        to->beginFrame(viewProj, eye, clear);
    }
    void draw(const reluva::gfx::DrawCall &call) override { to->draw(call); }
    void setView(const reluva::gfx::Mat4 &viewProj, const reluva::gfx::Vec3 &eye) override {
        to->setView(viewProj, eye);
    }
    void setDynamicLights(const std::vector<reluva::gfx::DynamicLight> &lights) override {
        to->setDynamicLights(lights);
    }
    void setViewport(int x, int y, int w, int h) override { to->setViewport(x, y, w, h); }
    void setDepthRange(float maxDepth) override { to->setDepthRange(maxDepth); }
    void clearDepth() override { to->clearDepth(); }
    bool hasStencil() const override { return to->hasStencil(); }
    void setStencilMode(StencilMode mode) override { to->setStencilMode(mode); }
    void setMirrored(bool mirrored) override { to->setMirrored(mirrored); }
    void setGamma(float gamma) override { to->setGamma(gamma); }
    int setMultisampling(int samples) override { return to->setMultisampling(samples); }
    void captureNextFrame() override { to->captureNextFrame(); }
    bool takeCapture(std::vector<uint8_t> &rgba) override { return to->takeCapture(rgba); }
    void endFrame(const reluva::Surface *overlay) override {
        const bool keep = wanted();
        if (keep)
            to->captureNextFrame();
        to->endFrame(overlay);
        if (!keep)
            return shown(nullptr);
        std::vector<uint8_t> rgba;
        reluva::Surface frame;
        frame.create(width(), height(), reluva::PixelFormat::kRGBA32);
        if (to->takeCapture(rgba) && rgba.size() == size_t(frame.w) * size_t(frame.h) * 4) {
            for (int y = 0; y < frame.h; ++y) {
                const uint8_t *under = &rgba[size_t(y) * size_t(frame.w) * 4];
                const uint8_t *over = overlay ? overlay->row(y) : nullptr;
                uint8_t *row = frame.row(y);
                for (int i = 0; i < frame.w * 4; ++i)
                    row[i] = over && over[i | 3] ? over[i] : under[i];
            }
        }
        shown(&frame);
    }
};

// How poor a connection is made to be: what arrives is lost so many times
// in a hundred, and comes `delay` ms late and up to `jitter` more, so not
// always in the order it was sent.
struct PoorNetwork {
    double lossPercent = 0;
    int delay = 0;
    int jitter = 0;
    bool any() const { return lossPercent > 0 || delay > 0 || jitter > 0; }
};

// A socket on a poor connection. Only what's received is held back: with
// every copy of the game played so, each way is as poor.
class PoorSocket : public reluva::net::UdpSocket {
public:
    PoorSocket(std::unique_ptr<UdpSocket> to, const PoorNetwork &poor)
        : _to(std::move(to)), _poor(poor), _random(std::random_device{}()) {}
    uint16_t port() const override { return _to->port(); }
    bool send(const reluva::net::Address &to, const std::vector<uint8_t> &data) override { return _to->send(to, data); }
    bool receive(reluva::net::Address &from, std::vector<uint8_t> &data) override {
        const auto now = std::chrono::steady_clock::now();
        while (_to->receive(from, data)) {
            const float lot = reluva::random::unit(_random);
            if (double(lot) * 100 < _poor.lossPercent)
                continue;
            const int late = _poor.delay + reluva::random::between(_random, 0, _poor.jitter);
            _held.emplace(now + std::chrono::milliseconds(late), std::make_pair(from, std::move(data)));
        }
        if (_held.empty() || _held.begin()->first > now)
            return false;
        std::tie(from, data) = std::move(_held.begin()->second);
        _held.erase(_held.begin());
        return true;
    }

private:
    std::unique_ptr<UdpSocket> _to;
    PoorNetwork _poor;
    std::mt19937 _random;
    // By when each is to arrive.
    std::multimap<std::chrono::steady_clock::time_point, std::pair<reluva::net::Address, std::vector<uint8_t>>> _held;
};

// The window, the mouse, the keyboard and the loudspeakers, by the clock of
// this machine: the game runs by it.
class ScriptedSystem : public reluva::HeadlessSystem {
public:
    std::vector<xwing::TimedEvent> script;
    double seconds = 60;
    double pauseAt = 0; // paused then, as by Pause/Break, for `pauseFor` seconds
    double pauseFor = 0;
    double framesEvery = 0;
    std::filesystem::path framesFolder;
    bool controller = false;
    bool forces = false; // the controller takes forces, and says which
    bool network = false;
    PoorNetwork poor;
    bool gpu = false; // the 3D drawn by a window's renderer, if there's one
    reluva::audio::Sound heard;

    double now() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - _start).count(); }

    reluva::Error openUdp(uint16_t port, std::unique_ptr<reluva::net::UdpSocket> &out) override {
        std::string error = "no network asked for";
        out = network ? reluva::net::openSystemUdp(port, error) : nullptr;
        if (out && poor.any())
            out = std::make_unique<PoorSocket>(std::move(out), poor);
        return out ? reluva::Error::success() : reluva::Error::fail(error);
    }
    bool resolveHost(const std::string &host, uint32_t &ip) override {
        return network && reluva::net::resolveSystemHost(host, ip);
    }
    std::vector<uint32_t> ownAddresses() override {
        return network ? reluva::net::systemOwnAddresses() : std::vector<uint32_t>{};
    }

    bool pollEvent(reluva::Event &event) override {
        listen();
        const double at = now();
        if (_handshake && pauseFor > 0 && at >= pauseAt)
            pause();
        if (_played < script.size() && at >= script[_played].at) {
            event = script[_played++].event;
            // The script's are the pixels of the game's screens.
            event.mouseX = (event.mouseX + _left) * _scale, event.mouseY *= _scale;
            event.moveX *= float(_scale), event.moveY *= float(_scale);
            return true;
        }
        if (at < seconds)
            return false;
        event = {};
        event.type = reluva::EventType::kQuit;
        return true;
    }

    reluva::Error initGraphics(int width, int height, reluva::PixelFormat format) override {
        _scale = 1;
        _left = height == 480 ? (width - 640) / 2 : 0;
        return HeadlessSystem::initGraphics(width, height, format);
    }

    reluva::Error init3D(int width, int height, reluva::gfx::Renderer3D *&out) override {
        out = nullptr;
        if (!gpu)
            return HeadlessSystem::init3D(width, height, out);
        if (!_window) {
            _window = std::make_unique<reluva::SdlSystem>();
            if (reluva::Error err = _window->init())
                return err;
        }
        if (reluva::Error err = _window->init3D(width, height, _kept.to))
            return err;
        std::printf("%.1f s: %dx%d on %s\n", now(), width, height, _kept.to->deviceName().c_str());
        _kept.wanted = [this] { return due(); };
        _kept.shown = [this](const reluva::Surface *frame) {
            HeadlessSystem::updateScreen({});
            if (frame)
                keep(*frame);
        };
        _scale = std::max(1, height / 480);
        _left = (width / _scale - 640) / 2;
        out = &_kept;
        return reluva::Error::success();
    }

    void updateScreen(const reluva::Surface &surface) override {
        HeadlessSystem::updateScreen(surface);
        if (due())
            keep(surface);
    }

    void setPauseHandshake(const std::function<bool(bool)> &handshake) override { _handshake = handshake; }
    void setRelativeMouse(bool on) override { _relative = on; }
    uint64_t getMillis() const override { return uint64_t(now() * 1000); }

    bool readGamepad(int index, reluva::GamepadState &out) override {
        if (index != 0 || !controller)
            return false;
        out = {};
        out.name = "Test pad";
        out.forceFeedback = forces;
        return true;
    }
    void setGamepadForce(const reluva::GamepadForce &f) override {
        if (forces)
            std::printf(
                "%.2f s: push %.2f across, %.2f forward; shake %.2f and %.2f, %u ms; centring %.2f and %.2f%s\n", now(),
                double(f.constant), double(f.constantY), double(f.vibration), double(f.vibrationY), f.vibrationPeriodMs,
                double(f.spring), double(f.springY), f.autoCentre ? ", its own on" : "");
    }

    reluva::Error startAudio(AudioCallback callback) override {
        heard.rate = audioRate();
        heard.channels = 2;
        _audio = std::move(callback);
        return reluva::Error::success();
    }
    void stopAudio() override { _audio = nullptr; }

private:
    bool due() const { return framesEvery > 0 && now() >= _nextSaved; }

    // Writes a picture of the window.
    void keep(const reluva::Surface &surface) {
        const double at = now();
        reluva::image::Image img;
        img.w = surface.w;
        img.h = surface.h;
        for (int y = 0; y < surface.h; ++y)
            img.rgba.insert(img.rgba.end(), surface.row(y), surface.row(y) + size_t(surface.w) * 4);
        char name[32];
        std::snprintf(name, sizeof name, "%05.1f.png", at);
        reluva::writeFile(framesFolder / name, reluva::image::encodePng(img));
        std::printf("%s: %dx%d, %.1f frames a second%s\n", name, surface.w, surface.h,
                    double(frames() - _framesSaid) / std::max(0.001, at - _said),
                    _relative ? ", the mouse steers" : "");
        _framesSaid = frames();
        _said = at;
        _nextSaved = at + framesEvery;
    }

    void pause() {
        std::printf("%.1f s: %s\n", now(), _handshake(true) ? "paused" : "it didn't pause");
        std::this_thread::sleep_for(std::chrono::duration<double>(pauseFor));
        std::printf("%.1f s: %s\n", now(), _handshake(false) ? "going on" : "it didn't go on");
        pauseFor = 0;
    }

    void listen() {
        const size_t due = size_t(now() * audioRate()) * 2;
        const size_t had = heard.samples.size();
        if (!_audio || due <= had)
            return;
        heard.samples.resize(due);
        _audio(heard.samples.data() + had, int((due - had) / 2));
    }

    std::chrono::steady_clock::time_point _start = std::chrono::steady_clock::now();
    std::unique_ptr<reluva::SdlSystem> _window;
    KeptRenderer _kept;
    int _scale = 1; // the picture's size to the game's 480 lines
    int _left = 0;  // where the game's screens are in it, in their pixels
    AudioCallback _audio;
    std::function<bool(bool)> _handshake;
    size_t _played = 0;
    double _nextSaved = 0;
    double _said = 0;
    int _framesSaid = 0;
    bool _relative = false;
};

// The game played by the engine for up to `seconds`.
int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool xwing play <install> [-seconds N] [-keys \"s:key,...\"] [-set "
            "key=value] [-pad] [-forces] [-net] [-poor percent ms ms] [-gpu] [-pause at seconds] [-frames N folder] [-wav file] [-write folder]\n");
        return 2;
    }
    const std::filesystem::path install = argv[2];
    std::filesystem::path writable = std::filesystem::temp_directory_path() / "reluva-xwing-play";
    std::map<std::string, std::string> settings;
    std::string wav;
    ScriptedSystem sys;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        const bool value = i + 1 < argc;
        if (a == "-pad") {
            sys.controller = true;
        } else if (a == "-forces") {
            sys.controller = sys.forces = true;
        } else if (a == "-net") {
            sys.network = true;
        } else if (a == "-poor" && i + 3 < argc) {
            sys.poor.lossPercent = std::atof(argv[++i]);
            sys.poor.delay = std::max(0, std::atoi(argv[++i]));
            sys.poor.jitter = std::max(0, std::atoi(argv[++i]));
        } else if (a == "-gpu") {
            sys.gpu = true;
            settings["drawing"] = "gpu";
        } else if (a == "-seconds" && value) {
            sys.seconds = std::atof(argv[++i]);
        } else if (a == "-wav" && value) {
            wav = argv[++i];
        } else if (a == "-write" && value) {
            writable = argv[++i];
        } else if (a == "-set" && value) {
            const std::string pair = argv[++i];
            const size_t equals = std::min(pair.find('='), pair.size());
            settings[pair.substr(0, equals)] = pair.substr(std::min(equals + 1, pair.size()));
        } else if (a == "-pause" && i + 2 < argc) {
            sys.pauseAt = std::atof(argv[++i]);
            sys.pauseFor = std::atof(argv[++i]);
        } else if (a == "-frames" && i + 2 < argc) {
            sys.framesEvery = std::atof(argv[++i]);
            sys.framesFolder = argv[++i];
            std::filesystem::create_directories(sys.framesFolder);
        } else if (a == "-keys" && value) {
            if (!xwing::parseScript(argv[++i], sys.script)) {
                std::fputs(xwing::kScriptHelp, stderr);
                return 2;
            }
        } else {
            std::fprintf(stderr, "%s: not known, or without its value\n", a.c_str());
            return 2;
        }
    }
    const reluva::MetaEngine *meta = reluva::findEngine("xwing");
    if (!meta) {
        std::fprintf(stderr, "the xwing engine isn't built in\n");
        return 1;
    }
    const reluva::GameTarget target{"xwa", "xwing", xwing::kXwa, xwing::kXwaTitle, install, writable, settings, {}};
    const reluva::Error err = meta->create(sys, target)->run();
    const double took = sys.now();
    if (!wav.empty()) {
        int peak = 0;
        for (int16_t v : sys.heard.samples)
            peak = std::max(peak, std::abs(int(v)));
        std::printf("sound: %.1f s, peak %d\n", double(sys.heard.samples.size()) / 2 / std::max(1, sys.heard.rate),
                    peak);
        if (!reluva::writeFile(wav, reluva::audio::encodePcmWav(sys.heard)))
            std::fprintf(stderr, "can't write %s\n", wav.c_str());
    }
    std::printf("%s after %.1f s; %d frames shown\n", err ? err.message.c_str() : "left", took, sys.frames());
    return err ? 1 : 0;
}

const Commands kCommands(
    "xwing",
    {
        {"play",
         "<install> [-seconds N] [-keys \"s:key,...\"] [-set key=value] [-pad] [-forces] [-net] [-poor percent ms ms] [-gpu] [-pause at seconds] "
         "[-frames N folder] "
         "[-wav file] [-write folder]",
         "play the game by the engine itself, from a script of input", cmdPlay},
    });

} // namespace
